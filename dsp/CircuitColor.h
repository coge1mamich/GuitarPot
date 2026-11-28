#pragma once

// Lightweight 1x ADAA1 circuit nonlinearity (subtle capacitor dielectric + pickup magnetic color).
// Splits f(x) = x + g(x) and applies 1st-order antiderivative antialiasing ONLY to the nonlinear
// residual g(x), so the linear path stays bit-accurate with 0 dB high-frequency roll-off and zero latency.
// Allocation-free, exception-free (audio-thread safe). Standard library only.

#include <algorithm>
#include <array>
#include <cmath>

#include "circuit/Parts.h"
#include "circuit/Settings.h"
#include "dsp/BiquadCascade.h"
#include "dsp/Smoother.h"

namespace potlab::dsp {

enum class ColorMode : int { Off = 0, Subtle = 1, Vintage = 2 };

class CircuitColor {
public:
    void prepare(double fs) {
        const double safeFs = (std::isfinite(fs) && fs > 0.0) ? fs : 48000.0;
        // 5 Hz 1-pole DC blocker applied only to the nonlinear residual (keeps linear phase untouched).
        dcCoef_ = std::exp(-2.0 * 3.14159265358979323846 * 5.0 / safeFs);
        kSmoother_.prepare(safeFs, 0.020);
        aSmoother_.prepare(safeFs, 0.020);
        reset();
    }

    void reset() {
        prevX_ = {};
        dcState_ = {};
        kSmoother_.snap(0.0f);
        aSmoother_.snap(0.0f);
        first_ = true;
    }

    // Computes symmetric (3rd-harmonic) drive `k` and subtle asymmetric (2nd-harmonic) coefficient `a`
    // from the active mode, capacitor type, pickup inductance and bypass states.
    void setFromCircuit(int modeIndex, const circuit::UserParams& u, const circuit::SourceParams& r) {
        const auto mode = modeIndex <= 0 ? ColorMode::Off : (modeIndex == 1 ? ColorMode::Subtle : ColorMode::Vintage);
        if (mode == ColorMode::Off) {
            setCoeffs(0.0f, 0.0f);
            return;
        }

        const float modeScale = (mode == ColorMode::Subtle) ? 0.45f : 1.0f;

        // Capacitor dielectric nonlinearity by type: Ceramic > Paper in Oil > Polyester > Polypropylene.
        float baseCapSym = 0.0f;
        float baseCapAsym = 0.0f;
        switch (u.cap1Type) {
            case 0: baseCapSym = 0.25f; baseCapAsym = 0.0018f; break;   // Ceramic (Class 2 dielectric)
            case 3: baseCapSym = 0.21f; baseCapAsym = 0.0032f; break;   // Paper in Oil
            case 1: baseCapSym = 0.11f; baseCapAsym = 0.0005f; break;   // Polyester
            default: baseCapSym = 0.05f; baseCapAsym = 0.0f; break;     // Polypropylene (cleanest)
        }

        // Physical taper engagement: at Tone=10 the pot resistance isolates the cap; rolling Tone toward 0
        // drops the series resistance so more signal (and LC resonance current near 0..2) drives the cap.
        const auto potIdx = static_cast<std::size_t>(std::clamp(u.tonePot, 0, static_cast<int>(circuit::kPotValues.size()) - 1));
        const double tonePotOhms = circuit::kPotValues[potIdx];
        const bool toneAudioTaper = (u.toneTaper == 0);
        constexpr double kToneRefOhms = 25000.0;
        auto branchDrive = [&](double knob) {
            const double rSeries = tonePotOhms * circuit::taper(knob, toneAudioTaper);
            return static_cast<float>(1.0 / (1.0 + rSeries / kToneRefOhms));
        };

        float toneEngage = 0.0f;
        if (!u.toneBypass) toneEngage += 0.25f + 1.15f * branchDrive(u.tone1);
        // Gretsch preset tone switch adds a parallel fixed tone branch (0 = Slight/9, 1 = Off, 2 = Medium/6).
        const int sw = std::clamp(u.toneSwitch, 0, 2);
        const double presetKnob = circuit::kPresetToneKnob[sw];
        if (presetKnob >= 0.0) toneEngage += 0.20f + 0.90f * branchDrive(presetKnob);
        toneEngage = std::min(toneEngage, 1.6f);

        float capSym = baseCapSym * toneEngage;
        float capAsym = baseCapAsym * toneEngage;

        // Treble-bleed capacitor engages only when Volume is rolled back (shorted out at 10, zero signal at 0).
        if (u.tbType != 0 && !u.volBypass) {
            const float vFrac = static_cast<float>(circuit::taper(u.volume, u.volTaper == 0));
            const float midBell = 4.0f * vFrac * (1.0f - vFrac);   // peaks at mid electrical resistance
            const float tbKindScale = (u.tbType == 1) ? 1.0f : 0.7f;
            const float tbSym = 0.14f * tbKindScale * midBell;
            capSym = std::sqrt(capSym * capSym + tbSym * tbSym);
        }

        // Pickup magnetic core saturation / asymmetry (off in Pot-only mode).
        float puSym = 0.0f;
        float puAsym = 0.0f;
        if (!u.potOnly) {
            const double lAvg = activeInductance(u, r);
            // Map typical pickup L (1.4 H Filter'Tron .. 7.0 H P-90) onto ~0.6 .. 1.35.
            const float lFactor = static_cast<float>(std::clamp(0.45 + 0.13 * lAvg, 0.5, 1.4));
            puSym = 0.22f * lFactor;
            puAsym = 0.0055f * lFactor;
        }

        // Combine in quadrature for symmetric drive so THD stays naturally in ~0.1-0.6% @ -6 dBFS (Vintage).
        const float k = modeScale * std::sqrt(capSym * capSym + puSym * puSym);
        const float a = modeScale * (capAsym + puAsym);
        setCoeffs(k, a);
    }

    void process(float* const* ch, int numCh, int n) {
        if (n <= 0 || numCh <= 0) return;
        const int channels = numCh < kMaxChannels ? numCh : kMaxChannels;
        if (kSmoother_.current() == 0.0f && aSmoother_.current() == 0.0f &&
            kSmoother_.target() == 0.0f && aSmoother_.target() == 0.0f) {
            // Completely bypassed: track prevX_ cleanly so enabling later has no step.
            for (int c = 0; c < channels; ++c) {
                const float last = ch[c][n - 1];
                prevX_[static_cast<std::size_t>(c)] = std::isfinite(last) ? static_cast<double>(last) : 0.0;
                dcState_[static_cast<std::size_t>(c)] = 0.0;
            }
            return;
        }

        const double kStart = kSmoother_.current();
        const double aStart = aSmoother_.current();
        const double kEnd = kSmoother_.advance(n);
        const double aEnd = aSmoother_.advance(n);
        const double invN = 1.0 / static_cast<double>(n);

        for (int c = 0; c < channels; ++c) {
            auto idx = static_cast<std::size_t>(c);
            double prev = prevX_[idx];
            double dc = dcState_[idx];
            float* buf = ch[c];
            for (int i = 0; i < n; ++i) {
                const double t = static_cast<double>(i + 1) * invN;
                const double k = kStart + (kEnd - kStart) * t;
                const double a = aStart + (aEnd - aStart) * t;
                const double x = static_cast<double>(buf[i]);
                if (!std::isfinite(x)) {
                    prev = 0.0;
                    dc = 0.0;
                    buf[i] = 0.0f;
                    continue;
                }
                const double delta = evalResidualAdaa1(x, prev, k, a);
                prev = x;
                dc = dcCoef_ * dc + (1.0 - dcCoef_) * delta;
                const double y = x + (delta - dc);
                buf[i] = std::isfinite(y) ? static_cast<float>(y) : 0.0f;
            }
            prevX_[idx] = prev;
            dcState_[idx] = dc;
        }
    }

private:
    static constexpr double kEps = 1.0e-5;
    static constexpr double kAsymClamp = 1.5;

    void setCoeffs(float k, float a) {
        if (first_) {
            kSmoother_.snap(k);
            aSmoother_.snap(a);
            first_ = false;
        } else {
            kSmoother_.setTarget(k);
            aSmoother_.setTarget(a);
        }
    }

    static double activeInductance(const circuit::UserParams& u, const circuit::SourceParams& r) {
        // Position: 5 = front, 4 = front+mid, 3 = mid (or both on 3-way), 2 = mid+rear (or both), 1 = rear.
        const double lF = r.pickups[0].L;
        const double lM = r.pickups[1].L;
        const double lR = r.pickups[2].L;
        if (u.layout != 0) {   // 3-way: 5 front, 2/3/4 both, 1 rear
            if (u.position >= 5) return lF;
            if (u.position <= 1) return lR;
            return 0.5 * (lF + lR);
        }
        switch (u.position) {
            case 5: return lF;
            case 4: return 0.5 * (lF + lM);
            case 3: return lM;
            case 2: return 0.5 * (lM + lR);
            default: return lR;
        }
    }

    // Cancellation-free symmetric residual g_sym(x) = x / sqrt(1 + (kx)^2) - x = -(k^2 x^3) / (s (s + 1))
    // and its exact antiderivative G_sym(x) = -(k^2 x^4) / (2 (s + 1)^2), where s = sqrt(1 + (kx)^2).
    static double gSym(double x, double k2) {
        const double x2 = x * x;
        const double s = std::sqrt(1.0 + k2 * x2);
        return -(k2 * x2 * x) / (s * (s + 1.0));
    }

    static double GSym(double x, double k2) {
        const double x2 = x * x;
        const double s = std::sqrt(1.0 + k2 * x2);
        const double sp1 = s + 1.0;
        return -(k2 * x2 * x2) / (2.0 * sp1 * sp1);
    }

    // Bounded 2nd-order asymmetric residual: g_asym(x) = a * x^2 for |x| <= L, constant a*L^2 beyond.
    static double gAsym(double x, double a) {
        const double xc = std::clamp(x, -kAsymClamp, kAsymClamp);
        return a * xc * xc;
    }

    static double GAsym(double x, double a) {
        if (x > kAsymClamp)
            return a * (kAsymClamp * kAsymClamp * kAsymClamp / 3.0 + kAsymClamp * kAsymClamp * (x - kAsymClamp));
        if (x < -kAsymClamp)
            return a * (-kAsymClamp * kAsymClamp * kAsymClamp / 3.0 + kAsymClamp * kAsymClamp * (x + kAsymClamp));
        return a * (x * x * x / 3.0);
    }

    static double evalResidualAdaa1(double x, double prev, double k, double a) {
        if (k == 0.0 && a == 0.0) return 0.0;
        const double k2 = k * k;
        const double dx = x - prev;
        double dSym = 0.0;
        double dAsym = 0.0;
        if (std::fabs(dx) > kEps) {
            if (k2 > 0.0) dSym = (GSym(x, k2) - GSym(prev, k2)) / dx;
            if (a != 0.0) dAsym = (GAsym(x, a) - GAsym(prev, a)) / dx;
        } else {
            const double mid = 0.5 * (x + prev);
            if (k2 > 0.0) dSym = gSym(mid, k2);
            if (a != 0.0) dAsym = gAsym(mid, a);
        }
        return dSym + dAsym;
    }

    double dcCoef_ = 0.9993455;   // exp(-2*pi*5 / 48000)
    std::array<double, kMaxChannels> prevX_ {};
    std::array<double, kMaxChannels> dcState_ {};
    Smoother kSmoother_, aSmoother_;
    bool first_ = true;
};

}  // namespace potlab::dsp
