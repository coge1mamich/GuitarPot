#pragma once

// The gear screen's History tab: Undo / Redo and the operation log (newest first). Clicking a row goes back (or forward)
// to the state just after that step. Rows after the current position are dimmed: they can still be redone.

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/gui/HistoryArrowButton.h"

namespace potlab {
class PotLabProcessor;
}

namespace potlab::gui {

class GearHistoryPage : public juce::Component, private juce::ListBoxModel, private juce::Timer {
public:
    explicit GearHistoryPage(PotLabProcessor&);
    ~GearHistoryPage() override;

    void resized() override;
    void paint(juce::Graphics&) override;
    void visibilityChanged() override;

private:
    int getNumRows() override;
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void timerCallback() override;
    int entryOf(int row) const;   // newest first
    void refresh();

    PotLabProcessor& processor_;
    HistoryArrowButton undo_ { HistoryArrowButton::Kind::Undo }, redo_ { HistoryArrowButton::Kind::Redo };
    juce::ListBox list_;
    int seenVersion_ = -1;
};

}  // namespace potlab::gui
