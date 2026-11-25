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

int ParamHistory::size() const {
    const juce::ScopedLock guard(lock_);
    return static_cast<int>(entries_.size());
}

int ParamHistory::version() const {
    const juce::ScopedLock guard(lock_);
    return version_;
}

int ParamHistory::cursor() const {
    const juce::ScopedLock guard(lock_);
    return cursor_;
}

bool ParamHistory::canUndo() const {
    const juce::ScopedLock guard(lock_);
    return cursor_ > 0 && entries_[static_cast<std::size_t>(cursor_ - 1)].kind != Entry::Kind::wall;
}

bool ParamHistory::canRedo() const {
    const juce::ScopedLock guard(lock_);
    return cursor_ < static_cast<int>(entries_.size());
}

bool ParamHistory::copyRow(int index, RowSnapshot& out) const {
    const juce::ScopedLock guard(lock_);
    if (index < 0 || index >= static_cast<int>(entries_.size())) return false;
    out.entry = entries_[static_cast<std::size_t>(index)];
    out.cursor = cursor_;
    return true;
}

void ParamHistory::push(Entry e) {
    e.timeMs = juce::Time::currentTimeMillis();
    std::function<void()> cb;
    {
        const juce::ScopedLock guard(lock_);
        entries_.resize(static_cast<std::size_t>(cursor_));   // a new step drops whatever could have been redone
        entries_.push_back(std::move(e));
        if (static_cast<int>(entries_.size()) > kMaxEntries) entries_.erase(entries_.begin());
        cursor_ = static_cast<int>(entries_.size());
        ++version_;
        cb = onChanged;
    }
    if (cb) cb();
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
        case Entry::Kind::param: {
            auto* p = apvts_.processor.getParameters()[e.paramIndex];
            setNormalised(e.paramIndex, forward ? e.after : e.before);
            if (p == apvts_.getParameter(ids::guitar) || p == apvts_.getParameter(ids::circuit)) skin_.sync();
            break;
        }
        case Entry::Kind::skinReset:
            skin_.sync();
            skin_.restoreSets(forward ? e.skinAfter : e.skinBefore);
            break;
        case Entry::Kind::abSwitch: ab_.switchTo(forward ? e.abTo : e.abFrom); break;
        case Entry::Kind::wall: break;
    }
}

void ParamHistory::undo() {
    Entry e;
    std::function<void()> cb;
    {
        const juce::ScopedLock guard(lock_);
        if (cursor_ <= 0 || entries_[static_cast<std::size_t>(cursor_ - 1)].kind == Entry::Kind::wall) return;
        e = entries_[static_cast<std::size_t>(--cursor_)];
        ++version_;
        cb = onChanged;
    }
    apply(e, false);
    if (cb) cb();
}

void ParamHistory::redo() {
    Entry e;
    std::function<void()> cb;
    {
        const juce::ScopedLock guard(lock_);
        if (cursor_ >= static_cast<int>(entries_.size())) return;
        e = entries_[static_cast<std::size_t>(cursor_++)];
        ++version_;
        cb = onChanged;
    }
    apply(e, true);
    if (cb) cb();
}

void ParamHistory::goTo(int newCursor) {
    newCursor = juce::jlimit(0, size(), newCursor);
    while (cursor() > newCursor && canUndo()) undo();
    while (cursor() < newCursor && canRedo()) redo();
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
    Entry e;
    e.kind = Entry::Kind::wall;
    e.what = text;
    e.timeMs = juce::Time::currentTimeMillis();
    std::function<void()> cb;
    {
        const juce::ScopedLock guard(lock_);
        entries_.clear();
        entries_.push_back(std::move(e));
        cursor_ = 1;
        ++version_;
        cb = onChanged;
    }
    if (cb) cb();
}

}  // namespace potlab
