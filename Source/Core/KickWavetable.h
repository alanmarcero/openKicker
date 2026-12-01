#pragma once

#include <array>

namespace openedmkick::core {

class KickWavetable {
public:
    static const KickWavetable& instance();
    [[nodiscard]] float sample(double phase, float frequency, float hostRate, float frame, float bank) const noexcept;

private:
    static constexpr int kBanks = 3;
    static constexpr int kFrames = 8;
    static constexpr int kMips = 6;
    static constexpr int kSize = 512;
    using Wave = std::array<float, kSize>;
    std::array<std::array<std::array<Wave, kMips>, kFrames>, kBanks> waves_{};
    KickWavetable();
    void generateWave(int bank, int frame, int mip);
    [[nodiscard]] float read(int bank, int frame, int mip, double phase) const noexcept;
};

} // namespace openedmkick::core
