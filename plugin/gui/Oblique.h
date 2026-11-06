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

// A "point setter": a thin black washer under a Les Paul knob with a tab at 12 o'clock, and a small faceted
// chrome pointer standing on the tab. The washer goes down before the knob, the pointer after it.
inline void paintPointWasher(juce::Graphics& g, const Oblique& v, float R, float k) {
    // Only the tab shows: the rest of the washer is hidden under the knob.
    const float zT = 0.7f * k;
    juce::Path tab;
    tab.startNewSubPath(v.project(Oblique::polar(R * 0.9f, -0.34f), zT));
    tab.lineTo(v.project({ -3.0f * k, -R * 1.28f }, zT));
    tab.lineTo(v.project({ 3.0f * k, -R * 1.28f }, zT));
    tab.lineTo(v.project(Oblique::polar(R * 0.9f, 0.34f), zT));
    tab.closeSubPath();
    g.setColour(juce::Colour(0xff17181a));   // its edge, one washer thick
    g.fillPath(tab, juce::AffineTransform::translation(0.0f, 0.7f * k));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff6c6e70), v.o.x - 3.0f * k, v.o.y, juce::Colour(0xff2a2b2c), v.o.x + 3.0f * k, v.o.y, false));
    g.fillPath(tab);
    g.setColour(juce::Colour(0x70ffffff));
    g.strokePath(tab, juce::PathStrokeType(0.5f));
}

inline void paintPointPointer(juce::Graphics& g, const Oblique& v, float R, float k) {
    const float zT = 0.7f * k;
    const auto tip = v.project({ 0.0f, -R * 1.24f }, zT);
    const auto bl = v.project({ -5.2f * k, -R * 0.98f }, zT);
    const auto br = v.project({ 5.2f * k, -R * 0.98f }, zT);
    const auto peak = v.project({ 0.0f, -R * 1.07f }, zT + 6.0f * k);
    juce::Path left, right;
    left.addTriangle(tip.x, tip.y, bl.x, bl.y, peak.x, peak.y);
    right.addTriangle(tip.x, tip.y, br.x, br.y, peak.x, peak.y);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfffdfdfb), bl.x, bl.y, juce::Colour(0xffb9bdc0), peak.x, peak.y, false));
    g.fillPath(left);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xffb3b8bb), br.x, br.y, juce::Colour(0xff787e82), peak.x, peak.y, false));
    g.fillPath(right);
    g.setColour(juce::Colour(0x99000000));
    g.strokePath(left, juce::PathStrokeType(0.5f));
    g.strokePath(right, juce::PathStrokeType(0.5f));
    g.setColour(juce::Colour(0xccffffff));   // the ridge catches the light
    g.drawLine({ tip, peak }, 0.6f);
}

}  // namespace potlab::gui
