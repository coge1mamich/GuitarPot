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
    // Bypassed means out of the circuit, with its load: a pulled-up pot (or the tone circuit) takes no part.
    s.volume = u.volume;
    s.tone1 = u.tone1;
    s.volBypass = u.volBypass;
    s.toneBypass = u.toneBypass;
    s.cap1 = makeCap(pick(kCapValues, u.cap1Value), static_cast<CapType>(clampType(u.cap1Type)), u.cap1Dev);
    s.presetTone = kPresetToneKnob[std::clamp(u.toneSwitch, 0, 2)];
    s.tb = static_cast<TrebleBleed>(clampType(u.tbType));
    s.tbC = u.tbCap;
    s.tbR = u.tbRes;
    s.cableMeters = u.cableBypass ? 0.0 : u.cableLen;
    s.rIn = r.inputOhms;
    s.pickups = r.pickups;
    // Pot only (pickup bypass): the pickup's resonance is damped away, and the cable and the interface input go with
    // it, so with the pots bypassed too nothing is left in the signal path.
    if (u.potOnly) {
        s.cableMeters = 0.0;
        s.rIn = kIdealInputOhms;
    }
    return s;
}

}  // namespace potlab::circuit
