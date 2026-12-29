#pragma once
// RAIN's variants: a street each, its colors by the usual dusk and by the storm's two moods, its sugar.
#include "mathutil.hpp"

namespace rain_look {

// sky top, sky low, far town, two walls, windows, mist; the four neons (sRGB)
struct Palette { unsigned c[7], neon[4]; };
struct Variant {
    const char* name;
    Palette pal[3];    // the street's own, the storm's first mood, its second
    unsigned dark;     // the street's dark, for the transitions
    unsigned panel;    // the well's glass
    float slant;       // the rain's, out of the storm
    unsigned piece[7]; // I O T S Z J L
};
constexpr Variant VARIANTS[] = {
    // a magenta dusk under neon signs; the storm in crimson and gold, then in green and cyan
    {"NEON STREET",
     {{{0x17123f, 0x6b2a78, 0x2b2160, 0x5a4f8a, 0x7d5678, 0xffb060, 0x57407f}, {0xff3fa4, 0x2fe6ff, 0xa46bff, 0xffd23a}},
      {{0x1e0a38, 0x8c2a5a, 0x40194a, 0x5a4068, 0x6a4a5a, 0xffb45c, 0x622c58}, {0xff5040, 0xffa62a, 0xff3f94, 0xffd86a}},
      {{0x062a36, 0x1f8f7c, 0x12505a, 0x3f6c76, 0x567a66, 0xffd98a, 0x2f8078}, {0x7dff6a, 0x2fe6ff, 0xd6ff4a, 0x3affc0}}},
     0x140e2a, 0x0b0a18, 0.07f, {0x46ccf2, 0xffd440, 0xac74ff, 0x5cd96c, 0xff5478, 0x5486ff, 0xff9644}},
    // a peach dusk, striped awnings, flowers, strings of bulbs; the storm in violet and rose, then in sea green and gold
    {"FLOWER MARKET",
     {{{0x1f2f78, 0xe8785a, 0x5c3f72, 0x9a7468, 0x86688a, 0xffcb80, 0x9a5a72}, {0xff4f7a, 0x3fcfa0, 0xffb33a, 0x9a7aff}},
      {{0x241058, 0xa43a86, 0x4a2672, 0x7c587e, 0x6a5488, 0xffbe84, 0x743c80}, {0xff5ab0, 0x7f9cff, 0xffb070, 0xc27aff}},
      {{0x0c3450, 0x3c9484, 0x1f5a5e, 0x64807a, 0x6c7480, 0xffd68a, 0x3f7a76}, {0xffc83c, 0x5cf0b0, 0xff8a9c, 0x86c8ff}}},
     0x2e1a2c, 0x100c16, 0.05f, {0x46cfe2, 0xffd640, 0xaa74f8, 0x74d050, 0xff6496, 0x5282fa, 0xff944a}},
    // a teal mist, paper lanterns, the rain slanted; the storm in ultramarine and gold, then in crimson
    {"MONSOON",
     {{{0x0a3040, 0x2a8076, 0x1c5a5c, 0x54766e, 0x6c6652, 0xffc06a, 0x3f8a80}, {0xff6a3a, 0xffb03a, 0xff4f6a, 0xffd86a}},
      {{0x0a1248, 0x2c50b4, 0x1a2f78, 0x4c609a, 0x5e5c88, 0xffcf70, 0x3a5aa8}, {0xffb83a, 0xff8f2a, 0xffdc80, 0xff6a5a}},
      {{0x2a0820, 0x9c2a3c, 0x561a34, 0x764a4c, 0x7c5240, 0xffb060, 0x803044}, {0xff4a3a, 0xff8a3a, 0xff5a8a, 0xffd07a}}},
     0x0a2428, 0x06121a, 0.13f, {0x46e0cc, 0xffd044, 0xec66b8, 0x58d47e, 0xff6a50, 0x5f78fa, 0xa674f4}},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

inline vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

} // namespace rain_look
