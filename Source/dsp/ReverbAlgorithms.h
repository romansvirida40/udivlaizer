// UDIVLAIZER — reverb algorithm library.
// Each entry is an individually-voiced topology description consumed by ReverbEngine.
// To add an algorithm: append an entry to kReverbAlgorithms and its name to getReverbAlgorithmNames().
#pragma once

#include <cstdint>

namespace udv
{
enum class ArchType : int
{
    Room = 0, Hall, Plate, Chamber, Cathedral, Sanctuary, Palace, Ambience, Space, NumTypes
};

enum class ErPattern : int
{
    None = 0,   // plates: no discrete reflections
    Box,        // dense clustered reflections from close parallel walls
    Sparse,     // few, widely spaced large-room reflections
    Rising,     // reflections growing in level (bloom / "reverse" build)
    Scatter,    // random uniform scatter
    Tall        // two clusters: walls then ceiling (high ceilings)
};

struct ReverbAlgoConfig
{
    const char* name;
    int   numLines;          // FDN order: 4, 8 or 16
    float lineMinMs;         // shortest tank line at Size = 100 %
    float lineMaxMs;         // longest tank line at Size = 100 %
    float sizeMinScale;      // fraction of line length at Size = 0 %
    float lineSkew;          // spacing exponent of the line lengths
    uint32_t seed;           // per-algorithm decorrelation seed

    int   inDiffStages;      // input diffusion allpasses (0..6)
    float inDiffMs;          // longest input allpass
    float inDiffGainScale;   // scales Early Diffusion

    bool  loopAllpass;       // allpass inside every tank line (late diffusion)
    float loopApMs;
    float loopApGainScale;   // scales Late Diffusion

    int   modType;           // ModSource::Type
    float modMaxMs;          // depth at Mod Depth = 100 %
    float modRateScale;      // multiplies Mod Rate
    float modSpread;         // spread of rates across lines (0..1)
    bool  modInputDiff;      // also modulate the input diffusers

    ErPattern erPattern;
    int   erTaps;            // per channel
    float erMaxMs;           // reflection window at Size = 100 %
    float erLevel;           // ER level in the wet output
    float erToTank;          // how much ER feeds the tank

    float tankLevel;
    float inherentDampHz;    // permanent in-loop low-pass (voicing). 0 = none
    float loopDrive;         // in-loop saturation (Dirty algorithms). 0 = clean
    float outBrightDb;       // output high shelf (Bright Hall etc.)
    float stereoSpread;      // 0 = narrow, 1 = fully decorrelated outputs
    float bloom;             // extra slow attack envelope on tank input (0..1)
    float decayScale;        // maps Decay knob -> RT60
    bool  nonlin;            // gated / reverse multitap topology instead of FDN
    float makeup;            // loudness normalisation (measured with tests/DspTests)
    ArchType arch;           // visualisation architecture
};

// Sorted to match the parameter choice list order.
static const ReverbAlgoConfig kReverbAlgorithms[] =
{
//   name              N   min   max  smin  skew  seed        inSt inMs  inG  lAp   apMs  apG  mod  mMs  mRt  mSp  mIn  ER                   taps erMs  erLv erTk tank  damp     drv   brt  st   bloom dS    nl     mk    arch
    {"Concert Hall",   8,  38.f, 112.f, .30f, 1.0f, 0x1A2B3C01, 4, 14.f, .90f, true,  9.0f, .70f, 0, .55f, 1.0f, .35f, false, ErPattern::Sparse,  10, 95.f, .30f, .45f, 1.0f, 9000.f,  0.0f, 0.f, .85f, 0.0f, 1.0f, false, 1.000f, ArchType::Hall},
    {"Plate",          8,   9.f,  48.f, .35f, 0.8f, 0x2B3C4D02, 4,  4.5f,1.00f, true,  3.1f, .80f, 0, .30f, 1.4f, .20f, false, ErPattern::None,     0,  0.f, .00f, .00f, 1.0f, 0.f,     0.0f, 1.5f,.95f, 0.0f, 1.0f, false, 0.595f, ArchType::Plate},
    {"Room",           8,  11.f,  36.f, .30f, 1.1f, 0x3C4D5E03, 2,  5.f, .70f, false, 0.0f, .00f, 0, .25f, 1.0f, .25f, false, ErPattern::Box,     16, 38.f, .65f, .80f, .80f, 11000.f, 0.0f, 0.f, .75f, 0.0f, 1.0f, false, 0.694f, ArchType::Room},
    {"Chamber",        8,  17.f,  58.f, .35f, 1.0f, 0x4D5E6F04, 3,  8.f, .85f, true,  5.5f, .55f, 0, .35f, 0.8f, .30f, false, ErPattern::Box,     14, 55.f, .50f, .70f, 1.0f, 8000.f,  0.0f, 0.f, .80f, 0.0f, 1.0f, false, 0.804f, ArchType::Chamber},
    {"Random Space",   8,  30.f, 128.f, .25f, 1.0f, 0x5E6F7005, 4, 13.f, .90f, true,  8.0f, .65f, 1, 1.60f,0.7f, .80f, true,  ErPattern::Scatter, 12, 90.f, .28f, .50f, 1.0f, 10000.f, 0.0f, 0.f,1.00f, 0.0f, 1.0f, false, 0.951f, ArchType::Space},
    {"Chorus Space",   8,  26.f, 104.f, .25f, 1.0f, 0x6F708106, 4, 11.f, .90f, true,  7.0f, .65f, 3, 3.20f,1.1f, .15f, false, ErPattern::Scatter, 10, 80.f, .25f, .50f, 1.0f, 11000.f, 0.0f, 0.f,1.00f, 0.0f, 1.0f, false, 0.909f, ArchType::Space},
    {"Ambience",       4,   6.f,  22.f, .40f, 1.0f, 0x70819207, 2,  3.f, .60f, false, 0.0f, .00f, 0, .20f, 1.0f, .20f, false, ErPattern::Box,     20, 24.f, .85f, .45f, .40f, 9000.f,  0.0f, 0.f, .70f, 0.0f, 0.5f, false, 0.841f, ArchType::Ambience},
    {"Bright Hall",    8,  36.f, 108.f, .30f, 1.0f, 0x8192A308, 4, 12.f, .95f, true,  8.5f, .70f, 0, .50f, 1.0f, .35f, false, ErPattern::Sparse,  10, 90.f, .30f, .45f, 1.0f, 0.f,     0.0f, 3.f, .90f, 0.0f, 1.0f, false, 0.716f, ArchType::Hall},
    {"Sanctuary",      8,  44.f, 140.f, .30f, 1.1f, 0x92A3B409, 5, 18.f, .95f, true, 11.0f, .70f, 0, 1.10f,0.6f, .50f, true,  ErPattern::Rising,  12,130.f, .20f, .60f, 1.0f, 7000.f,  0.0f, 0.f, .90f, 0.7f, 1.0f, false, 1.177f, ArchType::Sanctuary},
    {"Dirty Hall",     8,  37.f, 115.f, .30f, 1.0f, 0xA3B4C50A, 4, 14.f, .85f, true,  9.0f, .65f, 1, .80f, 1.0f, .50f, false, ErPattern::Sparse,  10, 95.f, .30f, .45f, 1.0f, 6500.f,  0.9f, 0.f, .85f, 0.0f, 1.0f, false, 1.061f, ArchType::Hall},
    {"Dirty Plate",    8,  10.f,  50.f, .35f, 0.8f, 0xB4C5D60B, 4,  4.8f,1.00f, true,  3.3f, .80f, 1, .45f, 1.3f, .40f, false, ErPattern::None,     0,  0.f, .00f, .00f, 1.0f, 7500.f,  1.0f, 1.f, .95f, 0.0f, 1.0f, false, 0.875f, ArchType::Plate},
    {"Smooth Plate",  16,   8.f,  52.f, .35f, 0.9f, 0xC5D6E70C, 6,  5.5f,1.00f, true,  2.9f, .85f, 1, .35f, 0.5f, .30f, true,  ErPattern::None,     0,  0.f, .00f, .00f, 1.0f, 12000.f, 0.0f, 1.f,1.00f, 0.0f, 1.0f, false, 1.060f, ArchType::Plate},
    {"Smooth Room",   16,  10.f,  40.f, .30f, 1.0f, 0xD6E7F80D, 4,  6.f, .90f, true,  3.5f, .70f, 1, .30f, 0.6f, .30f, false, ErPattern::Box,     18, 40.f, .45f, .80f, .90f, 10000.f, 0.0f, 0.f, .85f, 0.0f, 1.0f, false, 0.998f, ArchType::Room},
    {"Smooth Random", 16,  28.f, 120.f, .25f, 1.0f, 0xE7F8090E, 6, 12.f, .95f, true,  7.5f, .75f, 1, 1.30f,0.45f,.90f, true,  ErPattern::Scatter, 12, 85.f, .22f, .55f, 1.0f, 10000.f, 0.0f, 0.f,1.00f, 0.0f, 1.0f, false, 1.366f, ArchType::Space},
    {"Nonlin",         8,  20.f,  60.f, .30f, 1.0f, 0xF8091A0F, 3,  6.f, .80f, false, 0.0f, .00f, 4, 0.0f, 1.0f, 0.0f, false, ErPattern::None,     0,  0.f, .00f, .00f, 1.0f, 0.f,     0.0f, 0.f, .90f, 0.0f, 1.0f, true,  0.821f, ArchType::Space},
    {"Chaotic Chamber",8,  18.f,  60.f, .35f, 1.0f, 0x091A2B10, 3,  8.f, .85f, true,  5.5f, .60f, 2, 1.40f,0.9f, .70f, true,  ErPattern::Box,     14, 55.f, .45f, .70f, 1.0f, 8500.f,  0.0f, 0.f, .85f, 0.0f, 1.0f, false, 0.805f, ArchType::Chamber},
    {"Chaotic Hall",   8,  36.f, 118.f, .30f, 1.0f, 0x1A2B3C11, 4, 14.f, .90f, true,  9.0f, .70f, 2, 1.80f,0.8f, .70f, true,  ErPattern::Sparse,  10, 95.f, .28f, .45f, 1.0f, 9500.f,  0.0f, 0.f, .95f, 0.0f, 1.0f, false, 0.983f, ArchType::Hall},
    {"Chaotic Neutral",16, 22.f, 124.f, .25f, 1.0f, 0x2B3C4D12, 5, 12.f, .90f, true,  6.5f, .75f, 2, 1.10f,0.6f, .90f, true,  ErPattern::Scatter, 12, 90.f, .22f, .55f, 1.0f, 11000.f, 0.0f, 0.f,1.00f, 0.0f, 1.0f, false, 1.268f, ArchType::Space},
    {"Cathedral",     16,  55.f, 210.f, .30f, 1.1f, 0x3C4D5E13, 6, 20.f, .95f, true, 12.0f, .75f, 0, .70f, 0.6f, .40f, false, ErPattern::Tall,    14,170.f, .25f, .50f, 1.0f, 7000.f,  0.0f, 0.f, .95f, 0.2f, 1.0f, false, 1.630f, ArchType::Cathedral},
    {"Palace",        16,  48.f, 180.f, .30f, 1.0f, 0x4D5E6F14, 5, 17.f, .95f, true, 10.5f, .72f, 1, .90f, 0.7f, .55f, false, ErPattern::Sparse,  12,150.f, .30f, .50f, 1.0f, 10000.f, 0.0f, 1.f, .95f, 0.1f, 1.0f, false, 1.324f, ArchType::Palace},
};

constexpr int kNumReverbAlgorithms = (int) (sizeof (kReverbAlgorithms) / sizeof (kReverbAlgorithms[0]));

inline const char* reverbArchName (ArchType a)
{
    switch (a)
    {
        case ArchType::Room:      return "Room";
        case ArchType::Hall:      return "Hall";
        case ArchType::Plate:     return "Plate";
        case ArchType::Chamber:   return "Chamber";
        case ArchType::Cathedral: return "Cathedral";
        case ArchType::Sanctuary: return "Sanctuary";
        case ArchType::Palace:    return "Palace";
        case ArchType::Ambience:  return "Ambience";
        case ArchType::Space:     return "Space";
        case ArchType::NumTypes:
        default:                  return "";
    }
}

} // namespace udv
