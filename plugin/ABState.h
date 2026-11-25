#pragma once

// A/B comparison slots (spec 6.4): each slot holds plain values for the 20 A/B-target
// parameters (kAbParamIds). Message-thread only.

#include <array>
#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/Parameters.h"

namespace potlab {

// Sets a parameter from its plain value as a host-visible gesture (message thread).
void setPlainValue(juce::AudioProcessorValueTreeState&, const char* id, float plain);

// A parameter's default as a plain value.
float defaultPlainValue(juce::AudioProcessorValueTreeState&, const char* id);

class ABState {
public:
    enum class Slot { A, B };

    explicit ABState(juce::AudioProcessorValueTreeState&);

    Slot active() const;

    // Stores the live values into the active snapshot, then loads the other slot's values.
    // onSwitched runs after all values are written so the next audio block crossfades to the complete slot.
    void switchTo(Slot);
    void copyActiveToOther();
    // Copies only the parameters `include` accepts (live values) into the other slot; the rest of that slot stays.
    void copyActiveToOtherFor(const std::function<bool(const char*)>& include);

    // Plain value. The active slot reads the live parameters.
    float snapshotValue(Slot, const char* id) const;

    juce::ValueTree toValueTree() const;           // type "AB", attr active, children "A", "B"
    void fromValueTree(const juce::ValueTree&);    // missing/invalid entries -> defaults, active A

    std::function<void()> onSwitched;

private:
    static constexpr std::size_t kCount = kAbParamIds.size();
    using Values = std::array<float, kCount>;

    Values& snapshot(Slot s) { return s == Slot::A ? a_ : b_; }
    Values current(Slot) const;
    float livePlain(std::size_t i) const;

    juce::AudioProcessorValueTreeState& apvts_;
    mutable juce::CriticalSection lock_;
    Values a_ {}, b_ {};
    Slot active_ = Slot::A;
};

}  // namespace potlab
