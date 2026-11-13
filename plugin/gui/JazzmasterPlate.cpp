#include "plugin/gui/JazzmasterPlate.h"

#include "plugin/gui/PotLabLookAndFeel.h"

namespace potlab::gui {

namespace {
constexpr float kSlideX0 = 6.0f, kSlideX1 = 40.0f, kSlideY = 12.0f, kSlideH = 15.0f;   // the slot
constexpr float kVolCx = 77.0f, kToneCx = 127.0f, kWheelCy = 19.0f;   // two rollers lying on their side, side by side
constexpr float kUnitsPerPixel = 0.05f;

float defaultOf(const juce::RangedAudioParameter& p) { return p.convertFrom0to1(p.getDefaultValue()); }
}  // namespace

JazzmasterPlate::JazzmasterPlate(juce::RangedAudioParameter& circuit, juce::RangedAudioParameter& volume,
                                 juce::RangedAudioParameter& tone)
    : volumeParam_(volume), toneParam_(tone), circuit_(circuit, [this](float v) { stop_ = v > 0.5f ? 1 : 0; repaint(); }),
      volume_(volume, [this](float v) { volumeValue_ = v; repaint(); }),
      tone_(tone, [this](float v) { toneValue_ = v; repaint(); }) {
    circuit_.sendInitialUpdate();
    volume_.sendInitialUpdate();
    tone_.sendInitialUpdate();
    setTitle("Jazzmaster rhythm circuit");
}

JazzmasterPlate::Hit JazzmasterPlate::hitTest(juce::Point<float> p) const {
    const auto q = p / scale();
    if (q.x < 50.0f) return Hit::slide;
    return q.x < (kVolCx + kToneCx) * 0.5f ? Hit::volume : Hit::tone;
}

void JazzmasterPlate::press(juce::Point<float> pos, bool command) {
    const Hit hit = hitTest(pos);
    if (hit == Hit::slide) {
        circuit_.setValueAsCompleteGesture(stop_ == 0 ? 1.0f : 0.0f);
        return;
    }
    auto& attachment = hit == Hit::volume ? volume_ : tone_;
    if (command) {   // back to the default
        attachment.setValueAsCompleteGesture(defaultOf(hit == Hit::volume ? volumeParam_ : toneParam_));
        return;
    }
    dragging_ = hit;
    dragStartX_ = pos.x;
    dragStartValue_ = hit == Hit::volume ? volumeValue_ : toneValue_;
    attachment.beginGesture();
}

void JazzmasterPlate::dragTo(float x) {
    if (dragging_ == Hit::none) return;
    auto& attachment = dragging_ == Hit::volume ? volume_ : tone_;
    const float v = juce::jlimit(0.0f, 10.0f, dragStartValue_ + (x - dragStartX_) * kUnitsPerPixel);
    attachment.setValueAsPartOfGesture(v);
}

void JazzmasterPlate::release() {
    if (dragging_ == Hit::none) return;
    (dragging_ == Hit::volume ? volume_ : tone_).endGesture();
    dragging_ = Hit::none;
}

void JazzmasterPlate::paint(juce::Graphics& g) {
    const Skin& skin = skinOf(*this);
    g.addTransform(juce::AffineTransform::scale(scale()));
    const juce::Rectangle<float> plate(0.0f, 0.0f, static_cast<float>(kWidth), static_cast<float>(kHeight));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xffc9ccd0), 0.0f, 0.0f, juce::Colour(0xff8d9196), 0.0f, plate.getHeight(), false));
    g.fillRoundedRectangle(plate.reduced(0.5f), 7.0f);
    g.setColour(juce::Colour(0xff2a2d30));
    g.drawRoundedRectangle(plate.reduced(0.5f), 7.0f, 1.0f);

    // Slide switch: a black slot and a ribbed black slider; left is lead, right is rhythm.
    const juce::Rectangle<float> slot(kSlideX0, kSlideY, kSlideX1 - kSlideX0, kSlideH);
    g.setColour(juce::Colour(0xff0c0c0d));
    g.fillRoundedRectangle(slot, 3.0f);
    const float sx = stop_ == 0 ? slot.getX() + 3.0f : slot.getRight() - 3.0f - 14.0f;
    const juce::Rectangle<float> slider(sx, slot.getY() - 2.0f, 14.0f, slot.getHeight() + 4.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3b3d40), slider.getX(), 0.0f, juce::Colour(0xff151618), slider.getRight(), 0.0f, false));
    g.fillRoundedRectangle(slider, 2.5f);
    g.setColour(juce::Colour(0x55ffffff));
    for (int i = 0; i < 4; ++i) g.drawLine(slider.getX() + 3.0f + 2.7f * static_cast<float>(i), slider.getY() + 3.0f, slider.getX() + 3.0f + 2.7f * static_cast<float>(i), slider.getBottom() - 3.0f, 0.7f);

    // Thumbwheels lying on their side: a dark roller seen edge-on through a slot, its ridges rolling left and right.
    auto wheel = [&](float cx, float value) {
        const juce::Rectangle<float> slotR(cx - 15.0f, kWheelCy - 8.0f, 30.0f, 16.0f);
        g.setColour(juce::Colour(0xff0c0c0d));
        g.fillRoundedRectangle(slotR.expanded(1.5f), 5.0f);
        const auto roller = slotR.reduced(0.0f, 1.5f);
        juce::Graphics::ScopedSaveState state(g);
        juce::Path clip;
        clip.addRoundedRectangle(slotR, 4.0f);
        g.reduceClipRegion(clip);
        g.setColour(juce::Colour(0xff1d1e20));
        g.fillRect(roller);
        constexpr float spacing = 3.4f;
        const float offset = std::fmod(value * 9.0f, spacing);
        for (float x = roller.getX() - spacing + offset; x < roller.getRight(); x += spacing) {
            const float t = std::abs((x - roller.getCentreX()) / (roller.getWidth() * 0.5f));   // 0 centre .. 1 edge
            g.setColour(juce::Colour(0xffa4a7ac).withAlpha(juce::jlimit(0.0f, 1.0f, 0.85f - 0.8f * t * t)));
            g.drawVerticalLine(static_cast<int>(x), roller.getY(), roller.getBottom());
            g.setColour(juce::Colour(0xff000000).withAlpha(0.35f));
            g.drawVerticalLine(static_cast<int>(x) + 1, roller.getY(), roller.getBottom());
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xaa000000), roller.getX(), 0.0f, juce::Colour(0x00000000), roller.getX() + 10.0f, 0.0f, false));
        g.fillRect(roller.withWidth(10.0f));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0x00000000), roller.getRight() - 10.0f, 0.0f, juce::Colour(0xaa000000), roller.getRight(), 0.0f, false));
        g.fillRect(roller.withTrimmedLeft(roller.getWidth() - 10.0f));
    };
    wheel(kVolCx, volumeValue_);
    wheel(kToneCx, toneValue_);

    g.setColour(juce::Colour(0xff26282b));
    g.setFont(PotLabLookAndFeel::sansFont(6.6f, juce::Font::bold).withExtraKerningFactor(0.04f));
    g.drawText("LEAD", juce::Rectangle<int>(2, 33, 22, 11), juce::Justification::centred, false);
    g.drawText("RHYTHM", juce::Rectangle<int>(22, 33, 30, 11), juce::Justification::centred, false);
    g.drawText("VOL", juce::Rectangle<int>(static_cast<int>(kVolCx) - 10, 33, 20, 11), juce::Justification::centred, false);
    g.drawText("TONE", juce::Rectangle<int>(static_cast<int>(kToneCx) - 12, 33, 24, 11), juce::Justification::centred, false);
    juce::ignoreUnused(skin);
}

}  // namespace potlab::gui
