#pragma once

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

// Les Paul bell knob seen obliquely from above: glossy black, a flared skirt with a thin brim and a short
// cylindrical cap on it. White numerals 0-10 and ticks are printed on the skirt and turn with the knob
// (`angle` is the pointer angle in radians, clockwise from 12 o'clock); a fixed index beyond the far
// side marks the value. It seats itself in a nickel washer.
void paintSpeedKnob(juce::Graphics&, juce::Rectangle<float> box, float angle);

}  // namespace potlab::gui
