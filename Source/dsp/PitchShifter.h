// UDIVLAIZER — dual-grain delay-line pitch shifter (forward and reverse).
// The read offset d advances by (1 - ratio) each sample and wraps inside the window W;
// two grains half a window apart are crossfaded with sin^2 windows (sum = 1).
// A negative ratio plays grains backwards (Reverse Pitch).
#pragma once

#include "DspUtils.h"

namespace udv
{
class PitchShifter
{
public:
    void allocate (int maxWindowSamples)
    {
        buf.allocate (maxWindowSamples + 16);
        maxWin = (float) maxWindowSamples;
    }
    void clear() noexcept { buf.clear(); d = 0.0f; }

    void setWindow (float samples) noexcept { targetWin = clampf (samples, 64.0f, maxWin); }
    void setRatio (float r) noexcept { ratio = r; }
    float getLatency() const noexcept { return 0.5f * win; }

    inline float process (float x) noexcept
    {
        buf.push (x);
        // window follows its target slowly to avoid grain-size jumps
        win += (targetWin - win) * 0.0005f;
        if (win < 64.0f) win = targetWin;

        d += 1.0f - ratio;
        while (d >= win) d -= win;
        while (d < 0.0f) d += win;

        float d2 = d + 0.5f * win;
        if (d2 >= win) d2 -= win;

        // sin^2 windows half a period apart sum to exactly 1: one sine per sample is enough
        const float s1 = fastSin01 (0.5f * d / win);   // sin(pi p)
        const float w1 = s1 * s1, w2 = 1.0f - w1;
        return buf.readLinear (d + 1.0f) * w1 + buf.readLinear (d2 + 1.0f) * w2;
    }

private:
    DelayLine buf;
    float d = 0.0f, win = 0.0f, targetWin = 2048.0f, ratio = 1.0f, maxWin = 4096.0f;
};

} // namespace udv
