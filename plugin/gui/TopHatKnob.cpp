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
}  // namespace

void paintTopHatKnob(juce::Graphics& g, juce::Rectangle<float> box, float angle) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float k = box.getWidth() / PotLabLookAndFeel::kKnobDiameter * kSize;   // 1.0 = the design size

    // Three tiers: the skirt (with a thin brim), a ring and a small cap.
    const float R = 27.0f * k, r1 = 0.56f * R, r2 = 0.36f * R;
    const float zBrim = 2.0f * k, zSkirt = zBrim + 4.0f * k;
    const float kTier = 6.0f * k;   // the ring and the cap are the same height
    const float z1 = zSkirt + kTier, z2 = z1 + kTier;
    const float rNumbers = 0.80f * R;
    const float zNumbers = zBrim + (R - rNumbers) / (R - r1) * (zSkirt - zBrim);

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

    // The front half of a vertical band of aged gold at `radius`, with a bright reflection on its left.
    auto wall = [&](float radius, float z0, float z1b) {
        juce::Path p;
        constexpr int n = 48;
        for (int i = 0; i <= n; ++i) {
            const auto pt = v.project(polar(radius, pi * 0.5f + pi * static_cast<float>(i) / n), z1b);
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        for (int i = n; i >= 0; --i) p.lineTo(v.project(polar(radius, pi * 0.5f + pi * static_cast<float>(i) / n), z0));
        p.closeSubPath();
        juce::ColourGradient fill(juce::Colour(0xff6b5017), o.x - radius, 0.0f, juce::Colour(0xff5a4312), o.x + radius, 0.0f, false);
        fill.addColour(0.14, juce::Colour(0xffc9a24a));
        fill.addColour(0.27, juce::Colour(0xfffff0b0));
        fill.addColour(0.42, juce::Colour(0xffb88e30));
        fill.addColour(0.75, juce::Colour(0xff8a6a22));
        fill.addColour(0.90, juce::Colour(0xffc9a24a));
        g.setGradientFill(fill);
        g.fillPath(p);
        g.setColour(juce::Colour(0x55301f05));
        g.strokePath(p, juce::PathStrokeType(0.6f));
    };

    wall(R, 0.0f, zBrim);   // the thin brim

    {   // The skirt: a shallow cone of thin facets, far side first, gold with a soft sheen.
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
            g.setColour(juce::Colour(0xff7a5a1a).interpolatedWith(juce::Colour(0xffe8cb74), lit * lit));
            g.fillPath(p);
            g.strokePath(p, juce::PathStrokeType(0.4f));
        }
    }

    {   // The scale in dark ink: ticks at the half steps and numerals 1-10 turning with the knob.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(zNumbers));
        g.setColour(juce::Colour(0xe0291b06));
        for (int n = 0; n < 10; ++n) {
            const float a = angle + juce::degreesToRadians(135.0f - 27.0f * (static_cast<float>(n) + 0.5f));
            g.drawLine({ polar(0.90f * R, a), polar(0.97f * R, a) }, 0.9f * k);
        }
        g.setFont(PotLabLookAndFeel::sansFont(6.8f * k, juce::Font::bold));
        for (int n = 1; n <= 10; ++n) {
            const float a = angle + juce::degreesToRadians(135.0f - 27.0f * static_cast<float>(n));
            const auto p = polar(rNumbers, a);
            juce::Graphics::ScopedSaveState text(g);
            g.addTransform(juce::AffineTransform::rotation(a + pi, p.x, p.y));
            g.drawText(juce::String(n), juce::Rectangle<float>(14.0f * k, 9.0f * k).withCentre(p),
                       juce::Justification::centred, false);
        }
    }

    // The ring above the skirt, and its flat top.
    wall(r1, zSkirt, z1);
    const auto ringTop = v.circleAt(r1, z1);
    const juce::Point<float> ringCentre(o.x, o.y - z1 * cosE);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff7e4a4), ringCentre.x - 0.4f * r1, ringCentre.y - 0.35f * r1 * sinE,
                                           juce::Colour(0xff9c7728), ringCentre.x + 0.9f * r1, ringCentre.y + 0.8f * r1 * sinE, true));
    g.fillPath(ringTop);
    g.setColour(juce::Colour(0x66301f05));
    g.strokePath(ringTop, juce::PathStrokeType(0.7f));

    // The small centre cap.
    wall(r2, z1, z2);
    const auto capTop = v.circleAt(r2, z2);
    const juce::Point<float> capCentre(o.x, o.y - z2 * cosE);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfffff3c4), capCentre.x - 0.35f * r2, capCentre.y - 0.3f * r2 * sinE,
                                           juce::Colour(0xffa98430), capCentre.x + 0.9f * r2, capCentre.y + 0.8f * r2 * sinE, true));
    g.fillPath(capTop);
    g.setColour(juce::Colour(0x77301f05));
    g.strokePath(capTop, juce::PathStrokeType(0.7f));

    // Fixed index at 12 o'clock, beyond the far side of the skirt.
    const float tipY = v.project(polar(R, 0.0f), 0.0f).y - 1.5f * k;
    juce::Path index;
    index.addTriangle(o.x - 3.2f * k, tipY - 5.0f * k, o.x + 3.2f * k, tipY - 5.0f * k, o.x, tipY);
    g.setColour(juce::Colour(0xff2a1f12));
    g.fillPath(index);
}

}  // namespace potlab::gui
