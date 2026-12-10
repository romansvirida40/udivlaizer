// UDIVLAIZER knob body renderer (offline asset generator).
// Renders a top-down machined knob: knurled skirt, chamfer, concentric-brushed cap with
// anisotropic highlights, centre dimple, soft drop shadow. 3x3 supersampling, sRGB output.
// Usage: knobgen <type 0=copper 1=plum 2=graphite 3=pearl> <size> <out.rgba>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

typedef struct { float x, y, z; } v3;
static v3 v (float x, float y, float z) { v3 r = { x, y, z }; return r; }
static float dot3 (v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static v3 nrm (v3 a) { float l = sqrtf (dot3 (a, a)); return v (a.x / l, a.y / l, a.z / l); }
static float clampf (float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float sstep (float a, float b, float x) { float t = clampf ((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static float hash1 (int n) { n = (n << 13) ^ n; return 1.0f - (float) ((n * (n * n * 15731 + 789221) + 1376312589) & 0x7fffffff) / 1073741824.0f; }
static float ringNoise (float r)   // smooth 1-D value noise along the radius -> concentric brushing
{
    float x = r * 1400.0f; int i = (int) floorf (x); float f = x - i; f = f * f * (3 - 2 * f);
    float a = hash1 (i), b = hash1 (i + 1);
    float fine = a + (b - a) * f;
    float y = r * 90.0f; int j = (int) floorf (y); float g = y - j; g = g * g * (3 - 2 * g);
    float coarse = hash1 (j + 7777) + (hash1 (j + 7778) - hash1 (j + 7777)) * g;
    return 0.65f * fine + 0.35f * coarse;
}

typedef struct { v3 albedo, spec, rim; float aniso, knurl; } Mat;

static void shade (float px, float py, const Mat* m, float* out)   // px,py in [-1,1], y down
{
    const float R = 0.80f;
    float r = sqrtf (px * px + py * py) / R;
    float th = atan2f (py, px);
    v3 L  = nrm (v (-0.55f, -0.75f, 0.95f));      // key light: top-left
    v3 L2 = nrm (v (0.6f, 0.7f, 0.5f));           // weak warm fill: bottom-right
    v3 V  = v (0, 0, 1);
    v3 H  = nrm (v (L.x + V.x, L.y + V.y, L.z + V.z));

    if (r > 1.0f)
    {
        // drop shadow (offset down-right, soft)
        float sx = px - 0.035f, sy = py - 0.07f;
        float sr = sqrtf (sx * sx + sy * sy) / R;
        float a = 0.62f * (1.0f - sstep (0.92f, 1.22f, sr));
        out[0] = out[1] = out[2] = 0.0f; out[3] = a;
        return;
    }
    float rx = px / (r * R + 1e-6f), ry = py / (r * R + 1e-6f);   // radial direction
    float slope = 0.0f, tang = 0.0f;
    int region;
    if (r > 0.885f)      { region = 0; slope = 2.6f; tang = m->knurl * 1.4f * sinf (th * 72.0f); }      // knurled skirt
    else if (r > 0.765f) { region = 1; slope = 0.85f; }                                              // chamfer
    else                 { region = 2; slope = r < 0.16f ? -0.35f * (1.0f - r / 0.16f) : 0.0f; }      // cap + dimple
    v3 n = nrm (v (rx * slope - ry * tang, ry * slope + rx * tang, 1.0f));

    float diff = fmaxf (0.0f, dot3 (n, L)) + 0.18f * fmaxf (0.0f, dot3 (n, L2));
    float spec;
    float brush = ringNoise (r);
    if (region == 2)
    {
        // anisotropic spec for concentric brushing: tangent = circular direction
        v3 t = v (-ry, rx, 0.0f);
        float th2 = dot3 (t, H);
        spec = powf (fmaxf (0.0f, 1.0f - th2 * th2), m->aniso) * (0.75f + 0.5f * brush);
        spec += 0.25f * powf (fmaxf (0.0f, dot3 (n, H)), 18.0f);
    }
    else
        spec = powf (fmaxf (0.0f, dot3 (n, H)), region == 0 ? 30.0f : 55.0f) * (region == 0 ? 0.8f : 1.2f);

    // fake environment: brighter "sky" reflected on up-facing tilts
    float env = 0.05f + 0.16f * clampf (0.5f - 0.5f * n.y, 0, 1);
    // ambient occlusion near region seams + outer edge
    float ao = 1.0f - 0.35f * expf (-fabsf (r - 0.765f) * 60.0f) - 0.45f * expf (-(1.0f - r) * 40.0f) - 0.2f * expf (-fabsf (r - 0.885f) * 80.0f);
    float alb = 0.88f + 0.24f * brush;

    for (int c = 0; c < 3; ++c)
    {
        float a = c == 0 ? m->albedo.x : c == 1 ? m->albedo.y : m->albedo.z;
        float s = c == 0 ? m->spec.x : c == 1 ? m->spec.y : m->spec.z;
        float rim = c == 0 ? m->rim.x : c == 1 ? m->rim.y : m->rim.z;
        float regionDim = region == 0 ? 0.55f : (region == 1 ? 0.8f : 1.0f);
        float col = (a * alb * (0.10f + 0.70f * diff) * ao + s * spec * ao * 0.85f + a * env * 0.6f) * regionDim;
        // crisp highlight on the chamfer's upper-left edge
        col += rim * 0.6f * expf (-fabsf (r - 0.885f) * 120.0f) * fmaxf (0.0f, -(rx * 0.6f + ry * 0.8f));
        col += rim * 0.35f * expf (-fabsf (r - 0.765f) * 140.0f) * fmaxf (0.0f, -(rx * 0.6f + ry * 0.8f));
        out[c] = col;
    }
    out[3] = 1.0f - sstep (0.985f, 1.0f, r) * 0.0f;   // AA handled by supersampling
}

int main (int argc, char** argv)
{
    if (argc < 4) { fprintf (stderr, "usage: knobgen type size out\n"); return 1; }
    int type = atoi (argv[1]), N = atoi (argv[2]);
    Mat mats[4] = {
        { { 0.52f, 0.26f, 0.13f }, { 1.00f, 0.72f, 0.50f }, { 1.0f, 0.85f, 0.7f }, 70.0f, 1.0f },   // copper (reverb)
        { { 0.14f, 0.08f, 0.14f }, { 0.85f, 0.55f, 0.75f }, { 0.95f, 0.75f, 0.88f }, 55.0f, 0.8f },  // plum anodised (delay)
        { { 0.12f, 0.12f, 0.13f }, { 0.55f, 0.55f, 0.60f }, { 0.8f, 0.8f, 0.85f }, 60.0f, 0.6f },    // graphite (small)
        { { 0.70f, 0.62f, 0.52f }, { 1.00f, 0.95f, 0.90f }, { 1.0f, 0.97f, 0.92f }, 40.0f, 0.5f },   // pearl / champagne (space macros)
    };
    const Mat* m = &mats[type < 0 || type > 3 ? 0 : type];
    float* img = calloc ((size_t) N * N * 4, sizeof (float));
    const int SS = 3;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
        {
            float acc[4] = { 0, 0, 0, 0 };
            for (int sy = 0; sy < SS; ++sy)
                for (int sx = 0; sx < SS; ++sx)
                {
                    float px = ((x + (sx + 0.5f) / SS) / N) * 2.0f - 1.0f;
                    float py = ((y + (sy + 0.5f) / SS) / N) * 2.0f - 1.0f;
                    float o[4]; shade (px, py, m, o);
                    // premultiplied accumulate
                    for (int c = 0; c < 3; ++c) acc[c] += o[c] * o[3];
                    acc[3] += o[3];
                }
            float* p = img + ((size_t) y * N + x) * 4;
            float a = acc[3] / (SS * SS);
            for (int c = 0; c < 3; ++c) p[c] = a > 1e-6f ? acc[c] / acc[3] : 0.0f;
            p[3] = a;
        }
    FILE* f = fopen (argv[3], "wb");
    for (size_t i = 0; i < (size_t) N * N; ++i)
    {
        uint8_t px[4];
        for (int c = 0; c < 3; ++c) { float lin = clampf (img[i * 4 + c], 0, 1); px[c] = (uint8_t) lrintf (powf (lin, 1.0f / 2.2f) * 255.0f); }
        px[3] = (uint8_t) lrintf (clampf (img[i * 4 + 3], 0, 1) * 255.0f);
        fwrite (px, 1, 4, f);
    }
    fclose (f);
    free (img);
    return 0;
}
