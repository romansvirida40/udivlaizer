// UDIVLAIZER — headless VST3 host test (developer tool, built from source).
// Loads the built .vst3 exactly like a DAW does and checks:
//   sample rates x block sizes, mono/stereo layouts, NaN/Inf/boundedness, variable block sizes,
//   state save -> restore round-trip, host-side automation, bypass parameter, editor open/resize/close,
//   processing cost.
// Usage: udv_hosttest <path/to/UDIVLAIZER.vst3>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

static int failures = 0;
#define EXPECT(c, msg) do { if (! (c)) { ++failures; std::printf ("  FAIL: %s\n", juce::String (msg).toRawUTF8()); } } while (0)

static bool runAudio (juce::AudioPluginInstance& p, double sr, int block, int inCh, int outCh, double seconds, bool varBlocks, float& peak)
{
    p.releaseResources();
    p.setRateAndBufferSizeDetails (sr, block);
    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> buf (std::max (inCh, outCh), block);
    juce::MidiBuffer midi;
    juce::Random r (7);
    peak = 0.0f;
    const int total = (int) (seconds * sr);
    for (int pos = 0; pos < total;)
    {
        const int n = varBlocks ? 1 + r.nextInt (block) : block;
        buf.setSize (buf.getNumChannels(), n, false, false, true);
        buf.clear();
        if ((pos / (int) (sr * 0.5)) % 2 == 0)
            for (int c = 0; c < inCh; ++c)
                for (int i = 0; i < n; ++i) buf.setSample (c, i, 0.5f * (r.nextFloat() * 2.0f - 1.0f));
        p.processBlock (buf, midi);
        for (int c = 0; c < outCh; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float v = buf.getSample (c, i);
                if (! std::isfinite (v)) return false;
                peak = std::max (peak, std::abs (v));
            }
        pos += n;
    }
    return true;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::printf ("usage: udv_hosttest <plugin.vst3>\n"); return 2; }

    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());
    juce::OwnedArray<juce::PluginDescription> descs;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (descs, juce::String (argv[1]));
    if (descs.isEmpty()) { std::printf ("FAIL: plugin not found / not loadable\n"); return 1; }
    std::printf ("Loaded description: %s by %s, category %s\n", descs[0]->name.toRawUTF8(),
                 descs[0]->manufacturerName.toRawUTF8(), descs[0]->category.toRawUTF8());

    juce::String err;
    auto plugin = fm.createPluginInstance (*descs[0], 48000.0, 512, err);
    if (! plugin) { std::printf ("FAIL: instantiate: %s\n", err.toRawUTF8()); return 1; }
    auto& p = *plugin;
    std::printf ("Parameters exposed to host: %d\n", p.getParameters().size());
    EXPECT (p.getParameters().size() > 60, "too few parameters");
    EXPECT (p.getBypassParameter() != nullptr, "no bypass parameter");

    // ---- layouts
    std::printf ("\n[layouts]\n");
    struct L { int in, out; } layouts[] = { { 2, 2 }, { 1, 2 }, { 1, 1 } };
    for (auto l : layouts)
    {
        juce::AudioProcessor::BusesLayout bl;
        bl.inputBuses.add (juce::AudioChannelSet::canonicalChannelSet (l.in));
        bl.outputBuses.add (juce::AudioChannelSet::canonicalChannelSet (l.out));
        p.releaseResources();                       // VST3: arrangements may only change while inactive
        const bool ok = p.setBusesLayout (bl);
        float pk = 0.0f;
        const bool fin = ok && runAudio (p, 48000.0, 512, l.in, l.out, 2.0, false, pk);
        std::printf ("  %d in / %d out: layout %s, audio %s, peak %.3f\n", l.in, l.out, ok ? "ok" : "REJECTED", fin ? "ok" : "BAD", pk);
        EXPECT (ok && fin && pk < 1.05f, "layout " + juce::String (l.in) + "->" + juce::String (l.out));
    }
    {
        juce::AudioProcessor::BusesLayout bl;
        bl.inputBuses.add (juce::AudioChannelSet::stereo()); bl.outputBuses.add (juce::AudioChannelSet::stereo());
        p.releaseResources();
        p.setBusesLayout (bl);
    }

    // ---- sample rates x block sizes
    std::printf ("\n[sample rates x block sizes]\n");
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        std::printf ("  %6.1f kHz:", sr / 1000.0);
        for (int bs : { 16, 64, 441, 1024, 4096 })
        {
            float pk = 0.0f;
            const bool ok = runAudio (p, sr, bs, 2, 2, 1.0, false, pk);
            std::printf (" %d%s", bs, ok && pk < 1.05f ? "" : "!");
            EXPECT (ok && pk < 1.05f, "sr " + juce::String (sr) + " block " + juce::String (bs));
        }
        float pk = 0.0f;
        const bool ok = runAudio (p, sr, 2048, 2, 2, 1.5, true, pk);
        std::printf ("  var-blocks %s\n", ok ? "ok" : "BAD");
        EXPECT (ok, "variable blocks");
    }

    // ---- automation from the host every block, all parameters
    std::printf ("\n[host automation: every parameter randomised every block, 10 s]\n");
    {
        p.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        juce::Random r (3);
        bool fin = true; float pk = 0.0f;
        auto params = p.getParameters();
        for (int b = 0; b < (int) (10.0 * 48000.0 / 256.0); ++b)
        {
            for (auto* prm : params)
                if (prm != p.getBypassParameter() && r.nextInt (8) == 0)
                    prm->setValue (r.nextFloat());
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) buf.setSample (c, i, 0.4f * (r.nextFloat() * 2.0f - 1.0f));
            p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) { const float v = buf.getSample (c, i); fin &= std::isfinite (v); pk = std::max (pk, std::abs (v)); }
        }
        std::printf ("  finite %s, peak %.3f (safety limiter on by default)\n", fin ? "yes" : "NO", pk);
        EXPECT (fin, "automation produced NaN/Inf");
    }

    // ---- state round trip
    std::printf ("\n[state save / restore]\n");
    {
        auto params = p.getParameters();
        juce::Random r (11);
        for (auto* prm : params) if (prm != p.getBypassParameter()) prm->setValue (r.nextFloat());
        // compare what the user sees (quantised bool / choice / stepped values are snapped by the plugin)
        std::vector<juce::String> before;
        for (auto* prm : params) before.push_back (prm->getCurrentValueAsText());
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        for (auto* prm : params) prm->setValue (prm->getDefaultValue());
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        int mismatches = 0;
        for (int i = 0; i < params.size(); ++i)
            if (params[i]->getCurrentValueAsText() != before[(size_t) i]) { ++mismatches; std::printf ("    %s: %s -> %s\n", params[i]->getName (64).toRawUTF8(), before[(size_t) i].toRawUTF8(), params[i]->getCurrentValueAsText().toRawUTF8()); }
        std::printf ("  state size %d bytes, mismatched parameters after restore: %d\n", (int) mb.getSize(), mismatches);
        EXPECT (mismatches == 0, "state round trip");

        // a fresh instance (= reopening an FL Studio project) restores the same values
        auto fresh = fm.createPluginInstance (*descs[0], 48000.0, 512, err);
        fresh->setStateInformation (mb.getData(), (int) mb.getSize());
        int mm2 = 0;
        auto fp = fresh->getParameters();
        for (int i = 0; i < fp.size(); ++i)
            if (fp[i]->getCurrentValueAsText() != before[(size_t) i]) ++mm2;
        std::printf ("  fresh instance restore mismatches: %d\n", mm2);
        EXPECT (mm2 == 0, "fresh instance state restore");
    }

    // ---- bypass: output == input when bypassed (after the fade)
    std::printf ("\n[bypass]\n");
    {
        for (auto* prm : p.getParameters()) prm->setValue (prm->getDefaultValue());
        p.getBypassParameter()->setValue (1.0f);
        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512), ref (2, 512);
        juce::MidiBuffer midi;
        float maxDiff = 0.0f;
        for (int b = 0; b < 40; ++b)
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) buf.setSample (c, i, 0.3f * std::sin (0.01f * (float) (b * 512 + i) + (float) c));
            ref.makeCopyOf (buf);
            p.processBlock (buf, midi);
            if (b > 4) for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) maxDiff = std::max (maxDiff, std::abs (buf.getSample (c, i) - ref.getSample (c, i)));
        }
        std::printf ("  max |out - in| while bypassed: %.2e\n", maxDiff);
        EXPECT (maxDiff < 1.0e-5f, "bypass is not transparent");
        p.getBypassParameter()->setValue (0.0f);
    }

    // ---- editor
    std::printf ("\n[editor]\n");
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditorIfNeeded());
        EXPECT (ed != nullptr, "no editor");
        if (ed)
        {
            std::printf ("  editor %dx%d, resizable %s\n", ed->getWidth(), ed->getHeight(), ed->isResizable() ? "yes" : "no");
            ed->setSize (900, 540);
            ed->setSize (1500, 900);
            juce::Image img = ed->createComponentSnapshot (ed->getLocalBounds());
            EXPECT (img.isValid(), "editor snapshot");
            ed.reset();
        }
    }

    // ---- CPU
    std::printf ("\n[cpu, default preset, 48 kHz, block 256]\n");
    {
        p.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0; b < (int) (20.0 * 48000.0 / 256.0); ++b) { buf.clear(); buf.setSample (0, 0, 0.5f); p.processBlock (buf, midi); }
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::printf ("  %.2f %% of one core in real time\n", 100.0 * ms / 20000.0);
    }

    plugin.reset();
    std::printf ("\n%s (%d failure%s)\n", failures ? "HOST TEST FAILED" : "HOST TEST PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
