// UDIVLAIZER — parameter definitions (IDs, ranges, choice lists) and DSP mapping.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Router.h"

namespace udv::ids
{
// global
inline constexpr const char* masterBypass = "master_bypass";
inline constexpr const char* outGain      = "out_gain";
inline constexpr const char* routing      = "routing";
inline constexpr const char* limiter      = "limiter";
inline constexpr const char* bleed        = "bleed";
inline constexpr const char* distance     = "distance";
inline constexpr const char* wide         = "wide";
inline constexpr const char* rvEqLowF     = "rv_eq_low_freq";
inline constexpr const char* rvEqLowG     = "rv_eq_low_gain";
inline constexpr const char* rvEqMidF     = "rv_eq_mid_freq";
inline constexpr const char* rvEqMidG     = "rv_eq_mid_gain";
inline constexpr const char* rvEqHighF    = "rv_eq_high_freq";
inline constexpr const char* rvEqHighG    = "rv_eq_high_gain";
inline constexpr const char* rvEqTilt     = "rv_eq_tilt";
inline constexpr const char* rvEqMode     = "rv_eq_mode";
inline constexpr const char* rvPan        = "rv_pan";
inline constexpr const char* dlPan        = "dl_pan";
// reverb
inline constexpr const char* rvOn        = "rv_on";
inline constexpr const char* rvAlgo      = "rv_algo";
inline constexpr const char* rvColor     = "rv_color";
inline constexpr const char* rvMix       = "rv_mix";
inline constexpr const char* rvPredelay  = "rv_predelay";
inline constexpr const char* rvDecay     = "rv_decay";
inline constexpr const char* rvSize      = "rv_size";
inline constexpr const char* rvAttack    = "rv_attack";
inline constexpr const char* rvEarly     = "rv_early_diff";
inline constexpr const char* rvLate      = "rv_late_diff";
inline constexpr const char* rvBassMult  = "rv_bass_mult";
inline constexpr const char* rvBassXover = "rv_bass_xover";
inline constexpr const char* rvHfDamp    = "rv_hf_damp";
inline constexpr const char* rvHighShelf = "rv_high_shelf";
inline constexpr const char* rvHighFreq  = "rv_high_freq";
inline constexpr const char* rvModRate   = "rv_mod_rate";
inline constexpr const char* rvModDepth  = "rv_mod_depth";
inline constexpr const char* rvLowCut    = "rv_low_cut";
inline constexpr const char* rvHighCut   = "rv_high_cut";
inline constexpr const char* rvWidth     = "rv_width";
inline constexpr const char* rvErLevel   = "rv_er_level";
inline constexpr const char* rvFreeze    = "rv_freeze";
inline constexpr const char* rvDuck      = "rv_duck";
inline constexpr const char* rvDuckRel   = "rv_duck_release";
inline constexpr const char* rvGate      = "rv_gate";
// delay
inline constexpr const char* dlOn        = "dl_on";
inline constexpr const char* dlStyle     = "dl_style";
inline constexpr const char* dlMode      = "dl_mode";
inline constexpr const char* dlMix       = "dl_mix";
inline constexpr const char* dlTime      = "dl_time";
inline constexpr const char* dlSync      = "dl_sync";
inline constexpr const char* dlDiv       = "dl_division";
inline constexpr const char* dlFeedback  = "dl_feedback";
inline constexpr const char* dlWidth     = "dl_width";
inline constexpr const char* dlSpread    = "dl_spread";
inline constexpr const char* dlRatio     = "dl_ratio";
inline constexpr const char* dlCrossfeed = "dl_crossfeed";
inline constexpr const char* dlDrive     = "dl_drive";
inline constexpr const char* dlAge       = "dl_age";
inline constexpr const char* dlEra       = "dl_era";
inline constexpr const char* dlWow       = "dl_wow";
inline constexpr const char* dlFlutter   = "dl_flutter";
inline constexpr const char* dlDiffAmt   = "dl_diff_amount";
inline constexpr const char* dlDiffSize  = "dl_diff_size";
inline constexpr const char* dlPitch     = "dl_pitch";
inline constexpr const char* dlDetune    = "dl_detune";
inline constexpr const char* dlLowCut    = "dl_low_cut";
inline constexpr const char* dlHighCut   = "dl_high_cut";
inline constexpr const char* dlDuck      = "dl_duck";
inline constexpr const char* dlDuckRel   = "dl_duck_release";
inline constexpr const char* dlGroove    = "dl_groove";
inline constexpr const char* dlFeel      = "dl_feel";
inline constexpr const char* dlAccent    = "dl_accent";
inline constexpr const char* dlPrime     = "dl_prime";
inline constexpr const char* dlRhythm    = "dl_rhythm_pattern";
inline constexpr const char* dlRepeats   = "dl_repeats";
inline constexpr const char* dlShape     = "dl_shape";
inline constexpr const char* dlFreeze    = "dl_freeze";

juce::String tapOn (int i);
juce::String tapRatio (int i);
juce::String tapLevel (int i);
juce::String tapPan (int i);
} // namespace udv::ids

namespace udv
{
juce::StringArray reverbAlgorithmNames();
juce::StringArray colorModeNames();
juce::StringArray delayStyleNames();
juce::StringArray delayModeNames();
juce::StringArray tempoDivisionNames();
juce::StringArray ratioNames();
juce::StringArray routingNames();
juce::StringArray rhythmPatternNames();

float tempoDivisionBeats (int index);   // length in quarter notes
float ratioValue (int index);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Cached raw parameter pointers — lock-free reads on the audio thread. */
struct ParamCache
{
    void init (juce::AudioProcessorValueTreeState& s);

    ReverbParams reverb() const noexcept;
    DelayParams  delay (double bpm) const noexcept;
    RouterParams router() const noexcept;
    float delayTimeMs (double bpm) const noexcept;

    std::atomic<float>* p (const juce::String& id) const { return state->getRawParameterValue (id); }

    juce::AudioProcessorValueTreeState* state = nullptr;
    std::atomic<float> *masterBypass{}, *outGain{}, *routing{}, *limiter{}, *bleed{};
    std::atomic<float> *rvFreeze{}, *rvDuck{}, *rvDuckRel{}, *rvGate{}, *dlFreeze{};
    std::atomic<float> *distance{}, *wide{}, *rvEqLowF{}, *rvEqLowG{}, *rvEqMidF{}, *rvEqMidG{}, *rvEqHighF{}, *rvEqHighG{},
                       *rvEqTilt{}, *rvEqMode{}, *rvPan{}, *dlPan{};
    std::atomic<float> *rvOn{}, *rvAlgo{}, *rvColor{}, *rvMix{}, *rvPredelay{}, *rvDecay{}, *rvSize{}, *rvAttack{},
                       *rvEarly{}, *rvLate{}, *rvBassMult{}, *rvBassXover{}, *rvHfDamp{}, *rvHighShelf{}, *rvHighFreq{},
                       *rvModRate{}, *rvModDepth{}, *rvLowCut{}, *rvHighCut{}, *rvWidth{}, *rvErLevel{};
    std::atomic<float> *dlOn{}, *dlStyle{}, *dlMode{}, *dlMix{}, *dlTime{}, *dlSync{}, *dlDiv{}, *dlFeedback{},
                       *dlWidth{}, *dlSpread{}, *dlRatio{}, *dlCrossfeed{}, *dlDrive{}, *dlAge{}, *dlEra{}, *dlWow{},
                       *dlFlutter{}, *dlDiffAmt{}, *dlDiffSize{}, *dlPitch{}, *dlDetune{}, *dlLowCut{}, *dlHighCut{},
                       *dlDuck{}, *dlDuckRel{}, *dlGroove{}, *dlFeel{}, *dlAccent{}, *dlPrime{},
                       *dlRhythm{}, *dlRepeats{}, *dlShape{};
    std::atomic<float> *tapOn[4]{}, *tapRatio[4]{}, *tapLevel[4]{}, *tapPan[4]{};
};

} // namespace udv
