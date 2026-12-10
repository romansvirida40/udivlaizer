// UDIVLAIZER — developer tool: renders the editor to PNG for several scenarios while real
// audio (drum-like bursts) runs through the processor, so meters / waves / echo flashes are live.
// Usage: udv_snapshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <map>
#include <typeinfo>

namespace
{
void setParam (UdivlaizerProcessor& p, const juce::String& id, float realValue)
{
    if (auto* rp = p.apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (realValue));
}

void runAudio (UdivlaizerProcessor& p, UdivlaizerEditor& ed, float seconds, float burstEvery)
{
    const int block = 1200;   // 25 ms at 48 kHz -> one visualiser frame per block
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    juce::Random rnd (42);
    float t = 0.0f, nextBurst = 0.0f;
    for (float elapsed = 0.0f; elapsed < seconds; elapsed += 0.025f)
    {
        buf.clear();
        if (burstEvery > 0.0f && elapsed >= nextBurst)
        {
            for (int i = 0; i < 2400 && i < block; ++i)
            {
                const float env = std::exp (-(float) i / 300.0f);
                buf.setSample (0, i, 0.7f * env * (rnd.nextFloat() * 2.0f - 1.0f));
                buf.setSample (1, i, 0.7f * env * (rnd.nextFloat() * 2.0f - 1.0f));
            }
            nextBurst += burstEvery;
        }
        p.processBlock (buf, midi);
        ed.getVisualizer().step (0.025f);
        ed.getVisualizer().markDirty();
        t += 0.025f;
    }
}

void save (UdivlaizerEditor& ed, const juce::File& dir, const juce::String& name)
{
    if (auto* proc = dynamic_cast<UdivlaizerProcessor*> (ed.getAudioProcessor()))
        proc->presets.sendSynchronousChangeMessage();   // no message loop in this tool
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat png;
    auto f = dir.getChildFile (name + ".png");
    f.deleteFile();
    juce::FileOutputStream os (f);
    png.writeImageToStream (img, os);
    std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File out (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    out.createDirectory();

    UdivlaizerProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 1200);
    proc.prepareToPlay (48000.0, 1200);
    std::unique_ptr<UdivlaizerEditor> ed (dynamic_cast<UdivlaizerEditor*> (proc.createEditor()));
    ed->setSize (1200, 720);

    auto loadByName = [&] (const juce::String& n)
    {
        const auto& ps = proc.presets.getPresets();
        for (int i = 0; i < (int) ps.size(); ++i) if (ps[(size_t) i].name == n) { proc.presets.loadPreset (i); return; }
    };

    if (argc > 2 && juce::String (argv[2]) == "--interact")
    {
        auto& viz = ed->getVisualizer();
        auto ev = [&viz] (juce::Point<float> pos, juce::Point<float> down, bool dragged)
        {
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                     &viz, &viz, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, dragged);
        };
        auto val = [&proc] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        loadByName ("Echo Into Hall");
        setParam (proc, "dl_feedback", 0.4f); setParam (proc, "rv_size", 0.3f);
        runAudio (proc, *ed, 3.0f, 0.0f);
        auto renderOnce = [&viz] { juce::Image im (juce::Image::ARGB, 1200, 720, true); juce::Graphics g (im); viz.paintEntireComponent (g, false); };
        renderOnce();
        auto m = viz.measure();
        std::printf ("house centre on screen: %.0f, %.0f   echo #1 centre: %.0f, %.0f   copies %d\n",
                     m.houseCentre.x, m.houseCentre.y, m.echoCentre[0].x, m.echoCentre[0].y, m.copies);
        int fails = 0;
        // 1) drag the house: right 60 px + up 60 px -> Size + (60 + 60) / 320 = +0.375
        {
            const float before = val ("rv_size");
            const auto p0 = m.houseCentre;
            viz.mouseMove (ev (p0, p0, false));
            viz.mouseDown (ev (p0, p0, false));
            viz.mouseDrag (ev (p0 + juce::Point<float> (60.0f, -60.0f), p0, true));
            viz.mouseUp (ev (p0 + juce::Point<float> (60.0f, -60.0f), p0, true));
            const float after = val ("rv_size");
            std::printf ("drag house  : rv_size %.3f -> %.3f (expected %.3f)  %s\n", before, after, before + 0.375f, std::abs (after - before - 0.375f) < 0.01f ? "OK" : "FAIL");
            fails += std::abs (after - before - 0.375f) < 0.01f ? 0 : 1;
        }
        runAudio (proc, *ed, 2.0f, 0.0f);
        renderOnce();
        m = viz.measure();
        // 2) drag echo #1 (sync on): right 104 px -> division +4 steps; up 52 px -> feedback +0.2
        {
            const float divBefore = val ("dl_division"), fbBefore = val ("dl_feedback");
            const auto p0 = m.echoCentre[0];
            viz.mouseMove (ev (p0, p0, false));
            viz.mouseDown (ev (p0, p0, false));
            viz.mouseDrag (ev (p0 + juce::Point<float> (104.0f, -52.0f), p0, true));
            viz.mouseUp (ev (p0 + juce::Point<float> (104.0f, -52.0f), p0, true));
            const float divAfter = val ("dl_division"), fbAfter = val ("dl_feedback");
            const bool ok = std::abs (divAfter - divBefore - 4.0f) < 0.5f && std::abs (fbAfter - fbBefore - 0.2f) < 0.01f;
            std::printf ("drag echo   : division %.0f -> %.0f (expected +4), feedback %.3f -> %.3f (expected +0.200)  %s\n",
                         divBefore, divAfter, fbBefore, fbAfter, ok ? "OK" : "FAIL");
            fails += ok ? 0 : 1;
        }
        // 3) drag empty space: orbit only, no parameter changes
        {
            const float sz = val ("rv_size"), fb = val ("dl_feedback");
            const juce::Point<float> p0 (340.0f, 600.0f);
            viz.mouseDown (ev (p0, p0, false));
            viz.mouseDrag (ev (p0 + juce::Point<float> (80.0f, 0.0f), p0, true));
            viz.mouseUp (ev (p0 + juce::Point<float> (80.0f, 0.0f), p0, true));
            const bool ok = sz == val ("rv_size") && fb == val ("dl_feedback");
            std::printf ("drag space  : parameters unchanged  %s\n", ok ? "OK" : "FAIL");
            fails += ok ? 0 : 1;
        }
        // 5) paint cost
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 20; ++i) { viz.step (0.025f); viz.markDirty(); juce::Image im (juce::Image::ARGB, 1200, 720, true); juce::Graphics g (im); g.reduceClipRegion (juce::Rectangle<int> (300, 56, 600, 604)); viz.paintEntireComponent (g, false); }
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 20; ++i) { juce::Image im (juce::Image::ARGB, 1200, 720, true); juce::Graphics g (im); g.reduceClipRegion (juce::Rectangle<int> (20, 420, 60, 80)); viz.paintEntireComponent (g, false); }
            const auto t2 = juce::Time::getMillisecondCounterHiRes();
            std::printf ("paint       : stage frame %.1f ms, region under a card %.2f ms\n", (t1 - t0) / 20.0, (t2 - t1) / 20.0);
            for (int mask : { 0, 1, 2, 4, 8, 16, 31 })
            {
                udv::HouseVisualizer::debugSkip = mask;
                const auto a0 = juce::Time::getMillisecondCounterHiRes();
                juce::Image im (juce::Image::ARGB, 1200, 720, true);
                for (int i = 0; i < 60; ++i) { viz.markDirty(); juce::Graphics g (im); g.reduceClipRegion (juce::Rectangle<int> (300, 56, 600, 604)); viz.paintEntireComponent (g, false); }
                std::printf ("   steady-camera frame, skip mask %2d: %.1f ms\n", mask, (juce::Time::getMillisecondCounterHiRes() - a0) / 60.0);
            }
            udv::HouseVisualizer::debugSkip = 0;
        }
        std::printf ("%s\n", fails ? "INTERACTION TEST FAILED" : "INTERACTION TEST PASSED");
        return fails;
    }

    if (argc > 2 && juce::String (argv[2]) == "--measure")
    {
        for (auto preset : { "Echo Into Hall", "Modern Room", "Cathedral" })
        {
            loadByName (preset);
            std::printf ("\n%s\nsize   floorArea(world)  d(area)   screenArea(px^2)  d(screen)\n", preset);
            float pw = 0, ps = 0;
            for (float sz : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
            {
                setParam (proc, "rv_size", sz);
                runAudio (proc, *ed, 4.0f, 0.0f);
                auto m = ed->getVisualizer().measure();
                std::printf ("%4.2f   %10.3f   %+8.3f   %12.0f   %+8.0f\n", sz, m.worldArea, sz > 0 ? m.worldArea - pw : 0.0f, m.screenArea, sz > 0 ? m.screenArea - ps : 0.0f);
                pw = m.worldArea; ps = m.screenArea;
            }
        }
        std::printf ("\nphantom row (Ping Pong, feedback 70 %%, groove 0 / 50 %%):\n");
        loadByName ("Ping Pong Quarter");
        setParam (proc, "dl_feedback", 0.7f); setParam (proc, "dl_mix", 0.6f);
        for (float gr : { 0.0f, 0.5f })
        {
            setParam (proc, "dl_groove", gr);
            runAudio (proc, *ed, 4.0f, 0.0f);
            auto m = ed->getVisualizer().measure();
            std::printf ("  groove %.0f %%: %d copies, x =", gr * 100.0f, m.copies);
            for (int k = 0; k < m.copies; ++k) std::printf (" %.2f", m.x[k]);
            std::printf ("   z =");
            for (int k = 0; k < m.copies; ++k) std::printf (" %.2f", m.z[k]);
            std::printf ("\n");
        }
        return 0;
    }

    // 1: default (Concert Hall + Tape ping-pong), small room
    loadByName ("Echo Into Hall");
    setParam (proc, "rv_size", 0.15f);
    runAudio (proc, *ed, 3.0f, 0.8f);
    save (*ed, out, "01_small_size");

    // 2: same, large size (house grows, still ONE building)
    setParam (proc, "rv_size", 1.0f);
    runAudio (proc, *ed, 3.0f, 0.8f);
    save (*ed, out, "02_large_size");

    // 3: delay only with high feedback (phantoms)
    loadByName ("Ping Pong Quarter");
    setParam (proc, "dl_feedback", 0.75f); setParam (proc, "dl_mix", 0.6f);
    runAudio (proc, *ed, 3.0f, 1.0f);
    save (*ed, out, "03_delay_phantoms");

    loadByName ("Shuffle Ping Pong");
    setParam (proc, "dl_feedback", 0.7f); setParam (proc, "dl_mix", 0.6f);
    runAudio (proc, *ed, 3.0f, 1.0f);
    save (*ed, out, "04_groove_row");

    loadByName ("Cathedral Shimmer");
    setParam (proc, "rv_freeze", 1.0f); setParam (proc, "dl_freeze", 1.0f);
    runAudio (proc, *ed, 2.0f, 0.5f);
    runAudio (proc, *ed, 1.5f, 0.0f);
    save (*ed, out, "05_freeze");
    setParam (proc, "rv_freeze", 0.0f); setParam (proc, "dl_freeze", 0.0f);

    // space macros: Distance + Wide, colour EQ curve on the reverb card
    loadByName ("Echo Into Hall");
    setParam (proc, "distance", 0.7f); setParam (proc, "wide", 0.8f);
    setParam (proc, "rv_eq_low_gain", -6.0f); setParam (proc, "rv_eq_mid_gain", 3.0f); setParam (proc, "rv_eq_mid_freq", 900.0f);
    setParam (proc, "rv_eq_high_gain", 4.0f); setParam (proc, "rv_eq_tilt", -2.0f);
    for (auto* c : ed->getContent().getChildren())
        if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == "EQ") { b->setToggleState (true, juce::dontSendNotification); b->onClick(); }
    runAudio (proc, *ed, 3.0f, 0.8f);
    save (*ed, out, "06_distance_wide_eq");
    for (auto* c : ed->getContent().getChildren())
        if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == "DECAY") { b->setToggleState (true, juce::dontSendNotification); b->onClick(); }

    setParam (proc, "distance", 0.0f); setParam (proc, "wide", 0.0f);

    // Size grows the FLOOR AREA (Modern Room): 0 / 50 / 100 %
    loadByName ("Modern Room");
    setParam (proc, "dl_on", 1.0f);
    for (float sz : { 0.0f, 0.5f, 1.0f })
    {
        setParam (proc, "rv_size", sz);
        runAudio (proc, *ed, 2.0f, 0.6f);
        save (*ed, out, "size_room_" + juce::String (juce::roundToInt (sz * 100.0f)));
    }
    setParam (proc, "wide", 0.0f);
    runAudio (proc, *ed, 1.0f, 0.0f);
    setParam (proc, "wide", 1.0f);
    runAudio (proc, *ed, 1.5f, 0.6f);
    save (*ed, out, "wide_100");
    setParam (proc, "wide", 0.0f);

    // view modes: Reverb only / Delay only (the other card is hidden, the stage grows)
    {
        auto clickView = [&] (const juce::String& txt)
        {
            for (auto* c : ed->getContent().getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == txt) b->onClick();
        };
        loadByName ("Ping Pong Quarter");
        loadByName ("Concert Hall");           // reverb preset keeps the delay section
        setParam (proc, "dl_feedback", 0.6f); setParam (proc, "dl_mix", 0.5f);
        runAudio (proc, *ed, 2.5f, 0.8f);
        save (*ed, out, "view_both_after_preset");
        clickView ("REVERB");
        runAudio (proc, *ed, 2.5f, 0.8f);
        save (*ed, out, "view_reverb");
        clickView ("DELAY");
        runAudio (proc, *ed, 2.5f, 0.8f);
        save (*ed, out, "view_delay");
        clickView ("BOTH");
        runAudio (proc, *ed, 1.0f, 0.0f);
    }

    // render cost: steady scene, preset switch (morph + re-framing), 1.5x HiDPI
    {
        auto& viz = ed->getVisualizer();
        auto frame = [&] (float scale)
        {
            juce::Image im (juce::Image::ARGB, juce::roundToInt (1200 * scale), juce::roundToInt (720 * scale), true);
            juce::Graphics g (im);
            g.addTransform (juce::AffineTransform::scale (scale));
            viz.markDirty();
            viz.paintEntireComponent (g, false);
            return viz.lastRenderMs;
        };
        for (float scale : { 1.0f, 1.5f })
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 5; ++i) { loadByName (i % 2 ? "Cathedral" : "Echo Into Hall"); viz.markDirty(); auto im = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale); }
            std::printf ("preset switch + full editor repaint @%.1fx: %.1f ms\n", scale, (juce::Time::getMillisecondCounterHiRes() - t0) / 5.0);
        }
        {
            std::map<juce::String, std::pair<double, int>> cost;
            for (auto* c : ed->getContent().getChildren())
            {
                if (! c->isVisible()) continue;
                juce::String n = typeid (*c).name();
                if (auto* k = dynamic_cast<udv::Knob*> (c)) n = k->isHero() ? "Knob(hero)" : "Knob(small)";
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < 4; ++i) { juce::Image im (juce::Image::ARGB, c->getWidth() * 3 / 2 + 1, c->getHeight() * 3 / 2 + 1, true); juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (1.5f)); c->paintEntireComponent (g, true); }
                auto& e = cost[n]; e.first += (juce::Time::getMillisecondCounterHiRes() - t0) / 4.0; e.second++;
            }
            for (auto& [n, e] : cost) if (e.first > 0.3) std::printf ("   paint @1.5x %-40s x%-3d %.2f ms total\n", n.toRawUTF8(), e.second, e.first);
        }
        for (float scale : { 1.0f, 1.5f, 2.0f })
        {
            loadByName ("Echo Into Hall");
            runAudio (proc, *ed, 2.0f, 0.5f);
            double steady = 0.0, sw = 0.0, worst = 0.0;
            for (int i = 0; i < 20; ++i) { viz.step (0.033f); steady += frame (scale); }
            loadByName ("Cathedral");
            for (int i = 0; i < 20; ++i) { viz.step (0.033f); const double ms = frame (scale); sw += ms; worst = std::max (worst, ms); }
            std::printf ("render @%.1fx: steady %.1f ms, during preset switch avg %.1f ms (worst %.1f ms)\n", scale, steady / 20.0, sw / 20.0, worst);
        }
    }

    // artist mode (ARTIST button lights up, preset capsule shows the mode)
    loadByName ("pradabagshawty Type");
    runAudio (proc, *ed, 2.5f, 0.8f);
    save (*ed, out, "artist_mode");

    // 4..8: architectures
    for (auto n : { "Cathedral", "Classic Plate", "Palace", "Sanctuary", "Random Space", "Stone Chamber", "Modern Room" })
    {
        loadByName (n);
        setParam (proc, "dl_on", 1.0f); setParam (proc, "dl_mix", 0.35f); setParam (proc, "dl_feedback", 0.45f);
        runAudio (proc, *ed, 2.5f, 0.6f);
        save (*ed, out, juce::String ("arch_") + juce::String (n).replaceCharacter (' ', '_'));
    }

    // advanced panel + preset browser
    loadByName ("Cathedral Shimmer");
    runAudio (proc, *ed, 1.0f, 0.5f);
    udv::AdvancedPanel* adv = nullptr; udv::PresetBrowser* br = nullptr;
    for (auto* c : ed->getContent().getChildren())
    {
        if (auto* a = dynamic_cast<udv::AdvancedPanel*> (c)) adv = a;
        if (auto* b = dynamic_cast<udv::PresetBrowser*> (c)) br = b;
    }
    auto hideMacros = [&] (bool hide)   // the editor does this in its timer when an overlay opens
    {
        for (auto* c : ed->getContent().getChildren())
            if (auto* k = dynamic_cast<udv::Knob*> (c)) if (k->isMacro()) k->setVisible (! hide);
    };
    hideMacros (true);
    adv->setVisible (true); adv->toFront (false);
    save (*ed, out, "panel_advanced");
    loadByName ("Bouncing Ball");
    runAudio (proc, *ed, 0.5f, 0.0f);
    adv->showPage (4);
    adv->updateEnablement ((int) proc.getParams().dlMode->load(), (int) proc.getParams().dlStyle->load());
    save (*ed, out, "panel_rhythm");
    loadByName ("Echo Into Hall");
    setParam (proc, "distance", 0.5f); setParam (proc, "rv_eq_low_gain", -8.0f); setParam (proc, "rv_eq_mode", 2.0f);
    setParam (proc, "rv_eq_high_gain", 3.0f);
    runAudio (proc, *ed, 0.5f, 0.0f);
    adv->showPage (5);
    save (*ed, out, "panel_eq_space");
    adv->setVisible (false);
    br->setVisible (true); br->toFront (false);
    save (*ed, out, "panel_presets");
    br->setVisible (false);
    hideMacros (false);

    // resized window
    ed->setSize (900, 540);
    save (*ed, out, "resized_small");

    ed.reset();
    return 0;
}
