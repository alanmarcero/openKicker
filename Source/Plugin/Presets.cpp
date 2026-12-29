#include "Presets.h"

#include "AutoSequencer.h"
#include "Effects.h"
#include "KickSynth.h"
#include "Parameters.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <ranges>

namespace openedmkick::presets {
namespace {

using core::ClickType;
using core::DistortionType;

struct KickProfile {
    const char* name;
    ClickType click;
    float sweepOct, sweepMs, sweepShape, snapOct, snapMs;
    float bodyTone, knockHz, knockDb, toneHz;
    float clickLevel, clickHz, clickMs, clickPunch;
    float holdMs, decayMs, decayShape, sub, subOctave, lowCutHz, width;
};

struct Room {
    float mix = 0.0f, decayMs = 680.0f;
};

struct SoundDesign {
    int model;
    float color, detail, fold, damping, subTail, drive;
    DistortionType distortion = DistortionType::tape;
    Room room{};
    float boxCutDb = 0.0f;
    float outputDb = 0.0f;
};

struct KickPatch {
    KickProfile profile;
    SoundDesign design;
};

// 128 sample-calibrated club, trance, uplifting, and psy kicks across 8 contiguous styles.
constexpr std::array<KickPatch, kFactoryProgramCount> kFactoryKicks {{
    // Uplifting
    { { "Uplifting / First Light", ClickType::beater, 1.81f, 33.0f, 0.34f, 0.35f, 7.49f, 0.49f, 240.0f, 3.2f, 8800.0f, 0.23f, 3200.0f, 0.9f, 0.6f, 44.0f, 155.0f, -0.08f, 0.63f, 0.23f, 20.0f, 0.08f },
      { 0, 0.1f, 0.1f, 0.0f, 0.82f, 0.0f, 0.0f, DistortionType::tape, {}, 0.0f, 0.0f } },
    { { "Uplifting / Glass Beater", ClickType::beater, 3.79f, 44.0f, -0.04f, 0.35f, 1.7f, 0.6f, 85.0f, 1.9f, 8800.0f, 0.62f, 7153.0f, 0.9f, 0.5f, 31.0f, 195.7f, -0.58f, 0.62f, 0.24f, 22.0f, 0.2f },
      { 14, 0.9f, 0.88f, 0.18f, 0.04f, 0.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Uplifting / Pure 138", ClickType::acoustic, 3.13f, 44.0f, -0.45f, 3.6f, 1.38f, 0.37f, 240.0f, 2.2f, 10408.0f, 0.62f, 4652.0f, 2.11f, 0.05f, 44.0f, 118.0f, -0.58f, 0.94f, 0.11f, 22.0f, 0.19f },
      { 14, 0.3f, 0.52f, 0.18f, 0.58f, 0.0f, 0.22f, DistortionType::tape, {}, 4.6f, 0.0f } },
    { { "Uplifting / Euphoria", ClickType::hardTok, 3.07f, 44.0f, -0.45f, 3.05f, 7.5f, 0.2f, 85.0f, 7.8f, 8800.0f, 0.18f, 11654.0f, 0.9f, 0.6f, 44.0f, 118.0f, -0.17f, 0.62f, 0.09f, 22.0f, 0.15f },
      { 14, 0.23f, 0.32f, 0.0f, 0.82f, 140.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Uplifting / Skyward", ClickType::hardTok, 1.15f, 44.0f, 0.76f, 2.38f, 0.4f, 0.72f, 240.0f, 5.7f, 8800.0f, 0.18f, 3200.0f, 0.9f, 0.05f, 44.0f, 118.0f, -0.08f, 0.62f, 0.24f, 22.0f, 0.11f },
      { 12, 0.48f, 0.65f, 0.02f, 0.44f, 372.6f, 0.22f, DistortionType::tape, {}, 9.1f, 0.0f } },
    { { "Uplifting / Wide Open", ClickType::tick, 4.6f, 44.0f, 0.42f, 3.6f, 0.6f, 0.14f, 85.0f, 1.8f, 18500.0f, 0.62f, 3200.0f, 9.0f, 0.49f, 44.0f, 310.0f, -0.08f, 0.64f, 0.0f, 22.0f, 0.11f },
      { 0, 0.32f, 0.52f, 0.04f, 0.16f, 389.0f, 0.22f, DistortionType::tape, { 0.08f, 270.0f }, 11.1f, 0.0f } },
    { { "Uplifting / Downbeat", ClickType::hardTok, 1.72f, 44.0f, -0.37f, 0.95f, 1.12f, 0.24f, 240.0f, 1.8f, 8800.0f, 0.62f, 12653.0f, 9.0f, 0.32f, 6.0f, 310.0f, -0.58f, 0.95f, 0.0f, 22.0f, 0.25f },
      { 8, 0.14f, 0.2f, 0.0f, 0.98f, 354.5f, 0.0f, DistortionType::tape, {}, 0.0f, 0.0f } },
    { { "Uplifting / Top Line", ClickType::hardTok, 1.72f, 44.0f, -0.45f, 0.95f, 1.81f, 0.24f, 158.1f, 3.6f, 16489.0f, 0.41f, 3200.0f, 9.0f, 0.52f, 44.0f, 310.0f, -0.08f, 0.95f, 0.0f, 22.0f, 0.12f },
      { 4, 0.14f, 0.2f, 0.0f, 0.98f, 480.0f, 0.06f, DistortionType::tape, {}, 8.1f, 0.0f } },
    { { "Uplifting / Clean Lift", ClickType::hardTok, 2.28f, 44.0f, 0.61f, 2.17f, 4.94f, 0.61f, 164.9f, 7.8f, 18500.0f, 0.62f, 3429.0f, 9.0f, 0.05f, 44.0f, 118.0f, -0.58f, 0.62f, 0.24f, 22.0f, 0.18f },
      { 14, 0.86f, 0.36f, 0.05f, 0.71f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Uplifting / Short Arc", ClickType::noise, 2.88f, 44.0f, 0.26f, 2.56f, 2.88f, 0.42f, 240.0f, 3.0f, 8800.0f, 0.62f, 3200.0f, 9.0f, 0.6f, 44.0f, 118.0f, -0.08f, 0.62f, 0.24f, 22.0f, 0.14f },
      { 14, 0.1f, 0.21f, 0.03f, 0.63f, 0.0f, 0.22f, DistortionType::tape, {}, 9.0f, 0.0f } },
    { { "Uplifting / Main Room", ClickType::beater, 3.77f, 44.0f, -0.45f, 0.35f, 0.44f, 0.68f, 97.1f, 1.8f, 18500.0f, 0.4f, 3200.0f, 1.8f, 0.13f, 44.0f, 118.0f, -0.58f, 0.84f, 0.24f, 22.0f, 0.05f },
      { 5, 0.9f, 0.88f, 0.18f, 0.62f, 0.0f, 0.22f, DistortionType::tape, {}, 3.9f, 0.0f } },
    { { "Uplifting / Morning Sun", ClickType::acoustic, 1.72f, 44.0f, 0.28f, 0.64f, 0.4f, 0.24f, 85.0f, 3.6f, 8800.0f, 0.21f, 3200.0f, 1.98f, 0.58f, 18.0f, 205.7f, -0.58f, 0.95f, 0.0f, 22.0f, 0.06f },
      { 4, 0.1f, 0.2f, 0.0f, 0.98f, 147.6f, 0.06f, DistortionType::tape, { 0.08f, 270.0f }, 0.8f, 0.0f } },
    { { "Uplifting / Silver Lining", ClickType::tick, 4.49f, 44.0f, -0.45f, 3.6f, 0.43f, 0.6f, 85.0f, 1.8f, 17565.0f, 0.62f, 9471.0f, 9.0f, 0.6f, 44.0f, 118.0f, -0.54f, 0.62f, 0.24f, 22.0f, 0.23f },
      { 12, 0.73f, 0.76f, 0.06f, 0.16f, 140.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Uplifting / Afterglow", ClickType::beater, 2.23f, 44.0f, -0.21f, 3.6f, 5.92f, 0.57f, 85.0f, 1.8f, 8800.0f, 0.29f, 3200.0f, 5.24f, 0.34f, 44.0f, 169.0f, -0.58f, 0.92f, 0.1f, 22.0f, 0.1f },
      { 2, 0.86f, 0.1f, 0.18f, 0.82f, 0.0f, 0.22f, DistortionType::tube, {}, 9.1f, 0.0f } },
    { { "Uplifting / Starlight", ClickType::hardTok, 1.15f, 10.0f, -0.45f, 3.18f, 0.4f, 0.72f, 85.0f, 7.8f, 16536.0f, 0.27f, 12751.0f, 9.0f, 0.05f, 44.0f, 108.0f, -0.08f, 0.94f, 0.15f, 22.0f, 0.18f },
      { 14, 0.18f, 0.72f, 0.06f, 0.82f, 140.0f, 0.12f, DistortionType::tape, {}, 0.0f, 0.0f } },
    { { "Uplifting / Horizon", ClickType::tick, 2.09f, 44.0f, -0.45f, 3.6f, 0.4f, 0.72f, 131.7f, 1.8f, 12857.0f, 0.41f, 3200.0f, 9.0f, 0.23f, 44.0f, 118.0f, -0.58f, 0.62f, 0.24f, 22.0f, 0.09f },
      { 14, 0.33f, 0.88f, 0.0f, 0.82f, 140.0f, 0.17f, DistortionType::tape, {}, 4.1f, 0.0f } },
    { { "Uplifting / Crystal Air", ClickType::hardTok, 1.15f, 10.0f, -0.45f, 1.62f, 2.1f, 0.19f, 131.2f, 6.4f, 18500.0f, 0.62f, 3615.0f, 1.81f, 0.6f, 44.0f, 310.0f, -0.08f, 0.75f, 0.0f, 22.0f, 0.18f },
      { 14, 0.46f, 0.88f, 0.18f, 0.59f, 254.4f, 0.0f, DistortionType::tape, {}, 3.0f, 0.0f } },
    { { "Uplifting / Sunburst 140", ClickType::analog, 3.97f, 44.0f, 0.13f, 3.6f, 7.5f, 0.14f, 199.4f, 1.8f, 18500.0f, 0.62f, 3200.0f, 1.84f, 0.4f, 44.0f, 118.0f, -0.58f, 0.83f, 0.02f, 22.0f, 0.05f },
      { 14, 0.9f, 0.87f, 0.18f, 0.82f, 140.0f, 0.22f, DistortionType::tape, { 0.08f, 270.0f }, 13.0f, 0.0f } },
    { { "Uplifting / Cloud Nine", ClickType::hardTok, 2.27f, 44.0f, -0.45f, 2.24f, 7.05f, 0.72f, 240.0f, 7.8f, 15070.0f, 0.51f, 5744.0f, 9.0f, 0.16f, 44.0f, 160.1f, -0.58f, 0.94f, 0.16f, 22.0f, 0.17f },
      { 14, 0.9f, 0.31f, 0.18f, 0.46f, 199.4f, 0.22f, DistortionType::tube, {}, 3.6f, 0.0f } },
    { { "Uplifting / Angelic Sub", ClickType::acoustic, 4.55f, 44.0f, 0.77f, 2.39f, 0.4f, 0.48f, 240.0f, 6.3f, 8800.0f, 0.62f, 7086.0f, 1.21f, 0.34f, 44.0f, 310.0f, -0.08f, 0.94f, 0.24f, 22.0f, 0.23f },
      { 14, 0.46f, 0.29f, 0.18f, 0.82f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Uplifting / Aurora Pulse", ClickType::tick, 4.27f, 44.0f, 0.31f, 3.13f, 1.12f, 0.72f, 164.0f, 1.9f, 9973.0f, 0.56f, 3200.0f, 0.9f, 0.6f, 44.0f, 138.3f, -0.58f, 0.62f, 0.07f, 22.0f, 0.07f },
      { 7, 0.14f, 0.13f, 0.0f, 0.34f, 165.0f, 0.17f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Uplifting / Halo Punch", ClickType::noise, 4.6f, 44.0f, 0.08f, 2.38f, 1.13f, 0.72f, 154.4f, 6.9f, 10687.0f, 0.18f, 3638.0f, 1.48f, 0.26f, 44.0f, 118.0f, -0.09f, 0.84f, 0.1f, 22.0f, 0.11f },
      { 9, 0.38f, 0.22f, 0.18f, 0.32f, 0.0f, 0.22f, DistortionType::tape, {}, 7.5f, 0.0f } },
    { { "Uplifting / Soaring Peak", ClickType::analog, 4.3f, 44.0f, 0.32f, 0.51f, 7.5f, 0.14f, 240.0f, 6.7f, 18302.0f, 0.62f, 3200.0f, 9.0f, 0.5f, 44.0f, 212.9f, -0.53f, 0.67f, 0.12f, 22.0f, 0.1f },
      { 6, 0.1f, 0.3f, 0.0f, 0.17f, 0.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Uplifting / Velvet Horizon", ClickType::hardTok, 3.87f, 44.0f, -0.28f, 3.6f, 0.4f, 0.72f, 85.0f, 6.5f, 8800.0f, 0.52f, 12931.0f, 6.46f, 0.4f, 44.0f, 118.0f, -0.43f, 0.66f, 0.24f, 22.0f, 0.21f },
      { 14, 0.47f, 0.45f, 0.16f, 0.11f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },

    // Trance
    { { "Trance / Peak Anthem", ClickType::beater, 4.34f, 10.0f, -0.45f, 3.59f, 6.91f, 0.22f, 240.0f, 7.8f, 8800.0f, 0.62f, 6085.0f, 6.51f, 0.6f, 6.0f, 310.0f, -0.58f, 0.96f, 0.0f, 22.0f, 0.22f },
      { 11, 0.51f, 0.74f, 0.0f, 0.94f, 140.0f, 0.22f, DistortionType::tape, {}, 12.3f, 0.0f } },
    { { "Trance / Vocal Pocket", ClickType::noise, 2.33f, 44.0f, -0.45f, 3.18f, 5.49f, 0.52f, 89.9f, 7.8f, 8800.0f, 0.62f, 3200.0f, 1.69f, 0.06f, 44.0f, 310.0f, -0.08f, 0.62f, 0.24f, 22.0f, 0.12f },
      { 14, 0.21f, 0.11f, 0.17f, 0.58f, 0.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Trance / Mainstage Lift", ClickType::analog, 4.05f, 44.0f, 0.2f, 3.21f, 3.36f, 0.58f, 115.3f, 7.8f, 8800.0f, 0.62f, 10679.0f, 9.0f, 0.18f, 35.7f, 310.0f, -0.58f, 0.62f, 0.17f, 22.0f, 0.22f },
      { 14, 0.29f, 0.65f, 0.11f, 0.56f, 140.0f, 0.22f, DistortionType::tape, {}, 2.2f, 0.0f } },
    { { "Trance / Stadium Drive", ClickType::analog, 3.54f, 44.0f, -0.45f, 3.6f, 6.22f, 0.44f, 85.0f, 1.8f, 18500.0f, 0.62f, 7193.0f, 2.26f, 0.6f, 44.0f, 118.0f, -0.58f, 0.93f, 0.12f, 22.0f, 0.19f },
      { 14, 0.9f, 0.88f, 0.18f, 0.17f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Trance / Melodic Pulse", ClickType::analog, 2.63f, 44.0f, 0.78f, 0.4f, 5.21f, 0.14f, 85.0f, 7.8f, 8800.0f, 0.18f, 3200.0f, 9.0f, 0.24f, 36.3f, 310.0f, -0.58f, 0.78f, 0.24f, 22.0f, 0.05f },
      { 6, 0.87f, 0.1f, 0.18f, 0.69f, 0.0f, 0.22f, DistortionType::tape, {}, 8.8f, 0.0f } },
    { { "Trance / Supersaw Anchor", ClickType::tick, 4.6f, 44.0f, 0.41f, 3.6f, 0.6f, 0.14f, 240.0f, 1.8f, 18500.0f, 0.18f, 9764.0f, 1.29f, 0.09f, 44.0f, 183.6f, -0.43f, 0.62f, 0.24f, 22.0f, 0.14f },
      { 2, 0.83f, 0.88f, 0.18f, 0.23f, 153.7f, 0.22f, DistortionType::tape, { 0.08f, 270.0f }, 13.0f, 0.0f } },
    { { "Trance / Sunset Breakdown", ClickType::beater, 3.93f, 44.0f, -0.45f, 3.6f, 4.81f, 0.14f, 240.0f, 7.8f, 8800.0f, 0.39f, 3424.0f, 4.14f, 0.05f, 44.0f, 118.0f, -0.08f, 0.9f, 0.24f, 22.0f, 0.13f },
      { 14, 0.9f, 0.7f, 0.18f, 0.19f, 248.1f, 0.17f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Trance / Laser Glow", ClickType::noise, 2.57f, 44.0f, 0.13f, 1.07f, 1.41f, 0.42f, 240.0f, 1.8f, 10891.0f, 0.62f, 5614.0f, 0.93f, 0.6f, 44.0f, 126.2f, -0.28f, 0.62f, 0.24f, 22.0f, 0.19f },
      { 12, 0.16f, 0.88f, 0.0f, 0.55f, 0.0f, 0.0f, DistortionType::tape, {}, 12.2f, 0.0f } },
    { { "Trance / Night Ferry", ClickType::tick, 4.6f, 44.0f, -0.45f, 1.62f, 1.87f, 0.34f, 240.0f, 5.4f, 17027.0f, 0.18f, 7617.0f, 0.9f, 0.6f, 44.0f, 145.0f, -0.58f, 0.94f, 0.0f, 22.0f, 0.12f },
      { 1, 0.1f, 0.65f, 0.18f, 0.76f, 140.0f, 0.22f, DistortionType::tube, {}, 0.0f, 0.0f } },
    { { "Trance / Neon Highway", ClickType::acoustic, 2.76f, 44.0f, -0.2f, 0.9f, 4.29f, 0.48f, 204.8f, 7.8f, 9810.0f, 0.18f, 10403.0f, 0.9f, 0.6f, 44.0f, 118.0f, -0.58f, 0.94f, 0.24f, 22.0f, 0.14f },
      { 6, 0.47f, 0.1f, 0.18f, 0.82f, 0.0f, 0.0f, DistortionType::tape, {}, 7.9f, 0.0f } },
    { { "Trance / High Altitude", ClickType::tick, 3.6f, 10.0f, -0.45f, 2.62f, 1.01f, 0.51f, 210.7f, 7.8f, 10549.0f, 0.62f, 12653.0f, 6.08f, 0.2f, 44.0f, 310.0f, -0.14f, 0.62f, 0.24f, 22.0f, 0.26f },
      { 14, 0.1f, 0.63f, 0.02f, 0.79f, 0.0f, 0.22f, DistortionType::tape, {}, 12.4f, 0.0f } },
    { { "Trance / Velvet Punch", ClickType::analog, 3.97f, 44.0f, -0.45f, 1.77f, 1.58f, 0.72f, 240.0f, 1.8f, 18500.0f, 0.26f, 4922.0f, 5.72f, 0.21f, 44.0f, 310.0f, -0.08f, 0.64f, 0.03f, 22.0f, 0.13f },
      { 14, 0.9f, 0.88f, 0.18f, 0.27f, 0.0f, 0.0f, DistortionType::tape, { 0.08f, 270.0f }, 13.0f, 0.0f } },
    { { "Trance / Arena Heartbeat", ClickType::analog, 4.6f, 44.0f, -0.19f, 0.45f, 0.62f, 0.72f, 91.7f, 7.8f, 15512.0f, 0.22f, 3200.0f, 2.49f, 0.13f, 44.0f, 230.6f, -0.58f, 0.62f, 0.24f, 22.0f, 0.1f },
      { 3, 0.18f, 0.8f, 0.03f, 0.28f, 0.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Trance / Open Roof", ClickType::hardTok, 2.26f, 44.0f, -0.45f, 2.93f, 7.5f, 0.72f, 147.8f, 7.6f, 8800.0f, 0.62f, 3200.0f, 9.0f, 0.13f, 44.0f, 118.0f, -0.08f, 0.94f, 0.0f, 22.0f, 0.05f },
      { 14, 0.9f, 0.37f, 0.18f, 0.67f, 0.0f, 0.22f, DistortionType::tube, {}, 1.2f, 0.0f } },
    { { "Trance / Solstice", ClickType::acoustic, 3.68f, 11.1f, -0.12f, 1.75f, 1.16f, 0.14f, 154.9f, 7.8f, 8800.0f, 0.62f, 6453.0f, 5.07f, 0.36f, 44.0f, 310.0f, -0.08f, 0.62f, 0.24f, 22.0f, 0.21f },
      { 14, 0.38f, 0.77f, 0.18f, 0.38f, 0.0f, 0.1f, DistortionType::tape, {}, 0.8f, 0.0f } },
    { { "Trance / Lucid Drop", ClickType::acoustic, 2.94f, 44.0f, -0.29f, 3.47f, 0.47f, 0.72f, 240.0f, 2.3f, 17861.0f, 0.62f, 9447.0f, 0.9f, 0.38f, 44.0f, 178.7f, -0.41f, 0.71f, 0.24f, 22.0f, 0.24f },
      { 14, 0.49f, 0.87f, 0.18f, 0.64f, 0.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Trance / Dream State", ClickType::noise, 2.51f, 44.0f, -0.35f, 3.1f, 2.31f, 0.17f, 240.0f, 6.6f, 18500.0f, 0.62f, 8896.0f, 9.0f, 0.14f, 44.0f, 118.0f, -0.24f, 0.94f, 0.24f, 22.0f, 0.25f },
      { 14, 0.9f, 0.66f, 0.18f, 0.82f, 157.9f, 0.0f, DistortionType::tape, {}, 0.0f, 0.0f } },
    { { "Trance / Emotional 136", ClickType::tick, 3.32f, 44.0f, -0.45f, 3.43f, 0.94f, 0.72f, 85.0f, 7.8f, 16209.0f, 0.62f, 3200.0f, 9.0f, 0.12f, 6.0f, 287.5f, -0.58f, 0.87f, 0.24f, 22.0f, 0.13f },
      { 1, 0.33f, 0.39f, 0.06f, 0.27f, 140.0f, 0.22f, DistortionType::tape, { 0.08f, 270.0f }, 11.6f, 0.0f } },
    { { "Trance / Stellar Drift", ClickType::analog, 2.49f, 44.0f, -0.19f, 0.35f, 0.56f, 0.18f, 85.0f, 1.8f, 18500.0f, 0.35f, 9466.0f, 9.0f, 0.43f, 44.0f, 141.6f, -0.58f, 0.82f, 0.24f, 22.0f, 0.17f },
      { 14, 0.9f, 0.88f, 0.18f, 0.27f, 201.9f, 0.22f, DistortionType::tube, {}, 11.3f, 0.0f } },
    { { "Trance / Midnight Anthem", ClickType::noise, 3.53f, 44.0f, 0.43f, 1.0f, 1.94f, 0.71f, 153.6f, 7.8f, 18500.0f, 0.4f, 4102.0f, 9.0f, 0.13f, 44.0f, 136.9f, -0.58f, 0.64f, 0.24f, 22.0f, 0.14f },
      { 14, 0.34f, 0.88f, 0.18f, 0.82f, 140.0f, 0.0f, DistortionType::tape, {}, 11.6f, 0.0f } },

    // Club
    { { "Club / Main Floor", ClickType::analog, 1.15f, 13.4f, -0.16f, 2.45f, 1.57f, 0.22f, 138.7f, 7.0f, 2800.0f, 0.18f, 1400.0f, 1.42f, 0.05f, 44.0f, 218.8f, -0.55f, 0.96f, 0.0f, 22.0f, 0.05f },
      { 11, 0.9f, 0.8f, 0.0f, 0.94f, 0.0f, 0.22f, DistortionType::tape, {}, 11.4f, 0.0f } },
    { { "Club / Felt Hammer", ClickType::beater, 1.15f, 44.0f, -0.45f, 3.6f, 3.51f, 0.25f, 240.0f, 7.8f, 6581.0f, 0.26f, 2182.0f, 0.9f, 0.39f, 44.0f, 203.6f, -0.48f, 0.62f, 0.24f, 22.0f, 0.1f },
      { 1, 0.25f, 0.1f, 0.0f, 0.14f, 0.0f, 0.15f, DistortionType::tape, {}, 9.6f, 0.0f } },
    { { "Club / Ibiza Terrace", ClickType::hardTok, 4.58f, 44.0f, -0.13f, 2.98f, 0.4f, 0.72f, 85.0f, 7.8f, 4582.0f, 0.62f, 11717.0f, 9.0f, 0.6f, 44.0f, 118.0f, -0.58f, 0.62f, 0.0f, 22.0f, 0.25f },
      { 1, 0.45f, 0.1f, 0.09f, 0.82f, 140.0f, 0.22f, DistortionType::tape, {}, 11.1f, 0.0f } },
    { { "Club / Jacking Point", ClickType::beater, 4.29f, 11.4f, 0.05f, 0.35f, 1.24f, 0.23f, 85.0f, 3.2f, 18500.0f, 0.62f, 13200.0f, 1.35f, 0.59f, 15.7f, 108.0f, -0.58f, 0.84f, 0.0f, 22.0f, 0.28f },
      { 14, 0.73f, 0.62f, 0.0f, 0.67f, 0.0f, 0.21f, DistortionType::tube, {}, 13.0f, 0.0f } },
    { { "Club / Loft Floor", ClickType::hardTok, 4.6f, 37.4f, 0.51f, 3.42f, 7.5f, 0.35f, 240.0f, 7.8f, 2800.0f, 0.57f, 3339.0f, 6.39f, 0.21f, 44.0f, 310.0f, -0.08f, 0.84f, 0.1f, 22.0f, 0.14f },
      { 9, 0.88f, 0.88f, 0.18f, 0.63f, 205.5f, 0.11f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Club / Velvet Knock", ClickType::acoustic, 4.6f, 10.0f, 0.29f, 3.6f, 0.4f, 0.31f, 240.0f, 7.8f, 13520.0f, 0.35f, 1400.0f, 0.9f, 0.05f, 13.4f, 153.3f, -0.08f, 0.91f, 0.24f, 22.0f, 0.04f },
      { 14, 0.73f, 0.88f, 0.18f, 0.04f, 0.0f, 0.0f, DistortionType::tape, {}, 9.8f, 0.0f } },
    { { "Club / Piano Groove", ClickType::analog, 1.15f, 44.0f, 0.36f, 0.35f, 0.4f, 0.72f, 85.0f, 5.5f, 2800.0f, 0.18f, 1552.0f, 9.0f, 0.6f, 6.0f, 118.0f, -0.08f, 0.94f, 0.24f, 22.0f, 0.08f },
      { 12, 0.67f, 0.79f, 0.18f, 0.45f, 480.0f, 0.22f, DistortionType::tape, { 0.08f, 250.0f }, 13.0f, 0.0f } },
    { { "Club / Warm Wax", ClickType::hardTok, 1.79f, 44.0f, 0.27f, 1.84f, 7.5f, 0.72f, 240.0f, 6.7f, 2800.0f, 0.39f, 1893.0f, 9.0f, 0.6f, 44.0f, 195.3f, -0.45f, 0.62f, 0.24f, 22.0f, 0.1f },
      { 3, 0.88f, 0.47f, 0.18f, 0.32f, 344.2f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Club / Back Booth", ClickType::hardTok, 1.15f, 10.0f, 0.18f, 3.6f, 7.5f, 0.72f, 87.0f, 2.8f, 9128.0f, 0.34f, 4454.0f, 9.0f, 0.6f, 26.4f, 108.0f, -0.08f, 0.73f, 0.0f, 22.0f, 0.14f },
      { 14, 0.1f, 0.49f, 0.18f, 0.33f, 0.0f, 0.22f, DistortionType::tube, {}, 0.3f, 0.0f } },
    { { "Club / Maple Punch", ClickType::beater, 3.2f, 44.0f, 0.57f, 2.47f, 1.34f, 0.63f, 190.7f, 3.8f, 10046.0f, 0.37f, 3909.0f, 9.0f, 0.6f, 44.0f, 310.0f, -0.08f, 0.94f, 0.24f, 22.0f, 0.13f },
      { 3, 0.1f, 0.88f, 0.11f, 0.73f, 284.5f, 0.19f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Club / Sunset Groove", ClickType::noise, 1.15f, 42.9f, 0.29f, 0.95f, 0.48f, 0.14f, 240.0f, 3.6f, 18500.0f, 0.62f, 3329.0f, 9.0f, 0.05f, 44.0f, 116.9f, -0.08f, 0.95f, 0.0f, 22.0f, 0.15f },
      { 8, 0.14f, 0.2f, 0.0f, 0.98f, 0.0f, 0.06f, DistortionType::tape, {}, 8.3f, 0.0f } },
    { { "Club / Deep Booth", ClickType::acoustic, 4.6f, 29.3f, -0.45f, 2.59f, 1.91f, 0.38f, 90.9f, 7.8f, 2800.0f, 0.62f, 4362.0f, 6.81f, 0.56f, 44.0f, 182.3f, -0.08f, 0.84f, 0.1f, 22.0f, 0.16f },
      { 9, 0.9f, 0.1f, 0.07f, 0.82f, 140.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Club / Four Corners", ClickType::hardTok, 3.04f, 44.0f, 0.51f, 0.57f, 0.5f, 0.72f, 240.0f, 1.8f, 2800.0f, 0.28f, 3044.0f, 1.84f, 0.5f, 44.0f, 118.0f, -0.08f, 0.94f, 0.0f, 22.0f, 0.11f },
      { 10, 0.56f, 0.83f, 0.0f, 0.21f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Club / Radio Bounce", ClickType::beater, 1.36f, 10.0f, 0.65f, 0.5f, 0.72f, 0.72f, 152.5f, 7.8f, 2800.0f, 0.62f, 1931.0f, 9.0f, 0.07f, 44.0f, 108.0f, -0.08f, 0.87f, 0.24f, 22.0f, 0.13f },
      { 2, 0.67f, 0.67f, 0.0f, 0.38f, 140.0f, 0.19f, DistortionType::tube, {}, 13.0f, 0.0f } },
    { { "Club / VIP Room", ClickType::hardTok, 1.15f, 44.0f, 0.06f, 0.35f, 0.76f, 0.19f, 85.0f, 6.3f, 9929.0f, 0.62f, 1400.0f, 3.17f, 0.42f, 23.8f, 195.1f, -0.58f, 0.96f, 0.0f, 22.0f, 0.09f },
      { 11, 0.9f, 0.39f, 0.0f, 0.94f, 0.0f, 0.22f, DistortionType::tape, { 0.08f, 250.0f }, 10.2f, 0.0f } },
    { { "Club / Tight Arena", ClickType::tick, 3.71f, 44.0f, 0.52f, 3.29f, 7.5f, 0.72f, 120.3f, 4.4f, 2800.0f, 0.53f, 1400.0f, 4.11f, 0.05f, 44.0f, 310.0f, -0.08f, 0.62f, 0.24f, 22.0f, 0.09f },
      { 0, 0.14f, 0.1f, 0.0f, 0.82f, 0.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Club / Deep Dancefloor", ClickType::hardTok, 3.96f, 44.0f, 0.05f, 3.51f, 0.97f, 0.72f, 240.0f, 1.8f, 3379.0f, 0.59f, 1400.0f, 9.0f, 0.12f, 44.0f, 140.3f, -0.08f, 0.62f, 0.24f, 22.0f, 0.04f },
      { 13, 0.65f, 0.1f, 0.09f, 0.04f, 355.1f, 0.22f, DistortionType::tape, {}, 11.6f, 0.0f } },
    { { "Club / Disco Snap", ClickType::hardTok, 1.96f, 44.0f, 0.34f, 2.13f, 1.95f, 0.22f, 240.0f, 4.4f, 18500.0f, 0.18f, 1400.0f, 5.1f, 0.05f, 44.0f, 118.0f, -0.17f, 0.96f, 0.0f, 22.0f, 0.04f },
      { 11, 0.21f, 0.88f, 0.0f, 0.94f, 0.0f, 0.22f, DistortionType::tape, {}, 2.2f, 0.0f } },
    { { "Club / Midnight Velvet", ClickType::analog, 1.56f, 44.0f, -0.45f, 3.36f, 0.94f, 0.72f, 216.7f, 3.9f, 3726.0f, 0.18f, 2491.0f, 9.0f, 0.6f, 6.0f, 152.3f, -0.58f, 0.62f, 0.12f, 22.0f, 0.1f },
      { 14, 0.9f, 0.41f, 0.0f, 0.1f, 0.0f, 0.09f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Club / Rooftop Glow", ClickType::beater, 2.5f, 44.0f, 0.43f, 3.6f, 6.7f, 0.72f, 172.9f, 6.5f, 2800.0f, 0.62f, 2134.0f, 9.0f, 0.6f, 44.0f, 310.0f, -0.58f, 0.62f, 0.24f, 22.0f, 0.13f },
      { 0, 0.61f, 0.1f, 0.0f, 0.43f, 140.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },

    // Psy
    { { "Psy / Triplet", ClickType::beater, 2.8f, 28.0f, 0.34f, 3.54f, 6.26f, 0.28f, 240.0f, 1.8f, 12205.0f, 0.55f, 4359.0f, 8.12f, 0.54f, 16.0f, 116.0f, -0.58f, 0.94f, 0.0f, 26.0f, 0.16f },
      { 14, 0.9f, 0.88f, 0.0f, 0.08f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Pinpoint", ClickType::tick, 3.66f, 28.0f, 0.34f, 3.17f, 3.05f, 0.14f, 134.3f, 7.8f, 10414.0f, 0.18f, 4298.0f, 0.9f, 0.59f, 16.0f, 142.0f, -0.08f, 0.62f, 0.0f, 26.0f, 0.1f },
      { 14, 0.9f, 0.88f, 0.01f, 0.47f, 0.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Full On", ClickType::acoustic, 4.6f, 28.0f, 0.34f, 1.14f, 1.09f, 0.72f, 92.8f, 1.8f, 18249.0f, 0.62f, 10597.0f, 2.43f, 0.05f, 16.0f, 131.9f, -0.08f, 0.62f, 0.0f, 26.0f, 0.22f },
      { 12, 0.44f, 0.88f, 0.16f, 0.7f, 0.0f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Elastic", ClickType::analog, 4.6f, 28.0f, 0.34f, 0.35f, 2.66f, 0.48f, 240.0f, 7.8f, 15501.0f, 0.58f, 1400.0f, 4.48f, 0.06f, 16.0f, 116.0f, -0.58f, 0.84f, 0.0f, 26.0f, 0.06f },
      { 9, 0.36f, 0.14f, 0.18f, 0.16f, 0.0f, 0.22f, DistortionType::tube, {}, 2.5f, 0.0f } },
    { { "Psy / Morning Laser", ClickType::noise, 3.66f, 28.0f, 0.59f, 3.6f, 0.4f, 0.72f, 240.0f, 7.8f, 10242.0f, 0.23f, 2030.0f, 0.9f, 0.3f, 16.0f, 142.0f, -0.23f, 0.62f, 0.0f, 26.0f, 0.09f },
      { 10, 0.3f, 0.5f, 0.12f, 0.04f, 0.0f, 0.22f, DistortionType::tape, {}, 9.6f, 0.0f } },
    { { "Psy / Acid Tick", ClickType::tick, 3.24f, 28.0f, 0.34f, 2.87f, 2.1f, 0.64f, 89.7f, 7.0f, 12029.0f, 0.62f, 1400.0f, 3.42f, 0.05f, 16.0f, 131.2f, -0.56f, 0.88f, 0.0f, 26.0f, 0.1f },
      { 14, 0.72f, 0.19f, 0.0f, 0.39f, 0.0f, 0.02f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Short Circuit", ClickType::tick, 3.69f, 28.0f, 0.34f, 0.53f, 0.4f, 0.14f, 85.0f, 7.8f, 6930.0f, 0.62f, 11146.0f, 9.0f, 0.09f, 16.0f, 142.0f, -0.08f, 0.9f, 0.0f, 26.0f, 0.24f },
      { 14, 0.66f, 0.68f, 0.15f, 0.46f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Ground Wire", ClickType::tick, 3.28f, 28.0f, 0.34f, 1.41f, 0.4f, 0.23f, 85.0f, 1.8f, 18500.0f, 0.62f, 10493.0f, 4.92f, 0.07f, 16.0f, 116.0f, -0.58f, 0.71f, 0.0f, 26.0f, 0.24f },
      { 14, 0.9f, 0.88f, 0.0f, 0.63f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Microdose", ClickType::hardTok, 1.72f, 28.0f, 0.34f, 0.95f, 0.4f, 0.24f, 85.0f, 3.4f, 2800.0f, 0.62f, 1727.0f, 9.0f, 0.24f, 16.0f, 142.0f, -0.08f, 0.95f, 0.0f, 26.0f, 0.13f },
      { 8, 0.14f, 0.2f, 0.0f, 0.98f, 0.0f, 0.05f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Prog Psy Bounce", ClickType::beater, 4.6f, 25.3f, 0.34f, 0.72f, 4.08f, 0.72f, 240.0f, 3.1f, 2800.0f, 0.62f, 6706.0f, 9.0f, 0.18f, 16.0f, 111.3f, -0.47f, 0.84f, 0.0f, 26.0f, 0.23f },
      { 9, 0.19f, 0.15f, 0.13f, 0.04f, 0.0f, 0.22f, DistortionType::tape, {}, 9.4f, 0.0f } },
    { { "Psy / Goa Needle", ClickType::analog, 4.6f, 28.0f, 0.34f, 2.24f, 7.5f, 0.31f, 85.0f, 7.8f, 13240.0f, 0.62f, 3234.0f, 9.0f, 0.44f, 16.0f, 116.0f, -0.58f, 0.62f, 0.0f, 26.0f, 0.16f },
      { 14, 0.61f, 0.88f, 0.02f, 0.63f, 0.0f, 0.05f, DistortionType::tape, {}, 12.1f, 0.0f } },
    { { "Psy / Forest Hollow", ClickType::beater, 4.6f, 28.0f, 0.34f, 1.78f, 2.43f, 0.72f, 139.0f, 7.0f, 17565.0f, 0.62f, 1400.0f, 0.9f, 0.08f, 16.0f, 142.0f, -0.58f, 0.84f, 0.0f, 26.0f, 0.07f },
      { 9, 0.54f, 0.26f, 0.01f, 0.58f, 0.0f, 0.22f, DistortionType::tape, {}, 7.1f, 0.0f } },
    { { "Psy / Twilight Zap", ClickType::beater, 4.6f, 28.0f, 0.34f, 0.78f, 1.07f, 0.72f, 240.0f, 1.8f, 11597.0f, 0.62f, 11254.0f, 9.0f, 0.15f, 16.0f, 142.0f, -0.08f, 0.62f, 0.0f, 26.0f, 0.24f },
      { 0, 0.54f, 0.88f, 0.0f, 0.12f, 0.0f, 0.0f, DistortionType::tape, {}, 2.8f, 0.0f } },
    { { "Psy / Fractal Sub", ClickType::hardTok, 4.0f, 28.0f, 0.63f, 1.32f, 0.4f, 0.72f, 240.0f, 1.8f, 10540.0f, 0.62f, 8042.0f, 9.0f, 0.6f, 16.0f, 142.0f, -0.08f, 0.62f, 0.0f, 26.0f, 0.24f },
      { 13, 0.81f, 0.23f, 0.06f, 0.39f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Hi-Tech Precision", ClickType::hardTok, 4.6f, 28.0f, 0.34f, 1.17f, 7.5f, 0.72f, 85.0f, 2.8f, 12810.0f, 0.18f, 11882.0f, 0.9f, 0.1f, 16.0f, 116.0f, -0.58f, 0.92f, 0.0f, 26.0f, 0.15f },
      { 14, 0.48f, 0.88f, 0.18f, 0.81f, 0.0f, 0.22f, DistortionType::tape, {}, 2.8f, 0.0f } },
    { { "Psy / Zenon Rubber", ClickType::analog, 3.05f, 28.0f, 0.34f, 2.78f, 1.06f, 0.22f, 85.0f, 4.4f, 5010.0f, 0.55f, 4111.0f, 9.0f, 0.37f, 16.0f, 116.0f, -0.16f, 0.96f, 0.0f, 26.0f, 0.15f },
      { 11, 0.78f, 0.62f, 0.0f, 0.94f, 0.0f, 0.22f, DistortionType::tape, {}, 6.4f, 0.0f } },
    { { "Psy / Solar Orbit", ClickType::beater, 2.55f, 28.0f, 0.36f, 2.33f, 0.4f, 0.63f, 240.0f, 1.8f, 5187.0f, 0.62f, 1400.0f, 1.41f, 0.52f, 16.0f, 142.0f, -0.08f, 0.62f, 0.0f, 26.0f, 0.1f },
      { 14, 0.25f, 0.88f, 0.18f, 0.2f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Psy / Quantum Snap", ClickType::tick, 3.9f, 28.0f, 0.34f, 3.29f, 7.5f, 0.19f, 85.0f, 6.8f, 18500.0f, 0.18f, 10798.0f, 9.0f, 0.34f, 16.0f, 142.0f, -0.58f, 0.62f, 0.0f, 26.0f, 0.15f },
      { 12, 0.82f, 0.88f, 0.09f, 0.04f, 0.0f, 0.22f, DistortionType::tape, {}, 5.9f, 0.0f } },

    // Progressive
    { { "Progressive / Soft Edge", ClickType::hardTok, 1.58f, 44.0f, 0.08f, 2.13f, 0.4f, 0.14f, 240.0f, 7.8f, 3200.0f, 0.38f, 5763.0f, 5.03f, 0.22f, 44.0f, 192.6f, -0.44f, 0.84f, 0.1f, 20.0f, 0.15f },
      { 9, 0.57f, 0.56f, 0.0f, 0.82f, 140.0f, 0.05f, DistortionType::tape, {}, 2.8f, 0.0f } },
    { { "Progressive / Indigo", ClickType::tick, 2.45f, 14.5f, -0.11f, 0.35f, 3.94f, 0.46f, 222.0f, 3.5f, 9914.0f, 0.62f, 9087.0f, 9.0f, 0.29f, 29.0f, 145.0f, -0.08f, 0.62f, 0.24f, 20.0f, 0.23f },
      { 1, 0.8f, 0.88f, 0.0f, 0.04f, 0.0f, 0.01f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Progressive / Closed Beater", ClickType::noise, 1.2f, 44.0f, 0.13f, 1.93f, 0.4f, 0.35f, 240.0f, 7.8f, 11500.0f, 0.18f, 1400.0f, 3.03f, 0.6f, 30.6f, 219.9f, -0.33f, 0.84f, 0.0f, 20.0f, 0.07f },
      { 9, 0.74f, 0.85f, 0.13f, 0.31f, 0.0f, 0.12f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Progressive / Undercurrent", ClickType::beater, 2.05f, 44.0f, -0.23f, 1.39f, 0.4f, 0.26f, 195.5f, 3.3f, 3670.0f, 0.18f, 3031.0f, 4.22f, 0.5f, 44.0f, 265.0f, -0.58f, 0.94f, 0.24f, 20.0f, 0.1f },
      { 14, 0.28f, 0.76f, 0.18f, 0.82f, 250.5f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Progressive / Blue Hour", ClickType::analog, 2.45f, 44.0f, -0.45f, 3.14f, 0.4f, 0.46f, 126.3f, 7.8f, 3200.0f, 0.23f, 1400.0f, 2.12f, 0.12f, 12.2f, 145.0f, -0.58f, 0.62f, 0.24f, 20.0f, 0.05f },
      { 14, 0.9f, 0.51f, 0.18f, 0.36f, 0.0f, 0.12f, DistortionType::tape, {}, 2.7f, 0.0f } },
    { { "Progressive / Velvet Sub", ClickType::acoustic, 1.83f, 44.0f, 0.41f, 2.83f, 0.4f, 0.46f, 240.0f, 7.2f, 3200.0f, 0.18f, 7236.0f, 9.0f, 0.58f, 44.0f, 255.8f, -0.08f, 0.62f, 0.14f, 20.0f, 0.14f },
      { 13, 0.41f, 0.74f, 0.0f, 0.69f, 0.0f, 0.0f, DistortionType::tape, {}, 0.2f, 0.0f } },
    { { "Progressive / Slow Rise", ClickType::tick, 2.45f, 15.2f, 0.14f, 1.22f, 0.4f, 0.46f, 176.8f, 1.8f, 11500.0f, 0.18f, 10785.0f, 0.9f, 0.25f, 44.0f, 145.0f, -0.58f, 0.69f, 0.24f, 20.0f, 0.14f },
      { 1, 0.78f, 0.76f, 0.18f, 0.09f, 0.0f, 0.12f, DistortionType::tape, {}, 2.3f, 0.0f } },
    { { "Progressive / Muted Tap", ClickType::noise, 1.2f, 44.0f, 0.6f, 1.22f, 2.96f, 0.22f, 240.0f, 1.8f, 4673.0f, 0.18f, 1400.0f, 7.53f, 0.34f, 44.0f, 265.0f, -0.08f, 0.96f, 0.0f, 20.0f, 0.07f },
      { 11, 0.48f, 0.64f, 0.0f, 0.94f, 0.0f, 0.11f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Progressive / Coastal Air", ClickType::hardTok, 2.45f, 44.0f, -0.45f, 0.35f, 0.4f, 0.32f, 85.0f, 7.0f, 3868.0f, 0.62f, 2527.0f, 9.0f, 0.6f, 44.0f, 265.0f, -0.08f, 0.65f, 0.0f, 20.0f, 0.15f },
      { 14, 0.37f, 0.24f, 0.18f, 0.82f, 140.0f, 0.12f, DistortionType::tape, {}, 4.2f, 0.0f } },
    { { "Progressive / Twilight Bay", ClickType::noise, 1.95f, 44.0f, 0.1f, 3.6f, 0.53f, 0.46f, 191.3f, 1.8f, 9235.0f, 0.62f, 9536.0f, 5.87f, 0.49f, 6.0f, 265.0f, -0.08f, 0.94f, 0.0f, 20.0f, 0.21f },
      { 14, 0.7f, 0.26f, 0.18f, 0.52f, 252.5f, 0.0f, DistortionType::tape, {}, 2.9f, 0.0f } },
    { { "Progressive / Deep Pluck", ClickType::analog, 2.14f, 11.0f, -0.45f, 3.6f, 4.82f, 0.46f, 240.0f, 7.8f, 3200.0f, 0.62f, 4695.0f, 6.6f, 0.44f, 6.0f, 145.0f, -0.08f, 0.77f, 0.24f, 20.0f, 0.18f },
      { 14, 0.1f, 0.23f, 0.07f, 0.39f, 0.0f, 0.12f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Progressive / Silk Chord", ClickType::acoustic, 2.12f, 44.0f, -0.45f, 3.6f, 4.11f, 0.46f, 240.0f, 6.0f, 11500.0f, 0.18f, 1400.0f, 1.03f, 0.6f, 44.0f, 170.4f, -0.08f, 0.62f, 0.22f, 20.0f, 0.04f },
      { 13, 0.9f, 0.88f, 0.07f, 0.39f, 0.0f, 0.1f, DistortionType::tape, {}, 6.4f, 0.0f } },
    { { "Progressive / Warm Birch", ClickType::acoustic, 1.8f, 44.0f, -0.45f, 3.6f, 0.91f, 0.22f, 158.0f, 5.9f, 10470.0f, 0.62f, 3022.0f, 0.9f, 0.6f, 44.0f, 148.7f, -0.35f, 0.96f, 0.0f, 20.0f, 0.17f },
      { 11, 0.9f, 0.31f, 0.0f, 0.94f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Progressive / Ocean Floor", ClickType::acoustic, 2.44f, 44.0f, -0.45f, 1.61f, 0.4f, 0.36f, 144.2f, 4.6f, 11500.0f, 0.62f, 13200.0f, 9.0f, 0.36f, 44.0f, 235.8f, -0.08f, 0.62f, 0.24f, 20.0f, 0.23f },
      { 14, 0.46f, 0.1f, 0.0f, 0.82f, 164.7f, 0.12f, DistortionType::tape, {}, 13.0f, 0.0f } },

    // Rolling
    { { "Rolling / Pocket", ClickType::hardTok, 1.15f, 34.7f, 0.78f, 3.6f, 2.44f, 0.22f, 101.7f, 7.8f, 15193.0f, 0.62f, 13200.0f, 9.0f, 0.26f, 19.0f, 155.0f, -0.08f, 0.96f, 0.0f, 24.0f, 0.27f },
      { 11, 0.65f, 0.64f, 0.0f, 0.94f, 140.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Rolling / Offbeat", ClickType::noise, 1.15f, 24.6f, 0.59f, 3.08f, 0.4f, 0.72f, 240.0f, 7.8f, 15497.0f, 0.4f, 2559.0f, 9.0f, 0.42f, 19.0f, 142.6f, -0.08f, 0.94f, 0.24f, 24.0f, 0.12f },
      { 14, 0.77f, 0.67f, 0.18f, 0.45f, 148.3f, 0.21f, DistortionType::tape, {}, 9.8f, 0.0f } },
    { { "Rolling / Undertow", ClickType::hardTok, 4.6f, 44.0f, 0.78f, 0.35f, 4.33f, 0.22f, 105.7f, 3.6f, 2800.0f, 0.62f, 3376.0f, 1.03f, 0.27f, 19.0f, 144.2f, -0.08f, 0.72f, 0.09f, 24.0f, 0.18f },
      { 1, 0.26f, 0.21f, 0.0f, 0.75f, 0.0f, 0.19f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Rolling / Needle", ClickType::analog, 1.78f, 10.0f, 0.7f, 0.71f, 2.73f, 0.14f, 174.7f, 7.8f, 15175.0f, 0.47f, 1914.0f, 9.0f, 0.38f, 19.0f, 127.8f, -0.08f, 0.84f, 0.1f, 24.0f, 0.11f },
      { 9, 0.34f, 0.56f, 0.18f, 0.69f, 140.0f, 0.2f, DistortionType::tube, {}, 4.7f, 0.0f } },
    { { "Rolling / Low Rider", ClickType::noise, 2.86f, 10.0f, -0.42f, 2.6f, 6.28f, 0.63f, 240.0f, 7.8f, 13139.0f, 0.49f, 1493.0f, 1.19f, 0.18f, 19.0f, 108.0f, -0.08f, 0.72f, 0.24f, 24.0f, 0.09f },
      { 0, 0.56f, 0.13f, 0.0f, 0.04f, 140.0f, 0.22f, DistortionType::tape, {}, 8.7f, 0.0f } },
    { { "Rolling / Slipstream", ClickType::beater, 2.53f, 44.0f, 0.13f, 3.6f, 1.39f, 0.55f, 240.0f, 2.5f, 2800.0f, 0.27f, 1400.0f, 0.9f, 0.2f, 19.0f, 140.7f, -0.36f, 0.72f, 0.24f, 24.0f, 0.06f },
      { 12, 0.8f, 0.88f, 0.15f, 0.08f, 0.0f, 0.22f, DistortionType::tape, {}, 7.4f, 0.0f } },
    { { "Rolling / Bass Stitch", ClickType::acoustic, 3.97f, 19.7f, 0.59f, 2.85f, 1.57f, 0.72f, 240.0f, 7.8f, 18500.0f, 0.18f, 8657.0f, 0.92f, 0.06f, 8.0f, 155.0f, -0.08f, 0.72f, 0.03f, 24.0f, 0.12f },
      { 14, 0.33f, 0.16f, 0.07f, 0.08f, 0.0f, 0.22f, DistortionType::tape, {}, 3.9f, 0.0f } },
    { { "Rolling / Late Shift", ClickType::hardTok, 4.6f, 10.0f, 0.78f, 3.1f, 3.51f, 0.24f, 89.1f, 1.8f, 18096.0f, 0.18f, 1400.0f, 1.35f, 0.6f, 12.8f, 112.1f, -0.08f, 0.94f, 0.24f, 24.0f, 0.07f },
      { 6, 0.9f, 0.1f, 0.18f, 0.68f, 0.0f, 0.22f, DistortionType::tape, {}, 3.6f, 0.0f } },
    { { "Rolling / Sixteenth Lock", ClickType::beater, 2.9f, 44.0f, 0.38f, 3.33f, 1.74f, 0.22f, 114.4f, 4.3f, 2800.0f, 0.18f, 3709.0f, 2.8f, 0.28f, 19.0f, 118.0f, -0.58f, 0.96f, 0.0f, 24.0f, 0.1f },
      { 11, 0.32f, 0.7f, 0.0f, 0.94f, 0.0f, 0.08f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Rolling / Clean Engine", ClickType::tick, 2.12f, 44.0f, -0.18f, 1.61f, 0.4f, 0.44f, 85.0f, 7.8f, 6095.0f, 0.24f, 2933.0f, 9.0f, 0.05f, 19.0f, 155.0f, -0.08f, 0.84f, 0.1f, 24.0f, 0.11f },
      { 9, 0.58f, 0.44f, 0.18f, 0.67f, 0.0f, 0.0f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Rolling / Groove Rail", ClickType::analog, 2.59f, 44.0f, 0.52f, 1.52f, 0.59f, 0.15f, 240.0f, 3.4f, 18500.0f, 0.62f, 1400.0f, 3.26f, 0.05f, 8.0f, 126.3f, -0.58f, 0.73f, 0.24f, 24.0f, 0.07f },
      { 14, 0.9f, 0.4f, 0.18f, 0.43f, 0.0f, 0.22f, DistortionType::tape, {}, 9.2f, 0.0f } },
    { { "Rolling / Fast Sub", ClickType::noise, 3.12f, 44.0f, 0.78f, 1.56f, 0.59f, 0.72f, 95.6f, 7.8f, 18500.0f, 0.18f, 1400.0f, 1.37f, 0.05f, 19.0f, 155.0f, -0.08f, 0.72f, 0.24f, 24.0f, 0.04f },
      { 14, 0.1f, 0.3f, 0.04f, 0.75f, 277.4f, 0.0f, DistortionType::tape, {}, 0.6f, 0.0f } },

    // Classic Trance
    { { "Classic Trance / Nine O Nine", ClickType::beater, 1.42f, 17.2f, 0.18f, 3.6f, 0.65f, 0.37f, 85.0f, 4.5f, 4487.0f, 0.18f, 1400.0f, 9.0f, 0.6f, 44.0f, 277.3f, -0.33f, 0.62f, 0.24f, 22.0f, 0.05f },
      { 14, 0.72f, 0.29f, 0.18f, 0.72f, 187.7f, 0.16f, DistortionType::tape, {}, 5.0f, 0.0f } },
    { { "Classic Trance / Euphoria 99", ClickType::hardTok, 1.29f, 42.6f, 0.78f, 0.73f, 0.61f, 0.28f, 240.0f, 7.8f, 4747.0f, 0.62f, 1400.0f, 9.0f, 0.6f, 35.5f, 310.0f, -0.08f, 0.62f, 0.24f, 22.0f, 0.07f },
      { 6, 0.9f, 0.1f, 0.18f, 0.08f, 371.8f, 0.16f, DistortionType::tape, {}, 4.5f, 0.0f } },
    { { "Classic Trance / Vinyl Tap", ClickType::hardTok, 1.69f, 44.0f, -0.45f, 2.44f, 0.4f, 0.72f, 240.0f, 3.2f, 2800.0f, 0.62f, 1747.0f, 1.05f, 0.41f, 44.0f, 310.0f, -0.17f, 0.62f, 0.0f, 22.0f, 0.12f },
      { 1, 0.1f, 0.32f, 0.18f, 0.04f, 480.0f, 0.16f, DistortionType::tape, {}, 1.1f, 0.0f } },
    { { "Classic Trance / White Label", ClickType::beater, 4.6f, 44.0f, -0.45f, 3.6f, 7.5f, 0.72f, 85.0f, 2.3f, 18500.0f, 0.62f, 1400.0f, 0.9f, 0.6f, 44.0f, 118.0f, -0.58f, 0.94f, 0.24f, 22.0f, 0.05f },
      { 6, 0.19f, 0.1f, 0.14f, 0.8f, 342.5f, 0.0f, DistortionType::tape, {}, 5.2f, 0.0f } },
    { { "Classic Trance / Gatefold", ClickType::tick, 2.7f, 44.0f, -0.01f, 0.35f, 5.32f, 0.66f, 188.5f, 4.8f, 3666.0f, 0.62f, 1400.0f, 1.44f, 0.6f, 44.0f, 250.7f, -0.58f, 0.89f, 0.24f, 22.0f, 0.09f },
      { 12, 0.89f, 0.49f, 0.18f, 0.82f, 207.6f, 0.16f, DistortionType::tape, {}, 4.8f, 0.0f } },
    { { "Classic Trance / Ibiza 2000", ClickType::hardTok, 4.6f, 44.0f, 0.78f, 3.6f, 1.47f, 0.72f, 240.0f, 7.8f, 6184.0f, 0.62f, 1400.0f, 1.62f, 0.1f, 6.0f, 118.0f, -0.08f, 0.92f, 0.18f, 22.0f, 0.05f },
      { 3, 0.72f, 0.56f, 0.18f, 0.2f, 480.0f, 0.0f, DistortionType::tape, {}, 3.6f, 0.0f } },
    { { "Classic Trance / Afterhours", ClickType::noise, 1.31f, 44.0f, 0.34f, 2.9f, 1.69f, 0.35f, 173.6f, 6.2f, 2800.0f, 0.62f, 3083.0f, 1.25f, 0.09f, 44.0f, 310.0f, -0.58f, 0.9f, 0.23f, 22.0f, 0.16f },
      { 14, 0.9f, 0.54f, 0.18f, 0.4f, 480.0f, 0.16f, DistortionType::tape, {}, 13.0f, 0.0f } },
    { { "Classic Trance / Analog 808", ClickType::beater, 3.09f, 10.0f, -0.43f, 3.3f, 1.19f, 0.17f, 85.0f, 7.8f, 18500.0f, 0.62f, 1400.0f, 9.0f, 0.05f, 16.9f, 310.0f, -0.08f, 0.62f, 0.24f, 22.0f, 0.06f },
      { 14, 0.4f, 0.55f, 0.18f, 0.04f, 480.0f, 0.16f, DistortionType::tape, {}, 5.1f, 0.0f } },
    { { "Classic Trance / Tape Club", ClickType::acoustic, 4.29f, 44.0f, 0.08f, 1.2f, 2.51f, 0.28f, 131.5f, 1.8f, 2800.0f, 0.62f, 2536.0f, 9.0f, 0.6f, 44.0f, 310.0f, -0.58f, 0.62f, 0.2f, 22.0f, 0.14f },
      { 6, 0.34f, 0.78f, 0.0f, 0.35f, 300.3f, 0.16f, DistortionType::tube, {}, 13.0f, 0.0f } },
    { { "Classic Trance / Final Press", ClickType::hardTok, 3.49f, 44.0f, -0.45f, 3.22f, 1.56f, 0.71f, 240.0f, 6.3f, 2800.0f, 0.62f, 2178.0f, 4.63f, 0.57f, 44.0f, 268.3f, -0.54f, 0.71f, 0.24f, 22.0f, 0.14f },
      { 14, 0.23f, 0.71f, 0.18f, 0.27f, 140.0f, 0.16f, DistortionType::tape, {}, 2.1f, 0.0f } },
    { { "Classic Trance / Golden Era", ClickType::noise, 4.6f, 44.0f, 0.78f, 2.79f, 0.4f, 0.72f, 101.8f, 7.8f, 18500.0f, 0.45f, 1400.0f, 2.38f, 0.6f, 44.0f, 310.0f, -0.08f, 0.62f, 0.24f, 22.0f, 0.04f },
      { 14, 0.73f, 0.88f, 0.01f, 0.15f, 0.0f, 0.16f, DistortionType::tape, {}, 3.6f, 0.0f } },
    { { "Classic Trance / Console Sub", ClickType::analog, 1.85f, 44.0f, 0.47f, 0.81f, 0.56f, 0.29f, 240.0f, 7.8f, 2800.0f, 0.62f, 10939.0f, 7.3f, 0.6f, 44.0f, 310.0f, -0.16f, 0.83f, 0.24f, 22.0f, 0.23f },
      { 7, 0.18f, 0.32f, 0.0f, 0.82f, 140.0f, 0.0f, DistortionType::tape, {}, 12.1f, 0.0f } },

    // Sub & Impact
    { { "Sub & Impact / Breakdown Sub", ClickType::analog, 2.87f, 44.0f, -0.34f, 3.6f, 1.99f, 0.72f, 240.0f, 7.8f, 12271.0f, 0.62f, 2827.0f, 2.62f, 0.44f, 44.0f, 310.0f, -0.08f, 0.94f, 0.24f, 20.0f, 0.16f },
      { 14, 0.1f, 0.88f, 0.18f, 0.74f, 480.0f, 0.22f, DistortionType::tape, { 0.08f, 290.0f }, 7.5f, 0.0f } },
    { { "Sub & Impact / Deep Drop", ClickType::noise, 4.6f, 44.0f, -0.11f, 3.19f, 2.51f, 0.45f, 240.0f, 7.8f, 10954.0f, 0.57f, 5045.0f, 1.74f, 0.33f, 44.0f, 215.0f, -0.58f, 0.94f, 0.24f, 20.0f, 0.17f },
      { 14, 0.9f, 0.27f, 0.18f, 0.6f, 480.0f, 0.22f, DistortionType::tape, {}, 0.8f, 0.0f } },
    { { "Sub & Impact / Wide Intro", ClickType::analog, 4.6f, 44.0f, 0.52f, 0.75f, 0.4f, 0.43f, 240.0f, 7.8f, 2800.0f, 0.62f, 1400.0f, 1.06f, 0.56f, 36.0f, 310.0f, -0.08f, 0.82f, 0.24f, 20.0f, 0.04f },
      { 0, 0.1f, 0.88f, 0.1f, 0.04f, 480.0f, 0.22f, DistortionType::tape, { 0.12f, 350.0f }, 13.0f, 0.0f } },
    { { "Sub & Impact / Sub Horizon", ClickType::hardTok, 3.2f, 44.0f, 0.65f, 3.6f, 1.1f, 0.4f, 85.0f, 1.8f, 2800.0f, 0.62f, 5898.0f, 9.0f, 0.41f, 44.0f, 310.0f, -0.08f, 0.82f, 0.18f, 20.0f, 0.21f },
      { 1, 0.9f, 0.28f, 0.07f, 0.3f, 300.0f, 0.22f, DistortionType::tube, {}, 1.2f, 0.0f } },
    { { "Sub & Impact / Cinema Boom", ClickType::hardTok, 4.6f, 14.3f, -0.08f, 2.3f, 7.5f, 0.28f, 129.8f, 7.3f, 2800.0f, 0.51f, 13200.0f, 5.91f, 0.6f, 44.0f, 215.0f, -0.58f, 0.82f, 0.24f, 20.0f, 0.21f },
      { 10, 0.62f, 0.1f, 0.0f, 0.82f, 300.0f, 0.05f, DistortionType::tape, { 0.1f, 320.0f }, 5.9f, 0.0f } },
    { { "Sub & Impact / Gated Tail", ClickType::noise, 2.03f, 44.0f, -0.44f, 0.35f, 4.73f, 0.14f, 157.4f, 7.8f, 9403.0f, 0.62f, 1400.0f, 9.0f, 0.56f, 32.5f, 310.0f, -0.08f, 0.82f, 0.0f, 20.0f, 0.06f },
      { 3, 0.71f, 0.88f, 0.11f, 0.8f, 300.0f, 0.0f, DistortionType::tape, {}, 2.3f, 0.0f } },
    { { "Sub & Impact / Arena Swell", ClickType::hardTok, 2.86f, 23.2f, 0.44f, 0.73f, 0.64f, 0.14f, 240.0f, 4.8f, 18500.0f, 0.21f, 1400.0f, 9.0f, 0.46f, 44.0f, 310.0f, -0.58f, 0.94f, 0.24f, 20.0f, 0.07f },
      { 6, 0.1f, 0.21f, 0.18f, 0.82f, 339.2f, 0.22f, DistortionType::tape, { 0.08f, 290.0f }, 13.0f, 0.0f } },
    { { "Sub & Impact / Midnight Boom", ClickType::acoustic, 2.27f, 44.0f, 0.25f, 3.45f, 0.4f, 0.14f, 223.8f, 1.8f, 2800.0f, 0.62f, 1498.0f, 9.0f, 0.6f, 44.0f, 215.0f, -0.58f, 0.88f, 0.0f, 20.0f, 0.11f },
      { 1, 0.74f, 0.1f, 0.18f, 0.59f, 393.4f, 0.22f, DistortionType::tape, {}, 13.0f, 0.0f } },
}};

[[nodiscard]] FactoryPreset makeFactoryPreset(const KickPatch& patch) {
    const auto& [kick, design] = patch;
    const int originalModel = design.model <= 5 ? design.model : 0;
    const int additionalModel = design.model > 5 ? design.model - 5 : 0;
    const bool needsStableSub = design.model == 4 || design.model == 8 || design.model == 11;
    const float sub = needsStableSub ? std::max(kick.sub, 0.95f) : kick.sub;
    const float subOctave = needsStableSub ? 0.0f : kick.subOctave;
    const float damping = needsStableSub ? std::max(design.damping, 0.9f) : design.damping;
    std::vector<std::pair<juce::String, float>> values{
        { params::kSweepOctaves, kick.sweepOct }, { params::kSweepMs, kick.sweepMs },
        { params::kSweepShape, kick.sweepShape }, { params::kSnapOctaves, kick.snapOct },
        { params::kSnapMs, kick.snapMs }, { params::kBodyTone, kick.bodyTone },
        { params::kKnockHz, kick.knockHz }, { params::kKnockDb, kick.knockDb },
        { params::kToneHz, kick.toneHz },
        { params::kSubLevel, sub }, { params::kStartPhase, 0.18f },
        { params::kClickType, static_cast<float>(kick.click) }, { params::kClickLevel, kick.clickLevel },
        { params::kClickHz, kick.clickHz }, { params::kClickMs, kick.clickMs },
        { params::kAttackMs, 0.24f }, { params::kHoldMs, kick.holdMs },
        { params::kDecayMs, kick.decayMs }, { params::kDecayShape, kick.decayShape },
        { params::kLowCutHz, kick.lowCutHz },
        { params::kAmpEnabled, 0 }, { params::kAmpAttack, 0 }, { params::kAmpDecay, 100 },
        { params::kAmpSustain, 0.8f }, { params::kAmpRelease, 300 },
        { params::kSubOctave, subOctave }, { params::kClickPunch, kick.clickPunch },
        { params::kBodyModel, static_cast<float>(originalModel) }, { params::kBodyColor, design.color },
        { params::kBodyFold, design.fold }, { params::kBodyDamping, damping },
        { params::kBodyModelExtra, static_cast<float>(additionalModel) }, { params::kBodyDetail, design.detail }, { params::kSubTailMs, design.subTail },
        { params::kDistType, static_cast<float>(design.distortion) }, { params::kDistDrive, design.drive }, { params::kDistTone, 0.0f }, { params::kDistMix, design.drive * 0.6f },
        { params::kCompThresh, -14.0f }, { params::kCompRatio, 4.0f }, { params::kCompAttack, 5.0f }, { params::kCompRelease, 80.0f },
        { params::kCompMakeup, 0.0f }, { params::kCompMix, 0.0f },
        { params::kReverbSize, 0.65f }, { params::kReverbDecay, design.room.decayMs }, { params::kReverbDamp, 0.4f }, { params::kReverbGate, 0.0f }, { params::kReverbMix, design.room.mix },
        { params::kReverseEnabled, 0.0f }, { params::kReverseMode, 0.0f }, { params::kReverseMix, 1.0f },
        { params::kHighPassSyncEnabled, 0.0f }, { params::kLowPassSyncEnabled, 0.0f },
        { params::kStereoWidth, kick.width },
        { params::kOutput, design.outputDb },
        { params::kEqLowFreq, params::eqNoteToHz(40) }, { params::kEqLowDb, 0.0f },
        { params::kEqMidFreq, params::eqNoteToHz(83) }, { params::kEqMidDb, 0.0f },
        { params::kEqHighFreq, params::eqNoteToHz(118) }, { params::kEqHighDb, 0.0f },
        { params::kHighPass, 20.0f }, { params::kLowPass, 20000.0f },
        { params::kHighPassVelocity, 0.0f }, { params::kLowPassVelocity, 0.0f },
        { params::kBoxCutDb, design.boxCutDb }
    };
    return { kick.name, std::move(values) };
}

} // namespace

const std::vector<FactoryPreset>& factoryPresets() {
    static const std::vector<FactoryPreset> presets = [] {
        std::vector<FactoryPreset> result;
        result.reserve(kFactoryProgramCount);
        std::ranges::transform(kFactoryKicks, std::back_inserter(result), makeFactoryPreset);
        return result;
    }();
    return presets;
}

const std::vector<FactoryPreset>& fillBuildPresets() {
    static const std::vector<FactoryPreset> presets;
    return presets;
}

void apply(const FactoryPreset& preset, juce::AudioProcessorValueTreeState& state) {
    std::ranges::for_each(preset.values, [&](const auto& value) {
        if (auto* parameter = state.getParameter(value.first))
            parameter->setValueNotifyingHost(parameter->convertTo0to1(value.second));
    });
}

} // namespace openedmkick::presets
