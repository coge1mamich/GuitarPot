#pragma once

// Real-time tone-stack filter (spec 4.2 - 4.4): smooths the continuous user
// parameters (30 ms), recomputes the H_virt / H_rec biquad cascade every 32
// samples counted globally, and switches structure changes, discrete parameter
// changes and A/B switches with a 20 ms linear (equal-gain) crossfade between
// two cascades. Allocation-, lock- and exception-free after construction.
// Standard library only.

#include <array>
#include <cstdint>

#include "circuit/Discretizer.h"
#include "circuit/Settings.h"
#include "dsp/BiquadCascade.h"
#include "dsp/Smoother.h"

namespace potlab::dsp {

class ToneStackProcessor {
public:
    // Resets everything, including the parameters (back to defaults until the next setParams).
    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    // Clears filter state and the sample counter; keeps the last parameters (snapped) and any
    // pending requestCrossfade.
    void reset();
    // Once per block, before process. Only sets smoother targets and the pending
    // discrete values; the first call after prepare/reset snaps the smoothers.
    void setParams(const circuit::UserParams&, const circuit::RecordingParams&);
    // The next setParams snaps the smoothers and its values are applied via a crossfade (A/B switch).
    void requestCrossfade();
    // In place; channels beyond kMaxChannels are left untouched.
    void process(float* const* channels, int numChannels, int numSamples);

private:
    enum Continuous { kVolume, kTone1, kTone2, kCap1Dev, kCap2Dev, kTbCap, kTbRes, kCableLen, kNumContinuous };

    struct Slot {
        BiquadCascade cascade;
        circuit::CascadeCoeffs coeffs {};
        circuit::RootCache cache {};
        circuit::UserParams params {};       // params the coefficients were computed from
        circuit::RecordingParams rec {};
    };

    enum class InPlace { Applied, Failed, NeedsFade };

    circuit::UserParams smoothedParams() const;
    void update();                       // at every global sample index divisible by kUpdateInterval
    bool install(Slot&, const circuit::UserParams&, const circuit::RecordingParams&);   // cold, fresh state
    InPlace updateInPlace(Slot&, const circuit::UserParams&, const circuit::RecordingParams&);
    bool startFade(const circuit::UserParams&, const circuit::RecordingParams&);
    void processChunk(float* const* channels, int numChannels, int start, int n);
    void noteFailure(const circuit::UserParams&, const circuit::RecordingParams&);

    double fs_ = 48000.0;
    int fadeLen_ = 960;
    std::array<Smoother, kNumContinuous> smoothers_ {};
    std::array<Slot, 2> slots_ {};
    int cur_ = 0;                        // slot that is playing (fading out while fading_)
    bool fading_ = false;
    int fadePos_ = 0;

    circuit::UserParams pending_ {};
    circuit::RecordingParams pendingRec_ {};
    bool haveParams_ = false, installed_ = false, snapNext_ = true;
    bool crossfadeOnNextParams_ = false, forceFade_ = false;
    std::uint64_t sampleIndex_ = 0;

    // Last params whose discretize failed; not retried until the params change.
    bool failed_ = false;
    circuit::UserParams failedParams_ {};
    circuit::RecordingParams failedRec_ {};

    std::array<std::array<float, kUpdateInterval>, kMaxChannels> scratch_ {};
};

}  // namespace potlab::dsp
