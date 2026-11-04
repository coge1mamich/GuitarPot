#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace potlab::gui {

// The Gretsch preset tone switch: three stops, SLIGHT / OFF / MEDIUM, bound to a choice parameter.
// Drawn as the Gretsch mini toggle, the same switch as the pickup selector. Click or drag selects.
class ToneSwitch : public juce::Component {
public:
    explicit ToneSwitch(juce::RangedAudioParameter& param);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    int getStop() const { return stop_; }

private:
    float scale() const;
    float stopX(int i) const;
    void select(float mouseX);

    juce::RangedAudioParameter& param_;
    int stop_ = 1;
    juce::ParameterAttachment attachment_;
};

}  // namespace potlab::gui
