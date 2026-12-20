#include "PluginEditor.h"
#include <BinaryData.h>

namespace {
constexpr float kArtW = 1774.0f, kArtH = 887.0f;
constexpr float kKnobBox = 132.0f;                 // knob component size in artwork pixels
constexpr float kRingCy = 8.0f, kRingRx = 50.5f, kRingRy = 43.5f, kRingW = 13.0f;
const float kSweep = juce::degreesToRadians(125.0f);

struct KnobDef { const char* id; int row, col; float textY; bool dB; };
// positions measured from the artwork (artwork pixels)
const float kColX[] = {296.0f, 493.0f, 690.0f, 887.0f, 1084.0f};
const float kRowCy[] = {422.5f, 581.5f, 736.5f};
const float kRowText[] = {484.0f, 641.0f, 796.0f};
const KnobDef kDefs[] = {
    {"gain", 0, 0, 0, false},     {"bass", 0, 1, 0, false},   {"mid", 0, 2, 0, false},
    {"treble", 0, 3, 0, false},   {"presence", 0, 4, 0, false},
    {"master", 1, 0, 0, false},   {"voice", 1, 1, 0, false},  {"sag", 1, 2, 0, false},
    {"tight", 1, 3, 0, false},    {"gate", 1, 4, 0, false},
    {"cabbright", 2, 0, 0, false}, {"input", 2, 1, 0, true},  {"output", 2, 2, 0, true},
};
// combo boxes / button (artwork pixels: x, y, w, h)
const juce::Rectangle<float> kChannelR(1222, 406, 180, 44), kQualityR(1431, 406, 184, 44),
    kCabR(1266, 564, 326, 44), kLoadR(1266, 634, 326, 44);
}  // namespace

// ---------------------------------------------------------------------------------------------------------------
SilverbackLnF::SilverbackLnF() {
    cap = juce::ImageCache::getFromMemory(BinaryData::cap_png, BinaryData::cap_pngSize);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff1a1a1c));
    setColour(juce::PopupMenu::textColourId, juce::Colour(0xffeae5da));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xffc4690f));
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour(juce::ComboBox::textColourId, juce::Colour(0xfff1ede4));
    setColour(juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::arrowColourId, juce::Colours::transparentBlack);
}

void SilverbackLnF::drawRotarySlider(juce::Graphics& g, int, int, int w, int h, float pos, float, float,
                                     juce::Slider& s) {
    const float k = (float)w / kKnobBox;
    g.addTransform(juce::AffineTransform::scale(k).translated(0, 0));
    const float cx = kKnobBox * 0.5f, cy = kKnobBox * 0.5f;
    const float ang = -kSweep + pos * 2.0f * kSweep;
    const bool hot = s.isMouseOverOrDragging();

    // soft shadow under the cap + dark bezel
    {
        juce::ColourGradient sh(juce::Colour(0xff000000).withAlpha(0.85f), cx, cy + 2, juce::Colours::transparentBlack,
                                cx, cy + 54, true);
        sh.addColour(0.72, juce::Colour(0xff000000).withAlpha(0.7f));
        g.setGradientFill(sh);
        g.fillEllipse(cx - 54, cy - 52, 108, 108);
    }

    // track
    juce::Path track, value;
    const float rcx = cx, rcy = cy + kRingCy;
    track.addCentredArc(rcx, rcy, kRingRx, kRingRy, 0.0f, -kSweep, kSweep, true);
    g.setColour(juce::Colour(0xff0a0a0b));
    g.strokePath(track, juce::PathStrokeType(kRingW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(0xffffffff).withAlpha(0.05f));
    g.strokePath(track, juce::PathStrokeType(kRingW + 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(0xff0a0a0b));
    g.strokePath(track, juce::PathStrokeType(kRingW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc with glow
    if (pos > 0.002f) {
        value.addCentredArc(rcx, rcy, kRingRx, kRingRy, 0.0f, -kSweep, ang, true);
        const juce::PathStrokeType pst(kRingW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour(juce::Colour(0xffff8a00).withAlpha(hot ? 0.22f : 0.14f));
        g.strokePath(value, juce::PathStrokeType(kRingW + 12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xffff8a00).withAlpha(0.22f));
        g.strokePath(value, juce::PathStrokeType(kRingW + 6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::ColourGradient gr(juce::Colour(0xffe2500a), rcx - 40, rcy + 30, juce::Colour(0xffffb02e), rcx, rcy - 48, false);
        g.setGradientFill(gr);
        g.strokePath(value, pst);
        g.setColour(juce::Colour(0xffffd48a).withAlpha(0.35f));
        g.strokePath(value, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // value marker (small pale pill at the end of the arc)
    {
        const float mx = rcx + kRingRx * std::sin(ang), my = rcy - kRingRy * std::cos(ang);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillEllipse(mx - 6.0f, my - 6.0f, 12.0f, 14.0f);
        g.setColour(juce::Colour(0xfff3efe4));
        g.fillEllipse(mx - 4.2f, my - 5.0f, 8.4f, 10.0f);
    }

    // cap (fixed lighting) + rotating pointer
    if (cap.isValid()) {
        const float sz = (float)cap.getWidth();
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImageTransformed(cap, juce::AffineTransform::translation(cx - sz * 0.5f, cy - sz * 0.5f), false);
    }
    {
        juce::Path p;
        p.addRoundedRectangle(-1.7f, -29.0f, 3.4f, 22.0f, 1.6f);
        const auto t = juce::AffineTransform::rotation(ang).translated(cx, cy);
        g.setColour(juce::Colour(0xfff6f2e8).withAlpha(0.22f));
        g.fillPath(p, juce::AffineTransform::translation(0.0f, 0.9f).followedBy(t));
        g.setColour(juce::Colour(0xff0e0e10));
        g.fillPath(p, t);
    }
}

void SilverbackLnF::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) {
    if (b.isMouseOver(true) || b.isPopupActive()) {
        g.setColour(juce::Colours::white.withAlpha(0.07f));
        g.fillRoundedRectangle(0.0f, 0.0f, (float)w, (float)h, 9.0f * scale);
    }
}
void SilverbackLnF::positionComboBoxText(juce::ComboBox& b, juce::Label& l) {
    l.setBounds(juce::roundToInt(14.0f * scale), 0, b.getWidth() - juce::roundToInt(60.0f * scale), b.getHeight());
    l.setFont(getComboBoxFont(b));
    l.setJustificationType(juce::Justification::centredLeft);
}
juce::Font SilverbackLnF::getComboBoxFont(juce::ComboBox&) { return juce::Font(juce::FontOptions(26.0f * scale)); }

void SilverbackLnF::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) {
    if (hover || down) {
        g.setColour(juce::Colours::white.withAlpha(down ? 0.14f : 0.07f));
        g.fillRoundedRectangle(b.getLocalBounds().toFloat(), 9.0f * scale);
    }
}

// ---------------------------------------------------------------------------------------------------------------
juce::Rectangle<int> SilverbackEditor::toWindow(float x, float y, float w, float h) const {
    const float k = lnf.scale;
    return juce::Rectangle<float>(x * k, y * k, w * k, h * k).toNearestInt();
}

SilverbackEditor::SilverbackEditor(SilverbackProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    setLookAndFeel(&lnf);
    background = juce::ImageCache::getFromMemory(BinaryData::background_jpg, BinaryData::background_jpgSize);

    for (int i = 0; i < kNumKnobs; ++i) {
        auto& k = knobs[(size_t)i];
        const auto& d = kDefs[i];
        k.cx = kColX[d.col];
        k.cy = kRowCy[d.row];
        k.textY = kRowText[d.row];
        k.dB = d.dB;
        k.slider.setRotaryParameters(-kSweep, kSweep, true);
        k.slider.setMouseDragSensitivity(260);
        k.slider.setScrollWheelEnabled(true);
        k.slider.setPopupMenuEnabled(false);
        k.slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible(k.slider);
        k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, d.id, k.slider);
    }
    knobs[6].slider.setTooltip("Voice: left = darker, thicker, more gain at low levels. Right = more headroom, tighter, brighter.");

    channel.addItemList({"Clean", "Crunch", "Lead"}, 1);
    cab.addItemList({"Off", "Built-in", "IR"}, 1);
    quality.addItemList({"High (4x)", "Eco (2x)", "Draft (1x)"}, 1);
    for (auto* c : {&channel, &cab, &quality}) {
        c->setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(*c);
    }
    channelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "channel", channel);
    cabAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "cab", cab);
    qualityAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "quality", quality);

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

    constrainer.setFixedAspectRatio((double)kArtW / (double)kArtH);
    constrainer.setMinimumSize(600, 300);
    constrainer.setMaximumSize(1774, 887);
    setConstrainer(&constrainer);
    setResizable(true, true);
    setSize(1000, 500);
    timerCallback();
    startTimerHz(4);
}

SilverbackEditor::~SilverbackEditor() { setLookAndFeel(nullptr); }

void SilverbackEditor::timerCallback() {
    const auto name = proc.getIRName();
    const juce::String t = name.isEmpty() ? juce::String("No IR loaded - built-in cab is used")
                                          : (proc.hasIR() ? name : name + "  (loading...)");
    if (t != irText) { irText = t; repaint(); }
}

void SilverbackEditor::resized() {
    const float k = (float)getWidth() / kArtW;
    lnf.scale = k;
    backgroundScaled = background.isValid()
        ? background.rescaled(getWidth(), getHeight(), juce::Graphics::highResamplingQuality) : juce::Image();
    for (auto& kn : knobs)
        kn.slider.setBounds(toWindow(kn.cx - kKnobBox * 0.5f, kn.cy - kKnobBox * 0.5f, kKnobBox, kKnobBox));
    channel.setBounds(toWindow(kChannelR.getX(), kChannelR.getY(), kChannelR.getWidth(), kChannelR.getHeight()));
    quality.setBounds(toWindow(kQualityR.getX(), kQualityR.getY(), kQualityR.getWidth(), kQualityR.getHeight()));
    cab.setBounds(toWindow(kCabR.getX(), kCabR.getY(), kCabR.getWidth(), kCabR.getHeight()));
    loadIr.setBounds(toWindow(kLoadR.getX(), kLoadR.getY(), kLoadR.getWidth(), kLoadR.getHeight()));
    for (auto* c : {&channel, &cab, &quality}) c->resized();
    repaint();
}

void SilverbackEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colours::black);
    if (backgroundScaled.isValid()) g.drawImageAt(backgroundScaled, 0, 0);
    const float k = lnf.scale;

    // value read-outs
    g.setColour(juce::Colour(0xfff0ece3));
    g.setFont(juce::Font(juce::FontOptions(25.0f * k)));
    for (auto& kn : knobs) {
        const double v = kn.slider.getValue();
        const auto txt = kn.dB ? juce::String(v, 1) + " dB" : juce::String(v, 3);
        g.drawText(txt, toWindow(kn.cx - 70.0f, kn.textY - 16.0f, 140.0f, 32.0f), juce::Justification::centred, false);
    }
    // loaded IR name under the Load IR button
    g.setColour(juce::Colour(0xffd9d3c6).withAlpha(0.75f));
    g.setFont(juce::Font(juce::FontOptions(19.0f * k)));
    g.drawText(irText, toWindow(kLoadR.getX(), kLoadR.getBottom() + 8.0f, kLoadR.getWidth(), 28.0f),
               juce::Justification::centred, true);
}
