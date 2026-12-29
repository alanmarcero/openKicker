#pragma once

#include "KickEngine.h"
#include "ParameterRouting.h"
#include "suite/AbCompare.h"
#include "suite/ExtendedSettings.h"
#include "suite/LastSessionState.h"
#include "suite/ParameterUndo.h"
#include "suite/PatchBankManager.h"
#include "suite/StandaloneAudioBridge.h"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>

class OpenEdmKickProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    OpenEdmKickProcessor();
    ~OpenEdmKickProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return displayTailSeconds_.load(); }
    juce::AudioProcessorParameter* getBypassParameter() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram_; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    [[nodiscard]] openedmkick::core::KickSettings currentSynthSettings() const noexcept;
    [[nodiscard]] std::array<openedmkick::core::DrumLayerSettings, openedmkick::core::kNumSoundLayers>
        currentLayerSettings() const noexcept;
    [[nodiscard]] bool hasRestoredCustomState() const noexcept { return restoredCustomState_.load(); }
    [[nodiscard]] juce::String presetName();
    [[nodiscard]] juce::String presetDisplayName();
    [[nodiscard]] bool isPresetEdited() const noexcept { return presetEdited_.load(); }
    void setUserPreset(const juce::String& name);
    [[nodiscard]] int currentMidiNote() const noexcept { return displayMidiNote.load(); }
    static constexpr double hitSampleRate = 44100.0;
    [[nodiscard]] std::vector<openedmkick::core::PianoRollNote> currentPianoRollNotes() const { return {}; }
    void togglePianoRollNote(int, int, int = -1, int = 1) {}
    void cyclePianoRollRatchets(int, int) {}
    void triggerAudition() noexcept { auditionPending_.store(true); }
    [[nodiscard]] float lastVelocity() const noexcept { return displayVelocity.load(); }

    bool undo();
    bool redo();
    [[nodiscard]] bool canUndo() const;
    [[nodiscard]] bool canRedo() const;
    [[nodiscard]] int abSlot() const noexcept { return ab_.active(); }
    void selectAbSlot(int slot);
    void copyAbSlot(bool aToB);

    [[nodiscard]] juce::MemoryBlock captureSoundState();
    bool applySoundState(const juce::MemoryBlock& state, const juce::String& userPresetName = {});
    bool loadUserClickSample(const juce::AudioBuffer<float>&, double, const juce::String&) { return false; }
    bool loadUserClickSample(const juce::File&) { return false; }
    bool renderCurrentHit(juce::AudioBuffer<float>& destination) const;
    [[nodiscard]] juce::File renderHitToTemporaryWav() const;

    juce::AudioProcessorValueTreeState parameters;
    ParameterRouting& routing() noexcept { return routing_; }
    void dispatchMidiActions();

    // Extended commercial workflow settings, zero-latency PDC, MIDI panic & Patch Library
    const suite::ExtendedSettings& extendedSettings() const noexcept { return extendedSettings_; }
    void applyExtendedSettings(const suite::ExtendedSettings& s);
    void setZeroLatencyMode(bool enabled);
    [[nodiscard]] bool isZeroLatencyMode() const noexcept { return zeroLatencyMode_.load(std::memory_order_acquire); }
    [[nodiscard]] int desiredLatencySamples() const noexcept {
        return isZeroLatencyMode() ? 0 : openedmkick::core::KickEngine::kLatencySamples;
    }
    void triggerPanic() noexcept { panicPending_.store(true, std::memory_order_release); }
    [[nodiscard]] float currentPitchBendSemitones() const noexcept { return livePitchBendSemitones_.load(std::memory_order_relaxed); }
    suite::PatchBankManager& patchManager() noexcept { return patchManager_; }
    const suite::MtsEspClient& mtsClient() const noexcept { return mtsClient_; }
    bool loadPatchRecord(const suite::PatchRecord& rec);
    bool saveCurrentPatchToUserBank(const juce::String& name, const juce::String& bankId = {});
    bool createUserPatchBank(const juce::String& name);
    bool renameUserPatchBank(const juce::String& bankId, const juce::String& newName);
    bool duplicateUserPatchBank(const juce::String& bankId);
    bool deleteUserPatchBank(const juce::String& bankId);
    bool importPatchFile(const juce::File& file);
    bool exportPatchPackZip(const juce::File& destZip);
    void initDefaultPatch();
    void revertToSavedPatch();
    void mutateCurrentPatch(float amount);
    void copyPatchToClipboard();
    bool pastePatchFromClipboard();
    void syncLatencyIfNeeded();
    void refreshPatchBanks();

    std::atomic<float> displayPeak{ 0.0f };
    std::atomic<float> displayAutoPhase{ 0.0f };
    std::atomic<float> displayBeatPhase{ 0.0f };
    std::atomic<float> displayBpm{ 128.0f };
    std::atomic<float> displayBeatsPerBar{ 4.0f };
    std::atomic<float> displayMidiHz{ openedmkick::core::kBaseKickHz };
    std::atomic<int> displayMidiNote{ openedmkick::core::kDefaultMidiNote };
    std::atomic<float> displayVelocity{ 1.0f };
    std::atomic<bool> displayReversing{ false };
    std::atomic<uint32_t> displayTriggerCount{ 0 };

private:
    void timerCallback() override;
    void syncRtSettingsFromExtended() noexcept;
    void populateFactoryPatchBank();
    openedmkick::core::EngineSettings currentEngineSettings() const noexcept;
    void syncSequencerPresets(
        const std::array<openedmkick::core::AutoSlotSettings, openedmkick::core::kNumAutoSlots>& slots);
    [[nodiscard]] juce::ValueTree buildSoundTree(bool includeMidi = false);
    bool recallSound(const void* data, int sizeInBytes, bool loadCompareSlots, bool forceCustom);
    bool changeSound(const juce::String& name, const std::function<bool()>& change);
    void publishUserSample(std::vector<float> samples, double sampleRate, juce::String name);
    void selectClickSource(const float*& data, int& length, double& rate) const noexcept;
    [[nodiscard]] juce::MemoryBlock encodeTree(const juce::ValueTree& tree) const;
    friend struct SoundSwapAction;

    void syncEditorSequencer() const;
    openedmkick::core::AutoSlotSettings hostAutoSlotSettings(int) const;
    void adoptDisplayedPattern();
    void publishPatterns();
    struct PatternSnapshot {
        openedmkick::core::AutoSequencer sequencer;
        std::array<int, openedmkick::core::kNumAutoSlots> presets{};
        std::array<int, openedmkick::core::kNumAutoSlots> bars{};
    };

    struct AutoSlotParams {
        std::atomic<float>* bars;
        std::atomic<float>* fillPreset;
        std::atomic<float>* grid;
        std::atomic<float>* tailShorten;
        std::atomic<float>* crushSweep;
    };

    struct LayerParams {
        std::atomic<float>* enabled;
        std::atomic<float>* sound;
        std::atomic<float>* gain;
        std::atomic<float>* transpose;
        std::atomic<float>* decay;
        std::atomic<float>* highPass;
        std::atomic<float>* lowPass;
        std::atomic<float>* velocityCurve;
        std::atomic<float>* velocityTimbre;
        std::atomic<float>* keyLow;
        std::atomic<float>* keyHigh;
        std::atomic<float>* velocityLow;
        std::atomic<float>* velocityHigh;
        std::atomic<float>* toneScale;
        std::atomic<float>* sweepScale;
        std::atomic<float>* solo;
        std::atomic<float>* pan;
        std::atomic<float>* invertPolarity;
    };

    struct ParameterValues {
        std::atomic<float>* sweepOctaves;
        std::atomic<float>* sweepMs;
        std::atomic<float>* sweepShape;
        std::atomic<float>* snapOctaves;
        std::atomic<float>* snapMs;
        std::atomic<float>* bodyTone;
        std::atomic<float>* knockHz;
        std::atomic<float>* knockDb;
        std::atomic<float>* toneHz;
        std::atomic<float>* subLevel;
        std::atomic<float>* startPhase;
        std::atomic<float>* clickType;
        std::atomic<float>* clickLevel;
        std::atomic<float>* clickHz;
        std::atomic<float>* clickMs;
        std::atomic<float>* attackMs;
        std::atomic<float>* holdMs;
        std::atomic<float>* decayMs;
        std::atomic<float>* decayShape;
        std::atomic<float>* lowCutHz;
        std::atomic<float>* clockSync;
        std::atomic<float>* tempoBpm;
        std::atomic<float>* timeSignature;
        std::atomic<float>* reverseMode;
        std::atomic<float>* reverseMix;
        std::atomic<float>* distType;
        std::atomic<float>* distDrive;
        std::atomic<float>* distTone;
        std::atomic<float>* distMix;
        std::atomic<float>* compThresh;
        std::atomic<float>* compRatio;
        std::atomic<float>* compAttack;
        std::atomic<float>* compRelease;
        std::atomic<float>* compMakeup;
        std::atomic<float>* compMix;
        std::atomic<float>* reverbSize;
        std::atomic<float>* reverbDecay;
        std::atomic<float>* reverbDamp;
        std::atomic<float>* reverbGate;
        std::atomic<float>* reverbMix;
        std::atomic<float>* highPass;
        std::atomic<float>* lowPass;
        std::atomic<float>* highPassVelocity;
        std::atomic<float>* lowPassVelocity;
        std::atomic<float>* highPassSyncEnabled;
        std::atomic<float>* highPassSyncRate;
        std::atomic<float>* lowPassSyncEnabled;
        std::atomic<float>* lowPassSyncRate;
        std::atomic<float>* output;
        std::atomic<float>* limiter;
        std::atomic<float>* ceiling;
        std::atomic<float>* ampEnabled;
        std::atomic<float>* ampAttackMs;
        std::atomic<float>* ampDecayMs;
        std::atomic<float>* ampSustain;
        std::atomic<float>* ampReleaseMs;
        std::atomic<float>* reverseEnabled;
        std::atomic<float>* midiVolume;
        std::atomic<float>* midiExpression;
        std::atomic<float>* midiBrightness;
        std::atomic<float>* highPassMidi;
        std::atomic<float>* lowPassMidi;
        std::atomic<float>* subOctave;
        std::atomic<float>* clickPunch;
        std::atomic<float>* stereoWidth;
        std::atomic<float>* eqLowFreq;
        std::atomic<float>* eqLowDb;
        std::atomic<float>* eqMidFreq;
        std::atomic<float>* eqMidDb;
        std::atomic<float>* eqHighFreq;
        std::atomic<float>* eqHighDb;
        std::atomic<float>* keyTracking;
        std::atomic<float>* bodyModel;
        std::atomic<float>* bodyColor;
        std::atomic<float>* bodyFold;
        std::atomic<float>* bodyDamping;
        std::atomic<float>* bodyModelExtra;
        std::atomic<float>* bodyDetail;
        std::atomic<float>* subTailMs;
        std::atomic<float>* monoMode;
        std::atomic<float>* boxCutDb;
    };

    static constexpr size_t kMaxMidiEvents = 65536;
    static_assert(std::atomic<int>::is_always_lock_free);
    std::atomic<double> displayTailSeconds_{0};
    ParameterRouting routing_;
    ParameterValues values_;
    openedmkick::core::KickEngine engine_;
    mutable std::mutex stateMutex_;
    openedmkick::core::AutoSequencer audioBaseline_;
    std::array<int, 4> baselinePresets_{0, 1, 2, 3};
    std::array<int, 4> baselineBars_{4, 4, 4, 4};
    std::array<bool, 4> usesBaseline_{};
    std::array<std::atomic<float>*, 4> hostFillParams_{};
    std::array<std::atomic<float>*, 4> hostBarParams_{};
    mutable openedmkick::core::AutoSequencer editorSequencer_;
    mutable std::array<int, openedmkick::core::kNumAutoSlots> editorPresets_{ -1, -1, -1, -1 };
    mutable std::array<int, openedmkick::core::kNumAutoSlots> editorBars_{};
    std::array<PatternSnapshot, 3> patternSnapshots_;
    std::atomic<int> middlePattern_{1};
    int writePattern_ = 0;
    int readPattern_ = 2;
    std::array<int, openedmkick::core::kNumAutoSlots> lastSlotPreset_{ -1, -1, -1, -1 };
    std::array<int, openedmkick::core::kNumAutoSlots> lastSlotBars_{ 0, 0, 0, 0 };
    std::atomic<bool> auditionPending_{ false };
    std::atomic<bool> restoredCustomState_{ false };
    mutable std::mutex userPresetMutex_;
    juce::String userPresetName_;
    std::atomic<bool> presetEdited_{ false };
    struct UserSampleSlot {
        std::vector<float> samples;
        double sampleRate = 44100.0;
        juce::String name;
    };
    std::array<UserSampleSlot, 3> userSlots_{};
    std::atomic<int> userPublished_{ 0 };
    mutable std::atomic<int> userAudioSeen_{ 0 };
    suite::AbCompare ab_;
    std::unique_ptr<suite::ParameterUndo> history_;
    double preparedRate_ = 48000.0;
    std::vector<openedmkick::core::MidiInputEvent> midiEventScratch_;
    int currentProgram_ = 0;
    suite::ExtendedSettings extendedSettings_;
    suite::MtsEspClient mtsClient_;
    suite::TuningTable tuningTable_;
    suite::PatchBankManager patchManager_;
    std::atomic<bool> zeroLatencyMode_{ false };
    std::atomic<bool> latencyUpdatePending_{ false };
    int reportedLatency_ = openedmkick::core::KickEngine::kLatencySamples;
    std::atomic<bool> panicPending_{ false };
    std::atomic<int> rtMidiChannel_{ 0 };
    std::atomic<bool> rtIgnoreProgramChange_{ false };
    std::atomic<float> rtVelocityCurve_{ 0.0f };
    std::atomic<int> rtPitchBendRange_{ 2 };
    std::atomic<bool> rtSustainInverted_{ false };
    std::atomic<float> rtMasterTuneCents_{ 0.0f };
    std::atomic<int> rtScaleRoot_{ 0 };
    std::atomic<int> rtScaleType_{ 0 };
    std::atomic<float> livePitchBendSemitones_{ 0.0f };
    int midiBankMsb_ = 0;
    int midiBankLsb_ = 0;
    std::atomic<int> pendingMidiProgram_{ -1 };
    juce::MemoryBlock patchClipboard_;
    juce::File userBanksRoot_;
    suite::LastSessionState lastSession_{ *this, "openEDMKick" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OpenEdmKickProcessor)
};
