#include "menupaint.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#include "mathutil.hpp"
#include "ugl.hpp"

namespace {

const unsigned char TTF_JOSEFIN_LIGHT[] = {
#include "universes/host/JosefinSans-Light.ttf.inc"
};
const unsigned char TTF_JOSEFIN[] = {
#include "universes/host/JosefinSans-Regular.ttf.inc"
};
const unsigned char TTF_JOSEFIN_BOLD[] = {
#include "universes/host/JosefinSans-Bold.ttf.inc"
};
const unsigned char* TTFS[Painter::FONT_COUNT] = {TTF_JOSEFIN_LIGHT, TTF_JOSEFIN, TTF_JOSEFIN_BOLD, TTF_JOSEFIN_LIGHT};

const char* VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aLocal;
layout(location = 2) in vec2 aHalf;
layout(location = 3) in vec4 aCol;
layout(location = 4) in vec4 aPrm; // radius, soft, line width, mode
uniform vec2 uRes;
out vec2 vLocal;
out vec2 vHalf;
out vec4 vCol;
out vec4 vPrm;
void main() {
    vLocal = aLocal; vHalf = aHalf; vCol = aCol; vPrm = aPrm;
    gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
const char* FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vHalf;
in vec4 vCol;
in vec4 vPrm;
out vec4 o;
uniform sampler2D uTex;
void main() {
    float a;
    if (vPrm.w > 2.5 && vPrm.w < 3.5) { // flat
        a = vCol.a;
        o = vec4(vCol.rgb * a, a);
        return;
    }
    if (vPrm.w > 1.5 && vPrm.w < 2.5) { // an image (premultiplied), tinted
        vec4 t = texture(uTex, vLocal);
        o = vec4(t.rgb * vCol.rgb, t.a) * vCol.a;
        return;
    }
    if (vPrm.w > 0.5 && vPrm.w < 1.5) {
        a = texture(uTex, vLocal).r;
    } else if (vPrm.w > 5.5) { // a large glyph: crisp however it is stretched
        vec2 q = fwidth(vLocal) * vec2(textureSize(uTex, 0));
        a = clamp((texture(uTex, vLocal).r - 0.5) * clamp(1.0 / max(max(q.x, q.y), 1e-3), 1.0, 8.0) + 0.5, 0.0, 1.0);
    } else {
        float r = min(vPrm.x, min(vHalf.x, vHalf.y));
        vec2 q = abs(vLocal) - vHalf + r;
        float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
        if (vPrm.z > 0.0) d = abs(d + vPrm.z * 0.5) - vPrm.z * 0.5;
        float s = max(vPrm.y, 0.5);
        a = 1.0 - smoothstep(-s * 0.5, s * 0.5, d);
        if (s > 2.0) a = a * a * (3.0 - 2.0 * a); // glows fade smoothly
    }
    a *= vCol.a;
    o = vec4(vCol.rgb * a, a);
}
)";

} // namespace

Painter::~Painter() {
    if (prog_) glDeleteProgram(prog_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    for (auto& f : fonts_)
        if (f.tex) glDeleteTextures(1, &f.tex);
    for (auto& f : big_)
        for (BigGlyph& g : f)
            if (g.tex) glDeleteTextures(1, &g.tex);
}

void Painter::endCustom() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glEnable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
    curTex_ = 0;
    setAdditive(additive_, true);
}

// A glyph alone in its texture, with its mipmaps.
Painter::BigGlyph& Painter::bigGlyph(Font id, int ch) {
    BigGlyph& g = big_[id][ch - 32];
    if (g.tex) return g;
    constexpr float PX = 640.f;
    constexpr int PAD = 16;
    stbtt_fontinfo fi;
    stbtt_InitFont(&fi, TTFS[id], 0);
    const float k = stbtt_ScaleForPixelHeight(&fi, PX);
    int x0, y0, x1, y1;
    stbtt_GetCodepointBitmapBox(&fi, ch, k, k, &x0, &y0, &x1, &y1);
    const int w = std::max(1, x1 - x0) + 2 * PAD, h = std::max(1, y1 - y0) + 2 * PAD;
    std::vector<unsigned char> bmp((size_t)w * h);
    stbtt_MakeCodepointBitmap(&fi, &bmp[(size_t)PAD * w + PAD], w - 2 * PAD, h - 2 * PAD, w, k, k, ch);
    glGenTextures(1, &g.tex);
    glBindTexture(GL_TEXTURE_2D, g.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, bmp.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    { // (a stretched letter is read finer along one axis than the other)
        float most = 0.f;
        glGetFloatv(0x84FF, &most); // (GL_MAX_TEXTURE_MAX_ANISOTROPY: 0 and an error where there is none)
        while (glGetError() != GL_NO_ERROR) {}
        if (most > 1.f) glTexParameterf(GL_TEXTURE_2D, 0x84FE, std::min(8.f, most));
    }
    g.x0 = (x0 - PAD) / PX; g.x1 = (x1 + PAD) / PX;
    g.y0 = (y0 - PAD) / PX; g.y1 = (y1 + PAD) / PX;
    curTex_ = 0;
    return g;
}

float Painter::big(Font id, const std::string& s, float x, float y, float size, float sizeY, Col c, int align, float tracking) {
    FontData& f = font(id);
    if (!f.ok || s.empty()) return 0.f;
    const float w = width(id, s, size, tracking);
    if (c.a <= 0.f) return w;
    if (align == 0) x -= w * 0.5f;
    else if (align > 0) x -= w;
    const auto* pc = (const stbtt_packedchar*)f.packed.data();
    for (char c0 : s) {
        int ch = (unsigned char)c0;
        if (ch < 32 || ch > 126) ch = '?';
        if (ch != ' ') {
            flush();
            const BigGlyph& g = bigGlyph(id, ch);
            curTex_ = g.tex;
            const float x0 = x + g.x0 * size, x1 = x + g.x1 * size, y0 = y + g.y0 * sizeY, y1 = y + g.y1 * sizeY;
            const float px[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
            const float lc[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
            quad(px, lc, 0, 0, c, 0, 0, 0, 6.f);
        }
        x += pc[ch - 32].xadvance * size / f.px + tracking * size;
    }
    return w;
}

Painter::FontData& Painter::font(Font id) {
    FontData& f = fonts_[id];
    if (f.tried) return f;
    f.tried = true;
    // 128 px glyphs read down to ~12 px through mipmaps: at mip level k a texel covers 2^k atlas pixels, so the glyphs
    // are 16 px apart (mip 4 still keeps a texel between neighbours) and the mip chain stops at level 4.
    const int W = 2048, H = 2048, PAD = 16;
    std::vector<unsigned char> bmp((size_t)W * H);
    f.packed.resize(sizeof(stbtt_packedchar) * 95);
    stbtt_pack_context pc;
    if (!stbtt_PackBegin(&pc, bmp.data(), W, H, 0, PAD, nullptr)) return f;
    stbtt_PackSetOversampling(&pc, 1, 1);
    if (id == JOSEFIN_FIGURES) { // (11 glyphs, large)
        f.px = 480.f;
        auto* g = (stbtt_packedchar*)f.packed.data();
        f.ok = stbtt_PackFontRange(&pc, TTFS[id], 0, f.px, '0', 10, g + ('0' - 32)) != 0 &&
               stbtt_PackFontRange(&pc, TTFS[id], 0, f.px, ',', 1, g + (',' - 32)) != 0;
    } else f.ok = stbtt_PackFontRange(&pc, TTFS[id], 0, f.px, 32, 95, (stbtt_packedchar*)f.packed.data()) != 0;
    stbtt_PackEnd(&pc);
    if (!f.ok) { std::fprintf(stderr, "[menu] could not pack font %d\n", (int)id); return f; }
    glGenTextures(1, &f.tex);
    glBindTexture(GL_TEXTURE_2D, f.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, W, H, 0, GL_RED, GL_UNSIGNED_BYTE, bmp.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return f;
}

void Painter::begin(int w, int h) {
    w_ = std::max(1, w);
    h_ = std::max(1, h);
    if (!prog_) {
        prog_ = ugl::program(VS, FS, "menu painter");
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        const int st = sizeof(V);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, st, (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, st, (void*)(2 * sizeof(float)));
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, st, (void*)(4 * sizeof(float)));
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, st, (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, st, (void*)(10 * sizeof(float)));
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    additive_ = false;
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    verts_.clear();
    curTex_ = 0;
}

void Painter::end() {
    flush();
    glDisable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}

void Painter::flush() {
    if (verts_.empty()) return;
    glUseProgram(prog_);
    ugl::set2f(prog_, "uRes", (float)w_, (float)h_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, curTex_);
    ugl::set1i(prog_, "uTex", 0);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, verts_.size() * sizeof(V), verts_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts_.size());
    verts_.clear();
}

void Painter::setAdditive(bool on, bool force) {
    if (on == additive_ && !force) return;
    flush();
    additive_ = on;
    glBlendFunc(GL_ONE, on ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
}

void Painter::quad(const float px[4][2], const float lc[4][2], float hx, float hy, Col c, float rad, float soft, float lw, float mode) {
    static const int IDX[6] = {0, 1, 2, 0, 2, 3};
    for (int k : IDX) {
        verts_.push_back({px[k][0], px[k][1], lc[k][0], lc[k][1], hx, hy, c.r, c.g, c.b, c.a * fade_, rad, soft, lw, mode});
    }
}

void Painter::image(GLuint tex, float x, float y, float w, float h, Col tint, bool flipY) {
    if (!tex || tint.a <= 0.f) return;
    if (curTex_ != tex) { flush(); curTex_ = tex; }
    const float px[4][2] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    const float t0 = flipY ? 1.f : 0.f, t1 = 1.f - t0;
    const float lc[4][2] = {{0, t0}, {1, t0}, {1, t1}, {0, t1}};
    quad(px, lc, 0, 0, tint, 0, 0, 0, 2.f);
}

void Painter::tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c0, Col c1, Col c2) {
    const float P[3][2] = {{x0, y0}, {x1, y1}, {x2, y2}};
    const Col C[3] = {c0, c1, c2};
    for (int k = 0; k < 3; k++)
        verts_.push_back({P[k][0], P[k][1], 0, 0, 0, 0, C[k].r, C[k].g, C[k].b, C[k].a * fade_, 0, 0, 0, 3.f});
}

void Painter::rrect(float x, float y, float w, float h, float r, Col c, float soft) {
    if (c.a <= 0.f || w <= 0 || h <= 0) return;
    const float e = soft + 1.f, hx = w * 0.5f, hy = h * 0.5f, cx = x + hx, cy = y + hy;
    const float px[4][2] = {{cx - hx - e, cy - hy - e}, {cx + hx + e, cy - hy - e}, {cx + hx + e, cy + hy + e}, {cx - hx - e, cy + hy + e}};
    const float lc[4][2] = {{-hx - e, -hy - e}, {hx + e, -hy - e}, {hx + e, hy + e}, {-hx - e, hy + e}};
    quad(px, lc, hx, hy, c, r, soft, 0.f, 0.f);
}

void Painter::rrectLine(float x, float y, float w, float h, float r, float width, Col c, float soft) {
    if (c.a <= 0.f || w <= 0 || h <= 0) return;
    const float e = soft + 1.f, hx = w * 0.5f, hy = h * 0.5f, cx = x + hx, cy = y + hy;
    const float px[4][2] = {{cx - hx - e, cy - hy - e}, {cx + hx + e, cy - hy - e}, {cx + hx + e, cy + hy + e}, {cx - hx - e, cy + hy + e}};
    const float lc[4][2] = {{-hx - e, -hy - e}, {hx + e, -hy - e}, {hx + e, hy + e}, {-hx - e, hy + e}};
    quad(px, lc, hx, hy, c, r, soft, width, 0.f);
}

void Painter::line(float x0, float y0, float x1, float y1, float width, Col c, float soft) {
    const float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-3f || c.a <= 0.f) return;
    const float ux = dx / len, uy = dy / len, nx = -uy, ny = ux;
    const float hx = len * 0.5f + width * 0.5f, hy = width * 0.5f, e = soft + 1.f;
    const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
    const float sx[4] = {-1, 1, 1, -1}, sy[4] = {-1, -1, 1, 1};
    float px[4][2], lc[4][2];
    for (int k = 0; k < 4; k++) {
        const float lx = sx[k] * (hx + e), ly = sy[k] * (hy + e);
        lc[k][0] = lx;
        lc[k][1] = ly;
        px[k][0] = cx + ux * lx + nx * ly;
        px[k][1] = cy + uy * lx + ny * ly;
    }
    quad(px, lc, hx, hy, c, hy, soft, 0.f, 0.f);
}

void Painter::check(float cx, float cy, float s, float width, Col c) {
    line(cx - s * 0.45f, cy, cx - s * 0.12f, cy + s * 0.32f, width, c);
    line(cx - s * 0.12f, cy + s * 0.32f, cx + s * 0.5f, cy - s * 0.38f, width, c);
}

void Painter::lock(float cx, float cy, float s, Col c) {
    rrectLine(cx - s * 0.3f, cy - s * 0.62f, s * 0.6f, s * 0.75f, s * 0.3f, s * 0.13f, c);
    rrect(cx - s * 0.45f, cy - s * 0.15f, s * 0.9f, s * 0.7f, s * 0.12f, c);
}

float Painter::width(Font id, const std::string& s, float size, float tracking) {
    FontData& f = font(id);
    if (!f.ok) return 0.f;
    const float k = size / f.px;
    float w = 0;
    const auto* pc = (const stbtt_packedchar*)f.packed.data();
    for (size_t i = 0; i < s.size(); i++) {
        int ch = (unsigned char)s[i];
        if (ch < 32 || ch > 126) ch = '?';
        w += pc[ch - 32].xadvance * k + (i + 1 < s.size() ? tracking * size : 0.f);
    }
    return w;
}

float Painter::text(Font id, const std::string& s, float x, float y, float size, Col c, int align, float tracking) {
    FontData& f = font(id);
    if (!f.ok || s.empty() || c.a <= 0.f) return 0.f;
    const float w = width(id, s, size, tracking);
    if (align == 0) x -= w * 0.5f;
    else if (align > 0) x -= w;
    if (curTex_ != f.tex) { flush(); curTex_ = f.tex; }
    const float k = size / f.px;
    const auto* pc = (const stbtt_packedchar*)f.packed.data();
    float pxx = 0, pyy = 0;
    for (size_t i = 0; i < s.size(); i++) {
        int ch = (unsigned char)s[i];
        if (ch < 32 || ch > 126) ch = '?';
        stbtt_aligned_quad q;
        float ax = 0, ay = 0;
        stbtt_GetPackedQuad(pc, 2048, 2048, ch - 32, &ax, &ay, &q, 0);
        const float x0 = x + pxx + q.x0 * k, x1 = x + pxx + q.x1 * k, y0 = y + pyy + q.y0 * k, y1 = y + pyy + q.y1 * k;
        const float px[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
        const float lc[4][2] = {{q.s0, q.t0}, {q.s1, q.t0}, {q.s1, q.t1}, {q.s0, q.t1}};
        if (ch != ' ') quad(px, lc, 0, 0, c, 0, 0, 0, 1.f);
        pxx += ax * k + tracking * size;
    }
    return w;
}


float Painter::capHeight(Font id, float size) {
    FontData& f = font(id);
    if (!f.ok) return size * 0.7f;
    const auto* pc = (const stbtt_packedchar*)f.packed.data();
    return -pc[(id == JOSEFIN_FIGURES ? '0' : 'H') - 32].yoff * size / f.px;
}
