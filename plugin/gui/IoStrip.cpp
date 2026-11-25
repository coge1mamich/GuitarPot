#include "plugin/gui/IoStrip.h"

#include "plugin/gui/Help.h"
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
    help::set(*this, label == "IN"
        ? "io.in"
        : "io.out");
    knob_.setParameter(&gain_);
    knob_.getProperties().set(PotLabLookAndFeel::kCompactProperty, true);
    addAndMakeVisible(knob_);
    // Typing a gain: double-click the readout.
    editor_.setMultiLine(false);
    editor_.setJustification(juce::Justification::centred);
    editor_.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 10.0f, juce::Font::plain)));
    editor_.setColour(juce::TextEditor::backgroundColourId, theme::panel);
    editor_.setColour(juce::TextEditor::textColourId, theme::text);
    editor_.setColour(juce::TextEditor::outlineColourId, theme::accent);
    editor_.setColour(juce::TextEditor::focusedOutlineColourId, theme::accent);
    editor_.onReturnKey = [this] { commitEditor(); };
    editor_.onEscapeKey = [this] { editor_.setVisible(false); };
    editor_.onFocusLost = [this] { editor_.setVisible(false); };
    addChildComponent(editor_);
    startTimerHz(30);
}

IoStrip::~IoStrip() { stopTimer(); }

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
    if (e.mods.isCommandDown() && readoutBounds().contains(e.getPosition())) {   // Cmd-click the readout: default gain
        gain_.beginChangeGesture();
        gain_.setValueNotifyingHost(gain_.getDefaultValue());
        gain_.endChangeGesture();
    }
}

void IoStrip::mouseDoubleClick(const juce::MouseEvent& e) {
    if (!e.mods.isCommandDown() && readoutBounds().contains(e.getPosition())) showEditor();
}

void IoStrip::showEditor() {
    editor_.setBounds(readoutBounds().reduced(6, 0).withHeight(16).translated(0, -1));
    editor_.setText(juce::String(gain_.convertFrom0to1(gain_.getValue()), 1), false);
    editor_.setVisible(true);
    editor_.grabKeyboardFocus();
    editor_.selectAll();
}

void IoStrip::commitEditor() {
    // Accept "-3", "-3.5", "+2 dB" and the U+2212 minus the readout itself uses.
    const auto text = editor_.getText().replace(kMinus, "-").retainCharacters("+-.0123456789");
    editor_.setVisible(false);
    if (text.containsAnyOf("0123456789")) {
        gain_.beginChangeGesture();
        gain_.setValueNotifyingHost(gain_.convertTo0to1(static_cast<float>(text.getDoubleValue())));
        gain_.endChangeGesture();
    }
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
