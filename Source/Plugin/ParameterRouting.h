#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <array>
#include <bitset>
#include <memory>
#include <vector>

class ParameterRouting final : private juce::AudioProcessorParameter::Listener {
public:
    static constexpr int kLearnMenuItem = 131;
    static constexpr int kUnlearnMenuItem = 132;

    explicit ParameterRouting(juce::AudioProcessorValueTreeState&);
    ~ParameterRouting() override;
    void manualValue(const juce::String&, float);
    void setLocked(const juce::String&, bool);
    bool isLocked(const juce::String&) const;
    void assignCc(const juce::String&, int);
    int assignment(const juce::String&) const;
    std::bitset<128> assignedControllers() const noexcept;
    int defaultAssignment(const juce::String&) const;
    void startLearn(const juce::String& id, juce::Component* anchor = nullptr);
    void startActionLearn(const juce::String& id, juce::Component* anchor = nullptr);
    void cancelLearn();
    bool isLearning() const noexcept;
    bool isLearning(const juce::String& id) const noexcept;
    bool isLearningAction(const juce::String& id) const noexcept;
    juce::String learningParamId() const;
    juce::String learningDisplayName() const;
    bool flushHostNotification();
    juce::PopupMenu midiMenu(const juce::String&) const;
    bool applyMenuChoice(const juce::String&, int, juce::Component* anchor = nullptr);
    juce::PopupMenu valueMenu(const juce::String&, std::vector<float>&, int firstId = 20000) const;
    bool applyValueMenuChoice(const juce::String&, int, const std::vector<float>&, int firstId = 20000);
    void promptDirectValueEntry(juce::String id, juce::Component& anchor, std::function<void()> onApplied = {});
    std::function<void()> onActionAssigned;
    void assignActionCc(const juce::String&, int);
    int actionAssignment(const juce::String&) const;
    bool hasAction(const juce::String&) const;
    juce::PopupMenu actionMidiMenu(const juce::String&, int offset = 0) const;
    bool applyActionMenuChoice(const juce::String&, int, juce::Component* anchor = nullptr);
    bool captureActionCc(int controller, int value) noexcept;
    bool popAction(juce::String& id) noexcept;
    void showAllParametersMenu(juce::Component&);
    float displayValue(const juce::String&) const;
    bool isOverridden(const juce::String&) const;
    std::atomic<float>* effectiveRaw(const juce::String&);
    bool applyCc(int controller, int value) noexcept;
    void clearPerformance() noexcept;
    void saveSample() noexcept;
    void restoreSample() noexcept;
    void writeState(juce::ValueTree&, bool includeMidi) const;
    void restoreState(const juce::ValueTree&, bool includeMidi);
    struct Entry {
        juce::RangedAudioParameter* parameter;
        std::atomic<float>* host;
        std::atomic<float> effective{0};
        std::atomic<int> cc{-1};
        std::atomic<bool> locked{false}, active{false};
        std::atomic<uint32_t> revision{0};
        float baseline = 0;
        bool baselineActive = false;
        uint32_t baselineRevision = 0;
    };
    struct LockedValue { Entry* entry; float normalized, effective; bool active; };
    std::vector<LockedValue> lockedValues() const;
    void restoreLocked(const std::vector<LockedValue>&);
private:
    struct ActionEntry {
        juce::String id, title;
        std::atomic<int> cc{-1};
        std::atomic<bool> pressed{false};
    };
    ActionEntry* findAction(const juce::String&) const;
    Entry* find(const juce::String&) const;
    void parameterValueChanged(int, float) override;
    void parameterGestureChanged(int, bool) override {}
    class LearnBanner;
    void ensureLearnBanner(juce::Component* anchor);
    bool consumeLearned(juce::String& outName, int& outCc);
    juce::AudioProcessor& processor_;
    std::vector<std::unique_ptr<Entry>> entries_;
    std::vector<std::unique_ptr<ActionEntry>> actions_;
    static constexpr unsigned kActionQueueSize = 256;
    std::array<unsigned, kActionQueueSize> actionQueue_{};
    std::atomic<unsigned> actionWrite_{0}, actionRead_{0};
    std::atomic<int> learnParamIndex_{-1};
    std::atomic<int> learnActionIndex_{-1};
    std::atomic<int> lastLearnedParamIndex_{-1};
    std::atomic<int> lastLearnedActionIndex_{-1};
    std::atomic<int> lastLearnedCc_{-1};
    std::atomic<bool> learnHostDirty_{false};
    std::atomic<bool> learnActionNotify_{false};
    std::unique_ptr<LearnBanner> learnBanner_;
};
