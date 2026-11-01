#pragma once

// Rational-function (impedance) algebra in the normalized Laplace variable
// s = s_actual / kOmega0. Header-only, standard library only.

#include <array>
#include <cassert>
#include <cstddef>
#include <complex>

namespace potlab::circuit {

constexpr int kMaxPolyDegree = 24;
constexpr double kOmega0 = 2.0 * 3.14159265358979323846 * 1000.0;

struct Poly {
    std::array<double, kMaxPolyDegree + 1> c {};  // c[i] is the coefficient of s^i
    int degree = 0;                               // index of the highest coefficient written

    static Poly constant(double v) {
        Poly p;
        p.c[0] = v;
        return p;
    }

    static Poly monomial(double coeff, int power) {
        assert(power >= 0 && power <= kMaxPolyDegree);
        Poly p;
        p.c[static_cast<std::size_t>(power)] = coeff;
        p.degree = power;
        return p;
    }

    std::complex<double> eval(std::complex<double> s) const {
        std::complex<double> acc = 0.0;
        for (int i = degree; i >= 0; --i)
            acc = acc * s + c[static_cast<std::size_t>(i)];
        return acc;
    }
};

inline Poly operator+(const Poly& a, const Poly& b) {
    Poly r;
    r.degree = a.degree > b.degree ? a.degree : b.degree;
    for (int i = 0; i <= r.degree; ++i) {
        const auto k = static_cast<std::size_t>(i);
        r.c[k] = a.c[k] + b.c[k];
    }
    return r;
}

inline Poly operator*(const Poly& a, const Poly& b) {
    assert(a.degree + b.degree <= kMaxPolyDegree);
    Poly r;
    r.degree = a.degree + b.degree;
    for (int i = 0; i <= a.degree; ++i)
        for (int j = 0; j <= b.degree; ++j)
            r.c[static_cast<std::size_t>(i + j)] +=
                a.c[static_cast<std::size_t>(i)] * b.c[static_cast<std::size_t>(j)];
    return r;
}

inline Poly operator*(double k, const Poly& p) {
    Poly r = p;
    for (int i = 0; i <= r.degree; ++i)
        r.c[static_cast<std::size_t>(i)] *= k;
    return r;
}

struct Rational {
    Poly num, den;

    std::complex<double> eval(std::complex<double> s) const { return num.eval(s) / den.eval(s); }
};

// Coefficient-equal polynomials (same degree, same coefficients up to it).
inline bool identical(const Poly& a, const Poly& b) {
    if (a.degree != b.degree) return false;
    for (int i = 0; i <= a.degree; ++i)
        if (a.c[static_cast<std::size_t>(i)] != b.c[static_cast<std::size_t>(i)]) return false;
    return true;
}

inline bool identical(const Rational& a, const Rational& b) {
    return identical(a.num, b.num) && identical(a.den, b.den);
}

// Impedances in series: (Na*Db + Nb*Da) / (Da*Db); identical impedances give 2Z
// without squaring the denominator.
inline Rational series(const Rational& a, const Rational& b) {
    if (identical(a, b)) return { 2.0 * a.num, a.den };
    return { a.num * b.den + b.num * a.den, a.den * b.den };
}

// Impedances in parallel: (Na*Nb) / (Na*Db + Nb*Da); identical impedances give
// Z/2 without squaring the numerator.
inline Rational parallel(const Rational& a, const Rational& b) {
    if (identical(a, b)) return { 0.5 * a.num, a.den };
    return { a.num * b.num, a.num * b.den + b.num * a.den };
}

inline Rational resistor(double ohms) { return { Poly::constant(ohms), Poly::constant(1.0) }; }

// 1 / (s * kOmega0 * C)
inline Rational capacitor(double farads) {
    return { Poly::constant(1.0), Poly::monomial(kOmega0 * farads, 1) };
}

// s * kOmega0 * L
inline Rational inductor(double henries) {
    return { Poly::monomial(kOmega0 * henries, 1), Poly::constant(1.0) };
}

// Normalized s at a frequency in Hz: j * hz / 1000
inline std::complex<double> sAt(double hz) { return { 0.0, hz / 1000.0 }; }

}  // namespace potlab::circuit
