#pragma once

// A knob standing on the guard, seen obliquely from above. Plane coordinates are on the guard with
// the origin at the knob's axis: x to the right, y towards the viewer; angles clockwise from 12 o'clock
// (the far side). Depths shrink by sin(elevation) and heights lift by cos(elevation) on screen.

#include <cmath>

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

struct Oblique {
    float sinE, cosE;
    juce::Point<float> o;   // the axis where it meets the guard, on screen

    Oblique(float elevationDegrees, juce::Point<float> footprintCentre)
        : sinE(std::sin(juce::degreesToRadians(elevationDegrees))),
          cosE(std::cos(juce::degreesToRadians(elevationDegrees))),
          o(footprintCentre) {}

    static juce::Point<float> polar(float radius, float angle) {
        return { radius * std::sin(angle), -radius * std::cos(angle) };
    }

    juce::Point<float> project(juce::Point<float> p, float z) const {
        return { o.x + p.x, o.y + p.y * sinE - z * cosE };
    }

    // Maps plane coordinates at height z to the screen: draw flat artwork (text, a pointer) with it.
    juce::AffineTransform planeAt(float z) const {
        return juce::AffineTransform::scale(1.0f, sinE).translated(o.x, o.y - z * cosE);
    }

    juce::Path circleAt(float radius, float z) const {
        juce::Path p;
        constexpr int n = 72;
        for (int i = 0; i < n; ++i) {
            const auto pt = project(polar(radius, 2.0f * juce::MathConstants<float>::pi * static_cast<float>(i) / n), z);
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        p.closeSubPath();
        return p;
    }
};

}  // namespace potlab::gui
