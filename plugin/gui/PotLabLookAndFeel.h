#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/gui/Theme.h"

namespace potlab::gui {

class PotKnob;

// Knob with a caption below, drawn per skin: a numbered hat (strat), a dome with a printed scale (tele) or a
// numbered bell (LP). The knurled barrel with a cream value readout is the first design, now unused.
// Carries the editor's skin; see skinOf().
class PotLabLookAndFeel : public juce::LookAndFeel_V4 {
public:
    PotLabLookAndFeel();

    const Skin& skin() const { return skinFor(skinId_); }
    SkinId skinId() const { return skinId_; }
    void setSkin(SkinId id) { skinId_ = id; }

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
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool isOver, bool isDown) override;
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isVertical,
                       int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    int getDefaultScrollbarWidth() override { return 6; }

    // Hover help: a dark bubble with wrapped text (the help is Japanese, so lines break between characters).
    juce::Rectangle<int> getTooltipBounds(const juce::String&, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int width, int height) override;

    // A TextButton carrying this property is drawn as a tab (accent underline when toggled on).
    static constexpr const char* kTabProperty = "potlabTab";
    static constexpr const char* kFillWhenOnProperty = "potlabFillWhenOn";   // a toggle button filled with the accent while on

    static juce::String formatKnobValue(double v);
    static juce::Font serifFont(float height, int style = juce::Font::plain);
    static juce::Font sansFont(float height, int style = juce::Font::plain);

    // Slider property: draw the small I/O-strip gain knob (dark dome and pointer, no readout/caption).
    static constexpr const char* kCompactProperty = "potlabCompact";

    static constexpr float kKnobDiameter = 82.0f;
    static constexpr float kCaptionHeight = 20.0f;   // gap + caption row under the knob

private:
    void drawKnobCaption(juce::Graphics&, const PotKnob&, juce::Rectangle<float> box, int x, int width, float k);

    SkinId skinId_ = SkinId::lpSpecialTvYellow;
};

// The skin of the look-and-feel `c` is drawn with; the LP Special skin outside a PotLabLookAndFeel.
const Skin& skinOf(const juce::Component& c);

}  // namespace potlab::gui
