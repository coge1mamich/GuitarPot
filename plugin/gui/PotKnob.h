#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace potlab::gui {

// Rotary knob: vertical drag (Shift = 1/10 sensitivity), wheel, double-click -> default.
class PotKnob : public juce::Slider {
public:
    explicit PotKnob(juce::String caption);

    const juce::String& getCaption() const { return caption_; }

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    static constexpr float kPixelsForFullRange = 220.0f;

    void reanchor(const juce::MouseEvent&);

    juce::String caption_;
    float anchorY_ = 0.0f;
    double anchorProportion_ = 0.0;
    bool fine_ = false;
    bool dragging_ = false;
};

}  // namespace potlab::gui
