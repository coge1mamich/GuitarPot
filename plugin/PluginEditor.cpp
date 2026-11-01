#include "plugin/PluginEditor.h"

#include "circuit/Network.h"
#include "plugin/PluginProcessor.h"

namespace potlab {

using namespace gui;

namespace {

// Pickguard outline: corner radii TL 18, TR 90, BR 18, BL 18 (CSS "18px 90px 18px 18px").
juce::Path guardPath(juce::Rectangle<float> r) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float tl = 18.0f, tr = 90.0f, br = 18.0f, bl = 18.0f;
    juce::Path p;
    p.startNewSubPath(r.getX() + tl, r.getY());
    p.lineTo(r.getRight() - tr, r.getY());
    p.addCentredArc(r.getRight() - tr, r.getY() + tr, tr, tr, 0.0f, 0.0f, pi * 0.5f, false);
    p.lineTo(r.getRight(), r.getBottom() - br);
    p.addCentredArc(r.getRight() - br, r.getBottom() - br, br, br, 0.0f, pi * 0.5f, pi, false);
    p.lineTo(r.getX() + bl, r.getBottom());
    p.addCentredArc(r.getX() + bl, r.getBottom() - bl, bl, bl, 0.0f, pi, pi * 1.5f, false);
    p.lineTo(r.getX(), r.getY() + tl);
    p.addCentredArc(r.getX() + tl, r.getY() + tl, tl, tl, 0.0f, pi * 1.5f, pi * 2.0f, false);
    p.closeSubPath();
    return p;
}

void paintScrew(juce::Graphics& g, juce::Point<float> centre) {
    const auto r = juce::Rectangle<float>(9.0f, 9.0f).withCentre(centre);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff4f0e6), r.getX() + 3.6f, r.getY() + 3.1f,
                                           juce::Colour(0xff8a857b), r.getX() + 3.6f + 6.3f, r.getY() + 3.1f, true));
    g.fillEllipse(r);
    g.setColour(juce::Colour(0xff444444));
    g.fillRect(r.getX() + 1.0f, r.getY() + 4.0f, r.getWidth() - 2.0f, 1.0f);
}

// Static background (body, wood grain, pickguard, screws, brand). Cached to an image so the
// 30 Hz meter repaints above it do not regenerate the grain.
struct Backdrop : public juce::Component {
    Backdrop() {
        setInterceptsMouseClicks(false, false);
        setBufferedToImage(true);
    }

    void paint(juce::Graphics& g) override {
        const auto bounds = getLocalBounds().toFloat();
        juce::Path clip;
        clip.addRoundedRectangle(bounds, 10.0f);
        g.reduceClipRegion(clip);

        // Body: 170deg gradient (TV yellow) + wood grain.
        const float w = bounds.getWidth(), h = bounds.getHeight();
        const float ang = juce::degreesToRadians(170.0f);
        const juce::Point<float> dir(std::sin(ang), -std::cos(ang));
        const float len = std::abs(w * std::sin(ang)) + std::abs(h * std::cos(ang));
        const auto c = bounds.getCentre();
        juce::ColourGradient body(theme::bodyTop, c - dir * (len * 0.5f), theme::bodyBottom, c + dir * (len * 0.5f), false);
        body.addColour(0.45, theme::bodyMid);
        g.setGradientFill(body);
        g.fillRect(bounds);
        paintWoodGrain(g, bounds, 0x7157u);

        // Pickguard.
        const auto guard = PotLabEditor::kGuardRegion.toFloat();
        const juce::Path gp = guardPath(guard);
        juce::DropShadow(juce::Colour(0x88000000), 16, { 0, 6 }).drawForPath(g, gp);
        const float a = juce::degreesToRadians(160.0f);
        const juce::Point<float> gd(std::sin(a), -std::cos(a));
        const float gl = std::abs(guard.getWidth() * std::sin(a)) + std::abs(guard.getHeight() * std::cos(a));
        g.setGradientFill(juce::ColourGradient(theme::guardTop, guard.getCentre() - gd * (gl * 0.5f), theme::guardBottom,
                                               guard.getCentre() + gd * (gl * 0.5f), false));
        g.fillPath(gp);
        // Bevel: 3px edge ring plus a 1px black line just inside it.
        {
            juce::Graphics::ScopedSaveState s(g);
            g.reduceClipRegion(gp);
            g.setColour(theme::guardEdge);
            g.strokePath(gp, juce::PathStrokeType(6.0f));
            g.setColour(juce::Colours::black);
            juce::Path inner = guardPath(guard.reduced(3.0f));
            g.strokePath(inner, juce::PathStrokeType(1.0f));
            g.setColour(juce::Colour(0x14ffffff));
            g.strokePath(guardPath(guard.reduced(1.5f)), juce::PathStrokeType(0.8f));
        }
        for (auto p : { juce::Point<float>(guard.getX() + 14 + 4.5f, guard.getBottom() - 14 - 4.5f),
                        juce::Point<float>(guard.getRight() - 70 - 4.5f, guard.getY() + 14 + 4.5f),
                        juce::Point<float>(guard.getRight() - 16 - 4.5f, guard.getBottom() - 14 - 4.5f),
                        juce::Point<float>(guard.getX() + guard.getWidth() * 0.46f + 4.5f, guard.getBottom() - 12 - 4.5f) })
            paintScrew(g, p);

        g.setColour(theme::brand);
        g.setFont(PotLabLookAndFeel::serifFont(15.0f, juce::Font::italic).withExtraKerningFactor(0.04f));
        g.drawText("Pot Lab", juce::Rectangle<int>(86 + 24, 14 + 12, 140, 22), juce::Justification::centredLeft, false);

        // Placeholder panel (tabs); the graph panel paints itself.
        for (auto r : { PotLabEditor::kTabsRegion }) {
            g.setColour(theme::panel);
            g.fillRoundedRectangle(r.toFloat(), 8.0f);
            g.setColour(theme::panelLine);
            g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 8.0f, 1.0f);
        }
    }
};

}  // namespace

// The drawing surface and parent of all widgets. Always base-sized (900 x 440); the editor
// applies one uniform scale transform to it, so painting is vector-crisp at any size.
struct PotLabEditor::Canvas : public juce::Component {
    Canvas() { addAndMakeVisible(backdrop_); }
    void resized() override { backdrop_.setBounds(getLocalBounds()); }

private:
    Backdrop backdrop_;
};

PotLabEditor::PotLabEditor(PotLabProcessor& p)
    : juce::AudioProcessorEditor(p),
      canvas_(std::make_unique<Canvas>()),
      selector_(*p.apvts.getParameter(ids::position)),
      volumeAttachment_(p.apvts, ids::volume, volume_),
      toneAttachment_(p.apvts, ids::tone, tone_),
      positionWatch_(*p.apvts.getParameter(ids::position), [this](float v) { position_ = juce::roundToInt(v); updateToneDimming(); }),
      wiringWatch_(*p.apvts.getParameter(ids::toneWiring), [this](float v) { wiring_ = juce::roundToInt(v); updateToneDimming(); }),
      graph_(p),
      tabs_(p.apvts),
      inStrip_("IN", *p.apvts.getParameter(ids::inGain), p.inMeter),
      outStrip_("OUT", *p.apvts.getParameter(ids::outGain), p.outMeter) {
    setLookAndFeel(&lookAndFeel_);
    addAndMakeVisible(*canvas_);
    for (juce::Component* c : { static_cast<juce::Component*>(&selector_), static_cast<juce::Component*>(&volume_),
                                static_cast<juce::Component*>(&tone_) })
        canvas_->addAndMakeVisible(c);
    positionWatch_.sendInitialUpdate();
    wiringWatch_.sendInitialUpdate();

    canvas_->addAndMakeVisible(graph_);
    graph_.setBounds(kGraphRegion);
    canvas_->addAndMakeVisible(tabs_);
    tabs_.setBounds(kTabsRegion);
    canvas_->addAndMakeVisible(inStrip_);
    inStrip_.setBounds(kInStrip);
    canvas_->addAndMakeVisible(outStrip_);
    outStrip_.setBounds(kOutStrip);

    // Guard interior layout: three items, "space-around" with 40 px side padding (mockup).
    const float widths[3] = { static_cast<float>(gui::PositionSelector::kSlotWidth), 82, 82 };
    const float inner = static_cast<float>(kGuardRegion.getWidth()) - 80.0f;
    const float free = inner - (widths[0] + widths[1] + widths[2]);
    float x = static_cast<float>(kGuardRegion.getX()) + 40.0f + free / 6.0f;
    constexpr int kKnobBlockW = 110;
    const int kKnobBlockH = 82 + static_cast<int>(gui::PotLabLookAndFeel::kCaptionHeight);
    const int cy = kGuardRegion.getCentreY();
    selector_.setBounds(juce::roundToInt(x) - (gui::PositionSelector::kWidth - gui::PositionSelector::kSlotWidth) / 2, cy - gui::PositionSelector::kHeight / 2, gui::PositionSelector::kWidth,
                        gui::PositionSelector::kHeight);
    x += widths[0] + free / 3.0f;
    for (auto* k : { &volume_, &tone_ }) {
        // 82 px knob, centred in a wider block so the "MASTER TONE" caption is not clipped.
        k->setBounds(juce::roundToInt(x) - (kKnobBlockW - 82) / 2, cy - kKnobBlockH / 2, kKnobBlockW, kKnobBlockH);
        x += 82.0f + free / 3.0f;
    }

    setResizable(true, false);   // host/window border resizes; no JUCE corner hatch over the OUT strip
    setResizeLimits(675, 330, 1800, 880);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(kBaseWidth) / kBaseHeight);
    setSize(kBaseWidth, kBaseHeight);
}

PotLabEditor::~PotLabEditor() { setLookAndFeel(nullptr); }

void PotLabEditor::updateToneDimming() {
    const auto tones = circuit::activeTones(position_, static_cast<circuit::ToneWiring>(wiring_));
    tone_.setAlpha(tones.tone1 || tones.tone2 ? 1.0f : 0.4f);
}

void PotLabEditor::resized() {
    const float scale = static_cast<float>(getWidth()) / static_cast<float>(kBaseWidth);
    canvas_->setTransform(juce::AffineTransform());
    canvas_->setBounds(0, 0, kBaseWidth, kBaseHeight);
    canvas_->setTransform(juce::AffineTransform::scale(scale));
}

}  // namespace potlab
