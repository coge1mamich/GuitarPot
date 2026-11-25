#include "plugin/PluginEditor.h"
#include "plugin/gui/Tortoise.h"

#include "circuit/Network.h"
#include "plugin/PluginProcessor.h"

namespace potlab {

using namespace gui;

namespace {

// Mirrors a pull-up parameter onto its knob, which draws itself raised and marks its caption.
void showPulledUp(gui::PotKnob& knob, bool& flag, bool up) {
    flag = up;
    knob.getProperties().set(gui::PotKnob::kPulledUpProperty, up);
    knob.repaint();
}

// Pickguard outline: corner radii TL 18, TR 90, BR 18, BL 18 (CSS "18px 90px 18px 18px").
juce::Path guardPath(juce::Rectangle<float> r) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float tl = 18.0f, tr = 50.0f, br = 18.0f, bl = 18.0f;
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
        const Skin& skin = skinOf(*this);
        const auto bounds = getLocalBounds().toFloat();
        juce::Path clip;
        clip.addRoundedRectangle(bounds, 10.0f);
        g.reduceClipRegion(clip);
        const bool plate = skin.surface == Surface::controlPlate;
        const auto guard = plate ? PotLabEditor::kGuardRegion.toFloat().reduced(0.0f, 6.0f)
                                 : PotLabEditor::kGuardRegion.toFloat();
        const auto shape = [plate](juce::Rectangle<float> r) {
            if (!plate) return guardPath(r);
            juce::Path p;
            p.addRoundedRectangle(r, 30.0f);
            return p;
        };

        // Body: the skin's finish + wood grain.
        const float w = bounds.getWidth(), h = bounds.getHeight();
        const int last = skin.bodyCount - 1;
        if (skin.bodyRadial) {
            // Sunburst: a circle stretched to an ellipse, centred on the pickguard.
            const auto centre = guard.getCentre();
            juce::ColourGradient body(skin.bodyColour[0], centre, skin.bodyColour[last], centre.translated(560.0f, 0.0f),
                                      true);
            for (int i = 1; i < last; ++i) body.addColour(skin.bodyPos[i], skin.bodyColour[i]);
            g.setFillType(juce::FillType(body).transformed(juce::AffineTransform::scale(1.0f, 0.7f, centre.x, centre.y)));
        } else {
            const float ang = juce::degreesToRadians(170.0f);
            const juce::Point<float> dir(std::sin(ang), -std::cos(ang));
            const float len = std::abs(w * std::sin(ang)) + std::abs(h * std::cos(ang));
            const auto c = bounds.getCentre();
            juce::ColourGradient body(skin.bodyColour[0], c - dir * (len * 0.5f), skin.bodyColour[last],
                                      c + dir * (len * 0.5f), false);
            for (int i = 1; i < last; ++i) body.addColour(skin.bodyPos[i], skin.bodyColour[i]);
            g.setGradientFill(body);
        }
        g.fillRect(bounds);
        if (skin.grainStrength < 1.0f) g.beginTransparencyLayer(skin.grainStrength);
        paintWoodGrain(g, bounds, 0x7157u);
        if (skin.grainStrength < 1.0f) g.endTransparencyLayer();
        if (skin.flame > 0.0f) paintFlame(g, bounds, 0x5a31u, skin.flame);
        if (skin.binding.getAlpha() > 0) {   // cream binding along the edge, with a dark line either side of it
            g.setColour(juce::Colour(0x66000000));
            g.drawRoundedRectangle(bounds.reduced(2.5f), 8.0f, 1.0f);
            g.setColour(skin.binding);
            g.drawRoundedRectangle(bounds.reduced(5.5f), 6.0f, 3.2f);
            g.setColour(juce::Colour(0x55000000));
            g.drawRoundedRectangle(bounds.reduced(8.5f), 4.0f, 0.8f);
        }

        if (skin.surface != Surface::bare) {
            // Pickguard, or the control plate.
            const juce::Path gp = shape(guard);
            juce::DropShadow(juce::Colour(0x88000000), 16, { 0, 6 }).drawForPath(g, gp);
            const float a = juce::degreesToRadians(160.0f);
            const juce::Point<float> gd(std::sin(a), -std::cos(a));
            const float gl = std::abs(guard.getWidth() * std::sin(a)) + std::abs(guard.getHeight() * std::cos(a));
            g.setGradientFill(juce::ColourGradient(skin.guardTop, guard.getCentre() - gd * (gl * 0.5f), skin.guardBottom,
                                                   guard.getCentre() + gd * (gl * 0.5f), false));
            g.fillPath(gp);
            if (skin.tortoiseGuard) paintTortoiseshell(g, gp, guard, 0x7a11u);
            // Bevel: 3px edge ring plus a 1px black line just inside it.
            {
                juce::Graphics::ScopedSaveState s(g);
                g.reduceClipRegion(gp);
                g.setColour(skin.guardEdge);
                g.strokePath(gp, juce::PathStrokeType(6.0f));
                g.setColour(juce::Colours::black);
                juce::Path inner = shape(guard.reduced(3.0f));
                g.strokePath(inner, juce::PathStrokeType(1.0f));
                g.setColour(juce::Colour(0x14ffffff));
                g.strokePath(shape(guard.reduced(1.5f)), juce::PathStrokeType(0.8f));
                if (plate) {   // aged nickel: patina toward the rim, soft blotches, pits and a few fine scratches
                    const auto c = guard.getCentre();
                    juce::ColourGradient patina(juce::Colour(0x00000000), c, juce::Colour(0x7a2c2618),
                                                c.translated(guard.getWidth() * 0.56f, 0.0f), true);
                    patina.addColour(0.6, juce::Colour(0x00000000));
                    g.setFillType(juce::FillType(patina).transformed(
                        juce::AffineTransform::scale(1.0f, guard.getHeight() / guard.getWidth() * 1.15f, c.x, c.y)));
                    g.fillRect(guard);

                    juce::Random rng(0x91a7);
                    auto at = [&] { return juce::Point<float>(guard.getX() + rng.nextFloat() * guard.getWidth(),
                                                              guard.getY() + rng.nextFloat() * guard.getHeight()); };
                    for (int i = 0; i < 46; ++i) {   // soft blotches, warm and dark or pale
                        const auto p = at();
                        const float r = 14.0f + rng.nextFloat() * 46.0f;
                        const auto tint = rng.nextFloat() < 0.6f ? juce::Colour(0x185a4a2a) : juce::Colour(0x14ffffff);
                        g.setGradientFill(juce::ColourGradient(tint, p, tint.withAlpha(0.0f), p.translated(r, 0.0f), true));
                        g.fillEllipse(juce::Rectangle<float>(2.0f * r, 2.0f * r * 0.6f).withCentre(p));
                    }
                    for (int i = 0; i < 160; ++i) {   // pits
                        const auto p = at();
                        const float r = 0.35f + rng.nextFloat() * 0.8f;
                        g.setColour(rng.nextFloat() < 0.75f ? juce::Colour(0x30301f0c) : juce::Colour(0x28ffffff));
                        g.fillEllipse(juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(p));
                    }
                    for (int i = 0; i < 16; ++i) {   // fine scratches
                        const auto p = at();
                        const float len = 18.0f + rng.nextFloat() * 70.0f, a = juce::degreesToRadians(-35.0f + rng.nextFloat() * 70.0f);
                        g.setColour(rng.nextFloat() < 0.5f ? juce::Colour(0x2affffff) : juce::Colour(0x22000000));
                        g.drawLine({ p, p + juce::Point<float>(std::cos(a), std::sin(a)) * len }, 0.5f);
                    }

                    juce::Path band;   // a faint sheen
                    band.addQuadrilateral(guard.getX() + 120.0f, guard.getBottom(), guard.getX() + 330.0f, guard.getBottom(),
                                          guard.getX() + 600.0f, guard.getY(), guard.getX() + 460.0f, guard.getY());
                    g.setColour(juce::Colour(0x14ffffff));
                    g.fillPath(band);
                }
            }
            std::vector<juce::Point<float>> screws;
            if (plate)
                screws = { { guard.getX() + 13.0f, guard.getY() + 13.0f },
                           { guard.getX() + 13.0f, guard.getBottom() - 13.0f },
                           { guard.getRight() - 13.0f, guard.getBottom() - 13.0f } };   // (the top right one is the gear button)
            else
                screws = { { guard.getX() + 14 + 4.5f, guard.getBottom() - 14 - 4.5f },
                           { guard.getRight() - 16 - 4.5f, guard.getBottom() - 14 - 4.5f },
                           { guard.getX() + guard.getWidth() * 0.46f + 4.5f, guard.getBottom() - 12 - 4.5f } };
            for (auto p : screws) {
                paintScrew(g, p);
                if (plate) {   // a dark rim, so the screws do not vanish into the silver
                    g.setColour(juce::Colour(0x77000000));
                    g.drawEllipse(juce::Rectangle<float>(9.0f, 9.0f).withCentre(p), 0.8f);
                }
            }
        }

        // Placeholder panel (tabs); the graph panel paints itself.
        for (auto r : { PotLabEditor::kTabsRegion }) {
            g.setColour(theme::panel);
            g.fillRoundedRectangle(r.toFloat(), 8.0f);
            g.setColour(theme::panelLine);
            g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 8.0f, 1.0f);
        }
    }
};

// A straight cable, drawn flat: a straight 6.3 mm plug at each end, a break in between.
// Double-click bypasses the cable (it fades while bypassed).
struct CableArt : public juce::Component {
    std::function<void()> onDoubleClick;
    bool bypassed = false;

    CableArt() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    void setBypassed(bool b) { bypassed = b; setAlpha(b ? 0.3f : 1.0f); repaint(); }
    void mouseDoubleClick(const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }

    void paint(juce::Graphics& g) override {
        g.addTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / 200.0f));   // designed on 200 x 30
        constexpr float cy = 15.0f;
        const juce::Colour black(0xff131313), rib(0xff2c2c2e), red(0xffb3392a);
        // A 6.3 mm plug pointing right, ending at x = 198: ribbed strain relief, sleeve, nickel barrel with its
        // insulating ring, rounded tip. Drawn once and mirrored for the other end.
        auto plug = [&] {
            g.setColour(black);
            g.fillRoundedRectangle(134.0f, cy - 8.0f, 26.0f, 16.0f, 3.0f);
            g.setColour(rib);
            for (int i = 0; i < 5; ++i) g.fillRect(137.0f + 4.5f * static_cast<float>(i), cy - 7.0f, 2.2f, 14.0f);
            g.setColour(juce::Colour(0xff0a0a0a));
            g.fillRect(160.0f, cy - 6.0f, 8.0f, 12.0f);
            const juce::Rectangle<float> barrel(168.0f, cy - 4.8f, 24.0f, 9.6f);
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff7f7f5), 0.0f, barrel.getY(), juce::Colour(0xff777a7e), 0.0f, barrel.getBottom(), false));
            g.fillRect(barrel);
            g.setColour(red);
            g.fillRect(186.5f, cy - 4.8f, 2.4f, 9.6f);
            const juce::Rectangle<float> tip(192.0f, cy - 3.4f, 6.0f, 6.8f);
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff7f7f5), 0.0f, tip.getY(), juce::Colour(0xff777a7e), 0.0f, tip.getBottom(), false));
            g.fillRoundedRectangle(tip, 3.0f);
        };

        // The cable between them, with a gap for the break.
        for (const auto& seg : { juce::Line<float>(40.0f, cy, 94.0f, cy), juce::Line<float>(106.0f, cy, 160.0f, cy) }) {
            g.setColour(black);
            g.drawLine(seg, 5.0f);
            g.setColour(juce::Colour(0x40ffffff));
            g.drawLine(seg.getStartX(), seg.getStartY() - 1.3f, seg.getEndX(), seg.getEndY() - 1.3f, 0.9f);
        }
        g.setColour(juce::Colour(0xff2a7bd0));   // the break marks
        g.drawLine(95.0f, cy + 7.0f, 101.0f, cy - 7.0f, 1.5f);
        g.drawLine(99.0f, cy + 7.0f, 105.0f, cy - 7.0f, 1.5f);

        plug();
        {
            juce::Graphics::ScopedSaveState mirrored(g);
            g.addTransform(juce::AffineTransform::scale(-1.0f, 1.0f).translated(200.0f, 0.0f));
            plug();
        }
    }
};

// "< Skin name >" next to the brand mark; the arrows step to the previous / next skin.
struct SkinSwitcher : public juce::Component {
    std::function<void(int)> onStep;

    void paint(juce::Graphics& g) override {
        const Skin& skin = skinOf(*this);
        const float cy = static_cast<float>(getHeight()) * 0.5f, right = static_cast<float>(getWidth());
        juce::Path left, rightArrow;
        left.addTriangle(10.0f, cy - 4.0f, 10.0f, cy + 4.0f, 4.0f, cy);
        rightArrow.addTriangle(right - 10.0f, cy - 4.0f, right - 10.0f, cy + 4.0f, right - 4.0f, cy);
        // White lettering with a soft dark edge, so it reads on every body finish.
        // (the light TV yellow body takes plain black instead)
        const bool lightBody = &skin == &skinFor(SkinId::lpSpecialTvYellow);
        const juce::Colour ink = lightBody ? juce::Colour(0xff000000) : juce::Colour(0xfffaf6ea);
        const juce::Colour edge = lightBody ? juce::Colours::transparentBlack : juce::Colour(0xaa000000);
        const auto shadow = juce::AffineTransform::translation(0.0f, 1.0f);
        g.setColour(edge);
        g.fillPath(left, shadow);
        g.fillPath(rightArrow, shadow);
        g.setColour(ink);
        g.fillPath(left);
        g.fillPath(rightArrow);
        g.setFont(PotLabLookAndFeel::sansFont(10.0f).withExtraKerningFactor(0.1f));
        const juce::String text(skin.shortName != nullptr ? skin.shortName : skin.name);
        g.setColour(edge);
        g.drawFittedText(text, getLocalBounds().reduced(18, 0).translated(0, 1), juce::Justification::centred, 1, 1.0f);
        g.setColour(ink);
        g.drawFittedText(text, getLocalBounds().reduced(18, 0), juce::Justification::centred, 1, 1.0f);
    }

    void mouseUp(const juce::MouseEvent& e) override {
        if (!onStep || !getLocalBounds().contains(e.getPosition())) return;
        if (e.x < 28) onStep(-1);
        else if (e.x > getWidth() - 28) onStep(1);
    }

    void mouseMove(const juce::MouseEvent& e) override {
        const bool onArrow = e.x < 28 || e.x > getWidth() - 28;
        setMouseCursor(onArrow ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
};

}  // namespace

// The drawing surface and parent of all widgets. Always base-sized (900 x 440); the editor
// applies one uniform scale transform to it, so painting is vector-crisp at any size.
struct PotLabEditor::Canvas : public juce::Component {
    Canvas() {
        addAndMakeVisible(backdrop_);
        addAndMakeVisible(skinSwitcher);
        addAndMakeVisible(cable);
        updateHeader();
    }
    void resized() override { backdrop_.setBounds(getLocalBounds()); }
    void lookAndFeelChanged() override { updateHeader(); }

    // The skin name, centred over the guard, in the skin's header row.
    void updateHeader() { skinSwitcher.setBounds(PotLabEditor::kSelectorRegion.getCentreX() - 60, PotLabEditor::kSelectorRegion.getY() + 7, 120, 18); }

    SkinSwitcher skinSwitcher;
    CableArt cable;

private:
    Backdrop backdrop_;
};

PotLabEditor::PotLabEditor(PotLabProcessor& p)
    : juce::AudioProcessorEditor(p),
      processor_(p),
      apvts_(p.apvts),
      canvas_(std::make_unique<Canvas>()),
      selector_(*p.apvts.getParameter(ids::position)),
      volumeAttachment_(p.apvts, ids::volume, volume_),
      toneAttachment_(p.apvts, ids::tone, tone_),
      volumeUpWatch_(*p.apvts.getParameter(ids::volumeUp), [this](float v) { showPulledUp(volume_, volumeUp_, v > 0.5f); }),
      toneUpWatch_(*p.apvts.getParameter(ids::toneUp), [this](float v) { showPulledUp(tone_, toneUp_, v > 0.5f); }),
      potOnlyWatch_(*p.apvts.getParameter(ids::pickupMode), [this](float) { updateSelectorState(); }),
      guitarWatch_(*p.apvts.getParameter(ids::guitar), [this](float v) { applyGuitar(juce::roundToInt(v)); }),
      cableWatch_(*p.apvts.getParameter(ids::cableBypass), [this](float v) { canvas_->cable.setBypassed(v > 0.5f); }),
      circuitWatch_(*p.apvts.getParameter(ids::circuit), [this](float) { updateSelectorState(); }),
      toneSwitch_(*p.apvts.getParameter(ids::toneSwitch)),
      plate_(*p.apvts.getParameter(ids::circuit), *p.apvts.getParameter(ids::volume), *p.apvts.getParameter(ids::tone)),
      graph_(p),
      tabs_(p.apvts),
      inStrip_("IN", *p.apvts.getParameter(ids::inGain), p.inMeter),
      outStrip_("OUT", *p.apvts.getParameter(ids::outGain), p.outMeter) {
    lookAndFeel_.setSkin(static_cast<SkinId>(juce::jlimit(0, kNumSkins - 1, juce::roundToInt(p.apvts.getRawParameterValue(ids::guitar)->load()))));
    setLookAndFeel(&lookAndFeel_);
    addAndMakeVisible(*canvas_);
    tooltip_ = std::make_unique<gui::help::TooltipWindow>(this);
    setHelpTexts();
    canvas_->updateHeader();
    canvas_->skinSwitcher.onStep = [this](int delta) { stepSkin(delta); };
    canvas_->addChildComponent(toneSwitch_);
    canvas_->addChildComponent(plate_);
    for (juce::Component* c : { static_cast<juce::Component*>(&selector_), static_cast<juce::Component*>(&volume_),
                                static_cast<juce::Component*>(&tone_) })
        canvas_->addAndMakeVisible(c);
    selector_.onDoubleClick = [this] { potOnlyWatch_.setValueAsCompleteGesture(apvts_.getRawParameterValue(ids::pickupMode)->load() > 0.5f ? 0.0f : 1.0f); };
    volumeUpWatch_.sendInitialUpdate();
    toneUpWatch_.sendInitialUpdate();
    volume_.setParameter(p.apvts.getParameter(ids::volume));
    tone_.setParameter(p.apvts.getParameter(ids::tone));
    volume_.onDoubleClick = [this] { volumeUpWatch_.setValueAsCompleteGesture(volumeUp_ ? 0.0f : 1.0f); };
    tone_.onDoubleClick = [this] { toneUpWatch_.setValueAsCompleteGesture(toneUp_ ? 0.0f : 1.0f); };

    canvas_->addAndMakeVisible(graph_);
    graph_.setBounds(kGraphRegion);
    canvas_->addAndMakeVisible(gearButton_);
    gearButton_.setBounds(kGuardRegion.getRight() - 19 - 14, kGuardRegion.getY() + 22 - 14, 28, 28);   // a big screw holding the pickguard down, in its top right corner
    gearButton_.onClick = [this] { setGearVisible(true); };
    canvas_->addAndMakeVisible(tabs_);
    tabs_.setBounds(kTabsRegion);
    canvas_->addAndMakeVisible(inStrip_);
    inStrip_.setBounds(kInStrip);
    canvas_->addAndMakeVisible(outStrip_);
    outStrip_.setBounds(kOutStrip);

    // Guard interior: switch, volume, tone stacked in one column.
    const int kKnobBlockW = juce::roundToInt(110.0f * gui::kControlScale);
    const int kKnobBlockH = 122;
    // Tone knob block height keeps both knobs inside the guard region.
    const int cx = kGuardRegion.getCentreX();
    const int switchCy = kSelectorRegion.getY() + 97;   // centred in the region with the switcher above it
    canvas_->cable.setBounds(kGuardRegion.getCentreX() - 85, kGuardRegion.getBottom() - 54, 170, 25);   // bottom right, towards the OUT strip
    canvas_->cable.onDoubleClick = [this] { cableWatch_.setValueAsCompleteGesture(canvas_->cable.bypassed ? 0.0f : 1.0f); };
    cableWatch_.sendInitialUpdate();
    selector_.setBounds(kSelectorRegion.getCentreX() - gui::PositionSelector::kWidth / 2, switchCy - gui::PositionSelector::kHeight / 2,
                        gui::PositionSelector::kWidth, gui::PositionSelector::kHeight);
    const int knobTop = kGuardRegion.getY() + (kGuardRegion.getHeight() - 2 * kKnobBlockH - 8) / 2;
    volume_.setBounds(cx - kKnobBlockW / 2, knobTop, kKnobBlockW, kKnobBlockH);
    tone_.setBounds(cx - kKnobBlockW / 2, knobTop + kKnobBlockH + 8, kKnobBlockW, kKnobBlockH);
    gretschKnobShift_ = 34;   // the Gretsch lifts the knobs to make room for its tone switch below
    layoutTone();
    guitarWatch_.sendInitialUpdate();
    potOnlyWatch_.sendInitialUpdate();
    circuitWatch_.sendInitialUpdate();

    setResizable(true, false);   // host/window border resizes; no JUCE corner hatch over the OUT strip
    setResizeLimits(675, 330, 1800, 880);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(kBaseWidth) / kBaseHeight);
    setWantsKeyboardFocus(true);   // Cmd/Ctrl+Z (a host may still keep the key for itself)
    setSize(kBaseWidth, kBaseHeight);
}

// Hover help (Japanese) for the controls on the main screen; the rows, the graph, the strips and the gear screen set their own.
void PotLabEditor::setHelpTexts() {
    using gui::help::set;
    set(canvas_->skinSwitcher, "main.skin");
    set(selector_, "main.selector");
    set(volume_, "main.volume");
    set(tone_, "main.tone");
    set(toneSwitch_, "main.toneSwitch");
    set(plate_, "main.plate");
    set(canvas_->cable, "main.cable");
    set(gearButton_, "main.gear");
}

bool PotLabEditor::keyPressed(const juce::KeyPress& key) {
    const auto mods = key.getModifiers();
    if (!mods.isCommandDown() || (key.getKeyCode() != 'Z' && key.getKeyCode() != 'z')) return false;
    if (mods.isShiftDown()) processor_.history.redo(); else processor_.history.undo();
    return true;
}

PotLabEditor::~PotLabEditor() {
    tooltip_.reset();
    gearOverlay_.reset();
    setLookAndFeel(nullptr);
}

void PotLabEditor::stepSkin(int delta) {
    const int n = (static_cast<int>(lookAndFeel_.skinId()) + delta + kNumSkins) % kNumSkins;
    guitarWatch_.setValueAsCompleteGesture(static_cast<float>(n));
    processor_.skinSettings.sync();   // the new guitar brings its own settings; the old one keeps its edits
}

void PotLabEditor::setGearVisible(bool show) {
    if (!show) {
        gearOverlay_.reset();
        return;
    }
    if (gearOverlay_ != nullptr) return;
    gearOverlay_ = std::make_unique<gui::GearOverlay>(processor_, [this](int delta) { stepSkin(delta); },
                                                      [this] { juce::MessageManager::callAsync([safe = juce::Component::SafePointer<PotLabEditor>(this)] { if (safe != nullptr) safe->setGearVisible(false); }); });
    canvas_->addAndMakeVisible(*gearOverlay_);
    gearOverlay_->setBounds(0, 0, gui::kBaseWidth, gui::kBaseHeight);
}

// The guitar lives in a parameter, so it is saved with the project and follows a state restore.
void PotLabEditor::applyGuitar(int guitar) {
    const auto id = static_cast<SkinId>(juce::jlimit(0, kNumSkins - 1, guitar));
    const bool changed = id != lookAndFeel_.skinId();
    toneSwitch_.setVisible(guitar == circuit::kGretschGuitar);
    plate_.setVisible(guitar == circuit::kJazzmasterGuitar);
    updateSelectorState();
    layoutTone();
    if (!changed) return;
    lookAndFeel_.setSkin(id);
    sendLookAndFeelChange();
}

void PotLabEditor::updateSelectorState() {
    // Read the parameters themselves, not apvts' cached raw values: this runs from a parameter listener, and the cache can
    // still hold the value from before the change (the selector would then show the previous state).
    auto plain = [this](const char* id) {
        auto* param = apvts_.getParameter(id);
        return param->convertFrom0to1(param->getValue());
    };
    const bool potOnly = plain(ids::pickupMode) > 0.5f;
    const bool rhythm = juce::roundToInt(plain(ids::guitar)) == circuit::kJazzmasterGuitar
                        && plain(ids::circuit) > 0.5f;   // rhythm is the neck pickup only
    selector_.setAlpha(potOnly ? 0.25f : (rhythm ? 0.45f : 1.0f));
    selector_.setLocked(potOnly || rhythm);   // faded means out of play: it cannot be moved
}

// The Gretsch's tone switch sits under the tone knob; the knobs move up to make room, all on the guard's centre line.
void PotLabEditor::layoutTone() {
    const int kKnobBlockW = juce::roundToInt(110.0f * gui::kControlScale);
    const int kKnobBlockH = 122;
    const int cx = kGuardRegion.getCentreX();
    const int top = kGuardRegion.getY() + (kGuardRegion.getHeight() - 2 * kKnobBlockH - 8) / 2 - gretschKnobShift_;   // the same place on every skin
    volume_.setBounds(cx - kKnobBlockW / 2, top, kKnobBlockW, kKnobBlockH);
    tone_.setBounds(cx - kKnobBlockW / 2, top + kKnobBlockH + 8, kKnobBlockW, kKnobBlockH);
    constexpr int sw = 104, sh = 70;
    toneSwitch_.setBounds(cx - sw / 2, tone_.getBottom() - 4, sw, sh);
    plate_.setBounds(cx - gui::JazzmasterPlate::kWidth / 2, tone_.getBottom() + 6, gui::JazzmasterPlate::kWidth, gui::JazzmasterPlate::kHeight);
}

void PotLabEditor::resized() {
    const float sx = static_cast<float>(getWidth()) / static_cast<float>(kBaseWidth);
    const float sy = static_cast<float>(getHeight()) / static_cast<float>(kBaseHeight);
    const float scale = std::min(sx, sy);
    canvas_->setTransform(juce::AffineTransform());
    canvas_->setBounds(0, 0, kBaseWidth, kBaseHeight);
    canvas_->setTransform(juce::AffineTransform::scale(scale));
}

}  // namespace potlab
