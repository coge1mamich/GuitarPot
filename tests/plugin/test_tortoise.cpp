#include <catch2/catch_test_macros.hpp>

#include "plugin/gui/Tortoise.h"

namespace {
juce::Image paint(uint32_t seed) {
    juce::Image img(juce::Image::ARGB, 198, 424, true);
    juce::Graphics g(img);
    juce::Path p;
    p.addRoundedRectangle(0.0f, 0.0f, 198.0f, 424.0f, 20.0f);
    potlab::gui::paintTortoiseshell(g, p, { 0.0f, 0.0f, 198.0f, 424.0f }, seed);
    return img;
}
bool same(const juce::Image& a, const juce::Image& b) {
    for (int y = 0; y < a.getHeight(); ++y)
        for (int x = 0; x < a.getWidth(); ++x)
            if (a.getPixelAt(x, y) != b.getPixelAt(x, y)) return false;
    return true;
}
}  // namespace

TEST_CASE("tortoiseshell is deterministic and red", "[tortoise]") {
    juce::ScopedJuceInitialiser_GUI juce;
    const auto a = paint(1), b = paint(1), c = paint(2);
    CHECK(same(a, b));
    CHECK_FALSE(same(a, c));
    double r = 0, gr = 0, bl = 0;
    for (int y = 100; y < 300; ++y)
        for (int x = 40; x < 160; ++x) {
            const auto px = a.getPixelAt(x, y);
            r += px.getRed(); gr += px.getGreen(); bl += px.getBlue();
        }
    CHECK(r > gr);
    CHECK(r > bl);
}
