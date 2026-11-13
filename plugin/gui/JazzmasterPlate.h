#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace potlab::gui {

// The Jazzmaster's rhythm plate: a slide switch (lead / rhythm) and two knurled wheels. The wheels are the same
// parameters as the Volume / Tone knobs. The thumbwheels lie on their side (rollers turned 90 degrees): drag a
// wheel sideways (right = more, 1 px = 0.05 knob units); click the switch to toggle; Cmd-click a wheel for its default.
class JazzmasterPlate : public juce::Component {
public:
    static constexpr int kWidth = 152, kHeight = 54;

    JazzmasterPlate(juce::RangedAudioParameter& circuit, juce::RangedAudioParameter& volume, juce::RangedAudioParameter& tone);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { press(e.position, e.mods.isCommandDown()); }
    void mouseDrag(const juce::MouseEvent& e) override { dragTo(e.position.x); }
    void mouseUp(const juce::MouseEvent&) override { release(); }

    int circuitStop() const { return stop_; }   // 0 lead, 1 rhythm

    // The mouse handlers' bodies, in component coordinates (also what the tests drive).
    void press(juce::Point<float> pos, bool command);
    void dragTo(float x);
    void release();

private:
    enum class Hit { none, slide, volume, tone };
    Hit hitTest(juce::Point<float> p) const;
    float scale() const { return static_cast<float>(getWidth()) / static_cast<float>(kWidth); }

    juce::RangedAudioParameter &volumeParam_, &toneParam_;   // for their defaults
    juce::ParameterAttachment circuit_, volume_, tone_;
    int stop_ = 0;
    float volumeValue_ = 10.0f, toneValue_ = 10.0f;   // plain knob units, 0..10
    Hit dragging_ = Hit::none;
    float dragStartX_ = 0.0f, dragStartValue_ = 0.0f;
};

}  // namespace potlab::gui
