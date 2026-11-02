#include "plugin/gui/PositionSelector.h"

#include <cmath>

#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

namespace {
constexpr float kSlotW = 150.0f, kSlotH = 12.0f, kSlotY = 22.0f, kMarkPad = 9.0f;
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

void PositionSelector::paint(juce::Graphics& g) {
    const float left = (static_cast<float>(getWidth()) - kSlotW) * 0.5f;
    const juce::Rectangle<float> slot(left, kSlotY, kSlotW, kSlotH);

    const Skin& skin = skinOf(*this);
    g.setColour(skin.guardEdge);
    g.fillRoundedRectangle(slot.expanded(1.0f), kSlotH * 0.5f + 1.0f);
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(slot, kSlotH * 0.5f);
    g.setColour(juce::Colour(0xff000000));
    g.drawHorizontalLine(static_cast<int>(slot.getY()) + 1, slot.getX() + 6, slot.getRight() - 6);

    // Marks and numbers.
    for (int i = 0; i < 5; ++i) {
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
