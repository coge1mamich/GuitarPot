#pragma once

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

// Gretsch knob seen obliquely from above: a short nickel cylinder, knurled round its side, with a flat
// mirror-polished top engraved with the "G-arrow" logo and lightly scratched. The arrow points where the
// knob points (`angle` is the pointer angle in radians, clockwise from 12 o'clock); a 0-10 scale is
// printed on the body round it, in cream, so the value can be read.
void paintGretschKnob(juce::Graphics&, juce::Rectangle<float> box, float angle);

}  // namespace potlab::gui
