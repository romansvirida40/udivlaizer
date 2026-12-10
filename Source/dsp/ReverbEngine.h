// UDIVLAIZER — algorithmic reverb engine.
// Topology (per algorithm, see ReverbAlgorithms.h):
//   in -> predelay -> low/high cut -> colour (bandwidth + companded quantiser)
//      -> early reflections (multitap)            ----------------------------> ER out
//      -> attack/onset multitap -> input diffusion -> FDN tank (4/8/16 lines,
//         Hadamard mixing, modulated lines, in-loop allpass, 3-band decay,
//         HF damping, optional saturation) ------------------------------------> tank out
//   Nonlin replaces the FDN by an enveloped 64-tap gate/reverse structure.
#pragma once

#include "DspUtils.h"
#include "ReverbAlgorithms.h"

namespace udv
{
enum class ColorMode : int { Seventies = 0, Eighties = 1, Now = 2 };

struct ReverbParams
{
    float mix          = 0.35f;   // 0..1  (applied by the routing engine)
    float predelayMs   = 10.0f;   // 0..500
    float decaySec     = 2.5f;    // 0.1..70
    float size         = 0.5f;    // 0..1
    float attack       = 0.3f;    // 0..1
    float earlyDiff    = 0.7f;    // 0..1
    float lateDiff     = 0.6f;    // 0..1
    float bassMult     = 1.0f;    // 0.25..4
    float bassXover    = 300.0f;  // Hz
    float hfDamp       = 0.0f;    // 0..1
    float highShelfDb  = -6.0f;   // -24..0
    float highFreq     = 4000.0f; // Hz
    float modRate      = 0.6f;    // Hz
    float modDepth     = 0.4f;    // 0..1
    float lowCut       = 40.0f;   // Hz
    float highCut      = 12000.0f;// Hz
    float width        = 1.0f;    // 0..2
    float erLevel      = 1.0f;    // 0..2 multiplier
    int   color        = (int) ColorMode::Now;
    int   algorithm    = 0;
    bool  freeze       = false;   // lossless tank, input muted -> infinite tail
    float duck         = 0.0f;    // 0..1  wet attenuation while the input plays
    float duckRelMs    = 300.0f;
    float gateMs       = 0.0f;    // 0 = off; tail is cut this long after the input stops
    // colour EQ on the wet signal
    float eqLowFreq    = 200.0f,  eqLowGain  = 0.0f;   // low shelf
    float eqMidFreq    = 1200.0f, eqMidGain  = 0.0f;   // bell (Q 0.8)
    float eqHighFreq   = 6000.0f, eqHighGain = 0.0f;   // high shelf
    float eqTilt       = 0.0f;                         // dB, + = brighter (pivot 1 kHz)
    int   eqMode       = 0;                            // 0 stereo, 1 mid only, 2 side only
    // placement
    float pan          = 0.0f;    // -1..1
    float wide         = 0.0f;    // 0..1 beyond-the-speakers widening
    float distance     = 0.0f;    // 0..1 (air absorption + louder space, set by the Distance macro)
};

class ReverbEngine
{
public:
    static constexpr int kMaxLines = 16;
    static constexpr int kMaxErTaps = 24;
    static constexpr int kOnsetTaps = 8;
    static constexpr int kNonlinTaps = 64;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParams (const ReverbParams& p) noexcept { pending = p; }

    /** Writes the 100 % wet signal. in and out may not alias. */
    /** Processes one block. When the input is silent and the engine has rung out completely
        (and is not frozen), it goes to sleep: output is exact silence and no DSP runs until
        the input becomes non-silent again (saves CPU on idle tracks). */
    void process (const float* inL, const float* inR, float* wetL, float* wetR, int numSamples) noexcept;
    bool isSleeping() const noexcept { return sleeping; }

    float getTailLevel() const noexcept { return tailLevel; }
    float getDuckGain() const noexcept { return duckGainOut; }
    float getGateGain() const noexcept { return gateGain; }
    float getFreeze() const noexcept { return freezeSm.cur; }
    int   getActiveAlgorithm() const noexcept { return algoIndex; }

private:
    void processAwake (const float* inL, const float* inR, float* wetL, float* wetR, int numSamples) noexcept;
    bool sleeping = false;
    int quietSamples = 0, sleepHoldSamples = 48000;

    void applyAlgorithm (int index);
    void updateCoefficients() noexcept;
    void buildEarlyReflections();
    void buildNonlinTaps();
    float colorQuantise (float x) const noexcept;

    double fs = 48000.0;
    float  fsf = 48000.0f;
    ReverbParams pending, cur;
    const ReverbAlgoConfig* cfg = &kReverbAlgorithms[0];
    int algoIndex = 0, requestedAlgo = 0;

    // algorithm switch fade
    float switchGain = 1.0f;
    int   switchState = 0;   // 0 idle, 1 fading out

    // predelay + ER/onset source line (per channel)
    DelayLine predelay[2];
    DelayLine erLine[2];
    OnePoleSmoother predelaySm;

    SVF inLowCut[2], inHighCut[2], bwIn1[2], bwIn2[2], bwOut1[2], bwOut2[2];

    // early reflections
    float erTime[2][kMaxErTaps] {}, erGain[2][kMaxErTaps] {};
    int   erCount = 0;
    // onset (attack) taps
    float onsetTime[kOnsetTaps] {}, onsetGain[kOnsetTaps] {};
    float onsetNorm = 1.0f;

    // input diffusion
    Allpass inAp[2][6];
    float inApBase[6] {};
    ModSource inApMod[2];

    // FDN tank
    DelayLine line[kMaxLines];
    Allpass   loopAp[kMaxLines];
    ModSource lfo[kMaxLines];
    OnePoleLP xoverLP[kMaxLines], highLP[kMaxLines], dampLP[kMaxLines], colorLP[kMaxLines];
    float baseLen[kMaxLines] {};
    float gLow[kMaxLines] {}, gMid[kMaxLines] {}, gHigh[kMaxLines] {};
    float outSignL[kMaxLines] {}, outSignR[kMaxLines] {}, inSign[kMaxLines] {};
    float loopApLen[kMaxLines] {};
    int   numLines = 8;
    OnePoleSmoother sizeSm;
    float modDepthSamples = 0.0f;
    bool  useCubic = true;

    // Nonlin
    DelayLine nlLine[2];
    float nlTime[2][kNonlinTaps] {}, nlGain[2][kNonlinTaps] {};
    float nlShapeKey = -1.0f;
    Allpass nlAp[2][3];

    // output diffusion (used as Late Diffusion by algorithms without in-loop allpasses)
    Allpass outAp[2][2];
    OnePoleSmoother onsetSm, nlLenSm;

    // output voicing
    ShelfSplit brightShelf[2];
    Biquad eqLo[2], eqMid[2], eqHi[2];
    ShelfSplit eqTiltS[2];
    StereoStage stereo;
    float outGain = 1.0f;
    Rng   rng;

    float tailLevel = 0.0f;
    // freeze / ducking / auto gate
    OnePoleSmoother freezeSm;
    float env = 0.0f, envAtt = 0.0f, envRel = 0.0f, gateEnv = 0.0f, gateEnvRel = 0.0f;
    float gateGain = 1.0f, gateOpen = 0.0f, gateClose = 0.0f, duckGainOut = 1.0f;
    int   gateHold = 0;
    bool  coefDirty = true;
    ReverbParams lastCoefParams;
};

} // namespace udv
