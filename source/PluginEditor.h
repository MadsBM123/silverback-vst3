#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"

class SilverbackEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit SilverbackEditor(SilverbackProcessor&);
    ~SilverbackEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Knob {
        juce::Slider slider{juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow};
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    static constexpr int kNumKnobs = 13;

    void timerCallback() override;
    void initKnob(Knob& k, const juce::String& paramId, const juce::String& name, bool tenScale);
    void initCombo(juce::ComboBox& box, juce::Label& label, const juce::String& text, const juce::StringArray& items);

    SilverbackProcessor& proc;
    std::array<Knob, kNumKnobs> knobs;
    juce::ComboBox channel, cab, quality;
    juce::Label channelLabel, cabLabel, qualityLabel, irLabel;
    juce::TextButton loadIr{"Load IR..."};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> channelAtt, cabAtt, qualityAtt;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SilverbackEditor)
};
