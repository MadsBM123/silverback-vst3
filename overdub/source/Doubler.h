// Doubler - DSP core. Header-only, no dependencies (JUCE-free).
//
// Makes one guitar sound like 2 or 3 by adding "other takes". Each extra take is a
// copy of the input that differs the way a real second performance does:
//   - it lags the original by a small, slowly wandering amount (timing looseness)
//   - its pitch drifts a few cents up and down (the delay is modulated by a smooth
//     random walk, so there is no fixed detune and no periodic chorus sweep)
//   - its tone drifts (lowpass / highpass corner random walk)
//   - its level drifts (picking dynamics)
// Every walk is independent per voice, so the takes decorrelate and the sum stays
// reasonably mono-compatible. Takes are spread across the stereo field.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dbl {

constexpr int kMaxGuitars = 3;
constexpr int kCtrlRate = 32;

struct Params {
    int guitars = 3;        // 2 or 3 (total, including the original)
    float delayMs = 24.0f;  // base lag of the first double (8..45); 2nd double lags ~1.45x
    float timing = 0.8f;    // 0..1  looseness of timing (up to +-5 ms slow drift)
    float pitch = 0.8f;     // 0..1  pitch wobble (about +-10 cents at 1.0)
    float tone = 0.7f;      // 0..1  tonal difference between takes
    float dynamics = 0.6f;  // 0..1  level wobble (up to +-1.5 dB)
    float width = 1.0f;     // 0..1  stereo spread
    float levelDb = -3.0f;  // level of the doubles relative to the original
    float speed = 1.0f;     // 0.25..3 rate of all the random walks
    float mix = 1.0f;       // 0 = original only (centre), 1 = full stack
};

namespace detail {

class Rng {
public:
    explicit Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
    inline uint32_t u32() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    inline float bipolar() { return float(u32() >> 8) * (2.0f / 16777216.0f) - 1.0f; }
    inline float unit() { return float(u32() >> 8) * (1.0f / 16777216.0f); }

private:
    uint32_t s;
};

// Random walk in [-1,1]: smoothstep between random targets (continuous slope, bounded).
class SmoothRandom {
public:
    void init(uint32_t seed, float rateHz, float sr) {
        rng = Rng(seed);
        sampleRate = sr;
        setRate(rateHz);
        a = rng.bipolar();
        b = rng.bipolar();
        newSegment(false);
    }
    void setRate(float hz) { meanLen = sampleRate / std::max(hz, 0.01f); }
    inline float next() {
        const float t = float(pos) / float(dur);
        const float v = a + (b - a) * (t * t * (3.0f - 2.0f * t));
        if (++pos >= dur) newSegment(true);
        return v;
    }

private:
    void newSegment(bool advance) {
        if (advance) {
            a = b;
            b = rng.bipolar();
        }
        pos = 0;
        dur = std::max(16, int(meanLen * (0.6f + 0.8f * rng.unit())));
    }
    Rng rng;
    float sampleRate = 48000.0f;
    float meanLen = 48000.0f;
    float a = 0, b = 0;
    int pos = 0, dur = 1;
};

class DelayLine {
public:
    void init(int size) {
        int p = 1;
        while (p < size) p <<= 1;
        buf.assign(p, 0.0f);
        mask = p - 1;
        w = 0;
    }
    inline void push(float x) {
        buf[w] = x;
        w = (w + 1) & mask;
    }
    inline float read(float d) const {  // 4-point Hermite, d clamped to >= 2 samples
        d = std::max(d, 2.0f);
        const float p = float(w - 1) - d;
        const float fl = std::floor(p);
        const float f = p - fl;
        const int i = int(fl);
        const float ym1 = buf[(i - 1) & mask], y0 = buf[i & mask];
        const float y1 = buf[(i + 1) & mask], y2 = buf[(i + 2) & mask];
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0f); }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

}  // namespace detail

class Doubler {
public:
    void prepare(float sr) {
        sampleRate = sr;
        line.init(int(0.25f * sr));
        // voice 0 is the original (no walks); voices 1,2 are the doubles
        for (int v = 1; v < kMaxGuitars; ++v) {
            Voice& vo = voice[v];
            const uint32_t s = 1000u * uint32_t(v) + 77u;
            vo.timingWalk.init(s + 1, 0.12f, sr);
            vo.pitchWalk.init(s + 2, 0.70f, sr);
            vo.lpWalk.init(s + 3, 0.35f, sr);
            vo.hpWalk.init(s + 4, 0.25f, sr);
            vo.gainWalk.init(s + 5, 1.30f, sr);
        }
        smoothCoef = 1.0f - std::exp(-float(kCtrlRate) / (sr * 0.1f));
        reset();
    }

    void reset() {
        line.clear();
        for (auto& v : voice) {
            for (int c = 0; c < kCh; ++c) v.cur[c] = v.step[c] = 0.0f;
            v.lp1 = v.lp2 = 0.0f;
        }
        ctrlCount = 0;
        first = true;
    }

    void setParams(const Params& p) {
        t = p;
        t.guitars = std::clamp(p.guitars, 2, kMaxGuitars);
        t.delayMs = std::clamp(p.delayMs, 8.0f, 45.0f);
        t.timing = std::clamp(p.timing, 0.0f, 1.0f);
        t.pitch = std::clamp(p.pitch, 0.0f, 1.0f);
        t.tone = std::clamp(p.tone, 0.0f, 1.0f);
        t.dynamics = std::clamp(p.dynamics, 0.0f, 1.0f);
        t.width = std::clamp(p.width, 0.0f, 1.0f);
        t.levelDb = std::clamp(p.levelDb, -24.0f, 6.0f);
        t.speed = std::clamp(p.speed, 0.25f, 3.0f);
        t.mix = std::clamp(p.mix, 0.0f, 1.0f);
    }

    void process(const float* in, float* outL, float* outR, int n) {
        int i = 0;
        while (i < n) {
            if (ctrlCount == 0) {
                updateControl();
                ctrlCount = kCtrlRate;
            }
            const int chunk = std::min(n - i, ctrlCount);
            for (int s = 0; s < chunk; ++s) processSample(in[i + s], outL[i + s], outR[i + s]);
            i += chunk;
            ctrlCount -= chunk;
        }
    }

private:
    enum { DELAY, GL, GR, LPC, HPC, kCh };

    struct Voice {
        detail::SmoothRandom timingWalk, pitchWalk, lpWalk, hpWalk, gainWalk;
        float cur[kCh] = {};
        float step[kCh] = {};
        float lp1 = 0.0f, lp2 = 0.0f;
    };

    static inline void pan(float p, float& l, float& r) {
        const float th = (p * 0.5f + 0.5f) * 1.5707963f;
        l = std::cos(th);
        r = std::sin(th);
    }

    void updateControl() {
        if (first) {
            sm = t;
        } else {
            sm.delayMs += (t.delayMs - sm.delayMs) * smoothCoef;
            sm.timing += (t.timing - sm.timing) * smoothCoef;
            sm.pitch += (t.pitch - sm.pitch) * smoothCoef;
            sm.tone += (t.tone - sm.tone) * smoothCoef;
            sm.dynamics += (t.dynamics - sm.dynamics) * smoothCoef;
            sm.width += (t.width - sm.width) * smoothCoef;
            sm.levelDb += (t.levelDb - sm.levelDb) * smoothCoef;
            sm.speed += (t.speed - sm.speed) * smoothCoef;
            sm.mix += (t.mix - sm.mix) * smoothCoef;
        }
        sm.guitars = t.guitars;

        const float sr = sampleRate;
        const float wMul = (sm.speed);
        // stereo positions: 2 guitars -> original L, double R; 3 -> original centre, doubles L/R
        const float panPos[kMaxGuitars] = {sm.guitars == 2 ? -sm.width : 0.0f,
                                           sm.guitars == 2 ? sm.width : -sm.width, sm.width};
        const float lvl = std::pow(10.0f, sm.levelDb / 20.0f);
        const float active = float(sm.guitars - 1);
        const float norm = 1.0f / std::sqrt(1.0f + active * lvl * lvl);
        const float delayMul[kMaxGuitars] = {0.0f, 1.0f, 1.45f};
        const float lpBase[kMaxGuitars] = {0, 7500.0f, 10500.0f};
        const float hpBase[kMaxGuitars] = {0, 110.0f, 70.0f};

        for (int v = 0; v < kMaxGuitars; ++v) {
            Voice& vo = voice[v];
            float tg[kCh] = {};
            float gain = 0.0f, l = 0, r = 0;
            if (v == 0) {
                // original: dry path, always on. mix crossfades toward a centred original.
                pan(panPos[0] * sm.mix, l, r);
                gain = norm;
                tg[DELAY] = 2.0f;
                tg[LPC] = 1.0f;  // pass-through
                tg[HPC] = 0.0f;
            } else {
                const bool on = v < sm.guitars;
                vo.timingWalk.setRate(0.12f * wMul);
                vo.pitchWalk.setRate(0.70f * wMul);
                vo.lpWalk.setRate(0.35f * wMul);
                vo.hpWalk.setRate(0.25f * wMul);
                vo.gainWalk.setRate(1.30f * wMul);
                // advance the walks by one control period (they are sampled at control rate)
                const float wt = advance(vo.timingWalk);
                const float wp = advance(vo.pitchWalk);
                const float wl = advance(vo.lpWalk);
                const float wh = advance(vo.hpWalk);
                const float wg = advance(vo.gainWalk);

                const float dMs = sm.delayMs * delayMul[v] + sm.timing * 5.0f * wt + sm.pitch * 3.5f * wp;
                tg[DELAY] = std::max(2.0f, dMs * 0.001f * sr);

                const float fcLp = std::clamp(lpBase[v] * std::exp2(0.9f * sm.tone * wl), 2500.0f, 16000.0f);
                const float fcHp = std::clamp(hpBase[v] * std::exp2(1.2f * sm.tone * wh), 40.0f, 400.0f);
                tg[LPC] = 1.0f - std::exp(-6.2831853f * fcLp / sr);
                tg[HPC] = 1.0f - std::exp(-6.2831853f * fcHp / sr);

                const float dynDb = sm.dynamics * 1.5f * wg;
                gain = on ? norm * lvl * std::pow(10.0f, dynDb / 20.0f) * sm.mix : 0.0f;
                pan(panPos[v], l, r);
            }
            tg[GL] = gain * l;
            tg[GR] = gain * r;
            if (first) {
                for (int c = 0; c < kCh; ++c) vo.cur[c] = tg[c];
                if (v > 0) vo.cur[GL] = vo.cur[GR] = 0.0f;  // fade doubles in
            }
            for (int c = 0; c < kCh; ++c) vo.step[c] = (tg[c] - vo.cur[c]) * (1.0f / kCtrlRate);
        }
        first = false;
    }

    // Walks are defined per sample; at control rate we step them kCtrlRate samples.
    static float advance(detail::SmoothRandom& w) {
        float v = 0.0f;
        for (int i = 0; i < kCtrlRate; ++i) v = w.next();
        return v;
    }

    inline void processSample(float in, float& outL, float& outR) {
        line.push(in);
        float l = 0.0f, r = 0.0f;
        for (int v = 0; v < kMaxGuitars; ++v) {
            Voice& vo = voice[v];
            for (int c = 0; c < kCh; ++c) vo.cur[c] += vo.step[c];
            if (vo.cur[GL] == 0.0f && vo.cur[GR] == 0.0f) continue;
            float y;
            if (v == 0) {
                y = in;
            } else {
                y = line.read(vo.cur[DELAY]);
                vo.lp1 += vo.cur[LPC] * (y - vo.lp1);   // lowpass
                vo.lp2 += vo.cur[HPC] * (vo.lp1 - vo.lp2);  // low part to subtract
                y = vo.lp1 - vo.lp2;                    // highpass of the lowpassed signal
            }
            l += vo.cur[GL] * y;
            r += vo.cur[GR] * y;
        }
        outL = l;
        outR = r;
    }

    float sampleRate = 48000.0f;
    Params t, sm;
    bool first = true;
    float smoothCoef = 0.05f;
    int ctrlCount = 0;
    detail::DelayLine line;
    Voice voice[kMaxGuitars];
};

}  // namespace dbl
