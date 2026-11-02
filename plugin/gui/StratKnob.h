#pragma once

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

// Stratocaster "hat" knob seen obliquely from above: a flange with gold serif numerals 1-10, a fluted
// slope and a flat top with the control name embossed. Numerals and top text turn with the knob (`angle` is
// the pointer angle in radians, clockwise from 12 o'clock); a fixed index marks 12 o'clock beyond the far side, so the
// numeral under it is the current value.
void paintStratKnob(juce::Graphics&, juce::Rectangle<float> box, float angle, const juce::String& topText);

}  // namespace potlab::gui
