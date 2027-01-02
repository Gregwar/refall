#pragma once
// A small 2D painter for the menu: anti-aliased rounded rectangles, rings, lines, triangles and soft glows (signed
// distance fields), text in the OFL Josefin Sans of src/embed/, at any size.
#include <cstdint>
#include <string>
#include <vector>

#include <glad/gl.h>

#include "ugl.hpp"

struct Col {
    float r = 1, g = 1, b = 1, a = 1;
};
inline Col hex(uint32_t h, float a = 1.f) {
    return {((h >> 16) & 255) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f, a};
}
inline Col rgb8(const unsigned char c[3], float a = 1.f) { return {c[0] / 255.f, c[1] / 255.f, c[2] / 255.f, a}; }
inline Col withA(Col c, float a) { c.a = a; return c; }
inline Col mixc(Col a, Col b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

// The menu's two looks (OPTIONS > MENU > COLORS): a very dark ground, or a nearly white one under dark words. Its screens write
// their colours as on the dark one, through tone(); `menuLight`, 0 to 1, is how far it has gone to the light one.
inline float menuLight = 0.f;
inline Col tone(uint32_t h, float a = 1.f) {
    struct Pair { uint32_t from, light; };
    static constexpr Pair P[] = {{0xffffff, 0x241a56}, {0x05070f, 0xffffff}, {0xffcf6b, 0xb86200}, {0x05040d, 0xf6f5fb}, {0x0a0818, 0xffffff}, {0x04030c, 0xb9b2dc},
                                 {0x2f2378, 0xcfc9ec}, {0xe9e2ff, 0x5a4fb4}, {0xa99be8, 0x9a90d8}, {0xffe6a6, 0xe09a28}, {0xffdf8a, 0xe09a28}, {0xb9b6cc, 0x7d78a4},
                                 {0xfff3dc, 0x8a7cf0}, {0x8d80e0, 0xb7aeea}, {0x6d6a88, 0xc3bfdc}};
    if (menuLight > 0.f)
        for (const Pair& p : P) if (p.from == h) return mixc(hex(h, a), hex(p.light, a), menuLight);
    return hex(h, a);
}
struct Tone { // (one of them kept under a name)
    uint32_t h;
    operator Col() const { return tone(h); }
};
// a word in a colour of its own, deeper on the light ground
inline Col readable(Col c) {
    const float l = 0.30f * c.r + 0.59f * c.g + 0.11f * c.b, k = l > 0.42f ? 0.42f / l : 1.f;
    return mixc(c, {c.r * k, c.g * k, c.b * k, c.a}, menuLight);
}

class Painter {
public:
    enum Font { JOSEFIN_LIGHT, JOSEFIN, JOSEFIN_BOLD, JOSEFIN_FIGURES, FONT_COUNT }; // (JOSEFIN_FIGURES: the light one's 0-9 and comma alone, for large numbers)
    // A flat triangle, a colour per corner.
    void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c0, Col c1, Col c2);
    ~Painter();
    void begin(int w, int h);
    void end();
    // Shapes (pixels, top-left origin). `soft` is the edge's blur width (1: anti-aliased, larger: a glow).
    void rrect(float x, float y, float w, float h, float r, Col c, float soft = 1.f);
    void rrectLine(float x, float y, float w, float h, float r, float width, Col c, float soft = 1.f);
    void circle(float cx, float cy, float r, Col c, float soft = 1.f) { rrect(cx - r, cy - r, 2 * r, 2 * r, r, c, soft); }
    void ring(float cx, float cy, float r, float width, Col c, float soft = 1.f) {
        rrectLine(cx - r, cy - r, 2 * r, 2 * r, r, width, c, soft);
    }
    void glow(float cx, float cy, float r, Col c) { circle(cx, cy, r * 0.35f, c, r * 1.3f); }
    void line(float x0, float y0, float x1, float y1, float width, Col c, float soft = 1.f);
    void check(float cx, float cy, float s, float width, Col c); // a check mark
    // A texture (premultiplied RGBA) over a rectangle, its colours multiplied by the tint's, faded by its alpha;
    // `flipY` for a texture read from the framebuffer (its first row at the bottom).
    void image(GLuint tex, float x, float y, float w, float h, Col tint = {}, bool flipY = false);
    // Text on its baseline at y; align -1 left, 0 center, 1 right; tracking in ems. Returns the width.
    float text(Font f, const std::string& s, float x, float y, float size, Col c, int align = -1, float tracking = 0.f);
    float width(Font f, const std::string& s, float size, float tracking = 0.f);
    // Text for large sizes (a glyph each in its own texture, drawn once at 640 px), stretched: `size` across, `sizeY` high.
    float big(Font f, const std::string& s, float x, float y, float size, float sizeY, Col c, int align = -1, float tracking = 0.f);
    // One of its glyphs, for a drawing of one's own; made at its first use (a few milliseconds: warm() beforehand).
    struct BigGlyph { GLuint tex = 0; float x0 = 0, y0 = 0, x1 = 0, y1 = 0; }; // (its box, in ems)
    const BigGlyph& bigGlyph(Font f, int ch);
    void warm(Font f, char c) { flush(); bigGlyph(f, c); }
    // Before and after GL drawing of one's own in the middle of a frame (what was drawn so far goes out; the state back).
    void beginCustom() { flush(); }
    void endCustom();
    // The height of the capitals above the baseline (JOSEFIN_FIGURES: of the figures).
    float capHeight(Font f, float size);
    void setAdditive(bool on, bool force = false);
    // An opacity on everything drawn from now on (1: as given), e.g. a scrolled list fading at its edges.
    void setFade(float f) { fade_ = f; }

private:
    struct V { float x, y, lx, ly, hx, hy, r, g, b, a, rad, soft, lw, mode; };
    std::vector<V> verts_;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0, curTex_ = 0;
    int w_ = 1, h_ = 1;
    bool additive_ = false;
    float fade_ = 1.f;
    BigGlyph big_[FONT_COUNT][95];
    struct FontData {
        bool tried = false, ok = false;
        GLuint tex = 0;
        float px = 128.f;
        std::vector<unsigned char> packed; // stbtt_packedchar[95]
    } fonts_[FONT_COUNT];
    FontData& font(Font f);
    void quad(const float px[4][2], const float lc[4][2], float hx, float hy, Col c, float rad, float soft, float lw, float mode);
    void flush();
};
