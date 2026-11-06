#include "plugin/gui/SettingsTabs.h"

#include <cmath>
#include <vector>

#include "circuit/Parts.h"
#include "plugin/Parameters.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

namespace {
// A slider whose Cmd-click (Ctrl-click off macOS) returns it to its default instead of starting a drag.
class CmdResetSlider : public juce::Slider {
public:
    std::function<void()> onReset;

    void mouseDown(const juce::MouseEvent& e) override {
        swallow_ = e.mods.isCommandDown();
        if (swallow_) { if (onReset) onReset(); return; }
        juce::Slider::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override { if (!swallow_) juce::Slider::mouseDrag(e); }
    void mouseUp(const juce::MouseEvent& e) override { if (!swallow_) juce::Slider::mouseUp(e); swallow_ = false; }

private:
    bool swallow_ = false;
};

// A typed value: a number with an optional SI prefix (p n u/µ k M) and unit; with no prefix the number is in
// `defaultScale` (the unit the row displays). NaN when there is no number.
double parseSi(const juce::String& text, double defaultScale) {
    const auto t = text.trim();
    int i = 0;
    while (i < t.length() && juce::String("+-0123456789.").containsChar(t[i])) ++i;
    if (i == 0) return std::nan("");
    const double n = t.substring(0, i).getDoubleValue();
    const auto rest = t.substring(i).trim();
    double scale = defaultScale;
    if (rest.isNotEmpty()) {
        const auto c = rest[0];
        if (c == 'p') scale = 1e-12;
        else if (c == 'n') scale = 1e-9;
        else if (c == 'u' || c == 0xB5) scale = 1e-6;
        else if (c == 'k' || c == 'K') scale = 1e3;
        else if (c == 'M') scale = 1e6;
    }
    return n * scale;
}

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

    // A push-to-flip A / B taper button at the right end of a slider row.
    void addExtraTaper(const char* id) {
        taperParam_ = dynamic_cast<juce::AudioParameterChoice*>(apvts_.getParameter(id));
        jassert(taperParam_ != nullptr);
        taperButton_.onClick = [this] { setChoice(*taperParam_, taperParam_->getIndex() == 0 ? 1 : 0); };
        addAndMakeVisible(taperButton_);
        resized();
        refresh();
    }

    // An on / off button at the right end of a slider row (the treble bleed).
    void addExtraButton(const char* id, const juce::String& text) {
        extraButton_.setButtonText(text);
        extraButton_.setClickingTogglesState(true);
        extraButton_.getProperties().set(PotLabLookAndFeel::kFillWhenOnProperty, true);
        addAndMakeVisible(extraButton_);
        extraButtonAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts_, id, extraButton_);
        extraButton_.onStateChange = [this] { styleExtraButton(); };
        styleExtraButton();
        resized();
    }

    // Filled with the accent colour while on, like the A / B buttons.
    void styleExtraButton() { extraButton_.repaint(); }

    // A drop-down at the right end of a slider row, for a choice that goes with it (the pot's resistance).
    void addExtraChoice(const char* id, const juce::String& caption = {}, int width = 58) {
        extraWidth_ = width;
        if (caption.isNotEmpty()) {
            extraCaption_.setText(caption, juce::dontSendNotification);
            extraCaption_.setFont(PotLabLookAndFeel::sansFont(9.5f));
            extraCaption_.setColour(juce::Label::textColourId, theme::dim);
            extraCaption_.setJustificationType(juce::Justification::centredLeft);
            extraCaption_.setBorderSize(juce::BorderSize<int>(0, 6, 0, 0));
            extraCaption_.setInterceptsMouseClicks(false, false);
            addAndMakeVisible(extraCaption_);
        }
        auto* p = dynamic_cast<juce::AudioParameterChoice*>(apvts_.getParameter(id));
        jassert(p != nullptr);
        for (int i = 0; i < p->choices.size(); ++i) extra_.addItem(prettyUnits(p->choices[i]), i + 1);
        addAndMakeVisible(extra_);
        extraAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts_, id, extra_);
        resized();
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
        slider_.onReset = [this] {   // the guitar's own value for a pickup row, else the parameter's default
            const double d = preset_ ? static_cast<double>(preset_())
                                     : static_cast<double>(param_->convertFrom0to1(param_->getDefaultValue()));
            slider_.setValue(d, juce::sendNotificationSync);
        };
        value_.setEditable(false, true, false);   // double-click the number to type a value
        value_.setColour(juce::Label::textWhenEditingColourId, theme::text);
        value_.setColour(juce::Label::backgroundWhenEditingColourId, theme::panel);
        value_.setColour(juce::Label::outlineWhenEditingColourId, theme::accent);
        value_.onTextChange = [this] { commitTyped(); };
        value_.addMouseListener(this, false);   // Cmd-click on the number: back to the default (see mouseDown)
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

    // A box at the head of the row that bypasses what the row sets: ticked = active (the parameter is the bypass flag, so
    // the box shows its inverse), unticked = bypassed, with the row's label dimmed.
    void addLeadToggle(const char* id) {
        auto* param = apvts_.getParameter(id);
        jassert(param != nullptr);
        lead_.setColour(juce::ToggleButton::tickColourId, theme::accent);
        lead_.setTooltip("Tick = on, untick = bypass");
        addAndMakeVisible(lead_);
        leadAttachment_ = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            const bool bypassed = v > 0.5f;
            lead_.setToggleState(!bypassed, juce::dontSendNotification);
            name_.setColour(juce::Label::textColourId, bypassed ? theme::dim : theme::text);
        });
        lead_.onClick = [this] { leadAttachment_->setValueAsCompleteGesture(lead_.getToggleState() ? 0.0f : 1.0f); };
        leadAttachment_->sendInitialUpdate();
        resized();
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

    // A group title: small accent-coloured caps with a solid rule, no control.
    // Clicking it folds or unfolds the rows below (onToggle runs after the state flips).
    void addHeader(std::function<void()> onToggle) {
        header_ = true;
        onToggle_ = std::move(onToggle);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        name_.setText(name_.getText().toUpperCase(), juce::dontSendNotification);
        name_.setFont(PotLabLookAndFeel::sansFont(9.5f));
        name_.setColour(juce::Label::textColourId, theme::accent);
    }

    void addButton(const juce::String& text, std::function<void()> onClick) {
        button_.setButtonText(text);
        button_.onClick = std::move(onClick);
        addAndMakeVisible(button_);
    }

    // A short dim note after the row's label.
    void setHint(const juce::String& text) {
        hint_.setText(text, juce::dontSendNotification);
        hint_.setFont(PotLabLookAndFeel::sansFont(9.5f));
        hint_.setColour(juce::Label::textColourId, theme::dim);
        hint_.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(hint_);
        resized();
    }

    // How a typed value becomes the parameter's plain value (NaN = not a number). Default: the parameter's own parser.
    void setParser(std::function<double(const juce::String&)> p) { parser_ = std::move(p); }

    // A pot's value as radio buttons plus its taper as a push-to-flip A / B button, all on one row.
    void addPotAndTaper(const char* potId, const char* taperId) {
        taperParam_ = dynamic_cast<juce::AudioParameterChoice*>(apvts_.getParameter(taperId));
        jassert(taperParam_ != nullptr);
        addRadios(potId, 244, false);
        taperButton_.onClick = [this] {
            setChoice(*taperParam_, taperParam_->getIndex() == 0 ? 1 : 0);
        };
        addAndMakeVisible(taperButton_);
        resized();
        refresh();
    }

    // A choice parameter as a row of radio buttons across `width` px; `dropUnit` leaves the "uF" off the labels (the
    // row label carries it).
    void addRadios(const char* id, int width, bool dropUnit = true) {
        controlWidth_ = width;
        potParam_ = dynamic_cast<juce::AudioParameterChoice*>(apvts_.getParameter(id));
        jassert(potParam_ != nullptr);
        static int nextGroup = 4100;
        const int group = nextGroup++;
        for (int i = 0; i < potParam_->choices.size(); ++i) {
            const auto text = dropUnit ? potParam_->choices[i].replace("uF", "") : prettyUnits(potParam_->choices[i]);
            auto b = std::make_unique<juce::ToggleButton>(text);
            b->setRadioGroupId(group);
            b->setColour(juce::ToggleButton::textColourId, theme::text);
            b->setColour(juce::ToggleButton::tickColourId, theme::accent);
            b->setColour(juce::ToggleButton::tickDisabledColourId, theme::dim);
            b->onClick = [this, i] {
                if (updatingPot_ || !radios_[static_cast<std::size_t>(i)]->getToggleState()) return;
                setChoice(*potParam_, i);
            };
            addAndMakeVisible(*b);
            radios_.push_back(std::move(b));
        }
        resized();
        refresh();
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
                for (const char* n : { "Front", "Both", "Rear" }) combo_.addItem(juce::String(n) + " PU", combo_.getNumItems() + 1);
            } else {
                posValues_ = { 5, 4, 3, 2, 1 };
                for (const char* n : { "Front", "Front + Middle", "Middle", "Middle + Rear", "Rear" })
                    combo_.addItem(juce::String(n) + " PU", combo_.getNumItems() + 1);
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

    void commitTyped() {
        if (param_ == nullptr) return;
        const auto text = value_.getText();
        double plain = std::nan("");
        if (parser_) plain = parser_(text);
        else plain = static_cast<double>(param_->convertFrom0to1(param_->getValueForText(text)));
        if (!std::isnan(plain)) slider_.setValue(plain, juce::sendNotificationSync);   // clamped to the slider's range
        refresh();   // shows the value actually taken (or restores the old one)
    }

    static void setChoice(juce::AudioParameterChoice& p, int index) {
        p.beginChangeGesture();
        p.setValueNotifyingHost(p.convertTo0to1(static_cast<float>(index)));
        p.endChangeGesture();
    }

    void refresh() {
        if (extraButton_.isVisible()) styleExtraButton();
        if (potParam_ != nullptr) {
            updatingPot_ = true;
            for (std::size_t i = 0; i < radios_.size(); ++i)
                radios_[i]->setToggleState(static_cast<int>(i) == potParam_->getIndex(), juce::dontSendNotification);
            updatingPot_ = false;
        }
        if (taperParam_ != nullptr) taperButton_.setButtonText("Taper " + taperParam_->getCurrentChoiceName());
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
        if (value_.isBeingEdited()) return;
        value_.setText(fmt_ ? fmt_(param_->convertFrom0to1(param_->getValue())) : prettyUnits(param_->getCurrentValueAsText()),
                       juce::dontSendNotification);
    }

    bool isCollapsed() const { return collapsed_; }

    void mouseDown(const juce::MouseEvent& e) override {
        if (e.eventComponent == &value_ && e.mods.isCommandDown() && slider_.onReset) slider_.onReset();
    }

    void mouseUp(const juce::MouseEvent& e) override {
        if (!header_ || !getLocalBounds().contains(e.getPosition()) || e.mouseWasDraggedSinceMouseDown()) return;
        collapsed_ = !collapsed_;
        repaint();
        if (onToggle_) onToggle_();
    }

    void resized() override {
        auto r = getLocalBounds();
        if (header_) {
            name_.setBounds(r.withTrimmedLeft(14));
            return;
        }
        if (!toggles_.empty()) {
            const int w = r.getWidth() / static_cast<int>(toggles_.size());
            for (auto& t : toggles_) t->setBounds(r.removeFromLeft(w));
            return;
        }
        if (!radios_.empty()) {
            auto c = r.removeFromRight(controlWidth_);
            name_.setBounds(r);
            if (taperParam_ != nullptr) taperButton_.setBounds(c.removeFromRight(64).withSizeKeepingCentre(60, 18));
            const int w = c.getWidth() / static_cast<int>(radios_.size());
            for (auto& b : radios_) b->setBounds(c.removeFromLeft(w));
            return;
        }
        auto controls = r.removeFromRight(controlWidth_);
        if (extraButton_.isVisible()) {
            extraButton_.setBounds(controls.removeFromRight(88).withSizeKeepingCentre(88, 18));
            dividerX_ = extraButton_.getX() - 5;
            controls.removeFromRight(8);
        }
        if (extra_.isVisible() && taperParam_ != nullptr) {   // the taper button, right of the pot drop-down
            taperButton_.setBounds(controls.removeFromRight(54).withSizeKeepingCentre(46, 15));
            controls.removeFromRight(4);
        }
        if (extra_.isVisible()) {
            extra_.setBounds(controls.removeFromRight(extraWidth_).withSizeKeepingCentre(extraWidth_, 22));
            if (extraCaption_.isVisible()) {
                extraCaption_.setBounds(controls.removeFromRight(34));
                dividerX_ = extraCaption_.getX();
                controls.removeFromRight(4);   // clear of the divider
            } else {
                controls.removeFromRight(4);
                dividerX_ = extra_.getX() + 8;   // midway between the value text and the drop-down text
            }
        }
        if (lead_.isVisible()) lead_.setBounds(r.removeFromLeft(22).withSizeKeepingCentre(20, 20));
        if (preset_) r.removeFromLeft(9);   // room for the edited dot
        name_.setBounds(r);
        if (hint_.getText().isNotEmpty()) {
            const int w = name_.getFont().getStringWidth(name_.getText()) + 14;
            hint_.setBounds(r.withTrimmedLeft(w));
        }
        if (param_ != nullptr && toggle_.isVisible()) {   // a slider with a bypass box before it
            auto c = controls;
            toggle_.setBounds(c.removeFromLeft(78));
            value_.setBounds(c.removeFromRight(46));
            slider_.setBounds(c);
            return;
        }
        combo_.setBounds(controls);
        toggle_.setBounds(controls);
        button_.setBounds(controls.withSizeKeepingCentre(controls.getWidth(), 18));
        auto c = controls;
        value_.setBounds(c.removeFromRight(extraButton_.isVisible() ? 38 : !extra_.isVisible() ? 46 : extraCaption_.isVisible() ? 38 : 27));
        slider_.setBounds(c);
    }

    void paint(juce::Graphics& g) override {
        if (edited_) {
            g.setColour(theme::accent);
            g.fillEllipse(juce::Rectangle<float>(5.0f, 5.0f).withCentre({ 3.5f, static_cast<float>(getHeight()) * 0.5f }));
        }
        g.setColour(theme::panelLine);
        if (header_) {
            g.fillRect(0, getHeight() - 1, getWidth(), 1);
            g.setColour(theme::accent);
            const float cy = static_cast<float>(getHeight()) * 0.5f;
            juce::Path arrow;   // right when folded, down when open
            if (collapsed_) arrow.addTriangle(3.0f, cy - 4.0f, 3.0f, cy + 4.0f, 9.0f, cy);
            else arrow.addTriangle(2.0f, cy - 3.0f, 10.0f, cy - 3.0f, 6.0f, cy + 3.0f);
            g.fillPath(arrow);
            return;
        }
        juce::Path line;
        line.startNewSubPath(0.0f, static_cast<float>(getHeight()) - 0.5f);
        line.lineTo(static_cast<float>(getWidth()), static_cast<float>(getHeight()) - 0.5f);
        juce::Path dashed;
        const float dashes[] { 2.0f, 2.0f };
        juce::PathStrokeType(1.0f).createDashedStroke(dashed, line, dashes, 2);
        g.fillPath(dashed);
        if (extra_.isVisible() || extraButton_.isVisible()) {   // a thin divider between the value and the drop-down
            const int x = dividerX_;
            g.setColour(theme::panelLine);
            g.fillRect(x, getHeight() / 2 - 6, 1, 12);
        }
    }

private:
    juce::AudioProcessorValueTreeState& apvts_;
    int controlWidth_ = 118;
    juce::Label name_, value_, hint_;
    juce::ComboBox combo_, extra_;
    juce::Label extraCaption_;
    juce::TextButton extraButton_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> extraButtonAttachment_;
    int extraWidth_ = 58, dividerX_ = 0;
    CmdResetSlider slider_;
    juce::TextButton button_;
    juce::ToggleButton toggle_;
    juce::ToggleButton lead_;   // a box before the label: ticked = in the circuit, unticked = bypassed
    std::unique_ptr<juce::ParameterAttachment> leadAttachment_;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles_;
    std::vector<std::unique_ptr<juce::ToggleButton>> radios_;
    juce::TextButton taperButton_;
    juce::AudioParameterChoice* potParam_ = nullptr;
    juce::AudioParameterChoice* taperParam_ = nullptr;
    bool updatingPot_ = false;
    std::function<double(const juce::String&)> parser_;
    bool header_ = false, collapsed_ = false;
    std::function<void()> onToggle_;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> toggleAttachments_;
    juce::RangedAudioParameter* param_ = nullptr;
    juce::RangedAudioParameter* posParam_ = nullptr;
    std::vector<int> posValues_;
    bool posBuilt_ = false, posThree_ = false, posUpdating_ = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment_;
    Formatter fmt_;
    std::function<float()> preset_;
    bool edited_ = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment_, extraAttachment_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment_;
};

// The scrolled content of one tab.
class SettingsTabs::Page : public juce::Component {
public:
    explicit Page(juce::AudioProcessorValueTreeState& apvts) : apvts_(apvts) {}

    Row& add(const juce::String& label) {
        rows_.push_back(std::make_unique<Row>(apvts_, label));
        group_.push_back(group_.empty() ? -1 : currentGroup_);
        hiddenRow_.push_back(false);
        addAndMakeVisible(*rows_.back());
        return *rows_.back();
    }
    Row& choice(const juce::String& label, const char* id) { auto& r = add(label); r.addChoice(id); return r; }
    Row& slider(const juce::String& label, const char* id, Row::Formatter f = {}) {
        auto& r = add(label);
        r.addSlider(id, std::move(f));
        if (sliderWidth_ > 0) r.setControlWidth(sliderWidth_);
        return r;
    }
    void setSliderWidth(int w) { sliderWidth_ = w; }   // control width given to the sliders added after this call

    // A foldable group title: the rows added after it belong to it until the next header.
    Row& header(const juce::String& label) {
        const int index = static_cast<int>(rows_.size());
        currentGroup_ = index;
        auto& r = add(label);
        group_.back() = -1;   // a header is never hidden
        r.addHeader([this] { layoutFor(width_); });
        return r;
    }
    Row& radios(const juce::String& label, const char* id, int width) { auto& r = add(label); r.addRadios(id, width); return r; }
    Row& potAndTaper(const juce::String& label, const char* potId, const char* taperId) { auto& r = add(label); r.addPotAndTaper(potId, taperId); return r; }
    Row& position(const juce::String& label) { auto& r = add(label); r.addPosition(); return r; }
    Row& toggle(const juce::String& label, const char* id, const juce::String& text) { auto& r = add(label); r.addToggle(id, text); return r; }
    Row& toggles(std::initializer_list<std::pair<const char*, const char*>> items) { auto& r = add(""); r.addToggles(items); return r; }

    Row& rowAt(std::size_t i) { return *rows_[i]; }
    void refresh() { for (auto& r : rows_) r->refresh(); }
    void setRowEnabled(std::size_t index, bool e) { rows_[index]->setRowEnabled(e); }
    void setRowHidden(std::size_t index, bool h) {
        if (hiddenRow_[index] == h) return;
        hiddenRow_[index] = h;
        layoutFor(width_);
    }

    void setRowHeight(int h) { rowHeight_ = h; }
    void layoutFor(int width) {
        width_ = width;
        int visible = 0;
        for (std::size_t i = 0; i < rows_.size(); ++i) {
            const bool hidden = hiddenRow_[i] || (group_[i] >= 0 && rows_[static_cast<std::size_t>(group_[i])]->isCollapsed());
            rows_[i]->setVisible(!hidden);
            if (!hidden) ++visible;
        }
        setSize(width, visible * rowHeight_);
        resized();
    }
    void resized() override {
        int y = 0;
        for (auto& r : rows_) {
            if (!r->isVisible()) continue;
            r->setBounds(0, y, getWidth(), rowHeight_);
            y += rowHeight_;
        }
    }

private:
    juce::AudioProcessorValueTreeState& apvts_;
    std::vector<std::unique_ptr<Row>> rows_;
    std::vector<bool> hiddenRow_;
    std::vector<int> group_;  // per row: the row index of the header it belongs to, -1 for none / headers
    int currentGroup_ = -1, width_ = 0;
    int rowHeight_ = kRowHeight;
    int sliderWidth_ = 0;
};

SettingsTabs::SettingsTabs(juce::AudioProcessorValueTreeState& apvts) : apvts_(apvts) {
    using namespace ids;
    for (auto& p : pages_) p = std::make_unique<Page>(apvts);

    auto knobValue = [](float v) { return juce::String(v, 1); };
    auto& main = *pages_[kMainTab];
    main.setRowHeight(19);   // six rows on the Gretsch: slightly tighter than the other page
    main.position("Recorded with").setHint("resonance only");   // not the pickup being played: the one the DI was recorded with
    main.slider("Volume", volume, knobValue).setControlWidth(236);
    main.slider("Tone", tone, knobValue).setControlWidth(236);
    main.rowAt(1).addExtraChoice(volPotValue);   
    main.rowAt(2).addExtraChoice(tonePotValue);
    main.rowAt(1).addExtraTaper(volPotTaper);
    main.rowAt(2).addExtraTaper(tonePotTaper);
    // The box before each row is its bypass: Recorded with = "Pot only" (pickup resonance damped away); Volume / Tone = the pulled-up pots;
    // Cable = the cable's own bypass.
    main.rowAt(0).addLeadToggle(pickupMode);
    main.rowAt(1).addLeadToggle(volumeUp);
    main.rowAt(2).addLeadToggle(toneUp);
    main.slider("Cable", cableLen, [](float v) { return juce::String(v, 1) + " m"; }).setControlWidth(236);
    main.rowAt(3).addLeadToggle(cableBypass);
    main.rowAt(3).addExtraButton(tbOn, "Treble bleed");   // on / off; which bleed is set on Adv
    main.choice("Tone cap", tone1CapValue);   // row 4
    // The Gretsch's preset tone switch: shown only on that skin; any other guitar has it off (see makeUserParams).
    main.radios("Preset switch", toneSwitch, 230);   // row 5

    auto& adv = *pages_[kAdvTab];
    adv.setSliderWidth(190);   // twice the default bar length (72 px -> 144 px)
    adv.header("Pickups");
    static constexpr const char* kNames[] { "Front", "Middle", "Rear" };
    for (std::size_t p = 0; p < kPickupParamIds.size(); ++p) {
        const juce::String n(kNames[p]);
        const char* const fields[3] { " L", " R", " Cp" };
        for (std::size_t k = 0; k < 3; ++k) {
            Row::Formatter fmt;
            if (k == 0) fmt = [](float v) { return juce::String(v, 2) + " H"; };
            auto& row = adv.slider(n + fields[k], kPickupParamIds[p][k], fmt);
            const double unit = k == 0 ? 1.0 : (k == 1 ? 1e3 : 1e-12);   // typed bare numbers: H, kOhm, pF
            row.setParser([unit](const juce::String& s) { return parseSi(s, unit); });
            row.setPreset([this, p, k] {
                return pickupPresetValue(static_cast<int>(std::lround(apvts_.getRawParameterValue(ids::guitar)->load())), p, k);
            });
        }
    }
    adv.add("").addButton("Reset pickups", [this] { resetPickupParams(apvts_); });
    adv.header("Tone circuit");
    adv.choice("Tone cap type", tone1CapType);
    adv.slider("Tone cap dev.", tone1CapDev);
    adv.header("Volume treble bleed");
    adv.choice("Method", tbType);     // row 15: Cap, Cap || R, Cap + R (it is switched on / off on Main)
    adv.slider("TB cap", tbCap)       // row 16
        .setParser([](const juce::String& s) { return parseSi(s, 1e-9); });        // bare number: nF
    adv.slider("TB resistor", tbRes)  // row 17
        .setParser([](const juce::String& s) { return parseSi(s, 1e3); });         // bare number: kOhm
    adv.header("Interface");
    auto& inputRow = adv.slider("Input Z", inputZ, [](float v) {
        return v >= 1e6f ? juce::String(v / 1e6f, 2) + " M" : juce::String(juce::roundToInt(v / 1e3f)) + " k";
    });
    // A bare number is MOhm below 50 (0.3 -> 300k) and kOhm from 50 up (300 -> 300k).
    inputRow.setParser([](const juce::String& s) {
        const double bare = parseSi(s, 1.0);
        return std::isnan(bare) ? bare : parseSi(s, bare < 50.0 ? 1e6 : 1e3);
    });
    inputRow.setPreset([] { return static_cast<float>(circuit::kInputZOhms); });

    static constexpr const char* kTitles[kNumTabs] { "Main", "Adv" };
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

    for (const char* id : { tbOn, tbType, tone1CapType, tbCap, tbRes, tone1CapDev, guitar, position,
                            volPotValue, volPotTaper, tonePotValue, tonePotTaper, toneSwitch }) {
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
    pages_[kMainTab]->setRowHidden(5, juce::roundToInt(apvts_.getRawParameterValue(ids::guitar)->load()) != circuit::kGretschGuitar);
    // Enable/disable dependent rows (spec 5.3 / 5.4).
    const int tb = juce::roundToInt(apvts_.getRawParameterValue(ids::tbType)->load());   // 0 Cap, 1 Cap || R, 2 Cap + R
    pages_[kAdvTab]->setRowEnabled(17, tb == 1 || tb == 2);        // TB resistor: only with Cap || R / Cap + R
}

void SettingsTabs::timerCallback() {
    if (dirty_.exchange(false, std::memory_order_relaxed)) refreshAll();
}

void SettingsTabs::resized() {
    auto r = getLocalBounds();
    auto strip = r.removeFromRight(kTabWidth);   // the tabs stand in a column at the right, each a fixed height
    const int h = strip.getHeight() / kNumTabs;   // the tabs share the whole column
    for (std::size_t i = 0; i < kNumTabs; ++i)
        tabButtons_[i].setBounds(i + 1 == kNumTabs ? strip : strip.removeFromTop(h));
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
    g.fillEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre({ static_cast<float>(b.getX()) + 6.0f, static_cast<float>(b.getY()) + 6.0f }));
}

void SettingsTabs::paint(juce::Graphics& g) {
    g.setColour(theme::panelLine);
    g.fillRect(getWidth() - kTabWidth, 0, 1, getHeight());
}

}  // namespace potlab::gui
