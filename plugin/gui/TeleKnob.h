#pragma once

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

// Telecaster dome knob seen obliquely from above: a satin barrel knurled with pyramids, a polished
// mirror-chrome dome above it, and the 0-10 scale printed on the plate round it. The knurl and the dark
// triangle on the dome (which points at the value) turn with the knob (`angle` is the pointer angle in
// radians, clockwise from 12 o'clock).
void paintTeleKnob(juce::Graphics&, juce::Rectangle<float> box, float angle);

}  // namespace potlab::gui
