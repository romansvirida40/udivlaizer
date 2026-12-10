// UDIVLAIZER — parameter-bound controls.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"
#include "Icons.h"

namespace udv
{
using APVTS = juce::AudioProcessorValueTreeState;

/** Rotary slider: Shift / Ctrl drag = fine adjustment, double-click = reset, wheel = step. */
class FineSlider : public juce::Slider
{
public:
    FineSlider() : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox)
    {
        setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        setMouseDragSensitivity (260);
    }
    void mouseDown (const juce::MouseEvent& e) override { updateSensitivity (e); juce::Slider::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { updateSensitivity (e); juce::Slider::mouseDrag (e); }
private:
    void updateSensitivity (const juce::MouseEvent& e)
    {
        setMouseDragSensitivity (e.mods.isShiftDown() || e.mods.isCommandDown() || e.mods.isCtrlDown() ? 1800 : 260);
    }
};

/** Knob visual families: big machined hero dials per engine, small graphite detail knobs. */
enum class KnobKind { HeroReverb = 0, HeroDelay, SmallReverb, SmallDelay, SpaceMacro };

class Knob : public juce::Component
{
public:
    Knob (APVTS& s, const juce::String& paramId, const juce::String& labelText, const juce::String& tip,
          bool bipolar = false, KnobKind k = KnobKind::SmallReverb)
        : label (labelText), kind (k)
    {
        slider.getProperties().set ("bipolar", bipolar);
        slider.getProperties().set ("kind", (int) kind);
        addAndMakeVisible (slider);
        att = std::make_unique<APVTS::SliderAttachment> (s, paramId, slider);
        if (auto* p = s.getParameter (paramId))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTooltip (tip + ru ("\n\nДвойной клик — сброс  |  Shift / Ctrl + перетаскивание — точная настройка"));
        slider.onValueChange = [this] { repaint(); };
        slider.addMouseListener (this, false);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void enablementChanged() override { slider.setEnabled (isEnabled()); repaint(); }

    bool isHero() const noexcept { return kind == KnobKind::HeroReverb || kind == KnobKind::HeroDelay || kind == KnobKind::SpaceMacro; }
    bool isMacro() const noexcept { return kind == KnobKind::SpaceMacro; }
    bool isDelay() const noexcept { return kind == KnobKind::HeroDelay || kind == KnobKind::SmallDelay; }

    void paint (juce::Graphics& g) override
    {
        const float a = isEnabled() ? 1.0f : 0.35f;
        auto r = getLocalBounds();
        const auto accent = isMacro() ? theme::spHot1 : isDelay() ? theme::dlHot1 : theme::rvHot1;
        const bool active = slider.isMouseOverOrDragging();
        if (isMacro())
        {
            // soft dark halo so the macro reads clearly over the 3D scene
            const auto c = getLocalBounds().toFloat().getCentre();
            const float rr = (float) std::min (getWidth(), getHeight()) * 0.5f;   // fades out inside the bounds (no visible box edge)
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff07060a).withAlpha (0.78f * a), c.x, c.y,
                                                     juce::Colour (0xff07060a).withAlpha (0.0f), c.x + rr, c.y, true));
            g.fillEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f);
            g.setFont (theme::caps (11.5f, 0.32f));
            g.setColour (accent.withMultipliedAlpha (a));
            g.drawText (label.toUpperCase(), r.removeFromTop (16), juce::Justification::centred, false);
            g.setFont (theme::mono (13.5f, true));
            g.setColour ((active ? accent : theme::text).withMultipliedAlpha (a));
            g.drawText (slider.getTextFromValue (slider.getValue()), r.removeFromBottom (18), juce::Justification::centred, false);
        }
        else if (isHero())
        {
            g.setFont (theme::caps (10.5f, 0.24f));
            g.setColour (accent.withMultipliedAlpha (a * 0.85f));
            g.drawText (label.toUpperCase(), r.removeFromTop (16), juce::Justification::centred, false);
            g.setFont (theme::mono (13.5f, true));
            g.setColour ((active ? accent : theme::text).withMultipliedAlpha (a));
            g.drawText (slider.getTextFromValue (slider.getValue()), r.removeFromBottom (18), juce::Justification::centred, false);
        }
        else
        {
            g.setFont (theme::caps (8.5f, 0.1f));
            g.setColour ((active ? theme::text : theme::textDim).withMultipliedAlpha (a));
            g.drawText (label.toUpperCase(), r.removeFromTop (12), juce::Justification::centred, false);
            g.setFont (theme::mono (10.0f));
            g.setColour ((active ? accent : theme::text.withAlpha (0.78f)).withMultipliedAlpha (a));
            g.drawText (slider.getTextFromValue (slider.getValue()), r.removeFromBottom (13), juce::Justification::centred, false);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (isHero()) { r.removeFromTop (16); r.removeFromBottom (18); }
        else          { r.removeFromTop (12); r.removeFromBottom (13); }
        const int d = std::min ({ r.getWidth(), r.getHeight(), isMacro() ? 100 : isHero() ? 92 : 44 });
        slider.setBounds (r.withSizeKeepingCentre (d, d));
    }

    FineSlider slider;

private:
    juce::String label;
    KnobKind kind;
    std::unique_ptr<APVTS::SliderAttachment> att;
};

/** Segmented selector bound to a choice parameter (glass pill). */
class SegmentedChoice : public juce::Component, public juce::SettableTooltipClient
{
public:
    SegmentedChoice (APVTS& s, const juce::String& paramId, juce::StringArray labelsIn, juce::Colour accentIn = theme::amber)
        : labels (std::move (labelsIn)), accent (accentIn)
    {
        auto* p = s.getParameter (paramId);
        jassert (p != nullptr);
        att = std::make_unique<juce::ParameterAttachment> (*p, [this] (float v) { index = juce::roundToInt (v); repaint(); }, s.undoManager);
        att->sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        const float a = isEnabled() ? 1.0f : 0.35f;
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const float rad = b.getHeight() * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.28f * a));
        g.fillRoundedRectangle (b, rad);
        g.setColour (juce::Colours::white.withAlpha (0.05f * a));
        g.drawRoundedRectangle (b, rad, 1.0f);
        const float w = b.getWidth() / (float) labels.size();
        for (int i = 0; i < labels.size(); ++i)
        {
            auto seg = juce::Rectangle<float> (b.getX() + w * (float) i, b.getY(), w, b.getHeight()).reduced (2.5f);
            if (i == index)
            {
                g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.30f * a), seg.getX(), seg.getY(),
                                                         accent.withAlpha (0.14f * a), seg.getX(), seg.getBottom(), false));
                g.fillRoundedRectangle (seg, seg.getHeight() * 0.5f);
                g.setColour (accent.withAlpha (0.55f * a));
                g.drawRoundedRectangle (seg, seg.getHeight() * 0.5f, 1.0f);
            }
            g.setFont (theme::caps (9.5f, 0.1f));
            g.setColour ((i == index ? accent.brighter (0.3f) : (hover == i ? theme::text : theme::textDim)).withMultipliedAlpha (a));
            g.drawText (labels[i], seg, juce::Justification::centred, false);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { const int h = segmentAt (e.x); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! isEnabled()) return;
        const int i = segmentAt (e.x);
        if (i >= 0 && i != index) att->setValueAsCompleteGesture ((float) i);
    }

private:
    int segmentAt (int x) const { return juce::jlimit (0, labels.size() - 1, x * labels.size() / std::max (1, getWidth())); }

    juce::StringArray labels;
    juce::Colour accent;
    int index = 0, hover = -1;
    std::unique_ptr<juce::ParameterAttachment> att;
};

/** Small icon button (optionally toggling). */
class IconButton : public juce::Button
{
public:
    IconButton (icons::Id i, const juce::String& tip, juce::Colour accentIn = theme::amber) : juce::Button (tip), icon (i), accent (accentIn)
    {
        setTooltip (tip);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const float a = isEnabled() ? 1.0f : 0.3f;
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        if (on || over)
        {
            g.setColour ((on ? accent.withAlpha (0.16f) : juce::Colours::white.withAlpha (down ? 0.10f : 0.06f)).withMultipliedAlpha (a));
            g.fillRoundedRectangle (r, std::min (r.getWidth(), r.getHeight()) * 0.5f);
        }
        const auto col = on ? accent : (over ? theme::text : theme::textDim);
        icons::draw (g, icon, r.reduced (r.getHeight() * 0.27f), col.withMultipliedAlpha (a), 1.4f);
    }
private:
    icons::Id icon;
    juce::Colour accent;
};

/** Pill toggle with text (e.g. PRIME, LIMITER, SYNC). */
class ParamToggle : public juce::TextButton
{
public:
    ParamToggle (APVTS& s, const juce::String& paramId, const juce::String& buttonText, const juce::String& tip)
        : juce::TextButton (buttonText)
    {
        setClickingTogglesState (true);
        setTooltip (tip);
        att = std::make_unique<APVTS::ButtonAttachment> (s, paramId, *this);
    }
private:
    std::unique_ptr<APVTS::ButtonAttachment> att;
};

/** Engine power switch (icon). */
class PowerButton : public juce::ToggleButton
{
public:
    PowerButton (APVTS& s, const juce::String& paramId, const juce::String& tip, juce::Colour accentIn)
        : accent (accentIn)
    {
        setTooltip (tip);
        att = std::make_unique<APVTS::ButtonAttachment> (s, paramId, *this);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.35f), r.getCentreX(), r.getCentreY(),
                                                     accent.withAlpha (0.0f), r.getRight(), r.getCentreY(), true));
            g.fillEllipse (r);
        }
        icons::draw (g, icons::Id::Power, r.reduced (r.getWidth() * 0.2f), on ? accent : (over ? theme::textDim : theme::textFaint), 1.6f);
    }
private:
    juce::Colour accent;
    std::unique_ptr<APVTS::ButtonAttachment> att;
};

/** FREEZE pill: snowflake + label, frost glow when engaged. */
class FreezeButton : public juce::ToggleButton
{
public:
    FreezeButton (APVTS& s, const juce::String& paramId, const juce::String& tip)
    {
        setTooltip (tip);
        att = std::make_unique<APVTS::ButtonAttachment> (s, paramId, *this);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        const float rad = r.getHeight() * 0.5f;
        if (on)
        {
            g.setColour (theme::frost.withAlpha (0.10f));
            g.fillRoundedRectangle (r.expanded (2.0f), rad + 2.0f);
            g.setGradientFill (juce::ColourGradient (theme::frost.withAlpha (0.32f), r.getX(), r.getY(), theme::frost.withAlpha (0.12f), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (over ? 0.07f : 0.035f));
            g.fillRoundedRectangle (r, rad);
        }
        g.setColour (on ? theme::frost.withAlpha (0.8f) : juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (r, rad, 1.0f);
        const auto col = on ? theme::frost : (over ? theme::text : theme::textDim);
        icons::draw (g, icons::Id::Snowflake, r.withWidth (r.getHeight()).reduced (r.getHeight() * 0.22f).translated (4.0f, 0.0f), col, 1.2f);
        g.setFont (theme::caps (9.0f, 0.16f));
        g.setColour (col);
        g.drawText ("FREEZE", r.withTrimmedLeft (r.getHeight() + 2.0f), juce::Justification::centredLeft, false);
    }
private:
    std::unique_ptr<APVTS::ButtonAttachment> att;
};

class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (APVTS& s, const juce::String& paramId, const juce::String& tip)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (paramId)))
            addItemList (c->choices, 1);
        setTooltip (tip);
        att = std::make_unique<APVTS::ComboBoxAttachment> (s, paramId, *this);
    }
private:
    std::unique_ptr<APVTS::ComboBoxAttachment> att;
};

/** Slim stereo peak meter fed from processor telemetry. */
class LevelMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setLevels (float l, float r)
    {
        auto ease = [] (float cur, float v) { return v > cur ? v : cur * 0.88f + v * 0.12f; };
        levelL = ease (levelL, l); levelR = ease (levelR, r);
        peakHold = std::max (std::max (levelL, levelR), peakHold * 0.985f);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto textArea = r.removeFromRight (40.0f);
        auto toX = [] (float lin) { const float db = juce::Decibels::gainToDecibels (lin, -60.0f); return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f); };
        auto bar = [&] (juce::Rectangle<float> b, float lin)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            const float x = toX (lin);
            g.setGradientFill (juce::ColourGradient (theme::copper, b.getX(), 0, lin > 0.98f ? theme::rose : theme::rvHot1, b.getRight(), 0, false));
            g.fillRoundedRectangle (b.withWidth (std::max (b.getHeight(), b.getWidth() * x)), b.getHeight() * 0.5f);
        };
        const float h = 3.0f, gap = 3.0f;
        const float y0 = r.getCentreY() - h - gap * 0.5f;
        bar ({ r.getX(), y0, r.getWidth() - 6.0f, h }, levelL);
        bar ({ r.getX(), y0 + h + gap, r.getWidth() - 6.0f, h }, levelR);
        g.setFont (theme::mono (10.0f));
        g.setColour (peakHold > 0.98f ? theme::rose : theme::textDim);
        const float db = juce::Decibels::gainToDecibels (peakHold, -60.0f);
        g.drawText (db <= -59.9f ? "-inf" : juce::String (db, 1), textArea, juce::Justification::centredRight, false);
    }
    void mouseDown (const juce::MouseEvent&) override { peakHold = 0.0f; }
private:
    float levelL = 0.0f, levelR = 0.0f, peakHold = 0.0f;
};

} // namespace udv
