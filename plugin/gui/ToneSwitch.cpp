#include "plugin/gui/ToneSwitch.h"

#include "plugin/gui/PositionSelector.h"
#include "plugin/gui/PotLabLookAndFeel.h"

namespace potlab::gui {

namespace {
const char* const kLabels[3] = { "SLIGHT", "OFF", "MEDIUM" };
}

ToneSwitch::ToneSwitch(juce::RangedAudioParameter& param)
    : param_(param), attachment_(param, [this](float v) {
          stop_ = juce::jlimit(0, 2, juce::roundToInt(v));
          repaint();
      }) {
    attachment_.sendInitialUpdate();
    setTitle("Tone Switch");
}

// Drawn at design size (150 x 100) and scaled to fit the component, so it can sit beside a knob.
float ToneSwitch::scale() const { return static_cast<float>(getWidth()) / 150.0f; }

float ToneSwitch::stopX(int i) const { return 75.0f + static_cast<float>(i - 1) * 46.0f; }

void ToneSwitch::paint(juce::Graphics& g) {
    const Skin& skin = skinOf(*this);
    g.addTransform(juce::AffineTransform::scale(scale()));
    constexpr float kPivotY = 46.0f, kLabelY = 62.0f;
    paintGretschMiniToggle(g, { stopX(1), kPivotY }, stop_);
    for (int i = 0; i < 3; ++i) {
        g.setColour(i == stop_ ? skin.markOn : skin.ink);
        g.setFont(PotLabLookAndFeel::sansFont(10.0f, i == stop_ ? juce::Font::bold : juce::Font::plain).withExtraKerningFactor(0.12f));
        g.drawText(kLabels[i], juce::Rectangle<float>(stopX(i) - 26.0f, kLabelY, 52.0f, 13.0f).toNearestInt(),
                   juce::Justification::centred, false);
    }
    g.setColour(skin.ink);
    g.setFont(PotLabLookAndFeel::sansFont(10.0f).withExtraKerningFactor(0.12f));
    g.drawText("TONE SWITCH", juce::Rectangle<int>(0, static_cast<int>(kLabelY) + 16, 150, 13), juce::Justification::centred, false);
}

void ToneSwitch::select(float mouseX) {
    mouseX /= scale();
    int best = 0;
    for (int i = 1; i < 3; ++i)
        if (std::abs(mouseX - stopX(i)) < std::abs(mouseX - stopX(best))) best = i;
    attachment_.setValueAsPartOfGesture(static_cast<float>(best));
}

void ToneSwitch::mouseDown(const juce::MouseEvent& e) {
    attachment_.beginGesture();
    select(e.position.x);
}
void ToneSwitch::mouseDrag(const juce::MouseEvent& e) { select(e.position.x); }
void ToneSwitch::mouseUp(const juce::MouseEvent&) { attachment_.endGesture(); }

}  // namespace potlab::gui
