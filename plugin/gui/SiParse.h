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
    if (i == 0) return std::nan("");
    const double n = t.substring(0, i).getDoubleValue();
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
