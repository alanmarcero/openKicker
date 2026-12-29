#include "Presets.h"

#include "AutoSequencer.h"
#include "KickSynth.h"
#include "Effects.h"
#include "Parameters.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <ranges>
#include <iterator>

namespace openedmkick::presets {
namespace {

using core::ClickType;
using core::DistortionType;

struct KickProfile {
    const char* name;
    ClickType click;
    float sweepOct, sweepMs, sweepShape;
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
};

// One sound design per named kick, in the same order as the profiles below.
constexpr std::array<SoundDesign, 56> kSoundDesigns{{
    // Uplifting
    {0,.5f,.5f,0,0,0,0}, {1,.35f,.5f,0,.1f,0,0}, {3,.3f,.5f,0,.15f,260,0}, {5,.4f,.5f,0,0,0,0},
    {6,.6f,.15f,.08f,.15f,0,.12f}, {1,.2f,.5f,0,0,0,0}, {9,.35f,.4f,0,.2f,0,0}, {11,.65f,.5f,.08f,.1f,0,.16f, DistortionType::tape, { .07f, 215 }},
    {10,.32f,.5f,0,.1f,0,0}, {0,.5f,.5f,0,0,0,0}, {6,.55f,.7f,.08f,.2f,0,.12f}, {1,.4f,.5f,0,.12f,0,0},
    {5,.6f,.5f,0,.2f,0,.08f}, {9,.25f,.25f,0,0,320,0}, {7,.25f,.32f,.05f,.1f,0,.1f}, {1,.22f,.25f,0,.08f,0,0},
    // Rolling
    {5,.55f,.5f,0,.3f,0,0}, {11,.75f,.35f,.05f,.25f,0,.1f}, {9,.2f,.35f,0,.2f,208,0}, {3,.45f,.5f,.12f,.35f,0,.14f},
    {4,.22f,.5f,0,.15f,185,0}, {6,.35f,.3f,.05f,.3f,0,.08f}, {1,.25f,.5f,0,.35f,0,0}, {5,.3f,.5f,.08f,.2f,0,.15f},
    // Progressive
    {4,.18f,.5f,0,.08f,300,0}, {1,.25f,.5f,0,.08f,320,0}, {9,.2f,.35f,0,.15f,0,0}, {11,.15f,.25f,0,.12f,440,0},
    {3,.25f,.5f,0,.1f,300,0}, {9,.12f,.3f,0,.1f,420,0}, {8,.16f,.2f,0,.08f,380,0}, {5,.25f,.5f,0,.2f,0,0},
    // Psy
    {7,.32f,.3f,0,.3f,0,0}, {2,.42f,.5f,.12f,.35f,0,.12f}, {6,.5f,.15f,.08f,.25f,0,.08f}, {7,.48f,.45f,.16f,.3f,0,.2f},
    {1,.5f,.5f,0,.25f,0,0}, {6,.72f,.85f,.18f,.25f,0,.16f}, {11,.8f,.45f,.1f,.2f,0,.1f}, {2,.28f,.5f,0,.35f,0,0},
    // Tech
    {7,.5f,.5f,.18f,.25f,0,.24f}, {10,.45f,.3f,.08f,.35f,0,.12f}, {11,.8f,.75f,.15f,.2f,0,.24f}, {6,.7f,.8f,.2f,.3f,0,.2f},
    {10,.35f,.6f,.1f,.15f,320,.16f}, {7,.25f,.35f,.12f,.2f,0,.16f}, {10,.6f,.7f,.12f,.35f,0,.18f}, {7,.38f,.2f,.2f,.2f,0,.24f},
    // Classic
    {9,.25f,.3f,0,.1f,0,0}, {11,.9f,.55f,.06f,.1f,0,.12f}, {5,.65f,.5f,0,.12f,0,.08f}, {9,.2f,.35f,0,.15f,280,0},
    {11,.7f,.65f,.12f,.12f,0,.2f}, {4,.25f,.5f,0,.1f,300,0}, {9,.15f,.25f,0,.12f,320,0}, {5,.5f,.5f,.05f,.15f,0,.1f}
}};

constexpr std::array<KickProfile, 56> kProfiles{{
    // Uplifting: punchy, airy, melodic trance kicks
    { "Uplifting / First Light",    ClickType::beater, 2.4f, 33,  0.16f, 0.49f, 142, 3.2f, 12500, 0.34f, 4600, 3.1f, 0.15f, 17, 155, -0.22f, 0.65f, 0.00f, 20, 0.05f },
    { "Uplifting / Glass Beater",   ClickType::beater,   2.8f, 26,  0.35f, 0.62f, 165, 5.0f, 17000, .69f, 5700, 6.8f, 0.42f, 14, 132, -0.35f, 0.56f, 0.00f, 24, 0.18f },
    { "Uplifting / Wide Open",      ClickType::beater, 2.1f, 44,  0.05f, 0.38f, 128, 3.5f, 11000, 0.30f, 3900, 3.8f, 0.10f, 28, 220, -0.15f, 0.74f, 0.22f, 20, .54f },
    { "Uplifting / Downbeat",       ClickType::analog, 2.5f, 31,  0.25f, 0.54f, 150, 4.5f, 12000, 0.38f, 5100, 3.0f, 0.32f, 20, 148, -0.26f, 0.62f, 0.00f, 22, 0.10f },
    { "Uplifting / Top Line",       ClickType::noise,  3.1f, 22,  0.45f, 0.72f, 185, 6.2f, 17000, 0.55f, 8200, 2.5f, 0.50f, 11, 118, -0.40f, 0.52f, 0.00f, 28, 0.24f },
    { "Uplifting / Clean Lift",     ClickType::beater, 1.9f, 38,  0.10f, 0.26f, 118, 2.0f,  9200, 0.25f, 4100, 3.4f, 0.05f, 22, 185, -0.18f, 0.72f, 0.12f, 20, 0.00f },
    { "Uplifting / Short Arc",      ClickType::tick,   2.6f, 21,  0.40f, 0.58f, 170, 5.5f, 13800, 0.44f, 5800, 1.8f, 0.38f, 10, 105, -0.45f, 0.58f, 0.00f, 26, 0.12f },
    { "Uplifting / Main Room",      ClickType::beater, 2.7f, 36,  0.20f, 0.66f, 148, 6.8f, 14500, 0.46f, 5200, 3.5f, 0.45f, 32, 240, -0.12f, 0.70f, 0.28f, 20, .38f },
    { "Uplifting / Euphoria",       ClickType::beater, 2.9f, 29,  0.28f, 0.60f, 156, 4.8f, 16000, 0.45f, 6200, 2.6f, 0.36f, 16, 142, -0.28f, 0.64f, 0.10f, 22, 0.22f },
    { "Uplifting / Morning Sun",    ClickType::analog, 2.2f, 34,  0.14f, 0.40f, 136, 3.0f, 10600, 0.30f, 3700, 3.3f, 0.12f, 20, 168, -0.20f, 0.72f, 0.16f, 20, 0.08f },
    { "Uplifting / Skyward",        ClickType::tick,   3.0f, 24,  0.42f, 0.68f, 175, 5.8f, 16800, 0.50f, 7800, 2.1f, 0.44f, 13, 128, -0.36f, 0.58f, 0.00f, 26, 0.26f },
    { "Uplifting / Pure 138",       ClickType::beater, 2.3f, 28,  0.22f, 0.46f, 144, 3.4f, 11800, 0.36f, 4900, 2.8f, 0.24f, 15, 138, -0.30f, 0.68f, 0.00f, 24, 0.06f },
    { "Uplifting / Silver Lining",  ClickType::beater,   2.7f, 20,  0.38f, 0.56f, 178, 5.2f, 14600, .49f, 6300, 4.5f, 0.40f, 11, 112, -0.42f, 0.60f, 0.00f, 26, 0.14f },
    { "Uplifting / Afterglow",      ClickType::analog, 2.0f, 40,  0.08f, 0.34f, 124, 3.8f,  9800, 0.26f, 3400, 4.0f, 0.08f, 26, 205, -0.16f, 0.78f, 0.24f, 20, 0.12f },
    { "Uplifting / Starlight",      ClickType::noise,  3.2f, 25,  0.36f, 0.64f, 168, 6.0f, 15800, 0.52f, 7100, 2.7f, 0.46f, 18, 150, -0.25f, 0.62f, 0.08f, 24, 0.30f },
    { "Uplifting / Horizon",        ClickType::beater, 2.4f, 35,  0.18f, 0.44f, 134, 3.6f, 13200, 0.35f, 4500, 3.2f, 0.18f, 24, 192, -0.19f, 0.70f, 0.18f, 20, 0.22f },

    // Rolling: tight, rhythmic, sub-locked bass-friendly kicks
    { "Rolling / Pocket",           ClickType::tick,   1.9f, 26,  0.20f, 0.35f, 118, 2.2f,  7600, 0.28f, 3800, 2.0f, 0.20f, 13, 120, -0.35f, 0.75f, 0.00f, 25, 0.00f },
    { "Rolling / Offbeat",          ClickType::beater, 2.2f, 29,  0.30f, 0.46f, 132, 4.2f,  9800, 0.36f, 4600, 2.4f, 0.35f, 16, 134, -0.30f, 0.68f, 0.00f, 28, 0.08f },
    { "Rolling / Undertow",         ClickType::analog, 1.5f, 34, -0.15f, 0.22f,  92, 4.0f,  4200, 0.18f, 2400, 3.2f, 0.05f, 18, 156, -0.22f, 0.88f, 0.36f, 20, 0.00f },
    { "Rolling / Needle",           ClickType::tick,   2.6f, 18,  0.55f, 0.54f, 160, 5.4f, 14800, .64f, 5800, 2.8f, 0.55f,  6,  98, -0.50f, 0.62f, 0.00f, 32, 0.15f },
    { "Rolling / Low Rider",        ClickType::analog, 1.6f, 32,  0.00f, 0.28f,  98, 3.8f,  5400, 0.22f, 2900, 3.6f, 0.12f, 16, 146, -0.28f, 0.84f, 0.26f, 20, 0.00f },
    { "Rolling / Slipstream",       ClickType::noise,  2.3f, 24,  0.32f, 0.48f, 138, 4.6f, 11200, 0.42f, 5100, 2.2f, 0.30f, 14, 126, -0.34f, 0.70f, 0.00f, 26, 0.14f },
    { "Rolling / Bass Stitch",      ClickType::tick,   1.7f, 22,  0.25f, 0.30f, 124, 2.8f,  6800, 0.32f, 4200, 1.6f, 0.28f, 10, 108, -0.42f, 0.78f, 0.00f, 34, 0.00f },
    { "Rolling / Late Shift",       ClickType::beater, 2.0f, 35,  0.10f, 0.52f, 116, 5.2f,  8200, 0.30f, 3600, 3.4f, 0.22f, 24, 175, -0.20f, 0.76f, 0.16f, 22, 0.12f },

    // Progressive: warm, deep, rounded, musical
    { "Progressive / Soft Edge",    ClickType::analog, 1.4f, 40, -0.10f, 0.18f,  96, 2.2f,  4600, 0.16f, 2200, 4.2f, 0.00f, 24, 190, -0.24f, 0.80f, 0.14f, 20, 0.00f },
    { "Progressive / Indigo",       ClickType::beater, 1.8f, 45,  0.00f, 0.30f, 108, 3.0f,  5800, 0.22f, 2800, 4.0f, 0.08f, 30, 235, -0.16f, 0.76f, 0.20f, 20, 0.10f },
    { "Progressive / Closed Beater",ClickType::analog, 2.0f, 28,  0.18f, 0.36f, 122, 3.4f,  3600, 0.26f, 2100, 3.2f, 0.18f, 16, 145, -0.30f, 0.72f, 0.00f, 22, 0.00f },
    { "Progressive / Undercurrent", ClickType::analog, 1.3f, 38, -0.25f, 0.15f,  86, 4.8f,  3200, 0.12f, 1800, 5.0f, 0.00f, 36, 260, -0.14f, 0.90f, 0.38f, 20, 0.00f },
    { "Progressive / Blue Hour",    ClickType::beater, 2.1f, 37,  0.12f, 0.42f, 114, 3.6f,  7400, 0.28f, 3600, 3.6f, 0.16f, 22, 180, -0.22f, 0.74f, 0.12f, 20, 0.16f },
    { "Progressive / Velvet Sub",   ClickType::analog, 1.6f, 34, -0.18f, 0.12f,  90, 2.6f,  2600, 0.14f, 1600, 4.5f, 0.00f, 34, 245, -0.18f, 0.88f, 0.32f, 20, 0.00f },
    { "Progressive / Slow Rise",    ClickType::beater, 1.9f, 65, -0.05f, 0.34f, 112, 4.2f,  6200, .17f, 2100, 3.0f, 0.10f, 38, 280, -0.10f, 0.78f, 0.22f, 20, 0.18f },
    { "Progressive / Muted Tap",    ClickType::tick,   1.5f, 25,  0.15f, 0.24f, 128, 2.4f,  4100, 0.28f, 3200, 2.5f, 0.20f, 14, 128, -0.34f, 0.74f, 0.00f, 24, 0.00f },

    // Psy: laser zap, fast pitch dive, crisp attack
    { "Psy / Triplet",              ClickType::tick,   3.4f, 18,  0.55f, 0.44f, 152, 4.8f, 14200, 0.46f, 6400, 1.4f, 0.48f, 7, 88, -.5f, 0.66f, 0.00f, 28, 0.10f },
    { "Psy / Pinpoint",             ClickType::tick,   4.2f, 14,  0.68f, 0.56f, 180, 6.0f, 16500, 0.58f, 8800, 1.0f, 0.62f,  8,  95, -0.55f, 0.60f, 0.00f, 32, 0.16f },
    { "Psy / Elastic",              ClickType::beater, 2.9f, 30,  0.38f, 0.50f, 138, 5.4f, 11800, 0.38f, 4800, 2.2f, 0.36f, 15, 136, -0.25f, 0.72f, 0.00f, 24, 0.12f },
    { "Psy / Short Circuit",        ClickType::noise,  3.8f, 19,  0.60f, 0.68f, 195, 7.2f, 15600, 0.50f, 7500, 1.5f, 0.54f, 11, 112, -0.42f, 0.64f, 0.00f, 30, 0.22f },
    { "Psy / Ground Wire",          ClickType::tick,   2.6f, 24,  0.42f, 0.38f, 126, 4.4f, 10400, 0.40f, 5200, 1.8f, 0.38f, 14, 125, -0.32f, 0.78f, 0.14f, 24, 0.06f },
    { "Psy / Acid Tick",            ClickType::tick,   4.5f, 16,  0.70f, 0.74f, 210, 7.8f, 17500, 0.60f, 9400, 1.3f, 0.60f, 12, 118, -0.38f, 0.62f, 0.00f, 28, 0.20f },
    { "Psy / Full On",              ClickType::beater, 3.2f, 25,  0.48f, 0.58f, 162, 6.2f, 13600, 0.48f, 6600, 1.9f, 0.45f, 16, 138, -0.28f, 0.70f, 0.00f, 26, 0.18f },
    { "Psy / Microdose",            ClickType::tick,   2.8f, 16,  0.50f, 0.42f, 148, 3.8f, 12000, 0.44f, 6100, 1.1f, 0.42f,  7,  96, -0.52f, 0.68f, 0.00f, 30, 0.08f },

    // Tech: industrial knock & percussive layers
    { "Tech / Rivet",               ClickType::noise,  2.6f, 25,  0.34f, 0.68f, 182, 7.5f, 13200, 0.46f, 5800, 2.8f, 0.45f, 18, 145, -0.24f, 0.60f, 0.00f, 26, 0.18f },
    { "Tech / Dry Contact",         ClickType::tick,   2.3f, 22,  0.28f, 0.56f, 168, 5.6f, 10800, 0.42f, 4900, 2.1f, 0.38f, 12, 115, -0.38f, 0.65f, 0.00f, 30, 0.05f },
    { "Tech / Front Row",           ClickType::noise,  2.9f, 30,  0.30f, 0.76f, 174, 8.2f, 14800, 0.50f, 6800, 3.2f, 0.52f, 24, 175, -0.18f, 0.62f, 0.12f, 24, 0.28f },
    { "Tech / Machined",            ClickType::beater, 2.7f, 24,  0.40f, 0.72f, 205, 8.8f, 15200, 0.48f, 7100, 2.5f, 0.50f, 15, 130, -0.30f, 0.58f, 0.00f, 28, 0.16f },
    { "Tech / Dark Room",           ClickType::analog, 1.9f, 35,  0.08f, 0.52f, 118, 6.4f,  3800, 0.26f, 2600, 3.8f, 0.18f, 28, 210, -0.15f, 0.78f, 0.26f, 20, 0.14f },
    { "Tech / Knuckle",             ClickType::beater,  2.5f, 27,  0.32f, 0.64f, 182, 8.0f,  9600, .50f, 1350, 5.7f, 0.40f, 16, 140, -0.26f, 0.66f, 0.00f, 26, 0.15f },
    { "Tech / Staccato",            ClickType::tick,   3.1f, 19,  0.52f, 0.70f, 220, 7.6f, 14400, 0.54f, 6900, 1.6f, 0.58f, 10, 102, -0.48f, 0.58f, 0.00f, 34, 0.12f },
    { "Tech / Pressure Plate",      ClickType::noise,  2.2f, 32,  0.22f, 0.62f, 146, 9.2f, 11400, 0.40f, 5100, 3.0f, 0.35f, 22, 168, -0.20f, 0.70f, 0.18f, 22, 0.24f },

    // Classic: 909 / 808 / analog hardware vibe
    { "Classic / Vinyl Tap",        ClickType::analog, 2.0f, 37,  0.12f, 0.42f, 148, 3.6f,  6800, 0.28f, 3300, 4.2f, 0.12f, 18, 160, -0.28f, 0.70f, 0.00f, 22, 0.05f },
    { "Classic / Nine O Nine",      ClickType::noise, 2.4f, 41,  0.22f, 0.58f, 164, 5.8f,  9400, .49f, 5500, 4.6f, 0.34f, 22, 178, -0.24f, 0.64f, 0.00f, 24, 0.14f },
    { "Classic / White Label",      ClickType::beater, 2.1f, 35,  0.18f, 0.46f, 152, 4.2f,  8600, 0.34f, 4300, 3.6f, 0.22f, 17, 150, -0.30f, 0.68f, 0.00f, 22, 0.08f },
    { "Classic / Gatefold",         ClickType::analog, 1.7f, 33,  0.04f, 0.34f, 134, 3.8f,  5200, 0.22f, 2900, 4.0f, 0.08f, 20, 145, -0.28f, 0.76f, 0.16f, 20, 0.00f },
    { "Classic / Warehouse",        ClickType::beater, 2.5f, 39,  0.24f, 0.62f, 158, 6.4f, 10800, 0.40f, 4700, 3.8f, 0.32f, 26, 195, -0.18f, 0.68f, 0.20f, 22, 0.26f },
    { "Classic / Afterhours",       ClickType::analog, 1.8f, 36,  0.06f, 0.32f, 116, 4.4f,  4400, 0.20f, 2700, 4.6f, 0.05f, 28, 215, -0.16f, 0.80f, 0.24f, 20, 0.10f },
    { "Classic / Dub Cut",          ClickType::analog, 1.5f, 30, -0.10f, 0.24f,  98, 3.2f,  2800, 0.16f, 2200, 3.8f, 0.00f, 22, 165, -0.24f, 0.84f, 0.30f, 20, 0.00f },
    { "Classic / Final Press",      ClickType::beater, 2.2f, 34,  0.20f, 0.50f, 150, 5.0f,  9200, 0.36f, 4050, 3.5f, 0.28f, 18, 152, -0.26f, 0.70f, 0.10f, 24, 0.12f }
}};

struct KickPatch {
    KickProfile profile;
    SoundDesign design;
};

constexpr KickPatch kExpansion[] {
    { { "House / Felt Hammer", ClickType::beater, 1.75f, 42, -0.12f, 0.28f, 112, 3.4f, 4200, .20f, 1650, 4.6f, 0.14f, 27, 196, -0.24f, 0.79f, 0.08f, 20, 0.02f },
      { 1, 0.31f, 0.5f, 0, 0.14f, 0, 0 } },
    { { "House / Jacking Point", ClickType::tick, 2.68f, 23, 0.42f, 0.57f, 173, 5.9f, 11900, 0.46f, 6100, 1.8f, 0.46f, 11, 126, -0.39f, 0.67f, 0, 25, 0.09f },
      { 5, 0.72f, 0.5f, 0.08f, 0.22f, 0, 0.16f } },
    { { "House / Loft Floor", ClickType::analog, 1.55f, 44, -0.19f, 0.27f, 106, 3.7f, 4100, 0.18f, 2040, 4.7f, 0.08f, 30, 228, -0.17f, 0.86f, 0.18f, 20, 0 },
      { 9, 0.37f, 0.26f, 0, 0.07f, 315, 0.04f } },
    { { "House / Plastic Cup", ClickType::beater, 2.35f, 20, 0.49f, 0.62f, 258, 7.2f, 10100, .56f, 1180, 6.4f, 0.38f, 12, 118, -0.44f, 0.64f, 0, 27, 0.17f },
      { 10, 0.36f, 0.66f, 0.09f, 0.38f, 0, 0.12f } },
    { { "House / Four Corners", ClickType::beater, 2.45f, 36, 0.15f, 0.53f, 148, 5.1f, 8900, 0.4f, 4040, 3.7f, 0.34f, 21, 165, -0.27f, 0.73f, 0.07f, 22, 0.06f },
      { 11, 0.66f, 0.37f, 0.05f, 0.16f, 0, 0.12f } },
    { { "House / Warm Wax", ClickType::analog, 1.82f, 31, -0.06f, 0.36f, 126, 3.1f, 5700, 0.27f, 2720, 4.1f, 0.11f, 25, 182, -0.23f, 0.78f, 0.19f, 21, 0.07f },
      { 3, 0.22f, 0.5f, 0.04f, 0.12f, 240, 0.06f } },
    { { "House / Back Booth", ClickType::beater, 1.48f, 44, -0.14f, 0.26f, 111, 2.5f, 3350, .22f, 1750, 3.5f, 0.19f, 18, 147, -0.31f, 1, 0, 23, 0.05f },
      { 4, 0.16f, 0.5f, 0, 1, 0, 0 } },
    { { "House / Roof Terrace", ClickType::tick, 2.82f, 28, 0.36f, 0.59f, 164, 4.7f, 13400, 0.43f, 6840, 2.7f, 0.38f, 16, 161, -0.29f, 0.71f, 0.06f, 22, 0.22f },
      { 6, 0.58f, 0.52f, 0.06f, 0.18f, 0, 0.1f } },
    { { "Garage / Skipped Step", ClickType::tick, 2.48f, 19, 0.56f, 0.44f, 166, 4.4f, 12200, 0.49f, 6600, 1.4f, 0.46f, 8, 106, -0.48f, 0.70f, 0, 30, 0.08f },
      { 0, 0.5f, 0.5f, 0, 0.24f, 0, 0 } },
    { { "Garage / Rubber Heel", ClickType::beater, 2.05f, 36, -0.05f, 0.40f, 128, 4.8f, 6400, 0.35f, 2910, 3.8f, 0.27f, 19, 153, -0.36f, 0.77f, 0.12f, 22, 0.03f },
      { 1, 0.52f, 0.5f, 0.03f, 0.17f, 0, 0.07f } },
    { { "Garage / Ghost Stamp", ClickType::analog, 1.34f, 24, -0.15f, 0.19f, 104, 1.8f, 3400, 0.14f, 1720, 2.5f, 0.06f, 9, 108, -0.38f, 0.85f, 0, 24, 0 },
      { 9, 0.19f, 0.43f, 0, 0.22f, 0, 0 } },
    { { "Garage / Latch", ClickType::beater, 3.02f, 17, 0.61f, 0.53f, 192, 6.4f, 14400, .63f, 4050, 4.4f, 0.51f, 10, 114, -0.43f, 0.64f, 0, 29, 0.15f },
      { 7, 0.28f, 0.54f, 0.05f, 0.36f, 0, 0.13f } },
    { { "Garage / Sub Shuffle", ClickType::analog, 1.68f, 33, -0.12f, 0.24f, 93, 4.3f, 3800, 0.2f, 2210, 3.4f, 0.1f, 16, 141, -0.26f, 0.89f, 0.26f, 20, 0.02f },
      { 11, 0.24f, 0.31f, 0, 0.18f, 180, 0.04f } },
    { { "Garage / Swing Gate", ClickType::beater, 2.54f, 27, 0.33f, 0.5f, 152, 4.6f, 9700, 0.39f, 4580, 2.9f, 0.39f, 13, 130, -0.41f, 0.78f, 0, 27, 0.11f },
      { 3, 0.45f, 0.5f, 0.06f, 0.3f, 0, 0.09f } },
    { { "Garage / Heel Toe", ClickType::tick, 2.18f, 22, 0.26f, 0.34f, 142, 3.6f, 8400, 0.41f, 4780, 1.7f, 0.32f, 11, 121, -0.37f, 0.75f, 0.05f, 25, 0.05f },
      { 5, 0.47f, 0.5f, 0, 0.28f, 0, 0.08f } },
    { { "Garage / Pirate Radio", ClickType::noise, 2.77f, 31, 0.23f, 0.69f, 181, 6.3f, 7400, 0.42f, 3700, 4.2f, 0.43f, 17, 148, -0.25f, 0.68f, 0.09f, 23, 0.14f },
      { 6, 0.69f, 0.79f, 0.15f, 0.3f, 0, 0.22f } },
    { { "Breaks / Chopped Heel", ClickType::beater, 2.73f, 24, 0.4f, 0.56f, 173, 4.9f, 8800, 0.50f, 4490, 3.0f, 0.44f, 7, 96, -.5f, 0.73f, 0, 26, 0.08f },
      { 10, 0.47f, 0.34f, 0.08f, 0.38f, 0, 0.13f } },
    { { "Breaks / Cardboard Box", ClickType::beater, 1.96f, 28, 0.08f, 0.49f, 245, 8.6f, 3850, .66f, 920, 7, 0.23f, 16, 130, -0.35f, 0.71f, 0, 26, 0.12f },
      { 10, 0.55f, 0.24f, 0.05f, 0.4f, 0, 0.12f } },
    { { "Breaks / Turnaround", ClickType::tick, 2.84f, 21, 0.46f, 0.48f, 158, 4.2f, 13100, 0.46f, 6970, 2.2f, 0.49f, 10, 111, -0.48f, 0.67f, 0, 29, 0.18f },
      { 2, 0.31f, 0.5f, 0.04f, 0.31f, 0, 0.11f } },
    { { "Breaks / Stairwell", ClickType::beater, 1.6f, 48, -0.12f, 0.27f, 111, 2.9f, 6600, 0.34f, 3160, 4.9f, 0.18f, 29, 216, -0.2f, 1, 0.14f, 21, 0.24f },
      { 8, 0.15f, 0.22f, 0.05f, 1, 265, 0.07f, DistortionType::tape, { .16f, 340 } } },
    { { "Breaks / Dust Jacket", ClickType::analog, 1.79f, 30, -0.11f, 0.36f, 136, 4.3f, 3780, 0.26f, 1940, 4.1f, 0.13f, 19, 154, -0.31f, 0.78f, 0.07f, 21, 0.03f },
      { 5, 0.52f, 0.5f, 0.08f, 0.22f, 0, 0.15f } },
    { { "Breaks / Splice Point", ClickType::noise, 3.2f, 16, 0.60f, 0.60f, 202, 6.8f, 15300, 0.59f, 8500, 1.7f, 0.58f, 6, 93, -.54f, 0.66f, 0, 31, 0.16f },
      { 6, 0.61f, 0.28f, 0.1f, 0.36f, 0, 0.14f } },
    { { "Breaks / Double Back", ClickType::beater, 2.41f, 25, 0.32f, 0.53f, 153, 4.7f, 9400, 0.38f, 4100, 3.4f, 0.31f, 15, 142, -0.37f, 0.73f, 0.05f, 24, 0.09f },
      { 1, 0.42f, 0.5f, 0.04f, 0.24f, 0, 0.08f } },
    { { "Breaks / Concrete Toe", ClickType::analog, 2.63f, 34, 0.19f, 0.73f, 169, 7.6f, 7600, 0.43f, 3420, 4.0f, 0.43f, 22, 184, -0.24f, 0.72f, 0.13f, 23, 0.12f },
      { 11, 0.73f, 0.59f, 0.14f, 0.18f, 0, 0.23f } },
    { { "Electro / Chrome Cone", ClickType::tick, 3.12f, 26, 0.46f, 0.59f, 184, 5.8f, 14800, 0.52f, 7680, 1.9f, 0.50f, 13, 147, -0.32f, 0.70f, 0, 25, 0.19f },
      { 2, 0.43f, 0.5f, 0.08f, 0.25f, 0, 0.12f } },
    { { "Electro / Servo Motor", ClickType::analog, 2.61f, 34, 0.18f, 0.54f, 157, 4.9f, 10600, 0.38f, 4230, 3.8f, 0.30f, 20, 177, -0.25f, 0.87f, 0.12f, 22, 0.12f },
      { 7, 0.38f, 0.35f, 0.12f, 0.58f, 0, 0.19f } },
    { { "Electro / Bit Clock", ClickType::tick, 3.66f, 15, 0.65f, 0.54f, 201, 5.9f, 16200, 0.50f, 9140, 1.1f, 0.54f, 8, 103, -0.51f, 0.67f, 0, 32, 0.11f },
      { 6, 0.54f, 0.88f, 0.1f, 0.34f, 0, 0.13f } },
    { { "Electro / Ion Trail", ClickType::noise, 2.52f, 46, 0.02f, 0.39f, 131, 4.2f, 10300, 0.31f, 5620, 3.9f, 0.18f, 31, 225, -0.19f, 0.80f, 0.17f, 20, 0.21f },
      { 3, 0.52f, 0.5f, 0.04f, 0.14f, 310, 0.07f } },
    { { "Electro / Flat Cell", ClickType::analog, 1.71f, 28, 0.1f, 0.31f, 119, 3.3f, 5900, 0.22f, 2560, 3.1f, 0.13f, 15, 142, -0.32f, 0.81f, 0.07f, 22, 0.02f },
      { 9, 0.48f, 0.6f, 0.03f, 0.21f, 0, 0.06f } },
    { { "Electro / Diode Pair", ClickType::beater, 2.93f, 25, 0.39f, 0.68f, 188, 6.5f, 13400, 0.42f, 5340, 2.6f, 0.44f, 14, 134, -0.38f, 0.67f, 0, 27, 0.16f },
      { 11, 0.81f, 0.64f, 0.14f, 0.26f, 0, .48f, DistortionType::hardClip } },
    { { "Electro / Wireframe", ClickType::tick, 2.92f, 31, 0.29f, 0.46f, 148, 4.2f, 12500, 0.41f, 6300, 2.3f, 0.35f, 18, 168, -0.29f, 0.77f, 0.08f, 23, 0.15f },
      { 6, 0.52f, 0.65f, 0.07f, 0.25f, 0, 0.1f } },
    { { "Electro / Static Charge", ClickType::noise, 3.58f, 20, 0.54f, 0.71f, 214, 7.2f, 15600, 0.56f, 8720, 2.8f, 0.57f, 11, 122, -0.43f, 0.65f, 0, 28, 0.24f },
      { 7, 0.47f, 0.66f, 0.18f, 0.33f, 0, 0.21f } },
    { { "Dub / Sound System", ClickType::analog, 1.47f, 43, -0.21f, 0.25f, 92, 4.2f, 3120, 0.17f, 1850, 4.9f, 0.04f, 34, 247, -0.16f, 0.91f, 0.23f, 20, 0 },
      { 9, 0.25f, 0.21f, 0, 0.08f, 384, 0.06f } },
    { { "Dub / Tape Spool", ClickType::beater, 1.84f, 36, -0.14f, 0.42f, 117, 4.6f, 4450, 0.29f, 2430, 4.8f, 0.15f, 23, 207, -0.22f, 0.79f, 0.11f, 20, 0.07f },
      { 5, 0.58f, 0.5f, 0.08f, 0.16f, 289, 0.14f } },
    { { "Dub / Spring Foot", ClickType::analog, 2.25f, 31, 0.16f, 0.36f, 146, 4, 7300, .40f, 3050, 5.7f, 0.25f, 19, 171, -0.27f, 0.78f, 0.06f, 23, 0.15f },
      { 10, 0.45f, 0.76f, 0.04f, 0.21f, 0, 0.05f, DistortionType::tape, { .11f, 285 } } },
    { { "Dub / Dubplate", ClickType::analog, 1.65f, 34, -0.08f, 0.33f, 102, 4.9f, 3970, 0.24f, 2180, 4.1f, 0.12f, 26, 193, -0.25f, 0.85f, 0.18f, 20, 0.03f },
      { 11, 0.29f, 0.41f, 0.06f, 0.16f, 278, 0.09f } },
    { { "Dub / Night Ferry", ClickType::beater, 1.58f, 53, -0.19f, 0.22f, 99, 3.2f, 4300, 0.19f, 2360, 4.5f, 0.07f, 37, 268, -0.12f, 0.87f, 0.15f, 20, 0.09f },
      { 4, 0.19f, 0.5f, 0, 0.1f, 356, 0 } },
    { { "Dub / Cone Pressure", ClickType::analog, 1.91f, 38, 0.02f, 0.51f, 114, 5.3f, 5600, 0.25f, 2870, 4.2f, 0.17f, 27, 204, -0.2f, 0.82f, 0.10f, 21, 0.02f },
      { 1, 0.37f, 0.5f, 0.07f, 0.18f, 242, 0.13f } },
    { { "Dub / Half Time", ClickType::noise, 2.26f, 38, -0.07f, .26f, 129, 4.8f, 4050, .19f, 2320, 4.6f, 0.22f, 42, 275, -0.17f, 0.80f, 0.13f, 20, 0.16f },
      { 6, .22f, .09f, 0.03f, 0.12f, 400, 0.07f } },
    { { "Dub / Closed Port", ClickType::beater, 1.69f, 25, 0.19f, 0.29f, 124, 3.4f, 3650, 0.26f, 2110, 3.1f, 0.14f, 14, 132, -0.36f, 0.84f, 0, 23, 0 },
      { 0, 0.5f, 0.5f, 0, 0.23f, 0, 0 } },
    { { "Minimal / Pin Drop", ClickType::tick, 1.83f, 17, 0.47f, 0.22f, 147, 2.3f, 8800, 0.34f, 6650, 2.1f, 0.28f, 5, 78, -0.48f, 0.79f, 0, 28, 0 },
      { 0, 0.5f, 0.5f, 0, 0.25f, 0, 0 } },
    { { "Minimal / Cork Stop", ClickType::beater, 1.64f, 25, 0.04f, 0.27f, 138, 3.4f, 3500, 0.27f, 1970, 3.1f, 0.14f, 14, 126, -0.36f, 0.82f, 0.04f, 23, 0.02f },
      { 4, 0.24f, 0.5f, 0, 0.26f, 0, 0 } },
    { { "Minimal / Single Coil", ClickType::analog, 1.92f, 34, -0.04f, 0.35f, 116, 3.9f, 4900, 0.20f, 2430, 3.6f, 0.12f, 21, 167, -0.29f, 0.80f, 0.1f, 21, 0 },
      { 9, 0.43f, 0.51f, 0.02f, 0.2f, 214, 0.05f } },
    { { "Minimal / Trace Dust", ClickType::noise, 2.16f, 20, 0.40f, .21f, 165, 3.5f, 6500, .20f, 6800, 1.1f, 0.31f, 9, 110, -0.43f, 0.74f, 0, 28, 0.12f },
      { 6, .20f, 0.13f, 0.03f, 0.33f, 0, 0.05f } },
    { { "Minimal / Thumbprint", ClickType::analog, 1.42f, 29, -0.1f, 0.17f, 101, 2.7f, 3100, 0.15f, 1530, 3.9f, 0.02f, 23, 152, -0.32f, 0.86f, 0.1f, 20, 0 },
      { 1, 0.21f, 0.5f, 0, 0.14f, 0, 0 } },
    { { "Minimal / Grain Count", ClickType::tick, 2.39f, 16, 0.51f, 0.42f, 186, 4.2f, 11200, 0.38f, 6090, 1.3f, 0.4f, 8, 105, -0.5f, 0.71f, 0, 30, 0.06f },
      { 2, 0.21f, 0.5f, 0.04f, 0.32f, 0, 0.06f } },
    { { "Minimal / Quiet Machine", ClickType::beater, 1.49f, 39, -0.14f, 0.22f, 108, 2.4f, 5700, 0.23f, 2740, 3.3f, 0.12f, 18, 143, -0.31f, 1, 0.06f, 22, 0.04f },
      { 8, 0.12f, 0.19f, 0, 1, 0, 0.03f } },
    { { "Minimal / Dry Socket", ClickType::noise, 2.06f, 23, 0.29f, 0.46f, 159, 4.5f, 7150, 0.30f, 4240, 2.3f, 0.29f, 11, 122, -0.42f, 0.73f, 0, 26, 0.08f },
      { 10, 0.31f, 0.33f, 0.06f, 0.36f, 0, 0.09f } },
    { { "Hard Dance / Iron Sole", ClickType::beater, 3.09f, 32, 0.31f, 0.74f, 176, 7.4f, 12700, 0.47f, 5150, 3.2f, 0.48f, 25, 192, -0.25f, 0.71f, 0.07f, 24, 0.11f },
      { 5, 0.76f, 0.5f, 0.18f, 0.23f, 0, .46f, DistortionType::tube } },
    { { "Hard Dance / Clipped Corner", ClickType::noise, 3.63f, 19, 0.58f, 0.79f, 218, 8.0f, 15900, 0.57f, 8190, 2.0f, 0.61f, 20, 157, -0.39f, 0.67f, 0, 29, 0.18f },
      { 6, 0.74f, 0.86f, 0.23f, 0.30f, 0, .74f, DistortionType::hardClip } },
    { { "Hard Dance / Piston Head", ClickType::beater, 2.85f, 34, 0.23f, 0.71f, 167, 7.2f, 10400, 0.45f, 4340, 3.8f, 0.41f, 24, 185, -0.21f, 0.74f, 0.10f, 23, 0.09f },
      { 11, 0.88f, 0.71f, 0.17f, 0.21f, 0, 0.26f } },
    { { "Hard Dance / Steel Cable", ClickType::tick, 3.79f, 24, 0.52f, 0.66f, 191, 6.7f, 15100, 0.52f, 7420, 1.8f, 0.55f, 19, 172, -0.35f, 0.68f, 0, 26, 0.15f },
      { 7, 0.54f, 0.53f, 0.18f, 0.25f, 0, .50f, DistortionType::wavefold } },
    { { "Hard Dance / Boot Print", ClickType::analog, 2.36f, 39, 0.11f, 0.63f, 144, 6.4f, 7200, 0.33f, 3180, 4.1f, 0.31f, 28, 228, -0.20f, 0.77f, 0.12f, 22, 0.05f },
      { 3, 0.65f, 0.5f, 0.17f, 0.17f, 260, .43f, DistortionType::tube } },
    { { "Hard Dance / Hammer Mill", ClickType::beater, 3.27f, 27, 0.4f, 0.78f, 205, 8.3f, 13800, .61f, 2300, 4.8f, 0.55f, 17, 157, -0.31f, 0.68f, 0, 26, 0.19f },
      { 10, 0.59f, 0.68f, 0.20f, 0.30f, 0, .52f, DistortionType::hardClip } },
    { { "Hard Dance / Rebar", ClickType::beater, 3.46f, 22, 0.49f, 0.73f, 193, 7.1f, 14600, 0.49f, 5900, 2.4f, 0.51f, 13, 134, -0.38f, 0.70f, 0, 27, 0.12f },
      { 2, 0.48f, 0.5f, 0.14f, 0.27f, 0, 0.23f } },
    { { "Hard Dance / Last Drop", ClickType::analog, 2.74f, 46, 0.04f, 0.67f, 139, 6.6f, 8800, 0.38f, 3640, 4.4f, 0.33f, 43, 286, -0.17f, 0.79f, 0.14f, 21, 0.14f },
      { 11, 0.55f, 0.46f, 0.16f, 0.17f, 355, .50f, DistortionType::tube } },

    // Sample-calibrated corpus expansion: Hard Tok, Dubstep, Acoustic & Pop, Synthwave & Sub
    { { "Hard Tok / Punch Chest", ClickType::hardTok, 3.10f, 38, 0.48f, 0.62f, 184, 6.8f, 13800, 0.48f, 3350, 3.4f, 0.52f, 28, 210, -0.34f, 0.78f, 0.10f, 24, 0.12f },
      { 12, 0.58f, 0.48f, 0.08f, 0.28f, 0, 0.24f, DistortionType::tube, {}, 6.5f } },
    { { "Hard Tok / Festival Hammer", ClickType::hardTok, 3.35f, 34, 0.54f, 0.68f, 196, 7.2f, 14600, 0.52f, 3900, 3.1f, 0.56f, 24, 195, -0.36f, 0.76f, 0.08f, 25, 0.14f },
      { 12, 0.64f, 0.54f, 0.12f, 0.30f, 0, 0.28f, DistortionType::hardClip, {}, 8.5f } },
    { { "Hard Tok / Club Knock", ClickType::hardTok, 2.85f, 36, 0.32f, 0.56f, 168, 6.2f, 11800, 0.44f, 2850, 3.8f, 0.44f, 26, 188, -0.32f, 0.80f, 0.12f, 23, 0.10f },
      { 12, 0.50f, 0.42f, 0.06f, 0.34f, 0, 0.20f, DistortionType::tape, {}, 9.5f } },
    { { "Hard Tok / Razor Beater", ClickType::tick, 3.45f, 30, 0.58f, 0.64f, 210, 6.6f, 15200, 0.50f, 5400, 2.4f, 0.54f, 20, 172, -0.40f, 0.76f, 0.00f, 26, 0.15f },
      { 12, 0.62f, 0.52f, 0.10f, 0.32f, 0, 0.22f, DistortionType::tube, {}, 11.0f } },
    { { "Hard Tok / Tight Arena", ClickType::hardTok, 2.65f, 32, 0.28f, 0.54f, 176, 5.8f, 10800, 0.42f, 2450, 4.2f, 0.38f, 22, 168, -0.35f, 0.82f, 0.14f, 24, 0.12f },
      { 12, 0.46f, 0.38f, 0.05f, 0.38f, 140, 0.18f, DistortionType::tape, { 0.06f, 240 }, 7.5f } },
    { { "Hard Tok / Concrete Snap", ClickType::noise, 3.20f, 35, 0.44f, 0.66f, 190, 7.0f, 13400, 0.46f, 4600, 2.9f, 0.48f, 25, 205, -0.30f, 0.77f, 0.08f, 25, 0.16f },
      { 12, 0.68f, 0.58f, 0.14f, 0.28f, 0, 0.26f, DistortionType::hardClip, {}, 10.5f } },
    { { "Hard Tok / Rave Stomp", ClickType::hardTok, 2.95f, 42, 0.36f, 0.60f, 172, 6.4f, 12600, 0.45f, 3150, 3.6f, 0.46f, 32, 228, -0.26f, 0.80f, 0.16f, 22, 0.14f },
      { 12, 0.55f, 0.46f, 0.09f, 0.30f, 210, 0.24f, DistortionType::tube, {}, 8.0f } },
    { { "Hard Tok / Dry Wood Tok", ClickType::hardTok, 2.50f, 28, 0.24f, 0.50f, 158, 5.6f, 9600, 0.40f, 2100, 4.0f, 0.36f, 18, 154, -0.38f, 0.82f, 0.06f, 24, 0.06f },
      { 12, 0.42f, 0.34f, 0.04f, 0.42f, 0, 0.15f, DistortionType::tape, {}, 12.5f } },

    { { "Dubstep / Heavy Drop", ClickType::acoustic, 2.85f, 44, 0.26f, 0.64f, 198, 7.4f, 13600, 0.52f, 5800, 4.6f, 0.42f, 36, 245, -0.24f, 0.84f, 0.14f, 22, 0.14f },
      { 14, 0.48f, 0.34f, 0.08f, 0.36f, 220, 0.24f, DistortionType::tube, {}, 13.5f } },
    { { "Dubstep / Sub Cannon", ClickType::hardTok, 2.60f, 48, 0.18f, 0.56f, 174, 6.6f, 11400, 0.46f, 3600, 3.8f, 0.40f, 40, 270, -0.20f, 0.88f, 0.20f, 20, 0.10f },
      { 14, 0.42f, 0.40f, 0.06f, 0.32f, 310, 0.20f, DistortionType::tape, {}, 11.5f } },
    { { "Dubstep / Chest Crater", ClickType::acoustic, 3.05f, 38, 0.34f, 0.68f, 212, 7.8f, 14400, 0.54f, 6400, 4.2f, 0.48f, 30, 225, -0.28f, 0.82f, 0.12f, 23, 0.16f },
      { 12, 0.60f, 0.46f, 0.10f, 0.34f, 165, 0.26f, DistortionType::hardClip, {}, 14.0f } },
    { { "Dubstep / Halfstep Weight", ClickType::beater, 2.35f, 46, 0.12f, 0.48f, 152, 5.8f, 9200, 0.40f, 3100, 4.4f, 0.32f, 38, 260, -0.22f, 0.88f, 0.22f, 20, 0.08f },
      { 14, 0.36f, 0.30f, 0.04f, 0.38f, 285, 0.18f, DistortionType::tape, {}, 10.0f } },
    { { "Dubstep / Snap Sub", ClickType::tick, 3.15f, 32, 0.42f, 0.62f, 186, 6.4f, 14800, 0.50f, 6900, 2.4f, 0.50f, 24, 198, -0.34f, 0.84f, 0.10f, 24, 0.12f },
      { 14, 0.52f, 0.36f, 0.08f, 0.40f, 190, 0.22f, DistortionType::tube, {}, 12.5f } },
    { { "Dubstep / Grime Thud", ClickType::hardTok, 2.45f, 36, 0.20f, 0.54f, 164, 6.2f, 10200, 0.44f, 2750, 3.6f, 0.38f, 28, 212, -0.30f, 0.85f, 0.16f, 22, 0.06f },
      { 12, 0.52f, 0.44f, 0.08f, 0.36f, 180, 0.20f, DistortionType::tape, {}, 13.0f } },
    { { "Dubstep / Vault Impact", ClickType::acoustic, 2.75f, 52, 0.08f, 0.58f, 160, 6.8f, 11800, 0.46f, 4800, 5.0f, 0.36f, 42, 290, -0.18f, 0.88f, 0.24f, 20, 0.18f },
      { 14, 0.44f, 0.46f, 0.06f, 0.34f, 360, 0.22f, DistortionType::tube, { 0.07f, 280 }, 9.0f } },
    { { "Dubstep / Uk Stepper", ClickType::beater, 2.55f, 34, 0.28f, 0.58f, 178, 5.4f, 12400, 0.48f, 3400, 3.2f, 0.40f, 26, 190, -0.32f, 0.86f, 0.14f, 23, 0.10f },
      { 11, 0.62f, 0.48f, 0.08f, 0.30f, 150, 0.16f, DistortionType::tape, {}, 11.0f } },

    { { "Acoustic / Maple Shell", ClickType::acoustic, 2.15f, 32, 0.08f, 0.48f, 118, 4.4f, 8600, 0.42f, 3850, 3.2f, 0.36f, 20, 176, -0.28f, 0.82f, 0.06f, 22, 0.08f },
      { 13, 0.34f, 0.44f, 0.00f, 0.36f, 0, 0.12f, DistortionType::tape, { 0.06f, 240 }, 8.0f } },
    { { "Acoustic / Studio Felt", ClickType::acoustic, 1.95f, 36, 0.04f, 0.42f, 108, 3.8f, 7400, 0.36f, 3100, 3.8f, 0.28f, 24, 192, -0.24f, 0.84f, 0.10f, 21, 0.04f },
      { 13, 0.28f, 0.38f, 0.00f, 0.40f, 140, 0.08f, DistortionType::tape, {}, 9.5f } },
    { { "Acoustic / Tight Pop Beater", ClickType::beater, 2.05f, 34, 0.12f, 0.44f, 146, 5.6f, 9800, 0.48f, 3450, 3.1f, 0.38f, 22, 148, -0.42f, 0.82f, 0.08f, 23, 0.06f },
      { 13, 0.44f, 0.50f, 0.04f, 0.44f, 0, 0.14f, DistortionType::tape, {}, 10.5f } },
    { { "Acoustic / Live Room Drum", ClickType::acoustic, 2.25f, 34, 0.10f, 0.52f, 126, 4.8f, 9400, 0.44f, 4400, 3.4f, 0.40f, 24, 205, -0.26f, 0.82f, 0.08f, 22, 0.16f },
      { 13, 0.38f, 0.52f, 0.02f, 0.34f, 160, 0.14f, DistortionType::tape, { 0.09f, 290 }, 7.5f } },
    { { "Acoustic / Dry Pocket Skin", ClickType::acoustic, 1.85f, 30, -0.04f, 0.38f, 102, 3.6f, 6800, 0.34f, 2800, 3.0f, 0.26f, 18, 152, -0.34f, 0.85f, 0.04f, 23, 0.02f },
      { 13, 0.26f, 0.34f, 0.00f, 0.48f, 0, 0.06f, DistortionType::tape, {}, 11.0f } },
    { { "Acoustic / Radio Pop Punch", ClickType::acoustic, 2.35f, 36, 0.16f, 0.54f, 162, 6.2f, 10600, 0.50f, 4200, 3.2f, 0.42f, 26, 168, -0.36f, 0.82f, 0.12f, 22, 0.10f },
      { 11, 0.54f, 0.56f, 0.06f, 0.40f, 0, 0.16f, DistortionType::tape, {}, 10.0f } },
    { { "Acoustic / Warm Birch", ClickType::beater, 1.90f, 38, -0.06f, 0.40f, 114, 4.2f, 7200, 0.34f, 2650, 4.0f, 0.24f, 28, 215, -0.22f, 0.86f, 0.14f, 20, 0.06f },
      { 13, 0.32f, 0.42f, 0.00f, 0.38f, 195, 0.10f, DistortionType::tape, {}, 8.5f } },
    { { "Acoustic / World Frame Bass", ClickType::acoustic, 2.10f, 40, -0.12f, 0.46f, 122, 5.4f, 6400, 0.40f, 2250, 4.2f, 0.30f, 32, 224, -0.20f, 0.84f, 0.16f, 21, 0.08f },
      { 13, 0.46f, 0.48f, 0.00f, 0.46f, 210, 0.12f, DistortionType::tape, {}, 12.0f } },

    { { "Synthwave / Neon Highway", ClickType::acoustic, 2.20f, 46, 0.08f, 0.46f, 132, 5.4f, 9900, 0.44f, 2400, 2.6f, 0.48f, 36, 235, -0.18f, 0.86f, 0.22f, 20, 0.14f },
      { 14, 0.58f, 0.48f, 0.08f, 0.36f, 380, 0.22f, DistortionType::tape, { 0.08f, 310 }, 5.5f } },
    { { "Synthwave / Sunset Overdrive", ClickType::hardTok, 2.40f, 42, 0.14f, 0.52f, 148, 5.8f, 10800, 0.46f, 2950, 3.0f, 0.44f, 32, 220, -0.22f, 0.84f, 0.18f, 21, 0.12f },
      { 13, 0.52f, 0.50f, 0.06f, 0.38f, 310, 0.20f, DistortionType::tube, {}, 6.5f } },
    { { "Synthwave / Chrome Outrun", ClickType::acoustic, 2.65f, 38, 0.22f, 0.58f, 156, 6.2f, 12200, 0.48f, 3800, 2.8f, 0.50f, 28, 210, -0.26f, 0.82f, 0.14f, 22, 0.16f },
      { 12, 0.56f, 0.44f, 0.08f, 0.34f, 275, 0.24f, DistortionType::tape, {}, 7.5f } },
    { { "Synthwave / Deep Sub Impact", ClickType::hardTok, 1.95f, 56, -0.14f, 0.48f, 124, 5.2f, 7800, 0.42f, 2150, 4.6f, 0.34f, 46, 340, -0.14f, 0.90f, 0.24f, 20, 0.10f },
      { 14, 0.38f, 0.34f, 0.04f, 0.32f, 460, 0.18f, DistortionType::tape, {}, 5.0f } },
    { { "Synthwave / Arcade Tom Kick", ClickType::beater, 2.55f, 48, 0.18f, 0.54f, 142, 5.6f, 9400, 0.42f, 3100, 3.4f, 0.38f, 34, 245, -0.20f, 0.84f, 0.16f, 21, 0.12f },
      { 14, 0.50f, 0.42f, 0.06f, 0.36f, 330, 0.16f, DistortionType::tape, {}, 8.0f } },
    { { "Synthwave / Midnight Boom", ClickType::acoustic, 1.85f, 52, -0.18f, 0.42f, 112, 4.8f, 6800, 0.36f, 1950, 4.2f, 0.28f, 44, 320, -0.16f, 0.90f, 0.26f, 20, 0.08f },
      { 14, 0.34f, 0.38f, 0.04f, 0.34f, 440, 0.14f, DistortionType::tape, { 0.07f, 340 }, 6.0f } },
    { { "Synthwave / Gated Horizon", ClickType::noise, 2.75f, 40, 0.12f, 0.56f, 138, 6.4f, 11200, 0.44f, 3650, 4.4f, 0.36f, 34, 218, -0.32f, 0.82f, 0.18f, 22, 0.18f },
      { 13, 0.60f, 0.46f, 0.08f, 0.32f, 240, 0.18f, DistortionType::tape, { 0.10f, 260 }, 9.5f } },
    { { "Synthwave / Cinema Sub Drop", ClickType::hardTok, 2.10f, 58, -0.20f, 0.50f, 118, 5.6f, 7200, 0.44f, 1850, 4.8f, 0.34f, 48, 365, -0.12f, 0.92f, 0.22f, 20, 0.12f },
      { 14, 0.40f, 0.32f, 0.05f, 0.30f, 480, 0.20f, DistortionType::tube, {}, 4.5f } },
};

static_assert(kProfiles.size() + std::size(kExpansion) == kFactoryProgramCount);

[[nodiscard]] float outputTrimDb(const char* name) {
    // These hits were reaching the limiter. The trim keeps that ceiling out of the sound.
    if (std::string_view(name) == "Uplifting / Skyward") return -2.4f;
    if (std::string_view(name) == "Progressive / Undercurrent") return -4.0f;
    if (std::string_view(name) == "Psy / Acid Tick") return -4.0f;
    if (std::string_view(name) == "Tech / Machined") return -3.6f;
    if (std::string_view(name) == "Tech / Pressure Plate") return -0.8f;
    return 0.0f;
}

[[nodiscard]] FactoryPreset makeFactoryPreset(const KickProfile& kick, const SoundDesign& design) {
    const int originalModel = design.model <= 5 ? design.model : 0;
    const int additionalModel = design.model > 5 ? design.model - 5 : 0;
    const bool needsStableSub = design.model == 4 || design.model == 8 || design.model == 11;
    const float sub = needsStableSub ? std::max(kick.sub, 0.95f) : kick.sub;
    const float subOctave = needsStableSub ? 0.0f : kick.subOctave;
    const float damping = needsStableSub ? std::max(design.damping, 0.9f) : design.damping;
    std::vector<std::pair<juce::String, float>> values{
        { params::kSweepOctaves, kick.sweepOct }, { params::kSweepMs, kick.sweepMs },
        { params::kSweepShape, kick.sweepShape }, { params::kSnapOctaves, kick.sweepOct * 0.47f },
        { params::kSnapMs, kick.clickMs * 0.6f }, { params::kBodyTone, kick.bodyTone },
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
        { params::kOutput, outputTrimDb(kick.name) },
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
        for (size_t index = 0; index < kProfiles.size(); ++index)
            result.push_back(makeFactoryPreset(kProfiles[index], kSoundDesigns[index]));
        for (const auto& patch : kExpansion)
            result.push_back(makeFactoryPreset(patch.profile, patch.design));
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
