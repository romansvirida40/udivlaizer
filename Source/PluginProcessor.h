// UDIVLAIZER — audio processor.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "presets/PresetManager.h"

class UdivlaizerProcessor : public juce::AudioProcessor,
                            private juce::AudioProcessorParameter::Listener
{
public:
    UdivlaizerProcessor();
    ~UdivlaizerProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::UndoManager undoManager { 30000, 30 };
    juce::AudioProcessorValueTreeState apvts;
    udv::PresetManager presets { apvts };

    // ---- lock-free telemetry for the UI / visualiser
    struct Telemetry
    {
        std::atomic<float> inLevel { 0.0f }, outL { 0.0f }, outR { 0.0f };
        std::atomic<float> reverbLevel { 0.0f }, echoLevel { 0.0f };
        std::atomic<float> reverbActive { 1.0f }, delayActive { 1.0f };
        std::atomic<float> delayTimeMs { 375.0f };
        std::atomic<float> rvDuckGain { 1.0f }, rvGateGain { 1.0f }, rvFreeze { 0.0f }, dlFreeze { 0.0f };
        std::atomic<double> bpm { 120.0 };
    } telemetry;

    const udv::ParamCache& getParams() const noexcept { return params; }

    /** Editor view: 0 = Reverb + Delay, 1 = Reverb only, 2 = Delay only (saved with the project). */
    std::atomic<int> uiView { 0 };

private:
    void parameterValueChanged (int, float) override { presets.noteParameterTouched(); }
    void parameterGestureChanged (int, bool) override {}
    void processStereo (float* L, float* R, int n);

    udv::ParamCache params;
    udv::ReverbEngine reverb;
    udv::DelayEngine delay;
    udv::Router router;
    juce::AudioBuffer<float> scratch;
    std::vector<float> monoR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UdivlaizerProcessor)
};
