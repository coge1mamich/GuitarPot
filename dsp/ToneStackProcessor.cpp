#include "dsp/ToneStackProcessor.h"

#include <cmath>
#include <cstddef>

#include "circuit/Network.h"
#include "circuit/ParamMapping.h"

namespace potlab::dsp {

namespace {

constexpr double kSmoothSeconds = 0.030;
constexpr double kFadeSeconds = 0.020;
// Cascades whose trailing gain is this large hold near-cancelling sections: moving their coefficients under a live
// state throws transients far above the (modest) response, so they are rebuilt with a crossfade instead.
constexpr double kMaxInPlaceGain = 1.0e5;

bool sameDiscrete(const circuit::UserParams& a, const circuit::UserParams& b) {
    return a.position == b.position && a.toneWiring == b.toneWiring && a.volPot == b.volPot &&
           a.tonePot == b.tonePot && a.volTaper == b.volTaper && a.toneTaper == b.toneTaper &&
           a.cap1Value == b.cap1Value && a.cap2Value == b.cap2Value && a.cap1Type == b.cap1Type &&
           a.cap2Type == b.cap2Type && a.tbType == b.tbType && a.volBypass == b.volBypass &&
           a.toneBypass == b.toneBypass && a.potOnly == b.potOnly;
}

bool sameContinuous(const circuit::UserParams& a, const circuit::UserParams& b) {
    return a.volume == b.volume && a.tone1 == b.tone1 && a.tone2 == b.tone2 && a.cap1Dev == b.cap1Dev &&
           a.cap2Dev == b.cap2Dev && a.tbCap == b.tbCap && a.tbRes == b.tbRes && a.cableLen == b.cableLen;
}

circuit::AnalogRatio ratioFor(const circuit::UserParams& u, const circuit::RecordingParams& r) {
    return circuit::makeRatio(circuit::makeVirtual(u, r), circuit::makeRecording(u, r));
}

}  // namespace

void ToneStackProcessor::prepare(double sampleRate, int /*maxBlockSize*/, int /*numChannels*/) {
    // State is sized for kMaxChannels and any block size (processing runs in
    // chunks of at most kUpdateInterval samples), so nothing depends on the
    // block size or channel count.
    fs_ = sampleRate;
    const long fade = std::lround(sampleRate * kFadeSeconds);
    fadeLen_ = fade > 1 ? static_cast<int>(fade) : 1;
    for (auto& s : smoothers_) s.prepare(sampleRate, kSmoothSeconds);
    pending_ = {};
    pendingRec_ = {};
    haveParams_ = false;
    crossfadeOnNextParams_ = false;
    forceFade_ = false;
    reset();
}

void ToneStackProcessor::reset() {
    for (auto& s : slots_) {
        s.cascade.reset();
        s.coeffs = {};
        s.cascade.setCoeffs(s.coeffs);   // identity until installed
        s.cache = {};
    }
    cur_ = 0;
    fading_ = false;
    fadePos_ = 0;
    installed_ = false;
    snapNext_ = true;   // a pending crossfadeOnNextParams_ / forceFade_ request survives reset
    failed_ = false;
    sampleIndex_ = 0;
    if (haveParams_) {
        const circuit::UserParams u = pending_;
        snapNext_ = false;
        smoothers_[kVolume].snap(u.volume);
        smoothers_[kTone1].snap(u.tone1);
        smoothers_[kTone2].snap(u.tone2);
        smoothers_[kCap1Dev].snap(u.cap1Dev);
        smoothers_[kCap2Dev].snap(u.cap2Dev);
        smoothers_[kTbCap].snap(u.tbCap);
        smoothers_[kTbRes].snap(u.tbRes);
        smoothers_[kCableLen].snap(u.cableLen);
    }
}

void ToneStackProcessor::requestCrossfade() { crossfadeOnNextParams_ = true; }

void ToneStackProcessor::setParams(const circuit::UserParams& u, const circuit::RecordingParams& rec) {
    const float values[kNumContinuous] = { u.volume, u.tone1, u.tone2, u.cap1Dev,
                                           u.cap2Dev, u.tbCap, u.tbRes, u.cableLen };
    const bool snap = snapNext_ || crossfadeOnNextParams_;
    for (int i = 0; i < kNumContinuous; ++i) {
        Smoother& s = smoothers_[static_cast<std::size_t>(i)];
        if (snap) s.snap(values[i]);
        else s.setTarget(values[i]);
    }
    if (crossfadeOnNextParams_) forceFade_ = true;
    crossfadeOnNextParams_ = false;
    snapNext_ = false;
    pending_ = u;
    pendingRec_ = rec;
    haveParams_ = true;
}

circuit::UserParams ToneStackProcessor::smoothedParams() const {
    circuit::UserParams u = pending_;
    u.volume = smoothers_[kVolume].current();
    u.tone1 = smoothers_[kTone1].current();
    u.tone2 = smoothers_[kTone2].current();
    u.cap1Dev = smoothers_[kCap1Dev].current();
    u.cap2Dev = smoothers_[kCap2Dev].current();
    u.tbCap = smoothers_[kTbCap].current();
    u.tbRes = smoothers_[kTbRes].current();
    u.cableLen = smoothers_[kCableLen].current();
    return u;
}

bool ToneStackProcessor::install(Slot& s, const circuit::UserParams& u, const circuit::RecordingParams& rec) {
    circuit::RootCache cache;   // cold
    circuit::CascadeCoeffs c;
    if (!circuit::discretize(ratioFor(u, rec), fs_, cache, c)) return false;
    s.cache = cache;
    s.coeffs = c;
    s.cascade.reset();
    s.cascade.setCoeffs(c);
    s.params = u;
    s.rec = rec;
    return true;
}

ToneStackProcessor::InPlace ToneStackProcessor::updateInPlace(Slot& s, const circuit::UserParams& u,
                                                              const circuit::RecordingParams& rec) {
    circuit::RootCache trial = s.cache;   // committed only if the update is applied
    circuit::CascadeCoeffs c;
    if (!circuit::discretize(ratioFor(u, rec), fs_, trial, c)) return InPlace::Failed;
    if (c.coldRestart || !c.sameStructure(s.coeffs) || c.gain > kMaxInPlaceGain) return InPlace::NeedsFade;
    s.cache = trial;
    s.coeffs = c;
    s.cascade.setCoeffs(c);
    s.params = u;
    return InPlace::Applied;
}

bool ToneStackProcessor::startFade(const circuit::UserParams& u, const circuit::RecordingParams& rec) {
    if (!install(slots_[static_cast<std::size_t>(1 - cur_)], u, rec)) return false;
    fading_ = true;
    fadePos_ = 0;
    return true;
}

void ToneStackProcessor::noteFailure(const circuit::UserParams& u, const circuit::RecordingParams& rec) {
    failed_ = true;
    failedParams_ = u;
    failedRec_ = rec;
}

void ToneStackProcessor::update() {
    if (!haveParams_) return;
    const circuit::UserParams want = smoothedParams();
    const circuit::RecordingParams& rec = pendingRec_;

    // A failed discretize keeps the current coefficients and is retried only
    // once the (smoothed) params differ from the failed attempt.
    if (failed_ && sameDiscrete(want, failedParams_) && sameContinuous(want, failedParams_) && rec == failedRec_)
        return;
    failed_ = false;

    if (!installed_) {   // first coefficients after prepare/reset: no fade
        if (install(slots_[static_cast<std::size_t>(cur_)], want, rec)) {
            installed_ = true;
            forceFade_ = false;
        } else {
            noteFailure(want, rec);
        }
        return;
    }

    if (fading_) {
        // Continuous changes that keep the structure follow the incoming cascade;
        // anything else is queued until the fade ends.
        Slot& in = slots_[static_cast<std::size_t>(1 - cur_)];
        if (!forceFade_ && sameDiscrete(want, in.params) && rec == in.rec && !sameContinuous(want, in.params) &&
            updateInPlace(in, want, rec) == InPlace::Failed)
            noteFailure(want, rec);
        return;
    }

    Slot& s = slots_[static_cast<std::size_t>(cur_)];
    if (forceFade_ || !sameDiscrete(want, s.params) || !(rec == s.rec)) {
        if (startFade(want, rec)) forceFade_ = false;
        else noteFailure(want, rec);
        return;
    }
    if (sameContinuous(want, s.params)) return;
    const InPlace r = updateInPlace(s, want, rec);
    if (r == InPlace::Failed || (r == InPlace::NeedsFade && !startFade(want, rec))) noteFailure(want, rec);
}

void ToneStackProcessor::processChunk(float* const* channels, int numChannels, int start, int n) {
    Slot& out = slots_[static_cast<std::size_t>(cur_)];
    if (!fading_) {
        out.cascade.process(channels, numChannels, start, n);
        return;
    }
    Slot& in = slots_[static_cast<std::size_t>(1 - cur_)];
    float* incoming[kMaxChannels] {};
    for (int c = 0; c < numChannels; ++c) {
        auto& buf = scratch_[static_cast<std::size_t>(c)];
        for (int i = 0; i < n; ++i) buf[static_cast<std::size_t>(i)] = channels[c][start + i];
        incoming[c] = buf.data();
    }
    in.cascade.process(incoming, numChannels, 0, n);
    out.cascade.process(channels, numChannels, start, n);

    const int pos0 = fadePos_;
    for (int c = 0; c < numChannels; ++c) {
        float* y = channels[c] + start;
        const float* yNew = incoming[c];
        for (int i = 0; i < n; ++i) {
            const int pos = pos0 + i;
            if (pos >= fadeLen_) {
                y[i] = yNew[i];
            } else {
                const double a = static_cast<double>(pos + 1) / fadeLen_;
                y[i] = static_cast<float>((1.0 - a) * y[i] + a * yNew[i]);
            }
        }
    }
    fadePos_ = pos0 + n;
    if (fadePos_ >= fadeLen_) {
        fading_ = false;
        cur_ = 1 - cur_;
    }
}

void ToneStackProcessor::process(float* const* channels, int numChannels, int numSamples) {
    const int numCh = numChannels < kMaxChannels ? numChannels : kMaxChannels;
    int pos = 0;
    while (pos < numSamples) {
        const int phase = static_cast<int>(sampleIndex_ % kUpdateInterval);
        if (phase == 0) update();
        const int left = numSamples - pos, toBoundary = kUpdateInterval - phase;
        const int n = left < toBoundary ? left : toBoundary;
        processChunk(channels, numCh, pos, n);
        for (auto& s : smoothers_) s.advance(n);
        sampleIndex_ += static_cast<std::uint64_t>(n);
        pos += n;
    }
}

}  // namespace potlab::dsp
