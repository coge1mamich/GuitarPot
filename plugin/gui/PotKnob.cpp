#include "plugin/gui/PotKnob.h"

namespace potlab::gui {

PotKnob::PotKnob(juce::String caption) : caption_(std::move(caption)) {
    setSliderStyle(juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    setRotaryParameters(juce::degreesToRadians(-135.0f) + juce::MathConstants<float>::twoPi,
                        juce::degreesToRadians(135.0f) + juce::MathConstants<float>::twoPi, true);
    setScrollWheelEnabled(true);
    setMouseClickGrabsKeyboardFocus(false);
    setTitle(caption_);
}

void PotKnob::reanchor(const juce::MouseEvent& e) {
    anchorY_ = e.position.y;
    anchorProportion_ = valueToProportionOfLength(getValue());
}

void PotKnob::mouseDown(const juce::MouseEvent& e) {
    if (!isEnabled() || e.mods.isPopupMenu()) return;
    dragging_ = true;
    fine_ = e.mods.isShiftDown();
    reanchor(e);
    if (onDragStart) onDragStart();
}

void PotKnob::mouseDrag(const juce::MouseEvent& e) {
    if (!dragging_) return;
    if (e.mods.isShiftDown() != fine_) {   // re-anchor on Shift toggle so the value never jumps
        fine_ = e.mods.isShiftDown();
        reanchor(e);
    }
    const double scale = fine_ ? 0.1 : 1.0;
    const double p = juce::jlimit(0.0, 1.0, anchorProportion_ + scale * (anchorY_ - e.position.y) / kPixelsForFullRange);
    setValue(proportionOfLengthToValue(p), juce::sendNotificationSync);
}

void PotKnob::mouseDoubleClick(const juce::MouseEvent& e) {
    if (e.mods.isAltDown()) { juce::Slider::mouseDoubleClick(e); return; }   // back to the default value
    if (onDoubleClick) onDoubleClick();
}

void PotKnob::mouseUp(const juce::MouseEvent&) {
    if (!dragging_) return;
    dragging_ = false;
    if (onDragEnd) onDragEnd();
}

}  // namespace potlab::gui
