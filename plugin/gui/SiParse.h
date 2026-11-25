#pragma once

#include <cmath>

#include <juce_core/juce_core.h>

namespace potlab::gui {

// A typed value: a number with an optional SI prefix (p n u/µ k M) and unit; with no prefix the number is in
// `defaultScale` (the unit the row displays). NaN when there is no number.
inline double parseSi(const juce::String& text, double defaultScale) {
    const auto t = text.trim();
    int i = 0;
    while (i < t.length() && juce::String("+-0123456789.").containsChar(t[i])) ++i;
    // Allow scientific notation exponent (e.g. "1e-9") when followed by at least one digit.
    if (i > 0 && i < t.length() && (t[i] == 'e' || t[i] == 'E')) {
        int j = i + 1;
        if (j < t.length() && (t[j] == '+' || t[j] == '-')) ++j;
        const int digStart = j;
        while (j < t.length() && juce::CharacterFunctions::isDigit(t[j])) ++j;
        if (j > digStart) i = j;
    }
    const auto num = t.substring(0, i);
    if (num.isEmpty() || !num.containsAnyOf("0123456789")) return std::nan("");
    const double n = num.getDoubleValue();
    if (!std::isfinite(n)) return std::nan("");
    const auto rest = t.substring(i).trim();
    double scale = defaultScale;
    if (rest.isNotEmpty()) {
        const auto c = rest[0];
        if (c == 'p') scale = 1e-12;
        else if (c == 'n') scale = 1e-9;
        else if (c == 'u' || c == 0xB5) scale = 1e-6;
        else if (c == 'k' || c == 'K') scale = 1e3;
        else if (c == 'M') scale = 1e6;
    }
    return n * scale;
}

}  // namespace potlab::gui
