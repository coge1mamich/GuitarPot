#include "plugin/gui/TopHatKnob.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "plugin/gui/Oblique.h"
#include "plugin/gui/PotLabLookAndFeel.h"

namespace potlab::gui {

namespace {
constexpr float kElevationDegrees = 66.0f;   // as the other knobs
constexpr int kFacets = 72;
constexpr float kSize = 1.22f;               // drawn this much larger than the 27 px design radius, like the bell knob
const juce::Colour kAmberDark { 0xff4a2105 }, kAmberMid { 0xffb8691a }, kAmberLight { 0xffe9a844 }, kGlow { 0xffffdc92 };
}  // namespace

void paintTopHatKnob(juce::Graphics& g, juce::Rectangle<float> box, float angle) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float k = box.getWidth() / PotLabLookAndFeel::kKnobDiameter * kSize;   // 1.0 = the design size

    // The skirt with a thin brim, then a clear cup (radius r1, to z1) with a small post inside it (r2, to z2).
    const float R = 27.0f * k, r1 = 0.46f * R, r2 = 0.24f * R;
    const float zBrim = 2.0f * k, zSkirt = zBrim + 4.0f * k, z1 = zSkirt + 8.5f * k, z2 = zSkirt + 6.0f * k;
    const float rNumbers = 0.72f * R;
    const float zNumbers = zBrim + (R - rNumbers) / (R - r1) * (zSkirt - zBrim);

    Oblique v(kElevationDegrees, { box.getCentreX(), 0.0f });
    v.o.y = box.getBottom() - 5.0f * k - R * v.sinE;   // the axis on the body, above the bottom margin
    const float sinE = v.sinE, cosE = v.cosE;
    const auto o = v.o;
    auto polar = Oblique::polar;

    {   // Cast shadow on the body: amber plastic throws a warm one.
        juce::Path foot;
        foot.addEllipse(juce::Rectangle<float>(2.0f * R, 2.0f * R * sinE).withCentre(o));
        juce::DropShadow(juce::Colour(0x99301204), juce::roundToInt(8 * k), { 0, juce::roundToInt(3 * k) })
            .drawForPath(g, foot);
    }

    // A band of the barrel between two heights; `arc0..arc1` are angles (clockwise from 12 o'clock) of the part drawn.
    auto band = [&](float radius, float z0, float z1b, float arc0, float arc1) {
        juce::Path p;
        constexpr int n = 48;
        for (int i = 0; i <= n; ++i) {
            const auto pt = v.project(polar(radius, arc0 + (arc1 - arc0) * static_cast<float>(i) / n), z1b);
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        for (int i = n; i >= 0; --i) p.lineTo(v.project(polar(radius, arc0 + (arc1 - arc0) * static_cast<float>(i) / n), z0));
        p.closeSubPath();
        return p;
    };
    // Amber that is bright on the left, deep in the middle and glowing again at the lower right.
    auto amberGradient = [&](float radius, float alpha) {
        juce::ColourGradient fill(kAmberDark.withAlpha(alpha), o.x - radius, 0.0f, kAmberDark.withAlpha(alpha), o.x + radius, 0.0f, false);
        fill.addColour(0.14, kAmberMid.withAlpha(alpha));
        fill.addColour(0.27, kGlow.withAlpha(alpha));
        fill.addColour(0.45, kAmberMid.withAlpha(alpha));
        fill.addColour(0.72, kAmberDark.withAlpha(alpha));
        fill.addColour(0.90, kAmberLight.withAlpha(alpha));
        return fill;
    };

    // The brim.
    g.setGradientFill(amberGradient(R, 1.0f));
    g.fillPath(band(R, 0.0f, zBrim, pi * 0.5f, pi * 1.5f));

    {   // The skirt: a shallow cone of thin facets, far side first, in amber with a soft sheen.
        const float dr = R - r1, dz = zSkirt - zBrim, len = std::hypot(dr, dz);
        const float nr = dz / len, nz = dr / len;
        struct Facet { float a0, a1, uy; };
        std::array<Facet, kFacets> facets;
        for (int i = 0; i < kFacets; ++i) {
            const float a0 = 2.0f * pi * static_cast<float>(i) / kFacets, a1 = 2.0f * pi * static_cast<float>(i + 1) / kFacets;
            facets[static_cast<std::size_t>(i)] = { a0, a1, -std::cos(0.5f * (a0 + a1)) };
        }
        std::sort(facets.begin(), facets.end(), [](const Facet& a, const Facet& b) { return a.uy < b.uy; });
        for (const auto& f : facets) {
            const float am = 0.5f * (f.a0 + f.a1), ux = std::sin(am), uy = f.uy;
            const float lit = juce::jlimit(0.0f, 1.0f, nr * (-0.45f * ux + 0.35f * uy) + nz * 0.85f);
            juce::Path p;
            p.startNewSubPath(v.project(polar(R, f.a0), zBrim));
            p.lineTo(v.project(polar(R, f.a1), zBrim));
            p.lineTo(v.project(polar(r1, f.a1), zSkirt));
            p.lineTo(v.project(polar(r1, f.a0), zSkirt));
            p.closeSubPath();
            g.setColour(kAmberDark.interpolatedWith(kAmberLight, 0.25f + 0.75f * lit * lit).withAlpha(0.96f));
            g.fillPath(p);
            g.strokePath(p, juce::PathStrokeType(0.4f));
        }
    }

    {   // The scale in pale ink: long ticks at whole steps, short ones between, numerals 1-10. They turn with the knob.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(zNumbers));
        g.setColour(juce::Colour(0xe8f6e2b0));
        for (int n = 0; n <= 20; ++n) {
            const float step = static_cast<float>(n) * 0.5f;
            if (step < 0.9f && n != 0) continue;   // no ticks under the gap at the bottom
            const float a = angle + juce::degreesToRadians(135.0f - 27.0f * step);
            const bool whole = (n % 2) == 0;
            g.drawLine({ polar((whole ? 0.90f : 0.94f) * R, a), polar(0.985f * R, a) }, (whole ? 1.1f : 0.8f) * k);
        }
        g.setFont(PotLabLookAndFeel::sansFont(7.4f * k, juce::Font::bold));
        for (int n = 1; n <= 10; ++n) {
            const float a = angle + juce::degreesToRadians(135.0f - 27.0f * static_cast<float>(n));
            const auto p = polar(rNumbers, a);
            juce::Graphics::ScopedSaveState text(g);
            g.addTransform(juce::AffineTransform::rotation(a + pi, p.x, p.y));
            g.drawText(juce::String(n), juce::Rectangle<float>(14.0f * k, 9.0f * k).withCentre(p),
                       juce::Justification::centred, false);
        }
    }

    // Inside the cup, seen through its clear walls: the dark floor, the far half of the wall, and the post.
    g.setColour(kAmberDark.withAlpha(0.95f));
    g.fillPath(v.circleAt(r1, zSkirt));
    {
        const auto farWall = band(r1, zSkirt, z1, -pi * 0.5f, pi * 0.5f);
        juce::ColourGradient inner(kAmberMid.withAlpha(0.85f), o.x - r1, 0.0f, kAmberMid.withAlpha(0.85f), o.x + r1, 0.0f, false);
        inner.addColour(0.30, kAmberDark.withAlpha(0.9f));
        inner.addColour(0.65, juce::Colour(0xff2c1203).withAlpha(0.9f));
        g.setGradientFill(inner);
        g.fillPath(farWall);
    }
    {
        const auto postWall = band(r2, zSkirt, z2, pi * 0.5f, pi * 1.5f);
        g.setGradientFill(amberGradient(r2, 1.0f));
        g.fillPath(postWall);
        const auto postTop = v.circleAt(r2, z2);
        const juce::Point<float> c(o.x, o.y - z2 * cosE);
        g.setGradientFill(juce::ColourGradient(kGlow, c.x - 0.4f * r2, c.y - 0.3f * r2 * sinE, kAmberMid, c.x + r2, c.y + 0.9f * r2 * sinE, true));
        g.fillPath(postTop);
        g.setColour(juce::Colour(0x99301204));
        g.strokePath(postTop, juce::PathStrokeType(0.7f));
    }

    // The cup's clear front wall, over all of that, and its bright rim.
    {
        const auto front = band(r1, zSkirt, z1, pi * 0.5f, pi * 1.5f);
        g.setGradientFill(amberGradient(r1, 0.55f));
        g.fillPath(front);
        g.setColour(juce::Colour(0x66ffe9b0));   // a narrow reflection down the wall's lit side
        g.drawLine({ v.project(polar(r1, pi * 1.23f), zSkirt + 0.5f * k), v.project(polar(r1, pi * 1.23f), z1 - 0.5f * k) }, 1.3f * k);
    }
    const auto rim = v.circleAt(r1, z1);
    g.setColour(juce::Colour(0xb0ffd98a));
    g.strokePath(rim, juce::PathStrokeType(1.5f * k));
    g.setColour(juce::Colour(0x55301204));
    g.strokePath(v.circleAt(r1 * 0.9f, z1), juce::PathStrokeType(0.7f));

    // Fixed index at 12 o'clock, beyond the far side of the skirt.
    const float tipY = v.project(polar(R, 0.0f), 0.0f).y - 1.5f * k;
    juce::Path index;
    index.addTriangle(o.x - 3.2f * k, tipY - 5.0f * k, o.x + 3.2f * k, tipY - 5.0f * k, o.x, tipY);
    g.setColour(juce::Colour(0xff2a1f12));
    g.fillPath(index);
}

}  // namespace potlab::gui
