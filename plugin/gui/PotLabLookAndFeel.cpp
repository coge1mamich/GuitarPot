#include "plugin/gui/PotLabLookAndFeel.h"

#include <cmath>

#include "plugin/gui/GretschKnob.h"
#include "plugin/gui/PotKnob.h"
#include "plugin/gui/SpeedKnob.h"
#include "plugin/gui/StratKnob.h"
#include "plugin/gui/TeleKnob.h"
#include "plugin/gui/TopHatKnob.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

const Skin& skinOf(const juce::Component& c) {
    if (const auto* lf = dynamic_cast<const PotLabLookAndFeel*>(&c.getLookAndFeel())) return lf->skin();
    return skinFor(SkinId::lpSpecialTvYellow);
}

PotLabLookAndFeel::PotLabLookAndFeel() {
    setColour(juce::Slider::rotarySliderFillColourId, theme::accent);
    setColour(juce::Label::textColourId, theme::text);
    setColour(juce::ComboBox::textColourId, theme::accent);
    setColour(juce::ComboBox::arrowColourId, theme::dim);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff1b130c));
    setColour(juce::PopupMenu::textColourId, theme::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, theme::accent);
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xff1b130c));
    setColour(juce::ScrollBar::thumbColourId, theme::panelLine.brighter(0.5f));
}

void PotLabLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int,
                                     juce::ComboBox& box) {
    const float cy = static_cast<float>(height) * 0.5f;
    const float x = static_cast<float>(width) - 3.0f;
    juce::Path arrow;
    arrow.addTriangle(x - 6.0f, cy - 1.5f, x, cy - 1.5f, x - 3.0f, cy + 2.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.fillPath(arrow);
}

void PotLabLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
    label.setBounds(0, 0, box.getWidth() - 15, box.getHeight());
    label.setFont(getComboBoxFont(box));
    label.setJustificationType(juce::Justification::centredRight);
    label.setBorderSize(juce::BorderSize<int>(0));
}

juce::Font PotLabLookAndFeel::getComboBoxFont(juce::ComboBox&) { return sansFont(11.0f); }
juce::Font PotLabLookAndFeel::getPopupMenuFont() { return sansFont(11.0f); }

void PotLabLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float, float, juce::Slider::SliderStyle, juce::Slider& s) {
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float left = static_cast<float>(x) + 3.0f, right = static_cast<float>(x + width) - 3.0f;
    const float pos = juce::jlimit(left, right, sliderPos);
    g.setColour(theme::panelLine.brighter(0.3f));
    g.fillRoundedRectangle(left, cy - 1.0f, right - left, 2.0f, 1.0f);
    g.setColour(theme::accent.withAlpha(s.isEnabled() ? 0.85f : 0.4f));
    g.fillRoundedRectangle(left, cy - 1.0f, pos - left, 2.0f, 1.0f);
    g.setColour(theme::accent);
    g.fillEllipse(pos - 3.0f, cy - 3.0f, 6.0f, 6.0f);
}

void PotLabLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool isOver,
                                             bool) {
    const auto r = b.getLocalBounds().toFloat();
    if (b.getProperties().contains(kTabProperty)) {
        if (b.getToggleState()) {
            g.setColour(theme::accent);
            g.fillRect(r.getX(), r.getY(), 2.0f, r.getHeight());
        }
        return;
    }
    const bool filled = b.getProperties().contains(kFillWhenOnProperty) && b.getToggleState();
    g.setColour(filled ? theme::accent : isOver ? theme::accent.withAlpha(0.18f) : juce::Colours::transparentBlack);
    g.fillRoundedRectangle(r.reduced(0.5f), 3.0f);
    g.setColour(theme::accent.withAlpha(0.7f));
    g.drawRoundedRectangle(r.reduced(0.5f), 3.0f, 1.0f);
}

void PotLabLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) {
    const bool tab = b.getProperties().contains(kTabProperty);
    const bool filled = b.getProperties().contains(kFillWhenOnProperty) && b.getToggleState();
    g.setColour(filled ? juce::Colour(0xff1a1208) : tab && !b.getToggleState() ? theme::dim : theme::accent);
    g.setFont(sansFont(11.0f));
    if (tab && b.getHeight() > b.getWidth()) {   // tall tabs (a side column) read top to bottom
        const auto c = b.getLocalBounds().getCentre().toFloat();
        juce::Graphics::ScopedSaveState s(g);
        g.addTransform(juce::AffineTransform::rotation(juce::MathConstants<float>::halfPi, c.x, c.y));
        g.drawText(b.getButtonText(), juce::Rectangle<int>(b.getHeight(), b.getWidth()).withCentre(b.getLocalBounds().getCentre()),
                   juce::Justification::centred, false);
        return;
    }
    g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

void PotLabLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar& bar, int x, int y, int width, int height,
                                      bool vertical, int thumbStart, int thumbSize, bool over, bool) {
    auto r = vertical ? juce::Rectangle<int>(x + width - 4, thumbStart, 3, thumbSize)
                      : juce::Rectangle<int>(thumbStart, y + height - 4, thumbSize, 3);
    g.setColour(bar.findColour(juce::ScrollBar::thumbColourId).withAlpha(over ? 1.0f : 0.7f));
    g.fillRoundedRectangle(r.toFloat(), 1.5f);
}

juce::String PotLabLookAndFeel::formatKnobValue(double v) {
    return v >= 9.995 ? juce::String("10") : juce::String(juce::jmax(0.0, v), 1);
}

juce::Font PotLabLookAndFeel::serifFont(float height, int style) {
    return juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(), height, style));
}

juce::Font PotLabLookAndFeel::sansFont(float height, int style) {
    return juce::Font(juce::FontOptions(juce::Font::getDefaultSansSerifFontName(), height, style)).withExtraKerningFactor(0.06f);   // a little letter spacing, so small text does not clump
}

void PotLabLookAndFeel::drawCompactKnob(juce::Graphics& g, juce::Rectangle<float> area, float proportion,
                                        float startAngle, float endAngle, juce::Slider& slider) {
    const float d = juce::jmin(area.getWidth(), area.getHeight());
    const auto box = juce::Rectangle<float>(d, d).withCentre(area.getCentre());
    const float k = d / 36.0f;
    juce::Path disc;
    disc.addEllipse(box);
    juce::DropShadow(juce::Colour(0xaa000000), juce::roundToInt(4 * k), { 0, juce::roundToInt(2 * k) }).drawForPath(g, disc);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3b3430), box.getX() + 0.38f * d, box.getY() + 0.32f * d,
                                           juce::Colour(0xff0d0b0a), box.getX() + 0.38f * d + 0.83f * d,
                                           box.getY() + 0.32f * d, true));
    g.fillEllipse(box);
    const auto centre = box.getCentre();
    const float angle = startAngle + proportion * (endAngle - startAngle);
    juce::Path bar;
    bar.addRoundedRectangle(centre.x - 1.0f * k, box.getY() + 4.0f * k, 2.0f * k, 10.0f * k, 1.0f * k);
    g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId));
    g.fillPath(bar, juce::AffineTransform::rotation(angle, centre.x, centre.y));
}

namespace {
// The nickel washer a knob is seated in when the controls are mounted straight into the body.
void paintNickelWasher(juce::Graphics& g, juce::Rectangle<float> box) {
    juce::Path disc;
    disc.addEllipse(box);
    juce::DropShadow(juce::Colour(0x88000000), 6, { 0, 3 }).drawForPath(g, disc);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff4f2ea), box.getX() + 0.3f * box.getWidth(),
                                           box.getY() + 0.25f * box.getHeight(), juce::Colour(0xff9c9a92),
                                           box.getRight(), box.getBottom(), true));
    g.fillEllipse(box);
    g.setColour(juce::Colour(0xff6f6d66));
    g.drawEllipse(box.reduced(0.5f), 1.0f);
    g.setColour(juce::Colour(0x55ffffff));
    g.drawEllipse(box.reduced(box.getWidth() * 0.04f), 0.8f);
}
}  // namespace

void PotLabLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float proportion, float startAngle, float endAngle, juce::Slider& slider) {
    if (slider.getProperties().getWithDefault(kCompactProperty, false)) {
        drawCompactKnob(g, juce::Rectangle<int>(x, y, width, height).toFloat(), proportion, startAngle,
                        endAngle, slider);
        return;
    }
    const auto* knob = dynamic_cast<PotKnob*>(&slider);
    const float captionH = knob != nullptr ? kCaptionHeight * kControlScale : 0.0f;
    const float dFull = juce::jmin(static_cast<float>(width), static_cast<float>(height) - captionH);
    const auto fullBox = juce::Rectangle<float>(static_cast<float>(x) + (static_cast<float>(width) - dFull) * 0.5f,
                                                static_cast<float>(y), dFull, dFull);
    const float kFull = dFull / kKnobDiameter;
    // On a bare body the knob sits in a washer that takes the outer part of its square.
    const bool washer = skin().surface == Surface::bare && skin().knob == KnobStyle::juniorKnurled;
    const float d = washer ? dFull * 0.84f : dFull;
    const auto box = washer ? juce::Rectangle<float>(d, d).withCentre(fullBox.getCentre()) : fullBox;
    const auto centre = box.getCentre();
    const float r = d * 0.5f;
    const float k = d / kKnobDiameter;   // 1.0 at the base size

    // A bypassed knob (full up) stands higher, with a soft shadow where it stood, and is translucent:
    // rendered off screen and drawn at half opacity.
    const bool up = static_cast<bool>(slider.getProperties().getWithDefault(PotKnob::kPulledUpProperty, false));
    auto lifted = [&](auto&& paint) {
        if (!up) { paint(g); return; }
        const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
        const auto area = fullBox.expanded(0.12f * dFull).getSmallestIntegerContainer();
        juce::Image img(juce::Image::ARGB, juce::jmax(1, juce::roundToInt(area.getWidth() * s)),
                        juce::jmax(1, juce::roundToInt(area.getHeight() * s)), true);
        {
            juce::Graphics ig(img);
            ig.addTransform(juce::AffineTransform::translation(static_cast<float>(-area.getX()),
                                                               static_cast<float>(-area.getY())).scaled(s));
            paint(ig);
        }
        juce::Graphics::ScopedSaveState state(g);
        juce::Path footprint;
        footprint.addEllipse(juce::Rectangle<float>(0.70f * dFull, 0.62f * dFull)
                                 .withCentre({ fullBox.getCentreX(), fullBox.getBottom() - 0.39f * dFull }));
        juce::DropShadow(juce::Colour(0x4a000000), juce::roundToInt(0.09f * dFull),
                         { 0, juce::roundToInt(0.03f * dFull) }).drawForPath(g, footprint);
        g.setOpacity(0.3f);
        g.drawImageTransformed(img, juce::AffineTransform::scale(1.0f / s).translated(
                                        static_cast<float>(area.getX()), static_cast<float>(area.getY()) - 0.085f * dFull));
    };

    if (skin().knob == KnobStyle::gretschG) {
        lifted([&](juce::Graphics& gg) { paintGretschKnob(gg, box, startAngle + proportion * (endAngle - startAngle)); });
        if (knob != nullptr) drawKnobCaption(g, *knob, fullBox, x, width, kFull);
        return;
    }
    if (skin().knob == KnobStyle::lpTopHat) {
        lifted([&](juce::Graphics& gg) { paintTopHatKnob(gg, box, startAngle + proportion * (endAngle - startAngle)); });
        if (knob != nullptr) drawKnobCaption(g, *knob, fullBox, x, width, kFull);
        return;
    }
    if (skin().knob == KnobStyle::lpSpeed) {
        lifted([&](juce::Graphics& gg) { paintSpeedKnob(gg, box, startAngle + proportion * (endAngle - startAngle)); });
        if (knob != nullptr) drawKnobCaption(g, *knob, fullBox, x, width, kFull);
        return;
    }
    if (skin().knob == KnobStyle::teleBarrel) {
        lifted([&](juce::Graphics& gg) { paintTeleKnob(gg, box, startAngle + proportion * (endAngle - startAngle)); });
        if (knob != nullptr) drawKnobCaption(g, *knob, box, x, width, k);
        return;
    }
    if (skin().knob == KnobStyle::stratHat) {
        const float angle = startAngle + proportion * (endAngle - startAngle);
        juce::String top = knob != nullptr ? knob->getCaption() : juce::String();
        top = top.substring(top.lastIndexOfChar(' ') + 1).toUpperCase();   // "Master Tone" -> "TONE"
        lifted([&](juce::Graphics& gg) { paintStratKnob(gg, box, angle, top); });
        if (knob != nullptr) drawKnobCaption(g, *knob, box, x, width, k);
        return;
    }

    if (washer) paintNickelWasher(g, fullBox);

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

    if (knob != nullptr) drawKnobCaption(g, *knob, fullBox, x, width, kFull);
    juce::ignoreUnused(r);
}

void PotLabLookAndFeel::drawKnobCaption(juce::Graphics& g, const PotKnob& knob, juce::Rectangle<float> box, int x,
                                        int width, float k) {
    const bool up = static_cast<bool>(knob.getProperties().getWithDefault(PotKnob::kPulledUpProperty, false));
    g.setColour(up ? skin().ink.withAlpha(0.4f) : skin().ink);   // a bypassed knob's caption fades too
    g.setFont(sansFont(10.0f * k).withExtraKerningFactor(0.2f));
    g.drawText(knob.getCaption().toUpperCase(),
               juce::Rectangle<float>(static_cast<float>(x), box.getBottom() + 8.0f * k, static_cast<float>(width),
                                      12.0f * k).toNearestInt(),
               juce::Justification::centred, false);
}

// Check box + label at the same 11 px as the settings rows (the stock one scales the font with the button height).
void PotLabLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool, bool) {
    constexpr float kBox = 14.0f;
    const auto box = juce::Rectangle<float>(0.0f, (static_cast<float>(b.getHeight()) - kBox) * 0.5f, kBox, kBox).translated(2.0f, 0.0f);
    drawTickBox(g, b, box.getX(), box.getY(), box.getWidth(), box.getHeight(), b.getToggleState(), b.isEnabled(), false, false);
    g.setColour(b.findColour(juce::ToggleButton::textColourId));
    g.setFont(sansFont(11.0f));
    g.drawFittedText(b.getButtonText(), b.getLocalBounds().withTrimmedLeft(static_cast<int>(box.getRight()) + 6),
                     juce::Justification::centredLeft, 1);
}

namespace {
constexpr float kTipMaxWidth = 320.0f;
constexpr int kTipPadX = 9, kTipPadY = 6;

juce::TextLayout tipLayout(const juce::String& text) {
    juce::AttributedString s;
    s.setJustification(juce::Justification::centredLeft);
    s.setWordWrap(juce::AttributedString::byWord);
    s.append(text, juce::Font(juce::FontOptions(juce::Font::getDefaultSansSerifFontName(), 13.0f, juce::Font::plain)), theme::text);
    juce::TextLayout layout;
    layout.createLayout(s, kTipMaxWidth);
    return layout;
}
}  // namespace

juce::Rectangle<int> PotLabLookAndFeel::getTooltipBounds(const juce::String& text, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) {
    const auto layout = tipLayout(text);
    const int w = static_cast<int>(std::ceil(layout.getWidth())) + 2 * kTipPadX;
    const int h = static_cast<int>(std::ceil(layout.getHeight())) + 2 * kTipPadY;
    return juce::Rectangle<int>(screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
        .constrainedWithin(parentArea);
}

void PotLabLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) {
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(juce::Colour(0xff1c1610));
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(theme::accent.withAlpha(0.7f));
    g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
    tipLayout(text).draw(g, r.reduced(static_cast<float>(kTipPadX), static_cast<float>(kTipPadY)));
}

}  // namespace potlab::gui
