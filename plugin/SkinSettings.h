#pragma once

// Per-skin (per-guitar) settings: the pickups' L / R / Cp and the wiring parts. The plugin parameters stay the
// working copy of the selected skin; this object keeps one stored set per skin and the invariant "the stored set of
// the active skin == the live parameters". The stored sets are guarded by a lock (a host may save or restore the state
// off the message thread); parameterChanged just schedules a sync.

#include <array>
#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>

#include "circuit/Parts.h"

namespace potlab {

inline constexpr std::size_t kNumSkinParams = 19;
// One stored set per guitar, plus the Jazzmaster's rhythm circuit (its pickups are shared with its lead set).
inline constexpr int kNumSkinSets = circuit::kNumGuitars + 1;
inline constexpr int kRhythmSet = circuit::kNumGuitars;
extern const std::array<const char*, kNumSkinParams> kSkinParamIds;   // 9 pickup ids, then 10 wiring ids

// The factory (plain) value of a per-skin parameter for a set (0..kNumGuitars-1 = a skin, kRhythmSet); clamped.
float skinFactoryValue(int skin, const char* id);
bool isSkinParamId(const char* id);   // one of kSkinParamIds

class SkinSettings : private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater {
public:
    explicit SkinSettings(juce::AudioProcessorValueTreeState&);
    ~SkinSettings() override;

    // Brings the stored sets and the live parameters in line: a changed `guitar` first stores the live values for the
    // old skin, then loads the new skin's set into the live parameters; otherwise stores live into the active skin.
    void sync();

    // Runs (outside the lock) after a skin change has loaded the new skin's set into the live parameters.
    std::function<void()> onSkinChanged;

    // The guitar of the active set (the rhythm set belongs to the Jazzmaster), and the active set itself.
    int activeSkin() const;
    int activeSet() const;
    float stored(int skin, const char* id) const;
    bool isEdited(int skin, const char* id) const;   // differs from the factory value
    bool anyEdited(int skin) const;

    // Every stored set at once (the active one is brought up to date first): for undoing the resets.
    using Snapshot = std::array<std::array<float, kNumSkinParams>, kNumSkinSets>;
    Snapshot snapshotSets();
    void restoreSets(const Snapshot&);   // puts the sets back and loads the active one into the live parameters

    void resetSkin(int skin);   // factory values for one skin (live too if it is the active one)
    void resetAll();            // ... for every skin; global parameters are never touched

    // State: type "skinSettings", one "skin" child per skin (property id, then one property per parameter id).
    juce::ValueTree toValueTree() const;
    // Read-only serialization helper for getStateInformation: captures live values into a local snapshot and,
    // if a guitar/circuit switch is still pending, updates the copied APVTS ValueTree without mutating live params.
    void exportToState(juce::ValueTree& apvtsState) const;
    // Unreadable or out-of-range entries are ignored or clamped; missing skins keep factory values. The active skin's
    // set is then taken from the live (restored) parameters, so a state without skinSettings keeps what the user had.
    void fromValueTree(const juce::ValueTree&);

private:
    using Set = std::array<float, kNumSkinParams>;

    void parameterChanged(const juce::String&, float) override { triggerAsyncUpdate(); }   // may be the audio thread
    void handleAsyncUpdate() override { sync(); }
    void shareJazzmasterPickups();   // copy the active Jazzmaster set's pickups into the other one
    int wantedSet() const;    // from the live guitar and circuit
    void capture(int skin);   // live parameters -> stored set
    void applySet(const Set& set);   // stored set -> live parameters (must be called outside lock_)

    juce::AudioProcessorValueTreeState& apvts_;
    mutable juce::CriticalSection lock_;
    std::array<Set, kNumSkinSets> sets_ {};
    int active_ = 0;
};

}  // namespace potlab
