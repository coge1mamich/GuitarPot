#include "plugin/gui/IoStrip.h"

#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

namespace {
constexpr float kMinDb = -48.0f;
constexpr float kBarTop = 118.0f, kBarBottomMargin = 40.0f, kBarWidth = 14.0f, kCapHeight = 5.0f;
const juce::String kMinus = juce::String::charToString(static_cast<juce::juce_wchar>(0x2212));

juce::String signedOneDecimal(float v) {
    const juce::String digits(std::abs(v), 1);
    return (v < 0.0f && digits.containsAnyOf("123456789") ? kMinus : juce::String()) + digits;
}
}  // namespace

float meterFraction(float dbfs) { return juce::jlimit(0.0f, 1.0f, (dbfs - kMinDb) / -kMinDb); }

juce::String formatGainText(float db) {
    const juce::String s = signedOneDecimal(db);
    return (db > 0.04f ? "+" + s : s) + " dB";
}

juce::String formatPeakText(float dbfs) {
    if (dbfs < -120.0f) return "pk " + kMinus + "inf";
    return "pk " + signedOneDecimal(dbfs);
}

IoStrip::IoStrip(const juce::String& label, juce::RangedAudioParameter& gain, dsp::LevelMeter& meter)
    : label_(label), gain_(gain), meter_(meter), knob_(label + " Gain"), attachment_(gain, knob_) {
    knob_.getProperties().set(PotLabLookAndFeel::kCompactProperty, true);
    addAndMakeVisible(knob_);
    startTimerHz(30);
}

IoStrip::~IoStrip() = default;

IoStrip::Shown IoStrip::currentState() const {
    return { meterFraction(meter_.getRmsDbfs()), gain_.getValue(), label_ == "IN" ? juce::String() : formatPeakText(meter_.getPeakDbfs()),
             meter_.getClip() };
}

void IoStrip::timerCallback() {
    const Shown now = currentState();
    if (now == shown_) return;
    shown_ = now;
    repaint();
}

void IoStrip::resized() {
    knob_.setBounds(juce::Rectangle<int>(36, 36).withCentre({ getWidth() / 2, 69 }));
}

juce::Rectangle<float> IoStrip::barBounds() const {
    const float h = static_cast<float>(getHeight()) - kBarTop - kBarBottomMargin;
    return { (static_cast<float>(getWidth()) - kBarWidth) * 0.5f, kBarTop, kBarWidth, h };
}

void IoStrip::mouseDown(const juce::MouseEvent& e) {
    if (barBounds().expanded(4.0f, 0.0f).contains(e.position)) meter_.resetClip();
}

void IoStrip::paint(juce::Graphics& g) {
    const auto b = getLocalBounds().toFloat();
    g.setColour(theme::ioStrip);
    g.fillRect(b);

    g.setColour(theme::ioText);
    g.setFont(PotLabLookAndFeel::sansFont(10.0f).withExtraKerningFactor(0.14f));
    g.drawText(label_, getLocalBounds().withTrimmedTop(16).withHeight(13), juce::Justification::centred, false);

    // Gain readout under the knob.
    const auto mono = juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 10.0f, juce::Font::plain));
    g.setFont(mono);
    g.drawText(formatGainText(gain_.convertFrom0to1(gain_.getValue())),
               juce::Rectangle<int>(0, 94, getWidth(), 14), juce::Justification::centred, false);

    // Bar: RMS fill from the bottom inside a dark well, 0 VU tick, clip cap at the top.
    const auto well = barBounds();
    g.setColour(juce::Colour(0xff050505));
    g.fillRoundedRectangle(well, 3.0f);

    const auto inner = well.reduced(2.0f, 2.0f);
    const float frac = meterFraction(meter_.getRmsDbfs());
    const float fillH = inner.getHeight() * frac;
    if (fillH > 0.5f) {
        juce::ColourGradient grad(juce::Colour(0xff46b464), 0.0f, inner.getBottom(), juce::Colour(0xffdc4a2c), 0.0f,
                                  inner.getY(), false);
        grad.addColour(meterFraction(dsp::kVuReferenceDbfs) * 0.96, juce::Colour(0xff46b464));
        grad.addColour(meterFraction(dsp::kVuReferenceDbfs) + 0.14, juce::Colour(0xffe3c247));
        g.setGradientFill(grad);
        g.fillRoundedRectangle(inner.getX(), inner.getBottom() - fillH, inner.getWidth(), fillH, 2.0f);
    }

    const float tickY = inner.getBottom() - inner.getHeight() * meterFraction(dsp::kVuReferenceDbfs);
    g.setColour(juce::Colour(0xaaffffff));
    g.fillRect(well.getX(), tickY - 0.5f, well.getWidth(), 1.0f);

    const auto cap = juce::Rectangle<float>(well.getX() + 2.0f, well.getY() + 2.0f, well.getWidth() - 4.0f, kCapHeight);
    g.setColour(meter_.getClip() ? juce::Colour(0xffe5352b) : juce::Colour(0xff2a1210));
    g.fillRoundedRectangle(cap, 1.5f);

    // Footer: reference note on IN, peak readout on OUT.
    g.setColour(theme::ioText);
    g.setFont(mono);
    const juce::String foot = label_ == "IN" ? "0VU=" + kMinus + "18" : formatPeakText(meter_.getPeakDbfs());
    g.drawText(foot, juce::Rectangle<int>(0, getHeight() - 16 - 14, getWidth(), 14), juce::Justification::centred, false);
}

}  // namespace potlab::gui
