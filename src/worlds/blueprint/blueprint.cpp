// BLUEPRINT: a technical drawing whose parts are the pieces.
//
// One world: a drafting sheet, always blue (Prussian blue brushed on rag paper, slate blue linen film, a midnight CAD
// screen, a bright ultramarine diazo print), with its border, zone marks and title block. The well is a container
// drawn in section (hatched walls, an open top, a center line stub). The pieces are drafted parts laid in solid
// colour: the section hatching of their type cut into it (45 degrees, cross-hatch, stipple, horizontal, 135 degrees,
// vertical, steel), a pale crisp outline; the ghost is a hidden line (the whole part's outline, each straight run
// dashed to fit, every corner closed). Every placed piece is dimensioned (extension lines, arrows, its width lettered
// above it, fading out quickly); the stack's overall height is dimensioned beside the well and glides when it changes;
// the well's width is dimensioned below it. A cleared row is rubbed out (nothing is drawn over it); each clear is a
// revision in the title block (a pen-drawn delta and the next letter), a quad a revision cloud. Before a song the pen
// drafts the blank sheet; after it the print fades off the paper and the lamp over the sheet dims.
//
// On both sides of the well, one machine at a time, drawn large: drawing.cpp stages it (the pen's work, the sections of
// the song, the drops that open it: exploded, or cut by a section plane), machines.cpp models the machines and moves
// them, solid.cpp makes their parts, drafting.cpp draws them (faces, lines, hidden lines, sections).
//
// Layout contract: a flat orthographic view at the reference camera's scale on the board plane (like SUMI).
#include "title.hpp"
#include "worlds/blueprint/blueprint.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "worlds/blueprint/shaders.hpp"
#include "worlds/registry.hpp"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

namespace {

// Share Tech (a technical, DIN-like lettering), SIL Open Font License, see OFL-ShareTech.txt.
const unsigned char FONT[] = {
#include "worlds/blueprint/ShareTech-Regular.ttf.inc"
};

namespace shaders = blueprint_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

vec2 V(float x, float y) { return vec2{x, y}; }
vec2 add(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
vec2 sub(vec2 a, vec2 b) { return {a.x - b.x, a.y - b.y}; }
vec2 mul(vec2 a, float k) { return {a.x * k, a.y * k}; }
float len(vec2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
vec2 polar(vec2 c, float r, float a) { return {c.x + r * std::cos(a), c.y + r * std::sin(a)}; }
vec2 rot(vec2 v, float a) {
    const float c = std::cos(a), s = std::sin(a);
    return {c * v.x - s * v.y, s * v.x + c * v.y};
}

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

using Palette = BlueprintWorld::Palette;
static_assert(sizeof(Palette) % sizeof(float) == 0, "a palette is floats only");

void lerpPalette(Palette& a, const Palette& b, float k) {
    float* pa = reinterpret_cast<float*>(&a);
    const float* pb = reinterpret_cast<const float*>(&b);
    for (size_t i = 0; i < sizeof(Palette) / sizeof(float); i++) pa[i] += (pb[i] - pa[i]) * k;
}

std::string revLetter(int n) {
    // A, B, ... Z, AA, AB ... (I and O are skipped, as on drawings)
    static const char* L = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    const int k = 24;
    std::string s;
    n = std::max(0, n);
    do {
        s.insert(s.begin(), L[n % k]);
        n = n / k - 1;
    } while (n >= 0);
    return s;
}

std::vector<vec2> circlePts(vec2 c, float r, int n, float a0 = 0.f) {
    std::vector<vec2> p;
    p.reserve(n + 1);
    for (int i = 0; i <= n; i++) p.push_back(polar(c, r, a0 + TAU * i / n));
    return p;
}
std::vector<vec2> arcPts(vec2 c, float r, float a0, float a1, int n) {
    std::vector<vec2> p;
    for (int i = 0; i <= n; i++) p.push_back(polar(c, r, a0 + (a1 - a0) * i / n));
    return p;
}
std::vector<vec2> rectPts(float x0, float y0, float x1, float y1) {
    return {V(x0, y0), V(x1, y0), V(x1, y1), V(x0, y1), V(x0, y0)};
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool BlueprintWorld::init(int width, int height) {
    progPaper_ = ugl::program(ugl::FULLSCREEN_VS, shaders::PAPER_FS, "blueprint paper");
    progLine_ = ugl::program(shaders::LINE_VS, shaders::LINE_FS, "blueprint line");
    progLayer_ = ugl::program(ugl::FULLSCREEN_VS, shaders::LAYER_FS, "blueprint layer");
    progCell_ = ugl::program(shaders::CELL_VS, shaders::CELL_FS, "blueprint cell");
    progShape_ = ugl::program(shaders::SHAPE_VS, shaders::SHAPE_FS, "blueprint shape");
    progText_ = ugl::program(shaders::TEXT_VS, shaders::TEXT_FS, "blueprint text");
    progPanel_ = ugl::program(ugl::FULLSCREEN_VS, shaders::PANEL_FS, "blueprint panel");
    progPost_ = ugl::program(ugl::FULLSCREEN_VS, shaders::POST_FS, "blueprint post");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    auto instanced = [&](GLuint& vao, GLuint& vbo, int attribs, int stride) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < attribs; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, stride, (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(lineVao_, lineVbo_, 3, sizeof(LineInst));
    instanced(cellVao_, cellVbo_, 4, sizeof(CellInst));
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));
    glGenVertexArrays(1, &textVao_);
    glGenBuffers(1, &textVbo_);
    glBindVertexArray(textVao_);
    glBindBuffer(GL_ARRAY_BUFFER, textVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    buildFont(font_, FONT);
    pal_ = basePal_ = sheetPalette(0, false);
    drafting_.init();
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void BlueprintWorld::buildFont(Font& f, const unsigned char* ttf) {
    stbtt_fontinfo* info = new stbtt_fontinfo;
    if (!stbtt_InitFont(info, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
        std::fprintf(stderr, "[gl] blueprint font init failed\n");
        delete info;
        return;
    }
    f.info = info;
    f.px = 64.f;
    f.scaleTT = stbtt_ScaleForPixelHeight(info, f.px);
    int x0, y0, x1, y1;
    if (stbtt_GetCodepointBox(info, 'H', &x0, &y0, &x1, &y1)) f.capH = y1 * f.scaleTT;
    const int AW = 1024, AH = 1024, PAD = 8;
    std::vector<unsigned char> atlas(AW * AH, 0);
    int x = 1, y = 1, rowH = 0;
    for (int ch = 32; ch < 128; ch++) {
        Glyph& g = f.g[ch - 32];
        int adv, lsb;
        stbtt_GetCodepointHMetrics(info, ch, &adv, &lsb);
        g.adv = adv * f.scaleTT;
        int w = 0, h = 0, xo = 0, yo = 0;
        unsigned char* sdf = stbtt_GetCodepointSDF(info, f.scaleTT, ch, PAD, 128, 128.f / PAD, &w, &h, &xo, &yo);
        if (!sdf) { g.w = g.h = 0; continue; }
        if (x + w + 1 > AW) { x = 1; y += rowH + 1; rowH = 0; }
        if (y + h + 1 > AH) { stbtt_FreeSDF(sdf, nullptr); break; }
        for (int r = 0; r < h; r++) std::memcpy(&atlas[(y + r) * AW + x], sdf + r * w, w);
        g.x0 = x / (float)AW; g.y0 = y / (float)AH; g.x1 = (x + w) / (float)AW; g.y1 = (y + h) / (float)AH;
        g.ox = (float)xo; g.oy = (float)yo; g.w = (float)w; g.h = (float)h;
        x += w + 1;
        rowH = std::max(rowH, h);
        stbtt_FreeSDF(sdf, nullptr);
    }
    glGenTextures(1, &f.tex);
    glBindTexture(GL_TEXTURE_2D, f.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, AW, AH, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    f.ok = true;
}

void BlueprintWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    pxPerUnit_ = height_ / (2.f * hh);
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    lineT_.create(width_, height_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
    drafting_.resize(width_, height_);
}

BlueprintWorld::~BlueprintWorld() {
    sceneT_.destroy();
    lineT_.destroy();
    for (GLuint p : {progPaper_, progLine_, progLayer_, progCell_, progShape_, progText_, progPanel_, progPost_}) glDeleteProgram(p);
    for (GLuint v : {lineVao_, cellVao_, shapeVao_, textVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, lineVbo_, cellVbo_, shapeVbo_, textVbo_}) glDeleteBuffers(1, &b);
    if (font_.tex) glDeleteTextures(1, &font_.tex);
    delete (stbtt_fontinfo*)font_.info;
}

// =====================================================================================================
// Pen strokes
// =====================================================================================================

vec3 BlueprintWorld::roleColor(Role r) const {
    switch (r) {
    case R_CONS: return pal_.cons;
    case R_DIM: return pal_.dim;
    case R_ACCENT: return pal_.accent;
    default: return pal_.line;
    }
}

float BlueprintWorld::weightPx(Weight w) const {
    const float s = height_ / 1080.f;
    switch (w) {
    case W_THIN: return std::max(0.8f, 1.15f * s);
    case W_THICK: return std::max(1.6f, 2.9f * s);
    default: return std::max(1.1f, 1.8f * s);
    }
}

float BlueprintWorld::strokeLen(const Stroke& s) const {
    float L = 0.f;
    for (size_t i = 1; i < s.pts.size(); i++) L += len(sub(s.pts[i], s.pts[i - 1]));
    return L;
}

// Emits the stroke's segments up to `reveal` of its length (the pen's progress).
void BlueprintWorld::emit(const Stroke& s, float reveal, float alpha, float scale) {
    const float a = alpha * s.alpha;
    if (a <= 0.004f || reveal <= 0.f || s.pts.size() < 2) return;
    const float total = strokeLen(s);
    const float stop = total * std::min(1.f, reveal);
    const vec3 c = roleColor(s.role);
    const float w = weightPx(s.w) * scale;
    const float dash = s.pat == P_DOT ? 0.16f : s.pat == P_CENTER ? 0.42f : 0.3f;
    float d = 0.f;
    for (size_t i = 1; i < s.pts.size() && d < stop; i++) {
        vec2 p0 = s.pts[i - 1], p1 = s.pts[i];
        const float L = len(sub(p1, p0));
        if (L < 1e-6f) continue;
        if (d + L > stop) p1 = add(p0, mul(sub(p1, p0), (stop - d) / L));
        LineInst li{{p0.x, p0.y, p1.x, p1.y}, {c.x, c.y, c.z, a}, {w, (float)s.pat, d, dash}};
        lines_.push_back(li);
        d += L;
    }
}

void BlueprintWorld::emitAll(const std::vector<Stroke>& ss, float reveal, float alpha) {
    if (reveal <= 0.f || alpha <= 0.004f) return;
    if (reveal >= 1.f) {
        for (const Stroke& s : ss) emit(s, 1.f, alpha);
        return;
    }
    float total = 0.f;
    for (const Stroke& s : ss) total += strokeLen(s);
    const float target = total * reveal;
    float acc = 0.f;
    for (const Stroke& s : ss) {
        const float L = strokeLen(s);
        if (acc >= target) break;
        emit(s, L > 0.f ? (target - acc) / L : 1.f, alpha);
        acc += L;
    }
}

// =====================================================================================================
// Dimensions and the sheet
// =====================================================================================================

void BlueprintWorld::arrow(vec2 tip, vec2 dir, Role role, float alpha, std::vector<Stroke>& out) const {
    // a closed, narrow arrowhead (drawn as two strokes and a short base)
    const float L = 0.32f, W = 0.09f;
    const vec2 n = V(-dir.y, dir.x);
    const vec2 b = sub(tip, mul(dir, L));
    Stroke s;
    s.w = W_THIN;
    s.role = role;
    s.alpha = alpha;
    s.pts = {add(b, mul(n, W)), tip, sub(b, mul(n, W)), add(b, mul(n, W))};
    out.push_back(s);
    // fill it with two inner strokes
    s.pts = {tip, b};
    out.push_back(s);
    s.pts = {tip, add(b, mul(n, W * 0.5f))};
    out.push_back(s);
    s.pts = {tip, sub(b, mul(n, W * 0.5f))};
    out.push_back(s);
}

// A horizontal dimension from x0 to x1 at height y, its extension lines rising from yRef (the part's edge).
void BlueprintWorld::dimH(float x0, float x1, float y, float yRef0, float yRef1, float reveal, float alpha, Role role,
                             std::vector<Stroke>& out) const {
    if (reveal <= 0.f || alpha <= 0.004f) return;
    const float gap = 0.12f, over = 0.2f;
    const float sg = y > yRef0 ? 1.f : -1.f;
    const float e = saturate(reveal / 0.45f);
    out.push_back(Stroke{{V(x0, yRef0 + gap * sg), V(x0, yRef0 + gap * sg + (y + over * sg - yRef0 - gap * sg) * e)}, W_THIN, P_SOLID, role, alpha});
    out.push_back(Stroke{{V(x1, yRef1 + gap * sg), V(x1, yRef1 + gap * sg + (y + over * sg - yRef1 - gap * sg) * e)}, W_THIN, P_SOLID, role, alpha});
    const float d = saturate((reveal - 0.3f) / 0.5f);
    if (d > 0.f) {
        const float xm = (x0 + x1) * 0.5f, hl = (x1 - x0) * 0.5f * d;
        out.push_back(Stroke{{V(xm, y), V(xm - hl, y)}, W_THIN, P_SOLID, role, alpha});
        out.push_back(Stroke{{V(xm, y), V(xm + hl, y)}, W_THIN, P_SOLID, role, alpha});
    }
    if (reveal >= 0.8f) {
        arrow(V(x0, y), V(-1, 0), role, alpha, out);
        arrow(V(x1, y), V(1, 0), role, alpha, out);
    }
}

// A vertical dimension from y0 to y1 at x, its extension lines from xRef.
void BlueprintWorld::dimV(float y0, float y1, float x, float xRef, float reveal, float alpha, Role role,
                             std::vector<Stroke>& out) const {
    if (reveal <= 0.f || alpha <= 0.004f) return;
    const float gap = 0.1f, over = 0.2f;
    out.push_back(Stroke{{V(xRef + gap, y0), V(x + over, y0)}, W_THIN, P_SOLID, role, alpha});
    out.push_back(Stroke{{V(xRef + gap, y1), V(x + over, y1)}, W_THIN, P_SOLID, role, alpha});
    out.push_back(Stroke{{V(x, y0), V(x, y1)}, W_THIN, P_SOLID, role, alpha});
    if (y1 - y0 > 0.7f) {
        arrow(V(x, y0), V(0, -1), role, alpha, out);
        arrow(V(x, y1), V(0, 1), role, alpha, out);
    }
}

void BlueprintWorld::buildSheet(std::vector<Stroke>& out, float lvA, bool bare) {
    const float hw = viewH_.x, hh = viewH_.y, cx = viewC_.x, cy = viewC_.y;
    const float b = 0.3f;
    const float X0 = cx - hw + b, X1 = cx + hw - b, Y0 = cy - hh + b, Y1 = cy + hh - b;
    // the border and its zone ticks
    out.push_back(Stroke{rectPts(X0, Y0, X1, Y1), W_MED, P_SOLID, R_LINE, 0.9f});
    {
        const int nx = 8, ny = 4;
        for (int i = 1; i < nx; i++) {
            const float x = X0 + (X1 - X0) * i / nx;
            out.push_back(Stroke{{V(x, Y1), V(x, Y1 - 0.28f)}, W_THIN, P_SOLID, R_LINE, 0.8f});
            out.push_back(Stroke{{V(x, Y0), V(x, Y0 + 0.28f)}, W_THIN, P_SOLID, R_LINE, 0.8f});
        }
        for (int i = 1; i < ny; i++) {
            const float y = Y0 + (Y1 - Y0) * i / ny;
            out.push_back(Stroke{{V(X0, y), V(X0 + 0.28f, y)}, W_THIN, P_SOLID, R_LINE, 0.8f});
            out.push_back(Stroke{{V(X1, y), V(X1 - 0.28f, y)}, W_THIN, P_SOLID, R_LINE, 0.8f});
        }
        const float ts = 0.34f * pxPerUnit_;
        for (int i = 0; i < nx; i++) {
            const float x = X0 + (X1 - X0) * (i + 0.5f) / nx;
            if (std::fabs(x) > 5.6f && x < -11.f) continue; // keep clear of the song's title
            labels_.push_back({std::to_string(nx - i), V(x, Y1 - 0.13f), ts, 0.55f, R_LINE, false, true});
        }
        for (int i = 0; i < ny; i++) {
            const float y = Y0 + (Y1 - Y0) * (i + 0.5f) / ny;
            labels_.push_back({std::string(1, (char)('A' + i)), V(X1 - 0.17f, y + 0.17f), ts, 0.55f, R_LINE, false, true});
        }
    }
    // the well, drawn in section: inner and outer walls, the floor, hatched between; center line stubs (not at a
    // break: the sheet alone)
    if (!bare) {
        const float t = 0.3f, top = 10.25f;
        out.push_back(Stroke{{V(-5.f, top), V(-5.f, -10.f), V(5.f, -10.f), V(5.f, top)}, W_THICK, P_SOLID, R_LINE, 1.f});
        out.push_back(Stroke{{V(-5.f - t, top), V(-5.f - t, -10.f - t), V(5.f + t, -10.f - t), V(5.f + t, top)}, W_MED, P_SOLID, R_LINE, 0.9f});
        out.push_back(Stroke{{V(-5.f - t, top), V(-5.f, top)}, W_MED, P_SOLID, R_LINE, 0.9f});
        out.push_back(Stroke{{V(5.f, top), V(5.f + t, top)}, W_MED, P_SOLID, R_LINE, 0.9f});
        const float sp = 0.26f;
        // walls: 45 degree hatching between the lines
        for (int side = -1; side <= 1; side += 2) {
            const float xa = side < 0 ? -5.f - t : 5.f, xb = side < 0 ? -5.f : 5.f + t;
            for (float y = -10.f - t; y < top - t; y += sp)
                out.push_back(Stroke{{V(xa, y), V(xb, y + t)}, W_THIN, P_SOLID, R_LINE, 0.55f});
        }
        for (float x = -5.f - t; x < 5.f; x += sp) out.push_back(Stroke{{V(x, -10.f - t), V(x + t, -10.f)}, W_THIN, P_SOLID, R_LINE, 0.55f});
        out.push_back(Stroke{{V(0.f, top - 0.1f), V(0.f, top + 0.9f)}, W_THIN, P_CENTER, R_CONS, 0.8f * lvA});
        // the well's width, below it
        const float yd = -10.95f;
        out.push_back(Stroke{{V(-5.f - t, -10.f - t - 0.1f), V(-5.f - t, yd - 0.18f)}, W_THIN, P_SOLID, R_DIM, 0.7f});
        out.push_back(Stroke{{V(5.f + t, -10.f - t - 0.1f), V(5.f + t, yd - 0.18f)}, W_THIN, P_SOLID, R_DIM, 0.7f});
        out.push_back(Stroke{{V(-5.f - t, yd), V(-0.75f, yd)}, W_THIN, P_SOLID, R_DIM, 0.7f});
        out.push_back(Stroke{{V(0.75f, yd), V(5.f + t, yd)}, W_THIN, P_SOLID, R_DIM, 0.7f});
        arrow(V(-5.f - t, yd), V(-1, 0), R_DIM, 0.7f, out);
        arrow(V(5.f + t, yd), V(1, 0), R_DIM, 0.7f, out);
        labels_.push_back({"106", V(0.f, yd + 0.2f), 0.42f * pxPerUnit_, 0.75f, R_DIM, false, true});
    }
    // the title block, bottom right
    {
        const float w = 7.4f, hgt = 2.55f;
        const float x0 = X1 - w, y0 = Y0, x1 = X1, y1 = Y0 + hgt;
        out.push_back(Stroke{{V(x0, y0), V(x0, y1), V(x1, y1)}, W_MED, P_SOLID, R_LINE, 0.95f});
        const float r1 = y1 - 1.05f, r2 = r1 - 0.75f;
        out.push_back(Stroke{{V(x0, r1), V(x1, r1)}, W_THIN, P_SOLID, R_LINE, 0.9f});
        out.push_back(Stroke{{V(x0, r2), V(x1, r2)}, W_THIN, P_SOLID, R_LINE, 0.9f});
        const float c1 = x0 + 3.0f, c2 = x0 + 5.0f;
        out.push_back(Stroke{{V(c1, y0), V(c1, r1)}, W_THIN, P_SOLID, R_LINE, 0.9f});
        out.push_back(Stroke{{V(c2, y0), V(c2, r1)}, W_THIN, P_SOLID, R_LINE, 0.9f});
        const float cap = 0.24f * pxPerUnit_, val = 0.42f * pxPerUnit_;
        labels_.push_back({gameTitleUpper(), V(x0 + 0.2f, y1 - 0.2f), 0.5f * pxPerUnit_, 0.95f, R_LINE, false, false});
        const bool named = subject_ >= 0; // (the machine on the sheet)
        labels_.push_back({named ? drafting_.machine(subject_).title : "GENERAL ASSEMBLY  -  MECHANISM", V(x0 + 0.2f, y1 - 0.78f), named ? cap * 1.15f : cap, 0.7f * (named ? 1.f - lift01_ : 1.f), R_LINE, false, false});
        auto field = [&](float x, float yTop, const std::string& k, const std::string& v, float a) {
            labels_.push_back({k, V(x + 0.12f, yTop - 0.1f), cap, 0.6f, R_LINE, false, false});
            labels_.push_back({v, V(x + 0.12f, yTop - 0.32f), val, a, R_LINE, false, false});
        };
        field(x0, r1, "DWG NO.", dwgNo_, 0.95f);
        field(c1, r1, "SCALE", "1 : 1", 0.95f);
        field(c2, r1, "SHEET", "1 / 1", 0.95f);
        field(x0, r2, "DRAWN", gameTitleUpper(), 0.95f);
        field(c1, r2, "UNITS", "MM", 0.95f);
        // the revision: the letter, a delta drawn around it on each clear (in the accent, settling to ink)
        labels_.push_back({"REV", V(c2 + 0.12f, r2 - 0.1f), cap, 0.6f, R_LINE, false, false});
        const std::string letter = rev_ > 0 ? revLetter(rev_ - 1) : "-";
        const float fresh = 1.f - smoothstepf(0.6f, 2.4f, revT_);
        const vec2 tc = V(c2 + 1.25f, r2 - 0.5f);
        labels_.push_back({letter, V(tc.x, tc.y + 0.18f), val, 0.95f, fresh > 0.3f ? R_ACCENT : R_LINE, false, true});
        if (rev_ > 0) {
            const float tr = 0.42f;
            Stroke tri{{polar(tc, tr, PI / 2), polar(tc, tr, PI / 2 + TAU / 3), polar(tc, tr, PI / 2 + 2 * TAU / 3), polar(tc, tr, PI / 2)},
                       W_THIN, P_SOLID, fresh > 0.3f ? R_ACCENT : R_LINE, 0.9f};
            for (auto& p : tri.pts) p.y -= 0.02f;
            emit(tri, saturate(revT_ / 0.45f), sheetInk_);
        }
        // a quad: a revision cloud around the block, drawn by the pen, lifting after a few seconds
        if (cloudT_ < 4.5f) {
            const float a = 1.f - smoothstepf(3.2f, 4.5f, cloudT_);
            Stroke cl;
            cl.w = W_THIN;
            cl.role = R_ACCENT;
            const float m = 0.2f;
            const vec2 c[4] = {V(x0 - m, y0 + 0.05f), V(x1 + 0.02f, y0 + 0.05f), V(x1 + 0.02f, y1 + m), V(x0 - m, y1 + m)};
            for (int e = 0; e < 4; e++) {
                const vec2 p0 = c[e], p1 = c[(e + 1) % 4];
                const float L = len(sub(p1, p0));
                const int n = std::max(1, (int)std::round(L / 0.55f));
                const vec2 d = mul(sub(p1, p0), 1.f / n);
                const float ang = std::atan2(d.y, d.x);
                for (int i = 0; i < n; i++) {
                    const vec2 mid = add(p0, mul(d, i + 0.5f));
                    const auto arc = arcPts(mid, len(d) * 0.5f, ang + PI, ang, 8);
                    cl.pts.insert(cl.pts.end(), arc.begin(), arc.end());
                }
            }
            emit(cl, saturate(cloudT_ / 1.1f), a * sheetInk_);
        }
    }
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void BlueprintWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % VARIANTS;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.42f) v = 2;            // CAD
        else if (t.hasSong && !t.minor && t.brightness > 0.58f) v = h < 0.5f ? 1 : 0; // the brighter ones
        else v = (int)(h * VARIANTS) % VARIANTS;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % (VARIANTS - 1))) % VARIANTS;
    }
    variant_ = v;
    const uint64_t old = seed_;
    seed_ = t.seed ? t.seed : 1;
    if (seconds <= 0.f) palSet_ = false;
    if (old != seed_) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "BP-%04X", (unsigned)(seed_ & 0xFFFF));
        dwgNo_ = buf;
        newSong();
    }
}

void BlueprintWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy; (void)seconds; (void)impact;
    level = std::clamp(level, 0, 2);
    if (level < 2) dropMode_ = false;
    if (level != level_ && level > 0) wantNew_ = true; // another section, another machine
    level_ = level;
}

void BlueprintWorld::refresh(float strength) {
    if (strength > 0.3f) wantNew_ = true;
}

vec2 BlueprintWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints BlueprintWorld::hints() const {
    const Palette p = sheetPalette(variant_, false);
    TransitionHints h;
    h.background = p.paper;
    h.light = false;
    h.ink = p.line;
    h.accent = p.accent;
    h.styles = TS_INK | TS_LUMA | TS_REBUILD;
    return h;
}

// =====================================================================================================
// Game events
// =====================================================================================================

void BlueprintWorld::syncIds(const Game& g) {
    bool ok = true;
    for (int y = 0; y < Game::H && ok; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (ids_[y][x] != 0)) { ok = false; break; }
    if (ok) return;
    std::memset(ids_, 0, sizeof(ids_));
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (g.cell(x, y).type < 0 || ids_[y][x]) continue;
            const int id = nextId_++;
            int stack[8][2], sp = 0, count = 0;
            stack[sp][0] = x; stack[sp][1] = y; sp++;
            ids_[y][x] = id;
            while (sp > 0 && count < 4) {
                sp--;
                const int cx = stack[sp][0], cy = stack[sp][1];
                count++;
                const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& dd : d) {
                    const int nx = cx + dd[0], ny = cy + dd[1];
                    if (nx < 0 || ny < 0 || nx >= Game::W || ny >= Game::H || ids_[ny][nx]) continue;
                    if (!g.samePiece(nx, ny, x, y) || sp >= 8 || count + sp >= 4) continue;
                    ids_[ny][nx] = id;
                    stack[sp][0] = nx; stack[sp][1] = ny; sp++;
                }
            }
        }
}

void BlueprintWorld::onEvent(const GameEvent& ev, const Game& game) {
    switch (ev.type) {
    case GameEvent::Lock: {
        const int id = nextId_++;
        float x0 = 99.f, x1 = -99.f, yLo = 99.f, yHi = -99.f;
        for (auto& c : ev.cells) {
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) ids_[c.y][c.x] = id;
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            x0 = std::min(x0, p.x - 0.5f); x1 = std::max(x1, p.x + 0.5f);
            yLo = std::min(yLo, p.y); yHi = std::max(yHi, p.y);
        }
        if (!ev.cells.empty()) {
            const auto& c0 = ev.cells.front();
            const bool dropped = c0.y >= 0 && c0.y < Game::H && c0.x >= 0 && c0.x < Game::W && game.cell(c0.x, c0.y).dropped;
            lockFx_.push_back({id, yLo, yHi, 0.f, dropped});
            // the part is dimensioned above it
            const float top = yHi + 0.5f;
            if (top + 1.4f < 10.f) pieceDim_ = Dim{x0, x1, top, 0.f, 0.f, true, (int)std::lround((x1 - x0) * 10.f)};
            else pieceDim_.alive = false;
        }
        break;
    }
    case GameEvent::Clear: {
        // the rows are rubbed out (each cell keeps its piece's outline while it lifts)
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        for (auto& c : ev.cells) {
            if (c.y < 0) continue;
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            const int id = ids_[c.y][c.x];
            int m = 0;
            if (id) {
                const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
                for (int i = 0; i < 8; i++) {
                    const int nx = c.x + dx[i], ny = c.y + dy[i];
                    if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H || !rows[ny]) continue;
                    if (ids_[ny][nx] == id) m |= 1 << i;
                }
            }
            fading_.push_back({p.x, p.y, std::clamp(c.type, 0, 6), m, 0.f, dropAt(c.x, c.y)});
        }
        {
            int nb[Game::H][Game::W] = {};
            int dst = Game::H - 1;
            for (int y = Game::H - 1; y >= 0; y--) {
                if (rows[y]) continue;
                std::memcpy(nb[dst], ids_[y], sizeof(ids_[y]));
                dst--;
            }
            std::memcpy(ids_, nb, sizeof(ids_));
        }
        if (pieceDim_.alive) pieceDim_.life = std::max(pieceDim_.life, DIM_HOLD - pieceDim_.t); // lifted with the row
        rev_++;
        revT_ = 0.f;
        if (ev.count >= 4) cloudT_ = 0.f;
        break;
    }
    case GameEvent::TopOut:
        overT_ = 0.f;
        break;
    default: break;
    }
    (void)game;
}

// =====================================================================================================
// Pieces
// =====================================================================================================

void BlueprintWorld::cell(float x, float y, float half, int mask, int type, float drop, float alpha, int kind,
                             float hatchA, float erase, const vec3& line, float front) {
    if (alpha <= 0.003f) return;
    type = std::clamp(type, 0, 6);
    const vec3& tint = pal_.piece[type];
    cells_.push_back({{x, y, half, (float)mask}, {tint.x, tint.y, tint.z, alpha}, {(float)kind, (float)type + 0.9f * drop, hatchA, erase},
                      {line.x, line.y, line.z, front}});
}

float BlueprintWorld::cellLineW() const { return std::max(1.2f, 2.2f * (height_ / 1080.f)); }

// The ghost as a clean hidden line: the outline of the whole part (the cells' edges shared inside the part are
// never drawn), traced as a polygon and inset to where the parts' solid outline runs; each straight run of it is
// dashed on its own, its dash count fitted to its length so that it starts and ends on a dash with equal dashes
// and gaps between, so the two dashes meeting at every corner (outer and inner) close it. Only whole cells and
// fixed fractions of them: the pattern is the same wherever the part stands, nothing crawls when it moves.
void BlueprintWorld::buildGhost(const int (&cells)[4][2], const vec3& color, float alpha) {
    // cell (x, y) spans the integer corners (x, -y) .. (x + 1, -y + 1), y up; its edges counterclockwise
    struct E { int x0, y0, x1, y1; };
    std::vector<E> edges;
    for (auto& c : cells) {
        if (c[1] < 0) continue;
        const int i = c[0], j = -c[1];
        const E ce[4] = {{i, j, i + 1, j}, {i + 1, j, i + 1, j + 1}, {i + 1, j + 1, i, j + 1}, {i, j + 1, i, j}};
        for (const E& e : ce) {
            // an edge shared with another cell of the part comes back reversed: both go
            auto rev = std::find_if(edges.begin(), edges.end(), [&](const E& o) {
                return o.x0 == e.x1 && o.y0 == e.y1 && o.x1 == e.x0 && o.y1 == e.y0;
            });
            if (rev != edges.end()) edges.erase(rev);
            else edges.push_back(e);
        }
    }
    const vec3 o3 = layout::cellPos(0.f, 0.f);
    const vec2 base{o3.x - 0.5f, o3.y - 0.5f};
    const float px = pxPerUnit_;
    const float lw = cellLineW();
    const float width = lw + 1.f;                       // the parts' outline profile (full lw, a pixel of falloff)
    const float inset = 0.035f + (lw + 1.f) * 0.5f / px; // the parts' outline center (cell gap + half the band)
    const float half = width * 0.5f / px;                 // a corner's dashes run on by half the line: a square corner
    const float P0 = 1.f / 3.f, DASH = 0.62f;           // the hidden line: three dashes a cell, 62% ink
    while (!edges.empty()) {
        // chain one loop and keep its corners (where the direction turns)
        std::vector<E> loop{edges.front()};
        edges.erase(edges.begin());
        for (;;) {
            const E& last = loop.back();
            auto nx = std::find_if(edges.begin(), edges.end(), [&](const E& o) { return o.x0 == last.x1 && o.y0 == last.y1; });
            if (nx == edges.end()) break;
            loop.push_back(*nx);
            edges.erase(nx);
        }
        const int n = (int)loop.size();
        std::vector<vec2> corners;
        for (int k = 0; k < n; k++) {
            const E& a = loop[(k + n - 1) % n];
            const E& b = loop[k];
            const vec2 da{(float)(a.x1 - a.x0), (float)(a.y1 - a.y0)}, db{(float)(b.x1 - b.x0), (float)(b.y1 - b.y0)};
            if (da.x == db.x && da.y == db.y) continue;
            // inward (left of a counterclockwise loop) along both edges' normals: right for convex and concave corners
            const vec2 nIn{-da.y - db.y, da.x + db.x};
            corners.push_back({base.x + b.x0 + nIn.x * inset, base.y + b.y0 + nIn.y * inset});
        }
        const int m = (int)corners.size();
        for (int k = 0; k < m; k++) {
            const vec2 p0 = corners[k], p1 = corners[(k + 1) % m];
            const vec2 d = sub(p1, p0);
            const float L = len(d);
            if (L < 1e-4f) continue;
            const vec2 t = mul(d, 1.f / L);
            const int count = std::max(1, (int)std::lround((L + (1.f - DASH) * P0) / P0));
            const float unit = L / (count * DASH + (count - 1) * (1.f - DASH));
            const float D = unit * DASH, G = unit * (1.f - DASH);
            for (int q = 0; q < count; q++) {
                float s0 = q * (D + G), s1 = s0 + D;
                if (q == 0) s0 -= half;
                if (q == count - 1) s1 += half;
                const vec2 a = add(p0, mul(t, s0)), b = add(p0, mul(t, s1));
                ghost_.push_back({{a.x, a.y, b.x, b.y}, {color.x, color.y, color.z, alpha}, {width, (float)P_BUTT, 0.f, 1.f}});
            }
        }
    }
}

void BlueprintWorld::buildBoard(const Game& g) {

    const vec3 edge = pal_.outline;
    auto maskOf = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };
    // locked parts (their hatching drawn up from the impact when they land)
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            auto same = [&](int nx, int ny) {
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) return false;
                if (std::fabs(g.rowOffset(ny) - off) > 0.02f) return false;
                if (ids_[y][x] && ids_[ny][nx]) return ids_[ny][nx] == ids_[y][x];
                return g.cell(nx, ny).type == c.type;
            };
            const vec3 p = layout::cellPos((float)x, y - off);
            float front = 1e4f;
            float h = 1.f;
            const float drop = dropAt(x, y); // (in the song's drop it lies as it fell, nothing drawn again)
            for (const LockFx& l : lockFx_)
                if (l.id != ids_[y][x]) continue;
                else if (drop > 0.5f) break;
                else if (l.dropped) front = lerpf(l.minY - 0.55f, l.maxY + 0.6f, smoothstepf(0.f, 0.26f, l.t));
                else h = lerpf(0.5f, 1.f, smoothstepf(0.f, 0.3f, l.t)); // from the falling part's
            float alpha = layout::shown(p.y);
            if (overT_ >= 0.f) {
                // game over: the parts are struck out from the bottom, leaving their outlines as hidden lines
                const float rowFrac = (Game::H - 1 - y) / (float)(Game::H - Game::HIDDEN);
                const float k = smoothstepf(rowFrac * 0.8f, rowFrac * 0.8f + 0.2f, over_);
                h *= 1.f - k;
                alpha *= 1.f - 0.55f * k;
            }
            cell(p.x, p.y, 0.5f, maskOf(x, y, same), c.type, drop, alpha, 0, h, 0.f, edge, front);
        }
    // rows being rubbed out (real time)
    for (const Fading& f : fading_)
        cell(f.x, f.y, 0.5f, f.mask, f.type, f.drop, 1.f, 0, 1.f, saturate(f.t / 0.36f), edge, 1e4f);
    // the ghost (a hidden line) and the falling part (its hatching lighter until it lands)
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            buildGhost(gc, edge, 0.8f);
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (auto& c : cells) {
            if (c[1] < 0) continue;
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            cell(w.x, w.y, 0.5f, maskOf(c[0], c[1], inPiece), p.type, dropLoose(), 1.f, 0, lerpf(0.5f, 1.f, dropLoose()), 0.f, edge, 1e4f);
        }
    }
    // previews
    auto preview = [&](int type, vec2 center, float sc, float alpha) {
        if (type < 0) return;
        Piece p{type, 0, 0, 0};
        int cells[4][2];
        g.pieceCells(p, cells);
        float minx = 9, maxx = -9, miny = 9, maxy = -9;
        for (auto& c : cells) {
            minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
            miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
        }
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        for (auto& c : cells) {
            const float px = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, py = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            cell(px, py, 0.5f * sc, maskOf(c[0], c[1], inPiece), type, dropLoose(), alpha, 0, 1.f, 0.f, edge, 1e4f);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

// =====================================================================================================
// Text
// =====================================================================================================

float BlueprintWorld::textWidth(const std::string& s, float size, float track) const {
    const Font& f = font_;
    if (!f.ok || s.empty()) return s.size() * size * 0.5f;
    const stbtt_fontinfo* info = (const stbtt_fontinfo*)f.info;
    const float k = size / f.px;
    float w = 0;
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch < 32 || ch >= 128) ch = '?';
        w += f.g[ch - 32].adv * k + track;
        if (i + 1 < s.size()) {
            unsigned char n = (unsigned char)s[i + 1];
            if (n < 32 || n >= 128) n = '?';
            w += stbtt_GetCodepointKernAdvance(info, ch, n) * f.scaleTT * k;
        }
    }
    return w - track;
}

void BlueprintWorld::textQuads(const std::string& s, float x, float y, float size, float track, std::vector<float>& out,
                                  float slant, bool vertical) const {
    const Font& f = font_;
    if (!f.ok) return;
    const stbtt_fontinfo* info = (const stbtt_fontinfo*)f.info;
    const float k = size / f.px;
    const float baseline = f.capH * k; // local: x along the line, y down from the top
    float pen = 0.f;
    auto place = [&](float u, float v, float tu, float tv) {
        // slant: the top leans forward
        u += slant * (baseline - v);
        float px, py;
        if (vertical) { px = x + v; py = y - u; } // reading upward, the letters' tops to the left
        else { px = x + u; py = y + v; }
        out.push_back(px); out.push_back(py); out.push_back(tu); out.push_back(tv);
    };
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch < 32 || ch >= 128) ch = '?';
        const Glyph& g = f.g[ch - 32];
        if (g.w > 0) {
            const float x0 = pen + g.ox * k, y0 = baseline + g.oy * k, x1 = x0 + g.w * k, y1 = y0 + g.h * k;
            place(x0, y0, g.x0, g.y0); place(x1, y0, g.x1, g.y0); place(x1, y1, g.x1, g.y1);
            place(x0, y0, g.x0, g.y0); place(x1, y1, g.x1, g.y1); place(x0, y1, g.x0, g.y1);
        }
        pen += g.adv * k + track;
        if (i + 1 < s.size()) {
            unsigned char n = (unsigned char)s[i + 1];
            if (n < 32 || n >= 128) n = '?';
            pen += stbtt_GetCodepointKernAdvance(info, ch, n) * f.scaleTT * k;
        }
    }
}

void BlueprintWorld::drawText(const std::vector<float>& q, const vec3& ink, float alpha, float halo) {
    if (q.empty() || !font_.ok || alpha <= 0.004f) return;
    glUseProgram(progText_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, font_.tex);
    set1i(progText_, "uFont", 0);
    set2f(progText_, "uRes", (float)width_, (float)height_);
    const float b = smoothstepf(0.3f, 0.95f, bridge_.amount);
    set3f(progText_, "uInk", lerp(ink, bridge_.ink, b));
    set3f(progText_, "uHalo", lerp(pal_.paper, bridge_.color, b));
    set1f(progText_, "uHaloA", halo);
    set1f(progText_, "uAlpha", alpha);
    glBindVertexArray(textVao_);
    glBindBuffer(GL_ARRAY_BUFFER, textVbo_);
    glBufferData(GL_ARRAY_BUFFER, q.size() * sizeof(float), q.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(q.size() / 4));
}

// World lettering (dimensions, the title block, zone marks): slanted like hand lettering on a drawing.
void BlueprintWorld::drawLabels() {
    const float world = 1.f - smoothstepf(0.f, 0.6f, bridge_.amount);
    std::vector<float> q;
    for (const Label& l : labels_) {
        if (l.alpha <= 0.004f || l.text.empty()) continue;
        q.clear();
        const vec2 p = project(vec3(l.pos.x, l.pos.y, 0.f));
        const float track = l.size * 0.06f;
        const float w = textWidth(l.text, l.size, track);
        const float capH = font_.capH * l.size / font_.px;
        if (l.vertical) textQuads(l.text, p.x - capH * 0.5f, p.y + (l.center ? w * 0.5f : 0.f), l.size, track, q, 0.18f, true);
        else textQuads(l.text, p.x - (l.center ? w * 0.5f : 0.f), p.y, l.size, track, q, 0.18f, false);
        drawText(q, roleColor(l.role), l.alpha * world, 0.9f);
    }
}

// The HUD's plates (its lettering: hudLine, the host's).
void BlueprintWorld::drawHud(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    std::vector<float> v;
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? ugl::toLinear(r.color) : r.accent ? pal_.accent : pal_.paper;
        const float a = std::min(1.f, r.alpha);
        const float qd[6][6] = {{r.x, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y + r.h, c.x, c.y, c.z, a},
                                {r.x, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y + r.h, c.x, c.y, c.z, a}, {r.x, r.y + r.h, c.x, c.y, c.z, a}};
        for (auto& p : qd) v.insert(v.end(), p, p + 6);
    }
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 6));
}

// The HUD in BLUEPRINT's lettering, by the host (text.hpp): condensed technical capitals, labels spaced like the
// captions of a title block, the song and the shouts slanted like hand lettering; crisp on the empty paper, no halo.
// (The palette is linear: the lettering, over the post now, takes it to sRGB.)
void BlueprintWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* font = text::font(FONT);
    const float s = height_ / 1080.f;
    const float b = smoothstepf(0.3f, 0.95f, bridge_.amount);
    const vec3 ink = ugl::toSrgb(lerp(pal_.ink, bridge_.ink, b)), accent = ugl::toSrgb(lerp(pal_.accent, bridge_.ink, b));
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a run: its size and letter spacing in pixels, moved down by dy, slanted
    auto put = [&](const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f, float slant = 0.f) {
        out.add(t, font, size, c, track / size, saturate(a));
        out.dy = dy;
        out.look.slant = slant;
    };
    switch (h.role) {
    case HUD_WORLD: {
        std::string name, var;
        text::splitWorld(h.text, name, var);
        const float sz = base * 1.1f, vsz = base * 0.66f, gap = base * 0.8f, a = saturate(0.35f + h.alpha * 1.6f);
        out.add(name, font, sz, ink, 0.16f, a);
        if (!var.empty()) {
            // the variant's small capitals after a gap (the name's own spacing counts in it), a little above the
            // name's baseline
            text::Span& v = out.add(var, font, vsz, ink, 0.3f, a * 0.75f);
            v.gap = (gap - 0.16f * sz) / vsz;
            v.dy = (sz - vsz) * 0.72f + text::capHeight(font) * (vsz - sz);
        }
        break;
    }
    case HUD_SECTION: put(h.text, base * 0.95f, base * 0.42f, ink, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(h.text, base * 1.2f, base * 0.04f, ink, h.alpha * 1.3f, -base * 0.1f, 0.12f); break;
    case HUD_INFO: put(h.text, base * 0.75f, base * 0.14f, ink, saturate(alpha * 1.2f) * 0.75f); break;
    case HUD_LABEL: put(h.text, base * 0.72f, base * 0.36f, ink, saturate(alpha * 1.2f) * 0.7f); break;
    case HUD_VALUE: put(h.text, base * 1.1f, base * 0.06f, ink, alpha); break;
    case HUD_NOTICE: put(h.text, base * 1.05f, base * 0.1f, accent, alpha, 0.f, 0.15f); break;
    case HUD_KEY: put(h.text, base * 0.85f, base * 0.1f, ink, alpha); break;
    case HUD_TOAST: put(h.text, base * 1.3f, base * 0.45f, ink, alpha, -base * 0.15f); break;
    case HUD_TOAST_SUB: put(h.text, base * 0.9f, base * 0.1f, accent, alpha * 0.9f, 0.f, 0.15f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(h.text, base * 1.2f, base * 0.1f, ink, alpha, -base * 0.1f);
        else put(h.text, base * 0.85f, base * 0.1f, h.accent ? accent : ink, alpha);
        break;
    default: put(h.text, base * 0.8f, base * 0.08f, h.accent ? accent : ink, alpha); break;
    }
    // a line fading in or out as it did, blended in linear light over the paper (its translucent ink lighter there
    // on a light paper, brighter on a dark one)
    const float li = ugl::luma(pal_.ink), lp = ugl::luma(pal_.paper);
    const float si = std::pow(li, 1.f / 2.2f), sp = std::pow(lp, 1.f / 2.2f);
    if (std::fabs(si - sp) > 0.05f)
        for (text::Span& sp_ : out.spans) sp_.alpha = saturate((std::pow(lerpf(lp, li, sp_.alpha), 1.f / 2.2f) - sp) / (si - sp));
    // the drafting pen's line, a touch bold (bolder light on the dark: it was blended in linear light, which
    // thickened it)
    out.look.weight = ugl::luma(pal_.ink) > ugl::luma(pal_.paper) ? 0.022f : 0.0125f;
    // the post's dim and fade in, which the lettering was under
    out.alpha = (1.f - dimT_ * 0.5f) * fade_;
}

// =====================================================================================================
// Frame
// =====================================================================================================

void BlueprintWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    // a break: the sheet and its machine alone (the blank board is not the stack: the ids and dimensions keep theirs)
    const bool bare = f.bare;
    if (!bare) syncIds(game);
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 0.9f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f) {
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    over_ = approach(over_, overT_ >= 0.f ? saturate(overT_ / 3.f) : 0.f, overT_ >= 0.f ? 10.f : 0.8f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += wdt;

    // ---- Staging.
    // a real drop, not a chorus (both rise into a peak): from the HUD's section, else from the music's pace
    bool sectionKnown = false, sectionDrop = false;
    for (const HudText& h : f.hud)
        if (h.role == HUD_SECTION) {
            sectionKnown = true;
            sectionDrop = h.text == "DROP";
        }
    const bool isDrop = dropMode_ && (sectionKnown ? sectionDrop : !music.hasSong || music.speed > 1.26f);
    {
        const Palette target = sheetPalette(variant_, false);
        if (!palSet_) { basePal_ = target; palSet_ = true; }
        else lerpPalette(basePal_, target, 1.f - std::exp(-dt * 1.0f));
        pal_ = basePal_;
        lerpPalette(pal_, sheetPalette(variant_, true), smoothstepf(0.f, 1.f, move_.s)); // (the drop's deeper blue)
        // slow motion, and the teardown: the sheet under a dimmer lamp
        if (slow_ > 0.01f || f.teardown > 0.f) {
            const float k = 0.22f * slow_ + 0.5f * smoothstepf(0.3f, 1.f, f.teardown);
            pal_.paper = pal_.paper * (1.f - k);
            pal_.paper2 = pal_.paper2 * (1.f - k);
            pal_.well = pal_.well * (1.f - k);
        }
    }
    for (auto& l : lockFx_) l.t += dt;
    lockFx_.erase(std::remove_if(lockFx_.begin(), lockFx_.end(), [](const LockFx& l) { return l.t > 0.5f; }), lockFx_.end());
    for (auto& fd : fading_) { fd.t += dt * clearPace_; fd.drop = thrownAt(fd.drop); } // a clear runs in real time, even in slow motion
    fading_.erase(std::remove_if(fading_.begin(), fading_.end(), [](const Fading& x) { return x.t > 0.36f; }), fading_.end());
    revT_ += dt;
    cloudT_ += dt;
    if (pieceDim_.alive) {
        pieceDim_.t += dt;
        // the space above the part must stay free (a clear or a new part there lifts the dimension)
        for (int y = 0; y < Game::H; y++) {
            const float cy = layout::cellPos(0.f, (float)y).y;
            if (cy < pieceDim_.y || cy > pieceDim_.y + 1.5f) continue;
            for (int x = 0; x < Game::W; x++) {
                const float cx = layout::cellPos((float)x, 0.f).x;
                if (cx > pieceDim_.x0 && cx < pieceDim_.x1 && game.cell(x, y).type >= 0)
                    pieceDim_.life = std::max(pieceDim_.life, DIM_HOLD - pieceDim_.t);
            }
        }
        if (pieceDim_.t + pieceDim_.life > DIM_HOLD + DIM_FADE) pieceDim_.alive = false;
    }
    if (!bare) {
        const int rows = std::min(20, game.stackHeight());
        if (rows != stackRows_) { stackRows_ = rows; stackDimT_ = 0.f; }
        stackDimT_ += dt;
        stackShown_ = approach(stackShown_, (float)stackRows_, 5.f, dt);
    }

    // ---- The drawing.
    const float bridge = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    const float world = 1.f - smoothstepf(0.f, 0.7f, bridge);
    lines_.clear();
    labels_.clear();
    // the setup: the drafter draws the sheet (its border, zones, the well, the title block), then the construction
    // lines; the teardown: the print fades off the paper
    const float draft = smoothstepf(0.05f, 0.8f, f.setup), fade = world * (1.f - smoothstepf(0.1f, 0.9f, f.teardown));
    sheetInk_ = smoothstepf(0.55f, 0.9f, f.setup) * (1.f - smoothstepf(0.1f, 0.9f, f.teardown));
    std::vector<Stroke> ss;
    buildSheet(ss, 1.f, bare);
    for (Label& l : labels_) l.alpha *= sheetInk_;
    emitAll(ss, draft, fade);
    // the machine: its construction lines under it; the sheet's own lines over it, and the well
    std::vector<LineInst> construction;
    std::swap(construction, lines_);
    stageMachine(f, isDrop, dt);
    annotate(fade);
    std::swap(construction, lines_);
    // dimensions: the last part, the stack's height
    ss.clear();
    if (pieceDim_.alive && overT_ < 0.f && !bare) {
        const Dim& d = pieceDim_;
        // half the ink of the other dimensions: it lies inside the well
        const float a = 0.5f * (1.f - smoothstepf(DIM_HOLD, DIM_HOLD + DIM_FADE, d.t + d.life)) * world;
        const float y = d.y + 0.72f;
        dimH(d.x0, d.x1, y, d.y, d.y, saturate(d.t / 0.4f), a, R_DIM, ss);
        if (d.t > 0.25f) labels_.push_back({std::to_string(d.value), V((d.x0 + d.x1) * 0.5f, y + 0.5f), 0.46f * pxPerUnit_, a * saturate((d.t - 0.25f) / 0.2f), R_DIM, false, true});
    }
    if (stackShown_ > 0.05f && overT_ < 0.f && !bare) {
        const float x = 5.62f;
        const float y1 = -10.f + stackShown_;
        dimV(-10.f, y1, x, 5.f + 0.3f, 1.f, 0.85f * world, R_DIM, ss);
        const float ta = 0.85f * world * smoothstepf(0.f, 0.5f, stackDimT_);
        if (stackShown_ > 1.2f)
            labels_.push_back({std::to_string(stackRows_ * 10), V(x + 0.1f, -10.f + stackShown_ * 0.5f), 0.4f * pxPerUnit_, ta, R_DIM, true, true});
    }
    for (const Stroke& s : ss) emit(s, 1.f, 1.f);

    cells_.clear();
    ghost_.clear();
    if (!bare) buildBoard(game);

    // ---- The sheet.
    sceneT_.bind();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glUseProgram(progPaper_);
    set3f(progPaper_, "uPaper", pal_.paper);
    set3f(progPaper_, "uPaper2", pal_.paper2);
    set4f(progPaper_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(progPaper_, "uSeed", (float)(seed_ % 97));
    set1f(progPaper_, "uBridge", bridge);
    set3f(progPaper_, "uBridgeCol", bridge_.color);
    set1f(progPaper_, "uStyle", (float)variant_);
    set3f(progPaper_, "uWell", pal_.well);
    set1f(progPaper_, "uWellA", bare ? 0.f : world * (1.f - smoothstepf(0.1f, 0.9f, f.teardown)) * smoothstepf(0.05f, 0.6f, f.setup));
    set1f(progPaper_, "uDeep", move_.s);
    set3f(progPaper_, "uLineC", pal_.line);
    set1f(progPaper_, "uPx", pxPerUnit_);
    ugl::drawFullscreen();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    penLayer(construction);
    drawMachine(fade, bare);
    penLayer(lines_);

    // ---- The ghost: its dashes in their own layer (MAX: the dashes meeting at a corner never double), under the parts.
    if (!ghost_.empty()) {
        const float bi = smoothstepf(0.2f, 0.9f, bridge);
        for (LineInst& li : ghost_) {
            const vec3 c = lerp(vec3(li.b[0], li.b[1], li.b[2]), bridge_.ink, bi);
            li.b[0] = c.x; li.b[1] = c.y; li.b[2] = c.z;
        }
        penLayer(ghost_);
    }

    // ---- Pieces, previews.
    if (!cells_.empty()) {
        const float s = height_ / 1080.f;
        glUseProgram(progCell_);
        setMat(progCell_, "uVP", vp_);
        set1f(progCell_, "uLineW", cellLineW());
        vec3 to[7];
        for (int i = 0; i < 7; i++) to[i] = blockColor(pal_.piece[i], i, 1.f);
        glUniform3fv(ugl::U(progCell_, "uDrop"), 7, &to[0].x);
        set1f(progCell_, "uHatchW", std::max(0.8f, 1.25f * s));
        set1f(progCell_, "uSpacing", 0.2f);
        set1f(progCell_, "uPxPerUnit", pxPerUnit_);
        set3f(progCell_, "uPaper", pal_.paper);
        set1f(progCell_, "uBridge", smoothstepf(0.2f, 0.9f, bridge));
        set3f(progCell_, "uBridgeInk", bridge_.ink);
        glBindVertexArray(cellVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellInst), cells_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
    }
    // ---- Lettering and the HUD.
    if (overT_ >= 0.f && !bare) {
        const float a = smoothstepf(0.5f, 1.5f, overT_) * world;
        labels_.push_back({"VOID", V(viewC_.x + viewH_.x - 0.3f - 3.7f, viewC_.y - viewH_.y + 0.3f + 2.2f), 1.1f * pxPerUnit_, a * 0.9f, R_ACCENT, false, true});
    }
    drawLabels();
    drawHud(bare ? std::vector<HudRect>{} : f.panels);
    fade_ = saturate(f.fade);
    glDisable(GL_BLEND);

    // ---- Post.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progPost_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progPost_, "uScene", 0);
    set1f(progPost_, "uFade", saturate(f.fade));
    set1f(progPost_, "uDim", dimT_);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_blueprint() {
    static const WorldEntry e{
        "BLUEPRINT", "a technical drawing, always blue: drafted parts, machines drawn on both sides of the well that open on the drop",
        [] { return std::unique_ptr<World>(new BlueprintWorld()); },
        // Driving, structured songs suit the machine best; it fits most songs.
        [](const SongLook& l) { return 0.8f + 0.25f * l.dynamics + 0.15f * l.density; },
        [] {
            std::vector<std::string> v;
            for (int i = 0; i < BlueprintWorld::VARIANTS; i++) v.push_back(BlueprintWorld::sheetName(i));
            return v;
        }(),
        false, {{"VELLUM", 1}, {"DIAZO", 2}}};
    return e;
}
