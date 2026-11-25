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

PotKnob::~PotKnob() {
    if (dragging_) {
        dragging_ = false;
        if (param_ != nullptr) param_->endChangeGesture();
    }
}

bool PotKnob::isPulledUp() const {
    return static_cast<bool>(getProperties().getWithDefault(kPulledUpProperty, false));
}

void PotKnob::reanchor(const juce::MouseEvent& e) {
    anchorY_ = e.position.y;
    anchorProportion_ = valueToProportionOfLength(getValue());
}

void PotKnob::mouseDown(const juce::MouseEvent& e) {
    if (!isEnabled() || isPulledUp() || e.mods.isPopupMenu()) return;   // a pulled-up knob is out of the circuit: it stays put
    if (e.mods.isCommandDown()) {   // Cmd-click: back to the default value (no drag follows)
        if (isDoubleClickReturnEnabled()) {
            if (param_ != nullptr) param_->beginChangeGesture();
            setValue(getDoubleClickReturnValue(), juce::sendNotificationSync);
            if (param_ != nullptr) param_->endChangeGesture();
        }
        return;
    }
    dragging_ = true;
    fine_ = e.mods.isShiftDown();
    reanchor(e);
    if (param_ != nullptr) param_->beginChangeGesture();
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
    if (e.mods.isAltDown() && !isPulledUp()) { juce::Slider::mouseDoubleClick(e); return; }   // back to the default value
    if (onDoubleClick) onDoubleClick();
}

void PotKnob::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
    if (!isPulledUp()) juce::Slider::mouseWheelMove(e, wheel);
}

void PotKnob::mouseUp(const juce::MouseEvent&) {
    if (!dragging_) return;
    dragging_ = false;
    if (param_ != nullptr) param_->endChangeGesture();
    if (onDragEnd) onDragEnd();
}

}  // namespace potlab::gui
