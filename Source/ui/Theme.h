// UDIVLAIZER — visual identity "Architectural Studio":
// warm dusk scene, frosted dark glass, machined copper / plum metal, IBM Plex typography.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace udv::theme
{
// ---- palette
inline const juce::Colour bg        { 0xff0b0a0d };
inline const juce::Colour panel     { 0xff141216 };
inline const juce::Colour panelHi   { 0xff1c191f };
inline const juce::Colour glassTop  { 0xff1d1a21 };
inline const juce::Colour glassBot  { 0xff121014 };
inline const juce::Colour line      { 0xff2a262c };
inline const juce::Colour lineHi    { 0xff3b353c };
inline const juce::Colour text      { 0xffeee7de };
inline const juce::Colour textDim   { 0xff9a9188 };
inline const juce::Colour textFaint { 0xff5f5852 };
inline const juce::Colour amber     { 0xffe8aa5e };
inline const juce::Colour copper    { 0xffc77b4a };
inline const juce::Colour rose      { 0xffc9969b };
inline const juce::Colour roseDim   { 0xff8a676c };
inline const juce::Colour frost     { 0xffbfe0ff };
// hero knob palettes
inline const juce::Colour rvHot1    { 0xfff6b04b };   // reverb: amber -> orange
inline const juce::Colour rvHot2    { 0xffe86a2c };
inline const juce::Colour dlHot1    { 0xffeea0b4 };   // delay: rose -> orchid
inline const juce::Colour dlHot2    { 0xffa966d8 };
inline const juce::Colour spHot1    { 0xff8fe6d6 };   // space macros (Distance / Wide): aqua -> periwinkle
inline const juce::Colour spHot2    { 0xff8494ff };

// ---- embedded typography (IBM Plex, SIL OFL 1.1)
enum Weight { Light = 0, Regular, Medium, SemiBold };

inline juce::Typeface::Ptr sansFace (Weight w)
{
    static juce::Typeface::Ptr faces[4] = {
        juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexSansLight_ttf,    (size_t) BinaryData::IBMPlexSansLight_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexSansRegular_ttf,  (size_t) BinaryData::IBMPlexSansRegular_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexSansMedium_ttf,   (size_t) BinaryData::IBMPlexSansMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexSansSemiBold_ttf, (size_t) BinaryData::IBMPlexSansSemiBold_ttfSize) };
    return faces[juce::jlimit (0, 3, (int) w)];
}
inline juce::Typeface::Ptr monoFace (bool medium = false)
{
    static juce::Typeface::Ptr faces[2] = {
        juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexMonoRegular_ttf, (size_t) BinaryData::IBMPlexMonoRegular_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexMonoMedium_ttf,  (size_t) BinaryData::IBMPlexMonoMedium_ttfSize) };
    return faces[medium ? 1 : 0];
}

inline juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (sansFace (bold ? SemiBold : Regular)).withHeight (h));
}
inline juce::Font sans (float h, Weight w, float kerning = 0.0f)
{
    return juce::Font (juce::FontOptions (sansFace (w)).withHeight (h).withKerningFactor (kerning));
}
inline juce::Font caps (float h, float kerning = 0.12f)
{
    return juce::Font (juce::FontOptions (sansFace (Medium)).withHeight (h).withKerningFactor (kerning));
}
inline juce::Font mono (float h, bool medium = false)
{
    return juce::Font (juce::FontOptions (monoFace (medium)).withHeight (h));
}

// ---- images
inline juce::Image knobImage (int kind)   // 0 copper, 1 plum, 2 graphite, 3 pearl
{
    static juce::Image imgs[4] = {
        juce::ImageCache::getFromMemory (BinaryData::knob_copper_png,   BinaryData::knob_copper_pngSize),
        juce::ImageCache::getFromMemory (BinaryData::knob_plum_png,     BinaryData::knob_plum_pngSize),
        juce::ImageCache::getFromMemory (BinaryData::knob_graphite_png, BinaryData::knob_graphite_pngSize),
        juce::ImageCache::getFromMemory (BinaryData::knob_pearl_png,    BinaryData::knob_pearl_pngSize) };
    return imgs[juce::jlimit (0, 3, kind)];
}

/** Fine film grain tile (generated once, deterministic). */
inline const juce::Image& grain()
{
    static juce::Image img = []
    {
        juce::Image im (juce::Image::ARGB, 160, 160, true);
        juce::Random r (1234);
        juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 160; ++y)
            for (int x = 0; x < 160; ++x)
            {
                const auto v = (juce::uint8) r.nextInt (256);
                bd.setPixelColour (x, y, juce::Colour (v, v, v, (juce::uint8) 255));
            }
        return im;
    }();
    return img;
}

/** Frosted dark glass card: soft drop shadow, vertical sheen, hairline border, top highlight, grain. */
inline void drawGlass (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour tint = juce::Colours::transparentBlack, float grainAlpha = 0.035f)
{
    // shadow
    for (int i = 0; i < 6; ++i)
    {
        const float s = (float) (i + 1) * 2.0f;
        g.setColour (juce::Colours::black.withAlpha (0.07f));
        g.fillRoundedRectangle (r.translated (0.0f, s * 0.6f).expanded (s * 0.5f), radius + s * 0.5f);
    }
    juce::ColourGradient body (glassTop, r.getX(), r.getY(), glassBot, r.getX(), r.getBottom(), false);
    if (! tint.isTransparent()) body.addColour (0.0, glassTop.interpolatedWith (tint, 0.05f));
    g.setGradientFill (body);
    g.fillRoundedRectangle (r, radius);
    // grain
    g.saveState();
    juce::Path clip; clip.addRoundedRectangle (r, radius);
    g.reduceClipRegion (clip);
    g.setTiledImageFill (grain(), 0, 0, grainAlpha);
    g.fillRect (r);
    // sheen
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), r.getX(), r.getY(),
                                             juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY() + r.getHeight() * 0.35f, false));
    g.fillRect (r);
    g.restoreState();
    // hairline + top highlight
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY(),
                                             juce::Colours::white.withAlpha (0.16f), r.getCentreX(), r.getY(), true));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + radius, r.getRight() - radius);
}
} // namespace udv::theme

namespace udv
{
/** UTF-8 literal -> juce::String (all Cyrillic UI text goes through this). */
inline juce::String ru (const char* utf8) { return juce::String::fromUTF8 (utf8); }
}
