#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/gui/Theme.h"

namespace potlab::gui {

// The Gretsch mini toggle (ivory tip on a nickel nut), leaning to stop 0, 1 or 2; shared with the tone switch.
void paintGretschMiniToggle(juce::Graphics&, juce::Point<float> pivot, int stop);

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
    void mouseDoubleClick(const juce::MouseEvent&) override;

    // Locked (the pickups are damped, "Pot only"): clicks and drags do not move the selector; a double-click still
    // calls onDoubleClick, which lets the editor switch the resonance back on.
    void setLocked(bool locked) { locked_ = locked; }
    bool isLocked() const { return locked_; }
    std::function<void()> onDoubleClick;

    int getPosition() const { return position_; }

    // Room above the slot for a tall switch tip; the editor centres the whole component, so the slot stays
    // where it was and the height grows by twice the headroom. Drawn at design size, laid out kSelectorScale larger.
    static constexpr float kSelectorScale = 1.0f;   // drawn at design size
    static constexpr int kHeadroom = 24;
    static constexpr float kDesignWidth = 170.0f, kDesignSlot = 150.0f;   // the tip may overhang the slot ends
    static constexpr int kDesignHeight = 90 + 2 * kHeadroom;
    static constexpr int kWidth = static_cast<int>(kDesignWidth * kSelectorScale + 0.5f),
                         kHeight = static_cast<int>(static_cast<float>(kDesignHeight) * kSelectorScale + 0.5f),
                         kSlotWidth = static_cast<int>(kDesignSlot * kSelectorScale + 0.5f);

private:
    float markX(int index0) const;
    float leverX(int stop) const;   // x of one of the three lever stops (Telecaster skin)
    void select(float mouseX);

    juce::RangedAudioParameter& param_;
    int position_ = 3;
    bool locked_ = false;
    bool gesture_ = false;
    juce::ParameterAttachment attachment_;
};

}  // namespace potlab::gui
