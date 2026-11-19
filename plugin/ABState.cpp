#include "plugin/ABState.h"

#include "plugin/ParamHistory.h"

#include <string_view>

namespace potlab {

namespace {
const char* slotName(ABState::Slot s) { return s == ABState::Slot::A ? "A" : "B"; }
}  // namespace

void setPlainValue(juce::AudioProcessorValueTreeState& apvts, const char* id, float plain) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(plain));
        p->endChangeGesture();
    }
}

float defaultPlainValue(juce::AudioProcessorValueTreeState& apvts, const char* id) {
    auto* p = apvts.getParameter(id);
    return p != nullptr ? p->convertFrom0to1(p->getDefaultValue()) : 0.0f;
}

ABState::ABState(juce::AudioProcessorValueTreeState& apvts) : apvts_(apvts) {
    for (std::size_t i = 0; i < kCount; ++i) a_[i] = b_[i] = defaultPlainValue(apvts_, kAbParamIds[i]);
}

float ABState::livePlain(std::size_t i) const {
    auto* p = apvts_.getParameter(kAbParamIds[i]);
    return p != nullptr ? p->convertFrom0to1(p->getValue()) : 0.0f;
}

ABState::Values ABState::current(Slot s) const {
    if (s != active_) return s == Slot::A ? a_ : b_;
    Values v;
    for (std::size_t i = 0; i < kCount; ++i) v[i] = livePlain(i);
    return v;
}

float ABState::snapshotValue(Slot s, const char* id) const {
    for (std::size_t i = 0; i < kCount; ++i)
        if (std::string_view(kAbParamIds[i]) == std::string_view(id)) return current(s)[i];
    jassertfalse;   // not an A/B parameter
    return 0.0f;
}

void ABState::switchTo(Slot target) {
    if (target == active_) return;
    snapshot(active_) = current(active_);
    const Values incoming = snapshot(target);
    active_ = target;
    if (onSwitched) onSwitched();
    const HistorySuppress quiet;   // loading the other slot is not an edit
    for (std::size_t i = 0; i < kCount; ++i) setPlainValue(apvts_, kAbParamIds[i], incoming[i]);
}

void ABState::copyActiveToOther() {
    snapshot(active_ == Slot::A ? Slot::B : Slot::A) = current(active_);
}

void ABState::copyActiveToOtherFor(const std::function<bool(const char*)>& include) {
    auto& other = snapshot(active_ == Slot::A ? Slot::B : Slot::A);
    const Values now = current(active_);
    for (std::size_t i = 0; i < kCount; ++i)
        if (include(kAbParamIds[i])) other[i] = now[i];
}

juce::ValueTree ABState::toValueTree() const {
    juce::ValueTree tree("AB");
    tree.setProperty("active", slotName(active_), nullptr);
    for (auto s : { Slot::A, Slot::B }) {
        juce::ValueTree child(slotName(s));
        const Values v = current(s);
        for (std::size_t i = 0; i < kCount; ++i) child.setProperty(kAbParamIds[i], v[i], nullptr);
        tree.appendChild(child, nullptr);
    }
    return tree;
}

void ABState::fromValueTree(const juce::ValueTree& tree) {
    const bool valid = tree.isValid() && tree.hasType("AB");
    for (auto s : { Slot::A, Slot::B }) {
        const auto child = valid ? tree.getChildWithName(slotName(s)) : juce::ValueTree();
        for (std::size_t i = 0; i < kCount; ++i) {
            float v = defaultPlainValue(apvts_, kAbParamIds[i]);
            const juce::var& raw = child.isValid() ? child.getProperty(kAbParamIds[i]) : juce::var();
            // XML round-trips store numbers as text.
            const bool numeric = raw.isDouble() || raw.isInt() || raw.isInt64()
                                 || (raw.isString() && raw.toString().isNotEmpty()
                                     && raw.toString().containsOnly("+-.0123456789eE"));
            if (numeric) {
                if (auto* p = apvts_.getParameter(kAbParamIds[i])) {
                    const auto f = static_cast<float>(static_cast<double>(raw));
                    if (std::isfinite(f)) v = p->convertFrom0to1(p->convertTo0to1(f));   // clamps + snaps
                }
            }
            snapshot(s)[i] = v;
        }
    }
    active_ = (valid && tree["active"].toString() == "B") ? Slot::B : Slot::A;
}

}  // namespace potlab
