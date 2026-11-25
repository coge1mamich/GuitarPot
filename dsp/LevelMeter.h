#pragma once

// VU-style level meter (0 VU = -18 dBFS): 300 ms one-pole RMS, peak with
// 1.5 s hold then 20 dB/s fall, latched clip. Standard library only.
// process() runs on the audio thread (no allocation, no locks); the getters may
// be called from any thread (relaxed atomics, updated once per process() call).

#include <algorithm>
#include <atomic>
#include <cmath>

#include "dsp/BiquadCascade.h"

namespace potlab::dsp {

constexpr float kVuReferenceDbfs = -18.0f;

class LevelMeter {
public:
    void prepare(double fs) {
        fs_ = (std::isfinite(fs) && fs > 0.0) ? fs : 48000.0;
        coef_ = std::exp(-1.0 / (0.3 * fs_));
        for (double& m : meanSquare_) m = 0.0;
        peakDb_ = kFloorDbfs;
        holdRemaining_ = 0.0;
        rmsDbfs_.store(kFloorDbfs, std::memory_order_relaxed);
        peakDbfsOut_.store(kFloorDbfs, std::memory_order_relaxed);
        clip_.store(false, std::memory_order_relaxed);
    }

    void process(const float* const* ch, int numCh, int n) {
        if (n <= 0 || numCh <= 0) return;
        const int nc = numCh < kMaxChannels ? numCh : kMaxChannels;
        float blockPeak = 0.0f;
        int peakIndex = 0;
        bool sawInf = false;
        for (int c = 0; c < nc; ++c) {
            double ms = meanSquare_[c];
            for (int i = 0; i < n; ++i) {
                const float x = ch[c][i];
                if (!std::isfinite(x)) {
                    if (std::isinf(x)) sawInf = true;
                    ms *= coef_;   // decay instead of freezing RMS on non-finite input
                    continue;
                }
                ms = coef_ * ms + (1.0 - coef_) * static_cast<double>(x) * x;
                if (std::abs(x) > blockPeak) {
                    blockPeak = std::abs(x);
                    peakIndex = i;
                }
            }
            meanSquare_[c] = ms;
        }

        // Peak: age the held value by n samples (hold, then linear fall in dB), then take the block peak.
        double fall = static_cast<double>(n);
        if (holdRemaining_ > 0.0) {
            const double held = std::min(holdRemaining_, fall);
            holdRemaining_ -= held;
            fall -= held;
        }
        peakDb_ = std::max(static_cast<double>(kFloorDbfs), peakDb_ - kFallDbPerSec * fall / fs_);
        if (blockPeak > 0.0f) {
            const double blockDb = std::max(static_cast<double>(kFloorDbfs), 20.0 * std::log10(static_cast<double>(blockPeak)));
            if (blockDb >= peakDb_) {
                peakDb_ = blockDb;
                holdRemaining_ = std::max(0.0, kHoldSeconds * fs_ - (n - 1 - peakIndex));  // hold counts from the peak sample
            }
        }

        double maxMs = 0.0;
        for (int c = 0; c < nc; ++c) maxMs = std::max(maxMs, meanSquare_[c]);
        const double rmsDb = maxMs > 0.0 ? std::max(static_cast<double>(kFloorDbfs), 10.0 * std::log10(maxMs))
                                         : static_cast<double>(kFloorDbfs);
        rmsDbfs_.store(static_cast<float>(rmsDb), std::memory_order_relaxed);
        peakDbfsOut_.store(static_cast<float>(peakDb_), std::memory_order_relaxed);
        if (blockPeak >= 1.0f || sawInf) clip_.store(true, std::memory_order_relaxed);
    }

    float getRmsDbfs() const { return rmsDbfs_.load(std::memory_order_relaxed); }
    float getPeakDbfs() const { return peakDbfsOut_.load(std::memory_order_relaxed); }
    bool getClip() const { return clip_.load(std::memory_order_relaxed); }
    void resetClip() { clip_.store(false, std::memory_order_relaxed); }

private:
    static constexpr float kFloorDbfs = -120.0f;
    static constexpr double kHoldSeconds = 1.5;
    static constexpr double kFallDbPerSec = 20.0;

    double fs_ = 48000.0, coef_ = 0.999930558;   // exp(-1 / (0.3 * 48000))
    double meanSquare_[kMaxChannels] = {};
    double peakDb_ = kFloorDbfs, holdRemaining_ = 0.0;
    std::atomic<float> rmsDbfs_ { kFloorDbfs }, peakDbfsOut_ { kFloorDbfs };
    std::atomic<bool> clip_ { false };
};

}  // namespace potlab::dsp
