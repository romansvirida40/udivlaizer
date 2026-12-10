// UDIVLAIZER — algorithmic reverb engine implementation.
#include "ReverbEngine.h"

namespace udv
{
namespace
{
    constexpr float kMaxPredelayMs = 500.0f;
    constexpr float kMaxOnsetMs    = 320.0f;
    constexpr float kMaxNonlinSec  = 3.2f;

    float msToSamples (float ms, float fs) noexcept { return ms * 0.001f * fs; }

    struct ColorVoicing { float bandwidthHz; float loopLimitHz; float modMul; int quantSteps; };

    ColorVoicing voicingFor (int color) noexcept
    {
        switch ((ColorMode) color)
        {
            case ColorMode::Seventies: return { 7000.0f,  8500.0f,  0.35f, 512 };   // ~10-bit companded, dark
            case ColorMode::Eighties:  return { 10500.0f, 12500.0f, 0.80f, 2048 };  // ~12-bit companded
            case ColorMode::Now:
            default:                   return { 0.0f,     0.0f,     1.00f, 0 };     // full bandwidth, float
        }
    }
}

//==============================================================================
void ReverbEngine::prepare (double sampleRate, int /*maxBlockSize*/)
{
    sleeping = false; quietSamples = 0;
    sleepHoldSamples = (int) ((2.0f + kMaxNonlinSec + kMaxPredelayMs * 0.001f) * (float) sampleRate);
    fs  = sampleRate;
    fsf = (float) sampleRate;

    float maxLineMs = 0.0f, maxEr = 0.0f, maxInAp = 0.0f, maxLoopAp = 0.0f, maxMod = 0.0f;
    for (const auto& a : kReverbAlgorithms)
    {
        maxLineMs = std::max (maxLineMs, a.lineMaxMs * 1.06f);
        maxEr     = std::max (maxEr, a.erMaxMs);
        maxInAp   = std::max (maxInAp, a.inDiffMs * 1.12f);
        maxLoopAp = std::max (maxLoopAp, a.loopApMs * 1.45f);
        maxMod    = std::max (maxMod, a.modMaxMs);
    }

    for (int c = 0; c < 2; ++c)
    {
        predelay[c].allocate ((int) msToSamples (kMaxPredelayMs + 5.0f, fsf));
        erLine[c].allocate ((int) msToSamples (std::max (maxEr, kMaxOnsetMs) + 10.0f, fsf));
        nlLine[c].allocate ((int) (kMaxNonlinSec * 1.05f * fsf) + 64);
        for (auto& ap : inAp[c])  ap.allocate ((int) msToSamples (maxInAp + 2.0f, fsf));
        for (auto& ap : nlAp[c])  ap.allocate ((int) msToSamples (40.0f, fsf));
        for (auto& ap : outAp[c]) ap.allocate ((int) msToSamples (20.0f, fsf));
    }
    for (int i = 0; i < kMaxLines; ++i)
    {
        line[i].allocate ((int) msToSamples (maxLineMs + maxMod + 4.0f, fsf));
        loopAp[i].allocate ((int) msToSamples (maxLoopAp + 2.0f, fsf));
    }

    predelaySm.prepare (fs, 60.0f);
    stereo.prepare (fsf);
    sizeSm.prepare (fs, 180.0f);
    onsetSm.prepare (fs, 80.0f);
    freezeSm.prepare (fs, 70.0f);
    envAtt = 1.0f - std::exp (-1.0f / (0.003f * fsf));
    gateOpen = 1.0f - std::exp (-1.0f / (0.002f * fsf));
    gateClose = 1.0f - std::exp (-1.0f / (0.045f * fsf));
    gateEnvRel = 1.0f - std::exp (-1.0f / (0.025f * fsf));
    nlLenSm.prepare (fs, 120.0f);

    cur = pending;
    requestedAlgo = algoIndex = std::min (std::max (pending.algorithm, 0), kNumReverbAlgorithms - 1);
    applyAlgorithm (algoIndex);
    reset();
}

void ReverbEngine::reset()
{
    sleeping = false; quietSamples = 0;
    for (int c = 0; c < 2; ++c)
    {
        predelay[c].clear(); erLine[c].clear(); nlLine[c].clear();
        for (auto& ap : inAp[c])  ap.clear();
        for (auto& ap : nlAp[c])  ap.clear();
        for (auto& ap : outAp[c]) ap.clear();
        inLowCut[c].reset(); inHighCut[c].reset();
        bwIn1[c].reset(); bwIn2[c].reset(); bwOut1[c].reset(); bwOut2[c].reset();
        brightShelf[c].reset();
        eqLo[c].reset(); eqMid[c].reset(); eqHi[c].reset(); eqTiltS[c].reset();
    }
    stereo.clear();
    for (int i = 0; i < kMaxLines; ++i)
    {
        line[i].clear(); loopAp[i].clear();
        xoverLP[i].reset(); highLP[i].reset(); dampLP[i].reset(); colorLP[i].reset();
    }
    predelaySm.reset (pending.predelayMs);
    sizeSm.reset (pending.size);
    onsetSm.reset (pending.attack);
    nlLenSm.reset (1.0f);
    freezeSm.reset (pending.freeze ? 1.0f : 0.0f);
    env = 0.0f; gateGain = 1.0f; gateHold = 0; duckGainOut = 1.0f;
    switchGain = 1.0f;
    switchState = 0;
    tailLevel = 0.0f;
    coefDirty = true;
}

//==============================================================================
void ReverbEngine::applyAlgorithm (int index)
{
    algoIndex = std::min (std::max (index, 0), kNumReverbAlgorithms - 1);
    cfg = &kReverbAlgorithms[algoIndex];
    numLines = cfg->numLines;
    rng.seed (cfg->seed);

    // ---- tank line lengths: geometric spread + per-algorithm jitter, interleaved order
    float lens[kMaxLines];
    for (int i = 0; i < numLines; ++i)
    {
        const float t = numLines > 1 ? (float) i / (float) (numLines - 1) : 0.0f;
        const float shaped = std::pow (t, cfg->lineSkew);
        float ms = cfg->lineMinMs * std::pow (cfg->lineMaxMs / cfg->lineMinMs, shaped);
        ms *= 1.0f + 0.04f * rng.bi();
        lens[i] = ms;
    }
    // interleave short/long lines so that L/R injection points get similar density
    for (int i = 0; i < numLines; ++i)
    {
        const int src = (i % 2 == 0) ? i / 2 : numLines - 1 - i / 2;
        baseLen[i] = msToSamples (lens[src], fsf);
    }

    // output taps: two different Hadamard rows (mutually orthogonal) with a shared random sign
    // pattern -> L and R tank outputs are decorrelated for every algorithm.
    auto hadRow = [] (int row, int col) { int b = row & col, p = 0; while (b) { p ^= (b & 1); b >>= 1; } return p ? -1.0f : 1.0f; };
    const int rowL = 1 + (int) (cfg->seed % (uint32_t) (numLines - 1));
    int rowR = 1 + (int) ((cfg->seed >> 8) % (uint32_t) (numLines - 1));
    if (rowR == rowL) rowR = rowL % (numLines - 1) + 1;
    for (int i = 0; i < numLines; ++i)
    {
        inSign[i]   = rng.uni() < 0.5f ? -1.0f : 1.0f;
        const float rs = rng.uni() < 0.5f ? -1.0f : 1.0f;
        outSignL[i] = rs * hadRow (rowL, i);
        outSignR[i] = rs * hadRow (rowR, i);
        loopApLen[i] = std::round (msToSamples (cfg->loopApMs * (0.62f + 0.76f * rng.uni()), fsf));   // integer: lossless allpass
        loopAp[i].delay = std::max (2.0f, loopApLen[i]);
        lfo[i].setup ((ModSource::Type) cfg->modType, cfg->seed * 2654435761u + (uint32_t) i * 40503u,
                      (float) i / (float) numLines);
    }
    for (int c = 0; c < 2; ++c)
        inApMod[c].setup (ModSource::Random, cfg->seed + 77u + (uint32_t) c, 0.0f);

    static const float apRatios[6] = { 1.0f, 0.761f, 0.583f, 0.431f, 0.337f, 0.247f };
    for (int k = 0; k < 6; ++k)
        inApBase[k] = msToSamples (cfg->inDiffMs * apRatios[k], fsf);

    buildEarlyReflections();
    nlShapeKey = -1.0f;

    // fresh state for the new topology (buffers were allocated in prepare)
    for (int i = 0; i < kMaxLines; ++i)
    {
        line[i].clear(); loopAp[i].clear();
        xoverLP[i].reset(); highLP[i].reset(); dampLP[i].reset(); colorLP[i].reset();
    }
    for (int c = 0; c < 2; ++c)
    {
        erLine[c].clear(); nlLine[c].clear();
        for (auto& ap : inAp[c])  ap.clear();
        for (auto& ap : nlAp[c])  ap.clear();
        for (auto& ap : outAp[c]) ap.clear();
    }
    coefDirty = true;
}

void ReverbEngine::buildEarlyReflections()
{
    erCount = std::min (cfg->erTaps, kMaxErTaps);
    if (cfg->erPattern == ErPattern::None) erCount = 0;

    for (int c = 0; c < 2; ++c)
    {
        Rng r; r.seed (cfg->seed ^ (c ? 0xABCDEFu : 0x13579Bu));
        float energy = 0.0f;
        for (int k = 0; k < erCount; ++k)
        {
            const float u = (float) (k + 1) / (float) (erCount + 1);
            float t = u, g = 1.0f;
            switch (cfg->erPattern)
            {
                case ErPattern::Box:     t = std::pow (u, 1.35f) * (1.0f + 0.10f * r.bi()); g = std::exp (-2.6f * t) * (0.55f + 0.45f * r.uni()); break;
                case ErPattern::Sparse:  t = 0.06f + 0.94f * std::pow (u, 0.9f) * (1.0f + 0.12f * r.bi()); g = std::exp (-1.8f * t) * (0.5f + 0.5f * r.uni()); break;
                case ErPattern::Rising:  t = 0.05f + 0.95f * u * (1.0f + 0.08f * r.bi()); g = (0.25f + 0.75f * t) * (0.6f + 0.4f * r.uni()); break;
                case ErPattern::Scatter: t = r.uni(); g = std::exp (-1.4f * t) * (0.3f + 0.7f * r.uni()); break;
                case ErPattern::Tall:
                    if (k < erCount / 2) { t = 0.04f + 0.30f * u * 2.0f; g = 0.85f; }
                    else                 { t = 0.55f + 0.45f * (u - 0.5f) * 2.0f; g = 0.55f; }
                    t *= 1.0f + 0.06f * r.bi(); g *= 0.7f + 0.3f * r.uni();
                    break;
                case ErPattern::None:
                default: break;
            }
            erTime[c][k] = clampf (t, 0.002f, 1.0f);
            erGain[c][k] = g * (r.uni() < 0.35f ? -1.0f : 1.0f);
            energy += g * g;
        }
        const float norm = energy > 0.0f ? 1.0f / std::sqrt (energy) : 0.0f;
        for (int k = 0; k < erCount; ++k) erGain[c][k] *= norm;
    }

    // onset taps (Attack): rising weights spread over the attack window
    Rng r; r.seed (cfg->seed ^ 0x5151u);
    float sum = 0.0f;
    for (int k = 0; k < kOnsetTaps; ++k)
    {
        onsetTime[k] = clampf (((float) k + 0.3f * r.uni()) / (float) (kOnsetTaps - 1), 0.0f, 1.0f);
        onsetGain[k] = std::pow ((float) (k + 1) / (float) kOnsetTaps, 1.4f);
        sum += onsetGain[k] * onsetGain[k];
    }
    onsetNorm = 1.0f / std::sqrt (sum);
}

void ReverbEngine::buildNonlinTaps()
{
    // Envelope from Attack: < 50 % decaying gate, 50 % flat gate, > 50 % reverse build-up.
    const float a = cur.attack;
    for (int c = 0; c < 2; ++c)
    {
        Rng r; r.seed (cfg->seed ^ (c ? 0x2468ACu : 0x97531Fu));
        float energy = 0.0f;
        for (int k = 0; k < kNonlinTaps; ++k)
        {
            const float t = clampf (((float) k + 0.5f + 0.8f * r.bi() * 0.5f) / (float) kNonlinTaps, 0.003f, 1.0f);
            float e = a < 0.5f ? std::pow (1.0f - t, (0.5f - a) * 7.0f)
                               : std::pow (t, (a - 0.5f) * 5.0f);
            if (t > 0.95f) e *= (1.0f - t) / 0.05f;                // de-click the gate end
            const float g = e * (0.75f + 0.25f * r.uni()) * (r.uni() < 0.5f ? -1.0f : 1.0f);
            nlTime[c][k] = t;
            nlGain[c][k] = g;
            energy += g * g;
        }
        const float norm = energy > 0.0f ? 1.0f / std::sqrt (energy) : 0.0f;
        for (int k = 0; k < kNonlinTaps; ++k) nlGain[c][k] *= norm * 1.6f;
    }
    nlShapeKey = a;
}

float ReverbEngine::colorQuantise (float x) const noexcept
{
    // mu-law companded quantiser: emulates early floating-point-ish converters
    const int steps = voicingFor (cur.color).quantSteps;
    if (steps == 0) return x;
    constexpr float mu = 255.0f;
    const float ax = std::min (std::abs (x), 1.0f);
    const float c  = std::log1p (mu * ax) / std::log1p (mu);
    const float q  = std::round (c * (float) steps) / (float) steps;
    const float y  = (std::pow (1.0f + mu, q) - 1.0f) / mu;
    return x < 0.0f ? -y : y;
}

void ReverbEngine::updateCoefficients() noexcept
{
    const auto v = voicingFor (cur.color);
    useCubic = (cur.color == (int) ColorMode::Now);

    for (int c = 0; c < 2; ++c)
    {
        inLowCut[c].set (cur.lowCut, 0.707f, fsf);
        inHighCut[c].set (cur.highCut, 0.707f, fsf);
        if (v.bandwidthHz > 0.0f)
        {
            bwIn1[c].set (v.bandwidthHz, 0.541f, fsf);  bwIn2[c].set (v.bandwidthHz, 1.307f, fsf);
            bwOut1[c].set (v.bandwidthHz, 0.541f, fsf); bwOut2[c].set (v.bandwidthHz, 1.307f, fsf);
        }
        eqLo[c].setShelf (fsf, cur.eqLowFreq, cur.eqLowGain, false);
        eqMid[c].setPeak (fsf, cur.eqMidFreq, 0.8f, cur.eqMidGain);
        eqHi[c].setShelf (fsf, cur.eqHighFreq, cur.eqHighGain - 9.0f * cur.distance, true);   // Distance = air absorption
        if (cur.distance > 0.0f && ! eqHi[c].active) eqHi[c].active = true;
        eqTiltS[c].lp.setCutoff (1000.0f, fsf);
        eqTiltS[c].gainLow = dbToGain (-0.5f * cur.eqTilt);
        eqTiltS[c].gainHigh = dbToGain (0.5f * cur.eqTilt);
        brightShelf[c].lp.setCutoff (3200.0f, fsf);
        brightShelf[c].gainLow = 1.0f;
        brightShelf[c].gainHigh = dbToGain (cfg->outBrightDb);
    }

    // in-loop filters (identical cutoff for all lines)
    OnePoleLP proto;
    proto.setCutoff (cur.bassXover, fsf);
    const float gX = proto.g;
    proto.setCutoff (std::max (cur.highFreq, cur.bassXover * 1.2f), fsf);
    const float gH = proto.g;
    const float dampHz = 20000.0f * std::pow (0.06f, cur.hfDamp);
    proto.setCutoff (dampHz, fsf);
    const float gD = proto.g;
    float loopLim = cfg->inherentDampHz;
    if (v.loopLimitHz > 0.0f) loopLim = loopLim > 0.0f ? std::min (loopLim, v.loopLimitHz) : v.loopLimitHz;
    proto.setCutoff (loopLim > 0.0f ? loopLim : 0.45f * fsf, fsf);
    const float gC = proto.g;

    for (int i = 0; i < numLines; ++i)
    {
        xoverLP[i].g = gX; highLP[i].g = gH; dampLP[i].g = gD; colorLP[i].g = gC;
        const float rateHz = cur.modRate * cfg->modRateScale
                           * (1.0f + cfg->modSpread * ((float) ((i * 7) % numLines) / (float) numLines - 0.5f));
        lfo[i].setRate (rateHz, fsf);
    }
    for (int c = 0; c < 2; ++c) inApMod[c].setRate (cur.modRate * 0.37f + 0.05f, fsf);

    modDepthSamples = cur.modDepth * cfg->modMaxMs * v.modMul * fsf * 0.001f;
    if (cfg->modType == (int) ModSource::None) modDepthSamples = 0.0f;

    // input diffusion gains (alternating like classic lattice diffusers)
    const float eg = clampf (cur.earlyDiff * cfg->inDiffGainScale, 0.0f, 1.0f);
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 6; ++k)
            inAp[c][k].g = eg * ((k & 1) ? 0.62f : 0.74f);

    const float lg = clampf (cur.lateDiff * cfg->loopApGainScale, 0.0f, 0.8f);
    for (int i = 0; i < numLines; ++i) loopAp[i].g = lg;
    for (int c = 0; c < 2; ++c)
    {
        outAp[c][0].g = cur.lateDiff * 0.6f; outAp[c][1].g = cur.lateDiff * 0.55f;
        outAp[c][0].delay = msToSamples (c ? 7.3f : 6.1f, fsf);
        outAp[c][1].delay = msToSamples (c ? 2.9f : 3.7f, fsf);
        for (int k = 0; k < 3; ++k) nlAp[c][k].g = cur.lateDiff * 0.65f;
        nlAp[c][0].delay = msToSamples (c ? 13.1f : 11.3f, fsf);
        nlAp[c][1].delay = msToSamples (c ? 7.7f : 8.9f, fsf);
        nlAp[c][2].delay = msToSamples (c ? 3.1f : 2.3f, fsf);
    }

    outGain = cfg->makeup;
    coefDirty = false;
}

//==============================================================================
namespace
{
    inline float blockPeak (const float* a, const float* b, int n) noexcept
    {
        float p = 0.0f;
        for (int i = 0; i < n; ++i) p = std::max (p, std::max (std::abs (a[i]), std::abs (b[i])));
        return p;
    }
    constexpr float kInSilence = 1.0e-7f;    // ~ -140 dBFS
    constexpr float kOutSilence = 3.0e-7f;   // ~ -130 dBFS
}

void ReverbEngine::process (const float* inL, const float* inR, float* wetL, float* wetR, int n) noexcept
{
    const bool inSilent = blockPeak (inL, inR, n) < kInSilence;
    const bool canSleep = ! pending.freeze && ! cur.freeze && switchState == 0;
    if (sleeping && inSilent && canSleep)
    {
        std::fill (wetL, wetL + n, 0.0f); std::fill (wetR, wetR + n, 0.0f);
        cur = pending;
        tailLevel = 0.0f; duckGainOut = 1.0f;
        return;
    }
    if (sleeping) { sleeping = false; quietSamples = 0; }
    
    processAwake (inL, inR, wetL, wetR, n);
    const bool outSilent = blockPeak (wetL, wetR, n) < kOutSilence;
    if (inSilent && outSilent && canSleep) quietSamples += n; else quietSamples = 0;
    if (quietSamples > sleepHoldSamples) sleeping = true;   // residue is < -130 dB: no clear needed
}

void ReverbEngine::processAwake (const float* inL, const float* inR, float* wetL, float* wetR, int n) noexcept
{
    // ---- algorithm change: fade out, swap topology, fade in
    requestedAlgo = std::min (std::max (pending.algorithm, 0), kNumReverbAlgorithms - 1);
    if (requestedAlgo != algoIndex && switchState == 0) switchState = 1;

    const bool paramsChanged = std::memcmp (&pending, &cur, sizeof (ReverbParams)) != 0;
    cur = pending;
    cur.algorithm = algoIndex;
    if (paramsChanged || coefDirty) updateCoefficients();

    predelaySm.setTarget (clampf (cur.predelayMs, 0.0f, kMaxPredelayMs));
    sizeSm.setTarget (clampf (cur.size, 0.0f, 1.0f));
    onsetSm.setTarget (clampf (cur.attack + cfg->bloom * 0.45f * (1.0f - cur.attack), 0.0f, 1.0f));

    // 1.12: compensates the broadband RT loss of the voicing filters so Decay ~= measured RT60
    freezeSm.setTarget (cur.freeze ? 1.0f : 0.0f);
    envRel = 1.0f - std::exp (-1.0f / (std::max (5.0f, cur.duckRelMs) * 0.001f * fsf));
    const int gateSamples = (int) (cur.gateMs * 0.001f * fsf);
    const bool gateOn = cur.gateMs >= 1.0f;
    float duckAcc = 0.0f;

    const float rt = std::max (0.05f, cur.decaySec * cfg->decayScale * 1.12f);
    const float hfMul = dbToGain (cur.highShelfDb);
    const float sizeMin = cfg->sizeMinScale;
    const float switchStep = 1.0f / (0.03f * fsf);
    const float drive = cfg->loopDrive;
    const bool  doDamp = cur.hfDamp > 0.001f;
    const bool  doColorLP = (cfg->inherentDampHz > 0.0f) || (cur.color != (int) ColorMode::Now);
    const bool  doBW = cur.color != (int) ColorMode::Now;
    const bool  doBright = std::abs (cfg->outBrightDb) > 0.01f;
    const float injGain = 1.0f / std::sqrt ((float) std::max (1, numLines / 2));
    const float outNorm = 1.4f / std::sqrt ((float) numLines);
    const float erMix = cfg->erLevel * cur.erLevel;
    const float erToTank = cfg->erToTank;

    if (cfg->nonlin && std::abs (nlShapeKey - cur.attack) > 0.002f) buildNonlinTaps();
    const float nlLenSec = clampf (cur.decaySec * 0.45f * (0.6f + 0.8f * cur.size), 0.04f, kMaxNonlinSec);
    nlLenSm.setTarget (nlLenSec * fsf);
    if (nlLenSm.cur <= 1.0f) nlLenSm.reset (nlLenSec * fsf);

    // per-block decay gains from the size at block start (size is slow-smoothed)
    {
        const float s = sizeMin + (1.0f - sizeMin) * sizeSm.cur;
        for (int i = 0; i < numLines; ++i)
        {
            float L = baseLen[i] * s;
            if (cfg->loopAllpass) L += loopApLen[i];
            gMid[i]  = std::pow (10.0f, -3.0f * L / (rt * fsf));
            gLow[i]  = std::pow (10.0f, -3.0f * L / (rt * cur.bassMult * fsf));
            gHigh[i] = std::pow (10.0f, -3.0f * L / (std::max (0.02f, rt * hfMul) * fsf));
        }
    }

    float energy = 0.0f;
    float fb[kMaxLines];
    float o[kMaxLines];

    for (int s = 0; s < n; ++s)
    {
        // ---------------- input conditioning
        const float pdSamples = std::max (1.0f, predelaySm.next() * 0.001f * fsf);
        const float sz = sizeSm.next();
        const float sizeScale = sizeMin + (1.0f - sizeMin) * sz;
        const float attSm = onsetSm.next();
        const float att = cfg->nonlin ? 0.0f : attSm;   // Nonlin uses Attack as its gate envelope

        const float fz = freezeSm.next();
        // input envelope for ducking / auto gate
        {
            const float e = std::max (std::abs (inL[s]), std::abs (inR[s]));
            env += (e > env ? envAtt : envRel) * (e - env);
            gateEnv += (e > gateEnv ? envAtt : gateEnvRel) * (e - gateEnv);
        }
        float x[2] = { inL[s] * (1.0f - fz), inR[s] * (1.0f - fz) };
        float d[2];
        float erOut[2] = { 0.0f, 0.0f };

        for (int c = 0; c < 2; ++c)
        {
            predelay[c].push (x[c]);
            float v = predelay[c].readLinear (pdSamples + 1.0f);
            v = inLowCut[c].hp (v);
            v = inHighCut[c].lp (v);
            if (doBW) { v = bwIn2[c].lp (bwIn1[c].lp (v)); v = colorQuantise (v); }
            erLine[c].push (v);

            // early reflections
            if (erCount > 0)
            {
                const float erScale = cfg->erMaxMs * sizeScale * 0.001f * fsf;
                float acc = 0.0f;
                for (int k = 0; k < erCount; ++k)
                    acc += erGain[c][k] * erLine[c].readLinear (1.0f + erTime[c][k] * erScale);
                erOut[c] = acc;
            }

            // attack / onset: crossfade direct injection with a rising multitap swell
            float tankIn = v;
            if (att > 0.001f)
            {
                const float span = att * (20.0f + 300.0f * sizeScale) * 0.001f * fsf;
                float acc = 0.0f;
                for (int k = 0; k < kOnsetTaps; ++k)
                    acc += onsetGain[k] * erLine[c].readLinear (1.0f + onsetTime[k] * std::min (span, kMaxOnsetMs * 0.001f * fsf));
                tankIn = (1.0f - att) * v + att * acc * onsetNorm;
            }
            tankIn += erToTank * erOut[c] * 0.5f;

            // input diffusion
            const float apScale = 0.5f + 0.5f * sizeScale;
            const float apMod = cfg->modInputDiff ? inApMod[c].nextSlow() * cur.modDepth * 0.0004f * fsf : 0.0f;
            for (int k = 0; k < cfg->inDiffStages; ++k)
            {
                const float len = inApBase[k] * apScale * (c ? 1.07f : 1.0f) + (k == 0 ? apMod : 0.0f);
                tankIn = inAp[c][k].processMod (tankIn, std::max (1.0f, len));
            }
            d[c] = tankIn;
        }

        float tank[2] = { 0.0f, 0.0f };

        if (! cfg->nonlin)
        {
            // ---------------- FDN tank
            for (int i = 0; i < numLines; ++i)
            {
                float dl = baseLen[i] * sizeScale + modDepthSamples * lfo[i].nextSlow() * (1.0f - fz);
                if (fz > 0.0f) dl += (std::round (dl) - dl) * fz;      // integer reads when frozen = lossless
                dl = std::max (dl, 3.0f);
                o[i] = useCubic ? line[i].readCubic (dl) : line[i].readLinear (dl);
            }
            for (int i = 0; i < numLines; ++i)
            {
                float v = o[i];
                if (cfg->loopAllpass) v = loopAp[i].process (v);
                const float vRaw = v;
                const float low  = xoverLP[i].process (v);
                const float rest = v - low;
                const float mid  = highLP[i].process (rest);
                const float hi   = rest - mid;
                v = gLow[i] * low + gMid[i] * mid + gHigh[i] * hi;
                if (doDamp)    v = dampLP[i].process (v);
                if (doColorLP) v = colorLP[i].process (v);
                if (drive > 0.0f)
                {
                    const float k = 1.0f + 2.5f * drive;
                    v = fastTanh (v * k) / k;
                }
                fb[i] = fz > 0.0f ? v + (vRaw - v) * fz : v;   // freeze: unity, unfiltered loop
            }
            hadamard (fb, numLines);
            for (int i = 0; i < numLines; ++i)
            {
                const float inj = inSign[i] * injGain * ((i & 1) ? d[1] : d[0]) * (1.0f - fz);
                line[i].push (2.0f * safetyClip (0.5f * (fb[i] + inj)));
                tank[0] += outSignL[i] * o[i];
                tank[1] += outSignR[i] * o[i];
            }
            tank[0] *= outNorm; tank[1] *= outNorm;

            if (! cfg->loopAllpass && cur.lateDiff > 0.001f)
                for (int c = 0; c < 2; ++c)
                    tank[c] = outAp[c][1].process (outAp[c][0].process (tank[c]));

            const float sp = cfg->stereoSpread;
            const float l = tank[0], r = tank[1];
            tank[0] = l; tank[1] = sp * r + (1.0f - sp) * l;
        }
        else
        {
            // ---------------- Nonlin: enveloped multitap gate / reverse
            const float lenS = nlLenSm.next();
            const float wob = 1.0f + 0.004f * cur.modDepth * fastSin01 (lfo[0].phase += cur.modRate / fsf);
            if (lfo[0].phase >= 1.0f) lfo[0].phase -= 1.0f;
            for (int c = 0; c < 2; ++c)
            {
                nlLine[c].push (d[c]);
                float acc = 0.0f;
                for (int k = 0; k < kNonlinTaps; ++k)
                    acc += nlGain[c][k] * nlLine[c].readLinear (1.0f + nlTime[c][k] * lenS * wob);
                for (int k = 0; k < 3; ++k) acc = nlAp[c][k].process (acc);
                tank[c] = acc;
            }
        }

        // ---------------- output voicing
        float w[2];
        for (int c = 0; c < 2; ++c)
        {
            float v = cfg->tankLevel * tank[c] + erMix * erOut[c];
            if (doBW)     v = bwOut2[c].lp (bwOut1[c].lp (v));
            if (doBright) v = brightShelf[c].process (v);
            w[c] = v * outGain;
        }

        // width (M/S)
        // colour EQ (stereo / mid / side)
        auto eqCh = [this] (int c, float v)
        {
            v = eqLo[c].process (v); v = eqMid[c].process (v); v = eqHi[c].process (v);
            return std::abs (cur.eqTilt) > 0.01f ? eqTiltS[c].process (v) : v;
        };
        float m = 0.5f * (w[0] + w[1]);
        float sraw = 0.5f * (w[0] - w[1]);
        if (cur.eqMode == 0)      { const float l = eqCh (0, w[0]), r = eqCh (1, w[1]); m = 0.5f * (l + r); sraw = 0.5f * (l - r); }
        else if (cur.eqMode == 1) m = eqCh (0, m);
        else                      sraw = eqCh (1, sraw);

        // algorithm switch fade
        if (switchState == 1)
        {
            switchGain -= switchStep;
            if (switchGain <= 0.0f)
            {
                switchGain = 0.0f;
                applyAlgorithm (requestedAlgo);
                switchState = 0;
            }
        }
        else if (switchGain < 1.0f)
            switchGain = std::min (1.0f, switchGain + switchStep);

        // ducking + auto gate (gate stays open while frozen)
        const float duckG = cur.duck > 0.0f ? 1.0f / (1.0f + cur.duck * 8.0f * env) : 1.0f;
        if (gateOn && fz < 0.5f)
        {
            if (gateEnv > 0.0032f) gateHold = gateSamples; else if (gateHold > 0) --gateHold;
            const float tg = gateHold > 0 ? 1.0f : 0.0f;
            gateGain += (tg > gateGain ? gateOpen : gateClose) * (tg - gateGain);
        }
        else gateGain += gateOpen * (1.0f - gateGain);
        duckAcc += duckG;
        const float outG = switchGain * duckG * gateGain;

        float ol, orr;
        stereo.process (m, sraw, cur.width, cur.wide, cur.pan, ol, orr);
        const float dg = 1.0f + 0.5f * cur.distance;   // a distant source = relatively more room
        wetL[s] = ol * outG * dg;
        wetR[s] = orr * outG * dg;
        energy += wetL[s] * wetL[s] + wetR[s] * wetR[s];
    }

    tailLevel = std::sqrt (energy / (float) std::max (1, 2 * n));
    duckGainOut = duckAcc / (float) std::max (1, n);
}

} // namespace udv
