#pragma once
// ISLANDS' variants: each an hour and its light, the colours of the land and of the water, an archipelago, and the water
// seen from within. The same from a song's start to its end.
#include "ugl.hpp"

namespace isl {

inline vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
inline vec3 lin(unsigned v) { return ugl::toLinear(hex(v)); }

// a colour (display) and the strength of its light
struct Tone { unsigned c; float k = 1.f; };
inline vec3 lin(const Tone& t) { return lin(t.c) * t.k; }

constexpr int PAL_COUNT = 19, UNDER_COUNT = 10; // (in the order of shaders.hpp's P_ and under_shaders.hpp's U_)
struct VariantDef {
    const char* name;
    const char* hour;
    float sunElev, sunAz;      // where the light comes from (degrees, radians: the route goes about toward 0)
    float disc, discR;         // the sun's disc, or the moon's: how bright, how wide
    float lights, stars;       // the windows and the lanterns lit, the stars
    float cover;               // the clouds
    float haze, wave;
    float sigma[3];            // what the water takes of the light, a meter
    int world;                 // the archipelago: 0 cays and villas, 1 atolls and bungalows, 2 limestone and white villages
    unsigned backing;          // the well's pane, the seven pieces (I O T S Z J L), the accent
    unsigned piece[7];
    unsigned accent;
    Tone pal[PAL_COUNT];
    float fog, ext[3];         // under the water: how fast its colour comes over things, what it takes of theirs
    Tone under[UNDER_COUNT];
};
inline const VariantDef VARIANTS[] = {
    // LAGOON, midday: a high sun from behind, white sand, turquoise shallows, a deep blue sea
    {"LAGOON", "midday", 54.f, 2.45f, 14.f, 0.012f, 0.f, 0.f, 0.52f, 0.000042f, 1.f, {0.36f, 0.062f, 0.040f}, 0,
     0x071626, {0x35c9ea, 0xf6c43c, 0xa56be0, 0x44c47e, 0xee5a5c, 0x4a7cf0, 0xf58b3c}, 0xff9a4a,
     {{0xfff2dc, 1.8f}, {0x9cc8f2, 0.62f}, {0x9cc8b4, 0.22f}, {0x2468ba, 0.95f}, {0xa4d2f0, 0.86f}, {0xfff0d0, 0.32f}, {0xaed4ec, 0.8f},
      {0xfffaf0, 1.25f}, {0x9cb8dc, 0.62f}, {0xe6d8b8}, {0xa89474}, {0x687a46}, {0x264c2e}, {0x567a40}, {0x7d7466}, {0x4e4740},
      {0x125e92, 0.92f}, {0x3e5648}, {0xffffff, 0.92f}},
     0.024f, {0.046f, 0.036f, 0.032f},
     {{0x043660, 0.8f}, {0x1274a4, 0.9f}, {0x5ccae2, 0.9f}, {0xfff4d8, 1.75f}, {0x64aeca, 0.58f}, {0xd8f4ec, 0.26f}, {0xd8c69c, 0.85f}, {0x6c6256}, {0xb8705a}, {0x8c9a58}}},
    // PINK HOUR, just after sunset's side of the day: a low rose sun, lavender shade, a sea of pearl and blue
    {"PINK HOUR", "dusk", 9.f, -0.62f, 5.f, 0.02f, 0.25f, 0.f, 0.47f, 0.000050f, 0.8f, {0.42f, 0.075f, 0.045f}, 1,
     0x120f24, {0x3cc4dc, 0xf4c65a, 0xb277dc, 0x54bf8c, 0xec6478, 0x6084ea, 0xf49a5e}, 0xffa8b8,
     {{0xffbca4, 1.9f}, {0xb4b0e4, 0.68f}, {0xb8a0c0, 0.24f}, {0x4a7cc8, 0.95f}, {0xffbcc0, 0.95f}, {0xff9c84, 0.75f}, {0xf0b8c8, 0.80f},
      {0xffc8b8, 1.45f}, {0xa8a0d8, 0.72f}, {0xe8d2bc}, {0xa88c80}, {0x7c9454}, {0x2c5440}, {0x6a8c50}, {0x786a70}, {0x4a4250},
      {0x1c5a92, 0.9f}, {0x464e5c}, {0xffffff, 0.92f}},
     0.025f, {0.044f, 0.038f, 0.034f},
     {{0x18406c, 0.8f}, {0x468cb4, 0.88f}, {0xbcbce4, 0.92f}, {0xffe0d0, 1.6f}, {0x8cb0d0, 0.6f}, {0xffb8b0, 0.32f}, {0xdcc4a8, 0.85f}, {0x6a5e62}, {0xc07080}, {0x849474}}},
    // SUNSET: limestone islands and white villages, a gold sun low over a deep teal sea
    {"SUNSET", "golden hour", 12.f, 0.52f, 14.f, 0.021f, 0.35f, 0.f, 0.43f, 0.000045f, 0.9f, {0.40f, 0.066f, 0.042f}, 2,
     0x0e1520, {0x36c0d4, 0xf8c244, 0xa870d0, 0x5cb870, 0xe85c4c, 0x4c78dc, 0xf28a34}, 0xffc060,
     {{0xffbe74, 2.3f}, {0x98a4c8, 0.62f}, {0xc0a488, 0.24f}, {0x3a78c4, 0.95f}, {0xffba6c, 1.05f}, {0xffa040, 1.0f}, {0xf8b67c, 0.82f},
      {0xffcc94, 1.65f}, {0x9c94cc, 0.72f}, {0xe4ceA4}, {0xa88c68}, {0x9a9450}, {0x465a30}, {0x8a9448}, {0xb09c80}, {0x85705a},
      {0x105478, 0.9f}, {0x465044}, {0xffffff, 0.92f}},
     0.025f, {0.040f, 0.036f, 0.040f},
     {{0x083c58, 0.8f}, {0x1a86a6, 0.9f}, {0x9cd8c4, 0.9f}, {0xffdca8, 1.8f}, {0x80b4c4, 0.58f}, {0xffc070, 0.24f}, {0xdcc8a0, 0.85f}, {0x7a6c58}, {0xb88058}, {0x94985a}}},
    // MOONLIGHT: a full moon over a dark blue sea, its silver path, the windows and the lanterns lit
    {"MOONLIGHT", "night", 24.f, -0.5f, 1.8f, 0.024f, 1.f, 1.f, 0.5f, 0.00005f, 0.8f, {0.40f, 0.075f, 0.045f}, 0,
     0x040a18, {0x38bcdc, 0xe8bc50, 0xa474e0, 0x48b888, 0xe05c70, 0x5480ec, 0xe88c4c}, 0xa8c8ff,
     {{0xb4ccff, 0.46f}, {0x5c80c8, 0.30f}, {0x5c78a8, 0.12f}, {0x0c1a44, 0.9f}, {0x3c5c98, 0.62f}, {0xc0d4ff, 0.34f}, {0x34528a, 0.55f},
      {0xa8c0f0, 0.42f}, {0x3c5488, 0.42f}, {0xd8d4c8}, {0x8c8c90}, {0x68844c}, {0x28503c}, {0x5c8450}, {0x6c6c74}, {0x444650},
      {0x0c3468, 0.74f}, {0x384854}, {0xffffff, 1.f}},
     0.025f, {0.046f, 0.038f, 0.032f},
     {{0x04102c, 0.9f}, {0x0e346a, 0.86f}, {0x3c78b4, 0.72f}, {0xb8d4ff, 0.62f}, {0x4878b8, 0.34f}, {0xa8ccff, 0.13f}, {0xc8c8bc}, {0x606270}, {0x9c7494}, {0x74907c}}},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

} // namespace isl
