// UDIVLAIZER — custom LookAndFeel implementation.
#include "LookAndFeel.h"

namespace udv
{
using namespace theme;

UdvLookAndFeel::UdvLookAndFeel()
{
    setDefaultSansSerifTypeface (theme::sansFace (theme::Regular));
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::ComboBox::backgroundColourId, panelHi);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::PopupMenu::backgroundColourId, panelHi);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, copper.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, amber);
    setColour (juce::TextButton::buttonColourId, panelHi);
    setColour (juce::TextButton::buttonOnColourId, copper);
    setColour (juce::TextButton::textColourOffId, textDim);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, panelHi);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, line);
    setColour (juce::TextEditor::focusedOutlineColourId, copper);
    setColour (juce::TextEditor::highlightColourId, copper.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, amber);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, line);
    setColour (juce::TooltipWindow::backgroundColourId, panelHi);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::ScrollBar::thumbColourId, lineHi);
}

namespace
{
    void drawBody (juce::Graphics& g, juce::Point<float> c, float br, int img, float alpha)
    {
        // the rendered knob occupies 80 % of its image (rest = soft shadow)
        const auto im = theme::knobImage (img);
        const float side = br * 2.0f / 0.80f;
        g.setOpacity (alpha);
        g.drawImage (im, juce::Rectangle<float> (c.x - side * 0.5f, c.y - side * 0.5f, side, side), juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);
    }

    void engravedPointer (juce::Graphics& g, juce::Point<float> c, float ang, float r0, float r1, juce::Colour led, float alpha)
    {
        const juce::Point<float> p0 (c.x + std::sin (ang) * r0, c.y - std::cos (ang) * r0);
        const juce::Point<float> p1 (c.x + std::sin (ang) * r1, c.y - std::cos (ang) * r1);
        g.setColour (juce::Colours::black.withAlpha (0.55f * alpha));
        g.drawLine ({ p0, p1 }, 3.2f);
        g.setColour (juce::Colours::white.withAlpha (0.18f * alpha));
        g.drawLine ({ p0.translated (-0.6f, -0.6f), p1.translated (-0.6f, -0.6f) }, 0.8f);
        g.setColour (led.withAlpha (0.45f * alpha));
        g.fillEllipse (p1.x - 4.0f, p1.y - 4.0f, 8.0f, 8.0f);
        g.setColour (led.brighter (0.4f).withAlpha (alpha));
        g.fillEllipse (p1.x - 1.8f, p1.y - 1.8f, 3.6f, 3.6f);
    }

    void heroReverbDial (juce::Graphics& g, juce::Point<float> c, float r, float pos, float a0, float a1, bool bipolar, float alpha, bool hover)
    {
        const float ang = a0 + pos * (a1 - a0);
        const float mid = (a0 + a1) * 0.5f;
        // scale ring
        const int nTicks = 41;
        for (int i = 0; i < nTicks; ++i)
        {
            const float u = (float) i / (float) (nTicks - 1);
            const float ta = a0 + u * (a1 - a0);
            const bool major = i % 10 == 0;
            const float r0 = r - (major ? 6.5f : 4.0f), r1 = r - 1.0f;
            const bool lit = bipolar ? ((ta - mid) * (ang - mid) >= 0.0f && std::abs (ta - mid) <= std::abs (ang - mid)) : ta <= ang + 0.001f;
            const auto col = lit ? rvHot1.interpolatedWith (rvHot2, u) : juce::Colours::white.withAlpha (major ? 0.22f : 0.10f);
            g.setColour (col.withMultipliedAlpha (alpha));
            g.drawLine (c.x + std::sin (ta) * r0, c.y - std::cos (ta) * r0, c.x + std::sin (ta) * r1, c.y - std::cos (ta) * r1, major ? 1.5f : 1.0f);
        }
        // glowing value arc in a recessed track
        const float ar = r - 10.0f;
        const float from = bipolar ? mid : a0;
        juce::Path track; track.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
        g.setColour (juce::Colours::black.withAlpha (0.45f * alpha));
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (std::abs (ang - from) > 0.001f)
        {
            juce::Path arc; arc.addCentredArc (c.x, c.y, ar, ar, 0.0f, std::min (from, ang), std::max (from, ang), true);
            g.setColour (rvHot1.withAlpha ((hover ? 0.22f : 0.13f) * alpha));
            g.strokePath (arc, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (rvHot2.withMultipliedAlpha (alpha), c.x - r, c.y + r, rvHot1.withMultipliedAlpha (alpha), c.x + r, c.y - r, false));
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const float br = r * 0.60f;
        drawBody (g, c, br, 0, alpha);
        engravedPointer (g, c, ang, br * 0.22f, br * 0.66f, rvHot1, alpha);
    }

    void heroDelayReel (juce::Graphics& g, juce::Point<float> c, float r, float pos, float a0, float a1, bool bipolar, float alpha, bool hover)
    {
        const float ang = a0 + pos * (a1 - a0);
        const int nSeg = 28;
        const float segSpan = (a1 - a0) / (float) nSeg;
        const float mid = (a0 + a1) * 0.5f;
        for (int i = 0; i < nSeg; ++i)
        {
            const float s0 = a0 + segSpan * (float) i + segSpan * 0.2f, s1 = a0 + segSpan * (float) (i + 1) - segSpan * 0.2f;
            const float sc = 0.5f * (s0 + s1);
            const bool lit = bipolar ? ((sc - mid) * (ang - mid) >= 0.0f && std::abs (sc - mid) <= std::abs (ang - mid) + segSpan * 0.5f)
                                     : sc <= ang + segSpan * 0.5f;
            const float u = (float) i / (float) (nSeg - 1);
            juce::Path seg; seg.addCentredArc (c.x, c.y, r - 4.0f, r - 4.0f, 0.0f, s0, s1, true);
            if (lit)
            {
                const auto col = dlHot1.interpolatedWith (dlHot2, u);
                g.setColour (col.withAlpha ((hover ? 0.28f : 0.18f) * alpha));
                g.strokePath (seg, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (col.withMultipliedAlpha (alpha));
            }
            else g.setColour (juce::Colours::white.withAlpha (0.07f * alpha));
            g.strokePath (seg, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }
        const float br = r * 0.64f;
        drawBody (g, c, br, 1, alpha);
        // reel cut-outs rotate with the value
        for (int k = 0; k < 3; ++k)
        {
            const float ha = ang + (float) k * juce::MathConstants<float>::twoPi / 3.0f;
            const float hx = c.x + std::sin (ha) * br * 0.42f, hy = c.y - std::cos (ha) * br * 0.42f, hr = br * 0.17f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050405).withMultipliedAlpha (alpha), hx, hy - hr,
                                                     juce::Colour (0xff2a1d28).withMultipliedAlpha (alpha), hx, hy + hr, false));
            g.fillEllipse (hx - hr, hy - hr, hr * 2.0f, hr * 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.12f * alpha));
            g.drawEllipse (hx - hr, hy - hr + 0.6f, hr * 2.0f, hr * 2.0f, 0.8f);
        }
        const float tip = br * 0.80f;
        g.setColour (juce::Colours::black.withAlpha (0.5f * alpha));
        g.drawLine (c.x + std::sin (ang) * br * 0.62f, c.y - std::cos (ang) * br * 0.62f, c.x + std::sin (ang) * tip, c.y - std::cos (ang) * tip, 3.4f);
        g.setColour (dlHot1.brighter (0.3f).withMultipliedAlpha (alpha));
        g.drawLine (c.x + std::sin (ang) * br * 0.62f, c.y - std::cos (ang) * br * 0.62f, c.x + std::sin (ang) * tip, c.y - std::cos (ang) * tip, 1.6f);
    }

    /** Space macro (Distance / Wide): pearl body inside a "radar" — concentric orbit rings,
        one continuous aqua->periwinkle sweep with a halo and a glowing satellite on the value. */
    void spaceMacro (juce::Graphics& g, juce::Point<float> c, float r, float pos, float a0, float a1, float alpha, bool hover)
    {
        const float ang = a0 + pos * (a1 - a0);
        // radar orbits
        for (int k = 0; k < 3; ++k)
        {
            const float rr = r - 1.0f - (float) k * 5.0f;
            g.setColour (spHot1.withAlpha ((k == 0 ? 0.16f : 0.07f) * alpha));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, k == 0 ? 1.0f : 0.7f);
        }
        // dotted scale on the outer orbit
        for (int i = 0; i <= 24; ++i)
        {
            const float ta = a0 + (float) i / 24.0f * (a1 - a0);
            const bool lit = ta <= ang + 0.001f;
            const float d = i % 6 == 0 ? 1.9f : 1.1f;
            g.setColour ((lit ? spHot1.interpolatedWith (spHot2, (float) i / 24.0f) : juce::Colours::white.withAlpha (0.18f)).withMultipliedAlpha (alpha));
            g.fillEllipse (c.x + std::sin (ta) * (r - 1.0f) - d, c.y - std::cos (ta) * (r - 1.0f) - d, d * 2.0f, d * 2.0f);
        }
        // value sweep
        const float ar = r - 9.0f;
        juce::Path track; track.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
        g.setColour (juce::Colours::black.withAlpha (0.5f * alpha));
        g.strokePath (track, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (ang - a0 > 0.001f)
        {
            juce::Path arc; arc.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, ang, true);
            g.setColour (spHot2.withAlpha ((hover ? 0.26f : 0.16f) * alpha));
            g.strokePath (arc, juce::PathStrokeType (14.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (spHot1.withMultipliedAlpha (alpha), c.x - r, c.y + r * 0.4f,
                                                     spHot2.withMultipliedAlpha (alpha), c.x + r, c.y + r * 0.4f, false));
            g.strokePath (arc, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // satellite
        const juce::Point<float> sp (c.x + std::sin (ang) * ar, c.y - std::cos (ang) * ar);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.9f * alpha), sp.x, sp.y,
                                                 spHot1.withAlpha (0.0f), sp.x + 10.0f, sp.y, true));
        g.fillEllipse (sp.x - 10.0f, sp.y - 10.0f, 20.0f, 20.0f);
        g.setColour (juce::Colours::white.withAlpha (alpha));
        g.fillEllipse (sp.x - 3.0f, sp.y - 3.0f, 6.0f, 6.0f);
        // pearl body + inner aqua glow ring
        const float br = r * 0.58f;
        g.setColour (spHot1.withAlpha (0.10f * alpha * (0.6f + pos)));
        g.fillEllipse (c.x - br * 1.18f, c.y - br * 1.18f, br * 2.36f, br * 2.36f);
        drawBody (g, c, br, 3, alpha);
        const float p0 = br * 0.30f, p1 = br * 0.70f;
        g.setColour (juce::Colour (0xff3a3446).withAlpha (0.85f * alpha));
        g.drawLine (c.x + std::sin (ang) * p0, c.y - std::cos (ang) * p0, c.x + std::sin (ang) * p1, c.y - std::cos (ang) * p1, 2.6f);
    }

    void smallKnob (juce::Graphics& g, juce::Point<float> c, float r, float pos, float a0, float a1, bool bipolar, float alpha, bool hover, juce::Colour accent)
    {
        const float ang = a0 + pos * (a1 - a0);
        juce::Path track; track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, a0, a1, true);
        g.setColour (juce::Colours::black.withAlpha (0.45f * alpha));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float from = bipolar ? (a0 + a1) * 0.5f : a0;
        if (std::abs (ang - from) > 0.001f)
        {
            juce::Path arc; arc.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, std::min (from, ang), std::max (from, ang), true);
            if (hover) { g.setColour (accent.withAlpha (0.2f * alpha)); g.strokePath (arc, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
            g.setColour (accent.withMultipliedAlpha (alpha));
            g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const float br = r * 0.60f;
        drawBody (g, c, br, 2, alpha);
        g.setColour (juce::Colours::black.withAlpha (0.5f * alpha));
        g.drawLine (c.x + std::sin (ang) * br * 0.2f, c.y - std::cos (ang) * br * 0.2f, c.x + std::sin (ang) * br * 0.72f, c.y - std::cos (ang) * br * 0.72f, 2.4f);
        g.setColour (accent.brighter (0.2f).withMultipliedAlpha (alpha));
        g.drawLine (c.x + std::sin (ang) * br * 0.2f, c.y - std::cos (ang) * br * 0.2f, c.x + std::sin (ang) * br * 0.72f, c.y - std::cos (ang) * br * 0.72f, 1.2f);
    }
}

void UdvLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float a0, float a1, juce::Slider& s)
{
    const float alpha = s.isEnabled() ? 1.0f : 0.32f;
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const int kind = (int) s.getProperties().getWithDefault ("kind", 2);
    const bool hover = s.isMouseOverOrDragging();
    switch (kind)
    {
        case 0:  heroReverbDial (g, c, r, pos, a0, a1, bipolar, alpha, hover); break;
        case 1:  heroDelayReel (g, c, r, pos, a0, a1, bipolar, alpha, hover); break;
        case 3:  smallKnob (g, c, r, pos, a0, a1, bipolar, alpha, hover, dlHot1); break;
        case 4:  spaceMacro (g, c, r, pos, a0, a1, alpha, hover); break;
        default: smallKnob (g, c, r, pos, a0, a1, bipolar, alpha, hover, rvHot1); break;
    }
}

void UdvLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const float alpha = box.isEnabled() ? 1.0f : 0.35f;
    const auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    const float rad = 7.0f;
    g.setColour (juce::Colours::black.withAlpha (0.30f * alpha));
    g.fillRoundedRectangle (b, rad);
    g.setColour (juce::Colours::white.withAlpha ((box.isMouseOver (true) ? 0.12f : 0.06f) * alpha));
    g.drawRoundedRectangle (b, rad, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 3.5f, ay - 1.5f);
    arrow.lineTo (ax, ay + 2.0f);
    arrow.lineTo (ax + 3.5f, ay - 1.5f);
    g.setColour (textDim.withMultipliedAlpha (alpha));
    g.strokePath (arrow, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void UdvLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 0, box.getWidth() - 26, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

void UdvLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const float alpha = b.isEnabled() ? 1.0f : 0.35f;
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float rad = std::min (r.getHeight() * 0.5f, 9.0f);
    const bool on = b.getToggleState();
    const juce::Colour acc = b.getProperties().contains ("accent") ? juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["accent"]) : amber;
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (acc.withAlpha (0.30f * alpha), r.getX(), r.getY(), acc.withAlpha (0.13f * alpha), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (acc.withAlpha (0.55f * alpha));
        g.drawRoundedRectangle (r, rad, 1.0f);
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha ((down ? 0.10f : (over ? 0.07f : 0.035f)) * alpha));
        g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::white.withAlpha ((over ? 0.12f : 0.07f) * alpha));
        g.drawRoundedRectangle (r, rad, 1.0f);
    }
}

void UdvLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const float alpha = b.isEnabled() ? 1.0f : 0.35f;
    g.setFont ((bool) b.getProperties().getWithDefault ("tiny", false) ? theme::caps (7.5f, 0.18f) : getTextButtonFont (b, b.getHeight()));
    const juce::Colour acc = b.getProperties().contains ("accent") ? juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["accent"]) : amber;
    const auto col = b.getToggleState() ? acc.brighter (0.3f) : (over ? text : textDim);
    g.setColour (col.withMultipliedAlpha (alpha));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, false);
}

void UdvLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (juce::Colour (0xff17141a));
    g.setTiledImageFill (theme::grain(), 0, 0, 0.03f);
    g.fillAll();
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRect (0, 0, w, h, 1);
}

void UdvLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                        bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& txt,
                                        const juce::String&, const juce::Drawable*, const juce::Colour*)
{
    if (isSeparator)
    {
        g.setColour (line);
        g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }
    auto r = area.reduced (2, 0);
    if (isHighlighted && isActive)
    {
        g.setColour (copper.withAlpha (0.2f));
        g.fillRoundedRectangle (r.toFloat(), 2.0f);
    }
    if (isTicked)
    {
        g.setColour (amber);
        g.fillEllipse ((float) r.getX() + 7.0f, (float) r.getCentreY() - 2.5f, 5.0f, 5.0f);
    }
    g.setColour (! isActive ? textFaint : (isHighlighted || isTicked ? amber : text));
    g.setFont (getPopupMenuFont());
    g.drawText (txt, r.withTrimmedLeft (20).withTrimmedRight (16), juce::Justification::centredLeft, true);
    if (hasSubMenu)
    {
        const float x = (float) r.getRight() - 10.0f, y = (float) r.getCentreY();
        juce::Path p; p.startNewSubPath (x - 2.0f, y - 3.5f); p.lineTo (x + 1.5f, y); p.lineTo (x - 2.0f, y + 3.5f);
        g.setColour (textDim);
        g.strokePath (p, juce::PathStrokeType (1.2f));
    }
}

void UdvLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& txt, int w, int h)
{
    g.fillAll (panelHi);
    g.setColour (lineHi);
    g.drawRect (0, 0, w, h, 1);
    g.setColour (text);
    g.setFont (theme::font (12.5f));
    g.drawFittedText (txt, juce::Rectangle<int> (w, h).reduced (8, 4), juce::Justification::centredLeft, 6);
}

juce::Rectangle<int> UdvLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    juce::AttributedString s; s.append (tipText, theme::font (12.5f));
    juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 280.0f);
    const int w = (int) tl.getWidth() + 18, h = (int) tl.getHeight() + 10;
    return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 14,
                                 pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 16, w, h)
               .constrainedWithin (parent);
}

void UdvLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                    int thumbStart, int thumbSize, bool over, bool)
{
    auto r = vertical ? juce::Rectangle<int> (x + w / 2 - 2, thumbStart, 4, thumbSize)
                      : juce::Rectangle<int> (thumbStart, y + h / 2 - 2, thumbSize, 4);
    g.setColour (over ? copper.withAlpha (0.6f) : lineHi);
    g.fillRoundedRectangle (r.toFloat(), 2.0f);
}

} // namespace udv
