#pragma once

#include <cstdint>

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

// Procedural, deterministic red tortoiseshell over `shape` (same seed -> same pixels): a red-brown base, dark brown
// blotches, translucent orange flecks. The rim is the caller's (the pickguard's edge ring).
void paintTortoiseshell(juce::Graphics&, const juce::Path& shape, juce::Rectangle<float> area, uint32_t seed);

}  // namespace potlab::gui
