// UDIVLAIZER — routing engine: serial / parallel combination of the two engines,
// per-engine wet/dry + power, click-free route switching, output gain, safety limiter.
#pragma once

#include "ReverbEngine.h"
#include "DelayEngine.h"

namespace udv
{
enum class Routing : int { Parallel = 0, ReverbToDelay, DelayToReverb };

struct RouterParams
{
    int   routing      = (int) Routing::ReverbToDelay;
    bool  reverbOn     = true;
    bool  delayOn      = true;
    float reverbMix    = 0.35f;
    float delayMix     = 0.3f;
    float outGainDb    = 0.0f;
    bool  limiter      = true;
    bool  masterBypass = false;
    float distance     = 0.0f;   // 0..1 pushes the source back: dry darker + quieter
    float bleed        = 0.0f;   // 0..1 engine cross-feedback: echoes feed the reverb, the tail feeds the delay
};

class Router
{
public:
    static constexpr int kChunk = 256;

    void prepare (double fs, ReverbEngine& rv, DelayEngine& dl);
    void reset();
    void setParams (const RouterParams& p) noexcept { params = p; }

    /** In-place stereo processing; any block size. */
    void process (float* L, float* R, int numSamples, ReverbEngine& rv, DelayEngine& dl) noexcept;

    float getReverbActivity() const noexcept { return rvOn.cur; }
    float getDelayActivity() const noexcept  { return dlOn.cur; }

private:
    void processChunk (float* L, float* R, int n, ReverbEngine& rv, DelayEngine& dl) noexcept;
    static float limit (float x) noexcept;

    RouterParams params;
    double fs = 48000.0;
    int activeRouting = (int) Routing::ReverbToDelay;
    float routeGain = 1.0f; bool routeSwitching = false;
    OnePoleSmoother rvMix, dlMix, rvOn, dlOn, outGain, bypass;
    bool rvRunning = true, dlRunning = true;

    float dryL[kChunk] {}, dryR[kChunk] {};
    float aL[kChunk] {}, aR[kChunk] {}, bL[kChunk] {}, bR[kChunk] {};
    float tL[kChunk] {}, tR[kChunk] {};                       // engine input scratch (with bleed)
    float prevRvL[kChunk] {}, prevRvR[kChunk] {}, prevDlL[kChunk] {}, prevDlR[kChunk] {};
    OnePoleSmoother bleedSm, distSm;
    OnePoleLP airL, airR;
    float dryCoef[kChunk] {};
    float agcRv = 1.0f, agcDl = 1.0f;
};

} // namespace udv
