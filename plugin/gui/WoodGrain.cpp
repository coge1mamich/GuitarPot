#include <cmath>

#include "plugin/gui/Theme.h"

namespace potlab::gui {

void paintWoodGrain(juce::Graphics& g, juce::Rectangle<float> area, uint32_t seed) {
    juce::Graphics::ScopedSaveState state(g);
    g.reduceClipRegion(area.toNearestInt());
    // The grain below is drawn running down a rectangle; swapping x and y lays it along the body instead.
    g.addTransform(juce::AffineTransform(0.0f, 1.0f, area.getX(), 1.0f, 0.0f, area.getY()));
    area = juce::Rectangle<float>(0.0f, 0.0f, area.getHeight(), area.getWidth());
    juce::Random rng(static_cast<juce::int64>(seed) * 2654435761LL + 17);

    const float h = area.getHeight();

    // Broad tonal bands (figure): wide, faint, slightly wavy.
    for (float x = area.getX() - 20.0f; x < area.getRight() + 20.0f; x += 18.0f + rng.nextFloat() * 50.0f) {
        const float width = 10.0f + rng.nextFloat() * 40.0f;
        const float amp = 3.0f + rng.nextFloat() * 8.0f, phase = rng.nextFloat() * 6.28f;
        const float freq = 0.6f + rng.nextFloat() * 1.4f;
        juce::Path p;
        for (int i = 0; i <= 20; ++i) {
            const float t = static_cast<float>(i) / 20.0f;
            const float px = x + amp * std::sin(phase + t * freq * 6.28f);
            if (i == 0) p.startNewSubPath(px, area.getY()); else p.lineTo(px, area.getY() + t * h);
        }
        const bool dark = rng.nextFloat() < 0.6f;
        g.setColour(dark ? juce::Colour::fromFloatRGBA(0.30f, 0.12f, 0.02f, 0.025f + rng.nextFloat() * 0.035f)
                         : juce::Colour::fromFloatRGBA(1.0f, 0.93f, 0.62f, 0.012f + rng.nextFloat() * 0.02f));
        g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved));
    }

    // Fine grain lines running the length of the body, with a gentle wander.
    for (float x = area.getX() - 8.0f; x < area.getRight() + 8.0f; x += 1.5f + rng.nextFloat() * 4.5f) {
        const float amp = 1.0f + rng.nextFloat() * 5.0f, phase = rng.nextFloat() * 6.28f;
        const float freq = 0.5f + rng.nextFloat() * 2.5f;
        const float y0 = area.getY() + (rng.nextFloat() < 0.3f ? rng.nextFloat() * h * 0.5f : 0.0f);
        const float y1 = area.getBottom() - (rng.nextFloat() < 0.3f ? rng.nextFloat() * h * 0.5f : 0.0f);
        juce::Path p;
        const int n = 24;
        for (int i = 0; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            const float px = x + amp * std::sin(phase + t * freq * 6.28f) + (t - 0.5f) * 5.0f;
            if (i == 0) p.startNewSubPath(px, y0); else p.lineTo(px, y0 + t * (y1 - y0));
        }
        const float a = rng.nextFloat();
        if (a < 0.72f)
            g.setColour(juce::Colour::fromFloatRGBA(0.24f, 0.10f, 0.02f, 0.04f + a * 0.10f));
        else
            g.setColour(juce::Colour::fromFloatRGBA(1.0f, 0.95f, 0.70f, 0.02f + (a - 0.72f) * 0.08f));
        g.strokePath(p, juce::PathStrokeType(0.5f + rng.nextFloat() * 1.1f));
    }

    // Pores: tiny short dashes.
    g.setColour(juce::Colour::fromFloatRGBA(0.24f, 0.10f, 0.02f, 0.10f));
    for (int i = 0; i < 700; ++i) {
        const float px = area.getX() + rng.nextFloat() * area.getWidth();
        const float py = area.getY() + rng.nextFloat() * h;
        g.drawLine(px, py, px + 0.4f, py + 2.0f + rng.nextFloat() * 5.0f, 0.6f);
    }
}

void paintFlame(juce::Graphics& g, juce::Rectangle<float> area, uint32_t seed, float strength) {
    juce::Graphics::ScopedSaveState state(g);
    g.reduceClipRegion(area.toNearestInt());
    juce::Random rng(static_cast<juce::int64>(seed) * 2246822519LL + 11);

    const float w = area.getWidth(), h = area.getHeight();
    const float skew = 0.22f * h;   // the figure leans a little, as it does across a carved top
    for (float x = area.getX() - skew; x < area.getRight() + 20.0f; x += 4.0f + rng.nextFloat() * 9.0f) {
        const float amp = 3.0f + rng.nextFloat() * 9.0f, phase = rng.nextFloat() * 6.28f;
        const float freq = 1.0f + rng.nextFloat() * 2.6f, width = 1.6f + rng.nextFloat() * 4.4f;
        juce::Path p;
        constexpr int n = 28;
        for (int i = 0; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            const float px = x + t * skew + amp * std::sin(phase + t * freq * 6.28f);
            if (i == 0) p.startNewSubPath(px, area.getY()); else p.lineTo(px, area.getY() + t * h);
        }
        const bool light = rng.nextFloat() < 0.5f;
        const float a = (0.08f + rng.nextFloat() * 0.14f) * strength;
        g.setColour(light ? juce::Colour::fromFloatRGBA(1.0f, 0.88f, 0.45f, a) : juce::Colour::fromFloatRGBA(0.42f, 0.13f, 0.03f, a));
        g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    juce::ignoreUnused(w);
}

}  // namespace potlab::gui
