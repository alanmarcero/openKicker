#include "KickWavetable.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace openedmkick::core {
namespace {
constexpr std::array<int, 6> kHarmonics{32, 16, 8, 4, 2, 1};
constexpr double kTau = 2.0 * std::numbers::pi;
}

const KickWavetable& KickWavetable::instance() {
    static const KickWavetable table;
    return table;
}

KickWavetable::KickWavetable() {
    for (int index = 0; index < kBanks * kFrames * kMips; ++index) {
        const int bank = index / (kFrames * kMips);
        const int frame = (index / kMips) % kFrames;
        generateWave(bank, frame, index % kMips);
    }
}

void KickWavetable::generateWave(int bank, int frame, int mip) {
    auto& wave = waves_[static_cast<size_t>(bank)][static_cast<size_t>(frame)][static_cast<size_t>(mip)];
    const double position = static_cast<double>(frame) / (kFrames - 1);
    for (int harmonic = 1; harmonic <= kHarmonics[static_cast<size_t>(mip)]; ++harmonic) {
        double amplitude = 1.0 / harmonic;
        if (bank == 0 && harmonic > 1) {
            const double parity = harmonic % 2 == 0 ? 0.2 : 1.0;
            amplitude *= position * parity;
        }
        if (bank == 1) {
            const double centre = 2.0 + position * 12.0;
            const double distance = (harmonic - centre) / 2.0;
            amplitude = (harmonic == 1 ? 0.8 : 0.0) + position * std::exp(-distance * distance) / std::sqrt(harmonic);
        }
        if (bank == 2 && harmonic > 1) amplitude *= position * (0.5 + 0.5 * std::sin(harmonic * 1.7));
        const double phase = bank == 2 ? position * harmonic * harmonic * 0.17 : 0.0;
        for (int i = 0; i < kSize; ++i)
            wave[static_cast<size_t>(i)] += static_cast<float>(amplitude * std::sin(kTau * harmonic * i / kSize + phase));
    }
    const auto peak = std::max_element(wave.begin(), wave.end(), [](float a, float b) { return std::abs(a) < std::abs(b); });
    const float scale = 0.95f / std::max(0.001f, std::abs(*peak));
    for (auto& value : wave) value *= scale;
}

float KickWavetable::read(int bank, int frame, int mip, double phase) const noexcept {
    const auto& wave = waves_[static_cast<size_t>(bank)][static_cast<size_t>(frame)][static_cast<size_t>(mip)];
    const double position = (phase - std::floor(phase)) * kSize;
    const int first = static_cast<int>(position);
    const float fraction = static_cast<float>(position - first);
    return std::lerp(wave[static_cast<size_t>(first)], wave[static_cast<size_t>((first + 1) % kSize)], fraction);
}

float KickWavetable::sample(double phase, float frequency, float hostRate, float frame, float bank) const noexcept {
    const float framePos = std::clamp(frame, 0.0f, 1.0f) * (kFrames - 1);
    const int frame0 = static_cast<int>(framePos);
    const int frame1 = std::min(frame0 + 1, kFrames - 1);
    const float bankPos = std::clamp(bank, 0.0f, 1.0f) * (kBanks - 1);
    const int bank0 = static_cast<int>(bankPos);
    const int bank1 = std::min(bank0 + 1, kBanks - 1);
    const float harmonicBudget = std::max(1.0f, 0.45f * hostRate / std::max(1.0f, frequency));
    const float mipPos = std::clamp(std::log2(32.0f / harmonicBudget), -1.0f, static_cast<float>(kMips - 2));
    const float mipFloor = std::floor(mipPos);
    const int mip0 = static_cast<int>(mipFloor) + 1;
    const int mip1 = std::min(mip0 + 1, kMips - 1);
    const auto atBank = [&](int index) {
        const auto atFrame = [&](int f) {
            const float first = read(index, f, mip0, phase);
            if (mip0 == mip1 || mipPos <= mipFloor) return first;
            return std::lerp(first, read(index, f, mip1, phase), mipPos - mipFloor);
        };
        const float first = atFrame(frame0);
        if (frame0 == frame1 || framePos <= static_cast<float>(frame0)) return first;
        return std::lerp(first, atFrame(frame1), framePos - frame0);
    };
    const float first = atBank(bank0);
    if (bank0 == bank1 || bankPos <= static_cast<float>(bank0)) return first;
    return std::lerp(first, atBank(bank1), bankPos - bank0);
}

} // namespace openedmkick::core
