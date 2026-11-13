#pragma once

// GuitarPot colours. `theme` holds what every skin shares (panels, text, accent); a `Skin` holds what
// changes per guitar: body finish, pickguard, caption ink and knob style.
// The LP Special skin started as the "TV yellow" finish of docs/mockups/gui-c-junior.html (J1).

#include <cstdint>

#include <juce_graphics/juce_graphics.h>

namespace potlab::gui {

namespace theme {
inline const juce::Colour knobNumbers { 0xffefe2c0 };   // cream
inline const juce::Colour accent { 0xfff0c35a };
inline const juce::Colour panel = juce::Colour::fromFloatRGBA(12 / 255.0f, 7 / 255.0f, 3 / 255.0f, 0.88f);
inline const juce::Colour panelLine { 0xff3c2a1a };
inline const juce::Colour dim { 0xffa8916c };
inline const juce::Colour text { 0xffe8dcc4 };
inline const juce::Colour ioStrip = juce::Colour::fromFloatRGBA(15 / 255.0f, 8 / 255.0f, 3 / 255.0f, 0.72f);
inline const juce::Colour ioText { 0xffd9c7a4 };
}  // namespace theme

constexpr int kBaseWidth = 900, kBaseHeight = 440;   // resize 75-200 %, fixed aspect

// The knobs and the pickup selector are drawn at their design sizes (an 82 px knob) and laid out this much larger.
constexpr float kControlScale = 1.25f;

enum class KnobStyle { juniorKnurled, stratHat, teleBarrel, lpSpeed, lpTopHat, gretschG };

// The pickup selector: a cream tip sliding in a slot, a Telecaster lever switch with a black rectangular
// tip, a Les Paul toggle on a lettered plate, or a Gretsch mini toggle with an ivory tip on a nickel nut.
enum class SelectorStyle { slideTip, lever, toggle, miniToggle };

// What the controls sit on: the pickguard, a control plate on the body (a shorter, rounder panel whose
// header row sits lower), or nothing: the controls are mounted straight into the body.
enum class Surface { pickguard, controlPlate, bare };

enum class SkinId { lpSpecialTvYellow = 0, stratSunburst, teleRed, lpHoneyBurst, tennesseanDarkCherry, jazzmasterSunburst, count };   // appended: saved ids stay valid
constexpr int kNumSkins = static_cast<int>(SkinId::count);

struct Skin {
    const char* name;

    // Body finish: a 170 degree linear gradient, or a radial sunburst centred on the pickguard.
    // bodyColour[0] is at 0, bodyColour[bodyCount - 1] at 1, the rest at bodyPos[i].
    bool bodyRadial;
    int bodyCount;
    juce::Colour bodyColour[4];
    float bodyPos[4];
    float grainStrength;   // 0..1, scales the wood grain overlay
    float flame;           // 0..1, strength of the flamed-maple figure across the body (0 = none)

    Surface surface;
    int headerY;           // top of the brand / skin-name row, in base coordinates
    juce::Colour guardTop, guardBottom, guardEdge;   // the surface fill and its rim (also the selector slot's rim)
    juce::Colour ink;      // captions and position numbers on the guard
    juce::Colour brand;    // the "GuitarPot" mark
    juce::Colour markOn;   // active position number
    juce::Colour selectorTipTop, selectorTipBottom;

    KnobStyle knob;
    SelectorStyle selector;
    bool vintageToggle;    // toggle switch: cream plate with orange lettering and an amber tip, instead of black
    juce::Colour binding;  // cream binding round the body's edge (transparent = none)
    const char* shortName = nullptr;   // the guitar alone, without the finish: what the skin switcher shows
    bool tortoiseGuard = false;        // the pickguard is red tortoiseshell instead of the plain gradient
    bool toggleLettering = true;       // toggle: the round lettered plate (RHYTHM / TREBLE); off: no plate, labels NECK / BOTH / BRIDGE

    // The brand / skin-name row. On a control plate it sits on the body above the plate, in cream, so it stays
    // where it is on the other skins (and clear of the pickup selector, which reaches up into the plate's header).
    juce::Colour headerInk() const { return surface == Surface::controlPlate ? theme::knobNumbers : ink; }
    juce::Colour headerBrand() const { return surface == Surface::controlPlate ? theme::knobNumbers : brand; }
};

inline const Skin& skinFor(SkinId id) {
    static const Skin skins[kNumSkins] = {
        { "LP Special TV Yellow",
          false, 3,
          { juce::Colour(0xffeed97c), juce::Colour(0xffe0c85e), juce::Colour(0xffc7ac45), juce::Colour() },
          { 0.0f, 0.45f, 1.0f, 1.0f },
          1.0f,
          0.0f,
          Surface::bare, 26,
          juce::Colour(0xff1d1b1a), juce::Colour(0xff0b0a0a), juce::Colour(0xff3a3633),
          juce::Colour(0xff4a3a14), juce::Colour(0xff3d2f10), juce::Colour(0xffa8321a),
          juce::Colour(0xfff3e8cc), juce::Colour(0xffcdb98a),
          KnobStyle::lpSpeed, SelectorStyle::toggle, false, juce::Colours::transparentBlack, "LP Special" },
        { "Strat Sunburst",
          true, 4,
          { juce::Colour(0xfff0c63f), juce::Colour(0xffdd9526), juce::Colour(0xffa8431a), juce::Colour(0xff2a0d06) },
          { 0.0f, 0.28f, 0.6f, 1.0f },
          0.35f,
          0.0f,
          Surface::pickguard, 26,
          juce::Colour(0xfff5f2e9), juce::Colour(0xffe4dfce), juce::Colour(0xffd8d2bf),
          juce::Colour(0xff5b5444), juce::Colour(0xff4a4538), juce::Colour(0xffb3401f),
          juce::Colour(0xfff3e8cc), juce::Colour(0xffcdb98a),
          KnobStyle::stratHat, SelectorStyle::slideTip, false, juce::Colours::transparentBlack, "Stratocaster" },
        { "Tele Red",
          true, 4,
          { juce::Colour(0xffd9482f), juce::Colour(0xffc43425), juce::Colour(0xff9d2418), juce::Colour(0xff5e100a) },
          { 0.0f, 0.5f, 0.8f, 1.0f },
          0.25f,
          0.0f,
          Surface::controlPlate, 26,
          juce::Colour(0xffd7d8d6), juce::Colour(0xff9c9e9c), juce::Colour(0xffe0e1df),
          juce::Colour(0xff3a4047), juce::Colour(0xff2f343a), juce::Colour(0xffa8321a),
          juce::Colour(0xfff3e8cc), juce::Colour(0xffcdb98a),
          KnobStyle::teleBarrel, SelectorStyle::lever, false, juce::Colours::transparentBlack, "Telecaster" },
        { "LP Honey Burst",
          true, 4,
          { juce::Colour(0xfff0b840), juce::Colour(0xffdd9a2e), juce::Colour(0xffb4481a), juce::Colour(0xff4a170a) },
          { 0.0f, 0.36f, 0.66f, 1.0f },
          0.55f,
          1.0f,
          Surface::bare, 26,
          juce::Colour(0xff1d1b1a), juce::Colour(0xff0b0a0a), juce::Colour(0xff3a3633),
          juce::Colour(0xff2f1a08), juce::Colour(0xff2a1606), juce::Colour(0xff8c2410),
          juce::Colour(0xfff3e8cc), juce::Colour(0xffcdb98a),
          KnobStyle::lpTopHat, SelectorStyle::toggle, true, juce::Colours::transparentBlack, "LP Standard" },
        { "Tennessean Dark Cherry",
          true, 4,
          { juce::Colour(0xff7e2a16), juce::Colour(0xff651f10), juce::Colour(0xff3f130a), juce::Colour(0xff1d0805) },
          { 0.0f, 0.4f, 0.74f, 1.0f },
          1.0f,
          0.0f,
          Surface::bare, 26,
          juce::Colour(0xff1d1b1a), juce::Colour(0xff0b0a0a), juce::Colour(0xff3a3633),
          juce::Colour(0xffe6d6ac), juce::Colour(0xffefe2bd), juce::Colour(0xffffcf6a),
          juce::Colour(0xfff3e8cc), juce::Colour(0xffcdb98a),
          KnobStyle::gretschG, SelectorStyle::miniToggle, false, juce::Colour(0xffefe6c8), "Tennessean" },
        { "Jazzmaster Sunburst",
          true, 4,
          { juce::Colour(0xfff0c63f), juce::Colour(0xffdd9526), juce::Colour(0xffa8431a), juce::Colour(0xff2a0d06) },
          { 0.0f, 0.28f, 0.6f, 1.0f },
          0.35f,
          0.0f,
          Surface::pickguard, 26,
          juce::Colour(0xff7a2214), juce::Colour(0xff4a130a), juce::Colour(0xffe9dcb4),
          juce::Colour(0xfff3e8cc), juce::Colour(0xffefe2bd), juce::Colour(0xffffcf6a),
          juce::Colour(0xfff3e8cc), juce::Colour(0xffcdb98a),
          KnobStyle::stratHat, SelectorStyle::toggle, false, juce::Colours::transparentBlack, "Jazzmaster", true, false },
    };
    return skins[static_cast<int>(id)];
}

// Procedural, deterministic wood grain over `area`, running left to right (same seed -> same pixels).
void paintWoodGrain(juce::Graphics&, juce::Rectangle<float> area, uint32_t seed);

// Flamed-maple "tiger stripes": wavy light and dark bands running across the body (same seed -> same pixels).
void paintFlame(juce::Graphics&, juce::Rectangle<float> area, uint32_t seed, float strength);

}  // namespace potlab::gui
