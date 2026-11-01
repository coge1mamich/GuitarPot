#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/gui/IoStrip.h"

using potlab::gui::meterFraction;
using Catch::Approx;

TEST_CASE("meterFraction maps -48..0 dBFS linearly with 0 VU at 0.625", "[meter]") {
    CHECK(meterFraction(-18.0f) == Approx(0.625f));
    CHECK(meterFraction(0.0f) == 1.0f);
    CHECK(meterFraction(-60.0f) == 0.0f);
    CHECK(meterFraction(3.0f) == 1.0f);
    CHECK(meterFraction(-48.0f) == 0.0f);
    CHECK(meterFraction(-33.0f) == Approx(0.3125f));
}

TEST_CASE("IoStrip readout text", "[meter]") {
    CHECK(potlab::gui::formatPeakText(-9.4f) == juce::String(juce::CharPointer_UTF8("pk \xe2\x88\x92" "9.4")));
    CHECK(potlab::gui::formatPeakText(-130.0f) == juce::String(juce::CharPointer_UTF8("pk \xe2\x88\x92" "inf")));
    CHECK(potlab::gui::formatGainText(0.0f) == "0.0 dB");
    CHECK(potlab::gui::formatGainText(2.5f) == "+2.5 dB");
    CHECK(potlab::gui::formatGainText(-3.0f) == juce::String(juce::CharPointer_UTF8("\xe2\x88\x92" "3.0 dB")));
}
