#include "KickEngine.h"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <type_traits>

namespace openedmkick::core {
namespace {

[[nodiscard]] float unit(float value) noexcept {
    return std::clamp(std::isfinite(value) ? value : 0.0f, 0.0f, 1.0f);
}

[[nodiscard]] float activationAmount(float amount, bool active) noexcept {
    const float normalized = unit(amount);
    if (active && normalized <= 0) return 1;
    return normalized;
}

[[nodiscard]] double safeTempo(double bpm) noexcept {
    return std::clamp(std::isfinite(bpm) ? bpm : 120.0, 20.0, 400.0);
}

} // namespace

void KickEngine::prepare(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    std::ranges::for_each(forwardVoices_, [this](KickVoice& voice) { voice.prepare(sampleRate_, false); });
    std::ranges::for_each(reverseVoices_, [this](KickVoice& voice) { voice.prepare(sampleRate_, true); });
    compressor_.prepare(sampleRate_);
    reverb_.prepare(sampleRate_);
    eq_.prepare(sampleRate_);
    limiter_.prepare(sampleRate_);

    const auto xoverLp = dsp::lowpassCoeffs(250.0, 0.7071067811865475, sampleRate_);
    const auto xoverHp = dsp::highpassCoeffs(250.0, 0.7071067811865475, sampleRate_);
    std::ranges::for_each(widthMidLp_, [&](dsp::Svf& stage) { stage.c = xoverLp; });
    std::ranges::for_each(widthSideLp_, [&](dsp::Svf& stage) { stage.c = xoverLp; });
    std::ranges::for_each(widthMidHp_, [&](dsp::Svf& stage) { stage.c = xoverHp; });
    std::ranges::for_each(widthSideHp_, [&](dsp::Svf& stage) { stage.c = xoverHp; });

    constexpr std::array<double, 4> delaysMs{ 1.13, 2.47, 4.19, 7.31 };
    constexpr std::array<float, 4> feedbacks{ 0.62f, -0.58f, 0.53f, -0.49f };
    std::ranges::for_each(std::views::iota(size_t{ 0 }, widthAllpass_.size()), [&](size_t idx) {
        const double totalDelay = std::max(1.25, delaysMs[idx] * 0.001 * sampleRate_);
        const auto intPart = static_cast<size_t>(std::max(1, static_cast<int>(std::floor(totalDelay - 0.2))));
        const double frac = std::clamp(totalDelay - static_cast<double>(intPart), 0.15, 1.25);
        auto& stage = widthAllpass_[idx];
        stage.intDelay = intPart;
        stage.thiranEta = static_cast<float>((1.0 - frac) / (1.0 + frac));
        stage.feedback = feedbacks[idx];
        stage.buffer.assign(intPart + 4u, 0.0f);
    });

    toneSmooth_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.012 * sampleRate_)));
    widthFadeStep_ = static_cast<float>(1.0 / (0.005 * sampleRate_));
    reset();
}

void KickEngine::reset() noexcept {
    fallbackPpq_ = 0.0;
    effectTailAllowance_ = 0;
    effectTailRemaining_ = 0;
    currentPeak_ = currentBeatPhase_ = 0.0f;
    std::ranges::for_each(forwardVoices_, [](KickVoice& voice) { voice.reset(); });
    std::ranges::for_each(reverseVoices_, [](KickVoice& voice) { voice.reset(); });
    sequencer_.reset();
    std::ranges::for_each(drive_, [](DistortionShaper& effect) { effect.reset(); });
    compressor_.reset();
    reverb_.reset();
    std::ranges::for_each(toneFilter_, [](ToneFilter& effect) { effect.reset(); });
    eq_.reset();
    limiter_.reset();
    std::ranges::for_each(widthMidLp_, [](dsp::Svf& stage) { stage.reset(); });
    std::ranges::for_each(widthMidHp_, [](dsp::Svf& stage) { stage.reset(); });
    std::ranges::for_each(widthSideLp_, [](dsp::Svf& stage) { stage.reset(); });
    std::ranges::for_each(widthSideHp_, [](dsp::Svf& stage) { stage.reset(); });
    std::ranges::for_each(widthAllpass_, [](ThiranSchroederStage& stage) { stage.reset(); });
    widthBlend_ = -1.0f;
    masterGain_ = -1.0f;
    smoothedHighPassHz_ = ToneFilter::kHighPassBypassHz;
    smoothedLowPassHz_ = ToneFilter::kLowPassBypassHz;
    lastVelocity_ = 1.0f;
    toneSnap_ = true;
    midiVolume_ = midiExpression_ = midiBrightness_ = 1.0f;
    reverseCcEnabled_ = highPassCcEnabled_ = lowPassCcEnabled_ = false;
    reverseArmed_ = false;
    lastPpqStep_ = 0.0;
    hasLastPpq_ = false;
    ampWasEnabled_ = false;
    monoWasEnabled_ = false;
    voiceNotes_.fill(0);
    voiceChannels_.fill(0);
    voiceAges_.fill(0);
    voiceSustained_.fill(false);
    sustainPedal_ = false;
    voiceCounter_ = 0;
}

void KickEngine::panic() noexcept {
    std::ranges::for_each(forwardVoices_, [](KickVoice& voice) { voice.reset(); });
    std::ranges::for_each(reverseVoices_, [](KickVoice& voice) { voice.reset(); });
    voiceNotes_.fill(0);
    voiceChannels_.fill(0);
    voiceAges_.fill(0);
    voiceSustained_.fill(false);
    sustainPedal_ = false;
    reverseArmed_ = false;
    std::ranges::for_each(drive_, [](DistortionShaper& effect) { effect.reset(); });
    compressor_.reset();
    reverb_.reset();
    std::ranges::for_each(toneFilter_, [](ToneFilter& effect) { effect.reset(); });
    eq_.reset();
    limiter_.reset();
    std::ranges::for_each(widthMidLp_, [](dsp::Svf& stage) { stage.reset(); });
    std::ranges::for_each(widthMidHp_, [](dsp::Svf& stage) { stage.reset(); });
    std::ranges::for_each(widthSideLp_, [](dsp::Svf& stage) { stage.reset(); });
    std::ranges::for_each(widthSideHp_, [](dsp::Svf& stage) { stage.reset(); });
    std::ranges::for_each(widthAllpass_, [](ThiranSchroederStage& stage) { stage.reset(); });
    effectTailRemaining_ = 0;
}

int KickEngine::activeNoteCount() const noexcept {
    int count = 0;
    for (size_t slot = 0; slot < kPolyphony; ++slot) {
        bool active = false;
        for (size_t layer = 0; layer < kNumSoundLayers; ++layer)
            active = active || forwardVoices_[slot * kNumSoundLayers + layer].isActive() || reverseVoices_[slot * kNumSoundLayers + layer].isActive();
        if (active) ++count;
    }
    return count;
}

double KickEngine::remainingTailSeconds() const noexcept {
    double remaining = 0;
    bool active = false;
    for (const auto& voice : forwardVoices_) { remaining = std::max(remaining, voice.remainingSeconds()); active = active || voice.isActive(); }
    for (const auto& voice : reverseVoices_) { remaining = std::max(remaining, voice.remainingSeconds()); active = active || voice.isActive(); }
    if (active) remaining += effectTailAllowance_;
    return std::max(remaining, static_cast<double>(effectTailRemaining_) / sampleRate_);
}

bool KickEngine::isVoiceReversing() const noexcept {
    return std::ranges::any_of(reverseVoices_, [](const KickVoice& voice) { return voice.isActive(); });
}

void KickEngine::resetSlot(size_t slot) noexcept {
    for (size_t layer = 0; layer < kNumSoundLayers; ++layer) {
        forwardVoices_[slot * kNumSoundLayers + layer].reset();
        reverseVoices_[slot * kNumSoundLayers + layer].reset();
    }
    voiceNotes_[slot] = 0;
    voiceChannels_[slot] = 0;
    voiceAges_[slot] = 0;
    voiceSustained_[slot] = false;
}

void KickEngine::synchronizePlaybackMode(bool ampEnabled, bool monoMode) noexcept {
    if (ampEnabled != ampWasEnabled_) {
        if (!ampEnabled) {
            for (size_t index = kNumSoundLayers; index < forwardVoices_.size(); ++index) {
                forwardVoices_[index].release();
                reverseVoices_[index].release();
            }
        }
        ampWasEnabled_ = ampEnabled;
    }
    if (monoMode != monoWasEnabled_) {
        if (monoMode) {
            size_t keepSlot = 0;
            uint64_t newestAge = 0;
            for (size_t slot = 0; slot < kPolyphony; ++slot) {
                bool active = false;
                for (size_t layer = 0; layer < kNumSoundLayers; ++layer) {
                    if (forwardVoices_[slot * kNumSoundLayers + layer].isActive()
                        || reverseVoices_[slot * kNumSoundLayers + layer].isActive()) {
                        active = true;
                        break;
                    }
                }
                if (active && voiceAges_[slot] >= newestAge) {
                    newestAge = voiceAges_[slot];
                    keepSlot = slot;
                }
            }
            for (size_t slot = 0; slot < kPolyphony; ++slot) {
                if (slot != keepSlot) resetSlot(slot);
            }
        }
        monoWasEnabled_ = monoMode;
    }
}

void KickEngine::triggerNote(
    const EngineSettings& settings,
    double samplePpq,
    double bpm,
    double beatsPerBar,
    int midiNote,
    float velocity,
    float effectiveTailMs,
    bool reverseCue, int onlyLayer, int midiChannel) noexcept {
    synchronizePlaybackMode(settings.synth.ampEnabled, settings.monoMode);
    velocity = unit(velocity);
    lastVelocity_ = velocity;
    reverb_.triggerGate();
    if (std::abs(settings.effects.highPassVelocity) > 0.001f || std::abs(settings.effects.lowPassVelocity) > 0.001f)
        toneSnap_ = true;
    KickSettings voiceSettings = settings.synth;
    voiceSettings.ampEnabled = voiceSettings.ampEnabled && midiChannel > 0;
    size_t voiceSlot = 0;
    if (voiceSettings.ampEnabled) {
        if (settings.monoMode) {
            voiceSlot = 1;
            for (size_t slot = 0; slot < kPolyphony; ++slot) {
                if (slot != voiceSlot) resetSlot(slot);
            }
        } else {
            const auto active = [&](size_t slot) {
                for (size_t layer = 0; layer < kNumSoundLayers; ++layer)
                    if (forwardVoices_[slot * kNumSoundLayers + layer].isActive() || reverseVoices_[slot * kNumSoundLayers + layer].isActive()) return true;
                return false;
            };
            bool found = false;
            for (size_t slot = 1; slot < kPolyphony; ++slot) {
                if (active(slot) && voiceNotes_[slot] == midiNote && voiceChannels_[slot] == midiChannel) { voiceSlot = slot; found = true; break; }
            }
            if (!found) {
                for (size_t slot = 1; slot < kPolyphony; ++slot) {
                    if (!active(slot)) { voiceSlot = slot; found = true; break; }
                }
            }
            if (!found) voiceSlot = static_cast<size_t>(std::min_element(voiceAges_.begin() + 1, voiceAges_.end()) - voiceAges_.begin());
            resetSlot(voiceSlot);
        }
        voiceNotes_[voiceSlot] = midiNote;
        voiceChannels_[voiceSlot] = midiChannel;
        voiceAges_[voiceSlot] = ++voiceCounter_;
        voiceSustained_[voiceSlot] = false;
    } else if (settings.monoMode) {
        for (size_t slot = 1; slot < kPolyphony; ++slot) resetSlot(slot);
    }
    if (effectiveTailMs > 0.0f) {
        const float attack = std::clamp(voiceSettings.attackMs, 0.05f, 10.0f);
        const float target = std::clamp(effectiveTailMs, 15.0f, hitLengthMs(settings.synth));
        voiceSettings.holdMs = std::min(std::clamp(voiceSettings.holdMs, 0.0f, 400.0f),
                                        std::max(0.0f, target - attack - 1.0f));
        voiceSettings.decayMs = std::clamp(target - attack - voiceSettings.holdMs, 1.0f, 1500.0f);
        if (voiceSettings.subTailMs > 0.0f) voiceSettings.subTailMs = std::min(voiceSettings.subTailMs, voiceSettings.decayMs);
    }
    ReverseSyncMode reverseMode = settings.effects.reverseMode;
    if ((reverseCcEnabled_ && !settings.assignedControllers[20]) || settings.effects.reverseEnabled)
        reverseMode = ReverseSyncMode::BeatEnd;
    const bool reverse = shouldTriggerReverse(reverseMode, reverseCue, samplePpq, beatsPerBar)
        && settings.effects.reverseMix > 0.001f;
    const auto mode = reverseMode == ReverseSyncMode::Off ? ReverseSyncMode::BeatEnd : reverseMode;
    double endPpq = samplePpq;
    int length = 0;
    if (reverse) {
        endPpq = reverseTargetPpq(mode, samplePpq, beatsPerBar);
        length = computeSyncedReverseSamples(mode, samplePpq, bpm, beatsPerBar, sampleRate_);
    }
    float reverseLevel = 0.0f;
    if (reverse && length > 0) reverseLevel = unit(settings.effects.reverseMix);
    const float forwardLevel = reverse && length > 0 ? 1.0f - reverseLevel : 1.0f;

    const float pitchOffsetSemitones = settings.pitchBendSemitones + settings.masterTuneCents * 0.01f;
    std::ranges::for_each(std::views::iota(size_t{ 0 }, static_cast<size_t>(kNumSoundLayers)), [&](size_t i) {
        if (onlyLayer >= 0 && i != static_cast<size_t>(onlyLayer)) return;
        DrumLayerSettings layer = settings.layers[i];
        if (std::abs(pitchOffsetSemitones) > 1.0e-5f)
            layer.transposeSemitones = std::clamp(layer.transposeSemitones + pitchOffsetSemitones, -24.0f, 24.0f);
        const size_t voiceIndex = voiceSlot * kNumSoundLayers + i;
        if (!layer.enabled || layer.gain <= 0.0001f) {
            forwardVoices_[voiceIndex].reset();
            reverseVoices_[voiceIndex].reset();
            return;
        }
        if (reverseLevel > 0.001f) {
            reverseVoices_[voiceIndex].startReverse(voiceSettings, midiNote, velocity, length, layer, reverseLevel);
        } else if (settings.monoMode) {
            reverseVoices_[voiceIndex].reset();
        }
        if (forwardLevel > 0.001f) {
            forwardVoices_[voiceIndex].start(voiceSettings, midiNote, velocity, layer, forwardLevel);
        }
        if (forwardLevel <= 0.001f) {
            forwardVoices_[voiceIndex].reset();
        }
    });

    if (reverseLevel > 0.001f && length > 0) {
        reverseArmed_ = true;
        reverseStartPpq_ = samplePpq;
        reverseEndPpq_ = endPpq;
    }
}

void KickEngine::process(
    const EngineSettings& inputSettings,
    const Transport& transport,
    std::span<const MidiTrigger> midiTriggers,
    float* const* channels,
    int numChannels,
    int numSamples,
    std::span<const MidiCcEvent> controlChanges,
    std::span<const MidiInputEvent> midiEvents, MidiRouting routing) noexcept {
    EngineSettings liveSettings = inputSettings;
    const EngineSettings& settings = liveSettings;
    if (channels == nullptr || numChannels <= 0 || numSamples <= 0) return;

    synchronizePlaybackMode(settings.synth.ampEnabled, settings.monoMode);
    const double hostBpm = safeTempo(transport.bpm);
    const double hostBeatsPerBar = std::clamp(std::isfinite(transport.beatsPerBar) ? transport.beatsPerBar : 4.0, 1.0, 16.0);
    const bool hostPpqAvailable = transport.ppqPosition.has_value() && std::isfinite(*transport.ppqPosition);
    double ppqCursor = hostPpqAvailable && settings.manualBpm <= 0 ? *transport.ppqPosition : fallbackPpq_;
    const auto division = [](int index) noexcept {
        return kSyncDivisionBeats[static_cast<size_t>(std::clamp(index, 0, static_cast<int>(kSyncDivisionBeats.size()) - 1))];
    };
    float peak = 0.0f;
    size_t midiCursor = 0;
    size_t ccCursor = 0;
    size_t noteCursor = 0;
    const auto eventOffset = [](const MidiInputEvent& event) noexcept {
        return std::visit([](const auto& value) { return value.sampleOffset; }, event);
    };
    int nextMidiSample = midiEvents.empty() ? numSamples : eventOffset(midiEvents.front());
    int nextCcSample = controlChanges.empty() ? numSamples : controlChanges.front().sampleOffset;
    int nextNoteSample = midiTriggers.empty() ? numSamples : midiTriggers.front().sampleOffset;
    // A host stop cancels reverses. While stopped, the internal clock runs them.
    const bool hostStopped = hostWasPlaying_ && !transport.isPlaying && settings.manualBpm <= 0;
    hostWasPlaying_ = transport.isPlaying;

    for (int sample = 0; sample < numSamples; ++sample) {
        double bpm = settings.manualBpm > 0 ? safeTempo(settings.manualBpm) : hostBpm;
        double beatsPerBar = settings.manualBeatsPerBar > 0 ? settings.manualBeatsPerBar : hostBeatsPerBar;
        double ppqPerSample = bpm / (60.0 * sampleRate_);
        const bool hostClock = hostPpqAvailable && settings.manualBpm <= 0;
        const double ppq = hostClock ? *transport.ppqPosition + static_cast<double>(sample) * hostBpm / (60.0 * sampleRate_) : ppqCursor;
        currentBeatPhase_ = static_cast<float>(ppq - std::floor(ppq));

        const double expectedPpqStep = lastPpqStep_ > 0.0 ? lastPpqStep_ : ppqPerSample;
        const double seekTolerance = std::max(1.0e-7, expectedPpqStep * 0.5);
        const bool seekedBack = hasLastPpq_ && ppq + 1.0e-7 < lastSamplePpq_;
        const bool seekedForward = hasLastPpq_ && ppq > lastSamplePpq_ + expectedPpqStep + seekTolerance;
        if (reverseArmed_ && ((hostStopped && sample == 0) || seekedBack || seekedForward || ppq >= reverseEndPpq_)) {
            std::ranges::for_each(reverseVoices_, [](KickVoice& voice) { voice.reset(); });
            reverseArmed_ = false;
        }
        hasLastPpq_ = true;
        lastSamplePpq_ = ppq;
        lastPpqStep_ = ppqPerSample;

        const auto applyControlChange = [&](const MidiCcEvent& cc) {
            if (cc.sampleOffset != sample) return;
            if (routing.apply != nullptr)
                routing.apply(routing.context, cc.controller, cc.value, liveSettings);
            const float value = std::clamp(cc.value, 0, 127) / 127.0f;
            switch (cc.controller) {
                case 7: midiVolume_ = value; break;
                case 11: midiExpression_ = value; break;
                case 74: midiBrightness_ = value; break;
                case 20: reverseCcEnabled_ = value >= 0.5f; break;
                case 21: highPassCcEnabled_ = value >= 0.5f; break;
                case 22: lowPassCcEnabled_ = value >= 0.5f; break;
                case 64:
                    if (!settings.assignedControllers[64]) {
                        const bool down = value >= 0.5f;
                        sustainPedal_ = down;
                        if (!down) {
                            for (size_t slot = 0; slot < kPolyphony; ++slot) {
                                if (!voiceSustained_[slot]) continue;
                                voiceSustained_[slot] = false;
                                for (size_t layer = 0; layer < kNumSoundLayers; ++layer) {
                                    forwardVoices_[slot * kNumSoundLayers + layer].release();
                                    reverseVoices_[slot * kNumSoundLayers + layer].release();
                                }
                            }
                        }
                    }
                    break;
                case 120:
                    panic();
                    break;
                case 121:
                    midiVolume_ = midiExpression_ = midiBrightness_ = 1.0f;
                    reverseCcEnabled_ = highPassCcEnabled_ = lowPassCcEnabled_ = false;
                    sustainPedal_ = false;
                    for (size_t slot = 0; slot < kPolyphony; ++slot) {
                        if (!voiceSustained_[slot]) continue;
                        voiceSustained_[slot] = false;
                        for (size_t layer = 0; layer < kNumSoundLayers; ++layer) {
                            forwardVoices_[slot * kNumSoundLayers + layer].release();
                            reverseVoices_[slot * kNumSoundLayers + layer].release();
                        }
                    }
                    break;
                case 123:
                    sustainPedal_ = false;
                    voiceSustained_.fill(false);
                    for (size_t i = 0; i < forwardVoices_.size(); ++i) {
                        if (settings.synth.ampEnabled) {
                            forwardVoices_[i].release();
                            reverseVoices_[i].release();
                        } else {
                            forwardVoices_[i].choke();
                            reverseVoices_[i].choke();
                        }
                    }
                    break;
                default: break;
            }
        };

        const auto triggerMidiNote = [&](const MidiTrigger& trigger) {
            if (trigger.sampleOffset != sample || trigger.velocity <= 0.0f) return;
            const int note = trigger.audition ? kDefaultMidiNote : trigger.noteNumber;
            ++triggerSerial_;
            const double noteBpm = settings.manualBpm > 0 ? safeTempo(settings.manualBpm) : hostBpm;
            const double noteMeter = settings.manualBeatsPerBar > 0 ? settings.manualBeatsPerBar : hostBeatsPerBar;
            triggerNote(settings, ppq, noteBpm, noteMeter, note, trigger.velocity, -1.0f, false, -1, trigger.audition ? 0 : trigger.midiChannel);
        };

        const float savedMidiVolume = midiVolume_;
        const float savedMidiExpression = midiExpression_;
        const float savedMidiBrightness = midiBrightness_;
        const bool savedReverseCcEnabled = reverseCcEnabled_;
        const bool savedHighPassCcEnabled = highPassCcEnabled_;
        const bool savedLowPassCcEnabled = lowPassCcEnabled_;
        const bool savedSustainPedal = sustainPedal_;

        const size_t midiBegin = midiCursor;
        while (midiCursor < midiEvents.size() && nextMidiSample <= sample) {
            ++midiCursor;
            if (midiCursor < midiEvents.size()) nextMidiSample = eventOffset(midiEvents[midiCursor]);
        }
        const auto sampleMidiEvents = midiEvents.subspan(midiBegin, midiCursor - midiBegin);
        if (midiEvents.empty()) {
            while (ccCursor < controlChanges.size() && nextCcSample <= sample) {
                applyControlChange(controlChanges[ccCursor]);
                ++ccCursor;
                if (ccCursor < controlChanges.size()) nextCcSample = controlChanges[ccCursor].sampleOffset;
            }
        }
        if (!sampleMidiEvents.empty()) {
            if (routing.save != nullptr) routing.save(routing.context);
            // Auto Mode sees all controllers at this sample; incoming notes retain their original CC order below.
            std::ranges::for_each(sampleMidiEvents, [&](const MidiInputEvent& inputEvent) {
                std::visit([&](const auto& event) {
                    if constexpr (std::is_same_v<std::decay_t<decltype(event)>, MidiCcEvent>)
                        applyControlChange(event);
                }, inputEvent);
            });
        }

        bpm = settings.manualBpm > 0 ? safeTempo(settings.manualBpm) : hostBpm;
        beatsPerBar = settings.manualBeatsPerBar > 0 ? settings.manualBeatsPerBar : hostBeatsPerBar;
        ppqPerSample = bpm / (60.0 * sampleRate_);
        currentBpm_ = bpm;
        if (routing.beforeAuto != nullptr && !sampleMidiEvents.empty()) routing.beforeAuto(routing.context, settings);

        if (midiEvents.empty()) {
            while (noteCursor < midiTriggers.size() && nextNoteSample <= sample) {
                triggerMidiNote(midiTriggers[noteCursor]);
                ++noteCursor;
                if (noteCursor < midiTriggers.size()) nextNoteSample = midiTriggers[noteCursor].sampleOffset;
            }
        }
        if (!sampleMidiEvents.empty()) {
            if (routing.restore != nullptr) routing.restore(routing.context, liveSettings);
            midiVolume_ = savedMidiVolume;
            midiExpression_ = savedMidiExpression;
            midiBrightness_ = savedMidiBrightness;
            reverseCcEnabled_ = savedReverseCcEnabled;
            highPassCcEnabled_ = savedHighPassCcEnabled;
            lowPassCcEnabled_ = savedLowPassCcEnabled;
            sustainPedal_ = savedSustainPedal;
            std::ranges::for_each(sampleMidiEvents, [&](const MidiInputEvent& inputEvent) {
                std::visit([&](const auto& event) {
                    if (event.sampleOffset != sample) return;
                    using Event = std::decay_t<decltype(event)>;
                    if constexpr (std::is_same_v<Event, MidiCcEvent>) {
                        if (event.controller != 120 && event.controller != 123) applyControlChange(event);
                        if (event.controller == 120 || event.controller == 123) {
                            sustainPedal_ = false;
                            if (routing.apply != nullptr)
                                routing.apply(routing.context, event.controller, event.value, liveSettings);
                        }
                    }
                    if constexpr (std::is_same_v<Event, MidiTrigger>) triggerMidiNote(event);
                    if constexpr (std::is_same_v<Event, MidiNoteOff>) {
                        for (size_t slot = 0; slot < kPolyphony; ++slot) {
                            if (voiceNotes_[slot] != event.noteNumber || voiceChannels_[slot] != event.midiChannel) continue;
                            if (sustainPedal_) {
                                voiceSustained_[slot] = true;
                                continue;
                            }
                            for (size_t layer = 0; layer < kNumSoundLayers; ++layer) {
                                forwardVoices_[slot * kNumSoundLayers + layer].release();
                                reverseVoices_[slot * kNumSoundLayers + layer].release();
                            }
                        }
                    }
                }, inputEvent);
            });
        }

        synchronizePlaybackMode(settings.synth.ampEnabled, settings.monoMode);
        const double finalBpm = settings.manualBpm > 0 ? safeTempo(settings.manualBpm) : hostBpm;
        ppqCursor = ppq + finalBpm / (60.0 * sampleRate_);
        currentBpm_ = finalBpm;
        lastPpqStep_ = finalBpm / (60.0 * sampleRate_);
        if (reverseArmed_ && std::abs(finalBpm - previousReverseBpm_) > 1.0e-8) {
            const int remaining = samplesUntilPpq(ppq, reverseEndPpq_, finalBpm, sampleRate_);
            for (auto& voice : reverseVoices_) voice.retimeReverse(remaining);
        }
        previousReverseBpm_ = finalBpm;
        std::array<float, 2> raw{};
        for (size_t i = 0; i < forwardVoices_.size(); ++i) {
            const float voice = forwardVoices_[i].nextSample() + reverseVoices_[i].nextSample();
            const auto& layer = settings.layers[i % kNumSoundLayers];
            if (!layer.enabled) continue;
            raw[0] += voice;
            raw[1] += voice;
        }
        const bool highPassSync = settings.effects.highPassSyncEnabled || settings.effects.highPassMidi
            || (highPassCcEnabled_ && !settings.assignedControllers[21]);
        const bool lowPassSync = settings.effects.lowPassSyncEnabled || settings.effects.lowPassMidi
            || (lowPassCcEnabled_ && !settings.assignedControllers[22]);
        const auto syncMotion = [&](int rateIndex) noexcept {
            const double grid = division(rateIndex);
            const double cycle = std::max(0.0, ppq) / grid;
            const float phase = static_cast<float>(cycle - std::floor(cycle));
            return 0.5f - 0.5f * std::cos(2.0f * std::numbers::pi_v<float> * phase);
        };
        const float hpBase = settings.effects.highPassHz;
        const float lpBase = settings.effects.lowPassHz;
        const auto velocityCutoff = [&](float baseHz, float minHz, float maxHz, float amount) noexcept {
            if (!std::isfinite(baseHz) || !std::isfinite(amount) || std::abs(amount) <= 0.001f) return baseHz;
            const float clamped = std::clamp(baseHz, minHz, maxHz);
            const float depth = std::clamp(std::abs(amount), 0.0f, 1.0f);
            if (amount > 0.0f) {
                const bool moveUp = clamped < maxHz - 1.0f;
                const float target = moveUp ? maxHz : minHz;
                const float weight = (moveUp ? lastVelocity_ : 1.0f - lastVelocity_) * depth;
                return std::exp(std::lerp(std::log(clamped), std::log(target), weight));
            }
            const bool moveDown = clamped > minHz + 1.0f;
            const float target = moveDown ? minHz : maxHz;
            const float weight = (moveDown ? lastVelocity_ : 1.0f - lastVelocity_) * depth;
            return std::exp(std::lerp(std::log(clamped), std::log(target), weight));
        };
        const float lpVelFloor = lpBase > ToneFilter::kLowPassSweepFloorHz + 1.0f
            ? ToneFilter::kLowPassSweepFloorHz : 40.0f;
        float highPassTarget = velocityCutoff(hpBase, ToneFilter::kHighPassBypassHz,
            ToneFilter::kHighPassSweepTopHz, settings.effects.highPassVelocity);
        float lowPassTarget = velocityCutoff(lpBase, lpVelFloor,
            ToneFilter::kLowPassBypassHz, settings.effects.lowPassVelocity);
        const float hpCeiling = highPassTarget > ToneFilter::kHighPassBypassHz + 0.5f
            ? highPassTarget : ToneFilter::kHighPassSweepTopHz;
        const float lpFloor = lowPassTarget < ToneFilter::kLowPassBypassHz - 1.0f
            ? lowPassTarget : ToneFilter::kLowPassSweepFloorHz;
        if (highPassSync)
            highPassTarget = ToneFilter::kHighPassBypassHz + syncMotion(settings.effects.highPassSyncDivision)
                * (hpCeiling - ToneFilter::kHighPassBypassHz);
        if (lowPassSync)
            lowPassTarget = ToneFilter::kLowPassBypassHz - syncMotion(settings.effects.lowPassSyncDivision)
                * (ToneFilter::kLowPassBypassHz - lpFloor);

        if (toneSnap_) {
            smoothedHighPassHz_ = highPassTarget;
            smoothedLowPassHz_ = lowPassTarget;
            toneSnap_ = false;
        } else {
            smoothedHighPassHz_ += toneSmooth_ * (highPassTarget - smoothedHighPassHz_);
            smoothedLowPassHz_ += toneSmooth_ * (lowPassTarget - smoothedLowPassHz_);
        }
        const float brightness = settings.assignedControllers[74] ? 1.0f : midiBrightness_;
        const float brightnessMax = 40.0f + brightness * settings.effects.midiBrightness
            * (ToneFilter::kLowPassBypassHz - 40.0f);
        const bool effectMemory = settings.effects.reverbMix > 0.001f || settings.effects.distMix > 0.001f
            || settings.effects.compressor.mix > 0.001f;
        const bool filterMemory = smoothedHighPassHz_ > ToneFilter::kHighPassBypassHz + 0.5f
            || std::min(smoothedLowPassHz_, brightnessMax) < ToneFilter::kLowPassBypassHz - 1
            || effectMemory;
        effectTailAllowance_ = filterMemory ? (settings.effects.reverbMix > 0.001f ? 1.2 : 0.5) : 0;
        for (size_t side = 0; side < static_cast<size_t>(std::min(2, numChannels)); ++side) {
            const float input = numChannels == 1 ? (raw[0] + raw[1]) * 0.5f : raw[side];
            float driven = input;
            if (settings.effects.distMix > 0.001f) {
                const float shaped = drive_[side].processSample(input, settings.effects.distType, settings.effects.distDrive,
                    settings.effects.distTone, sampleRate_);
                driven = input + settings.effects.distMix * (shaped - input);
            }
            float out = toneFilter_[side].process(driven, smoothedHighPassHz_, std::min(smoothedLowPassHz_, brightnessMax), sampleRate_);
            if (!std::isfinite(out)) out = 0.0f;
            channels[side][sample] = out;
        }
        if (numChannels > 1) {
            const float widthAmount = unit(settings.effects.stereoWidth);
            // The band split adds up to an allpass copy of the input, not the input. So the filters always run, and a
            // 5 ms fade moves between the input and the split when the width leaves or returns to 0.
            const float blendTarget = widthAmount > 0.001f ? 1.0f : 0.0f;
            if (widthBlend_ < 0.0f) widthBlend_ = blendTarget;
            widthBlend_ = std::clamp(blendTarget, widthBlend_ - widthFadeStep_, widthBlend_ + widthFadeStep_);
            const float midIn = 0.5f * (channels[0][sample] + channels[1][sample]);
            const float sideIn = 0.5f * (channels[0][sample] - channels[1][sample]);
            const float midLow = widthMidLp_[1].process(widthMidLp_[0].process(midIn));
            const float midHigh = widthMidHp_[1].process(widthMidHp_[0].process(midIn));
            const float sideLow = widthSideLp_[1].process(widthSideLp_[0].process(sideIn));
            const float sideHigh = widthSideHp_[1].process(widthSideHp_[0].process(sideIn));
            float decorrelated = midHigh;
            std::ranges::for_each(widthAllpass_, [&](ThiranSchroederStage& stage) {
                decorrelated = stage.process(decorrelated);
            });
            const float midOut = midLow + midHigh;
            const float sideOut = sideLow * (1.0f - widthAmount) + sideHigh + decorrelated * widthAmount * 0.62f;
            channels[0][sample] = std::lerp(channels[0][sample], midOut + sideOut, widthBlend_);
            channels[1][sample] = std::lerp(channels[1][sample], midOut - sideOut, widthBlend_);
        }
        {
            float dummyRight = channels[0][sample];
            float& rightRef = numChannels > 1 ? channels[1][sample] : dummyRight;
            compressor_.process(channels[0][sample], rightRef, settings.effects.compressor);
            reverb_.process(channels[0][sample], rightRef, settings.effects.reverbSize, settings.effects.reverbDecayMs,
                settings.effects.reverbDamp, settings.effects.reverbGateMs, settings.effects.reverbMix);
            eq_.process(channels[0][sample], rightRef, settings.effects.eq);
        }
        const float volume = settings.assignedControllers[7] ? 1.0f : midiVolume_;
        const float expression = settings.assignedControllers[11] ? 1.0f : midiExpression_;
        const float targetGain = settings.effects.outputGain * volume * expression
            * settings.effects.midiVolume * settings.effects.midiExpression;
        // A gain change ramps at the width fade step, 5 ms per unit of gain. Silence and the first sample after a reset apply at once.
        masterGain_ = masterGain_ < 0.0f || targetGain == 0.0f ? targetGain
            : std::clamp(targetGain, masterGain_ - widthFadeStep_, masterGain_ + widthFadeStep_);
        const float masterGain = masterGain_;
        std::ranges::for_each(std::views::iota(0, std::min(2, numChannels)), [&](int ch) {
            float scaled = channels[ch][sample] * masterGain;
            if (!std::isfinite(scaled)) scaled = 0.0f;
            if (std::abs(scaled) > 1.0e-8f && effectTailAllowance_ > 0) {
                effectTailRemaining_ = static_cast<int64_t>(std::ceil(effectTailAllowance_ * sampleRate_));
            }
            channels[ch][sample] = scaled;
        });
        if (effectTailRemaining_ > 0) --effectTailRemaining_;
        // The delay runs with the limiter off to match the reported latency.
        if (settings.effects.limiterEnabled || !settings.effects.zeroLatencyLimiter) {
            float* secondChannel = nullptr;
            if (numChannels > 1) secondChannel = channels[1] + sample;
            const std::array<float*, 2> frame{ channels[0] + sample, secondChannel };
            if (settings.effects.zeroLatencyLimiter)
                limiter_.processZeroLatency(frame.data(), std::min(2, numChannels), 1, settings.effects.ceilingGain);
            else
                limiter_.process(frame.data(), std::min(2, numChannels), 1, settings.effects.ceilingGain, settings.effects.limiterEnabled);
        }
        peak = std::max(peak, std::abs(channels[0][sample]));
        if (numChannels > 1) peak = std::max(peak, std::abs(channels[1][sample]));
    }

    fallbackPpq_ = ppqCursor;
    currentPeak_ = peak;
}

} // namespace openedmkick::core
