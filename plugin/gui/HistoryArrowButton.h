#pragma once
// A small curved-arrow button for Undo (counter-clockwise arrow) and Redo (mirrored).
#include <juce_gui_basics/juce_gui_basics.h>

namespace potlab::gui {

class HistoryArrowButton : public juce::Button {
public:
    enum class Kind { Undo, Redo };
    explicit HistoryArrowButton(Kind k) : juce::Button(k == Kind::Undo ? "Undo" : "Redo"), kind_(k) {}

    void paintButton(juce::Graphics& g, bool isOver, bool isDown) override {
        auto& lf = getLookAndFeel();
        lf.drawButtonBackground(g, *this, lf.findColour(juce::TextButton::buttonColourId), isOver, isDown);

        const auto b = getLocalBounds().toFloat();
        const float cx = b.getCentreX(), cy = b.getCentreY() + 0.5f;
        const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.27f;

        juce::Path arc;
        arc.addCentredArc(cx, cy, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi * 0.65f, true);
        juce::Path head;   // arrowhead at the 9 o'clock end, pointing down
        head.addTriangle(cx - r - r * 0.6f, cy - r * 0.05f, cx - r + r * 0.6f, cy - r * 0.05f, cx - r, cy + r * 0.75f);

        if (kind_ == Kind::Redo) {
            const auto mirror = juce::AffineTransform::scale(-1.0f, 1.0f, cx, cy);
            arc.applyTransform(mirror);
            head.applyTransform(mirror);
        }
        g.setColour(findColour(juce::TextButton::textColourOffId).withMultipliedAlpha(isEnabled() ? 1.0f : 0.35f));
        g.strokePath(arc, juce::PathStrokeType(1.7f));
        g.fillPath(head);
    }

private:
    Kind kind_;
};

}  // namespace potlab::gui
