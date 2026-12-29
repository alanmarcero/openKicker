#include "KickSynth.h"
#include "KickWavetable.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <limits>
#include <ranges>

namespace openedmkick::core {
namespace {

constexpr float kMinHitMs = 15.0f;
constexpr float kMaxHitMs = 3000.0f;
constexpr float kTwoPi = 2.0f * std::numbers::pi_v<float>;

[[nodiscard]] float finiteClamp(float value, float fallback, float low, float high) noexcept {
    return std::clamp(std::isfinite(value) ? value : fallback, low, high);
}

} // namespace

float noteFrequencyHz(int midiNote) noexcept {
    const int note = std::clamp(midiNote, 0, 127);
    return 440.0f * std::exp2((static_cast<float>(note) - 69.0f) / 12.0f);
}

float kickFundamentalHz(int midiNote) noexcept {
    return kBaseKickHz * noteFrequencyHz(midiNote) / noteFrequencyHz(kDefaultMidiNote);
}

std::string_view noteName(int midiNote) noexcept {
    constexpr std::array<std::string_view, 12> names{
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    const int note = std::clamp(midiNote, 0, 127);
    return names[static_cast<size_t>(note % 12)];
}

int noteOctave(int midiNote) noexcept {
    return std::clamp(midiNote, 0, 127) / 12 - 2;
}

float shapedFall(float progress, float curve) noexcept {
    if (progress >= 1.0f) return 0.0f;
    if (progress <= 0.0f) return 1.0f;
    const float p = finiteClamp(progress, 1.0f, 0.0f, 1.0f);
    if (p <= 0.0f) return 1.0f;
    if (p >= 1.0f) return 0.0f;
    const float rate = std::exp2(2.0f + finiteClamp(curve, 0.0f, -1.0f, 1.0f) * 2.0f);
    const float end = std::exp(-rate);
    return std::clamp((std::exp(-rate * p) - end) / (1.0f - end), 0.0f, 1.0f);
}

float pitchOctavesAt(float timeMs, const KickSettings& settings) noexcept {
    const float time = std::max(0.0f, std::isfinite(timeMs) ? timeMs : 0.0f);
    const float sweepMs = finiteClamp(settings.sweepMs, 70.0f, 5.0f, 400.0f);
    const float snapMs = finiteClamp(settings.snapMs, 2.0f, 0.2f, 12.0f);
    if (time >= sweepMs && time >= snapMs) return 0.0f;
    const float sweep = finiteClamp(settings.sweepOctaves, 2.4f, 0.0f, 6.0f)
        * shapedFall(time / sweepMs, settings.sweepShape);
    const float snap = finiteClamp(settings.snapOctaves, 2.0f, 0.0f, 5.0f)
        * shapedFall(time / snapMs, 0.6f);
    return std::clamp(sweep + snap, 0.0f, 11.0f);
}

double integratePitchCycles(double startMs, double endMs, float noteHz, double maxHz, const KickSettings& settings) noexcept {
    const double t0 = std::max(0.0, std::isfinite(startMs) ? startMs : 0.0);
    const double t1 = std::max(t0, std::isfinite(endMs) ? endMs : t0);
    const double totalSeconds = (t1 - t0) * 0.001;
    if (totalSeconds <= 0.0) return 0.0;
    const double safeBaseHz = std::clamp(static_cast<double>(noteHz), 1.0, maxHz);
    const double sweepEndMs = finiteClamp(settings.sweepMs, 70.0f, 5.0f, 400.0f);
    const double snapEndMs = finiteClamp(settings.snapMs, 2.0f, 0.2f, 12.0f);
    if (t0 >= std::max(sweepEndMs, snapEndMs)) return safeBaseHz * totalSeconds;

    const int substeps = std::clamp(static_cast<int>(std::ceil((t1 - t0) / 0.02)), 2, 256);
    const double stepMs = (t1 - t0) / static_cast<double>(substeps);
    const double stepSeconds = stepMs * 0.001;
    const auto freqAt = [&](double ms) noexcept {
        const double oct = static_cast<double>(pitchOctavesAt(static_cast<float>(ms), settings));
        return std::min(maxHz, safeBaseHz * std::exp2(oct));
    };
    double fPrev = freqAt(t0);
    double cycles = 0.0;
    int step = 0;
    while (step < substeps) {
        ++step;
        const double fNext = freqAt(t0 + stepMs * static_cast<double>(step));
        const double diff = fNext - fPrev;
        double meanHz = 0.5 * (fPrev + fNext);
        if (std::abs(diff) > 1.0e-6 * fPrev) meanHz = diff / std::log(fNext / fPrev);
        cycles += meanHz * stepSeconds;
        fPrev = fNext;
    }
    return cycles;
}

float amplitudeAt(float timeMs, const KickSettings& settings) noexcept {
    const float time = std::max(0.0f, std::isfinite(timeMs) ? timeMs : 0.0f);
    const float attack = finiteClamp(settings.attackMs, 0.15f, 0.05f, 10.0f);
    const float hold = finiteClamp(settings.holdMs, 45.0f, 0.0f, 400.0f);
    const float decay = finiteClamp(settings.decayMs, 300.0f, 1.0f, 2500.0f);
    if (time < attack) return time / attack;
    if (time < attack + hold) return 1.0f;
    return shapedFall((time - attack - hold) / decay, settings.decayShape);
}

float hitLengthMs(const KickSettings& settings) noexcept {
    const float attack = finiteClamp(settings.attackMs, 0.15f, 0.05f, 10.0f);
    const float hold = finiteClamp(settings.holdMs, 45.0f, 0.0f, 400.0f);
    const float decay = finiteClamp(settings.decayMs, 300.0f, 1.0f, 2500.0f);
    const float subTail = finiteClamp(settings.subTailMs, 0.0f, 0.0f, 2500.0f);
    return std::clamp(attack + hold + std::max(decay, subTail), kMinHitMs, kMaxHitMs);
}

void KickVoice::prepare(double hostRate, bool allowReverse) {
    wavetable_ = &KickWavetable::instance();
    hostRate_ = std::max(8000.0, std::isfinite(hostRate) ? hostRate : 48000.0);
    const int factor = dsp::oversamplingFactorFor(hostRate_);
    decimator_.prepare(factor);
    osRate_ = hostRate_ * factor;
    const size_t cacheRate = static_cast<size_t>(std::ceil(std::min(hostRate_, 48000.0) * (kMaxHitMs * 0.001))) + 8u;
    reverseCache_.assign(allowReverse ? cacheRate : 0u, 0.0f);
    reset();
}

void KickVoice::startState(const KickSettings& settings, int midiNote, float velocity,
                           const DrumLayerSettings& layer, float gainScale) noexcept {
    const float carried = active_ ? previousSample_ : 0.0f;
    const bool resume = active_;
    settings_ = settings;
    settings_.clickType = static_cast<ClickType>(std::clamp(static_cast<int>(settings_.clickType), 0, 5));
    settings_.bodyModel = static_cast<KickBodyModel>(std::clamp(static_cast<int>(settings_.bodyModel), 0, 14));
    const float transpose = finiteClamp(layer.transposeSemitones, 0, -24, 24);
    const float tracking = finiteClamp(settings.keyTracking, 1.0f, 0.0f, 1.0f);
    const float midiRatio = noteFrequencyHz(midiNote) / noteFrequencyHz(kDefaultMidiNote);
    const float pitchRatio = std::pow(std::max(midiRatio, 1.0e-4f), tracking) * std::exp2(transpose / 12.0f);
    const auto track = [&](float hz) { return std::clamp(hz * pitchRatio, 5.0f, static_cast<float>(hostRate_ * 0.45)); };
    layer_ = layer;
    if (layer_.highPassHz > ToneFilter::kHighPassBypassHz + 0.5f) layer_.highPassHz = track(layer_.highPassHz);
    if (layer_.lowPassHz < ToneFilter::kLowPassBypassHz - 1) layer_.lowPassHz = track(layer_.lowPassHz);
    const float toneScale = finiteClamp(layer.toneScale, 1, 0.1f, 2);
    settings_.toneHz *= toneScale;
    settings_.clickHz *= toneScale;
    const float sweepScale = finiteClamp(layer.sweepScale, 1, 0, 2);
    settings_.sweepOctaves *= sweepScale;
    settings_.snapOctaves *= sweepScale;
    if (layer_.sound == DrumSoundType::kick) {
        const float layerDecay = finiteClamp(layer_.decayMs, 300.0f, 5.0f, 2500.0f);
        settings_.decayMs = finiteClamp(settings_.decayMs, 300.0f, 1.0f, 2500.0f) * (layerDecay / 300.0f);
        settings_.decayMs = finiteClamp(settings_.decayMs, 300.0f, 1.0f, 2500.0f);
    }
    active_ = true;
    reversing_ = false;
    reverseTotalSamples_ = 0;
    reverseSamplesRemaining_ = 0;
    reverseCacheLength_ = 0;
    const float hitVelocity = finiteClamp(velocity, 1.0f, 0.0f, 1.0f);
    velocity_ = 1.0f - finiteClamp(layer.velocityTimbre, 1, 0, 1) * (1.0f - hitVelocity);
    const float layerGain = finiteClamp(layer_.gain, 1.0f, 0.0f, 1.0f);
    gain_ = std::pow(hitVelocity, finiteClamp(layer.velocityCurve, 1.45f, 0.1f, 4)) * layerGain * finiteClamp(gainScale, 1.0f, 0.0f, 1.0f);
    noteHz_ = kBaseKickHz * pitchRatio;
    noteHz_ = std::clamp(noteHz_, 1.0f, static_cast<float>(std::max(1000.0, osRate_ * 0.12)));
    phase_ = static_cast<double>(finiteClamp(settings_.startPhase, 0.5f, 0.0f, 1.0f) * 0.25f);
    modPhase_ = 0.0;
    analogPhase_ = phase_;
    crossCarrierPhase_ = phase_;
    crossModPhase_ = 0.0;
    analog808Phase_ = phase_;
    analog909Phase_ = phase_;
    crossPrevious_ = 0.0f;
    membranePosition_ = 1.0f;
    membraneVelocity_ = 0.0f;
    ringPosition_.fill(0.0f);
    ringVelocity_.fill(0.0f);
    const float membraneSeconds = finiteClamp(settings_.decayMs, 300.0f, 1.0f, 2500.0f) * 0.001f;
    membraneDamping_ = std::exp(-1.0f / (membraneSeconds * static_cast<float>(osRate_)));
    subPhase_ = phase_;
    subOctavePhase_ = phase_ * 0.5;
    clickModalPhases_.fill(0.0);
    modalPhases_.fill(0.0);
    snareComb_.fill(0.0f);
    snareCombIndex_ = 0;
    snareCombLp_ = 0.0f;
    osIndex_ = 0;
    ampIndex_ = 0;
    releaseStart_ = -1;
    releaseLength_ = static_cast<int64_t>(std::ceil(finiteClamp(settings_.ampReleaseMs, 300, 0, 20000) * osRate_ * 0.001));
    hostIndex_ = 0;
    float lengthMs = finiteClamp(layer_.decayMs, 180.0f, 5.0f, 2500.0f);
    if (layer_.sound == DrumSoundType::kick) lengthMs = hitLengthMs(settings_);
    hostLength_ = std::max<int64_t>(1, static_cast<int64_t>(std::ceil(hostRate_ * lengthMs * 0.001f)));
    if (settings_.ampEnabled) hostLength_ = std::numeric_limits<int64_t>::max();
    chokeRemaining_ = -1;
    chokeLength_ = std::max<int64_t>(1, static_cast<int64_t>(std::ceil(hostRate_ * 0.003)));
    declickFrom_ = 0.0f;
    declickLeft_ = 0;
    if (resume && std::abs(carried) > 1.0e-5f) {
        declickFrom_ = carried;
        declickLength_ = std::max<int64_t>(1, static_cast<int64_t>(std::lround(hostRate_ * 0.0024)));
        declickLeft_ = declickLength_;
    }
    previousSample_ = 0.0f;
    decimator_.reset();
    knock_.reset();
    boxCut_.reset();
    bodyResonator_.reset();
    analogAttack_.reset();
    tone_.reset();
    lowCut_.reset();
    clickFilter_.reset();
    saturator_.reset();
    layerFilter_.reset();
    const uint32_t seedValue = 0x9E3779B9u ^ static_cast<uint32_t>(std::clamp(midiNote, 0, 127) * 0x45D9F3Bu)
        ^ (static_cast<uint32_t>(layer_.sound) * 0x27D4EB2Du);
    noise_.seed(seedValue);
    analogNoise_.seed(seedValue ^ 0xA17C9E31u);
    knockHz_ = track(finiteClamp(settings_.knockHz, 180.0f, 60.0f, 800.0f));
    knockDb_ = finiteClamp(settings_.knockDb, 6.0f, 0.0f, 18.0f);
    boxCutHz_ = track(375.0f);
    boxCutDb_ = finiteClamp(settings_.boxCutDb, 0.0f, 0.0f, 18.0f);
    const float safeTone = track(finiteClamp(settings_.toneHz, 9000.0f, 300.0f, 20000.0f));
    const float safeLowCut = track(finiteClamp(settings_.lowCutHz, 25.0f, 10.0f, 90.0f));
    clickFrequencyHz_ = track(finiteClamp(settings_.clickHz, 3500.0f, 500.0f, 14000.0f));
    const float safeClickHz = clickFrequencyHz_;
    knock_.c = dsp::peakCoeffs(knockHz_, 1.05, knockDb_, osRate_);
    boxCut_.c = dsp::peakCoeffs(boxCutHz_, 0.72, -boxCutDb_, osRate_);
    tone_.c = dsp::lowpassCoeffs(safeTone, 0.707, osRate_);
    lowCut_.c = dsp::highpassCoeffs(safeLowCut, 0.707, osRate_);
    clickFilter_.c = dsp::bandpassCoeffs(safeClickHz, 0.75, osRate_);
    analogAttack_.c = dsp::bandpassCoeffs(std::min(2600.0, osRate_ * 0.4), 0.8, osRate_);
}

void KickVoice::start(const KickSettings& settings, int midiNote, float velocity,
                      const DrumLayerSettings& layer, float gainScale) noexcept {
    startState(settings, midiNote, velocity, layer, gainScale);
}

void KickVoice::startReverse(const KickSettings& settings, int midiNote, float velocity, int durationSamples,
                             const DrumLayerSettings& layer, float gainScale) noexcept {
    const float carried = active_ ? previousSample_ : 0.0f;
    const bool resume = active_;
    if (reverseCache_.empty()) {
        active_ = false;
        return;
    }

    const double savedHostRate = hostRate_;
    const int savedFactor = decimator_.factor();
    if (savedHostRate > 48000.0) {
        // The cache is sized for 48 kHz. Render it at 48 kHz without oversampling: this keeps the content up to 24 kHz
        // and costs a quarter of the 4x render at a 48 kHz host.
        hostRate_ = 48000.0;
        decimator_.prepare(1);
        osRate_ = 48000.0;
    }

    KickSettings forwardSettings = settings;
    forwardSettings.ampEnabled = false;
    startState(forwardSettings, midiNote, velocity, layer, gainScale);
    declickLeft_ = 0;
    declickFrom_ = 0.0f;
    const int maxCache = static_cast<int>(reverseCache_.size());
    const int targetSamples = std::clamp(static_cast<int>(hostLength_), 1, maxCache);
    hostLength_ = targetSamples;
    int written = 0;
    while (written < targetSamples && active_) {
        reverseCache_[static_cast<size_t>(written)] = renderHostSample();
        ++written;
    }
    reverseCacheLength_ = std::max(1, written);

    if (savedHostRate > 48000.0) {
        hostRate_ = savedHostRate;
        decimator_.prepare(savedFactor);
        osRate_ = savedHostRate * static_cast<double>(decimator_.factor());
    }

    settings_.ampEnabled = settings.ampEnabled;
    settings_.ampAttackMs = settings.ampAttackMs;
    settings_.ampDecayMs = settings.ampDecayMs;
    settings_.ampSustain = settings.ampSustain;
    settings_.ampReleaseMs = settings.ampReleaseMs;
    ampIndex_ = 0;
    releaseStart_ = -1;
    releaseLength_ = static_cast<int64_t>(std::ceil(finiteClamp(settings_.ampReleaseMs, 300, 0, 20000) * osRate_ * 0.001));
    chokeRemaining_ = -1;
    previousSample_ = 0.0f;
    declickFrom_ = 0.0f;
    declickLeft_ = 0;
    if (resume && std::abs(carried) > 1.0e-5f) {
        declickFrom_ = carried;
        declickLength_ = std::max<int64_t>(1, static_cast<int64_t>(std::lround(hostRate_ * 0.0024)));
        declickLeft_ = declickLength_;
    }
    reversing_ = true;
    active_ = true;
    reverseSourcePosition_ = static_cast<double>(reverseCacheLength_ - 1);
    reverseTotalSamples_ = std::max(1, durationSamples);
    retimeReverse(durationSamples);
}

void KickVoice::retimeReverse(int remainingSamples) noexcept {
    if (!reversing_ || !active_) return;
    reverseSamplesRemaining_ = std::max(1, remainingSamples);
    reverseTotalSamples_ = std::max(reverseTotalSamples_, reverseSamplesRemaining_);
    reverseSourceStep_ = 0.0;
    if (reverseSamplesRemaining_ > 1) {
        reverseSourceStep_ = reverseSourcePosition_ / static_cast<double>(reverseSamplesRemaining_ - 1);
    }
}

float KickVoice::ampLevel() const noexcept {
    if (releaseStart_ >= 0) {
        if (releaseLength_ <= 0) return 0;
        return releaseLevel_ * std::clamp(1.0f - static_cast<float>(ampIndex_ - releaseStart_) / static_cast<float>(releaseLength_), 0.0f, 1.0f);
    }
    const double attack = finiteClamp(settings_.ampAttackMs, 0, 0, 10000) * osRate_ * 0.001;
    const double decay = finiteClamp(settings_.ampDecayMs, 100, 0, 10000) * osRate_ * 0.001;
    const float sustain = finiteClamp(settings_.ampSustain, 0.8f, 0, 1);
    if (static_cast<double>(ampIndex_) < attack) return static_cast<float>(ampIndex_ / attack);
    if (static_cast<double>(ampIndex_) < attack + decay)
        return 1.0f + (sustain - 1.0f) * static_cast<float>((ampIndex_ - attack) / decay);
    return sustain;
}

void KickVoice::release() noexcept {
    if (!settings_.ampEnabled || !active_ || releaseStart_ >= 0) return;
    releaseLevel_ = ampLevel();
    releaseStart_ = ampIndex_;
    if (releaseLength_ == 0) active_ = false;
}

double KickVoice::remainingSeconds() const noexcept {
    if (!active_) return 0;
    if (reversing_) return reverseSamplesRemaining_ / hostRate_;
    if (!settings_.ampEnabled) return static_cast<double>(hostLength_ - hostIndex_) / hostRate_;
    if (releaseStart_ < 0) return static_cast<double>(releaseLength_) / osRate_;
    return std::max(0.0, static_cast<double>(releaseLength_ - (ampIndex_ - releaseStart_)) / osRate_);
}

void KickVoice::choke() noexcept {
    if (active_) chokeRemaining_ = chokeLength_;
}

void KickVoice::reset() noexcept {
    active_ = false;
    reversing_ = false;
    reverseTotalSamples_ = 0;
    reverseSamplesRemaining_ = 0;
    reverseCacheLength_ = 0;
    reverseSourcePosition_ = 0;
    reverseSourceStep_ = 1;
    hostIndex_ = 0;
    osIndex_ = 0;
    chokeRemaining_ = -1;
    declickLeft_ = 0;
    declickFrom_ = 0.0f;
    previousSample_ = 0.0f;
    clickModalPhases_.fill(0.0);
    modalPhases_.fill(0.0);
    snareComb_.fill(0.0f);
    snareCombIndex_ = 0;
    snareCombLp_ = 0.0f;
    decimator_.reset();
    knock_.reset();
    boxCut_.reset();
    bodyResonator_.reset();
    analogAttack_.reset();
    tone_.reset();
    lowCut_.reset();
    clickFilter_.reset();
    saturator_.reset();
    layerFilter_.reset();
}

float KickVoice::renderClick(float timeMs) noexcept {
    const float level = finiteClamp(settings_.clickLevel, 0.45f, 0.0f, 1.0f);
    if (level <= 0.0001f) return 0.0f;
    const float duration = finiteClamp(settings_.clickMs, 6.0f, 0.5f, 40.0f);
    if (timeMs >= duration) return 0.0f;
    const float attack = std::min(1.0f, timeMs / 0.14f);
    const float nyquist = static_cast<float>(osRate_ * 0.45);
    const float baseHz = std::clamp(clickFrequencyHz_, 500.0f, std::min(14000.0f, nyquist * 0.92f));
    const float osScale = std::sqrt(static_cast<float>(std::max(1, decimator_.factor())));
    const float highAirBlend = std::clamp((clickFrequencyHz_ - 4200.0f) / 7200.0f, 0.0f, 1.0f);
    if (settings_.clickType == ClickType::acoustic) {
        const float feltAttack = std::min(1.0f, timeMs / 0.28f);
        const float skinBaseHz = std::clamp(baseHz * 0.48f, 340.0f, 3800.0f);
        const float skinDrop = 1.0f + 0.32f * shapedFall(timeMs / duration, 0.35f);
        constexpr std::array<float, 4> skinRatios{ 1.0f, 1.58f, 2.24f, 3.12f };
        constexpr std::array<float, 4> skinGains{ 0.46f, 0.30f, 0.22f, 0.18f };
        constexpr std::array<float, 4> skinDecays{ 3.8f, 5.4f, 7.8f, 11.5f };
        float skinAndHoop = 0.0f;
        std::ranges::for_each(std::views::iota(size_t{ 0 }, clickModalPhases_.size()), [&](size_t mode) {
            const float modeHz = skinBaseHz * skinRatios[mode] * skinDrop;
            if (modeHz >= nyquist) return;
            const float margin = std::clamp((nyquist - modeHz) / (nyquist * 0.15f), 0.0f, 1.0f);
            const float bandFade = 0.5f - 0.5f * std::cos(std::numbers::pi_v<float> * margin);
            const float modeAttack = mode < 2 ? feltAttack : attack;
            const float modeEnv = std::exp(-timeMs * skinDecays[mode] / duration) * modeAttack;
            skinAndHoop += skinGains[mode] * modeEnv * bandFade * std::sin(static_cast<float>(clickModalPhases_[mode]) * kTwoPi);
            clickModalPhases_[mode] += static_cast<double>(modeHz) / osRate_;
            clickModalPhases_[mode] -= std::floor(clickModalPhases_[mode]);
        });
        const float pink = noise_.nextPink();
        const float hoopVelvet = noise_.nextVelvet(3200.0 + 3400.0 * velocity_, osRate_) * std::exp(-timeMs * 9.5f / duration);
        const float leatherSnap = (noise_.next() / osScale) * highAirBlend * 0.72f * std::exp(-timeMs * 8.0f / duration) * attack;
        const float puff = (pink * 0.42f + clickFilter_.process(pink * 0.85f + hoopVelvet * 1.35f) * osScale * 1.05f + leatherSnap)
            * std::exp(-timeMs * 3.9f / duration) * feltAttack;
        return (skinAndHoop * 0.68f + puff * 0.58f) * level * std::sqrt(velocity_);
    }
    if (settings_.clickType == ClickType::hardTok) {
        const float tokLowHz = std::clamp(baseHz * 0.34f, 850.0f, 2100.0f);
        const float tokHighHz = std::clamp(baseHz * 0.95f, std::max(1850.0f, tokLowHz + 350.0f), 5400.0f);
        const float tokHz = std::lerp(tokLowHz, tokHighHz, shapedFall(timeMs / duration, 0.45f));
        float carrier = 0.0f;
        if (tokHz < nyquist) {
            const float fade0 = std::clamp((nyquist - tokHz) / (nyquist * 0.15f), 0.0f, 1.0f);
            carrier += fade0 * std::sin(static_cast<float>(clickModalPhases_[0]) * kTwoPi);
            clickModalPhases_[0] += static_cast<double>(tokHz) / osRate_;
            clickModalPhases_[0] -= std::floor(clickModalPhases_[0]);
        }
        const float overtoneHz = tokHz * 1.78f;
        if (overtoneHz < nyquist) {
            const float fade1 = std::clamp((nyquist - overtoneHz) / (nyquist * 0.15f), 0.0f, 1.0f);
            carrier += 0.36f * fade1 * std::sin(static_cast<float>(clickModalPhases_[1]) * kTwoPi);
            clickModalPhases_[1] += static_cast<double>(overtoneHz) / osRate_;
            clickModalPhases_[1] -= std::floor(clickModalPhases_[1]);
        }
        const float drive = 1.9f + 0.7f * velocity_;
        constexpr float kBias = 0.30f;
        const float folded = std::sin((carrier * drive + kBias) * 1.45f) - std::sin(kBias * 1.45f);
        const float tokEnv = std::exp(-timeMs * 3.6f / duration) * attack;
        const float crispSnap = (noise_.next() / osScale) * highAirBlend * 0.58f * std::exp(-timeMs * 8.5f / duration) * attack;
        const float bite = clickFilter_.process(noise_.nextPink() * 0.6f + noise_.nextVelvet(4200.0 + 2800.0 * velocity_, osRate_) * 1.45f)
            * osScale * std::exp(-timeMs * 9.0f / duration) * attack + crispSnap;
        return (folded * 0.78f * tokEnv + bite * 0.42f) * level * std::sqrt(velocity_);
    }
    float pitchDrop = 1.0f;
    if (settings_.clickType == ClickType::analog) pitchDrop += 0.8f * shapedFall(timeMs / duration, 0.5f);

    constexpr std::array<float, 4> modalRatios{ 1.0f, 1.593f, 2.136f, 2.917f };
    constexpr std::array<float, 4> modalGains{ 0.52f, 0.34f, 0.24f, 0.16f };
    constexpr std::array<float, 4> modalDecays{ 4.6f, 6.2f, 8.0f, 10.5f };
    float modalSum = 0.0f;
    std::ranges::for_each(std::views::iota(size_t{ 0 }, clickModalPhases_.size()), [&](size_t mode) {
        const float modeHz = baseHz * modalRatios[mode] * pitchDrop;
        if (modeHz >= nyquist) return;
        const float margin = std::clamp((nyquist - modeHz) / (nyquist * 0.15f), 0.0f, 1.0f);
        const float bandFade = 0.5f - 0.5f * std::cos(std::numbers::pi_v<float> * margin);
        const float modeEnv = std::exp(-timeMs * modalDecays[mode] / duration) * attack;
        modalSum += modalGains[mode] * modeEnv * bandFade * std::sin(static_cast<float>(clickModalPhases_[mode]) * kTwoPi);
        clickModalPhases_[mode] += static_cast<double>(modeHz) / osRate_;
        clickModalPhases_[mode] -= std::floor(clickModalPhases_[mode]);
    });

    const float pink = noise_.nextPink();
    const float velvetEnv = std::exp(-timeMs * 9.0f / duration);
    const float velvet = noise_.nextVelvet(3400.0 + 2600.0 * velocity_, osRate_) * velvetEnv;
    const float airSnap = (noise_.next() / osScale) * highAirBlend * 0.85f;
    const float skinBurst = clickFilter_.process(pink * 0.75f + velvet * 1.35f) * osScale * 1.45f + airSnap;
    const float burstEnv = std::exp(-timeMs * 5.2f / duration) * attack;
    float modalMix = 0.72f;
    if (settings_.clickType == ClickType::noise) modalMix = 0.0f;
    if (settings_.clickType == ClickType::tick) modalMix = 0.35f;
    if (settings_.clickType == ClickType::analog) modalMix = 0.86f;
    return (modalSum * modalMix + skinBurst * burstEnv * (1.0f - modalMix)) * level * std::sqrt(velocity_);
}

float KickVoice::renderOversampled() noexcept {
    const double timeMsDouble = 1000.0 * static_cast<double>(osIndex_) / osRate_;
    const double nextTimeMsDouble = 1000.0 * static_cast<double>(osIndex_ + 1) / osRate_;
    const float timeMs = static_cast<float>(timeMsDouble);
    float sample = 0.0f;
    if (layer_.sound == DrumSoundType::kick) {
        float envelope = amplitudeAt(timeMs, settings_);
        if (settings_.ampEnabled && !reversing_) envelope = ampLevel();
        const float diveOctaves = pitchOctavesAt(timeMs, settings_);
        const float nyquist = static_cast<float>(osRate_ * 0.45);
        float frequency = std::min(noteHz_, nyquist);
        if (diveOctaves > 0.0f) {
            frequency = std::min(noteHz_ * std::exp2(diveOctaves), nyquist);
            if (knockDb_ > 0.01f) {
                const float trackedKnock = std::min(knockHz_ * std::exp2(0.22f * std::min(diveOctaves, 2.0f)), nyquist);
                knock_.c = dsp::peakCoeffs(trackedKnock, 1.05, knockDb_, osRate_);
            }
        }
        if (diveOctaves <= 0.0f && osIndex_ > 0 && knockDb_ > 0.01f) {
            const float prevDive = pitchOctavesAt(static_cast<float>(1000.0 * static_cast<double>(osIndex_ - 1) / osRate_), settings_);
            if (prevDive > 0.0f) knock_.c = dsp::peakCoeffs(knockHz_, 1.05, knockDb_, osRate_);
        }

        const float bodyPhase = static_cast<float>(phase_) * kTwoPi;
        const float tone = finiteClamp(settings_.bodyTone, 0.65f, 0.0f, 1.0f);
        const float fundamental = std::sin(bodyPhase);
        float harm = 0.0f;
        if (tone > 0.0f && (timeMs < 80.0f || diveOctaves > 0.0f)) {
            const float harmEnv = std::exp(-timeMs / 8.0f);
            const float sweepBite = std::clamp(diveOctaves * 1.15f, 0.0f, 1.0f) * std::exp(-timeMs / 16.0f);
            harm = std::clamp(std::max(harmEnv, sweepBite), 0.0f, 1.0f) * tone;
        }
        float harmonics = 0.0f;
        if (harm > 1.0e-5f) {
            const auto partial = [&](float multiple) {
                const float harmHz = frequency * multiple;
                if (harmHz >= nyquist) return 0.0f;
                const float u = std::clamp((nyquist - harmHz) / (nyquist * 0.2f), 0.0f, 1.0f);
                const float fade = 0.5f - 0.5f * std::cos(std::numbers::pi_v<float> * u);
                return std::sin(bodyPhase * multiple) * fade;
            };
            harmonics = harm * (0.46f * partial(2.0f) + 0.24f * partial(3.0f) + 0.12f * partial(4.0f));
        }
        float oscillator = fundamental * (1.0f - harm * 0.2f) + harmonics;
        const float color = finiteClamp(settings_.bodyColor, 0.5f, 0.0f, 1.0f);
        if (settings_.bodyModel == KickBodyModel::resonant) {
            if ((osIndex_ & 31) == 0)
                bodyResonator_.c = dsp::bandpassCoeffs(std::min(frequency * 2.0f, nyquist), 5.0, osRate_);
            const float strike = std::exp(-timeMs / 1.5f);
            oscillator = fundamental + color * 3.0f * bodyResonator_.process(strike);
        }
        if (settings_.bodyModel == KickBodyModel::fm) {
            const float modulation = std::sin(static_cast<float>(modPhase_) * kTwoPi);
            const float index = color * (0.35f + 3.0f * std::exp(-timeMs / 35.0f));
            oscillator = std::sin(bodyPhase + modulation * index);
        }
        if (settings_.bodyModel == KickBodyModel::waveMorph) {
            const float morph = std::clamp(color + 0.2f * std::exp(-timeMs / 35.0f), 0.0f, 1.0f);
            const float second = frequency * 2.0f < nyquist ? std::sin(bodyPhase * 2.0f) : 0.0f;
            const float third = frequency * 3.0f < nyquist ? std::sin(bodyPhase * 3.0f) : 0.0f;
            oscillator = (fundamental + morph * (0.5f * second + 0.33f * third)) / (1.0f + 0.5f * morph);
        }
        if (settings_.bodyModel == KickBodyModel::membrane) {
            const float step = std::min(kTwoPi * frequency / static_cast<float>(osRate_), 0.55f);
            const float stiffness = 1.0f + 1.5f * color * velocity_ * membranePosition_ * membranePosition_;
            membraneVelocity_ = (membraneVelocity_ - step * step * stiffness * membranePosition_) * membraneDamping_;
            membranePosition_ += membraneVelocity_;
            oscillator = membranePosition_;
        }
        if (settings_.bodyModel == KickBodyModel::analogBlend) {
            const float second = frequency * 2.0f < nyquist ? std::sin(2.0f * bodyPhase) : 0.0f;
            const float round = fundamental + 0.15f * second * std::exp(-timeMs / 60.0f);
            const float phase = static_cast<float>(analogPhase_) * kTwoPi;
            const float third = frequency * 3.0f < nyquist ? std::sin(phase * 3.0f) : 0.0f;
            const float punch = (std::sin(phase) - third / 9.0f) * std::exp(-timeMs / 220.0f);
            oscillator = std::lerp(round, punch, color);
        }
        const float detail = finiteClamp(settings_.bodyDetail, 0.5f, 0.0f, 1.0f);
        if (settings_.bodyModel == KickBodyModel::wavetable) {
            const float frame = std::clamp(color + 0.2f * std::exp(-timeMs / 35.0f), 0.0f, 1.0f);
            oscillator = wavetable_->sample(phase_, frequency, static_cast<float>(hostRate_), frame, detail);
        }
        if (settings_.bodyModel == KickBodyModel::crossFm) {
            const float modulator = std::sin(static_cast<float>(crossModPhase_) * kTwoPi);
            const float carrier = std::sin(static_cast<float>(crossCarrierPhase_) * kTwoPi);
            const float amount = color * (0.4f + 2.8f * std::exp(-timeMs / 45.0f));
            const double step = frequency / osRate_;
            const float ratio = 0.5f + detail * 3.5f;
            crossCarrierPhase_ += std::clamp(step * (1.0 + amount * modulator), -0.45, 0.45);
            crossModPhase_ += std::clamp(step * ratio * (1.0 + 0.5 * amount * crossPrevious_), -0.45, 0.45);
            crossCarrierPhase_ -= std::floor(crossCarrierPhase_);
            crossModPhase_ -= std::floor(crossModPhase_);
            crossPrevious_ = carrier;
            oscillator = carrier;
        }
        if (settings_.bodyModel == KickBodyModel::coupledMembrane) {
            const float step = std::min(kTwoPi * frequency / static_cast<float>(osRate_), 0.4f);
            const float spring = step * step;
            const float coupling = spring * (0.05f + 0.20f * detail);
            const float displacement = std::clamp(membranePosition_, -2.0f, 2.0f);
            const float nonlinearity = 1.0f + color * velocity_ * displacement * displacement;
            float centreForce = -spring * nonlinearity * membranePosition_;
            std::array<float, 4> forces{};
            for (size_t i = 0; i < ringPosition_.size(); ++i) {
                const float difference = ringPosition_[i] - membranePosition_;
                centreForce += coupling * difference;
                const float neighbour = ringPosition_[(i + 1) % 4] + ringPosition_[(i + 3) % 4] - 2.0f * ringPosition_[i];
                const float ringStiffness = 2.7f + 0.2f * static_cast<float>(i);
                forces[i] = -spring * ringStiffness * ringPosition_[i] - coupling * difference + coupling * neighbour;
            }
            membraneVelocity_ = (membraneVelocity_ + centreForce) * membraneDamping_;
            membranePosition_ += membraneVelocity_;
            float ring = 0.0f;
            for (size_t i = 0; i < ringPosition_.size(); ++i) {
                ringVelocity_[i] = (ringVelocity_[i] + forces[i]) * membraneDamping_;
                ringPosition_[i] += ringVelocity_[i];
                ring += ringPosition_[i];
            }
            oscillator = membranePosition_ + 0.12f * ring;
        }
        if (settings_.bodyModel == KickBodyModel::twinT) {
            if ((osIndex_ & 31) == 0)
                bodyResonator_.c = dsp::bandpassCoeffs(frequency, 2.0 + 12.0 * detail, osRate_);
            const float pulse = std::exp(-timeMs / (0.5f + 3.0f * color));
            oscillator = bodyResonator_.process(pulse) * 5.0f;
        }
        if (settings_.bodyModel == KickBodyModel::modal) {
            constexpr std::array<float, 5> ratios{1.593f, 2.136f, 2.295f, 2.653f, 2.918f};
            float modes = 0.0f;
            for (size_t i = 0; i < ratios.size(); ++i) {
                const float ratio = 1.0f + (ratios[i] - 1.0f) * (0.6f + 0.8f * detail);
                const float modeFrequency = frequency * ratio;
                const float fade = std::clamp((nyquist - modeFrequency) / (nyquist * 0.15f), 0.0f, 1.0f);
                const float decay = std::exp(-timeMs / ((20.0f + 100.0f * detail) / (1.0f + 0.5f * static_cast<float>(i))));
                modes += fade * decay * std::sin(static_cast<float>(modalPhases_[i]) * kTwoPi) / static_cast<float>(i + 2);
                modalPhases_[i] += modeFrequency / osRate_;
                modalPhases_[i] -= std::floor(modalPhases_[i]);
            }
            oscillator = fundamental + modes * color;
        }
        if (settings_.bodyModel == KickBodyModel::analogCircuit) {
            const float roundPhase = static_cast<float>(analog808Phase_) * kTwoPi;
            const float punchPhase = static_cast<float>(analog909Phase_) * kTwoPi;
            const float roundFrequency = std::min(frequency * (1.0f + 0.17f * std::exp(-timeMs / 45.0f)), nyquist);
            const float punchFrequency = std::min(frequency * (1.0f + 2.7f * std::exp(-timeMs / (6.0f + 18.0f * detail))), nyquist);
            const float secondFade = std::clamp((nyquist - roundFrequency * 2.0f) / (nyquist * 0.15f), 0.0f, 1.0f);
            const float thirdFade = std::clamp((nyquist - punchFrequency * 3.0f) / (nyquist * 0.15f), 0.0f, 1.0f);
            const float second = std::sin(roundPhase * 2.0f) * secondFade;
            const float round = std::sin(roundPhase) + 0.15f * second * std::exp(-timeMs / 60.0f);
            const float third = std::sin(punchPhase * 3.0f) * thirdFade;
            const float punch = (std::sin(punchPhase) - third / 9.0f) * std::exp(-timeMs / 180.0f);
            const float pulse = std::exp(-timeMs / 1.5f);
            float noise = 0.0f;
            if (timeMs < 60.0f) noise = analogAttack_.process(analogNoise_.next()) * std::exp(-timeMs / 5.0f);
            const float attack808 = pulse * (0.18f + 0.2f * detail);
            const float attack909 = pulse * 0.20f + noise * 0.30f;
            oscillator = std::lerp(round + attack808, punch + attack909, color);
            analog808Phase_ += roundFrequency / osRate_;
            analog909Phase_ += punchFrequency / osRate_;
            analog808Phase_ -= std::floor(analog808Phase_);
            analog909Phase_ -= std::floor(analog909Phase_);
        }
        if (settings_.bodyModel == KickBodyModel::hardTok) {
            const float tokFrequency = frequency * (2.1f + 3.4f * detail);
            const float tokFade = std::clamp((nyquist - tokFrequency) / (nyquist * 0.15f), 0.0f, 1.0f);
            const float tokCarrier = tokFade * std::sin(static_cast<float>(modalPhases_[0]) * kTwoPi);
            modalPhases_[0] += std::min(tokFrequency, nyquist) / osRate_;
            modalPhases_[0] -= std::floor(modalPhases_[0]);
            const float tokWindowMs = 30.0f + 50.0f * detail;
            const float tokEnv = shapedFall(timeMs / tokWindowMs, 0.35f);
            const float tokDrive = 1.45f + 2.55f * color;
            const float tokBias = 0.26f + 0.16f * color;
            const float tokFolded = (std::sin((tokCarrier * tokDrive + tokBias) * 1.4f) - std::sin(tokBias * 1.4f)) * tokEnv;
            const float secondFade = std::clamp((nyquist - frequency * 2.0f) / (nyquist * 0.15f), 0.0f, 1.0f);
            const float punchBody = fundamental + 0.22f * secondFade * std::sin(bodyPhase * 2.0f) * std::exp(-timeMs / (42.0f + 26.0f * detail));
            oscillator = punchBody + color * 0.95f * tokFolded;
        }
        if (settings_.bodyModel == KickBodyModel::acousticShell) {
            constexpr std::array<float, 4> shellRatios{ 1.0f, 1.54f, 2.18f, 2.83f };
            constexpr std::array<float, 4> shellGains{ 0.42f, 0.34f, 0.23f, 0.15f };
            float shellModes = 0.0f;
            std::ranges::for_each(std::views::iota(size_t{ 0 }, shellRatios.size()), [&](size_t i) {
                float ratio = 1.0f + (shellRatios[i] - 1.0f) * (0.72f + 0.56f * detail);
                if (i == 0) ratio = 0.97f + 0.06f * detail;
                const float modeFrequency = frequency * ratio;
                const float fade = std::clamp((nyquist - modeFrequency) / (nyquist * 0.15f), 0.0f, 1.0f);
                const float modeDecayMs = (36.0f + 110.0f * detail) / (1.0f + 0.65f * static_cast<float>(i));
                const float decay = std::exp(-timeMs / modeDecayMs);
                shellModes += shellGains[i] * fade * decay * std::sin(static_cast<float>(modalPhases_[i]) * kTwoPi);
                modalPhases_[i] += std::min(modeFrequency, nyquist) / osRate_;
                modalPhases_[i] -= std::floor(modalPhases_[i]);
            });
            float airPuff = 0.0f;
            if (timeMs < 24.0f) {
                if ((osIndex_ & 31) == 0)
                    bodyResonator_.c = dsp::bandpassCoeffs(std::min(static_cast<double>(frequency * 2.3f + 130.0f), osRate_ * 0.4), 1.35, osRate_);
                airPuff = bodyResonator_.process(analogNoise_.nextPink()) * shapedFall(timeMs / 24.0f, 0.35f);
            }
            oscillator = fundamental * 0.78f + shellModes * (0.35f + 0.65f * color) + airPuff * (0.65f * color);
        }
        if (settings_.bodyModel == KickBodyModel::subImpact) {
            const float bloomRise = 1.0f - 0.65f * std::exp(-timeMs / (10.0f + 30.0f * detail));
            const float bloomSustain = std::exp(-timeMs / (160.0f + 540.0f * detail));
            const float bloomEnv = bloomRise * bloomSustain;
            const float subHarm = std::sin(static_cast<float>(subOctavePhase_) * kTwoPi);
            const float secondFade = std::clamp((nyquist - frequency * 2.0f) / (nyquist * 0.15f), 0.0f, 1.0f);
            const float thirdFade = std::clamp((nyquist - frequency * 3.0f) / (nyquist * 0.15f), 0.0f, 1.0f);
            const float secondHarm = std::sin(bodyPhase * 2.0f) * secondFade;
            const float thirdHarm = std::sin(bodyPhase * 3.0f) * thirdFade;
            const float rumble = fundamental * (0.86f + 0.20f * detail * bloomEnv)
                + (0.26f + 0.24f * detail) * bloomEnv * subHarm
                + 0.24f * bloomEnv * secondHarm
                + 0.08f * bloomEnv * thirdHarm;
            const float bloomDrive = 1.0f + 2.3f * color * (0.35f + 0.65f * bloomEnv);
            const float bloomBias = 0.22f * color * bloomEnv;
            const float saturated = (std::tanh(rumble * bloomDrive + bloomBias) - std::tanh(bloomBias))
                / std::max(1.0f, bloomDrive * 0.62f);
            const float washDecayMs = 85.0f + 375.0f * detail;
            float impactWash = 0.0f;
            if (timeMs < washDecayMs * 3.5f && detail > 0.04f) {
                const float osScale = std::sqrt(static_cast<float>(std::max(1, decimator_.factor())));
                const float washAir = analogNoise_.nextPink() * 0.55f + (analogNoise_.next() / osScale) * 0.35f;
                const float washMid = analogAttack_.process(washAir) * osScale * 0.65f;
                const float washEnv = std::min(1.0f, timeMs / 2.2f) * std::exp(-timeMs / washDecayMs);
                impactWash = (washAir * 0.28f + washMid * 0.34f) * detail * washEnv;
            }
            oscillator = std::lerp(rumble, saturated, color) + impactWash;
        }
        if (settings_.bodyModel != KickBodyModel::classic) oscillator += harmonics;
        float body = knock_.process(oscillator);
        if (boxCutDb_ > 0.01f) body = boxCut_.process(body);
        const float fold = finiteClamp(settings_.bodyFold, 0.0f, 0.0f, 1.0f);
        if (fold > 0.0f) {
            const float folded = std::sin(body * (1.0f + 6.0f * fold) * std::numbers::pi_v<float> * 0.5f);
            body = std::lerp(body, folded, fold);
        }
        const float damping = finiteClamp(settings_.bodyDamping, 0.0f, 0.0f, 1.0f);
        if (damping > 0.0f) body *= std::lerp(1.0f, std::exp(-timeMs / 50.0f), damping);

        const float subLevel = finiteClamp(settings_.subLevel, 0.35f, 0.0f, 1.0f);
        const float blend = std::min(1.0f, 2.0f * diveOctaves);
        const float attackWeight = blend * blend * (3.0f - 2.0f * blend);
        const float attackSub = std::sin(static_cast<float>(subPhase_) * kTwoPi);
        const float subOctAmount = finiteClamp(settings_.subOctave, 0.0f, 0.0f, 1.0f);
        const float subOctSine = std::sin(static_cast<float>(subOctavePhase_) * kTwoPi);
        const float sub = subLevel * std::lerp(fundamental, attackSub, attackWeight) + subOctAmount * 0.38f * subOctSine;
        const float velocityScale = 0.65f + 0.35f * velocity_;
        const float bodyLinear = body * 0.45f * velocityScale;
        const float mixed = bodyLinear * (1.0f - subLevel * 0.45f) + sub * 0.42f;
        const float click = renderClick(timeMs) * 0.42f;
        const float punchAmount = finiteClamp(settings_.clickPunch, 0.0f, 0.0f, 1.0f);
        float punchGain = 1.0f;
        if (punchAmount > 0.0f && timeMs < 45.0f) punchGain += punchAmount * 0.55f * std::exp(-timeMs / 4.5f);
        float preSat = (mixed + click) * punchGain * envelope;
        const float subTail = finiteClamp(settings_.subTailMs, 0.0f, 0.0f, 2500.0f);
        if (!settings_.ampEnabled && subTail > settings_.decayMs) {
            const float attack = finiteClamp(settings_.attackMs, 0.15f, 0.05f, 10.0f);
            const float hold = finiteClamp(settings_.holdMs, 45.0f, 0.0f, 400.0f);
            float subEnvelope = envelope;
            if (timeMs >= attack + hold)
                subEnvelope = shapedFall((timeMs - attack - hold) / subTail, settings_.decayShape);
            preSat = (mixed * envelope + click * envelope + sub * 0.42f * (subEnvelope - envelope)) * punchGain;
        }
        const float satDrive = 1.35f + 0.45f * punchAmount + 0.25f * tone;
        const float satBias = 0.16f + 0.08f * punchAmount;
        const float saturated = saturator_.process(preSat, satDrive, satBias) * 1.01f;
        sample = tone_.process(saturated);
        sample = lowCut_.process(sample);

        const double phaseStep = integratePitchCycles(timeMsDouble, nextTimeMsDouble, noteHz_, osRate_ * 0.45, settings_);
        phase_ += phaseStep;
        if (settings_.bodyModel == KickBodyModel::fm) {
            modPhase_ += phaseStep * 1.5;
            modPhase_ -= std::floor(modPhase_);
        }
        if (settings_.bodyModel == KickBodyModel::analogBlend) {
            analogPhase_ += phaseStep * 0.98;
            analogPhase_ -= std::floor(analogPhase_);
        }
        subPhase_ += phaseStep;
        subOctavePhase_ += 0.5 * phaseStep;
    }
    sample *= gain_;

    phase_ -= std::floor(phase_);
    subPhase_ -= std::floor(subPhase_);
    subOctavePhase_ -= std::floor(subOctavePhase_);
    ++osIndex_;
    ++ampIndex_;
    return std::isfinite(sample) ? sample : 0.0f;
}

float KickVoice::renderHostSample() noexcept {
    if (!active_ || hostIndex_ >= hostLength_) {
        active_ = false;
        return 0.0f;
    }
    float sample = 0.0f;
    if (decimator_.factor() == 1) sample = renderOversampled();
    if (decimator_.factor() > 1) {
        std::array<float, dsp::Decimator::kMaxFactor> samples{};
        int idx = 0;
        while (idx < decimator_.factor()) {
            samples[static_cast<size_t>(idx)] = renderOversampled();
            ++idx;
        }
        sample = decimator_.process(samples);
    }
    sample = layerFilter_.process(sample, layer_.highPassHz, layer_.lowPassHz, hostRate_);
    sample = declick(sample);
    sample = std::clamp(sample, -1.0f, 1.0f);
    if (chokeRemaining_ >= 0) {
        sample *= static_cast<float>(chokeRemaining_) / static_cast<float>(chokeLength_);
        if (--chokeRemaining_ <= 0) active_ = false;
    }
    previousSample_ = std::isfinite(sample) ? sample : 0.0f;
    ++hostIndex_;
    if (hostIndex_ >= hostLength_ || (settings_.ampEnabled && releaseStart_ >= 0 && ampIndex_ - releaseStart_ >= releaseLength_)) active_ = false;
    return previousSample_;
}

float KickVoice::declick(float sample) noexcept {
    if (declickLeft_ <= 0) return sample;
    const float w = static_cast<float>(declickLeft_) / static_cast<float>(declickLength_);
    const float fade = w * w * (3.0f - 2.0f * w);
    --declickLeft_;
    return sample * (1.0f - 0.55f * fade) + declickFrom_ * fade;
}

float KickVoice::nextSample() noexcept {
    if (!active_) return 0.0f;
    if (!reversing_) return renderHostSample();
    if (reverseSamplesRemaining_ <= 0 || reverseCacheLength_ <= 0) {
        active_ = false;
        reversing_ = false;
        return 0.0f;
    }

    const double clampedPos = std::clamp(reverseSourcePosition_, 0.0, static_cast<double>(reverseCacheLength_ - 1));
    const auto idx0 = static_cast<size_t>(clampedPos);
    const size_t idx1 = std::min(idx0 + 1u, static_cast<size_t>(reverseCacheLength_ - 1));
    const float frac = static_cast<float>(clampedPos - static_cast<double>(idx0));
    float sample = std::lerp(reverseCache_[idx0], reverseCache_[idx1], frac);

    const int playedSamples = std::max(0, reverseTotalSamples_ - reverseSamplesRemaining_);
    const int tailWindow = std::clamp(std::min(reverseTotalSamples_ / 10, static_cast<int>(hostRate_ * 0.012)), 1, std::max(1, reverseTotalSamples_ / 4));
    if (playedSamples < tailWindow) {
        const float u = static_cast<float>(playedSamples) / static_cast<float>(tailWindow);
        sample *= 0.5f - 0.5f * std::cos(std::numbers::pi_v<float> * u);
    }
    const int endWindow = std::clamp(std::min(reverseTotalSamples_ / 28, static_cast<int>(hostRate_ * 0.0025)), 1, std::max(1, reverseTotalSamples_ / 8));
    if (reverseSamplesRemaining_ <= endWindow) {
        const float u = static_cast<float>(reverseSamplesRemaining_) / static_cast<float>(endWindow);
        sample *= 0.5f - 0.5f * std::cos(std::numbers::pi_v<float> * u);
    }

    if (settings_.ampEnabled) sample *= ampLevel();
    ampIndex_ += decimator_.factor();
    sample = declick(sample);
    sample = std::clamp(sample, -1.0f, 1.0f);
    if (chokeRemaining_ >= 0) {
        sample *= static_cast<float>(chokeRemaining_) / static_cast<float>(chokeLength_);
        if (--chokeRemaining_ <= 0) active_ = false;
    }
    reverseSourcePosition_ = std::max(0.0, reverseSourcePosition_ - reverseSourceStep_);
    if (--reverseSamplesRemaining_ <= 0 || (settings_.ampEnabled && releaseStart_ >= 0 && ampIndex_ - releaseStart_ >= releaseLength_)) {
        active_ = false;
        reversing_ = false;
    }
    previousSample_ = std::isfinite(sample) ? sample : 0.0f;
    return previousSample_;
}

std::vector<float> renderKick(const KickSettings& settings, double sampleRate, int midiNote) {
    KickVoice voice;
    voice.prepare(sampleRate);
    auto preview = settings;
    preview.ampEnabled = false;
    voice.start(preview, midiNote, 1.0f);
    std::vector<float> samples;
    samples.reserve(static_cast<size_t>(std::ceil(sampleRate * hitLengthMs(settings) * 0.001)));
    while (voice.isActive()) samples.push_back(voice.nextSample());
    return samples;
}

std::vector<float> renderLayeredKick(const KickSettings& settings,
                                    const std::array<DrumLayerSettings, kNumSoundLayers>& layers,
                                    double sampleRate, int midiNote) {
    std::array<KickVoice, kNumSoundLayers> voices;
    float lengthMs = hitLengthMs(settings);
    std::ranges::for_each(std::views::iota(size_t{ 0 }, voices.size()), [&](size_t index) {
        voices[index].prepare(sampleRate);
        const auto& layer = layers[index];
        if (!layer.enabled || layer.gain <= 0.0001f) return;
        auto preview = settings;
        preview.ampEnabled = false;
        voices[index].start(preview, midiNote, 1.0f, layer);
        float layerLength = finiteClamp(layer.decayMs, 180.0f, 5.0f, 2500.0f);
        if (layer.sound == DrumSoundType::kick)
            layerLength = hitLengthMs(settings) * finiteClamp(layer.decayMs, 300.0f, 5.0f, 2500.0f) / 300.0f;
        lengthMs = std::max(lengthMs, std::min(kMaxHitMs, layerLength));
    });

    std::vector<float> samples;
    samples.reserve(static_cast<size_t>(std::ceil(sampleRate * lengthMs * 0.001f)));
    while (std::ranges::any_of(voices, [](const KickVoice& voice) { return voice.isActive(); })) {
        float sample = 0.0f;
        for (size_t index = 0; index < voices.size(); ++index) {
            sample += voices[index].nextSample();
        }
        samples.push_back(std::isfinite(sample) ? sample : 0.0f);
    }
    return samples;
}

} // namespace openedmkick::core
