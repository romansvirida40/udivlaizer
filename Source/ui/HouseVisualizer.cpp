// UDIVLAIZER — architectural visualiser implementation.
#include "HouseVisualizer.h"
#include "Theme.h"
#include "../PluginProcessor.h"
#include "../dsp/DelayEngine.h"
#include "Graphs.h"

namespace udv
{
namespace
{
    using P2 = juce::Point<float>;
    constexpr float kHalfPi = juce::MathConstants<float>::halfPi;
    constexpr float kPiF = juce::MathConstants<float>::pi;
    constexpr float kTwoPiF = juce::MathConstants<float>::twoPi;
    constexpr float kAreaGain = 6.29f;      // floor area x7.29 at Size 100 % (linear dims x2.7)
    constexpr float kHeightGain = 1.0f;     // height x2 at Size 100 %
    constexpr float kMaxXZ = 2.7f;          // sqrt (1 + kAreaGain)

    float dbNorm (float lin, float floorDb = -54.0f)
    {
        const float db = juce::Decibels::gainToDecibels (lin, floorDb);
        return juce::jlimit (0.0f, 1.0f, (db - floorDb) / -floorDb);
    }
    float approach (float cur, float target, float rate, float dt) { return target + (cur - target) * std::exp (-rate * dt); }
}

void HouseVisualizer::scaleForSize (float s, float& xz, float& y)
{
    s = juce::jlimit (0.0f, 1.0f, s);
    xz = std::sqrt (1.0f + kAreaGain * s);
    y = 1.0f + kHeightGain * s;
}

//==============================================================================
// Geometry
//==============================================================================
HouseVisualizer::Mesh HouseVisualizer::buildMesh (ArchType t)
{
    Mesh m;
    auto line = [&m] (V3 a, V3 b, float w) { m.edges.push_back ({ a, b, w }); };
    auto face = [&] (std::vector<V3> p, int mat, float edgeW = -1.0f, float tone = 1.0f)
    {
        if (edgeW > 0.0f) for (size_t i = 0; i < p.size(); ++i) line (p[i], p[(i + 1) % p.size()], edgeW);
        m.faces.push_back ({ std::move (p), mat, tone });
    };
    auto box = [&] (float x0, float x1, float y0, float y1, float z0, float z1, int mat, float ew)
    {
        const V3 c[8] = { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 },
                          { x0, y1, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z1 } };
        face ({ c[0], c[1], c[2], c[3] }, mat, -1, 0.6f);
        face ({ c[4], c[5], c[6], c[7] }, mat, -1, 1.2f);
        face ({ c[0], c[1], c[5], c[4] }, mat); face ({ c[2], c[3], c[7], c[6] }, mat);
        face ({ c[1], c[2], c[6], c[5] }, mat); face ({ c[3], c[0], c[4], c[7] }, mat);
        const int e[12][2] = { {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7} };
        if (ew > 0.0f) for (auto& ed : e) line (c[ed[0]], c[ed[1]], ew);
    };
    // window in a z-plane (front/back), out = +1 front, -1 back
    auto windowZ = [&] (float cx, float cy, float w, float h, float z, float out, bool cross = true)
    {
        const float zz = z + out * 0.006f;
        face ({ { cx - w / 2, cy - h / 2, zz }, { cx + w / 2, cy - h / 2, zz }, { cx + w / 2, cy + h / 2, zz }, { cx - w / 2, cy + h / 2, zz } }, Glass, 0.85f);
        if (cross)
        {
            line ({ cx, cy - h / 2, zz }, { cx, cy + h / 2, zz }, 0.55f);
            line ({ cx - w / 2, cy + h * 0.12f, zz }, { cx + w / 2, cy + h * 0.12f, zz }, 0.55f);
        }
        line ({ cx - w / 2 - 0.025f, cy - h / 2 - 0.012f, zz + out * 0.02f }, { cx + w / 2 + 0.025f, cy - h / 2 - 0.012f, zz + out * 0.02f }, 0.7f);   // sill
    };
    // window in an x-plane (side walls), out = +1 right, -1 left
    auto windowX = [&] (float x, float cz, float cy, float w, float h, float out, bool cross = true)
    {
        const float xx = x + out * 0.006f;
        face ({ { xx, cy - h / 2, cz - w / 2 }, { xx, cy - h / 2, cz + w / 2 }, { xx, cy + h / 2, cz + w / 2 }, { xx, cy + h / 2, cz - w / 2 } }, Glass, 0.85f);
        if (cross)
        {
            line ({ xx, cy - h / 2, cz }, { xx, cy + h / 2, cz }, 0.55f);
            line ({ xx, cy + h * 0.12f, cz - w / 2 }, { xx, cy + h * 0.12f, cz + w / 2 }, 0.55f);
        }
        line ({ xx + out * 0.02f, cy - h / 2 - 0.012f, cz - w / 2 - 0.025f }, { xx + out * 0.02f, cy - h / 2 - 0.012f, cz + w / 2 + 0.025f }, 0.7f);
    };
    auto door = [&] (float cx, float w, float h, float y0, float z, float out)
    {
        const float zz = z + out * 0.006f;
        face ({ { cx - w / 2, y0, zz }, { cx + w / 2, y0, zz }, { cx + w / 2, y0 + h, zz }, { cx - w / 2, y0 + h, zz } }, Door, 0.9f);
        line ({ cx + w * 0.32f, y0 + h * 0.47f, zz + out * 0.01f }, { cx + w * 0.32f, y0 + h * 0.53f, zz + out * 0.01f }, 0.9f);   // handle
        box (cx - w / 2 - 0.04f, cx + w / 2 + 0.04f, 0.0f, y0, z, z + out * 0.09f, Base, 0.5f);                                   // step
    };
    auto plinth = [&] (float w, float d, float y0)
    {
        box (-w / 2 - 0.035f, w / 2 + 0.035f, 0.0f, y0, -d / 2 - 0.035f, d / 2 + 0.035f, Base, 0.6f);
    };
    // classic gable house: walls + gable ends + thick roof slabs with eaves overhang
    auto gableHouse = [&] (float w, float d, float wallH, float ridgeH, float oh, float th, float y0)
    {
        const float hw = w / 2, hd = d / 2, yr = wallH + ridgeH;
        face ({ { -hw, y0, hd }, { hw, y0, hd }, { hw, wallH, hd }, { 0, yr, hd }, { -hw, wallH, hd } }, Wall, 1.0f);
        face ({ { hw, y0, -hd }, { -hw, y0, -hd }, { -hw, wallH, -hd }, { 0, yr, -hd }, { hw, wallH, -hd } }, Wall, 1.0f);
        face ({ { -hw, y0, -hd }, { -hw, y0, hd }, { -hw, wallH, hd }, { -hw, wallH, -hd } }, Wall, 1.0f);
        face ({ { hw, y0, hd }, { hw, y0, -hd }, { hw, wallH, -hd }, { hw, wallH, hd } }, Wall, 1.0f);
        face ({ { -hw, y0, -hd }, { hw, y0, -hd }, { hw, y0, hd }, { -hw, y0, hd } }, Floor);
        const float s = ridgeH / hw;
        for (float side : { -1.0f, 1.0f })
        {
            const float xe = side * (hw + oh), ye = wallH - oh * s;
            const float z0 = -hd - oh, z1 = hd + oh;
            const V3 t0 { xe, ye + th, z0 }, t1 { 0, yr + th, z0 }, t2 { 0, yr + th, z1 }, t3 { xe, ye + th, z1 };
            const V3 b0 { xe, ye, z0 }, b1 { 0, yr, z0 }, b2 { 0, yr, z1 }, b3 { xe, ye, z1 };
            face ({ t0, t1, t2, t3 }, Roof, -1, 1.15f);
            face ({ b0, b3, b2, b1 }, Roof, -1, 0.55f);
            face ({ b0, t0, t3, b3 }, Roof, -1, 0.8f);             // fascia (eave)
            face ({ b0, b1, t1, t0 }, Roof, -1, 0.8f);             // verge back
            face ({ b3, t3, t2, b2 }, Roof, -1, 0.8f);             // verge front
            line (t0, t1, 0.9f); line (t3, t2, 1.0f); line (t0, t3, 1.0f); line (b0, b3, 0.7f);
            line (b0, t0, 0.6f); line (b3, t3, 0.7f); line (b3, b2, 0.5f);
            // a few tile courses
            for (float u : { 0.33f, 0.66f })
            {
                const V3 a { xe * (1 - u), ye + (yr - ye) * u + th, z0 }, b { xe * (1 - u), ye + (yr - ye) * u + th, z1 };
                line (a, b, 0.25f);
            }
        }
        line ({ 0, yr + th, -hd - oh }, { 0, yr + th, hd + oh }, 1.0f);   // ridge
    };
    auto chimney = [&] (float w, float wallH, float ridgeH, float th, float x0, float x1, float z0, float z1)
    {
        const float hw = w / 2;
        const float yBase = wallH + ridgeH * (1.0f - x1 / hw) + th - 0.02f;
        box (x0, x1, yBase, wallH + ridgeH + 0.16f, z0, z1, Base, 0.75f);
        box (x0 - 0.015f, x1 + 0.015f, wallH + ridgeH + 0.16f, wallH + ridgeH + 0.19f, z0 - 0.015f, z1 + 0.015f, Base, 0.75f);
    };
    auto flatRoof = [&] (float w, float d, float wallH, float oh, float th)
    {
        box (-w / 2 - oh, w / 2 + oh, wallH, wallH + th, -d / 2 - oh, d / 2 + oh, Roof, 0.9f);
    };
    auto walls = [&] (float w, float d, float y0, float h)
    {
        const float hw = w / 2, hd = d / 2;
        face ({ { -hw, y0, hd }, { hw, y0, hd }, { hw, h, hd }, { -hw, h, hd } }, Wall, 1.0f);
        face ({ { hw, y0, -hd }, { -hw, y0, -hd }, { -hw, h, -hd }, { hw, h, -hd } }, Wall, 1.0f);
        face ({ { -hw, y0, -hd }, { -hw, y0, hd }, { -hw, h, hd }, { -hw, h, -hd } }, Wall, 1.0f);
        face ({ { hw, y0, hd }, { hw, y0, -hd }, { hw, h, -hd }, { hw, h, hd } }, Wall, 1.0f);
        face ({ { -hw, y0, -hd }, { hw, y0, -hd }, { hw, y0, hd }, { -hw, y0, hd } }, Floor);
    };
    // extruded profile (vaults, arches, stepped roofs)
    auto extrude = [&] (const std::vector<P2>& prof, float d, float wallH)
    {
        const float z0 = -d * 0.5f, z1 = d * 0.5f;
        const int n = (int) prof.size();
        std::vector<V3> front, back;
        for (int i = 0; i < n; ++i) front.push_back ({ prof[(size_t) i].x, prof[(size_t) i].y, z1 });
        for (int i = n; --i >= 0;)  back.push_back ({ prof[(size_t) i].x, prof[(size_t) i].y, z0 });
        face (front, Wall); face (back, Wall);
        for (int i = 0; i < n; ++i)
        {
            const auto a = prof[(size_t) i], b = prof[(size_t) ((i + 1) % n)];
            const bool fl = a.y < 0.06f && b.y < 0.06f;
            const bool roof = std::max (a.y, b.y) > wallH + 0.001f;
            face ({ { a.x, a.y, z0 }, { b.x, b.y, z0 }, { b.x, b.y, z1 }, { a.x, a.y, z1 } }, fl ? Floor : (roof ? Roof : Wall), -1, roof ? 1.1f : 1.0f);
            line ({ a.x, a.y, z1 }, { b.x, b.y, z1 }, 1.0f);
            line ({ a.x, a.y, z0 }, { b.x, b.y, z0 }, 0.8f);
            line ({ a.x, a.y, z0 }, { a.x, a.y, z1 }, roof ? 0.6f : 0.9f);
        }
    };
    auto outlineAt = [&] (const std::vector<P2>& prof, float z, float w)
    {
        for (size_t i = 0; i < prof.size(); ++i)
        {
            const auto a = prof[i], b = prof[(i + 1) % prof.size()];
            if (a.y < 0.06f && b.y < 0.06f) continue;
            line ({ a.x, a.y, z }, { b.x, b.y, z }, w);
        }
    };
    const float y0 = 0.05f;   // plinth height

    switch (t)
    {
        case ArchType::Room:     // small realistic house
        {
            m.w = 1.0f; m.d = 1.25f; m.h = 0.62f;
            const float ridge = 0.40f, oh = 0.08f, th = 0.04f;
            m.top = m.h + ridge + 0.19f;
            plinth (m.w, m.d, y0);
            gableHouse (m.w, m.d, m.h, ridge, oh, th, y0);
            chimney (m.w, m.h, ridge, th, 0.17f, 0.29f, -0.32f, -0.17f);
            const float zf = m.d / 2;
            door (-0.24f, 0.18f, 0.40f, y0, zf, 1.0f);
            windowZ (0.18f, 0.38f, 0.26f, 0.22f, zf, 1.0f);
            windowZ (0.0f, m.h + 0.15f, 0.16f, 0.13f, zf, 1.0f, false);    // attic window
            windowZ (-0.2f, 0.38f, 0.22f, 0.22f, -zf, -1.0f);
            windowZ (0.2f, 0.38f, 0.22f, 0.22f, -zf, -1.0f);
            for (float cz : { -0.3f, 0.25f })
            {
                windowX (-m.w / 2, cz, 0.38f, 0.24f, 0.22f, -1.0f);
                windowX (m.w / 2, cz, 0.38f, 0.24f, 0.22f, 1.0f);
            }
            break;
        }
        case ArchType::Hall:     // long hall with tall windows and a low-pitch roof
        {
            m.w = 1.6f; m.d = 2.3f; m.h = 0.9f;
            const float ridge = 0.32f, oh = 0.07f, th = 0.045f;
            m.top = m.h + ridge + th;
            plinth (m.w, m.d, y0);
            gableHouse (m.w, m.d, m.h, ridge, oh, th, y0);
            const float zf = m.d / 2;
            door (-0.11f, 0.2f, 0.5f, y0, zf, 1.0f);
            door (0.11f, 0.2f, 0.5f, y0, zf, 1.0f);
            for (float x : { -0.55f, 0.55f }) windowZ (x, 0.5f, 0.2f, 0.42f, zf, 1.0f);
            {   // round gable window
                std::vector<V3> p;
                for (int i = 0; i < 12; ++i) { const float a = kTwoPiF * (float) i / 12.0f; p.push_back ({ 0.12f * std::cos (a), m.h + 0.13f + 0.12f * std::sin (a), zf + 0.006f }); }
                face (p, Glass, 0.8f);
            }
            for (float cz = -0.86f; cz <= 0.87f; cz += 0.43f)
            {
                windowX (-m.w / 2, cz, 0.5f, 0.2f, 0.46f, -1.0f);
                windowX (m.w / 2, cz, 0.5f, 0.2f, 0.46f, 1.0f);
            }
            for (float z = -0.8f; z <= 0.81f; z += 0.4f)
                for (float x : { -0.45f, 0.45f })
                    line ({ x, y0, z }, { x, m.h, z }, 0.25f);                // inner colonnade
            break;
        }
        case ArchType::Plate:    // abstract metal acoustic construction
        {
            m.w = 1.8f; m.d = 0.7f; m.h = 1.3f; m.top = 1.3f;
            const float pw = 1.4f, ph0 = 0.32f, ph1 = 1.12f, th = 0.035f;
            box (-pw / 2, pw / 2, ph0, ph1, -th / 2, th / 2, Metal, 0.9f);
            const float hw = m.w / 2, hd = m.d / 2, H = m.h;
            for (float x : { -hw, hw })                                             // frame posts + feet
                for (float z : { -hd, hd })
                {
                    box (x - 0.025f, x + 0.025f, 0.0f, H, z - 0.025f, z + 0.025f, Metal, 0.6f);
                    box (x - 0.07f, x + 0.07f, 0.0f, 0.03f, z - 0.07f, z + 0.07f, Base, 0.4f);
                }
            box (-hw, hw, H - 0.04f, H, -hd - 0.02f, -hd + 0.02f, Metal, 0.6f);
            box (-hw, hw, H - 0.04f, H, hd - 0.02f, hd + 0.02f, Metal, 0.6f);
            for (float x : { -pw / 2 + 0.05f, pw / 2 - 0.05f })                  // springs
            {
                line ({ x, ph1, 0 }, { x * 1.15f, H - 0.04f, -hd }, 0.45f);
                line ({ x, ph1, 0 }, { x * 1.15f, H - 0.04f, hd }, 0.45f);
                line ({ x, ph0, 0 }, { x * 1.15f, 0.04f, -hd }, 0.3f);
                line ({ x, ph0, 0 }, { x * 1.15f, 0.04f, hd }, 0.3f);
            }
            box (0.2f, 0.3f, 0.5f, 0.6f, th / 2, 0.12f, Base, 0.6f);                // pickup
            break;
        }
        case ArchType::Chamber:  // closed stone vault
        {
            m.w = 1.0f; m.d = 1.05f; m.h = 0.6f;
            std::vector<P2> prof { { -0.5f, y0 }, { 0.5f, y0 } };
            for (int i = 0; i <= 10; ++i) { const float a = kPiF * (float) i / 10.0f; prof.push_back ({ 0.5f * std::cos (a), m.h + 0.5f * std::sin (a) }); }
            m.top = m.h + 0.5f;
            plinth (m.w, m.d, y0);
            extrude (prof, m.d, m.h);
            std::vector<P2> inner; for (auto p : prof) inner.push_back ({ p.x * 0.82f, std::max (y0, p.y * 0.88f) });
            outlineAt (inner, m.d * 0.5f + 0.004f, 0.45f);
            for (float y = 0.16f; y < m.h; y += 0.14f)                              // stone courses
                for (float s : { -1.0f, 1.0f }) line ({ s * 0.5f, y, m.d * 0.5f + 0.004f }, { s * 0.41f, y, m.d * 0.5f + 0.004f }, 0.3f);
            door (0.0f, 0.2f, 0.42f, y0, m.d / 2, 1.0f);
            for (float cz : { -0.25f, 0.25f })
            {
                windowX (-0.5f, cz, 0.42f, 0.07f, 0.22f, -1.0f, false);
                windowX (0.5f, cz, 0.42f, 0.07f, 0.22f, 1.0f, false);
            }
            break;
        }
        case ArchType::Cathedral:
        {
            m.w = 1.1f; m.d = 2.4f; m.h = 1.05f;
            const float R = 0.8f * m.w, cxr = m.w / 2 - R;
            const float thMax = std::acos (-cxr / R);
            std::vector<P2> prof { { -m.w / 2, y0 }, { m.w / 2, y0 } };
            const int seg = 7;
            for (int i = 0; i <= seg; ++i) { const float a = thMax * (float) i / (float) seg; prof.push_back ({ cxr + R * std::cos (a), m.h + R * std::sin (a) }); }
            for (int i = seg - 1; i >= 0; --i) { const float a = thMax * (float) i / (float) seg; prof.push_back ({ -(cxr + R * std::cos (a)), m.h + R * std::sin (a) }); }
            m.top = m.h + R * std::sin (thMax);
            plinth (m.w, m.d, y0);
            extrude (prof, m.d, m.h);
            for (float z = -0.9f; z <= 0.91f; z += 0.45f) outlineAt (prof, z, 0.25f);          // ribs
            const float zf = m.d * 0.5f;
            {   // rose window
                std::vector<V3> p;
                const float ry = m.h + 0.32f, rr = 0.17f;
                for (int i = 0; i < 16; ++i) { const float a = kTwoPiF * (float) i / 16.0f; p.push_back ({ rr * std::cos (a), ry + rr * std::sin (a), zf + 0.006f }); }
                face (p, Glass, 0.8f);
                for (int i = 0; i < 16; i += 2) line ({ 0, ry, zf + 0.008f }, p[(size_t) i], 0.35f);
            }
            door (0.0f, 0.24f, 0.55f, y0, zf, 1.0f);
            for (float cz = -0.84f; cz <= 0.85f; cz += 0.42f)                                   // lancet windows
                for (float s : { -1.0f, 1.0f })
                {
                    const float x = s * (m.w / 2 + 0.006f), w = 0.13f, yb = 0.32f, yt = 0.85f;
                    face ({ { x, yb, cz - w / 2 }, { x, yb, cz + w / 2 }, { x, yt, cz + w / 2 }, { x, yt + 0.12f, cz }, { x, yt, cz - w / 2 } }, Glass, 0.8f);
                }
            break;
        }
        case ArchType::Sanctuary:
        {
            m.w = 1.3f; m.d = 1.6f; m.h = 0.8f; m.top = 1.18f;
            const std::vector<P2> prof { { -0.65f, y0 }, { 0.65f, y0 }, { 0.65f, 0.8f }, { 0.44f, 0.8f }, { 0.44f, 1.0f },
                                         { 0.22f, 1.0f }, { 0.22f, 1.18f }, { -0.22f, 1.18f }, { -0.22f, 1.0f },
                                         { -0.44f, 1.0f }, { -0.44f, 0.8f }, { -0.65f, 0.8f } };
            plinth (m.w, m.d, y0);
            extrude (prof, m.d, 0.79f);
            for (float x = -0.52f; x <= 0.53f; x += 0.26f) line ({ x, y0 + 0.002f, -0.8f }, { x, y0 + 0.002f, 0.8f }, 0.22f);
            for (float z = -0.64f; z <= 0.65f; z += 0.32f) line ({ -0.65f, y0 + 0.002f, z }, { 0.65f, y0 + 0.002f, z }, 0.22f);
            for (float s : { -1.0f, 1.0f })                                                     // ribbon windows
                face ({ { s * 0.656f, 0.5f, -0.65f }, { s * 0.656f, 0.5f, 0.65f }, { s * 0.656f, 0.62f, 0.65f }, { s * 0.656f, 0.62f, -0.65f } }, Glass, 0.8f);
            windowZ (0.0f, 0.56f, 0.8f, 0.12f, m.d / 2, 1.0f, false);
            door (0.0f, 0.22f, 0.36f, y0, m.d / 2, 1.0f);
            break;
        }
        case ArchType::Palace:
        {
            m.w = 2.0f; m.d = 1.5f; m.h = 0.75f;
            plinth (m.w, m.d, y0);
            walls (m.w, m.d, y0, m.h);
            flatRoof (m.w, m.d, m.h, 0.05f, 0.05f);
            const float r = 0.42f, yb = m.h + 0.05f;
            const int nLat = 5, nLon = 14;
            for (int la = 0; la < nLat; ++la)
                for (int lo = 0; lo < nLon; ++lo)
                {
                    auto P = [&] (int a, int b)
                    {
                        const float th = kHalfPi * (float) a / (float) nLat, ph = kTwoPiF * (float) b / (float) nLon;
                        return V3 { r * std::cos (th) * std::cos (ph), yb + r * std::sin (th), r * std::cos (th) * std::sin (ph) };
                    };
                    face ({ P (la, lo), P (la, lo + 1), P (la + 1, lo + 1), P (la + 1, lo) }, Roof, -1, 1.15f);
                    if (lo % 2 == 0) line (P (la, lo), P (la + 1, lo), 0.45f);
                    if (la == 0) line (P (la, lo), P (la, lo + 1), 0.7f);
                }
            m.top = yb + r;
            const float zf = m.d / 2;
            for (int row = 0; row < 2; ++row)
                for (int i = 0; i < 6; ++i)
                {
                    const float x = -0.75f + 0.3f * (float) i;
                    if (row == 0 && std::abs (x) < 0.2f) continue;
                    windowZ (x, 0.27f + 0.28f * (float) row, 0.14f, 0.2f, zf, 1.0f);
                    windowZ (x, 0.27f + 0.28f * (float) row, 0.14f, 0.2f, -zf, -1.0f);
                }
            door (0.0f, 0.24f, 0.4f, y0, zf + 0.1f, 1.0f);
            for (float x = -0.84f; x <= 0.85f; x += 0.21f)                                      // colonnade
                box (x - 0.018f, x + 0.018f, y0, m.h * 0.86f, zf + 0.06f, zf + 0.096f, Base, 0.45f);
            box (-0.95f, 0.95f, m.h * 0.86f, m.h * 0.92f, zf + 0.04f, zf + 0.12f, Base, 0.5f);
            break;
        }
        case ArchType::Ambience: // compact glass pavilion
        {
            m.w = 0.95f; m.d = 0.95f; m.h = 0.5f; m.top = 0.55f;
            plinth (m.w, m.d, y0);
            walls (m.w, m.d, y0, m.h);
            flatRoof (m.w, m.d, m.h, 0.1f, 0.04f);
            windowZ (0.0f, 0.28f, 0.8f, 0.36f, m.d / 2, 1.0f, false);
            for (float x : { -0.2f, 0.2f }) line ({ x, y0, m.d / 2 + 0.008f }, { x, m.h, m.d / 2 + 0.008f }, 0.5f);
            windowX (m.w / 2, 0.0f, 0.28f, 0.8f, 0.36f, 1.0f, false);
            windowX (-m.w / 2, 0.0f, 0.28f, 0.8f, 0.36f, -1.0f, false);
            break;
        }
        case ArchType::Space:
        case ArchType::NumTypes:
        default:
        {
            m.w = 1.7f; m.d = 1.7f; m.h = 1.3f; m.top = 1.3f;
            const float hw = m.w / 2, hd = m.d / 2, H = m.h;
            const V3 c[8] = { { -hw, 0, -hd }, { hw, 0, -hd }, { hw, 0, hd }, { -hw, 0, hd },
                              { -hw, H, -hd }, { hw, H, -hd }, { hw, H, hd }, { -hw, H, hd } };
            const int e[12][2] = { {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7} };
            for (auto& ed : e) line (c[ed[0]], c[ed[1]], 0.5f);
            line (c[0], c[6], 0.15f); line (c[1], c[7], 0.15f);
            face ({ { -0.55f, 0.95f, -0.35f }, { 0.25f, 1.05f, -0.45f }, { 0.35f, 1.0f, 0.3f }, { -0.45f, 0.9f, 0.4f } }, Glass, 0.7f);
            face ({ { 0.45f, 0.2f, -0.4f }, { 0.45f, 0.75f, -0.5f }, { 0.5f, 0.85f, 0.2f }, { 0.5f, 0.3f, 0.3f } }, Wall, 0.7f, 1.3f);
            face ({ { -0.7f, 0.35f, 0.1f }, { -0.2f, 0.4f, 0.1f }, { -0.2f, 0.45f, 0.6f }, { -0.7f, 0.4f, 0.6f } }, Roof, 0.7f);
            break;
        }
    }
    return m;
}

//==============================================================================
HouseVisualizer::HouseVisualizer (UdivlaizerProcessor& p) : proc (p)
{
    for (int i = 0; i < (int) ArchType::NumTypes; ++i)
        meshes[(size_t) i] = buildMesh ((ArchType) i);
    const auto& prm = proc.getParams();
    arch = prevArch = (int) kReverbAlgorithms[juce::jlimit (0, kNumReverbAlgorithms - 1, (int) prm.rvAlgo->load())].arch;
    size = prm.rvSize->load();
    setOpaque (false);
    lastTick = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

HouseVisualizer::~HouseVisualizer() { stopTimer(); }

void HouseVisualizer::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = juce::jlimit (0.001f, 0.1f, (float) ((now - lastTick) * 0.001));
    lastTick = now;
    if (paused || ! isShowing()) return;   // covered by an overlay, or the editor window is hidden/minimised
    const float prevCam = camDist + camTx + camTy + yaw + pitch + zoom;
    step (dt);
    // adaptive frame rate: full 30 fps while something moves, 10 fps when the scene is idle
    bool active = tail > 0.03f || dbNorm (proc.telemetry.inLevel.load()) > 0.05f || morph < 1.0f || intro < 1.0f
               || drag != Drag::None || hoverTarget >= 0 || std::abs (camDist + camTx + camTy + yaw + pitch + zoom - prevCam) > 1.0e-3f;
    for (const auto& w : waves) active |= w.age < 100.0f;
    // idle: when no parameter moved either, the frame would be identical -> 2 fps heartbeat only
    float key = 0.0f; int k = 1;
    for (auto* p : proc.getParameters()) key += p->getValue() * (float) (k++ % 97 + 1);
    const bool paramsMoved = key != lastParamKey;
    lastParamKey = key;
    if (! active && (++idleTick % (paramsMoved ? 3 : 15)) != 0) return;
    if (stage.isEmpty()) repaint(); else repaint (stage);
}

float HouseVisualizer::historyAt (float secondsAgo) const
{
    const float t = clock - secondsAgo;
    for (int i = 0; i < kHist; ++i)
    {
        const int idx = (histPos - 1 - i + kHist) % kHist;
        if (histT[(size_t) idx] <= t) return hist[(size_t) idx];
    }
    return 0.0f;
}

void HouseVisualizer::step (float dt)
{
    clock += dt;
    const auto& prm = proc.getParams();
    auto& tel = proc.telemetry;

    // ---- reverb state
    const int algo = juce::jlimit (0, kNumReverbAlgorithms - 1, (int) prm.rvAlgo->load());
    const int newArch = (int) kReverbAlgorithms[algo].arch;
    if (newArch != arch) { prevArch = arch; arch = newArch; morph = 0.0f; }
    morph = std::min (1.0f, morph + dt / 0.7f);

    size  = approach (size, prm.rvSize->load(), 6.0f, dt);
    decay = prm.rvDecay->load();
    rvMix = approach (rvMix, prm.rvMix->load(), 8.0f, dt);
    rvAct = approach (rvAct, tel.reverbActive.load(), 10.0f, dt);
    color = (int) prm.rvColor->load();
    tail  = approach (tail, dbNorm (tel.reverbLevel.load()), 10.0f, dt);
    intro = std::min (1.0f, intro + dt / 1.6f);
    frostR = approach (frostR, tel.rvFreeze.load(), 5.0f, dt);
    frostD = approach (frostD, tel.dlFreeze.load(), 5.0f, dt);
    lightGain = approach (lightGain, tel.rvDuckGain.load() * tel.rvGateGain.load(), 12.0f, dt);
    distAmt = approach (distAmt, prm.distance->load(), 5.0f, dt);
    wideAmt = approach (wideAmt, prm.wide->load(), 6.0f, dt);

    // ---- delay state
    dlMix  = approach (dlMix, prm.dlMix->load(), 8.0f, dt);
    fb     = approach (fb, prm.dlFeedback->load(), 6.0f, dt);
    dlTime = approach (dlTime, tel.delayTimeMs.load(), 6.0f, dt);
    dlAct  = approach (dlAct, tel.delayActive.load(), 10.0f, dt);
    dlStyle = (int) prm.dlStyle->load();

    // ---- input history & transient detection
    const float lvl = dbNorm (tel.inLevel.load());
    hist[(size_t) histPos] = lvl; histT[(size_t) histPos] = clock; histPos = (histPos + 1) % kHist;
    slowLevel = approach (slowLevel, lvl, 2.5f, dt);
    if (lvl > slowLevel + 0.08f && lvl > 0.2f && clock - lastWaveTime > 0.14f)
    {
        waves[(size_t) waveNext] = { 0.0f, lvl };
        waveNext = (waveNext + 1) % (int) waves.size();
        lastWaveTime = clock;
    }
    const float speed = 1.0f / (0.10f + 0.40f * size);
    for (auto& w : waves)
    {
        if (w.age > 100.0f) continue;
        const float rBefore = w.age * speed;
        w.age += dt;
        if (rBefore < 1.0f && w.age * speed >= 1.0f) wallGlow = std::max (wallGlow, w.strength);
        if (w.age * speed > 1.0f) w.age = 1e9f;
    }
    wallGlow *= std::exp (-dt / std::max (0.15f, decay * 0.35f));

    // ---- phantom row: ONE straight line along +x, positions from the real echo timeline.
    //      Spacing is based on the building at MAXIMUM size, so it never depends on Size.
    const auto& m = meshes[(size_t) arch];
    const float Wmax = m.w * kMaxXZ;
    {
        auto dp = prm.delay (tel.bpm.load());
        dp.timeMs = tel.delayTimeMs.load();
        float times[32], levels[32];
        const int n = computeEchoTimeline (dp, times, levels, 32);
        const float tNorm = juce::jlimit (0.0f, 1.0f, std::log (std::max (dlTime, 10.0f) / 10.0f) / std::log (500.0f));
        const float showDl = view != View::Reverb ? 1.0f : 0.0f;
        const float mixF = juce::jlimit (0.0f, 1.0f, dlMix * 1.5f) * dlAct * showDl;

        const bool groovy = styleHasGroove (dlStyle);
        const float g = groovy ? 0.5f * juce::jlimit (0.0f, 1.0f, prm.dlGroove->load()) : 0.0f;
        // base unit: proportional to delay time, but never closer than 1.12 x the max-size building
        const float unit = std::max (Wmax * (1.15f + 0.85f * tNorm), 1.12f * Wmax / std::max (0.5f, 1.0f - g));
        int c = 0;
        float x = 0.0f;
        for (int k = 0; k < std::min (n, kMaxCopies); ++k)
        {
            const float a = mixF * juce::jlimit (0.0f, 1.0f, levels[k]) * 0.9f;
            if (a < 0.035f && k > 0) break;
            if (a < 0.035f) break;
            // straight styles: gap follows the groove (odd echoes late); quad / rhythm: even spacing
            x += groovy ? unit * ((k % 2 == 0) ? (1.0f + g) : (1.0f - g)) : unit;
            phX[c] = approach (phX[c] <= 0.0f ? x : phX[c], x, 6.0f, dt);
            phAlpha[c] = a;
            phTime[c] = times[k];
            const float pulse = historyAt (times[k] * 0.001f);
            phGlow[c] = frostD > 0.5f ? 0.6f : juce::jlimit (0.0f, 1.0f, 0.5f + 0.9f * pulse * juce::jlimit (0.0f, 1.0f, levels[k]));
            ++c;
        }
        for (int k = c; k < kMaxCopies; ++k) phX[k] = 0.0f;
        copies = c;
    }

    // ---- framing: building at MAXIMUM size + first copies of the row (Size never moves the camera)
    {
        float sxzMax, syMax; scaleForSize (1.0f, sxzMax, syMax);
        const float Dmax = m.d * sxzMax, Hmax = m.top * syMax;
        const float extent = copies > 0 ? phX[std::min (copies, 2) - 1] : 0.0f;
        std::vector<V3> pts;
        for (float sx : { -0.5f, 0.5f })
            for (float sz : { -0.5f, 0.5f })
                for (float y : { 0.0f, Hmax })
                {
                    pts.push_back ({ sx * Wmax, y, sz * Dmax });
                    if (copies > 0) pts.push_back ({ extent + sx * Wmax, y, sz * Dmax });
                }
        float minX = 1e9f, maxX = -1e9f;
        for (auto& p : pts) { minX = std::min (minX, p.x); maxX = std::max (maxX, p.x); }
        const float tx = 0.5f * (minX + maxX), ty = Hmax * 0.38f;
        const auto st = stage.isEmpty() ? getLocalBounds() : stage;
        const auto vp = st.toFloat().withTrimmedTop (80.0f).withTrimmedBottom (150.0f).reduced (14.0f, 0.0f);
        float fitDist = 4.0f;
        if (getWidth() > 50)
            for (float d = 2.0f; d < 600.0f; d *= 1.04f)
            {
                const Cam cc = makeCameraFor (d, tx, ty);
                bool ok = true;
                for (auto& p : pts)
                {
                    juce::Point<float> sp; float dd;
                    if (! cc.project (p, sp, dd) || ! vp.contains (sp)) { ok = false; break; }
                }
                if (ok) { fitDist = d; break; }
            }
        camTx = approach (camTx, tx, 3.0f, dt);
        camTy = approach (camTy, ty, 3.0f, dt);
        camDist = approach (camDist, fitDist * (1.0f + 0.55f * distAmt) / zoom, 3.0f, dt);   // Distance: the scene recedes
    }

    // ---- labels
    rvLabel = kReverbAlgorithms[algo].name;
    rvSub = juce::String ("SIZE ") + juce::String (juce::roundToInt (prm.rvSize->load() * 100.0f)) + " %   DECAY "
          + juce::String (decay, decay < 10.0f ? 2 : 1) + " s   " + juce::StringArray { "1970s", "1980s", "NOW" }[juce::jlimit (0, 2, color)];
    const int mode = juce::jlimit (0, kNumDelayModes - 1, (int) prm.dlMode->load());
    static const char* styles[] = { "Single", "Dual", "Ratio", "Ping Pong", "Quad", "Rhythm" };
    dlLabel = juce::String (kDelayModes[mode].name) + "  /  " + styles[juce::jlimit (0, 5, dlStyle)];
    const float t = tel.delayTimeMs.load();
    dlSub = (t < 1000.0f ? juce::String (juce::roundToInt (t)) + " ms" : juce::String (t / 1000.0f, 2) + " s")
          + "   FB " + juce::String (juce::roundToInt (prm.dlFeedback->load() * 100.0f)) + " %"
          + (prm.dlGroove->load() > 0.005f && styleHasGroove (dlStyle) ? "   GROOVE " + juce::String (juce::roundToInt (prm.dlGroove->load() * 100.0f)) + " %" : juce::String())
          + (prm.dlSync->load() > 0.5f ? "   SYNC" : "") + (prm.dlFreeze->load() > 0.5f ? "   FROZEN" : "");
    if (prm.rvFreeze->load() > 0.5f) rvSub += "   FROZEN";
}

//==============================================================================
bool HouseVisualizer::Cam::project (V3 p, juce::Point<float>& out, float& depth) const
{
    const V3 v { p.x - eye.x, p.y - eye.y, p.z - eye.z };
    const float zc = v.x * fwd.x + v.y * fwd.y + v.z * fwd.z;
    if (zc < 0.05f) return false;
    const float xc = v.x * right.x + v.y * right.y + v.z * right.z;
    const float yc = v.x * up.x + v.y * up.y + v.z * up.z;
    out = { cx + f * xc / zc, cy - f * yc / zc };
    depth = zc;
    return true;
}

HouseVisualizer::Cam HouseVisualizer::makeCameraFor (float dist, float tx, float ty) const
{
    Cam c;
    const V3 target { tx, ty, 0.0f };
    const float cp = std::cos (pitch);
    c.eye = { target.x + dist * std::sin (yaw) * cp, target.y + dist * std::sin (pitch), target.z + dist * std::cos (yaw) * cp };
    auto norm = [] (V3 v) { const float l = std::sqrt (v.x * v.x + v.y * v.y + v.z * v.z); return V3 { v.x / l, v.y / l, v.z / l }; };
    auto cross = [] (V3 a, V3 b) { return V3 { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; };
    c.fwd = norm ({ target.x - c.eye.x, target.y - c.eye.y, target.z - c.eye.z });
    c.right = norm (cross (c.fwd, { 0, 1, 0 }));
    c.up = cross (c.right, c.fwd);
    const auto st = stage.isEmpty() ? getLocalBounds() : stage;
    c.f = (float) std::max (100, std::min (st.getWidth(), st.getHeight())) * 1.2f;
    c.cx = (float) st.getCentreX();
    c.cy = (float) st.getCentreY() + 6.0f;
    return c;
}

HouseVisualizer::Measure HouseVisualizer::measure() const
{
    Measure r {};
    const auto& m = meshes[(size_t) arch];
    float sxz, sy; scaleForSize (size, sxz, sy);
    const float hw = 0.5f * m.w * sxz, hd = 0.5f * m.d * sxz;
    const Cam cam = makeCamera();
    const V3 q[4] = { { -hw, 0, -hd }, { hw, 0, -hd }, { hw, 0, hd }, { -hw, 0, hd } };
    juce::Point<float> s[4]; float d;
    for (int i = 0; i < 4; ++i) cam.project (q[i], s[i], d);
    float a = 0.0f;
    for (int i = 0; i < 4; ++i) a += s[i].x * s[(i + 1) % 4].y - s[(i + 1) % 4].x * s[i].y;
    r.worldArea = 4.0f * hw * hd;
    r.screenArea = std::abs (a) * 0.5f;
    r.copies = copies;
    for (int k = 0; k < copies; ++k) { r.x[k] = phX[k]; r.z[k] = 0.0f; r.echoCentre[k] = phRect[k].getCentre(); }
    r.houseCentre = origRect.getCentre();
    return r;
}

//==============================================================================
// Rendering
//==============================================================================
void HouseVisualizer::ensureBackground()
{
    if (bgCache.isValid() && bgCache.getWidth() == getWidth() && bgCache.getHeight() == getHeight()) return;
    if (getWidth() <= 0 || getHeight() <= 0) return;
    bgCache = juce::Image (juce::Image::ARGB, getWidth(), getHeight(), true);
    juce::Graphics g (bgCache);
    const float w = (float) getWidth(), h = (float) getHeight();
    const auto st = stage.isEmpty() ? getLocalBounds() : stage;
    g.fillAll (juce::Colour (0xff09080b));
    // warm dusk glow at the horizon behind the building
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b1d15).withAlpha (0.95f), (float) st.getCentreX(), h * 0.60f,
                                             juce::Colour (0xff2b1d15).withAlpha (0.0f), (float) st.getCentreX() + w * 0.55f, h * 0.60f, true));
    g.fillRect (0.0f, 0.0f, w, h);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2a3a).withAlpha (0.25f), w * 0.78f, h * 0.35f,
                                             juce::Colour (0xff3a2a3a).withAlpha (0.0f), w * 0.78f + w * 0.35f, h * 0.35f, true));
    g.fillRect (0.0f, 0.0f, w, h);
    // night sky towards the top
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff060508), 0, 0, juce::Colour (0x00060508), 0, h * 0.45f, false));
    g.fillRect (0.0f, 0.0f, w, h);
    // vignette
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), w * 0.5f, h * 0.55f,
                                             juce::Colours::black.withAlpha (0.65f), w * 0.5f + w * 0.72f, h * 0.55f, true));
    g.fillRect (0.0f, 0.0f, w, h);
    g.setTiledImageFill (theme::grain(), 0, 0, 0.035f);
    g.fillRect (0.0f, 0.0f, w, h);
}

void HouseVisualizer::drawGround (juce::Graphics& g, const Cam& cam)
{
    // the grid only depends on the camera: rebuild it (as 8 alpha-bucketed paths) only when the camera moved
    const float key[6] = { camDist, camTx, camTy, yaw, pitch, (float) getWidth() };
    bool same = gridCache.isValid();
    for (int i = 0; i < 6 && same; ++i) same = std::abs (key[i] - gridKey[i]) < 1.0e-3f;
    if (! same)
    {
        for (int i = 0; i < 6; ++i) gridKey[i] = key[i];
        if (! gridCache.isValid() || gridCache.getWidth() != getWidth() || gridCache.getHeight() != getHeight())
            gridCache = juce::Image (juce::Image::ARGB, std::max (1, getWidth()), std::max (1, getHeight()), true);
        else
            gridCache.clear (gridCache.getBounds());
        juce::Graphics gg (gridCache);
        constexpr int nB = 8;
        juce::Path buckets[nB];
        const float ext = 9.0f + camTx * 2.0f;
        const float stepSz = 0.5f;
        for (int axis = 0; axis < 2; ++axis)
            for (float a = -ext; a <= ext + 0.001f; a += stepSz)
            {
                const bool major = std::abs (std::fmod (std::abs (a), 2.0f)) < 0.01f;
                const int segs = 16;
                for (int sIdx = 0; sIdx < segs; ++sIdx)
                {
                    const float b0 = -ext + 2.0f * ext * (float) sIdx / (float) segs;
                    const float b1 = -ext + 2.0f * ext * (float) (sIdx + 1) / (float) segs;
                    V3 p0 = axis == 0 ? V3 { a + camTx, 0, b0 } : V3 { b0 + camTx, 0, a };
                    V3 p1 = axis == 0 ? V3 { a + camTx, 0, b1 } : V3 { b1 + camTx, 0, a };
                    juce::Point<float> s0, s1; float d0, d1;
                    if (! cam.project (p0, s0, d0) || ! cam.project (p1, s1, d1)) continue;
                    const float mx = 0.5f * (p0.x + p1.x) - camTx * 0.5f, mz = 0.5f * (p0.z + p1.z);
                    const float fade = std::exp (-(mx * mx + mz * mz) / (ext * ext * 0.2f)) * std::exp (-0.5f * (d0 + d1) * 0.02f) * (major ? 1.0f : 0.5f);
                    const int b = juce::jlimit (0, nB - 1, (int) (fade * (float) nB));
                    if (fade < 0.04f) continue;
                    buckets[b].startNewSubPath (s0); buckets[b].lineTo (s1);
                }
            }
        for (int b = 0; b < nB; ++b)
        {
            gg.setColour (juce::Colour (0xff5a4a40).withAlpha (0.42f * ((float) b + 0.5f) / (float) nB));
            gg.strokePath (buckets[b], juce::PathStrokeType (0.6f));
        }
    }
    {
        const auto st = stage.isEmpty() ? getLocalBounds() : stage;
        g.drawImage (gridCache, st.getX(), st.getY(), st.getWidth(), st.getHeight(), st.getX(), st.getY(), st.getWidth(), st.getHeight());
    }

    // light pool under the building
    juce::Point<float> c; float d;
    if (cam.project ({ 0, 0, 0 }, c, d))
    {
        float sxz, sy; scaleForSize (size, sxz, sy);
        const float r = cam.f * (0.95f * sxz) / d;
        const float a = (0.08f + 0.12f * wallGlow + 0.10f * tail) * (0.4f + 0.6f * rvAct) * lightGain;
        const auto col = theme::amber.interpolatedWith (theme::frost, frostR * 0.8f);
        const float rw = r * (1.0f + 1.3f * wideAmt);                 // Wide: the light spreads sideways
        g.setGradientFill (juce::ColourGradient (col.withAlpha (a), c.x, c.y, col.withAlpha (0.0f), c.x + rw, c.y, true));
        g.addTransform (juce::AffineTransform::scale (1.0f, 0.42f * r / rw, c.x, c.y));
        g.fillEllipse (c.x - rw, c.y - rw, rw * 2.0f, rw * 2.0f);
        g.addTransform (juce::AffineTransform::scale (1.0f, rw / (0.42f * r), c.x, c.y));
        if (wideAmt > 0.01f)
            for (float side : { -1.0f, 1.0f })
            {
                const float wx = c.x + side * r * (0.9f + 1.1f * wideAmt), wr = r * 0.75f;
                g.setGradientFill (juce::ColourGradient (theme::spHot1.withAlpha (0.16f * wideAmt), wx, c.y, theme::spHot1.withAlpha (0.0f), wx + wr, c.y, true));
                g.fillEllipse (wx - wr, c.y - wr * 0.30f, wr * 2.0f, wr * 0.60f);
            }
    }
}

void HouseVisualizer::drawInterior (juce::Graphics& g, const Cam& cam, const Instance& in)
{
    const auto& m = *in.mesh;
    const float showRv = view == View::Delay ? 0.0f : 1.0f;
    juce::Point<float> c, e; float d, d2;
    const V3 centre { in.offset.x, m.h * 0.45f * in.scale.y, in.offset.z };
    const auto warm = theme::amber.interpolatedWith (theme::frost, frostR * 0.85f);
    if (cam.project (centre, c, d) && cam.project ({ centre.x + m.w * 0.5f * in.scale.x, centre.y, centre.z }, e, d2))
    {
        const float r = std::max (20.0f, c.getDistanceFrom (e) * 1.15f);
        const float a = in.alpha * (0.10f + (0.30f * wallGlow + 0.20f * tail) * showRv * rvAct) * lightGain;
        g.setGradientFill (juce::ColourGradient (warm.withAlpha (std::min (0.55f, a)), c.x, c.y,
                                                 theme::copper.withAlpha (0.0f), c.x + r, c.y, true));
        g.fillEllipse (c.x - r, c.y - r * 0.75f, r * 2.0f, r * 1.5f);
    }
    if (showRv <= 0.0f) return;

    // the frequency-dependent decay curve, glowing on the back wall
    {
        const auto& prm = proc.getParams();
        juce::Path p; bool ok = true;
        const int N = 36;
        for (int i = 0; i <= N && ok; ++i)
        {
            const float u = (float) i / (float) N;
            const float f = 20.0f * std::pow (1000.0f, u);
            const float rt = frostR > 0.5f ? 70.0f : decayAtFrequency (f, prm.rvDecay->load(), prm.rvBassMult->load(), prm.rvBassXover->load(),
                                                                        prm.rvHighShelf->load(), prm.rvHighFreq->load(), prm.rvHfDamp->load());
            const float v = juce::jlimit (0.0f, 1.0f, std::log (rt / 0.1f) / std::log (700.0f));
            const V3 w { in.offset.x + (-0.40f + 0.80f * u) * m.w * in.scale.x, (0.14f + 0.62f * v) * m.h * in.scale.y, in.offset.z - 0.47f * m.d * in.scale.z };
            juce::Point<float> sp; float dd;
            if (! cam.project (w, sp, dd)) { ok = false; break; }
            if (i == 0) p.startNewSubPath (sp); else p.lineTo (sp);
        }
        if (ok)
        {
            const float a = in.alpha * rvAct * 0.85f * intro;
            g.setColour (warm.withAlpha (0.12f * a));
            g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (warm.withAlpha (0.65f * a));
            g.strokePath (p, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // reflection light traces: rings expanding to the walls (floor + ceiling)
    const float speed = 1.0f / (0.10f + 0.40f * size);
    for (const auto& w : waves)
    {
        if (w.age > 100.0f) continue;
        const float r = juce::jlimit (0.02f, 1.0f, w.age * speed);
        const float a = in.alpha * w.strength * (0.25f + 0.75f * rvMix) * rvAct * (1.0f - 0.35f * r) * lightGain;
        for (float yy : { 0.06f, m.h * 0.98f })
        {
            const float hx = m.w * 0.5f * r * in.scale.x * 0.94f, hz = m.d * 0.5f * r * in.scale.z * 0.94f, y = yy * in.scale.y;
            const V3 q[4] = { { in.offset.x - hx, y, in.offset.z - hz }, { in.offset.x + hx, y, in.offset.z - hz },
                              { in.offset.x + hx, y, in.offset.z + hz }, { in.offset.x - hx, y, in.offset.z + hz } };
            juce::Path p; bool ok = true;
            for (int i = 0; i < 4; ++i)
            {
                juce::Point<float> sp; float dd;
                if (! cam.project (q[i], sp, dd)) { ok = false; break; }
                if (i == 0) p.startNewSubPath (sp); else p.lineTo (sp);
            }
            if (! ok) continue;
            p.closeSubPath();
            g.setColour (warm.withAlpha (juce::jlimit (0.0f, 1.0f, a * 0.85f)));
            g.strokePath (p, juce::PathStrokeType (1.2f));
        }
    }
}

void HouseVisualizer::drawInstance (juce::Graphics& g, const Cam& cam, const Instance& in, bool withInterior)
{
    const auto& m = *in.mesh;
    const bool refl = in.reflect;
    auto xf = [&in, refl] (V3 p) { return V3 { p.x * in.scale.x + in.offset.x, (refl ? -p.y : p.y) * in.scale.y, p.z * in.scale.z + in.offset.z }; };
    const bool o = in.original;
    const float reveal = o ? intro : 1.0f;
    const float baseAlpha = in.alpha * (refl ? 0.13f : 1.0f) * (o ? juce::jlimit (0.0f, 1.0f, reveal * 1.5f - 0.1f) : 1.0f);
    if (baseAlpha <= 0.001f) return;

    // ---- soft contact shadow
    if (! refl)
        for (int layer = 0; layer < 3; ++layer)
        {
            const float grow = 1.04f + 0.08f * (float) layer;
            const float hw = 0.5f * m.w * grow, hd = 0.5f * m.d * grow;
            const V3 q[4] = { { -hw, 0, -hd }, { hw, 0, -hd }, { hw, 0, hd }, { -hw, 0, hd } };
            juce::Path p; bool ok = true;
            for (int i = 0; i < 4; ++i)
            {
                juce::Point<float> sp; float dd;
                if (! cam.project (xf (q[i]), sp, dd)) { ok = false; break; }
                if (i == 0) p.startNewSubPath (sp); else p.lineTo (sp);
            }
            if (! ok) continue;
            p.closeSubPath();
            g.setColour (juce::Colours::black.withAlpha (baseAlpha * (o ? 0.24f : 0.09f)));
            g.fillPath (p);
        }

    // ---- faces
    struct PF { juce::Path path; float depth; int mat; float shade; V3 n; V3 c; const Face* f; };
    std::vector<PF> faces;
    faces.reserve (m.faces.size());
    const V3 L { -0.45f, 0.78f, 0.43f };
    float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
    for (const auto& f : m.faces)
    {
        PF pf; pf.depth = 0.0f; pf.mat = f.mat; pf.f = &f;
        bool ok = true;
        V3 cc { 0, 0, 0 };
        for (size_t i = 0; i < f.pts.size(); ++i)
        {
            juce::Point<float> sp; float d;
            if (! cam.project (xf (f.pts[i]), sp, d)) { ok = false; break; }
            if (i == 0) pf.path.startNewSubPath (sp); else pf.path.lineTo (sp);
            pf.depth += d;
            cc.x += f.pts[i].x; cc.y += f.pts[i].y; cc.z += f.pts[i].z;
            if (! refl) { bx0 = std::min (bx0, sp.x); by0 = std::min (by0, sp.y); bx1 = std::max (bx1, sp.x); by1 = std::max (by1, sp.y); }
        }
        if (! ok) continue;
        pf.path.closeSubPath();
        const float nInv = 1.0f / (float) f.pts.size();
        pf.depth *= nInv;
        pf.c = { cc.x * nInv, cc.y * nInv, cc.z * nInv };
        if (f.mat == Glass || f.mat == Door) pf.depth -= 0.03f;
        const V3 a = f.pts[0], b = f.pts[1], c = f.pts[2];
        const V3 u { b.x - a.x, b.y - a.y, b.z - a.z }, v { c.x - a.x, c.y - a.y, c.z - a.z };
        V3 n { u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x };
        const float ln = std::sqrt (n.x * n.x + n.y * n.y + n.z * n.z);
        if (ln > 1e-6f) { n.x /= ln; n.y /= ln; n.z /= ln; }
        pf.n = n;
        const float lam = std::abs (n.x * L.x + n.y * L.y + n.z * L.z);
        pf.shade = (0.5f + 0.7f * lam) * f.tone;
        faces.push_back (std::move (pf));
    }
    if (! refl && in.id >= 0)
    {
        const auto bbox = bx1 > bx0 ? juce::Rectangle<float> (bx0, by0, bx1 - bx0, by1 - by0) : juce::Rectangle<float>();
        if (in.id == 0) origRect = bbox;
        else if (in.id - 1 < kMaxCopies) phRect[in.id - 1] = bbox;
    }
    std::sort (faces.begin(), faces.end(), [] (const PF& a, const PF& b) { return a.depth > b.depth; });

    juce::Point<float> cs; float centreDepth = 0.0f;
    cam.project (xf ({ 0.0f, m.h * 0.5f, 0.0f }), cs, centreDepth);

    const float frost = o ? frostR : frostD;
    const float light = o ? lightGain : 1.0f;
    const juce::Colour roofCol  = o ? juce::Colour (0xffb0653c).interpolatedWith (theme::frost, frost * 0.5f) : theme::rose;
    const juce::Colour baseCol  = o ? juce::Colour (0xff7a7066) : theme::rose;
    const juce::Colour doorCol  = o ? juce::Colour (0xff7d4a2c) : theme::rose;
    const juce::Colour glassCol = (o ? juce::Colour (0xffffc477).interpolatedWith (juce::Colour (0xfffff0d8), in.glow * 0.5f)
                                     : theme::rose.brighter (0.3f)).interpolatedWith (theme::frost, frost * 0.8f);
    const juce::Colour metalCol (0xff9aa6b2);
    const juce::Colour fillCol = in.fillCol.interpolatedWith (theme::frost, frost * 0.5f);

    bool interiorDone = ! withInterior || refl;
    for (const auto& pf : faces)
    {
        if (! interiorDone && pf.depth < centreDepth) { drawInterior (g, cam, in); interiorDone = true; }
        if ((! o || refl) && (pf.mat == Wall || pf.mat == Floor || pf.mat == Base)) continue;   // ~invisible fills: skip (fill-rate)
        juce::Colour col; float a = 0.0f;
        switch (pf.mat)
        {
            case Roof:  col = roofCol;  a = (o ? 0.34f : 0.10f) * pf.shade; break;
            case Glass: col = glassCol; a = (o ? 0.28f + 0.6f * in.glow : 0.10f + 0.35f * in.glow) * light; break;
            case Base:  col = baseCol;  a = (o ? 0.55f : 0.10f) * pf.shade; break;
            case Door:  col = doorCol;  a = o ? 0.7f : 0.14f; break;
            case Metal: col = metalCol; a = (o ? 0.22f : 0.08f) * pf.shade; break;
            case Floor: col = fillCol;  a = (o ? 0.12f : 0.03f); break;
            case Wall:
            default:    col = fillCol;  a = (o ? 0.085f : 0.03f) * pf.shade; break;
        }
        g.setColour (col.withAlpha (juce::jlimit (0.0f, 1.0f, baseAlpha * a)));
        g.fillPath (pf.path);

        // windows: bloom + warm light spilling onto the ground in front of them
        if (pf.mat == Glass && ! refl && std::abs (pf.n.y) < 0.4f && (debugSkip & 4) == 0)
        {
            const float gl = in.glow * light * baseAlpha;
            g.setColour (glassCol.withAlpha (juce::jlimit (0.0f, 1.0f, (o ? 0.10f : 0.05f) * gl)));
            g.strokePath (pf.path, juce::PathStrokeType (o ? 6.0f : 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (o && pf.f->pts.size() >= 4)
            {
                // outward direction = normal oriented away from the building centre
                V3 n = pf.n;
                if (n.x * pf.c.x + n.z * pf.c.z < 0.0f) { n.x = -n.x; n.z = -n.z; }
                const float ln = std::sqrt (n.x * n.x + n.z * n.z);
                if (ln > 0.1f)
                {
                    n.x /= ln; n.z /= ln;
                    float yMin = 1e9f, yMax = -1e9f;
                    for (auto& q : pf.f->pts) { yMin = std::min (yMin, q.y); yMax = std::max (yMax, q.y); }
                    std::vector<V3> bottom;
                    for (auto& q : pf.f->pts) if (q.y < yMin + 0.02f) bottom.push_back (q);
                    if (bottom.size() >= 2)
                    {
                        const float len = 0.25f + 1.6f * (yMax - yMin) + 0.6f * yMin;
                        const V3 b0 = bottom[0], b1 = bottom[1];
                        const V3 tdir { b1.x - b0.x, 0, b1.z - b0.z };
                        const V3 q0 { b0.x - tdir.x * 0.25f + n.x * len, 0.002f, b0.z - tdir.z * 0.25f + n.z * len };
                        const V3 q1 { b1.x + tdir.x * 0.25f + n.x * len, 0.002f, b1.z + tdir.z * 0.25f + n.z * len };
                        const V3 g0 { b0.x, 0.002f, b0.z }, g1 { b1.x, 0.002f, b1.z };
                        juce::Point<float> s0, s1, s2, s3; float dd;
                        if (cam.project (xf (g0), s0, dd) && cam.project (xf (g1), s1, dd) && cam.project (xf (q1), s2, dd) && cam.project (xf (q0), s3, dd))
                        {
                            juce::Path spill; spill.startNewSubPath (s0); spill.lineTo (s1); spill.lineTo (s2); spill.lineTo (s3); spill.closeSubPath();
                            const auto near = (s0 + s1) * 0.5f, far = (s2 + s3) * 0.5f;
                            g.setGradientFill (juce::ColourGradient (glassCol.withAlpha (juce::jlimit (0.0f, 1.0f, 0.13f * gl)), near.x, near.y,
                                                                     glassCol.withAlpha (0.0f), far.x, far.y, false));
                            g.fillPath (spill);
                        }
                    }
                }
            }
        }
    }
    if (! interiorDone) drawInterior (g, cam, in);

    // ---- edges (hidden edges dimmed, built from the ground up during the intro)
    const bool hot = ! refl && in.id >= 0 && (in.id == hoverTarget || in.id == dragTarget);
    const float edgeBase = (o ? 0.55f + 0.45f * in.glow : 0.35f + 0.65f * in.glow) + (hot ? 0.45f : 0.0f);
    const auto edgeCol = in.edgeCol.interpolatedWith (theme::frost, frost * 0.7f);
    // batch edges into 6 alpha buckets -> 6 strokes instead of one draw call per edge
    constexpr int nB = 6;
    juce::Path buckets[nB];
    float maxA = 0.0f;
    struct EA { juce::Point<float> a, b; float alpha; };
    std::vector<EA> eas;
    eas.reserve (m.edges.size());
    for (const auto& e : m.edges)
    {
        if (o && std::min (e.a.y, e.b.y) > reveal * 1.25f * m.top) continue;
        juce::Point<float> a, b; float da, db;
        if (! cam.project (xf (e.a), a, da) || ! cam.project (xf (e.b), b, db)) continue;
        const float back = 0.5f * (da + db) > centreDepth + 0.05f ? 0.38f : 1.0f;
        const float al = juce::jlimit (0.0f, 1.0f, baseAlpha * e.weight * edgeBase * back);
        maxA = std::max (maxA, al);
        eas.push_back ({ a, b, al });
    }
    if (maxA > 0.0f)
    {
        for (const auto& e : eas)
        {
            const int bi = juce::jlimit (0, nB - 1, (int) (e.alpha / maxA * (float) nB));
            buckets[bi].startNewSubPath (e.a); buckets[bi].lineTo (e.b);
        }
        const juce::PathStrokeType stroke (o ? 1.0f : 0.85f);
        for (int bi = 0; bi < nB; ++bi)
            if (! buckets[bi].isEmpty())
            {
                g.setColour (edgeCol.withAlpha (maxA * ((float) bi + 0.75f) / (float) nB));
                g.strokePath (buckets[bi], stroke);
            }
    }
}

//==============================================================================
void HouseVisualizer::paint (juce::Graphics& g)
{
    ensureBackground();
    if (bgCache.isValid() && (debugSkip & 16) == 0)
    {
        const auto cb = g.getClipBounds().getIntersection (getLocalBounds());
        g.drawImage (bgCache, cb.getX(), cb.getY(), cb.getWidth(), cb.getHeight(), cb.getX(), cb.getY(), cb.getWidth(), cb.getHeight());
    }
    else g.fillAll (theme::bg);
    // regions outside the stage are only the static backdrop (cheap repaints under the glass cards)
    if (! stage.isEmpty() && ! g.getClipBounds().intersects (stage)) return;

    const auto& cur = meshes[(size_t) arch];
    float sxz, sy; scaleForSize (size, sxz, sy);
    const V3 scale { sxz, sy, sxz };

    std::vector<Instance> inst;
    for (int k = 0; k < copies; ++k)
    {
        const auto edge = theme::rose.interpolatedWith (theme::frost, frostD * 0.7f);
        if (morph < 1.0f)
            inst.push_back ({ &meshes[(size_t) prevArch], phAlpha[k] * (1.0f - morph), { phX[k], 0.0f, 0.0f }, scale, edge, theme::rose, phGlow[k], false, -1 });
        inst.push_back ({ &cur, phAlpha[k] * morph, { phX[k], 0.0f, 0.0f }, scale, edge, theme::rose, phGlow[k], false, k + 1 });
    }

    juce::Colour edgeCol = theme::copper.interpolatedWith (theme::amber, 0.35f);
    juce::Colour fillCol = theme::amber;
    if (color == 0) { edgeCol = theme::copper; fillCol = theme::copper.interpolatedWith (theme::amber, 0.4f); }
    else if (color == 1) { edgeCol = theme::copper.interpolatedWith (theme::rose, 0.35f); }
    const float origGlow = juce::jlimit (0.0f, 1.0f, 0.25f + (wallGlow * 0.7f + tail * 0.6f) * rvAct * (view == View::Delay ? 0.3f : 1.0f));
    if (morph < 1.0f)
        inst.push_back ({ &meshes[(size_t) prevArch], 1.0f - morph, { 0, 0, 0 }, scale, edgeCol, fillCol, origGlow, true, -1 });
    inst.push_back ({ &cur, morph, { 0, 0, 0 }, scale, edgeCol, fillCol, origGlow, true, 0 });

    const Cam cam = makeCamera();

    // glossy floor: mirrored building + first echoes, under the grid
    for (const auto& i : inst)
        if ((debugSkip & 1) == 0 && (i.original || i.id == 1 || i.id == 2))
        {
            auto r = i; r.reflect = true;
            drawInstance (g, cam, r, false);
        }
    if ((debugSkip & 2) == 0) drawGround (g, cam);

    std::vector<std::pair<float, size_t>> order;
    for (size_t i = 0; i < inst.size(); ++i)
    {
        juce::Point<float> sp; float d = 1e9f;
        cam.project ({ inst[i].offset.x, 0.5f, inst[i].offset.z }, sp, d);
        order.push_back ({ d + (inst[i].original ? 0.0f : 0.001f), i });
    }
    std::sort (order.begin(), order.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    for (auto& [d, i] : order)
        if ((debugSkip & 8) == 0 || inst[i].original)
            drawInstance (g, cam, inst[i], inst[i].original && i == inst.size() - 1);

    if (distAmt > 0.01f)   // Distance: atmospheric haze over the scene
    {
        const auto st = (stage.isEmpty() ? getLocalBounds() : stage).toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0a10).withAlpha (0.10f * distAmt), 0, st.getY(),
                                                 juce::Colour (0xff141622).withAlpha (0.42f * distAmt), 0, st.getBottom(), false));
        g.fillRect (st);
    }

    drawOverlay (g);
}

void HouseVisualizer::drawOverlay (juce::Graphics& g)
{
    const auto st = stage.isEmpty() ? getLocalBounds() : stage;
    auto r = st.reduced (18, 12);
    auto top = r.removeFromTop (48);
    auto left = top.removeFromLeft (top.getWidth() / 2);
    const bool rvOn = rvAct > 0.5f, dlOn = dlAct > 0.5f;

    g.setFont (theme::caps (8.5f, 0.3f));
    g.setColour (rvOn ? theme::rvHot1.withAlpha (0.9f) : theme::textFaint);
    g.drawText (rvOn ? "REVERB" : "REVERB  OFF", left.removeFromTop (13), juce::Justification::left, false);
    g.setFont (theme::sans (16.0f, theme::Light, 0.02f));
    g.setColour (rvOn ? theme::text : theme::textFaint);
    g.drawText (rvLabel, left.removeFromTop (20), juce::Justification::left, false);
    g.setFont (theme::mono (9.5f));
    g.setColour ((frostR > 0.5f ? theme::frost : theme::textDim).withAlpha (rvOn ? 1.0f : 0.5f));
    g.drawText (rvSub, left, juce::Justification::left, false);

    g.setFont (theme::caps (8.5f, 0.3f));
    g.setColour (dlOn ? theme::dlHot1.withAlpha (0.9f) : theme::textFaint);
    g.drawText (dlOn ? "DELAY" : "DELAY  OFF", top.removeFromTop (13), juce::Justification::right, false);
    g.setFont (theme::sans (16.0f, theme::Light, 0.02f));
    g.setColour (dlOn ? theme::text : theme::textFaint);
    g.drawText (dlLabel, top.removeFromTop (20), juce::Justification::right, false);
    g.setFont (theme::mono (9.5f));
    g.setColour ((frostD > 0.5f ? theme::frost : theme::textDim).withAlpha (dlOn ? 1.0f : 0.5f));
    g.drawText (dlSub, top, juce::Justification::right, false);

    // contextual caption at the cursor (hover / drag)
    const int tgt = dragTarget >= 0 ? dragTarget : hoverTarget;
    if (tgt >= 0)
    {
        const auto& prm = proc.getParams();
        juce::String txt;
        if (tgt == 0) txt = "SIZE  " + juce::String (juce::roundToInt (prm.rvSize->load() * 100.0f)) + " %";
        else
        {
            const bool sync = prm.dlSync->load() > 0.5f;
            txt = (sync ? tempoDivisionNames()[(int) prm.dlDiv->load()] : juce::String (juce::roundToInt (prm.dlTime->load())) + " ms")
                + "   FB  " + juce::String (juce::roundToInt (prm.dlFeedback->load() * 100.0f)) + " %";
        }
        const auto font = theme::mono (10.0f, true);
        const float w = juce::GlyphArrangement::getStringWidth (font, txt) + 18.0f;
        auto box = juce::Rectangle<float> (mousePos.x + 14.0f, mousePos.y - 30.0f, w, 20.0f).constrainedWithin (st.toFloat().reduced (4.0f));
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (box, 10.0f);
        g.setColour ((tgt == 0 ? theme::rvHot1 : theme::dlHot1).withAlpha (0.7f));
        g.drawRoundedRectangle (box, 10.0f, 1.0f);
        g.setFont (font);
        g.setColour (theme::text);
        g.drawText (txt, box, juce::Justification::centred, false);
    }

    g.setFont (theme::sans (10.0f, theme::Regular));
    g.setColour (theme::textFaint);
    g.drawText (ru ("тяни дом — Size   ·   тяни эхо — Time ↔ / Feedback ↕   ·   пустое место — вращение   ·   колесо — зум"),
                r.removeFromTop (18), juce::Justification::centred, false);
}

//==============================================================================
// Direct manipulation
//==============================================================================
int HouseVisualizer::targetAt (juce::Point<float> p) const
{
    if (! origRect.isEmpty() && origRect.expanded (6.0f).contains (p) && view != View::Delay) return 0;
    for (int k = 0; k < copies; ++k)
        if (! phRect[k].isEmpty() && phRect[k].expanded (4.0f).contains (p) && view != View::Reverb) return k + 1;
    if (! origRect.isEmpty() && origRect.expanded (6.0f).contains (p)) return 0;
    return -1;
}

void HouseVisualizer::setParamReal (const char* id, float v)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void HouseVisualizer::gesture (const char* id, bool begin)
{
    if (auto* p = proc.apvts.getParameter (id)) { if (begin) p->beginChangeGesture(); else p->endChangeGesture(); }
}

void HouseVisualizer::mouseMove (const juce::MouseEvent& e)
{
    mousePos = e.position;
    const int t = targetAt (e.position);
    if (t != hoverTarget)
    {
        hoverTarget = t;
        setMouseCursor (t == 0 ? juce::MouseCursor::UpDownLeftRightResizeCursor
                               : (t > 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor));
    }
    if (paused) repaint (stage);
}

void HouseVisualizer::mouseExit (const juce::MouseEvent&) { hoverTarget = -1; }

void HouseVisualizer::mouseDown (const juce::MouseEvent& e)
{
    mousePos = e.position;
    const auto& prm = proc.getParams();
    dragTarget = targetAt (e.position);
    if (auto* um = proc.apvts.undoManager) um->beginNewTransaction ("Drag in scene");
    if (dragTarget == 0)
    {
        drag = Drag::Size;
        dragStartSize = prm.rvSize->load();
        gesture (ids::rvSize, true);
    }
    else if (dragTarget > 0)
    {
        drag = Drag::Echo;
        dragStartTime = prm.dlTime->load();
        dragStartDiv = (int) prm.dlDiv->load();
        dragStartFb = prm.dlFeedback->load();
        gesture (prm.dlSync->load() > 0.5f ? ids::dlDiv : ids::dlTime, true);
        gesture (ids::dlFeedback, true);
    }
    else
    {
        drag = Drag::Orbit;
        dragStart = e.position; yawStart = yaw; pitchStart = pitch;
    }
}

void HouseVisualizer::mouseDrag (const juce::MouseEvent& e)
{
    mousePos = e.position;
    const float dx = (float) e.getDistanceFromDragStartX(), dy = (float) e.getDistanceFromDragStartY();
    const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
    if (drag == Drag::Size)
        setParamReal (ids::rvSize, juce::jlimit (0.0f, 1.0f, dragStartSize + fine * (dx - dy) / 320.0f));
    else if (drag == Drag::Echo)
    {
        const auto& prm = proc.getParams();
        if (prm.dlSync->load() > 0.5f)
            setParamReal (ids::dlDiv, (float) juce::jlimit (0, tempoDivisionNames().size() - 1, dragStartDiv + juce::roundToInt (fine * dx / 26.0f)));
        else
            setParamReal (ids::dlTime, juce::jlimit (1.0f, 5000.0f, dragStartTime * std::pow (2.0f, fine * dx / 200.0f)));
        setParamReal (ids::dlFeedback, juce::jlimit (0.0f, 1.2f, dragStartFb - fine * dy / 260.0f));
    }
    else if (drag == Drag::Orbit)
    {
        yaw = yawStart - (e.position.x - dragStart.x) * 0.008f;
        pitch = juce::jlimit (0.04f, 1.15f, pitchStart + (e.position.y - dragStart.y) * 0.006f);
    }
}

void HouseVisualizer::mouseUp (const juce::MouseEvent&)
{
    const auto& prm = proc.getParams();
    if (drag == Drag::Size) gesture (ids::rvSize, false);
    if (drag == Drag::Echo)
    {
        gesture (prm.dlSync->load() > 0.5f ? ids::dlDiv : ids::dlTime, false);
        gesture (ids::dlFeedback, false);
    }
    drag = Drag::None;
    dragTarget = -1;
}

void HouseVisualizer::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (targetAt (e.position) == 0)
    {
        if (auto* p = proc.apvts.getParameter (ids::rvSize)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
        return;
    }
    yaw = -0.88f; pitch = 0.38f; zoom = 1.0f;
}

void HouseVisualizer::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    zoom = juce::jlimit (0.6f, 2.2f, zoom * (1.0f + w.deltaY * 0.6f));
}

} // namespace udv
