// UDIVLAIZER — interactive graphs implementation.
#include "Graphs.h"
#include "../PluginProcessor.h"
#include <complex>

namespace udv
{
float decayAtFrequency (float f, float decay, float bassMult, float xover, float shelfDb, float highFreq, float hfDamp)
{
    // per-pass magnitude of the tank's 3-band split (one-pole TPT ~ analogue prototypes) at a 50 ms loop
    using C = std::complex<float>;
    const float L = 0.05f;
    const float rt = std::max (0.05f, decay * 1.12f);
    const float hfMul = std::pow (10.0f, shelfDb / 20.0f);
    auto g = [L] (float r) { return std::pow (10.0f, -3.0f * L / std::max (0.02f, r)); };
    const float gL = g (rt * bassMult), gM = g (rt), gH = g (rt * hfMul);
    const C j (0.0f, 1.0f);
    const C lpX = 1.0f / (1.0f + j * (f / std::max (10.0f, xover)));
    const C hpX = 1.0f - lpX;
    const C lpH = 1.0f / (1.0f + j * (f / std::max (xover * 1.2f, highFreq)));
    C h = gL * lpX + hpX * (gM * lpH + gH * (1.0f - lpH));
    if (hfDamp > 0.001f)
        h *= 1.0f / (1.0f + j * (f / (20000.0f * std::pow (0.06f, hfDamp))));
    const float m = std::max (1.0e-6f, std::abs (h));
    if (m >= 0.99999f) return 70.0f;
    return juce::jlimit (0.05f, 70.0f, -3.0f * L / std::log10 (m) / 1.12f);
}

//==============================================================================
DecayCurveEditor::DecayCurveEditor (UdivlaizerProcessor& p) : proc (p)
{
    setTooltip (ru ("Кривая затухания по частотам (RT60).\nТяни точки: LOW — частота раздела и множитель низов, MID — общее Decay, HIGH — частота и затухание верхов.\nДвойной клик по точке — сброс."));
    startTimerHz (30);
}

juce::Rectangle<float> DecayCurveEditor::plotArea() const { return getLocalBounds().toFloat().reduced (10.0f, 14.0f).withTrimmedTop (4.0f); }

float DecayCurveEditor::xForFreq (float f) const
{
    const auto a = plotArea();
    return a.getX() + a.getWidth() * std::log (f / 20.0f) / std::log (1000.0f);
}
float DecayCurveEditor::freqForX (float x) const
{
    const auto a = plotArea();
    return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth()));
}
float DecayCurveEditor::yForRt (float rt) const
{
    const auto a = plotArea();
    const float u = std::log (rt / 0.1f) / std::log (700.0f);    // 0.1 s .. 70 s
    return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, u);
}
float DecayCurveEditor::rtForY (float y) const
{
    const auto a = plotArea();
    return 0.1f * std::pow (700.0f, juce::jlimit (0.0f, 1.0f, (a.getBottom() - y) / a.getHeight()));
}

juce::Point<float> DecayCurveEditor::handlePos (int h) const
{
    const auto& prm = proc.getParams();
    const float dec = prm.rvDecay->load();
    switch (h)
    {
        case 0:  return { xForFreq (prm.rvBassXover->load()), yForRt (dec * prm.rvBassMult->load()) };
        case 1:  return { xForFreq (1000.0f), yForRt (dec) };
        default: return { xForFreq (prm.rvHighFreq->load()), yForRt (dec * std::pow (10.0f, prm.rvHighShelf->load() / 20.0f)) };
    }
}

int DecayCurveEditor::handleAt (juce::Point<float> p) const
{
    for (int h = 0; h < 3; ++h) if (handlePos (h).getDistanceFrom (p) < 11.0f) return h;
    return -1;
}

void DecayCurveEditor::setParam (const char* id, float v)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void DecayCurveEditor::timerCallback()
{
    if (! isShowing()) return;   // hidden (other curve tab / overlay / minimised): no polling work
    const auto& prm = proc.getParams();
    const float key = prm.rvDecay->load() * 3.1f + prm.rvBassMult->load() * 7.3f + prm.rvBassXover->load() * 0.013f
                    + prm.rvHighShelf->load() * 1.7f + prm.rvHighFreq->load() * 0.0011f + prm.rvHfDamp->load() * 5.0f
                    + prm.rvFreeze->load() * 11.0f + prm.rvOn->load() * 13.0f;
    if (key != lastKey) { lastKey = key; repaint(); }
}

void DecayCurveEditor::paint (juce::Graphics& g)
{
    const auto& prm = proc.getParams();
    const bool on = prm.rvOn->load() > 0.5f;
    const bool frozen = prm.rvFreeze->load() > 0.5f;
    const float alpha = on ? 1.0f : 0.4f;
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.30f));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    const auto a = plotArea();
    g.setFont (theme::mono (8.5f));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        const float x = xForFreq (f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (theme::textFaint);
        g.drawText (f < 1000.0f ? "100" : (f < 10000.0f ? "1k" : "10k"), juce::Rectangle<float> (x - 15.0f, a.getBottom() + 1.0f, 30.0f, 11.0f), juce::Justification::centred, false);
    }
    for (float t : { 1.0f, 10.0f })
    {
        const float y = yForRt (t);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        g.setColour (theme::textFaint);
        g.drawText (t < 5.0f ? "1s" : "10s", juce::Rectangle<float> (a.getX() + 1.0f, y - 11.0f, 30.0f, 10.0f), juce::Justification::left, false);
    }
    g.setFont (theme::caps (8.0f, 0.2f));
    g.setColour (theme::textDim);
    g.drawText (frozen ? "DECAY CURVE  -  FROZEN" : "DECAY CURVE", b.reduced (10.0f, 3.0f).removeFromTop (11.0f), juce::Justification::left, false);

    // curve
    juce::Path curve, fill;
    const int N = 90;
    for (int i = 0; i <= N; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / (float) N);
        const float rt = frozen ? 70.0f : decayAtFrequency (f, prm.rvDecay->load(), prm.rvBassMult->load(), prm.rvBassXover->load(),
                                                           prm.rvHighShelf->load(), prm.rvHighFreq->load(), prm.rvHfDamp->load());
        const juce::Point<float> pt (xForFreq (f), yForRt (rt));
        if (i == 0) { curve.startNewSubPath (pt); fill.startNewSubPath (pt.x, a.getBottom()); }
        else curve.lineTo (pt);
        fill.lineTo (pt);
    }
    fill.lineTo (a.getRight(), a.getBottom()); fill.closeSubPath();
    const auto c1 = frozen ? theme::frost : theme::rvHot1, c2 = frozen ? theme::frost.darker (0.3f) : theme::rvHot2;
    g.setGradientFill (juce::ColourGradient (c1.withAlpha (0.20f * alpha), 0, a.getY(), c1.withAlpha (0.0f), 0, a.getBottom(), false));
    g.fillPath (fill);
    g.setColour (c1.withAlpha (0.15f * alpha));
    g.strokePath (curve, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (c2.withMultipliedAlpha (alpha), a.getX(), 0, c1.withMultipliedAlpha (alpha), a.getRight(), 0, false));
    g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // handles
    static const char* names[3] = { "LOW", "MID", "HIGH" };
    for (int h = 0; h < 3; ++h)
    {
        const auto p = handlePos (h);
        const bool hot = h == hover || h == dragging;
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
        g.setColour (c1.withAlpha ((hot ? 1.0f : 0.8f) * alpha));
        g.drawEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f, hot ? 2.0f : 1.4f);
        if (hot)
        {
            g.setColour (c1.withAlpha (0.2f));
            g.fillEllipse (p.x - 10.0f, p.y - 10.0f, 20.0f, 20.0f);
            juce::String txt;
            if (h == 0)      txt = juce::String ("x") + juce::String (prm.rvBassMult->load(), 2) + "  <" + juce::String (juce::roundToInt (prm.rvBassXover->load())) + " Hz";
            else if (h == 1) txt = juce::String (prm.rvDecay->load(), 2) + " s";
            else             txt = juce::String (prm.rvHighShelf->load(), 1) + " dB  >" + juce::String (prm.rvHighFreq->load() / 1000.0f, 1) + " k";
            g.setFont (theme::mono (9.0f, true));
            g.setColour (theme::text);
            auto tb = juce::Rectangle<float> (p.x - 50.0f, p.y - 22.0f, 100.0f, 12.0f).constrainedWithin (b.reduced (2.0f));
            g.drawText (txt, tb, juce::Justification::centred, false);
        }
        else
        {
            g.setFont (theme::caps (7.0f, 0.1f));
            g.setColour (theme::textFaint);
            g.drawText (names[h], juce::Rectangle<float> (p.x - 15.0f, p.y + 6.0f, 30.0f, 9.0f), juce::Justification::centred, false);
        }
    }
}

void DecayCurveEditor::mouseMove (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h != hover) { hover = h; setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
}
void DecayCurveEditor::mouseExit (const juce::MouseEvent&) { hover = -1; repaint(); }

void DecayCurveEditor::mouseDown (const juce::MouseEvent& e)
{
    dragging = handleAt (e.position);
    if (dragging < 0) return;
    if (auto* um = proc.apvts.undoManager) um->beginNewTransaction ("Decay curve");
    static const char* ids0[] = { ids::rvBassXover, ids::rvBassMult };
    static const char* ids2[] = { ids::rvHighFreq, ids::rvHighShelf };
    if (dragging == 0) for (auto id : ids0) proc.apvts.getParameter (id)->beginChangeGesture();
    if (dragging == 1) proc.apvts.getParameter (ids::rvDecay)->beginChangeGesture();
    if (dragging == 2) for (auto id : ids2) proc.apvts.getParameter (id)->beginChangeGesture();
}

void DecayCurveEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const auto& prm = proc.getParams();
    const float dec = prm.rvDecay->load();
    const float rt = rtForY (e.position.y);
    if (dragging == 0)
    {
        setParam (ids::rvBassXover, juce::jlimit (50.0f, 2000.0f, freqForX (e.position.x)));
        setParam (ids::rvBassMult, juce::jlimit (0.25f, 4.0f, rt / dec));
    }
    else if (dragging == 1)
        setParam (ids::rvDecay, juce::jlimit (0.1f, 70.0f, rt));
    else
    {
        setParam (ids::rvHighFreq, juce::jlimit (500.0f, 20000.0f, freqForX (e.position.x)));
        setParam (ids::rvHighShelf, juce::jlimit (-24.0f, 0.0f, 20.0f * std::log10 (std::max (1.0e-3f, rt / dec))));
    }
    repaint();
}

void DecayCurveEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragging == 0) for (auto id : { ids::rvBassXover, ids::rvBassMult }) proc.apvts.getParameter (id)->endChangeGesture();
    if (dragging == 1) proc.apvts.getParameter (ids::rvDecay)->endChangeGesture();
    if (dragging == 2) for (auto id : { ids::rvHighFreq, ids::rvHighShelf }) proc.apvts.getParameter (id)->endChangeGesture();
    dragging = -1;
}

void DecayCurveEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    auto reset = [this] (const char* id) { if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); } };
    if (h == 0) { reset (ids::rvBassXover); reset (ids::rvBassMult); }
    if (h == 1) reset (ids::rvDecay);
    if (h == 2) { reset (ids::rvHighFreq); reset (ids::rvHighShelf); }
}

//==============================================================================
namespace
{
    const char* eqF[3] = { ids::rvEqLowF, ids::rvEqMidF, ids::rvEqHighF };
    const char* eqG[3] = { ids::rvEqLowG, ids::rvEqMidG, ids::rvEqHighG };
    constexpr float kEqRange = 15.0f;   // plot +-15 dB
}

EqCurveEditor::EqCurveEditor (UdivlaizerProcessor& p) : proc (p)
{
    setTooltip (ru ("Красящий эквалайзер реверберации (после хвоста, сухой сигнал не трогает).\n")
              + ru ("Тяни точки: LOW — низкая полка, MID — колокол, HIGH — высокая полка (влево-вправо = частота, вверх-вниз = усиление).\n")
              + ru ("Пунктир — вклад Distance (поглощение воздуха). Двойной клик по точке — сброс."));
    startTimerHz (30);
}

float EqCurveEditor::responseDb (UdivlaizerProcessor& p, float f)
{
    const auto& prm = p.getParams();
    const float fs = 48000.0f, dist = prm.distance->load();
    Biquad lo, mid, hi;
    lo.setShelf (fs, prm.rvEqLowF->load(), prm.rvEqLowG->load(), false);
    mid.setPeak (fs, prm.rvEqMidF->load(), 0.8f, prm.rvEqMidG->load());
    hi.setShelf (fs, prm.rvEqHighF->load(), prm.rvEqHighG->load() - 9.0f * dist, true);
    const std::complex<float> z = std::polar (1.0f, -kTwoPi * f / fs);   // z^-1
    auto H = [&] (const Biquad& b) { return (b.b0 + b.b1 * z + b.b2 * z * z) / (1.0f + b.a1 * z + b.a2 * z * z); };
    std::complex<float> h = H (lo) * H (mid) * H (hi);
    const float tilt = prm.rvEqTilt->load();
    if (std::abs (tilt) > 0.01f)
    {
        const float a = std::exp (-kTwoPi * 1000.0f / fs);
        const std::complex<float> lp = (1.0f - a) / (1.0f - a * z);
        h *= dbToGain (-0.5f * tilt) * lp + dbToGain (0.5f * tilt) * (1.0f - lp);
    }
    return 20.0f * std::log10 (std::max (1.0e-6f, std::abs (h)));
}

juce::Rectangle<float> EqCurveEditor::plotArea() const { return getLocalBounds().toFloat().reduced (10.0f, 14.0f).withTrimmedTop (4.0f); }
float EqCurveEditor::xForFreq (float f) const { const auto a = plotArea(); return a.getX() + a.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); }
float EqCurveEditor::freqForX (float x) const { const auto a = plotArea(); return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth())); }
float EqCurveEditor::yForDb (float db) const { const auto a = plotArea(); return a.getCentreY() - a.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, db / kEqRange); }
float EqCurveEditor::dbForY (float y) const { const auto a = plotArea(); return juce::jlimit (-12.0f, 12.0f, (a.getCentreY() - y) / (a.getHeight() * 0.5f) * kEqRange); }

juce::Point<float> EqCurveEditor::handlePos (int h) const
{
    const auto& prm = proc.getParams();
    const std::atomic<float>* f[3] = { prm.rvEqLowF, prm.rvEqMidF, prm.rvEqHighF };
    const std::atomic<float>* gg[3] = { prm.rvEqLowG, prm.rvEqMidG, prm.rvEqHighG };
    h = juce::jlimit (0, 2, h);
    return { xForFreq (f[h]->load()), yForDb (gg[h]->load()) };
}

int EqCurveEditor::handleAt (juce::Point<float> p) const
{
    int best = -1; float bd = 12.0f;
    for (int h = 0; h < 3; ++h) { const float d = handlePos (h).getDistanceFrom (p); if (d < bd) { bd = d; best = h; } }
    return best;
}

void EqCurveEditor::setParam (const char* id, float v)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void EqCurveEditor::timerCallback()
{
    if (! isShowing()) return;   // hidden (other curve tab / overlay / minimised): no polling work
    const auto& prm = proc.getParams();
    const float key = prm.rvEqLowF->load() * 0.011f + prm.rvEqLowG->load() * 3.1f + prm.rvEqMidF->load() * 0.0013f + prm.rvEqMidG->load() * 5.3f
                    + prm.rvEqHighF->load() * 0.00071f + prm.rvEqHighG->load() * 7.7f + prm.rvEqTilt->load() * 11.0f + prm.rvEqMode->load() * 13.0f
                    + prm.distance->load() * 17.0f + prm.rvOn->load() * 19.0f;
    if (key != lastKey) { lastKey = key; repaint(); }
}

void EqCurveEditor::paint (juce::Graphics& g)
{
    const auto& prm = proc.getParams();
    const bool on = prm.rvOn->load() > 0.5f;
    const float alpha = on ? 1.0f : 0.4f;
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.30f));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
    const auto a = plotArea();
    g.setFont (theme::mono (8.5f));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        const float x = xForFreq (f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (theme::textFaint);
        g.drawText (f < 1000.0f ? "100" : (f < 10000.0f ? "1k" : "10k"), juce::Rectangle<float> (x - 15.0f, a.getBottom() + 1.0f, 30.0f, 11.0f), juce::Justification::centred, false);
    }
    for (float db : { -12.0f, 0.0f, 12.0f })
    {
        const float y = yForDb (db);
        g.setColour (juce::Colours::white.withAlpha (db == 0.0f ? 0.10f : 0.04f));
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
    }
    static const char* modeNames[3] = { "STEREO", "MID", "SIDE" };
    g.setFont (theme::caps (8.0f, 0.2f));
    g.setColour (theme::textDim);
    g.drawText (juce::String ("COLOUR EQ  -  ") + modeNames[juce::jlimit (0, 2, (int) prm.rvEqMode->load())], b.reduced (10.0f, 3.0f).removeFromTop (11.0f), juce::Justification::left, false);

    // Distance contribution (air absorption) as a dashed reference
    const float dist = prm.distance->load();
    const int N = 120;
    juce::Path curve, fill;
    for (int i = 0; i <= N; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / (float) N);
        const juce::Point<float> pt (xForFreq (f), yForDb (responseDb (proc, f)));
        if (i == 0) { curve.startNewSubPath (pt); fill.startNewSubPath (pt.x, yForDb (0.0f)); }
        else curve.lineTo (pt);
        fill.lineTo (pt);
    }
    fill.lineTo (a.getRight(), yForDb (0.0f)); fill.closeSubPath();
    const auto c1 = theme::rvHot1, c2 = theme::rose;
    g.setColour (c1.withAlpha (0.12f * alpha));
    g.fillPath (fill);
    g.setColour (c1.withAlpha (0.15f * alpha));
    g.strokePath (curve, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (c1.withMultipliedAlpha (alpha), a.getX(), 0, c2.withMultipliedAlpha (alpha), a.getRight(), 0, false));
    g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (dist > 0.01f)
    {
        juce::Path air;
        for (int i = 0; i <= N; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / (float) N);
            Biquad hs; hs.setShelf (48000.0f, prm.rvEqHighF->load(), -9.0f * dist, true);
            const std::complex<float> z = std::polar (1.0f, -kTwoPi * f / 48000.0f);
            const float db = 20.0f * std::log10 (std::abs ((hs.b0 + hs.b1 * z + hs.b2 * z * z) / (1.0f + hs.a1 * z + hs.a2 * z * z)));
            const juce::Point<float> pt (xForFreq (f), yForDb (db));
            if (i == 0) air.startNewSubPath (pt); else air.lineTo (pt);
        }
        juce::Path dashed; const float dl[] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, air, dl, 2);
        g.setColour (theme::spHot1.withAlpha (0.75f * alpha));
        g.fillPath (dashed);
    }

    static const char* names[3] = { "LOW", "MID", "HIGH" };
    for (int h = 0; h < 3; ++h)
    {
        const auto p = handlePos (h);
        const bool hot = h == hover || h == dragging;
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
        g.setColour (c1.withAlpha ((hot ? 1.0f : 0.8f) * alpha));
        g.drawEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f, hot ? 2.0f : 1.4f);
        if (hot)
        {
            g.setColour (c1.withAlpha (0.2f));
            g.fillEllipse (p.x - 10.0f, p.y - 10.0f, 20.0f, 20.0f);
            auto* fp = proc.apvts.getParameter (eqF[h]);
            auto* gp = proc.apvts.getParameter (eqG[h]);
            g.setFont (theme::mono (9.0f, true));
            g.setColour (theme::text);
            auto tb = juce::Rectangle<float> (p.x - 60.0f, p.y - 22.0f, 120.0f, 12.0f).constrainedWithin (b.reduced (2.0f));
            g.drawText (fp->getCurrentValueAsText() + "  " + gp->getCurrentValueAsText(), tb, juce::Justification::centred, false);
        }
        else
        {
            g.setFont (theme::caps (7.0f, 0.1f));
            g.setColour (theme::textFaint);
            g.drawText (names[h], juce::Rectangle<float> (p.x - 15.0f, p.y + 6.0f, 30.0f, 9.0f), juce::Justification::centred, false);
        }
    }
}

void EqCurveEditor::mouseMove (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h != hover) { hover = h; setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
}
void EqCurveEditor::mouseExit (const juce::MouseEvent&) { hover = -1; repaint(); }

void EqCurveEditor::mouseDown (const juce::MouseEvent& e)
{
    dragging = handleAt (e.position);
    if (dragging < 0) return;
    if (auto* um = proc.apvts.undoManager) um->beginNewTransaction ("Reverb EQ");
    proc.apvts.getParameter (eqF[dragging])->beginChangeGesture();
    proc.apvts.getParameter (eqG[dragging])->beginChangeGesture();
}

void EqCurveEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    static const float lo[3] = { 20.0f, 150.0f, 1500.0f }, hi[3] = { 1000.0f, 8000.0f, 16000.0f };
    setParam (eqF[dragging], juce::jlimit (lo[dragging], hi[dragging], freqForX (e.position.x)));
    setParam (eqG[dragging], dbForY (e.position.y));
    repaint();
}

void EqCurveEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
    {
        proc.apvts.getParameter (eqF[dragging])->endChangeGesture();
        proc.apvts.getParameter (eqG[dragging])->endChangeGesture();
    }
    dragging = -1;
}

void EqCurveEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h < 0) return;
    for (auto id : { eqF[h], eqG[h] })
        if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
}

//==============================================================================
EchoTimeline::EchoTimeline (UdivlaizerProcessor& p) : proc (p)
{
    setTooltip (ru ("Таймлайн эхо: первая черта — исходный звук, дальше каждое повторение (высота = громкость) на сетке долей. Видно Groove, Accent, Rhythm и Quad."));
    startTimerHz (20);
}

void EchoTimeline::timerCallback()
{
    if (! isShowing()) return;   // hidden (other curve tab / overlay / minimised): no polling work
    const auto& prm = proc.getParams();
    float key = proc.telemetry.delayTimeMs.load() * 0.37f + prm.dlFeedback->load() * 11.0f + prm.dlGroove->load() * 13.0f + prm.dlAccent->load() * 17.0f
              + prm.dlStyle->load() * 19.0f + prm.dlRhythm->load() * 23.0f + prm.dlRepeats->load() * 29.0f + prm.dlShape->load() * 31.0f
              + prm.dlFeel->load() * 37.0f + prm.dlFreeze->load() * 41.0f + prm.dlOn->load() * 43.0f + (float) proc.telemetry.bpm.load() * 0.01f;
    for (int i = 0; i < 4; ++i) key += prm.tapOn[i]->load() * (float) (47 + i) + prm.tapRatio[i]->load() * (float) (53 + i) + prm.tapLevel[i]->load() * (float) (59 + i);
    if (key != lastKey) { lastKey = key; repaint(); }
}

void EchoTimeline::paint (juce::Graphics& g)
{
    const auto& prm = proc.getParams();
    const bool on = prm.dlOn->load() > 0.5f;
    const bool frozen = prm.dlFreeze->load() > 0.5f;
    const float alpha = on ? 1.0f : 0.4f;
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.30f));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

    auto dp = prm.delay (proc.telemetry.bpm.load());
    dp.timeMs = proc.telemetry.delayTimeMs.load();
    float times[32], levels[32];
    const int n = computeEchoTimeline (dp, times, levels, 32);
    const int shown = std::max (1, std::min (n, dp.style == (int) DelayStyle::Rhythm ? 16 : 8));
    const float span = std::max (50.0f, times[shown - 1] * 1.08f);

    auto a = b.reduced (12.0f, 8.0f).withTrimmedTop (10.0f);
    const float beatMs = (float) (60000.0 / std::max (20.0, proc.telemetry.bpm.load()));
    for (int k = 0; k * beatMs < span && k < 64; ++k)
    {
        const float x = a.getX() + a.getWidth() * (float) k * beatMs / span;
        g.setColour (juce::Colours::white.withAlpha (k % 4 == 0 ? 0.10f : 0.045f));
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
    }
    g.setFont (theme::caps (8.0f, 0.2f));
    g.setColour (theme::textDim);
    g.drawText (frozen ? "ECHOES  -  FROZEN LOOP" : "ECHOES", b.reduced (10.0f, 3.0f).removeFromTop (11.0f), juce::Justification::left, false);
    g.setFont (theme::mono (8.5f));
    g.setColour (theme::textFaint);
    g.drawText (juce::String (juce::roundToInt (dp.timeMs)) + " ms", b.reduced (10.0f, 3.0f).removeFromTop (11.0f), juce::Justification::right, false);

    // dry hit
    g.setColour (theme::text.withAlpha (0.85f * alpha));
    g.fillRoundedRectangle (a.getX() - 1.0f, a.getY(), 2.5f, a.getHeight(), 1.0f);
    float mx = 0.0f; for (int k = 0; k < shown; ++k) mx = std::max (mx, levels[k]);
    for (int k = 0; k < shown; ++k)
    {
        const float x = a.getX() + a.getWidth() * times[k] / span;
        const float lv = mx > 0.0f ? levels[k] / mx : 0.0f;
        const float db = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (lv, -40.0f) / 40.0f);
        const float h = a.getHeight() * (0.06f + 0.94f * db);
        const auto col = (frozen ? theme::frost : theme::dlHot1.interpolatedWith (theme::dlHot2, (float) k / (float) std::max (1, shown - 1))).withMultipliedAlpha (alpha);
        g.setColour (col.withAlpha (0.18f * alpha));
        g.fillRoundedRectangle (x - 3.5f, a.getBottom() - h, 7.0f, h, 2.0f);
        g.setColour (col);
        g.fillRoundedRectangle (x - 1.2f, a.getBottom() - h, 2.4f, h, 1.0f);
    }
}
} // namespace udv
