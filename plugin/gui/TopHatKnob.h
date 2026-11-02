#pragma once

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

// Les Paul amber top-hat knob seen obliquely from above, in translucent plastic: a flared skirt with pale
// numerals 1-10 and long ticks, and a clear cup on it through whose walls a small round post shows. The
// numerals turn with the knob (`angle` is the pointer angle in radians, clockwise from 12 o'clock); a fixed
// index beyond the far side marks the value.
void paintTopHatKnob(juce::Graphics&, juce::Rectangle<float> box, float angle);

}  // namespace potlab::gui
