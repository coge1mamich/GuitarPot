#include "plugin/gui/GretschKnob.h"

#include <cmath>

#include "plugin/gui/Oblique.h"
#include "plugin/gui/PotLabLookAndFeel.h"

namespace potlab::gui {

namespace {
constexpr float kElevationDegrees = 66.0f;   // as the other knobs
constexpr int kKnurlLines = 36;              // per direction around the side
}  // namespace

void paintGretschKnob(juce::Graphics& g, juce::Rectangle<float> box, float angle) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float k = box.getWidth() / PotLabLookAndFeel::kKnobDiameter;   // 1.0 at the base size
    const float R = 26.0f * k, height = 13.0f * k, zKnurl = 9.0f * k;
    const float rScale = 43.0f * k;
    const float pitch = 2.0f * pi / kKnurlLines;

    Oblique v(kElevationDegrees, { box.getCentreX(), 0.0f });
    v.o.y = box.getBottom() - 5.0f * k - R * v.sinE;   // the axis on the body, above the bottom margin
    const float sinE = v.sinE, cosE = v.cosE;
    const auto o = v.o;
    auto polar = Oblique::polar;

    {   // The scale printed on the body: tick and numeral 0-10 from 7:30 round the top to 4:30, in cream.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(0.0f));
        g.setFont(PotLabLookAndFeel::sansFont(8.0f * k).withExtraKerningFactor(0.04f));
        for (int n = 0; n <= 10; ++n) {
            const float a = juce::degreesToRadians(-135.0f + 27.0f * static_cast<float>(n));
            g.setColour(juce::Colour(0xb0e6d6aa));
            g.drawLine({ polar(rScale - 7.0f * k, a), polar(rScale - 4.0f * k, a) }, 1.0f * k);
            g.setColour(juce::Colour(0xdce6d6aa));
            g.drawText(juce::String(n), juce::Rectangle<float>(14.0f * k, 9.0f * k).withCentre(polar(rScale, a)),
                       juce::Justification::centred, false);
        }
    }

    {   // Cast shadow of the footprint.
        juce::Path foot;
        foot.addEllipse(juce::Rectangle<float>(2.0f * R, 2.0f * R * sinE).withCentre(o));
        juce::DropShadow(juce::Colour(0xcc000000), juce::roundToInt(8 * k), { 0, juce::roundToInt(3 * k) })
            .drawForPath(g, foot);
    }

    // The front half of a band of the side between two heights.
    constexpr int kFront = 72;
    auto band = [&](float z0, float z1) {
        juce::Path p;
        for (int i = 0; i <= kFront; ++i) {
            const auto pt = v.project(polar(R, pi * 0.5f + pi * static_cast<float>(i) / kFront), z1);
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        for (int i = kFront; i >= 0; --i) p.lineTo(v.project(polar(R, pi * 0.5f + pi * static_cast<float>(i) / kFront), z0));
        p.closeSubPath();
        return p;
    };
    auto nickel = [&](juce::Colour edge, juce::Colour shade, juce::Colour bright) {
        juce::ColourGradient fill(edge, o.x - R, 0.0f, edge, o.x + R, 0.0f, false);
        fill.addColour(0.16, shade);
        fill.addColour(0.30, bright);
        fill.addColour(0.46, shade);
        fill.addColour(0.78, edge);
        fill.addColour(0.92, shade);
        return fill;
    };

    // Knurled lower side: dark nickel with a fine diamond pattern.
    const auto knurl = band(0.0f, zKnurl);
    g.setGradientFill(nickel(juce::Colour(0xff3d3e42), juce::Colour(0xff7b7c81), juce::Colour(0xffc4c5c9)));
    g.fillPath(knurl);
    {
        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(knurl);
        const float twist = pitch / (2.4f * k);
        auto helix = [&](float a0, float sign, juce::Colour colour, float width, float dy) {
            juce::Path p;
            bool pen = false;
            for (int j = 0; j <= 6; ++j) {
                const float z = zKnurl * static_cast<float>(j) / 6.0f, a = a0 + sign * twist * z;
                if (std::cos(a) >= 0.0f) { pen = false; continue; }
                const auto pt = v.project(polar(R, a), z);
                if (!pen) p.startNewSubPath(pt.x, pt.y + dy); else p.lineTo(pt.x, pt.y + dy);
                pen = true;
            }
            g.setColour(colour);
            g.strokePath(p, juce::PathStrokeType(width));
        };
        for (int i = 0; i < kKnurlLines; ++i)
            for (const float sign : { 1.0f, -1.0f }) {
                const float a0 = angle + static_cast<float>(i) * pitch;
                helix(a0, sign, juce::Colour(0x90202124), 0.6f, 0.0f);
                helix(a0, sign, juce::Colour(0x70ffffff), 0.4f, -0.5f);
            }
    }

    // Polished lip above the knurl.
    g.setGradientFill(nickel(juce::Colour(0xff6c6d72), juce::Colour(0xffc9cacf), juce::Colour(0xfffbfbfc)));
    g.fillPath(band(zKnurl, height));
    g.setColour(juce::Colour(0x55000000));
    g.strokePath(knurl, juce::PathStrokeType(0.6f));

    // The flat, mirror-polished top, lightly scratched.
    const auto top = v.circleAt(R, height);
    const juce::Point<float> topCentre(o.x, o.y - height * cosE);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfffcfcfd), topCentre.x - 0.4f * R, topCentre.y - 0.35f * R * sinE,
                                           juce::Colour(0xff8b8d92), topCentre.x + 1.0f * R, topCentre.y + 0.9f * R * sinE, true));
    g.fillPath(top);
    {
        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(top);
        juce::Random rng(0x6e51);
        for (int i = 0; i < 12; ++i) {
            const auto p = juce::Point<float>(topCentre.x + (rng.nextFloat() - 0.5f) * 1.8f * R,
                                              topCentre.y + (rng.nextFloat() - 0.5f) * 1.8f * R * sinE);
            const float len = (3.0f + rng.nextFloat() * 11.0f) * k, a = rng.nextFloat() * 6.28f;
            g.setColour(rng.nextFloat() < 0.5f ? juce::Colour(0x1c000000) : juce::Colour(0x40ffffff));
            g.drawLine({ p, p + juce::Point<float>(std::cos(a), std::sin(a) * sinE) * len }, 0.5f);
        }
    }
    g.setColour(juce::Colour(0xff7b7d82));
    g.strokePath(top, juce::PathStrokeType(0.9f));

    {   // The engraved logo: a tall, narrow squared G with an arrow through it, the head out at the upper left. It turns with
        // the knob as one piece; the arrow points where the knob points.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(height));
        // The arrow is turned a little clockwise from the diagonal, against the G; the whole is turned so the arrow
        // itself points at the value.
        const float tilt = juce::degreesToRadians(9.0f);
        g.addTransform(juce::AffineTransform::rotation(angle + 0.25f * pi - tilt));
        auto pt = [&](float x, float y) { return juce::Point<float>(x * k, y * k); };
        juce::Path letter;   // the G
        letter.startNewSubPath(pt(3.8f, -10.5f));
        letter.lineTo(pt(-3.8f, -10.5f));
        letter.lineTo(pt(-3.8f, 10.5f));
        letter.lineTo(pt(3.8f, 10.5f));
        letter.lineTo(pt(3.8f, 1.5f));
        letter.lineTo(pt(-0.2f, 1.5f));
        juce::Path arrow;    // the shaft, from the tail at the lower right to the tip at the upper left
        arrow.startNewSubPath(pt(11.0f, 11.0f));
        arrow.lineTo(pt(-13.0f, -13.0f));
        arrow.startNewSubPath(pt(-11.25f, -7.26f));   // the head
        arrow.lineTo(pt(-13.0f, -13.0f));
        arrow.lineTo(pt(-7.26f, -11.25f));
        for (const float along : { 6.5f, 10.5f }) {   // two pairs of fletching
            const float x = along, y = along;
            arrow.startNewSubPath(pt(x + 2.6f, y - 2.6f));
            arrow.lineTo(pt(x - 1.5f, y - 1.5f));
            arrow.lineTo(pt(x - 2.6f, y + 2.6f));
        }
        const juce::PathStrokeType letterStroke(1.9f * k, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);
        const juce::PathStrokeType arrowStroke(1.4f * k, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);
        const auto shift = juce::AffineTransform::translation(0.5f * k, 0.8f * k);
        const auto turn = juce::AffineTransform::rotation(tilt);
        g.setColour(juce::Colour(0x55000000));   // a dark edge under the engraving
        g.strokePath(letter, letterStroke, shift);
        g.strokePath(arrow, arrowStroke, turn.followedBy(shift));
        g.setColour(juce::Colour(0xffe9dfae));
        g.strokePath(letter, letterStroke);
        g.strokePath(arrow, arrowStroke, turn);
    }
}

}  // namespace potlab::gui
