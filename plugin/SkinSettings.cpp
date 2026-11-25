#include "plugin/SkinSettings.h"

#include "plugin/ParamHistory.h"

#include <cmath>
#include <cstring>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"

namespace potlab {

const std::array<const char*, kNumSkinParams> kSkinParamIds {
    ids::puFrontL, ids::puFrontR, ids::puFrontCp, ids::puMiddleL, ids::puMiddleR, ids::puMiddleCp,
    ids::puRearL, ids::puRearR, ids::puRearCp,
    ids::volPotValue, ids::volPotTaper, ids::tonePotValue, ids::tonePotTaper,
    ids::tone1CapValue, ids::tone1CapType, ids::tbOn, ids::tbType, ids::tbCap, ids::tbRes,
};

namespace {

// Factory wiring per guitar, in kSkinParamIds order after the pickups: vol pot, vol taper, tone pot, tone taper,
// tone cap value, tone cap type, treble bleed on / method / cap / resistor. Pot choices 250k/500k/1M, cap choices
// 0.1/0.068/0.047/0.033/0.022/... uF; no guitar ships with a treble bleed.
constexpr std::array<float, 10> wiring(float volPot, float tonePot, float cap) { return { volPot, 0, tonePot, 0, cap, 0, 0, 0, 1e-9f, 150000.0f }; }
constexpr std::array<std::array<float, 10>, circuit::kNumGuitars> kFactoryWiring {{
    wiring(1, 1, 4),   // LP Special (P-90): 500k, 0.022 uF
    wiring(0, 0, 2),   // Stratocaster: 250k, 0.047 uF
    wiring(0, 0, 2),   // Telecaster: 250k, 0.047 uF
    wiring(1, 1, 4),   // Les Paul (PAF): 500k, 0.022 uF
    wiring(1, 1, 4),   // Gretsch Tennessean: 500k, 0.022 uF
    wiring(2, 2, 3) }};  // Jazzmaster lead circuit: 1M, 1M, 0.033 uF
// The Jazzmaster's rhythm circuit (provisional): 1M volume, 50k tone, 0.022 uF.
constexpr std::array<float, 10> kRhythmWiring = wiring(2, 3, 4);

int indexOf(const char* id) {
    for (std::size_t i = 0; i < kNumSkinParams; ++i)
        if (std::strcmp(kSkinParamIds[i], id) == 0) return static_cast<int>(i);
    return -1;
}

int setIndex(int v) { return v < 0 ? 0 : (v >= kNumSkinSets ? kNumSkinSets - 1 : v); }

float factoryAt(int set, std::size_t i) {
    const int s = setIndex(set);
    const int g = s == kRhythmSet ? circuit::kJazzmasterGuitar : s;
    if (i < 9) return pickupPresetValue(g, i / 3, i % 3);
    return s == kRhythmSet ? kRhythmWiring[i - 9] : kFactoryWiring[static_cast<std::size_t>(g)][i - 9];
}

bool sameValue(float a, float b) {
    const float tol = (b == 0.0f) ? 1e-4f : 2e-3f * std::abs(b);
    return std::abs(a - b) <= tol;
}

}  // namespace

bool isSkinParamId(const char* id) { return indexOf(id) >= 0; }

float skinFactoryValue(int skin, const char* id) {
    const int i = indexOf(id);
    return i < 0 ? 0.0f : factoryAt(skin, static_cast<std::size_t>(i));
}

SkinSettings::SkinSettings(juce::AudioProcessorValueTreeState& apvts) : apvts_(apvts) {
    for (int s = 0; s < kNumSkinSets; ++s)
        for (std::size_t i = 0; i < kNumSkinParams; ++i) sets_[static_cast<std::size_t>(s)][i] = factoryAt(s, i);
    active_ = wantedSet();
    capture(active_);
    for (auto* id : kSkinParamIds) apvts_.addParameterListener(id, this);
    apvts_.addParameterListener(ids::guitar, this);
    apvts_.addParameterListener(ids::circuit, this);
}

SkinSettings::~SkinSettings() {
    cancelPendingUpdate();
    for (auto* id : kSkinParamIds) apvts_.removeParameterListener(id, this);
    apvts_.removeParameterListener(ids::guitar, this);
    apvts_.removeParameterListener(ids::circuit, this);
}

int SkinSettings::wantedSet() const {
    const int g = guitarIndex(static_cast<int>(std::lround(apvts_.getRawParameterValue(ids::guitar)->load())));
    const bool rhythm = g == circuit::kJazzmasterGuitar && apvts_.getRawParameterValue(ids::circuit)->load() > 0.5f;
    return rhythm ? kRhythmSet : g;
}

void SkinSettings::capture(int skin) {
    auto& set = sets_[static_cast<std::size_t>(skin)];
    for (std::size_t i = 0; i < kNumSkinParams; ++i) set[i] = apvts_.getRawParameterValue(kSkinParamIds[i])->load();
}

int SkinSettings::activeSkin() const {
    const juce::ScopedLock guard(lock_);
    return active_ == kRhythmSet ? circuit::kJazzmasterGuitar : active_;
}

int SkinSettings::activeSet() const {
    const juce::ScopedLock guard(lock_);
    return active_;
}

void SkinSettings::applySet(const Set& set) {
    const HistorySuppress quiet;   // loading a set is not an edit
    for (std::size_t i = 0; i < kNumSkinParams; ++i) setPlainValue(apvts_, kSkinParamIds[i], set[i]);
}

void SkinSettings::sync() {
    bool changed = false;
    Set toApply {};
    {
        const juce::ScopedLock guard(lock_);
        const int g = wantedSet();
        capture(active_);
        shareJazzmasterPickups();   // the two circuits' coils are one set of values, whichever circuit is live
        if (g != active_) {
            active_ = g;
            toApply = sets_[static_cast<std::size_t>(active_)];
            changed = true;
        }
    }
    if (changed) {
        applySet(toApply);
        if (onSkinChanged) onSkinChanged();
    }
}

float SkinSettings::stored(int skin, const char* id) const {
    const juce::ScopedLock guard(lock_);
    const int i = indexOf(id);
    return i < 0 ? 0.0f : sets_[static_cast<std::size_t>(setIndex(skin))][static_cast<std::size_t>(i)];
}

bool SkinSettings::isEdited(int skin, const char* id) const {
    const juce::ScopedLock guard(lock_);
    return !sameValue(stored(skin, id), skinFactoryValue(skin, id));
}

bool SkinSettings::anyEdited(int skin) const {
    const juce::ScopedLock guard(lock_);
    for (auto* id : kSkinParamIds) {
        if (isEdited(skin, id)) return true;
        if (setIndex(skin) == circuit::kJazzmasterGuitar && isEdited(kRhythmSet, id)) return true;
    }
    return false;
}

SkinSettings::Snapshot SkinSettings::snapshotSets() {
    const juce::ScopedLock guard(lock_);
    capture(active_);
    return sets_;
}

void SkinSettings::restoreSets(const Snapshot& snapshot) {
    Set toApply {};
    {
        const juce::ScopedLock guard(lock_);
        sets_ = snapshot;
        toApply = sets_[static_cast<std::size_t>(active_)];
    }
    applySet(toApply);
}

void SkinSettings::resetSkin(int skin) {
    bool shouldApply = false;
    Set toApply {};
    {
        const juce::ScopedLock guard(lock_);
        const int s = setIndex(skin);
        for (int set : { s, s == circuit::kJazzmasterGuitar ? kRhythmSet : s }) {   // the Jazzmaster resets both circuits
            for (std::size_t i = 0; i < kNumSkinParams; ++i) sets_[static_cast<std::size_t>(set)][i] = factoryAt(set, i);
            if (set == active_) {
                toApply = sets_[static_cast<std::size_t>(set)];
                shouldApply = true;
            }
        }
    }
    if (shouldApply) applySet(toApply);
}

void SkinSettings::resetAll() {
    Set toApply {};
    {
        const juce::ScopedLock guard(lock_);
        for (int s = 0; s < kNumSkinSets; ++s)
            for (std::size_t i = 0; i < kNumSkinParams; ++i) sets_[static_cast<std::size_t>(s)][i] = factoryAt(s, i);
        toApply = sets_[static_cast<std::size_t>(active_)];
    }
    applySet(toApply);
}

namespace {
juce::ValueTree buildSkinTree(const SkinSettings::Snapshot& sets) {
    juce::ValueTree tree("skinSettings");
    for (int s = 0; s < kNumSkinSets; ++s) {
        juce::ValueTree skin("skin");
        skin.setProperty("id", s, nullptr);
        for (std::size_t i = 0; i < kNumSkinParams; ++i)
            skin.setProperty(kSkinParamIds[i], static_cast<double>(sets[static_cast<std::size_t>(s)][i]), nullptr);
        tree.appendChild(skin, nullptr);
    }
    return tree;
}
}  // namespace

juce::ValueTree SkinSettings::toValueTree() const {
    const juce::ScopedLock guard(lock_);
    return buildSkinTree(sets_);
}

void SkinSettings::exportToState(juce::ValueTree& state) const {
    Snapshot snap {};
    int act = 0;
    {
        const juce::ScopedLock guard(lock_);
        snap = sets_;
        act = active_;
    }
    for (std::size_t i = 0; i < kNumSkinParams; ++i)
        snap[static_cast<std::size_t>(act)][i] = apvts_.getRawParameterValue(kSkinParamIds[i])->load();
    if (act == kRhythmSet || act == circuit::kJazzmasterGuitar) {
        const auto other = static_cast<std::size_t>(act == kRhythmSet ? circuit::kJazzmasterGuitar : kRhythmSet);
        for (std::size_t i = 0; i < 9; ++i) snap[other][i] = snap[static_cast<std::size_t>(act)][i];
    }
    const int wanted = wantedSet();
    if (wanted != act) {
        const auto& target = snap[static_cast<std::size_t>(wanted)];
        for (std::size_t i = 0; i < kNumSkinParams; ++i) {
            auto node = state.getChildWithProperty("id", kSkinParamIds[i]);
            if (node.isValid()) {
                node.setProperty("value", target[i], nullptr);
            } else {
                juce::ValueTree p("PARAM");
                p.setProperty("id", kSkinParamIds[i], nullptr);
                p.setProperty("value", target[i], nullptr);
                state.appendChild(p, nullptr);
            }
        }
    }
    state.removeChild(state.getChildWithName("skinSettings"), nullptr);
    state.appendChild(buildSkinTree(snap), nullptr);
}

void SkinSettings::fromValueTree(const juce::ValueTree& tree) {
    const juce::ScopedLock guard(lock_);
    for (int s = 0; s < kNumSkinSets; ++s)
        for (std::size_t i = 0; i < kNumSkinParams; ++i) sets_[static_cast<std::size_t>(s)][i] = factoryAt(s, i);
    for (const auto& skin : tree) {
        if (!skin.hasType("skin")) continue;
        const int id = skin.getProperty("id", -1);
        if (id < 0 || id >= kNumSkinSets) continue;
        for (std::size_t i = 0; i < kNumSkinParams; ++i) {
            const juce::String text = skin.getProperty(kSkinParamIds[i]).toString().trim();
            if (text.isEmpty() || !text.containsOnly("0123456789+-.eE") || !text.containsAnyOf("0123456789")) continue;
            auto* param = dynamic_cast<juce::RangedAudioParameter*>(apvts_.getParameter(kSkinParamIds[i]));
            if (param == nullptr) continue;
            const float val = static_cast<float>(text.getDoubleValue());
            if (!std::isfinite(val)) continue;
            sets_[static_cast<std::size_t>(id)][i] = param->getNormalisableRange().snapToLegalValue(val);
        }
    }
    active_ = wantedSet();
    capture(active_);
    shareJazzmasterPickups();   // the active circuit's coils win
}

void SkinSettings::shareJazzmasterPickups() {
    if (active_ != kRhythmSet && active_ != circuit::kJazzmasterGuitar) return;
    const auto other = static_cast<std::size_t>(active_ == kRhythmSet ? circuit::kJazzmasterGuitar : kRhythmSet);
    for (std::size_t i = 0; i < 9; ++i) sets_[other][i] = sets_[static_cast<std::size_t>(active_)][i];
}

}  // namespace potlab
