// UDIVLAIZER — vector icons (drawn in a unit box, scaled to the target).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace udv::icons
{
enum class Id { Power, Snowflake, Undo, Redo, Dice, Save, Dots, Prev, Next, Tap, Prime, Folder, Close, Sliders };

inline juce::Path make (Id id)
{
    juce::Path p;
    constexpr float pi = juce::MathConstants<float>::pi;
    switch (id)
    {
        case Id::Power:
            p.addCentredArc (0.5f, 0.55f, 0.34f, 0.34f, 0.0f, 0.7f, 2.0f * pi - 0.7f, true);
            p.startNewSubPath (0.5f, 0.08f); p.lineTo (0.5f, 0.52f);
            break;
        case Id::Snowflake:
            for (int i = 0; i < 3; ++i)
            {
                const float a = pi * (float) i / 3.0f;
                const float dx = std::sin (a) * 0.42f, dy = std::cos (a) * 0.42f;
                p.startNewSubPath (0.5f - dx, 0.5f - dy); p.lineTo (0.5f + dx, 0.5f + dy);
                for (float s : { -1.0f, 1.0f })
                {
                    const float bx = 0.5f + s * dx * 0.62f, by = 0.5f + s * dy * 0.62f;
                    const float px = std::cos (a) * 0.11f, py = -std::sin (a) * 0.11f;
                    p.startNewSubPath (bx + px, by + py); p.lineTo (0.5f + s * dx * 0.86f, 0.5f + s * dy * 0.86f); p.lineTo (bx - px, by - py);
                }
            }
            break;
        case Id::Undo:
            p.addCentredArc (0.52f, 0.56f, 0.3f, 0.3f, 0.0f, -pi * 0.55f, pi * 0.62f, true);
            p.startNewSubPath (0.12f, 0.36f); p.lineTo (0.25f, 0.18f); p.lineTo (0.38f, 0.38f);
            break;
        case Id::Redo:
            p.addCentredArc (0.48f, 0.56f, 0.3f, 0.3f, 0.0f, pi * 0.55f, -pi * 0.62f, true);
            p.startNewSubPath (0.88f, 0.36f); p.lineTo (0.75f, 0.18f); p.lineTo (0.62f, 0.38f);
            break;
        case Id::Dice:
            p.addRoundedRectangle (0.14f, 0.14f, 0.72f, 0.72f, 0.14f);
            for (auto pt : { juce::Point<float> (0.33f, 0.33f), { 0.67f, 0.67f }, { 0.5f, 0.5f }, { 0.67f, 0.33f }, { 0.33f, 0.67f } })
                p.addEllipse (pt.x - 0.045f, pt.y - 0.045f, 0.09f, 0.09f);
            break;
        case Id::Save:
            p.startNewSubPath (0.16f, 0.14f); p.lineTo (0.7f, 0.14f); p.lineTo (0.86f, 0.3f); p.lineTo (0.86f, 0.86f);
            p.lineTo (0.16f, 0.86f); p.closeSubPath();
            p.addRectangle (0.3f, 0.14f, 0.36f, 0.2f);
            p.addRectangle (0.28f, 0.56f, 0.44f, 0.3f);
            break;
        case Id::Dots:
            for (float x : { 0.2f, 0.5f, 0.8f }) p.addEllipse (x - 0.06f, 0.44f, 0.12f, 0.12f);
            break;
        case Id::Prev: p.startNewSubPath (0.62f, 0.2f); p.lineTo (0.34f, 0.5f); p.lineTo (0.62f, 0.8f); break;
        case Id::Next: p.startNewSubPath (0.38f, 0.2f); p.lineTo (0.66f, 0.5f); p.lineTo (0.38f, 0.8f); break;
        case Id::Tap:
            p.addEllipse (0.2f, 0.2f, 0.6f, 0.6f);
            p.addEllipse (0.4f, 0.4f, 0.2f, 0.2f);
            break;
        case Id::Prime:
            p.startNewSubPath (0.12f, 0.8f); p.lineTo (0.12f, 0.35f); p.startNewSubPath (0.32f, 0.8f); p.lineTo (0.32f, 0.2f);
            p.startNewSubPath (0.52f, 0.8f); p.lineTo (0.52f, 0.45f); p.startNewSubPath (0.72f, 0.8f); p.lineTo (0.72f, 0.28f);
            p.startNewSubPath (0.9f, 0.8f); p.lineTo (0.9f, 0.55f);
            break;
        case Id::Folder:
            p.startNewSubPath (0.1f, 0.25f); p.lineTo (0.4f, 0.25f); p.lineTo (0.48f, 0.35f); p.lineTo (0.9f, 0.35f);
            p.lineTo (0.9f, 0.8f); p.lineTo (0.1f, 0.8f); p.closeSubPath();
            break;
        case Id::Close:
            p.startNewSubPath (0.25f, 0.25f); p.lineTo (0.75f, 0.75f); p.startNewSubPath (0.75f, 0.25f); p.lineTo (0.25f, 0.75f);
            break;
        case Id::Sliders:
            for (int i = 0; i < 3; ++i)
            {
                const float y = 0.25f + 0.25f * (float) i, k = i == 1 ? 0.65f : (i == 0 ? 0.35f : 0.5f);
                p.startNewSubPath (0.12f, y); p.lineTo (0.88f, y);
                p.addEllipse (k - 0.08f, y - 0.08f, 0.16f, 0.16f);
            }
            break;
    }
    return p;
}

inline void draw (juce::Graphics& g, Id id, juce::Rectangle<float> r, juce::Colour c, float stroke = 1.4f)
{
    auto p = make (id);
    const float s = std::min (r.getWidth(), r.getHeight());
    p.applyTransform (juce::AffineTransform::scale (s).translated (r.getCentreX() - s * 0.5f, r.getCentreY() - s * 0.5f));
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace udv::icons
