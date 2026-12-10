// UDIVLAIZER — real-time architectural visualisation.
//  * Reverb: ONE building. Its floor AREA grows linearly with the Size knob (each % of Size adds
//    the same area). Doors / windows / columns keep their real size and are repeated along the
//    longer walls, so growth reads as more space, never as a zoom. Decay sets how long the light traces of the
//    reflections stay visible; the live reverb tail energy lights the windows and walls.
//  * Delay: the original stays put; phantom copies stand in ONE straight row behind it.
//    Delay Time -> spacing (Groove -> alternating spacing), Feedback/Accent/Shape -> levels,
//    Mix -> intensity. Copy k flashes when the k-th echo of the real input arrives.
//  * The architecture follows the reverb algorithm and morphs smoothly on change.
//  * The camera framing never depends on Size, so growth is seen 1:1 on screen.
// Software 3D renderer (perspective projection + painter's sorting) on top of juce::Graphics.
// Frames are rendered into an off-screen SOFTWARE image with a capped pixel count (independent of
// the window / DPI scale) and only when something visible changed; paint() just blits it.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../dsp/ReverbAlgorithms.h"

class UdivlaizerProcessor;

namespace udv
{
class HouseVisualizer : public juce::Component, private juce::Timer
{
public:
    enum class View { Both = 0, Reverb, Delay };

    explicit HouseVisualizer (UdivlaizerProcessor& p);
    ~HouseVisualizer() override;

    void paint (juce::Graphics&) override;
    void resized() override {}
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    /** Region that animates (between the glass cards). Only this region is repainted per frame. */
    void setStage (juce::Rectangle<int> r) { if (r != stage) { stage = r; bgCache = {}; sceneImg = {}; gridImg = {}; dirty = true; repaint(); } }
    void setPaused (bool p) { paused = p; }

    void setView (View v) { if (v != view) { view = v; dirty = true; repaint(); } }
    View getView() const noexcept { return view; }

    /** Advance the simulation by dt seconds (also used for snapshot rendering). */
    void step (float dt);
    /** Next paint renders the scene again (the timer does this itself). */
    void markDirty() noexcept { dirty = true; }

    /** Diagnostics: world floor area of the original building, its on-screen footprint area (px^2)
        and the x positions of the visible phantoms (to verify they form one row). */
    struct Measure { float worldArea, screenArea; int copies; float z[8]; float x[8];
                     juce::Point<float> houseCentre; juce::Point<float> echoCentre[8]; };
    Measure measure() const;

    /** Developer profiling switches (bit 1 reflection, 2 grid, 4 spill/bloom, 8 phantoms, 16 background). */
    static inline int debugSkip = 0;
    /** Max pixels of the off-screen scene image (the scene is upscaled beyond this). */
    static inline float maxScenePixels = 560000.0f;
    /** Diagnostics: time of the last full scene render, ms. */
    double lastRenderMs = 0.0;
    /** Floor area of the current building in m^2 (1 world unit = 5.25 m). */
    float floorAreaM2() const noexcept { return curMesh.w * curMesh.d * 27.56f; }

    /** Scale of the building for a Size value: x/z = sqrt(1 + kArea*size) (area linear), y linear. */
    static void scaleForSize (float size, float& xz, float& y);

private:
    enum Mat { Wall = 0, Roof, Glass, Base, Door, Metal, Floor };
    struct V3 { float x = 0, y = 0, z = 0; };
    struct Face { std::vector<V3> pts; int mat = Wall; float tone = 1.0f; };
    struct Edge { V3 a, b; float weight = 1.0f; };
    struct Mesh
    {
        std::vector<Face> faces;
        std::vector<Edge> edges;
        float w = 1, d = 1, h = 1, top = 1;
    };
    struct Cam
    {
        V3 eye, right, up, fwd;
        float f = 500, cx = 0, cy = 0;
        bool project (V3 p, juce::Point<float>& out, float& depth) const;
    };
    struct Instance
    {
        const Mesh* mesh; float alpha; V3 offset; V3 scale;
        juce::Colour edgeCol, fillCol; float glow; bool original;
        int id = -1;              // 0 = original (current mesh), k + 1 = phantom k (current mesh)
        bool reflect = false;     // mirrored in the glossy floor
    };
    struct Wave { float age = 1e9f; float strength = 0; };

    void timerCallback() override;
    static Mesh buildMesh (ArchType t, float size);
    void updateMesh();
    void renderScene (float scale);
    void drawStereoField (juce::Graphics&, const Cam&);
    void drawPerson (juce::Graphics&, const Cam&);
    void drawInstance (juce::Graphics&, const Cam&, const Instance&, bool withInterior);
    void drawGround (juce::Graphics&, const Cam&);
    void drawInterior (juce::Graphics&, const Cam&, const Instance&);
    void drawOverlay (juce::Graphics&);
    Cam makeCamera() const { return makeCameraFor (camDist, camTx, camTy); }
    Cam makeCameraFor (float dist, float tx, float ty) const;
    float historyAt (float secondsAgo) const;

    UdivlaizerProcessor& proc;
    View view = View::Both;
    Mesh curMesh, prevMesh;                 // current building (for the current Size) + the one morphing out
    int meshArch = -1; float meshSize = -1.0f;
    struct Dims { float w = 1, d = 1, top = 1; };
    std::array<Dims, (size_t) ArchType::NumTypes> maxDims;   // footprint at Size 100 % (camera framing, echo spacing)

    // smoothed state
    int   arch = 0, prevArch = 0;
    float morph = 1.0f;
    float size = 0.5f, decay = 2.5f, rvMix = 0.35f, rvAct = 1.0f, tail = 0.0f;
    float dlMix = 0.3f, fb = 0.4f, dlTime = 375.0f, dlAct = 1.0f;
    int   dlStyle = 3, color = 2;
    float wallGlow = 0.0f;
    float camDist = 6.0f, camTx = 0.0f, camTy = 0.5f;
    float yaw = -0.88f, pitch = 0.38f, zoom = 1.0f;
    juce::Point<float> dragStart; float yawStart = 0, pitchStart = 0;

    // phantom row (computed in step)
    static constexpr int kMaxCopies = 8;
    int   copies = 0;
    float phX[kMaxCopies] {}, phAlpha[kMaxCopies] {}, phTime[kMaxCopies] {}, phGlow[kMaxCopies] {};

    // input history for echo flashes
    static constexpr int kHist = 512;
    std::array<float, kHist> hist {};
    std::array<float, kHist> histT {};
    int histPos = 0;
    float clock = 0.0f;
    float slowLevel = 0.0f;
    std::array<Wave, 10> waves;
    int waveNext = 0;
    float lastWaveTime = -1.0f;
    double lastTick = 0.0;

    juce::String rvLabel, dlLabel, rvSub, dlSub;

    // presentation
    juce::Rectangle<int> stage;
    bool paused = false;
    int idleTick = 0;
    juce::Image bgCache, stageBg, gridImg, sceneImg;
    float gridKey[7] {};
    bool dirty = true;
    void ensureBackground();
    void paintBackdrop (juce::Graphics&) const;
    float lastParamKey = -1.0f;
    float intro = 0.0f, frostR = 0.0f, frostD = 0.0f, lightGain = 1.0f, distAmt = 0.0f, wideAmt = 0.0f;

    // direct manipulation
    enum class Drag { None, Orbit, Size, Echo };
    Drag drag = Drag::None;
    int hoverTarget = -1, dragTarget = -1;
    float dragStartSize = 0, dragStartTime = 0, dragStartFb = 0; int dragStartDiv = 0;
    juce::Rectangle<float> origRect, phRect[kMaxCopies];
    juce::Point<float> mousePos;
    int targetAt (juce::Point<float> p) const;
    void setParamReal (const char* id, float v);
    void gesture (const char* id, bool begin);
};
} // namespace udv
