// UDIVLAIZER — delay / echo engine implementation.
#include "DelayEngine.h"

namespace udv
{
namespace
{
    constexpr float kDiffBaseMs[4] = { 4.77f, 3.59f, 12.73f, 9.31f };
    constexpr float kMaxDiffMs = 13.0f * 3.0f + 2.0f;
    constexpr float kMaxPitchWinMs = 1000.0f;
    constexpr float kCrossfadeMs = 45.0f;
}

namespace
{
    bool isPrime (int n) noexcept
    {
        if (n < 2) return false;
        if (n < 4) return true;
        if (n % 2 == 0 || n % 3 == 0) return false;
        for (int i = 5; i * i <= n; i += 6)
            if (n % i == 0 || n % (i + 2) == 0) return false;
        return true;
    }

    /** Shape curve for Rhythm heads: -1 fade-out, 0 flat, +1 swell. */
    float shapeGain (float u, float shape) noexcept
    {
        if (shape < 0.0f) return std::pow (1.0f - 0.92f * u, -shape * 2.5f);
        if (shape > 0.0f) return std::pow (0.08f + 0.92f * u, shape * 2.5f);
        return 1.0f;
    }

    void accentGains (float acc, float& a, float& b) noexcept
    {
        acc = clampf (acc, -1.0f, 1.0f);
        a = acc > 0.0f ? 1.0f - 0.9f * acc : 1.0f;    // odd echoes (1st, 3rd ...)
        b = acc < 0.0f ? 1.0f + 0.9f * acc : 1.0f;    // even echoes
    }
}

int computeEchoTimeline (const DelayParams& p, float* timesMs, float* levels, int maxEchoes)
{
    const float fb = clampf (p.feedback, 0.0f, 0.97f);
    const float t = clampf (p.timeMs * (1.0f + 0.1f * clampf (p.feel, -1.0f, 1.0f)), 1.0f, DelayEngine::kMaxDelayMs);
    int n = 0;
    if (p.style == (int) DelayStyle::Rhythm)
    {
        const auto& pat = kRhythmPatterns[std::min (std::max (p.rhythmPattern, 0), kNumRhythmPatterns - 1)];
        const int cnt = std::min (std::max (p.repeats, 1), pat.count);
        const float step = std::min (t, (DelayEngine::kMaxDelayMs - 20.0f) / kRhythmLoopSteps);
        float g = 1.0f;
        for (int rep = 0; rep < 8 && n < maxEchoes; ++rep, g *= fb)
            for (int k = 0; k < cnt && n < maxEchoes; ++k)
            {
                timesMs[n] = (pat.pos[k] + (float) rep * kRhythmLoopSteps) * step;
                levels[n++] = g * shapeGain (cnt > 1 ? (float) k / (float) (cnt - 1) : 0.0f, p.shape);
            }
        return n;
    }
    if (p.style == (int) DelayStyle::Quad)
    {
        float g = 1.0f;
        for (int rep = 0; rep < 6 && n < maxEchoes; ++rep, g *= fb)
            for (int k = 0; k < 4 && n < maxEchoes; ++k)
                if (p.tapOn[k]) { timesMs[n] = t * p.tapRatio[k] * (float) (rep + 1); levels[n++] = g * p.tapLevel[k]; }
        std::sort (timesMs, timesMs + n);   // levels only approximate after sort (visual use)
        return n;
    }
    const float gr = styleHasGroove (p.style) ? 0.5f * clampf (p.groove, 0.0f, 1.0f) : 0.0f;
    float a, b; accentGains (p.accent, a, b);
    float acc = 0.0f, g = 1.0f;
    const bool pingPong = p.style == (int) DelayStyle::PingPong;
    for (int k = 1; k <= maxEchoes; ++k)
    {
        acc += (k % 2 == 1) ? t * (1.0f + gr) : t * (1.0f - gr);
        timesMs[n] = acc;
        levels[n++] = g * ((k % 2 == 1) ? a : b);
        if (! pingPong || k % 2 == 0) g *= pingPong ? fb * fb : fb;   // ping-pong: equal pairs L / R
    }
    return n;
}

int DelayEngine::linesForStyle (int style) const noexcept
{
    switch ((DelayStyle) style)
    {
        case DelayStyle::Single:   return 2;   // cross-coupled pair (groove)
        case DelayStyle::PingPong: return 2;
        case DelayStyle::Rhythm:   return 3;   // 0 = buffer + loop chain, 1/2 = L/R output chains
        default:                   return 4;   // Dual / Ratio: two pairs, Quad: four heads
    }
}

void DelayEngine::prepare (double sampleRate, int)
{
    sleeping = false; quietSamples = 0;
    hissRel = std::exp (-1.0f / (0.8f * (float) sampleRate));   // ~0.8 s follower release
    sleepHoldSamples = (int) ((kMaxDelayMs + 60.0f + 250.0f) * 0.001f * (float) sampleRate);
    fs = sampleRate; fsf = (float) sampleRate;
    const int maxLine = (int) ((kMaxDelayMs + 60.0f) * 0.001f * fsf);
    for (int i = 0; i < kLines; ++i)
    {
        auto& L = lines[i];
        L.buf.allocate (maxLine);
        for (auto& ap : L.ap) ap.allocate ((int) (kMaxDiffMs * 0.001f * fsf));
        for (auto& p : L.ps)  p.allocate ((int) (kMaxPitchWinMs * 0.001f * fsf));
        L.wow.setup (ModSource::Sine, 1000u + (uint32_t) i * 17u, 0.23f * (float) i);
        L.flut.setup (ModSource::Sine, 2000u + (uint32_t) i * 31u, 0.41f * (float) i);
        L.drift.setup (ModSource::Random, 3000u + (uint32_t) i * 13u, 0.0f);
        L.detuneSign = (i % 2 == 0) ? 1.0f : -1.0f;
    }
    haas.allocate ((int) (0.035f * fsf));
    stereo.prepare (fsf);
    fbSm.prepare (fs, 30.0f);
    rhyStepSm.prepare (fs, 90.0f);
    freezeSm.prepare (fs, 60.0f);
    driveSm.prepare (fs, 30.0f);
    noise.seed (0xDEC0DE);
    cur = pending;
    curStyle = reqStyle = cur.style;
    curMode = reqMode = cur.mode;
    activeLines = linesForStyle (curStyle);
    reset();
}

void DelayEngine::reset()
{
    sleeping = false; quietSamples = 0;
    for (auto& L : lines)
    {
        L.buf.clear();
        for (auto& ap : L.ap) ap.clear();
        for (auto& p : L.ps) p.clear();
        L.lowCut.reset(); L.highCut.reset(); L.hf1.reset(); L.hf2.reset(); L.bump.reset();
        L.sat.reset(); L.satPrimed = false; L.clip.reset(); L.dc.reset(); L.dc.prepare (fsf); L.hissEnv = 0.0f;
        L.fading = false; L.xf = 0.0f; L.hold = 0.0f; L.holdCount = 0;
    }
    haas.clear();
    stereo.clear();
    clarityBand[0].reset(); clarityBand[1].reset();
    env = 0.0f;
    fbSm.reset (clampf (pending.feedback, 0.0f, 1.2f));
    driveSm.reset (pending.drive);
    cur = pending;
    mode = &kDelayModes[std::min (std::max (cur.mode, 0), kNumDelayModes - 1)];
    updateCoefficients();
    for (int i = 0; i < kLines; ++i)
    {
        auto& L = lines[i];
        L.glide.prepare (fs, std::max (1.0f, mode->glideMs));
        L.glide.reset (lineTargetSamples[i]);
        L.curT = L.nextT = lineTargetSamples[i];
    }
    rhyStepSm.reset (rhyStepSamples);
    freezeSm.reset (pending.freeze ? 1.0f : 0.0f);
    for (auto& v : primeIn) v = 0;
    for (auto& v : primeOut) v = 0;
    switchGain = 1.0f; switchState = 0;
    echoLevel = 0.0f;
}

//==============================================================================
void DelayEngine::updateCoefficients() noexcept
{
    mode = &kDelayModes[std::min (std::max (curMode, 0), kNumDelayModes - 1)];
    activeLines = linesForStyle (curStyle);

    const float t = clampf (cur.timeMs * (1.0f + 0.1f * clampf (cur.feel, -1.0f, 1.0f)), 1.0f, kMaxDelayMs);
    const float g = styleHasGroove (curStyle) ? 0.5f * clampf (cur.groove, 0.0f, 1.0f) : 0.0f;
    accentGains (cur.accent, accA, accB);
    float times[kLines] = { t, t, t, t };
    switch ((DelayStyle) curStyle)
    {
        case DelayStyle::Single:
            times[0] = t * (1.0f + g); times[1] = t * (1.0f - g);
            break;
        case DelayStyle::PingPong:
            times[0] = t * (1.0f + g); times[1] = t * (1.0f - g) * (1.0f + 0.5f * cur.spread);
            break;
        case DelayStyle::Dual:
        case DelayStyle::Ratio:
        {
            const float tl = t;
            const float tr = curStyle == (int) DelayStyle::Dual ? t * (1.0f + 0.5f * cur.spread)
                                                                : t * cur.ratio * (1.0f + 0.25f * cur.spread);
            times[0] = tl * (1.0f + g); times[2] = tl * (1.0f - g);   // left pair
            times[1] = tr * (1.0f + g); times[3] = tr * (1.0f - g);   // right pair
            break;
        }
        case DelayStyle::Quad:
            for (int i = 0; i < kLines; ++i) times[i] = t * cur.tapRatio[i] * (1.0f + 0.08f * cur.spread * (i % 2 ? 1.0f : -1.0f));
            break;
        case DelayStyle::Rhythm:
        {
            const float step = std::min (t, (kMaxDelayMs - 20.0f) / kRhythmLoopSteps);
            rhyStepSamples = step * 0.001f * fsf;
            times[0] = step * kRhythmLoopSteps;
            times[1] = times[2] = times[3] = step;
            const auto& pat = kRhythmPatterns[std::min (std::max (cur.rhythmPattern, 0), kNumRhythmPatterns - 1)];
            rhyCount = std::min (std::max (cur.repeats, 1), pat.count);
            for (int k = 0; k < rhyCount; ++k)
            {
                const float gk = 0.8f * shapeGain (rhyCount > 1 ? (float) k / (float) (rhyCount - 1) : 0.0f, cur.shape);
                const float pan = (k % 2 == 0 ? -0.55f : 0.55f) * (0.4f + 0.6f * std::abs (cur.spread));
                const float a = (pan + 1.0f) * 0.25f * kPi;
                rhyPos[k] = pat.pos[k];
                rhyGL[k] = gk * std::cos (a) * 1.41421f;
                rhyGR[k] = gk * std::sin (a) * 1.41421f;
            }
            break;
        }
        default: break;
    }

    // ---------- pitch
    const PitchType pt = mode->pitch;
    const float det = cur.detuneCents + (pt == PitchType::Ghost ? 4.0f : 0.0f);
    doPitch = pt == PitchType::Reverse || pt == PitchType::Ghost
           || (pt == PitchType::Forward && (std::abs (cur.pitchSemis) > 0.001f || cur.detuneCents > 0.01f));
    const float grainMs = (pt == PitchType::Ghost ? 70.0f : 35.0f) + 80.0f * (1.0f - cur.era);

    for (int i = 0; i < kLines; ++i)
    {
        times[i] = clampf (times[i], 1.0f, kMaxDelayMs);
        float comp = 0.0f;
        auto& L = lines[i];
        if (doPitch)
        {
            const float winMs = pt == PitchType::Reverse ? clampf (times[i], 30.0f, kMaxPitchWinMs) : grainMs;
            L.psWin = winMs * 0.001f * fsf;
            for (auto& p : L.ps) p.setWindow (L.psWin);
            comp = 0.5f * winMs;
            const float sgn = L.detuneSign;
            ratioA[i] = std::pow (2.0f, (cur.pitchSemis + sgn * det * 0.01f) / 12.0f);
            ratioB[i] = std::pow (2.0f, (cur.pitchSemis - sgn * det * 0.01f) / 12.0f);
            if (pt == PitchType::Reverse) { ratioA[i] = -ratioA[i]; ratioB[i] = -ratioB[i]; }
            L.ps[0].setRatio (ratioA[i]);
            L.ps[1].setRatio (ratioB[i]);
        }
        lineTimeMs[i] = times[i];
        lineTargetSamples[i] = std::max (2.0f, std::round ((std::max (1.0f, times[i] - comp)) * 0.001f * fsf));   // integer -> exact loops
    }

    // ---------- Prime Numbers: distinct prime sample lengths -> repeats never fall in phase
    if (cur.prime && curStyle != (int) DelayStyle::Rhythm)
    {
        int used[kLines] = { 0, 0, 0, 0 };
        for (int i = 0; i < activeLines; ++i)
        {
            const int nIn = (int) std::lround (lineTargetSamples[i]);
            int p = primeOut[i];
            if (nIn != primeIn[i] || p == 0)
            {
                p = std::max (2, nIn);
                for (;;)
                {
                    bool clash = false;
                    for (int j = 0; j < i; ++j) clash |= (used[j] == p);
                    if (isPrime (p) && ! clash) break;
                    ++p;
                }
                primeIn[i] = nIn; primeOut[i] = p;
            }
            for (int j = 0; j < i; ++j)
                if (used[j] == p) { p = primeOut[i] = p + 2; while (! isPrime (p)) ++p; primeOut[i] = p; }
            used[i] = p;
            lineTargetSamples[i] = (float) p;
        }
    }

    // ---------- modulation
    const float age = cur.age;
    const float msToS = 0.001f * fsf;
    wowDepth   = (cur.wow * cur.wow * 4.0f + mode->wow * (0.3f + age) * 1.2f) * msToS;
    flutDepth  = (cur.flutter * cur.flutter * 0.30f + mode->flutter * (0.3f + age) * 0.10f) * msToS;
    driftDepth = mode->drift * (0.3f + age) * 2.0f * msToS;
    for (int i = 0; i < kLines; ++i)
    {
        lines[i].wow.setRate (0.45f * (1.0f + 0.13f * (float) i) * (0.8f + 0.4f * cur.wow), fsf);
        lines[i].flut.setRate (6.5f * (1.0f + 0.07f * (float) i), fsf);
        lines[i].drift.setRate (0.15f + 0.05f * (float) i, fsf);
    }

    // ---------- tone
    const float era = cur.era;
    float base = mode->hfBaseHz;
    if (mode->sat == SatType::Tape || mode->sat == SatType::Tube || mode->sat == SatType::Clean)
        base *= 0.65f + 0.35f * era;                       // older formulation / circuitry = darker
    const float stagesMul = 0.55f + 1.1f * era;            // BBD: 1024 .. 4096 stage chips
    for (int i = 0; i < kLines; ++i)
    {
        auto& L = lines[i];
        float fc = base;
        if (mode->bbdBandwidth) fc *= stagesMul * clampf (std::sqrt (300.0f / lineTimeMs[i]), 0.35f, 2.2f);
        fc *= std::pow (2.0f, -age * mode->hfAgeOctaves);
        fc = clampf (fc, 700.0f, 0.45f * fsf);
        L.hf1.setCutoff (fc, fsf);
        L.hf2.setCutoff (fc * 1.3f, fsf);
        float lc = mode->lofi ? std::max (cur.lowCut, 250.0f + 200.0f * age) : cur.lowCut;
        lc = std::max (lc, mode->minLowCutHz);
        L.lowCut.set (lc, 0.707f, fsf);
        L.highCut.set (cur.highCut, 0.707f, fsf);
        L.bump.lp.setCutoff (110.0f, fsf);
        L.bump.gainLow = dbToGain (mode->headBumpDb * (1.2f - 0.4f * era));
        L.bump.gainHigh = 1.0f;
        L.glide.prepare (fs, std::max (1.0f, mode->glideMs));
    }

    bias = (mode->sat == SatType::Tape || mode->sat == SatType::Tube) ? (1.0f - era) * 0.3f * mode->satAmount : 0.0f;
    noiseAmp = mode->noise * age * 0.0006f;

    bitSteps = 0.0f; decim = 1;
    if (curMode == (int) DelayMode::Digital)
    {
        const float bits = 10.0f + era * 14.0f;
        bitSteps = bits >= 23.5f ? 0.0f : std::pow (2.0f, bits - 1.0f);
        decim = 1 + (int) (age * 3.0f);
    }
    else if (mode->lofi)
    {
        bitSteps = std::pow (2.0f, 4.0f + era * 8.0f - 1.0f);
        decim = 1 + (int) (age * 15.0f);
    }

    // ---------- diffusion
    diffMix = std::max (cur.diffAmount, mode->diffusionFloor);
    const float apScale = 0.3f + 2.7f * cur.diffSize;
    for (auto& L : lines)
        for (int k = 0; k < 4; ++k)
        {
            L.ap[k].delay = std::max (2.0f, kDiffBaseMs[k] * apScale * msToS * (L.detuneSign > 0 ? 1.0f : 1.09f));
            L.ap[k].g = 0.35f + 0.35f * diffMix;
        }

    // ---------- ducking / clarity
    envAtt = 1.0f - std::exp (-1.0f / (0.003f * fsf));
    envRel = 1.0f - std::exp (-1.0f / (std::max (5.0f, cur.duckRelMs) * 0.001f * fsf));
    duckDepth = mode->duck ? cur.duck : 0.0f;
    clarityDepth = mode->clarity ? cur.duck : 0.0f;
    if (mode->clarity) duckDepth *= 0.35f;
    for (auto& b : clarityBand) b.set (250.0f * std::pow (2.0f, era * 2.3f), 0.8f, fsf);

    // ---------- quad taps (constant-power pan)
    for (int i = 0; i < kLines; ++i)
    {
        const float a = (clampf (cur.tapPan[i], -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
        const float lvl = cur.tapOn[i] ? cur.tapLevel[i] : 0.0f;
        tapGL[i] = lvl * std::cos (a);
        tapGR[i] = lvl * std::sin (a);
    }
}

//==============================================================================
float DelayEngine::readLine (Line& L, int, float target) noexcept
{
    const float mod = (wowDepth * L.wow.nextSlow() + flutDepth * L.flut.nextSlow() + driftDepth * L.drift.nextSlow()) * modScale;
    const float maxD = (float) L.buf.capacity() - 4.0f;
    auto rd = [&] (float d) noexcept
    {
        d = clampf (d, 2.0f, maxD);
        return mode->cubic ? L.buf.readCubic (d) : L.buf.readLinear (d);
    };

    if (mode->glide)
    {
        L.glide.setTarget (target);
        return rd (L.glide.next() + mod);
    }

    if (! L.fading && std::abs (target - L.curT) > 0.5f)
    {
        L.nextT = target; L.fading = true; L.xf = 0.0f;
    }
    const float a = rd (L.curT + mod);
    if (! L.fading) return a;
    const float b = rd (L.nextT + mod);
    const float y = a + (b - a) * L.xf;
    L.xf += 1.0f / (kCrossfadeMs * 0.001f * fsf);
    if (L.xf >= 1.0f) { L.curT = L.nextT; L.fading = false; }
    return y;
}

float DelayEngine::saturate (Line& L, float x) noexcept
{
    const float pre = 1.0f + std::max (driveSm.cur, mode->satFloor) * 7.0f * mode->satAmount;
    switch (mode->sat)
    {
        case SatType::Tape:
        case SatType::Tube:
        {
            if (! L.satPrimed) { L.sat.x1 = bias; L.sat.F1 = ADAATanh::logCosh (bias); L.satPrimed = true; }
            const float y = L.sat.process (pre * x + bias) - fastTanh (bias);
            return y / pre;
        }
        case SatType::BBD:
        {
            // compander: soft expansion of small signals + soft clip
            const float y = L.sat.process (pre * x * (1.0f + 0.15f * std::abs (x)));
            return y / pre;
        }
        case SatType::Hard:
            return L.clip.process (pre * x) / pre;
        case SatType::Clean:
        default:
            return driveSm.cur > 0.001f ? L.sat.process (pre * x) / pre : x;
    }
}

float DelayEngine::characterChain (Line& L, int, float x) noexcept
{
    if (diffMix > 0.001f)
    {
        float a = x;
        for (auto& ap : L.ap) a = ap.process (a);
        x = (1.0f - diffMix) * x + diffMix * a;
    }

    if (doPitch)
    {
        if (mode->pitch == PitchType::Forward && cur.detuneCents <= 0.01f)
            x = L.ps[0].process (x);
        else
            x = 0.5f * (L.ps[0].process (x) + L.ps[1].process (x));
    }

    if (noiseAmp > 0.0f)
    {
        // hiss follows the echoes (full level above ~-60 dBFS, fading below) instead of hissing
        // forever on silence: authentic while playing, and lets an idle engine go to sleep
        L.hissEnv = std::max (std::abs (x), L.hissEnv * hissRel);
        x += noiseAmp * std::min (1.0f, L.hissEnv * 1000.0f) * noise.bi();
    }

    x = L.lowCut.hp (x);
    x = L.highCut.lp (x);
    x = L.hf2.process (L.hf1.process (x));
    if (mode->headBumpDb != 0.0f) x = L.bump.process (x);

    x = saturate (L, x);

    if (decim > 1)
    {
        if (--L.holdCount <= 0) { L.hold = x; L.holdCount = decim; }
        x = L.hold;
    }
    if (bitSteps > 0.0f) x = std::round (x * bitSteps) / bitSteps;

    return L.dc.process (x);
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

void DelayEngine::process (const float* inL, const float* inR, float* wetL, float* wetR, int n) noexcept
{
    const bool inSilent = blockPeak (inL, inR, n) < kInSilence;
    const bool canSleep = ! pending.freeze && ! cur.freeze && switchState == 0;
    if (sleeping && inSilent && canSleep)
    {
        std::fill (wetL, wetL + n, 0.0f); std::fill (wetR, wetR + n, 0.0f);
        cur = pending;
        
        return;
    }
    if (sleeping) { sleeping = false; quietSamples = 0; }
    writePeak = 0.0f;
    processAwake (inL, inR, wetL, wetR, n);
    const bool outSilent = blockPeak (wetL, wetR, n) < kOutSilence && writePeak < kOutSilence;
    if (inSilent && outSilent && canSleep) quietSamples += n; else quietSamples = 0;
    if (quietSamples > sleepHoldSamples) sleeping = true;   // whole line < -130 dB: no clear needed
}

void DelayEngine::processAwake (const float* inL, const float* inR, float* wetL, float* wetR, int n) noexcept
{
    reqStyle = std::min (std::max (pending.style, 0), (int) DelayStyle::NumStyles - 1);
    reqMode  = std::min (std::max (pending.mode, 0), kNumDelayModes - 1);
    if ((reqStyle != curStyle || reqMode != curMode) && switchState == 0) switchState = 1;

    cur = pending;
    updateCoefficients();
    fbSm.setTarget (clampf (cur.feedback, 0.0f, 1.2f));
    driveSm.setTarget (clampf (cur.drive, 0.0f, 1.0f));
    driveSm.advance (n);
    rhyStepSm.setTarget (rhyStepSamples);
    freezeSm.setTarget (cur.freeze ? 1.0f : 0.0f);

    const float switchStep = 1.0f / (0.015f * fsf);
    const int style = curStyle;
    const float c = clampf (cur.crossfeed, 0.0f, 1.0f);
    const float haasSamples = std::abs (cur.spread) * 0.025f * fsf + 1.0f;
    float energy = 0.0f;

    for (int s = 0; s < n; ++s)
    {
        const float xl = inL[s], xr = inR[s];

        // input envelope for ducking / clarity
        const float e = std::max (std::abs (xl), std::abs (xr));
        env += (e > env ? envAtt : envRel) * (e - env);

        const float fbk = fbSm.next();
        const float fz = freezeSm.next();
        modScale = 1.0f - fz;
        float outL = 0.0f, outR = 0.0f;

        if (style == (int) DelayStyle::Rhythm)
        {
            // ---- Rhythm Echo: up to 16 heads on one tape loop, the whole bar repeats via feedback
            auto& L0 = lines[0];
            const float step = rhyStepSm.next();
            const float mod = (wowDepth * L0.wow.nextSlow() + flutDepth * L0.flut.nextSlow() + driftDepth * L0.drift.nextSlow()) * modScale;
            const float maxD = (float) L0.buf.capacity() - 4.0f;
            float rawL = 0.0f, rawR = 0.0f;
            for (int k = 0; k < rhyCount; ++k)
            {
                const float tap = L0.buf.readLinear (clampf (rhyPos[k] * step + mod, 2.0f, maxD));
                rawL += rhyGL[k] * tap; rawR += rhyGR[k] * tap;
            }
            const float loop = L0.buf.readLinear (clampf (kRhythmLoopSteps * step + mod, 2.0f, maxD));
            const float yl = characterChain (L0, 0, loop);
            outL = characterChain (lines[1], 1, rawL);
            outR = characterChain (lines[2], 2, rawR);
            const float v = 0.5f * (xl + xr) * (1.0f - fz) + fbk * yl + (loop - fbk * yl) * fz;
            L0.buf.push (1.6f * safetyClip (v * (1.0f / 1.6f)));
            writePeak = std::max (writePeak, std::abs (v));
        }
        else
        {
            // ---- read & colour every active line
            float y[kLines] = { 0.0f, 0.0f, 0.0f, 0.0f };
            float raw[kLines] = { 0.0f, 0.0f, 0.0f, 0.0f };
            for (int i = 0; i < activeLines; ++i)
            {
                raw[i] = readLine (lines[i], i, lineTargetSamples[i]);
                y[i] = characterChain (lines[i], i, raw[i]);
            }

            // ---- feedback routing + line inputs
            float in[kLines] = { 0.0f, 0.0f, 0.0f, 0.0f };
            float f[kLines]  = { 0.0f, 0.0f, 0.0f, 0.0f };

            switch ((DelayStyle) style)
            {
                case DelayStyle::Single:
                {
                    // cross-coupled pair: A (odd echoes, t*(1+groove)) <-> B (even echoes, t*(1-groove))
                    in[0] = 0.5f * (xl + xr);
                    f[0] = y[1]; f[1] = y[0];
                    const float mono = accA * y[0] + accB * y[1];
                    haas.push (mono);
                    outL = cur.spread < 0.0f ? haas.readLinear (haasSamples) : mono;
                    outR = cur.spread > 0.0f ? haas.readLinear (haasSamples) : mono;
                    break;
                }
                case DelayStyle::Dual:
                case DelayStyle::Ratio:
                    // left pair (0,2), right pair (1,3); crossfeed mixes the pairs
                    in[0] = xl; in[1] = xr;
                    f[0] = (1.0f - c) * y[2] + c * y[3];
                    f[2] = (1.0f - c) * y[0] + c * y[1];
                    f[1] = (1.0f - c) * y[3] + c * y[2];
                    f[3] = (1.0f - c) * y[1] + c * y[0];
                    outL = accA * y[0] + accB * y[2];
                    outR = accA * y[1] + accB * y[3];
                    break;
                case DelayStyle::PingPong:
                    // balanced ping-pong: the right line takes the left echo at unity (the two echoes of a
                    // bounce are equally loud), the full round trip costs feedback^2 -> same decay per second
                    // as before, but both ears get the same energy (was ~9 dB louder on the left).
                    in[0] = 0.5f * (xl + xr);
                    f[0] = fbk * (1.0f - c) * y[1] + c * y[0];
                    f[1] = (1.0f - c) * y[0] + c * fbk * y[1];   // applied without the feedback gain below
                    outL = accA * y[0]; outR = accB * y[1];
                    break;
                case DelayStyle::Quad:
                default:
                {
                    float v[kLines], h[kLines];
                    for (int i = 0; i < kLines; ++i)
                    {
                        const bool on = cur.tapOn[i];
                        v[i] = on ? y[i] : 0.0f;
                        h[i] = v[i];
                        in[i] = on ? ((i & 1) ? xr : xl) : 0.0f;
                    }
                    hadamard (h, kLines);
                    const float cq = 0.35f + 0.65f * c;
                    for (int i = 0; i < kLines; ++i)
                    {
                        f[i] = cur.tapOn[i] ? (1.0f - cq) * v[i] + cq * h[i] : 0.0f;
                        outL += tapGL[i] * v[i];
                        outR += tapGR[i] * v[i];
                    }
                    outL *= 0.75f; outR *= 0.75f;
                    break;
                }
            }

            // freeze target: the style's own loop permutation on the RAW reads (lossless)
            float fr[kLines] = { 0.0f, 0.0f, 0.0f, 0.0f };
            if (fz > 0.0f)
            {
                switch ((DelayStyle) style)
                {
                    case DelayStyle::Single:
                    case DelayStyle::PingPong: fr[0] = raw[1]; fr[1] = raw[0]; break;
                    case DelayStyle::Dual:
                    case DelayStyle::Ratio:    fr[0] = raw[2]; fr[2] = raw[0]; fr[1] = raw[3]; fr[3] = raw[1]; break;
                    default:                   for (int i = 0; i < kLines; ++i) fr[i] = cur.tapOn[i] ? raw[i] : 0.0f; break;
                }
            }
            for (int i = 0; i < activeLines; ++i)
            {
                const float fbv = (style == (int) DelayStyle::PingPong && i == 1) ? f[i] : fbk * f[i];
                const float v = in[i] * (1.0f - fz) + fbv + (fr[i] - fbv) * fz;
                lines[i].buf.push (1.6f * safetyClip (v * (1.0f / 1.6f)));
                writePeak = std::max (writePeak, std::abs (v));
            }
        }

        // ---- ducking / clarity on the wet signal
        if (clarityDepth > 0.0f)
        {
            const float amt = clarityDepth * std::min (1.0f, env * 6.0f);
            float l, b, h;
            clarityBand[0].tick (outL, l, b, h); outL -= amt * b * clarityBand[0].k;
            clarityBand[1].tick (outR, l, b, h); outR -= amt * b * clarityBand[1].k;
        }
        if (duckDepth > 0.0f)
        {
            const float g = 1.0f / (1.0f + duckDepth * 8.0f * env);
            outL *= g; outR *= g;
        }

        // ---- width
        float pl, pr;
        stereo.process (0.5f * (outL + outR), 0.5f * (outL - outR), cur.width, cur.wide, cur.pan, pl, pr);

        // ---- style / mode switch fade
        if (switchState == 1)
        {
            switchGain -= switchStep;
            if (switchGain <= 0.0f)
            {
                switchGain = 0.0f;
                const int oldLines = activeLines;
                const bool styleChanged = reqStyle != curStyle;
                curStyle = reqStyle; curMode = reqMode;
                updateCoefficients();
                for (int i = 0; i < kLines; ++i)
                {
                    auto& L = lines[i];
                    if (styleChanged || i >= oldLines)
                    {
                        L.buf.clear();
                        for (auto& ap : L.ap) ap.clear();
                    }
                    for (auto& p : L.ps) p.clear();
                    L.glide.reset (lineTargetSamples[i]);
                    L.curT = L.nextT = lineTargetSamples[i]; L.fading = false;
                    L.sat.reset(); L.satPrimed = false; L.clip.reset();
                }
                switchState = 0;
            }
        }
        else if (switchGain < 1.0f)
            switchGain = std::min (1.0f, switchGain + switchStep);

        wetL[s] = pl * switchGain;
        wetR[s] = pr * switchGain;
        energy += wetL[s] * wetL[s] + wetR[s] * wetR[s];
    }

    echoLevel = std::sqrt (energy / (float) std::max (1, 2 * n));
}

} // namespace udv
