#include "KickEngine.h"
#include "KickSynth.h"
#include "KickWavetable.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <numeric>
#include <ranges>
#include <ranges>

using Catch::Matchers::WithinAbs;
namespace core = openedmkick::core;

TEST_CASE("Kick body models and folding produce distinct finite sounds", "[synth][body]") {
    core::KickSettings settings{};
    settings.clickLevel = 0.0f;
    settings.bodyColor = 0.8f;
    const auto classic = core::renderKick(settings, 48000.0, 60);
    const auto difference = [&](const auto& other) {
        double sum = 0.0;
        REQUIRE(other.size() == classic.size());
        std::ranges::for_each(std::views::iota(size_t{0}, classic.size()), [&](size_t i) {
            REQUIRE(std::isfinite(other[i]));
            sum += std::abs(other[i] - classic[i]);
        });
        return sum;
    };
    for (auto model : {core::KickBodyModel::resonant, core::KickBodyModel::fm, core::KickBodyModel::waveMorph,
                       core::KickBodyModel::membrane, core::KickBodyModel::analogBlend}) {
        settings.bodyModel = model;
        REQUIRE(difference(core::renderKick(settings, 48000.0, 60)) > 10.0);
    }
    settings.bodyModel = core::KickBodyModel::classic;
    settings.bodyFold = 0.8f;
    REQUIRE(difference(core::renderKick(settings, 48000.0, 60)) > 10.0);
}

TEST_CASE("Body damping shortens the body independently of the clean sub", "[synth][body]") {
    core::KickSettings settings{};
    settings.sweepOctaves = 0.0f;
    settings.snapOctaves = 0.0f;
    settings.clickLevel = 0.0f;
    settings.subLevel = 0.8f;
    const auto full = core::renderKick(settings, 48000.0, 60);
    settings.bodyDamping = 1.0f;
    const auto damped = core::renderKick(settings, 48000.0, 60);
    double fullEnergy = 0.0, dampedEnergy = 0.0;
    std::ranges::for_each(std::views::iota(size_t{4800}, size_t{9600}), [&](size_t i) {
        fullEnergy += std::abs(full[i]);
        dampedEnergy += std::abs(damped[i]);
    });
    REQUIRE(dampedEnergy < fullEnergy * 0.8);
    REQUIRE(dampedEnergy > fullEnergy * 0.1);
}

TEST_CASE("Analog blend crossfades between two different kick bodies", "[synth][body]") {
    core::KickSettings settings{};
    settings.bodyModel = core::KickBodyModel::analogBlend;
    settings.bodyColor = 0.0f;
    const auto round = core::renderKick(settings, 48000.0, 60);
    settings.bodyColor = 1.0f;
    const auto punch = core::renderKick(settings, 48000.0, 60);
    double difference = 0.0;
    std::ranges::for_each(std::views::iota(size_t{0}, round.size()), [&](size_t i) {
        difference += std::abs(round[i] - punch[i]);
    });
    REQUIRE(difference > 10.0);
}

TEST_CASE("Expanded body models and their detail controls change the sound", "[synth][new-body]") {
    core::KickSettings settings{};
    settings.clickLevel = 0.0f;
    settings.bodyColor = 0.8f;
    for (auto model : {core::KickBodyModel::wavetable, core::KickBodyModel::crossFm,
                       core::KickBodyModel::coupledMembrane, core::KickBodyModel::twinT, core::KickBodyModel::modal,
                       core::KickBodyModel::analogCircuit, core::KickBodyModel::hardTok,
                       core::KickBodyModel::acousticShell, core::KickBodyModel::subImpact}) {
        settings.bodyModel = model;
        settings.bodyDetail = 0.0f;
        const auto low = core::renderKick(settings, 48000.0, 60);
        settings.bodyDetail = 1.0f;
        const auto high = core::renderKick(settings, 48000.0, 60);
        REQUIRE(low.size() == high.size());
        double difference = 0.0;
        std::ranges::for_each(std::views::iota(size_t{0}, low.size()), [&](size_t i) {
            REQUIRE(std::isfinite(high[i]));
            difference += std::abs(low[i] - high[i]);
        });
        REQUIRE(difference > 1.0);
    }
}

TEST_CASE("An independent sub tail continues after the kick body", "[synth][sub-tail]") {
    core::KickSettings settings{};
    settings.decayMs = 80.0f;
    settings.holdMs = 0.0f;
    settings.subLevel = 1.0f;
    const auto original = core::renderKick(settings, 48000.0, 60);
    settings.subTailMs = 600.0f;
    const auto extended = core::renderKick(settings, 48000.0, 60);
    REQUIRE(extended.size() > original.size() * 3);
    const auto begin = extended.begin() + static_cast<std::ptrdiff_t>(original.size() + 100);
    REQUIRE(std::any_of(begin, extended.end(), [](float sample) { return std::abs(sample) > 0.001f; }));
}

TEST_CASE("Modal drum and twin-T render different resonances", "[synth][new-body]") {
    core::KickSettings settings{};
    settings.clickLevel = 0.0f;
    settings.bodyModel = core::KickBodyModel::twinT;
    const auto twin = core::renderKick(settings, 48000.0, 60);
    settings.bodyModel = core::KickBodyModel::modal;
    const auto modal = core::renderKick(settings, 48000.0, 60);
    double difference = 0.0;
    std::ranges::for_each(std::views::iota(size_t{0}, twin.size()), [&](size_t i) {
        difference += std::abs(twin[i] - modal[i]);
    });
    REQUIRE(difference > 1.0);
}

TEST_CASE("Analog circuit mix produces two distinct layered kick voices", "[synth][new-body]") {
    core::KickSettings settings{};
    settings.clickLevel = 0.0f;
    settings.bodyModel = core::KickBodyModel::analogCircuit;
    settings.bodyColor = 0.0f;
    const auto low = core::renderKick(settings, 48000.0, 60);
    settings.bodyColor = 1.0f;
    const auto high = core::renderKick(settings, 48000.0, 60);
    settings.bodyModel = core::KickBodyModel::modal;
    const auto modal = core::renderKick(settings, 48000.0, 60);
    double betweenLayers = 0.0, betweenModels = 0.0;
    std::ranges::for_each(std::views::iota(size_t{0}, low.size()), [&](size_t i) {
        betweenLayers += std::abs(low[i] - high[i]);
        betweenModels += std::abs(high[i] - modal[i]);
    });
    REQUIRE(betweenLayers > 1.0);
    REQUIRE(betweenModels > 1.0);
}

TEST_CASE("Wavetable banks and mip changes interpolate continuously", "[synth][wavetable]") {
    const auto& table = core::KickWavetable::instance();
    const auto at = [&](double phase, float frequency, float frame, float bank) {
        return table.sample(phase, frequency, 48000.0f, frame, bank);
    };
    REQUIRE_THAT(at(0.999999, 200.0f, 0.4f, 0.8f), WithinAbs(at(0.0, 200.0f, 0.4f, 0.8f), 0.001f));
    REQUIRE_THAT(at(0.321, 675.0f, 0.5f, 0.5f), WithinAbs(at(0.321, 675.01f, 0.5f, 0.5f), 0.001f));
    REQUIRE(std::abs(at(0.321, 90.0f, 0.8f, 0.0f) - at(0.321, 90.0f, 0.8f, 1.0f)) > 0.05f);
}

TEST_CASE("Coupled membrane keeps ringing at high settings", "[synth][body]") {
    core::KickSettings settings{};
    settings.bodyModel = core::KickBodyModel::coupledMembrane;
    settings.bodyColor = settings.bodyDetail = 1.0f;
    settings.clickLevel = settings.subLevel = 0.0f;
    settings.decayMs = 500.0f;
    for (double rate : {8000.0, 48000.0, 192000.0}) {
        const auto samples = core::renderKick(settings, rate, 72);
        const auto start = static_cast<size_t>(rate * 0.05);
        const auto end = static_cast<size_t>(rate * 0.15);
        double energy = 0.0;
        std::ranges::for_each(std::views::iota(start, end), [&](size_t i) { energy += std::abs(samples[i]); });
        CAPTURE(rate);
        REQUIRE(energy / static_cast<double>(end - start) > 0.001);
    }
}

TEST_CASE("Body models remain finite at extreme rates and pitches", "[synth][body]") {
    core::KickSettings settings{};
    settings.bodyColor = 1.0f;
    settings.bodyFold = 1.0f;
    settings.sweepOctaves = 6.0f;
    settings.snapOctaves = 5.0f;
    for (const auto model : {core::KickBodyModel::resonant, core::KickBodyModel::fm,
                             core::KickBodyModel::waveMorph, core::KickBodyModel::membrane, core::KickBodyModel::analogBlend,
                             core::KickBodyModel::wavetable, core::KickBodyModel::crossFm,
                             core::KickBodyModel::coupledMembrane, core::KickBodyModel::twinT, core::KickBodyModel::modal,
                             core::KickBodyModel::analogCircuit, core::KickBodyModel::hardTok,
                             core::KickBodyModel::acousticShell, core::KickBodyModel::subImpact}) {
        settings.bodyModel = model;
        for (double rate : {8000.0, 44100.0, 192000.0}) {
            const auto samples = core::renderKick(settings, rate, 127);
            REQUIRE_FALSE(samples.empty());
            REQUIRE(std::ranges::all_of(samples, [](float s) { return std::isfinite(s) && std::abs(s) <= 1.0f; }));
        }
    }
}

TEST_CASE("All chromatic notes tune to exact equal-temperament fundamentals", "[synth]") {
    REQUIRE_THAT(core::noteFrequencyHz(69), WithinAbs(440.0f, 0.001f));
    REQUIRE_THAT(core::noteFrequencyHz(57), WithinAbs(220.0f, 0.001f));
    REQUIRE_THAT(core::noteFrequencyHz(45), WithinAbs(110.0f, 0.001f));

    std::ranges::for_each(std::views::iota(60, 71), [](int note) {
        const float lower = core::noteFrequencyHz(note);
        const float upper = core::noteFrequencyHz(note + 1);
        REQUIRE_THAT(upper / lower, WithinAbs(std::exp2(1.0f / 12.0f), 0.0001f));
    });
}

TEST_CASE("Pitch sweep starts above the note and lands on the fundamental", "[synth]") {
    core::KickSettings settings{};
    REQUIRE(core::pitchOctavesAt(0.0f, settings) > 4.0f);
    REQUIRE(core::pitchOctavesAt(500.0f, settings) < 0.001f);

    settings.sweepOctaves = 0.0f;
    settings.snapOctaves = 0.0f;
    REQUIRE_THAT(core::pitchOctavesAt(0.0f, settings), WithinAbs(0.0f, 1.0e-6f));
    REQUIRE_THAT(core::pitchOctavesAt(500.0f, settings), WithinAbs(0.0f, 1.0e-6f));
}

TEST_CASE("Live voice matches the rendered kick", "[synth]") {
    const core::KickSettings settings{};
    constexpr double rate = 48000.0;
    constexpr int midiNote = 69;
    const auto rendered = core::renderKick(settings, rate, midiNote);
    core::KickVoice voice;
    voice.prepare(rate);
    voice.start(settings, midiNote, 1.0f);

    std::ranges::for_each(std::views::iota(size_t{ 0 }, rendered.size()), [&](size_t index) {
        REQUIRE(voice.isActive());
        REQUIRE_THAT(voice.nextSample(), WithinAbs(rendered[index], 1.0e-6f));
    });
    REQUIRE_FALSE(voice.isActive());
    REQUIRE(!rendered.empty());
}

TEST_CASE("Positive decay curves fall faster than negative curves", "[synth]") {
    core::KickSettings fast{};
    fast.decayShape = 1.0f;
    core::KickSettings slow = fast;
    slow.decayShape = -1.0f;
    REQUIRE(core::amplitudeAt(180.0f, fast) < core::amplitudeAt(180.0f, slow));

    fast.sweepShape = 1.0f;
    slow.sweepShape = -1.0f;
    REQUIRE(core::pitchOctavesAt(35.0f, fast) < core::pitchOctavesAt(35.0f, slow));
}

TEST_CASE("Kick synthesis stays finite at parameter and sample-rate extremes", "[synth]") {
    const std::array<double, 4> rates{ 8000.0, 44100.0, 96000.0, 192000.0 };
    core::KickSettings settings{};
    settings.sweepOctaves = 6.0f;
    settings.snapOctaves = 5.0f;
    settings.clickLevel = 1.0f;
    settings.clickHz = 14000.0f;
    settings.decayMs = 1200.0f;
    settings.subLevel = 1.0f;

    std::ranges::for_each(rates, [&](double rate) {
        const auto buffer = core::renderKick(settings, rate, 93);
        REQUIRE(!buffer.empty());
        std::ranges::for_each(buffer, [](float sample) {
            REQUIRE(std::isfinite(sample));
            REQUIRE(sample <= 1.0f);
            REQUIRE(sample >= -1.0f);
        });
    });
}

TEST_CASE("Kick, snare, clap, and hat layers render and filter independently", "[synth][layers]") {
    core::KickSettings settings{};
    settings.sweepOctaves = 0.0f;
    settings.snapOctaves = 0.0f;
    settings.bodyTone = 0.0f;
    settings.knockDb = 0.0f;
    settings.subLevel = 0.0f;
    settings.clickLevel = 0.0f;

    std::array<core::DrumLayerSettings, core::kNumSoundLayers> layers{};
    std::ranges::for_each(layers, [](core::DrumLayerSettings& layer) { layer.enabled = false; });
    layers[0] = { true, core::DrumSoundType::kick, 1.0f, 0.0f, 180.0f };
    const auto kick = core::renderLayeredKick(settings, layers, 48000.0, 60);
    REQUIRE(!kick.empty());
    const double energy = std::accumulate(kick.begin(), kick.end(), 0.0,
        [](double sum, float sample) { return sum + std::abs(static_cast<double>(sample)); });
    REQUIRE(energy > 1.0);

    settings.sweepOctaves = settings.snapOctaves = 0.0f;
    settings.clickLevel = settings.subLevel = 0.0f;
    layers[0] = { true, core::DrumSoundType::kick, 1.0f, 0.0f, 300.0f };
    const auto dry = core::renderLayeredKick(settings, layers, 48000.0, 60);
    layers[0].highPassHz = 1500.0f;
    const auto filtered = core::renderLayeredKick(settings, layers, 48000.0, 60);
    const double dryEnergy = std::accumulate(dry.begin(), dry.end(), 0.0,
        [](double sum, float sample) { return sum + static_cast<double>(sample) * sample; });
    const double filteredEnergy = std::accumulate(filtered.begin(), filtered.end(), 0.0,
        [](double sum, float sample) { return sum + static_cast<double>(sample) * sample; });
    REQUIRE(filteredEnergy < dryEnergy * 0.35);
}

namespace {
double bodyRms(const core::KickSettings& settings, double rate, int note) {
    core::KickVoice voice;
    voice.prepare(rate);
    voice.start(settings, note, 1);
    const int start = static_cast<int>(rate * 0.10);
    const int end = static_cast<int>(rate * 0.18);
    double energy = 0;
    for (int i = 0; i < end; ++i) {
        const double sample = voice.nextSample();
        if (i >= start) energy += sample * sample;
    }
    return std::sqrt(energy / (end - start));
}
}

TEST_CASE("The sub reinforces the settled kick across pitches and gate modes", "[synth][sub]") {
    core::KickSettings settings;
    settings.sweepMs = 42;
    settings.bodyTone = 0.24f;
    settings.holdMs = 220;
    settings.knockDb = 0;
    settings.ampDecayMs = 10;
    settings.ampSustain = 0.8f;
    for (double rate : {44100., 96000.}) {
        for (bool gated : {false, true}) {
            settings.ampEnabled = gated;
            for (int note : {53, 57, 60, 65, 69, 72}) {
                settings.subLevel = 0;
                const double body = bodyRms(settings, rate, note);
                settings.subLevel = 1;
                CAPTURE(rate, gated, note);
                CHECK(bodyRms(settings, rate, note) > 0.93 * body);
            }
        }
    }
}

TEST_CASE("Knock emphasizes the selected frequency while preserving the distant sub", "[synth][knock]") {
    core::KickSettings settings;
    settings.sweepOctaves = settings.snapOctaves = settings.clickLevel = 0;
    settings.bodyTone = settings.subLevel = 0;
    settings.holdMs = 220;
    for (double rate : {44100., 96000.}) {
        settings.knockDb = 0;
        const double dry = bodyRms(settings, rate, core::kDefaultMidiNote);
        settings.knockDb = 12;
        settings.knockHz = 800;
        CHECK(bodyRms(settings, rate, core::kDefaultMidiNote) < dry * 1.05);
        settings.knockHz = core::kickFundamentalHz(core::kDefaultMidiNote);
        CHECK(bodyRms(settings, rate, core::kDefaultMidiNote) > dry * 1.15);
    }
}

namespace {

double goertzel(const std::vector<float>& samples, size_t start, size_t count, double hz, double rate) {
    const double coeff = 2.0 * std::cos(2.0 * std::numbers::pi * hz / rate);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = 0; i < count && start + i < samples.size(); ++i) {
        const double s0 = samples[start + i] + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2));
}

} // namespace

TEST_CASE("Kick harmonics fall away after the pitch dive", "[synth][quality]") {
    core::KickSettings settings{};
    settings.bodyTone = 1.0f;
    settings.sweepOctaves = 2.0f;
    settings.sweepMs = 24.0f;
    settings.snapOctaves = 1.0f;
    settings.clickLevel = 0.0f;
    settings.subLevel = 0.7f;
    settings.holdMs = 4.0f;
    settings.decayMs = 180.0f;
    settings.knockDb = 0.0f;
    const auto hit = core::renderKick(settings, 48000.0, 60);
    const double fundamental = core::kickFundamentalHz(60);
    const double early = goertzel(hit, static_cast<size_t>(48000 * 0.004), 512, fundamental * 3.0, 48000.0);
    const double late = goertzel(hit, static_cast<size_t>(48000 * 0.08), 2048, fundamental * 3.0, 48000.0);
    const double lateFund = goertzel(hit, static_cast<size_t>(48000 * 0.08), 2048, fundamental, 48000.0);
    CHECK(late < early * 0.35);
    CHECK(late < lateFund * 0.15);
    for (float sample : hit) {
        CHECK(std::isfinite(sample));
        CHECK(std::abs(sample) <= 1.0f);
    }
}

TEST_CASE("Retriggering a sustaining kick does not jump", "[synth][quality]") {
    core::KickEngine engine;
    engine.prepare(48000.0);
    core::EngineSettings settings{};
    settings.synth.sweepOctaves = 0.4f;
    settings.synth.snapOctaves = 0.1f;
    settings.synth.clickLevel = 0.0f;
    settings.synth.bodyTone = 0.1f;
    settings.synth.holdMs = 8.0f;
    settings.synth.decayMs = 400.0f;
    settings.synth.subLevel = 0.8f;
    settings.effects.limiterEnabled = false;
    const int at = static_cast<int>(48000 * 0.08);
    std::vector<float> left(static_cast<size_t>(48000 * 0.16));
    float* channel = left.data();
    const std::array<core::MidiTrigger, 2> notes{{ { 0, 60, 1.0f, false, 1 }, { at, 60, 1.0f, false, 1 } }};
    engine.process(settings, { 128.0, 0.0, 4.0, true }, notes, &channel, 1, static_cast<int>(left.size()));
    float step = 0.0f;
    for (int i = at; i < at + 30; ++i)
        step = std::max(step, std::abs(left[static_cast<size_t>(i)] - left[static_cast<size_t>(i - 1)]));
    CHECK(step < 0.05f);
}



namespace {

double complexPhaseAt(const std::vector<float>& samples, size_t start, size_t count, double hz, double rate) {
    double real = 0.0;
    double imag = 0.0;
    std::ranges::for_each(std::views::iota(size_t{ 0 }, count), [&](size_t i) {
        if (start + i >= samples.size()) return;
        const double angle = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / rate;
        real += static_cast<double>(samples[start + i]) * std::cos(angle);
        imag -= static_cast<double>(samples[start + i]) * std::sin(angle);
    });
    return std::atan2(imag, real);
}

double windowRms(const std::vector<float>& samples, size_t start, size_t end) {
    const size_t clampedEnd = std::min(end, samples.size());
    if (clampedEnd <= start) return 0.0;
    double sumSq = 0.0;
    std::ranges::for_each(std::views::iota(start, clampedEnd), [&](size_t i) {
        const double v = samples[i];
        sumSq += v * v;
    });
    return std::sqrt(sumSq / static_cast<double>(clampedEnd - start));
}

} // namespace

TEST_CASE("Analytic pitch integration keeps fast snap sweeps phase-accurate across rates", "[synth][dsp]") {
    core::KickSettings settings{};
    settings.attackMs = 0.05f;
    settings.holdMs = 80.0f;
    settings.decayMs = 120.0f;
    settings.sweepOctaves = 4.5f;
    settings.sweepMs = 18.0f;
    settings.snapOctaves = 5.0f;
    settings.snapMs = 0.25f;
    settings.bodyTone = 0.0f;
    settings.knockDb = 0.0f;
    settings.subLevel = 0.0f;
    settings.clickLevel = 0.0f;
    settings.lowCutHz = 10.0f;
    settings.toneHz = 20000.0f;

    // 64 kHz runs 2x with an 11.5-sample decimator delay; 192 kHz runs 1x with zero delay.
    const auto hit64 = core::renderKick(settings, 64000.0, 60);
    const auto hit192 = core::renderKick(settings, 192000.0, 60);
    const double hz = core::kickFundamentalHz(60);
    const double decimatorDelaySec = 11.5 / 64000.0;
    const double measureTimeSec = 0.035;
    const size_t start64 = static_cast<size_t>(std::lround((measureTimeSec + decimatorDelaySec) * 64000.0));
    const double exact64Time = static_cast<double>(start64) / 64000.0 - decimatorDelaySec;
    const size_t start192 = static_cast<size_t>(std::lround(exact64Time * 192000.0));
    const double phase64 = complexPhaseAt(hit64, start64, 1280, hz, 64000.0);
    const double phase192 = complexPhaseAt(hit192, start192, 3840, hz, 192000.0);
    const double timeDiff = static_cast<double>(start192) / 192000.0 - exact64Time;
    const double compensated192 = phase192 - 2.0 * std::numbers::pi * hz * timeDiff;
    const double wrappedDiff = std::abs(std::remainder(phase64 - compensated192, 2.0 * std::numbers::pi));
    REQUIRE(wrappedDiff < 0.08);
}

TEST_CASE("Phase-locked sub reinforces the body throughout the pitch sweep transition", "[synth][sub][dsp]") {
    core::KickSettings base{};
    base.sweepOctaves = 2.6f;
    base.snapOctaves = 1.4f;
    base.bodyTone = 0.1f;
    base.knockDb = 0.0f;
    base.clickLevel = 0.0f;
    base.holdMs = 120.0f;
    base.decayMs = 200.0f;

    const std::array<float, 6> sweepTimes{ 18.0f, 23.0f, 29.0f, 35.0f, 41.0f, 47.0f };
    std::ranges::for_each(sweepTimes, [&](float sweepMs) {
        auto noSub = base;
        noSub.sweepMs = sweepMs;
        noSub.subLevel = 0.0f;
        auto fullSub = noSub;
        fullSub.subLevel = 1.0f;

        const auto dry = core::renderKick(noSub, 48000.0, 60);
        const auto reinforced = core::renderKick(fullSub, 48000.0, 60);
        // Around 0.24..0.34 * sweepMs, pitchOctavesAt crosses ~0.25 octaves (50/50 sub crossfade zone).
        const size_t start = static_cast<size_t>(48.0f * sweepMs * 0.24f);
        const size_t end = static_cast<size_t>(48.0f * sweepMs * 0.36f);
        CAPTURE(sweepMs);
        REQUIRE(windowRms(reinforced, start, end) > windowRms(dry, start, end) * 1.15);
    });
}

TEST_CASE("Oversampled ADAA body saturation adds warm low-mid even harmonics on driven hits", "[synth][dsp]") {
    core::KickSettings settings{};
    settings.sweepOctaves = 0.0f;
    settings.snapOctaves = 0.0f;
    settings.bodyTone = 0.8f;
    settings.knockDb = 0.0f;
    settings.clickLevel = 0.0f;
    settings.subLevel = 1.0f;
    settings.clickPunch = 0.0f;
    settings.holdMs = 200.0f;
    settings.decayMs = 200.0f;
    settings.toneHz = 12000.0f;

    // A 4096-sample Hann window places 2*f0 5.6 bins above f0 so fundamental leakage stays below -70 dB.
    const auto hit = core::renderKick(settings, 48000.0, 60);
    const double f0 = core::kickFundamentalHz(60);
    const auto hannMag = [&](double hz) {
        double re = 0.0;
        double im = 0.0;
        constexpr size_t count = 4096;
        std::ranges::for_each(std::views::iota(size_t{ 0 }, count), [&](size_t i) {
            const double w = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(count - 1)));
            const double s = static_cast<double>(hit[2400 + i]) * w;
            const double a = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / 48000.0;
            re += s * std::cos(a);
            im -= s * std::sin(a);
        });
        return std::hypot(re, im);
    };
    const double h1 = hannMag(f0);
    const double h2 = hannMag(f0 * 2.0);
    REQUIRE(h1 > 100.0);
    REQUIRE(h2 > h1 * 0.008);
}

TEST_CASE("ZDF SVF voice filters preserve steady DC state under fast cutoff modulation", "[synth][dsp]") {
    const double rate = 48000.0;
    openedmkick::dsp::Biquad filter;
    filter.c = openedmkick::dsp::lowpassCoeffs(200.0, 3.5, rate);
    std::ranges::for_each(std::views::iota(0, 4096), [&](int) {
        (void)filter.process(0.5f);
    });

    float maxDeviation = 0.0f;
    std::ranges::for_each(std::views::iota(0, 1024), [&](int n) {
        const double cutoff = 150.0 + 14850.0 * (0.5 + 0.5 * std::sin(0.31 * static_cast<double>(n)));
        filter.c = openedmkick::dsp::lowpassCoeffs(cutoff, 3.5, rate);
        const float y = filter.process(0.5f);
        REQUIRE(std::isfinite(y));
        maxDeviation = std::max(maxDeviation, std::abs(y - 0.5f));
    });
    REQUIRE(maxDeviation < 1.0e-4f);
}

TEST_CASE("Modal beater transient excites multiple inharmonic contact partials", "[synth][click][dsp]") {
    core::KickSettings settings{};
    settings.sweepOctaves = 0.0f;
    settings.snapOctaves = 0.0f;
    settings.bodyTone = 0.0f;
    settings.knockDb = 0.0f;
    settings.subLevel = 0.0f;
    settings.clickType = core::ClickType::beater;
    settings.clickLevel = 1.0f;
    settings.clickHz = 2000.0f;
    settings.clickMs = 16.0f;
    settings.attackMs = 0.05f;
    settings.holdMs = 20.0f;
    settings.decayMs = 20.0f;
    settings.lowCutHz = 20.0f;
    settings.toneHz = 20000.0f;

    const auto hit = core::renderKick(settings, 48000.0, 60);
    const double mode1 = goertzel(hit, 0, 768, 2000.0, 48000.0);
    const double valley = goertzel(hit, 0, 768, 2550.0, 48000.0);
    const double mode2 = goertzel(hit, 0, 768, 3186.0, 48000.0);
    const double mode3 = goertzel(hit, 0, 768, 4272.0, 48000.0);
    REQUIRE(mode1 > 0.2);
    REQUIRE(mode2 > valley * 1.45);
    REQUIRE(mode3 > mode1 * 0.12);
}

TEST_CASE("Reverse playback renders causal forward filters into cache and plays strictly in reverse", "[synth][reverse][dsp]") {
    core::KickSettings settings{};
    settings.sweepOctaves = 2.5f;
    settings.sweepMs = 45.0f;
    settings.knockHz = 175.0f;
    settings.knockDb = 9.0f;
    settings.toneHz = 4500.0f;
    settings.holdMs = 25.0f;
    settings.decayMs = 220.0f;

    const auto forward = core::renderKick(settings, 48000.0, 60);
    REQUIRE(forward.size() > 2000);

    core::KickVoice voice;
    voice.prepare(48000.0);
    voice.startReverse(settings, 60, 1.0f, static_cast<int>(forward.size()));
    std::vector<float> reversed(forward.size(), 0.0f);
    std::ranges::for_each(std::views::iota(size_t{ 0 }, forward.size()), [&](size_t i) {
        reversed[i] = voice.nextSample();
    });

    // After the raised-cosine tail fade-in and before the end declick, reversed matches exact time-reversed forward.
    const size_t checkStart = forward.size() / 3;
    const size_t checkEnd = forward.size() - 256;
    double dot = 0.0;
    double normA = 0.0;
    double normB = 0.0;
    std::ranges::for_each(std::views::iota(checkStart, checkEnd), [&](size_t i) {
        const double a = reversed[i];
        const double b = forward[forward.size() - 1 - i];
        dot += a * b;
        normA += a * a;
        normB += b * b;
    });
    const double correlation = dot / std::sqrt(std::max(1.0e-12, normA * normB));
    REQUIRE(correlation > 0.998);
    REQUIRE(std::abs(reversed.front()) < 1.0e-4f);
}

TEST_CASE("A reversed hit keeps its top end at 96 kHz", "[synth][reverse][dsp]") {
    // Level above 8 kHz against the full level, for a 300 ms reversed hit.
    const auto highShareDb = [](double rate) {
        core::KickVoice voice;
        voice.prepare(rate);
        const int length = static_cast<int>(rate * 0.3);
        voice.startReverse(core::KickSettings{}, 60, 1.0f, length);
        std::vector<double> reversed(static_cast<size_t>(length));
        for (auto& sample : reversed) sample = voice.nextSample();
        const double w = 2.0 * std::numbers::pi * 8000.0 / rate;
        const double alpha = std::sin(w) / std::sqrt(2.0);
        const double a0 = 1.0 + alpha;
        const std::array<double, 5> c{ (1.0 + std::cos(w)) / (2.0 * a0), -(1.0 + std::cos(w)) / a0,
                                       (1.0 + std::cos(w)) / (2.0 * a0), -2.0 * std::cos(w) / a0, (1.0 - alpha) / a0 };
        double total = 0.0;
        double high = 0.0;
        std::array<double, 4> first{};
        std::array<double, 4> second{};
        const auto highPass = [&c](double x, std::array<double, 4>& s) {
            const double y = c[0] * x + c[1] * s[0] + c[2] * s[1] - c[3] * s[2] - c[4] * s[3];
            s = { x, s[0], y, s[2] };
            return y;
        };
        for (const double sample : reversed) {
            const double filtered = highPass(highPass(sample, first), second);
            total += sample * sample;
            high += filtered * filtered;
        }
        return 10.0 * std::log10(high / total);
    };
    const double at48 = highShareDb(48000.0);
    CAPTURE(at48);
    CHECK(std::abs(highShareDb(96000.0) - at48) < 6.0);
}





TEST_CASE("MIDI note 60 (C3) plays the untransposed kick and note 48 an octave lower", "[synth][midi]") {
    REQUIRE(core::kDefaultMidiNote == 60);
    CHECK(core::noteName(60) == "C");
    CHECK(core::noteOctave(60) == 3);
    CHECK(core::noteOctave(36) == 1);
    REQUIRE_THAT(core::kickFundamentalHz(60), WithinAbs(core::noteFrequencyHz(36), 0.001f));
    REQUIRE_THAT(core::kickFundamentalHz(48), WithinAbs(core::noteFrequencyHz(24), 0.001f));

    core::KickSettings settings{};
    settings.sweepOctaves = settings.snapOctaves = 0.0f;
    settings.bodyTone = settings.knockDb = settings.subLevel = settings.clickLevel = 0.0f;
    settings.holdMs = 300.0f;
    settings.decayMs = 600.0f;
    settings.keyTracking = 1.0f;
    constexpr double rate = 48000.0;
    const auto peakHz = [&](int note) {
        const auto hit = core::renderKick(settings, rate, note);
        double best = 0.0, bestHz = 0.0;
        for (double hz = 20.0; hz <= 200.0; hz += 0.05) {
            const double level = goertzel(hit, static_cast<size_t>(rate * 0.01), static_cast<size_t>(rate * 0.25), hz, rate);
            if (level > best) { best = level; bestHz = hz; }
        }
        return bestHz;
    };
    const double base = peakHz(60);
    CHECK_THAT(base, WithinAbs(core::noteFrequencyHz(36), 0.5));
    CHECK_THAT(peakHz(48), WithinAbs(base * 0.5, 0.5));
    CHECK_THAT(peakHz(72), WithinAbs(base * 2.0, 1.0));
}

TEST_CASE("Corpus body models, click types, box cut, and 2500 ms tails produce distinct finite audio", "[synth][corpus]") {
    const auto renderBody = [](core::KickBodyModel model) {
        core::KickSettings settings{};
        settings.clickLevel = 0.0f;
        settings.bodyModel = model;
        settings.bodyColor = 0.8f;
        settings.bodyDetail = 0.65f;
        return core::renderKick(settings, 48000.0, 60);
    };
    const auto classic = renderBody(core::KickBodyModel::classic);
    const auto hardTokBody = renderBody(core::KickBodyModel::hardTok);
    const auto acousticShellBody = renderBody(core::KickBodyModel::acousticShell);
    const auto subImpactBody = renderBody(core::KickBodyModel::subImpact);
    const auto l1Diff = [](const std::vector<float>& a, const std::vector<float>& b) {
        REQUIRE(a.size() == b.size());
        return std::inner_product(a.begin(), a.end(), b.begin(), 0.0, std::plus<>(),
            [](float x, float y) { return std::abs(static_cast<double>(x) - static_cast<double>(y)); });
    };
    REQUIRE(std::ranges::all_of(hardTokBody, [](float s) { return std::isfinite(s); }));
    REQUIRE(std::ranges::all_of(acousticShellBody, [](float s) { return std::isfinite(s); }));
    REQUIRE(std::ranges::all_of(subImpactBody, [](float s) { return std::isfinite(s); }));
    REQUIRE(l1Diff(classic, hardTokBody) > 10.0);
    REQUIRE(l1Diff(classic, acousticShellBody) > 10.0);
    REQUIRE(l1Diff(classic, subImpactBody) > 10.0);
    REQUIRE(l1Diff(hardTokBody, acousticShellBody) > 10.0);
    REQUIRE(l1Diff(hardTokBody, subImpactBody) > 10.0);
    REQUIRE(l1Diff(acousticShellBody, subImpactBody) > 10.0);

    const auto renderTransient = [](core::ClickType type) {
        core::KickSettings settings{};
        settings.sweepOctaves = 0.0f;
        settings.snapOctaves = 0.0f;
        settings.bodyTone = 0.0f;
        settings.knockDb = 0.0f;
        settings.subLevel = 0.0f;
        settings.clickType = type;
        settings.clickLevel = 1.0f;
        settings.clickHz = 2800.0f;
        settings.clickMs = 14.0f;
        settings.holdMs = 20.0f;
        settings.decayMs = 25.0f;
        return core::renderKick(settings, 48000.0, 60);
    };
    const auto beaterClick = renderTransient(core::ClickType::beater);
    const auto analogClick = renderTransient(core::ClickType::analog);
    const auto acousticClick = renderTransient(core::ClickType::acoustic);
    const auto hardTokClick = renderTransient(core::ClickType::hardTok);
    REQUIRE(std::ranges::all_of(acousticClick, [](float s) { return std::isfinite(s); }));
    REQUIRE(std::ranges::all_of(hardTokClick, [](float s) { return std::isfinite(s); }));
    REQUIRE(l1Diff(beaterClick, acousticClick) > 1.0);
    REQUIRE(l1Diff(analogClick, hardTokClick) > 1.0);
    REQUIRE(l1Diff(acousticClick, hardTokClick) > 1.0);

    core::KickSettings boxSettings{};
    boxSettings.bodyModel = core::KickBodyModel::hardTok;
    boxSettings.bodyColor = 0.85f;
    boxSettings.clickLevel = 0.0f;
    boxSettings.subLevel = 0.25f;
    boxSettings.boxCutDb = 0.0f;
    const auto uncut = core::renderKick(boxSettings, 48000.0, 60);
    boxSettings.boxCutDb = 12.0f;
    const auto cut = core::renderKick(boxSettings, 48000.0, 60);
    const double boxEnergy0 = goertzel(uncut, 0, 4800, 330.0, 48000.0);
    const double boxEnergy12 = goertzel(cut, 0, 4800, 330.0, 48000.0);
    REQUIRE(boxEnergy0 > 1.0);
    REQUIRE(boxEnergy12 < boxEnergy0 * 0.55);

    core::KickSettings longTail{};
    longTail.holdMs = 100.0f;
    longTail.decayMs = 2500.0f;
    REQUIRE(core::hitLengthMs(longTail) > 2500.0f);
    core::KickVoice reverseVoice;
    reverseVoice.prepare(48000.0, true);
    reverseVoice.startReverse(longTail, 60, 1.0f, 120000);
    REQUIRE(reverseVoice.isActive());
    REQUIRE(std::isfinite(reverseVoice.nextSample()));
}
