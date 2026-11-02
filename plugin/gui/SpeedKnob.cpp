#include "plugin/gui/SpeedKnob.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "plugin/gui/Oblique.h"
#include "plugin/gui/PotLabLookAndFeel.h"

namespace potlab::gui {

namespace {
constexpr float kElevationDegrees = 66.0f;   // as the other knobs
constexpr int kFacets = 72;
constexpr float kSize = 1.22f;   // the bell is drawn this much larger than its 27 px design radius, to match the other knobs
}  // namespace

void paintSpeedKnob(juce::Graphics& g, juce::Rectangle<float> box, float angle) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float k = box.getWidth() / PotLabLookAndFeel::kKnobDiameter * kSize;   // 1.0 = the design size

    // Two tiers: a flared skirt with a thin vertical brim, and a short cylindrical cap on it.
    const float R = 27.0f * k, rCap = 0.60f * R;
    const float zBrim = 2.2f * k, zSkirt = zBrim + 5.0f * k, zCap = zSkirt + 4.5f * k;
    const float rNumbers = 0.84f * R;
    const float zNumbers = zBrim + (R - rNumbers) / (R - rCap) * (zSkirt - zBrim);   // the skirt's height there

    Oblique v(kElevationDegrees, { box.getCentreX(), 0.0f });
    v.o.y = box.getBottom() - 5.0f * k - R * v.sinE;   // the axis on the body, above the bottom margin
    const float sinE = v.sinE, cosE = v.cosE;
    const auto o = v.o;
    auto polar = Oblique::polar;

    {   // Cast shadow on the body.
        juce::Path foot;
        foot.addEllipse(juce::Rectangle<float>(2.0f * R, 2.0f * R * sinE).withCentre(o));
        juce::DropShadow(juce::Colour(0xbb000000), juce::roundToInt(8 * k), { 0, juce::roundToInt(3 * k) })
            .drawForPath(g, foot);
    }

    {   // Pointer washer under the bell: a flat black washer whose tab points, at 12 o'clock, at the value.
        const float rW = 1.13f * R, tab = 8.5f * k, half = 5.0f * k, thickness = 1.4f * k;
        auto tabAt = [&](float z) {
            juce::Path t;
            t.startNewSubPath(v.project({ -half, -rW + 0.8f * k }, z));
            t.lineTo(v.project({ 0.0f, -(rW + tab) }, z));
            t.lineTo(v.project({ half, -rW + 0.8f * k }, z));
            t.closeSubPath();
            return t;
        };
        g.setColour(juce::Colour(0xff040404));
        for (float z = 0.0f; z < thickness; z += 0.4f * k) {
            g.fillPath(v.circleAt(rW, z));
            g.fillPath(tabAt(z));
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4a4a4d), o.x - rW, o.y - rW * sinE, juce::Colour(0xff0a0a0b),
                                               o.x + rW, o.y + rW * sinE, false));
        g.fillPath(v.circleAt(rW, thickness));
        g.fillPath(tabAt(thickness));
        g.setColour(juce::Colour(0x30ffffff));   // a faint edge light on the tab only
        const auto left = v.project({ -half, -rW + 0.8f * k }, thickness), tip = v.project({ 0.0f, -(rW + tab) }, thickness),
                   right = v.project({ half, -rW + 0.8f * k }, thickness);
        g.drawLine({ left, tip }, 0.7f);
        g.drawLine({ tip, right }, 0.7f);
    }

    // The front half of a vertical band at `radius` between two heights, filled with a glossy black that
    // has a narrow bright reflection on the left and a faint one on the right.
    auto wall = [&](float radius, float z0, float z1, float highlight) {
        juce::Path p;
        constexpr int n = 48;
        for (int i = 0; i <= n; ++i) {
            const auto pt = v.project(polar(radius, pi * 0.5f + pi * static_cast<float>(i) / n), z1);
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        for (int i = n; i >= 0; --i) p.lineTo(v.project(polar(radius, pi * 0.5f + pi * static_cast<float>(i) / n), z0));
        p.closeSubPath();
        juce::ColourGradient fill(juce::Colour(0xff111111), o.x - radius, 0.0f, juce::Colour(0xff0e0e0e), o.x + radius, 0.0f, false);
        fill.addColour(0.16, juce::Colour(0xff2a2a2a));
        fill.addColour(0.27, juce::Colour::fromFloatRGBA(0.2f + highlight, 0.2f + highlight, 0.2f + highlight, 1.0f));
        fill.addColour(0.40, juce::Colour(0xff0a0a0a));
        fill.addColour(0.86, juce::Colour(0xff060606));
        fill.addColour(0.93, juce::Colour(0xff1d1d1d));
        g.setGradientFill(fill);
        g.fillPath(p);
    };

    wall(R, 0.0f, zBrim, 0.30f);   // the thin brim

    {   // The skirt: a shallow cone of thin facets, far side first, glossy black with soft sheens.
        const float dr = R - rCap, dz = zSkirt - zBrim, len = std::hypot(dr, dz);
        const float nr = dz / len, nz = dr / len;   // outward normal of the cone, radial and vertical parts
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
            p.lineTo(v.project(polar(rCap, f.a1), zSkirt));
            p.lineTo(v.project(polar(rCap, f.a0), zSkirt));
            p.closeSubPath();
            g.setColour(juce::Colour(0xff060606).interpolatedWith(juce::Colour(0xff3d3d3d), lit * lit * lit));
            g.fillPath(p);
            g.strokePath(p, juce::PathStrokeType(0.4f));
        }
    }

    {   // The scale in white: ticks at the half steps and numerals 0-10 turning with the knob. n sits at
        // 135 - 27 n degrees, so it is at 12 o'clock when the value is n. Tops point at the centre.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(zNumbers));
        g.setColour(juce::Colour(0xf2f4f1ea));
        for (int n = 0; n < 10; ++n) {
            const float a = angle + juce::degreesToRadians(135.0f - 27.0f * (static_cast<float>(n) + 0.5f));
            g.drawLine({ polar(0.91f * R, a), polar(0.98f * R, a) }, 1.1f * k);
        }
        g.setFont(PotLabLookAndFeel::sansFont(7.6f * k, juce::Font::bold).withExtraKerningFactor(0.02f));
        for (int n = 0; n <= 10; ++n) {
            const float a = angle + juce::degreesToRadians(135.0f - 27.0f * static_cast<float>(n));
            const auto p = polar(rNumbers, a);
            juce::Graphics::ScopedSaveState text(g);
            g.addTransform(juce::AffineTransform::rotation(a + pi, p.x, p.y));
            g.drawText(juce::String(n), juce::Rectangle<float>(15.0f * k, 10.0f * k).withCentre(p),
                       juce::Justification::centred, false);
        }
    }

    wall(rCap, zSkirt, zCap, 0.36f);   // the cap's vertical wall

    // The cap's top: glossy black, with a bright reflection along the far edge.
    const auto top = v.circleAt(rCap, zCap);
    const juce::Point<float> topCentre(o.x, o.y - zCap * cosE);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2b2b2d), topCentre.x - 0.3f * rCap,
                                           topCentre.y - 0.3f * rCap * sinE, juce::Colour(0xff010101),
                                           topCentre.x + 0.9f * rCap, topCentre.y + 0.8f * rCap * sinE, true));
    g.fillPath(top);
    {
        juce::Path glint;
        constexpr int n = 24;
        for (int i = 0; i <= n; ++i) {
            const float a = juce::degreesToRadians(-70.0f + 140.0f * static_cast<float>(i) / n);
            const auto pt = v.project(polar(0.9f * rCap, a), zCap);
            if (i == 0) glint.startNewSubPath(pt); else glint.lineTo(pt);
        }
        g.setColour(juce::Colour(0xb0ffffff));
        g.strokePath(glint, juce::PathStrokeType(1.3f * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

}  // namespace potlab::gui
