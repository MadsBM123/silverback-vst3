#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include "Silverback.h"

class SilverbackProcessor : public juce::AudioProcessor {
public:
    SilverbackProcessor();
    ~SilverbackProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Silverback"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // cabinet impulse response (message thread)
    void loadIR(const juce::File& file);
    juce::String getIRName() const;
    bool hasIR() const { return conv.getCurrentIRSize() > 0; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    sb::Params readParams(bool& useIR) const;
    static int oversampleFor(int qualityIndex);

    sb::Amp amp;
    juce::dsp::Convolution conv;
    std::vector<float> mono;
    int lastQuality = -1;
    juce::String irPath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SilverbackProcessor)
};
