#include "circuit/Discretizer.h"

#include <cmath>
#include <cstddef>

#include "circuit/RootFinder.h"

namespace potlab::circuit {

namespace {

using cd = std::complex<double>;
constexpr double kPi = 3.14159265358979323846;
constexpr double kCancelTol = 1e-6;
constexpr double kMaxPoleRadius = 1.0 - 1e-9;
constexpr double kRealMatchOmega = 0.6 * kPi;   // second match point of real factors (rad/sample)
constexpr double kMatchedPairLimit = 0.45;   // pairs below 0.45 * fs (natural frequency) are matched
constexpr int kSlots = 8;
constexpr int kMaxFactors = kSlots * kMaxPolyDegree;

// Degree after dropping exactly-zero leading coefficients; -1 if identically zero.
int effectiveDegree(const Poly& p) {
    int deg = p.degree > kMaxPolyDegree ? kMaxPolyDegree : p.degree;
    while (deg >= 0 && p.c[static_cast<std::size_t>(deg)] == 0.0) --deg;
    return deg;
}

struct Factor {
    cd r;          // normalized analog root
    bool pole;
    bool used;     // cancelled or already packed
};

struct FactorList {
    std::array<Factor, kMaxFactors> f {};
    int n = 0;
};

using Coeffs3 = std::array<double, 3>;   // c0 + c1 z^-1 + c2 z^-2

struct Section {
    Coeffs3 b { 1.0, 0.0, 0.0 };
    Coeffs3 a { 1.0, 0.0, 0.0 };
};

// First-order factor (s - R) or 1 / (s - R), R real in rad/s. Coefficients are
// first order (index 2 stays 0). Pole: p = e^(R/fs), numerator b0 + b1 z^-1
// min-phase with |H| matched (DC-normalized) at DC and at w = 0.6 pi. Matching
// at Nyquist instead leaves up to -0.52 dB per low-corner factor at 10 kHz /
// 44.1 kHz, which does not cancel between virtual and recording roots and
// broke the +-0.5 dB target; 0.6 pi keeps the in-band error near 0.1 dB.
// Zero: the inverted pole design.
Section realFactor(double R, bool pole, double fs) {
    Section s;
    if (R == 0.0) {   // BLT: s -> k(1 - z^-1)
        if (pole) s.a = { 1.0, -1.0, 0.0 };
        else s.b = { 1.0, -1.0, 0.0 };
        return s;
    }
    const double x = R / fs;
    const double p = std::exp(x);
    const double oneMinusP = -std::expm1(x);
    const double B0 = oneMinusP * oneMinusP;
    // |b|^2 = B0 cos^2(w/2) + B1 sin^2(w/2), solved at w = kRealMatchOmega.
    const double om = kRealMatchOmega, Om = om * fs;
    const double target2 = R * R / (Om * Om + R * R);
    const double c2 = std::cos(om / 2.0) * std::cos(om / 2.0), s2 = 1.0 - c2;
    const double B1raw = (target2 * std::norm(1.0 - p * std::polar(1.0, -om)) - B0 * c2) / s2;
    const double B1 = B1raw > 0.0 ? B1raw : 0.0;
    const double b0 = (std::sqrt(B0) + std::sqrt(B1)) / 2.0;
    const double b1 = (std::sqrt(B0) - std::sqrt(B1)) / 2.0;
    if (pole) {
        s.b = { b0, b1, 0.0 };
        s.a = { 1.0, -p, 0.0 };
    } else {
        s.b = { 1.0, -p, 0.0 };
        s.a = { 1.0, b1 / b0, 0.0 };
    }
    return s;
}

// Complex pair factor (s - R)(s - conj R) or its inverse, R in rad/s.
Section pairFactor(cd R, bool pole, double fs) {
    Section s;
    const double w = std::abs(R);
    if (!(w < kMatchedPairLimit * 2.0 * kPi * fs)) {   // BLT with k = 2 fs
        const double k = 2.0 * fs;
        const cd zd = (k + R) / (k - R);
        const Coeffs3 roots { 1.0, -2.0 * zd.real(), std::norm(zd) };
        if (pole) {
            s.b = { 1.0, 2.0, 1.0 };
            s.a = roots;
        } else {
            // Inverting the pole design would put a double pole at z = -1; keep
            // denominator 1 instead (poles at z = 0).
            s.b = roots;
        }
        return s;
    }
    const double er = std::exp(R.real() / fs);
    const double a1 = -2.0 * er * std::cos(R.imag() / fs);
    const double a2 = er * er;

    // DC-normalized analog magnitude^2 of 1 / ((s - R)(s - conj R)) at Omega.
    const double w2 = w * w, re2 = R.real() * R.real();
    auto target2 = [&](double omega) {
        const double d = w2 - omega * omega;
        return (w2 * w2) / (d * d + 4.0 * re2 * omega * omega);
    };
    auto denom2 = [&](double om) {   // |1 + a1 e^-jw + a2 e^-2jw|^2
        const cd z1 = std::polar(1.0, -om);
        return std::norm(1.0 + a1 * z1 + a2 * z1 * z1);
    };

    const double sumA = 1.0 + a1 + a2, altA = 1.0 - a1 + a2;
    const double B0 = sumA * sumA;
    const double B1 = target2(kPi * fs) * altA * altA;
    const double om = w / fs;
    const double phi1 = std::sin(om / 2.0) * std::sin(om / 2.0);
    const double phi0 = 1.0 - phi1, phi2 = 4.0 * phi0 * phi1;
    const double Bm = target2(w) * denom2(om);
    const double B2 = (Bm - B0 * phi0 - B1 * phi1) / phi2;

    const double sq0 = std::sqrt(B0), sq1 = std::sqrt(B1);
    const double W = (sq0 + sq1) / 2.0;
    const double disc = W * W + B2;
    const double b0 = (W + std::sqrt(disc > 0.0 ? disc : 0.0)) / 2.0;
    const double b1 = (sq0 - sq1) / 2.0;
    const double b2 = -B2 / (4.0 * b0);
    if (pole) {
        s.b = { b0, b1, b2 };
        s.a = { 1.0, a1, a2 };
    } else {
        s.b = { 1.0, a1, a2 };
        s.a = { 1.0, b1 / b0, b2 / b0 };
    }
    return s;
}

Coeffs3 mulFirstOrder(const Coeffs3& x, const Coeffs3& y) {
    return { x[0] * y[0], x[0] * y[1] + x[1] * y[0], x[1] * y[1] };
}

// Largest root magnitude of z^2 + a1 z + a2.
double poleRadius(const Coeffs3& a) {
    const cd disc = std::sqrt(cd(a[1] * a[1] - 4.0 * a[2], 0.0));
    const double r1 = std::abs((-a[1] + disc) / 2.0), r2 = std::abs((-a[1] - disc) / 2.0);
    return r1 > r2 ? r1 : r2;
}

bool finite(const Biquad& b) {
    return std::isfinite(b.b0) && std::isfinite(b.b1) && std::isfinite(b.b2) && std::isfinite(b.a1) &&
           std::isfinite(b.a2);
}

bool emit(CascadeCoeffs& c, const Section& s, SectionKind kind) {
    if (c.numSections >= kMaxSections) return false;
    const auto i = static_cast<std::size_t>(c.numSections++);
    c.s[i] = { s.b[0], s.b[1], s.b[2], s.a[1], s.a[2] };
    c.kind[i] = kind;
    return finite(c.s[i]) && poleRadius(s.a) < kMaxPoleRadius;
}

// Packs factors in slot order: each complex pair (Im > 0 with its nearest
// conjugate of the same kind) into its own biquad, real factors two per biquad.
bool pack(FactorList& list, double fs, CascadeCoeffs& out) {
    int pendingReal = -1;
    for (int i = 0; i < list.n; ++i) {
        Factor& f = list.f[static_cast<std::size_t>(i)];
        if (f.used) continue;
        if (f.r.imag() == 0.0) {
            f.used = true;
            if (pendingReal < 0) {
                pendingReal = i;
                continue;
            }
            const Factor& g = list.f[static_cast<std::size_t>(pendingReal)];
            const Section x = realFactor(g.r.real() * kOmega0, g.pole, fs);
            const Section y = realFactor(f.r.real() * kOmega0, f.pole, fs);
            Section s;
            s.b = mulFirstOrder(x.b, y.b);
            s.a = mulFirstOrder(x.a, y.a);
            if (!emit(out, s, SectionKind::TwoReal)) return false;
            pendingReal = -1;
        } else if (f.r.imag() > 0.0) {
            int best = -1;
            double bestDist = 0.0;
            for (int j = 0; j < list.n; ++j) {
                const Factor& g = list.f[static_cast<std::size_t>(j)];
                if (g.used || g.pole != f.pole || !(g.r.imag() < 0.0)) continue;
                const double d = std::abs(g.r - std::conj(f.r));
                if (best < 0 || d < bestDist) {
                    best = j;
                    bestDist = d;
                }
            }
            if (best < 0) return false;
            f.used = true;
            list.f[static_cast<std::size_t>(best)].used = true;
            if (!emit(out, pairFactor(f.r * kOmega0, f.pole, fs), SectionKind::Pair)) return false;
        }
        // Im < 0: consumed by its Im > 0 partner (possibly later in the list).
    }
    for (int i = 0; i < list.n; ++i)
        if (!list.f[static_cast<std::size_t>(i)].used) return false;   // unpaired Im < 0 (or NaN)
    if (pendingReal >= 0) {
        const Factor& g = list.f[static_cast<std::size_t>(pendingReal)];
        if (!emit(out, realFactor(g.r.real() * kOmega0, g.pole, fs), SectionKind::OneReal)) return false;
    }
    return true;
}

}  // namespace

bool CascadeCoeffs::sameStructure(const CascadeCoeffs& o) const {
    if (numSections != o.numSections) return false;
    for (int i = 0; i < numSections; ++i)
        if (kind[static_cast<std::size_t>(i)] != o.kind[static_cast<std::size_t>(i)]) return false;
    return true;
}

bool discretize(const AnalogRatio& ratio, double sampleRate, RootCache& cache, CascadeCoeffs& out) {
    // 1. Roots of every polynomial, warm-started from the cache where the count is unchanged.
    std::array<std::array<cd, kMaxPolyDegree>, kSlots> roots {};
    std::array<int, kSlots> counts {};
    bool cold = false;
    for (int slot = 0; slot < kSlots; ++slot) {
        const auto us = static_cast<std::size_t>(slot);
        const Rational& piece = ratio.pieces[us / 2];
        const Poly& p = (slot % 2 == 0) ? piece.num : piece.den;
        const int deg = effectiveDegree(p);
        int found = -1;
        if (cache.valid && cache.count[us] == deg) {
            roots[us] = cache.roots[us];
            found = findRoots(p, roots[us].data(), true, kWarmIterations);
        }
        if (found < 0) {
            cold = true;
            found = findRoots(p, roots[us].data(), false, kColdIterations);
        }
        if (found < 0) return false;
        counts[us] = found;
    }

    // 2. All roots as factors in slot order: den roots of +1 pieces and num roots
    //    of -1 pieces are poles, the rest zeros.
    FactorList list;
    for (int slot = 0; slot < kSlots; ++slot) {
        const auto us = static_cast<std::size_t>(slot);
        const bool forward = ratio.sign[us / 2] > 0;
        const bool pole = (slot % 2 == 1) == forward;
        for (int i = 0; i < counts[us]; ++i)
            list.f[static_cast<std::size_t>(list.n++)] = { roots[us][static_cast<std::size_t>(i)], pole, false };
    }

    // 3. Cancel matching pole/zero pairs: each pole takes the first matching zero.
    for (int i = 0; i < list.n; ++i) {
        Factor& p = list.f[static_cast<std::size_t>(i)];
        if (!p.pole) continue;
        const double tol = kCancelTol * std::fmax(1.0, std::abs(p.r));
        for (int j = 0; j < list.n; ++j) {
            Factor& z = list.f[static_cast<std::size_t>(j)];
            if (z.pole || z.used || !(std::abs(p.r - z.r) <= tol)) continue;
            z.used = true;
            p.used = true;
            break;
        }
    }

    // 4. Discretize and pack every remaining factor.
    CascadeCoeffs result;
    if (!pack(list, sampleRate, result)) return false;

    // 5. Match the analog gain at 1 kHz.
    const cd ha = evalRatio(ratio, 1000.0);
    const cd hd = evalCascade(result, 1000.0, sampleRate);
    if (std::abs(hd) == 0.0) return false;
    const double g = std::abs(ha) / std::abs(hd);
    result.gain = (ha / hd).real() < 0.0 ? -g : g;
    if (!std::isfinite(result.gain)) return false;
    result.coldRestart = cold;

    out = result;
    cache.roots = roots;
    cache.count = counts;
    cache.valid = true;
    return true;
}

std::complex<double> evalCascade(const CascadeCoeffs& c, double hz, double sampleRate) {
    const cd z1 = std::polar(1.0, -2.0 * kPi * hz / sampleRate);   // z^-1
    const cd z2 = z1 * z1;
    cd h = c.gain;
    for (int i = 0; i < c.numSections; ++i) {
        const Biquad& b = c.s[static_cast<std::size_t>(i)];
        h *= (b.b0 + b.b1 * z1 + b.b2 * z2) / (1.0 + b.a1 * z1 + b.a2 * z2);
    }
    return h;
}

}  // namespace potlab::circuit
