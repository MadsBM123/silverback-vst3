// Silverback - guitar amp DSP core. Header-only, no dependencies (JUCE-free), double precision.
//
// A hybrid "Jubilee-meets-Major" British head: Jubilee-style gain structure (clean / rhythm-clip /
// lead channel with LED-style clipping, thick low mids) with Major-style big power section
// (headroom, tight bottom, bright top). The VOICE control slides between the two.
//
// Signal path (nonlinear part runs oversampled):
//   gate -> [up] input trim -> tight HP -> bright shelf -> triode A -> (triode B) -> (LED clip)
//   -> Marshall-style tone stack (derived from the FMV circuit) -> voicing EQ -> recovery stage
//   -> power amp (sag, push-pull soft clip, presence, transformer) -> [down] -> cabinet -> out
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "tonestack_gen.h"

namespace sb {

constexpr double kPi = 3.14159265358979323846;
constexpr int kCtrlRate = 32;  // base-rate samples between coefficient updates

struct Params {
    int channel = 2;         // 0 clean, 1 crunch (rhythm clip), 2 lead
    double gain = 0.55;      // 0..1
    double bass = 0.5;       // 0..1
    double mid = 0.6;        // 0..1
    double treble = 0.6;     // 0..1
    double presence = 0.5;   // 0..1
    double master = 0.5;     // 0..1 power amp drive
    double voice = 0.35;     // 0 = Jubilee, 1 = Major
    double sag = 0.5;        // 0..1 power supply sag
    double tight = 0.3;      // 0..1 low cut before the gain stages
    double gate = 0.0;       // 0..1 noise gate (0 = off)
    double cabBright = 0.5;  // 0..1 cabinet brightness
    bool cabOn = true;
    double inputDb = 0.0;
    double outputDb = 0.0;
    int oversample = 4;      // 1, 2 or 4
};

namespace detail {

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double tick(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set(double nb0, double nb1, double nb2, double na0, double na1, double na2) {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }
    void lowpass(double fs, double f, double q) {
        f = std::min(f, 0.45 * fs);
        const double w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass(double fs, double f, double q) {
        f = std::min(f, 0.45 * fs);
        const double w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peaking(double fs, double f, double q, double db) {
        f = std::min(f, 0.45 * fs);
        const double A = std::pow(10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void highShelf(double fs, double f, double db) {
        f = std::min(f, 0.45 * fs);
        const double A = std::pow(10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos(w);
        const double al = std::sin(w) / std::sqrt(2.0), k = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) + (A - 1) * c + k), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - k),
            (A + 1) - (A - 1) * c + k, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - k);
    }
    void lowShelf(double fs, double f, double db) {
        f = std::min(f, 0.45 * fs);
        const double A = std::pow(10.0, db / 40), w = 2 * kPi * f / fs, c = std::cos(w);
        const double al = std::sin(w) / std::sqrt(2.0), k = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) - (A - 1) * c + k), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - k),
            (A + 1) + (A - 1) * c + k, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - k);
    }
};

struct OnePole {
    double a = 0.1, y = 0;
    void setFreq(double fs, double f) { a = 1.0 - std::exp(-2 * kPi * std::min(f, 0.45 * fs) / fs); }
    inline double lp(double x) { y += a * (x - y); return y; }
    inline double hp(double x) { return x - lp(x); }
    void reset() { y = 0; }
};

// 3rd-order IIR (direct form II transposed)
struct Iir3 {
    double b[4] = {1, 0, 0, 0}, a[4] = {1, 0, 0, 0}, z1 = 0, z2 = 0, z3 = 0;
    inline double tick(double x) {
        const double y = b[0] * x + z1;
        z1 = b[1] * x - a[1] * y + z2;
        z2 = b[2] * x - a[2] * y + z3;
        z3 = b[3] * x - a[3] * y;
        return y;
    }
    void reset() { z1 = z2 = z3 = 0; }
};

inline double besselI0(double x) {
    double sum = 1, term = 1;
    for (int k = 1; k < 60; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

// Half-band-style lowpass (cutoff = quarter of the high rate), Kaiser window, DC gain 1.
inline std::vector<double> designHalfband(int N, double beta) {
    std::vector<double> h(static_cast<size_t>(N), 0.0);
    const int M = (N - 1) / 2;
    double sum = 0;
    for (int n = 0; n < N; ++n) {
        const int d = n - M;
        const double ideal = d == 0 ? 0.5 : std::sin(kPi * d / 2.0) / (kPi * d);
        const double r = double(d) / M;
        h[size_t(n)] = ideal * besselI0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / besselI0(beta);
        sum += h[size_t(n)];
    }
    for (auto& v : h) v /= sum;
    return h;
}

class Up2 {
public:
    void init(int N, double beta) {
        h = designHalfband(N, beta);
        buf.assign(size_t(N), 0.0);
        w = 0;
    }
    inline void process(double x, double& y0, double& y1) {
        const int N = int(h.size());
        buf[size_t(w)] = x;
        w = (w + 1) % N;
        double a = 0, b = 0;
        for (int k = 0; 2 * k < N; ++k) a += h[size_t(2 * k)] * buf[size_t((w - 1 - k + 2 * N) % N)];
        for (int k = 0; 2 * k + 1 < N; ++k) b += h[size_t(2 * k + 1)] * buf[size_t((w - 1 - k + 2 * N) % N)];
        y0 = 2 * a;
        y1 = 2 * b;
    }
    int delay() const { return (int(h.size()) - 1) / 2; }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0); }

private:
    std::vector<double> h, buf;
    int w = 0;
};

class Down2 {
public:
    void init(int N, double beta) {
        h = designHalfband(N, beta);
        buf.assign(size_t(N), 0.0);
        w = 0;
    }
    inline double process(double a, double b) {
        const int N = int(h.size());
        buf[size_t(w)] = a;
        w = (w + 1) % N;
        buf[size_t(w)] = b;
        w = (w + 1) % N;
        double y = 0;
        for (int k = 0; k < N; ++k) y += h[size_t(k)] * buf[size_t((w - 1 - k + 2 * N) % N)];
        return y;
    }
    int delay() const { return (int(h.size()) - 1) / 2; }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0); }

private:
    std::vector<double> h, buf;
    int w = 0;
};

class Oversampler {
public:
    // Design the filters once (allocates). setFactor() afterwards is allocation-free.
    void prepare() {
        up1.init(63, 9.0); dn1.init(63, 9.0);
        up2.init(23, 9.0); dn2.init(23, 9.0);
        setFactor(4);
    }
    void setFactor(int f) {
        factor = (f >= 4) ? 4 : (f >= 2 ? 2 : 1);
        reset();
    }
    void reset() { up1.reset(); up2.reset(); dn1.reset(); dn2.reset(); }
    int ratio() const { return factor; }
    double latencyBase() const {  // in base-rate samples
        if (factor == 1) return 0;
        double l = up1.delay();  // up1+dn1 delay at 2x rate = 2*M/2 base samples
        if (factor == 4) l += up2.delay() / 2.0;
        return l;
    }
    inline void upsample(double x, double* o) {
        if (factor == 1) { o[0] = x; return; }
        double m0, m1;
        up1.process(x, m0, m1);
        if (factor == 2) { o[0] = m0; o[1] = m1; return; }
        up2.process(m0, o[0], o[1]);
        up2.process(m1, o[2], o[3]);
    }
    inline double downsample(const double* o) {
        if (factor == 1) return o[0];
        if (factor == 2) return dn1.process(o[0], o[1]);
        const double a = dn2.process(o[0], o[1]);
        const double b = dn2.process(o[2], o[3]);
        return dn1.process(a, b);
    }

private:
    int factor = 4;
    Up2 up1, up2;
    Down2 dn1, dn2;
};

// asymmetric triode-ish stage with unity small-signal slope
struct Triode {
    double bias = 0.2, tb = 0, norm = 1;
    void setBias(double b) { bias = b; tb = std::tanh(b); norm = 1 - tb * tb; }
    inline double tick(double u) const { return (std::tanh(u + bias) - tb) / norm; }
};

inline double softClip(double x, double knee) {  // symmetric, saturates at +-1
    const double ax = std::fabs(x);
    return x / std::pow(1.0 + std::pow(ax, knee), 1.0 / knee);
}

}  // namespace detail

class Amp {
public:
    void prepare(double sampleRate) {
        fs = sampleRate;
        os.prepare();
        setOversample(4);
        reset();
    }

    int latencySamples() const { return int(std::lround(os.latencyBase())); }

    void reset() {
        os.reset();
        tight.reset(); bright.reset(); thick.reset(); bark.reset(); pres.reset(); res.reset(); otHp.reset();
        tone.reset();
        dcA.reset(); dcB.reset(); dcC.reset(); lpA.reset(); lpB.reset(); lpLed.reset(); otLp.reset();
        for (auto& b : cab) b.reset();
        sagEnv = 0; gateEnv = 0; gateGain = 1;
        ctrlCount = 0; first = true;
    }

    void setParams(const Params& p) {
        t = p;
        t.channel = std::clamp(p.channel, 0, 2);
        for (double* v : {&t.gain, &t.bass, &t.mid, &t.treble, &t.presence, &t.master, &t.voice, &t.sag, &t.tight,
                          &t.gate, &t.cabBright})
            *v = std::clamp(*v, 0.0, 1.0);
        if (t.oversample != curOs) setOversample(t.oversample);
    }

    void process(const float* in, float* out, int n) {
        int i = 0;
        while (i < n) {
            if (ctrlCount == 0) { updateControl(); ctrlCount = kCtrlRate; }
            const int chunk = std::min(n - i, ctrlCount);
            for (int s = 0; s < chunk; ++s) out[i + s] = float(processSample(double(in[i + s])));
            i += chunk;
            ctrlCount -= chunk;
        }
    }

private:
    using Biquad = detail::Biquad;
    using OnePole = detail::OnePole;

    void setOversample(int f) {
        curOs = f;
        os.setFactor(f);
        fsO = fs * os.ratio();
        first = true;
        ctrlCount = 0;
    }

    static double smoothTo(double cur, double tgt, double c) { return cur + (tgt - cur) * c; }

    void updateControl() {
        const double c = first ? 1.0 : 1.0 - std::exp(-double(kCtrlRate) / (fs * 0.03));
        sm.gain = smoothTo(sm.gain, t.gain, c);       sm.bass = smoothTo(sm.bass, t.bass, c);
        sm.mid = smoothTo(sm.mid, t.mid, c);          sm.treble = smoothTo(sm.treble, t.treble, c);
        sm.presence = smoothTo(sm.presence, t.presence, c);
        sm.master = smoothTo(sm.master, t.master, c); sm.voice = smoothTo(sm.voice, t.voice, c);
        sm.sag = smoothTo(sm.sag, t.sag, c);          sm.tight = smoothTo(sm.tight, t.tight, c);
        sm.gate = smoothTo(sm.gate, t.gate, c);       sm.cabBright = smoothTo(sm.cabBright, t.cabBright, c);
        sm.inputDb = smoothTo(sm.inputDb, t.inputDb, c);
        sm.outputDb = smoothTo(sm.outputDb, t.outputDb, c);
        sm.channel = t.channel;
        sm.cabOn = t.cabOn;
        first = false;

        const double v = sm.voice, g = sm.gain;
        inGain = std::pow(10.0, sm.inputDb / 20);
        static const double chTrimDb[3] = {10.0, -1.0, -3.0};  // roughly level-match clean / crunch / lead
        outGain = std::pow(10.0, (sm.outputDb + chTrimDb[sm.channel]) / 20) * outScale;

        tight.highpass(fsO, 50 + 35 * v + 160 * sm.tight, 0.707);
        bright.highShelf(fsO, 1800, (1.5 + 5.5 * v) * (1.0 - 0.85 * g));
        stageA.setBias(0.20);
        stageB.setBias(0.12);
        stageC.setBias(0.08);

        double gAdb = 0, gBdb = 0;
        if (sm.channel == 0) { gAdb = -2 + 24 * g; }
        else if (sm.channel == 1) { gAdb = 4 + 18 * g - 5 * v; gBdb = 6 + 12 * g - 3 * v; }
        else { gAdb = 8 + 14 * g - 4 * v; gBdb = 8 + 14 * g - 3 * v; }
        gA = std::pow(10.0, gAdb / 20);
        gB = std::pow(10.0, gBdb / 20);
        ledThr = 0.5 + 1.6 * v;
        dcA.setFreq(fsO, 25); dcB.setFreq(fsO, 30); dcC.setFreq(fsO, 20);
        lpA.setFreq(fsO, 11000);
        lpB.setFreq(fsO, 6500 + 5500 * v);
        lpLed.setFreq(fsO, 5500 + 3000 * v);

        // tone stack: Marshall-style values, log-ish pot tapers
        const double tp = std::clamp(std::pow(sm.treble, 1.3), 0.002, 0.998);
        const double mp = std::clamp(sm.mid, 0.002, 0.998);
        const double lp = std::clamp((std::exp(3 * sm.bass) - 1) / (std::exp(3.0) - 1), 0.005, 1.0);
        double b[4], a[4];
        detail::toneStackAnalog(470e-12, 22e-9, 22e-9, 220e3, 1e6, 25e3, 33e3, tp, mp, lp, b, a);
        bilinear3(b, a, tone);
        tsMakeup = 3.2;
        thick.peaking(fsO, 280, 0.8, 2.5 * (1 - v));
        bark.peaking(fsO, 2200, 1.0, 2.5 * v);

        // power amp
        paDrive = std::pow(10.0, (sm.master * 40.0 - 26.0) / 20);
        headroom = 0.9 + 0.9 * v;
        knee = 1.8 + 1.7 * v;
        sagAmt = sm.sag * (1 - 0.6 * v);
        sagAtk = 1 - std::exp(-1.0 / (fsO * 0.008));
        sagRel = 1 - std::exp(-1.0 / (fsO * 0.15));
        pres.highShelf(fsO, 3200, sm.presence * 9.0);
        res.lowShelf(fsO, 95, 1.5 + 2.0 * (1 - v));
        otLp.setFreq(fsO, 11000);
        otHp.highpass(fsO, 40, 0.707);
        paNorm = 1.0 / std::pow(headroom, 0.7);

        // gate (base rate)
        gateThr = std::pow(10.0, (-72.0 + 40.0 * sm.gate) / 20);

        // cabinet (base rate)
        const double fcLp = 4200 + 3400 * sm.cabBright;
        cab[0].highpass(fs, 75, 0.707);
        cab[1].peaking(fs, 110, 1.2, 4.0);
        cab[2].peaking(fs, 420, 1.0, -3.0);
        cab[3].peaking(fs, 2400, 1.3, 4.0 + 2.0 * (sm.cabBright - 0.5));
        cab[4].lowpass(fs, fcLp, 0.5412);
        cab[5].lowpass(fs, fcLp, 1.3066);
    }

    // analog 3rd-order H(s)=B(s)/A(s) -> digital via bilinear transform
    void bilinear3(const double* b, const double* a, detail::Iir3& f) const {
        const double cc = 2.0 * fsO;
        auto polyMul = [](const double* p, int np, const double* q, int nq, double* r) {
            for (int i = 0; i < np + nq - 1; ++i) r[i] = 0;
            for (int i = 0; i < np; ++i) for (int j = 0; j < nq; ++j) r[i + j] += p[i] * q[j];
        };
        double B[4] = {0, 0, 0, 0}, A[4] = {0, 0, 0, 0};
        for (int k = 0; k < 4; ++k) {
            double term[4] = {1, 0, 0, 0}, tmp[4];
            int len = 1;
            const double m[2] = {1, -1}, p[2] = {1, 1};
            for (int i = 0; i < k; ++i) { polyMul(term, len, m, 2, tmp); len++; for (int j = 0; j < len; ++j) term[j] = tmp[j]; }
            for (int i = 0; i < 3 - k; ++i) { polyMul(term, len, p, 2, tmp); len++; for (int j = 0; j < len; ++j) term[j] = tmp[j]; }
            const double ck = std::pow(cc, k);
            for (int j = 0; j < 4; ++j) { B[j] += b[k] * ck * term[j]; A[j] += a[k] * ck * term[j]; }
        }
        for (int j = 0; j < 4; ++j) { f.b[j] = B[j] / A[0]; f.a[j] = A[j] / A[0]; }
    }

    inline double nonlinear(double x) {
        x *= inGain;
        x = tight.tick(x);
        x = bright.tick(x);
        x = lpA.lp(dcA.hp(stageA.tick(x * gA)));
        if (sm.channel >= 1) {
            x = lpB.lp(dcB.hp(stageB.tick(x * gB)));
        }
        if (sm.channel == 2) {
            x = lpLed.lp(ledThr * detail::softClip(x / ledThr, 3.5));
        }
        x = tone.tick(x) * tsMakeup;
        x = thick.tick(x);
        x = bark.tick(x);
        x = dcC.hp(stageC.tick(x));
        // power amp
        const double u = x * paDrive;
        const double p = u * u;
        sagEnv += (p > sagEnv ? sagAtk : sagRel) * (p - sagEnv);
        const double supply = 1.0 - sagAmt * std::min(sagEnv * 0.4, 1.0) * 0.45;
        const double thr = headroom * supply;
        double y = thr * detail::softClip(u / thr, knee);
        y = pres.tick(y);
        y = res.tick(y);
        y = otHp.tick(otLp.lp(y));
        return y * paNorm;
    }

    inline double processSample(double x) {
        // noise gate (base rate)
        const double ax = std::fabs(x);
        gateEnv = ax > gateEnv ? ax : gateEnv * 0.9995;
        const double target = (sm.gate <= 0.0 || gateEnv > gateThr) ? 1.0 : 0.1;
        gateGain += (target - gateGain) * (target > gateGain ? 0.01 : 0.002);
        x *= gateGain;

        double o[4];
        os.upsample(x, o);
        for (int i = 0; i < os.ratio(); ++i) o[i] = nonlinear(o[i]);
        double y = os.downsample(o);

        if (sm.cabOn) for (auto& b : cab) y = b.tick(y);
        return y * outGain;
    }

    double fs = 48000, fsO = 192000;
    int curOs = 4;
    detail::Oversampler os;
    Params t, sm;
    bool first = true;
    int ctrlCount = 0;

    double inGain = 1, outGain = 1, gA = 1, gB = 1, ledThr = 1, tsMakeup = 3, paDrive = 1, headroom = 1, knee = 2;
    double sagAmt = 0, sagAtk = 0.01, sagRel = 0.001, sagEnv = 0, paNorm = 1, gateThr = 0, gateEnv = 0, gateGain = 1;
    double outScale = 0.5;  // overall output trim (calibrated by measurement)

    Biquad tight, bright, thick, bark, pres, res, otHp;
    Biquad cab[6];
    OnePole dcA, dcB, dcC, lpA, lpB, lpLed, otLp;
    detail::Triode stageA, stageB, stageC;
    detail::Iir3 tone;
};

}  // namespace sb
