#include "PluginEditor.h"
#include <BinaryData.h>

namespace {
constexpr float kArtW = 1774.0f, kArtH = 887.0f;
constexpr float kKnobBox = 210.0f;                       // knob component size in artwork pixels
constexpr float kRingDx = 3.0f, kRingRx = 79.5f, kRingRy = 71.0f, kRingW = 14.0f;
const float kSweep = juce::degreesToRadians(130.0f);

struct KnobDef { const char* id; float cx, cy, textX, textY; int kind; };
// positions measured from the artwork (artwork pixels)
const KnobDef kDefs[] = {
    {"delay", 265.5f, 376.5f, 273.0f, 469.5f, 1},    {"timing", 577.5f, 376.5f, 581.0f, 469.5f, 0},
    {"pitch", 890.5f, 376.5f, 891.0f, 469.5f, 0},    {"tone", 1201.5f, 376.5f, 1201.0f, 469.5f, 0},
    {"dynamics", 1516.5f, 376.5f, 1512.0f, 469.5f, 0},
    {"width", 322.5f, 678.0f, 322.0f, 761.0f, 0},    {"level", 699.5f, 678.0f, 702.0f, 761.0f, 2},
    {"speed", 1078.5f, 678.0f, 1081.0f, 761.0f, 3},  {"mix", 1454.5f, 678.0f, 1454.0f, 761.0f, 0},
};
const juce::Rectangle<float> kGuitarsR(1403.0f, 109.0f, 292.0f, 60.0f);
}  // namespace

// ---------------------------------------------------------------------------------------------------------------
OverdubLnF::OverdubLnF() {
    cap = juce::ImageCache::getFromMemory(BinaryData::cap_png, BinaryData::cap_pngSize);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff17120f));
    setColour(juce::PopupMenu::textColourId, juce::Colour(0xfff0e8da));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xffc4690f));
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour(juce::ComboBox::textColourId, juce::Colour(0xfff3efe6));
    setColour(juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::arrowColourId, juce::Colours::transparentBlack);
}

void OverdubLnF::drawRotarySlider(juce::Graphics& g, int, int, int w, int, float pos, float, float, juce::Slider& s) {
    const float k = (float)w / kKnobBox;
    g.addTransform(juce::AffineTransform::scale(k));
    const float cx = kKnobBox * 0.5f, cy = kKnobBox * 0.5f;     // cap centre
    const float ang = -kSweep + pos * 2.0f * kSweep;
    const bool hot = s.isMouseOverOrDragging();
    const float rcx = cx + kRingDx, rcy = cy;

    // dark well behind the knob
    {
        juce::ColourGradient sh(juce::Colours::black.withAlpha(0.75f), cx, cy + 4, juce::Colours::transparentBlack, cx, cy + 92, true);
        sh.addColour(0.7, juce::Colours::black.withAlpha(0.6f));
        g.setGradientFill(sh);
        g.fillEllipse(cx - 92, cy - 88, 184, 184);
    }

    // track
    juce::Path track;
    track.addCentredArc(rcx, rcy, kRingRx, kRingRy, 0.0f, -kSweep, kSweep, true);
    const juce::PathStrokeType full(kRingW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour(juce::Colour(0xff333335));
    g.strokePath(track, full);
    g.setColour(juce::Colour(0xff1b1b1d));
    g.strokePath(track, juce::PathStrokeType(kRingW - 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc with glow
    if (pos > 0.003f) {
        juce::Path value;
        value.addCentredArc(rcx, rcy, kRingRx, kRingRy, 0.0f, -kSweep, ang, true);
        g.setColour(juce::Colour(0xffff8a00).withAlpha(hot ? 0.24f : 0.15f));
        g.strokePath(value, juce::PathStrokeType(kRingW + 12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xffff8a00).withAlpha(0.22f));
        g.strokePath(value, juce::PathStrokeType(kRingW + 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::ColourGradient gr(juce::Colour(0xffe97b00), rcx - 60, rcy + 50, juce::Colour(0xffffa71c), rcx + 30, rcy - 70, false);
        g.setGradientFill(gr);
        g.strokePath(value, full);
        g.setColour(juce::Colour(0xffffd28a).withAlpha(0.28f));
        g.strokePath(value, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // marker: pale radial pill at the end of the arc
    {
        const float mx = rcx + kRingRx * std::sin(ang), my = rcy - kRingRy * std::cos(ang);
        juce::Path pill;
        pill.addRoundedRectangle(-5.5f, -10.0f, 11.0f, 20.0f, 5.5f);
        const auto t = juce::AffineTransform::rotation(ang).translated(mx, my);
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillPath(pill, juce::AffineTransform::translation(0.0f, 1.5f).followedBy(t));
        g.setColour(juce::Colour(0xfff5f0e6));
        g.fillPath(pill, t);
    }

    // cap + skirt (fixed lighting) and a rotating pointer
    if (cap.isValid()) {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        const float sz = (float)cap.getWidth();
        g.drawImageTransformed(cap, juce::AffineTransform::translation(cx - sz * 0.5f, cy - sz * 0.5f), false);
    }
    {
        juce::Path p;
        p.addRoundedRectangle(-1.8f, -50.0f, 3.6f, 27.0f, 1.8f);
        const auto t = juce::AffineTransform::rotation(ang).translated(cx, cy);
        g.setColour(juce::Colour(0xfffff3dc).withAlpha(0.35f));
        g.fillPath(p, juce::AffineTransform::translation(1.4f, 0.8f).followedBy(t));
        g.setColour(juce::Colour(0xff0b0a09));
        g.fillPath(p, t);
    }
}

void OverdubLnF::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) {
    if (b.isMouseOver(true) || b.isPopupActive()) {
        g.setColour(juce::Colours::white.withAlpha(0.07f));
        g.fillRoundedRectangle(0.0f, 0.0f, (float)w, (float)h, 11.0f * scale);
    }
}
void OverdubLnF::positionComboBoxText(juce::ComboBox& b, juce::Label& l) {
    l.setBounds(juce::roundToInt(30.0f * scale), 0, b.getWidth() - juce::roundToInt(100.0f * scale), b.getHeight());
    l.setFont(getComboBoxFont(b));
    l.setJustificationType(juce::Justification::centredLeft);
}
juce::Font OverdubLnF::getComboBoxFont(juce::ComboBox&) { return juce::Font(juce::FontOptions(31.0f * scale)); }

// ---------------------------------------------------------------------------------------------------------------
juce::Rectangle<int> OverdubEditor::toWindow(float x, float y, float w, float h) const {
    const float k = lnf.scale;
    return juce::Rectangle<float>(x * k, y * k, w * k, h * k).toNearestInt();
}

OverdubEditor::OverdubEditor(OverdubProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    setLookAndFeel(&lnf);
    background = juce::ImageCache::getFromMemory(BinaryData::background_jpg, BinaryData::background_jpgSize);

    for (int i = 0; i < kNumKnobs; ++i) {
        auto& k = knobs[(size_t)i];
        const auto& d = kDefs[i];
        k.cx = d.cx; k.cy = d.cy; k.textX = d.textX; k.textY = d.textY; k.kind = d.kind;
        k.slider.setRotaryParameters(-kSweep, kSweep, true);
        k.slider.setMouseDragSensitivity(260);
        k.slider.setScrollWheelEnabled(true);
        k.slider.setPopupMenuEnabled(false);
        k.slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible(k.slider);
        k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, d.id, k.slider);
    }

    guitars.addItemList({"2 Guitars", "3 Guitars"}, 1);
    guitars.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(guitars);
    guitarsAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "guitars", guitars);

    constrainer.setFixedAspectRatio((double)kArtW / (double)kArtH);
    constrainer.setMinimumSize(600, 300);
    constrainer.setMaximumSize(1774, 887);
    setConstrainer(&constrainer);
    setResizable(true, true);
    setSize(1000, 500);
}

OverdubEditor::~OverdubEditor() { setLookAndFeel(nullptr); }

void OverdubEditor::resized() {
    const float k = (float)getWidth() / kArtW;
    lnf.scale = k;
    backgroundScaled = background.isValid()
        ? background.rescaled(getWidth(), getHeight(), juce::Graphics::highResamplingQuality) : juce::Image();
    for (auto& kn : knobs)
        kn.slider.setBounds(toWindow(kn.cx - kKnobBox * 0.5f, kn.cy - kKnobBox * 0.5f, kKnobBox, kKnobBox));
    guitars.setBounds(toWindow(kGuitarsR.getX(), kGuitarsR.getY(), kGuitarsR.getWidth(), kGuitarsR.getHeight()));
    guitars.resized();
    repaint();
}

void OverdubEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colours::black);
    if (backgroundScaled.isValid()) g.drawImageAt(backgroundScaled, 0, 0);
    const float k = lnf.scale;
    g.setColour(juce::Colour(0xfff5f1e8));
    g.setFont(juce::Font(juce::FontOptions(30.0f * k, juce::Font::bold)));
    const auto minus = juce::String(juce::CharPointer_UTF8("\xe2\x88\x92"));
    for (auto& kn : knobs) {
        const double v = kn.slider.getValue();
        juce::String t;
        switch (kn.kind) {
            case 1: t = (std::abs(v - std::round(v)) < 0.05 ? juce::String(juce::roundToInt(v)) : juce::String(v, 1)) + " ms"; break;
            case 2: t = (v < 0 ? minus : juce::String()) + juce::String(std::abs(v), 1) + " dB"; break;
            case 3: t = juce::String(v, 2) + juce::String(juce::CharPointer_UTF8("\xc3\x97")); break;
            default: t = juce::String(v, 2); break;
        }
        g.drawText(t, toWindow(kn.textX - 90.0f, kn.textY - 20.0f, 180.0f, 40.0f), juce::Justification::centred, false);
    }
}
