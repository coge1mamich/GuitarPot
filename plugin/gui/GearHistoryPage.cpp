#include "plugin/gui/GearHistoryPage.h"

#include "plugin/PluginProcessor.h"
#include "plugin/gui/Help.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

GearHistoryPage::GearHistoryPage(PotLabProcessor& p) : processor_(p), list_("history", this) {
    undo_.onClick = [this] { processor_.history.undo(); refresh(); };
    redo_.onClick = [this] { processor_.history.redo(); refresh(); };
    help::set(undo_, "history.undo");
    help::set(redo_, "history.redo");
    help::set(list_, "history.list");
    addAndMakeVisible(undo_);
    addAndMakeVisible(redo_);
    list_.setRowHeight(22);
    list_.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list_.setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(list_);
}

GearHistoryPage::~GearHistoryPage() { stopTimer(); }

void GearHistoryPage::visibilityChanged() {
    if (isVisible()) {
        seenVersion_ = -1;
        refresh();
        startTimerHz(8);
    } else {
        stopTimer();
    }
}

void GearHistoryPage::timerCallback() {
    if (processor_.history.version() != seenVersion_) refresh();
}

void GearHistoryPage::refresh() {
    seenVersion_ = processor_.history.version();
    undo_.setEnabled(processor_.history.canUndo());
    redo_.setEnabled(processor_.history.canRedo());
    list_.updateContent();
    list_.repaint();
    repaint();
}

void GearHistoryPage::resized() {
    auto area = getLocalBounds().reduced(14, 4);
    auto row = area.removeFromTop(28);
    undo_.setBounds(row.removeFromLeft(40));
    row.removeFromLeft(8);
    redo_.setBounds(row.removeFromLeft(40));
    area.removeFromTop(6);
    list_.setBounds(area);
}

void GearHistoryPage::paint(juce::Graphics& g) {
    g.setColour(theme::dim);
    g.setFont(PotLabLookAndFeel::sansFont(11.0f));
    const int n = processor_.history.size();
    g.drawText(n == 0 ? "No changes yet" : juce::String(n) + (n == 1 ? " step" : " steps") + "  (newest first, last " + juce::String(ParamHistory::kMaxEntries) + " kept)",
               getLocalBounds().reduced(14, 4).removeFromTop(28).withTrimmedLeft(180), juce::Justification::centredLeft, false);
}

int GearHistoryPage::getNumRows() { return processor_.history.size(); }
int GearHistoryPage::entryOf(int row) const { return processor_.history.size() - 1 - row; }

void GearHistoryPage::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool) {
    const int i = entryOf(row);
    ParamHistory::RowSnapshot snap;
    if (!processor_.history.copyRow(i, snap)) return;
    const auto& e = snap.entry;
    const int cursor = snap.cursor;
    const bool redoable = i >= cursor, current = i == cursor - 1;
    const bool wall = e.kind == ParamHistory::Entry::Kind::wall;

    if (current) {
        g.setColour(theme::accent.withAlpha(0.14f));
        g.fillRoundedRectangle(0.0f, 1.0f, static_cast<float>(width), static_cast<float>(height - 2), 4.0f);
    }
    g.setColour(wall ? theme::accent : (redoable ? theme::dim.withAlpha(0.55f) : theme::text));
    g.setFont(PotLabLookAndFeel::sansFont(12.0f));
    g.drawText(juce::Time(e.timeMs).formatted("%H:%M:%S"), 6, 0, 64, height, juce::Justification::centredLeft, false);
    g.drawText(e.what, 76, 0, 190, height, juce::Justification::centredLeft, true);
    if (!wall) {
        const juce::String arrow = juce::String(juce::CharPointer_UTF8("\xe2\x86\x92"));
        const juce::String change = e.kind == ParamHistory::Entry::Kind::skinReset ? juce::String("factory values") : e.from + "  " + arrow + "  " + e.to;
        g.drawText(change, 272, 0, width - 278, height, juce::Justification::centredLeft, true);
    }
}

void GearHistoryPage::listBoxItemClicked(int row, const juce::MouseEvent&) {
    const int i = entryOf(row);
    if (i < 0) return;
    processor_.history.goTo(i + 1);
    refresh();
}

}  // namespace potlab::gui
