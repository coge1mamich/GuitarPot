#pragma once

// Hover help. The texts live in plugin/help/help.csv (key, place, ja, en, zh), embedded into the plugin at build time, so a
// translation is a column in a spreadsheet. A component carries the *key* of its text in a property (help::set); the
// tooltip window below looks the key up in the current language when the mouse rests on the component or on a parent of it,
// so a row or a strip can describe everything inside it.

#include <string_view>

#include <juce_gui_basics/juce_gui_basics.h>

namespace potlab::gui::help {

inline constexpr const char* kProperty = "potlabHelp";

// The text for `key` in the current language; the Japanese text if that language has none; empty if the key is unknown.
juce::String text(const juce::String& key);

// "ja" (the default), "en" or "zh": a column of the table. An unknown code falls back to Japanese.
void setLanguage(const juce::String& code);

// Every key of the table (the tests check that the code only uses keys that exist).
juce::StringArray allKeys();

// The key of the help for a parameter-backed control on the gear screen (nullptr if the id has none).
const char* forParam(std::string_view id);

inline void set(juce::Component& c, const char* key) { c.getProperties().set(kProperty, juce::String(key)); }

// The help for `c` or its nearest parent that has one; empty if there is none.
inline juce::String find(const juce::Component* c) {
    for (; c != nullptr; c = c->getParentComponent())
        if (const auto* v = c->getProperties().getVarPointer(kProperty))
            if (const auto t = text(v->toString()); t.isNotEmpty()) return t;
    return {};
}

// The tooltip window: JUCE's, but it shows the help text (and falls back to a component's own tooltip).
class TooltipWindow : public juce::TooltipWindow {
public:
    explicit TooltipWindow(juce::Component* parent, int delayMs = 600) : juce::TooltipWindow(parent, delayMs) {}

protected:
    juce::String getTipFor(juce::Component& c) override {
        if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() || c.isCurrentlyBlockedByAnotherModalComponent()) return {};
        const auto t = find(&c);
        return t.isNotEmpty() ? t : juce::TooltipWindow::getTipFor(c);
    }
};

}  // namespace potlab::gui::help
