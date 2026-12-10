// UDIVLAIZER — audio processor implementation.
#include "PluginProcessor.h"
#include "PluginEditor.h"

UdivlaizerProcessor::UdivlaizerProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "UDIVLAIZER_STATE", udv::createParameterLayout())
{
    params.init (apvts);
    for (auto* p : getParameters())
        p->addListener (this);
    apvts.state.setProperty ("presetName", "Init", nullptr);
}

UdivlaizerProcessor::~UdivlaizerProcessor()
{
    for (auto* p : getParameters())
        p->removeListener (this);
}

bool UdivlaizerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return in.size() <= out.size();
}

juce::AudioProcessorParameter* UdivlaizerProcessor::getBypassParameter() const
{
    return apvts.getParameter (udv::ids::masterBypass);
}

void UdivlaizerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const double bpm = telemetry.bpm.load();
    reverb.setParams (params.reverb());
    delay.setParams (params.delay (bpm));
    router.setParams (params.router());

    // all allocation happens here, never in processBlock
    reverb.prepare (sampleRate, samplesPerBlock);
    delay.prepare (sampleRate, samplesPerBlock);
    router.prepare (sampleRate, reverb, delay);
    monoR.assign ((size_t) std::max (samplesPerBlock, 512), 0.0f);
}

void UdivlaizerProcessor::processStereo (float* L, float* R, int n)
{
    router.process (L, R, n, reverb, delay);
}

void UdivlaizerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // tempo
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 1.0) telemetry.bpm.store (*bpm);
    const double bpm = telemetry.bpm.load();

    // parameters -> engines (plain structs; engines smooth internally)
    reverb.setParams (params.reverb());
    const auto dp = params.delay (bpm);
    delay.setParams (dp);
    router.setParams (params.router());

    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels();
    const int outCh = getTotalNumOutputChannels();
    for (int c = inCh; c < outCh; ++c) buffer.clear (c, 0, n);
    if (n == 0 || outCh == 0) return;

    float* L = buffer.getWritePointer (0);
    float inPeak = 0.0f;
    for (int i = 0; i < n; ++i) inPeak = std::max (inPeak, std::abs (L[i]));

    if (outCh >= 2)
    {
        float* R = buffer.getWritePointer (1);
        if (inCh == 1) std::memcpy (R, L, sizeof (float) * (size_t) n);   // mono in -> stereo out
        else for (int i = 0; i < n; ++i) inPeak = std::max (inPeak, std::abs (R[i]));
        processStereo (L, R, n);
    }
    else
    {
        // mono in / mono out: run stereo internally, fold down (chunked, preallocated)
        const int chunk = (int) monoR.size();
        for (int pos = 0; pos < n; pos += chunk)
        {
            const int m = std::min (chunk, n - pos);
            std::memcpy (monoR.data(), L + pos, sizeof (float) * (size_t) m);
            processStereo (L + pos, monoR.data(), m);
            for (int i = 0; i < m; ++i) L[pos + i] = 0.5f * (L[pos + i] + monoR[(size_t) i]);
        }
    }

    // telemetry
    auto peakOf = [&] (int ch) { return buffer.getMagnitude (ch, 0, n); };
    auto decayMax = [] (std::atomic<float>& a, float v) { a.store (std::max (v, a.load() * 0.85f)); };
    decayMax (telemetry.inLevel, inPeak);
    decayMax (telemetry.outL, peakOf (0));
    decayMax (telemetry.outR, outCh > 1 ? peakOf (1) : peakOf (0));
    telemetry.reverbLevel.store (reverb.getTailLevel());
    telemetry.echoLevel.store (delay.getEchoLevel());
    telemetry.reverbActive.store (router.getReverbActivity());
    telemetry.delayActive.store (router.getDelayActivity());
    telemetry.delayTimeMs.store (dp.timeMs);
    telemetry.rvDuckGain.store (reverb.getDuckGain());
    telemetry.rvGateGain.store (reverb.getGateGain());
    telemetry.rvFreeze.store (reverb.getFreeze());
    telemetry.dlFreeze.store (delay.getFreeze());
}

//==============================================================================
void UdivlaizerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.getCurrentName(), nullptr);
    state.setProperty ("uiView", uiView.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void UdivlaizerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            uiView.store (juce::jlimit (0, 2, (int) tree.getProperty ("uiView", 0)));
            apvts.replaceState (tree);
            presets.restoreFromState();
        }
}

juce::AudioProcessorEditor* UdivlaizerProcessor::createEditor()
{
    return new UdivlaizerEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UdivlaizerProcessor();
}
