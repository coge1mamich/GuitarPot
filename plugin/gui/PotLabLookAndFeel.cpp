#include "plugin/gui/PotLabLookAndFeel.h"

#include "plugin/gui/PotKnob.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

PotLabLookAndFeel::PotLabLookAndFeel() {
    setColour(juce::Slider::rotarySliderFillColourId, theme::accent);
    setColour(juce::Label::textColourId, theme::text);
}

juce::String PotLabLookAndFeel::formatKnobValue(double v) {
    return v >= 9.995 ? juce::String("10") : juce::String(juce::jmax(0.0, v), 1);
}

juce::Font PotLabLookAndFeel::serifFont(float height, int style) {
    return juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(), height, style));
}

juce::Font PotLabLookAndFeel::sansFont(float height, int style) {
    return juce::Font(juce::FontOptions(juce::Font::getDefaultSansSerifFontName(), height, style));
}

void PotLabLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float proportion, float startAngle, float endAngle, juce::Slider& slider) {
    const auto* knob = dynamic_cast<PotKnob*>(&slider);
    const float captionH = knob != nullptr ? kCaptionHeight : 0.0f;
    const float d = juce::jmin(static_cast<float>(width), static_cast<float>(height) - captionH);
    const auto box = juce::Rectangle<float>(static_cast<float>(x) + (static_cast<float>(width) - d) * 0.5f,
                                            static_cast<float>(y), d, d);
    const auto centre = box.getCentre();
    const float r = d * 0.5f;
    const float k = d / kKnobDiameter;   // 1.0 at the base size

    // Cast shadow.
    {
        juce::Path disc;
        disc.addEllipse(box);
        juce::DropShadow(juce::Colour(0xbb000000), juce::roundToInt(10 * k), { 0, juce::roundToInt(5 * k) })
            .drawForPath(g, disc);
    }

    // Knurled skirt: 45 light/dark pairs of 4 degree wedges (repeating conic gradient in the mockup).
    g.setColour(juce::Colour(0xff120f0e));
    g.fillEllipse(box);
    g.setColour(juce::Colour(0xff2a2523));
    for (int i = 0; i < 45; ++i) {
        juce::Path wedge;
        wedge.addPieSegment(box, juce::degreesToRadians(i * 8.0f), juce::degreesToRadians(i * 8.0f + 4.0f), 0.0f);
        g.fillPath(wedge);
    }
    g.setColour(juce::Colour(0x33000000));
    g.drawEllipse(box.reduced(0.5f), 1.0f);

    // Domed centre cap.
    const auto cap = box.reduced(12.0f * k);
    {
        juce::Path disc;
        disc.addEllipse(cap);
        juce::DropShadow(juce::Colour(0x88000000), juce::roundToInt(3 * k), { 0, juce::roundToInt(2 * k) })
            .drawForPath(g, disc);
    }
    juce::ColourGradient dome(juce::Colour(0xff4a403b), cap.getX() + cap.getWidth() * 0.38f,
                              cap.getY() + cap.getHeight() * 0.30f, juce::Colour(0xff0c0a09),
                              cap.getX() + cap.getWidth() * 0.38f + cap.getWidth() * 0.9f,
                              cap.getY() + cap.getHeight() * 0.30f, true);
    dome.addColour(0.65, juce::Colour(0xff1a1615));
    g.setGradientFill(dome);
    g.fillEllipse(cap);
    g.setColour(juce::Colour(0x22ffffff));
    g.drawEllipse(cap.reduced(0.5f), 1.0f);

    // Pointer: a short accent bar on the skirt rim, rotated about the knob centre.
    const float angle = startAngle + proportion * (endAngle - startAngle);
    {
        const juce::Rectangle<float> bar(centre.x - 1.5f * k, box.getY() + 3.0f * k, 3.0f * k, 10.0f * k);
        g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId));
        g.fillPath([&] { juce::Path p; p.addRoundedRectangle(bar, 1.5f * k); return p; }(),
                   juce::AffineTransform::rotation(angle, centre.x, centre.y));
    }

    // Value readout.
    g.setColour(theme::knobNumbers);
    g.setFont(serifFont(16.0f * k));
    g.drawText(formatKnobValue(slider.getValue()), cap.toNearestInt(), juce::Justification::centred, false);

    if (knob != nullptr) {
        g.setColour(theme::ink);
        g.setFont(sansFont(10.0f * k, juce::Font::plain).withExtraKerningFactor(0.2f));
        g.drawText(knob->getCaption().toUpperCase(),
                   juce::Rectangle<float>(static_cast<float>(x), box.getBottom() + 8.0f * k,
                                          static_cast<float>(width), 12.0f * k).toNearestInt(),
                   juce::Justification::centred, false);
    }
    juce::ignoreUnused(r);
}

}  // namespace potlab::gui
