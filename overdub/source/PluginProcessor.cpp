#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

// Defaults are the "loose" preset.
APVTS::ParameterLayout OverdubProcessor::createLayout() {
    using juce::NormalisableRange;
    using juce::ParameterID;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back(std::make_unique<juce::AudioParameterChoice>(ParameterID{"guitars", 1}, "Guitars",
                                                             juce::StringArray{"2", "3"}, 1));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(ParameterID{"delay", 1}, "Delay",
                                                            NormalisableRange<float>(8.0f, 45.0f, 0.1f), 24.0f,
                                                            juce::AudioParameterFloatAttributes().withLabel("ms")));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(ParameterID{"timing", 1}, "Timing",
                                                            NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.8f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(ParameterID{"pitch", 1}, "Pitch",
                                                            NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.8f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(ParameterID{"tone", 1}, "Tone",
                                                            NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.7f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(ParameterID{"dynamics", 1}, "Dynamics",
                                                            NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.6f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(ParameterID{"width", 1}, "Width",
                                                            NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(ParameterID{"level", 1}, "Level",
                                                            NormalisableRange<float>(-24.0f, 6.0f, 0.1f), -3.0f,
                                                            juce::AudioParameterFloatAttributes().withLabel("dB")));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(
        ParameterID{"speed", 1}, "Speed", NormalisableRange<float>(0.25f, 3.0f, 0.01f, 0.5f), 1.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(ParameterID{"mix", 1}, "Mix",
                                                            NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));
    return {p.begin(), p.end()};
}

OverdubProcessor::OverdubProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createLayout()) {}

bool OverdubProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void OverdubProcessor::prepareToPlay(double sampleRate, int) {
    doubler.prepare(static_cast<float>(sampleRate));
    monoIn.assign(kScratch, 0.0f);
    outL.assign(kScratch, 0.0f);
    outR.assign(kScratch, 0.0f);
}

dbl::Params OverdubProcessor::readParams() const {
    auto v = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    dbl::Params p;
    p.guitars = static_cast<int>(v("guitars") + 0.5f) == 0 ? 2 : 3;
    p.delayMs = v("delay");
    p.timing = v("timing");
    p.pitch = v("pitch");
    p.tone = v("tone");
    p.dynamics = v("dynamics");
    p.width = v("width");
    p.levelDb = v("level");
    p.speed = v("speed");
    p.mix = v("mix");
    return p;
}

void OverdubProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) return;

    doubler.setParams(readParams());

    for (int start = 0; start < numSamples; start += kScratch) {
        const int n = juce::jmin(kScratch, numSamples - start);
        // sum input channels to mono
        if (numIn >= 2) {
            const float* a = buffer.getReadPointer(0) + start;
            const float* b = buffer.getReadPointer(1) + start;
            for (int i = 0; i < n; ++i) monoIn[(size_t)i] = 0.5f * (a[i] + b[i]);
        } else {
            const float* a = buffer.getReadPointer(0) + start;
            for (int i = 0; i < n; ++i) monoIn[(size_t)i] = a[i];
        }
        doubler.process(monoIn.data(), outL.data(), outR.data(), n);
        float* l = buffer.getWritePointer(0) + start;
        float* r = buffer.getWritePointer(1) + start;
        for (int i = 0; i < n; ++i) {
            l[i] = outL[(size_t)i];
            r[i] = outR[(size_t)i];
        }
    }
}

juce::AudioProcessorEditor* OverdubProcessor::createEditor() { return new OverdubEditor(*this); }

void OverdubProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void OverdubProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OverdubProcessor(); }
