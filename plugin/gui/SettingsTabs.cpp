#include "plugin/gui/SettingsTabs.h"

#include "plugin/Parameters.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

namespace {
// Parameter strings use ASCII units ("kOhm", "uF"); show the proper symbols.
juce::String prettyUnits(juce::String s) { return s.replace("Ohm", juce::String::fromUTF8("\xce\xa9")).replace("uF", juce::String::fromUTF8("\xc2\xb5" "F")); }
}  // namespace

// One "label ... control" row with a dashed separator below.
class SettingsTabs::Row : public juce::Component {
public:
    using Formatter = std::function<juce::String(float)>;

    Row(juce::AudioProcessorValueTreeState& apvts, const juce::String& label) : apvts_(apvts) {
        name_.setText(label, juce::dontSendNotification);
        name_.setFont(PotLabLookAndFeel::sansFont(11.0f));
        name_.setColour(juce::Label::textColourId, theme::text);
        name_.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(name_);
    }

    void addChoice(const char* id) {
        auto* p = dynamic_cast<juce::AudioParameterChoice*>(apvts_.getParameter(id));
        jassert(p != nullptr);
        for (int i = 0; i < p->choices.size(); ++i) combo_.addItem(prettyUnits(p->choices[i]), i + 1);
        addAndMakeVisible(combo_);
        comboAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts_, id, combo_);
    }

    void addSlider(const char* id, Formatter fmt = {}) {
        param_ = apvts_.getParameter(id);
        fmt_ = std::move(fmt);
        slider_.setSliderStyle(juce::Slider::LinearHorizontal);
        slider_.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        addAndMakeVisible(slider_);
        value_.setFont(PotLabLookAndFeel::sansFont(11.0f));
        value_.setColour(juce::Label::textColourId, theme::accent);
        value_.setJustificationType(juce::Justification::centredRight);
        value_.setBorderSize(juce::BorderSize<int>(0));
        value_.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(value_);
        sliderAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts_, id, slider_);
        slider_.onValueChange = [this] { refresh(); };
        refresh();
    }

    void addButton(const juce::String& text, std::function<void()> onClick) {
        button_.setButtonText(text);
        button_.onClick = std::move(onClick);
        addAndMakeVisible(button_);
    }

    void setRowEnabled(bool e) {
        setEnabled(e);
        setAlpha(e ? 1.0f : 0.38f);
    }

    void refresh() {
        if (param_ == nullptr) return;
        value_.setText(fmt_ ? fmt_(param_->convertFrom0to1(param_->getValue())) : prettyUnits(param_->getCurrentValueAsText()),
                       juce::dontSendNotification);
    }

    void resized() override {
        auto r = getLocalBounds();
        constexpr int kControlW = 118;
        const auto controls = r.removeFromRight(kControlW);
        name_.setBounds(r);
        combo_.setBounds(controls);
        button_.setBounds(controls.withSizeKeepingCentre(controls.getWidth(), 18));
        auto c = controls;
        value_.setBounds(c.removeFromRight(46));
        slider_.setBounds(c);
    }

    void paint(juce::Graphics& g) override {
        g.setColour(theme::panelLine);
        juce::Path line;
        line.startNewSubPath(0.0f, static_cast<float>(getHeight()) - 0.5f);
        line.lineTo(static_cast<float>(getWidth()), static_cast<float>(getHeight()) - 0.5f);
        juce::Path dashed;
        const float dashes[] { 2.0f, 2.0f };
        juce::PathStrokeType(1.0f).createDashedStroke(dashed, line, dashes, 2);
        g.fillPath(dashed);
    }

private:
    juce::AudioProcessorValueTreeState& apvts_;
    juce::Label name_, value_;
    juce::ComboBox combo_;
    juce::Slider slider_;
    juce::TextButton button_;
    juce::RangedAudioParameter* param_ = nullptr;
    Formatter fmt_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment_;
};

// The scrolled content of one tab.
class SettingsTabs::Page : public juce::Component {
public:
    explicit Page(juce::AudioProcessorValueTreeState& apvts) : apvts_(apvts) {}

    Row& add(const juce::String& label) {
        rows_.push_back(std::make_unique<Row>(apvts_, label));
        addAndMakeVisible(*rows_.back());
        return *rows_.back();
    }
    Row& choice(const juce::String& label, const char* id) { auto& r = add(label); r.addChoice(id); return r; }
    Row& slider(const juce::String& label, const char* id, Row::Formatter f = {}) { auto& r = add(label); r.addSlider(id, std::move(f)); return r; }

    void refresh() { for (auto& r : rows_) r->refresh(); }
    void setRowEnabled(std::size_t index, bool e) { rows_[index]->setRowEnabled(e); }

    void layoutFor(int width) {
        setSize(width, static_cast<int>(rows_.size()) * kRowHeight);
    }
    void resized() override {
        int y = 0;
        for (auto& r : rows_) { r->setBounds(0, y, getWidth(), kRowHeight); y += kRowHeight; }
    }

private:
    juce::AudioProcessorValueTreeState& apvts_;
    std::vector<std::unique_ptr<Row>> rows_;
};

SettingsTabs::SettingsTabs(juce::AudioProcessorValueTreeState& apvts) : apvts_(apvts) {
    using namespace ids;
    for (auto& p : pages_) p = std::make_unique<Page>(apvts);

    auto& wiring = *pages_[0];
    wiring.choice("Pickup resonance", pickupMode);
    wiring.choice("Tone wiring", toneWiring);
    wiring.choice("Treble bleed", tbType);
    wiring.slider("TB cap", tbCap);
    wiring.slider("TB resistor", tbRes);
    wiring.choice("Volume pot", volPotValue);
    wiring.choice("Volume taper", volPotTaper);
    wiring.choice("Tone pot", tonePotValue);
    wiring.choice("Tone taper", tonePotTaper);
    wiring.slider("Cable", cableLen, [](float v) { return juce::String(v, 1) + " m"; });

    auto& parts = *pages_[1];
    parts.choice("Front cap", tone1CapValue);
    parts.choice("Front type", tone1CapType);
    parts.slider("Front dev.", tone1CapDev);
    parts.choice("Middle cap", tone2CapValue);
    parts.choice("Middle type", tone2CapType);
    parts.slider("Middle dev.", tone2CapDev);

    auto& rec = *pages_[2];
    rec.choice("Guitar vol pot", recVolPot);
    rec.choice("Guitar tone pot", recTonePot);
    rec.choice("Guitar tone cap", recToneCap);
    rec.slider("Guitar cable", recCableLen, [](float v) { return juce::String(v, 1) + " m"; });
    rec.choice("Interface input Z", recInputZ);
    rec.slider("Custom input Z", recInputZCustom);

    auto& adv = *pages_[3];
    static constexpr const char* kNames[] { "Front", "Middle", "Rear" };
    for (std::size_t p = 0; p < kPickupParamIds.size(); ++p) {
        const juce::String n(kNames[p]);
        adv.slider(n + " L", kPickupParamIds[p][0], [](float v) { return juce::String(v, 2) + " H"; });
        adv.slider(n + " R", kPickupParamIds[p][1]);
        adv.slider(n + " Cp", kPickupParamIds[p][2]);
    }
    adv.add("").addButton("Reset pickups", [this] { resetPickupParams(apvts_); });

    static constexpr const char* kTitles[kNumTabs] { "Wiring", "Parts", "Recording", "Adv" };
    for (int i = 0; i < kNumTabs; ++i) {
        auto& b = tabButtons_[static_cast<std::size_t>(i)];
        b.setButtonText(kTitles[i]);
        b.getProperties().set(PotLabLookAndFeel::kTabProperty, true);
        b.setClickingTogglesState(false);
        b.onClick = [this, i] { setActiveTab(i); };
        addAndMakeVisible(b);

        auto vp = std::make_unique<juce::Viewport>();
        vp->setViewedComponent(pages_[static_cast<std::size_t>(i)].get(), false);
        vp->setScrollBarsShown(true, false);
        vp->setScrollBarThickness(6);
        addChildComponent(*vp);
        viewports_[static_cast<std::size_t>(i)] = std::move(vp);
    }

    for (const char* id : { tbType, recInputZ, tone1CapType, tone2CapType, tbCap, tbRes, tone1CapDev, tone2CapDev }) {
        apvts_.addParameterListener(id, this);
        listened_.emplace_back(id);
    }
    setActiveTab(0);
    refreshAll();
    startTimerHz(30);
}

SettingsTabs::~SettingsTabs() {
    for (const auto& id : listened_) apvts_.removeParameterListener(id, this);
    stopTimer();
}

void SettingsTabs::setActiveTab(int index) {
    active_ = juce::jlimit(0, kNumTabs - 1, index);
    for (int i = 0; i < kNumTabs; ++i) {
        viewports_[static_cast<std::size_t>(i)]->setVisible(i == active_);
        tabButtons_[static_cast<std::size_t>(i)].setToggleState(i == active_, juce::dontSendNotification);
    }
}

void SettingsTabs::refreshAll() {
    for (auto& p : pages_) p->refresh();
    // Enable/disable dependent rows (spec 5.3 / 5.4).
    const int tb = juce::roundToInt(apvts_.getRawParameterValue(ids::tbType)->load());   // 0 None, 1 Cap, 2 Cap||R, 3 Cap+R
    const int inZ = juce::roundToInt(apvts_.getRawParameterValue(ids::recInputZ)->load());   // 3 = Custom
    pages_[0]->setRowEnabled(2, tb != 0);                 // TB cap: unused with no treble bleed
    pages_[0]->setRowEnabled(3, tb == 2 || tb == 3);      // TB resistor: only with Cap || R / Cap + R
    pages_[2]->setRowEnabled(5, inZ == 3);                // custom input Z only when Custom
}

void SettingsTabs::timerCallback() {
    if (dirty_.exchange(false, std::memory_order_relaxed)) refreshAll();
}

void SettingsTabs::resized() {
    auto r = getLocalBounds();
    auto strip = r.removeFromTop(kTabHeight);
    const int w = strip.getWidth() / kNumTabs;
    for (auto& b : tabButtons_) b.setBounds(strip.removeFromLeft(w));
    r.reduce(6, 3);
    for (std::size_t i = 0; i < kNumTabs; ++i) {
        viewports_[i]->setBounds(r);
        pages_[i]->layoutFor(r.getWidth() - 9);
    }
}

void SettingsTabs::paint(juce::Graphics& g) {
    g.setColour(theme::panelLine);
    g.fillRect(0, kTabHeight - 1, getWidth(), 1);
}

}  // namespace potlab::gui
