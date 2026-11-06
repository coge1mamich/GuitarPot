#pragma once

// Left/right margin strip (mockup J1): label, small gain knob, gain dB text, VU bar meter
// (RMS, 0 VU = -18 dBFS tick), peak text and a clip cap. Laid out in base coordinates (72 x 440).

#include <juce_audio_processors/juce_audio_processors.h>

#include "dsp/LevelMeter.h"
#include "plugin/gui/PotKnob.h"

namespace potlab::gui {

// Bar fill fraction: linear in dB over -48..0 dBFS, clamped to 0..1 (0 VU = -18 dBFS -> 0.625).
float meterFraction(float dbfs);

juce::String formatGainText(float db);   // "-3.0 dB" / "+2.5 dB" / "0.0 dB" (U+2212 minus)
juce::String formatPeakText(float dbfs); // "pk -9.4" (U+2212 minus), "pk -inf" below -120 dBFS

class IoStrip : public juce::Component, private juce::Timer {
public:
    IoStrip(const juce::String& label, juce::RangedAudioParameter& gain, dsp::LevelMeter& meter);
    ~IoStrip() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::Rectangle<int> readoutBounds() const { return { 0, 94, getWidth(), 14 }; }
    void showEditor();
    void commitEditor();
    juce::TextEditor editor_;
    juce::Rectangle<float> barBounds() const;

    juce::String label_;
    juce::RangedAudioParameter& gain_;
    dsp::LevelMeter& meter_;
    PotKnob knob_;
    juce::SliderParameterAttachment attachment_;
    // What the last paint showed; the timer repaints only when this would change.
    struct Shown {
        float fraction = -1.0f, gainNorm = -1.0f;
        juce::String peakText;
        bool clip = false;
        bool operator==(const Shown&) const = default;
    } shown_;
    Shown currentState() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IoStrip)
};

}  // namespace potlab::gui
