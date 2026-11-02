#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace potlab::gui {

// Five-way pickup selector: a slot with five numbered marks and a cream tip over the active one.
// On the Telecaster skin it is a three-stop lever (front, mix, rear) over the same five positions.
// Click or drag selects. Bound to an integer parameter (1..5) through a ParameterAttachment.
class PositionSelector : public juce::Component {
public:
    explicit PositionSelector(juce::RangedAudioParameter& position);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    int getPosition() const { return position_; }

    // Room above the slot for a tall switch tip; the editor centres the whole component, so the slot stays
    // where it was and the height grows by twice the headroom.
    static constexpr int kHeadroom = 18;
    static constexpr int kWidth = 170, kHeight = 90 + 2 * kHeadroom, kSlotWidth = 150;   // the tip may overhang the slot ends

private:
    float markX(int index0) const;
    float leverX(int stop) const;   // x of one of the three lever stops (Telecaster skin)
    void select(float mouseX);

    juce::RangedAudioParameter& param_;
    int position_ = 3;
    juce::ParameterAttachment attachment_;
};

}  // namespace potlab::gui
