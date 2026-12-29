#pragma once
// ORIGAMI's sets of dyed paper and its landscape's plan (origami.cpp, dragon.cpp).
#include "ugl.hpp"

namespace origami {

inline vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
inline vec3 lin(unsigned v) { return ugl::toLinear(hex(v)); }
inline vec3 mixs(const vec3& a, const vec3& b, float t) { return ugl::toLinear(lerp(ugl::toSrgb(a), ugl::toSrgb(b), t)); } // (by eye)
inline float ease(float a, float b, float x) { return smoothstepf(a, b, x); }

// The dyed papers of a set: its sky, its mountains from the peak to the foot, its water, the far air; the sun's two
// tiers and the lamp behind; the white of the paper's own core; the well and its folded lip; the seven papers of the
// pieces and the accent (a quad's crane); how much light, a dark set, foil.
struct VariantDef {
    const char* name;
    unsigned skyTop, skyLow, peak, foot, water, haze;
    unsigned sunIn, sunOut, lamp;
    unsigned core, well, lip;
    unsigned piece[7]; // I O T S Z J L
    unsigned accent;
    float key, fill, dark, foil;
};
const VariantDef VARIANTS[] = {
    // white paper dyed in indigo, a coral sun
    {"KAMI", 0xd3e3f1, 0xfff0e0, 0xffffff, 0x3a66bd, 0x2457ad, 0xdfe9f2, 0xffe3b0, 0xf4593a, 0xff9d6e, 0xffffff, 0x18223f, 0xf4f3f0,
     {0x35a7e0, 0xf5bd35, 0xa56be0, 0x45b56a, 0xe84a42, 0x4a72e0, 0xf28636}, 0xe8453c, 0.90f, 0.53f, 0.f, 0.f},
    // cherry pink and plum, a golden sun
    {"SAKURA", 0xf7cfd8, 0xfff4e4, 0xfffaf6, 0xdb5b88, 0x9c3a78, 0xfbe0e2, 0xfff6cf, 0xf3a83a, 0xffb27a, 0xffffff, 0x35152f, 0xfbf3f1,
     {0x4fb4e6, 0xf8cc4a, 0xb07ae8, 0x5cc07c, 0xf0504f, 0x5f80ea, 0xf79144}, 0xf0a52e, 0.90f, 0.53f, 0.f, 0.f},
    // celadon and deep teal, a sun of straw gold
    {"JADE", 0xbfe0d4, 0xf8f6dc, 0xfbfff6, 0x1f8a74, 0x0f5c66, 0xd9ede2, 0xfff3bf, 0xe9a52c, 0xffd070, 0xffffff, 0x0e2830, 0xf3f7f0,
     {0x3fb2e8, 0xf6c23c, 0xaa74e4, 0x62c46c, 0xea5148, 0x4f7ae6, 0xf38a3a}, 0xe9a52c, 0.90f, 0.53f, 0.f, 0.f},
    // a night of indigo papers, a full moon
    {"INDIGO", 0x141b4a, 0x4a5cb4, 0xd6e2ff, 0x2a3a94, 0x18226a, 0x34449a, 0xfffbe6, 0xf0cf86, 0xffd49a, 0xf4f1ff, 0x0b1030, 0x8c9be0,
     {0x7fd0f6, 0xf8dc70, 0xc49ef6, 0x8fdc92, 0xf78a86, 0x86a2fa, 0xfab070}, 0xf8dc70, 1.05f, 0.62f, 1.f, 0.f},
    // dusk papers, crimson and ember
    {"EMBER", 0x5e1244, 0xdc5238, 0xffc08a, 0x7a1840, 0x431140, 0xb8433c, 0xfff0ae, 0xffa03a, 0xffa050, 0xfff1e0, 0x1f0b20, 0xe8a070,
     {0x5cc4ee, 0xfad04e, 0xbc8af0, 0x72cc84, 0xfa6058, 0x7694f4, 0xfd9a4a}, 0xfad04e, 0.95f, 0.55f, 1.f, 0.f},
    // black paper and gold leaf
    {"GOLD LEAF", 0x18181d, 0x3a3128, 0xf0c866, 0x26232a, 0x15161c, 0x2c2723, 0xfff0c4, 0xd9a03c, 0xffb850, 0xf2e2ba, 0x0c0c10, 0xc89a48,
     {0x62c0ea, 0xf0c24c, 0xb084ea, 0x5ec48c, 0xec6464, 0x6c90ee, 0xf09450}, 0xf0c866, 1.15f, 0.62f, 1.f, 1.f},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

constexpr float EYE = 30.f, EYE_Y = -4.f;
constexpr float GROUND = -11.9f;
constexpr float FAR_SKY = -78.f;
constexpr float FLOOR = -0.7f; // the well's bottom
constexpr float WORLD = 0.f, NEAR = 0.25f, PIECE = 1.f, WELL = 2.f, LINE = 3.f; // (as in the shader)

// A sheet pleated from its peak; from, to: the lines over which it rises.
struct Mountain { float x, z, r, h; int n; float seed, from, to; };
// A long sheet pleated across, its ridge up and down.
struct Range { float z, h, w; int n; float seed, from, to; };

const Mountain MOUNTAINS[] = {
    {-25.f, -2.f, 7.f, 6.2f, 17, 8.f, -14.f, 3.f},
    {13.5f, -34.f, 15.f, 17.f, 24, 4.f, -11.f, 8.f},
    {-19.5f, -11.f, 11.f, 17.f, 25, 1.f, -9.f, 15.f},
    {24.f, -3.f, 7.5f, 7.f, 18, 7.f, -9.f, 9.f},
    {21.f, -15.f, 13.f, 21.f, 29, 2.f, 2.f, 28.f},
    {-14.f, -36.f, 16.f, 21.f, 26, 5.f, 22.f, 37.f},
    {-42.f, -30.f, 17.f, 30.f, 28, 3.f, 29.f, 43.f},
    {46.f, -38.f, 20.f, 36.f, 30, 6.f, 35.f, 50.f},
};
const Range RANGES[] = {
    {-64.f, 13.f, 78.f, 60, 1.f, -40.f, 26.f},
    {-52.f, 14.f, 70.f, 52, 2.f, 16.f, 46.f},
};
} // namespace origami
