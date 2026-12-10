// UDIVLAIZER — delay / echo engine.
// Up to four modulated delay lines. Every line runs the same character chain inside the
// feedback loop:  read (wow/flutter/drift, glide or crossfade heads)
//               -> diffusion (4 allpasses) -> pitch (fwd / ghost / reverse)
//               -> low/high cut + mode voicing (HF loss, head bump, BBD bandwidth)
//               -> ADAA saturation -> degradation (noise, bits, sample-rate) -> DC block
// The style decides how many lines run and how input, feedback and output are routed.
#pragma once

#include "DspUtils.h"
#include "PitchShifter.h"

namespace udv
{
enum class DelayStyle : int { Single = 0, Dual, Ratio, PingPong, Quad, Rhythm, NumStyles };

enum class DelayMode : int
{
    Tape = 0, HiFi, BBD, Digital, Ghost, Pitch, ReversePitch, BBDDuck, Clarity,
    DuckTape, PitchDuck, LoFi, ChromeTape, Analog,
    Telephone, Radio, OilCan, CheapTape, FuzzEcho, Ambient, NumModes
};

enum class PitchType : int { None = 0, Forward, Ghost, Reverse };
enum class SatType   : int { Clean = 0, Tape, BBD, Tube, Hard };

struct DelayModeConfig
{
    const char* name;
    bool  glide;            // true: delay-time changes glide (tape pitch bend); false: crossfade heads
    float glideMs;
    float wow, flutter, drift;   // inherent modulation (scaled by Age)
    SatType sat;
    float satAmount;
    float hfBaseHz;         // bandwidth ceiling at Age = 0, Era = 1
    float hfAgeOctaves;     // how many octaves Age = 100 % removes
    float headBumpDb;
    bool  bbdBandwidth;     // bandwidth follows the delay time (clock rate)
    PitchType pitch;
    bool  duck;
    bool  clarity;
    bool  lofi;
    float noise;
    bool  cubic;
    float diffusionFloor;
    float satFloor = 0.0f;       // minimum drive (Fuzz Echo is always distorted)
    float minLowCutHz = 0.0f;    // band-limited styles (Telephone, Radio)
};

static const DelayModeConfig kDelayModes[] =
{
//    name            glide  gMs    wow   flut  drift  sat            satA  hfBase   hfAge  bump  bbd    pitch               duck   clar   lofi   noise cubic  dFloor
    { "Tape",         true,  320.f, .35f, .30f, .10f,  SatType::Tape, 1.0f, 9500.f,  2.0f,  2.5f, false, PitchType::None,    false, false, false, 1.0f, false, 0.0f },
    { "HiFi",         false,  0.f,  .04f, .03f, .00f,  SatType::Clean,0.3f, 19000.f, 1.2f,  0.0f, false, PitchType::None,    false, false, false, 0.1f, true,  0.0f },
    { "BBD",          true,  160.f, .10f, .05f, .05f,  SatType::BBD,  0.8f, 6500.f,  1.5f,  0.0f, true,  PitchType::None,    false, false, false, 0.6f, false, 0.0f },
    { "Digital",      false,  0.f,  .00f, .00f, .00f,  SatType::Hard, 0.2f, 20000.f, 0.4f,  0.0f, false, PitchType::None,    false, false, false, 0.0f, true,  0.0f },
    { "Ghost",        false,  0.f,  .10f, .05f, .10f,  SatType::Clean,0.3f, 12000.f, 1.5f,  0.0f, false, PitchType::Ghost,   false, false, false, 0.1f, false, 0.5f },
    { "Pitch",        false,  0.f,  .03f, .00f, .00f,  SatType::Clean,0.3f, 16000.f, 1.5f,  0.0f, false, PitchType::Forward, false, false, false, 0.0f, true,  0.0f },
    { "Reverse Pitch",false,  0.f,  .03f, .00f, .00f,  SatType::Clean,0.3f, 16000.f, 1.5f,  0.0f, false, PitchType::Reverse, false, false, false, 0.0f, true,  0.0f },
    { "BBD Duck",     true,  160.f, .10f, .05f, .05f,  SatType::BBD,  0.8f, 6500.f,  1.5f,  0.0f, true,  PitchType::None,    true,  false, false, 0.6f, false, 0.0f },
    { "Clarity",      false,  0.f,  .02f, .00f, .00f,  SatType::Clean,0.2f, 20000.f, 1.0f,  0.0f, false, PitchType::None,    true,  true,  false, 0.0f, true,  0.0f },
    { "DuckTape",     true,  320.f, .35f, .30f, .10f,  SatType::Tape, 1.0f, 9500.f,  2.0f,  2.5f, false, PitchType::None,    true,  false, false, 1.0f, false, 0.0f },
    { "PitchDuck",    false,  0.f,  .03f, .00f, .00f,  SatType::Clean,0.3f, 16000.f, 1.5f,  0.0f, false, PitchType::Forward, true,  false, false, 0.0f, true,  0.0f },
    { "LoFi",         false,  0.f,  .08f, .10f, .05f,  SatType::Hard, 0.6f, 6000.f,  1.5f,  0.0f, false, PitchType::None,    false, false, true,  0.5f, false, 0.0f },
    { "Chrome Tape",  true,  260.f, .20f, .35f, .05f,  SatType::Tape, 0.7f, 14000.f, 1.5f,  3.5f, false, PitchType::None,    false, false, false, 0.35f,false, 0.0f },
    { "Analog",       true,  220.f, .05f, .02f, .60f,  SatType::Tube, 1.0f, 10000.f, 1.8f,  1.0f, false, PitchType::None,    false, false, false, 0.3f, false, 0.0f },
    // ---- vintage echo styles (EchoBoy-inspired functionality, own voicing)
    { "Telephone",    false,  0.f,  .02f, .00f, .00f,  SatType::Hard, 0.8f, 3400.f,  0.5f,  0.0f, false, PitchType::None,    false, false, false, 0.2f, false, 0.0f, 0.15f, 450.f },
    { "Radio",        false,  0.f,  .15f, .10f, .20f,  SatType::Tube, 0.6f, 4500.f,  1.0f,  0.0f, false, PitchType::None,    false, false, false, 1.5f, false, 0.0f, 0.10f, 300.f },
    { "Oil Can",      true,  200.f, .60f, .20f, .30f,  SatType::Tube, 0.5f, 5000.f,  1.5f,  1.0f, false, PitchType::None,    false, false, false, 0.3f, false, 0.45f },
    { "Cheap Tape",   true,  300.f, .70f, .60f, .30f,  SatType::Tape, 1.2f, 6000.f,  2.5f,  3.0f, false, PitchType::None,    false, false, false, 1.6f, false, 0.0f },
    { "Fuzz Echo",    true,  150.f, .05f, .05f, .05f,  SatType::Hard, 3.0f, 7000.f,  1.5f,  0.0f, false, PitchType::None,    false, false, false, 0.3f, false, 0.0f, 0.6f },
    { "Ambient",      false,  0.f,  .05f, .00f, .05f,  SatType::Clean,0.3f, 11000.f, 1.2f,  0.0f, false, PitchType::None,    false, false, false, 0.0f, true,  0.7f },
};

// ---- Rhythm Echo: up to 16 "read heads" on a 16-step bar (positions in steps, step = delay time)
struct RhythmPattern { const char* name; int count; float pos[16]; };
static const RhythmPattern kRhythmPatterns[] =
{
    { "Straight",       16, { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16 } },
    { "Eighths",         8, { 2,4,6,8,10,12,14,16 } },
    { "Dotted",          5, { 3,6,9,12,15 } },
    { "Triplets",       12, { 1.333f,2.667f,4,5.333f,6.667f,8,9.333f,10.667f,12,13.333f,14.667f,16 } },
    { "Clave 3-2",       5, { 3,6,10,12,16 } },
    { "Tresillo",        6, { 3,6,8,11,14,16 } },
    { "Gallop",          8, { 2,3,6,7,10,11,14,15 } },
    { "Off-beats",       4, { 2,6,10,14 } },
    { "Bouncing Ball",  12, { 4,7,9.4f,11.3f,12.8f,14,15,15.8f,16.4f,16.9f,17.3f,17.6f } },
    { "Reverse Bounce", 10, { 0.6f,1.4f,2.4f,3.6f,5,6.6f,8.4f,10.4f,12.8f,16 } },
    { "Build Up",        8, { 8,12,14,15,15.5f,15.75f,15.875f,16 } },
    { "Scatter",         8, { 1,2.5f,5,5.5f,9,11,13.75f,15 } },
};
constexpr int kNumRhythmPatterns = (int) (sizeof (kRhythmPatterns) / sizeof (kRhythmPatterns[0]));
constexpr float kRhythmLoopSteps = 16.0f;

constexpr int kNumDelayModes = (int) (sizeof (kDelayModes) / sizeof (kDelayModes[0]));

inline bool modeHasDuck (int m)  { return m >= 0 && m < kNumDelayModes && kDelayModes[m].duck; }
inline bool modeHasPitch (int m) { return m >= 0 && m < kNumDelayModes && kDelayModes[m].pitch != PitchType::None; }

struct DelayParams
{
    float timeMs      = 375.0f;   // base time (already tempo-resolved), 1..5000
    float feedback    = 0.4f;     // 0..1.2
    float width       = 1.0f;     // 0..2
    float spread      = 0.0f;     // -1..1 (L/R time offset)
    float ratio       = 0.75f;    // Ratio style: R = L * ratio
    float crossfeed   = 0.0f;     // stereo feedback crossfeed 0..1
    int   style       = (int) DelayStyle::PingPong;
    int   mode        = (int) DelayMode::Tape;
    float drive       = 0.2f;     // 0..1
    float age         = 0.2f;     // 0..1
    float era         = 0.5f;     // 0..1
    float wow         = 0.15f;    // 0..1
    float flutter     = 0.1f;     // 0..1
    float diffAmount  = 0.0f;     // 0..1
    float diffSize    = 0.5f;     // 0..1
    float pitchSemis  = 0.0f;     // -24..24
    float detuneCents = 0.0f;     // 0..50
    float lowCut      = 80.0f;
    float highCut     = 9000.0f;
    float duck        = 0.5f;     // 0..1
    float duckRelMs   = 250.0f;
    bool  tapOn[4]    = { true, true, true, true };
    float tapRatio[4] = { 1.0f, 0.75f, 0.5f, 0.25f };
    float tapLevel[4] = { 1.0f, 0.8f, 0.7f, 0.6f };
    float tapPan[4]   = { -0.6f, 0.6f, -0.25f, 0.25f };
    // EchoBoy-style groove controls
    float groove      = 0.0f;     // 0..1  shuffle: every 2nd echo late (0.5 ~ triplet swing, 1 = 3:1)
    float feel        = 0.0f;     // -1..1 rush (shorter) / drag (longer), +/-10 %
    float accent      = 0.0f;     // -1..1 level balance of on-beat vs off-beat echoes
    bool  prime       = false;    // Prime Numbers: echo lengths snapped to distinct prime sample counts
    int   rhythmPattern = 0;
    int   repeats     = 8;        // 1..16 heads used in Rhythm style
    float shape       = 0.0f;     // -1 fade out .. 0 flat .. +1 swell (Rhythm)
    bool  freeze      = false;    // infinite loop: input muted, unity lossless feedback
    float pan         = 0.0f;     // -1..1
    float wide        = 0.0f;     // 0..1 beyond-the-speakers widening
};

/** Echo time-line used by the visualiser: first echoes (ms) and their relative levels. */
int computeEchoTimeline (const DelayParams& p, float* timesMs, float* levels, int maxEchoes);
inline bool styleHasGroove (int s) { return s == (int) DelayStyle::Single || s == (int) DelayStyle::Dual
                                         || s == (int) DelayStyle::Ratio || s == (int) DelayStyle::PingPong; }

class DelayEngine
{
public:
    static constexpr int   kLines = 4;
    static constexpr float kMaxDelayMs = 5000.0f;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParams (const DelayParams& p) noexcept { pending = p; }

    /** Writes the 100 % wet signal. */
    /** Processes one block. When the input is silent and the engine has rung out completely
        (and is not frozen), it goes to sleep: output is exact silence and no DSP runs until
        the input becomes non-silent again (saves CPU on idle tracks). */
    void process (const float* inL, const float* inR, float* wetL, float* wetR, int numSamples) noexcept;
    bool isSleeping() const noexcept { return sleeping; }

    float getEchoLevel() const noexcept { return echoLevel; }
    /** Effective line times in ms (for the visualiser / tests). */
    float getLineTimeMs (int i) const noexcept { return lineTimeMs[i]; }
    int   getActiveLines() const noexcept { return activeLines; }

private:
    void processAwake (const float* inL, const float* inR, float* wetL, float* wetR, int numSamples) noexcept;
    bool sleeping = false;
    int quietSamples = 0, sleepHoldSamples = 48000;
    float writePeak = 0.0f;

    struct Line
    {
        DelayLine buf;
        OnePoleSmoother glide;
        float curT = 1000.0f, nextT = 1000.0f, xf = 0.0f;
        bool  fading = false;
        float hissEnv = 0.0f;       // signal follower: modelled hiss only lives while echoes do
        Allpass ap[4];
        PitchShifter ps[2];
        SVF lowCut, highCut;
        OnePoleLP hf1, hf2;
        ShelfSplit bump;
        ADAATanh sat;
        bool satPrimed = false;     // ADAA state starts at the bias operating point (no start-up click)
        ADAAHardClip clip;
        float psWin = 2048.0f;
        DCBlocker dc;
        ModSource wow, flut, drift;
        float hold = 0.0f; int holdCount = 0;
        float detuneSign = 1.0f;
    };

    void updateCoefficients() noexcept;
    float readLine (Line& L, int idx, float targetSamples) noexcept;
    float characterChain (Line& L, int idx, float x) noexcept;
    float saturate (Line& L, float x) noexcept;
    int   linesForStyle (int style) const noexcept;

    double fs = 48000.0; float fsf = 48000.0f;
    DelayParams pending, cur;
    const DelayModeConfig* mode = &kDelayModes[0];
    Line lines[kLines];
    int activeLines = 2;
    int curStyle = -1, curMode = -1;
    int reqStyle = 0, reqMode = 0;
    float switchGain = 1.0f; int switchState = 0;

    OnePoleSmoother fbSm, driveSm;
    DelayLine haas;              // Single-style spread
    float lineTimeMs[kLines] {};
    float lineTargetSamples[kLines] {};

    // modulation depths (samples)
    float wowDepth = 0.0f, flutDepth = 0.0f, driftDepth = 0.0f;
    float noiseAmp = 0.0f, hissRel = 0.9999f;
    float bias = 0.0f;
    float bitSteps = 0.0f;
    int   decim = 1;
    float diffMix = 0.0f;
    bool  doPitch = false;
    float ratioA[kLines] {}, ratioB[kLines] {};

    // ducking / clarity
    float env = 0.0f, envAtt = 0.0f, envRel = 0.0f;
    float duckDepth = 0.0f;
    SVF clarityBand[2];
    float clarityDepth = 0.0f;

    // quad tap output gains
    float tapGL[kLines] {}, tapGR[kLines] {};

    // groove / accent / prime
    float accA = 1.0f, accB = 1.0f;
    int   primeIn[kLines] {}, primeOut[kLines] {};

    // rhythm heads
    int   rhyCount = 0;
    float rhyPos[16] {}, rhyGL[16] {}, rhyGR[16] {};
    float rhyStepSamples = 1000.0f;
    OnePoleSmoother rhyStepSm;
    OnePoleSmoother freezeSm;
    StereoStage stereo;
    float modScale = 1.0f;
public:
    float getFreeze() const noexcept { return freezeSm.cur; }
private:

    Rng noise;
    float echoLevel = 0.0f;
};

} // namespace udv
