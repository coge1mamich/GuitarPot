#include "plugin/gui/TeleKnob.h"

#include <cmath>

#include "plugin/gui/Oblique.h"
#include "plugin/gui/PotLabLookAndFeel.h"

namespace potlab::gui {

namespace {
constexpr float kElevationDegrees = 66.0f;   // as the strat knob
constexpr int kKnurlLines = 20;              // per direction around the barrel
}  // namespace

void paintTeleKnob(juce::Graphics& g, juce::Rectangle<float> box, float angle) {
    constexpr float pi = juce::MathConstants<float>::pi;
    const float k = box.getWidth() / PotLabLookAndFeel::kKnobDiameter;   // 1.0 at the base size
    const float R = 25.0f * k, height = 31.0f * k;
    const float zKnurl = 19.0f * k, tooth = 1.8f * k;   // the knurl reaches zKnurl, its teeth bite `tooth` above it
    const float rScale = 43.0f * k;                      // the printed scale on the plate, around the knob
    const float pitch = 2.0f * pi / kKnurlLines;

    Oblique v(kElevationDegrees, { box.getCentreX(), 0.0f });
    v.o.y = box.getBottom() - 5.0f * k - R * v.sinE;   // the axis on the guard, above the bottom margin
    const float sinE = v.sinE, cosE = v.cosE;
    const auto o = v.o;
    auto polar = Oblique::polar;

    {   // Printed scale on the plate: tick and numeral 0-10 from 7:30 round the top to 4:30, as the pointer sweeps.
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(0.0f));
        g.setFont(PotLabLookAndFeel::sansFont(8.0f * k).withExtraKerningFactor(0.04f));
        for (int n = 0; n <= 10; ++n) {
            const float a = juce::degreesToRadians(-135.0f + 27.0f * static_cast<float>(n));
            const auto tickIn = polar(rScale - 7.0f * k, a), tickOut = polar(rScale - 4.0f * k, a), text = polar(rScale, a);
            g.setColour(juce::Colour(0xff4a5058));
            g.drawLine({ tickIn, tickOut }, 1.0f * k);
            g.setColour(juce::Colour(0xff252a30));
            g.drawText(juce::String(n), juce::Rectangle<float>(14.0f * k, 9.0f * k).withCentre(text),
                       juce::Justification::centred, false);
        }
    }

    {   // Cast shadow of the footprint.
        juce::Path foot;
        foot.addEllipse(juce::Rectangle<float>(2.0f * R, 2.0f * R * sinE).withCentre(o));
        juce::DropShadow(juce::Colour(0xbb000000), juce::roundToInt(8 * k), { 0, juce::roundToInt(3 * k) })
            .drawForPath(g, foot);
    }

    // The front half of a band of the barrel: `upper(a)` and `lower(a)` give its edge heights at angle a.
    constexpr int kFront = 72;
    auto band = [&](auto upper, auto lower) {
        juce::Path p;
        for (int i = 0; i <= kFront; ++i) {
            const float a = pi * 0.5f + pi * static_cast<float>(i) / kFront;
            const auto pt = v.project(polar(R, a), upper(a));
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        for (int i = kFront; i >= 0; --i) {
            const float a = pi * 0.5f + pi * static_cast<float>(i) / kFront;
            p.lineTo(v.project(polar(R, a), lower(a)));
        }
        p.closeSubPath();
        return p;
    };
    // Teeth: a triangle wave in angle, turning with the knob.
    auto toothAt = [&](float a) {
        const float phase = std::fmod((a - angle) / pitch, 1.0f);
        const float f = phase < 0.0f ? phase + 1.0f : phase;
        return tooth * (1.0f - std::abs(2.0f * f - 1.0f));
    };

    // Knurled lower barrel: satin nickel with a field of pyramids.
    const auto knurl = band([&](float) { return zKnurl + tooth; }, [](float) { return 0.0f; });
    juce::ColourGradient satin(juce::Colour(0xff6f6b63), o.x - R, 0.0f, juce::Colour(0xff6a665e), o.x + R, 0.0f, false);
    satin.addColour(0.18, juce::Colour(0xffcdc8be));
    satin.addColour(0.36, juce::Colour(0xfff1eee6));
    satin.addColour(0.60, juce::Colour(0xffa6a195));
    satin.addColour(0.82, juce::Colour(0xffd4d0c6));
    g.setGradientFill(satin);
    g.fillPath(knurl);
    {
        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(knurl);
        const float twist = pitch / (4.0f * k);   // one pitch of shift per 4 px of height: square-ish pyramids
        auto helix = [&](float a0, float sign, juce::Colour colour, float width, float dy) {
            juce::Path p;
            bool pen = false;
            for (int j = 0; j <= 8; ++j) {
                const float z = (zKnurl + tooth) * static_cast<float>(j) / 8.0f, a = a0 + sign * twist * z;
                if (std::cos(a) >= 0.0f) { pen = false; continue; }   // on the far side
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
                helix(a0, sign, juce::Colour(0x8a3a352c), 0.9f, 0.0f);
                helix(a0, sign, juce::Colour(0xb0ffffff), 0.7f, -0.8f);
            }
    }

    // Polished upper barrel: mirror chrome that reflects a dark horizon band, with the teeth cut into its lower edge.
    const auto mirror = band([&](float) { return height; }, [&](float a) { return zKnurl + toothAt(a); });
    juce::ColourGradient chrome(juce::Colour(0xff737b84), o.x - R, 0.0f, juce::Colour(0xff69717a), o.x + R, 0.0f, false);
    chrome.addColour(0.14, juce::Colour(0xffd9dee3));
    chrome.addColour(0.32, juce::Colour(0xffffffff));
    chrome.addColour(0.58, juce::Colour(0xffb4bcc4));
    chrome.addColour(0.84, juce::Colour(0xffe3e7eb));
    g.setGradientFill(chrome);
    g.fillPath(mirror);
    {
        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(mirror);
        const float yTop = o.y + R * sinE - height * cosE, yBottom = o.y + R * sinE - zKnurl * cosE;
        juce::ColourGradient horizon(juce::Colour(0x00ffffff), 0.0f, yTop, juce::Colour(0x59ffffff), 0.0f, yBottom, false);
        horizon.addColour(0.28, juce::Colour(0x90424c58));
        horizon.addColour(0.62, juce::Colour(0x70505b67));
        g.setGradientFill(horizon);
        g.fillPath(mirror);
    }
    {   // The small dark dimple, opposite the pointer.
        const float a = angle + pi;
        if (std::cos(a) < 0.0f) {
            const auto p = v.project(polar(R, a), zKnurl + 0.45f * (height - zKnurl));
            const float squash = std::sqrt(juce::jmax(0.0f, -std::cos(a)));   // narrows towards the edge
            g.setColour(juce::Colour(0xff2a3038));
            g.fillEllipse(juce::Rectangle<float>(2.0f * k * squash, 1.6f * k).withCentre(p));
        }
    }
    g.setColour(juce::Colour(0x55000000));
    g.strokePath(knurl, juce::PathStrokeType(0.7f));

    // Domed top: a bright disc, a soft shoulder and the small dark dot that points at the value.
    const auto dome = v.circleAt(R, height);
    const juce::Point<float> domeCentre(o.x, o.y - height * cosE);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffffff), domeCentre.x - 0.35f * R,
                                           domeCentre.y - 0.3f * R * sinE, juce::Colour(0xffb6bdc4),
                                           domeCentre.x + 1.0f * R, domeCentre.y + 0.9f * R * sinE, true));
    g.fillPath(dome);
    g.setColour(juce::Colour(0x66ffffff));
    g.strokePath(v.circleAt(R * 0.84f, height), juce::PathStrokeType(0.8f));
    g.setColour(juce::Colour(0xff8b929a));
    g.strokePath(dome, juce::PathStrokeType(0.8f));

    {
        juce::Graphics::ScopedSaveState state(g);
        g.addTransform(v.planeAt(height));
        g.addTransform(juce::AffineTransform::rotation(angle));
        // A small round dot, as printed on the dome.
        const juce::Point<float> c(0.0f, -0.76f * R);
        const float r = 0.115f * R;
        g.setColour(juce::Colour(0x99ffffff));   // a light rim a hair below the dot reads as a shallow inset
        g.fillEllipse(juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre({ c.x, c.y + 0.5f * k }));
        g.setColour(juce::Colour(0xffa9afb6));
        g.fillEllipse(juce::Rectangle<float>(2.0f * r, 2.0f * r).withCentre(c));
    }
}

}  // namespace potlab::gui
