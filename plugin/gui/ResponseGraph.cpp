#include "plugin/gui/ResponseGraph.h"

#include <algorithm>
#include <cmath>
#include <string_view>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/Help.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

namespace {
constexpr float kPlotLeft = 30.0f, kPlotRight = 8.0f, kPlotTop = 26.0f, kPlotBottom = 18.0f;
constexpr float kDbRanges[] { 6.0f, 12.0f, 18.0f, 24.0f, 36.0f, 48.0f };
constexpr float kTopFraction = 0.25f;   // headroom above 0 dB, as a fraction of the depth below it
constexpr int kNumRanges = static_cast<int>(std::size(kDbRanges));
constexpr const char* kRangeProperty = "graphDbRange";   // index into kDbRanges, stored in the APVTS state

juce::Font monoFont(float h) { return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain)); }
}  // namespace

ResponseGraph::ResponseGraph(PotLabProcessor& p) : processor_(p), seenRestoreCount_(p.stateRestoredCount()) {
    for (auto* id : kAllParamIds)
        if (id != ids::inGain && id != ids::outGain) processor_.apvts.addParameterListener(id, this);

    rangeIndex_ = juce::jlimit(0, kNumRanges - 1, static_cast<int>(processor_.apvts.state.getProperty(kRangeProperty, 4)));
    help::set(rangeButton_, "graph.range");
    help::set(aButton_, "graph.a");
    help::set(bButton_, "graph.b");
    help::set(copyButton_, "graph.copy");
    help::set(*this, "graph.main");
    rangeButton_.onClick = [this] { cycleRange(); };
    applyRange();
    help::set(undoButton_, "history.undo");
    help::set(redoButton_, "history.redo");
    undoButton_.onClick = [this] { processor_.history.undo(); dirty_ = true; };
    redoButton_.onClick = [this] { processor_.history.redo(); dirty_ = true; };
    aButton_.getProperties().set(PotLabLookAndFeel::kFillWhenOnProperty, true);
    bButton_.getProperties().set(PotLabLookAndFeel::kFillWhenOnProperty, true);
    for (juce::Button* b : std::initializer_list<juce::Button*>{ &aButton_, &bButton_, &copyButton_, &rangeButton_, &undoButton_, &redoButton_ }) {
        b->setConnectedEdges(0);
        addAndMakeVisible(*b);
    }
    aButton_.onClick = [this] { switchSlot(ABState::Slot::A); };
    bButton_.onClick = [this] { switchSlot(ABState::Slot::B); };
    copyButton_.onClick = [this] { processor_.ab.copyActiveToOther(); dirty_ = true; };
    startTimerHz(30);
}

void ResponseGraph::switchSlot(ABState::Slot target) {
    const auto from = processor_.ab.active();
    processor_.ab.switchTo(target);
    processor_.history.recordAB(from, processor_.ab.active());
    dirty_ = true;
}

ResponseGraph::~ResponseGraph() {
    stopTimer();
    for (auto* id : kAllParamIds)
        if (id != ids::inGain && id != ids::outGain) processor_.apvts.removeParameterListener(id, this);
}

void ResponseGraph::applyRange() {
    rangeButton_.setButtonText(juce::String(juce::CharPointer_UTF8("\xe2\x88\x92")) + juce::String(juce::roundToInt(kDbRanges[rangeIndex_])) + "dB");
}

void ResponseGraph::cycleRange() {
    rangeIndex_ = (rangeIndex_ + 1) % kNumRanges;
    processor_.apvts.state.setProperty(kRangeProperty, rangeIndex_, nullptr);
    applyRange();
    repaint();
}

void ResponseGraph::parameterChanged(const juce::String&, float) { dirty_.store(true, std::memory_order_relaxed); }

void ResponseGraph::timerCallback() {
    // A restored state may change A/B snapshots without any live parameter notification.
    const int restored = processor_.stateRestoredCount();
    if (restored != seenRestoreCount_) {
        seenRestoreCount_ = restored;
        rangeIndex_ = juce::jlimit(0, kNumRanges - 1, static_cast<int>(processor_.apvts.state.getProperty(kRangeProperty, 4)));
        applyRange();
        dirty_.store(true, std::memory_order_relaxed);
    }
    const int curSlot = processor_.ab.active() == ABState::Slot::A ? 0 : 1;
    if (curSlot != shownSlot_) dirty_.store(true, std::memory_order_relaxed);
    undoButton_.setEnabled(processor_.history.canUndo());
    redoButton_.setEnabled(processor_.history.canRedo());
    refreshIfDirty();
}

bool ResponseGraph::refreshIfDirty() {
    if (!dirty_.exchange(false, std::memory_order_relaxed)) return false;
    recompute();
    repaint();
    return true;
}

void ResponseGraph::recompute() {
    auto& apvts = processor_.apvts;
    auto live = [&](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    const auto rec = makeSourceParams(live);
    active_ = computeResponseDb(makeUserParams(live), rec);

    const auto activeSlot = processor_.ab.active();
    shownSlot_ = activeSlot == ABState::Slot::A ? 0 : 1;

    // Active slot's button is filled with the accent colour via kFillWhenOnProperty.
    const bool aActive = shownSlot_ == 0;
    aButton_.setToggleState(aActive, juce::dontSendNotification);
    bButton_.setToggleState(!aActive, juce::dontSendNotification);
    copyButton_.setButtonText(aActive ? juce::String(juce::CharPointer_UTF8("A\xe2\x86\x92" "B"))
                                      : juce::String(juce::CharPointer_UTF8("B\xe2\x86\x92" "A")));
}

juce::Rectangle<float> ResponseGraph::plotArea() const {
    return getLocalBounds().toFloat().withTrimmedLeft(kPlotLeft).withTrimmedRight(kPlotRight)
        .withTrimmedTop(kPlotTop).withTrimmedBottom(kPlotBottom);
}

void ResponseGraph::resized() {
    // Buttons start at the plot's left edge (clear of the dB labels), 6 px from the top, 4 px apart.
    constexpr int x0 = 36;
    aButton_.setBounds(x0, 6, 20, 17);
    bButton_.setBounds(x0 + 24, 6, 20, 17);
    copyButton_.setBounds(x0 + 48, 6, 34, 17);
    rangeButton_.setBounds(x0 + 90, 6, 46, 17);
    redoButton_.setBounds(getWidth() - 12 - 28, 6, 28, 17);   // at the right end of the same row
    undoButton_.setBounds(getWidth() - 12 - 28 - 4 - 28, 6, 28, 17);
}

void ResponseGraph::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(theme::panel);
    g.fillRoundedRectangle(bounds, 8.0f);

    const auto plot = plotArea();
    const float dbMax = kDbRanges[rangeIndex_];
    const float step = dbMax <= 12.0f ? 3.0f : dbMax <= 24.0f ? 6.0f : 12.0f;   // grid spacing
    // An attenuator: the scale reaches `dbMax` down but only a quarter of that up (headroom for a resonance peak), so
    // the 0 dB line sits at the same height (a fifth from the top) whatever the range.
    const float dbTop = dbMax * kTopFraction;
    auto yOf = [&](float db) { return plot.getBottom() - (db + dbMax) / (dbMax + dbTop) * plot.getHeight(); };
    auto gridDbs = [&] {
        std::vector<float> v;
        for (float db = -dbMax; db <= dbTop + 0.01f; db += step)
            if (std::abs(db) > 0.01f) v.push_back(db);
        return v;
    }();
    auto xOfHz = [&](double hz) {
        return plot.getX() + static_cast<float>(std::log(hz / 20.0) / std::log(1000.0)) * plot.getWidth();
    };

    // Grid: 100 Hz / 1 kHz / 10 kHz verticals; a horizontal every 6 dB (0 dB brighter, the others fainter).
    g.setColour(theme::panelLine.withMultipliedAlpha(0.5f));
    for (float d : gridDbs) g.drawHorizontalLine(juce::roundToInt(yOf(d)), plot.getX(), plot.getRight());
    g.setColour(theme::panelLine);
    g.drawHorizontalLine(juce::roundToInt(yOf(0.0f)), plot.getX(), plot.getRight());
    for (double hz : { 100.0, 1000.0, 10000.0 }) g.drawVerticalLine(juce::roundToInt(xOfHz(hz)), plot.getY(), plot.getBottom());
    g.setColour(theme::panelLine.withMultipliedAlpha(0.5f));   // the 2x and 4x steps, fainter
    for (double hz : { 50.0, 200.0, 500.0, 2000.0, 5000.0 })
        g.drawVerticalLine(juce::roundToInt(xOfHz(hz)), plot.getY(), plot.getBottom());

    g.setColour(theme::dim);
    g.setFont(monoFont(9.0f));
    g.drawText("0dB", 2, juce::roundToInt(yOf(0.0f)) - 5, 28, 10, juce::Justification::centredLeft, false);
    for (float d : gridDbs)
        g.drawText((d > 0 ? "+" : "") + juce::String(juce::roundToInt(d)), 2, juce::roundToInt(yOf(d)) - 5, 28, 10,
                   juce::Justification::centredLeft, false);
    for (auto [hz, label] : { std::pair { 20.0, "20" }, std::pair { 50.0, "50" }, std::pair { 100.0, "100" }, std::pair { 200.0, "200" }, std::pair { 500.0, "500" },
                              std::pair { 1000.0, "1k" }, std::pair { 2000.0, "2k" }, std::pair { 5000.0, "5k" },
                              std::pair { 10000.0, "10k" }, std::pair { 20000.0, "20k" } }) {
        const int cx = juce::roundToInt(xOfHz(hz));
        const int x = hz >= 20000.0 ? juce::roundToInt(plot.getRight()) - 36
                    : hz <= 20.0    ? juce::roundToInt(plot.getX())
                                    : cx - 18;   // the end labels stay inside
        g.drawText(label, x, juce::roundToInt(plot.getBottom()) + 3, 36, 11,
                   hz >= 20000.0 ? juce::Justification::centredRight
                   : hz <= 20.0  ? juce::Justification::centredLeft
                                 : juce::Justification::centred, false);
    }

    auto curve = [&](const std::array<float, kGraphPoints>& v) {
        juce::Path p;
        for (int i = 0; i < kGraphPoints; ++i) {
            const float x = plot.getX() + plot.getWidth() * static_cast<float>(i) / (kGraphPoints - 1);
            const float y = yOf(v[static_cast<std::size_t>(i)]);
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        return p;
    };

    {
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(plot.expanded(0.0f, 2.0f).toNearestInt());
        // Only the active slot is drawn (solid accent 2 px); the other slot is not shown.
        g.setColour(theme::accent);
        g.strokePath(curve(active_), juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour(theme::panelLine);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);
}

}  // namespace potlab::gui
