#include "plugin/ParamHistory.h"

#include <cmath>

namespace potlab {

ParamHistory::ParamHistory(juce::AudioProcessorValueTreeState& apvts, ABState& ab, SkinSettings& skin)
    : apvts_(apvts), ab_(ab), skin_(skin) {
    gestures_.resize(static_cast<std::size_t>(apvts_.processor.getParameters().size()));
    for (const char* id : kAllParamIds)
        if (auto* p = apvts_.getParameter(id)) p->addListener(this);
}

ParamHistory::~ParamHistory() {
    for (const char* id : kAllParamIds)
        if (auto* p = apvts_.getParameter(id)) p->removeListener(this);
}

void ParamHistory::parameterGestureChanged(int index, bool starting) {
    if (!juce::MessageManager::existsAndIsCurrentThread()) return;
    if (index < 0 || index >= static_cast<int>(gestures_.size())) return;
    auto& g = gestures_[static_cast<std::size_t>(index)];
    auto* p = apvts_.processor.getParameters()[index];
    if (starting) {
        g.open = true;
        g.suppressed = HistorySuppress::active();
        g.before = p->getValue();
        return;
    }
    if (!g.open) return;
    g.open = false;
    if (g.suppressed || HistorySuppress::active()) return;
    const float after = p->getValue();
    if (std::abs(after - g.before) < 1.0e-6f) return;

    Entry e;
    e.kind = Entry::Kind::param;
    e.paramIndex = index;
    e.before = g.before;
    e.after = after;
    e.what = p->getName(40);
    e.from = p->getText(g.before, 24);
    e.to = p->getText(after, 24);
    push(std::move(e));
}

void ParamHistory::push(Entry e) {
    e.timeMs = juce::Time::currentTimeMillis();
    entries_.resize(static_cast<std::size_t>(cursor_));   // a new step drops whatever could have been redone
    entries_.push_back(std::move(e));
    if (size() > kMaxEntries) entries_.erase(entries_.begin());
    cursor_ = size();
    ++version_;
    if (onChanged) onChanged();
}

void ParamHistory::setNormalised(int paramIndex, float value) {
    auto* p = apvts_.processor.getParameters()[paramIndex];
    p->beginChangeGesture();
    p->setValueNotifyingHost(value);
    p->endChangeGesture();
}

void ParamHistory::apply(const Entry& e, bool forward) {
    const HistorySuppress quiet;
    switch (e.kind) {
        case Entry::Kind::param: setNormalised(e.paramIndex, forward ? e.after : e.before); break;
        case Entry::Kind::skinReset: skin_.restoreSets(forward ? e.skinAfter : e.skinBefore); break;
        case Entry::Kind::abSwitch: ab_.switchTo(forward ? e.abTo : e.abFrom); break;
        case Entry::Kind::wall: break;
    }
}

void ParamHistory::undo() {
    if (!canUndo()) return;
    apply(entries_[static_cast<std::size_t>(--cursor_)], false);
    ++version_;
    if (onChanged) onChanged();
}

void ParamHistory::redo() {
    if (!canRedo()) return;
    apply(entries_[static_cast<std::size_t>(cursor_++)], true);
    ++version_;
    if (onChanged) onChanged();
}

void ParamHistory::goTo(int newCursor) {
    newCursor = juce::jlimit(0, size(), newCursor);
    while (cursor_ > newCursor && canUndo()) undo();
    while (cursor_ < newCursor && canRedo()) redo();
}

void ParamHistory::recordAB(ABState::Slot from, ABState::Slot to) {
    if (from == to) return;
    Entry e;
    e.kind = Entry::Kind::abSwitch;
    e.what = "A/B";
    e.from = from == ABState::Slot::A ? "A" : "B";
    e.to = to == ABState::Slot::A ? "A" : "B";
    e.abFrom = from;
    e.abTo = to;
    push(std::move(e));
}

void ParamHistory::recordSkinReset(const SkinSettings::Snapshot& before, const SkinSettings::Snapshot& after, const juce::String& label) {
    if (before == after) return;   // nothing changed, nothing to undo
    Entry e;
    e.kind = Entry::Kind::skinReset;
    e.what = label;
    e.skinBefore = before;
    e.skinAfter = after;
    push(std::move(e));
}

void ParamHistory::wall(const juce::String& text) {
    entries_.clear();
    cursor_ = 0;
    Entry e;
    e.kind = Entry::Kind::wall;
    e.what = text;
    push(std::move(e));
}

}  // namespace potlab
