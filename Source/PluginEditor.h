// UDIVLAIZER — editor. All layout happens on a fixed 1200 x 720 design canvas that is
// uniformly scaled to the window size (aspect-locked, resizable 70 % .. 150 %).
#pragma once

#include "PluginProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/Controls.h"
#include "ui/HouseVisualizer.h"
#include "ui/PresetBrowser.h"
#include "ui/Graphs.h"

namespace udv
{
/** Advanced settings overlay with tabs. */
class AdvancedPanel : public juce::Component
{
public:
    AdvancedPanel (UdivlaizerProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void updateEnablement (int delayMode, int delayStyle);
    void showPage (int page) { showTab (page); }
    std::function<void()> onClose;

private:
    void showTab (int t);
    juce::Rectangle<int> tabBounds (int i) const;

    int tab = 0;
    static int pageForButton (int i);
    juce::StringArray tabNames { "REVERB", "DELAY", "TAPS", "GLOBAL", "RHYTHM", "EQ / SPACE" };
    std::vector<std::unique_ptr<juce::Component>> pages[6];
    UdivlaizerProcessor& proc;
    ParamCombo* rhythmCombo = nullptr;
    std::vector<Knob*> rhythmKnobs, grooveKnobs;
    std::vector<std::unique_ptr<Knob>> tapKnobs;
    std::unique_ptr<ParamCombo> ratioCombo;
    juce::Label ratioLabel;
    juce::TextButton closeBtn { "Close" };
    Knob* detuneKnob = nullptr; Knob* duckKnob = nullptr; Knob* duckRelKnob = nullptr;
    std::vector<juce::Component*> tapComponents;
};
} // namespace udv

namespace udv
{
/** Compact horizontal parameter slider (label | track | value) for the dock / top bar. */
class PillSlider : public juce::Component, public juce::SettableTooltipClient
{
public:
    PillSlider (APVTS& s, const juce::String& paramId, const juce::String& labelText, juce::Colour c1, juce::Colour c2, const juce::String& tip);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> track() const;
    juce::RangedAudioParameter* param;
    std::unique_ptr<juce::ParameterAttachment> att;
    juce::String label; juce::Colour col1, col2;
    float value = 0.0f, dragStartValue = 0.0f;
};

/** Preset name in the centre capsule. */
class PresetNameButton : public juce::Button
{
public:
    PresetNameButton() : juce::Button ("preset") {}
    void set (const juce::String& n, const juce::String& c, bool m) { name = n; cat = c; modified = m; repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::String name, cat; bool modified = false;
};
} // namespace udv

class UdivlaizerEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit UdivlaizerEditor (UdivlaizerProcessor&);
    ~UdivlaizerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    udv::HouseVisualizer& getVisualizer() { return *viz; }
    juce::Component& getContent() { return content; }

private:
    /** Opaque header strip and translucent glass cards are drawn by the content component. */
    struct Content : juce::Component
    {
        UdivlaizerEditor* owner = nullptr;
        void paintOverChildren (juce::Graphics&) override {}
    };
    struct Chrome : juce::Component   // glass cards + header + dock, above the scene, below the controls
    {
        UdivlaizerEditor* owner = nullptr;
        int which = 0;                 // 0 header, 1 reverb card, 2 delay card, 3 dock
        Chrome() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { owner->paintChrome (g, which); }
    };

    void paintChrome (juce::Graphics&, int which);
    void layoutContent();
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { updatePresetLabel(); }
    void updatePresetLabel();
    void showPresetMenu();
    void showFileMenu();
    void toggleOverlay (juce::Component& c);
    void setViewMode (int mode);          // 0 both, 1 reverb only, 2 delay only
    int viewMode = 0;
    std::vector<juce::Component*> rvCard, dlCard;
    void handleTap();

    UdivlaizerProcessor& proc;
    udv::UdvLookAndFeel lnf;
    Content content;
    Chrome chromeTop, chromeLeft, chromeRight, chromeDock;
    juce::TooltipWindow tooltips { this, 650 };

    // header
    udv::IconButton prevBtn { udv::icons::Id::Prev, udv::ru ("Предыдущий пресет") }, nextBtn { udv::icons::Id::Next, udv::ru ("Следующий пресет") };
    udv::PresetNameButton presetBtn;
    udv::IconButton randomBtn { udv::icons::Id::Dice, udv::ru ("Случайный пресет") }, saveBtn { udv::icons::Id::Save, udv::ru ("Сохранить пресет") },
                    menuBtn { udv::icons::Id::Dots, udv::ru ("Сохранить как, переименовать, удалить, папка") };
    juce::TextButton aBtn { "A" }, bBtn { "B" }, copyAbBtn { "A > B" };
    juce::TextButton artistBtn { "ARTIST" };    // reverb + delay modes in the style of an artist
    void showArtistMenu();
    udv::IconButton undoBtn { udv::icons::Id::Undo, udv::ru ("Отменить") }, redoBtn { udv::icons::Id::Redo, udv::ru ("Повторить") };
    std::unique_ptr<udv::PillSlider> outSlider;
    std::unique_ptr<udv::PowerButton> bypassBtn;
    udv::LevelMeter meter;

    // reverb card
    std::unique_ptr<udv::PowerButton> rvPower;
    std::unique_ptr<udv::FreezeButton> rvFreeze;
    std::unique_ptr<udv::ParamCombo> rvAlgo;
    std::unique_ptr<udv::SegmentedChoice> rvColor;
    std::vector<std::unique_ptr<udv::Knob>> rvHero, rvKnobs;
    std::unique_ptr<udv::DecayCurveEditor> curve;
    std::unique_ptr<udv::EqCurveEditor> eqCurve;
    juce::TextButton curveDecayBtn { "DECAY" }, curveEqBtn { "EQ" };
    void showCurve (bool eq);

    // delay card
    std::unique_ptr<udv::PowerButton> dlPower;
    std::unique_ptr<udv::FreezeButton> dlFreeze;
    std::unique_ptr<udv::ParamCombo> dlStyle, dlMode, dlDiv;
    std::unique_ptr<udv::ParamToggle> syncBtn, primeBtn;
    udv::IconButton tapBtn { udv::icons::Id::Tap, udv::ru ("Tap tempo: стучи в ритм — время возьмётся из интервала (SYNC выключится)."), udv::theme::dlHot1 };
    std::vector<std::unique_ptr<udv::Knob>> dlHero, dlKnobs;
    udv::Knob* dlTimeKnob = nullptr; udv::Knob* dlPitchKnob = nullptr;
    udv::Knob* dlGrooveKnob = nullptr; udv::Knob* dlAccentKnob = nullptr;
    std::unique_ptr<udv::EchoTimeline> timeline;
    std::vector<double> tapTimes;

    // stage + dock
    std::unique_ptr<udv::HouseVisualizer> viz;
    std::unique_ptr<udv::SegmentedChoice> routing;
    std::unique_ptr<udv::Knob> distanceKnob, wideKnob;   // space macros above the dock
    juce::TextButton viewBoth { "BOTH" }, viewRv { "REVERB" }, viewDl { "DELAY" };
    std::unique_ptr<udv::PillSlider> bleedSlider;
    udv::IconButton advancedBtn { udv::icons::Id::Sliders, udv::ru ("Расширенные настройки") }, browserBtn { udv::icons::Id::Folder, udv::ru ("Браузер пресетов") };
    std::unique_ptr<udv::AdvancedPanel> advanced;
    std::unique_ptr<udv::PresetBrowser> browser;
    bool lastRv = true, lastDl = true;
    double lastBpm = -1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UdivlaizerEditor)
};
