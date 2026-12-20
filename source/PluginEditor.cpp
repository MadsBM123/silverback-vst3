#include "PluginEditor.h"

namespace {
const juce::Colour kBg(0xff14161a), kPanel(0xff1e2228), kAccent(0xffc9ccd3), kHot(0xffe8a33d), kText(0xffd8dce3);

struct KnobDef { const char* id; const char* name; bool tenScale; };
// order = layout order: row 1 (5), row 2 (5), row 3 (3)
const KnobDef kDefs[] = {
    {"gain", "GAIN", true},   {"bass", "BASS", true},     {"mid", "MID", true},       {"treble", "TREBLE", true},
    {"presence", "PRESENCE", true},
    {"master", "MASTER", true}, {"voice", "VOICE", true}, {"sag", "SAG", true},       {"tight", "TIGHT", true},
    {"gate", "GATE", true},
    {"cabbright", "CAB TONE", true}, {"input", "INPUT", false}, {"output", "OUTPUT", false},
};
}  // namespace

void SilverbackEditor::initKnob(Knob& k, const juce::String& paramId, const juce::String& name, bool tenScale) {
    k.slider.setColour(juce::Slider::rotarySliderFillColourId, kHot);
    k.slider.setColour(juce::Slider::rotarySliderOutlineColourId, kAccent.withAlpha(0.25f));
    k.slider.setColour(juce::Slider::thumbColourId, kText);
    k.slider.setColour(juce::Slider::textBoxTextColourId, kText);
    k.slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
    if (tenScale) {
        k.slider.textFromValueFunction = [](double v) { return juce::String(v * 10.0, 1); };
        k.slider.valueFromTextFunction = [](const juce::String& t) { return t.getDoubleValue() / 10.0; };
    } else {
        k.slider.setTextValueSuffix(" dB");
    }
    addAndMakeVisible(k.slider);
    k.label.setText(name, juce::dontSendNotification);
    k.label.setJustificationType(juce::Justification::centred);
    k.label.setColour(juce::Label::textColourId, kText);
    k.label.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(k.label);
    k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, paramId, k.slider);
}

void SilverbackEditor::initCombo(juce::ComboBox& box, juce::Label& label, const juce::String& text,
                                 const juce::StringArray& items) {
    label.setText(text, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, kText);
    label.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(label);
    box.addItemList(items, 1);
    addAndMakeVisible(box);
}

SilverbackEditor::SilverbackEditor(SilverbackProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    for (int i = 0; i < kNumKnobs; ++i) initKnob(knobs[(size_t)i], kDefs[i].id, kDefs[i].name, kDefs[i].tenScale);
    knobs[6].slider.setTooltip("Voice: left = darker, thicker, more gain at low levels. Right = more headroom, tighter, brighter.");

    initCombo(channel, channelLabel, "CHANNEL", {"Clean", "Crunch", "Lead"});
    initCombo(cab, cabLabel, "CABINET", {"Off", "Built-in", "IR"});
    initCombo(quality, qualityLabel, "QUALITY", {"High (4x)", "Eco (2x)", "Draft (1x)"});
    channelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "channel", channel);
    cabAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "cab", cab);
    qualityAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "quality", quality);

    irLabel.setColour(juce::Label::textColourId, kText.withAlpha(0.7f));
    irLabel.setFont(juce::FontOptions(12.0f));
    irLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(irLabel);
    addAndMakeVisible(loadIr);
    loadIr.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Load a cabinet impulse response", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this](const juce::FileChooser& fc) {
                                 const auto f = fc.getResult();
                                 if (f.existsAsFile()) {
                                     proc.loadIR(f);
                                     if (auto* prm = proc.apvts.getParameter("cab")) prm->setValueNotifyingHost(prm->convertTo0to1(2.0f));
                                 }
                             });
    };
    timerCallback();
    startTimerHz(4);
    setSize(700, 560);
}

void SilverbackEditor::timerCallback() {
    const auto name = proc.getIRName();
    irLabel.setText(name.isEmpty() ? "No IR loaded (built-in cab is used)" : (proc.hasIR() ? name : name + "  (loading...)"),
                    juce::dontSendNotification);
}

void SilverbackEditor::paint(juce::Graphics& g) {
    g.fillAll(kBg);
    g.setColour(kPanel);
    g.fillRoundedRectangle(getLocalBounds().reduced(10).toFloat(), 10.0f);
    g.setColour(kAccent);
    g.setFont(juce::FontOptions(26.0f, juce::Font::bold));
    g.drawText("SILVERBACK", 26, 16, 260, 32, juce::Justification::left);
    g.setColour(kText.withAlpha(0.55f));
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("british hybrid head", 28, 46, 260, 16, juce::Justification::left);
}

void SilverbackEditor::resized() {
    auto area = getLocalBounds().reduced(24);
    area.removeFromTop(50);

    channelLabel.setBounds(getWidth() - 360, 14, 100, 16);
    channel.setBounds(getWidth() - 360, 32, 100, 26);
    qualityLabel.setBounds(getWidth() - 245, 14, 100, 16);
    quality.setBounds(getWidth() - 245, 32, 100, 26);

    const int rowH = 130;
    auto place = [&](juce::Rectangle<int> r, int first, int count) {
        const int w = r.getWidth() / count;
        for (int i = 0; i < count; ++i) {
            auto c = r.removeFromLeft(w);
            auto& k = knobs[(size_t)(first + i)];
            k.label.setBounds(c.removeFromTop(18));
            k.slider.setBounds(c);
        }
    };
    place(area.removeFromTop(rowH), 0, 5);
    place(area.removeFromTop(rowH), 5, 5);
    auto row3 = area.removeFromTop(rowH);
    place(row3.removeFromLeft(row3.getWidth() * 3 / 5), 10, 3);

    auto right = row3.reduced(10, 12);
    cabLabel.setBounds(right.removeFromTop(16));
    cab.setBounds(right.removeFromTop(26));
    right.removeFromTop(8);
    loadIr.setBounds(right.removeFromTop(26));
    irLabel.setBounds(area.removeFromTop(24).withTrimmedLeft(4));
}
