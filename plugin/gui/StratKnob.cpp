#include "plugin/gui/StratKnob.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "plugin/gui/PotLabLookAndFeel.h"

namespace potlab::gui {

namespace {
constexpr int kRibs = 44;
const juce::Colour kGold { 0xffb58a2e };
const juce::Colour kEmboss { 0xccfffbe8 };
const juce::Colour kCream { 0xffebe1c0 };

// Viewing angle above the guard (90 = straight down) and the height of the slope, in base-size pixels.
constexpr float kElevationDegrees = 66.0f;
constexpr float kSlopeHeight = 18.0f;
// Share of the box the flange fills across; the rest above leaves room for the fixed index.
constexpr float kFill = 0.86f;

// Draws `text` centred on `p`, turned by `rotation` about `pivot`: a light copy a hair lower under
// the gold one reads as raised lettering.
void drawEmbossed(juce::Graphics& g, const juce::String& text, juce::Point<float> p, juce::Point<float> pivot,
                  float rotation, float width, float height, float k) {
    juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::rotation(rotation, pivot.x, pivot.y));
    const juce::Rectangle<float> area(width, height);
    g.setColour(kEmboss);
    g.drawText(text, area.withCentre({ p.x, p.y + 0.7f * k }), juce::Justification::centred, false);
    g.setColour(kGold);
    g.drawText(text, area.withCentre(p), juce::Justification::centred, false);
}
}  // namespace

void paintStratKnob(juce::Graphics& g, juce::Rectangle<float> box, float angle, const juce::String& topText) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float R = box.getWidth() * 0.5f * kFill;
    const float k = R / (PotLabLookAndFeel::kKnobDiameter * 0.5f);   // 1.0 at the base size

    // Depths on the guard shrink by sinE, heights lift by cosE.
    const float elevation = juce::degreesToRadians(kElevationDegrees);
    const float sinE = std::sin(elevation), cosE = std::cos(elevation);
    const float zFlange = 4.0f * k, zTop = zFlange + kSlopeHeight * k;   // heights of the flange and the flat top
    const float rFlange = R * 0.78f, rTop = R * 0.56f, rNumbers = R * 0.89f;
    const juce::Point<float> o(box.getCentreX(), box.getBottom() - 4.0f * k - R * sinE);   // centre on the guard

    auto polar = [](float radius, float a) { return juce::Point<float>(radius * std::sin(a), -radius * std::cos(a)); };
    auto project = [&](juce::Point<float> p, float z) { return juce::Point<float>(o.x + p.x, o.y + p.y * sinE - z * cosE); };
    auto planeAt = [&](float z) { return juce::AffineTransform::scale(1.0f, sinE).translated(o.x, o.y - z * cosE); };
    auto circleAt = [&](float radius, float z) {
        juce::Path p;
        constexpr int n = 72;
        for (int i = 0; i < n; ++i) {
            const auto pt = project(polar(radius, 2.0f * pi * static_cast<float>(i) / n), z);
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        p.closeSubPath();
        return p;
    };

    {   // Cast shadow of the footprint.
        juce::Path foot;
        foot.addEllipse(juce::Rectangle<float>(2.0f * R, 2.0f * R * sinE).withCentre(o));
        juce::DropShadow(juce::Colour(0xbb000000), juce::roundToInt(8 * k), { 0, juce::roundToInt(3 * k) })
            .drawForPath(g, foot);
    }

    {   // Flange wall: the front half between the flange top and the guard.
        juce::Path wall;
        constexpr int n = 36;
        for (int i = 0; i <= n; ++i) {
            const auto pt = project(polar(R, pi * 0.5f + pi * static_cast<float>(i) / n), zFlange);
            if (i == 0) wall.startNewSubPath(pt); else wall.lineTo(pt);
        }
        for (int i = n; i >= 0; --i) wall.lineTo(project(polar(R, pi * 0.5f + pi * static_cast<float>(i) / n), 0.0f));
        wall.closeSubPath();
        juce::ColourGradient wallFill(juce::Colour(0xff9f9270), o.x - R, 0.0f, juce::Colour(0xff9f9270), o.x + R,
                                      0.0f, false);
        wallFill.addColour(0.45, juce::Colour(0xffe2d8b4));
        g.setGradientFill(wallFill);
        g.fillPath(wall);
    }

    // Flange top.
    const auto flange = circleAt(R, zFlange);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe6dcbb), 0.0f, o.y - R * sinE, juce::Colour(0xfff3ebcf),
                                           0.0f, o.y + R * sinE, false));
    g.fillPath(flange);
    g.setColour(juce::Colour(0xffb3a67f));
    g.strokePath(flange, juce::PathStrokeType(1.0f));

    {   // Numerals: n sits at 135 - 27 n degrees on the knob, so it is at 12 o'clock when the value is n.
        // Tops point at the centre, as on the real knob.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(planeAt(zFlange));
        g.setFont(PotLabLookAndFeel::serifFont(9.0f * k));
        for (int n = 1; n <= 10; ++n) {
            const float a = angle + juce::degreesToRadians(135.0f - 27.0f * static_cast<float>(n));
            const auto p = polar(rNumbers, a);
            drawEmbossed(g, juce::String(n), p, p, a + pi, 16.0f * k, 11.0f * k, k);
        }
    }

    {   // The slope, as half-step flutes (light and dark) turning with the knob, far side first.
        struct Facet { float a0, a1, uy; bool light; };
        std::array<Facet, 2 * kRibs> facets;
        const float step = 2.0f * pi / static_cast<float>(kRibs);
        for (int i = 0; i < kRibs; ++i)
            for (int half = 0; half < 2; ++half) {
                const float a0 = angle + (static_cast<float>(i) + 0.5f * static_cast<float>(half)) * step;
                const float a1 = a0 + 0.5f * step;
                facets[static_cast<std::size_t>(2 * i + half)] = { a0, a1, -std::cos(0.5f * (a0 + a1)), half == 1 };
            }
        std::sort(facets.begin(), facets.end(), [](const Facet& a, const Facet& b) { return a.uy < b.uy; });

        const float dr = rFlange - rTop, dz = zTop - zFlange, len = std::hypot(dr, dz);
        const float nr = dz / len, nz = dr / len;   // outward normal of the cone, split into radial and vertical
        for (const auto& f : facets) {
            const float am = 0.5f * (f.a0 + f.a1), ux = std::sin(am), uy = f.uy;
            if (nr * uy * cosE + nz * sinE <= 0.0f) continue;   // faces away from the viewer
            const float lit = juce::jlimit(0.0f, 1.0f, nr * (-0.35f * ux + 0.40f * uy) + nz * 0.85f);
            const auto colour = kCream.withMultipliedBrightness((0.78f + 0.35f * lit) * (f.light ? 1.05f : 0.88f));
            juce::Path p;
            p.startNewSubPath(project(polar(rFlange, f.a0), zFlange));
            p.lineTo(project(polar(rFlange, f.a1), zFlange));
            p.lineTo(project(polar(rTop, f.a1), zTop));
            p.lineTo(project(polar(rTop, f.a0), zTop));
            p.closeSubPath();
            g.setColour(colour);
            g.fillPath(p);
            g.strokePath(p, juce::PathStrokeType(0.4f));
        }
        g.setColour(juce::Colour(0x44000000));
        g.strokePath(circleAt(rFlange, zFlange), juce::PathStrokeType(0.8f));
    }

    // Flat top with the control name.
    const auto top = circleAt(rTop, zTop);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfffaf4dc), o.x - 0.4f * rTop, o.y - zTop * cosE - 0.5f * rTop,
                                           juce::Colour(0xffe6dcb9), o.x + rTop, o.y - zTop * cosE + 0.9f * rTop, true));
    g.fillPath(top);
    g.setColour(juce::Colour(0xffc4b88f));
    g.strokePath(top, juce::PathStrokeType(1.0f));
    {
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(planeAt(zTop));
        g.setFont(PotLabLookAndFeel::serifFont(topText.length() <= 4 ? 11.5f * k : 9.2f * k, juce::Font::bold)
                      .withExtraKerningFactor(0.06f));
        drawEmbossed(g, topText, { 0.0f, 0.0f }, { 0.0f, 0.0f }, angle, 2.0f * rTop, 14.0f * k, k);
    }

    // Fixed index at 12 o'clock, just beyond the far side of the flange, pointing at the numeral that is the value.
    const float tipY = project(polar(rNumbers, 0.0f), zFlange).y - 4.5f * k;
    juce::Path index;
    index.addTriangle(o.x - 3.2f * k, tipY - 5.0f * k, o.x + 3.2f * k, tipY - 5.0f * k, o.x, tipY);
    g.setColour(juce::Colour(0xff2a1f12));
    g.fillPath(index);
}

}  // namespace potlab::gui
