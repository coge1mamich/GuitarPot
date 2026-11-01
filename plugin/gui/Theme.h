#pragma once

// Pot Lab colours: the "TV yellow" finish of docs/mockups/gui-c-junior.html (J1).

#include <cstdint>

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

namespace theme {
inline const juce::Colour bodyTop { 0xffe9cf7c }, bodyMid { 0xffd9b85d }, bodyBottom { 0xffc9a34b };
inline const juce::Colour guardTop { 0xff1d1b1a }, guardBottom { 0xff0b0a0a }, guardEdge { 0xff3a3633 };
inline const juce::Colour ink { 0xffc9b994 };           // pickguard captions
inline const juce::Colour knobNumbers { 0xffefe2c0 };   // cream
inline const juce::Colour brand { 0xffe9d9b0 };
inline const juce::Colour accent { 0xfff0c35a };
inline const juce::Colour panel = juce::Colour::fromFloatRGBA(12 / 255.0f, 7 / 255.0f, 3 / 255.0f, 0.88f);
inline const juce::Colour panelLine { 0xff3c2a1a };
inline const juce::Colour dim { 0xffa8916c };
inline const juce::Colour text { 0xffe8dcc4 };
inline const juce::Colour ioStrip = juce::Colour::fromFloatRGBA(15 / 255.0f, 8 / 255.0f, 3 / 255.0f, 0.72f);
inline const juce::Colour ioText { 0xffd9c7a4 };
inline const juce::Colour selectorTipTop { 0xfff3e8cc }, selectorTipBottom { 0xffcdb98a };
}  // namespace theme

constexpr int kBaseWidth = 900, kBaseHeight = 440;   // resize 75-200 %, fixed aspect

// Procedural, deterministic wood grain over `area` (same seed -> same pixels).
void paintWoodGrain(juce::Graphics&, juce::Rectangle<float> area, uint32_t seed);

}  // namespace potlab::gui
