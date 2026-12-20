#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"

// Draws the skinned knobs / dropdown on top of the artwork (all geometry is in artwork pixels).
class OverdubLnF : public juce::LookAndFeel_V4 {
public:
    OverdubLnF();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle,
                          juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override { return juce::Font(juce::FontOptions(17.0f)); }
    float scale = 0.5f;  // window pixels per artwork pixel

private:
    juce::Image cap;
};

class OverdubEditor : public juce::AudioProcessorEditor {
public:
    explicit OverdubEditor(OverdubProcessor&);
    ~OverdubEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Knob {
        juce::Slider slider{juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox};
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
        float cx = 0, cy = 0, textX = 0, textY = 0;
        int kind = 0;  // 0 = 2 decimals, 1 = ms, 2 = dB, 3 = x
    };
    static constexpr int kNumKnobs = 9;

    juce::Rectangle<int> toWindow(float x, float y, float w, float h) const;

    OverdubProcessor& proc;
    OverdubLnF lnf;
    juce::Image background, backgroundScaled;
    std::array<Knob, kNumKnobs> knobs;
    juce::ComboBox guitars;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> guitarsAttach;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OverdubEditor)
};
