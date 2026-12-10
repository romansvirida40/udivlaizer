// UDIVLAIZER — DSP building blocks (framework-independent, real-time safe after prepare()).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#if defined(__SSE__) || defined(_M_X64) || defined(_M_AMD64) || defined(__x86_64__)
 #include <xmmintrin.h>
 #define UDV_HAS_SSE 1
#endif

namespace udv
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf (float x, float lo, float hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }

/** Flush-to-zero / denormals-are-zero guard (RAII). The plugin also uses juce::ScopedNoDenormals. */
struct DenormalGuard
{
#if UDV_HAS_SSE
    DenormalGuard() noexcept : saved (_mm_getcsr()) { _mm_setcsr (saved | 0x8040); }
    ~DenormalGuard() noexcept { _mm_setcsr (saved); }
    unsigned int saved;
#endif
};

/** Fast, bounded tanh approximation (Padé 7/6 clipped). */
inline float fastTanh (float x) noexcept
{
    x = clampf (x, -4.97f, 4.97f);
    const float x2 = x * x;
    const float a = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float b = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
    return a / b;
}

/** Transparent below ~0.7, smoothly limits to ±1. Used as a safety stage in feedback loops. */
inline float safetyClip (float x) noexcept
{
    const float ax = std::abs (x);
    if (ax < 0.7f) return x;
    const float y = 0.7f + 0.3f * fastTanh ((ax - 0.7f) / 0.3f);
    return x < 0.0f ? -y : y;
}

/** Cheap sine for LFOs: input phase in [0,1). Max error ~0.001. */
inline float fastSin01 (float p) noexcept
{
    float x = p - std::floor (p);              // [0,1)
    x = x * 2.0f - 1.0f;                       // [-1,1) -> maps to [-pi,pi)
    const float y = 4.0f * x * (1.0f - std::abs (x));
    return -(0.225f * (y * std::abs (y) - y) + y);
}

struct Rng
{
    uint32_t s = 0x12345678u;
    void seed (uint32_t v) noexcept { s = v ? v : 0x9e3779b9u; }
    uint32_t nextU() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() noexcept { return (float) (nextU() >> 8) * (1.0f / 16777216.0f); }   // [0,1)
    float bi() noexcept  { return uni() * 2.0f - 1.0f; }                             // [-1,1)
};

//==============================================================================
struct OnePoleSmoother
{
    float cur = 0.0f, target = 0.0f, coef = 0.0f;
    void prepare (double fs, float timeMs) noexcept
    {
        const double n = std::max (1.0, timeMs * 0.001 * fs);
        coef = (float) std::exp (-1.0 / n);
    }
    void reset (float v) noexcept { cur = target = v; }
    void setTarget (float v) noexcept { target = v; }
    float next() noexcept { cur = target + (cur - target) * coef; return cur; }
    /** Advance n samples at once (for per-block smoothing). */
    float advance (int n) noexcept { cur = target + (cur - target) * std::pow (coef, (float) n); return cur; }
};

//==============================================================================
/** Power-of-two circular delay line. read*(d) returns the sample written d samples ago,
    measured from the *next* write slot, i.e. call read before push for a delay of d (d >= 1). */
class DelayLine
{
public:
    void allocate (int maxDelaySamples)
    {
        int size = 16;
        while (size < maxDelaySamples + 8) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }
    void clear() noexcept { if (! buf.empty()) std::memset (buf.data(), 0, buf.size() * sizeof (float)); }
    int capacity() const noexcept { return mask - 4; }

    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }

    inline float readInt (int d) const noexcept { return buf[(size_t) ((w - d) & mask)]; }

    inline float readLinear (float d) const noexcept
    {
        const int di = (int) d;
        const float f = d - (float) di;
        const float a = buf[(size_t) ((w - di) & mask)];
        const float b = buf[(size_t) ((w - di - 1) & mask)];
        return a + (b - a) * f;
    }

    /** 4-point Hermite interpolation (requires d >= 2). */
    inline float readCubic (float d) const noexcept
    {
        const int di = (int) d;
        const float f = d - (float) di;
        const float xm1 = buf[(size_t) ((w - di + 1) & mask)];
        const float x0  = buf[(size_t) ((w - di) & mask)];
        const float x1  = buf[(size_t) ((w - di - 1) & mask)];
        const float x2  = buf[(size_t) ((w - di - 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

//==============================================================================
/** Topology-preserving one-pole low-pass. */
struct OnePoleLP
{
    float z = 0.0f, g = 1.0f;
    void setCutoff (float fc, float fs) noexcept
    {
        const float wc = std::tan (kPi * clampf (fc, 1.0f, 0.49f * fs) / fs);
        g = wc / (1.0f + wc);
    }
    inline float process (float x) noexcept
    {
        const float v = (x - z) * g;
        const float y = v + z;
        z = y + v;
        return y;
    }
    void reset() noexcept { z = 0.0f; }
};

/** Cytomic/Simper TPT state-variable filter. */
struct SVF
{
    float ic1 = 0.0f, ic2 = 0.0f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.414f;
    void set (float fc, float q, float fs) noexcept
    {
        const float g = std::tan (kPi * clampf (fc, 5.0f, 0.49f * fs) / fs);
        k  = 1.0f / std::max (0.05f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    inline void tick (float v0, float& lp, float& bp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
    inline float lp (float x) noexcept { float l, b, h; tick (x, l, b, h); return l; }
    inline float hp (float x) noexcept { float l, b, h; tick (x, l, b, h); return h; }
    inline float bp (float x) noexcept { float l, b, h; tick (x, l, b, h); return b; }
    void reset() noexcept { ic1 = ic2 = 0.0f; }
};

/** Simple RBJ-style shelf built from a one-pole split (cheap, smooth, no resonance). */
struct ShelfSplit
{
    OnePoleLP lp;
    float gainLow = 1.0f, gainHigh = 1.0f;
    inline float process (float x) noexcept { const float l = lp.process (x); return gainLow * l + gainHigh * (x - l); }
    void reset() noexcept { lp.reset(); }
};

struct DCBlocker
{
    float x1 = 0.0f, y1 = 0.0f, r = 0.9995f;
    void prepare (float fs) noexcept { r = 1.0f - (kTwoPi * 8.0f / fs); }
    inline float process (float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() noexcept { x1 = y1 = 0.0f; }
};

//==============================================================================
/** Schroeder/lattice allpass on a modulatable delay. */
struct Allpass
{
    DelayLine line;
    float delay = 10.0f, g = 0.5f;
    void allocate (int maxSamples) { line.allocate (maxSamples + 8); }
    void clear() noexcept { line.clear(); }
    inline float process (float x) noexcept
    {
        const float d = line.readLinear (delay);
        const float v = x + g * d;
        line.push (v);
        return d - g * v;
    }
    inline float processMod (float x, float dly) noexcept
    {
        const float d = line.readLinear (dly);
        const float v = x + g * d;
        line.push (v);
        return d - g * v;
    }
};

//==============================================================================
/** Antiderivative anti-aliased tanh (1st order ADAA) — alias suppression for saturation
    without the latency of oversampling. */
struct ADAATanh
{
    float x1 = 0.0f, F1 = 0.0f;
    static inline float logCosh (float x) noexcept
    {
        const float ax = std::abs (x);
        return ax + std::log1p (std::exp (-2.0f * ax)) - 0.69314718f;
    }
    inline float process (float x) noexcept
    {
        x = clampf (x, -12.0f, 12.0f);
        const float F = logCosh (x);
        const float d = x - x1;
        float y;
        if (std::abs (d) < 1.0e-3f) y = fastTanh (0.5f * (x + x1));
        else                        y = (F - F1) / d;
        x1 = x; F1 = F;
        return y;
    }
    void reset() noexcept { x1 = 0.0f; F1 = 0.0f; }
};

/** 1st-order ADAA hard clipper (digital overload without fold-back aliasing). */
struct ADAAHardClip
{
    float x1 = 0.0f, F1 = 0.0f;
    static inline float F (float x) noexcept { const float ax = std::abs (x); return ax <= 1.0f ? 0.5f * x * x : ax - 0.5f; }
    inline float process (float x) noexcept
    {
        const float Fx = F (x);
        const float d = x - x1;
        float y;
        if (std::abs (d) < 1.0e-4f) y = clampf (0.5f * (x + x1), -1.0f, 1.0f);
        else                        y = (Fx - F1) / d;
        x1 = x; F1 = Fx;
        return y;
    }
    void reset() noexcept { x1 = 0.0f; F1 = 0.0f; }
};

//==============================================================================
/** RBJ biquad (transposed direct form II): low shelf, peaking bell, high shelf. */
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
    bool active = false;

    void setPeak (float fs, float f, float q, float gainDb) noexcept
    {
        active = std::abs (gainDb) > 0.01f;
        const float A = std::pow (10.0f, gainDb / 40.0f), w = kTwoPi * clampf (f, 10.0f, 0.45f * fs) / fs;
        const float al = std::sin (w) / (2.0f * q), c = std::cos (w);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setShelf (float fs, float f, float gainDb, bool high) noexcept
    {
        active = std::abs (gainDb) > 0.01f;
        const float A = std::pow (10.0f, gainDb / 40.0f), w = kTwoPi * clampf (f, 10.0f, 0.45f * fs) / fs;
        const float c = std::cos (w), al = std::sin (w) * 0.5f * std::sqrt (2.0f), sq = 2.0f * std::sqrt (A) * al;
        if (high) set (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
                       (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
        else      set (A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
                       (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
    }
    inline float process (float x) noexcept
    {
        if (! active) return x;
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0.0f; }
private:
    void set (float nb0, float nb1, float nb2, float na0, float na1, float na2) noexcept
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }
};

//==============================================================================
/** Output stereo stage shared by both engines: Width (M/S), Wide (side boost + decorrelated
    mid-to-side, pushes the image outside the speakers) and Pan (stereo fold to one side). */
struct StereoStage
{
    Allpass dec[2];
    void prepare (float fs)
    {
        for (auto& a : dec) a.allocate ((int) (0.02f * fs));
        dec[0].delay = std::round (0.0071f * fs); dec[0].g = 0.6f;
        dec[1].delay = std::round (0.0113f * fs); dec[1].g = 0.55f;
    }
    void clear() noexcept { for (auto& a : dec) a.clear(); }
    inline void process (float m, float s, float width, float wide, float pan, float& l, float& r) noexcept
    {
        float sd = s * width * (1.0f + wide);
        if (wide > 1.0e-4f) sd += wide * 0.35f * dec[1].process (dec[0].process (m));
        l = m + sd; r = m - sd;
        if (pan > 0.0f)      { r += l * pan;  l *= 1.0f - pan; }
        else if (pan < 0.0f) { l += r * -pan; r *= 1.0f + pan; }
    }
};

//==============================================================================
/** In-place normalised fast Walsh–Hadamard transform (N = 2, 4, 8, 16). Orthonormal => lossless. */
inline void hadamard (float* v, int n) noexcept
{
    for (int h = 1; h < n; h <<= 1)
        for (int i = 0; i < n; i += h << 1)
            for (int j = i; j < i + h; ++j)
            {
                const float a = v[j], b = v[j + h];
                v[j] = a + b; v[j + h] = a - b;
            }
    const float s = 1.0f / std::sqrt ((float) n);
    for (int i = 0; i < n; ++i) v[i] *= s;
}

//==============================================================================
/** Modulation source with several characters. Output in [-1, 1]. */
struct ModSource
{
    enum Type { Sine = 0, Random, Chaotic, Chorus, None };
    Type type = Sine;
    float phase = 0.0f, inc = 0.0f;
    float rA = 0.0f, rB = 0.0f, rPhase = 0.0f;   // smooth random segment
    float chaos = 0.37f;
    Rng rng;

    void setup (Type t, uint32_t seed, float phase0) noexcept { type = t; rng.seed (seed); phase = phase0; rA = rng.bi(); rB = rng.bi(); chaos = 0.2f + 0.6f * rng.uni(); }
    void setRate (float hz, float fs) noexcept { inc = hz / fs; }

    inline float next() noexcept
    {
        switch (type)
        {
            case Sine:
            case Chorus:
                phase += inc; if (phase >= 1.0f) phase -= 1.0f;
                return fastSin01 (phase);
            case Random:
            {
                rPhase += inc;
                if (rPhase >= 1.0f) { rPhase -= 1.0f; rA = rB; rB = rng.bi(); }
                const float t = rPhase * rPhase * (3.0f - 2.0f * rPhase);
                return lerp (rA, rB, t);
            }
            case Chaotic:
            {
                // logistic map drives both target and segment speed: irregular, occasionally jumpy motion
                rPhase += inc * (0.5f + 1.5f * chaos);
                if (rPhase >= 1.0f)
                {
                    rPhase -= 1.0f;
                    chaos = 3.91f * chaos * (1.0f - chaos);
                    if (chaos < 0.01f || chaos > 0.99f) chaos = 0.3f + 0.4f * rng.uni();
                    rA = rB;
                    rB = clampf ((chaos * 2.0f - 1.0f) * 1.2f + 0.25f * rng.bi(), -1.0f, 1.0f);
                }
                const float t = rPhase * rPhase * (3.0f - 2.0f * rPhase);
                return lerp (rA, rB, t);
            }
            case None:
            default: return 0.0f;
        }
    }

    /** Control-rate version of next(): the source is evaluated once every kSlowStep samples
        and linearly interpolated in between (identical motion for LFOs well below 1 kHz,
        ~10x cheaper per call). Same phase advance per call as next(). */
    static constexpr int kSlowStep = 16;
    int slowLeft = 0;
    float slowVal = 0.0f, slowStep = 0.0f;
    inline float nextSlow() noexcept
    {
        if (slowLeft == 0)
        {
            const float i0 = inc;
            inc *= (float) kSlowStep;
            const float target = next();
            inc = i0;
            slowStep = (target - slowVal) * (1.0f / (float) kSlowStep);
            slowLeft = kSlowStep;
        }
        --slowLeft;
        slowVal += slowStep;
        return slowVal;
    }
};

} // namespace udv
