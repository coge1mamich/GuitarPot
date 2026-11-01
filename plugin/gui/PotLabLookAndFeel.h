#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace potlab::gui {

// Knurled barrel knob with a cream value readout ("0.0" - "10") and a caption below.
class PotLabLookAndFeel : public juce::LookAndFeel_V4 {
public:
    PotLabLookAndFeel();

    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                          float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    static juce::String formatKnobValue(double v);
    static juce::Font serifFont(float height, int style = juce::Font::plain);
    static juce::Font sansFont(float height, int style = juce::Font::plain);

    static constexpr float kKnobDiameter = 82.0f;
    static constexpr float kCaptionHeight = 20.0f;   // gap + caption row under the knob
};

}  // namespace potlab::gui
