#include "circuit/ParamMapping.h"

#include <algorithm>
#include <cstddef>

namespace potlab::circuit {

namespace {

template <typename Arr>
double pick(const Arr& a, int index) {
    const int last = static_cast<int>(a.size()) - 1;
    return a[static_cast<std::size_t>(std::clamp(index, 0, last))];
}

int clampType(int t) { return std::clamp(t, 0, 3); }

}  // namespace

CircuitSettings makeVirtual(const UserParams& u, const SourceParams& r) {
    CircuitSettings s;
    s.position = u.position;
    s.layout = static_cast<Layout>(std::clamp(u.layout, 0, 2));
    s.volPotR = pick(kPotValues, u.volPot);
    s.tonePotR = pick(kPotValues, u.tonePot);
    s.volTaperA = u.volTaper == 0;
    s.toneTaperA = u.toneTaper == 0;
    // Pot only models the pots' own attenuation with the pickup taken out of the picture. A pulled-up pot is then
    // simply a pot at 10; with the natural pickup the pot really leaves the circuit and its load goes with it.
    const bool pullVol = u.volBypass && !u.potOnly, pullTone = u.toneBypass && !u.potOnly;
    s.volume = u.potOnly && u.volBypass ? 10.0f : u.volume;
    s.tone1 = u.potOnly && u.toneBypass ? 10.0f : u.tone1;
    s.volBypass = pullVol;
    s.toneBypass = pullTone;
    s.cap1 = makeCap(pick(kCapValues, u.cap1Value), static_cast<CapType>(clampType(u.cap1Type)), u.cap1Dev);
    s.presetTone = kPresetToneKnob[std::clamp(u.toneSwitch, 0, 2)];
    s.tb = static_cast<TrebleBleed>(clampType(u.tbType));
    s.tbC = u.tbCap;
    s.tbR = u.tbRes;
    s.cableMeters = u.cableLen;
    s.rIn = kInputZOhms;
    s.pickups = r.pickups;
    return s;
}

}  // namespace potlab::circuit
