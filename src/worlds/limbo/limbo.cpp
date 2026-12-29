// LIMBO: a monochrome world of silhouettes in fog.
//
// One world: black shapes at four depths (a windmill and a church far off, the forest's edge, a bare tree and
// someone small with a lantern, the big tree) in a luminous fog, a black bank and a bough out of focus framing the
// picture; the pieces deep black silhouettes, one per piece; each cleared row adds something to the landscape. Each
// variant has its light: where the sun stands, what drifts in the air.
//
// The fog has a body: banks drift between the depths, the light comes through the trees in shafts, the shapes near the
// sun are lit at their edges.
//
// The drop is an eclipse, foreseen (DropMove on MusicState::toDrop): the moon comes over the sun in the last beats, is
// on it at the hit, and the night runs outward from it through the fog, turning the silhouettes and the pieces pale as
// it passes: the picture's negative, for the whole section, under a corona whose shafts breathe with the music. Then the
// night draws back into the sun and the moon goes on its way.
//
// A frame: every silhouette's coverage, one channel per depth (their maximum); a small copy of it for the shafts; the
// fog's banks; then one pass for the whole scene, day and night at once; the flakes, the pieces.
#include "universes/limbo/limbo.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "layout.hpp"
#include "text.hpp"
#include "universes/limbo/shaders.hpp"
#include "universes/registry.hpp"

namespace {
// Lato Regular (labels, numbers) and EB Garamond Italic (the song, the section, the celebrations), SIL Open Font
// License, see OFL-Lato.txt and OFL-EBGaramond.txt.
const unsigned char FONT_SANS[] = {
#include "universes/limbo/Lato-Regular.ttf.inc"
};
const unsigned char FONT_SERIF[] = {
#include "universes/limbo/EBGaramond12-Italic.ttf.inc"
};

namespace shaders = limbo_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
vec3 lin(unsigned v) { return ugl::toLinear(hex(v)); }
vec2 V2(float x, float y) { return vec2{x, y}; }
vec2 mad(vec2 a, vec2 d, float s) { return {a.x + d.x * s, a.y + d.y * s}; }

enum Air { AIR_ASH, AIR_DUST, AIR_MIST, AIR_FIREFLY, AIR_EMBER, AIR_SNOW };
// The moods: the fog near the ground and overhead, the light, the silhouettes, a lantern's light, the lettering's
// accent; the same by night (the drop); the sun: its place (board units), its radius, its halo's reach, how bright its
// halo and its disk are; how thick the ground's fog lies; what drifts in the air.
struct Mood {
    const char* name;
    unsigned lo, hi, light, sil, lamp, accent;
    unsigned nLo, nHi, nLight, nSil, nAccent;
    float sunX, sunY, sunR, halo, glow, nGlow, disk;
    float bank;
    int air;
    bool dark;
    unsigned cold; // the slow motion's light
};
const Mood MOODS[] = {
    // ash falling under a white sun
    {"ASH", 0xb9bbbd, 0x93979b, 0xffffff, 0x050506, 0xfff4e4, 0x3d4246, 0x26292d, 0x0a0b0d, 0xdfe6ec, 0xf2f3f2, 0xffffff,
     0.f, 3.2f, 1.9f, 9.5f, 0.42f, 0.17f, 0.42f, 1.f, AIR_ASH, false, 0xbcc6d6},
    // the last of the day: a warm low light on the left
    {"DUSK", 0xc9ab98, 0x7c6c73, 0xffd9b0, 0x0a0607, 0xffd9a8, 0x6e3f2e, 0x3a2a30, 0x0d090d, 0xffcfae, 0xf6e6da, 0xffd9b8,
     -14.6f, 1.6f, 1.8f, 11.f, 0.5f, 0.17f, 0.8f, 0.85f, AIR_DUST, false, 0xc4c2d8},
    // a cold wet moor, the fog lying thick
    {"MOOR", 0x9fb9c2, 0x3f5763, 0xe6fbff, 0x03080b, 0xe2f6fa, 0x1f4a5a, 0x1c343e, 0x05090c, 0xbfeaf4, 0xe2f2f4, 0xc8f0fa,
     13.8f, 4.4f, 1.4f, 11.f, 0.42f, 0.16f, 0.7f, 1.45f, AIR_MIST, false, 0xb0c4dc},
    // night already: a moon behind the well
    {"DEEP", 0x3e4950, 0x0b0f12, 0xc9dbe2, 0x010203, 0xffe9c0, 0xeef1f2, 0x141a1f, 0x020304, 0xa9cbe0, 0xd8e6ee, 0xe4f2fa,
     0.f, 3.2f, 1.6f, 9.f, 0.34f, 0.13f, 0.4f, 1.f, AIR_FIREFLY, true, 0x8ea2bc},
    // grey fog, and a low red sun, the only color
    {"EMBER", 0xb0a8a6, 0x5c5a5e, 0xff5a30, 0x080505, 0xff9a62, 0xa2341c, 0x2c2224, 0x080608, 0xff5c34, 0xf4e8e4, 0xff9a78,
     13.9f, -0.6f, 2.6f, 7.5f, 0.42f, 0.22f, 0.95f, 0.9f, AIR_EMBER, false, 0xbcc4d4},
    // snow light: a pale fog, graphic black
    {"PALE", 0xe6e8ea, 0xbcc1c6, 0xffffff, 0x0b0c0e, 0xfff6e6, 0x4a4f54, 0x23272c, 0x040506, 0xeef4ff, 0xffffff, 0xffffff,
     -14.2f, 3.4f, 1.6f, 12.f, 0.17f, 0.12f, 0.8f, 1.15f, AIR_SNOW, false, 0xc8d0de},
};
constexpr int MOOD_COUNT = (int)(sizeof(MOODS) / sizeof(MOODS[0]));
constexpr float NIGHT_OUT = 0.95f, NIGHT_BACK = 1.15f; // the night running out, drawing back (seconds)

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool LimboUniverse::init(int width, int height) {
    progSil_ = ugl::program(shaders::with(shaders::SIL_VS, shaders::WIND).c_str(), shaders::with(shaders::SIL_FS).c_str(), "limbo silhouettes");
    progGround_ = ugl::program(ugl::FULLSCREEN_VS, shaders::with(shaders::GROUND_FS).c_str(), "limbo ground");
    progFog_ = ugl::program(ugl::FULLSCREEN_VS, shaders::with(shaders::FOG_FS).c_str(), "limbo fog");
    progRays_ = ugl::program(ugl::FULLSCREEN_VS, shaders::with(shaders::RAYS_FS).c_str(), "limbo shafts");
    progScene_ = ugl::program(ugl::FULLSCREEN_VS, shaders::with(shaders::SCENE_FS).c_str(), "limbo scene");
    progPiece_ = ugl::program(shaders::with(shaders::CELL_VS).c_str(), shaders::with(shaders::PIECE_FS).c_str(), "limbo pieces");
    progMote_ = ugl::program(shaders::with(shaders::MOTE_VS, shaders::WIND).c_str(), shaders::MOTE_FS, "limbo motes");
    progFinal_ = ugl::program(ugl::FULLSCREEN_VS, shaders::FINAL_FS, "limbo final");
    progPanel_ = ugl::program(shaders::PANEL_VS, shaders::PANEL_FS, "limbo panel");
    noiseTex_ = ugl::bakeNoise("float hash(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }\n");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    auto instanced = [&](GLuint& vao, GLuint& vbo, int vec4s) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < vec4s; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)(sizeof(float) * 4 * vec4s), (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(stillVao_, stillVbo_, 3);
    instanced(movVao_, movVbo_, 3);
    instanced(cellVao_, cellVbo_, 2);
    instanced(moteVao_, moteVbo_, 3);
    glBindVertexArray(0);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void LimboUniverse::freeMasks() {
    if (maskFbo_) glDeleteFramebuffers(1, &maskFbo_);
    if (smallFbo_) glDeleteFramebuffers(1, &smallFbo_);
    glDeleteTextures(2, maskTex_);
    glDeleteTextures(2, smallTex_);
    maskFbo_ = smallFbo_ = 0;
}

void LimboUniverse::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    px_ = 2.f * hh / height_;
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);

    freeMasks();
    const int cut = gfx::effectsLow() ? 6 : 4;
    smallW_ = std::max(1, width_ / cut);
    smallH_ = std::max(1, height_ / cut);
    auto masks = [&](GLuint& fbo, GLuint* tex, int w, int h) {
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenTextures(2, tex);
        for (int i = 0; i < 2; i++) {
            glBindTexture(GL_TEXTURE_2D, tex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, tex[i], 0);
        }
        const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
        glDrawBuffers(2, both);
    };
    masks(maskFbo_, maskTex_, width_, height_);
    masks(smallFbo_, smallTex_, smallW_, smallH_);
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    fogT_.create(smallW_, smallH_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
    rayT_.create(smallW_, smallH_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    placeWorld();
}

LimboUniverse::~LimboUniverse() {
    freeMasks();
    sceneT_.destroy();
    fogT_.destroy();
    rayT_.destroy();
    glDeleteTextures(1, &noiseTex_);
    glDeleteTextures(1, &ridgeTex_);
    for (GLuint p : {progSil_, progGround_, progFog_, progRays_, progScene_, progPiece_, progMote_, progFinal_, progPanel_}) glDeleteProgram(p);
    for (GLuint v : {stillVao_, movVao_, cellVao_, moteVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, stillVbo_, movVbo_, cellVbo_, moteVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void LimboUniverse::setSong(const SongLook& t, float) {
    int v;
    if (t.variant >= 0) v = t.variant % MOOD_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.4f) v = 3;          // DEEP
        else if (t.hasSong && t.brightness > 0.68f) v = 5;               // PALE
        else v = (int)(h * MOOD_COUNT) % MOOD_COUNT;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % MOOD_COUNT;
    }
    variant_ = v;
    const uint64_t old = seed_;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0x1B0ull);
    if (old != seed_) placeWorld();
}

void LimboUniverse::setLevel(int level, float, float seconds, float) {
    level = std::clamp(level, 0, 2);
    if (level < 2) dropMode_ = false;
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
    lvDur_ = std::clamp(seconds, rising ? 1.5f : 3.5f, 7.f);
}

// The hit: the night leaves the sun (render), a gust, the birds of the forest take off.
void LimboUniverse::drop(float) {
    dropMode_ = true;
    gustGoal_ = 1.f;
    const float w = viewH_.x;
    takeOff(17, w * 0.68f, 3.5f, 1.f, 1.f);
    takeOff(15, -w * 0.62f, 3.5f, -1.f, 1.f);
}

vec2 LimboUniverse::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints LimboUniverse::hints() const {
    const Mood& V = MOODS[variant_];
    TransitionHints h;
    h.background = lin(V.lo) + lin(V.light) * (V.glow * 0.3f);
    h.light = !V.dark;
    h.ink = lin(V.sil);
    h.accent = V.dark ? lin(V.light) : lin(V.accent);
    h.styles = TS_LUMA | TS_INK;
    return h;
}

// =====================================================================================================
// Game events
// =====================================================================================================

// Keeps the pieces' ids in step with the board (a new board, or one changed behind our back, gets fresh ids).
void LimboUniverse::syncIds(const Game& g) {
    int wrong = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (ids_[y][x] != 0)) wrong++;
    if (!wrong) return;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if (g.cell(x, y).type < 0) ids_[y][x] = 0;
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

void LimboUniverse::onEvent(const GameEvent& ev, const Game&) {
    switch (ev.type) {
    case GameEvent::Lock:
    case GameEvent::Fill: {
        const int id = nextId_++;
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) ids_[c.y][c.x] = id;
        break;
    }
    case GameEvent::HardDrop: {
        // a breath of mist pushed out from under the piece, at its lowest cells
        int low = -1;
        for (auto& c : ev.cells) low = std::max(low, c.y);
        if (low < Game::HIDDEN) break;
        float x0 = 99.f, x1 = -99.f;
        for (auto& c : ev.cells)
            if (c.y == low) { x0 = std::min(x0, (float)c.x); x1 = std::max(x1, (float)c.x); }
        const vec3 a = layout::cellPos(x0, (float)low), b = layout::cellPos(x1, (float)low);
        for (int k = 0; k < 7; k++) {
            const float sgn = k % 2 ? 1.f : -1.f;
            motes_.push_back({V2(sgn > 0 ? b.x + 0.4f : a.x - 0.4f, a.y - 0.5f + rng_.range(0.f, 0.25f)), V2(sgn * rng_.range(0.8f, 1.8f), rng_.range(0.1f, 0.5f)),
                              rng_.range(0.22f, 0.4f), 0.3f, rng_.range(0.45f, 0.6f), 0.f, 0});
        }
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        for (auto& c : ev.cells) {
            if (c.y < Game::HIDDEN || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            const int id = ids_[c.y][c.x];
            int m = 0;
            if (id) {
                if (c.x > 0 && ids_[c.y][c.x - 1] == id) m |= 1;
                if (c.x < Game::W - 1 && ids_[c.y][c.x + 1] == id) m |= 2;
                if (c.y < Game::H - 1 && rows[c.y + 1] && ids_[c.y + 1][c.x] == id) m |= 4;
                if (c.y > 0 && rows[c.y - 1] && ids_[c.y - 1][c.x] == id) m |= 8;
                if ((m & 1) && (m & 4) && c.x > 0 && c.y < Game::H - 1 && ids_[c.y + 1][c.x - 1] == id) m |= 16;
                if ((m & 2) && (m & 4) && c.x < Game::W - 1 && c.y < Game::H - 1 && ids_[c.y + 1][c.x + 1] == id) m |= 32;
                if ((m & 1) && (m & 8) && c.x > 0 && c.y > 0 && ids_[c.y - 1][c.x - 1] == id) m |= 64;
                if ((m & 2) && (m & 8) && c.x < Game::W - 1 && c.y > 0 && ids_[c.y - 1][c.x + 1] == id) m |= 128;
            }
            fading_.push_back({p.x, p.y, m, 0.f, 0.f, rng_.range(0.f, 50.f)});
            // the row's motes drifting off into the fog
            for (int k = 0; k < 2; k++)
                motes_.push_back({V2(p.x + rng_.range(-0.45f, 0.45f), p.y + rng_.range(-0.4f, 0.4f)), V2(rng_.range(-0.5f, 0.5f), rng_.range(0.5f, 1.4f)),
                                  rng_.range(0.04f, 0.09f), 0.8f, rng_.range(0.5f, 0.8f), 0.f, 1});
            if ((c.x + c.y) % 2 == 0)
                motes_.push_back({V2(p.x, p.y), V2(rng_.range(-0.3f, 0.3f), rng_.range(0.3f, 0.7f)), rng_.range(0.5f, 0.75f), 0.16f, 0.45f, 0.f, 0});
        }
        // compact the ids like the game did
        int nb[Game::H][Game::W] = {};
        int dst = Game::H - 1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (rows[y]) continue;
            std::memcpy(nb[dst], ids_[y], sizeof(ids_[y]));
            dst--;
        }
        std::memcpy(ids_, nb, sizeof(ids_));
        // a quad: a flock rises from the forest's edge and flies off, the light warms for a moment
        if (ev.count >= 4) {
            warm_ = 1.f;
            const float s = rng_.chance(0.5f) ? 1.f : -1.f;
            takeOff(16, s * viewH_.x * rng_.range(0.45f, 0.6f), 2.5f, s, 1.3f);
        }
        break;
    }
    case GameEvent::TopOut:
        overT_ = 0.f;
        // the stack dissolves into the fog from the top down
        for (auto& c : ev.cells) {
            if (c.y < Game::HIDDEN || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            const int id = ids_[c.y][c.x];
            int m = 0;
            if (id) {
                if (c.x > 0 && ids_[c.y][c.x - 1] == id) m |= 1;
                if (c.x < Game::W - 1 && ids_[c.y][c.x + 1] == id) m |= 2;
            }
            fading_.push_back({p.x, p.y, m, 0.f, 0.7f + 0.09f * (c.y - Game::HIDDEN), rng_.range(0.f, 50.f)});
        }
        break;
    default: break;
    }
}

// =====================================================================================================
// The pieces
// =====================================================================================================

void LimboUniverse::buildBoard(const Game& g) {
    auto maskOf = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };
    auto cell = [&](std::vector<CellInst>& out, float x, float y, float half, int mask, float alpha, float kind, float dissolve, float seed) {
        if (alpha > 0.003f) out.push_back({{x, y, half, (float)mask}, {kind, dissolve, alpha, seed}});
    };
    auto among = [](const int (&c)[4][2], int x, int y) {
        for (auto& k : c)
            if (k[0] == x && k[1] == y) return true;
        return false;
    };
    // The ghost: a faint shadow where the piece will land.
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            for (auto& c : gc) {
                if (c[1] < Game::HIDDEN) continue;
                const vec3 w = layout::cellPos((float)c[0], (float)c[1]);
                cell(ghost_, w.x, w.y, 0.5f, maskOf(c[0], c[1], [&](int x, int y) { return among(gc, x, y); }), 1.f, 1.f, 0.f, 0.f);
            }
        }
    }
    // Cells dissolving into the fog (a clear in real time; game over from the top down), behind the stack: the
    // rows sliding down over them cover them.
    for (const Fading& l : fading_) {
        const float k = l.t < l.delay ? 0.f : smoothstepf(0.f, l.delay > 0.f ? 0.9f : 0.38f, l.t - l.delay);
        cell(cells_, l.x, l.y + 0.25f * k * k, 0.5f, l.mask, 1.f, 0.f, std::max(k, 0.001f), l.seed);
    }
    // Locked pieces.
    for (int y = Game::HIDDEN; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            auto same = [&](int nx, int ny) {
                if (nx < 0 || nx >= Game::W || ny < Game::HIDDEN || ny >= Game::H) return false;
                if (std::fabs(g.rowOffset(ny) - off) > 0.02f) return false;
                if (ids_[y][x] && ids_[ny][nx]) return ids_[ny][nx] == ids_[y][x];
                return g.cell(nx, ny).type == c.type;
            };
            const vec3 p = layout::cellPos((float)x, y - off);
            cell(cells_, p.x, p.y, 0.5f, maskOf(x, y, same), 1.f, 0.f, 0.f, 0.f);
        }
    // The falling piece: the same silhouette.
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int pc[4][2];
        g.pieceCells(p, pc);
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (auto& c : pc) {
            if (c[1] < Game::HIDDEN - 1) continue;
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            cell(cells_, w.x, w.y, 0.5f, maskOf(c[0], c[1], [&](int x, int y) { return among(pc, x, y); }), 1.f, 0.f, 0.f, 0.f);
        }
    }
    // Previews.
    auto preview = [&](int type, vec2 center, float sc, float alpha) {
        if (type < 0) return;
        Piece p{type, 0, 0, 0};
        int pc[4][2];
        g.pieceCells(p, pc);
        float minx = 9, maxx = -9, miny = 9, maxy = -9;
        for (auto& c : pc) {
            minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
            miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
        }
        for (auto& c : pc)
            cell(cells_, center.x + (c[0] - (minx + maxx) * 0.5f) * sc, center.y - (c[1] - (miny + maxy) * 0.5f) * sc, 0.5f * sc,
                 maskOf(c[0], c[1], [&](int x, int y) { return among(pc, x, y); }), alpha, 0.f, 0.f, 0.f);
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

// =====================================================================================================
// What drifts in the air
// =====================================================================================================

// Ash, dust, snow, sparks, fireflies: each on its own slow way, worked out from the time alone; none before the well,
// few behind the lettering.
void LimboUniverse::buildFlakes() {
    const Mood& V = MOODS[variant_];
    flakes_.clear();
    const int count[6] = {70, 46, 0, 15, 44, 120};
    const int n = count[V.air];
    const float hw = viewH_.x + 1.f, hh = viewH_.y + 1.f, T = worldTime_;
    const vec3 light = lin(V.light), nl = lin(V.nLight);
    for (int i = 0; i < n; i++) {
        Rng r(seed_ ^ (0xF1A4ull + i * 977));
        const float z = r.uniform(), ph = r.range(0.f, TAU), x0 = r.range(-hw, hw), y0 = r.range(-hh, hh), s1 = r.range(0.6f, 1.3f);
        float x = 0.f, y = 0.f, rad = 0.03f, a = 0.6f, soft = 0.7f;
        vec3 day = lin(V.sil), night = nl * 0.7f;
        switch (V.air) {
        case AIR_ASH:
            x = x0 + 0.5f * std::sin(T * 0.5f * s1 + ph) + T * 0.16f; y = y0 - T * (0.28f + 0.35f * z) * s1;
            rad = 0.022f + 0.045f * z * z; a = 0.3f + 0.35f * z; soft = 0.35f + 0.4f * z; day = lin(V.sil) + lin(V.lo) * 0.12f;
            break;
        case AIR_SNOW:
            x = x0 + 0.6f * std::sin(T * 0.6f * s1 + ph) - T * 0.35f; y = y0 - T * (0.5f + 0.7f * z) * s1;
            rad = 0.03f + 0.075f * z * z; a = 0.35f + 0.4f * z; soft = 0.6f + 0.35f * z; day = vec3(1.25f); night = nl * 0.8f;
            break;
        case AIR_DUST:
            x = x0 + 0.8f * std::sin(T * 0.2f * s1 + ph) + T * 0.1f; y = y0 + 0.7f * std::sin(T * 0.27f * s1 + ph * 2.f) + T * 0.03f;
            rad = 0.025f + 0.04f * z * z; a = (0.25f + 0.5f * z) * (0.55f + 0.45f * std::sin(T * 0.9f * s1 + ph * 3.f)); day = light * 1.3f;
            break;
        case AIR_FIREFLY: {
            x = x0 + 1.6f * std::sin(T * 0.17f * s1 + ph) + 0.6f * std::sin(T * 0.41f + ph * 5.f);
            y = -9.2f + 4.4f * r.uniform() + 0.7f * std::sin(T * 0.23f * s1 + ph * 2.f);
            const float b = std::max(0.f, std::sin(T * 0.8f * s1 + ph * 3.f));
            rad = 0.55f; a = 1.1f * b * b; soft = 2.f; day = lin(V.lamp); night = lin(V.lamp);
            break;
        }
        default: // sparks, rising
            x = x0 + 0.5f * std::sin(T * 0.7f * s1 + ph) + T * 0.22f; y = y0 + T * (0.35f + 0.5f * z) * s1;
            rad = 0.02f + 0.03f * z * z; a = (0.5f + 0.5f * z) * (0.6f + 0.4f * std::sin(T * 3.f * s1 + ph * 4.f)); soft = 0.5f; day = light * 1.2f; night = nl * 1.3f;
        }
        auto wrap = [](float v, float h) { v = std::fmod(v + h, 2.f * h); return (v < 0.f ? v + 2.f * h : v) - h; };
        x = wrap(x, hw);
        if (V.air != AIR_FIREFLY) y = wrap(y, hh);
        const float ax = std::fabs(x);
        a *= smoothstepf(5.2f, 6.2f, ax) * lerpf(0.3f, 1.f, smoothstepf(10.f, 12.f, ax));
        if (V.air == AIR_EMBER) a *= smoothstepf(6.f, -7.f, y);
        if (a > 0.004f) flakes_.push_back({{x, y + viewC_.y, rad, a}, {day.x, day.y, day.z, soft}, {night.x, night.y, night.z, 0.f}});
    }
}

void LimboUniverse::drawMotes(const std::vector<MoteInst>& v) {
    if (v.empty()) return;
    glBindVertexArray(moteVao_);
    glBindBuffer(GL_ARRAY_BUFFER, moteVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(MoteInst), v.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)v.size());
}

// =====================================================================================================
// The lettering
// =====================================================================================================

HudInk LimboUniverse::hudInk(const HudText&) {
    const Mood& V = MOODS[variant_];
    HudInk k;
    k.deep = hex(V.sil);
    k.pale = hex(V.nSil);
    k.quick = night_ > 0.f && night_ < 1.f; // (the night's edge passing: the letters turn over with the fog)
    k.accent = hex(night_ > 0.5f || V.dark ? V.nAccent : V.accent);
    return k;
}

// (the classic HUD: Lato for the labels and numbers, EB Garamond Italic for the song, the section, the celebrations)
void LimboUniverse::hudLine(const HudText& h, text::Line& out) {
    const Mood& V = MOODS[variant_];
    const float s = height_ / 1080.f, k = V.dark ? 1.f : smoothstepf(0.3f, 0.7f, night_);
    const bool corner = h.role == HUD_SECTION || h.role == HUD_UNIVERSE; // (on the black bank)
    const float p = corner ? 1.f : k;
    const vec3 ink = lerp(hex(V.sil), hex(V.nSil), p), halo = lerp(hex(V.lo), hex(V.nHi), p), accent = lerp(hex(V.accent), hex(V.nAccent), p);
    text::Font *sans = text::font(FONT_SANS), *serif = text::font(FONT_SERIF);
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    auto line = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_UNIVERSE: line(sans, text::upper(h.text), base * 0.86f, base * 0.3f, ink, 0.3f + h.alpha * 1.5f, base * 0.08f); break;
    case HUD_SECTION: line(serif, h.text, base * 1.05f, base * 0.06f, accent, 0.25f + h.alpha * 1.7f, -base * 0.1f); break;
    case HUD_TITLE: line(serif, h.text, base * 1.12f, 0.f, ink, h.alpha * 1.3f, -base * 0.12f); break;
    case HUD_INFO: line(sans, h.text, base * 0.8f, base * 0.12f, ink, alpha * 1.3f); break;
    case HUD_LABEL: line(sans, text::upper(h.text), base * 0.8f, base * 0.34f, ink, alpha * 1.3f); break;
    case HUD_VALUE: line(sans, h.text, base * 1.12f, base * 0.04f, ink, alpha, -base * 0.08f); break;
    case HUD_NOTICE: line(serif, h.text, base * 1.05f, base * 0.04f, accent, alpha); break;
    case HUD_KEY: line(sans, h.text, base * 0.9f, 0.f, ink, alpha); break;
    case HUD_TOAST: line(serif, h.text, base * 1.2f, base * 0.1f, ink, alpha, -base * 0.15f); break;
    case HUD_TOAST_SUB: line(sans, h.text, base * 0.85f, base * 0.12f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) line(serif, h.text, base * 1.1f, base * 0.04f, ink, alpha);
        else line(sans, h.text, base * 0.84f, base * 0.06f, h.accent ? accent : ink, alpha);
        break;
    default: line(sans, h.text, base * 0.82f, base * 0.02f, h.accent ? accent : ink, alpha); break;
    }
    const bool italic = out.spans[0].font == serif;
    out.look.halo = halo;
    out.look.haloA = 0.5f;
    out.look.haloW = italic ? 0.09f : 0.13f;
    out.look.haloPow = 2.f;
    out.look.weight = italic ? 0.012f : 0.f;
    out.alpha = 1.f - smoothstepf(0.4f, 0.9f, bridge_.amount);
}

// =====================================================================================================
// Frame
// =====================================================================================================

void LimboUniverse::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    const Mood& V = MOODS[variant_];
    bare_ = f.bare;
    if (!bare_) syncIds(game); // the world alone: the pieces' ids kept for the whole frame
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !bare_) {
        if (!game.over()) {
            overT_ = -1.f;
            fading_.erase(std::remove_if(fading_.begin(), fading_.end(), [](const Fading& l) { return l.delay > 0.f; }), fading_.end());
        } else overT_ += dt;
    }
    over_ = approach(over_, overT_ >= 0.f ? 1.f : 0.f, overT_ >= 0.f ? 1.2f : 0.8f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.3f, slow_);
    time_ += dt;
    worldTime_ += wdt;
    beat_ = music.hasSong ? music.beat : worldTime_ * 2.0;

    // ---- Staging: the fog, by the song's level.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wm = smoothstepf(0.15f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);

    // ---- The drop: the moon on its way (foreseen), then the night running out from the sun, on the hit.
    if (!f.paused) {
        const bool playing = overT_ < 0.f, in = (dropMode_ || (music.hasSong && music.inDrop)) && playing;
        eclipse_.lead = 3.6f;
        eclipse_.back = 2.8f;
        eclipse_.spring = 6.f;
        if (eclipse_.move(in, music, playing, dt)) {
            const float a = rng_.range(0.25f, 0.8f);
            moonFrom_ = V2(V.sunX > 1.f ? -std::cos(a) : std::cos(a), std::sin(a));
        }
        const bool out = in && eclipse_.s > 0.82f;
        night_ = std::clamp(night_ + (out ? dt / NIGHT_OUT : in ? 0.f : -dt / NIGHT_BACK), 0.f, 1.f);
    }
    // (the moon stays on the sun until the night is back in it, then goes on its way)
    if (eclipse_.s >= moon_) { moon_ = held_ = eclipse_.s; away_ = 0.f; }
    else if (night_ > 0.f) { held_ = moon_; away_ = 0.f; }
    else {
        away_ = std::min(1.f, away_ + (f.paused ? 0.f : dt / 2.2f));
        moon_ = std::max(eclipse_.s, held_ * (1.f - smoothstepf(0.f, 1.f, away_)));
    }
    for (int i = 0; i < 8; i++) bands_[i] = approach(bands_[i], saturate(music.bandsFast[i * (NUM_BANDS - 1) / 7]), 5.f, dt);
    turn_ += wdt * (0.05f + 0.09f * deep_);
    deep_ = approach(deep_, night_ > 0.4f ? 1.f : 0.f, night_ > 0.4f ? 2.2f : 1.2f, dt);
    gust_ = approach(gust_, gustGoal_, 1.8f, dt);
    gustGoal_ = approach(gustGoal_, 0.f, 0.35f, dt);
    warm_ = approach(warm_, 0.f, 0.6f, dt);
    const float kick = std::max(music.kick, kickIn_);
    kickIn_ = approach(kickIn_, 0.f, 6.f, dt);
    if (wp > 0.3f && kick > lampKick_) lampKick_ = approach(lampKick_, kick * wp, 25.f, dt);
    lampKick_ = approach(lampKick_, 0.f, 3.f, dt);
    // the corona and the shafts breathe with the music: a swell every two beats, as deep as the music is loud
    const float swell = 0.5f + 0.5f * std::cos((float)std::fmod(beat_ * 0.5, 1.0) * TAU);
    breath_ = approach(breath_, deep_ * swell * (0.45f + 0.55f * saturate(music.intensity)), 7.f, dt);

    // how thick the fog is: calm thick, a chorus thinner, a peak open, the night clear; slow motion and a game over
    // close it in
    float fog = lerpf(lerpf(lerpf(1.f, 0.66f, wm), 0.4f, wp), 0.24f, deep_);
    fog = lerpf(fog, 1.1f, std::max(0.45f * slow_, over_ * 0.8f));
    // the setup: the world comes out of a white-out of fog, the far planes last, as the light behind rises; the
    // teardown: the fog closes back over it, the nearest shapes last
    const float whiteout = std::max(1.f - smoothstepf(0.05f, 0.85f, f.setup), smoothstepf(0.1f, 0.95f, f.teardown));
    const float lf[4] = {lerpf(std::min(0.95f, 0.38f + 0.48f * fog), 1.f, smoothstepf(0.f, 0.5f, whiteout)),
                         lerpf(std::min(0.92f, 0.17f + 0.55f * fog), 1.f, smoothstepf(0.1f, 0.65f, whiteout)),
                         lerpf(0.03f + 0.4f * fog, 1.f, smoothstepf(0.2f, 0.8f, whiteout)),
                         lerpf(0.02f * fog, 1.f, smoothstepf(0.35f, 1.f, whiteout))};
    const float glow = V.glow * (0.8f + 0.12f * wm + 0.14f * wp + 0.12f * warm_ - 0.2f * moon_ * moon_) * (1.f - 0.4f * slow_) * (1.f - 0.6f * whiteout);
    const float drift = wdt * (0.22f + 0.2f * wm + 0.3f * wp + 0.5f * whiteout + 0.8f * gust_);
    drift_[0] += drift * 0.5f;
    drift_[1] += drift * 0.8f;
    drift_[2] += drift * 1.2f;
    millAngle_ += wdt * (0.07f + 0.12f * wm + 0.16f * wp + 0.25f * deep_);

    // ---- Motion on the beat grid: the shapes lean to one side, then the other, every two beats (a breeze when calm).
    float lean = 0.3f * std::sin(worldTime_ * 0.35f);
    if (music.hasSong) lean = lean * (1.f - wm) + (0.3f * wm + 0.22f * wp) * (float)std::sin(PI * music.beat * 0.5) + 0.1f * std::sin(worldTime_ * 0.35f);
    lean *= 1.f - over_;
    const float breeze = 0.35f + 0.25f * wm + 0.3f * wp, gustX = 1.5f * gust_;

    // ---- The world filling up with the play.
    if (!bare_) grown_ = std::min(linesHere(game), GROW_COUNT); // (a blank board keeps what grew)
    for (Thing& t : things_) {
        if (t.grow < 0) continue;
        const float target = t.grow < grown_ ? 1.f : 0.f, was = t.shown;
        if (!grownInit_) t.shown = target;
        else if (t.shown < target) t.shown = std::min(target, t.shown + wdt / GROW_SECONDS);
        else if (t.shown > target) t.shown = std::max(target, t.shown - dt / 1.5f);
        if (t.shown != was) worldDirty_ = true;
    }
    grownInit_ = true;

    // ---- What flies and drifts.
    for (Mote& m : motes_) {
        m.t += dt;
        m.p = mad(m.p, m.v, dt);
        m.v.x *= std::exp(-1.5f * dt);
        m.v.y *= std::exp(-0.8f * dt);
    }
    motes_.erase(std::remove_if(motes_.begin(), motes_.end(), [](const Mote& m) { return m.t > m.life; }), motes_.end());
    for (Bird& b : flock_) {
        b.t += wdt;
        if (b.t < 0.f) continue;
        b.p = mad(b.p, b.v, wdt);
        b.v.y = approach(b.v.y, 0.18f + 0.25f * std::sin(b.t * 0.7f + b.size * 30.f), 0.5f, wdt);
        b.flap += wdt * (9.f + b.size * 8.f);
    }
    flock_.erase(std::remove_if(flock_.begin(), flock_.end(), [](const Bird& b) { return b.t > 14.f; }), flock_.end());
    for (Fading& l : fading_) l.t += dt;
    fading_.erase(std::remove_if(fading_.begin(), fading_.end(), [](const Fading& l) { return l.t > l.delay + (l.delay > 0.f ? 0.95f : 0.45f); }), fading_.end());

    cells_.clear();
    ghost_.clear();
    if (!bare_) buildBoard(game);
    buildMoving();

    // ---- What the passes share.
    float sx = V.sunX, sy = V.sunY, sr = V.sunR;
    if (std::fabs(sx) > 1.f) sx = (sx < 0.f ? -1.f : 1.f) * std::min(std::fabs(sx), std::max(9.f, viewH_.x * 0.66f)); // (a narrow screen)
    if (viewH_.x < 13.f) { sx = sx < 0.f ? -1.5f : 2.5f; sy = viewC_.y + viewH_.y * 0.7f; } // (a phone upright: over the well)
    const float far = std::hypot(viewH_.x + std::fabs(sx), viewH_.y + std::fabs(sy)) + 5.f;
    const float run = 1.f - std::pow(1.f - night_, 1.7f), R = night_ <= 0.f ? -100.f : -4.f + (far + 4.f) * run;
    auto common = [&](GLuint p) {
        glUseProgram(p);
        set4f(p, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
        set1f(p, "uTime", worldTime_);
        set4f(p, "uSun", sx, sy, sr, V.halo);
        set4f(p, "uNightE", R, 2.6f * saturate(R / 8.f), 0.9f + 1.1f * run, (1.f - night_) * V.glow * 0.3f);
        set1i(p, "uNoise", 7);
    };
    glActiveTexture(GL_TEXTURE7);
    glBindTexture(GL_TEXTURE_2D, noiseTex_);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    // ---- Every silhouette's coverage, a channel per depth.
    if (worldDirty_) {
        worldDirty_ = false;
        buildStill();
        glBindBuffer(GL_ARRAY_BUFFER, stillVbo_);
        glBufferData(GL_ARRAY_BUFFER, still_.size() * sizeof(Prim), still_.data(), GL_DYNAMIC_DRAW);
        // the ridges (kept near 0, where a half float is fine)
        if (!ridgeTex_) glGenTextures(1, &ridgeTex_);
        std::vector<float> all;
        for (const auto& r : ridge_) all.insert(all.end(), r.begin(), r.end());
        glBindTexture(GL_TEXTURE_2D, ridgeTex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, RIDGE_N, 5, 0, GL_RED, GL_FLOAT, all.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    if (!bare_) { // the well's edges: two faint posts in the fog, and its floor
        const float a = 0.2f * (1.f - over_ * 0.5f);
        for (int k = -1; k <= 1; k += 2) moving_.push_back({{k * 5.1f, -10.05f, k * 5.1f, 10.f}, {0.025f, 0.012f, 0.f, 0.f}, {0.f, 0.f, (float)L_POST, a}});
        moving_.push_back({{-5.1f, -10.08f, 5.1f, -10.08f}, {0.022f, 0.022f, 0.f, 0.f}, {0.f, 0.f, (float)L_POST, a * 1.2f}});
    }
    glBindFramebuffer(GL_FRAMEBUFFER, maskFbo_);
    glViewport(0, 0, width_, height_);
    glDisable(GL_BLEND);
    common(progGround_); // (it covers the whole frame: no clear)
    glBindTexture(GL_TEXTURE_2D, ridgeTex_);
    set1i(progGround_, "uRidge", 0);
    set2f(progGround_, "uRidgeX", ridgeX0_, ridgeW_);
    set1f(progGround_, "uPx", px_);
    set1f(progGround_, "uSeed", (float)(seed_ % 1000) * 0.137f);
    ugl::drawFullscreen();
    glEnable(GL_BLEND);
    glBlendEquation(GL_MAX);
    glBlendFunc(GL_ONE, GL_ONE);
    common(progSil_);
    setMat(progSil_, "uVP", vp_);
    set1f(progSil_, "uPx", px_);
    set3f(progSil_, "uWind", vec3(lean, breeze, gustX));
    glBindVertexArray(stillVao_);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)still_.size());
    if (!moving_.empty()) {
        glBindVertexArray(movVao_);
        glBindBuffer(GL_ARRAY_BUFFER, movVbo_);
        glBufferData(GL_ARRAY_BUFFER, moving_.size() * sizeof(Prim), moving_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)moving_.size());
    }
    glBlendEquation(GL_FUNC_ADD);
    glDisable(GL_BLEND);

    // ---- A small copy for the shafts, the fog's banks, the shafts.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, maskFbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, smallFbo_);
    const GLenum one[2] = {GL_COLOR_ATTACHMENT0, GL_NONE}, two[2] = {GL_NONE, GL_COLOR_ATTACHMENT1}, both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    for (int i = 0; i < 2; i++) {
        glReadBuffer(GL_COLOR_ATTACHMENT0 + i);
        glDrawBuffers(2, i ? two : one);
        glBlitFramebuffer(0, 0, width_, height_, 0, 0, smallW_, smallH_, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    }
    glDrawBuffers(2, both);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    fogT_.bind();
    common(progFog_);
    set3f(progFog_, "uDrift", vec3(drift_[0], drift_[1], drift_[2]));
    ugl::drawFullscreen();
    rayT_.bind();
    common(progRays_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, smallTex_[1]);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, smallTex_[0]);
    set1i(progRays_, "uM0", 0);
    set1i(progRays_, "uM1", 1);
    set1f(progRays_, "uTurn", turn_);
    set1f(progRays_, "uAlive", 1.3f * deep_);
    glUniform1fv(ugl::U(progRays_, "uBand"), 8, bands_);
    set1i(progRays_, "uSteps", gfx::effectsLow() ? 16 : 28);
    ugl::drawFullscreen();

    // ---- The scene.
    const GLuint P = progScene_;
    const float low = std::min(0.f, viewC_.y - viewH_.y + 11.6f);
    const float bankK = V.bank * (0.35f + 0.65f * saturate(fog)), e = moon_;
    sceneT_.bind();
    common(P);
    const GLuint tex[4] = {maskTex_[0], maskTex_[1], fogT_.tex, rayT_.tex};
    const char* names[4] = {"uM0", "uM1", "uFogT", "uRays"};
    for (int i = 0; i < 4; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, tex[i]);
        set1i(P, names[i], i);
    }
    set3f(P, "uLo", lin(V.lo)); set3f(P, "uHi", lin(V.hi)); set3f(P, "uLight", lin(V.light)); set3f(P, "uSil", lin(V.sil));
    set3f(P, "uLamp", lin(V.lamp) * (0.75f + 0.35f * lampKick_ + 0.5f * deep_));
    set3f(P, "uNLo", lin(V.nLo)); set3f(P, "uNHi", lin(V.nHi)); set3f(P, "uNLight", lin(V.nLight)); set3f(P, "uNSil", lin(V.nSil));
    set2f(P, "uGlowK", glow, V.nGlow * (0.92f + 0.08f * breath_));
    set4f(P, "uLayerFog", lf[0], lf[1], lf[2], lf[3]);
    set4f(P, "uBankY", -6.f + low, -8.1f + low, -9.9f + low, 2.6f);
    set3f(P, "uBankK", vec3(0.95f, 0.9f, 0.75f) * bankK);
    // the moon: from the side, along a slow arc, onto the sun
    const float off = (1.f - e) * (3.2f * sr + 2.5f);
    set4f(P, "uMoon", sx + moonFrom_.x * off, sy + moonFrom_.y * off + 0.25f * off * (1.f - e), sr * 1.02f, smoothstepf(0.f, 0.35f, e));
    const float seen = (0.35f + 0.35f * wm + 0.3f * wp) * (1.f - 0.6f * slow_) * (1.f - whiteout) * (1.f - over_);
    set1f(P, "uMoonIn", smoothstepf(0.5f, 1.f, e));
    set1f(P, "uDiskLit", V.air == AIR_EMBER ? 1.f : 1.4f);
    set4f(P, "uDisk", V.disk * seen, 0.05f + 0.35f * (1.f - wm) + 0.1f * (1.f - wp), 0.95f * smoothstepf(0.75f, 1.f, e) * (0.8f + 0.2f * breath_), 0.7f + 0.6f * breath_);
    const float still = (1.f - 0.6f * slow_) * (1.f - over_) * (1.f - whiteout);
    set4f(P, "uRayK", V.glow * (0.35f + 0.25f * wm + 0.35f * wp) * still * (1.f - 0.5f * e), V.nGlow * (1.7f + 1.3f * breath_) * still, 0.45f + 0.4f * deep_, 0.42f);
    set1f(P, "uRim", (0.45f + 0.35f * wp) * (1.f - 0.6f * slow_));
    set1f(P, "uPx", px_);
    set1f(P, "uClose", smoothstepf(0.55f, 1.f, whiteout) * 0.96f + 0.25f * over_ * (1.f - whiteout));
    set4f(P, "uQuiet", -5.4f, -10.1f, 5.4f, 11.f);
    set4f(P, "uHudL", layout::LEFT_COLUMN[0], layout::LEFT_COLUMN[1], layout::LEFT_COLUMN[2], layout::LEFT_COLUMN[3]);
    set4f(P, "uHudR", layout::RIGHT_COLUMN[0], layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2] - 0.8f, layout::RIGHT_COLUMN[3]);
    set4f(P, "uQuietTL", -viewH_.x - 2.f, 8.2f, -10.2f, viewH_.y + 2.f);
    set1f(P, "uQuietK", bare_ ? 0.f : 0.8f);
    ugl::drawFullscreen();
    glActiveTexture(GL_TEXTURE0);

    // ---- The flakes, the lanterns' halos, the motes (behind the stack), the ghost, the pieces (they write the frame's
    // alpha: the stack, for the bridge).
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    common(progMote_);
    setMat(progMote_, "uVP", vp_);
    set3f(progMote_, "uWind", vec3(lean, breeze, gustX));
    buildFlakes();
    for (MoteInst& m : flakes_) m.a[3] *= (1.f - whiteout) * (1.f - 0.7f * over_);
    const vec3 lamp = lin(V.lamp);
    const float lampK = (0.55f + 0.35f * lampKick_ + 0.5f * deep_) * (1.f - whiteout);
    for (const Lamp& l : lamps_) {
        const float s = V.dark ? 1.2f : 0.8f;
        flakes_.push_back({{l.p.x, l.p.y, 2.7f * l.size, l.a * lampK * s}, {lamp.x, lamp.y, lamp.z, 2.f}, {lamp.x, lamp.y, lamp.z, l.flex}});
    }
    if (!bare_) {
        const vec3 dark = lerp(lin(V.sil), lin(V.lo), 0.35f), mist = lin(V.lo) * 1.1f + lin(V.light) * (0.3f * glow);
        const vec3 nDark = lin(V.nSil) * 0.6f, nMist = lin(V.nLo) * 1.6f;
        for (const Mote& m : motes_) {
            const float u = m.t / m.life, a = m.a * (1.f - smoothstepf(0.35f, 1.f, u)) * smoothstepf(0.f, 0.08f, m.t);
            const vec3 c = m.tone == 0 ? mist : dark, d = m.tone == 0 ? nMist : nDark;
            flakes_.push_back({{m.p.x, m.p.y, m.r * (m.tone == 0 ? 1.f + 0.8f * u : 1.f - 0.4f * u), a}, {c.x, c.y, c.z, m.tone == 0 ? 0.95f : 0.5f}, {d.x, d.y, d.z, 0.f}});
        }
    }
    drawMotes(flakes_);
    common(progPiece_);
    setMat(progPiece_, "uVP", vp_);
    set3f(progPiece_, "uInk", lin(V.sil) * 0.5f);
    set3f(progPiece_, "uNInk", lerp(lin(V.nSil), vec3(1.f), 0.5f) * 0.97f);
    set3f(progPiece_, "uMist", lin(V.lo) * 1.08f + lin(V.light) * (0.25f * glow));
    set3f(progPiece_, "uNMist", lin(V.nLo) * 1.4f);
    set1f(progPiece_, "uGhostA", V.dark ? 1.6f : 1.f);
    glBindVertexArray(cellVao_);
    glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
    if (!ghost_.empty()) {
        glBufferData(GL_ARRAY_BUFFER, ghost_.size() * sizeof(CellInst), ghost_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)ghost_.size());
    }
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (!cells_.empty()) {
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellInst), cells_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
    }

    // ---- The frame.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glDisable(GL_BLEND);
    glUseProgram(progFinal_);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progFinal_, "uScene", 0);
    set1f(progFinal_, "uSlow", slow_ * 0.85f);
    set1f(progFinal_, "uDim", dimT_);
    set1f(progFinal_, "uFade", saturate(f.fade));
    set1f(progFinal_, "uVig", V.dark ? 0.35f : 0.26f);
    set1f(progFinal_, "uGrain", 2.4f / 255.f);
    set1f(progFinal_, "uTime", time_);
    set3f(progFinal_, "uCold", lin(V.cold) * (V.dark ? 1.1f : 0.85f));
    set1f(progFinal_, "uBridge", smoothstepf(0.f, 1.f, saturate(bridge_.amount)));
    set3f(progFinal_, "uBridgeCol", bridge_.color);
    set3f(progFinal_, "uBridgeInk", bridge_.ink);
    ugl::drawFullscreen();

    if (f.panels.empty() || bare_) return;
    glEnable(GL_BLEND);
    glUseProgram(progPanel_);
    glBindVertexArray(cellVao_);
    const float k = V.dark ? 1.f : night_;
    const vec3 back = lerp(hex(V.lo), hex(V.nHi), k), accent = lerp(hex(V.accent), hex(V.nAccent), k);
    for (const HudRect& r : f.panels) {
        const vec3 c = r.custom ? r.color : r.accent ? accent : back;
        set4f(progPanel_, "uRect", r.x / width_ * 2.f - 1.f, 1.f - r.y / height_ * 2.f, (r.x + r.w) / width_ * 2.f - 1.f, 1.f - (r.y + r.h) / height_ * 2.f);
        set4f(progPanel_, "uCol", c.x, c.y, c.z, std::min(1.f, r.alpha));
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const UniverseEntry& universe_limbo() {
    static const UniverseEntry e{
        "LIMBO", "black silhouettes in a luminous fog that thickens and parts with the song, an eclipse in the drop; each cleared row adds to the landscape",
        [] { return std::unique_ptr<Universe>(new LimboUniverse()); },
        // Quiet, atmospheric songs suit the fog best; it fits most songs.
        [](const SongLook& l) { return 0.8f + 0.2f * (1.f - l.brightness) + 0.1f * (1.f - l.density); },
        [] {
            std::vector<std::string> v;
            for (const Mood& x : MOODS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
