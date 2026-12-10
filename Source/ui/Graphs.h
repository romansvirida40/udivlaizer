// UDIVLAIZER — interactive graphs: frequency-dependent decay curve, echo time-line.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

class UdivlaizerProcessor;

namespace udv
{
/** RT60 as a function of frequency for the current reverb settings (same model as the tank). */
float decayAtFrequency (float f, float decay, float bassMult, float xover, float shelfDb, float highFreq, float hfDamp);

/** Decay-rate curve editor: drag LOW (crossover / bass multiplier), MID (decay) and HIGH
    (high-frequency corner / high shelf) handles. Double-click a handle to reset it. */
class DecayCurveEditor : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit DecayCurveEditor (UdivlaizerProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::Rectangle<float> plotArea() const;
    float xForFreq (float f) const;
    float freqForX (float x) const;
    float yForRt (float rt) const;
    float rtForY (float y) const;
    juce::Point<float> handlePos (int h) const;
    int handleAt (juce::Point<float> p) const;
    void setParam (const char* id, float realValue);

    UdivlaizerProcessor& proc;
    int hover = -1, dragging = -1;
    float lastKey = -1.0f;
};

/** Reverb colour-EQ editor: low shelf, bell and high shelf handles (x = frequency, y = gain),
    plus Tilt and the Distance air absorption drawn into the response. Mouse-wheel on the bell = Q-free
    gain trim; double-click a handle to reset it. */
class EqCurveEditor : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit EqCurveEditor (UdivlaizerProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    /** Total magnitude response of the reverb colour stage in dB (same filters as the engine). */
    static float responseDb (UdivlaizerProcessor& p, float f);
    /** Hit-test helper (component coordinates) for tests. */
    juce::Point<float> handlePos (int h) const;

private:
    void timerCallback() override;
    juce::Rectangle<float> plotArea() const;
    float xForFreq (float f) const;
    float freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;
    int handleAt (juce::Point<float> p) const;
    void setParam (const char* id, float realValue);

    UdivlaizerProcessor& proc;
    int hover = -1, dragging = -1;
    float lastKey = -1.0f;
};

/** Echo time-line: dry hit + every echo (Groove / Accent / Rhythm / Quad) over a beat grid. */
class EchoTimeline : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit EchoTimeline (UdivlaizerProcessor& p);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    UdivlaizerProcessor& proc;
    float lastKey = -1.0f;
};
} // namespace udv
