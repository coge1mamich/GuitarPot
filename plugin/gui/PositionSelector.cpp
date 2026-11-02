#include "plugin/gui/PositionSelector.h"

#include <cmath>

#include <vector>

#include "plugin/gui/Oblique.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

namespace {
constexpr float kSlotW = 150.0f, kSlotH = 12.0f, kSlotY = 22.0f, kMarkPad = 9.0f;

// The Telecaster lever has three stops, left to right: front, mix, rear. Each stands for one of the
// five circuit positions (1 rear, 2 rear + centre, 5 front). There is no rear + front position, so
// MIX uses rear + centre, which is the same circuit while the centre and front pickups share values.
constexpr int kLeverPositions[3] = { 5, 2, 1 };
const char* const kLeverLabels[3] = { "FRONT", "MIX", "REAR" };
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

PositionSelector::PositionSelector(juce::RangedAudioParameter& position)
    : param_(position), attachment_(position, [this](float v) {
          position_ = juce::jlimit(1, 5, juce::roundToInt(v));
          repaint();
      }) {
    position_ = juce::jlimit(1, 5, juce::roundToInt(param_.convertFrom0to1(param_.getValue())));
    attachment_.sendInitialUpdate();
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTitle("Position");
}

float PositionSelector::markX(int i) const {
    const float left = (static_cast<float>(getWidth()) - kSlotW) * 0.5f;
    return left + kMarkPad + static_cast<float>(i) * (kSlotW - 2.0f * kMarkPad) / 4.0f;
}

float PositionSelector::leverX(int stop) const {
    const float left = (static_cast<float>(getWidth()) - kSlotW) * 0.5f;
    return left + kLeverPad + static_cast<float>(stop) * (kSlotW - 2.0f * kLeverPad) / 2.0f;
}

void PositionSelector::paint(juce::Graphics& g) {
    const float left = (static_cast<float>(getWidth()) - kSlotW) * 0.5f;
    const juce::Rectangle<float> slot(left, kSlotY, kSlotW, kSlotH);

    const Skin& skin = skinOf(*this);
    const bool lever = skin.selector == SelectorStyle::lever;
    if (skin.surface == Surface::bare) {   // no guard to sit in: a small nickel plate holds the slot
        const auto plate = slot.expanded(12.0f, 6.0f);
        juce::Path shape;
        shape.addRoundedRectangle(plate, 7.0f);
        juce::DropShadow(juce::Colour(0x88000000), 6, { 0, 3 }).drawForPath(g, shape);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff1efe8), 0.0f, plate.getY(), juce::Colour(0xffa9a79f), 0.0f,
                                               plate.getBottom(), false));
        g.fillPath(shape);
        g.setColour(juce::Colour(0xff77756e));
        g.strokePath(shape, juce::PathStrokeType(1.0f));
        for (const float sx : { plate.getX() + 6.0f, plate.getRight() - 6.0f}) {
            const auto screw = juce::Rectangle<float>(5.0f, 5.0f).withCentre({ sx, plate.getCentreY() });
            g.setColour(juce::Colour(0xff8d8b84));
            g.fillEllipse(screw);
            g.setColour(juce::Colour(0xff55534e));
            g.drawLine(screw.getX() + 0.8f, screw.getCentreY(), screw.getRight() - 0.8f, screw.getCentreY(), 0.8f);
        }
    }
    g.setColour(skin.guardEdge);
    g.fillRoundedRectangle(slot.expanded(1.0f), kSlotH * 0.5f + 1.0f);
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(slot, kSlotH * 0.5f);
    g.setColour(juce::Colour(0xff000000));
    g.drawHorizontalLine(static_cast<int>(slot.getY()) + 1, slot.getX() + 6, slot.getRight() - 6);

    // Marks and numbers.
    if (lever) {
        const int active = leverStopFor(position_);
        for (int i = 0; i < 3; ++i) {
            g.setColour(i == active ? skin.markOn : skin.ink);
            g.setFont(PotLabLookAndFeel::sansFont(10.0f, i == active ? juce::Font::bold : juce::Font::plain)
                          .withExtraKerningFactor(0.12f));
            g.drawText(kLeverLabels[i],
                       juce::Rectangle<float>(leverX(i) - 24.0f, slot.getBottom() + 9.0f, 48.0f, 13.0f).toNearestInt(),
                       juce::Justification::centred, false);
        }
    }
    for (int i = 0; i < 5 && !lever; ++i) {
        const bool on = (i + 1) == position_;
        g.setColour(on ? skin.markOn : skin.ink);
        g.setFont(PotLabLookAndFeel::sansFont(10.0f, on ? juce::Font::bold : juce::Font::plain)
                      .withExtraKerningFactor(0.12f));
        g.drawText(juce::String(i + 1),
                   juce::Rectangle<float>(markX(i) - 10.0f, slot.getBottom() + 9.0f, 20.0f, 13.0f).toNearestInt(),
                   juce::Justification::centred, false);
    }
    g.setColour(skin.ink);
    g.setFont(PotLabLookAndFeel::sansFont(10.0f).withExtraKerningFactor(0.12f));
    g.drawText("POSITION", juce::Rectangle<int>(0, static_cast<int>(slot.getBottom()) + 31, getWidth(), 13),
               juce::Justification::centred, false);

    if (lever) {
        paintLeverTip(g, { leverX(leverStopFor(position_)), slot.getCentreY() });
        return;
    }

    // Cream selector tip over the active mark.
    const juce::Rectangle<float> tip(markX(position_ - 1) - 11.0f, slot.getY() - 10.0f, 22.0f, 32.0f);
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
    if (skinOf(*this).selector == SelectorStyle::lever) {
        int stop = 0;
        for (int i = 1; i < 3; ++i)
            if (std::abs(mouseX - leverX(i)) < std::abs(mouseX - leverX(stop))) stop = i;
        attachment_.setValueAsPartOfGesture(static_cast<float>(kLeverPositions[stop]));
        return;
    }
    int best = 0;
    for (int i = 1; i < 5; ++i)
        if (std::abs(mouseX - markX(i)) < std::abs(mouseX - markX(best))) best = i;
    attachment_.setValueAsPartOfGesture(static_cast<float>(best + 1));
}

void PositionSelector::mouseDown(const juce::MouseEvent& e) {
    attachment_.beginGesture();
    select(e.position.x);
}
void PositionSelector::mouseDrag(const juce::MouseEvent& e) { select(e.position.x); }
void PositionSelector::mouseUp(const juce::MouseEvent&) { attachment_.endGesture(); }

}  // namespace potlab::gui
