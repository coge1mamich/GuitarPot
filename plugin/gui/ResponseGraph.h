#pragma once

// Frequency-response panel (spec 6.3 / 6.4): H_virt/H_rec of the active A/B slot (solid) and the
// inactive slot (dashed), plus the A / B / A->B buttons. Message-thread only, except the APVTS
// listener callback, which only sets an atomic flag.

#include <array>
#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/ABState.h"
#include "plugin/gui/HistoryArrowButton.h"
#include "plugin/gui/ResponseData.h"

namespace potlab {
class PotLabProcessor;
}

namespace potlab::gui {

class ResponseGraph : public juce::Component,
                      private juce::Timer,
                      private juce::AudioProcessorValueTreeState::Listener {
public:
    explicit ResponseGraph(PotLabProcessor&);
    ~ResponseGraph() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    // Recomputes now if dirty (the timer calls this at 30 Hz); returns whether it recomputed.
    bool refreshIfDirty();
    void switchSlot(ABState::Slot);   // the A / B buttons: switch and note it in the history

private:
    void timerCallback() override;
    void parameterChanged(const juce::String&, float) override;   // may run on the audio thread
    void recompute();
    juce::Rectangle<float> plotArea() const;
    void cycleRange();
    void applyRange();

    PotLabProcessor& processor_;
    juce::TextButton aButton_ { "A" }, bButton_ { "B" }, copyButton_ { juce::CharPointer_UTF8("A\xe2\x86\x92" "B") };
    HistoryArrowButton undoButton_ { HistoryArrowButton::Kind::Undo }, redoButton_ { HistoryArrowButton::Kind::Redo };   // the history's steps (also Cmd/Ctrl+Z, +Shift+Z)
    juce::TextButton rangeButton_;   // vertical scale: click to cycle -6 ... -48 dB (+6 dB headroom above 0 dB)
    int rangeIndex_ = 3;           // into kDbRanges; kept in the plugin state
    std::array<float, kGraphPoints> active_ {}, inactive_ {};
    std::atomic<bool> dirty_ { true };
    int shownSlot_ = -1;
    int seenRestoreCount_ = 0;   // processor state-restore counter last seen by the timer

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ResponseGraph)
};

}  // namespace potlab::gui
