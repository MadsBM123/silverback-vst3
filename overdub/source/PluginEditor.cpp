#include "PluginEditor.h"

namespace {
const juce::Colour kBg(0xff16181d), kPanel(0xff20242b), kAccent(0xffe8a33d), kText(0xffd8dce3);
}

void OverdubEditor::addKnob(Knob& k, const juce::String& paramId, const juce::String& name) {
    k.slider.setColour(juce::Slider::rotarySliderFillColourId, kAccent);
    k.slider.setColour(juce::Slider::thumbColourId, kText);
    k.slider.setColour(juce::Slider::textBoxTextColourId, kText);
    k.slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
    addAndMakeVisible(k.slider);
    k.label.setText(name, juce::dontSendNotification);
    k.label.setJustificationType(juce::Justification::centred);
    k.label.setColour(juce::Label::textColourId, kText);
    k.label.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(k.label);
    k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, paramId, k.slider);
}

OverdubEditor::OverdubEditor(OverdubProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    guitarsLabel.setText("GUITARS", juce::dontSendNotification);
    guitarsLabel.setJustificationType(juce::Justification::centred);
    guitarsLabel.setColour(juce::Label::textColourId, kText);
    guitarsLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(guitarsLabel);
    guitars.addItemList({"2", "3"}, 1);
    addAndMakeVisible(guitars);
    guitarsAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "guitars", guitars);

    addKnob(delay, "delay", "DELAY");
    addKnob(timing, "timing", "TIMING");
    addKnob(pitch, "pitch", "PITCH");
    addKnob(tone, "tone", "TONE");
    addKnob(dynamics, "dynamics", "DYNAMICS");
    addKnob(width, "width", "WIDTH");
    addKnob(level, "level", "LEVEL");
    addKnob(speed, "speed", "SPEED");
    addKnob(mix, "mix", "MIX");
    setSize(640, 330);
}

void OverdubEditor::paint(juce::Graphics& g) {
    g.fillAll(kBg);
    g.setColour(kPanel);
    g.fillRoundedRectangle(getLocalBounds().reduced(10).toFloat(), 10.0f);
    g.setColour(kAccent);
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText("OVERDUB", 24, 16, 200, 28, juce::Justification::left);
    g.setColour(kText.withAlpha(0.55f));
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("makes one guitar sound like two or three", 24, 42, 320, 16, juce::Justification::left);
}

void OverdubEditor::resized() {
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(48);
    guitarsLabel.setBounds(getWidth() - 150, 16, 120, 16);
    guitars.setBounds(getWidth() - 150, 34, 120, 24);

    Knob* row1[] = {&delay, &timing, &pitch, &tone, &dynamics};
    Knob* row2[] = {&width, &level, &speed, &mix};
    auto place = [](juce::Rectangle<int> r, Knob** ks, int n) {
        const int w = r.getWidth() / n;
        for (int i = 0; i < n; ++i) {
            auto c = r.removeFromLeft(w);
            ks[i]->label.setBounds(c.removeFromTop(18));
            ks[i]->slider.setBounds(c);
        }
    };
    const int rowH = area.getHeight() / 2;
    place(area.removeFromTop(rowH), row1, 5);
    place(area.reduced(60, 0), row2, 4);
}
