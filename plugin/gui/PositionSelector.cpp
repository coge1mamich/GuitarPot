#include "plugin/gui/PositionSelector.h"

#include <cmath>

#include <vector>

#include "plugin/gui/Oblique.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

namespace {
constexpr float kSlotW = 132.0f, kSlotH = 11.0f, kSlotY = 22.0f + PositionSelector::kHeadroom, kMarkPad = 9.0f;

// The Telecaster lever has three stops, left to right: front, mix, rear. Each stands for one of the
// five circuit positions (1 rear, 2 rear + centre, 5 front). There is no rear + front position, so
// MIX uses rear + centre, which is the same circuit while the centre and front pickups share values.
constexpr int kLeverPositions[3] = { 5, 2, 1 };
const char* const kLeverLabels[3] = { "FRONT", "MIX", "REAR" };
const char* const kMiniLabels[3] = { "NECK", "BOTH", "BRIDGE" };   // the Gretsch mini toggle: same stops again
const char* const kToggleLabels[3] = { "RHYTHM", "BOTH", "TREBLE" };   // the Les Paul toggle: same stops, same positions
const char* const kBladeLabels[5] = { "FRONT", "F+M", "MID", "M+R", "REAR" };   // left to right: positions 5, 4, 3, 2, 1
constexpr float kLeverPad = 26.0f;   // from the slot end to the outer stops

// The lever stop nearest to a circuit position (positions 3 and 4 have no stop of their own).
int leverStopFor(int position) {
    int best = 0;
    for (int i = 1; i < 3; ++i)
        if (std::abs(position - kLeverPositions[i]) < std::abs(position - kLeverPositions[best])) best = i;
    return best;
}

// Corner points of a rounded rectangle on the guard plane (half extents hw x hd, corner radius r).
std::vector<juce::Point<float>> roundedRectOutline(float hw, float hd, float r) {
    constexpr float pi = juce::MathConstants<float>::pi;
    std::vector<juce::Point<float>> pts;
    const juce::Point<float> corner[4] = { { hw - r, -hd + r }, { hw - r, hd - r }, { -hw + r, hd - r }, { -hw + r, -hd + r } };
    for (int c = 0; c < 4; ++c)
        for (int i = 0; i <= 6; ++i) {
            const float a = 0.5f * pi * (static_cast<float>(c) + static_cast<float>(i) / 6.0f);   // from 12 o'clock, clockwise
            pts.push_back({ corner[c].x + r * std::sin(a), corner[c].y - r * std::cos(a) });
        }
    return pts;
}

// A Les Paul toggle switch: a round plate with a hole and lettering (RHYTHM on the left, TREBLE on the right),
// a nut in the hole, and a chrome lever with a tip that leans left, upright or right with the stop. The plate
// is black with gold lettering and a glossy black tip, or (vintage) cream with orange lettering, a knurled
// nickel ring in the hole and an amber tip.
void paintToggle(juce::Graphics& g, juce::Point<float> pivot, int stop, bool vintage, bool lettering = true) {
    constexpr float pi = juce::MathConstants<float>::pi;
    constexpr float kSize = 1.2f;   // the toggle is drawn this much larger than its design size, about its hole
    juce::Graphics::ScopedSaveState scaled(g);
    g.addTransform(juce::AffineTransform::scale(kSize, kSize, pivot.x, pivot.y));
    const Oblique v(66.0f, pivot);
    constexpr float kRadius = 28.0f, kHole = 10.0f, kThickness = 2.6f;

    if (lettering) {   // the round plate with its hole and lettering; without it the lever stands on the guard
    juce::Path foot = v.circleAt(kRadius, 0.0f);
    juce::DropShadow(juce::Colour(0x99000000), 6, { 0, 3 }).drawForPath(g, foot);
    g.setColour(vintage ? juce::Colour(0xffcbbd98) : juce::Colour(0xff1b1b1c));
    g.fillPath(v.circleAt(kRadius, 0.0f));
    g.fillPath(v.circleAt(kRadius, 0.5f * kThickness));
    const auto face = v.circleAt(kRadius, kThickness);
    g.setGradientFill(juce::ColourGradient(vintage ? juce::Colour(0xfff6eed8) : juce::Colour(0xff3a3a3c), pivot.x - 0.6f * kRadius,
                                           pivot.y - 0.6f * kRadius * v.sinE - kThickness * v.cosE,
                                           vintage ? juce::Colour(0xffdccfae) : juce::Colour(0xff0a0a0a),
                                           pivot.x + kRadius, pivot.y + 0.9f * kRadius * v.sinE, true));
    g.fillPath(face);
    g.setColour(vintage ? juce::Colour(0x40000000) : juce::Colour(0x44ffffff));
    g.strokePath(face, juce::PathStrokeType(0.7f));
    g.setColour(vintage ? juce::Colour(0xff3a352b) : juce::Colour(0xff030303));
    g.fillPath(v.circleAt(kHole, kThickness));

    if (lettering) {   // Gold lettering, turned a quarter either way so it reads along the plate's sides.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(kThickness));
        g.setFont(vintage ? PotLabLookAndFeel::sansFont(7.6f, juce::Font::bold).withExtraKerningFactor(0.06f)
                          : PotLabLookAndFeel::serifFont(7.4f, juce::Font::bold).withExtraKerningFactor(0.02f));
        const struct { const char* text; float x, rotation; } words[] = { { "RHYTHM", -17.6f, -0.5f * pi },
                                                                       { "TREBLE", 17.6f, 0.5f * pi } };
        for (const auto& w : words) {
            juce::Graphics::ScopedSaveState word(g);
            g.addTransform(juce::AffineTransform::rotation(w.rotation, w.x, 0.0f));
            const auto area = juce::Rectangle<float>(36.0f, 11.0f).withCentre({ w.x, 0.0f });
            g.setColour(vintage ? juce::Colour(0x22000000) : juce::Colour(0xaa000000));
            g.drawText(w.text, area.translated(0.0f, 0.8f), juce::Justification::centred, false);
            g.setColour(vintage ? juce::Colour(0xffe39a2c) : juce::Colour(0xffd2ad55));
            g.drawText(w.text, area, juce::Justification::centred, false);
        }
    }

    } else {   // no plate (the Jazzmaster): a nickel ring seated in the guard with a bushing, as on the Gretsch toggle
        constexpr float kRing = 14.5f, kRingThickness = 2.4f;
        juce::Path foot = v.circleAt(kRing, 0.0f);
        juce::DropShadow(juce::Colour(0x99000000), 5, { 0, 2 }).drawForPath(g, foot);
        g.setColour(juce::Colour(0xff6d6e72));
        for (float z = 0.0f; z < kRingThickness; z += 0.5f) g.fillPath(v.circleAt(kRing, z));
        const auto top = v.circleAt(kRing, kRingThickness);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff6f6f7), pivot.x - 0.6f * kRing,
                                               pivot.y - 0.6f * kRing * v.sinE - kRingThickness * v.cosE, juce::Colour(0xff8d8e93),
                                               pivot.x + kRing, pivot.y + 0.9f * kRing * v.sinE, true));
        g.fillPath(top);
        g.setColour(juce::Colour(0xff55565a));
        g.strokePath(top, juce::PathStrokeType(0.7f));
        g.setColour(juce::Colour(0xff222326));   // the hole the bushing stands in
        g.fillPath(v.circleAt(8.4f, kRingThickness));
        const auto bushing = v.circleAt(5.8f, kRingThickness + 1.6f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff0f0f1), pivot.x - 3.8f, pivot.y - 3.8f * v.sinE,
                                               juce::Colour(0xff7c7d82), pivot.x + 5.0f, pivot.y + 3.8f * v.sinE, false));
        g.fillPath(bushing);
    }   // plate or ring

    if (vintage) {   // a dished nickel ring with a knurled edge, seated in the hole
        const float zRing = kThickness + 0.8f;
        const auto ring = v.circleAt(11.5f, zRing);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe9eaeb), pivot.x - 8.0f, pivot.y - 8.0f * v.sinE - zRing * v.cosE,
                                               juce::Colour(0xff7b7d82), pivot.x + 11.0f, pivot.y + 9.0f * v.sinE - zRing * v.cosE, true));
        g.fillPath(ring);
        g.setColour(juce::Colour(0xff4e5056));
        g.strokePath(ring, juce::PathStrokeType(0.7f));
        g.setColour(juce::Colour(0x70000000));
        for (int i = 0; i < 48; ++i) {
            const float a = 2.0f * pi * static_cast<float>(i) / 48.0f;
            g.drawLine({ v.project(Oblique::polar(11.5f, a), zRing), v.project(Oblique::polar(10.4f, a), zRing) }, 0.5f);
        }
        const auto dish = v.circleAt(7.8f, zRing - 0.5f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2e3034), pivot.x - 6.0f, pivot.y - 6.0f * v.sinE - zRing * v.cosE,
                                               juce::Colour(0xffb1b3b8), pivot.x + 7.0f, pivot.y + 6.0f * v.sinE - zRing * v.cosE, false));
        g.fillPath(dish);
    } else if (lettering) {
        const auto nut = juce::Rectangle<float>(17.0f, 10.5f).withCentre({ pivot.x, pivot.y - kThickness * v.cosE });
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff4f4f4), nut.getX(), nut.getY(), juce::Colour(0xff8d8d90),
                                               nut.getRight(), nut.getBottom(), false));
        g.fillEllipse(nut);
        g.setColour(juce::Colour(0xff55555a));
        g.drawEllipse(nut, 0.8f);
    }

    const float lean = juce::degreesToRadians(38.0f * static_cast<float>(stop - 1));
    const juce::Point<float> dir(std::sin(lean), -std::cos(lean));
    const auto shoulder = pivot + dir * 11.0f;
    g.setColour(juce::Colour(0xff6b6b70));
    g.drawLine({ pivot, shoulder }, 5.0f);
    g.setColour(juce::Colour(0xffe9e9ea));
    g.drawLine({ pivot, shoulder }, 3.0f);

    // The tip: a "bell" cap that narrows towards its base, with a domed top (dark brown, or amber for the vintage
    // plate), a soft sheen on its lit side and a thin glint.
    const juce::Point<float> side(-dir.y, dir.x);   // across the tip
    constexpr float kBase = 5.0f, kWide = 8.6f, kStem = 21.0f;   // half widths at the base and the widest part; length of the stem
    auto bell = [&](juce::Point<float> offset) {
        juce::Path p;
        constexpr int n = 14;
        auto at = [&](float u, float w) { return shoulder + offset + dir * u + side * w; };
        for (int i = 0; i <= n; ++i) {   // one side up the stem, then over the dome
            const float t = static_cast<float>(i) / n;
            const auto pt = at(kStem * t, -(kBase + (kWide - kBase) * std::pow(t, 0.85f)));
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        for (int i = 1; i <= 24; ++i) {
            const float a = pi * static_cast<float>(i) / 24.0f;
            p.lineTo(at(kStem + kWide * std::sin(a) * 0.95f, -kWide * std::cos(a)));
        }
        for (int i = n; i >= 0; --i) {
            const float t = static_cast<float>(i) / n;
            p.lineTo(at(kStem * t, kBase + (kWide - kBase) * std::pow(t, 0.85f)));
        }
        p.closeSubPath();
        return p;
    };
    g.setColour(vintage ? juce::Colour(0x55301204) : juce::Colour(0x66000000));
    g.fillPath(bell({ 1.0f, 2.0f }));
    const auto body = bell({ 0.0f, 0.0f });
    juce::ColourGradient fill(vintage ? juce::Colour(0xfff0b13c) : juce::Colour(0xff5a3a2e), (shoulder - side * kWide).x, (shoulder - side * kWide).y,
                              vintage ? juce::Colour(0xff9a5b0c) : juce::Colour(0xff150a07), (shoulder + side * kWide).x, (shoulder + side * kWide).y, false);
    fill.addColour(0.22, vintage ? juce::Colour(0xffe39a25) : juce::Colour(0xff3a2219));
    fill.addColour(0.55, vintage ? juce::Colour(0xffc67912) : juce::Colour(0xff22110c));
    g.setGradientFill(fill);
    g.fillPath(body);
    const auto glintA = shoulder - side * (kWide * 0.55f) + dir * (kStem + 1.5f);   // on the dome's lit shoulder
    g.setColour(juce::Colour(0x66ffffff));
    g.fillEllipse(juce::Rectangle<float>(4.0f, 2.6f).withCentre(glintA));
    g.setColour(juce::Colour(0x44ffffff));
    juce::Path edge;
    edge.startNewSubPath(shoulder - side * (kBase + 1.2f) + dir * 1.5f);
    edge.lineTo(shoulder - side * (kWide - 1.2f) + dir * (kStem - 0.5f));
    g.strokePath(edge, juce::PathStrokeType(1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// A Gretsch mini toggle: a small nickel nut seated in the body with a short chrome lever and a silver tip,
// leaning left, upright or right with the stop.
void paintMiniToggle(juce::Graphics& g, juce::Point<float> pivot, int stop) {
    constexpr float kSize = 1.6f;   // drawn this much larger than its design size, about the lever's base
    juce::Graphics::ScopedSaveState scaled(g);
    g.addTransform(juce::AffineTransform::scale(kSize, kSize, pivot.x, pivot.y));
    const Oblique v(66.0f, pivot);
    constexpr float kRing = 11.5f, kThickness = 2.0f;

    juce::Path foot = v.circleAt(kRing, 0.0f);
    juce::DropShadow(juce::Colour(0x99000000), 4, { 0, 2 }).drawForPath(g, foot);
    g.setColour(juce::Colour(0xff6d6e72));
    for (float z = 0.0f; z < kThickness; z += 0.5f) g.fillPath(v.circleAt(kRing, z));
    const auto top = v.circleAt(kRing, kThickness);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff6f6f7), pivot.x - 0.6f * kRing,
                                           pivot.y - 0.6f * kRing * v.sinE - kThickness * v.cosE, juce::Colour(0xff8d8e93),
                                           pivot.x + kRing, pivot.y + 0.9f * kRing * v.sinE, true));
    g.fillPath(top);
    g.setColour(juce::Colour(0xff55565a));
    g.strokePath(top, juce::PathStrokeType(0.6f));
    g.setColour(juce::Colour(0xff222326));   // the hole the bushing stands in
    g.fillPath(v.circleAt(6.6f, kThickness));
    const auto bushing = v.circleAt(4.6f, kThickness + 1.4f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff0f0f1), pivot.x - 3.0f, pivot.y - 3.0f * v.sinE,
                                           juce::Colour(0xff7c7d82), pivot.x + 4.0f, pivot.y + 3.0f * v.sinE, false));
    g.fillPath(bushing);

    const float lean = juce::degreesToRadians(36.0f * static_cast<float>(stop - 1));
    const juce::Point<float> dir(std::sin(lean), -std::cos(lean));
    const auto base = pivot + juce::Point<float>(0.0f, -(kThickness + 1.0f) * v.cosE);
    const auto shoulder = base + dir * 9.0f, tip = base + dir * 18.0f;
    auto stroke = [&](juce::Point<float> a, juce::Point<float> b, float width, juce::Colour colour) {
        juce::Path p;
        p.startNewSubPath(a);
        p.lineTo(b);
        g.setColour(colour);
        g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    stroke(base, shoulder, 3.4f, juce::Colour(0xff6b6b70));
    stroke(base, shoulder, 2.0f, juce::Colour(0xffe9e9ea));
    const juce::Point<float> side(-dir.y, dir.x);
    stroke(shoulder + juce::Point<float>(0.8f, 1.5f), tip + juce::Point<float>(0.8f, 1.5f), 8.4f, juce::Colour(0x55000000));
    stroke(shoulder, tip, 8.4f, juce::Colour(0xff86878d));
    stroke(shoulder - side * 0.8f, tip - side * 0.8f, 6.2f, juce::Colour(0xffd9dadd));
    stroke(shoulder - side * 2.0f, tip - side * 2.0f, 1.2f, juce::Colour(0xf0ffffff));
}

// The Telecaster switch tip seen obliquely: a black square flange with a glossy rectangular tip on it.
void paintLeverTip(juce::Graphics& g, juce::Point<float> axis) {
    const Oblique v(66.0f, axis);
    auto at = [&](const std::vector<juce::Point<float>>& outline, float z) {
        juce::Path p;
        bool first = true;
        for (auto pt : outline) {
            const auto s = v.project(pt, z);
            if (first) p.startNewSubPath(s); else p.lineTo(s);
            first = false;
        }
        p.closeSubPath();
        return p;
    };
    const auto flange = roundedRectOutline(15.0f, 15.0f, 3.5f);
    const auto tip = roundedRectOutline(8.5f, 11.5f, 4.0f);
    constexpr float kFlangeH = 2.5f, kTipH = 34.0f;

    {   // Shadow on the plate.
        juce::Path foot = at(flange, 0.0f);
        juce::DropShadow(juce::Colour(0xcc000000), 6, { 0, 3 }).drawForPath(g, foot);
    }
    for (float z = 0.0f; z <= kFlangeH; z += 0.5f) {
        g.setColour(juce::Colour(0xff09090a));
        g.fillPath(at(flange, z));
    }
    g.setColour(juce::Colour(0xff1a1a1d));
    g.fillPath(at(flange, kFlangeH));
    g.setColour(juce::Colour(0x66ffffff));
    g.strokePath(at(flange, kFlangeH), juce::PathStrokeType(0.6f));

    juce::ColourGradient side(juce::Colour(0xff17171a), axis.x - 8.5f, 0.0f, juce::Colour(0xff060607), axis.x + 8.5f, 0.0f, false);
    side.addColour(0.22, juce::Colour(0xff4a4a52));
    side.addColour(0.4, juce::Colour(0xff1b1b1f));
    g.setGradientFill(side);
    for (float z = kFlangeH; z <= kTipH; z += 0.5f) g.fillPath(at(tip, z));

    const auto top = at(tip, kTipH);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff34343a), axis.x - 6.0f, axis.y - kTipH * v.cosE - 6.0f,
                                           juce::Colour(0xff0a0a0b), axis.x + 6.0f, axis.y - kTipH * v.cosE + 8.0f, false));
    g.fillPath(top);
    g.setColour(juce::Colour(0x70ffffff));
    g.strokePath(at(roundedRectOutline(6.2f, 9.2f, 3.2f), kTipH), juce::PathStrokeType(0.6f));
    g.setColour(juce::Colour(0xff050506));
    g.strokePath(top, juce::PathStrokeType(0.7f));
}
}

void paintGretschMiniToggle(juce::Graphics& g, juce::Point<float> pivot, int stop) { paintMiniToggle(g, pivot, stop); }

PositionSelector::PositionSelector(juce::RangedAudioParameter& position)
    : param_(position), attachment_(position, [this](float v) {
          position_ = juce::jlimit(1, 5, juce::roundToInt(v));
          repaint();
      }) {
    position_ = juce::jlimit(1, 5, juce::roundToInt(param_.convertFrom0to1(param_.getValue())));
    attachment_.sendInitialUpdate();
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTitle("Recorded with");
}

float PositionSelector::markX(int i) const {
    const float left = (kDesignWidth - kSlotW) * 0.5f;
    return left + kMarkPad + static_cast<float>(i) * (kSlotW - 2.0f * kMarkPad) / 4.0f;
}

float PositionSelector::leverX(int stop) const {
    const float left = (kDesignWidth - kSlotW) * 0.5f;
    return left + kLeverPad + static_cast<float>(stop) * (kSlotW - 2.0f * kLeverPad) / 2.0f;
}

void PositionSelector::paint(juce::Graphics& g) {
    g.addTransform(juce::AffineTransform::scale(kSelectorScale));   // everything below is in design units
    const float left = (kDesignWidth - kSlotW) * 0.5f;
    const juce::Rectangle<float> slot(left, kSlotY, kSlotW, kSlotH);

    const Skin& skin = skinOf(*this);
    const bool toggle = skin.selector == SelectorStyle::toggle;
    const bool mini = skin.selector == SelectorStyle::miniToggle;
    const bool lever = skin.selector != SelectorStyle::slideTip;   // three stops
    const bool noSlot = toggle || mini;
    // The honey burst is dark where the selector sits now: its lettering goes cream.
    const juce::Colour labelInk = skin.vintageToggle ? juce::Colour(0xfff1e2bd) : skin.ink;
    const float labelDy = toggle ? 24.0f : (mini ? 12.0f : 0.0f);   // the toggle's plate takes the room the slot's labels would use
    if (!noSlot) {   // no guard to sit in: a small nickel plate holds the slot
        auto plate = slot.expanded(12.0f, 6.0f);
        if (skin.surface != Surface::bare) plate.setBottom(slot.getBottom() + 38.0f);   // the dark lettering sits on the plate too
        juce::Path shape;
        shape.addRoundedRectangle(plate, 7.0f);
        juce::DropShadow(juce::Colour(0x88000000), 6, { 0, 3 }).drawForPath(g, shape);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff1efe8), 0.0f, plate.getY(), juce::Colour(0xffa9a79f), 0.0f,
                                               plate.getBottom(), false));
        g.fillPath(shape);
        g.setColour(juce::Colour(0xff77756e));
        g.strokePath(shape, juce::PathStrokeType(1.0f));
        for (const float sx : { plate.getX() + 6.0f, plate.getRight() - 6.0f}) {
            const auto screw = juce::Rectangle<float>(5.0f, 5.0f).withCentre({ sx, slot.getCentreY() });
            g.setColour(juce::Colour(0xff8d8b84));
            g.fillEllipse(screw);
            g.setColour(juce::Colour(0xff55534e));
            g.drawLine(screw.getX() + 0.8f, screw.getCentreY(), screw.getRight() - 0.8f, screw.getCentreY(), 0.8f);
        }
    }
    if (!noSlot) {
        g.setColour(skin.guardEdge);
        g.fillRoundedRectangle(slot.expanded(1.0f), kSlotH * 0.5f + 1.0f);
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(slot, kSlotH * 0.5f);
        g.setColour(juce::Colour(0xff000000));
        g.drawHorizontalLine(static_cast<int>(slot.getY()) + 1, slot.getX() + 6, slot.getRight() - 6);
    }

    // Marks and numbers.
    if (lever) {
        const int active = leverStopFor(position_);
        for (int i = 0; i < 3; ++i) {
            g.setColour(i == active ? (skin.vintageToggle ? juce::Colour(0xffffb347) : skin.markOn) : labelInk);
            g.setFont(PotLabLookAndFeel::sansFont(10.0f, i == active ? juce::Font::bold : juce::Font::plain)
                          .withExtraKerningFactor(0.12f));
            g.drawText(toggle && skin.toggleLettering ? kToggleLabels[i] : (toggle ? kMiniLabels[i] : (mini ? kMiniLabels[i] : kLeverLabels[i])),
                       juce::Rectangle<float>(leverX(i) - 24.0f, slot.getBottom() + 9.0f + labelDy, 48.0f, 13.0f).toNearestInt(),
                       juce::Justification::centred, false);
        }
    }
    // The blade reads front to rear, like the other switches: the five stops are named, the two in-between ones
    // (both pickups) in short form.
    for (int i = 0; i < 5 && !lever; ++i) {
        const bool on = (5 - i) == position_;
        const bool half = (i % 2) == 1;
        g.setColour(on ? skin.markOn : skin.ink);
        g.setFont(PotLabLookAndFeel::sansFont(half ? 8.0f : 9.0f, on ? juce::Font::bold : juce::Font::plain)
                      .withExtraKerningFactor(half ? 0.04f : 0.08f));
        g.drawText(kBladeLabels[i],
                   juce::Rectangle<float>(markX(i) - 16.0f, slot.getBottom() + 9.0f, 32.0f, 13.0f).toNearestInt(),
                   juce::Justification::centred, false);
    }

    // What this selector is: not the pickup being played, but the one the DI was recorded with.
    g.setColour(labelInk.withAlpha(0.7f));
    g.setFont(PotLabLookAndFeel::sansFont(7.5f).withExtraKerningFactor(0.2f));
    g.drawText("RECORDED WITH",
               juce::Rectangle<float>(left, slot.getBottom() + 24.0f + labelDy, kSlotW, 10.0f).toNearestInt(),
               juce::Justification::centred, false);

    if (mini) {
        paintMiniToggle(g, { leverX(1), slot.getCentreY() + 4.0f }, leverStopFor(position_));
        return;
    }
    if (toggle) {
        paintToggle(g, { leverX(1), slot.getCentreY() + 4.0f }, leverStopFor(position_), skin.vintageToggle, skin.toggleLettering);
        return;
    }
    if (lever) {
        paintLeverTip(g, { leverX(leverStopFor(position_)), slot.getCentreY() });
        return;
    }

    // Cream selector tip over the active mark.
    const juce::Rectangle<float> tip(markX(5 - position_) - 11.0f, slot.getY() - 10.0f, 22.0f, 32.0f);
    juce::Path tipPath;
    tipPath.addRoundedRectangle(tip, 9.0f);
    juce::DropShadow(juce::Colour(0xaa000000), 5, { 0, 2 }).drawForPath(g, tipPath);
    g.setGradientFill(juce::ColourGradient(skin.selectorTipTop, 0.0f, tip.getY(), skin.selectorTipBottom, 0.0f,
                                           tip.getBottom(), false));
    g.fillPath(tipPath);
    g.setColour(juce::Colour(0x33000000));
    g.drawLine(tip.getCentreX(), tip.getY() + 8.0f, tip.getCentreX(), tip.getBottom() - 8.0f, 1.0f);
}

void PositionSelector::select(float mouseX) {
    mouseX /= kSelectorScale;
    if (skinOf(*this).selector != SelectorStyle::slideTip) {   // the lever and both toggles have three stops
        int stop = 0;
        for (int i = 1; i < 3; ++i)
            if (std::abs(mouseX - leverX(i)) < std::abs(mouseX - leverX(stop))) stop = i;
        attachment_.setValueAsPartOfGesture(static_cast<float>(kLeverPositions[stop]));
        return;
    }
    int best = 0;
    for (int i = 1; i < 5; ++i)
        if (std::abs(mouseX - markX(i)) < std::abs(mouseX - markX(best))) best = i;
    attachment_.setValueAsPartOfGesture(static_cast<float>(5 - best));
}

void PositionSelector::mouseDown(const juce::MouseEvent& e) {
    if (locked_) return;
    gesture_ = true;
    attachment_.beginGesture();
    select(e.position.x);
}
void PositionSelector::mouseDrag(const juce::MouseEvent& e) {
    if (gesture_) select(e.position.x);
}
void PositionSelector::mouseUp(const juce::MouseEvent&) {
    if (!gesture_) return;
    gesture_ = false;
    attachment_.endGesture();
}
void PositionSelector::mouseDoubleClick(const juce::MouseEvent&) {
    if (onDoubleClick) onDoubleClick();
}

}  // namespace potlab::gui
