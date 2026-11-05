#include "plugin/gui/SettingsTabs.h"

#include <vector>

#include "circuit/Parts.h"
#include "plugin/Parameters.h"
#include "plugin/RecPresets.h"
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

    // The pickup selector as a list: five stops on a blade, rear / both / front on a 3-way guitar. Linked both ways to
    // the Position parameter (the selector on the guard).
    void addPosition() {
        posParam_ = apvts_.getParameter(ids::position);
        combo_.onChange = [this] {
            const int i = combo_.getSelectedItemIndex();
            if (posUpdating_ || posParam_ == nullptr || i < 0 || i >= static_cast<int>(posValues_.size())) return;
            posParam_->beginChangeGesture();
            posParam_->setValueNotifyingHost(posParam_->convertTo0to1(static_cast<float>(posValues_[static_cast<std::size_t>(i)])));
            posParam_->endChangeGesture();
        };
        addAndMakeVisible(combo_);
        syncPosition();
    }

    void addToggle(const char* id, const juce::String& text) {
        toggle_.setButtonText(text);
        toggle_.setColour(juce::ToggleButton::textColourId, theme::text);
        toggle_.setColour(juce::ToggleButton::tickColourId, theme::accent);
        toggle_.setColour(juce::ToggleButton::tickDisabledColourId, theme::dim);
        addAndMakeVisible(toggle_);
        buttonAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts_, id, toggle_);
    }

    // The Rec tab's preset row: an editable list of saved recording setups (pick one to load it, or type a name and
    // press Save), plus a Delete button.
    void addPresets(const RecPresetStore& store) {
        store_ = &store;
        name_.setText("Preset", juce::dontSendNotification);
        combo_.setEditableText(true);
        combo_.setTextWhenNothingSelected("Recording preset");
        combo_.onChange = [this] {
            if (combo_.getSelectedId() > 0) store_->load(combo_.getText(), apvts_);   // typing a new name loads nothing
        };
        addAndMakeVisible(combo_);
        button_.setButtonText("Save");
        button_.onClick = [this] {
            const auto used = store_->save(combo_.getText(), apvts_);
            if (used.isNotEmpty()) refreshPresets(used);
        };
        addAndMakeVisible(button_);
        deleteButton_.setButtonText("Del");
        deleteButton_.onClick = [this] {
            store_->remove(combo_.getText());
            refreshPresets({});
        };
        addAndMakeVisible(deleteButton_);
        refreshPresets({});
        presetRow_ = true;
        resized();
    }

    void refreshPresets(const juce::String& select) {
        combo_.clear(juce::dontSendNotification);
        const auto names = store_->names();
        for (int i = 0; i < names.size(); ++i) combo_.addItem(names[i], i + 1);
        combo_.setText(select, juce::dontSendNotification);   // selects the matching item, or just shows the text
    }

    // Several checkboxes sharing one row, side by side across the full width (no row label).
    void addToggles(std::initializer_list<std::pair<const char*, const char*>> items) {
        name_.setVisible(false);
        for (const auto& [id, text] : items) {
            auto t = std::make_unique<juce::ToggleButton>(text);
            t->setColour(juce::ToggleButton::textColourId, theme::text);
            t->setColour(juce::ToggleButton::tickColourId, theme::accent);
            t->setColour(juce::ToggleButton::tickDisabledColourId, theme::dim);
            addAndMakeVisible(*t);
            toggleAttachments_.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts_, id, *t));
            toggles_.push_back(std::move(t));
        }
        resized();
    }

    void addButton(const juce::String& text, std::function<void()> onClick) {
        button_.setButtonText(text);
        button_.onClick = std::move(onClick);
        addAndMakeVisible(button_);
    }

    // Width of the control column (the default 118 px leaves a 72 px slider).
    void setControlWidth(int w) { controlWidth_ = w; resized(); }

    void setRowEnabled(bool e) {
        setEnabled(e);
        setAlpha(e ? 1.0f : 0.38f);
    }

    // Marks the row when its value differs from `preset()` (a pickup value of the chosen guitar): a dot before the
    // label and a brighter label. Double-clicking the slider returns it to the preset.
    void setPreset(std::function<float()> preset) {
        preset_ = std::move(preset);
        name_.setBounds(0, 0, 0, 0);
        resized();
        refresh();
    }

    bool isEdited() const { return edited_; }

    void syncPosition() {
        const int guitar = juce::jlimit(0, circuit::kNumGuitars - 1,
                                        juce::roundToInt(apvts_.getRawParameterValue(ids::guitar)->load()));
        const bool three = circuit::kGuitars[static_cast<std::size_t>(guitar)].layout != circuit::Layout::fiveWay;
        if (!posBuilt_ || three != posThree_) {
            posBuilt_ = true;
            posThree_ = three;
            posUpdating_ = true;
            combo_.clear(juce::dontSendNotification);
            if (three) {
                posValues_ = { 5, 2, 1 };
                for (const char* n : { "Front", "Both", "Rear" }) combo_.addItem(n, combo_.getNumItems() + 1);
            } else {
                posValues_ = { 5, 4, 3, 2, 1 };
                for (const char* n : { "Front", "Front + Middle", "Middle", "Middle + Rear", "Rear" })
                    combo_.addItem(n, combo_.getNumItems() + 1);
            }
            posUpdating_ = false;
        }
        const int value = juce::roundToInt(posParam_->convertFrom0to1(posParam_->getValue()));
        int best = 0;   // the stop nearest to the parameter (a 3-way guitar has no stop at 3 or 4)
        for (std::size_t i = 1; i < posValues_.size(); ++i)
            if (std::abs(posValues_[i] - value) < std::abs(posValues_[best] - value)) best = static_cast<int>(i);
        posUpdating_ = true;
        combo_.setSelectedItemIndex(best, juce::dontSendNotification);
        posUpdating_ = false;
    }

    void refresh() {
        if (posParam_ != nullptr) syncPosition();
        if (param_ == nullptr) return;
        if (preset_) {
            const float p = preset_(), v = param_->convertFrom0to1(param_->getValue());
            const bool edited = std::abs(v - p) > 2e-3f * std::abs(p);
            slider_.setDoubleClickReturnValue(true, static_cast<double>(p));
            if (edited != edited_) {
                edited_ = edited;
                name_.setColour(juce::Label::textColourId, edited ? theme::accent : theme::text);
                repaint();
            }
        }
        value_.setText(fmt_ ? fmt_(param_->convertFrom0to1(param_->getValue())) : prettyUnits(param_->getCurrentValueAsText()),
                       juce::dontSendNotification);
    }

    void resized() override {
        auto r = getLocalBounds();
        if (presetRow_) {
            deleteButton_.setBounds(r.removeFromRight(38).withSizeKeepingCentre(38, 18));
            r.removeFromRight(4);
            button_.setBounds(r.removeFromRight(44).withSizeKeepingCentre(44, 18));
            r.removeFromRight(6);
            combo_.setBounds(r.removeFromRight(110));
            name_.setBounds(r);
            return;
        }
        if (!toggles_.empty()) {
            const int w = r.getWidth() / static_cast<int>(toggles_.size());
            for (auto& t : toggles_) t->setBounds(r.removeFromLeft(w));
            return;
        }
        const auto controls = r.removeFromRight(controlWidth_);
        if (preset_) r.removeFromLeft(9);   // room for the edited dot
        name_.setBounds(r);
        combo_.setBounds(controls);
        toggle_.setBounds(controls);
        button_.setBounds(controls.withSizeKeepingCentre(controls.getWidth(), 18));
        auto c = controls;
        value_.setBounds(c.removeFromRight(46));
        slider_.setBounds(c);
    }

    void paint(juce::Graphics& g) override {
        if (edited_) {
            g.setColour(theme::accent);
            g.fillEllipse(juce::Rectangle<float>(5.0f, 5.0f).withCentre({ 3.5f, static_cast<float>(getHeight()) * 0.5f }));
        }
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
    int controlWidth_ = 118;
    bool presetRow_ = false;
    const RecPresetStore* store_ = nullptr;
    juce::TextButton deleteButton_;
    juce::Label name_, value_;
    juce::ComboBox combo_;
    juce::Slider slider_;
    juce::TextButton button_;
    juce::ToggleButton toggle_;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles_;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> toggleAttachments_;
    juce::RangedAudioParameter* param_ = nullptr;
    juce::RangedAudioParameter* posParam_ = nullptr;
    std::vector<int> posValues_;
    bool posBuilt_ = false, posThree_ = false, posUpdating_ = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment_;
    Formatter fmt_;
    std::function<float()> preset_;
    bool edited_ = false;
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

    Row& position(const juce::String& label) { auto& r = add(label); r.addPosition(); return r; }
    Row& toggle(const juce::String& label, const char* id, const juce::String& text) { auto& r = add(label); r.addToggle(id, text); return r; }
    Row& presets(const RecPresetStore& s) { auto& r = add(""); r.addPresets(s); return r; }
    Row& toggles(std::initializer_list<std::pair<const char*, const char*>> items) { auto& r = add(""); r.addToggles(items); return r; }

    void refresh() { for (auto& r : rows_) r->refresh(); }
    void setRowEnabled(std::size_t index, bool e) { rows_[index]->setRowEnabled(e); }

    void setRowHeight(int h) { rowHeight_ = h; }
    void layoutFor(int width) {
        setSize(width, static_cast<int>(rows_.size()) * rowHeight_);
    }
    void resized() override {
        int y = 0;
        for (auto& r : rows_) { r->setBounds(0, y, getWidth(), rowHeight_); y += rowHeight_; }
    }

private:
    juce::AudioProcessorValueTreeState& apvts_;
    std::vector<std::unique_ptr<Row>> rows_;
    int rowHeight_ = kRowHeight;
};

SettingsTabs::SettingsTabs(juce::AudioProcessorValueTreeState& apvts) : apvts_(apvts), recPresets_(RecPresetStore::defaultDirectory()) {
    using namespace ids;
    for (auto& p : pages_) p = std::make_unique<Page>(apvts);

    auto knobValue = [](float v) { return juce::String(v, 1); };
    auto& main = *pages_[kMainTab];
    main.position("Recorded pickup");
    main.slider("Volume", volume, knobValue).setControlWidth(230);   // long bars: finer to set
    main.slider("Master tone", tone, knobValue).setControlWidth(230);
    // Pickup bypass = "Pot only" (pickup resonance damped away); vol / tone bypass = the pulled-up pots.
    main.toggles({ { pickupMode, "Pickup bypass" }, { volumeUp, "Vol bypass" }, { toneUp, "Tone bypass" } });

    auto& wiring = *pages_[kWiringTab];
    wiring.choice("Treble bleed", tbType);
    wiring.slider("TB cap", tbCap);
    wiring.slider("TB resistor", tbRes);
    wiring.choice("Volume pot", volPotValue);
    wiring.choice("Volume taper", volPotTaper);
    wiring.choice("Tone pot", tonePotValue);
    wiring.choice("Tone taper", tonePotTaper);
    wiring.slider("Cable", cableLen, [](float v) { return juce::String(v, 1) + " m"; });

    auto& parts = *pages_[kPartsTab];
    parts.choice("Tone cap", tone1CapValue);
    parts.choice("Tone cap type", tone1CapType);
    parts.slider("Tone cap dev.", tone1CapDev);

    auto& rec = *pages_[kRecTab];
    rec.presets(recPresets_);
    rec.choice("Guitar vol pot", recVolPot);
    rec.choice("Guitar tone pot", recTonePot);
    rec.choice("Guitar tone cap", recToneCap);
    rec.slider("Guitar cable", recCableLen, [](float v) { return juce::String(v, 1) + " m"; });
    rec.choice("Interface input Z", recInputZ);
    rec.slider("Custom input Z", recInputZCustom);

    auto& adv = *pages_[kAdvTab];
    static constexpr const char* kNames[] { "Front", "Middle", "Rear" };
    for (std::size_t p = 0; p < kPickupParamIds.size(); ++p) {
        const juce::String n(kNames[p]);
        const char* const fields[3] { " L", " R", " Cp" };
        for (std::size_t k = 0; k < 3; ++k) {
            Row::Formatter fmt;
            if (k == 0) fmt = [](float v) { return juce::String(v, 2) + " H"; };
            adv.slider(n + fields[k], kPickupParamIds[p][k], fmt).setPreset([this, p, k] {
                return pickupPresetValue(static_cast<int>(std::lround(apvts_.getRawParameterValue(ids::guitar)->load())), p, k);
            });
        }
    }
    adv.add("").addButton("Reset pickups", [this] { resetPickupParams(apvts_); });

    static constexpr const char* kTitles[kNumTabs] { "Main", "Wiring", "Parts", "Rec", "Adv" };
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

    for (const char* id : { tbType, recInputZ, tone1CapType, tbCap, tbRes, tone1CapDev, guitar, position }) {
        apvts_.addParameterListener(id, this);
        listened_.emplace_back(id);
    }
    for (const auto& pickup : kPickupParamIds)
        for (const char* id : pickup) {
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
    const bool edited = anyPickupEdited(apvts_);
    if (edited != pickupsEdited_) {
        pickupsEdited_ = edited;
        repaint();
    }
    // Enable/disable dependent rows (spec 5.3 / 5.4).
    const int tb = juce::roundToInt(apvts_.getRawParameterValue(ids::tbType)->load());   // 0 None, 1 Cap, 2 Cap||R, 3 Cap+R
    const int inZ = juce::roundToInt(apvts_.getRawParameterValue(ids::recInputZ)->load());   // 3 = Custom
    pages_[kWiringTab]->setRowEnabled(2, tb != 0);                 // TB cap: unused with no treble bleed
    pages_[kWiringTab]->setRowEnabled(3, tb == 2 || tb == 3);      // TB resistor: only with Cap || R / Cap + R
    pages_[kRecTab]->setRowEnabled(6, inZ == 3);                // custom input Z only when Custom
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

// A dot at the top right of the Adv tab while any pickup value differs from the chosen guitar's.
void SettingsTabs::paintOverChildren(juce::Graphics& g) {
    if (!pickupsEdited_) return;
    const auto b = tabButtons_[kAdvTab].getBounds();
    g.setColour(theme::accent);
    g.fillEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre({ static_cast<float>(b.getRight()) - 9.0f, static_cast<float>(b.getY()) + 8.0f }));
}

void SettingsTabs::paint(juce::Graphics& g) {
    g.setColour(theme::panelLine);
    g.fillRect(0, kTabHeight - 1, getWidth(), 1);
}

}  // namespace potlab::gui
