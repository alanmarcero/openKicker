#include "PluginProcessor.h"

#include "Parameters.h"
#include "PluginEditor.h"
#include "Presets.h"
#include "suite/WavFile.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ranges>
#include <juce_audio_formats/juce_audio_formats.h>

namespace core = openedmkick::core;
namespace params = openedmkick::params;

OpenEdmKickProcessor::OpenEdmKickProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "openEDMKick", params::createParameterLayout()),
      routing_(parameters),
      values_([this] {
          const auto raw = [this](const juce::String& id) { return routing_.effectiveRaw(id); };
          return ParameterValues{
              raw(params::kSweepOctaves), raw(params::kSweepMs), raw(params::kSweepShape),
              raw(params::kSnapOctaves), raw(params::kSnapMs), raw(params::kBodyTone),
              raw(params::kKnockHz),
              raw(params::kKnockDb), raw(params::kToneHz),
              raw(params::kSubLevel), raw(params::kStartPhase), raw(params::kClickType),
              raw(params::kClickLevel), raw(params::kClickHz), raw(params::kClickMs),
              raw(params::kAttackMs), raw(params::kHoldMs), raw(params::kDecayMs),
              raw(params::kDecayShape), raw(params::kLowCutHz),
              raw(params::kClockSync), raw(params::kTempoBpm), raw(params::kTimeSignature),
              raw(params::kReverseMode), raw(params::kReverseMix),
              raw(params::kDistType), raw(params::kDistDrive), raw(params::kDistTone), raw(params::kDistMix),
              raw(params::kCompThresh), raw(params::kCompRatio), raw(params::kCompAttack),
              raw(params::kCompRelease), raw(params::kCompMakeup), raw(params::kCompMix),
              raw(params::kReverbSize), raw(params::kReverbDecay), raw(params::kReverbDamp),
              raw(params::kReverbGate), raw(params::kReverbMix),
              raw(params::kHighPass), raw(params::kLowPass),
              raw(params::kHighPassVelocity), raw(params::kLowPassVelocity),
              raw(params::kHighPassSyncEnabled),
              raw(params::kHighPassSyncRate), raw(params::kLowPassSyncEnabled), raw(params::kLowPassSyncRate),
              raw(params::kOutput),
              raw(params::kLimiterEnabled), raw(params::kCeiling),
              raw(params::kAmpEnabled), raw(params::kAmpAttack), raw(params::kAmpDecay), raw(params::kAmpSustain), raw(params::kAmpRelease), raw(params::kReverseEnabled), raw(params::kMidiVolume), raw(params::kMidiExpression), raw(params::kMidiBrightness), raw(params::kHighPassMidi), raw(params::kLowPassMidi),
              raw(params::kSubOctave), raw(params::kClickPunch), raw(params::kStereoWidth),
              raw(params::kEqLowFreq), raw(params::kEqLowDb), raw(params::kEqMidFreq),
              raw(params::kEqMidDb), raw(params::kEqHighFreq), raw(params::kEqHighDb),
              raw(params::kKeyTracking), raw(params::kBodyModel), raw(params::kBodyColor), raw(params::kBodyFold),
              raw(params::kBodyDamping), raw(params::kBodyModelExtra), raw(params::kBodyDetail), raw(params::kSubTailMs),
              raw(params::kMonoMode), raw(params::kBoxCutDb)
          };
      }()) {
    setLatencySamples(core::KickEngine::kLatencySamples);
    reportedLatency_ = core::KickEngine::kLatencySamples;
    (void)suite::StandaloneAudioBridge::instance();
    extendedSettings_.qwertyCaptureEnabled = (wrapperType == wrapperType_Standalone);
    if (wrapperType != wrapperType_Undefined)
        extendedSettings_.loadDefaults("openEDMKick");
    syncRtSettingsFromExtended();
    userBanksRoot_ = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                         .getChildFile("Alan Marcero")
                         .getChildFile("openEDMKick")
                         .getChildFile("UserBanks");
    patchManager_ = suite::PatchBankManager("openEDMKick");
    if (wrapperType != wrapperType_Undefined)
        patchManager_.loadDatabase();
    populateFactoryPatchBank();
    engine_.prepare(48000.0);
    openedmkick::presets::apply(openedmkick::presets::factoryPresets().front(), parameters);
    history_ = std::make_unique<suite::ParameterUndo>(*this);
    history_->captureContext = [this] {
        const std::scoped_lock lock(userPresetMutex_);
        return suite::EditContext{ currentProgram_, restoredCustomState_.load(), userPresetName_, presetEdited_.load() };
    };
    history_->restoreContext = [this](const suite::EditContext& context) {
        currentProgram_ = context.program;
        restoredCustomState_.store(context.custom);
        {
            const std::scoped_lock lock(userPresetMutex_);
            userPresetName_ = context.presetName;
        }
        presetEdited_.store(context.edited);
    };
    history_->onParameterChange = [this] { presetEdited_.store(true); };
    ab_.seed(captureSoundState());
    routing_.onActionAssigned = [this] { if (!isTimerRunning() && juce::MessageManager::getInstanceWithoutCreating() != nullptr) startTimerHz(30); };
    if (wrapperType != wrapperType_Undefined && juce::MessageManager::getInstanceWithoutCreating() != nullptr)
        startTimerHz(30);
    lastSession_.initialize();
    syncLatencyIfNeeded();
}

OpenEdmKickProcessor::~OpenEdmKickProcessor() {
    stopTimer();
    lastSession_.shutdown();
}

void OpenEdmKickProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const std::scoped_lock lock(stateMutex_);
    preparedRate_ = sampleRate;
    engine_.prepare(sampleRate);
    midiEventScratch_.reserve(kMaxMidiEvents);
    syncLatencyIfNeeded();
    juce::ignoreUnused(samplesPerBlock);
}

void OpenEdmKickProcessor::timerCallback() {
    dispatchMidiActions();
    syncLatencyIfNeeded();
}

void OpenEdmKickProcessor::syncLatencyIfNeeded() {
    const int desired = desiredLatencySamples();
    latencyUpdatePending_.store(false, std::memory_order_release);
    if (desired == reportedLatency_) return;
    reportedLatency_ = desired;
    setLatencySamples(desired);
}

void OpenEdmKickProcessor::syncRtSettingsFromExtended() noexcept {
    zeroLatencyMode_.store(extendedSettings_.rt.zeroLatencyMode, std::memory_order_release);
    rtMidiChannel_.store(extendedSettings_.rt.midiChannelFilter, std::memory_order_relaxed);
    rtIgnoreProgramChange_.store(extendedSettings_.rt.ignoreProgramChange, std::memory_order_relaxed);
    rtVelocityCurve_.store(extendedSettings_.rt.velocityCurve, std::memory_order_relaxed);
    const int pb = extendedSettings_.rt.pitchBendRangeOverride > 0 ? extendedSettings_.rt.pitchBendRangeOverride : 2;
    rtPitchBendRange_.store(std::clamp(pb, 1, 48), std::memory_order_relaxed);
    rtSustainInverted_.store(extendedSettings_.rt.sustainInverted, std::memory_order_relaxed);
    const double a4Cents = 1200.0 * std::log2(std::clamp(extendedSettings_.rt.masterTuneA4Hz, 415.0, 466.0) / 440.0);
    rtMasterTuneCents_.store(static_cast<float>(a4Cents + extendedSettings_.rt.masterTuneCents), std::memory_order_relaxed);
    rtScaleRoot_.store(extendedSettings_.rt.scaleLockRoot, std::memory_order_relaxed);
    rtScaleType_.store(extendedSettings_.rt.scaleLockType, std::memory_order_relaxed);
    latencyUpdatePending_.store(true, std::memory_order_release);
}

void OpenEdmKickProcessor::applyExtendedSettings(const suite::ExtendedSettings& s) {
    extendedSettings_ = s;
    syncRtSettingsFromExtended();
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr || mm->isThisTheMessageThread())
        syncLatencyIfNeeded();
    lastSession_.markDirty();
}

void OpenEdmKickProcessor::setZeroLatencyMode(bool enabled) {
    extendedSettings_.rt.zeroLatencyMode = enabled;
    zeroLatencyMode_.store(enabled, std::memory_order_release);
    latencyUpdatePending_.store(true, std::memory_order_release);
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr || mm->isThisTheMessageThread())
        syncLatencyIfNeeded();
    lastSession_.markDirty();
}

void OpenEdmKickProcessor::dispatchMidiActions() {
    const int pendingProg = pendingMidiProgram_.exchange(-1, std::memory_order_acq_rel);
    if (pendingProg >= 0 && pendingProg < getNumPrograms())
        setCurrentProgram(pendingProg);

    juce::String id;
    while (routing_.popAction(id)) {
        if (auto* editor = dynamic_cast<OpenEdmKickEditor*>(getActiveEditor())) {
            if (editor->performMidiAction(id)) continue;
        }
        if (id == "panic") {
            triggerPanic();
            continue;
        }
        if (id == "prevPreset" || id == "nextPreset") {
            const int direction = id == "nextPreset" ? 1 : -1;
            setCurrentProgram((getCurrentProgram() + direction + getNumPrograms()) % getNumPrograms());
        }
        if (id == "undo") undo();
        if (id == "redo") redo();
        if (id == "abA") selectAbSlot(0);
        if (id == "abB") selectAbSlot(1);
        if (id == "copyAtoB") copyAbSlot(true);
        if (id == "copyBtoA") copyAbSlot(false);
        if (id == "dragHit") {
            const auto file = renderHitToTemporaryWav();
            if (file.existsAsFile()) file.revealToUser();
        }
    }
}

bool OpenEdmKickProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

openedmkick::core::KickSettings OpenEdmKickProcessor::currentSynthSettings() const noexcept {
    const auto choice = [](const std::atomic<float>* value) { return static_cast<int>(value->load()); };
    const int additionalModel = std::clamp(choice(values_.bodyModelExtra), 0, 9);
    const int bodyModel = additionalModel > 0 ? 5 + additionalModel : std::clamp(choice(values_.bodyModel), 0, 5);
    return openedmkick::core::KickSettings{
        values_.sweepOctaves->load(), values_.sweepMs->load(), values_.sweepShape->load(),
        values_.snapOctaves->load(), values_.snapMs->load(), values_.bodyTone->load(),
        values_.knockHz->load(), values_.knockDb->load(),
        values_.toneHz->load(), values_.subLevel->load(), values_.startPhase->load(),
        static_cast<openedmkick::core::ClickType>(std::clamp(choice(values_.clickType), 0, 5)), values_.clickLevel->load(),
        values_.clickHz->load(), values_.clickMs->load(), values_.attackMs->load(),
        values_.holdMs->load(), values_.decayMs->load(), values_.decayShape->load(),
        values_.lowCutHz->load(),
        values_.ampEnabled->load() > 0.5f, values_.ampAttackMs->load(), values_.ampDecayMs->load(),
        values_.ampSustain->load(), values_.ampReleaseMs->load(),
        values_.subOctave->load(), values_.clickPunch->load(), values_.keyTracking->load(),
        static_cast<core::KickBodyModel>(bodyModel),
        values_.bodyColor->load(), values_.bodyFold->load(), values_.bodyDamping->load(),
        values_.bodyDetail->load(), values_.subTailMs->load(), values_.boxCutDb->load()
    };
}

std::array<openedmkick::core::DrumLayerSettings, openedmkick::core::kNumSoundLayers>
OpenEdmKickProcessor::currentLayerSettings() const noexcept {
    return {{ { true, openedmkick::core::DrumSoundType::kick, 1.0f, 0.0f, 300.0f } }};
}

juce::AudioProcessorParameter* OpenEdmKickProcessor::getBypassParameter() const {
    return nullptr;
}

core::EngineSettings OpenEdmKickProcessor::currentEngineSettings() const noexcept {
    const auto isOn = [](const std::atomic<float>* value) { return value->load() > 0.5f; };
    const auto choice = [](const std::atomic<float>* value) { return static_cast<int>(value->load()); };
    core::EngineSettings settings{};
    settings.synth = currentSynthSettings();
    settings.layers = currentLayerSettings();
    settings.effects = core::EffectSettings{
        static_cast<core::ReverseSyncMode>(std::clamp(choice(values_.reverseMode), 0, 4)),
        values_.reverseMix->load(),
        static_cast<core::DistortionType>(std::clamp(choice(values_.distType), 0, 3)),
        values_.distDrive->load(), values_.distTone->load(), values_.distMix->load(),
        core::CompressorSettings{
            values_.compThresh->load(), values_.compRatio->load(), values_.compAttack->load(),
            values_.compRelease->load(), values_.compMakeup->load(), values_.compMix->load()
        },
        values_.reverbSize->load(), values_.reverbDecay->load(), values_.reverbDamp->load(),
        values_.reverbGate->load(), values_.reverbMix->load(),
        juce::Decibels::decibelsToGain(values_.output->load()), isOn(values_.limiter),
        juce::Decibels::decibelsToGain(values_.ceiling->load()), values_.highPass->load(),
        values_.lowPass->load(), isOn(values_.highPassSyncEnabled), choice(values_.highPassSyncRate),
        isOn(values_.lowPassSyncEnabled), choice(values_.lowPassSyncRate),
        values_.reverseEnabled->load() > 0.5f, values_.midiVolume->load(), values_.midiExpression->load(), values_.midiBrightness->load(), values_.highPassMidi->load() > 0.5f, values_.lowPassMidi->load() > 0.5f,
        values_.stereoWidth->load(),
        core::ThreeBandEqSettings{
            values_.eqLowFreq->load(), values_.eqLowDb->load(),
            values_.eqMidFreq->load(), values_.eqMidDb->load(),
            values_.eqHighFreq->load(), values_.eqHighDb->load()
        },
        zeroLatencyMode_.load(std::memory_order_acquire),
        values_.highPassVelocity->load(),
        values_.lowPassVelocity->load()
    };
    const int signature = choice(values_.timeSignature);
    settings.manualBpm = isOn(values_.clockSync) ? 0 : static_cast<double>(values_.tempoBpm->load());
    settings.manualBeatsPerBar = (!isOn(values_.clockSync) || signature != 0) ? params::beatsPerBarForSignature(signature) : 0;
    settings.monoMode = isOn(values_.monoMode);
    settings.assignedControllers = routing_.assignedControllers();
    settings.pitchBendSemitones = livePitchBendSemitones_.load(std::memory_order_relaxed);
    settings.masterTuneCents = rtMasterTuneCents_.load(std::memory_order_relaxed);

    return settings;
}

void OpenEdmKickProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    if (panicPending_.exchange(false, std::memory_order_acq_rel)) {
        engine_.panic();
        livePitchBendSemitones_.store(0.0f, std::memory_order_relaxed);
        routing_.clearPerformance();
    }
    const auto choice = [](const std::atomic<float>* value) { return static_cast<int>(value->load()); };
    auto settings = currentEngineSettings();

    const double manualBpm = static_cast<double>(values_.tempoBpm->load());
    const int signatureChoice = choice(values_.timeSignature);
    const double manualBeatsPerBar = params::beatsPerBarForSignature(signatureChoice);
    const core::Transport transport = [&] {
        auto* playHead = getPlayHead();
        if (playHead == nullptr) return core::Transport{ manualBpm, std::nullopt, manualBeatsPerBar, true };
        const auto position = playHead->getPosition();
        if (!position.hasValue()) return core::Transport{ manualBpm, std::nullopt, manualBeatsPerBar, true };
        const double bpm = position->getBpm().orFallback(manualBpm);
        double beatsPerBar = manualBeatsPerBar;
        if (signatureChoice == 0 && position->getTimeSignature().hasValue()) {
            const auto signature = *position->getTimeSignature();
            if (signature.numerator > 0 && signature.denominator > 0)
                beatsPerBar = static_cast<double>(signature.numerator) * (4.0 / static_cast<double>(signature.denominator));
        }
        const bool playing = position->getIsPlaying();
        if (!playing || !position->getPpqPosition().hasValue())
            return core::Transport{ bpm, std::nullopt, beatsPerBar, playing };
        return core::Transport{ bpm, *position->getPpqPosition(), beatsPerBar, true };
    }();

    const int chFilter = rtMidiChannel_.load(std::memory_order_relaxed);
    const bool ignorePc = rtIgnoreProgramChange_.load(std::memory_order_relaxed);
    const float velCurve = rtVelocityCurve_.load(std::memory_order_relaxed);
    const int pbRange = rtPitchBendRange_.load(std::memory_order_relaxed);
    const bool sustainInv = rtSustainInverted_.load(std::memory_order_relaxed);
    const int scaleRoot = rtScaleRoot_.load(std::memory_order_relaxed);
    const auto scaleType = static_cast<suite::ScaleLockType>(rtScaleType_.load(std::memory_order_relaxed));

    midiEventScratch_.clear();
    const int lastSample = std::max(0, buffer.getNumSamples() - 1);
    std::ranges::for_each(midi, [&](const juce::MidiMessageMetadata& metadata) {
        if (midiEventScratch_.size() >= kMaxMidiEvents - 2) return;
        const auto message = metadata.getMessage();
        if (chFilter > 0 && message.getChannel() > 0 && message.getChannel() != chFilter) return;
        const int sample = std::clamp(metadata.samplePosition, 0, lastSample);
        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f) {
            const int rawNote = message.getNoteNumber();
            const int note = (scaleType == suite::ScaleLockType::Off)
                ? rawNote
                : suite::applyScaleLock(rawNote, scaleRoot, scaleType);
            const float velocity = suite::shapeCurve01(message.getFloatVelocity(), velCurve);
            midiEventScratch_.emplace_back(core::MidiTrigger{ sample, note, velocity, false, message.getChannel() });
            displayMidiNote.store(note, std::memory_order_relaxed);
            displayMidiHz.store(core::kickFundamentalHz(note), std::memory_order_relaxed);
            displayVelocity.store(velocity, std::memory_order_relaxed);
            return;
        }
        if (message.isNoteOff()) {
            const int rawNote = message.getNoteNumber();
            const int note = (scaleType == suite::ScaleLockType::Off)
                ? rawNote
                : suite::applyScaleLock(rawNote, scaleRoot, scaleType);
            midiEventScratch_.emplace_back(core::MidiNoteOff{sample, note, message.getChannel()});
            return;
        }
        if (message.isPitchWheel()) {
            const float norm = (static_cast<float>(message.getPitchWheelValue()) - 8192.0f) / 8192.0f;
            const float semis = norm * static_cast<float>(pbRange);
            livePitchBendSemitones_.store(semis, std::memory_order_relaxed);
            settings.pitchBendSemitones = semis;
            return;
        }
        if (message.isProgramChange()) {
            if (!ignorePc) {
                const int bank = (midiBankMsb_ * 128 + midiBankLsb_) * 128;
                const int target = bank + message.getProgramChangeNumber();
                const int numProgs = static_cast<int>(openedmkick::presets::factoryPresets().size());
                if (numProgs > 0)
                    pendingMidiProgram_.store(std::clamp(target, 0, numProgs - 1), std::memory_order_release);
                routing_.clearPerformance();
            }
            return;
        }
        if (!message.isController()) return;
        const int controller = message.getControllerNumber();
        int value = message.getControllerValue();
        const bool learning = routing_.isLearning();
        const bool isBankCc = controller == 0 || controller == 32;
        if (isBankCc && !learning && !routing_.assignedControllers()[static_cast<size_t>(controller)]) {
            if (controller == 0) midiBankMsb_ = value;
            if (controller == 32) midiBankLsb_ = value;
            return;
        }
        if (controller == 64 && sustainInv) value = 127 - value;
        if (controller == 121) {
            livePitchBendSemitones_.store(0.0f, std::memory_order_relaxed);
            settings.pitchBendSemitones = 0.0f;
        }
        midiEventScratch_.emplace_back(core::MidiCcEvent{ sample, controller, value });
        if (routing_.captureActionCc(controller, value)) {
            midiEventScratch_.emplace_back(core::MidiTrigger{ sample, core::kDefaultMidiNote, 1.0f, true });
            displayMidiNote.store(core::kDefaultMidiNote, std::memory_order_relaxed);
            displayMidiHz.store(core::kBaseKickHz, std::memory_order_relaxed);
            displayVelocity.store(1.0f, std::memory_order_relaxed);
        }
    });

    if (auditionPending_.exchange(false)) {
        const auto afterSampleZero = std::upper_bound(midiEventScratch_.begin(), midiEventScratch_.end(), 0,
            [](int sample, const core::MidiInputEvent& input) {
                return sample < std::visit([](const auto& event) { return event.sampleOffset; }, input);
            });
        midiEventScratch_.insert(afterSampleZero, core::MidiTrigger{ 0, core::kDefaultMidiNote, 1.0f, true });
        displayMidiNote.store(core::kDefaultMidiNote, std::memory_order_relaxed);
        displayMidiHz.store(core::kBaseKickHz, std::memory_order_relaxed);
        displayVelocity.store(1.0f, std::memory_order_relaxed);
    }

    core::MidiRouting routing{
        this,
        [](void* context, int cc, int value, core::EngineSettings& current) noexcept {
            auto& processor = *static_cast<OpenEdmKickProcessor*>(context);
            if (cc == 121) processor.routing_.clearPerformance();
            if (processor.routing_.applyCc(cc, value) || cc == 121)
                current = processor.currentEngineSettings();
        },
        [](void* context) noexcept { static_cast<OpenEdmKickProcessor*>(context)->routing_.saveSample(); },
        [](void* context, core::EngineSettings& current) noexcept {
            auto& processor = *static_cast<OpenEdmKickProcessor*>(context);
            processor.routing_.restoreSample();
            current = processor.currentEngineSettings();
        },
        nullptr
    };
    buffer.clear();
    engine_.process(settings, transport, {}, buffer.getArrayOfWritePointers(),
                    buffer.getNumChannels(), buffer.getNumSamples(), {}, midiEventScratch_, routing);
    auto& bridge = suite::StandaloneAudioBridge::instance();
    if (buffer.getNumChannels() > 0 && buffer.getNumSamples() > 0) {
        float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
        bridge.mixMetronomeIfEnabled(buffer.getWritePointer(0), right, buffer.getNumSamples(), preparedRate_);
        // The recorder reads two channels, so mono sends its channel twice.
        const float* recorded[] = { buffer.getReadPointer(0), right != nullptr ? right : buffer.getReadPointer(0) };
        bridge.tapAudioBlock(recorded, 2, buffer.getNumSamples());
    }
    displayTailSeconds_.store(engine_.remainingTailSeconds());
    // The editor takes the peak with exchange, so keep the highest block peak until it reads.
    const float blockPeak = engine_.currentPeak();
    float unread = displayPeak.load(std::memory_order_relaxed);
    while (blockPeak > unread && !displayPeak.compare_exchange_weak(unread, blockPeak, std::memory_order_relaxed)) {}
    displayAutoPhase.store(engine_.currentAutoPhase());
    if (transport.isPlaying || settings.manualBpm > 0)
        displayBeatPhase.store(engine_.currentBeatPhase(), std::memory_order_relaxed);
    displayBpm.store(static_cast<float>(engine_.currentBpm()));
    displayBeatsPerBar.store(static_cast<float>(transport.beatsPerBar));
    displayReversing.store(engine_.isVoiceReversing());
    displayTriggerCount.store(engine_.triggerSerial(), std::memory_order_relaxed);
}

void OpenEdmKickProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    processBlock(buffer, midi);
    buffer.clear();
    displayPeak.store(0);
}

juce::AudioProcessorEditor* OpenEdmKickProcessor::createEditor() {
    return new OpenEdmKickEditor(*this);
}

int OpenEdmKickProcessor::getNumPrograms() {
    return static_cast<int>(openedmkick::presets::factoryPresets().size());
}

void OpenEdmKickProcessor::setCurrentProgram(int index) {
    const auto& presets = openedmkick::presets::factoryPresets();
    if (index < 0 || index >= static_cast<int>(presets.size())) return;
    auto* manager = juce::MessageManager::getInstanceWithoutCreating();
    const bool record = history_ != nullptr && manager != nullptr && manager->isThisTheMessageThread();
    if (record) history_->beginGroup("Preset");
    {
        const std::scoped_lock lock(stateMutex_);
        currentProgram_ = index;
        const auto locked = routing_.lockedValues();
        const bool lockMaster = extendedSettings_.rt.lockMasterSection;
        const float prevOut = lockMaster && parameters.getParameter(params::kOutput) ? parameters.getParameter(params::kOutput)->getValue() : 0.0f;
        const float prevLim = lockMaster && parameters.getParameter(params::kLimiterEnabled) ? parameters.getParameter(params::kLimiterEnabled)->getValue() : 0.0f;
        const float prevCeil = lockMaster && parameters.getParameter(params::kCeiling) ? parameters.getParameter(params::kCeiling)->getValue() : 0.0f;
        openedmkick::presets::apply(presets[static_cast<size_t>(index)], parameters);
        routing_.restoreLocked(locked);
        if (lockMaster) {
            if (auto* p = parameters.getParameter(params::kOutput)) p->setValueNotifyingHost(prevOut);
            if (auto* p = parameters.getParameter(params::kLimiterEnabled)) p->setValueNotifyingHost(prevLim);
            if (auto* p = parameters.getParameter(params::kCeiling)) p->setValueNotifyingHost(prevCeil);
        }
        restoredCustomState_.store(false);
        {
            const std::scoped_lock presetLock(userPresetMutex_);
            userPresetName_ = {};
        }
        presetEdited_.store(false);
    }
    if (record) history_->endGroup();
    juce::AudioProcessorListener::ChangeDetails details;
    details.programChanged = true;
    details.nonParameterStateChanged = true;
    updateHostDisplay(details);
    lastSession_.markDirty();
}

juce::String OpenEdmKickProcessor::presetName() {
    if (!restoredCustomState_.load()) return getProgramName(currentProgram_);
    const std::scoped_lock lock(userPresetMutex_);
    return userPresetName_;
}

juce::String OpenEdmKickProcessor::presetDisplayName() {
    const auto name = presetName();
    if (name.isEmpty()) return "Custom sound";
    return name + (presetEdited_.load() ? " *" : "");
}

void OpenEdmKickProcessor::setUserPreset(const juce::String& name) {
    restoredCustomState_.store(true);
    {
        const std::scoped_lock lock(userPresetMutex_);
        userPresetName_ = name;
    }
    presetEdited_.store(false);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    lastSession_.markDirty();
}

const juce::String OpenEdmKickProcessor::getProgramName(int index) {
    const auto& presets = openedmkick::presets::factoryPresets();
    if (index < 0 || index >= static_cast<int>(presets.size())) return {};
    return presets[static_cast<size_t>(index)].name;
}

juce::ValueTree OpenEdmKickProcessor::buildSoundTree(bool includeMidi) {
    auto state = parameters.copyState();
    routing_.writeState(state, includeMidi);
    state.setProperty("program", currentProgram_, nullptr);
    state.setProperty("presetCatalogVersion", openedmkick::presets::kCatalogVersion, nullptr);
    state.setProperty("programCustom", restoredCustomState_.load(), nullptr);
    {
        const std::scoped_lock lock(userPresetMutex_);
        state.setProperty("presetName", userPresetName_, nullptr);
    }
    state.setProperty("presetEdited", presetEdited_.load(), nullptr);
    state.removeChild(state.getChildWithName("LayerPatterns"), nullptr);
    state.removeChild(state.getChildWithName("ClickSample"), nullptr);
    return state;
}

juce::MemoryBlock OpenEdmKickProcessor::encodeTree(const juce::ValueTree& tree) const {
    juce::MemoryBlock block;
    if (auto xml = tree.createXml()) copyXmlToBinary(*xml, block);
    return block;
}

juce::MemoryBlock OpenEdmKickProcessor::captureSoundState() {
    const std::scoped_lock lock(stateMutex_);
    return encodeTree(buildSoundTree());
}

void OpenEdmKickProcessor::getStateInformation(juce::MemoryBlock& destData) {
    const std::scoped_lock lock(stateMutex_);
    ab_.setSlot(ab_.active(), encodeTree(buildSoundTree()));
    auto state = buildSoundTree(true);
    state.setProperty("abSlot", ab_.active(), nullptr);
    const auto& other = ab_.slot(1 - ab_.active());
    if (other.getSize() > 0) state.setProperty("abOther", other.toBase64Encoding(), nullptr);
    if (auto xml = state.createXml()) {
        if (auto ext = extendedSettings_.toXml())
            xml->addChildElement(ext.release());
        copyXmlToBinary(*xml, destData);
    }
}

bool OpenEdmKickProcessor::recallSound(const void* data, int sizeInBytes, bool loadCompareSlots, bool forceCustom) {
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(parameters.state.getType())) return false;
    auto state = juce::ValueTree::fromXml(*xml);
    // Saving appends this block again, so drop the restored copies.
    while (state.getChildWithName("OpenAMExtendedSettings").isValid())
        state.removeChild(state.getChildWithName("OpenAMExtendedSettings"), nullptr);
    const auto renameId = [&](const char* from, const char* to) {
        if (auto legacy = state.getChildWithProperty("id", from); legacy.isValid()
            && !state.getChildWithProperty("id", to).isValid())
            legacy.setProperty("id", to, nullptr);
    };
    renameId("limiter", params::kLimiterEnabled);
    renameId("output", params::kOutput);
    renameId("ceiling", params::kCeiling);
    std::ranges::for_each(getParameters(), [&](juce::AudioProcessorParameter* parameter) {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
        if (ranged != nullptr && !state.getChildWithProperty("id", ranged->paramID).isValid()) {
            juce::ValueTree value("PARAM");
            value.setProperty("id", ranged->paramID, nullptr);
            value.setProperty("value", ranged->convertFrom0to1(ranged->getDefaultValue()), nullptr);
            state.appendChild(value, nullptr);
        }
    });
    const bool hasCurrentCatalog = static_cast<int>(state.getProperty("presetCatalogVersion", 0)) == openedmkick::presets::kCatalogVersion;
    currentProgram_ = hasCurrentCatalog
        ? std::clamp(static_cast<int>(state.getProperty("program", 0)), 0,
                     static_cast<int>(openedmkick::presets::factoryPresets().size()) - 1)
        : 0;
    restoredCustomState_.store(
        !hasCurrentCatalog || static_cast<bool>(state.getProperty("programCustom", false)));
    if (forceCustom) restoredCustomState_.store(true);
    const bool prevLock = extendedSettings_.rt.lockMasterSection;
    const float prevDb = extendedSettings_.rt.masterVolumeDb;
    const int prevLimMode = extendedSettings_.rt.limiterMode;
    const float prevLimCeil = extendedSettings_.rt.limiterCeilingDb;
    const float prevOut = prevLock && parameters.getParameter(params::kOutput) ? parameters.getParameter(params::kOutput)->getValue() : 0.0f;
    const float prevLimOn = prevLock && parameters.getParameter(params::kLimiterEnabled) ? parameters.getParameter(params::kLimiterEnabled)->getValue() : 0.0f;
    const float prevCeil = prevLock && parameters.getParameter(params::kCeiling) ? parameters.getParameter(params::kCeiling)->getValue() : 0.0f;
    parameters.replaceState(state);
    if (prevLock) {
        if (auto* p = parameters.getParameter(params::kOutput)) p->setValueNotifyingHost(prevOut);
        if (auto* p = parameters.getParameter(params::kLimiterEnabled)) p->setValueNotifyingHost(prevLimOn);
        if (auto* p = parameters.getParameter(params::kCeiling)) p->setValueNotifyingHost(prevCeil);
    }
    // replaceState skips a bool whose raw value rounds to the restored value.
    std::ranges::for_each(getParameters(), [](juce::AudioProcessorParameter* parameter) {
        if (auto* toggle = dynamic_cast<juce::AudioParameterBool*>(parameter)) parameter->setValue(toggle->get() ? 1.0f : 0.0f);
    });
    routing_.restoreState(state, loadCompareSlots);
    {
        const std::scoped_lock lock(userPresetMutex_);
        userPresetName_ = state.getProperty("presetName").toString();
    }
    presetEdited_.store(state.getProperty("presetEdited", false));
    {
        const std::scoped_lock lock(stateMutex_);
        if (loadCompareSlots) {
            // Older builds appended a copy on every save, so the newest block is the last one.
            juce::XmlElement* extXml = nullptr;
            for (auto* copy : xml->getChildWithTagNameIterator("OpenAMExtendedSettings")) extXml = copy;
            if (extXml != nullptr) {
                extendedSettings_.fromXml(extXml);
                if (prevLock) {
                    extendedSettings_.rt.lockMasterSection = true;
                    extendedSettings_.rt.masterVolumeDb = prevDb;
                    extendedSettings_.rt.limiterMode = prevLimMode;
                    extendedSettings_.rt.limiterCeilingDb = prevLimCeil;
                }
                syncRtSettingsFromExtended();
            }
            const auto sound = encodeTree(buildSoundTree());
            juce::MemoryBlock other;
            if (state.hasProperty("abOther")) other.fromBase64Encoding(state.getProperty("abOther").toString());
            if (other.getSize() > 0) {
                const int slot = static_cast<int>(state.getProperty("abSlot", 0)) == 0 ? 0 : 1;
                ab_.setActive(slot);
                ab_.setSlot(slot, sound);
                ab_.setSlot(1 - slot, other);
            } else {
                ab_.seed(sound);
            }
        }
    }
    if (loadCompareSlots) {
        auto* mm = juce::MessageManager::getInstanceWithoutCreating();
        if (mm == nullptr || mm->isThisTheMessageThread())
            syncLatencyIfNeeded();
    }
    return true;
}

void OpenEdmKickProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (lastSession_.shouldIgnoreIncomingState()) return;
    bool ok = false;
    {
        auto suppressDirty = lastSession_.suppressMarkingDirty();
        ok = recallSound(data, sizeInBytes, true, false);
        if (ok && history_ != nullptr) {
            history_->clear();
            history_->selectHistory(abSlot());
        }
    }
    if (ok)
        lastSession_.onExternalStateRestored();
}

struct SoundSwapAction : public juce::UndoableAction {
    SoundSwapAction(OpenEdmKickProcessor& processor, juce::MemoryBlock before, juce::MemoryBlock after)
        : processor_(processor), before_(std::move(before)), after_(std::move(after)) {}

    bool perform() override {
        if (first_) {
            first_ = false;
            return true;
        }
        return processor_.recallSound(after_.getData(), static_cast<int>(after_.getSize()), false, false);
    }

    bool undo() override {
        return processor_.recallSound(before_.getData(), static_cast<int>(before_.getSize()), false, false);
    }

    int getSizeInUnits() override { return 1; }

    OpenEdmKickProcessor& processor_;
    juce::MemoryBlock before_;
    juce::MemoryBlock after_;
    bool first_ = true;
};

bool OpenEdmKickProcessor::undo() { return history_ != nullptr && history_->undo(); }
bool OpenEdmKickProcessor::redo() { return history_ != nullptr && history_->redo(); }
bool OpenEdmKickProcessor::canUndo() const { return history_ != nullptr && history_->canUndo(); }
bool OpenEdmKickProcessor::canRedo() const { return history_ != nullptr && history_->canRedo(); }

void OpenEdmKickProcessor::selectAbSlot(int slot) {
    const int next = slot == 0 ? 0 : 1;
    if (next == ab_.active()) return;
    juce::MemoryBlock restored;
    {
        const std::scoped_lock lock(stateMutex_);
        ab_.setSlot(ab_.active(), encodeTree(buildSoundTree()));
        ab_.setActive(next);
        restored = ab_.slot(next);
    }
    if (restored.getSize() > 0)
        recallSound(restored.getData(), static_cast<int>(restored.getSize()), false, false);
    if (history_ != nullptr) history_->selectHistory(next);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    lastSession_.markDirty();
}

void OpenEdmKickProcessor::copyAbSlot(bool aToB) {
    const int source = aToB ? 0 : 1;
    const int destination = aToB ? 1 : 0;
    juce::MemoryBlock copied;
    bool apply = false;
    {
        const std::scoped_lock lock(stateMutex_);
        ab_.setSlot(ab_.active(), encodeTree(buildSoundTree()));
        copied = ab_.slot(source);
        ab_.setSlot(destination, copied);
        apply = ab_.active() == destination;
    }
    if (apply && copied.getSize() > 0) recallSound(copied.getData(), static_cast<int>(copied.getSize()), false, false);
    if (history_ != nullptr) history_->clearHistory(destination);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    lastSession_.markDirty();
}

bool OpenEdmKickProcessor::applySoundState(const juce::MemoryBlock& state, const juce::String& userPresetName) {
    return changeSound("Sound", [&] {
        const bool isUserPreset = userPresetName.isNotEmpty();
        const auto locked = isUserPreset ? routing_.lockedValues() : std::vector<ParameterRouting::LockedValue>{};
        if (!recallSound(state.getData(), static_cast<int>(state.getSize()), false, isUserPreset)) return false;
        if (isUserPreset) {
            routing_.restoreLocked(locked);
            for (const auto& entry : locked) routing_.setLocked(entry.entry->parameter->paramID, true);
            setUserPreset(userPresetName);
        }
        return true;
    });
}

// Records the change as one undo step when it runs on the message thread.
bool OpenEdmKickProcessor::changeSound(const juce::String& name, const std::function<bool()>& change) {
    auto* manager = juce::MessageManager::getInstanceWithoutCreating();
    const bool record = history_ != nullptr && manager != nullptr && manager->isThisTheMessageThread();
    juce::MemoryBlock before;
    if (record) before = captureSoundState();
    if (!change()) return false;
    if (!record) return true;
    history_->manager().beginNewTransaction(name);
    history_->manager().perform(new SoundSwapAction(*this, std::move(before), captureSoundState()));
    return true;
}

bool OpenEdmKickProcessor::renderCurrentHit(juce::AudioBuffer<float>& destination) const {
    constexpr double rate = hitSampleRate;
    core::KickEngine engine;
    engine.prepare(rate);
    auto settings = currentEngineSettings();
    settings.autoEnabled = false;
    // With Host Sync on, the live engine plays at the host tempo, so render at the last tempo it used.
    const float tempo = values_.clockSync->load() > 0.5f ? displayBpm.load() : values_.tempoBpm->load();
    const double bpm = std::clamp(static_cast<double>(tempo), 40.0, 240.0);
    const int signature = std::clamp(static_cast<int>(values_.timeSignature->load()), 0,
                                     static_cast<int>(params::kTimeSignatures.size()) - 1);
    const double beats = params::beatsPerBarForSignature(signature);
    const int note = std::clamp(displayMidiNote.load(), 0, 127);
    float velocity = displayVelocity.load();
    if (!(velocity > 0.0f)) velocity = 1.0f;
    constexpr int block = 256;
    const int maximum = static_cast<int>(rate * 8.0);
    juce::AudioBuffer<float> rendered(2, maximum);
    rendered.clear();
    int written = 0;
    int silent = 0;
    bool started = false;
    while (written + block <= maximum) {
        float* channels[]{ rendered.getWritePointer(0) + written, rendered.getWritePointer(1) + written };
        if (!started) {
            const core::Transport transport{ bpm, 0.0, beats, true };
            const std::array<core::MidiTrigger, 1> trigger{{ { 0, note, velocity, false, 0 } }};
            engine.process(settings, transport, trigger, channels, 2, block);
            started = true;
        } else {
            const core::Transport transport{ bpm, std::nullopt, beats, true };
            engine.process(settings, transport, {}, channels, 2, block);
        }
        const float magnitude = std::max(rendered.getMagnitude(0, written, block), rendered.getMagnitude(1, written, block));
        written += block;
        const bool tail = engine.remainingTailSeconds() > 0.003 || engine.activeNoteCount() > 0;
        if (magnitude < 1.0e-4f && !tail) silent += block;
        else silent = 0;
        if (written > static_cast<int>(rate * 0.05) && silent > static_cast<int>(rate * 0.05)) break;
    }
    const int keep = std::clamp(written - std::max(0, silent - static_cast<int>(rate * 0.02)), block, written);
    // Skip the limiter delay, so that the hit starts on the first sample.
    const int delay = settings.effects.zeroLatencyLimiter ? 0 : core::KickEngine::kLatencySamples;
    destination.setSize(2, keep - delay);
    for (int channel = 0; channel < 2; ++channel)
        destination.copyFrom(channel, 0, rendered, channel, delay, keep - delay);
    return destination.getNumSamples() > 0;
}

juce::File OpenEdmKickProcessor::renderHitToTemporaryWav() const {
    juce::AudioBuffer<float> hit;
    if (!renderCurrentHit(hit)) return {};
    auto directory = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("openKicker-hits");
    if (!directory.createDirectory()) return {};
    const auto cutoff = juce::Time::getCurrentTime() - juce::RelativeTime::hours(12.0);
    const auto staleHits = directory.findChildFiles(juce::File::findFiles, false, "openKicker-*.wav");
    std::ranges::for_each(staleHits, [&](const auto& old) {
        if (old.getLastModificationTime() < cutoff) old.deleteFile();
    });
    const int note = std::clamp(displayMidiNote.load(), 0, 127);
    const auto noteText = juce::String(core::noteName(note).data()) + juce::String(core::noteOctave(note));
    const auto file = directory.getChildFile("openKicker-" + noteText.replaceCharacter('#', 's') + "-"
        + juce::String(juce::Time::currentTimeMillis()) + ".wav");
    if (!suite::writeStereoWav(file, hit, hitSampleRate, 24)) return {};
    return file;
}

void OpenEdmKickProcessor::populateFactoryPatchBank() {
    std::vector<suite::BankRecord> banks;
    suite::BankRecord factoryBank;
    factoryBank.id = "factory";
    factoryBank.name = "Factory Kicks";
    factoryBank.kind = suite::BankKind::Factory;
    factoryBank.readOnly = true;
    factoryBank.originalIndex = 0;

    const auto& factory = openedmkick::presets::factoryPresets();
    factoryBank.patches.reserve(factory.size());
    for (size_t i = 0; i < factory.size(); ++i) {
        suite::PatchRecord rec;
        rec.uri = "factory::" + juce::String(static_cast<int>(i));
        rec.bankId = factoryBank.id;
        rec.bankIndex = 0;
        rec.slotIndex = static_cast<int>(i);
        rec.name = factory[i].name;
        const juce::String family = rec.name.upToFirstOccurrenceOf(" / ", false, false);
        rec.nativeCategory = family.isNotEmpty() ? family : "Kick";
        rec.stdCategory = "Percussion/Drum";
        rec.readOnly = true;
        juce::String hashSeed = rec.name;
        for (const auto& [k, v] : factory[i].values)
            hashSeed << "|" << k << "=" << juce::String(v, 4);
        rec.contentHash = suite::fnv1a64(hashSeed.toRawUTF8(), hashSeed.getNumBytesAsUTF8());
        factoryBank.patches.push_back(std::move(rec));
    }
    banks.push_back(std::move(factoryBank));

    // User Banks directory (plus legacy Presets folder as User Bank 1)
    const auto scanUserBank = [&](const juce::String& bankId, const juce::String& bankName, const juce::File& folder, int idx) {
        suite::BankRecord bank;
        bank.id = bankId;
        bank.name = bankName;
        bank.kind = suite::BankKind::User;
        bank.readOnly = false;
        bank.originalIndex = idx;
        bank.folderPath = folder;
        if (folder.isDirectory()) {
            auto files = folder.findChildFiles(juce::File::findFiles, false, "*.oekpreset;*.fxp");
            files.sort();
            int slot = 0;
            for (const auto& f : files) {
                suite::PatchRecord rec;
                rec.uri = bankId + "::" + f.getFileNameWithoutExtension();
                rec.bankId = bankId;
                rec.bankIndex = idx;
                rec.slotIndex = slot++;
                rec.name = f.getFileNameWithoutExtension();
                rec.nativeCategory = bankName;
                rec.stdCategory = "Percussion/Drum";
                rec.readOnly = false;
                rec.sourceFile = f;
                juce::MemoryBlock bytes;
                if (f.loadFileAsData(bytes) && bytes.getSize() > 0)
                    rec.contentHash = suite::fnv1a64(bytes.getData(), bytes.getSize());
                bank.patches.push_back(std::move(rec));
            }
        }
        banks.push_back(std::move(bank));
    };

    const auto legacyPresetsDir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                      .getChildFile("Alan Marcero")
                                      .getChildFile("openEDMKick")
                                      .getChildFile("Presets");
    scanUserBank("user_default", "User Presets", legacyPresetsDir, 1);

    if (userBanksRoot_.isDirectory()) {
        int idx = 2;
        for (const auto& sub : userBanksRoot_.findChildFiles(juce::File::findDirectories, false)) {
            scanUserBank("user_" + sub.getFileName(), sub.getFileName(), sub, idx++);
        }
    }
    patchManager_.setBanks(std::move(banks));
}

void OpenEdmKickProcessor::refreshPatchBanks() {
    populateFactoryPatchBank();
}

bool OpenEdmKickProcessor::loadPatchRecord(const suite::PatchRecord& rec) {
    if (rec.bankId == "factory") {
        if (rec.slotIndex < 0 || rec.slotIndex >= getNumPrograms()) return false;
        setCurrentProgram(rec.slotIndex);
        patchManager_.recordRecent(rec.uri);
        return true;
    }
    if (!rec.sourceFile.existsAsFile()) return false;
    return importPatchFile(rec.sourceFile);
}

bool OpenEdmKickProcessor::saveCurrentPatchToUserBank(const juce::String& name, const juce::String& bankId) {
    const auto clean = name.trim().replaceCharacters("/\\:*?\"<>|", "_________");
    if (clean.isEmpty()) return false;
    juce::File folder = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                            .getChildFile("Alan Marcero")
                            .getChildFile("openEDMKick")
                            .getChildFile("Presets");
    for (const auto& b : patchManager_.banks()) {
        if (!b.readOnly && b.id == bankId && b.folderPath != juce::File()) {
            folder = b.folderPath;
            break;
        }
    }
    if (!folder.createDirectory()) return false;
    const auto state = captureSoundState();
    if (state.getSize() == 0) return false;
    const auto dest = folder.getChildFile(clean + ".oekpreset");
    if (!dest.replaceWithData(state.getData(), state.getSize())) return false;
    setUserPreset(clean);
    populateFactoryPatchBank();
    return true;
}

bool OpenEdmKickProcessor::createUserPatchBank(const juce::String& name) {
    const auto clean = name.trim().replaceCharacters("/\\:*?\"<>|", "_________");
    if (clean.isEmpty()) return false;
    if (!userBanksRoot_.createDirectory()) return false;
    if (!userBanksRoot_.getChildFile(clean).createDirectory()) return false;
    populateFactoryPatchBank();
    return true;
}

bool OpenEdmKickProcessor::renameUserPatchBank(const juce::String& bankId, const juce::String& newName) {
    const auto clean = newName.trim().replaceCharacters("/\\:*?\"<>|", "_________");
    if (clean.isEmpty() || bankId == "factory" || bankId == "user_default") return false;
    for (const auto& b : patchManager_.banks()) {
        if (b.id != bankId || b.readOnly || !b.folderPath.isDirectory()) continue;
        const auto target = b.folderPath.getSiblingFile(clean);
        if (target.exists()) return false;
        if (!b.folderPath.moveFileTo(target)) return false;
        populateFactoryPatchBank();
        return true;
    }
    return false;
}

bool OpenEdmKickProcessor::duplicateUserPatchBank(const juce::String& bankId) {
    if (bankId == "factory") return false;
    for (const auto& b : patchManager_.banks()) {
        if (b.id != bankId || !b.folderPath.isDirectory()) continue;
        if (!userBanksRoot_.createDirectory()) return false;
        const auto target = userBanksRoot_.getNonexistentChildFile(b.name + " Copy", "");
        if (!b.folderPath.copyDirectoryTo(target)) return false;
        populateFactoryPatchBank();
        return true;
    }
    return false;
}

bool OpenEdmKickProcessor::deleteUserPatchBank(const juce::String& bankId) {
    if (bankId == "factory" || bankId == "user_default") return false;
    for (const auto& b : patchManager_.banks()) {
        if (b.id != bankId || b.readOnly || !b.folderPath.isDirectory()) continue;
        if (!b.folderPath.deleteRecursively()) return false;
        populateFactoryPatchBank();
        return true;
    }
    return false;
}

bool OpenEdmKickProcessor::importPatchFile(const juce::File& file) {
    if (!file.existsAsFile()) return false;
    const auto ext = file.getFileExtension().toLowerCase();
    if (ext == ".zip") {
        const auto dest = userBanksRoot_.getChildFile(file.getFileNameWithoutExtension());
        std::vector<juce::File> extracted;
        if (!suite::PatchBankManager::extractZipToFolder(file, dest, extracted)) return false;
        populateFactoryPatchBank();
        return true;
    }
    if (ext == ".fxp") {
        juce::MemoryBlock chunk;
        juce::String patchName;
        if (!suite::PatchBankManager::readFxpChunk(file, patchName, chunk)) return false;
        return applySoundState(chunk, patchName.isNotEmpty() ? patchName : file.getFileNameWithoutExtension());
    }
    juce::MemoryBlock bytes;
    if (!file.loadFileAsData(bytes) || bytes.getSize() == 0) return false;
    return applySoundState(bytes, file.getFileNameWithoutExtension());
}

bool OpenEdmKickProcessor::exportPatchPackZip(const juce::File& destZip) {
    std::vector<juce::File> files;
    for (const auto& b : patchManager_.banks()) {
        if (b.readOnly) continue;
        for (const auto& p : b.patches)
            if (p.sourceFile.existsAsFile()) files.push_back(p.sourceFile);
    }
    if (patchManager_.databaseFile().existsAsFile())
        files.push_back(patchManager_.databaseFile());
    if (files.empty()) {
        const auto tmp = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("openKicker-export-" + juce::String(juce::Time::currentTimeMillis()) + ".fxp");
        suite::PatchBankManager::writeFxpChunk(tmp, 0x4F65646Bu /* Oedk */, presetName(), captureSoundState());
        files.push_back(tmp);
        const bool ok = suite::PatchBankManager::exportFilesToZip(destZip, files);
        tmp.deleteFile();
        return ok;
    }
    return suite::PatchBankManager::exportFilesToZip(destZip, files);
}

void OpenEdmKickProcessor::initDefaultPatch() {
    changeSound("Init Patch", [this] {
        const auto locked = routing_.lockedValues();
        for (auto* p : getParameters()) {
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p)) {
                if (routing_.isLocked(ranged->paramID)) continue;
                if (extendedSettings_.rt.lockMasterSection
                    && (ranged->paramID == params::kOutput || ranged->paramID == params::kLimiterEnabled
                        || ranged->paramID == params::kCeiling))
                    continue;
                ranged->setValueNotifyingHost(ranged->getDefaultValue());
            }
        }
        routing_.restoreLocked(locked);
        setUserPreset("Init Kick");
        return true;
    });
}

void OpenEdmKickProcessor::revertToSavedPatch() {
    if (!restoredCustomState_.load()) {
        setCurrentProgram(currentProgram_);
        return;
    }
    const auto name = presetName();
    for (const auto& b : patchManager_.banks()) {
        for (const auto& p : b.patches) {
            if (p.name == name && p.sourceFile.existsAsFile()) {
                importPatchFile(p.sourceFile);
                return;
            }
        }
    }
}

void OpenEdmKickProcessor::mutateCurrentPatch(float amount) {
    changeSound("Mutate Patch", [this, amount] {
        suite::PatchBankManager::mutateApvtsParameters(
            parameters,
            amount,
            [this](const juce::String& id) { return routing_.isLocked(id); },
            [](const juce::String& id) {
                return id == params::kOutput || id == params::kLimiterEnabled || id == params::kCeiling;
            },
            static_cast<uint32_t>(juce::Time::getHighResolutionTicks()));
        presetEdited_.store(true);
        return true;
    });
}

void OpenEdmKickProcessor::copyPatchToClipboard() {
    patchClipboard_ = captureSoundState();
}

bool OpenEdmKickProcessor::pastePatchFromClipboard() {
    if (patchClipboard_.getSize() == 0) return false;
    return applySoundState(patchClipboard_, {});
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new OpenEdmKickProcessor();
}
