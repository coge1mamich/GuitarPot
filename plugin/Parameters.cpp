#include "plugin/Parameters.h"

#include <iterator>
#include <memory>

#include "circuit/Parts.h"

namespace potlab {

const std::array<const char*, 40> kAllParamIds {
    ids::inGain, ids::outGain,
    ids::volume, ids::tone, ids::position, ids::volumeUp, ids::toneUp,
    ids::toneWiring, ids::volPotValue, ids::volPotTaper, ids::tonePotValue, ids::tonePotTaper,
    ids::tone1CapValue, ids::tone2CapValue, ids::tone1CapType, ids::tone2CapType,
    ids::tone1CapDev, ids::tone2CapDev, ids::tbType, ids::tbCap, ids::tbRes, ids::cableLen,
    ids::recVolPot, ids::recTonePot, ids::recToneCap, ids::recCableLen, ids::recInputZ, ids::recInputZCustom,
    ids::pickupMode, ids::guitar, ids::toneSwitch,
    ids::puFrontL, ids::puFrontR, ids::puFrontCp,
    ids::puMiddleL, ids::puMiddleR, ids::puMiddleCp,
    ids::puRearL, ids::puRearR, ids::puRearCp,
};

const std::array<const char*, 20> kAbParamIds {
    ids::volume, ids::tone, ids::position, ids::volumeUp, ids::toneUp,
    ids::toneWiring, ids::volPotValue, ids::volPotTaper, ids::tonePotValue, ids::tonePotTaper,
    ids::tone1CapValue, ids::tone2CapValue, ids::tone1CapType, ids::tone2CapType,
    ids::tone1CapDev, ids::tone2CapDev, ids::tbType, ids::tbCap, ids::tbRes, ids::cableLen,
};

namespace {

constexpr int kVersionHint = 1;

const juce::StringArray kPotChoices { "250k", "500k", "1M" };
const juce::StringArray kTaperChoices { "A", "B" };
const juce::StringArray kCapChoices { "0.1uF", "0.068uF", "0.047uF", "0.033uF", "0.022uF", "0.015uF", "0.01uF" };
const juce::StringArray kCapTypeChoices { "Ceramic", "Polyester", "Polypropylene", "Paper in Oil" };
const juce::StringArray kTbTypeChoices { "None", "Cap", "Cap || R", "Cap + R" };
const juce::StringArray kWiringChoices { "Vintage", "Modern" };
const juce::StringArray kPickupModeChoices { "Natural", "Pot only" };
juce::StringArray kGuitarChoices() {
    juce::StringArray names;
    for (const auto& g : circuit::kGuitars) names.add(g.name);
    return names;
}
const juce::StringArray kToneSwitchChoices { "Slight", "Off", "Medium" };
const juce::StringArray kInputZChoices { "500k", "1M", "2.2M", "Custom" };

juce::ParameterID pid(const char* id) { return { id, kVersionHint }; }

// Engineering notation with a unit, e.g. 1e-9 F -> "1.00 nF", 150e3 Ohm -> "150 kOhm".
juce::String engineering(float v, const char* unit) {
    struct Prefix { double scale; const char* name; };
    static constexpr Prefix kPrefixes[] { { 1e6, "M" }, { 1e3, "k" }, { 1.0, "" }, { 1e-9, "n" }, { 1e-12, "p" } };
    const double a = std::abs(static_cast<double>(v));
    std::size_t k = 0;
    while (k + 1 < std::size(kPrefixes) && a < kPrefixes[k].scale * 0.9995) ++k;
    const double x = v / kPrefixes[k].scale;
    const int decimals = std::abs(x) >= 100.0 ? 0 : (std::abs(x) >= 10.0 ? 1 : 2);
    return juce::String(x, decimals) + " " + kPrefixes[k].name + unit;
}

// Log-skewed range (centre at the geometric mean).
juce::NormalisableRange<float> logRange(float lo, float hi) {
    juce::NormalisableRange<float> r(lo, hi);
    r.setSkewForCentre(std::sqrt(lo * hi));
    return r;
}

juce::AudioParameterFloatAttributes withUnit(const char* unit) {
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction(
        [unit](float v, int) { return engineering(v, unit); });
}

// An on/off parameter that snaps what a host sends it to exactly 0 or 1. juce::AudioParameterBool keeps the raw value
// (a validator fuzzing it with 0.108 leaves 0.108), and then APVTS, which holds the snapped 0, sees nothing to change
// when a saved state with 0 is restored.
class SwitchParameter : public juce::RangedAudioParameter {
public:
    SwitchParameter(const juce::ParameterID& id, const juce::String& name, bool def)
        : juce::RangedAudioParameter(id, name), value_(def ? 1.0f : 0.0f), default_(def ? 1.0f : 0.0f) {}

    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range_; }
    bool isBoolean() const override { return true; }
    bool isDiscrete() const override { return true; }
    int getNumSteps() const override { return 2; }
    float getDefaultValue() const override { return default_; }
    float getValue() const override { return value_.load(); }
    juce::String getText(float v, int) const override { return v >= 0.5f ? "On" : "Off"; }
    float getValueForText(const juce::String& text) const override {
        const auto t = text.trim().toLowerCase();
        return (t == "on" || t == "yes" || t == "true" || t.getIntValue() != 0) ? 1.0f : 0.0f;
    }

private:
    void setValue(float v) override { value_ = v >= 0.5f ? 1.0f : 0.0f; }

    juce::NormalisableRange<float> range_ { 0.0f, 1.0f, 1.0f };
    std::atomic<float> value_, default_;
};

std::unique_ptr<juce::AudioParameterFloat> knob(const char* id, const char* name) {
    return std::make_unique<juce::AudioParameterFloat>(pid(id), name, juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 10.0f);
}

std::unique_ptr<juce::AudioParameterFloat> gainDb(const char* id, const char* name) {
    return std::make_unique<juce::AudioParameterFloat>(
        pid(id), name, juce::NormalisableRange<float>(-24.0f, 24.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB"));
}

std::unique_ptr<juce::AudioParameterChoice> choice(const char* id, const char* name, const juce::StringArray& items,
                                                   int defaultIndex, bool automatable = true) {
    return std::make_unique<juce::AudioParameterChoice>(
        pid(id), name, items, defaultIndex, juce::AudioParameterChoiceAttributes().withAutomatable(automatable));
}

// Deviation -1..+1 shown as ±N% of the currently selected cap type's range.
std::unique_ptr<juce::AudioParameterFloat> capDeviation(const char* id, const char* name,
                                                        const juce::AudioParameterChoice* type) {
    auto range = [type] { return circuit::capDeviationRange(static_cast<circuit::CapType>(type->getIndex())); };
    return std::make_unique<juce::AudioParameterFloat>(
        pid(id), name, juce::NormalisableRange<float>(-1.0f, 1.0f), 0.0f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction([range](float v, int) {
                const int pct = juce::roundToInt(v * range() * 100.0);
                return (pct > 0 ? "+" : "") + juce::String(pct) + "%";
            })
            .withValueFromStringFunction([range](const juce::String& s) {
                return juce::jlimit(-1.0f, 1.0f, static_cast<float>(s.retainCharacters("+-.0123456789").getDoubleValue()
                                                                    / (range() * 100.0)));
            }));
}

}  // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto notAutomatable = juce::AudioParameterFloatAttributes().withAutomatable(false);

    // 5.1 I/O
    layout.add(gainDb(ids::inGain, "Input Gain"), gainDb(ids::outGain, "Output Gain"));

    // 5.2 Main
    layout.add(knob(ids::volume, "Volume"), knob(ids::tone, "Master Tone"),
               std::make_unique<juce::AudioParameterInt>(pid(ids::position), "Recorded Pickup", 1, 5, 3),
               std::make_unique<SwitchParameter>(pid(ids::volumeUp), "Volume Pull-Up", false),
               std::make_unique<SwitchParameter>(pid(ids::toneUp), "Master Tone Pull-Up", false));

    // 5.3 Wiring / Parts
    auto cap1Type = choice(ids::tone1CapType, "Tone Cap Type", kCapTypeChoices, 0);
    auto cap2Type = choice(ids::tone2CapType, "Middle Cap Type", kCapTypeChoices, 0);
    auto cap1Dev = capDeviation(ids::tone1CapDev, "Tone Cap Dev.", cap1Type.get());
    auto cap2Dev = capDeviation(ids::tone2CapDev, "Middle Cap Dev.", cap2Type.get());
    layout.add(choice(ids::toneWiring, "Tone Wiring", kWiringChoices, 0),
               choice(ids::volPotValue, "Vol Pot", kPotChoices, 0),
               choice(ids::volPotTaper, "Vol Taper", kTaperChoices, 0),
               choice(ids::tonePotValue, "Tone Pot", kPotChoices, 0),
               choice(ids::tonePotTaper, "Tone Taper", kTaperChoices, 0),
               choice(ids::tone1CapValue, "Tone Cap", kCapChoices, 2),
               choice(ids::tone2CapValue, "Middle Cap", kCapChoices, 2),
               std::move(cap1Type), std::move(cap2Type), std::move(cap1Dev), std::move(cap2Dev),
               choice(ids::tbType, "Treble Bleed", kTbTypeChoices, 0),
               std::make_unique<juce::AudioParameterFloat>(pid(ids::tbCap), "TB Cap", logRange(470e-12f, 2.2e-9f), 1e-9f,
                                                           withUnit("F")),
               std::make_unique<juce::AudioParameterFloat>(pid(ids::tbRes), "TB Res",
                                                           juce::NormalisableRange<float>(100e3f, 330e3f), 150e3f,
                                                           withUnit("Ohm")),
               std::make_unique<juce::AudioParameterFloat>(pid(ids::cableLen), "Cable",
                                                           juce::NormalisableRange<float>(0.5f, 10.0f), 3.0f,
                                                           juce::AudioParameterFloatAttributes().withLabel("m")));

    // 5.4 Recording (not automatable)
    layout.add(choice(ids::recVolPot, "Guitar Vol Pot", kPotChoices, 0, false),
               choice(ids::recTonePot, "Guitar Tone Pot", kPotChoices, 0, false),
               choice(ids::recToneCap, "Guitar Tone Cap", kCapChoices, 2, false),
               std::make_unique<juce::AudioParameterFloat>(pid(ids::recCableLen), "Rec Cable",
                                                           juce::NormalisableRange<float>(0.5f, 10.0f), 3.0f,
                                                           notAutomatable.withLabel("m")),
               choice(ids::recInputZ, "Interface Input Z", kInputZChoices, 1, false),
               choice(ids::pickupMode, "Pickup Resonance", kPickupModeChoices, 0, false),
               choice(ids::guitar, "Guitar", kGuitarChoices(), 0, false),
               choice(ids::toneSwitch, "Tone Switch", kToneSwitchChoices, 1),
               std::make_unique<juce::AudioParameterFloat>(pid(ids::recInputZCustom), "Custom Input Z",
                                                           logRange(100e3f, 10e6f), 1e6f,
                                                           withUnit("Ohm").withAutomatable(false)));

    // 5.5 Advanced: pickups (not automatable), defaults from spec 3.5
    static constexpr const char* kPickupNames[] { "Front", "Middle", "Rear" };
    for (std::size_t p = 0; p < kPickupParamIds.size(); ++p) {
        const auto& d = circuit::kGuitars[0].pickups[p];   // the default guitar
        const juce::String name(kPickupNames[p]);
        layout.add(std::make_unique<juce::AudioParameterFloat>(pid(kPickupParamIds[p][0]), name + " L",
                                                               juce::NormalisableRange<float>(1.0f, 10.0f),
                                                               static_cast<float>(d.L), notAutomatable.withLabel("H")),
                   std::make_unique<juce::AudioParameterFloat>(pid(kPickupParamIds[p][1]), name + " R",
                                                               juce::NormalisableRange<float>(2e3f, 20e3f),
                                                               static_cast<float>(d.R),
                                                               withUnit("Ohm").withAutomatable(false)),
                   std::make_unique<juce::AudioParameterFloat>(pid(kPickupParamIds[p][2]), name + " Cp",
                                                               juce::NormalisableRange<float>(50e-12f, 500e-12f),
                                                               static_cast<float>(d.Cp),
                                                               withUnit("F").withAutomatable(false)));
    }
    return layout;
}

float pickupPresetValue(int guitar, std::size_t pickup, std::size_t field) {
    const auto& pk = circuit::kGuitars[static_cast<std::size_t>(guitarIndex(guitar))].pickups[pickup];
    return static_cast<float>(field == 0 ? pk.L : (field == 1 ? pk.R : pk.Cp));
}

namespace {
int currentGuitar(juce::AudioProcessorValueTreeState& apvts) {
    return static_cast<int>(std::lround(apvts.getRawParameterValue(ids::guitar)->load()));
}
bool sameValue(float a, float b) { return std::abs(a - b) <= 2e-3f * std::abs(b); }
}  // namespace

bool pickupEdited(juce::AudioProcessorValueTreeState& apvts, std::size_t pickup, std::size_t field) {
    const float v = apvts.getRawParameterValue(kPickupParamIds[pickup][field])->load();
    return !sameValue(v, pickupPresetValue(currentGuitar(apvts), pickup, field));
}

bool anyPickupEdited(juce::AudioProcessorValueTreeState& apvts) {
    for (std::size_t p = 0; p < kPickupParamIds.size(); ++p)
        for (std::size_t k = 0; k < 3; ++k)
            if (pickupEdited(apvts, p, k)) return true;
    return false;
}

void switchGuitarPickups(juce::AudioProcessorValueTreeState& apvts, int fromGuitar, int toGuitar) {
    for (std::size_t p = 0; p < kPickupParamIds.size(); ++p)
        for (std::size_t k = 0; k < 3; ++k) {
            auto* param = apvts.getParameter(kPickupParamIds[p][k]);
            const float v = apvts.getRawParameterValue(kPickupParamIds[p][k])->load();
            if (param != nullptr && sameValue(v, pickupPresetValue(fromGuitar, p, k)))
                param->setValueNotifyingHost(param->convertTo0to1(pickupPresetValue(toGuitar, p, k)));
        }
}

void resetPickupParams(juce::AudioProcessorValueTreeState& apvts, int guitar) {
    if (guitar < 0)
        if (auto* g = apvts.getRawParameterValue(ids::guitar)) guitar = static_cast<int>(std::lround(g->load()));
    const auto& pickups = circuit::kGuitars[static_cast<std::size_t>(guitarIndex(guitar))].pickups;
    for (std::size_t p = 0; p < kPickupParamIds.size(); ++p) {
        const double values[3] { pickups[p].L, pickups[p].R, pickups[p].Cp };
        for (std::size_t k = 0; k < 3; ++k)
            if (auto* param = apvts.getParameter(kPickupParamIds[p][k]))
                param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(values[k])));
    }
}

}  // namespace potlab
