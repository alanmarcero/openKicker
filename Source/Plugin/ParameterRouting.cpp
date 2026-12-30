#include "ParameterRouting.h"
#include <algorithm>
#include <cmath>
#include <ranges>

class ParameterRouting::LearnBanner final : public juce::Component,
                                            private juce::ComponentListener,
                                            private juce::KeyListener,
                                            private juce::Timer {
public:
    explicit LearnBanner(ParameterRouting& owner) : owner_(owner) {
        setInterceptsMouseClicks(true, false);
        setWantsKeyboardFocus(false);
        setAlwaysOnTop(true);
    }

    ~LearnBanner() override {
        stopTimer();
        detach();
    }

    void attach(juce::Component* anchor) {
        if (!juce::MessageManager::existsAndIsCurrentThread()) return;
        auto* editor = resolveEditor(anchor);
        if (editor != nullptr) {
            if (editor_ != editor) {
                detach();
                editor_ = editor;
                editor_->addAndMakeVisible(this);
                editor_->addComponentListener(this);
                editor_->addKeyListener(this);
            }
            confirmedTicks_ = 0;
            learnedText_.clear();
            setVisible(true);
            toFront(false);
            updateLayout();
            repaint();
        }
        if (!isTimerRunning()) startTimer(40);
    }

    void dismiss() {
        stopTimer();
        confirmedTicks_ = 0;
        learnedText_.clear();
        detach();
    }

    void paint(juce::Graphics& g) override {
        const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const bool confirmed = confirmedTicks_ > 0;
        const auto bg = confirmed ? juce::Colour(0xe8122b24) : juce::Colour(0xe8241d12);
        const auto border = confirmed ? juce::Colour(0xff3ee09c) : juce::Colour(0xffffb347);
        const auto textCol = confirmed ? juce::Colour(0xffc9ffe8) : juce::Colour(0xfffff0d4);
        g.setColour(bg);
        g.fillRoundedRectangle(bounds, 12.0f);
        g.setColour(border);
        g.drawRoundedRectangle(bounds, 12.0f, 1.5f);
        const float pulse = confirmed ? 1.0f : (0.55f + 0.45f * std::sin(static_cast<float>(pulseTick_) * 0.35f));
        g.setColour(border.withAlpha(pulse));
        g.fillEllipse(10.0f, bounds.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour(textCol);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        const auto activeName = owner_.learningDisplayName();
        const auto label = confirmed
            ? learnedText_
            : ("MIDI LEARN: " + (activeName.isNotEmpty() ? activeName : juce::String("Parameter"))
               + " - move any MIDI CC (Esc or click to cancel)");
        g.drawText(label, getLocalBounds().withTrimmedLeft(24).withTrimmedRight(12),
                   juce::Justification::centredLeft, true);
    }

    void mouseDown(const juce::MouseEvent&) override {
        if (owner_.isLearning()) {
            owner_.cancelLearn();
            return;
        }
        dismiss();
    }

private:
    static juce::Component* resolveEditor(juce::Component* anchor) {
        if (anchor == nullptr) return nullptr;
        if (auto* ed = dynamic_cast<juce::AudioProcessorEditor*>(anchor)) return ed;
        return anchor->findParentComponentOfClass<juce::AudioProcessorEditor>();
    }

    void updateLayout() {
        if (editor_ == nullptr) return;
        const int maxW = std::max(160, editor_->getWidth() - 24);
        const int w = std::min(maxW, 470);
        const int x = (editor_->getWidth() - w) / 2;
        const int y = editor_->getHeight() > 120 ? 36 : 6;
        setBounds(x, y, w, 26);
    }

    void detach() {
        if (editor_ == nullptr) return;
        editor_->removeKeyListener(this);
        editor_->removeComponentListener(this);
        editor_->removeChildComponent(this);
        editor_ = nullptr;
    }

    using juce::Component::keyPressed;
    bool keyPressed(const juce::KeyPress& key, juce::Component*) override {
        if (key != juce::KeyPress::escapeKey || !owner_.isLearning()) return false;
        owner_.cancelLearn();
        return true;
    }

    void componentMovedOrResized(juce::Component&, bool, bool wasResized) override {
        if (wasResized) updateLayout();
    }

    void componentBeingDeleted(juce::Component&) override {
        detach();
        if (!owner_.isLearning()) stopTimer();
    }

    void timerCallback() override {
        juce::String learnedName;
        int learnedCc = -1;
        if (owner_.consumeLearned(learnedName, learnedCc)) {
            if (editor_ != nullptr) {
                learnedText_ = "MIDI LEARNED: " + (learnedName.isNotEmpty() ? learnedName : juce::String("Parameter"))
                             + " -> CC " + juce::String(learnedCc);
                confirmedTicks_ = 35;
                updateLayout();
                repaint();
                editor_->repaint();
                return;
            }
            stopTimer();
            return;
        }
        if (confirmedTicks_ > 0) {
            if (--confirmedTicks_ == 0) dismiss();
            return;
        }
        if (!owner_.isLearning()) {
            dismiss();
            return;
        }
        ++pulseTick_;
        if (editor_ != nullptr) repaint();
    }

    ParameterRouting& owner_;
    juce::Component::SafePointer<juce::Component> editor_;
    juce::String learnedText_;
    int confirmedTicks_ = 0;
    int pulseTick_ = 0;
};

ParameterRouting::ParameterRouting(juce::AudioProcessorValueTreeState& state) : processor_(state.processor) {
    const auto addAction = [this](juce::String id, juce::String title) {
        auto entry = std::make_unique<ActionEntry>();
        entry->id = std::move(id);
        entry->title = std::move(title);
        actions_.push_back(std::move(entry));
    };
    for (const auto& action : std::to_array<std::pair<const char*, const char*>>({
             {"audition", "Audition C3"}, {"prevPreset", "Previous preset"}, {"nextPreset", "Next preset"},
             {"undo", "Undo"}, {"redo", "Redo"}, {"abA", "Compare A"}, {"abB", "Compare B"},
             {"copyAtoB", "Copy A to B"}, {"copyBtoA", "Copy B to A"}, {"dragHit", "Export hit"},
             {"presets", "Preset browser"}, {"page_kick", "Kick page"}, {"page_fx", "Effects page"},
             {"viewToggle", "Advanced controls"}, {"presetSave", "Save preset"}, {"presetRename", "Rename preset"},
             {"presetDelete", "Delete preset"}, {"presetFavsOnly", "Favorites only"},
             {"panic", "MIDI panic"}, {"library", "Patch library"}, {"settings", "Extended settings"} }))
        addAction(action.first, action.second);
    for (auto* parameter : state.processor.getParameters()) {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
        if (ranged == nullptr) continue;
        auto entry = std::make_unique<Entry>();
        entry->parameter = ranged;
        entry->host = state.getRawParameterValue(ranged->paramID);
        entry->effective.store(entry->host->load());
        entry->cc.store(defaultAssignment(ranged->paramID));
        entries_.push_back(std::move(entry));
        ranged->addListener(this);
    }
}
ParameterRouting::~ParameterRouting() {
    learnBanner_.reset();
    for (const auto& entry : entries_) entry->parameter->removeListener(this);
}

void ParameterRouting::ensureLearnBanner(juce::Component* anchor) {
    if (!juce::MessageManager::existsAndIsCurrentThread()) return;
    if (learnBanner_ == nullptr) learnBanner_ = std::make_unique<LearnBanner>(*this);
    learnBanner_->attach(anchor);
}

void ParameterRouting::startLearn(const juce::String& id, juce::Component* anchor) {
    learnActionIndex_.store(-1, std::memory_order_release);
    lastLearnedParamIndex_.store(-1, std::memory_order_relaxed);
    lastLearnedActionIndex_.store(-1, std::memory_order_relaxed);
    lastLearnedCc_.store(-1, std::memory_order_relaxed);
    learnHostDirty_.store(false, std::memory_order_relaxed);
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i]->parameter->paramID != id) continue;
        learnParamIndex_.store(static_cast<int>(i), std::memory_order_release);
        ensureLearnBanner(anchor);
        return;
    }
    cancelLearn();
}

void ParameterRouting::startActionLearn(const juce::String& id, juce::Component* anchor) {
    learnParamIndex_.store(-1, std::memory_order_release);
    lastLearnedParamIndex_.store(-1, std::memory_order_relaxed);
    lastLearnedActionIndex_.store(-1, std::memory_order_relaxed);
    lastLearnedCc_.store(-1, std::memory_order_relaxed);
    learnHostDirty_.store(false, std::memory_order_relaxed);
    for (size_t i = 0; i < actions_.size(); ++i) {
        if (actions_[i]->id != id) continue;
        learnActionIndex_.store(static_cast<int>(i), std::memory_order_release);
        ensureLearnBanner(anchor);
        return;
    }
    cancelLearn();
}

void ParameterRouting::cancelLearn() {
    learnParamIndex_.store(-1, std::memory_order_release);
    learnActionIndex_.store(-1, std::memory_order_release);
    if (learnBanner_ != nullptr && juce::MessageManager::existsAndIsCurrentThread())
        learnBanner_->dismiss();
}

bool ParameterRouting::isLearning() const noexcept {
    return learnParamIndex_.load(std::memory_order_acquire) >= 0
        || learnActionIndex_.load(std::memory_order_acquire) >= 0;
}

bool ParameterRouting::isLearning(const juce::String& id) const noexcept {
    const int idx = learnParamIndex_.load(std::memory_order_acquire);
    if (idx < 0 || idx >= static_cast<int>(entries_.size())) return false;
    return entries_[static_cast<size_t>(idx)]->parameter->paramID == id;
}

bool ParameterRouting::isLearningAction(const juce::String& id) const noexcept {
    const int idx = learnActionIndex_.load(std::memory_order_acquire);
    if (idx < 0 || idx >= static_cast<int>(actions_.size())) return false;
    return actions_[static_cast<size_t>(idx)]->id == id;
}

juce::String ParameterRouting::learningParamId() const {
    const int pIdx = learnParamIndex_.load(std::memory_order_acquire);
    if (pIdx >= 0 && pIdx < static_cast<int>(entries_.size()))
        return entries_[static_cast<size_t>(pIdx)]->parameter->paramID;
    const int aIdx = learnActionIndex_.load(std::memory_order_acquire);
    if (aIdx >= 0 && aIdx < static_cast<int>(actions_.size()))
        return actions_[static_cast<size_t>(aIdx)]->id;
    return {};
}

juce::String ParameterRouting::learningDisplayName() const {
    const int pIdx = learnParamIndex_.load(std::memory_order_acquire);
    if (pIdx >= 0 && pIdx < static_cast<int>(entries_.size()))
        return entries_[static_cast<size_t>(pIdx)]->parameter->getName(64);
    const int aIdx = learnActionIndex_.load(std::memory_order_acquire);
    if (aIdx >= 0 && aIdx < static_cast<int>(actions_.size()))
        return actions_[static_cast<size_t>(aIdx)]->title;
    return {};
}

bool ParameterRouting::consumeLearned(juce::String& outName, int& outCc) {
    if (!learnHostDirty_.exchange(false, std::memory_order_acq_rel)) return false;
    outCc = lastLearnedCc_.load(std::memory_order_relaxed);
    const int pIdx = lastLearnedParamIndex_.exchange(-1, std::memory_order_relaxed);
    const int aIdx = lastLearnedActionIndex_.exchange(-1, std::memory_order_relaxed);
    if (pIdx >= 0 && pIdx < static_cast<int>(entries_.size()))
        outName = entries_[static_cast<size_t>(pIdx)]->parameter->getName(64);
    if (aIdx >= 0 && aIdx < static_cast<int>(actions_.size()))
        outName = actions_[static_cast<size_t>(aIdx)]->title;
    if (learnActionNotify_.exchange(false, std::memory_order_acq_rel) && onActionAssigned)
        onActionAssigned();
    processor_.updateHostDisplay(juce::AudioProcessor::ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

bool ParameterRouting::flushHostNotification() {
    juce::String ignoredName;
    int ignoredCc = -1;
    return consumeLearned(ignoredName, ignoredCc);
}
ParameterRouting::Entry* ParameterRouting::find(const juce::String& id) const {
    for (const auto& entry : entries_) if (entry->parameter->paramID == id) return entry.get();
    return nullptr;
}
void ParameterRouting::parameterValueChanged(int index, float normalized) {
    for (const auto& entry : entries_) {
        if (entry->parameter->getParameterIndex() != index) continue;
        entry->revision.fetch_add(1);
        entry->effective.store(entry->parameter->convertFrom0to1(normalized));
        entry->active.store(false);
        return;
    }
}
void ParameterRouting::manualValue(const juce::String& id, float value) {
    if (auto* entry = find(id)) {
        entry->revision.fetch_add(1);
        entry->effective.store(value);
        entry->active.store(false);
    }
}
int ParameterRouting::defaultAssignment(const juce::String&) const {
    return -1;
}
void ParameterRouting::setLocked(const juce::String& id, bool locked) { if (auto* entry = find(id)) entry->locked.store(locked); }
bool ParameterRouting::isLocked(const juce::String& id) const { if (auto* entry = find(id)) return entry->locked.load(); return false; }
void ParameterRouting::assignCc(const juce::String& id, int cc) {
    if (auto* entry = find(id)) {
        entry->revision.fetch_add(1);
        entry->cc.store(std::clamp(cc, -1, 127));
        entry->active.store(false);
        entry->effective.store(entry->host->load());
    }
}
int ParameterRouting::assignment(const juce::String& id) const { if (auto* entry = find(id)) return entry->cc.load(); return -1; }

std::bitset<128> ParameterRouting::assignedControllers() const noexcept {
    std::bitset<128> controllers;
    for (const auto& entry : entries_) {
        const int cc = entry->cc.load(std::memory_order_relaxed);
        if (cc >= 0) controllers[static_cast<size_t>(cc)] = true;
    }
    for (const auto& action : actions_) {
        const int cc = action->cc.load(std::memory_order_relaxed);
        if (cc >= 0) controllers[static_cast<size_t>(cc)] = true;
    }
    return controllers;
}

float ParameterRouting::displayValue(const juce::String& id) const { if (auto* entry = find(id)) return entry->effective.load(); return 0; }
bool ParameterRouting::isOverridden(const juce::String& id) const { if (auto* entry = find(id)) return entry->active.load(); return false; }
std::atomic<float>* ParameterRouting::effectiveRaw(const juce::String& id) { if (auto* entry = find(id)) return &entry->effective; return nullptr; }
juce::PopupMenu ParameterRouting::midiMenu(const juce::String& id) const {
    juce::PopupMenu menu;
    const int selected = assignment(id);
    menu.addItem(kLearnMenuItem, isLearning(id) ? "Cancel MIDI Learn" : "MIDI Learn", true, isLearning(id));
    menu.addItem(1, "Unassigned (default)", true, selected == -1);
    menu.addSeparator();
    for (int cc = 0; cc < 128; ++cc) menu.addItem(cc + 2, "CC " + juce::String(cc), true, selected == cc);
    menu.addItem(130, "Restore factory assignment");
    return menu;
}
bool ParameterRouting::applyMenuChoice(const juce::String& id, int choice, juce::Component* anchor) {
    if (find(id) == nullptr) return false;
    if (choice == kLearnMenuItem) {
        if (isLearning(id)) {
            cancelLearn();
            return true;
        }
        startLearn(id, anchor);
        return true;
    }
    if (choice == kUnlearnMenuItem) {
        if (assignment(id) != -1) {
            assignCc(id, -1);
            processor_.updateHostDisplay(juce::AudioProcessor::ChangeDetails{}.withNonParameterStateChanged(true));
        }
        return true;
    }
    if (choice < 1 || choice > 130) return false;
    const int cc = choice == 130 ? defaultAssignment(id) : choice - 2;
    if (assignment(id) != cc) {
        assignCc(id, cc);
        processor_.updateHostDisplay(juce::AudioProcessor::ChangeDetails{}.withNonParameterStateChanged(true));
    }
    return true;
}

juce::PopupMenu ParameterRouting::valueMenu(const juce::String& id, std::vector<float>& values, int firstId) const {
    juce::PopupMenu menu;
    values.clear();
    const auto* entry = find(id);
    if (entry == nullptr) return menu;
    auto& parameter = *entry->parameter;
    const auto range = parameter.getNormalisableRange();
    const float currentNorm = parameter.convertTo0to1(entry->effective.load());

    auto addValue = [&](float norm) {
        const int itemId = firstId + static_cast<int>(values.size());
        values.push_back(norm);
        menu.addItem(itemId, parameter.getText(norm, 64), true, std::fabs(currentNorm - norm) < 1e-4f);
    };

    const bool isInt = dynamic_cast<juce::AudioParameterInt*>(&parameter) != nullptr
                       || dynamic_cast<juce::AudioParameterChoice*>(&parameter) != nullptr
                       || dynamic_cast<juce::AudioParameterBool*>(&parameter) != nullptr;
    const bool discreteFloat = !isInt && range.interval >= 1.0f && range.skew == 1.0f
                               && (range.end - range.start) <= 32.0f * range.interval;
    if (isInt || discreteFloat) {
        const int lo = juce::roundToInt(range.start);
        const int hi = juce::roundToInt(range.end);
        const int count = hi - lo + 1;
        if (discreteFloat) {
            const int step = std::max(1, juce::roundToInt(range.interval));
            const int steps = (hi - lo) / step + 1;
            std::ranges::for_each(std::views::iota(0, steps), [&](int i) {
                addValue(parameter.convertTo0to1(static_cast<float>(lo + i * step)));
            });
            return menu;
        }
        if (count <= 32) {
            std::ranges::for_each(std::views::iota(lo, hi + 1), [&](int v) {
                addValue(parameter.convertTo0to1(static_cast<float>(v)));
            });
            return menu;
        }
        if (count <= 260) {
            const int step = count <= 130 ? 5 : 10;
            const int anchor = (lo == 0 && hi == 254) ? 127 : 0;
            int prev = lo - 1;
            auto pushInt = [&](int v) {
                v = juce::jlimit(lo, hi, v);
                if (v <= prev) return;
                addValue(parameter.convertTo0to1(static_cast<float>(v)));
                prev = v;
            };
            pushInt(lo);
            const int firstDisp = static_cast<int>(std::ceil(static_cast<double>(lo - anchor) / static_cast<double>(step))) * step;
            const int ticks = std::max(0, (hi - anchor - firstDisp + step - 1) / step);
            std::ranges::for_each(std::views::iota(0, ticks), [&](int i) {
                pushInt(anchor + firstDisp + i * step);
            });
            pushInt(hi);
            return menu;
        }
    }
    std::vector<float> presets;
    presets.reserve(22);
    std::ranges::for_each(std::views::iota(0, 21), [&](int i) {
        presets.push_back(static_cast<float>(i) / 20.0f);
    });
    if (range.start < 0.0f && range.end > 0.0f) {
        const float zeroNorm = entry->parameter->convertTo0to1(0.0f);
        const bool hasZero = std::ranges::any_of(presets, [zeroNorm](float v) {
            return std::fabs(v - zeroNorm) < 1e-3f;
        });
        if (!hasZero)
            presets.insert(std::ranges::upper_bound(presets, zeroNorm), zeroNorm);
    }
    std::ranges::for_each(presets, addValue);
    return menu;
}

void ParameterRouting::promptDirectValueEntry(juce::String id, juce::Component& anchor, std::function<void()> onApplied) {
    auto* entry = find(id);
    if (entry == nullptr) return;
    const float curNorm = entry->parameter->convertTo0to1(displayValue(id));
    const auto curText = entry->parameter->getText(curNorm, 64);
    auto* aw = new juce::AlertWindow("Enter Value: " + entry->parameter->getName(64),
                                     "Current: " + curText,
                                     juce::MessageBoxIconType::NoIcon, &anchor);
    aw->addTextEditor("val", curText, "Value:");
    aw->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    aw->enterModalState(true,
        juce::ModalCallbackFunction::create([this, aw, paramId = std::move(id),
                                             after = std::move(onApplied),
                                             safe = juce::Component::SafePointer<juce::Component>(&anchor)](int res) {
            if (res != 1 || safe == nullptr) return;
            auto* e = find(paramId);
            if (e == nullptr) return;
            const auto txt = aw->getTextEditorContents("val").trim();
            if (txt.isEmpty()) return;
            const float parsed = e->parameter->getValueForText(txt);
            const auto rng = e->parameter->getNormalisableRange();
            const float fallback = e->parameter->convertTo0to1(std::clamp(txt.getFloatValue(), rng.start, rng.end));
            const float norm = std::isfinite(parsed) ? std::clamp(parsed, 0.0f, 1.0f) : fallback;
            manualValue(paramId, e->parameter->convertFrom0to1(norm));
            e->parameter->beginChangeGesture();
            e->parameter->setValueNotifyingHost(norm);
            e->parameter->endChangeGesture();
            if (after) after();
        }),
        true);
}

bool ParameterRouting::applyValueMenuChoice(const juce::String& id, int choice,
                                            const std::vector<float>& values, int firstId) {
    const int index = choice - firstId;
    if (index < 0 || index >= static_cast<int>(values.size())) return false;
    auto* entry = find(id);
    if (entry == nullptr) return false;
    const float norm = values[static_cast<size_t>(index)];
    manualValue(id, entry->parameter->convertFrom0to1(norm));
    entry->parameter->beginChangeGesture();
    entry->parameter->setValueNotifyingHost(norm);
    entry->parameter->endChangeGesture();
    return true;
}

ParameterRouting::ActionEntry* ParameterRouting::findAction(const juce::String& id) const {
    for (const auto& action : actions_) if (action->id == id) return action.get();
    return nullptr;
}
void ParameterRouting::assignActionCc(const juce::String& id, int cc) {
    if (auto* action = findAction(id)) {
        const int assigned = std::clamp(cc, -1, 127);
        if (action->cc.exchange(assigned) == assigned) return;
        action->pressed.store(false);
        if (assigned >= 0 && onActionAssigned) onActionAssigned();
        processor_.updateHostDisplay(juce::AudioProcessor::ChangeDetails{}.withNonParameterStateChanged(true));
    }
}
int ParameterRouting::actionAssignment(const juce::String& id) const {
    if (auto* action = findAction(id)) return action->cc.load();
    return -1;
}
bool ParameterRouting::hasAction(const juce::String& id) const { return findAction(id) != nullptr; }

juce::PopupMenu ParameterRouting::actionMidiMenu(const juce::String& id, int offset) const {
    juce::PopupMenu menu;
    const int selected = actionAssignment(id);
    const bool learning = isLearningAction(id);
    menu.addItem(offset + kLearnMenuItem, learning ? "Cancel MIDI Learn" : "MIDI Learn", true, learning);
    if (selected >= 0)
        menu.addItem(offset + kUnlearnMenuItem, "MIDI Unlearn (CC " + juce::String(selected) + ")");
    menu.addSeparator();
    menu.addItem(offset + 1, "Unassigned", true, selected == -1);
    for (int cc = 0; cc < 128; ++cc) menu.addItem(offset + cc + 2, "CC " + juce::String(cc), true, selected == cc);
    return menu;
}
bool ParameterRouting::applyActionMenuChoice(const juce::String& id, int choice, juce::Component* anchor) {
    if (!hasAction(id)) return false;
    if (choice == kLearnMenuItem) {
        if (isLearningAction(id)) {
            cancelLearn();
            return true;
        }
        startActionLearn(id, anchor);
        return true;
    }
    if (choice == kUnlearnMenuItem) {
        assignActionCc(id, -1);
        return true;
    }
    if (choice < 1 || choice > 129) return false;
    assignActionCc(id, choice - 2);
    return true;
}

bool ParameterRouting::captureActionCc(int controller, int value) noexcept {
    if (controller >= 0 && controller < 120 && learnActionIndex_.load(std::memory_order_relaxed) >= 0) {
        const int idx = learnActionIndex_.exchange(-1, std::memory_order_acq_rel);
        if (idx >= 0 && idx < static_cast<int>(actions_.size())) {
            actions_[static_cast<size_t>(idx)]->cc.store(controller, std::memory_order_release);
            actions_[static_cast<size_t>(idx)]->pressed.store(false, std::memory_order_relaxed);
            lastLearnedParamIndex_.store(-1, std::memory_order_relaxed);
            lastLearnedActionIndex_.store(idx, std::memory_order_relaxed);
            lastLearnedCc_.store(controller, std::memory_order_relaxed);
            learnActionNotify_.store(true, std::memory_order_release);
            learnHostDirty_.store(true, std::memory_order_release);
        }
    }
    bool audition = false;
    for (size_t index = 0; index < actions_.size(); ++index) {
        auto& action = *actions_[index];
        if (action.cc.load(std::memory_order_relaxed) != controller) continue;
        const bool high = value >= 64;
        const bool wasHigh = action.pressed.exchange(high, std::memory_order_relaxed);
        if (!high || wasHigh) continue;
        if (index == 0) { audition = true; continue; }
        const unsigned write = actionWrite_.load(std::memory_order_relaxed);
        if (write - actionRead_.load(std::memory_order_acquire) >= kActionQueueSize) continue;
        actionQueue_[write % kActionQueueSize] = static_cast<unsigned>(index);
        actionWrite_.store(write + 1, std::memory_order_release);
    }
    return audition;
}

bool ParameterRouting::popAction(juce::String& id) noexcept {
    const unsigned read = actionRead_.load(std::memory_order_relaxed);
    if (read == actionWrite_.load(std::memory_order_acquire)) return false;
    id = actions_[actionQueue_[read % kActionQueueSize]]->id;
    actionRead_.store(read + 1, std::memory_order_release);
    return true;
}

void ParameterRouting::showAllParametersMenu(juce::Component& target) {
    juce::PopupMenu menu;
    menu.addSectionHeader("MIDI CC assignments");
    for (size_t index = 0; index < entries_.size(); ++index) {
        const auto& pid = entries_[index]->parameter->paramID;
        auto label = entries_[index]->parameter->getName(128);
        if (isLearning(pid)) label += " (LEARNING...)";
        else if (const int cc = entries_[index]->cc.load(); cc >= 0) label += " (CC " + juce::String(cc) + ")";
        menu.addItem(static_cast<int>(index + 1), label);
    }
    juce::PopupMenu actionMenu;
    for (size_t index = 0; index < actions_.size(); ++index) {
        auto label = actions_[index]->title;
        if (isLearningAction(actions_[index]->id)) label += " (LEARNING...)";
        else if (const int cc = actions_[index]->cc.load(); cc >= 0) label += " (CC " + juce::String(cc) + ")";
        actionMenu.addItem(static_cast<int>(1000 + index), label);
    }
    menu.addSubMenu("Button actions", actionMenu);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target),
        [this, safe = juce::Component::SafePointer<juce::Component>(&target)](int choice) {
            if (safe == nullptr || choice <= 0) return;
            if (choice >= 1000 && static_cast<size_t>(choice - 1000) < actions_.size()) {
                const auto id = actions_[static_cast<size_t>(choice - 1000)]->id;
                actionMidiMenu(id).showMenuAsync(juce::PopupMenu::Options().withTargetComponent(safe.getComponent()),
                    [this, safe, id](int selection) {
                        if (safe != nullptr) applyActionMenuChoice(id, selection, safe.getComponent());
                    });
                return;
            }
            if (static_cast<size_t>(choice) > entries_.size()) return;
            const auto id = entries_[static_cast<size_t>(choice - 1)]->parameter->paramID;
            midiMenu(id).showMenuAsync(juce::PopupMenu::Options().withTargetComponent(safe.getComponent()),
                [this, safe, id](int selection) {
                    if (safe != nullptr) applyMenuChoice(id, selection, safe.getComponent());
                });
        });
}

bool ParameterRouting::applyCc(int controller, int value) noexcept {
    if (controller < 0 || controller > 127) return false;
    // Channel mode messages (CC 120-127) are sent by DAWs on transport stop, so MIDI Learn ignores them.
    if (controller < 120 && learnParamIndex_.load(std::memory_order_relaxed) >= 0) {
        const int idx = learnParamIndex_.exchange(-1, std::memory_order_acq_rel);
        if (idx >= 0 && idx < static_cast<int>(entries_.size())) {
            entries_[static_cast<size_t>(idx)]->cc.store(controller, std::memory_order_release);
            entries_[static_cast<size_t>(idx)]->revision.fetch_add(1, std::memory_order_relaxed);
            lastLearnedActionIndex_.store(-1, std::memory_order_relaxed);
            lastLearnedParamIndex_.store(idx, std::memory_order_relaxed);
            lastLearnedCc_.store(controller, std::memory_order_relaxed);
            learnHostDirty_.store(true, std::memory_order_release);
        }
    }
    bool changed = false;
    const float normalized = static_cast<float>(std::clamp(value, 0, 127)) / 127.0f;
    for (const auto& entry : entries_) {
        if (entry->cc.load(std::memory_order_relaxed) != controller) continue;
        entry->effective.store(entry->parameter->convertFrom0to1(normalized), std::memory_order_relaxed);
        entry->active.store(true, std::memory_order_relaxed);
        changed = true;
    }
    return changed;
}
void ParameterRouting::clearPerformance() noexcept {
    for (const auto& entry : entries_) {
        entry->effective.store(entry->host->load());
        entry->active.store(false);
    }
}
void ParameterRouting::saveSample() noexcept {
    for (const auto& entry : entries_) {
        entry->baselineRevision = entry->revision.load();
        entry->baseline = entry->effective.load();
        entry->baselineActive = entry->active.load();
    }
}
void ParameterRouting::restoreSample() noexcept {
    for (const auto& entry : entries_) {
        if (entry->revision.load() != entry->baselineRevision) continue;
        entry->effective.store(entry->baseline);
        entry->active.store(entry->baselineActive);
    }
}
std::vector<ParameterRouting::LockedValue> ParameterRouting::lockedValues() const {
    std::vector<LockedValue> values;
    for (const auto& entry : entries_) if (entry->locked.load())
        values.push_back({entry.get(), entry->parameter->getValue(), entry->effective.load(), entry->active.load()});
    return values;
}
void ParameterRouting::restoreLocked(const std::vector<LockedValue>& values) {
    for (const auto& value : values) {
        value.entry->parameter->setValueNotifyingHost(value.normalized);
        value.entry->effective.store(value.effective);
        value.entry->active.store(value.active);
    }
}
void ParameterRouting::writeState(juce::ValueTree& state, bool includeMidi) const {
    state.removeChild(state.getChildWithName("ParameterRouting"), nullptr);
    state.removeChild(state.getChildWithName("MidiActions"), nullptr);
    juce::ValueTree metadata("ParameterRouting");
    for (const auto& entry : entries_) {
        juce::ValueTree parameter("Parameter");
        parameter.setProperty("id", entry->parameter->paramID, nullptr);
        parameter.setProperty("locked", entry->locked.load(), nullptr);
        const int cc = entry->cc.load();
        if (includeMidi && cc >= 0) parameter.setProperty("cc", cc, nullptr);
        metadata.appendChild(parameter, nullptr);
    }
    state.appendChild(metadata, nullptr);
    if (includeMidi) {
        juce::ValueTree actionState("MidiActions");
        for (const auto& action : actions_) {
            const int cc = action->cc.load();
            if (cc < 0) continue;
            juce::ValueTree mapping("Action");
            mapping.setProperty("id", action->id, nullptr);
            mapping.setProperty("cc", cc, nullptr);
            actionState.appendChild(mapping, nullptr);
        }
        state.appendChild(actionState, nullptr);
    }
}
void ParameterRouting::restoreState(const juce::ValueTree& state, bool includeMidi) {
    const auto metadata = state.getChildWithName("ParameterRouting");
    for (const auto& entry : entries_) {
        auto parameter = metadata.getChildWithProperty("id", entry->parameter->paramID);
        if (!parameter.isValid() && entry->parameter->paramID == "limiter_enabled")
            parameter = metadata.getChildWithProperty("id", "limiter");
        entry->locked.store(parameter.getProperty("locked", false));
        if (includeMidi) assignCc(entry->parameter->paramID, parameter.getProperty("cc", -1));
    }
    if (includeMidi) {
        const auto saved = state.getChildWithName("MidiActions");
        bool assigned = false;
        for (const auto& action : actions_) {
            const auto mapping = saved.getChildWithProperty("id", action->id);
            action->cc.store(std::clamp(static_cast<int>(mapping.getProperty("cc", -1)), -1, 127));
            assigned = assigned || action->cc.load() >= 0;
            action->pressed.store(false);
        }
        if (assigned && onActionAssigned) onActionAssigned();
    }
    clearPerformance();
}
