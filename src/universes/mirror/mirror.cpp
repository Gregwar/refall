// MIRROR: glass cubes in a liminal room, among floating mirrors that reflect them.
//
// The room is a quiet, empty cove: a seamless floor curving up into walls that round into each other, a low step and a
// slim pillar far away. A glow rises from behind the foot of the walls, one color on the left, another on the right, and
// a low sun, through a tall opening ahead of the picture, lays a long patch across the polished floor up to the step. The
// smoked glass and the cubes stand in that sun: their colors fall on the floor behind the well like stained glass. The
// openings themselves are never seen but in the mirrors and on the glass's bevels.
//
// The pieces are solid glass cubes, one per cell: the light, from the upper left, gathers low on the right inside them;
// their bevels are lit where they turn to it, deep where they turn away. No halo.
//
// The mirrors are four, two a side, one near and one far, with air between: large thin slabs, silvered on one face,
// clear from the back, a fine bevel round them. Their reflections are ray traced (shaders.hpp, MIRROR_FS): each ray
// is followed from one mirror of a side to the other, any number of times, then into the room and the well's glass cell
// by cell, four rays a pixel. On an upright screen there is one pair, smaller and wide, over the well.
//
// The drop (DropMove: made ready ahead, in place on the hit): on each side the near mirror comes forward and turns half
// round until it faces the other one: seen through its clear back, the two open an endless corridor, a small likeness of
// the stack standing between them, again and again. The light in their edges is the drop's: the variant's own pair of
// colors, one a side, swapping on each bar, the pieces in the same two. It enters the corridor on the hit and goes down
// it at a visible speed: each turn between the mirrors shows the edges a quarter of a beat older, so every change of
// the music runs to infinity. The mirrors sway slowly with the bars, and the corridor bends. Then they turn away.
//
// A cleared row's cubes shatter into small shards that drift back into the room and dissolve (at the real speed even in
// slow motion), and a sheen crosses the mirrors; a quad turns each of them once around. Slow motion is a cooler light;
// game over frosts the stack, row by row from the top. Before a song the light comes up and the mirrors float down into
// their places; after it they lift away.
//
// Cost: one traced pass for the room, one for the mirrors over their part of the screen, instanced glass cubes (4x MSAA),
// a mip-chain bloom of the room.
#include "universes/mirror/mirror.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "layout.hpp"
#include "universes/mirror/shaders.hpp"
#include "universes/registry.hpp"

namespace {

// Manrope, SIL Open Font License, see OFL-Manrope.txt.
const unsigned char FONT_LIGHT[] = {
#include "universes/mirror/Manrope-Light.ttf.inc"
};
const unsigned char FONT_MED[] = {
#include "universes/mirror/Manrope-Medium.ttf.inc"
};

namespace shaders = mirror_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

GLuint compileC(const char* vs, const char* fs, const char* name, bool scene) {
    std::string f(fs);
    f.insert(f.find('\n') + 1, std::string(shaders::COMMON) + (scene ? shaders::SCENE : ""));
    return ugl::program(vs, f.c_str(), name);
}

vec3 lin(unsigned v) {
    return ugl::toLinear(vec3(((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f));
}

// The variants: the room and its hour, the drop's, the HUD's ink, the seven glasses (I O T S Z J L).
struct VariantDef {
    const char* name;
    unsigned washA, washB, top, openA, openB, sun, floor, panel;   // the wall's glows, its height; the openings; the sun
    float washAK, washBK, topK, sunK;
    unsigned dWashA, dWashB, dTop;                                // the wall in the drop
    unsigned pair[2];                                             // the drop's two colors: the corridors', the pieces'
    unsigned ink, halo, hudAccent;
    unsigned tint[7];
};
const VariantDef VARIANTS[] = {
    // the sun just down: apricot at the foot of the wall, rose, plum above
    {"DUSK", 0xff8434, 0xf0486c, 0x4c2c58, 0xffc488, 0xff7488, 0xffa860, 0x8c7676, 0x100a14,
     0.70f, 0.40f, 0.60f, 2.4f,
     0xff6a4a, 0xb04ab0, 0x4a2850,
     {0xffae24, 0xff6aa4},   // amber, rose
     0xf2e8de, 0x070505, 0xffa070,
     {0x35c4ec, 0xffc02c, 0xa45cf0, 0x3fd27c, 0xff4a5e, 0x4474ff, 0xff8030}},
    // the moon high outside: deep blue, a cold clear light
    {"NOCTURNE", 0x2a9cd8, 0x3a50c8, 0x1c2c60, 0xd8f0ff, 0x5a90ff, 0xb8dcff, 0x6a7a90, 0x050812,
     0.36f, 0.32f, 0.6f, 1.3f,
     0x22b8d0, 0x7040c8, 0x1c2860,
     {0xe6f4ff, 0x5a9eff},   // ice, electric blue
     0xe8eef8, 0x05070b, 0x5fe4ff,
     {0x2ee0ff, 0xffd142, 0xb46cff, 0x3ff096, 0xff4d6e, 0x4f7fff, 0xff913e}},
    // a pastel hour that does not exist: pink against aqua, violet above
    {"VAPOR", 0xff78c0, 0x50c8e0, 0x6a4aa0, 0xffd8f0, 0x90f0ff, 0xffc0e8, 0x8a80a0, 0x0e0a18,
     0.5f, 0.42f, 0.55f, 1.9f,
     0xe060e0, 0x40d0c8, 0x5a40a0,
     {0x3cf0dc, 0xff7acc},   // aqua, pink
     0xf4ecf4, 0x0a060c, 0xff8fc8,
     {0x50d8f0, 0xffcf5a, 0xc87af8, 0x62e2a6, 0xff6696, 0x7488ff, 0xffa066}},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

constexpr float CUBE_HALF = 0.46f, CUBE_Z = -0.47f;
const vec3 PANEL_MIN(-5.32f, -10.02f, -1.12f), PANEL_MAX(5.32f, 10.32f, -1.1f);
constexpr int ORDERS = 14;                    // the turns between two mirrors followed
// Where the mirrors stand: their half size; on screen (board units) and in depth, the near and the far one of each pair;
// then the corridor: its place, how far apart its mirrors, its axis's turn; the scale of the stack between them.
struct Hang {
    float hw, hh;
    float place[4][3];
    float x, y, z, gap, yaw, pitch, mini;
    int sides;
};
const Hang WIDE = {3.7f, 6.7f, {{-14.8f, -2.9f, -15.f}, {-18.1f, 5.9f, -30.f}, {15.0f, 4.1f, -16.f}, {18.2f, -5.0f, -29.f}},
                   16.4f, -0.2f, -9.f, 8.f, 0.485f, 0.f, 0.6f, 2};
// (an upright screen has room over the well only: one pair, wide mirrors)
const Hang UPRIGHT = {4.6f, 2.5f, {{-4.6f, 12.9f, -6.f}, {5.0f, 13.3f, -18.f}, {0.f, 40.f, -6.f}, {0.f, 40.f, -18.f}},
                      0.f, 13.0f, -9.f, 6.5f, 0.03f, -0.235f, 0.42f, 1};
constexpr float FY = -10.02f;

void quatAxis(const vec3& axis, float ang, float q[4]) {
    const float s = std::sin(ang * 0.5f);
    q[0] = axis.x * s; q[1] = axis.y * s; q[2] = axis.z * s; q[3] = std::cos(ang * 0.5f);
}
const float QID[4] = {0.f, 0.f, 0.f, 1.f};

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool MirrorUniverse::init(int width, int height) {
    progRoom_ = compileC(ugl::FULLSCREEN_VS, shaders::ROOM_FS, "mirror room", true);
    progMirror_ = compileC(ugl::FULLSCREEN_VS, shaders::MIRROR_FS, "mirror mirrors", true);
    progCube_ = compileC(shaders::CUBE_VS, shaders::CUBE_FS, "mirror cube", false);
    progCopy_ = ugl::program(ugl::FULLSCREEN_VS, shaders::COPY_FS, "mirror copy");
    progFinal_ = ugl::program(ugl::FULLSCREEN_VS, shaders::FINAL_FS, "mirror final");
    progPanel_ = ugl::program(shaders::PANEL_VS, shaders::PANEL_FS, "mirror panel");

    // the rounded cube: a cube of 7 x 7 quads a face, its vertices pushed onto a rounded box (the bevels sampled at
    // 0, 15, 30, 45 degrees from each face)
    {
        const float c = 0.86f, rr = 1.f - c;
        const float g[8] = {-1.f, -(c + rr * std::tan(PI / 6.f)), -(c + rr * std::tan(PI / 12.f)), -c,
                            c, c + rr * std::tan(PI / 12.f), c + rr * std::tan(PI / 6.f), 1.f};
        struct F { vec3 n, u, v; };
        const F faces[6] = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
                            {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
                            {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}}};
        std::vector<float> v;
        auto vert = [&](const F& f, float a, float b) {
            const vec3 p = f.n + f.u * a + f.v * b;
            const vec3 cl(clampf(p.x, -c, c), clampf(p.y, -c, c), clampf(p.z, -c, c));
            const vec3 n = normalize(p - cl);
            const vec3 q = cl + n * rr;
            const float o[6] = {q.x, q.y, q.z, n.x, n.y, n.z};
            v.insert(v.end(), o, o + 6);
        };
        for (const F& f : faces)
            for (int i = 0; i < 7; i++)
                for (int j = 0; j < 7; j++) {
                    vert(f, g[i], g[j]); vert(f, g[i + 1], g[j]); vert(f, g[i + 1], g[j + 1]);
                    vert(f, g[i], g[j]); vert(f, g[i + 1], g[j + 1]); vert(f, g[i], g[j + 1]);
                }
        cubeVerts_ = (int)(v.size() / 6);
        glGenVertexArrays(1, &cubeVao_);
        glGenBuffers(1, &cubeVbo_);
        glGenBuffers(1, &instVbo_);
        glBindVertexArray(cubeVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cubeVbo_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
        glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
        for (int i = 0; i < 4; i++) {
            glEnableVertexAttribArray(2 + i);
            glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Inst), (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(2 + i, 1);
        }
    }
    glGenVertexArrays(1, &panelVao_);
    glGenBuffers(1, &panelVbo_);
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindVertexArray(0);

    glGenTextures(1, &boardTex_);
    glBindTexture(GL_TEXTURE_2D, boardTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, Game::W, 20, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[4] = {0.f, 0.f, 0.f, 0.f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glGenTextures(1, &boardLin_);
    glBindTexture(GL_TEXTURE_2D, boardLin_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, Game::W, 20, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);

    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void MirrorUniverse::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_, 1.f, 0.f, 0.5f, 600.f);
    vp_ = cam.vp;
    eye_ = cam.eye;
    upright_ = layout::compact;
    tanH_ = std::tan(cam.fovDeg * 0.5f * PI / 180.f);
    // the room and its reflections at the world's share of the resolution (worldScale); the glass cubes over it at the
    // full resolution
    wH_ = worldLines(height_);
    wW_ = std::max(1, (int)std::lround((float)wH_ * width_ / height_));
    roomT_.destroy();
    sceneT_.destroy();
    roomT_.create(wW_, wH_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    glBindTexture(GL_TEXTURE_2D, roomT_.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
    if (msFbo_) {
        glDeleteFramebuffers(1, &msFbo_);
        glDeleteRenderbuffers(1, &msColor_);
        glDeleteRenderbuffers(1, &msDepth_);
    }
    glGenFramebuffers(1, &msFbo_);
    glGenRenderbuffers(1, &msColor_);
    glGenRenderbuffers(1, &msDepth_);
    glBindRenderbuffer(GL_RENDERBUFFER, msColor_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, gfx::msaa(4), GL_RGBA16F, width_, height_);
    glBindRenderbuffer(GL_RENDERBUFFER, msDepth_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, gfx::msaa(4), GL_DEPTH_COMPONENT24, width_, height_);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msColor_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDepth_);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

MirrorUniverse::~MirrorUniverse() {
    roomT_.destroy();
    sceneT_.destroy();
    if (msFbo_) glDeleteFramebuffers(1, &msFbo_);
    if (msColor_) glDeleteRenderbuffers(1, &msColor_);
    if (msDepth_) glDeleteRenderbuffers(1, &msDepth_);
    if (boardTex_) glDeleteTextures(1, &boardTex_);
    if (boardLin_) glDeleteTextures(1, &boardLin_);
    for (GLuint p : {progRoom_, progMirror_, progCube_, progCopy_, progFinal_, progPanel_}) glDeleteProgram(p);
    for (GLuint v : {cubeVao_, panelVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {cubeVbo_, instVbo_, panelVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void MirrorUniverse::setSong(const SongLook& t, float seconds) {
    if (t.variant >= 0) variant_ = t.variant % VARIANT_COUNT;
    else {
        // dark, minor songs to the night; bright ones to the dawn or the pastels, by the key's hue
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        int v = h < 0.5f ? 0 : 2;
        if (t.hasSong && (t.brightness < 0.4f || (t.minor && t.brightness < 0.5f))) v = 1;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 2)) % VARIANT_COUNT;
        variant_ = v;
    }
    rng_ = Rng(t.seed ^ 0x51a7ull);
    path_ = (t.seed % 1000) * 0.0137;
    if (seconds <= 0.f) palSet_ = false;
}

void MirrorUniverse::setLevel(int level, float, float seconds, float) {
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
    lvDur_ = std::clamp(seconds, rising ? 1.2f : 2.5f, 6.f);
}

void MirrorUniverse::refresh(float strength) { sheen(0, 0.4f + 0.4f * saturate(strength)); }

void MirrorUniverse::sheen(int i, float amp) {
    if (i < 0 || i >= MIRRORS) return;
    if (mir_[i].sheenT < 1.f && mir_[i].sheenAmp > amp) return;
    mir_[i].sheenT = 0.f;
    mir_[i].sheenAmp = amp;
}

vec2 MirrorUniverse::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints MirrorUniverse::hints() const {
    const VariantDef& d = VARIANTS[variant_];
    TransitionHints h;
    h.background = lin(d.top) * 0.5f;
    h.ink = lin(0xdce6f2);
    h.accent = lin(d.hudAccent);
    h.light = false;
    h.styles = TS_LUMA | TS_INK | TS_REBUILD;
    return h;
}

// A piece's glass: its own color; in the drop, one of its two (bich_, eased: see render).
vec3 MirrorUniverse::tintOf(int t) const {
    const vec3 base = lin(VARIANTS[variant_].tint[std::clamp(t, 0, 6)]);
    return bichK_ > 0.001f ? lerp(base, bich_[std::clamp(t, 0, 6) % 2], bichK_) : base;
}

// =====================================================================================================
// Play
// =====================================================================================================

void MirrorUniverse::onEvent(const GameEvent& ev, const Game&) {
    switch (ev.type) {
    case GameEvent::Clear: {
        // the cubes shatter into shards that drift back into the room, glinting, and dissolve
        for (auto& c : ev.cells) {
            const vec3 w = layout::cellPos((float)c.x, (float)c.y);
            const vec3 tint = tintOf(c.type);
            for (int k = 0; k < 6; k++) {
                Shard s;
                s.p = vec3(w.x + rng_.range(-0.28f, 0.28f), w.y + rng_.range(-0.28f, 0.28f), CUBE_Z + rng_.range(-0.2f, 0.2f));
                s.v = vec3((s.p.x - w.x) * 6.f + rng_.range(-1.2f, 1.2f), rng_.range(0.4f, 3.2f), -rng_.range(1.5f, 4.f));
                s.axis = normalize(vec3(rng_.range(-1.f, 1.f), rng_.range(-1.f, 1.f), rng_.range(-1.f, 1.f)));
                s.tint = tint;
                s.spin = rng_.range(3.f, 8.f) * (rng_.uniform() < 0.5f ? -1.f : 1.f);
                s.ang = rng_.range(0.f, TAU);
                s.t = 0.f;
                s.life = rng_.range(0.38f, 0.5f);
                s.size = rng_.range(0.1f, 0.2f);
                s.delay = std::fabs(c.x - 4.5f) * 0.008f;
                s.col = k == 0 ? c.x : -1;
                s.row = c.y;
                shards_.push_back(s);
            }
        }
        for (int i = 0; i < MIRRORS; i++) sheen(i, ev.count >= 4 ? 1.f : 0.55f);
        if (ev.count >= 4 && spinT_ > 4.f) spinT_ = 0.f;
        break;
    }
    case GameEvent::TopOut: {
        overT_ = 0.f;
        overTop_ = Game::H;
        for (auto& c : ev.cells) overTop_ = std::min(overTop_, c.y);
        break;
    }
    default: break;
    }
}

void MirrorUniverse::cube(std::vector<Inst>& out, const vec3& c, float half, const float q[4], const vec3& tint,
                          float kind, float alpha, float flash, float frost) {
    if (alpha <= 0.003f) return;
    Inst in = {{c.x, c.y, c.z, half}, {q[0], q[1], q[2], q[3]}, {tint.x, tint.y, tint.z, kind}, {alpha, flash, frost, 0.f}};
    out.push_back(in);
}

void MirrorUniverse::buildCubes(const Game& g) {
    world_.clear();
    ui_.clear();
    unsigned char board[20][Game::W][4];
    std::memset(board, 0, sizeof(board));
    vec3 colSum[Game::W];
    int colN[Game::W];
    float colTop[Game::W];
    for (int x = 0; x < Game::W; x++) { colSum[x] = vec3(0.f); colN[x] = 0; colTop[x] = -99.f; }
    std::fill(fall_, fall_ + 16, 0.f);
    bool piece = false;
    auto mark = [&](int x, int y, const vec3& t, int a) {
        const int j = Game::H - 1 - y;
        if (j < 0 || j >= 20 || x < 0 || x >= Game::W) return;
        for (int k = 0; k < 3; k++) {
            const float v = k == 0 ? t.x : k == 1 ? t.y : t.z;
            board[j][x][k] = (unsigned char)(255.f * std::sqrt(saturate(v)));
        }
        board[j][x][3] = (unsigned char)a;
    };
    if (!bare_) {
        for (int y = Game::HIDDEN; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) {
                const Cell& c = g.cell(x, y);
                if (c.type < 0) continue;
                const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
                float frost = 0.f;
                if (overT_ >= 0.f) frost = saturate((overT_ - (y - overTop_) * 0.06f) / 0.5f);
                cube(world_, vec3(p.x, p.y, CUBE_Z), CUBE_HALF, QID, tintOf(c.type), 0.f, 1.f, 0.f, frost);
                // (the lower cells light the floor most)
                const float wgt = 1.f / (1.f + 0.25f * (p.y + 9.5f)) * (1.f - frost * 0.7f);
                colSum[x] += tintOf(c.type) * wgt;
                colN[x]++;
                colTop[x] = std::max(colTop[x], p.y + 0.5f);
                // (frosted in the mirrors too)
                mark(x, y, lerp(tintOf(c.type), tintOf(c.type) * 0.12f + vec3(0.22f), 0.85f * frost), 255);
            }
        if (g.hasPiece() && !g.over()) {
            const Piece& p = g.piece();
            int cells[4][2];
            g.pieceCells(p, cells);
            Piece gp = p;
            gp.y = g.ghostY();
            const vec3 tint = tintOf(p.type);
            if (gp.y > p.y) {
                int gc[4][2];
                g.pieceCells(gp, gc);
                for (int i = 0; i < 4; i++) {
                    if (gc[i][1] < Game::HIDDEN) continue;
                    const vec3 w = layout::cellPos((float)gc[i][0], (float)gc[i][1]);
                    cube(ui_, vec3(w.x, w.y, CUBE_Z), CUBE_HALF, QID, tint, 1.f, 1.f, 0.f, 0.f);
                }
            }
            const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
            vec3 pc(0.f);
            for (int i = 0; i < 4; i++) {
                const vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
                pc += w * 0.25f;
            }
            // a new piece (none the frame before, or far above the last): it comes in over a fifth of a second
            if (lastPieceY_ < -50.f || pc.y > lastPieceY_ + 2.5f) spawnT_ = 0.f;
            lastPieceY_ = pc.y;
            const float born = smoothstepf(0.f, 0.2f, spawnT_);
            piece = true;
            fallTint_ = tint;
            for (int i = 0; i < 4; i++) {
                if (cells[i][1] < Game::HIDDEN - 1) continue;
                const vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
                cube(world_, vec3(w.x, w.y, CUBE_Z), CUBE_HALF, QID, tint, 2.f, born, 0.f, 0.f);
                mark(cells[i][0], (int)std::lround(cells[i][1] + dy), tint, 128);
                const float at[4] = {w.x, w.y, CUBE_Z, born};
                std::copy(at, at + 4, fall_ + i * 4);
                // its light in the room counted as the stack's, cell by cell, at its place: when it settles the light
                // is the same (no separate light to go out or move away)
                const int cx = cells[i][0];
                if (cx >= 0 && cx < Game::W) {
                    const float wgt = 1.f / (1.f + 0.25f * (w.y + 9.5f)) * born;
                    colSum[cx] += tint * wgt;
                    colN[cx]++;
                    colTop[cx] = std::max(colTop[cx], w.y + 0.5f);
                }
            }
        }
        auto preview = [&](int type, const vec3& center, float sc, float alpha) {
            if (type < 0) return;
            Piece p{type, 0, 0, 0};
            int cells[4][2];
            g.pieceCells(p, cells);
            float minx = 9, maxx = -9, miny = 9, maxy = -9;
            for (auto& c : cells) {
                minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
                miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
            }
            for (int i = 0; i < 4; i++) {
                const vec3 pos(center.x + (cells[i][0] - (minx + maxx) * 0.5f) * sc,
                               center.y - (cells[i][1] - (miny + maxy) * 0.5f) * sc, CUBE_Z * sc);
                cube(ui_, pos, CUBE_HALF * sc, QID, tintOf(type), 3.f, alpha, 0.f, 0.f);
            }
        };
        preview(g.holdType(), layout::HOLD_CENTER, layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f);
        for (int i = 0; i < 3; i++)
            if (g.next(i) >= 0) preview(g.next(i), layout::nextCenter(i), layout::previewScale(i), 1.f);
    }
    // the shards
    for (const Shard& s : shards_) {
        if (s.t < s.delay) {
            // (whole until it shatters: the row breaks from its middle to its ends)
            if (s.col >= 0 && !bare_) {
                const vec3 w = layout::cellPos((float)s.col, (float)s.row);
                cube(world_, vec3(w.x, w.y, CUBE_Z), CUBE_HALF, QID, s.tint, 0.f, 1.f, 0.f, 0.f);
                mark(s.col, s.row, s.tint, 255);
            }
            continue;
        }
        const float u = saturate((s.t - s.delay) / s.life);
        float q[4];
        quatAxis(s.axis, s.ang, q);
        const float alpha = std::pow(1.f - u, 1.4f);
        cube(world_, s.p, s.size * (1.f - 0.4f * u), q, s.tint, 4.f, alpha, 0.22f * std::sin(u * PI), 0.f);
    }
    if (!piece) lastPieceY_ = -99.f;
    for (int x = 0; x < Game::W; x++) {
        const float k = colN[x] > 0 ? std::min(1.f, 0.35f + 0.65f * std::sqrt(colN[x] / 6.f)) : 0.f;
        const vec3 c = colN[x] > 0 ? colSum[x] * (k / std::max(1e-3f, colSum[x].x + colSum[x].y + colSum[x].z) * 1.6f) : vec3(0.f);
        // (eased: a piece settling, a row cleared change the light on the floor softly, never at once)
        const float e = colInit_ ? 1.f - std::exp(-lightDt_ * 5.f) : 1.f;
        colLight_[x * 4 + 0] += (c.x - colLight_[x * 4 + 0]) * e;
        colLight_[x * 4 + 1] += (c.y - colLight_[x * 4 + 1]) * e;
        colLight_[x * 4 + 2] += (c.z - colLight_[x * 4 + 2]) * e;
        colLight_[x * 4 + 3] += (colTop[x] - colLight_[x * 4 + 3]) * e;
    }
    colInit_ = true;
    glBindTexture(GL_TEXTURE_2D, boardTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, Game::W, 20, GL_RGBA, GL_UNSIGNED_BYTE, board);
    glBindTexture(GL_TEXTURE_2D, boardLin_);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, Game::W, 20, GL_RGBA, GL_UNSIGNED_BYTE, board);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

// =====================================================================================================
// The mirrors
// =====================================================================================================

// The drop's two colors at a beat: one a side, swapping on each bar in a quarter of a beat, a soft breath on each beat.
vec3 MirrorUniverse::edgeAt(int side, double beat) const {
    const double bar = beat / 4.0, b = std::floor(bar);
    const long n = (long)b;
    const float in = smoothstepf(0.f, 0.0625f, (float)(bar - b));
    const vec3 c = lerp(pair_[(side + n + 1) & 1], pair_[(side + n) & 1], in);
    const float f = (float)(beat - std::floor(beat));
    // (half way the two would add up to a pale flash: a little less light then)
    return c * (1.f - 1.4f * in * (1.f - in)) * (0.55f + 0.75f * smoothstepf(0.f, 0.12f, f) * std::exp(-2.2f * f));
}

void MirrorUniverse::updateMirrors(float dt, float wdt) {
    // each on its own slow curves (their reach follows the energy), turned to show the stack (its normal halves the
    // angle between the camera and the stack), hardly rolling
    path_ += wdt * (0.05f + 0.1f * reach_);
    const float s = (float)path_;
    const float w = 0.6f + 0.6f * reach_;
    spinT_ += dt;
    const float ez = eye_.z;
    // where they float: on screen (board units), and their depth
    const Hang& H = upright_ ? UPRIGHT : WIDE;
    const float k = move_.s;
    // the corridor: its axis, swaying with the bars; the front mirror leaning a little against the other: it bends
    const double t8 = beat_ / 32.0 * TAU;
    const float sway = 0.03f * (float)std::sin(t8), lift = 0.02f * (float)std::sin(t8 * 2.0 + 0.6);
    const float bend = 0.012f * (float)std::sin(t8 * 2.0 + 1.1);
    for (int i = 0; i < MIRRORS; i++) {
        Mirror& m = mir_[i];
        const int side = i / 2, back = i & 1;
        const float sd = side ? 1.f : -1.f, ph = i * 1.9f;
        const float z0 = H.place[i][2], f0 = (ez - z0) / ez;
        vec3 c(H.place[i][0] * f0 + 0.9f * w * std::sin(0.43f * s + ph), H.place[i][1] * f0 + 0.5f * w * std::sin(0.61f * s + ph * 1.7f),
               z0 + 1.2f * w * std::sin(0.29f * s + ph * 0.6f));
        const vec3 n0 = normalize(normalize(eye_ - c) + normalize(vec3(0.f, -5.f + 0.35f * c.y, CUBE_Z) - c));
        float yaw = std::atan2(n0.x, n0.z) + 0.03f * std::sin(0.37f * s + ph), pitch = std::asin(n0.y);
        float roll = 0.035f * std::sin(0.31f * s + ph * 1.3f);
        const float o = 0.09f * (back * 2 + side);
        if (spinT_ < 4.f) yaw += TAU * smoothstepf(0.f, 1.f, (spinT_ - 0.2f * i) / 2.6f) * (1.f - k);
        // face to face
        if (k > 0.f) {
            const float yb = -sd * (H.yaw + sway), pb = H.pitch + lift;
            const vec3 nb(std::sin(yb) * std::cos(pb), std::sin(pb), std::cos(yb) * std::cos(pb));
            const float fb = (ez - H.z) / ez;
            const vec3 cb(sd * H.x * fb, H.y * fb, H.z);
            const vec3 cd = back ? cb : cb + nb * H.gap;
            const float yd = back ? yb : yb - sd * (PI + bend), pd = back ? pb : -pb;
            // (the front one swings out toward us on its way)
            c = lerp(c, cd, k);
            c.z += back ? 0.f : 3.f * std::sin(PI * k);
            yaw = lerpf(yaw, yd, k);
            pitch = lerpf(pitch, pd, k);
            roll *= 1.f - k;
        }
        const float away = 1.f - smoothstepf(o, o + 0.5f, arrive_) + smoothstepf(o, o + 0.5f, leave_);
        c.y += 30.f * away;
        const vec3 n(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch));
        const vec3 r(std::cos(yaw), 0.f, -std::sin(yaw)), u = cross(n, r);
        m.c = c;
        m.n = n;
        m.r = r * std::cos(roll) + u * std::sin(roll);
        m.u = u * std::cos(roll) - r * std::sin(roll);
        if (m.sheenT < 1.f) m.sheenT = std::min(1.f, m.sheenT + dt / 0.95f);
    }
}

// =====================================================================================================
// Text
// =====================================================================================================

// The HUD's panels (its lettering: hudLine, the host letters it).
void MirrorUniverse::drawHud(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    const VariantDef& V = VARIANTS[variant_];
    const float bridge = saturate(bridge_.amount);
    const vec3 haloS = ugl::toSrgb(lerp(lin(V.halo), bridge_.color, bridge));
    const vec3 accS = ugl::toSrgb(lerp(lin(V.hudAccent), bridge_.ink, bridge));
    glUseProgram(progPanel_);
    set2f(progPanel_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    for (const HudRect& r : panels) {
        const float q[12] = {r.x, r.y, r.x + r.w, r.y, r.x + r.w, r.y + r.h, r.x, r.y, r.x + r.w, r.y + r.h, r.x, r.y + r.h};
        glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STREAM_DRAW);
        const vec3 c = r.custom ? r.color : r.accent ? accS : haloS;
        const float a = saturate(r.accent ? r.alpha * 0.35f : r.alpha * 0.9f);
        glUniform4f(ugl::U(progPanel_, "uColor"), c.x * a, c.y * a, c.z * a, a);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
}

// The HUD in Manrope, lettered by the host (text.hpp): light figures, widely tracked small capitals for the labels,
// each line on a soft halo of the room's tone; the section and the notices in the variant's accent.
void MirrorUniverse::hudLine(const HudText& h, text::Line& out) {
    const VariantDef& V = VARIANTS[variant_];
    text::Font* light = text::font(FONT_LIGHT);
    text::Font* med = text::font(FONT_MED);
    const float bridge = saturate(bridge_.amount);
    const vec3 ink = ugl::toSrgb(lerp(lin(V.ink), bridge_.ink, bridge));
    const vec3 acc = ugl::toSrgb(lerp(lin(V.hudAccent), bridge_.ink, bridge));
    const float s = height_ / 1080.f;
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a bias on the old distance field (8 px of spread at 64 px), in em
    constexpr float BIAS = 255.f / 16.f / 64.f;
    float bias = 0.f;
    auto put = [&](text::Font* f, const std::string& t, float size, float track, float dy, const vec3& c, float a, float b) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
        bias = b;
    };
    switch (h.role) {
    case HUD_UNIVERSE: {
        // the name in Medium, the variant in Light and the accent after it
        std::string name, var;
        text::splitUniverse(h.text, name, var);
        const float sz = base * 0.8f, tr = base * 0.34f, vsz = base * 0.66f, vtr = base * 0.26f;
        const float a = saturate(0.35f + h.alpha * 1.6f);
        put(med, name, sz, tr, 0.f, ink, a, 0.f);
        if (!var.empty()) {
            out.add("", med, base, ink, (base * 0.9f - tr) / base); // the gap
            // its cap line (sz - vsz) * 0.7 lower (Manrope's capitals: 0.527 of its size)
            out.add(var, light, vsz, acc, vtr / vsz, a * 0.9f).dy = (0.7f - 0.527f) * (sz - vsz);
            bias = 0.06f; // its small Light letters, crisper than they were, a touch firmer
        }
        break;
    }
    case HUD_TITLE: put(light, h.text, base * 1.05f, base * 0.02f, 0.f, ink, h.alpha * 1.3f, 0.02f); break;
    case HUD_INFO: put(light, h.text, base * 0.78f, base * 0.08f, 0.f, ink, alpha * 0.85f, 0.04f); break;
    case HUD_SECTION: put(med, text::upper(h.text), base * 0.8f, base * 0.4f, 0.f, acc, 0.2f + h.alpha * 1.9f, 0.f); break;
    case HUD_LABEL: put(med, text::upper(h.text), base * 0.68f, base * 0.3f, base * 0.04f, ink, alpha * 0.85f, 0.f); break;
    case HUD_VALUE: put(light, h.text, base * 1.1f, base * 0.03f, 0.f, ink, alpha, 0.03f); break;
    case HUD_NOTICE: put(med, h.text, base * 0.95f, base * 0.1f, 0.f, acc, alpha, 0.f); break;
    case HUD_KEY: put(med, h.text, base * 0.85f, 0.f, 0.f, ink, alpha, 0.f); break;
    case HUD_TOAST: put(light, text::upper(h.text), base * 1.25f, base * 0.34f, -base * 0.1f, ink, alpha, 0.04f); break;
    case HUD_TOAST_SUB: put(med, h.text, base * 0.85f, base * 0.12f, 0.f, acc, alpha, 0.f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(light, h.text, base * 1.1f, base * 0.12f, -base * 0.1f, ink, alpha, 0.04f);
        else put(light, h.text, base * 0.85f, base * 0.04f, 0.f, h.accent ? acc : ink, alpha, 0.03f);
        break;
    default: put(light, h.text, base * 0.82f, base * 0.04f, 0.f, h.accent ? acc : ink, alpha, 0.03f); break;
    }
    // a soft halo of the room's tone under the letters (bias .24, softness .3 on the old field), then the fill
    out.look.weight = bias * BIAS;
    out.look.shadow = ugl::toSrgb(lerp(lin(V.halo), bridge_.color, bridge));
    out.look.shadowA = 0.7f;
    out.look.shadowW = 0.24f * BIAS;
    out.look.shadowSoft = 0.3f * BIAS;
}

// =====================================================================================================
// Frame
// =====================================================================================================

void MirrorUniverse::drawCubes(const std::vector<Inst>& v) {
    if (v.empty()) return;
    glBindVertexArray(cubeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Inst), v.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, cubeVerts_, (GLsizei)v.size());
}

void MirrorUniverse::render(const Frame& f, GLuint fbo) {
    lightDt_ = std::min(f.dt, 0.1f);
    if (worldRescaled()) resize(width_, height_); // (the world's buffers at its share of the resolution)
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    bare_ = f.bare;
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f) {
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.3f, slow_);
    time_ += f.paused ? 0.f : dt;

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    const bool playing = overT_ < 0.f;
    if (!f.paused) move_.move(music.inDrop && playing, music, playing, dt);
    beat_ = music.hasSong ? music.beat : time_ * 2.0;
    dropK_ = move_.s;
    energy_ = approach(energy_, saturate(music.energy), 0.4f, dt);
    reach_ = approach(reach_, saturate(0.15f + 0.45f * energy_ + 0.25f * wm + 0.35f * wp), 0.15f, dt);
    for (Shard& s : shards_) {
        s.t += dt;
        if (s.t < s.delay) continue;
        s.v.y -= 9.f * dt;
        s.p += s.v * dt;
        s.v *= std::exp(-1.5f * dt);
        s.ang += s.spin * dt;
    }
    shards_.erase(std::remove_if(shards_.begin(), shards_.end(), [](const Shard& s) { return s.t > s.delay + s.life; }), shards_.end());

    // ---- The palette (eased per variant), the drop's scheme blended in.
    const VariantDef& V = VARIANTS[variant_];
    const float dk = smoothstepf(0.f, 1.f, dropK_);
    // the drop's two colors: half the pieces in one, half in the other, swapping on each bar in about a tenth of a second
    pair_[0] = lin(V.pair[0]);
    pair_[1] = lin(V.pair[1]);
    const long bar = (long)std::floor(beat_ / 4.0 + 1e-4);
    for (int g = 0; g < 2; g++) {
        const vec3 to = pair_[(g + bar) & 1];
        bich_[g] = bichK_ <= 0.001f ? to : lerp(bich_[g], to, 1.f - std::exp(-dt * 24.f));
    }
    // (in on its very first beat, at once; back over a second)
    bichK_ = music.inDrop && playing ? std::min(1.f, bichK_ + dt / 0.06f) : std::max(0.f, bichK_ - dt / 1.2f);
    emit_ = 0.62f + 0.04f * wm + 0.05f * wp;
    glow_ = 0.9f + 0.15f * wm + 0.15f * wp;
    // (a chorus, a peak: the glow a little higher on the wall)
    const float up = 0.86f + 0.12f * wm + 0.1f * wp;
    vec3 tgt[9] = {lerp(lin(V.washA), lin(V.dWashA), dk) * (V.washAK * up * (1.f - 0.35f * dk)), lerp(lin(V.washB), lin(V.dWashB), dk) * (V.washBK * up * (1.f - 0.15f * dk)),
                   lerp(lin(V.top), lin(V.dTop), dk) * (V.topK * (1.f - 0.2f * dk)), lin(V.openA) * 1.1f, lin(V.openB) * 0.6f, lin(V.sun) * V.sunK,
                   lin(V.floor), lin(V.panel), lin(V.top) * V.topK * 0.6f};
    // slow motion: a cooler hour
    for (int i = 0; i < 6; i++) tgt[i] = lerp(tgt[i], tgt[i] * vec3(0.62f, 0.85f, 1.2f), slow_);
    const float pr = palSet_ ? 1.f - std::exp(-2.5f * dt) : 1.f;
    palSet_ = true;
    vec3* cur[9] = {&washA_, &washB_, &washT_, &openA_, &openB_, &keyCol_, &floor_, &panelCol_, &haze_};
    for (int i = 0; i < 9; i++) *cur[i] = lerp(*cur[i], tgt[i], pr);
    const vec3 keyDir = normalize(vec3(-0.766f, 0.27f, 0.6f));

    arrive_ = smoothstepf(0.f, 0.85f, f.setup);
    leave_ = smoothstepf(0.f, 0.85f, f.teardown);
    lit_ = smoothstepf(0.f, 0.55f, f.setup) * (1.f - smoothstepf(0.35f, 0.95f, f.teardown));
    updateMirrors(dt, wdt);
    buildCubes(game);
    spawnT_ += dt;
    const float bridgeK = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    const float mirVis = 1.f - smoothstepf(0.f, 0.6f, bridgeK);
    const float aspect = (float)width_ / height_;
    const Hang& H = upright_ ? UPRIGHT : WIDE;
    // the edges' light: hardly there out of the drop, rising as the mirrors come together
    const vec3 calmEdge = (openA_ * 0.02f + openB_ * 0.02f + washT_ * 0.12f);
    const float ek = smoothstepf(0.35f, 1.f, dropK_);
    // (on the hit the light enters the corridor and runs down it, a quarter of a beat a turn)
    lightIn_ = move_.on ? move_.since * std::clamp(music.bpm, 40.f, 220.f) / 60.f : lightIn_ + dt * 2.f;
    vec3 edge[2][ORDERS];
    for (int s = 0; s < 2; s++)
        for (int k = 0; k < ORDERS; k++) {
            const float in = 0.25f + 0.75f * (move_.on || move_.how == DropMove::BACK ? smoothstepf(0.f, 0.55f, lightIn_ - k * 0.25f + 0.1f) : 0.f);
            edge[s][k] = lerp(calmEdge, edgeAt(s, beat_ - k * 0.25) * 1.2f, ek * in) * (s < H.sides ? lit_ : 0.f);
        }

    auto lights = [&](GLuint p) {
        // (the setup brings the room's light up; the teardown takes it down)
        const float room = 0.12f + 0.88f * lit_;
        set3f(p, "uKeyDir", keyDir);
        set3f(p, "uKeyCol", keyCol_ * lit_);
        set3f(p, "uWashA", washA_ * lit_);
        set3f(p, "uWashB", washB_ * lit_);
        set3f(p, "uWashT", washT_ * room);
        set3f(p, "uOpenA", openA_ * room);
        set3f(p, "uOpenB", openB_ * room);
        set3f(p, "uFloor", floor_);
        set3f(p, "uPanelMin", PANEL_MIN);
        set3f(p, "uPanelMax", PANEL_MAX);
        set3f(p, "uPanelCol", panelCol_);
        set1f(p, "uPanelTrans", bare_ ? 1.f : lerpf(0.16f, 1.f, bridgeK));
        set3f(p, "uEye", eye_);
    };
    auto sceneUniforms = [&](GLuint p) {
        glUseProgram(p);
        lights(p);
        set2f(p, "uRes", (float)wW_, (float)wH_);
        set1f(p, "uTanH", tanH_);
        set1f(p, "uAspect", aspect);
        set1f(p, "uPxA", 2.f * tanH_ / wH_);
        set1f(p, "uBoardOn", bare_ ? 0.f : 1.f - bridgeK);
        glUniform4fv(ugl::U(p, "uFall"), 4, fall_);
        set3f(p, "uFallTint", fallTint_);
        set1f(p, "uEmitR", emit_ * 1.1f);
        set1f(p, "uPanelTransR", 0.72f);
        set1f(p, "uGlow", bare_ ? 0.f : glow_ * (1.f - bridgeK));
        set1f(p, "uHazeK", 0.0035f);
        set3f(p, "uHaze", haze_ * lit_);
        set3f(p, "uBridgeCol", bridge_.color);
        set1f(p, "uBridge", bridgeK);
        float mc[3 * MIRRORS], mr[3 * MIRRORS], mu[3 * MIRRORS], mn[3 * MIRRORS], on[MIRRORS], sh[MIRRORS];
        for (int i = 0; i < MIRRORS; i++) {
            const Mirror& m = mir_[i];
            const vec3* src[4] = {&m.c, &m.r, &m.u, &m.n};
            float* dst[4] = {mc, mr, mu, mn};
            for (int k = 0; k < 4; k++) { dst[k][i * 3] = src[k]->x; dst[k][i * 3 + 1] = src[k]->y; dst[k][i * 3 + 2] = src[k]->z; }
            on[i] = i / 2 < H.sides ? mirVis : 0.f;
            sh[i] = m.sheenT < 1.f ? m.sheenT * std::min(1.f, m.sheenAmp + 0.3f) : 0.f;
        }
        glUniform3fv(ugl::U(p, "uMirC"), MIRRORS, mc);
        glUniform3fv(ugl::U(p, "uMirR"), MIRRORS, mr);
        glUniform3fv(ugl::U(p, "uMirU"), MIRRORS, mu);
        glUniform3fv(ugl::U(p, "uMirN"), MIRRORS, mn);
        glUniform1fv(ugl::U(p, "uMirOn"), MIRRORS, on);
        glUniform1fv(ugl::U(p, "uSheen"), MIRRORS, sh);
        set2f(p, "uMirHalf", H.hw, H.hh);
        const float e2[6] = {edge[0][0].x, edge[0][0].y, edge[0][0].z, edge[1][0].x, edge[1][0].y, edge[1][0].z};
        glUniform3fv(ugl::U(p, "uEdge"), 2, e2);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, boardLin_);
        set1i(p, "uBoardLin", 1);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, boardTex_);
        set1i(p, "uBoard", 0);
    };

    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    // ---- The room.
    roomT_.bind();
    sceneUniforms(progRoom_);
    glUniform4fv(ugl::U(progRoom_, "uCol"), Game::W, colLight_);
    ugl::drawFullscreen();

    // ---- The mirrors, a side at a time, over its part of the screen.
    if (mirVis > 0.001f) {
        sceneUniforms(progMirror_);
        set1i(progMirror_, "uSamples", gfx::effectsLow() ? 1 : 4);
        set1i(progMirror_, "uOrders", gfx::effectsLow() ? 16 : 26);
        const float mini = bare_ ? 0.f : smoothstepf(0.88f, 0.985f, dropK_);
        set1f(progMirror_, "uMiniS", H.mini);
        set1f(progMirror_, "uMiniTop", std::min(11.5f, (2.f * H.hh - 0.6f) / H.mini - 10.f));   // (nothing of it over the glass)
        set1f(progMirror_, "uShow", mirVis);
        set1f(progMirror_, "uSheenK", 1.f - smoothstepf(0.f, 0.5f, dropK_));
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_SCISSOR_TEST);
        for (int s = 0; s < H.sides; s++) {
            float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
            for (int i = s * 2; i < s * 2 + 2; i++)
                for (int k = 0; k < 4; k++) {
                    const Mirror& m = mir_[i];
                    const vec4 h = vp_ * vec4(m.c + m.r * ((k & 1) ? H.hw : -H.hw) + m.u * ((k & 2) ? H.hh : -H.hh), 1.f);
                    const float iw = 1.f / std::max(0.5f, h.w), sx = (h.x * iw * 0.5f + 0.5f) * wW_, sy = (h.y * iw * 0.5f + 0.5f) * wH_;
                    x0 = std::min(x0, sx); x1 = std::max(x1, sx); y0 = std::min(y0, sy); y1 = std::max(y1, sy);
                }
            const int ix0 = std::max(0, (int)std::floor(x0) - 3), iy0 = std::max(0, (int)std::floor(y0) - 3);
            const int ix1 = std::min(wW_, (int)std::ceil(x1) + 3), iy1 = std::min(wH_, (int)std::ceil(y1) + 3);
            if (ix1 <= ix0 || iy1 <= iy0) continue;
            glViewport(ix0, iy0, ix1 - ix0, iy1 - iy0);
            glScissor(ix0, iy0, ix1 - ix0, iy1 - iy0);
            set4f(progMirror_, "uUvRect", (float)ix0 / wW_, (float)iy0 / wH_, (float)(ix1 - ix0) / wW_, (float)(iy1 - iy0) / wH_);
            set1i(progMirror_, "uSide", s);
            const Mirror &a = mir_[s * 2], &b = mir_[s * 2 + 1];
            const vec3 at = lerp(b.c, a.c, 0.4f) + b.u * (-H.hh + 0.3f + 10.f * H.mini);   // (standing in the glass)
            set4f(progMirror_, "uMini", at.x, at.y, at.z, mini);
            glUniform3fv(ugl::U(progMirror_, "uLine"), ORDERS, &edge[s][0].x);
            ugl::drawFullscreen();
        }
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
    }
    glBindTexture(GL_TEXTURE_2D, roomT_.tex);
    glGenerateMipmap(GL_TEXTURE_2D);

    // ---- The glass (multisampled), over the room.
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    glViewport(0, 0, width_, height_);
    glClearDepth(1.0);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(progCopy_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, roomT_.tex);
    set1i(progCopy_, "uTex", 0);
    ugl::drawFullscreen();
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glUseProgram(progCube_);
    lights(progCube_);
    setMat(progCube_, "uVP", vp_);
    set2f(progCube_, "uRes", (float)width_, (float)height_);
    set1f(progCube_, "uEmit", emit_);
    set3f(progCube_, "uInk", bridge_.ink);
    set1f(progCube_, "uBridge", bridgeK);
    set1i(progCube_, "uScene", 0);
    drawCubes(world_);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    drawCubes(ui_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);

    // ---- Resolve, then the frame.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneT_.fbo);
    glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progFinal_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, roomT_.tex);
    set1i(progFinal_, "uRoom", 1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progFinal_, "uSceneT", 0);
    const vec2 a = project(vec3(PANEL_MIN.x, PANEL_MIN.y, 0.f)), b = project(vec3(PANEL_MAX.x, PANEL_MAX.y, 0.f));
    set4f(progFinal_, "uWell", a.x / width_, 1.f - a.y / height_, b.x / width_, 1.f - b.y / height_);
    set1f(progFinal_, "uBloom", 0.45f);
    set1f(progFinal_, "uSlow", slow_ * 0.35f);
    set3f(progFinal_, "uSlowTint", vec3(0.82f, 0.9f, 1.08f));
    set1f(progFinal_, "uDim", dimT_);
    set1f(progFinal_, "uFade", saturate(f.fade));
    ugl::drawFullscreen();

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawHud(f.panels);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const UniverseEntry& universe_mirror() {
    static const UniverseEntry e{
        "MIRROR", "glass cubes in a softly lit, liminal room, among floating mirrors that reflect them and open endless corridors on the drop",
        [] { return std::unique_ptr<Universe>(new MirrorUniverse()); },
        // Calm, spacious songs suit the quiet room best; it fits most songs.
        [](const SongLook& l) { return 0.85f + 0.2f * (1.f - l.density) + 0.1f * l.airWeight; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
