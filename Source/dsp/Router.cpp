// UDIVLAIZER — routing engine implementation.
#include "Router.h"

namespace udv
{
void Router::prepare (double sampleRate, ReverbEngine&, DelayEngine&)
{
    fs = sampleRate;
    for (auto* s : { &rvMix, &dlMix, &outGain }) s->prepare (fs, 25.0f);
    rvOn.prepare (fs, 12.0f); dlOn.prepare (fs, 12.0f); bypass.prepare (fs, 10.0f);
    bleedSm.prepare (fs, 40.0f);
    distSm.prepare (fs, 60.0f);
    reset();
}

void Router::reset()
{
    rvMix.reset (params.reverbMix);
    dlMix.reset (params.delayMix);
    rvOn.reset (params.reverbOn ? 1.0f : 0.0f);
    dlOn.reset (params.delayOn ? 1.0f : 0.0f);
    outGain.reset (dbToGain (params.outGainDb));
    bypass.reset (params.masterBypass ? 1.0f : 0.0f);
    activeRouting = params.routing;
    routeGain = 1.0f; routeSwitching = false;
    rvRunning = params.reverbOn; dlRunning = params.delayOn;
    bleedSm.reset (params.bleed);
    distSm.reset (params.distance);
    airL.reset(); airR.reset();
    agcRv = agcDl = 1.0f;
    for (auto* a : { prevRvL, prevRvR, prevDlL, prevDlR }) std::memset (a, 0, sizeof (float) * kChunk);
}

float Router::limit (float x) noexcept
{
    // transparent below -1 dBFS, soft knee to a 0 dBFS ceiling
    constexpr float t = 0.891f, room = 1.0f - t;
    const float ax = std::abs (x);
    if (ax <= t) return x;
    const float y = t + room * fastTanh ((ax - t) / room);
    return x < 0.0f ? -y : y;
}

void Router::process (float* L, float* R, int n, ReverbEngine& rv, DelayEngine& dl) noexcept
{
    for (int pos = 0; pos < n; pos += kChunk)
        processChunk (L + pos, R + pos, std::min (kChunk, n - pos), rv, dl);
}

void Router::processChunk (float* L, float* R, int n, ReverbEngine& rv, DelayEngine& dl) noexcept
{
    rvMix.setTarget (clampf (params.reverbMix, 0.0f, 1.0f));
    dlMix.setTarget (clampf (params.delayMix, 0.0f, 1.0f));
    rvOn.setTarget (params.reverbOn ? 1.0f : 0.0f);
    dlOn.setTarget (params.delayOn ? 1.0f : 0.0f);
    outGain.setTarget (dbToGain (params.outGainDb));
    bypass.setTarget (params.masterBypass ? 1.0f : 0.0f);

    // engines that are switched off stop running once faded out, and restart from silence
    if (params.reverbOn && ! rvRunning) { rv.reset(); rvRunning = true; }
    if (params.delayOn && ! dlRunning)  { dl.reset(); dlRunning = true; }
    if (params.routing != activeRouting) routeSwitching = true;

    std::memcpy (dryL, L, sizeof (float) * (size_t) n);
    std::memcpy (dryR, R, sizeof (float) * (size_t) n);

    const float routeStep = 1.0f / (0.012f * (float) fs);
    bleedSm.setTarget (clampf (params.bleed, 0.0f, 1.0f));
    const float bl = bleedSm.advance (n) * 0.6f;

    // level-controlled send: the cross-feedback can colour and sustain, never run away
    auto agc = [] (const float* a, const float* b, float& g)
    {
        float e = 0.0f;
        for (int i = 0; i < kChunk; ++i) e += a[i] * a[i] + b[i] * b[i];
        const float rms = std::sqrt (e / (2.0f * (float) kChunk));
        const float target = rms > 0.1f ? 0.1f / rms : 1.0f;
        g += (target - g) * (target < g ? 0.5f : 0.05f);
    };
    agc (prevRvL, prevRvR, agcRv);
    agc (prevDlL, prevDlR, agcDl);

    // engine inputs + cross-feedback from the other engine's previous chunk (one-chunk loop latency)
    auto withBleed = [&] (const float* inLp, const float* inRp, const float* oL, const float* oR) -> std::pair<const float*, const float*>
    {
        if (bl < 1.0e-4f) return { inLp, inRp };
        const float g = bl * (oL == prevRvL ? agcRv : agcDl);
        for (int i = 0; i < n; ++i)
        {
            tL[i] = inLp[i] + g * safetyClip (oL[i]);
            tR[i] = inRp[i] + g * safetyClip (oR[i]);
        }
        return { tL, tR };
    };
    const int route = activeRouting;

    // equal-power mix gains: sin/cos evaluated at the chunk ends only, linearly interpolated inside
    // (the smoothers move far less than 1 % within a chunk, so this is inaudible and ~4x cheaper)
    struct MixRamp { float w0, w1, d0, d1; };
    auto ramp = [n] (OnePoleSmoother& mix, OnePoleSmoother& on) -> MixRamp
    {
        const float m0 = mix.cur * on.cur;
        const float m1 = mix.advance (n) * on.advance (n);
        return { std::sin (m0 * 0.5f * kPi), std::sin (m1 * 0.5f * kPi), std::cos (m0 * 0.5f * kPi), std::cos (m1 * 0.5f * kPi) };
    };
    const float invN = 1.0f / (float) n;

    // ---------------- serial chains run engine-by-engine on the whole chunk
    auto runReverb = [&] (const float* inL, const float* inR, float* oL, float* oR)
    {
        if (rvRunning) { auto [eL, eR] = withBleed (inL, inR, prevDlL, prevDlR); rv.process (eL, eR, aL, aR, n); }
        else { std::memset (aL, 0, sizeof (float) * (size_t) n); std::memset (aR, 0, sizeof (float) * (size_t) n); }
        const auto rp = ramp (rvMix, rvOn);
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) (i + 1) * invN;
            const float wg = rp.w0 + (rp.w1 - rp.w0) * u, dg = rp.d0 + (rp.d1 - rp.d0) * u;
            dryCoef[i] *= dg;
            oL[i] = inL[i] * dg + aL[i] * wg;
            oR[i] = inR[i] * dg + aR[i] * wg;
        }
    };
    auto runDelay = [&] (const float* inL, const float* inR, float* oL, float* oR)
    {
        if (dlRunning) { auto [eL, eR] = withBleed (inL, inR, prevRvL, prevRvR); dl.process (eL, eR, bL, bR, n); }
        else { std::memset (bL, 0, sizeof (float) * (size_t) n); std::memset (bR, 0, sizeof (float) * (size_t) n); }
        const auto rp = ramp (dlMix, dlOn);
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) (i + 1) * invN;
            const float wg = rp.w0 + (rp.w1 - rp.w0) * u, dg = rp.d0 + (rp.d1 - rp.d0) * u;
            dryCoef[i] *= dg;
            oL[i] = inL[i] * dg + bL[i] * wg;
            oR[i] = inR[i] * dg + bR[i] * wg;
        }
    };

    for (int i = 0; i < n; ++i) dryCoef[i] = 1.0f;
    if (route == (int) Routing::ReverbToDelay)
    {
        runReverb (dryL, dryR, L, R);
        runDelay (L, R, L, R);
    }
    else if (route == (int) Routing::DelayToReverb)
    {
        runDelay (dryL, dryR, L, R);
        runReverb (L, R, L, R);
    }
    else
    {
        if (rvRunning) { auto [eL, eR] = withBleed (dryL, dryR, prevDlL, prevDlR); rv.process (eL, eR, aL, aR, n); }
        else { std::memset (aL, 0, sizeof (float) * (size_t) n); std::memset (aR, 0, sizeof (float) * (size_t) n); }
        if (dlRunning) { auto [eL, eR] = withBleed (dryL, dryR, prevRvL, prevRvR); dl.process (eL, eR, bL, bR, n); }
        else { std::memset (bL, 0, sizeof (float) * (size_t) n); std::memset (bR, 0, sizeof (float) * (size_t) n); }
        const auto ra = ramp (rvMix, rvOn), rb = ramp (dlMix, dlOn);
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) (i + 1) * invN;
            const float dg = std::min (ra.d0 + (ra.d1 - ra.d0) * u, rb.d0 + (rb.d1 - rb.d0) * u);
            dryCoef[i] = dg;
            const float gr = ra.w0 + (ra.w1 - ra.w0) * u, gd = rb.w0 + (rb.w1 - rb.w0) * u;
            L[i] = dryL[i] * dg + aL[i] * gr + bL[i] * gd;
            R[i] = dryR[i] * dg + aR[i] * gr + bR[i] * gd;
        }
    }

    // Distance: the dry part of the mix becomes darker (air absorption) and quieter
    distSm.setTarget (clampf (params.distance, 0.0f, 1.0f));
    const float dist = distSm.advance (n);
    if (dist > 1.0e-4f)
    {
        const float fc = 20000.0f * std::pow (0.18f, dist);          // 20 kHz -> 3.6 kHz
        airL.setCutoff (fc, (float) fs); airR.setCutoff (fc, (float) fs);
        const float g = dbToGain (-9.0f * dist);
        for (int i = 0; i < n; ++i)
        {
            const float dl = airL.process (dryL[i]) * g, dr = airR.process (dryR[i]) * g;
            L[i] += dryCoef[i] * (dl - dryL[i]);
            R[i] += dryCoef[i] * (dr - dryR[i]);
        }
    }
    else { for (int i = 0; i < n; ++i) { airL.process (dryL[i]); airR.process (dryR[i]); } }

    // remember this chunk's wet outputs for the cross-feedback of the next chunk
    for (int i = 0; i < kChunk; ++i)
    {
        prevRvL[i] = i < n ? aL[i] : 0.0f; prevRvR[i] = i < n ? aR[i] : 0.0f;
        prevDlL[i] = i < n ? bL[i] : 0.0f; prevDlR[i] = i < n ? bR[i] : 0.0f;
    }

    // ---------------- route-change crossfade (through dry), output gain, limiter, master bypass
    for (int i = 0; i < n; ++i)
    {
        if (routeSwitching)
        {
            routeGain -= routeStep;
            if (routeGain <= 0.0f) { routeGain = 0.0f; activeRouting = params.routing; routeSwitching = false; }
        }
        else if (routeGain < 1.0f) routeGain = std::min (1.0f, routeGain + routeStep);

        const float g = outGain.next();
        float l = (L[i] * routeGain + dryL[i] * (1.0f - routeGain)) * g;
        float r = (R[i] * routeGain + dryR[i] * (1.0f - routeGain)) * g;
        if (params.limiter) { l = limit (l); r = limit (r); }
        const float b = bypass.next();
        L[i] = l + (dryL[i] - l) * b;
        R[i] = r + (dryR[i] - r) * b;
    }

    if (! params.reverbOn && rvOn.cur < 1.0e-4f) rvRunning = false;
    if (! params.delayOn && dlOn.cur < 1.0e-4f)  dlRunning = false;
}

} // namespace udv
