// UDIVLAIZER — offline DSP test-suite (no JUCE needed).
// Build:  see CMakeLists (target udv_dsp_tests) or
//   g++ -O2 -std=c++17 -I../Source/dsp DspTests.cpp ../Source/dsp/*.cpp -o dsptests
// Checks: finiteness, boundedness, RT60 vs Decay, echo timing, stereo decorrelation,
//         extreme feedback stability, random automation, denormal behaviour, CPU load.
#include "ReverbEngine.h"
#include "DelayEngine.h"
#include <memory>
#include "Router.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace udv;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static bool finiteAll (const std::vector<float>& v)
{
    for (float x : v) if (! std::isfinite (x)) return false;
    return true;
}

static float maxAbs (const std::vector<float>& v)
{
    float m = 0.0f; for (float x : v) m = std::max (m, std::abs (x)); return m;
}

/** Schroeder backward integration; returns RT60 extrapolated from the -5..-25 dB slope (T20). */
static float estimateRT60 (const std::vector<float>& l, const std::vector<float>& r, float fs)
{
    const size_t n = l.size();
    std::vector<double> edc (n);
    double acc = 0.0;
    for (size_t i = n; i-- > 0;) { acc += (double) l[i] * l[i] + (double) r[i] * r[i]; edc[i] = acc; }
    if (acc <= 0.0) return 0.0f;
    const double e0 = edc[0];
    size_t i5 = 0, i25 = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double db = 10.0 * std::log10 (edc[i] / e0 + 1e-30);
        if (! i5 && db <= -5.0) i5 = i;
        if (db <= -25.0) { i25 = i; break; }
    }
    if (! i5 || ! i25) return -1.0f;
    return (float) (3.0 * (double) (i25 - i5) / fs);
}

static float correlation (const std::vector<float>& a, const std::vector<float>& b, size_t from)
{
    double ab = 0, aa = 0, bb = 0;
    for (size_t i = from; i < a.size(); ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
    return (aa > 0 && bb > 0) ? (float) (ab / std::sqrt (aa * bb)) : 0.0f;
}

//==============================================================================
static void runReverbIR (ReverbEngine& rv, ReverbParams p, float fs, float seconds,
                         std::vector<float>& outL, std::vector<float>& outR, int block = 256)
{
    rv.setParams (p);
    rv.prepare (fs, block);
    const int total = (int) (seconds * fs);
    outL.assign ((size_t) total, 0.0f); outR.assign ((size_t) total, 0.0f);
    std::vector<float> inL ((size_t) block), inR ((size_t) block);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        std::fill (inL.begin(), inL.end(), 0.0f); std::fill (inR.begin(), inR.end(), 0.0f);
        if (pos == 0) { inL[0] = 1.0f; inR[0] = 1.0f; }
        rv.process (inL.data(), inR.data(), outL.data() + pos, outR.data() + pos, n);
    }
}

static void testReverb()
{
    std::printf ("\n=== Reverb: impulse responses (48 kHz, Decay 2.0 s, Size 60 %%) ===\n");
    std::printf ("%-16s %-4s %8s %8s %8s %8s %9s\n", "algorithm", "col", "peak", "RT60", "energy", "corrLR", "makeup*");
    DenormalGuard dg;
    ReverbEngine rv;
    std::vector<float> l, r;
    double refEnergy = -1.0;  // Concert Hall / NOW
    for (int a = 0; a < kNumReverbAlgorithms; ++a)
    {
        for (int col = 0; col < 3; ++col)
        {
            ReverbParams p;
            p.algorithm = a; p.color = col; p.decaySec = 2.0f; p.size = 0.6f; p.predelayMs = 0.0f;
            p.highShelfDb = 0.0f; p.lowCut = 10.0f; p.highCut = 20000.0f; p.bassMult = 1.0f; p.attack = 0.0f;
            runReverbIR (rv, p, 48000.0f, 7.0f, l, r);
            const bool ok = finiteAll (l) && finiteAll (r);
            CHECK (ok, "%s colour %d produced non-finite output", kReverbAlgorithms[a].name, col);
            const float pk = std::max (maxAbs (l), maxAbs (r));
            CHECK (pk < 4.0f, "%s colour %d peak too high %.2f", kReverbAlgorithms[a].name, col, pk);
            const float rt = estimateRT60 (l, r, 48000.0f);
            double e = 0; for (size_t i = 0; i < l.size(); ++i) e += (double) l[i] * l[i] + (double) r[i] * r[i];
            const float corr = correlation (l, r, 4800);
            if (refEnergy < 0 && col == 2) refEnergy = e;
            if (col == 2)
            {
                std::printf ("%-16s %-4s %8.3f %8.2f %8.4f %8.3f %9.3f\n", kReverbAlgorithms[a].name, "NOW", pk, rt, e, corr,
                             (float) std::sqrt (refEnergy / std::max (1e-12, e)) * kReverbAlgorithms[a].makeup);
                if (! kReverbAlgorithms[a].nonlin && kReverbAlgorithms[a].decayScale == 1.0f)
                    CHECK (rt > 1.2f && rt < 3.0f, "%s RT60 %.2f s far from Decay 2.0 s", kReverbAlgorithms[a].name, rt);
                CHECK (std::abs (corr) < 0.75f, "%s L/R correlation %.2f (not decorrelated)", kReverbAlgorithms[a].name, corr);
            }
        }
    }

    std::printf ("\n=== Reverb: Decay tracking (Concert Hall) ===\n");
    for (float dec : { 0.5f, 1.0f, 4.0f, 8.0f })
    {
        ReverbParams p; p.algorithm = 0; p.decaySec = dec; p.size = 0.6f; p.predelayMs = 0.0f; p.highShelfDb = 0.0f;
        p.attack = 0.0f; p.lowCut = 10.0f; p.highCut = 20000.0f;
        runReverbIR (rv, p, 48000.0f, std::min (20.0f, dec * 2.0f + 2.0f), l, r);
        const float rt = estimateRT60 (l, r, 48000.0f);
        std::printf ("  Decay %.1f s -> measured RT60 %.2f s\n", dec, rt);
        CHECK (rt > dec * 0.6f && rt < dec * 1.5f, "decay %.1f measured %.2f", dec, rt);
    }

    std::printf ("\n=== Reverb: every sample rate x algorithm stable ===\n");
    for (float fs : { 44100.0f, 48000.0f, 88200.0f, 96000.0f, 176400.0f, 192000.0f })
    {
        int bad = 0;
        for (int a = 0; a < kNumReverbAlgorithms; ++a)
        {
            ReverbParams p; p.algorithm = a; p.decaySec = 70.0f; p.bassMult = 4.0f; p.highShelfDb = 0.0f; p.size = 1.0f; p.modDepth = 1.0f;
            runReverbIR (rv, p, fs, 1.5f, l, r, 64);
            if (! finiteAll (l) || ! finiteAll (r) || maxAbs (l) > 8.0f) ++bad;
        }
        std::printf ("  %6.1f kHz: %s\n", fs / 1000.0f, bad ? "FAIL" : "ok");
        CHECK (bad == 0, "%d algorithms unstable at %.0f Hz", bad, fs);
    }

    std::printf ("\n=== Reverb: parameters audibly change the output ===\n");
    {
        auto energyOf = [&] (ReverbParams p) { runReverbIR (rv, p, 48000.0f, 3.0f, l, r); double e = 0; for (size_t i = 0; i < l.size(); ++i) e += (double) l[i] * l[i]; return e; };
        auto diffOf = [&] (ReverbParams a, ReverbParams b)
        {
            std::vector<float> l1, r1; runReverbIR (rv, a, 48000.0f, 2.0f, l1, r1);
            std::vector<float> l2, r2; runReverbIR (rv, b, 48000.0f, 2.0f, l2, r2);
            double d = 0, e = 0; for (size_t i = 0; i < l1.size(); ++i) { d += (double) (l1[i] - l2[i]) * (l1[i] - l2[i]); e += (double) l1[i] * l1[i]; }
            return (float) (d / std::max (1e-12, e));
        };
        ReverbParams base; base.algorithm = 0; base.bassMult = 2.0f;
        struct P { const char* name; float ReverbParams::* m; float v; };
        const P list[] = {
            { "predelay", &ReverbParams::predelayMs, 120.0f }, { "decay", &ReverbParams::decaySec, 6.0f },
            { "size", &ReverbParams::size, 1.0f }, { "attack", &ReverbParams::attack, 0.9f },
            { "earlyDiff", &ReverbParams::earlyDiff, 0.0f }, { "lateDiff", &ReverbParams::lateDiff, 0.0f },
            { "bassMult", &ReverbParams::bassMult, 0.5f }, { "bassXover", &ReverbParams::bassXover, 1200.0f },
            { "hfDamp", &ReverbParams::hfDamp, 0.8f }, { "highShelf", &ReverbParams::highShelfDb, -20.0f },
            { "highFreq", &ReverbParams::highFreq, 900.0f }, { "modRate", &ReverbParams::modRate, 5.0f },
            { "modDepth", &ReverbParams::modDepth, 1.0f }, { "lowCut", &ReverbParams::lowCut, 800.0f },
            { "highCut", &ReverbParams::highCut, 1500.0f }, { "width", &ReverbParams::width, 0.0f },
            { "erLevel", &ReverbParams::erLevel, 0.0f },
        };
        for (const auto& it : list)
        {
            ReverbParams b = base; b.*(it.m) = it.v;
            const float d = diffOf (base, b);
            std::printf ("  %-10s relative change %.3f\n", it.name, d);
            CHECK (d > 0.01f, "reverb parameter %s has no measurable effect", it.name);
        }
        ReverbParams b = base; b.color = 0;
        const float dc = diffOf (base, b);
        std::printf ("  %-10s relative change %.3f\n", "color70s", dc);
        CHECK (dc > 0.01f, "colour mode has no effect");
        (void) energyOf;
    }
}

//==============================================================================
static void runDelay (DelayEngine& d, const DelayParams& p, float fs, const std::vector<float>& in,
                      std::vector<float>& outL, std::vector<float>& outR, int block = 256)
{
    d.setParams (p);
    d.prepare (fs, block);
    outL.assign (in.size(), 0.0f); outR.assign (in.size(), 0.0f);
    for (size_t pos = 0; pos < in.size(); pos += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, in.size() - pos);
        d.process (in.data() + pos, in.data() + pos, outL.data() + pos, outR.data() + pos, n);
    }
}

static void testDelay()
{
    DenormalGuard dg;
    DelayEngine d;
    const float fs = 48000.0f;
    std::vector<float> l, r;

    std::printf ("\n=== Delay: echo timing (100 ms, feedback 0) per mode / style ===\n");
    const char* styleNames[] = { "Single", "Dual", "Ratio", "PingPong", "Quad", "Rhythm" };
    for (int m = 0; m < kNumDelayModes; ++m)
    {
        std::printf ("  %-14s", kDelayModes[m].name);
        for (int st = 0; st < 6; ++st)
        {
            DelayParams p; p.mode = m; p.style = st; p.timeMs = 100.0f; p.feedback = 0.0f; p.wow = 0; p.flutter = 0;
            p.age = 0; p.drive = 0; p.diffAmount = 0; p.lowCut = 20; p.highCut = 20000; p.spread = 0; p.duck = 0;
            for (auto& tr : p.tapRatio) tr = 1.0f;
            p.shape = -1.0f;   // Rhythm: first head loudest
            std::vector<float> in ((size_t) (0.6f * fs), 0.0f); in[100] = 1.0f;
            runDelay (d, p, fs, in, l, r);
            size_t pkI = 0; float pk = 0.0f;
            for (size_t i = 0; i < l.size(); ++i) { const float v = st == 2 ? std::abs (l[i]) : std::abs (l[i]) + std::abs (r[i]); if (v > pk) pk = v; }
            for (size_t i = 0; i < l.size(); ++i) { const float v = st == 2 ? std::abs (l[i]) : std::abs (l[i]) + std::abs (r[i]); if (v > 0.3f * pk) { pkI = i; break; } }
            float pre = 0.0f; for (size_t i = 0; i < 100; ++i) pre = std::max (pre, std::abs (l[i]) + std::abs (r[i]));
            CHECK (pre < 1.0e-4f, "%s/%s output before the input (start-up click %.4f)", kDelayModes[m].name, styleNames[st], pre);
            const float ms = (float) ((double) pkI - 100.0) * 1000.0f / fs;
            const bool pitchy = kDelayModes[m].pitch != PitchType::None;
            std::printf ("  %s %6.1fms", styleNames[st], ms);
            CHECK (finiteAll (l) && finiteAll (r), "%s/%s non-finite", kDelayModes[m].name, styleNames[st]);
            if (! pitchy) CHECK (std::abs (ms - 100.0f) < 6.0f, "%s/%s first echo at %.1f ms", kDelayModes[m].name, styleNames[st], ms);
            else          CHECK (pk > 0.01f, "%s/%s produced no echo", kDelayModes[m].name, styleNames[st]);
        }
        std::printf ("\n");
    }

    std::printf ("\n=== Delay: Groove timing (Single, 100 ms, groove 50 %% -> echoes at 125 / 200 / 325 / 400 ms) ===\n");
    {
        DelayParams p; p.style = (int) DelayStyle::Single; p.mode = (int) DelayMode::Digital; p.timeMs = 100.0f;
        p.feedback = 0.8f; p.groove = 0.5f; p.wow = p.flutter = p.age = p.drive = 0.0f; p.lowCut = 20; p.highCut = 20000;
        std::vector<float> in ((size_t) (0.6f * fs), 0.0f); in[0] = 1.0f;
        runDelay (d, p, fs, in, l, r);
        const float expect[4] = { 125.0f, 200.0f, 325.0f, 400.0f };
        for (float e : expect)
        {
            const int c = (int) (e * fs / 1000.0f);
            float pk = 0.0f; int pi = c;
            for (int i = c - 240; i < c + 240; ++i) if (std::abs (l[(size_t) i]) > pk) { pk = std::abs (l[(size_t) i]); pi = i; }
            const float ms = (float) pi * 1000.0f / fs;
            std::printf ("  expected %5.1f ms -> found %5.1f ms (level %.2f)\n", e, ms, pk);
            CHECK (std::abs (ms - e) < 1.0f && pk > 0.1f, "groove echo at %.1f ms missing", e);
        }
    }

    std::printf ("\n=== Delay: feedback 120 %% (self-oscillation) stays bounded, 20 s noise ===\n");
    Rng rng; rng.seed (99);
    std::vector<float> noiseIn ((size_t) (20.0f * fs));
    for (size_t i = 0; i < noiseIn.size(); ++i) noiseIn[i] = i < (size_t) fs ? 0.5f * rng.bi() : 0.0f;
    for (int m = 0; m < kNumDelayModes; ++m)
        for (int st = 0; st < 6; ++st)
        {
            DelayParams p; p.mode = m; p.style = st; p.timeMs = 230.0f; p.feedback = 1.2f; p.diffAmount = 0.7f; p.drive = 1.0f; p.pitchSemis = 12.0f; p.detuneCents = 20.0f;
            runDelay (d, p, fs, noiseIn, l, r);
            const float pk = std::max (maxAbs (l), maxAbs (r));
            CHECK (finiteAll (l) && finiteAll (r) && pk < 3.0f, "%s/%s feedback 120%% peak %.2f", kDelayModes[m].name, styleNames[st], pk);
        }
    std::printf ("  done\n");

    std::printf ("\n=== Delay: tempo division / long times / sample rates ===\n");
    for (float sr : { 44100.0f, 48000.0f, 88200.0f, 96000.0f, 176400.0f, 192000.0f })
    {
        DelayParams p; p.timeMs = 5000.0f; p.feedback = 0.95f; p.style = (int) DelayStyle::Quad; p.mode = (int) DelayMode::Tape;
        std::vector<float> in ((size_t) (6.0f * sr), 0.0f); in[10] = 1.0f;
        runDelay (d, p, sr, in, l, r, 64);
        const float pk = std::max (maxAbs (l), maxAbs (r));
        std::printf ("  %6.1f kHz 5 s quad tape: peak %.3f %s\n", sr / 1000.0f, pk, finiteAll (l) ? "ok" : "NaN");
        CHECK (finiteAll (l) && pk > 0.01f && pk < 3.0f, "long delay failed at %.0f", sr);
    }

    std::printf ("\n=== Delay: parameters audibly change the output (Tape / PingPong) ===\n");
    {
        std::vector<float> in ((size_t) (1.5f * fs), 0.0f);
        Rng rr; rr.seed (5);
        for (size_t i = 0; i < (size_t) (0.05f * fs); ++i) in[i] = 0.5f * rr.bi();
        auto diffOf = [&] (const DelayParams& a, const DelayParams& b)
        {
            std::vector<float> l1, r1, l2, r2;
            runDelay (d, a, fs, in, l1, r1); runDelay (d, b, fs, in, l2, r2);
            double df = 0, e = 0;
            for (size_t i = 0; i < l1.size(); ++i) { df += (double) (l1[i] - l2[i]) * (l1[i] - l2[i]) + (double) (r1[i] - r2[i]) * (r1[i] - r2[i]); e += (double) l1[i] * l1[i] + (double) r1[i] * r1[i]; }
            return (float) (df / std::max (1e-12, e));
        };
        DelayParams base; base.timeMs = 180.0f; base.feedback = 0.6f;
        struct P { const char* name; float DelayParams::* m; float v; };
        const P list[] = {
            { "time", &DelayParams::timeMs, 260.0f }, { "feedback", &DelayParams::feedback, 0.9f },
            { "width", &DelayParams::width, 0.0f }, { "spread", &DelayParams::spread, 0.6f },
            { "crossfeed", &DelayParams::crossfeed, 0.8f }, { "drive", &DelayParams::drive, 1.0f },
            { "age", &DelayParams::age, 1.0f }, { "era", &DelayParams::era, 0.0f },
            { "wow", &DelayParams::wow, 1.0f }, { "flutter", &DelayParams::flutter, 1.0f },
            { "diffAmount", &DelayParams::diffAmount, 0.9f }, { "diffSize", &DelayParams::diffSize, 1.0f },
            { "lowCut", &DelayParams::lowCut, 900.0f }, { "highCut", &DelayParams::highCut, 1500.0f },
            { "groove", &DelayParams::groove, 0.6f }, { "feel", &DelayParams::feel, 0.7f },
            { "accent", &DelayParams::accent, 0.8f }, { "shape(rhythm)", &DelayParams::shape, 1.0f },
        };
        for (const auto& it : list)
        {
            DelayParams b = base; b.*(it.m) = it.v;
            if (it.m == &DelayParams::shape) { base.style = b.style = (int) DelayStyle::Rhythm; }
            if (it.m == &DelayParams::diffSize) { base.diffAmount = 0.6f; b.diffAmount = 0.6f; }
            const float df = diffOf (base, b);
            std::printf ("  %-10s relative change %.3f\n", it.name, df);
            CHECK (df > 0.01f, "delay parameter %s has no measurable effect", it.name);
            base.diffAmount = 0.0f; base.style = (int) DelayStyle::PingPong;
        }
        DelayParams pr = base; pr.prime = true; pr.style = (int) DelayStyle::Dual;
        DelayParams pr0 = pr; pr0.prime = false;
        std::printf ("  %-10s relative change %.3f\n", "prime", diffOf (pr0, pr));
        CHECK (diffOf (pr0, pr) > 0.01f, "prime numbers has no effect");
        DelayParams rp = base; rp.style = (int) DelayStyle::Rhythm; DelayParams rp2 = rp; rp2.rhythmPattern = 8;
        std::printf ("  %-10s relative change %.3f\n", "pattern", diffOf (rp, rp2));
        CHECK (diffOf (rp, rp2) > 0.01f, "rhythm pattern has no effect");
        DelayParams rpt = rp; rpt.repeats = 2;
        CHECK (diffOf (rp, rpt) > 0.01f, "rhythm repeats has no effect");
        DelayParams pm = base; pm.mode = (int) DelayMode::Pitch;
        DelayParams pm2 = pm; pm2.pitchSemis = 7.0f;
        std::printf ("  %-10s relative change %.3f\n", "pitch", diffOf (pm, pm2));
        CHECK (diffOf (pm, pm2) > 0.01f, "pitch has no effect");
        DelayParams dm = base; dm.mode = (int) DelayMode::DuckTape;
        std::vector<float> sustained ((size_t) (1.0f * fs)); for (size_t i = 0; i < sustained.size(); ++i) sustained[i] = 0.3f * std::sin (0.05f * (float) i);
        DelayParams dm2 = dm; dm2.duck = 0.0f; dm.duck = 1.0f;
        std::vector<float> l1, r1, l2, r2; runDelay (d, dm, fs, sustained, l1, r1); runDelay (d, dm2, fs, sustained, l2, r2);
        std::printf ("  %-10s wet RMS ducked %.3f vs %.3f\n", "duck", std::sqrt (std::max (1e-12f, maxAbs (l1))), std::sqrt (std::max (1e-12f, maxAbs (l2))));
        CHECK (maxAbs (l1) < 0.7f * maxAbs (l2), "ducking has no effect");
        DelayParams q = base; q.style = (int) DelayStyle::Quad; DelayParams q2 = q; q2.tapOn[2] = false;
        std::printf ("  %-10s relative change %.3f\n", "tap3 off", diffOf (q, q2));
        CHECK (diffOf (q, q2) > 0.01f, "tap on/off has no effect");
    }
}

//==============================================================================
static void testPingPongBalance()
{
    DenormalGuard dg;
    std::printf ("\n=== Delay: Ping Pong L/R balance (mono input) ===\n");
    const float fs = 48000.0f;
    std::vector<float> in ((size_t) (fs * 4.0f), 0.0f), l, r;
    for (int i = 0; i < 200; ++i) in[(size_t) i] = 0.5f * std::sin ((float) i * 0.3f);
    for (float fb : { 0.0f, 0.4f, 0.7f })
    {
        auto d = std::make_unique<DelayEngine>();
        DelayParams p; p.style = (int) DelayStyle::PingPong; p.timeMs = 250.0f; p.feedback = fb;
        runDelay (*d, p, fs, in, l, r);
        double eL = 0.0, eR = 0.0;
        for (size_t i = 0; i < l.size(); ++i) { eL += (double) l[i] * l[i]; eR += (double) r[i] * r[i]; }
        const double db = 10.0 * std::log10 ((eL + 1e-20) / (eR + 1e-20));
        std::printf ("  feedback %3.0f %%: L/R energy %+.1f dB\n", fb * 100.0f, db);
        CHECK (std::abs (db) < 3.0, "ping pong unbalanced at feedback %.1f: L/R %+.1f dB", fb, db);
    }
}

static void testAutomationAndCpu()
{
    std::printf ("\n=== Random automation stress (every block, 30 s, 48 kHz, 128-sample blocks) ===\n");
    DenormalGuard dg;
    const float fs = 48000.0f; const int block = 128;
    ReverbEngine rv; DelayEngine dl;
    ReverbParams rp; DelayParams dp;
    rv.setParams (rp); rv.prepare (fs, block); dl.setParams (dp); dl.prepare (fs, block);
    Rng rng; rng.seed (7);
    std::vector<float> inL (block), inR (block), aL (block), aR (block), bL (block), bR (block);
    bool ok = true; float pk = 0.0f; float maxJump = 0.0f; float prev = 0.0f;
    for (int b = 0; b < (int) (30.0f * fs / block); ++b)
    {
        for (int i = 0; i < block; ++i) { inL[i] = 0.3f * rng.bi(); inR[i] = 0.3f * rng.bi(); }
        if (b % 3 == 0)
        {
            rp.decaySec = 0.1f + 20.0f * rng.uni(); rp.size = rng.uni(); rp.predelayMs = 500.0f * rng.uni();
            rp.modDepth = rng.uni(); rp.modRate = 0.01f + 10.0f * rng.uni(); rp.attack = rng.uni();
            rp.bassMult = 0.25f + 3.75f * rng.uni(); rp.highShelfDb = -24.0f * rng.uni(); rp.hfDamp = rng.uni();
            if (b % 300 == 0) { rp.algorithm = (int) (rng.uni() * kNumReverbAlgorithms); rp.color = (int) (rng.uni() * 3); }
            dp.timeMs = 1.0f + 2000.0f * rng.uni(); dp.feedback = 1.1f * rng.uni(); dp.drive = rng.uni(); dp.age = rng.uni();
            dp.pitchSemis = 48.0f * rng.uni() - 24.0f; dp.diffAmount = rng.uni(); dp.diffSize = rng.uni(); dp.wow = rng.uni();
            if (b % 200 == 0) { dp.mode = (int) (rng.uni() * kNumDelayModes); dp.style = (int) (rng.uni() * 5); }
            rv.setParams (rp); dl.setParams (dp);
        }
        rv.process (inL.data(), inR.data(), aL.data(), aR.data(), block);
        dl.process (aL.data(), aR.data(), bL.data(), bR.data(), block);
        for (int i = 0; i < block; ++i)
        {
            if (! std::isfinite (bL[i]) || ! std::isfinite (bR[i])) ok = false;
            pk = std::max (pk, std::abs (bL[i]));
            maxJump = std::max (maxJump, std::abs (bL[i] - prev)); prev = bL[i];
        }
    }
    std::printf ("  finite: %s, peak %.2f, largest sample step %.2f\n", ok ? "yes" : "NO", pk, maxJump);
    CHECK (ok, "non-finite output under automation");
    CHECK (pk < 6.0f, "automation produced peak %.2f", pk);

    std::printf ("\n=== CPU (single core, 10 s of stereo audio at 48 kHz, block 256) ===\n");
    auto bench = [&] (auto&& fn, const char* name)
    {
        const auto t0 = std::chrono::high_resolution_clock::now();
        fn();
        const auto t1 = std::chrono::high_resolution_clock::now();
        const double sec = std::chrono::duration<double> (t1 - t0).count();
        std::printf ("  %-32s %6.2f %% of real time\n", name, 100.0 * sec / 10.0);
    };
    std::vector<float> inb (256, 0.1f), o1 (256), o2 (256);
    for (int a : { 0, 11, 18, 14 })
    {
        ReverbParams p; p.algorithm = a; rv.setParams (p); rv.prepare (fs, 256);
        bench ([&] { for (int i = 0; i < (int) (10 * fs / 256); ++i) rv.process (inb.data(), inb.data(), o1.data(), o2.data(), 256); },
               (std::string ("reverb ") + kReverbAlgorithms[a].name).c_str());
    }
    for (int m : { (int) DelayMode::Tape, (int) DelayMode::Ghost, (int) DelayMode::ReversePitch })
    {
        DelayParams p; p.mode = m; p.style = (int) DelayStyle::Quad; p.diffAmount = 0.5f; dl.setParams (p); dl.prepare (fs, 256);
        bench ([&] { for (int i = 0; i < (int) (10 * fs / 256); ++i) dl.process (inb.data(), inb.data(), o1.data(), o2.data(), 256); },
               (std::string ("delay quad ") + kDelayModes[m].name).c_str());
    }

    std::printf ("\n=== Denormals: 20 s of silence after a burst ===\n");
    {
        ReverbParams p; p.algorithm = 18; p.decaySec = 10.0f; rv.setParams (p); rv.prepare (fs, 256);
        std::vector<float> z (256, 0.0f);
        rv.process (inb.data(), inb.data(), o1.data(), o2.data(), 256);
        const auto t0 = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < (int) (20 * fs / 256); ++i) rv.process (z.data(), z.data(), o1.data(), o2.data(), 256);
        const double sec = std::chrono::duration<double> (std::chrono::high_resolution_clock::now() - t0).count();
        std::printf ("  cathedral tail into silence: %.2f %% real time\n", 100.0 * sec / 20.0);
    }
}

static float rmsDb (const std::vector<float>& v, float fs, float t0, float t1)
{
    double e = 0; size_t a = (size_t) (t0 * fs), b = std::min (v.size(), (size_t) (t1 * fs));
    for (size_t i = a; i < b; ++i) e += (double) v[i] * v[i];
    return 10.0f * std::log10 ((float) (e / std::max<size_t> (1, b - a)) + 1e-20f);
}

static void testPackage()
{
    DenormalGuard dg;
    const float fs = 48000.0f; const int block = 256;
    Rng rng; rng.seed (3);

    std::printf ("\n=== Freeze: reverb (all algorithms) keeps its tail for 8 s ===\n");
    for (int a = 0; a < kNumReverbAlgorithms; ++a)
    {
        if (kReverbAlgorithms[a].nonlin) continue;
        ReverbEngine rv; ReverbParams p; p.algorithm = a; p.decaySec = 1.0f; rv.setParams (p); rv.prepare (fs, block);
        std::vector<float> outL, inb (block), oL (block), oR (block);
        for (int pos = 0; pos < (int) (9.0f * fs); pos += block)
        {
            const float t = (float) pos / fs;
            for (int i = 0; i < block; ++i) inb[(size_t) i] = t < 0.5f ? 0.3f * rng.bi() : 0.0f;
            p.freeze = t >= 0.45f; rv.setParams (p);
            rv.process (inb.data(), inb.data(), oL.data(), oR.data(), block);
            outL.insert (outL.end(), oL.begin(), oL.end());
        }
        const float early = rmsDb (outL, fs, 1.0f, 1.5f), late = rmsDb (outL, fs, 8.0f, 8.5f);
        std::printf ("  %-16s  1.0 s: %6.1f dB   8.0 s: %6.1f dB   (drop %.1f dB)\n", kReverbAlgorithms[a].name, early, late, early - late);
        CHECK (early - late < 3.0f && early > -60.0f, "%s freeze does not hold (%.1f dB drop)", kReverbAlgorithms[a].name, early - late);
    }

    std::printf ("\n=== Freeze: delay (every style, Tape) keeps its loop for 8 s ===\n");
    const char* stNames[] = { "Single", "Dual", "Ratio", "PingPong", "Quad", "Rhythm" };
    for (int st = 0; st < 6; ++st)
    {
        DelayEngine d; DelayParams p; p.style = st; p.timeMs = 180.0f; p.feedback = 0.5f; p.rhythmPattern = 1;
        d.setParams (p); d.prepare (fs, block);
        std::vector<float> outL, inb (block), oL (block), oR (block);
        for (int pos = 0; pos < (int) (9.0f * fs); pos += block)
        {
            const float t = (float) pos / fs;
            for (int i = 0; i < block; ++i) inb[(size_t) i] = t < 0.3f ? 0.3f * rng.bi() : 0.0f;
            p.freeze = t >= 0.35f; d.setParams (p);
            d.process (inb.data(), inb.data(), oL.data(), oR.data(), block);
            outL.insert (outL.end(), oL.begin(), oL.end());
        }
        const float early = rmsDb (outL, fs, 1.0f, 2.0f), late = rmsDb (outL, fs, 7.5f, 8.5f);
        std::printf ("  %-9s  1-2 s: %6.1f dB   7.5-8.5 s: %6.1f dB   (drop %.1f dB)\n", stNames[st], early, late, early - late);
        CHECK (early - late < 3.0f && early > -60.0f, "%s delay freeze does not hold (%.1f dB)", stNames[st], early - late);
    }

    std::printf ("\n=== Reverb ducker and auto gate ===\n");
    {
        auto runRv = [&] (ReverbParams p, bool sustained)
        {
            ReverbEngine rv; rv.setParams (p); rv.prepare (fs, block);
            std::vector<float> outL, inb (block), oL (block), oR (block);
            for (int pos = 0; pos < (int) (3.0f * fs); pos += block)
            {
                for (int i = 0; i < block; ++i)
                {
                    const float t = (float) (pos + i) / fs;
                    inb[(size_t) i] = sustained ? 0.3f * std::sin (6.28318f * 220.0f * t) : (t < 0.1f ? 0.3f * rng.bi() : 0.0f);
                }
                rv.process (inb.data(), inb.data(), oL.data(), oR.data(), block);
                outL.insert (outL.end(), oL.begin(), oL.end());
            }
            return outL;
        };
        ReverbParams p; p.decaySec = 5.0f;
        ReverbParams pd = p; pd.duck = 1.0f;
        const float a = rmsDb (runRv (p, true), fs, 1.0f, 3.0f), b = rmsDb (runRv (pd, true), fs, 1.0f, 3.0f);
        std::printf ("  duck: wet while playing %.1f dB -> %.1f dB (%.1f dB less)\n", a, b, a - b);
        CHECK (a - b > 6.0f, "reverb ducker too weak");
        ReverbParams pg = p; pg.gateMs = 200.0f;
        const float c = rmsDb (runRv (p, false), fs, 1.0f, 2.0f), e = rmsDb (runRv (pg, false), fs, 1.0f, 2.0f);
        std::printf ("  gate 200 ms: tail 1-2 s %.1f dB -> %.1f dB\n", c, e);
        CHECK (c - e > 40.0f, "auto gate does not cut the tail");
    }

    std::printf ("\n=== Bleed (engine cross-feedback) ===\n");
    for (int route = 0; route < 3; ++route)
    {
        auto run = [&] (float bleed, bool& finite, float& peak)
        {
            ReverbEngine rv; DelayEngine dl; Router r;
            ReverbParams rp; rp.decaySec = 20.0f; DelayParams dp; dp.feedback = 0.95f; dp.timeMs = 250.0f;
            RouterParams pr; pr.routing = route; pr.bleed = bleed; pr.reverbMix = 0.5f; pr.delayMix = 0.5f; pr.limiter = false;
            rv.setParams (rp); dl.setParams (dp); r.setParams (pr);
            rv.prepare (fs, block); dl.prepare (fs, block); r.prepare (fs, rv, dl);
            std::vector<float> L (block), R (block), all;
            finite = true; peak = 0.0f;
            for (int pos = 0; pos < (int) (20.0f * fs); pos += block)
            {
                for (int i = 0; i < block; ++i) { const float t = (float) (pos + i) / fs; L[(size_t) i] = R[(size_t) i] = t < 2.0f ? 0.4f * rng.bi() : 0.0f; }
                r.process (L.data(), R.data(), block, rv, dl);
                for (int i = 0; i < block; ++i) { finite &= std::isfinite (L[(size_t) i]); peak = std::max (peak, std::abs (L[(size_t) i])); }
                all.insert (all.end(), L.begin(), L.end());
            }
            return rmsDb (all, fs, 5.0f, 8.0f);
        };
        bool f0, f1; float p0, p1;
        const float e0 = run (0.0f, f0, p0), e1 = run (1.0f, f1, p1);
        std::printf ("  routing %d: tail 5-8 s  bleed 0: %.1f dB  bleed 100 %%: %.1f dB, peak %.2f, finite %s\n", route, e0, e1, p1, f1 ? "yes" : "NO");
        CHECK (f1 && p1 < 2.0f && e1 < -6.0f, "bleed unstable (routing %d)", route);
        CHECK (std::abs (e1 - e0) > 1.0f, "bleed has no effect (routing %d)", route);
    }
}

static void testPlacement()
{
    DenormalGuard dg;
    const float fs = 48000.0f; const int block = 256;
    std::printf ("\n=== Colour EQ, Pan, Wide, Distance ===\n");
    auto runRv = [&] (ReverbParams p, std::vector<float>& L, std::vector<float>& R)
    {
        ReverbEngine rv; rv.setParams (p); rv.prepare (fs, block);
        Rng rng; rng.seed (11);
        std::vector<float> in (block), oL (block), oR (block);
        L.clear(); R.clear();
        for (int pos = 0; pos < (int) (2.0f * fs); pos += block)
        {
            for (int i = 0; i < block; ++i) in[(size_t) i] = pos < (int) (0.3f * fs) ? 0.3f * rng.bi() : 0.0f;
            rv.process (in.data(), in.data(), oL.data(), oR.data(), block);
            L.insert (L.end(), oL.begin(), oL.end()); R.insert (R.end(), oR.begin(), oR.end());
        }
    };
    auto bandDb = [&] (const std::vector<float>& x, float f0, float f1)
    {
        SVF hp, lp; hp.set (f0, 0.7f, fs); lp.set (f1, 0.7f, fs);
        double e = 0; for (float v : x) { const float y = lp.lp (hp.hp (v)); e += (double) y * y; }
        return 10.0f * std::log10 ((float) e + 1e-20f);
    };
    std::vector<float> L0, R0, L1, R1;
    ReverbParams base; base.decaySec = 1.5f;
    runRv (base, L0, R0);
    { ReverbParams p = base; p.eqLowGain = 9.0f; runRv (p, L1, R1);
      const float d = bandDb (L1, 40, 150) - bandDb (L0, 40, 150);
      std::printf ("  low shelf +9 dB  -> 40-150 Hz band %+.1f dB\n", d); CHECK (d > 6.0f, "EQ low shelf ineffective"); }
    { ReverbParams p = base; p.eqHighGain = -9.0f; runRv (p, L1, R1);
      const float d = bandDb (L1, 9000, 16000) - bandDb (L0, 9000, 16000);
      std::printf ("  high shelf -9 dB -> 9-16 kHz band %+.1f dB\n", d); CHECK (d < -6.0f, "EQ high shelf ineffective"); }
    { ReverbParams p = base; p.eqMidGain = 9.0f; p.eqMidFreq = 1000.0f; runRv (p, L1, R1);
      const float d = bandDb (L1, 800, 1250) - bandDb (L0, 800, 1250);
      std::printf ("  bell +9 dB @1k   -> 0.8-1.25 kHz band %+.1f dB\n", d); CHECK (d > 6.0f, "EQ bell ineffective"); }
    { ReverbParams p = base; p.eqTilt = 6.0f; runRv (p, L1, R1);
      const float d = (bandDb (L1, 6000, 12000) - bandDb (L1, 60, 200)) - (bandDb (L0, 6000, 12000) - bandDb (L0, 60, 200));
      std::printf ("  tilt +6 dB       -> high/low balance %+.1f dB\n", d); CHECK (d > 4.0f, "EQ tilt ineffective"); }
    { ReverbParams p = base; p.eqLowGain = -12.0f; p.eqMode = 2; runRv (p, L1, R1);
      std::vector<float> m0, m1, s0, s1;
      for (size_t i = 0; i < L0.size(); ++i) { m0.push_back (L0[i] + R0[i]); s0.push_back (L0[i] - R0[i]); m1.push_back (L1[i] + R1[i]); s1.push_back (L1[i] - R1[i]); }
      const float ds = bandDb (s1, 40, 150) - bandDb (s0, 40, 150), dm = bandDb (m1, 40, 150) - bandDb (m0, 40, 150);
      std::printf ("  side-only low cut -> side lows %+.1f dB, mid lows %+.1f dB\n", ds, dm);
      CHECK (ds < -6.0f && std::abs (dm) < 1.0f, "EQ side mode wrong"); }
    auto energy = [] (const std::vector<float>& x) { double e = 0; for (float v : x) e += (double) v * v; return 10.0f * std::log10 ((float) e + 1e-20f); };
    { ReverbParams p = base; p.pan = 1.0f; runRv (p, L1, R1);
      std::printf ("  pan 100 %% R      -> L %.1f dB, R %.1f dB\n", energy (L1), energy (R1));
      CHECK (energy (L1) < energy (R1) - 40.0f, "reverb pan does not move the image"); }
    { ReverbParams p = base; p.wide = 1.0f; runRv (p, L1, R1);
      std::vector<float> s0, s1; for (size_t i = 0; i < L0.size(); ++i) { s0.push_back (L0[i] - R0[i]); s1.push_back (L1[i] - R1[i]); }
      std::vector<float> m0, m1; for (size_t i = 0; i < L0.size(); ++i) { m0.push_back (L0[i] + R0[i]); m1.push_back (L1[i] + R1[i]); }
      std::printf ("  wide 100 %%       -> side %+.1f dB, mid (mono sum) %+.2f dB\n", energy (s1) - energy (s0), energy (m1) - energy (m0));
      CHECK (energy (s1) - energy (s0) > 4.0f && std::abs (energy (m1) - energy (m0)) < 0.5f, "wide ineffective or changes the mono sum"); }
    {   // delay pan / wide
        DelayEngine d; DelayParams p; p.style = (int) DelayStyle::Dual; p.spread = 0.3f; p.pan = -1.0f;
        d.setParams (p); d.prepare (fs, block);
        std::vector<float> in ((size_t) fs, 0.0f), L, R; Rng r; r.seed (3); for (int i = 0; i < 4800; ++i) in[(size_t) i] = 0.3f * r.bi();
        std::vector<float> oL (block), oR (block);
        for (size_t pos = 0; pos < in.size(); pos += block) { d.process (in.data() + pos, in.data() + pos, oL.data(), oR.data(), block); L.insert (L.end(), oL.begin(), oL.end()); R.insert (R.end(), oR.begin(), oR.end()); }
        std::printf ("  delay pan 100 %% L -> L %.1f dB, R %.1f dB\n", energy (L), energy (R));
        CHECK (energy (R) < energy (L) - 40.0f, "delay pan does not move the image");
    }
    {   // Distance on the full router: dry quieter + darker
        auto run = [&] (float dist, std::vector<float>& out)
        {
            ReverbEngine rv; DelayEngine dl; Router r; ReverbParams rp; DelayParams dp;
            RouterParams pr; pr.reverbOn = false; pr.delayOn = false; pr.distance = dist; pr.limiter = false;
            rv.setParams (rp); dl.setParams (dp); r.setParams (pr); rv.prepare (fs, block); dl.prepare (fs, block); r.prepare (fs, rv, dl);
            Rng rr; rr.seed (5); std::vector<float> L (block), R (block); out.clear();
            for (int pos = 0; pos < (int) fs; pos += block)
            { for (int i = 0; i < block; ++i) L[(size_t) i] = R[(size_t) i] = 0.3f * rr.bi(); r.process (L.data(), R.data(), block, rv, dl); out.insert (out.end(), L.begin(), L.end()); }
        };
        std::vector<float> a, b; run (0.0f, a); run (1.0f, b);
        const float lo = bandDb (b, 100, 400) - bandDb (a, 100, 400), hi = bandDb (b, 8000, 16000) - bandDb (a, 8000, 16000);
        std::printf ("  distance 100 %%   -> dry lows %+.1f dB, dry highs %+.1f dB\n", lo, hi);
        CHECK (lo < -6.0f && hi < lo - 6.0f, "distance does not push the dry back");
    }
}

static void testSleep()
{
    DenormalGuard dg;
    const float fs = 48000.0f; const int block = 256;
    std::printf ("\n=== Idle sleep (CPU saving on silence) ===\n");
    auto energyDb = [] (const std::vector<float>& x) { double e = 0; for (float v : x) e += (double) v * v; return 10.0f * std::log10 ((float) e + 1e-20f); };
    auto runSeq = [&] (auto& eng, float silenceSec, std::vector<float>& after, bool& slept, double& sleepCpu)
    {
        std::vector<float> in (block), z (block, 0.0f), oL (block), oR (block);
        Rng r; r.seed (9);
        for (int i = 0; i < block; ++i) in[(size_t) i] = 0.5f * r.bi();
        eng.process (in.data(), in.data(), oL.data(), oR.data(), block);
        const int nb = (int) (silenceSec * fs / block);
        for (int b = 0; b < nb; ++b) eng.process (z.data(), z.data(), oL.data(), oR.data(), block);
        slept = eng.isSleeping();
        const auto t0 = std::chrono::high_resolution_clock::now();
        for (int b = 0; b < 1875; ++b) eng.process (z.data(), z.data(), oL.data(), oR.data(), block);   // 10 s
        sleepCpu = 100.0 * std::chrono::duration<double> (std::chrono::high_resolution_clock::now() - t0).count() / 10.0;
        bool zero = true; for (float v : oL) zero &= v == 0.0f;
        CHECK (! slept || zero, "sleeping engine is not silent");
        after.clear();
        for (int b = 0; b < 400; ++b)
        {
            eng.process (b == 0 ? in.data() : z.data(), b == 0 ? in.data() : z.data(), oL.data(), oR.data(), block);
            after.insert (after.end(), oL.begin(), oL.end());
        }
    };
    {
        ReverbParams p; p.decaySec = 1.5f;
        ReverbEngine a; a.setParams (p); a.prepare (fs, block);
        ReverbEngine b; b.setParams (p); b.prepare (fs, block);
        std::vector<float> ra, rb; bool sa, sb; double ca, cb;
        runSeq (a, 14.0f, ra, sa, ca);
        runSeq (b, 0.5f, rb, sb, cb);     // control: still ringing, never slept
        std::printf ("  reverb: asleep after silence: %s, CPU asleep %.3f %%, wake-up energy %.2f dB vs control %.2f dB\n",
                     sa ? "yes" : "NO", ca, energyDb (ra), energyDb (rb));
        CHECK (sa, "reverb never sleeps");
        CHECK (std::abs (energyDb (ra) - energyDb (rb)) < 1.0f, "reverb wake-up differs");
        ReverbParams f = p; f.freeze = true; ReverbEngine c; c.setParams (f); c.prepare (fs, block);
        std::vector<float> rc; bool sc; double cc; runSeq (c, 14.0f, rc, sc, cc);
        CHECK (! sc, "frozen reverb must never sleep");
    }
    {
        DelayParams p; p.timeMs = 4800.0f; p.feedback = 0.3f;     // long echo still travelling through silence
        DelayEngine a; a.setParams (p); a.prepare (fs, block);
        std::vector<float> ra; bool sa; double ca;
        // after 3 s of silence the first echo has not even arrived: must stay awake
        runSeq (a, 3.0f, ra, sa, ca);
        CHECK (! sa, "delay slept while an echo was still in the line");
        DelayEngine b; b.setParams (p); b.prepare (fs, block);
        std::vector<float> rb; bool sb; double cb;
        runSeq (b, 100.0f, rb, sb, cb);   // 0.3 feedback every 4.8 s needs ~60 s to fall below -130 dB
        DelayEngine c; c.setParams (p); c.prepare (fs, block);
        std::vector<float> in (block), oL (block), oR (block), rc; Rng r; r.seed (9);
        for (int i = 0; i < block; ++i) in[(size_t) i] = 0.5f * r.bi();
        std::vector<float> z (block, 0.0f);
        for (int k = 0; k < 400; ++k) { c.process (k == 0 ? in.data() : z.data(), k == 0 ? in.data() : z.data(), oL.data(), oR.data(), block); rc.insert (rc.end(), oL.begin(), oL.end()); }
        float maxDiff = 0.0f; for (size_t i = 0; i < rb.size(); ++i) maxDiff = std::max (maxDiff, std::abs (rb[i] - rc[i]));
        std::printf ("  delay: asleep after silence: %s, CPU asleep %.3f %%, wake-up max diff vs fresh engine %.2e\n", sb ? "yes" : "NO", cb, maxDiff);
        CHECK (sb, "delay never sleeps");
        CHECK (maxDiff < 1.0e-3f, "delay wake-up differs from a fresh engine");
    }
}

int main()
{
    testReverb();
    testDelay();
    testPingPongBalance();
    testAutomationAndCpu();
    testPackage();
    testPlacement();
    testSleep();
    std::printf ("\n%s (%d failure%s)\n", failures ? "TESTS FAILED" : "ALL TESTS PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
