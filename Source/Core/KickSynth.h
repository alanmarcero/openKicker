#pragma once

#include "KickDsp.h"
#include "Effects.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace openedmkick::core {

class KickWavetable;

enum class ClickType : int { beater = 0, noise, tick, analog, acoustic, hardTok };
enum class KickBodyModel : int { classic = 0, resonant, fm, waveMorph, membrane, analogBlend, wavetable, crossFm, coupledMembrane, twinT, modal, analogCircuit, hardTok, acousticShell, subImpact };
enum class DrumSoundType : int { kick = 0 };

inline constexpr std::array<std::string_view, 6> kClickTypeNames{ "Beater", "Noise", "Tick", "Analog", "Acoustic", "Hard Tok" };
inline constexpr std::array<std::string_view, 1> kDrumSoundNames{ "Kick" };
inline constexpr int kNumSoundLayers = 1;

struct DrumLayerSettings {
    bool enabled = true;
    DrumSoundType sound = DrumSoundType::kick;
    float gain = 1.0f;
    float transposeSemitones = 0.0f;
    float decayMs = 300.0f;
    float highPassHz = ToneFilter::kHighPassBypassHz;
    float lowPassHz = ToneFilter::kLowPassBypassHz;
    float velocityCurve = 1.45f;
    float velocityTimbre = 1.0f;
    int keyLow = 0;
    int keyHigh = 127;
    int velocityLow = 1;
    int velocityHigh = 127;
    float toneScale = 1.0f;
    float sweepScale = 1.0f;
    bool solo = false;
    float pan = 0.0f;
    bool invertPolarity = false;
};

// Every control that shapes a single hit. Root pitch always comes from MIDI.
struct KickSettings {
    // Pitch envelope, in octaves above the note.
    float sweepOctaves = 2.4f;    // 0..6, main body drop
    float sweepMs = 70.0f;        // 5..400, time to land on the note
    float sweepShape = 0.55f;     // 0 = even glide, 1 = fast dive then slow landing
    float snapOctaves = 2.0f;     // 0..5, extra drop in the first milliseconds
    float snapMs = 2.0f;          // 0.2..12

    // Body harmonics and resonant knock.
    float bodyTone = 0.65f;       // 0 round .. 1 harmonic
    float knockHz = 180.0f;       // 60..800, emphasis frequency
    float knockDb = 6.0f;         // 0..18
    float toneHz = 9000.0f;       // 300..20000, low-pass
    float subLevel = 0.35f;       // 0..1, clean phase-locked sine under the body
    float startPhase = 0.5f;      // 0..1 maps to 0..90 degrees

    // Transient layer.
    ClickType clickType = ClickType::beater;
    float clickLevel = 0.45f;     // 0..1
    float clickHz = 3500.0f;      // 500..14000
    float clickMs = 6.0f;         // 0.5..40

    // One-shot amplitude envelope.
    float attackMs = 0.15f;       // 0..10
    float holdMs = 45.0f;         // 0..400
    float decayMs = 300.0f;       // 1..2500
    float decayShape = 0.5f;      // 0 = straight fade, 1 = fast exponential

    // Voice output.
    float lowCutHz = 25.0f;       // 10..90
    bool ampEnabled = false;
    float ampAttackMs = 0.0f;
    float ampDecayMs = 100.0f;
    float ampSustain = 0.8f;
    float ampReleaseMs = 300.0f;
    float subOctave = 0.0f;       // 0..1, phase-locked sub-octave reinforcement
    float clickPunch = 0.0f;      // 0..1, fast attack transient punch boost
    float keyTracking = 1.0f;     // 0 = root pitch, 1 = follow the MIDI note
    KickBodyModel bodyModel = KickBodyModel::classic;
    float bodyColor = 0.5f;
    float bodyFold = 0.0f;
    float bodyDamping = 0.0f;
    float bodyDetail = 0.5f;
    float subTailMs = 0.0f;
    float boxCutDb = 0.0f;

};

// MIDI note 60 (C3 in the 60 = C3 naming many DAWs use) plays the kick untransposed.
inline constexpr int kDefaultMidiNote = 60;
// The kick fundamental at kDefaultMidiNote: 65.41 Hz, two octaves below the note's own pitch.
inline constexpr float kBaseKickHz = 65.406391f;

// Equal-tempered frequency for a MIDI note (A4 = 69 = 440 Hz).
[[nodiscard]] float noteFrequencyHz(int midiNote) noexcept;

// Kick fundamental for a MIDI note at full key tracking: kBaseKickHz at kDefaultMidiNote.
[[nodiscard]] float kickFundamentalHz(int midiNote) noexcept;

// Note name such as "F" and octave such as 1 using the C3 = 60 convention.
[[nodiscard]] std::string_view noteName(int midiNote) noexcept;
[[nodiscard]] int noteOctave(int midiNote) noexcept;

// Shaped fall from 1 at progress 0 to exactly 0 at progress 1. Larger k falls faster at first.
[[nodiscard]] float shapedFall(float progress, float k) noexcept;

// Octaves above the note at a given time after the hit.
[[nodiscard]] float pitchOctavesAt(float timeMs, const KickSettings& settings) noexcept;

// Analytic phase increment in cycles over [startMs, endMs] for the swept fundamental.
[[nodiscard]] double integratePitchCycles(double startMs, double endMs, float noteHz, double maxHz, const KickSettings& settings) noexcept;

// Amplitude envelope (0..1) at a given time after the hit.
[[nodiscard]] float amplitudeAt(float timeMs, const KickSettings& settings) noexcept;

// Total audible duration of one hit, including the transient layer.
[[nodiscard]] float hitLengthMs(const KickSettings& settings) noexcept;

// One kick voice. Renders at an internal oversampled rate and returns host-rate samples.
class KickVoice {
public:
    void prepare(double hostRate, bool allowReverse = true);
    void start(const KickSettings& settings, int midiNote, float velocity,
               const DrumLayerSettings& layer = {}, float gainScale = 1.0f) noexcept;
    void startReverse(const KickSettings& settings, int midiNote, float velocity, int durationSamples,
                      const DrumLayerSettings& layer = {}, float gainScale = 1.0f) noexcept;
    void retimeReverse(int remainingSamples) noexcept;
    void release() noexcept;
    [[nodiscard]] double remainingSeconds() const noexcept;
    void choke() noexcept;
    void reset() noexcept;

    [[nodiscard]] bool isActive() const noexcept { return active_; }
    [[nodiscard]] float nextSample() noexcept;

private:
    void startState(const KickSettings& settings, int midiNote, float velocity,
                    const DrumLayerSettings& layer, float gainScale) noexcept;
    [[nodiscard]] float ampLevel() const noexcept;
    [[nodiscard]] float renderHostSample() noexcept;
    [[nodiscard]] float renderOversampled() noexcept;
    [[nodiscard]] float declick(float sample) noexcept;
    [[nodiscard]] float renderClick(float timeMs) noexcept;

    double hostRate_ = 48000.0;
    double osRate_ = 192000.0;
    dsp::Decimator decimator_;

    KickSettings settings_{};
    DrumLayerSettings layer_{};
    bool active_ = false;
    float gain_ = 1.0f;
    float velocity_ = 1.0f;
    float noteHz_ = 43.65f;
    float knockHz_ = 180.0f;
    float knockDb_ = 6.0f;
    float boxCutHz_ = 330.0f;
    float boxCutDb_ = 0.0f;
    float clickFrequencyHz_ = 3500;
    float previousSample_ = 0.0f;
    double phase_ = 0.0;
    double modPhase_ = 0.0;
    double analogPhase_ = 0.0;
    double crossCarrierPhase_ = 0.0;
    double crossModPhase_ = 0.0;
    double analog808Phase_ = 0.0;
    double analog909Phase_ = 0.0;
    float crossPrevious_ = 0.0f;
    float membranePosition_ = 0.0f;
    float membraneVelocity_ = 0.0f;
    float membraneDamping_ = 1.0f;
    std::array<float, 4> ringPosition_{};
    std::array<float, 4> ringVelocity_{};
    const KickWavetable* wavetable_ = nullptr;
    double subPhase_ = 0.0;
    double subOctavePhase_ = 0.0;
    std::array<double, 4> clickModalPhases_{};
    std::array<double, 6> modalPhases_{};
    std::array<float, 512> snareComb_{};
    size_t snareCombIndex_ = 0;
    float snareCombLp_ = 0.0f;
    int64_t osIndex_ = 0;
    int64_t ampIndex_ = 0;
    int64_t releaseStart_ = -1;
    int64_t releaseLength_ = 0;
    float releaseLevel_ = 0;
    int64_t hostIndex_ = 0;
    int64_t hostLength_ = 0;
    int64_t declickLeft_ = 0;
    int64_t declickLength_ = 1;
    float declickFrom_ = 0.0f;
    int64_t chokeRemaining_ = -1;
    int64_t chokeLength_ = 1;
    bool reversing_ = false;
    int reverseTotalSamples_ = 0;
    int reverseSamplesRemaining_ = 0;
    int reverseCacheLength_ = 0;
    double reverseSourcePosition_ = 0;
    double reverseSourceStep_ = 1;
    std::vector<float> reverseCache_;

    dsp::Svf knock_;
    dsp::Svf boxCut_;
    dsp::Svf bodyResonator_;
    dsp::Svf analogAttack_;
    dsp::Svf tone_;
    dsp::Svf lowCut_;
    dsp::Svf clickFilter_;
    dsp::AdaaSaturator saturator_;
    ToneFilter layerFilter_;
    dsp::Noise noise_;
    dsp::Noise analogNoise_;
};

// Offline render of one hit, sample-identical to live playback of the same note.
[[nodiscard]] std::vector<float> renderKick(const KickSettings& settings, double sampleRate, int midiNote);
[[nodiscard]] std::vector<float> renderLayeredKick(
    const KickSettings& settings,
    const std::array<DrumLayerSettings, kNumSoundLayers>& layers,
    double sampleRate,
    int midiNote);

} // namespace openedmkick::core
