// ORIGAMI: a landscape folded out of dyed paper, lit from behind, its sky filling with paper cranes.
//
// One world: a paper-maker's set. Mountains are sheets pleated from their peaks, dyed from their feet up; the water is a
// sheet folded into rows of waves, the sky a tall pleated sheet with a lamp behind it, the sun a rosette of pleats, the
// clouds half fans that fold shut before the HUD's columns and open again past them. One soft light from the upper left
// with real shadows; the paper is thin: a facet turned away lets some of the light through, and the lamp behind the whole
// set shines through the folds.
//
// It rises with the song: at first water, low hills and an empty sky; the lines cleared push the mountains up one after
// another, each a tight fold that opens like an umbrella, then pines on the shores (whole at paceLines() 50). Every
// cleared row slides out of the well, pleats into a packet, opens as one square sheet and is folded into a crane by the
// real folds (crane.hpp), large, over the water; it then flies to its thread, beside the peaks, or small and pale in the
// distance late in a song.
//
// Staging: calm, the lamp low, the sun a half closed fan, the threads barely turning; verse, the lamp up, a breeze,
// wing beats here and there; chorus, the sun opens, the lamp shines through every fold, a swell runs through the water
// and the strings of cranes beat their wings in waves, two beats long. Half a second before a drop the sun folds shut and
// the lamp dips, then a paper dragon bursts out of it (dragon.cpp). Slow motion is the blue hour, the lamp alone. Game
// over folds the stack away from the top. Before a song the mountains open from their closed folds; after it they close.
//
// Cost: one static mesh (the land, rebuilt while it grows), one made each frame, 4x multisampled, two shadow maps.
//
// Layout contract: the board on z = 0 through a lens-shifted front view (its plane keeps the layout's pixels), the
// eye low over the water; nothing of the world is ever drawn over the well.
#include "worlds/origami/origami.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>

#include "layout.hpp"
#include "worlds/origami/papers.hpp"
#include "worlds/origami/shaders.hpp"
#include "worlds/registry.hpp"

using namespace origami;

namespace {

// Josefin Sans (Regular: the numbers and labels; Light: the song, the section, the celebrations), SIL Open Font
// License, see OFL-JosefinSans.txt.
const unsigned char FONT_REG[] = {
#include "worlds/origami/JosefinSans-Regular.ttf.inc"
};
const unsigned char FONT_LIGHT[] = {
#include "worlds/origami/JosefinSans-Light.ttf.inc"
};

using ugl::set1f;
using ugl::set1i;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

// The row's way to a crane (seconds since its clear, at the real speed): out of the well, pleated, carried off, opened as
// a square, then the folds, then the flight to its thread.
constexpr float SLIDE = 0.42f, CARRIED = 0.92f, OPENED = 1.28f;
constexpr float FOLDS[7] = {1.34f, 1.86f, 2.36f, 2.58f, 2.92f, 3.06f, 3.46f}; // each fold's start, the last one's end
constexpr float HOME = 5.1f;
constexpr float WING = 0.88f; // a wing beat's length
constexpr float SQUARE = 3.1623f;  // the row's own area, ten cells, as a square
constexpr float FOLD_SCALE = SQUARE / 2.f;

float foldAt(float t) {
    for (int i = 0; i < 6; i++)
        if (t < FOLDS[i + 1]) return i + saturate((t - FOLDS[i]) / (FOLDS[i + 1] - FOLDS[i]));
    return paper_crane::FOLD_STEPS;
}

} // namespace

// =====================================================================================================
// GL
// =====================================================================================================

namespace {

// The paper, a tile: long fibres (r) in a cloudy pulp (g), their relief (b, a).
GLuint makeFibres() {
    const int N = 512;
    std::vector<float> fib(N * N, 0.f), pulp(N * N, 0.f);
    Rng r(77);
    for (int k = 0; k < 420; k++) {
        float x = r.uniform() * N, y = r.uniform() * N, a = r.uniform() * TAU;
        const float bend = r.range(-0.03f, 0.03f), len = r.range(30.f, 150.f), s = r.range(0.25f, 0.9f);
        for (float t = 0.f; t < len; t += 0.5f) {
            x += 0.5f * std::cos(a);
            y += 0.5f * std::sin(a);
            a += bend * 0.5f + r.range(-0.02f, 0.02f);
            const float fade = std::sin(PI * t / len) * s;
            const int ix = (int)std::floor(x), iy = (int)std::floor(y);
            for (int q = 0; q < 4; q++) {
                const int dx = q & 1, dy = q >> 1;
                const float w = (dx ? x - ix : 1.f - x + ix) * (dy ? y - iy : 1.f - y + iy);
                float& v = fib[((iy + dy) & (N - 1)) * N + ((ix + dx) & (N - 1))];
                v = std::min(1.f, v + w * fade * 0.5f);
            }
        }
    }
    for (int oct = 0; oct < 5; oct++) {
        const int g = 8 << oct;
        std::vector<float> l(g * g);
        for (float& v : l) v = r.uniform();
        const float amp = 0.41f * std::pow(0.62f, (float)oct);
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++) {
                const float fx = (float)x * g / N, fy = (float)y * g / N;
                const int ix = (int)fx, iy = (int)fy;
                const float u = smoothstepf(0.f, 1.f, fx - ix), v = smoothstepf(0.f, 1.f, fy - iy);
                auto at = [&](int a, int b) { return l[(b % g) * g + a % g]; };
                pulp[y * N + x] += amp * lerpf(lerpf(at(ix, iy), at(ix + 1, iy), u), lerpf(at(ix, iy + 1), at(ix + 1, iy + 1), u), v);
            }
    }
    std::vector<unsigned char> px(N * N * 4);
    auto height = [&](int x, int y) {
        const int i = (y & (N - 1)) * N + (x & (N - 1));
        return fib[i] * 0.8f + pulp[i] * 1.6f;
    };
    auto byte = [&](float v) { return (unsigned char)std::lround(saturate(v) * 255.f); };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            const int i = y * N + x;
            px[i * 4] = byte(fib[i]);
            px[i * 4 + 1] = byte(pulp[i]);
            px[i * 4 + 2] = byte(0.5f - (height(x + 1, y) - height(x - 1, y)) * 0.7f);
            px[i * 4 + 3] = byte(0.5f - (height(x, y + 1) - height(x, y - 1)) * 0.7f);
        }
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return t;
}

} // namespace

bool OrigamiWorld::init(int width, int height) {
    namespace s = origami_shaders;
    first_ = gfx::light(); // (the folds hide each other: on a light machine only what shows is lit)
    auto vs = [&](const char* v) { std::string t = v; return first_ ? t.insert(t.find('\n') + 1, "#define FIRST\n") : t; };
    prog_ = ugl::program(vs(s::PAPER_VS).c_str(), s::PAPER_FS, "origami paper");
    progDepth_ = ugl::program(vs(s::DEPTH_VS).c_str(), s::DEPTH_FS, "origami shadows");
    progFinal_ = ugl::program(ugl::FULLSCREEN_VS, s::FINAL_FS, "origami final");
    glGenVertexArrays(2, vao_);
    glGenBuffers(2, vbo_);
    for (int k = 0; k < 2; k++) {
        glBindVertexArray(vao_[k]);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_[k]);
        const int size[6] = {3, 3, 3, 4, 3, 2};
        const size_t at[6] = {offsetof(Vtx, p), offsetof(Vtx, n), offsetof(Vtx, c), offsetof(Vtx, d), offsetof(Vtx, ao), offsetof(Vtx, uv)};
        for (int i = 0; i < 6; i++) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, size[i], GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)at[i]);
        }
    }
    glBindVertexArray(0);
    shSize_ = gfx::shadowSize(2048);
    glGenTextures(2, shTex_);
    glGenFramebuffers(2, shFbo_);
    for (int i = 0; i < 2; i++) { // the world's shadows, the board's
        glBindTexture(GL_TEXTURE_2D, shTex_[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shSize_, shSize_, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        glBindFramebuffer(GL_FRAMEBUFFER, shFbo_[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shTex_[i], 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    fibre_ = makeFibres();
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void OrigamiWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f);
    viewH_ = vec2{hh * width_ / height_, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    eye_ = vec3(viewC_.x, viewC_.y + EYE_Y, EYE);
    ms_.create(width_, height_, 4);
    flat_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    landKey_[0] = -1.f;
    planSlots();
    // the cranes keep their order, their places move to the new layout
    for (Crane& c : cranes_) {
        if (c.leaving) continue;
        c.slot = -1;
        for (size_t i = 0; i < slots_.size() && c.slot < 0; i++)
            if (!slots_[i].used) { slots_[i].used = true; c.slot = (int)i; }
        if (c.slot < 0) c.leaving = true;
    }
}

OrigamiWorld::~OrigamiWorld() {
    ms_.destroy();
    flat_.destroy();
    for (GLuint p : {prog_, progDepth_, progFinal_}) glDeleteProgram(p);
    glDeleteTextures(1, &fibre_);
    glDeleteTextures(2, shTex_);
    glDeleteFramebuffers(2, shFbo_);
    glDeleteVertexArrays(2, vao_);
    glDeleteBuffers(2, vbo_);
}

// =====================================================================================================
// Facets
// =====================================================================================================

OrigamiWorld::Rot OrigamiWorld::rotation(float yaw, float pitch, float roll) {
    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch), cr = std::cos(roll), sr = std::sin(roll);
    auto f = [&](vec3 p) {
        p = {cr * p.x - sr * p.y, sr * p.x + cr * p.y, p.z};
        p = {cy * p.x + sy * p.z, p.y, -sy * p.x + cy * p.z};
        return vec3{p.x, cp * p.y - sp * p.z, sp * p.y + cp * p.z};
    };
    return {f({1, 0, 0}), f({0, 1, 0}), f({0, 0, 1})};
}

void OrigamiWorld::tri(Mesh& o, const Pt& a, const Pt& b, const Pt& c, float mat, float layers, int open, const float* cut) const {
    vec3 n = cross(b.p - a.p, c.p - a.p);
    const float l = length(n);
    if (l < 1e-6f) return;
    n = n / l;
    if (dot(n, eye_ - a.p) < 0.f) n = n * -1.f;
    const float hc = l / std::max(1e-4f, length(b.p - a.p)), ha = l / std::max(1e-4f, length(c.p - b.p)), hb = l / std::max(1e-4f, length(a.p - c.p));
    const float o0 = open & 1 ? 99.f : 0.f, o1 = open & 2 ? 99.f : 0.f, o2 = open & 4 ? 99.f : 0.f;
    auto add = [&](const Pt& q, float e0, float e1, float e2, float k) {
        o.push_back({q.p, n, q.c, {e0, e1, e2, k}, q.ao, layers, mat, {q.p.x + q.p.z * 0.37f, q.p.y + q.p.z * 0.61f}});
    };
    add(a, o0, ha + o1, o2, cut ? cut[0] : 99.f);
    add(b, o0, o1, hb + o2, cut ? cut[1] : 99.f);
    add(c, hc + o0, o1, o2, cut ? cut[2] : 99.f);
}

// (open: a bit per edge ab, bc, cd, da without a crease)
void OrigamiWorld::quad(Mesh& o, const Pt& a, const Pt& b, const Pt& c, const Pt& d, float mat, float layers, int open) const {
    tri(o, a, b, c, mat, layers, (open & 3) | 4);
    tri(o, a, c, d, mat, layers, 1 | ((open & 4) >> 1) | ((open & 8) >> 1));
}

void OrigamiWorld::flat(Mesh& o, float x0, float y0, float x1, float y1, float z, const vec3& col, float mat) const {
    const float k = 1.f - z / eye_.z;
    auto P = [&](float x, float y) { return Pt{vec3(eye_.x + (x - eye_.x) * k, eye_.y + (y - eye_.y) * k, z), col}; };
    quad(o, P(x0, y0), P(x1, y0), P(x1, y1), P(x0, y1), mat, 3.f, 15);
}

// =====================================================================================================
// The landscape
// =====================================================================================================

// A mountain: one sheet gathered at its peak, every other pleat pressed in; it comes up as a closed fold, then opens.
void OrigamiWorld::mountain(const Mountain& m, float g, float open) {
    if (g <= 0.001f) return;
    const VariantDef& D = VARIANTS[variant_];
    const vec3 peak = lin(D.peak), foot = lin(D.foot);
    const int R = m.z < -25.f ? 5 : 7;
    const float rise = ease(0.f, 0.75f, g), wide = ease(0.05f, 1.f, g) * open;
    const float spread = lerpf(0.10f, 1.f, wide), H = m.h * rise * lerpf(0.8f, 1.f, open), press = lerpf(0.35f, 0.80f, wide);
    auto P = [&](int i, int r) {
        const float t = (float)r / R, a = TAU * i / (2 * m.n) + 0.3f * m.seed;
        const float shape = 1.f + 0.16f * std::sin(a * 2.f + m.seed * 3.f) + 0.09f * std::sin(a * 5.f + m.seed);
        const bool in = (i & 1) == 0;
        const float rad = m.r * (0.055f + std::pow(t, 1.38f)) * shape * (in ? press - 0.05f * (r & 1) : 1.02f) * spread;
        const float y = GROUND - 0.5f + H * (1.f - t) * (in ? 0.97f : 1.f);
        Pt q;
        q.p = vec3(m.x * lerpf(0.45f, 1.f, ease(0.f, 0.7f, open)) + rad * std::cos(a), y, m.z + rad * std::sin(a));
        q.c = mixs(peak, foot, ease(0.12f, 0.98f, t));
        q.ao = (in ? 0.52f : 1.f) * lerpf(1.f, 0.72f, t);
        return q;
    };
    for (int i = 0; i < 2 * m.n; i++) {
        const float am = TAU * (i + 0.5f) / (2 * m.n) + 0.3f * m.seed;
        if (std::sin(am) < -0.35f) continue; // the far side
        for (int r = 0; r < R; r++) quad(land_, P(i, r), P(i + 1, r), P(i + 1, r + 1), P(i, r + 1), WORLD, 1.f, 1 | 4);
    }
}

// A range: one long sheet pleated across its ridge, seen from the front.
void OrigamiWorld::range(const Range& r, float g, float open) {
    if (g <= 0.001f) return;
    const VariantDef& D = VARIANTS[variant_];
    const vec3 peak = lin(D.peak), foot = lin(D.foot);
    const float rise = ease(0.f, 1.f, g);
    const int R = 3;
    auto P = [&](int i, int k) {
        const float u = (float)i / r.n - 1.f, x = u * r.w * lerpf(0.2f, 1.f, open), t = (float)k / R;
        const float crest = 0.45f + 0.25f * std::sin(u * 9.f + r.seed * 2.f) + 0.2f * std::sin(u * 17.f + r.seed * 5.f) + 0.12f * std::sin(u * 41.f + r.seed);
        const bool in = (i & 1) == 0;
        Pt q;
        q.p = vec3(x + (x > 0.f ? 1.f : -1.f) * t * 1.2f, GROUND - 0.5f + r.h * rise * std::max(0.12f, crest) * (in ? 0.74f : 1.f) * (1.f - t), r.z + t * 7.f * (1.f - 0.4f * t) + (in ? -3.2f : 0.f));
        q.c = mixs(peak, foot, ease(0.f, 1.1f, t));
        q.ao = in ? 0.45f : 1.f;
        return q;
    };
    for (int i = 0; i < 2 * r.n; i++)
        for (int k = 0; k < R; k++) quad(land_, P(i, k), P(i + 1, k), P(i + 1, k + 1), P(i, k + 1), WORLD, 1.f, 1 | 4);
}

// A pine: three pleated cones on one another.
void OrigamiWorld::pine(const vec3& foot, float h, float g, int seed) {
    if (g <= 0.01f) return;
    const VariantDef& D = VARIANTS[variant_];
    const vec3 dark = mixs(lin(D.foot), lin(D.water), 0.4f) * 0.55f, tip = mixs(lin(D.foot), lin(D.peak), 0.25f);
    const float s = ease(0.f, 1.f, g);
    const int N = 7;
    for (int k = 0; k < 3; k++) {
        const float y0 = foot.y + h * s * (0.05f + 0.27f * k), y1 = foot.y + h * s * (0.52f + 0.24f * k);
        const float r = h * (0.25f - 0.06f * k) * (0.4f + 0.6f * s);
        auto P = [&](int i) {
            const float a = TAU * i / (2 * N) + seed + k * 0.4f, rr = r * (i & 1 ? 1.f : 0.6f);
            return Pt{vec3(foot.x + rr * std::cos(a), y0 + (i & 1 ? 0.f : 0.06f * h), foot.z + rr * std::sin(a)), dark, i & 1 ? 0.9f : 0.5f};
        };
        const Pt top{vec3(foot.x, y1, foot.z), tip, 1.f};
        for (int i = 0; i < 2 * N; i++) {
            if (std::sin(TAU * (i + 0.5f) / (2 * N) + seed + k * 0.4f) < -0.3f) continue;
            tri(land_, top, P(i), P(i + 1), WORLD, 1.5f, 2);
        }
    }
}

void OrigamiWorld::buildLand(float lines, float open) {
    land_.clear();
    const VariantDef& D = VARIANTS[variant_];
    // the sky, one tall pleated sheet
    {
        const vec3 high = lin(D.skyTop), low = lin(D.skyLow);
        const int N = 22;
        const float high_ = std::max(60.f, fromScreen(vec2{0.f, viewC_.y + viewH_.y + 1.f}, FAR_SKY).y);
        const float w = 6.5f * lerpf(0.25f, 1.f, open), in = lerpf(5.f, 0.9f, open);
        auto P = [&](int i, int k) {
            const float y = lerpf(-20.f, high_, k / 6.f);
            return Pt{vec3(i * w, y, FAR_SKY + (i & 1 ? in : 0.f)), mixs(low, high, ease(-6.f, 46.f, y)), i & 1 ? 1.f : 0.8f};
        };
        for (int i = -N; i < N; i++)
            for (int k = 0; k < 6; k++) quad(land_, P(i, k), P(i + 1, k), P(i + 1, k + 1), P(i, k + 1), NEAR, 1.f, 1 | 4);
    }
    for (const Range& r : RANGES) range(r, saturate((lines - r.from) / (r.to - r.from)), open);
    for (const Mountain& m : MOUNTAINS) mountain(m, saturate((lines - m.from) / (m.to - m.from)), open);
    // pines on both shores
    Rng r(4242);
    for (int i = 0; i < 34; i++) {
        const float side = i & 1 ? 1.f : -1.f;
        const float z = r.range(-17.f, -1.5f), x = side * (r.range(11.8f, 20.5f) + 0.25f * -z), h = r.range(2.1f, 3.7f);
        const float at = 12.f + i * 1.05f;
        pine(vec3(x, GROUND - 0.1f, z), h, saturate((lines - at) / 3.f) * open, i);
    }
}

// The water: a sheet folded into rows of pointed waves, dyed deep in its valleys, a swell running through it.
void OrigamiWorld::buildWater(float open) {
    const VariantDef& D = VARIANTS[variant_];
    const vec3 deep = lin(D.water), pale = mixs(deep, lin(D.haze), 0.62f);
    const int NX = 17, NZ = 40;
    // (from just under the screen's lower edge)
    const float near_ = std::max(6.f, EYE - (eye_.y - GROUND) * EYE / (eye_.y - viewC_.y + viewH_.y) + 3.f);
    auto P = [&](int i, int j) {
        const float z = near_ - 0.80f * j * (1.f + j * 0.034f), k = (EYE - z) / EYE;
        const float x = eye_.x + (i + 0.5f * ((j >> 1) & 1)) * 1.50f * k * lerpf(0.3f, 1.f, ease(0.f, 0.6f, open)) * (viewH_.x > 22.f ? viewH_.x / 22.f : 1.f);
        const float swell = std::sin(x * 0.16f + z * 0.22f - TAU * swayT_ * 0.25f) * (0.10f + 0.34f * wave_);
        const bool up = j & 1, crest = up && (i & 1);
        const float far = saturate((8.f - z) / 60.f);
        const float h = (up ? (crest ? 1.30f : 0.62f) : 0.f) * (0.65f + 0.5f * k);
        return Pt{vec3(x, GROUND + h + swell, z + (up ? 0.f : 0.25f)), mixs(lerp(deep, pale, far * 0.8f), pale, crest ? 0.85f : up ? 0.35f : 0.f), crest ? 1.f : up ? 0.85f : 0.42f};
    };
    for (int j = 0; j < NZ; j++)
        for (int i = -NX; i < NX; i++) quad(world_, P(i, j), P(i + 1, j), P(i + 1, j + 1), P(i, j + 1), WORLD, 1.f);
}

// The sun's place on screen: it climbs with the lines.
vec2 OrigamiWorld::sunAt() const { return {viewC_.x - std::min(15.6f, viewH_.x - 3.f) * lerpf(0.4f, 1.f, open_), 1.6f + 3.6f * ease(0.f, 50.f, grown_)}; }

// The sun: a rosette of pleats in two tiers, a fan that opens.
void OrigamiWorld::buildSun(float open) {
    const VariantDef& D = VARIANTS[variant_];
    const vec2 at = sunAt();
    const float o = saturate(sun_) * open;
    const int N = 30;
    for (int tier = 0; tier < 2; tier++) {
        const float z = FAR_SKY + 5.5f + tier * 2.f;
        const float R0 = tier ? 0.25f : 1.2f, R1 = tier ? lerpf(1.5f, 2.9f, o) : lerpf(1.6f, 5.2f, o);
        const vec3 c0 = lin(tier ? D.sunIn : D.sunOut), c1 = tier ? c0 : mixs(lin(D.sunOut), lin(D.sunIn), 0.35f);
        const float depth = (tier ? 1.6f : 3.2f) * lerpf(1.4f, 0.8f, o);
        auto P = [&](int i, float r, bool rim) {
            const float a = TAU * i / (2 * N) + (tier ? -0.05f : 0.03f) * time_;
            const bool in = (i & 1) == 0;
            const vec3 q = fromScreen(vec2{at.x + r * std::cos(a), at.y + r * std::sin(a)}, z);
            return Pt{q + vec3(0, 0, in ? -depth * (rim ? 1.f : 0.3f) : 0.f), rim ? c1 : c0, in ? 0.8f : 1.f};
        };
        for (int i = 0; i < 2 * N; i++) quad(world_, P(i, R0, false), P(i + 1, R0, false), P(i + 1, R1, true), P(i, R1, true), NEAR, 1.f);
    }
}

// The clouds: half fans side by side, drifting across the sky; they fold shut before the HUD's columns and open again
// past them.
void OrigamiWorld::buildClouds(float open) {
    const VariantDef& D = VARIANTS[variant_];
    struct Cloud { float x, y, z, r, speed; };
    const Cloud CLOUDS[] = {{17.2f, 5.2f, -75.4f, 2.5f, 0.10f}, {-9.5f, 7.6f, -75.f, 1.7f, 0.07f}, {12.4f, 0.6f, -74.6f, 1.6f, 0.13f}, {-20.5f, -1.8f, -74.4f, 2.0f, 0.12f},
                            {4.f, 3.4f, -75.2f, 2.2f, 0.09f}, {21.5f, 1.9f, -74.8f, 1.9f, 0.08f}, {-16.f, 8.8f, -75.4f, 2.0f, 0.06f}};
    const vec3 pale = D.dark > 0.5f ? mixs(lin(D.skyLow), lin(D.peak), 0.24f) : mixs(lin(D.core), lin(D.skyLow), 0.3f);
    const vec3 deep = mixs(pale, lin(D.dark > 0.5f ? D.skyTop : D.haze), 0.5f);
    const float span = viewH_.x + 5.f;
    for (const Cloud& c : CLOUDS) {
        const float x0 = std::fmod(c.x + c.speed * time_ + span, 2.f * span), x = viewC_.x + (x0 < 0.f ? x0 + 2.f * span : x0) - span;
        const float out = (bare_ ? 1.f : ease(0.f, 1.f, (std::fabs(x - viewC_.x) - 11.4f) / (1.7f * c.r))) * ease(0.35f, 1.f, open);
        if (out < 0.01f) continue;
        const float FX[3] = {-1.05f, 0.f, 1.15f}, FR[3] = {0.66f, 1.f, 0.58f};
        for (int k = 0; k < 3; k++) {
            const int N = k == 1 ? 11 : 8;
            const float R = c.r * FR[k] * lerpf(0.5f, 1.f, out), z = c.z + (k == 1 ? 0.f : 0.7f);
            auto P = [&](int i, float r, bool rim) {
                const float a = PI * (0.5f + (i / (2.f * N) - 0.5f) * out);
                const bool in = i & 1;
                const vec3 q = fromScreen(vec2{x + c.r * FX[k] * out + r * std::cos(a), c.y + r * std::sin(a) * 0.92f}, z);
                return Pt{q - vec3(0, 0, in ? (rim ? 1.3f : 0.2f) : 0.f), rim ? pale : deep, in ? 0.75f : 1.f};
            };
            for (int i = 0; i < 2 * N; i++) quad(world_, P(i, R * 0.06f, false), P(i + 1, R * 0.06f, false), P(i + 1, R, true), P(i, R, true), NEAR, 1.4f);
        }
    }
}

// =====================================================================================================
// The board
// =====================================================================================================

vec3 OrigamiWorld::paper(int i) const {
    const VariantDef& D = VARIANTS[variant_];
    return lin(i >= 0 && i < 7 ? D.piece[i] : D.accent);
}

// The well: a deep tray, its lip folded over.
void OrigamiWorld::buildWell() {
    const VariantDef& D = VARIANTS[variant_];
    const vec3 well = lin(D.well), lip = lin(D.lip);
    const float top = viewC_.y + viewH_.y + 1.f;
    flat(board_, -5.f, -10.f, 5.f, top, FLOOR, well, WELL);
    const vec3 grid = lerp(well, vec3(1.f), D.dark > 0.5f ? 0.03f : 0.035f);
    for (int i = 1; i < 10; i++) flat(board_, i - 5.f - 0.013f, -10.f, i - 5.f + 0.013f, top, FLOOR + 0.01f, grid, LINE);
    for (int i = 1; i - 10.f < top; i++) flat(board_, -5.f, i - 10.f - 0.013f, 5.f, i - 10.f + 0.013f, FLOOR + 0.01f, grid, LINE);
    const float w = 0.13f, z = 0.3f;
    auto lipAt = [&](int k, float x, float y) { // 0 the inner edge, 1 the fold, 2 the outer edge
        const float d = w * k;
        return Pt{vec3(x > 0.f ? 5.02f + d : -5.02f - d, y > 0.f ? top : -10.02f - d, k == 1 ? z : k ? -0.5f : -0.6f), lip, k == 1 ? 1.f : 0.8f};
    };
    const float X[4] = {-1, -1, 1, 1}, Y[4] = {1, -1, -1, 1};
    for (int s = 0; s < 3; s++)
        for (int k = 0; k < 2; k++) quad(board_, lipAt(k, X[s], Y[s]), lipAt(k, X[s + 1], Y[s + 1]), lipAt(k + 1, X[s + 1], Y[s + 1]), lipAt(k + 1, X[s], Y[s]), WELL, 2.f);
}

// A cell of a piece. A piece is one sheet folded on its straight skeleton: ridges through its cells' middles, mitred at
// the ends and the turns, valleys in the inner corners, its edges folded down.
void OrigamiWorld::cell(float x, float y, float z, float sc, int m, bool square, const vec3& own, const vec3& to, float turned) {
    const float up = 0.55f * sc;
    vec3 col = own;
    const int nb[4] = {(m >> 1) & 1, (m >> 3) & 1, m & 1, (m >> 2) & 1}; // right, up, left, down
    const float dx[4] = {1, 0, -1, 0}, dy[4] = {0, 1, 0, -1};
    Pt C{vec3(x, y, z + up * 0.5f), col};
    const vec3 down(0, 0, -0.3f * sc);
    for (int i = 0; i < 4; i++) {
        Pt mid{vec3(x + dx[i] * 0.5f * sc, y + dy[i] * 0.5f * sc, z + (nb[i] ? up * 0.5f : 0.f)), col};
        for (int s = -1; s <= 1; s += 2) {
            const int j = (i + s + 4) % 4;
            if (turned > 0.f) { // the drop: its eight facets turn over one after the other, round the cell
                const float k = saturate(turned * 11.f - ((4 - i) % 4 * 2 + (s < 0 ? 1 : 0)));
                C.c = mid.c = col = lerp(own, to, k);
            }
            const bool centre = square && nb[i] && nb[j];
            const Pt cor{vec3(x + (dx[i] + dx[j]) * 0.5f * sc, y + (dy[i] + dy[j]) * 0.5f * sc, z + (centre ? up : 0.f)), col};
            const bool side = nb[i] && !nb[j]; // (along the ridge: the edge is on its other side)
            const float cut[3] = {nb[i] && nb[j] ? 99.f : 0.5f * sc, side ? 0.5f * sc : nb[i] ? 99.f : 0.f, nb[i] && nb[j] ? 99.f : 0.f};
            const bool ridge = nb[i] && !nb[j] && !centre, turn = nb[i] == nb[j] && !centre;
            tri(board_, C, mid, cor, PIECE, 2.f, (ridge ? 0 : 1) | 2 | (turn ? 0 : 4), cut);
            if (!nb[i]) {
                const Pt a{mid.p + down, col, 0.6f}, b{cor.p + down, col, 0.6f};
                quad(board_, mid, cor, b, a, PIECE, 2.f, 15);
            }
        }
    }
}

void OrigamiWorld::pieceCell(float x, float y, float z, float sc, int m, int type, bool square, float drop, const std::function<vec3(const vec3&)>& tone) {
    if (drop <= 0.f || drop >= 1.f) cell(x, y, z, sc, m, square, tone(paper(type, drop)));
    else cell(x, y, z, sc, m, square, tone(paper(type)), tone(paper(type, 1.f)), drop);
}

namespace {
bool isSquare(const int (*c)[2]) {
    int x0 = 99, x1 = -99, y0 = 99, y1 = -99;
    for (int i = 0; i < 4; i++) {
        x0 = std::min(x0, c[i][0]); x1 = std::max(x1, c[i][0]);
        y0 = std::min(y0, c[i][1]); y1 = std::max(y1, c[i][1]);
    }
    return x1 - x0 == 1 && y1 - y0 == 1;
}
int maskIn(const int (*c)[2], int x, int y) {
    int m = 0;
    for (int i = 0; i < 4; i++) {
        const int ax = c[i][0] - x, ay = c[i][1] - y;
        m |= ay == 0 && ax == -1 ? 1 : ay == 0 && ax == 1 ? 2 : ax == 0 && ay == 1 ? 4 : ax == 0 && ay == -1 ? 8 : 0;
    }
    return m;
}
} // namespace

void OrigamiWorld::buildBoard(const Game& g) {
    const VariantDef& D = VARIANTS[variant_];
    constexpr float REST = -0.26f;
    // the ghost: a dashed valley fold on the well's bottom, the paper's color behind it
    if (g.hasPiece() && !g.over()) {
        Piece gp = g.piece();
        gp.y = g.ghostY();
        if (gp.y > g.piece().y) {
            int c[4][2];
            g.pieceCells(gp, c);
            const vec3 col = paper(gp.type, dropLoose()), well = lin(D.well);
            const vec3 line = mixs(col, vec3(1.f), 0.45f), fill = lerp(well, col, 0.13f);
            for (auto& q : c) {
                if (q[1] < 0) continue;
                const vec3 w = layout::cellPos((float)q[0], (float)q[1]);
                flat(board_, w.x - 0.5f, w.y - 0.5f, w.x + 0.5f, w.y + 0.5f, FLOOR + 0.02f, fill, LINE);
                const int m = maskIn(c, q[0], q[1]);
                for (int s = 0; s < 4; s++) {
                    if ((m >> s) & 1) continue;
                    for (int k = 0; k < 3; k++) {
                        const float a = -0.5f + k / 3.f + 0.06f, b = a + 0.21f, e = 0.47f, t = 0.028f;
                        const float x0 = s == 0 ? -e : s == 1 ? e - t : a, x1 = s == 0 ? -e + t : s == 1 ? e : b;
                        const float y0 = s == 2 ? -e : s == 3 ? e - t : a, y1 = s == 2 ? -e + t : s == 3 ? e : b;
                        flat(board_, w.x + x0, w.y + y0, w.x + x1, w.y + y1, FLOOR + 0.03f, line, LINE);
                    }
                }
            }
        }
    }
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            auto same = [&](int a, int b) {
                return a >= 0 && a < Game::W && b >= 0 && b < Game::H && std::fabs(g.rowOffset(b) - off) < 0.02f && g.samePiece(x, y, a, b);
            };
            const vec3 p = layout::cellPos((float)x, y - off);
            const int m = (same(x - 1, y) ? 1 : 0) | (same(x + 1, y) ? 2 : 0) | (same(x, y + 1) ? 4 : 0) | (same(x, y - 1) ? 8 : 0);
            pieceCell(p.x, p.y, REST, 1.f, m, c.type, c.type == O, dropAt(x, y), [&](const vec3& q) { return layout::over(q, p.y); });
        }
    // game over: the cells fold away toward their lower edge, the paper's back turning up
    for (const Folding& u : folding_) {
        const float k = saturate((u.t - u.delay) / 0.42f);
        if (k >= 1.f) continue;
        const size_t at = board_.size();
        cell(u.x, u.y, REST, 1.f, u.mask, u.square, mixs(layout::over(paper(u.type, u.drop), u.y), lin(D.core), 0.7f * ease(0.2f, 1.f, k)));
        const float a = 0.5f * PI * ease(0.f, 1.f, k), ca = std::cos(a), sa = std::sin(a), y0 = u.y - 0.5f, z0 = REST - 0.3f;
        for (size_t i = at; i < board_.size(); i++) {
            Vtx& v = board_[i];
            const float dy = v.p.y - y0, dz = v.p.z - z0, ny = v.n.y, nz = v.n.z;
            v.p.y = y0 + dy * ca - dz * sa * 0.3f;
            v.p.z = z0 + dy * sa * 0.6f + dz * ca;
            v.n.y = ny * ca - nz * sa;
            v.n.z = ny * sa + nz * ca;
        }
    }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int c[4][2];
        g.pieceCells(p, c);
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (auto& q : c) {
            if (q[1] < 0) continue;
            const vec3 w = layout::cellPos(q[0] + dx, q[1] + dy);
            pieceCell(w.x, w.y, lerpf(-0.02f, REST, g.lockProgress() * 0.5f), 1.f, maskIn(c, q[0], q[1]), p.type, p.type == O, dropLoose(), [](const vec3& q) { return q; });
        }
    }
    auto preview = [&](int type, const vec3& at, float sc, float a) {
        if (type < 0) return;
        const Piece p{type, 0, 0, 0};
        int c[4][2];
        g.pieceCells(p, c);
        float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (auto& q : c) {
            x0 = std::min(x0, (float)q[0]); x1 = std::max(x1, (float)q[0]);
            y0 = std::min(y0, (float)q[1]); y1 = std::max(y1, (float)q[1]);
        }
        for (auto& q : c)
            pieceCell(at.x + (q[0] - (x0 + x1) * 0.5f) * sc, at.y - (q[1] - (y0 + y1) * 0.5f) * sc, 0.f, sc, maskIn(c, q[0], q[1]), type, isSquare(c), dropLoose(),
                      [&](const vec3& q) { return a < 1.f ? mixs(lin(D.haze), q, a) : q; });
    };
    preview(g.holdType(), layout::HOLD_CENTER, layout::previewScale(0), g.holdUsed() ? 0.45f : 1.f);
    for (int i = 0; i < 3; i++) preview(g.next(i), layout::nextCenter(i), layout::previewScale(i), 1.f);
}

// =====================================================================================================
// The cranes
// =====================================================================================================

// The threads and the places on them, in the order they fill: from the top of each thread down, the front ones first.
void OrigamiWorld::planSlots() {
    slots_.clear();
    strands_.clear();
    const float top = viewC_.y + viewH_.y, bottom = viewC_.y - viewH_.y, right = viewH_.x - 1.75f;
    struct Cand { Slot s; float key; };
    std::vector<Cand> cand;
    Rng r(0x0C4A);
    auto strand = [&](float x, float z, float scale, float step, float from, float to, float key) {
        strands_.push_back({viewC_.x + x, z, 99.f, to});
        int k = 0;
        for (float y = from; y >= to; y -= step, k++)
            cand.push_back({{vec2{viewC_.x + x, y + r.range(-0.15f, 0.15f)}, z, scale, (int)strands_.size() - 1, false}, key + k + r.range(0.f, 0.3f)});
    };
    const float room = right - 11.9f;
    if (room > 0.8f) {
        // near ones either side of the great peaks, a few farther off, and the small ones of the distance, in the open
        // sky (never before the sun: it keeps the left side's middle to itself)
        const float edge = right, in = 12.75f, w = edge - in;
        const bool wide = w > 5.f;
        for (int s = -1; s <= 1; s += 2) {
            const bool left = s < 0;
            const float up = left ? 4.4f : 2.4f;
            strand(s * (wide ? edge : 11.9f + room * 0.6f), 4.6f, 1.25f, 3.3f, top - up, -4.4f, left ? 0.f : 0.15f);
            if (wide) strand(s * in, 3.2f, 1.18f, 3.3f, top - (left ? 2.2f : 3.6f), left ? 7.f : -1.f, left ? 0.4f : 0.5f);
            if (wide && !left) strand(s * lerpf(in, edge, 0.62f), -8.f, 0.72f, 2.5f, top - 1.9f, 4.2f, 1.6f);
        }
        const float sun = std::min(15.6f, viewH_.x - 3.f);
        for (float x = 12.3f; x < viewH_.x - 0.9f; x += 1.62f) {
            const int k = (int)std::lround((x - 12.3f) / 1.62f);
            strand(x, -46.f, 0.40f, 1.75f, top - 1.5f - 0.9f * (k % 3) * 0.7f, 0.2f, 2.6f + 0.35f * ((k * 2) % 5));
            if (std::fabs(x - sun) > 5.0f) strand(-x, -46.f, 0.40f, 1.75f, top - 4.6f - 0.6f * (k % 2), -1.5f, 2.9f + 0.3f * (k % 3));
        }
    } else {
        // a narrow screen: over and under the board, behind the threads of nothing
        for (float y = bottom + 1.6f; y < -11.8f; y += 2.6f)
            for (float x = -viewH_.x + 1.6f; x < viewH_.x - 1.4f; x += 3.f) cand.push_back({{vec2{x, y}, EYE - 0.8f * (eye_.y - GROUND) * EYE / (eye_.y - y), 0.95f, -1, false}, -y + r.range(0.f, 3.f)});
    }
    std::sort(cand.begin(), cand.end(), [](const Cand& a, const Cand& b) { return a.key < b.key; });
    for (const Cand& c : cand) slots_.push_back(c.s);
}

int OrigamiWorld::takeSlot(float side) {
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 0; i < slots_.size(); i++)
            if (!slots_[i].used && (pass || (slots_[i].at.x < viewC_.x) == (side < 0.f))) { slots_[i].used = true; return (int)i; }
    // every thread full: the oldest one settled flies off and leaves its place
    for (Crane& c : cranes_)
        if (!c.leaving && c.slot >= 0 && c.age > HOME) {
            const int s = c.slot;
            c.leaving = true;
            c.slot = -1;
            return s;
        }
    return -1;
}

void OrigamiWorld::addCrane(float rowY, const int* strip, int color, bool quad, float drop) {
    // the rows leave by one wall, then the other
    float side = -lastSide_;
    const int s = takeSlot(side);
    lastSide_ = side;
    Crane c;
    c.slot = s;
    c.color = color;
    c.quad = quad;
    c.drop = drop;
    std::copy(strip, strip + 10, c.strip);
    c.rowY = rowY;
    c.side = side;
    const bool wide = viewH_.x > 15.f;
    const vec2 SPOTS[3] = {{wide ? std::min(15.2f, viewH_.x - 2.2f) : 8.8f, wide ? -6.6f : -8.6f}, {wide ? std::min(19.3f, viewH_.x - 1.8f) : 8.8f, wide ? -5.2f : -11.f}, {13.4f, -2.2f}};
    int si = 0;
    for (; si < 2; si++) {
        bool used = false;
        for (const Crane& o : cranes_)
            if (!o.leaving && o.age < FOLDS[6] && o.side == side && std::fabs(std::fabs(o.spot.x) - SPOTS[si].x) < 0.1f) used = true;
        if (!used) break;
    }
    c.spot = vec2{viewC_.x + side * SPOTS[si].x, SPOTS[si].y};
    if (viewH_.y > 15.f) c.spot = vec2{viewC_.x + side * (viewH_.x - 3.f - 3.f * si), -13.2f}; // (a tall screen: under the board)
    c.at = c.spot;
    c.phase = rng_.uniform();
    c.turn = rng_.range(-1.f, 1.f);
    cranes_.push_back(c);
}

void OrigamiWorld::flockAway() {
    for (Crane& c : cranes_) {
        if (c.leaving) continue;
        c.leaving = true;
        c.leaveT = -rng_.range(0.f, 1.2f);
        c.slot = -1;
    }
    for (Slot& s : slots_) s.used = false;
}

// How far a thread is carried aside at height y.
vec2 OrigamiWorld::sway(int strand, float y) const {
    if (strand < 0) return {0.12f * std::sin(time_ * 0.7f + y), 0.12f * std::sin(time_ * 0.9f + y * 2.f)};
    const float l = std::max(0.f, viewC_.y + viewH_.y + 1.f - y), p = strand * 1.7f;
    const float breeze = 0.008f + 0.007f * ease(0.2f, 1.f, lv_), dance = 0.020f * wave_;
    return {l * (breeze * std::sin(time_ * 0.55f + p + y * 0.05f) + dance * std::sin(TAU * swayT_ * 0.25f + p * 0.4f + y * 0.10f)), 0.f};
}

void OrigamiWorld::updateCranes(const MusicState& m, float dt, float wdt, bool paused) {
    // every two beats: the wing beats
    bool tick = false;
    if (!paused) {
        if (m.hasSong) {
            const double hb = std::floor(m.beat * 0.5 + 1e-4);
            if (lastHalf_ < 0.0 || hb < lastHalf_ - 8.0) lastHalf_ = hb;
            if (hb > lastHalf_) { lastHalf_ = hb; tick = true; }
        } else {
            beatClock_ += wdt;
            if (beatClock_ > 1.f) { beatClock_ = 0.f; tick = true; }
        }
    }
    if (tick) {
        for (Crane& c : cranes_) {
            if (c.slot < 0 || c.age < HOME || c.wing < WING) continue;
            const Slot& s = slots_[c.slot];
            const float down = (viewC_.y + viewH_.y - s.at.y) * 0.035f + std::max(0, s.strand % 6) * 0.04f;
            if (wave_ > 0.5f) c.wing = -down;                                                 // a wave down every string
            else if (rng_.chance(lv_ > 0.5f ? 0.16f : 0.03f)) c.wing = -rng_.range(0.f, 0.4f); // here and there
        }
    }
    for (Crane& c : cranes_) {
        const vec2 was = c.at;
        if (c.age < HOME) c.drop = thrownAt(c.drop); // (on its thread, it keeps the paper it came in)
        c.age += c.age < FOLDS[6] ? (paused ? 0.f : c.age < SLIDE ? dt * clearPace_ : dt) : wdt;
        c.wing += wdt;
        float yawTo = c.yaw, rollTo = 0.f;
        if (c.leaving) {
            c.leaveT += wdt;
            const float s = c.at.x < viewC_.x ? -1.f : 1.f;
            if (c.leaveT > 0.f) {
                c.vel = vec2{c.vel.x + s * 1.1f * wdt, std::min(5.f, c.vel.y + 3.2f * wdt)};
                c.at = vec2{c.at.x + c.vel.x * wdt, c.at.y + c.vel.y * wdt};
            }
            yawTo = s > 0.f ? 0.1f : PI - 0.1f;
            rollTo = 0.35f * s;
            c.fly = std::min(1.f, c.fly + wdt / 0.5f);
        } else if (c.age < FOLDS[6]) {
            c.at = c.spot;
            c.yaw = yawTo = c.side > 0.f ? PI + 0.42f : -0.42f; // (used once it is a crane: toward the well)
            c.z = foldZ_;
            c.scale = FOLD_SCALE;
        } else if (c.slot < 0) {
            c.leaving = true; // (a screen with no room for it: it flies off)
        } else {
            const Slot& s = slots_[c.slot];
            const vec2 sw = sway(s.strand, s.at.y);
            const vec2 home{s.at.x + sw.x, s.at.y + sw.y};
            const float hs = s.at.x < viewC_.x ? -1.f : 1.f;
            const float rest = (hs > 0.f ? PI : 0.f) + hs * 0.42f + 0.30f * std::sin(time_ * 0.31f + c.phase * TAU) + 0.2f * c.turn;
            if (c.age < HOME) {
                const float t = saturate((c.age - FOLDS[6]) / (HOME - FOLDS[6]));
                const bool other = (s.at.x < viewC_.x) != (c.spot.x < viewC_.x);
                const float e = ease(0.f, 1.f, t);
                // out over the water, then up to its thread (to the other side: behind the well)
                const vec2 mid{other ? viewC_.x : c.spot.x + (viewH_.x > 15.f ? 0.8f * c.side : 0.f), other ? c.spot.y - 1.f : 0.5f * (c.spot.y + s.at.y) - 0.5f};
                const float a = (1.f - e) * (1.f - e), b = 2.f * e * (1.f - e), d = e * e;
                c.at = vec2{a * c.spot.x + b * mid.x + d * home.x, a * c.spot.y + b * mid.y + d * home.y};
                c.z = lerpf(foldZ_, s.z, e);
                c.scale = lerpf(FOLD_SCALE, s.scale * (c.quad ? 1.35f : 1.f), e);
                rollTo = 0.3f * std::sin(PI * t) * (std::cos(c.yaw) > 0.f ? 1.f : -1.f);
                yawTo = rest;
                c.fly = 1.f - ease(0.85f, 1.f, t);
            } else {
                // on its thread
                c.fly = std::max(0.f, c.fly - wdt / 2.2f);
                c.at = home;
                c.z = s.z;
                c.scale = s.scale * (c.quad ? 1.35f : 1.f);
                yawTo = rest;
            }
        }
        if (c.age >= FOLDS[6]) {
            float d = std::fmod(yawTo - c.yaw, TAU);
            if (d > PI) d -= TAU;
            if (d < -PI) d += TAU;
            const float k = 1.f - std::exp(-2.6f * wdt);
            c.yaw += d * k;
            c.roll += (rollTo - c.roll) * k;
            c.pitch += (0.30f - c.pitch) * k;
        }
        if (wdt > 0.f && !c.leaving) c.vel = vec2{(c.at.x - was.x) / wdt, (c.at.y - was.y) / wdt};
        c.vel.x = clampf(c.vel.x, -4.f, 4.f);
        c.vel.y = clampf(c.vel.y, -2.f, 4.f);
    }
    cranes_.erase(std::remove_if(cranes_.begin(), cranes_.end(), [&](const Crane& c) { return c.leaving && (c.leaveT > 8.f || c.at.y > viewC_.y + viewH_.y + 3.f); }), cranes_.end());
}

void OrigamiWorld::drawCrane(Mesh& o, vec2 at, float z, float scale, const Rot& R, const paper_crane::Pose& k, const vec3& front, const vec3& back) {
    const vec3 c = fromScreen(at, z);
    const float s = scale * (1.f - z / eye_.z);
    facets_.clear();
    paper_crane::build(k, facets_);
    for (const paper_crane::Facet& f : facets_) {
        Pt p[3];
        for (int i = 0; i < 3; i++) p[i] = Pt{c + (R * f.p[i]) * s, vec3(), 1.22f};
        vec3 col = front;
        if (!f.solid) {
            // which side of the paper: the way round its corners go on the open square
            const float side = (f.uv[1].x - f.uv[0].x) * (f.uv[2].y - f.uv[0].y) - (f.uv[1].y - f.uv[0].y) * (f.uv[2].x - f.uv[0].x);
            const vec3 n = cross(p[1].p - p[0].p, p[2].p - p[0].p);
            if (dot(n, eye_ - p[0].p) * side > 0.f) col = back;
        }
        for (Pt& q : p) q.c = col;
        const float cut[3] = {f.cut[0] * s, f.cut[1] * s, f.cut[2] * s};
        const size_t first = o.size();
        tri(o, p[0], p[1], p[2], NEAR, f.layers, 0, cut);
        for (size_t i = first; i < o.size(); i++) o[i].uv = {f.uv[i - first].x * s + z * 3.1f, f.uv[i - first].y * s + z};
    }
}

// The row on its way: a strip of ten cells sliding out under the well's lip, pleating a cell at a time, the packet carried
// off over the water, opened in one pull into a square of the same area.
void OrigamiWorld::buildStrip(const Crane& c) {
    const float t = c.age;
    const vec3 target = paper(c.color, c.drop);
    if (t < CARRIED) {
        const float s = 10.f * ease(0.f, SLIDE, t), press = ease(SLIDE * 0.7f, SLIDE + 0.25f, t);
        float th[10], total = 0.f;
        for (int k = 0; k < 10; k++) { // 0: the cell nearest the wall it leaves by
            th[k] = 1.45f * std::max(ease(0.4f, 2.2f, s - (k + 0.5f)), press);
            total += std::cos(th[k]);
        }
        const float g = ease(SLIDE * 0.9f, CARRIED, t);
        const vec2 from{viewC_.x + c.side * (5.6f + total * 0.5f), c.rowY}, mid{viewC_.x + c.side * 8.4f, std::min(c.rowY, -9.4f)};
        const float a = (1.f - g) * (1.f - g), b = 2.f * g * (1.f - g), d = g * g;
        const vec2 cen{a * from.x + b * mid.x + d * c.spot.x, a * from.y + b * mid.y + d * c.spot.y};
        const bool inside = t < SLIDE;
        Mesh& o = inside ? board_ : world_;
        const float hue = ease(SLIDE, CARRIED, t);
        const Rot R = rotation(-c.side * 0.7f * g, 0.35f * g, 0.f);
        float x = -total * 0.5f;
        for (int k = 9; k >= 0; k--) {
            const int col = c.side > 0.f ? 9 - k : k;
            const float w = std::cos(th[k]), h = std::sin(th[k]);
            const bool up = k & 1;
            auto P = [&](float lx, float y, float z) {
                Pt q;
                q.c = mixs(paper(c.strip[col], c.drop), target, hue);
                q.ao = z > 0.1f ? 1.f : 0.75f;
                if (inside) {
                    const float X = 5.f + s - 10.f + (lx + total * 0.5f); // still flat in the well, out from under its lip
                    q.p = vec3(viewC_.x + c.side * X, c.rowY + y, X < 5.4f ? -0.6f : 0.1f + z);
                } else {
                    const float zz = lerpf(0.6f, foldZ_, g);
                    q.p = fromScreen(cen, zz) + R * vec3(c.side * lx, y, z - 0.5f) * (1.f - zz / eye_.z);
                }
                return q;
            };
            const float z0 = up ? 0.f : h, z1 = up ? h : 0.f;
            quad(o, P(x, -0.5f, z0), P(x + w, -0.5f, z1), P(x + w, 0.5f, z1), P(x, 0.5f, z0), inside ? WELL : WORLD, 2.f);
            x += w;
        }
        return;
    }
    // the packet opens as a map does: three folds by three, all at once
    const float u = ease(CARRIED, OPENED, t), th = 1.45f * (1.f - u);
    const float L = SQUARE / 3.f, ct = std::cos(th), sl = std::sin(th);
    const Rot R = rotation(lerpf(-c.side * 0.7f, 0.f, u), lerpf(0.35f, 0.f, u), 0.25f * PI * u);
    const float k = 1.f - foldZ_ / eye_.z;
    auto P = [&](int i, int j) {
        const float sx = lerpf(0.33f, 1.f, ct), sy = lerpf(0.33f, 1.f, ease(0.25f, 1.f, u));
        const vec3 p((i - 1.5f) * L * sx + (j & 1 ? 0.12f * sl : 0.f), (j - 1.5f) * L * sy, ((i & 1) ? 0.8f : 0.f) * sl + ((j & 1) ? 0.35f : 0.f) * sl);
        return Pt{fromScreen(c.spot, foldZ_) + (R * p) * k, target, 1.f};
    };
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) quad(world_, P(i, j), P(i + 1, j), P(i + 1, j + 1), P(i, j + 1), WORLD, 1.f);
}

void OrigamiWorld::buildCranes(const MusicState& m) {
    const VariantDef& D = VARIANTS[variant_];
    const float half = m.hasSong ? (float)std::fmod(m.beat * 0.5, 1.0) : std::fmod(time_, 1.f);
    for (Strand& s : strands_) s.low = 99.f;
    for (const Crane& c : cranes_) {
        if (c.age < OPENED && !c.leaving) {
            if (!bare_) buildStrip(c);
            continue;
        }
        const vec3 front = c.quad ? paper(7) : paper(c.color, c.drop), back = mixs(front, lin(D.core), 0.82f);
        if (c.age < FOLDS[6] && !c.leaving) {
            const float F = foldAt(c.age), up = ease(0.15f, 1.f, F);
            // the open square faces us; its middle rises as it closes, and the model stands up
            const Rot R = rotation(c.yaw * ease(3.f, 5.5f, F), lerpf(0.5f * PI, 0.22f, up), 0.f);
            const vec2 at{c.at.x, c.at.y + 0.75f * FOLD_SCALE * up * (1.f - ease(3.f, 6.f, F))};
            drawCrane(world_, at, c.z, c.scale, R, paper_crane::poseAt(F), front, back);
            continue;
        }
        paper_crane::Pose k;
        const float fly = c.leaving ? 1.f : ease(0.f, 0.5f, c.fly);
        const float ph = TAU * (half + c.phase * 0.35f);
        float flap = fly * (0.25f + 0.75f * std::sin(ph)), curl = fly * 0.55f * std::cos(ph);
        if (c.wing > 0.f && c.wing < WING) { // one slow beat: up, down through, back
            const float w = c.wing / WING;
            flap += (1.f - fly) * 0.55f * std::sin(TAU * w) * (1.f - 0.4f * w);
            curl += (1.f - fly) * 0.45f * std::cos(TAU * w) * std::sin(PI * w);
        }
        k.flap = flap + 0.05f * std::sin(time_ * 0.8f + c.phase * 9.f);
        k.curl = curl;
        // (the farthest hang pale in the air's distance)
        const float pale = saturate((-c.z - 4.f) / 60.f) * 0.62f;
        const vec3 col = pale > 0.f ? mixs(front, mixs(lin(D.haze), lin(D.skyLow), 0.5f), pale) : front;
        const vec2 at{c.at.x, c.at.y + fly * 0.18f * std::sin(ph + 2.6f)};
        drawCrane(world_, at, c.z, c.scale, rotation(c.yaw, c.pitch, c.roll), k, col, back);
        if (!c.leaving && c.slot >= 0 && slots_[c.slot].strand >= 0 && c.age > HOME - 0.3f && c.fly < 0.25f) {
            Strand& s = strands_[slots_[c.slot].strand];
            s.low = std::min(s.low, c.at.y);
        }
    }
    // the threads, down to their last crane
    const float top = viewC_.y + viewH_.y + 1.f;
    const vec3 col = D.dark > 0.5f ? mixs(lin(D.core), lin(D.skyLow), 0.35f) : mixs(lin(D.foot), lin(D.skyLow), 0.3f);
    for (size_t i = 0; i < strands_.size(); i++) {
        Strand& s = strands_[i];
        const float to = s.low > 90.f ? top : s.low;
        s.bottom = s.bottom > 90.f ? to : approach(s.bottom, to, 5.f, 1.f / 60.f);
        if (s.bottom > top - 0.3f) continue;
        const int N = 8;
        const float w = s.z < -20.f ? 0.006f : s.z < 0.f ? 0.011f : 0.016f;
        for (int k = 0; k < N; k++) {
            const float y0 = lerpf(s.bottom, top, (float)k / N), y1 = lerpf(s.bottom, top, (k + 1.f) / N);
            const float x0 = s.x + sway((int)i, y0).x, x1 = s.x + sway((int)i, y1).x;
            auto P = [&](float x, float y) { return Pt{fromScreen(vec2{x, y}, s.z), col}; };
            quad(world_, P(x0 - w, y0), P(x0 + w, y0), P(x1 + w, y1), P(x1 - w, y1), LINE, 1.f, 15);
        }
    }
}

// =====================================================================================================
// Song, level, events
// =====================================================================================================

void OrigamiWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0.f) h += 1.f;
        // (three light sets, three dark ones: a low minor song takes a dark one, a bright one a light one)
        if (t.hasSong && t.minor && t.brightness < 0.45f) v = 3 + std::min(2, (int)(h * 3.f));
        else if (t.hasSong && t.brightness > 0.6f) v = std::min(2, (int)(h * 3.f));
        else v = std::min(VARIANT_COUNT - 1, (int)(h * VARIANT_COUNT));
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    }
    variant_ = v;
    landKey_[0] = -1.f;
    rng_ = Rng((t.seed ? t.seed : 1) ^ 0x0516A41ull);
    // a new song: the flock flies off (at once for the first one)
    if (seconds <= 0.1f) {
        cranes_.clear();
        for (Slot& s : slots_) s.used = false;
    } else flockAway();
}

void OrigamiWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy;
    level = std::clamp(level, 0, 2);
    if (!hasLevel_ || seconds < 0.1f) {
        hasLevel_ = true;
        level_ = level;
        lv_ = lvFrom_ = lvTo_ = (float)level;
        lvT_ = 1.f;
        return;
    }
    const bool rising = level > level_;
    level_ = level;
    lvFrom_ = lv_;
    lvTo_ = (float)level;
    lvT_ = 0.f;
    lvDur_ = std::clamp(seconds, rising ? 1.2f : 3.f, 6.f);
    if (rising && impact > 0.95f) hush_ = 0.75f; // the drop is half a second away: a breath held
}

void OrigamiWorld::drop(float strength) {
    (void)strength;
    hush_ = 0.f;
    if (!bare_) dropStart();
}

// A new section: a wing beat running out through the strings.
void OrigamiWorld::refresh(float strength) {
    (void)strength;
    for (Crane& c : cranes_)
        if (!c.leaving && c.age > HOME) c.wing = -std::max(0.f, std::fabs(c.at.x - viewC_.x) - 10.f) * 0.06f;
}

TransitionHints OrigamiWorld::hints() const {
    const VariantDef& D = VARIANTS[variant_];
    TransitionHints h;
    h.background = mixs(lin(D.skyLow), lin(D.haze), 0.5f);
    h.light = D.dark < 0.5f;
    h.ink = h.light ? lin(0x26304a) : lin(0xf0ece4);
    h.accent = paper(7);
    h.styles = TS_REBUILD | TS_TILES | TS_CURTAIN;
    return h;
}

HudInk OrigamiWorld::hudInk(const HudText&) {
    const VariantDef& D = VARIANTS[variant_];
    HudInk k;
    k.pale = lerp(hex(D.core), vec3(1.f), 0.5f);
    k.deep = lerp(hex(D.well), vec3(0.08f, 0.09f, 0.13f), 0.5f);
    k.accent = hex(D.accent);
    return k;
}

// The lettering, by the host (text.hpp): Josefin Sans, Regular for the names, numbers and notices, Light for the
// song, the section and the celebrations; the set's own inks (hudInk) on a faint halo of its air.
void OrigamiWorld::hudLine(const HudText& h, text::Line& out) {
    const float s = height_ / 1080.f;
    const VariantDef& D = VARIANTS[variant_];
    const HudInk k = hudInk(h);
    const vec3 ink = D.dark > 0.5f ? k.pale : k.deep, halo = ugl::toSrgb(lin(D.haze)), accent = k.accent;
    text::Font* reg = text::font(FONT_REG);
    text::Font* light = text::font(FONT_LIGHT);
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a run: its size and letter spacing in pixels, moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_WORLD: put(reg, text::upper(h.text), base * 0.74f, base * 0.2f, ink, 0.3f + h.alpha * 1.5f, base * 0.1f); break;
    case HUD_SECTION: put(light, text::upper(h.text), base * 0.9f, base * 0.28f, ink, 0.25f + h.alpha * 1.7f, -base * 0.02f); break;
    case HUD_TITLE: put(light, h.text, base * 1.02f, base * 0.02f, ink, h.alpha * 1.3f, -base * 0.04f); break;
    case HUD_INFO: put(reg, h.text, base * 0.72f, base * 0.06f, ink, saturate(alpha * 1.2f) * 0.72f, base * 0.04f); break;
    case HUD_LABEL: put(reg, text::upper(h.text), base * 0.68f, base * 0.26f, ink, saturate(alpha * 1.2f) * 0.7f, base * 0.06f); break;
    case HUD_VALUE: put(reg, h.text, base * 1.02f, base * 0.02f, ink, alpha, -base * 0.02f); break;
    case HUD_NOTICE: put(reg, h.text, base * 0.92f, base * 0.06f, accent, alpha); break;
    case HUD_KEY: put(reg, h.text, base * 0.86f, 0.f, ink, alpha, base * 0.06f); break;
    case HUD_TOAST: put(light, text::upper(h.text), base * 1.04f, base * 0.24f, ink, alpha, -base * 0.06f); break;
    case HUD_TOAST_SUB: put(reg, h.text, base * 0.84f, base * 0.06f, ink, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(light, text::upper(h.text), base * 0.98f, base * 0.2f, ink, alpha);
        else put(reg, h.text, base * 0.8f, base * 0.04f, h.accent ? accent : ink, alpha);
        break;
    default: put(reg, h.text, base * 0.78f, base * 0.02f, h.accent ? accent : ink, alpha); break;
    }
    out.look.halo = halo;
    out.look.haloA = 0.35f;
    out.look.haloW = 0.05f;
    out.look.haloSmooth = true;
    out.alpha = 1.f - smoothstepf(0.4f, 0.9f, bridge_.amount);
}

void OrigamiWorld::onEvent(const GameEvent& ev, const Game& game) {
    if (ev.type == GameEvent::Clear) {
        // each row becomes a crane of its commonest paper; one of a quad's four, a large one in the accent
        int strips[Game::H][10] = {}, counts[Game::H][7] = {}, seen[Game::H] = {}, k = 0;
        for (const auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            const int t = std::clamp(c.type, 0, 6);
            strips[c.y][c.x] = t;
            counts[c.y][t]++;
            seen[c.y]++;
        }
        for (int y = Game::H - 1; y >= 0; y--) {
            if (!seen[y]) continue;
            const int best = (int)(std::max_element(counts[y], counts[y] + 7) - counts[y]);
            addCrane(layout::cellPos(0.f, (float)y).y, strips[y], best, ev.count >= 4 && k == 1, dropAt(0, y));
            k++;
        }
        if (ev.count >= 4) refresh(1.f);
    } else if (ev.type == GameEvent::TopOut) {
        overT_ = 0.f;
        // (the board is already empty: the pieces are told apart from the cells' own list, by color and touch)
        int type[Game::H][Game::W];
        std::memset(type, -1, sizeof(type));
        for (const auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) type[c.y][c.x] = std::clamp(c.type, 0, 6);
        (void)game;
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) {
                if (type[y][x] < 0) continue;
                auto same = [&](int a, int b) { return a >= 0 && a < Game::W && b >= 0 && b < Game::H && type[b][a] == type[y][x] && ids_[b][a] == ids_[y][x]; };
                const int m = (same(x - 1, y) ? 1 : 0) | (same(x + 1, y) ? 2 : 0) | (same(x, y + 1) ? 4 : 0) | (same(x, y - 1) ? 8 : 0);
                const vec3 p = layout::cellPos((float)x, (float)y);
                folding_.push_back({p.x, p.y, type[y][x], m, type[y][x] == O, 0.f, 0.8f + 0.10f * (y - Game::HIDDEN) + 0.012f * x, dropAt(x, y)});
            }
    }
}

// =====================================================================================================
// Frame
// =====================================================================================================

void OrigamiWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const VariantDef& D = VARIANTS[variant_];
    const float dt = f.dt;
    bare_ = f.bare;
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.4f, dt);
    dim_ = approach(dim_, f.paused ? 1.f : f.dim ? 0.5f : 0.f, 3.f, dt);
    if (!bare_) {
        if (overT_ >= 0.f) {
            overT_ += dt;
            if (!game.over()) { overT_ = -1.f; folding_.clear(); }
        }
        for (int y = 0; y < Game::H; y++) // the pieces' own numbers, kept for a game over
            for (int x = 0; x < Game::W; x++)
                if (!game.over()) ids_[y][x] = game.cell(x, y).piece;
    }
    for (Folding& u : folding_) { u.t += dt; u.drop = thrownAt(u.drop); }
    over_ = approach(over_, overT_ >= 0.f ? 1.f : 0.f, 1.f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += wdt;

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    dropUpdate(music, wdt);
    foldZ_ = lerpf(7.f, 15.f, drop_.on ? drop_.amt : 0.f); // (the folding goes on in front of the dragon)
    hush_ = std::max(0.f, hush_ - dt);
    const float peak = ease(1.1f, 2.f, lv_), mid = ease(0.1f, 1.f, lv_), breath = hush_ > 0.f ? 1.f : 0.f, hold = D.dark > 0.5f ? 0.30f * breath : breath; // (a dark set's light held back less)
    const float over = 1.f - over_;
    lamp_ = approach(lamp_, std::max(lerpf(lerpf(0.16f, 0.42f, mid), 1.f, peak) * (1.f - 0.6f * hold) * over, slow_ * 0.9f), breath > 0.f ? 7.f : drop_.on ? (D.dark > 0.5f ? 1.1f : 9.f) : 2.2f, dt);
    {   // the sun's fan: a spring
        const float to = lerpf(lerpf(0.12f, 0.45f, mid), 1.f, peak) * (1.f - breath) * over, w = breath > 0.f ? 11.f : drop_.on ? 15.f : 5.5f; // (the drop: it bursts open)
        const float h = std::min(dt, 0.05f);
        sunV_ += (w * w * (to - sun_) - 2.f * 0.62f * w * sunV_) * h;
        sun_ += sunV_ * h;
    }
    wave_ = approach(wave_, peak * (1.f - breath), 1.6f, dt);
    if (!f.paused) swayT_ = music.hasSong ? (float)std::fmod(music.beat, 64.0) : std::fmod(swayT_ + wdt * 2.f, 64.f);

    // ---- The song's lines: the landscape rises.
    static const int held = std::getenv("REFALL_LINES_HERE") ? std::atoi(std::getenv("REFALL_LINES_HERE")) : 0;
    if (!bare_) landLines_ = paceLines(game);
    if (!prefilled_) {
        prefilled_ = true;
        grown_ = landLines_;
        for (int i = 0; i < held; i++) { // (a still of a later stage: its cranes with it)
            const int strip[10] = {};
            addCrane(0.f, strip, rng_.irange(0, 6), false);
            if (!cranes_.empty()) { cranes_.back().age = HOME + 1.f; cranes_.back().pitch = 0.3f; cranes_.back().yaw = cranes_.back().side > 0.f ? PI + 0.42f : -0.42f; }
        }
    }
    growV_ = approach(growV_, clampf((landLines_ - grown_) * 1.6f, -40.f, 2.6f), 3.f, f.paused ? 0.f : dt);
    grown_ += growV_ * (f.paused ? 0.f : dt);
    // before a song the folds open, after it they close
    const float setup = f.setup, tear = f.teardown;
    const float open = open_ = ease(0.05f, 0.95f, setup) * (1.f - ease(0.15f, 0.95f, tear));
    if (tear > 0.02f && !flownOff_) { flownOff_ = true; flockAway(); }
    if (tear <= 0.f) flownOff_ = false;
    if (setup < 0.05f) cranes_.erase(std::remove_if(cranes_.begin(), cranes_.end(), [](const Crane& c) { return c.leaving; }), cranes_.end());

    updateCranes(music, dt, wdt, f.paused);
    const float key[3] = {std::round(grown_ * 128.f) / 128.f, std::round(open * 512.f) / 512.f, (float)variant_};
    const bool rebuilt = std::memcmp(key, landKey_, sizeof(key)) != 0;
    if (rebuilt) {
        buildLand(grown_, open);
        std::memcpy(landKey_, key, sizeof(key));
    }
    world_.clear();
    board_.clear();
    buildDrop();
    buildWater(open);
    buildSun(open);
    buildClouds(open);
    buildCranes(music);
    if (!bare_) {
        buildWell();
        buildBoard(game);
    }

    // ---- The light and the view.
    const vec3 L = normalize(vec3(-0.44f, 0.58f, 0.62f));
    const float n = 2.f, far_ = 220.f;
    mat4 fr{};
    const float l = (viewC_.x - viewH_.x - eye_.x) * n / EYE, r = (viewC_.x + viewH_.x - eye_.x) * n / EYE;
    const float b = (viewC_.y - viewH_.y - eye_.y) * n / EYE, t = (viewC_.y + viewH_.y - eye_.y) * n / EYE;
    fr.at(0, 0) = 2.f * n / (r - l); fr.at(0, 2) = (r + l) / (r - l);
    fr.at(1, 1) = 2.f * n / (t - b); fr.at(1, 2) = (t + b) / (t - b);
    fr.at(2, 2) = -(far_ + n) / (far_ - n); fr.at(2, 3) = -2.f * far_ * n / (far_ - n);
    fr.at(3, 2) = -1.f;
    const mat4 vp = fr * mat4::lookAt(eye_, eye_ - vec3(0, 0, 1), vec3(0, 1, 0));
    const float r0 = 40.f;
    const vec3 cen(0.f, -2.f, -14.f);
    const mat4 light[2] = {mat4::ortho(-r0, r0, -r0, r0, 1.f, 220.f) * mat4::lookAt(cen + L * 100.f, cen, vec3(0, 1, 0)),
                           mat4::ortho(-14.f, 14.f, -14.f, 14.f, 1.f, 120.f) * mat4::lookAt(L * 60.f, vec3(0.f), vec3(0, 1, 0))};

    if (rebuilt) {
        glBindBuffer(GL_ARRAY_BUFFER, vbo_[0]);
        glBufferData(GL_ARRAY_BUFFER, land_.size() * sizeof(Vtx), land_.data(), GL_DYNAMIC_DRAW);
    }
    const GLsizei nw = (GLsizei)world_.size(), nb = (GLsizei)board_.size(), nl = (GLsizei)land_.size();
    glBindBuffer(GL_ARRAY_BUFFER, vbo_[1]);
    world_.insert(world_.end(), board_.begin(), board_.end());
    glBufferData(GL_ARRAY_BUFFER, world_.size() * sizeof(Vtx), world_.data(), GL_STREAM_DRAW);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    auto draw = [&](int part) { // 0 the world, 1 the board
        if (!part) {
            glBindVertexArray(vao_[0]);
            glDrawArrays(GL_TRIANGLES, 0, nl);
        }
        glBindVertexArray(vao_[1]);
        glDrawArrays(GL_TRIANGLES, part ? nw : 0, part ? nb : nw);
    };
    glUseProgram(progDepth_);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.f);
    for (int i = 0; i < 2; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, shFbo_[i]);
        glViewport(0, 0, shSize_, shSize_);
        glClear(GL_DEPTH_BUFFER_BIT);
        setMat(progDepth_, "uLightVP", light[i]);
        draw(i);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);

    ms_.bind();
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    const GLuint p = prog_;
    glUseProgram(p);
    setMat(p, "uVP", vp);
    set3f(p, "uSun", L);
    const float dusk = 1.f - 0.25f * slow_, up = lerpf(0.25f, 1.f, open) * lerpf(1.f, 0.9f, hold) * (drop_.on ? 1.f + (D.dark > 0.5f ? -0.12f : 0.09f) * drop_.amt : 1.f);
    set3f(p, "uSunCol", vec3(1.04f, 1.f, 0.93f) * (D.key * dusk * up * lerpf(1.f, 0.88f, peak)));
    set3f(p, "uLampPos", fromScreen(sunAt(), FAR_SKY - 16.f));
    set3f(p, "uLampCol", lin(D.lamp) * (lamp_ * (D.dark > 0.5f ? 1.5f : 1.35f)));
    set3f(p, "uSheet", lin(D.core));
    set3f(p, "uHaze", lin(D.haze) * (D.dark > 0.5f ? lerpf(0.6f, 1.f, lamp_) : 0.95f) * up * dusk);
    set4f(p, "uHazeAt", -4.f, -76.f, 0.62f, D.dark > 0.5f ? 0.58f : 0.34f);
    auto X = [&](float x) { return (x - viewC_.x + viewH_.x) / (2.f * viewH_.x) * width_; };
    auto Y = [&](float y) { return (y - viewC_.y + viewH_.y) / (2.f * viewH_.y) * height_; };
    const float *lc = layout::LEFT_COLUMN, *rc = layout::RIGHT_COLUMN;
    const float gone = bare_ ? -1e6f : 0.f;
    set4f(p, "uLeft", X(lc[0]) + gone, Y(lc[1]), X(lc[2]) + gone, Y(lc[3]));
    set4f(p, "uRight", X(rc[0]) + gone, Y(rc[1]), X(rc[2]) + gone, Y(rc[3]));
    set1f(p, "uQuiet", D.dark > 0.5f ? 0.45f : 1.f); // (a dark set darker there: its lettering is pale)
    set1f(p, "uPx", 2.f * viewH_.y / height_);
    set1f(p, "uDark", D.dark);
    set1f(p, "uFoil", D.foil);
    set1f(p, "uEyeZ", EYE);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, fibre_);
    set1i(p, "uFibre", 1);
    glActiveTexture(GL_TEXTURE0);
    set1i(p, "uShadow", 0);
    for (int i = 0; i < 2; i++) {
        glBindTexture(GL_TEXTURE_2D, shTex_[i]);
        setMat(p, "uLightVP", light[i]);
        set1f(p, "uSoft", i ? 0.13f / 28.f : 0.22f / (2.f * r0));
        // the shade takes the set's own dye, never grey; the pieces' own colors stay as they are
        const vec3 dye = lin(D.foot) / std::max(0.05f, ugl::luma(lin(D.foot)));
        set3f(p, "uGlow", i ? glow_ : vec3(0.f));
        set3f(p, "uGlowDir", glowDir_);
        set3f(p, "uSunGlow", i ? sunGlow_ : vec3(0.f));
        const vec3 cool = vec3(0.88f, 0.97f, 1.10f), warm = vec3(1.05f, 0.96f, 0.94f), night(0.45f, 0.62f, 1.25f);
        set3f(p, "uSky", lerp(i ? cool : lerp(cool, dye, 0.08f), night, slow_ * (i ? 0.5f : 1.f)) * (D.fill * up));
        set3f(p, "uGround", (i ? warm : lerp(warm, dye, 0.22f)) * (D.fill * 0.78f * up * dusk));
        if (i) glClear(GL_DEPTH_BUFFER_BIT); // the board over the world (which leaves the well alone)
        else {
            // the well: nothing of the world ever crosses it (its pixels' depth set at the nearest beforehand)
            if (!bare_) {
                const int x0 = (int)std::floor(X(-5.02f) - 0.5f) + 1, x1 = (int)std::ceil(X(5.02f) - 0.5f), y0 = std::max(0, (int)std::floor(Y(-10.02f) - 0.5f) + 1);
                glEnable(GL_SCISSOR_TEST);
                glScissor(x0, y0, std::max(0, x1 - x0), std::max(0, height_ - y0));
                glClearDepth(0.0);
                glClear(GL_DEPTH_BUFFER_BIT);
                glClearDepth(1.0);
                glDisable(GL_SCISSOR_TEST);
            }
            if (first_) {
                glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                glUseProgram(progDepth_);
                setMat(progDepth_, "uLightVP", vp);
                draw(0);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                glDepthMask(GL_FALSE);
                glUseProgram(p);
            }
        }
        draw(i);
        glDepthMask(GL_TRUE);
    }
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(0);
    ms_.resolve(flat_);

    // ---- The frame.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progFinal_);
    glBindTexture(GL_TEXTURE_2D, flat_.tex);
    set1i(progFinal_, "uScene", 0);
    set1f(progFinal_, "uSlow", 0.12f * slow_);
    set1f(progFinal_, "uDim", dim_);
    set1f(progFinal_, "uOver", over_);
    set1f(progFinal_, "uFade", saturate(f.fade) * (1.f - 0.5f * ease(0.5f, 1.f, tear)));
    set1f(progFinal_, "uBridge", smoothstepf(0.f, 1.f, saturate(bridge_.amount)));
    set3f(progFinal_, "uBridgeCol", bridge_.color);
    set3f(progFinal_, "uBridgeInk", bridge_.ink);
    // the lettering's ground, held on one side of its ink in each set: pale behind the light ones', dark behind the dark ones'
    {
        float box[24 * 4] = {};
        int nbox = 0;
        auto add = [&](float x0, float y0, float x1, float y1) {
            if (nbox >= 24) return;
            const float q[4] = {x0, height_ - y1, x1, height_ - y0};
            std::copy(q, q + 4, box + 4 * nbox++);
        };
        if (f.hudBoxes && f.hudBoxes->size() == f.hud.size())
            for (size_t i = 0; i < f.hud.size(); i++) {
                const vec4& q = (*f.hudBoxes)[i];
                const HudRole role = f.hud[i].role;
                if (q.z > q.x + 2.f && role != HUD_TOAST && role != HUD_TOAST_SUB && role != HUD_DIALOG) add(q.x, q.y, q.z, q.w);
            }
        if (!bare_) {
            const vec2 g{X(layout::GAUGE_CENTER.x), height_ - Y(layout::GAUGE_CENTER.y)};
            const float gr = layout::GAUGE_R / (2.f * viewH_.y) * height_ * 0.7f;
            add(g.x - gr, g.y - gr, g.x + gr, g.y + gr);
            auto piece = [&](const vec3& at, float hw, float hh) { add(X(at.x - hw), height_ - Y(at.y + hh), X(at.x + hw), height_ - Y(at.y - hh)); };
            if (game.holdType() >= 0) piece(layout::HOLD_CENTER, 0.9f, 0.4f);
            for (int i = 0; i < 3; i++) piece(layout::nextCenter(i), 0.8f, 0.3f);
        }
        glUniform4fv(ugl::U(progFinal_, "uBox"), 24, box);
        set1i(progFinal_, "uBoxes", nbox);
        ugl::set2f(progFinal_, "uRes", (float)width_, (float)height_);
        set1f(progFinal_, "uDark", D.dark);
        set1f(progFinal_, "uHold", ease(0.75f, 1.f, open_));
        set3f(progFinal_, "uTone", ugl::toSrgb(D.dark > 0.5f ? mixs(lin(D.haze), lin(D.skyTop), 0.5f) : lin(D.haze)));
        if (bare_) set4f(progFinal_, "uWell", -9.f, -9.f, -8.f, -8.f);
        else set4f(progFinal_, "uWell", X(-5.3f), Y(-10.3f), X(5.3f), 1e6f);
    }
    set3f(progFinal_, "uSheet", mixs(lin(D.haze), lin(D.skyLow), 0.5f));
    ugl::drawFullscreen();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_origami() {
    static const WorldEntry e{
        "ORIGAMI", "a landscape folded out of dyed paper; each cleared row is folded into a crane that hangs in its sky",
        [] { return std::unique_ptr<World>(new OrigamiWorld()); },
        // Calm, airy songs suit the paper best; it fits most songs.
        [](const SongLook& l) { return 0.85f + 0.2f * (1.f - l.dynamics) + 0.1f * l.airWeight; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }(),
        false,
        // former names, each to the nearest papers
        {{"SNOW", 0}, {"GRAPHITE", 5}, {"FOIL", 5}, {"CELADON", 2}}};
    return e;
}
