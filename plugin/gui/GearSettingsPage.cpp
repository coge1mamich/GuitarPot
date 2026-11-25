#include "plugin/gui/GearSettingsPage.h"

#include <cmath>
#include <string_view>

#include "circuit/Parts.h"
#include "plugin/PluginProcessor.h"
#include "plugin/SkinSettings.h"
#include "plugin/gui/Help.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/SiParse.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

namespace {
enum Format { henry, kiloOhm, picoFarad, nanoFarad, inputZ, paramText };

juce::String omega() { return juce::String::fromUTF8("\xce\xa9"); }

juce::String formatValue(Format f, float v, juce::RangedAudioParameter& p) {
    switch (f) {
        case henry: return juce::String(v, 2) + " H";
        case kiloOhm: return juce::String(v / 1e3f, 2) + " k" + omega();
        case picoFarad: return juce::String(juce::roundToInt(v * 1e12f)) + " pF";
        case nanoFarad: return juce::String(v * 1e9f, 2) + " nF";
        case inputZ: return v >= 1e6f ? juce::String(v / 1e6f, 2) + " M" + omega() : juce::String(juce::roundToInt(v / 1e3f)) + " k" + omega();
        case paramText: break;
    }
    return p.getText(p.convertTo0to1(v), 0);
}

double typedValue(Format f, const juce::String& text) {
    switch (f) {
        case henry: return parseSi(text, 1.0);
        case kiloOhm: return parseSi(text, 1e3);
        case picoFarad: return parseSi(text, 1e-12);
        case nanoFarad: return parseSi(text, 1e-9);
        case inputZ: { const double bare = parseSi(text, 1.0); return std::isnan(bare) ? bare : parseSi(text, bare < 50.0 ? 1e6 : 1e3); }
        case paramText: break;
    }
    return std::nan("");
}

float liveValue(juce::AudioProcessorValueTreeState& apvts, const char* id) { return apvts.getRawParameterValue(id)->load(); }

int activeGuitar(juce::AudioProcessorValueTreeState& apvts) { return guitarIndex(juce::roundToInt(liveValue(apvts, ids::guitar))); }
// The set the live values belong to: the Jazzmaster's rhythm circuit has its own factory values.
int activeSet(juce::AudioProcessorValueTreeState& apvts) {
    const int g = activeGuitar(apvts);
    return g == circuit::kJazzmasterGuitar && liveValue(apvts, ids::circuit) > 0.5f ? kRhythmSet : g;
}

bool isSkinParam(const char* id) {
    for (auto* k : kSkinParamIds)
        if (std::string_view(k) == id) return true;
    return false;
}

// Per-skin items compare with the skin's factory value, global ones with the parameter's default.
bool differsFromFactory(juce::AudioProcessorValueTreeState& apvts, const char* id) {
    const float f = isSkinParam(id) ? skinFactoryValue(activeSet(apvts), id) : defaultPlainValue(apvts, id);
    const float tol = (f == 0.0f) ? 1e-4f : 2e-3f * std::abs(f);
    return std::abs(liveValue(apvts, id) - f) > tol;
}
}  // namespace

// A number box: drag to change, double-click to type, Cmd-click for the factory value.
class GearSettingsPage::Cell : public juce::Component {
public:
    Cell(PotLabProcessor& p, const char* id, int format)
        : processor_(p), id_(id), format_(static_cast<Format>(format)),
          param_(dynamic_cast<juce::RangedAudioParameter*>(p.apvts.getParameter(id))),
          attachment_(*param_, [this](float) { repaint(); }) {
        attachment_.sendInitialUpdate();
        editor_.setFont(PotLabLookAndFeel::sansFont(11.0f));
        editor_.setJustification(juce::Justification::centredRight);
        editor_.setColour(juce::TextEditor::backgroundColourId, theme::panel);
        editor_.setColour(juce::TextEditor::textColourId, theme::text);
        editor_.setColour(juce::TextEditor::outlineColourId, theme::accent);
        editor_.setColour(juce::TextEditor::focusedOutlineColourId, theme::accent);
        editor_.onReturnKey = [this] { commit(); };
        editor_.onEscapeKey = [this] { editor_.setVisible(false); };
        editor_.onFocusLost = [this] { editor_.setVisible(false); };
        addChildComponent(editor_);
    }

    void setEdited(bool e) { if (e != edited_) { edited_ = e; repaint(); } }
    const char* id() const { return id_; }

    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(juce::Colour(0xff120f0a).withAlpha(isEnabled() ? 1.0f : 0.5f));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(edited_ ? theme::accent : theme::panelLine.brighter(0.2f));
        g.drawRoundedRectangle(r, 4.0f, 1.0f);
        g.setColour((edited_ ? theme::accent : theme::text).withAlpha(isEnabled() ? 1.0f : 0.4f));
        g.setFont(PotLabLookAndFeel::sansFont(11.0f));
        const float v = param_->convertFrom0to1(param_->getValue());
        g.drawText(formatValue(format_, v, *param_), getLocalBounds().reduced(7, 0), juce::Justification::centredRight, false);
    }

    void resized() override { editor_.setBounds(getLocalBounds()); }

    void mouseDown(const juce::MouseEvent& e) override {
        if (!isEnabled()) return;
        if (e.mods.isCommandDown()) { setPlain(isSkinParam(id_) ? skinFactoryValue(activeSet(processor_.apvts), id_) : defaultPlainValue(processor_.apvts, id_)); dragging_ = false; return; }
        dragging_ = true;
        startNorm_ = param_->getValue();
        param_->beginChangeGesture();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (!dragging_) return;
        const float perPixel = (e.mods.isShiftDown() ? 0.1f : 1.0f) / 160.0f;
        param_->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startNorm_ + static_cast<float>(e.getDistanceFromDragStartX()) * perPixel));
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (dragging_) param_->endChangeGesture();
        dragging_ = false;
    }
    void mouseDoubleClick(const juce::MouseEvent&) override {
        if (!isEnabled() || format_ == paramText) return;
        editor_.setText(formatValue(format_, param_->convertFrom0to1(param_->getValue()), *param_).upToFirstOccurrenceOf(" ", false, false), false);
        editor_.setVisible(true);
        editor_.grabKeyboardFocus();
        editor_.selectAll();
    }

private:
    void setPlain(float plain) { setPlainValue(processor_.apvts, id_, plain); }
    void commit() {
        const double v = typedValue(format_, editor_.getText());
        editor_.setVisible(false);
        if (!std::isnan(v)) setPlain(param_->convertFrom0to1(juce::jlimit(0.0f, 1.0f, param_->convertTo0to1(static_cast<float>(v)))));
    }

    PotLabProcessor& processor_;
    const char* id_;
    Format format_;
    juce::RangedAudioParameter* param_;
    juce::ParameterAttachment attachment_;
    juce::TextEditor editor_;
    float startNorm_ = 0.0f;
    bool dragging_ = false, edited_ = false;
};

GearSettingsPage::GearSettingsPage(PotLabProcessor& p) : processor_(p) {
    for (auto* id : { ids::puFrontL, ids::puMiddleL, ids::puRearL }) addCell(id, henry);
    for (auto* id : { ids::puFrontR, ids::puMiddleR, ids::puRearR }) addCell(id, kiloOhm);
    for (auto* id : { ids::puFrontCp, ids::puMiddleCp, ids::puRearCp }) addCell(id, picoFarad);
    addCell(ids::inputZ, inputZ);
    addCell(ids::tone1CapDev, paramText);
    addCell(ids::tbCap, nanoFarad);
    addCell(ids::tbRes, kiloOhm);
    addCombo(ids::circuitColor);
    addCombo(ids::circuit);   // Jazzmaster only: which circuit the wiring cells below edit
    for (auto* id : { ids::volPotValue, ids::volPotTaper, ids::tonePotValue, ids::tonePotTaper, ids::tone1CapValue, ids::tone1CapType, ids::tbType })
        addCombo(id);

    bleedButton_.setClickingTogglesState(true);
    bleedButton_.getProperties().set(PotLabLookAndFeel::kFillWhenOnProperty, true);
    bleedButton_.onStateChange = [this] { bleedButton_.setButtonText(bleedButton_.getToggleState() ? "On" : "Off"); };
    bleedAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, ids::tbOn, bleedButton_);
    help::set(bleedButton_, help::forParam(ids::tbOn));
    help::set(resetThis_, "gear.resetThis");
    help::set(resetAll_, "gear.resetAll");
    addAndMakeVisible(bleedButton_);
    resetThis_.onClick = [this] { confirmReset(false); };
    resetAll_.onClick = [this] { confirmReset(true); };
    addAndMakeVisible(resetThis_);
    addAndMakeVisible(resetAll_);
    refresh();
    if (isVisible()) startTimerHz(15);
}

GearSettingsPage::~GearSettingsPage() { stopTimer(); }

void GearSettingsPage::visibilityChanged() {
    if (isVisible()) {
        refresh();
        startTimerHz(15);
    } else {
        stopTimer();
    }
}

GearSettingsPage::Cell& GearSettingsPage::addCell(const char* id, int format) {
    cells_.push_back(std::make_unique<Cell>(processor_, id, format));
    if (const char* h = help::forParam(id)) help::set(*cells_.back(), h);
    addAndMakeVisible(*cells_.back());
    return *cells_.back();
}

juce::ComboBox& GearSettingsPage::addCombo(const char* id) {
    auto* choice = dynamic_cast<juce::AudioParameterChoice*>(processor_.apvts.getParameter(id));
    auto box = std::make_unique<juce::ComboBox>();
    for (int i = 0; i < choice->choices.size(); ++i)
        box->addItem(choice->choices[i].replace("uF", juce::String::fromUTF8("\xc2\xb5" "F")), i + 1);
    if (const char* h = help::forParam(id)) help::set(*box, h);
    addAndMakeVisible(*box);
    comboAttachments_.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor_.apvts, id, *box));
    comboIds_.push_back(id);
    combos_.push_back(std::move(box));
    return *combos_.back();
}

void GearSettingsPage::confirmReset(bool all) {
    juce::Component::SafePointer<GearSettingsPage> self(this);
    juce::AlertWindow::showAsync(
        juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon)
            .withTitle(all ? "Reset all guitars" : "Reset this guitar")
            .withMessage(all ? "Every guitar's pickups and wiring go back to the factory values." : "This guitar's pickups and wiring go back to the factory values.")
            .withButton("Reset").withButton("Cancel").withAssociatedComponent(this),
        [self, all](int result) {
            if (self == nullptr || result != 1) return;
            self->processor_.skinSettings.sync();
            const auto before = self->processor_.skinSettings.snapshotSets();
            if (all) self->processor_.skinSettings.resetAll(); else self->processor_.skinSettings.resetSkin(self->processor_.skinSettings.activeSkin());
            self->processor_.history.recordSkinReset(before, self->processor_.skinSettings.snapshotSets(), all ? "Reset all guitars" : "Reset this guitar");
            self->refresh();
        });
}

namespace {
constexpr int kMargin = 18, kRow = 26, kGap = 24;
}

void GearSettingsPage::refresh() {
    auto& apvts = processor_.apvts;
    const int skin = activeGuitar(apvts);
    const int set = activeSet(apvts);
    if (skin != shownSkin_ || set != shownSet_) { shownSkin_ = skin; shownSet_ = set; resized(); repaint(); }
    for (auto& c : cells_) c->setEdited(differsFromFactory(apvts, c->id()));
    for (std::size_t i = 0; i < combos_.size(); ++i)
        combos_[i]->setColour(juce::ComboBox::textColourId, differsFromFactory(apvts, comboIds_[i]) && std::string_view(comboIds_[i]) != ids::circuit ? theme::accent : theme::text);   // the circuit is a choice, not a part value
    const bool bleed = liveValue(apvts, ids::tbOn) > 0.5f;
    for (auto& c : cells_)
        if (std::string_view(c->id()) == ids::tbCap || std::string_view(c->id()) == ids::tbRes) c->setEnabled(bleed);
    for (std::size_t i = 0; i < combos_.size(); ++i)
        if (std::string_view(comboIds_[i]) == ids::tbType) combos_[i]->setEnabled(bleed);
    bleedButton_.setColour(juce::TextButton::textColourOffId, differsFromFactory(apvts, ids::tbOn) ? theme::accent : theme::text);

    const int capType = static_cast<int>(std::lround(liveValue(apvts, ids::tone1CapType)));
    if (capType != shownCapType_) {
        shownCapType_ = capType;
        for (auto& c : cells_)
            if (std::string_view(c->id()) == ids::tone1CapDev) c->repaint();
    }
    uint32_t mask = 0;
    auto bit = [&](int idx, bool v) { if (v) mask |= (1u << idx); };
    bit(0, differsFromFactory(apvts, ids::inputZ));
    bit(1, differsFromFactory(apvts, ids::tone1CapDev));
    bit(2, differsFromFactory(apvts, ids::volPotValue) || differsFromFactory(apvts, ids::volPotTaper));
    bit(3, differsFromFactory(apvts, ids::tonePotValue) || differsFromFactory(apvts, ids::tonePotTaper));
    bit(4, differsFromFactory(apvts, ids::tone1CapValue) || differsFromFactory(apvts, ids::tone1CapType));
    bit(5, differsFromFactory(apvts, ids::tbOn));
    bit(6, differsFromFactory(apvts, ids::tbType));
    bit(7, differsFromFactory(apvts, ids::tbCap));
    bit(8, differsFromFactory(apvts, ids::tbRes));
    bit(9, differsFromFactory(apvts, ids::circuitColor));
    if (mask != labelMask_) {
        labelMask_ = mask;
        repaint();
    }
}

void GearSettingsPage::resized() {
    const auto area = getLocalBounds().reduced(kMargin, 8);
    const int colW = (area.getWidth() - kGap) / 2;
    const int lx = area.getX(), rx = area.getX() + colW + kGap;
    const bool middle = circuit::kGuitars[static_cast<std::size_t>(guitarIndex(shownSkin_ < 0 ? 0 : shownSkin_))].layout == circuit::Layout::fiveWay;

    auto cell = [&](const char* id) -> Cell* { for (auto& c : cells_) if (std::string_view(c->id()) == id) return c.get(); return nullptr; };
    auto combo = [&](const char* id) -> juce::ComboBox* { for (std::size_t i = 0; i < combos_.size(); ++i) if (std::string_view(comboIds_[i]) == id) return combos_[i].get(); return nullptr; };

    // Left column: the pickup grid (label column 64 px, three cells), then the global items.
    const int labelW = 64, cw = (colW - labelW - 12) / 3;
    int y = area.getY() + 24 + 16;   // section header, column headings
    const struct { const char* l; const char* r; const char* cp; bool show; } rows[] {
        { ids::puFrontL, ids::puFrontR, ids::puFrontCp, true }, { ids::puMiddleL, ids::puMiddleR, ids::puMiddleCp, middle },
        { ids::puRearL, ids::puRearR, ids::puRearCp, true } };
    for (const auto& r : rows) {
        const char* idsInRow[3] { r.l, r.r, r.cp };
        for (int k = 0; k < 3; ++k) {
            auto* c = cell(idsInRow[k]);
            c->setVisible(r.show);
            c->setBounds(lx + labelW + k * (cw + 6), y, cw, kRow - 4);
        }
        if (r.show) y += kRow;
    }
    y += 24;   // "Global" header
    cell(ids::inputZ)->setBounds(lx + colW - 120, y, 120, kRow - 4);
    y += kRow;
    cell(ids::tone1CapDev)->setBounds(lx + colW - 120, y, 120, kRow - 4);
    y += kRow;
    combo(ids::circuitColor)->setBounds(lx + colW - 120, y, 120, kRow - 4);

    // Right column: wiring rows, value controls right-aligned.
    int ry = area.getY() + 24;
    combo(ids::circuit)->setVisible(shownSkin_ == circuit::kJazzmasterGuitar);
    if (shownSkin_ == circuit::kJazzmasterGuitar) {   // the Jazzmaster's circuit selector heads the wiring column
        combo(ids::circuit)->setBounds(rx + colW - 100, ry, 100, kRow - 4);
        ry += kRow;
    }
    auto pair = [&](const char* a, const char* b) {
        combo(a)->setBounds(rx + colW - 150, ry, 78, kRow - 4);
        combo(b)->setBounds(rx + colW - 66, ry, 66, kRow - 4);
        ry += kRow;
    };
    pair(ids::volPotValue, ids::volPotTaper);
    pair(ids::tonePotValue, ids::tonePotTaper);
    pair(ids::tone1CapValue, ids::tone1CapType);
    bleedButton_.setBounds(rx + colW - 66, ry, 66, kRow - 4);
    ry += kRow;
    combo(ids::tbType)->setBounds(rx + colW - 100, ry, 100, kRow - 4);
    ry += kRow;
    cell(ids::tbCap)->setBounds(rx + colW - 100, ry, 100, kRow - 4);
    ry += kRow;
    cell(ids::tbRes)->setBounds(rx + colW - 100, ry, 100, kRow - 4);

    resetAll_.setBounds(area.getRight() - 120, area.getBottom() - 54, 120, 24);
    resetThis_.setBounds(area.getRight() - 120 - 8 - 120, area.getBottom() - 54, 120, 24);
}

void GearSettingsPage::paint(juce::Graphics& g) {
    const auto area = getLocalBounds().reduced(kMargin, 8);
    const int colW = (area.getWidth() - kGap) / 2;
    const int lx = area.getX(), rx = area.getX() + colW + kGap;
    const bool middle = circuit::kGuitars[static_cast<std::size_t>(guitarIndex(shownSkin_ < 0 ? 0 : shownSkin_))].layout == circuit::Layout::fiveWay;
    auto header = [&](const juce::String& t, int x, int y) {
        g.setColour(theme::accent);
        g.setFont(PotLabLookAndFeel::sansFont(10.5f));
        g.drawText(t.toUpperCase(), x, y, colW, 16, juce::Justification::centredLeft, false);
    };
    auto label = [&](const juce::String& t, int x, int y, const char* id = nullptr, const char* id2 = nullptr) {
        const bool edited = (id != nullptr && differsFromFactory(processor_.apvts, id)) ||
                            (id2 != nullptr && differsFromFactory(processor_.apvts, id2));
        g.setColour(edited ? theme::accent : theme::text.withAlpha(0.85f));
        g.setFont(PotLabLookAndFeel::sansFont(11.0f));
        g.drawText(t, x, y, 140, kRow - 4, juce::Justification::centredLeft, false);
    };

    header("Pickups", lx, area.getY());
    const int labelW = 64, cw = (colW - labelW - 12) / 3;
    g.setColour(theme::dim);
    g.setFont(PotLabLookAndFeel::sansFont(10.0f));
    const juce::String heads[3] { "L (H)", "R (k" + omega() + ")", "Cp (pF)" };
    for (int k = 0; k < 3; ++k) g.drawText(heads[k], lx + labelW + k * (cw + 6), area.getY() + 20, cw, 14, juce::Justification::centredRight, false);
    int y = area.getY() + 24 + 16;
    for (auto [name, show] : { std::pair<const char*, bool> { "Front", true }, { "Middle", middle }, { "Rear", true } }) {
        if (!show) continue;
        label(name, lx, y);
        y += kRow;
    }
    header("Global", lx, y + 4);
    label("Input impedance", lx, y + 24, ids::inputZ);
    label("Tone cap deviation", lx, y + 24 + kRow, ids::tone1CapDev);
    label("Circuit color", lx, y + 24 + 2 * kRow, ids::circuitColor);

    header("Wiring", rx, area.getY());
    int ry = area.getY() + 24;
    if (shownSkin_ == circuit::kJazzmasterGuitar) { label("Circuit", rx, ry); ry += kRow; }
    label("Volume pot", rx, ry, ids::volPotValue, ids::volPotTaper); ry += kRow;
    label("Tone pot", rx, ry, ids::tonePotValue, ids::tonePotTaper); ry += kRow;
    label("Tone cap", rx, ry, ids::tone1CapValue, ids::tone1CapType); ry += kRow;
    label("Treble bleed", rx, ry, ids::tbOn); ry += kRow;
    label("   method", rx, ry, ids::tbType); ry += kRow;
    label("   cap", rx, ry, ids::tbCap); ry += kRow;
    label("   resistor", rx, ry, ids::tbRes);

    g.setColour(theme::dim);
    g.setFont(PotLabLookAndFeel::sansFont(10.0f));
    g.drawText("Amber = differs from the factory value. Drag to change, double-click to type, Cmd-click for the factory value.",
               area.getX(), area.getBottom() - 22, area.getWidth(), 16, juce::Justification::centredLeft, false);
}

}  // namespace potlab::gui
