#pragma once

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

// Les Paul gold top-hat knob seen obliquely from above: aged gold in three tiers (a flared skirt with the
// numerals 1-10 and ticks printed in dark ink, a cylindrical ring, and a small centre cap). The numerals turn
// with the knob (`angle` is the pointer angle in radians, clockwise from 12 o'clock); a fixed index beyond
// the far side marks the value.
void paintTopHatKnob(juce::Graphics&, juce::Rectangle<float> box, float angle);

}  // namespace potlab::gui
