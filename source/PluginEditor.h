#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"

// Look & feel that draws the skinned knobs / menus on top of the artwork (all geometry is in artwork pixels).
class SilverbackLnF : public juce::LookAndFeel_V4 {
public:
    SilverbackLnF();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle,
                          juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override { return juce::Font(juce::FontOptions(17.0f)); }
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool hover, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override {}
    float scale = 0.5f;  // window pixels per artwork pixel

private:
    juce::Image cap;
};

class SilverbackEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit SilverbackEditor(SilverbackProcessor&);
    ~SilverbackEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Knob {
        juce::Slider slider{juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox};
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
        float cx = 0, cy = 0, textY = 0;
        bool dB = false;
    };
    static constexpr int kNumKnobs = 13;

    void timerCallback() override;
    juce::Rectangle<int> toWindow(float x, float y, float w, float h) const;

    SilverbackProcessor& proc;
    SilverbackLnF lnf;
    juce::Image background, backgroundScaled;
    std::array<Knob, kNumKnobs> knobs;
    juce::ComboBox channel, cab, quality;
    juce::TextButton loadIr;
    juce::String irText;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> channelAtt, cabAtt, qualityAtt;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SilverbackEditor)
};
