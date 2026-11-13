#include "plugin/gui/Tortoise.h"

namespace potlab::gui {

namespace {
// A soft, elongated blotch: a radial gradient stretched and rotated.
void blotch(juce::Graphics& g, juce::Point<float> c, float rx, float ry, float angle, juce::Colour centre) {
    juce::ColourGradient grad(centre, c, centre.withAlpha(0.0f), c.translated(rx, 0.0f), true);
    grad.addColour(0.55, centre.withMultipliedAlpha(0.7f));
    const auto t = juce::AffineTransform::scale(1.0f, ry / rx, c.x, c.y).rotated(angle, c.x, c.y);
    g.setFillType(juce::FillType(grad).transformed(t));
    g.fillEllipse(c.x - rx, c.y - rx, rx * 2.0f, rx * 2.0f);   // rx >= ry: the circle covers the stretched gradient
}
}  // namespace

void paintTortoiseshell(juce::Graphics& g, const juce::Path& shape, juce::Rectangle<float> area, uint32_t seed) {
    juce::Graphics::ScopedSaveState state(g);
    g.reduceClipRegion(shape);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff8a2a16), area.getTopLeft(), juce::Colour(0xff571710),
                                           area.getBottomRight(), false));
    g.fillRect(area);

    juce::Random rng(static_cast<juce::int64>(seed));
    auto at = [&] { return juce::Point<float>(area.getX() + rng.nextFloat() * area.getWidth(),
                                              area.getY() + rng.nextFloat() * area.getHeight()); };
    for (int i = 0; i < 26; ++i)   // dark brown mottling
        blotch(g, at(), 22.0f + rng.nextFloat() * 40.0f, 8.0f + rng.nextFloat() * 18.0f,
               rng.nextFloat() * juce::MathConstants<float>::pi, juce::Colour(0xff2a0b06).withAlpha(0.35f + rng.nextFloat() * 0.35f));
    for (int i = 0; i < 34; ++i)   // orange-red translucent flecks
        blotch(g, at(), 8.0f + rng.nextFloat() * 22.0f, 4.0f + rng.nextFloat() * 9.0f,
               rng.nextFloat() * juce::MathConstants<float>::pi, juce::Colour(0xffd8601e).withAlpha(0.22f + rng.nextFloat() * 0.25f));
    for (int i = 0; i < 18; ++i)   // a few light amber highlights
        blotch(g, at(), 5.0f + rng.nextFloat() * 10.0f, 3.0f + rng.nextFloat() * 5.0f,
               rng.nextFloat() * juce::MathConstants<float>::pi, juce::Colour(0xffeaa24a).withAlpha(0.18f + rng.nextFloat() * 0.15f));
    // Depth: the guard darkens toward its edge.
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x00000000), area.getCentre(), juce::Colour(0x55200804),
                                           area.getTopLeft(), true));
    g.fillRect(area);
}

}  // namespace potlab::gui
