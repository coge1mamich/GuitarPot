#include "plugin/SkinSettings.h"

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
constexpr std::array<float, 10> wiring(float pot, float cap) { return { pot, 0, pot, 0, cap, 0, 0, 0, 1e-9f, 150000.0f }; }
constexpr std::array<std::array<float, 10>, circuit::kNumGuitars> kFactoryWiring {{
    wiring(1, 4),    // LP Special (P-90): 500k, 0.022 uF
    wiring(0, 2),    // Stratocaster: 250k, 0.047 uF
    wiring(0, 2),    // Telecaster: 250k, 0.047 uF
    wiring(1, 4),    // Les Paul (PAF): 500k, 0.022 uF
    wiring(1, 4) }}; // Gretsch Tennessean: 500k, 0.022 uF

int indexOf(const char* id) {
    for (std::size_t i = 0; i < kNumSkinParams; ++i)
        if (std::strcmp(kSkinParamIds[i], id) == 0) return static_cast<int>(i);
    return -1;
}

float factoryAt(int skin, std::size_t i) {
    const int g = guitarIndex(skin);
    if (i < 9) return pickupPresetValue(g, i / 3, i % 3);
    return kFactoryWiring[static_cast<std::size_t>(g)][i - 9];
}

bool sameValue(float a, float b) { return std::abs(a - b) <= 2e-3f * std::abs(b); }

}  // namespace

bool isSkinParamId(const char* id) { return indexOf(id) >= 0; }

float skinFactoryValue(int skin, const char* id) {
    const int i = indexOf(id);
    return i < 0 ? 0.0f : factoryAt(skin, static_cast<std::size_t>(i));
}

SkinSettings::SkinSettings(juce::AudioProcessorValueTreeState& apvts) : apvts_(apvts) {
    for (int s = 0; s < circuit::kNumGuitars; ++s)
        for (std::size_t i = 0; i < kNumSkinParams; ++i) sets_[static_cast<std::size_t>(s)][i] = factoryAt(s, i);
    active_ = guitarIndex(static_cast<int>(std::lround(apvts_.getRawParameterValue(ids::guitar)->load())));
    capture(active_);
    for (auto* id : kSkinParamIds) apvts_.addParameterListener(id, this);
    apvts_.addParameterListener(ids::guitar, this);
}

SkinSettings::~SkinSettings() {
    cancelPendingUpdate();
    for (auto* id : kSkinParamIds) apvts_.removeParameterListener(id, this);
    apvts_.removeParameterListener(ids::guitar, this);
}

void SkinSettings::capture(int skin) {
    auto& set = sets_[static_cast<std::size_t>(skin)];
    for (std::size_t i = 0; i < kNumSkinParams; ++i) set[i] = apvts_.getRawParameterValue(kSkinParamIds[i])->load();
}

void SkinSettings::apply(int skin) {
    const auto& set = sets_[static_cast<std::size_t>(skin)];
    for (std::size_t i = 0; i < kNumSkinParams; ++i) setPlainValue(apvts_, kSkinParamIds[i], set[i]);
}

void SkinSettings::sync() {
    bool changed = false;
    {
        const juce::ScopedLock guard(lock_);
        const int g = guitarIndex(static_cast<int>(std::lround(apvts_.getRawParameterValue(ids::guitar)->load())));
        capture(active_);
        if (g != active_) {
            active_ = g;
            apply(active_);
            changed = true;
        }
    }
    if (changed && onSkinChanged) onSkinChanged();
}

float SkinSettings::stored(int skin, const char* id) const {
    const juce::ScopedLock guard(lock_);
    const int i = indexOf(id);
    return i < 0 ? 0.0f : sets_[static_cast<std::size_t>(guitarIndex(skin))][static_cast<std::size_t>(i)];
}

bool SkinSettings::isEdited(int skin, const char* id) const {
    const juce::ScopedLock guard(lock_);
    return !sameValue(stored(skin, id), skinFactoryValue(skin, id));
}

bool SkinSettings::anyEdited(int skin) const {
    const juce::ScopedLock guard(lock_);
    for (auto* id : kSkinParamIds)
        if (isEdited(skin, id)) return true;
    return false;
}

void SkinSettings::resetSkin(int skin) {
    const juce::ScopedLock guard(lock_);
    const int s = guitarIndex(skin);
    for (std::size_t i = 0; i < kNumSkinParams; ++i) sets_[static_cast<std::size_t>(s)][i] = factoryAt(s, i);
    if (s == active_) apply(s);
}

void SkinSettings::resetAll() {
    const juce::ScopedLock guard(lock_);
    for (int s = 0; s < circuit::kNumGuitars; ++s) resetSkin(s);
}

juce::ValueTree SkinSettings::toValueTree() const {
    const juce::ScopedLock guard(lock_);
    juce::ValueTree tree("skinSettings");
    for (int s = 0; s < circuit::kNumGuitars; ++s) {
        juce::ValueTree skin("skin");
        skin.setProperty("id", s, nullptr);
        for (std::size_t i = 0; i < kNumSkinParams; ++i)
            skin.setProperty(kSkinParamIds[i], static_cast<double>(sets_[static_cast<std::size_t>(s)][i]), nullptr);
        tree.appendChild(skin, nullptr);
    }
    return tree;
}

void SkinSettings::fromValueTree(const juce::ValueTree& tree) {
    const juce::ScopedLock guard(lock_);
    for (int s = 0; s < circuit::kNumGuitars; ++s)
        for (std::size_t i = 0; i < kNumSkinParams; ++i) sets_[static_cast<std::size_t>(s)][i] = factoryAt(s, i);
    for (const auto& skin : tree) {
        if (!skin.hasType("skin")) continue;
        const int id = skin.getProperty("id", -1);
        if (id < 0 || id >= circuit::kNumGuitars) continue;
        for (std::size_t i = 0; i < kNumSkinParams; ++i) {
            const juce::String text = skin.getProperty(kSkinParamIds[i]).toString().trim();
            if (text.isEmpty() || !text.containsOnly("0123456789+-.eE")) continue;
            auto* param = dynamic_cast<juce::RangedAudioParameter*>(apvts_.getParameter(kSkinParamIds[i]));
            if (param == nullptr) continue;
            sets_[static_cast<std::size_t>(id)][i] = param->getNormalisableRange().snapToLegalValue(static_cast<float>(text.getDoubleValue()));
        }
    }
    active_ = guitarIndex(static_cast<int>(std::lround(apvts_.getRawParameterValue(ids::guitar)->load())));
    capture(active_);
}

}  // namespace potlab
