#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace potlab::gui {

// Knurled barrel knob with a cream value readout ("0.0" - "10") and a caption below.
class PotLabLookAndFeel : public juce::LookAndFeel_V4 {
public:
    PotLabLookAndFeel();

    void drawCompactKnob(juce::Graphics&, juce::Rectangle<float>, float proportion, float startAngle, float endAngle,
                         juce::Slider&);
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                          float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    // Settings panel (flat accent-on-dark controls).
    void drawComboBox(juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                      int buttonW, int buttonH, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                          float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool isOver, bool isDown) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool isOver, bool isDown) override;
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isVertical,
                       int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    int getDefaultScrollbarWidth() override { return 6; }

    // A TextButton carrying this property is drawn as a tab (accent underline when toggled on).
    static constexpr const char* kTabProperty = "potlabTab";

    static juce::String formatKnobValue(double v);
    static juce::Font serifFont(float height, int style = juce::Font::plain);
    static juce::Font sansFont(float height, int style = juce::Font::plain);

    // Slider property: draw the small I/O-strip gain knob (dark dome and pointer, no readout/caption).
    static constexpr const char* kCompactProperty = "potlabCompact";

    static constexpr float kKnobDiameter = 82.0f;
    static constexpr float kCaptionHeight = 20.0f;   // gap + caption row under the knob
};

}  // namespace potlab::gui
