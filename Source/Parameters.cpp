// UDIVLAIZER — parameter layout.
#include "Parameters.h"

namespace udv::ids
{
juce::String tapOn (int i)    { return "dl_tap" + juce::String (i + 1) + "_on"; }
juce::String tapRatio (int i) { return "dl_tap" + juce::String (i + 1) + "_time"; }
juce::String tapLevel (int i) { return "dl_tap" + juce::String (i + 1) + "_level"; }
juce::String tapPan (int i)   { return "dl_tap" + juce::String (i + 1) + "_pan"; }
}

namespace udv
{
namespace
{
    struct Div { const char* name; float beats; };
    const Div kDivs[] = {
        { "1/64", 1.0f / 16.0f }, { "1/32T", 1.0f / 12.0f }, { "1/32", 0.125f }, { "1/16T", 1.0f / 6.0f },
        { "1/32D", 0.1875f }, { "1/16", 0.25f }, { "1/8T", 1.0f / 3.0f }, { "1/16D", 0.375f },
        { "1/8", 0.5f }, { "1/4T", 2.0f / 3.0f }, { "1/8D", 0.75f }, { "1/4", 1.0f },
        { "1/2T", 4.0f / 3.0f }, { "1/4D", 1.5f }, { "1/2", 2.0f }, { "1/1T", 8.0f / 3.0f },
        { "1/2D", 3.0f }, { "1/1", 4.0f }, { "2/1", 8.0f }
    };
    struct Ratio { const char* name; float v; };
    const Ratio kRatios[] = {
        { "1/4", 0.25f }, { "1/3", 1.0f / 3.0f }, { "1/2", 0.5f }, { "0.618 golden", 0.618f }, { "2/3", 2.0f / 3.0f },
        { "3/4", 0.75f }, { "1/1", 1.0f }, { "4/3", 4.0f / 3.0f }, { "3/2", 1.5f }, { "1.618 golden", 1.618f }, { "2/1", 2.0f }
    };

    juce::String fmtPct (float v, int)    { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
    juce::String fmtHz (float v, int)     { return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz"; }
    juce::String fmtMs (float v, int)     { return v < 1000.0f ? juce::String (v, v < 10.0f ? 1 : 0) + " ms" : juce::String (v / 1000.0f, 2) + " s"; }
    juce::String fmtSec (float v, int)    { return v < 10.0f ? juce::String (v, 2) + " s" : juce::String (v, 1) + " s"; }
    juce::String fmtDb (float v, int)     { return juce::String (v, 1) + " dB"; }
    juce::String fmtX (float v, int)      { return juce::String (v, 2) + " x"; }
    juce::String fmtRate (float v, int)   { return juce::String (v, v < 1.0f ? 2 : 1) + " Hz"; }
    juce::String fmtSemi (float v, int)   { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " st"; }
    juce::String fmtCents (float v, int)  { return juce::String (v, 1) + " ct"; }
    juce::String fmtBipolar (float v, int){ return (v > 0.0f ? "+" : "") + juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
    juce::String fmtPan (float v, int)
    {
        if (std::abs (v) < 0.01f) return "C";
        return juce::String (juce::roundToInt (std::abs (v) * 100.0f)) + (v < 0.0f ? " L" : " R");
    }

    float parseNumber (const juce::String& t) { return t.retainCharacters ("0123456789.-+").getFloatValue(); }
    float parsePct (const juce::String& t)    { return parseNumber (t) / 100.0f; }
    float parseHz (const juce::String& t)     { const float v = parseNumber (t); return t.containsIgnoreCase ("k") ? v * 1000.0f : v; }
    float parseMs (const juce::String& t)
    {
        const float v = parseNumber (t);
        return (t.containsIgnoreCase (" s") || (t.endsWithIgnoreCase ("s") && ! t.containsIgnoreCase ("ms"))) ? v * 1000.0f : v;
    }

    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
    using Fmt = juce::String (*) (float, int);
    using Parse = float (*) (const juce::String&);

    void addFloat (Layout& l, const juce::String& id, const juce::String& name, juce::NormalisableRange<float> r,
                   float def, Fmt fmt, Parse parse, const juce::String& label = {})
    {
        auto attr = juce::AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([fmt] (float v, int n) { return fmt (v, n); })
                        .withValueFromStringFunction ([parse] (const juce::String& t) { return parse (t); })
                        .withLabel (label);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, attr));
    }

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre, float interval = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    }

    void addChoice (Layout& l, const juce::String& id, const juce::String& name, const juce::StringArray& c, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, c, def));
    }
    void addBool (Layout& l, const juce::String& id, const juce::String& name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }
}

juce::StringArray reverbAlgorithmNames()
{
    juce::StringArray s;
    for (const auto& a : kReverbAlgorithms) s.add (a.name);
    return s;
}
juce::StringArray colorModeNames() { return { "1970s", "1980s", "NOW" }; }
juce::StringArray delayStyleNames() { return { "Single", "Dual", "Ratio", "Ping Pong", "Quad", "Rhythm" }; }
juce::StringArray rhythmPatternNames() { juce::StringArray s; for (const auto& r : kRhythmPatterns) s.add (r.name); return s; }
juce::StringArray delayModeNames()
{
    juce::StringArray s;
    for (const auto& m : kDelayModes) s.add (m.name);
    return s;
}
juce::StringArray tempoDivisionNames() { juce::StringArray s; for (const auto& d : kDivs) s.add (d.name); return s; }
juce::StringArray ratioNames()         { juce::StringArray s; for (const auto& r : kRatios) s.add (r.name); return s; }
juce::StringArray routingNames()       { return { "Parallel", "Reverb > Delay", "Delay > Reverb" }; }

float tempoDivisionBeats (int i) { return kDivs[juce::jlimit (0, (int) std::size (kDivs) - 1, i)].beats; }
float ratioValue (int i)         { return kRatios[juce::jlimit (0, (int) std::size (kRatios) - 1, i)].v; }

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    Layout l;
    using R = juce::NormalisableRange<float>;

    // ---------------- global
    addBool   (l, ids::masterBypass, "Master Bypass", false);
    addFloat  (l, ids::outGain, "Output", R (-24.0f, 12.0f, 0.01f), 0.0f, fmtDb, parseNumber, "dB");
    addChoice (l, ids::routing, "Routing", routingNames(), (int) Routing::ReverbToDelay);
    addBool   (l, ids::limiter, "Output Safety Limiter", true);
    addFloat  (l, ids::bleed, "Bleed (Engine Cross-Feedback)", R (0.0f, 1.0f), 0.0f, fmtPct, parsePct);
    addFloat  (l, ids::distance, "Distance", R (0.0f, 1.0f), 0.0f, fmtPct, parsePct);
    addFloat  (l, ids::wide, "Wide", R (0.0f, 1.0f), 0.0f, fmtPct, parsePct);
    addFloat  (l, ids::rvEqLowF, "Reverb EQ Low Freq", skewed (20.0f, 1000.0f, 200.0f), 200.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::rvEqLowG, "Reverb EQ Low Gain", R (-12.0f, 12.0f, 0.01f), 0.0f, fmtDb, parseNumber, "dB");
    addFloat  (l, ids::rvEqMidF, "Reverb EQ Mid Freq", skewed (150.0f, 8000.0f, 1200.0f), 1200.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::rvEqMidG, "Reverb EQ Mid Gain", R (-12.0f, 12.0f, 0.01f), 0.0f, fmtDb, parseNumber, "dB");
    addFloat  (l, ids::rvEqHighF, "Reverb EQ High Freq", skewed (1500.0f, 16000.0f, 6000.0f), 6000.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::rvEqHighG, "Reverb EQ High Gain", R (-12.0f, 12.0f, 0.01f), 0.0f, fmtDb, parseNumber, "dB");
    addFloat  (l, ids::rvEqTilt, "Reverb EQ Tilt", R (-6.0f, 6.0f, 0.01f), 0.0f, fmtDb, parseNumber, "dB");
    addChoice (l, ids::rvEqMode, "Reverb EQ Mode", { "Stereo", "Mid", "Side" }, 0);
    addFloat  (l, ids::rvPan, "Reverb Pan", R (-1.0f, 1.0f), 0.0f, fmtPan, parsePct);
    addFloat  (l, ids::dlPan, "Delay Pan", R (-1.0f, 1.0f), 0.0f, fmtPan, parsePct);

    // ---------------- reverb
    addBool   (l, ids::rvOn, "Reverb On", true);
    addChoice (l, ids::rvAlgo, "Reverb Algorithm", reverbAlgorithmNames(), 0);
    addChoice (l, ids::rvColor, "Reverb Color", colorModeNames(), 2);
    addFloat  (l, ids::rvMix, "Reverb Mix", R (0.0f, 1.0f), 0.35f, fmtPct, parsePct);
    addFloat  (l, ids::rvPredelay, "Reverb Predelay", skewed (0.0f, 500.0f, 60.0f), 10.0f, fmtMs, parseMs, "ms");
    addFloat  (l, ids::rvDecay, "Reverb Decay", skewed (0.1f, 70.0f, 3.0f), 2.5f, fmtSec, parseNumber, "s");
    addFloat  (l, ids::rvSize, "Reverb Size", R (0.0f, 1.0f), 0.5f, fmtPct, parsePct);
    addFloat  (l, ids::rvAttack, "Reverb Attack", R (0.0f, 1.0f), 0.3f, fmtPct, parsePct);
    addFloat  (l, ids::rvEarly, "Reverb Early Diffusion", R (0.0f, 1.0f), 0.7f, fmtPct, parsePct);
    addFloat  (l, ids::rvLate, "Reverb Late Diffusion", R (0.0f, 1.0f), 0.6f, fmtPct, parsePct);
    addFloat  (l, ids::rvBassMult, "Reverb Bass Mult", skewed (0.25f, 4.0f, 1.0f), 1.0f, fmtX, parseNumber, "x");
    addFloat  (l, ids::rvBassXover, "Reverb Bass Crossover", skewed (50.0f, 2000.0f, 350.0f), 300.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::rvHfDamp, "Reverb HF Damping", R (0.0f, 1.0f), 0.0f, fmtPct, parsePct);
    addFloat  (l, ids::rvHighShelf, "Reverb High Shelf", R (-24.0f, 0.0f, 0.01f), -6.0f, fmtDb, parseNumber, "dB");
    addFloat  (l, ids::rvHighFreq, "Reverb High Freq", skewed (500.0f, 20000.0f, 4000.0f), 4000.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::rvModRate, "Reverb Mod Rate", skewed (0.01f, 10.0f, 1.0f), 0.6f, fmtRate, parseNumber, "Hz");
    addFloat  (l, ids::rvModDepth, "Reverb Mod Depth", R (0.0f, 1.0f), 0.4f, fmtPct, parsePct);
    addFloat  (l, ids::rvLowCut, "Reverb Low Cut", skewed (10.0f, 2000.0f, 150.0f), 40.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::rvHighCut, "Reverb High Cut", skewed (500.0f, 20000.0f, 5000.0f), 12000.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::rvWidth, "Reverb Width", R (0.0f, 2.0f), 1.0f, fmtPct, parsePct);
    addFloat  (l, ids::rvErLevel, "Reverb Early Level", R (0.0f, 2.0f), 1.0f, fmtPct, parsePct);
    addBool   (l, ids::rvFreeze, "Reverb Freeze", false);
    addFloat  (l, ids::rvDuck, "Reverb Duck", R (0.0f, 1.0f), 0.0f, fmtPct, parsePct);
    addFloat  (l, ids::rvDuckRel, "Reverb Duck Release", skewed (20.0f, 2000.0f, 300.0f), 300.0f, fmtMs, parseMs, "ms");
    addFloat  (l, ids::rvGate, "Reverb Gate", skewed (0.0f, 3000.0f, 400.0f), 0.0f,
               [] (float v, int) { return v < 1.0f ? juce::String ("Off") : fmtMs (v, 0); },
               [] (const juce::String& t) { return t.containsIgnoreCase ("off") ? 0.0f : parseMs (t); }, "ms");

    // ---------------- delay
    addBool   (l, ids::dlOn, "Delay On", true);
    addChoice (l, ids::dlStyle, "Delay Style", delayStyleNames(), (int) DelayStyle::PingPong);
    addChoice (l, ids::dlMode, "Delay Mode", delayModeNames(), (int) DelayMode::Tape);
    addFloat  (l, ids::dlMix, "Delay Mix", R (0.0f, 1.0f), 0.3f, fmtPct, parsePct);
    addFloat  (l, ids::dlTime, "Delay Time", skewed (1.0f, 5000.0f, 400.0f), 375.0f, fmtMs, parseMs, "ms");
    addBool   (l, ids::dlSync, "Delay Sync", true);
    addChoice (l, ids::dlDiv, "Delay Division", tempoDivisionNames(), 10);
    addFloat  (l, ids::dlFeedback, "Delay Feedback", R (0.0f, 1.2f), 0.4f, fmtPct, parsePct);
    addFloat  (l, ids::dlWidth, "Delay Width", R (0.0f, 2.0f), 1.0f, fmtPct, parsePct);
    addFloat  (l, ids::dlSpread, "Delay Spread", R (-1.0f, 1.0f), 0.0f, fmtBipolar, parsePct);
    addChoice (l, ids::dlRatio, "Delay Ratio", ratioNames(), 5);
    addFloat  (l, ids::dlCrossfeed, "Delay Crossfeed", R (0.0f, 1.0f), 0.0f, fmtPct, parsePct);
    addFloat  (l, ids::dlDrive, "Delay Drive", R (0.0f, 1.0f), 0.2f, fmtPct, parsePct);
    addFloat  (l, ids::dlAge, "Delay Age", R (0.0f, 1.0f), 0.2f, fmtPct, parsePct);
    addFloat  (l, ids::dlEra, "Delay Era", R (0.0f, 1.0f), 0.5f, fmtPct, parsePct);
    addFloat  (l, ids::dlWow, "Delay Wow", R (0.0f, 1.0f), 0.15f, fmtPct, parsePct);
    addFloat  (l, ids::dlFlutter, "Delay Flutter", R (0.0f, 1.0f), 0.1f, fmtPct, parsePct);
    addFloat  (l, ids::dlDiffAmt, "Delay Diffusion", R (0.0f, 1.0f), 0.0f, fmtPct, parsePct);
    addFloat  (l, ids::dlDiffSize, "Delay Diffusion Size", R (0.0f, 1.0f), 0.5f, fmtPct, parsePct);
    addFloat  (l, ids::dlPitch, "Delay Pitch", R (-24.0f, 24.0f, 0.01f), 0.0f, fmtSemi, parseNumber, "st");
    addFloat  (l, ids::dlDetune, "Delay Detune", R (0.0f, 50.0f, 0.01f), 0.0f, fmtCents, parseNumber, "ct");
    addFloat  (l, ids::dlLowCut, "Delay Low Cut", skewed (10.0f, 2000.0f, 150.0f), 80.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::dlHighCut, "Delay High Cut", skewed (500.0f, 20000.0f, 5000.0f), 9000.0f, fmtHz, parseHz, "Hz");
    addFloat  (l, ids::dlDuck, "Delay Duck Amount", R (0.0f, 1.0f), 0.5f, fmtPct, parsePct);
    addFloat  (l, ids::dlDuckRel, "Delay Duck Release", skewed (20.0f, 2000.0f, 250.0f), 250.0f, fmtMs, parseMs, "ms");

    // EchoBoy-style groove + Rhythm Echo
    addFloat  (l, ids::dlGroove, "Delay Groove", R (0.0f, 1.0f), 0.0f, fmtPct, parsePct);
    addFloat  (l, ids::dlFeel, "Delay Feel", R (-1.0f, 1.0f), 0.0f, fmtBipolar, parsePct);
    addFloat  (l, ids::dlAccent, "Delay Accent", R (-1.0f, 1.0f), 0.0f, fmtBipolar, parsePct);
    addBool   (l, ids::dlPrime, "Delay Prime Numbers", false);
    addChoice (l, ids::dlRhythm, "Delay Rhythm Pattern", rhythmPatternNames(), 0);
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ids::dlRepeats, 1 }, "Delay Repeats", 1, 16, 8));
    addFloat  (l, ids::dlShape, "Delay Shape", R (-1.0f, 1.0f), 0.0f, fmtBipolar, parsePct);
    addBool   (l, ids::dlFreeze, "Delay Freeze", false);

    const float defRatio[4] = { 1.0f, 0.75f, 0.5f, 0.25f };
    const float defLevel[4] = { 1.0f, 0.8f, 0.7f, 0.6f };
    const float defPan[4]   = { -0.6f, 0.6f, -0.25f, 0.25f };
    for (int i = 0; i < 4; ++i)
    {
        const juce::String n = "Delay Tap " + juce::String (i + 1);
        addBool  (l, ids::tapOn (i), n + " On", true);
        addFloat (l, ids::tapRatio (i), n + " Time", skewed (0.05f, 2.0f, 0.6f), defRatio[i], fmtX, parseNumber, "x");
        addFloat (l, ids::tapLevel (i), n + " Level", R (0.0f, 1.0f), defLevel[i], fmtPct, parsePct);
        addFloat (l, ids::tapPan (i), n + " Pan", R (-1.0f, 1.0f), defPan[i], fmtPan, parsePct);
    }
    return l;
}

//==============================================================================
void ParamCache::init (juce::AudioProcessorValueTreeState& s)
{
    state = &s;
    masterBypass = p (ids::masterBypass); outGain = p (ids::outGain); routing = p (ids::routing); limiter = p (ids::limiter);
    bleed = p (ids::bleed); rvFreeze = p (ids::rvFreeze); rvDuck = p (ids::rvDuck); rvDuckRel = p (ids::rvDuckRel);
    rvGate = p (ids::rvGate); dlFreeze = p (ids::dlFreeze);
    distance = p (ids::distance); wide = p (ids::wide);
    rvEqLowF = p (ids::rvEqLowF); rvEqLowG = p (ids::rvEqLowG); rvEqMidF = p (ids::rvEqMidF); rvEqMidG = p (ids::rvEqMidG);
    rvEqHighF = p (ids::rvEqHighF); rvEqHighG = p (ids::rvEqHighG); rvEqTilt = p (ids::rvEqTilt); rvEqMode = p (ids::rvEqMode);
    rvPan = p (ids::rvPan); dlPan = p (ids::dlPan);
    rvOn = p (ids::rvOn); rvAlgo = p (ids::rvAlgo); rvColor = p (ids::rvColor); rvMix = p (ids::rvMix);
    rvPredelay = p (ids::rvPredelay); rvDecay = p (ids::rvDecay); rvSize = p (ids::rvSize); rvAttack = p (ids::rvAttack);
    rvEarly = p (ids::rvEarly); rvLate = p (ids::rvLate); rvBassMult = p (ids::rvBassMult); rvBassXover = p (ids::rvBassXover);
    rvHfDamp = p (ids::rvHfDamp); rvHighShelf = p (ids::rvHighShelf); rvHighFreq = p (ids::rvHighFreq);
    rvModRate = p (ids::rvModRate); rvModDepth = p (ids::rvModDepth); rvLowCut = p (ids::rvLowCut); rvHighCut = p (ids::rvHighCut);
    rvWidth = p (ids::rvWidth); rvErLevel = p (ids::rvErLevel);
    dlOn = p (ids::dlOn); dlStyle = p (ids::dlStyle); dlMode = p (ids::dlMode); dlMix = p (ids::dlMix); dlTime = p (ids::dlTime);
    dlSync = p (ids::dlSync); dlDiv = p (ids::dlDiv); dlFeedback = p (ids::dlFeedback); dlWidth = p (ids::dlWidth);
    dlSpread = p (ids::dlSpread); dlRatio = p (ids::dlRatio); dlCrossfeed = p (ids::dlCrossfeed); dlDrive = p (ids::dlDrive);
    dlAge = p (ids::dlAge); dlEra = p (ids::dlEra); dlWow = p (ids::dlWow); dlFlutter = p (ids::dlFlutter);
    dlDiffAmt = p (ids::dlDiffAmt); dlDiffSize = p (ids::dlDiffSize); dlPitch = p (ids::dlPitch); dlDetune = p (ids::dlDetune);
    dlLowCut = p (ids::dlLowCut); dlHighCut = p (ids::dlHighCut); dlDuck = p (ids::dlDuck); dlDuckRel = p (ids::dlDuckRel);
    dlGroove = p (ids::dlGroove); dlFeel = p (ids::dlFeel); dlAccent = p (ids::dlAccent); dlPrime = p (ids::dlPrime);
    dlRhythm = p (ids::dlRhythm); dlRepeats = p (ids::dlRepeats); dlShape = p (ids::dlShape);
    for (int i = 0; i < 4; ++i)
    {
        tapOn[i] = p (ids::tapOn (i)); tapRatio[i] = p (ids::tapRatio (i));
        tapLevel[i] = p (ids::tapLevel (i)); tapPan[i] = p (ids::tapPan (i));
    }
}

ReverbParams ParamCache::reverb() const noexcept
{
    ReverbParams r;
    r.mix = rvMix->load(); r.predelayMs = rvPredelay->load(); r.decaySec = rvDecay->load(); r.size = rvSize->load();
    r.attack = rvAttack->load(); r.earlyDiff = rvEarly->load(); r.lateDiff = rvLate->load(); r.bassMult = rvBassMult->load();
    r.bassXover = rvBassXover->load(); r.hfDamp = rvHfDamp->load(); r.highShelfDb = rvHighShelf->load();
    r.highFreq = rvHighFreq->load(); r.modRate = rvModRate->load(); r.modDepth = rvModDepth->load();
    r.lowCut = rvLowCut->load(); r.highCut = rvHighCut->load(); r.width = rvWidth->load(); r.erLevel = rvErLevel->load();
    r.color = (int) rvColor->load(); r.algorithm = (int) rvAlgo->load();
    r.freeze = rvFreeze->load() > 0.5f; r.duck = rvDuck->load(); r.duckRelMs = rvDuckRel->load(); r.gateMs = rvGate->load();
    r.eqLowFreq = rvEqLowF->load(); r.eqLowGain = rvEqLowG->load(); r.eqMidFreq = rvEqMidF->load(); r.eqMidGain = rvEqMidG->load();
    r.eqHighFreq = rvEqHighF->load(); r.eqHighGain = rvEqHighG->load(); r.eqTilt = rvEqTilt->load(); r.eqMode = (int) rvEqMode->load();
    r.pan = rvPan->load(); r.wide = wide->load();
    // Distance macro: later reflections, fewer early reflections, more air absorption
    const float dist = distance->load();
    r.distance = dist;
    r.predelayMs = std::min (500.0f, r.predelayMs + 60.0f * dist);
    r.erLevel *= 1.0f - 0.7f * dist;
    return r;
}

float ParamCache::delayTimeMs (double bpm) const noexcept
{
    if (dlSync->load() > 0.5f)
    {
        const double b = bpm > 1.0 ? bpm : 120.0;
        return (float) juce::jlimit (1.0, 5000.0, 60000.0 / b * (double) tempoDivisionBeats ((int) dlDiv->load()));
    }
    return dlTime->load();
}

DelayParams ParamCache::delay (double bpm) const noexcept
{
    DelayParams d;
    d.timeMs = delayTimeMs (bpm);
    d.feedback = dlFeedback->load(); d.width = dlWidth->load(); d.spread = dlSpread->load();
    d.ratio = ratioValue ((int) dlRatio->load()); d.crossfeed = dlCrossfeed->load();
    d.style = (int) dlStyle->load(); d.mode = (int) dlMode->load();
    d.drive = dlDrive->load(); d.age = dlAge->load(); d.era = dlEra->load(); d.wow = dlWow->load(); d.flutter = dlFlutter->load();
    d.diffAmount = dlDiffAmt->load(); d.diffSize = dlDiffSize->load(); d.pitchSemis = dlPitch->load(); d.detuneCents = dlDetune->load();
    d.lowCut = dlLowCut->load(); d.highCut = dlHighCut->load(); d.duck = dlDuck->load(); d.duckRelMs = dlDuckRel->load();
    d.groove = dlGroove->load(); d.feel = dlFeel->load(); d.accent = dlAccent->load(); d.prime = dlPrime->load() > 0.5f;
    d.rhythmPattern = (int) dlRhythm->load(); d.repeats = (int) dlRepeats->load(); d.shape = dlShape->load();
    d.freeze = dlFreeze->load() > 0.5f;
    d.pan = dlPan->load(); d.wide = wide->load();
    for (int i = 0; i < 4; ++i)
    {
        d.tapOn[i] = tapOn[i]->load() > 0.5f; d.tapRatio[i] = tapRatio[i]->load();
        d.tapLevel[i] = tapLevel[i]->load(); d.tapPan[i] = tapPan[i]->load();
    }
    return d;
}

RouterParams ParamCache::router() const noexcept
{
    RouterParams r;
    r.routing = (int) routing->load();
    r.reverbOn = rvOn->load() > 0.5f; r.delayOn = dlOn->load() > 0.5f;
    r.reverbMix = rvMix->load(); r.delayMix = dlMix->load();
    r.outGainDb = outGain->load(); r.limiter = limiter->load() > 0.5f; r.masterBypass = masterBypass->load() > 0.5f;
    r.bleed = bleed->load();
    r.distance = distance->load();
    return r;
}

} // namespace udv
