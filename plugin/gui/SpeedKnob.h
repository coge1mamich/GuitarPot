#pragma once

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

// Les Paul "speed" knob seen obliquely from above: a black glossy bell, white numerals 1-10 on its
// slope and a smoked-amber top. The numerals turn with the knob (`angle` is the pointer angle in
// radians, clockwise from 12 o'clock); a fixed index beyond the far side marks the value.
void paintSpeedKnob(juce::Graphics&, juce::Rectangle<float> box, float angle);

}  // namespace potlab::gui
