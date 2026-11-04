#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace potlab::gui {

// Rotary knob: vertical drag (Shift = 1/10 sensitivity), wheel. Double-click pulls the knob up (onDoubleClick,
// when set); Alt + double-click returns it to its default.
class PotKnob : public juce::Slider {
public:
    explicit PotKnob(juce::String caption);

    const juce::String& getCaption() const { return caption_; }

    // Slider property: the knob is pulled up (full up, bypassed); drawn standing higher, its caption marked UP.
    static constexpr const char* kPulledUpProperty = "potlabPulledUp";
    std::function<void()> onDoubleClick;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // Pulled up (bypassed): drag, wheel and Alt + double-click do nothing; a plain double-click still lets it down.
    bool isPulledUp() const;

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
