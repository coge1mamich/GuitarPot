#include "plugin/gui/GearOverlay.h"

#include "circuit/Parts.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/Help.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

// A chrome screw head with a gear stamped into it: it stands in for the screw at the pickguard's top right corner.
void GearButton::paintButton(juce::Graphics& g, bool isOver, bool isDown) {
    const auto disc = getLocalBounds().toFloat().reduced(1.0f);
    const auto c = disc.getCentre();
    g.setColour(juce::Colour(0x55000000));   // a soft drop shadow
    g.fillEllipse(disc.translated(0.0f, 1.0f));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfffbf8f0), disc.getX() + disc.getWidth() * 0.3f, disc.getY() + disc.getHeight() * 0.25f,
                                           juce::Colour(0xff7d786e), disc.getRight(), disc.getBottom(), true));
    g.fillEllipse(disc);
    g.setColour(isOver || isDown ? theme::accent : juce::Colour(0xaa000000));   // the rim lights up under the mouse
    g.drawEllipse(disc.reduced(0.5f), isOver || isDown ? 1.8f : 1.0f);

    const float outer = disc.getWidth() * 0.34f, inner = outer * 0.78f;
    juce::Path gear;
    gear.setUsingNonZeroWinding(false);
    gear.addStar(c, 8, inner, outer, 0.0f);
    gear.addEllipse(juce::Rectangle<float>(inner * 0.85f, inner * 0.85f).withCentre(c));   // the hole (even-odd)
    g.setColour(juce::Colour(isDown ? 0xff1d1a16 : 0xff3a3631));
    g.fillPath(gear, juce::AffineTransform::translation(0.0f, isDown ? 0.5f : 0.0f));
    g.setColour(juce::Colour(0x66ffffff));   // a highlight under the stamp
    g.strokePath(gear, juce::PathStrokeType(0.5f), juce::AffineTransform::translation(0.0f, 0.8f));
}

GearOverlay::GearOverlay(PotLabProcessor& p, std::function<void(int)> onStep, std::function<void()> onClose)
    : processor_(p), skinWatch_(*p.apvts.getParameter(ids::guitar), [this](float) { repaint(); }), settings_(p), history_(p) {
    skinWatch_.sendInitialUpdate();
    static constexpr const char* kTitles[kTabCount] { "Settings", "History", "Release notes", "Updates", "About" };
    for (int i = 0; i < kTabCount; ++i) {
        auto& b = tabButtons_[static_cast<std::size_t>(i)];
        b.setButtonText(kTitles[i]);
        static constexpr const char* kTabHelp[kTabCount] {
            "gear.tab.settings",
            "gear.tab.history",
            "gear.tab.notes",
            "gear.tab.updates",
            "gear.tab.about" };
        help::set(b, kTabHelp[i]);
        b.getProperties().set(PotLabLookAndFeel::kTabProperty, true);
        b.onClick = [this, i] { showTab(i); };
        addAndMakeVisible(b);
    }
    prev_.onClick = [onStep] { onStep(-1); };
    next_.onClick = [onStep] { onStep(+1); };
    close_.onClick = std::move(onClose);
    close_.setButtonText(juce::String::fromUTF8("\xe2\x9c\x95"));
    help::set(prev_, "gear.prev");
    help::set(next_, "gear.next");
    help::set(close_, "gear.close");
    for (auto* b : { &prev_, &next_, &close_ }) addAndMakeVisible(*b);
    addAndMakeVisible(settings_);
    addChildComponent(history_);
    addChildComponent(releaseNotes_);
    addChildComponent(updates_);
    addChildComponent(about_);
    showTab(0);
}

void GearOverlay::showTab(int index) {
    active_ = index;
    for (int i = 0; i < kTabCount; ++i) tabButtons_[static_cast<std::size_t>(i)].setToggleState(i == index, juce::dontSendNotification);
    settings_.setVisible(index == 0);
    history_.setVisible(index == 1);
    releaseNotes_.setVisible(index == 2);
    updates_.setVisible(index == 3);
    about_.setVisible(index == 4);
    repaint();
}

void GearOverlay::resized() {
    panel_ = getLocalBounds().reduced(56, 16);
    constexpr int tabW = 130;
    auto tabs = panel_.withWidth(tabW).reduced(0, 10).withTrimmedTop(34);
    for (auto& b : tabButtons_) b.setBounds(tabs.removeFromTop(30));
    const auto content = panel_.withTrimmedLeft(tabW + 1);
    close_.setBounds(content.getRight() - 34, content.getY() + 8, 26, 24);
    prev_.setBounds(content.getX() + 14, content.getY() + 8, 26, 24);
    next_.setBounds(content.getX() + 14 + 26 + 150, content.getY() + 8, 26, 24);
    const auto body = content.withTrimmedTop(40);
    settings_.setBounds(body);
    history_.setBounds(body);
    releaseNotes_.setBounds(body);
    updates_.setBounds(body);
    about_.setBounds(body);
}

void GearOverlay::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xd00b0907));
    g.setColour(juce::Colour(0xff1b1610));
    g.fillRoundedRectangle(panel_.toFloat(), 10.0f);
    g.setColour(theme::panelLine.brighter(0.2f));
    g.drawRoundedRectangle(panel_.toFloat().reduced(0.5f), 10.0f, 1.0f);
    g.fillRect(panel_.getX() + 130, panel_.getY() + 8, 1, panel_.getHeight() - 16);   // the tab column's divider

    const int guitar = guitarIndex(juce::roundToInt(processor_.apvts.getRawParameterValue(ids::guitar)->load()));
    const auto& skin = skinFor(static_cast<SkinId>(guitar));
    g.setColour(theme::text);
    g.setFont(PotLabLookAndFeel::sansFont(13.0f));
    g.drawText(skin.shortName != nullptr ? skin.shortName : skin.name, panel_.getX() + 131 + 14 + 26, panel_.getY() + 8, 150, 24, juce::Justification::centred, false);
    g.setColour(theme::dim);
    g.setFont(PotLabLookAndFeel::sansFont(10.5f));
    if (active_ == 0) g.drawText("settings for this guitar", panel_.getX() + 131 + 14 + 26 + 150 + 30, panel_.getY() + 8, 200, 24, juce::Justification::centredLeft, false);
}

}  // namespace potlab::gui
