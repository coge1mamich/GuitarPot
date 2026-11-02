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
}  // namespace

void paintSpeedKnob(juce::Graphics& g, juce::Rectangle<float> box, float angle) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float k = box.getWidth() / PotLabLookAndFeel::kKnobDiameter;   // 1.0 at the base size
    const float R = 27.0f * k, zTop = 17.0f * k, rTop = 0.56f * R;
    const float zNumbers = 5.0f * k, rNumbers = R - (R - rTop) * zNumbers / zTop;   // on the lower slope

    Oblique v(kElevationDegrees, { box.getCentreX(), 0.0f });
    v.o.y = box.getBottom() - 5.0f * k - R * v.sinE;   // the axis on the body, above the bottom margin
    const float sinE = v.sinE, cosE = v.cosE;
    const auto o = v.o;
    auto polar = Oblique::polar;

    {   // The nickel washer the knob is seated in, on the body.
        const float rW = 1.14f * R, thickness = 1.6f * k;
        juce::Path foot;
        foot.addEllipse(juce::Rectangle<float>(2.0f * rW, 2.0f * rW * sinE).withCentre(o));
        juce::DropShadow(juce::Colour(0xbb000000), juce::roundToInt(8 * k), { 0, juce::roundToInt(3 * k) })
            .drawForPath(g, foot);
        const auto top = v.circleAt(rW, thickness);
        g.setColour(juce::Colour(0xff7d7b74));
        g.fillPath(v.circleAt(rW, 0.0f));
        g.fillPath(v.circleAt(rW, 0.5f * thickness));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff6f4ec), o.x - 0.5f * rW, o.y - 0.6f * rW * sinE,
                                               juce::Colour(0xff9b9991), o.x + rW, o.y + 0.8f * rW * sinE, true));
        g.fillPath(top);
        g.setColour(juce::Colour(0xff6c6a63));
        g.strokePath(top, juce::PathStrokeType(0.8f));
        g.setColour(juce::Colour(0x55ffffff));
        g.strokePath(v.circleAt(rW * 0.92f, thickness), juce::PathStrokeType(0.7f));
    }

    {   // The bell: a cone of thin facets, far side first, black with a soft sheen.
        const float dr = R - rTop, len = std::hypot(dr, zTop);
        const float nr = zTop / len, nz = dr / len;   // outward normal of the cone, radial and vertical parts
        struct Facet { float a0, a1, uy; };
        std::array<Facet, kFacets> facets;
        for (int i = 0; i < kFacets; ++i) {
            const float a0 = 2.0f * pi * static_cast<float>(i) / kFacets, a1 = 2.0f * pi * static_cast<float>(i + 1) / kFacets;
            facets[static_cast<std::size_t>(i)] = { a0, a1, -std::cos(0.5f * (a0 + a1)) };
        }
        std::sort(facets.begin(), facets.end(), [](const Facet& a, const Facet& b) { return a.uy < b.uy; });
        for (const auto& f : facets) {
            const float am = 0.5f * (f.a0 + f.a1), ux = std::sin(am), uy = f.uy;
            const float lit = juce::jlimit(0.0f, 1.0f, nr * (-0.35f * ux + 0.40f * uy) + nz * 0.85f);
            juce::Path p;
            p.startNewSubPath(v.project(polar(R, f.a0), 0.0f));
            p.lineTo(v.project(polar(R, f.a1), 0.0f));
            p.lineTo(v.project(polar(rTop, f.a1), zTop));
            p.lineTo(v.project(polar(rTop, f.a0), zTop));
            p.closeSubPath();
            const auto colour = juce::Colour(0xff0d0c0b).interpolatedWith(juce::Colour(0xff55514c), lit * lit);
            g.setColour(colour);
            g.fillPath(p);
            g.strokePath(p, juce::PathStrokeType(0.4f));
        }
    }

    {   // White numerals on the slope: n sits at 135 - 27 n degrees, so it is at 12 o'clock when the value is n.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(zNumbers));
        g.setFont(PotLabLookAndFeel::sansFont(7.5f * k).withExtraKerningFactor(0.03f));
        g.setColour(juce::Colour(0xf0efe9dc));
        for (int n = 1; n <= 10; ++n) {
            const float a = angle + juce::degreesToRadians(135.0f - 27.0f * static_cast<float>(n));
            const auto p = polar(rNumbers, a);
            juce::Graphics::ScopedSaveState text(g);
            g.addTransform(juce::AffineTransform::rotation(a + pi, p.x, p.y));
            g.drawText(juce::String(n), juce::Rectangle<float>(14.0f * k, 9.0f * k).withCentre(p),
                       juce::Justification::centred, false);
        }
    }

    // Smoked-amber top.
    const auto top = v.circleAt(rTop, zTop);
    const juce::Point<float> topCentre(o.x, o.y - zTop * cosE);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff9a7230), topCentre.x - 0.4f * rTop,
                                           topCentre.y - 0.35f * rTop * sinE, juce::Colour(0xff1f1407),
                                           topCentre.x + 1.0f * rTop, topCentre.y + 0.9f * rTop * sinE, true));
    g.fillPath(top);
    g.setColour(juce::Colour(0x40ffd9a0));
    g.strokePath(v.circleAt(rTop * 0.8f, zTop), juce::PathStrokeType(0.7f));
    g.setColour(juce::Colour(0xff060504));
    g.strokePath(top, juce::PathStrokeType(1.0f));
    {   // A soft reflection on the gloss.
        auto gloss = v.circleAt(rTop * 0.5f, zTop);
        gloss.applyTransform(juce::AffineTransform::translation(-0.25f * rTop, -0.2f * rTop * sinE));
        g.setColour(juce::Colour(0x22ffffff));
        g.fillPath(gloss);
    }

    // Fixed index at 12 o'clock, beyond the far side of the bell.
    const float tipY = v.project(polar(R, 0.0f), 0.0f).y - 1.5f * k;
    juce::Path index;
    index.addTriangle(o.x - 3.2f * k, tipY - 5.0f * k, o.x + 3.2f * k, tipY - 5.0f * k, o.x, tipY);
    g.setColour(juce::Colour(0xff2a1f12));
    g.fillPath(index);
}

}  // namespace potlab::gui
