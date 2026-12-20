#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace {
std::unique_ptr<juce::AudioParameterFloat> fparam(const char* id, const char* name, float def, float lo = 0.0f,
                                                  float hi = 1.0f, float step = 0.001f, const char* unit = "") {
    return std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id, 1}, name,
                                                       juce::NormalisableRange<float>(lo, hi, step), def,
                                                       juce::AudioParameterFloatAttributes().withLabel(unit));
}
}  // namespace

APVTS::ParameterLayout SilverbackProcessor::createLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"channel", 1}, "Channel",
                                                             juce::StringArray{"Clean", "Crunch", "Lead"}, 1));
    p.push_back(fparam("gain", "Gain", 0.55f));
    p.push_back(fparam("bass", "Bass", 0.5f));
    p.push_back(fparam("mid", "Mid", 0.65f));
    p.push_back(fparam("treble", "Treble", 0.6f));
    p.push_back(fparam("presence", "Presence", 0.5f));
    p.push_back(fparam("master", "Master", 0.5f));
    p.push_back(fparam("voice", "Voice", 0.35f));
    p.push_back(fparam("sag", "Sag", 0.5f));
    p.push_back(fparam("tight", "Tight", 0.3f));
    p.push_back(fparam("gate", "Gate", 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"cab", 1}, "Cabinet",
                                                             juce::StringArray{"Off", "Built-in", "IR"}, 1));
    p.push_back(fparam("cabbright", "Cab Bright", 0.5f));
    p.push_back(fparam("input", "Input", 0.0f, -24.0f, 24.0f, 0.1f, "dB"));
    p.push_back(fparam("output", "Output", 0.0f, -24.0f, 24.0f, 0.1f, "dB"));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"quality", 1}, "Quality",
                                                             juce::StringArray{"High (4x)", "Eco (2x)", "Draft (1x)"}, 0));
    return {p.begin(), p.end()};
}

SilverbackProcessor::SilverbackProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createLayout()) {}

bool SilverbackProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

int SilverbackProcessor::oversampleFor(int q) { return q == 0 ? 4 : (q == 1 ? 2 : 1); }

void SilverbackProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const int chunk = juce::jmax(samplesPerBlock, 4096);
    mono.assign(static_cast<size_t>(chunk), 0.0f);
    amp.prepare(sampleRate);
    lastQuality = static_cast<int>(apvts.getRawParameterValue("quality")->load() + 0.5f);
    sb::Params p;
    p.oversample = oversampleFor(lastQuality);
    amp.setParams(p);
    setLatencySamples(amp.latencySamples());

    juce::dsp::ProcessSpec spec{sampleRate, static_cast<juce::uint32>(chunk), 1};
    conv.prepare(spec);
    conv.reset();
}

sb::Params SilverbackProcessor::readParams(bool& useIR) const {
    auto v = [this](const char* id) { return static_cast<double>(apvts.getRawParameterValue(id)->load()); };
    sb::Params p;
    p.channel = static_cast<int>(v("channel") + 0.5);
    p.gain = v("gain");
    p.bass = v("bass");
    p.mid = v("mid");
    p.treble = v("treble");
    p.presence = v("presence");
    p.master = v("master");
    p.voice = v("voice");
    p.sag = v("sag");
    p.tight = v("tight");
    p.gate = v("gate");
    p.cabBright = v("cabbright");
    p.inputDb = v("input");
    p.outputDb = v("output");
    const int cab = static_cast<int>(v("cab") + 0.5);  // 0 off, 1 built-in, 2 IR
    useIR = (cab == 2) && hasIR();
    p.cabOn = (cab == 1) || (cab == 2 && !useIR);  // IR chosen but none loaded -> fall back to built-in
    p.oversample = oversampleFor(static_cast<int>(v("quality") + 0.5));
    return p;
}

void SilverbackProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;
    const int numIn = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();

    bool useIR = false;
    const sb::Params p = readParams(useIR);
    if (p.oversample != oversampleFor(lastQuality)) {
        lastQuality = p.oversample == 4 ? 0 : (p.oversample == 2 ? 1 : 2);
        amp.setParams(p);
        setLatencySamples(amp.latencySamples());
    }
    amp.setParams(p);

    const int chunk = static_cast<int>(mono.size());
    for (int start = 0; start < numSamples; start += chunk) {
        const int n = juce::jmin(chunk, numSamples - start);
        float* m = mono.data();
        if (numIn >= 2) {
            const float* a = buffer.getReadPointer(0) + start;
            const float* b = buffer.getReadPointer(1) + start;
            for (int i = 0; i < n; ++i) m[i] = 0.5f * (a[i] + b[i]);
        } else {
            const float* a = buffer.getReadPointer(0) + start;
            for (int i = 0; i < n; ++i) m[i] = a[i];
        }

        amp.process(m, m, n);

        if (useIR) {
            float* chans[1] = {m};
            juce::dsp::AudioBlock<float> block(chans, 1, static_cast<size_t>(n));
            juce::dsp::ProcessContextReplacing<float> ctx(block);
            conv.process(ctx);
        }

        float* l = buffer.getWritePointer(0) + start;
        float* r = buffer.getWritePointer(1) + start;
        for (int i = 0; i < n; ++i) {
            l[i] = m[i];
            r[i] = m[i];
        }
    }
}

void SilverbackProcessor::loadIR(const juce::File& file) {
    if (!file.existsAsFile()) return;
    conv.loadImpulseResponse(file, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::yes, 0,
                             juce::dsp::Convolution::Normalise::yes);
    irPath = file.getFullPathName();
    apvts.state.setProperty("irPath", irPath, nullptr);
}

juce::String SilverbackProcessor::getIRName() const {
    return irPath.isEmpty() ? juce::String() : juce::File(irPath).getFileName();
}

juce::AudioProcessorEditor* SilverbackProcessor::createEditor() { return new SilverbackEditor(*this); }

void SilverbackProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void SilverbackProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) {
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            const juce::String path = apvts.state.getProperty("irPath").toString();
            if (path.isNotEmpty()) loadIR(juce::File(path));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SilverbackProcessor(); }
