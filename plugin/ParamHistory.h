#pragma once

// Undo / redo and the operation log. Message-thread only, and not saved with the session.
//
// What is recorded: UI gestures on a parameter (grab, move, let go = one step), A/B switches and the per-skin resets
// (recorded explicitly by their callers). What is not: host automation (it arrives without a gesture) and writes made by
// the plugin's own code (A/B loading, skin changes loading a skin's pickups, presets) - those run under a HistorySuppress.
// A preset change or a restored state is a "wall": the log keeps a line for it but undo does not go past it.
// Cost: nothing on the audio thread; one small entry per step, the newest kMaxEntries kept.

#include <functional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/ABState.h"
#include "plugin/SkinSettings.h"

namespace potlab {

// While one of these lives on the message thread, parameter gestures are not recorded.
class HistorySuppress {
public:
    HistorySuppress() { ++depth(); }
    ~HistorySuppress() { --depth(); }
    HistorySuppress(const HistorySuppress&) = delete;
    HistorySuppress& operator=(const HistorySuppress&) = delete;
    static bool active() { return depth() > 0; }

private:
    static int& depth() {
        static thread_local int d = 0;
        return d;
    }
};

class ParamHistory : private juce::AudioProcessorParameter::Listener {
public:
    static constexpr int kMaxEntries = 200;

    struct Entry {
        enum class Kind { param, skinReset, abSwitch, wall };
        Kind kind = Kind::param;
        juce::int64 timeMs = 0;
        juce::String what, from, to;   // for the log: "Volume", "10.0", "3.0"
        int paramIndex = -1;           // param: index in the processor's parameter list
        float before = 0.0f, after = 0.0f;   // param: normalised values
        SkinSettings::Snapshot skinBefore {}, skinAfter {};
        ABState::Slot abFrom = ABState::Slot::A, abTo = ABState::Slot::A;
    };

    struct RowSnapshot {
        Entry entry;
        int cursor = 0;
    };

    ParamHistory(juce::AudioProcessorValueTreeState&, ABState&, SkinSettings&);
    ~ParamHistory() override;

    int size() const;
    const Entry& at(int i) const { return entries_[static_cast<std::size_t>(i)]; }   // single-threaded test helper
    bool copyRow(int index, RowSnapshot& out) const;   // thread-safe snapshot of entry + cursor
    int version() const;   // bumps on every change (for screens that poll)
    int cursor() const;    // entries before this are applied, the rest can be redone

    bool canUndo() const;
    bool canRedo() const;
    void undo();
    void redo();
    void goTo(int newCursor);   // undo / redo until `newCursor` entries are applied (stops at a wall)

    void recordAB(ABState::Slot from, ABState::Slot to);
    void recordSkinReset(const SkinSettings::Snapshot& before, const SkinSettings::Snapshot& after, const juce::String& label);
    void wall(const juce::String& text);   // nothing before this can be undone

    std::function<void()> onChanged;   // after every change of the log or the cursor

private:
    struct Gesture {
        bool open = false, suppressed = false;
        float before = 0.0f;
    };

    void parameterValueChanged(int, float) override {}
    void parameterGestureChanged(int index, bool starting) override;
    void push(Entry);
    void apply(const Entry&, bool forward);
    void setNormalised(int paramIndex, float value);

    juce::AudioProcessorValueTreeState& apvts_;
    ABState& ab_;
    SkinSettings& skin_;
    mutable juce::CriticalSection lock_;
    std::vector<Entry> entries_;
    std::vector<Gesture> gestures_;
    int cursor_ = 0;
    int version_ = 0;
};

}  // namespace potlab
