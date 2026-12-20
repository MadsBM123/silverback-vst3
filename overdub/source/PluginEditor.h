#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include "PluginProcessor.h"

class OverdubEditor : public juce::AudioProcessorEditor {
public:
    explicit OverdubEditor(OverdubProcessor&);
    ~OverdubEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Knob {
        juce::Slider slider{juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow};
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    void addKnob(Knob& k, const juce::String& paramId, const juce::String& name);

    OverdubProcessor& proc;
    Knob delay, timing, pitch, tone, dynamics, width, level, speed, mix;
    juce::Label guitarsLabel;
    juce::ComboBox guitars;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> guitarsAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OverdubEditor)
};
