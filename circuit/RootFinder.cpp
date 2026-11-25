#include "circuit/RootFinder.h"

#include <array>
#include <cmath>
#include <cstddef>

namespace potlab::circuit {

namespace {

using cd = std::complex<double>;
constexpr double kTol = 1e-12;
constexpr double kSnapTol = 1e-6;
constexpr double kResidualFactor = 16.0 * 2.220446049250313e-16;   // 16 * eps
constexpr double kPi = 3.14159265358979323846;

// Returns p'(z)/p(z) for the polynomial a[0..m]. For |z| > 1 the reversed
// polynomial is evaluated (p(z) = z^m q(1/z)) to avoid overflow when roots are
// widely spread. Sets exact = true when p(z) == 0 (z is an exact root).
cd logDerivative(const double* a, int m, cd z, bool& exact) {
    exact = false;
    if (std::abs(z) <= 1.0) {
        cd p = a[m], dp = 0.0;
        for (int i = m - 1; i >= 0; --i) {
            dp = dp * z + p;
            p = p * z + a[i];
        }
        if (p == cd(0.0)) {
            exact = true;
            return 0.0;
        }
        return dp / p;
    }
    // q(w) = sum a[m-k] w^k, w = 1/z;  p'/p = w * (m - w q'/q)
    const cd w = 1.0 / z;
    cd q = a[0], dq = 0.0;
    for (int i = 1; i <= m; ++i) {
        dq = dq * w + q;
        q = q * w + a[i];
    }
    if (q == cd(0.0)) {
        exact = true;
        return 0.0;
    }
    return w * (static_cast<double>(m) - w * dq / q);
}

// True when |p(z)| <= 16 eps sum |a_k| |z|^k, i.e. z is a root to working
// precision (reached by multiple roots even though the Newton corrections
// never drop below kTol). For |z| > 1 the reversed polynomial is used, which
// gives the same ratio without overflow.
bool residualSmall(const double* a, int m, cd z) {
    cd p = 0.0;
    double bound = 0.0;
    if (std::abs(z) <= 1.0) {
        const double az = std::abs(z);
        for (int i = m; i >= 0; --i) {
            p = p * z + a[i];
            bound = bound * az + std::fabs(a[i]);
        }
    } else {
        const cd w = 1.0 / z;
        const double aw = std::abs(w);
        for (int i = 0; i <= m; ++i) {
            p = p * w + a[i];
            bound = bound * aw + std::fabs(a[i]);
        }
    }
    return std::abs(p) <= kResidualFactor * bound;
}

// Vieta consistency check: rejects false convergence where two guesses collapse
// onto the same simple root while dropping another root, while still accepting
// true multiple roots.
bool vietaConsistent(const double* a, int m, const cd* z) {
    if (m <= 1) return true;
    cd sum = 0.0;
    double sumAbs = 0.0;
    double logProd = 0.0;
    for (int i = 0; i < m; ++i) {
        const double az = std::abs(z[i]);
        if (!std::isfinite(az) || az == 0.0) return false;
        sum += z[i];
        sumAbs += az;
        logProd += std::log(az);
    }
    const double targetSum = -a[m - 1] / a[m];
    if (std::abs(sum - targetSum) > 1e-5 * std::fmax(1.0, sumAbs + std::fabs(targetSum))) return false;
    const double targetLogProd = std::log(std::fabs(a[0] / a[m]));
    if (!std::isfinite(targetLogProd)) return false;
    return std::fabs(logProd - targetLogProd) <= 1e-4 * std::fmax(1.0, static_cast<double>(m));
}

bool allResidualsSmall(const double* a, int m, const cd* z) {
    for (int i = 0; i < m; ++i)
        if (!residualSmall(a, m, z[i])) return false;
    return vietaConsistent(a, m, z);
}

}  // namespace

int findRoots(const Poly& p, cd* roots, bool warmStart, int maxIter) {
    int deg = p.degree;
    if (deg > kMaxPolyDegree) deg = kMaxPolyDegree;
    while (deg >= 0 && p.c[static_cast<std::size_t>(deg)] == 0.0) --deg;
    if (deg < 0) return -1;
    if (deg == 0) return 0;

    int nz = 0;
    while (p.c[static_cast<std::size_t>(nz)] == 0.0) ++nz;

    const int m = deg - nz;
    for (int i = 0; i < nz; ++i) roots[i] = 0.0;
    if (m == 0) return deg;

    std::array<double, kMaxPolyDegree + 1> a {};
    for (int i = 0; i <= m; ++i) a[static_cast<std::size_t>(i)] = p.c[static_cast<std::size_t>(i + nz)];

    cd* z = roots + nz;
    double radius = std::pow(std::abs(a[0] / a[static_cast<std::size_t>(m)]), 1.0 / m);
    if (!std::isfinite(radius) || radius == 0.0) radius = 1.0;
    for (int k = 0; k < m; ++k) {
        const bool usable = warmStart && std::isfinite(z[k].real()) && std::isfinite(z[k].imag());
        if (!usable) z[k] = std::polar(radius, 2.0 * kPi * k / m + 0.4);
    }

    bool converged = false;
    for (int it = 0; it < maxIter && !converged; ++it) {
        converged = true;
        for (int i = 0; i < m; ++i) {
            bool exact = false;
            const cd pr = logDerivative(a.data(), m, z[i], exact);
            if (exact) {
                // An exact hit is final only if no other guess shares it;
                // otherwise nudge so the duplicates can separate.
                bool shared = false;
                for (int j = 0; j < m && !shared; ++j) shared = (j != i && z[j] == z[i]);
                if (shared) {
                    z[i] += cd(1e-3, 1e-3) * (1.0 + std::abs(z[i]));
                    converged = false;
                }
                continue;
            }
            cd sum = 0.0;
            for (int j = 0; j < m; ++j) {
                if (j == i) continue;
                const cd d = z[i] - z[j];
                if (d == cd(0.0)) continue;
                sum += 1.0 / d;
            }
            const cd denom = pr - sum;
            cd corr = (denom == cd(0.0)) ? cd(1e-3, 1e-3) * (1.0 + std::abs(z[i])) : 1.0 / denom;
            z[i] -= corr;
            if (!(std::abs(corr) < kTol * std::fmax(1.0, std::abs(z[i])))) converged = false;
        }
        if (converged && !vietaConsistent(a.data(), m, z)) {
            converged = false;
            for (int i = 0; i < m; ++i) {
                for (int j = 0; j < i; ++j) {
                    if (std::abs(z[i] - z[j]) <= 1e-10 * std::fmax(1.0, std::abs(z[i]))) {
                        z[i] += cd(1e-3, 1e-3) * (1.0 + std::abs(z[i]));
                        break;
                    }
                }
            }
        }
        if (!converged) converged = allResidualsSmall(a.data(), m, z);
    }
    if (!converged) return -1;

    for (int i = 0; i < m; ++i)
        if (std::abs(z[i].imag()) <= kSnapTol * std::fmax(1.0, std::abs(z[i])))
            z[i] = cd(z[i].real(), 0.0);
    return deg;
}

}  // namespace potlab::circuit
