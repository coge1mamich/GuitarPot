#include "plugin/gui/GearOverlay.h"

#include "circuit/Parts.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

namespace potlab::gui {

void GearButton::paintButton(juce::Graphics& g, bool isOver, bool isDown) {
    const auto b = getLocalBounds().toFloat().reduced(2.0f);
    const auto c = b.getCentre();
    const float outer = b.getWidth() * 0.5f, inner = outer * 0.74f;
    juce::Path gear;
    gear.setUsingNonZeroWinding(false);
    gear.addStar(c, 8, inner, outer, 0.0f);
    gear.addEllipse(juce::Rectangle<float>(inner * 0.8f, inner * 0.8f).withCentre(c));   // the hole (even-odd)
    gear.addEllipse(juce::Rectangle<float>(inner * 1.7f, inner * 1.7f).withCentre(c));   // the body, over the star's valleys
    const auto* laf = dynamic_cast<PotLabLookAndFeel*>(&getLookAndFeel());
    const juce::Colour ink = laf != nullptr ? laf->skin().headerInk() : theme::accent;
    g.setColour(ink.withAlpha(isDown ? 1.0f : isOver ? 0.95f : 0.7f));
    g.fillPath(gear);
}

GearOverlay::GearOverlay(PotLabProcessor& p, std::function<void(int)> onStep, std::function<void()> onClose)
    : processor_(p), skinWatch_(*p.apvts.getParameter(ids::guitar), [this](float) { repaint(); }), settings_(p) {
    skinWatch_.sendInitialUpdate();
    static constexpr const char* kTitles[kTabCount] { "Settings", "Release notes", "Updates", "About" };
    for (int i = 0; i < kTabCount; ++i) {
        auto& b = tabButtons_[static_cast<std::size_t>(i)];
        b.setButtonText(kTitles[i]);
        b.getProperties().set(PotLabLookAndFeel::kTabProperty, true);
        b.onClick = [this, i] { showTab(i); };
        addAndMakeVisible(b);
    }
    prev_.onClick = [onStep] { onStep(-1); };
    next_.onClick = [onStep] { onStep(+1); };
    close_.onClick = std::move(onClose);
    close_.setButtonText(juce::String::fromUTF8("\xe2\x9c\x95"));
    for (auto* b : { &prev_, &next_, &close_ }) addAndMakeVisible(*b);
    addAndMakeVisible(settings_);
    comingSoon_.setText("Coming soon", juce::dontSendNotification);
    comingSoon_.setJustificationType(juce::Justification::centred);
    comingSoon_.setColour(juce::Label::textColourId, theme::dim);
    comingSoon_.setFont(PotLabLookAndFeel::sansFont(12.0f));
    addChildComponent(comingSoon_);
    showTab(0);
}

void GearOverlay::showTab(int index) {
    active_ = index;
    for (int i = 0; i < kTabCount; ++i) tabButtons_[static_cast<std::size_t>(i)].setToggleState(i == index, juce::dontSendNotification);
    settings_.setVisible(index == 0);
    comingSoon_.setVisible(index != 0);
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
    comingSoon_.setBounds(body);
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
