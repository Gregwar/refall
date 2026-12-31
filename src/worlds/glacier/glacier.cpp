// GLACIER: a hollow melted in the blue ice of a glacier. A low wide vault cut into broad scallops, a pillar left standing
// on the left, one opening on the day on the right, its light travelling through the ice (white where it is thin, then
// turquoise, then a blue near black), a still lake that mirrors it all.
//
// The cave is worked out once for a size of the screen (BAKE_FS: where the ice is, its slope, how much light came through
// it, how much falls from the opening; its matter: the scallops, the glacier's layers, the old breaks, the bubbles), then
// only lit, each frame: it can be rich and still cost little (about 0.2 ms at 1080p on an RTX 4090). A rough one is made
// at once, the fine one a band a frame behind it, so that a world coming in makes no hitch.
//
// The water: a lake whose edge crosses the picture, as if the well stood in it; the cleared rows melt into it and it
// rises with the lines (paceLines(): a third of the screen at the scene's 50).
//
// The drop: the lake draws back over the last two beats (MusicState::toDrop), then on the hit takes the whole picture at
// once, its edge passing the glass, and one is under water in the same cave. The sun comes in by the opening, gathered by
// the waves outside into beams that fan out from it through the water, sway on the beats, open on every other one, and
// glide over the ice where they land; the water has colors of its own, two hues drifting into one another. At the end it
// goes down past the glass and the walls stream and shine for a few seconds. All of it behind the well.
//
// The music besides: the light of the ice is a level for each part of the song; in a chorus the day comes into the cave in
// a few broad beams; a slow wave of light leaves the opening on the bars and runs through the ice; a ring now and then on
// the lake.
#include "worlds/glacier/glacier.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "layout.hpp"
#include "worlds/glacier/blocks.hpp"
#include "worlds/glacier/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

const unsigned char FONT_LIGHT[] = {
#include "worlds/glacier/JosefinSans-Light.ttf.inc"
};
const unsigned char FONT_REGULAR[] = {
#include "worlds/glacier/JosefinSans-Regular.ttf.inc"
};

namespace shaders = glacier_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;

GLuint compile(const char* vs, const char* fs, const char* name) {
    std::string f(fs);
    const std::string tag = "//COMMON";
    const size_t i = f.find(tag);
    if (i != std::string::npos) f.replace(i, tag.size(), shaders::COMMON);
    return ugl::program(vs, f.c_str(), name);
}

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
vec3 lin(unsigned v) { return ugl::toLinear(hex(v)); }

// An hour and its light: the light in the ice (linear) and how fast each of its colors dies there; the day in the
// opening, low and high; the sun under water; the lake; the sea of the flood, its two hues; a second light (the aurora's); the seven
// blocks (I O T S Z J L); the HUD.
struct Look {
    const char* name;
    vec3 glow, die;
    unsigned sky, skyHi, sun, water, sea, sea2, glow2;
    unsigned piece[7];
    unsigned well, rim, ink, accent;
    float gain, white, soft; // the ice's brightness; how much of the sun's own color is left under water
};
const Look LOOKS[] = {
    // Noon: white day, turquoise ice, ultramarine shade.
    {"ICE", {0.80f, 1.02f, 1.10f}, {3.4f, 1.55f, 0.78f}, 0xbfe6ff, 0xffffff, 0xffe6b4, 0x2a6f96, 0x0a78cc, 0x0696a4, 0x000000,
     {0x35dcf5, 0xffd84a, 0xb072ff, 0x45e08c, 0xff5e78, 0x4a86ff, 0xff9c40}, 0x061426, 0xcdeeff, 0xf2fbff, 0x9fe4ff, 1.f, 0.48f, 0.f},
    // Night: the moon in the opening, indigo ice, black water.
    {"DEEP", {0.36f, 0.56f, 1.15f}, {2.9f, 2.0f, 0.95f}, 0x14265c, 0x24408c, 0xdcd6ff, 0x16265e, 0x1a3ce0, 0x6420c0, 0x000000,
     {0x4fe0ff, 0xffe066, 0xc070ff, 0x5ce69a, 0xff6484, 0x4078ff, 0xff9c4c}, 0x040a1e, 0x9db8ff, 0xeaf0ff, 0xa9c4ff, 0.95f, 0.30f, 0.15f},
    // The aurora: emerald ice, violet in the heights of the light.
    {"AURORA", {0.16f, 1.00f, 0.62f}, {2.4f, 1.10f, 1.35f}, 0x0a2c3c, 0x123a58, 0xb8ffd0, 0x0c4444, 0x0a9464, 0x0a6c72, 0xe044c0,
     {0x48e2f8, 0xffe46a, 0xc27cff, 0x8cf26a, 0xff6a8c, 0x5a90ff, 0xffa656}, 0x031614, 0x9ff5d2, 0xecfff8, 0x9affd0, 0.95f, 0.32f, 0.8f},
    // A low sun: gold at the opening, rose ice, violet shade.
    {"SUNSET", {1.25f, 0.62f, 0.52f}, {1.15f, 2.3f, 1.05f}, 0xff9a5c, 0xffe2a8, 0xffb488, 0x4a2a66, 0x067c84, 0x0c4c80, 0x000000,
     {0x45dcf0, 0xffdc58, 0xbe72ff, 0x58e2a0, 0xff5470, 0x437eff, 0xff9838}, 0x150a22, 0xffd8c4, 0xfff6ee, 0xffc79a, 0.95f, 0.62f, 1.f},
};
constexpr int LOOKS_N = (int)(sizeof(LOOKS) / sizeof(LOOKS[0]));

constexpr float MELT_T = 0.42f, MELT_STAGGER = 0.012f;
int bandsOf() { return gfx::effectsLow() ? 120 : 60; } // the fine cave is worked out in so many frames
constexpr float FLOOD_TOP = 15.f; // where the flood's surface stands (the world's units): over the picture
vec4 boxHold() { return {layout::HOLD_CENTER.x, layout::HOLD_CENTER.y, layout::PANE_HW - 0.15f, 1.45f}; }
vec4 boxNext() { return {layout::COL_X, 4.05f, layout::PANE_HW - 0.15f, 4.6f}; }

float extraLines(double t) {
    static const int n = std::getenv("REFALL_GLACIER_LINES") ? std::atoi(std::getenv("REFALL_GLACIER_LINES")) : 0;
    static const double rate = std::getenv("REFALL_GROW_RATE") ? std::atof(std::getenv("REFALL_GROW_RATE")) : 0.0;
    return (float)(n + (int)(rate * t));
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

// The blocks' program, and their tile of ice, worked out here once.
void GlacierWorld::makeBlocks() {
    progCell_ = compile(glacier_blocks::CELL_VS, glacier_blocks::CELL_FS, "glacier block");
    const GLuint p = compile(ugl::FULLSCREEN_VS, glacier_blocks::ICE_FS, "glacier ice");
    ice_.create(1024, 1024, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
    ice_.bind();
    glDisable(GL_BLEND);
    glUseProgram(p);
    ugl::drawFullscreen();
    glDeleteProgram(p);
    glBindTexture(GL_TEXTURE_2D, ice_.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D);
}

bool GlacierWorld::init(int width, int height) {
    progBake_ = compile(ugl::FULLSCREEN_VS, shaders::BAKE_FS, "glacier bake");
    progCaustic_ = compile(ugl::FULLSCREEN_VS, shaders::CAUSTIC_FS, "glacier caustic");
    progWorld_ = compile(ugl::FULLSCREEN_VS, shaders::WORLD_FS, "glacier world");
    progTone_ = compile(ugl::FULLSCREEN_VS, shaders::TONE_FS, "glacier tone");
    progCase_ = compile(ugl::FULLSCREEN_VS, shaders::CASE_FS, "glacier well");
    makeBlocks();
    progSpeck_ = compile(shaders::SPECK_VS, shaders::SPECK_FS, "glacier speck");
    progShape_ = compile(shaders::SHAPE_VS, shaders::SHAPE_FS, "glacier shape");
    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    auto instanced = [&](GLuint& vao, GLuint& vbo, int attribs) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < attribs; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, attribs * 16, (void*)(size_t)(16 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(cellVao_, cellVbo_, 4);
    instanced(speckVao_, speckVbo_, 2);
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 24, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 24, (void*)8);
    glBindVertexArray(0);
    for (Cave& c : caves_) {
        glGenFramebuffers(1, &c.fbo);
        glGenTextures(3, c.tex);
    }
    caustic_.create(256, 256, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
    glBindTexture(GL_TEXTURE_2D, caustic_.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void GlacierWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * (float)width_ / height_;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    scale_ = hh / 11.9f;
    // (the water at the run's start and at the scene's end)
    bottom_ = viewC_.y - hh + 0.85f * scale_;
    top_ = viewC_.y - hh + 0.34f * 2.f * hh;
    eye_ = vec3(0.f, -2.f, 34.f);
    const float aspect = (float)width_ / height_;
    // (the opening: on the right; over the well on an upright screen)
    open_ = aspect < 1.f ? vec4(9.f, 34.f, -72.f, 12.f) : vec4(60.f * std::min(1.f, aspect / 1.65f), 9.f, -72.f, 15.f);
    const int h = std::max(180, gfx::effectsLow() ? std::min(540, height_) : std::min(1080, height_));
    const int w = std::max(180, (int)std::lround((double)h * width_ / height_));
    if (w != world_.w || h != world_.h || asked_ != open_.x) {
        world_.create(w, h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
        asked_ = open_.x;
        // a rough one at once, the fine one a band a frame behind it
        for (int i = 0; i < 2; i++) {
            Cave& c = caves_[i];
            c.w = i == 0 ? std::max(1, w / 4) : w;
            c.h = i == 0 ? std::max(1, h / 4) : h;
            c.done = 0;
            glBindFramebuffer(GL_FRAMEBUFFER, c.fbo);
            GLenum bufs[3];
            for (int k = 0; k < 3; k++) {
                glBindTexture(GL_TEXTURE_2D, c.tex[k]);
                if (k < 2) glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, c.w, c.h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
                else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, c.w, c.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                bufs[k] = GL_COLOR_ATTACHMENT0 + k;
                glFramebufferTexture2D(GL_FRAMEBUFFER, bufs[k], GL_TEXTURE_2D, c.tex[k], 0);
            }
            glDrawBuffers(3, bufs);
        }
        bake(caves_[0], 1);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// Works out one more band of `bands` of a cave.
void GlacierWorld::bake(Cave& c, int bands) {
    if (c.done >= bands) return;
    const bool rough = &c == &caves_[0];
    glBindFramebuffer(GL_FRAMEBUFFER, c.fbo);
    glViewport(0, 0, c.w, c.h);
    glDisable(GL_BLEND);
    glUseProgram(progBake_);
    set2f(progBake_, "uViewC", viewC_.x, viewC_.y);
    set2f(progBake_, "uViewH", viewH_.x / scale_, viewH_.y / scale_);
    set3f(progBake_, "uEye", eye_);
    set1f(progBake_, "uPx", 2.f * viewH_.y / scale_ / c.h);
    set1i(progBake_, "uSamples", rough ? 1 : gfx::effectsLow() ? 2 : 4);
    set4f(progBake_, "uOpenAt", open_.x, open_.y, open_.z, open_.w);
    const int y0 = c.h * c.done / bands, y1 = c.h * (c.done + 1) / bands;
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, y0, c.w, y1 - y0);
    ugl::drawFullscreen();
    glDisable(GL_SCISSOR_TEST);
    c.done++;
}

GlacierWorld::~GlacierWorld() {
    world_.destroy();
    caustic_.destroy();
    ice_.destroy();
    for (Cave& c : caves_) {
        glDeleteFramebuffers(1, &c.fbo);
        glDeleteTextures(3, c.tex);
    }
    for (GLuint p : {progBake_, progCaustic_, progWorld_, progTone_, progCase_, progCell_, progSpeck_, progShape_}) glDeleteProgram(p);
    for (GLuint v : {cellVao_, speckVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, cellVbo_, speckVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void GlacierWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % LOOKS_N;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.42f) v = 1;
        else if (t.hasSong && t.minor && t.airWeight > 0.55f) v = 2;
        else if (t.hasSong && !t.minor && t.brightness > 0.6f) v = 3;
        else if (t.hasSong && t.brightness > 0.45f) v = 0;
        else {
            static const int BY_HUE[] = {0, 2, 1, 0, 3, 2};
            v = BY_HUE[(int)(h * 6.f) % 6];
        }
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % LOOKS_N;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0x1CEC0DEull);
    (void)seconds;
}

void GlacierWorld::setLevel(int level, float energy, float seconds, float impact) {
    lvl_ = std::clamp(level, 0, 2);
    energy_ = energy;
    if (seconds < 0.1f) { lv_ = (float)lvl_; energyS_ = energy; }
    (void)impact;
}

void GlacierWorld::drop(float strength) { (void)strength; drop_ = true; }

vec2 GlacierWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints GlacierWorld::hints() const {
    const Look& k = LOOKS[variant_];
    TransitionHints h;
    const vec3 g = k.glow * k.gain;
    h.background = {g.x * std::pow(0.3f, k.die.x) * 0.6f, g.y * std::pow(0.3f, k.die.y) * 0.6f, g.z * std::pow(0.3f, k.die.z) * 0.6f};
    h.ink = lin(k.rim);
    h.accent = lin(k.accent);
    h.styles = TS_RIPPLE | TS_INK | TS_LUMA;
    return h;
}

// =====================================================================================================
// The water
// =====================================================================================================

float GlacierWorld::levelFor(float lines) const {
    const float k = std::pow(std::clamp(lines, 0.f, SCENE_REF_LINES) / SCENE_REF_LINES, 0.85f);
    const float extra = lines > SCENE_REF_LINES ? 0.12f * (1.f - std::exp(-(lines - SCENE_REF_LINES) / 40.f)) : 0.f;
    return bottom_ + (top_ - bottom_) * (k + extra);
}

void GlacierWorld::ring(float x, float z, float k) {
    if (rings_.size() >= 6) rings_.erase(rings_.begin());
    rings_.push_back({x, z, 0.f, k});
}

// =====================================================================================================
// Game events, blocks
// =====================================================================================================

namespace {
// which neighbours of a cell belong to its piece: left, right, below, above, then the corners (below left, below right,
// above left, above right)
constexpr int NX[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, NY[8] = {0, 0, 1, -1, 1, 1, -1, -1}; // (rows count downward)
int maskOf(const int (&c)[4][2], int i) {
    int m = 0;
    for (int k = 0; k < 8; k++)
        for (int j = 0; j < 4; j++)
            if (c[j][0] == c[i][0] + NX[k] && c[j][1] == c[i][1] + NY[k]) m |= 1 << k;
    return m;
}
int maskAt(const Game& g, int x, int y) {
    int m = 0;
    for (int k = 0; k < 8; k++) {
        const int nx = x + NX[k], ny = y + NY[k];
        if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) continue;
        if (g.samePiece(x, y, nx, ny) && std::fabs(g.rowOffset(ny) - g.rowOffset(y)) < 1e-3f) m |= 1 << k;
    }
    return m;
}
float seedOf(int n) { return 8.f * std::fmod((float)(n % 1000) * 0.6180340f, 1.f); }
constexpr int NEW = -7; // (just laid: its serial not read yet)
} // namespace

GlacierWorld::Lie GlacierWorld::lieOf(const Piece& p, const int (&c)[2], float seed) {
    const float mid = p.type == 0 ? 1.5f : p.type == 1 ? 0.5f : 1.f; // (the middle of the box it turns in)
    return {c[0] - p.x - mid, mid - (c[1] - p.y), ((p.rot % 4) + 4) % 4, seed, NEW};
}

const GlacierWorld::Lie& GlacierWorld::lieAt(const Game& g, int x, int y) {
    const Cell& c = g.cell(x, y);
    Lie& l = lies_[y][x];
    if (l.piece == NEW) l.piece = c.piece;
    if (l.piece != c.piece || !c.piece) { // (a stack not seen built: the middle of what there is of the piece)
        int x0 = x, x1 = x, y0 = y, y1 = y;
        if (c.piece)
            for (int v = std::max(0, y - 3); v < std::min(Game::H, y + 4); v++)
                for (int u = std::max(0, x - 3); u < std::min(Game::W, x + 4); u++)
                    if (g.cell(u, v).type >= 0 && g.cell(u, v).piece == c.piece) {
                        x0 = std::min(x0, u); x1 = std::max(x1, u); y0 = std::min(y0, v); y1 = std::max(y1, v);
                    }
        l = {x - 0.5f * (x0 + x1), 0.5f * (y0 + y1) - y, 0, seedOf(c.piece * 7 + 3), c.piece};
    }
    return l;
}

void GlacierWorld::onEvent(const GameEvent& ev, const Game& game) {
    // (the board no longer holds the cells told of: their piece is known by its lie)
    auto pieceMask = [&](const auto& c) {
        int m = 0;
        for (const auto& o : ev.cells)
            for (int k = 0; k < 8; k++)
                if (o.x == c.x + NX[k] && o.y == c.y + NY[k] && o.type == c.type && o.y >= 0 && o.y < Game::H && o.x >= 0 && o.x < Game::W &&
                    lies_[o.y][o.x].seed == lies_[c.y][c.x].seed) m |= 1 << k;
        return m;
    };
    switch (ev.type) {
    case GameEvent::Lock: {
        const Piece& p = game.piece();
        int c[4][2];
        game.pieceCells(p, c);
        for (int i = 0; i < 4 && ev.cells.size() == 4; i++)
            if (c[i][0] != ev.cells[i].x || c[i][1] != ev.cells[i].y) return; // (already another: guessed by lieAt)
        for (auto& q : c)
            if (q[1] >= 0 && q[1] < Game::H && q[0] >= 0 && q[0] < Game::W) lies_[q[1]][q[0]] = lieOf(p, q, seedOf(laid_));
        laid_++;
        break;
    }
    case GameEvent::Clear: {
        for (const auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            melting_.push_back({p.x, p.y, std::clamp(c.type, 0, 6), pieceMask(c), 0.f, MELT_STAGGER * std::fabs(c.x - 4.5f), lies_[c.y][c.x], dropAt(c.x, c.y)});
        }
        // the rows over them come down
        bool gone[Game::H] = {};
        for (const auto& c : ev.cells) if (c.y >= 0 && c.y < Game::H) gone[c.y] = true;
        int to = Game::H - 1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (gone[y]) continue;
            if (to != y) std::copy(lies_[y], lies_[y] + Game::W, lies_[to]);
            to--;
        }
        for (; to >= 0; to--) std::fill(lies_[to], lies_[to] + Game::W, Lie{});
        const float k = 0.7f + 0.25f * std::max(1, ev.count);
        ring(-6.f, -3.f, k);
        ring(6.f, -3.f, k);
        break;
    }
    case GameEvent::TopOut:
        overT_ = 0.f;
        over_.clear();
        for (const auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) {
                over_.push_back({c.x, c.y, std::clamp(c.type, 0, 6), pieceMask(c), lies_[c.y][c.x], dropAt(c.x, c.y)});
            }
        break;
    default: break;
    }
}

void GlacierWorld::cell(float x, float y, float half, int type, float drop, float alpha, int mode, int mask, float prog, float flash, float frost, const Lie* lie) {
    if (alpha <= 0.003f) return;
    vec3 c = hex(LOOKS[variant_].piece[std::clamp(type, 0, 6)]);
    if (drop > 0.f) { // (its ice is painted in sRGB)
        // while it changes, its new ice grows in from the piece's faces (CELL_FS): the color it goes to, and in `frost` its type and how far it is
        const bool turns = drop < 1.f && mode == 0 && frost <= 0.f, back = dropBlocks_->back;
        if (turns) frost = -(1.f + type + 0.98f * (back ? 1.f - drop : drop));
        c = ugl::toSrgb(blockColor(ugl::toLinear(c), type, !turns ? drop : back ? 0.f : 1.f));
    }
    const Lie l = lie ? *lie : Lie{};
    cells_.push_back({{x, y, half, l.seed}, {c.x, c.y, c.z, alpha}, {(float)mode, prog, flash, frost}, {(float)mask, l.x, l.y, (float)l.rot}});
}

void GlacierWorld::buildBoard(const Game& g) {
    for (Melting& m : melting_) cell(m.x, m.y, 0.5f, m.type, m.drop = thrownAt(m.drop), 1.f, 2, m.mask, saturate((m.t - m.delay) / (MELT_T - 6.f * MELT_STAGGER)), 0.f, 0.f, &m.lie);
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            cell(p.x, p.y, 0.5f, c.type, dropAt(x, y), layout::shown(p.y), 0, maskAt(g, x, y), 0.f, smoothstepf(0.94f, 1.f, c.flash) * (1.f - dropAt(x, y)), 0.f, &lieAt(g, x, y)); // (in the drop its color holds as it lands)
        }
    if (overT_ >= 0.f)
        for (const Over& o : over_) {
            const vec3 p = layout::cellPos((float)o.x, (float)o.y);
            const float r = (o.y - Game::HIDDEN) / (float)(Game::H - Game::HIDDEN);
            cell(p.x, p.y, 0.5f, o.type, o.drop, layout::shown(p.y), 0, o.mask, 0.f, 0.f, smoothstepf(r * 0.6f, r * 0.6f + 0.35f, overK_), &o.lie);
        }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int c[4][2];
        g.pieceCells(p, c);
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            for (int i = 0; i < 4; i++) {
                if (gc[i][1] < 0) continue;
                const vec3 w = layout::cellPos((float)gc[i][0], (float)gc[i][1]);
                const Lie l = lieOf(gp, gc[i], seedOf(laid_));
                cell(w.x, w.y, 0.5f, p.type, dropLoose(), 1.f, 1, maskOf(gc, i), 0.f, 0.f, 0.f, &l);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (int i = 0; i < 4; i++) {
            if (c[i][1] < 0) continue;
            const vec3 w = layout::cellPos(c[i][0] + dx, c[i][1] + dy);
            const Lie l = lieOf(p, c[i], seedOf(laid_));
            cell(w.x, w.y, 0.5f, p.type, dropLoose(), 1.f, 0, maskOf(c, i), 0.f, 0.f, 0.f, &l);
        }
    }
    auto preview = [&](int type, vec2 at, float sc, float alpha) {
        if (type < 0) return;
        int c[4][2];
        g.pieceCells(Piece{type, 0, 0, 0}, c);
        float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (auto& q : c) {
            x0 = std::min(x0, (float)q[0]); x1 = std::max(x1, (float)q[0]);
            y0 = std::min(y0, (float)q[1]); y1 = std::max(y1, (float)q[1]);
        }
        for (int i = 0; i < 4; i++) {
            const Lie l = lieOf(Piece{type, 0, 0, 0}, c[i], seedOf(type * 11 + 5));
            cell(at.x + (c[i][0] - (x0 + x1) * 0.5f) * sc, at.y - (c[i][1] - (y0 + y1) * 0.5f) * sc, 0.5f * sc, type, dropLoose(), alpha, 0, maskOf(c, i), 0.f, 0.f, 0.f, &l);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

// =====================================================================================================
// Text
// =====================================================================================================

// Josefin Sans, light, widely spaced, in the ice's white.
void GlacierWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* light = text::font(FONT_LIGHT);
    text::Font* regular = text::font(FONT_REGULAR);
    const float base = h.scale * 12.f, alpha = saturate(h.alpha), br = smoothstepf(0.3f, 0.95f, bridge_.amount);
    const Look& k = LOOKS[variant_];
    const vec3 bi = ugl::toSrgb(bridge_.ink), ink = lerp(hex(k.ink), bi, br), acc = lerp(hex(k.accent), bi, br);
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a) { out.add(t, f, size, c, track, saturate(a)); };
    switch (h.role) {
    case HUD_WORLD: {
        std::string name, var;
        text::splitWorld(h.text, name, var);
        put(light, text::upper(name), base * 0.8f, 0.2f, ink, 0.35f + h.alpha * 1.6f);
        if (!var.empty()) out.add(var, regular, base * 0.66f, acc, 0.12f, saturate(0.35f + h.alpha * 1.6f)).gap = 0.8f;
        break;
    }
    case HUD_SECTION: put(light, text::upper(h.text), base * 1.05f, 0.4f, ink, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(regular, h.text, base * 1.05f, 0.04f, ink, h.alpha * 1.3f); break;
    case HUD_INFO: put(regular, text::upper(h.text), base * 0.66f, 0.36f, ink, alpha); break;
    case HUD_LABEL: put(regular, text::upper(h.text), base * 0.7f, 0.5f, ink, alpha); break;
    case HUD_VALUE: put(regular, h.text, base * 1.15f, 0.06f, ink, alpha); break;
    case HUD_TOAST: put(light, text::upper(h.text), base * 1.3f, 0.4f, ink, alpha); break;
    default: put(regular, h.text, base * 0.85f, 0.12f, h.accent ? acc : ink, alpha); break;
    }
    out.alpha = (1.f - dimT_ * 0.5f) * fade_;
}

HudInk GlacierWorld::hudInk(const HudText& h) {
    (void)h;
    const float br = smoothstepf(0.3f, 0.95f, bridge_.amount);
    const vec3 bi = ugl::toSrgb(bridge_.ink);
    HudInk k;
    k.pale = lerp(hex(LOOKS[variant_].ink), bi, br);
    k.deep = k.pale;
    k.accent = lerp(hex(LOOKS[variant_].accent), bi, br);
    return k;
}

// =====================================================================================================
// Frame
// =====================================================================================================

void GlacierWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const Look& look = LOOKS[variant_];
    const float dt = f.dt, adt = f.paused ? 0.f : dt;
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.5f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    fade_ = saturate(f.fade);
    if (overT_ >= 0.f && !f.bare) {
        if (!game.over()) { overT_ = -1.f; over_.clear(); }
        else overT_ += dt;
    }
    overK_ = approach(overK_, overT_ >= 0.f ? saturate(overT_ / 3.f) : 0.f, overT_ >= 0.f ? 10.f : 0.8f, dt);
    const float wdt = adt * lerpf(1.f, 0.35f, slow_);
    time_ += wdt;
    lv_ = approach(lv_, (float)lvl_, 1.2f, dt);
    energyS_ = approach(energyS_, music.hasSong ? music.energy : energy_, 0.6f, dt);
    const float spb = 60.f / std::clamp(music.hasSong ? music.bpm : 120.f, 40.f, 220.f);
    double beat = music.beat;
    if (!music.hasSong) { ownBeat_ += adt * 2.0; beat = ownBeat_; }

    // ---- The run's water.
    {
        const float lines = f.bare ? std::max(lines_, extraLines(time_) * paceScale()) : paceLines(game, extraLines(time_));
        lines_ = lines;
        float target = levelFor(lines);
        if (f.teardown > 0.f) target = std::max(target, runLevel_);
        if (!levelSet_) { runLevel_ = target; levelSet_ = true; }
        const float vmax = target > runLevel_ ? 0.35f * std::clamp(paceScale(), 1.f, 2.f) : 0.8f;
        runVel_ += (std::clamp((target - runLevel_) * 1.2f, -vmax, vmax) - runVel_) * (1.f - std::exp(-3.f * adt));
        runLevel_ += runVel_ * adt;
    }

    // ---- The flood. The lake draws back over the last two beats; on the hit it is thrown up past the glass.
    const float run = ws(runLevel_);
    const bool down = !drop_ || overT_ >= 0.f;
    const bool foreseen = down && overT_ < 0.f && music.hasSong && music.toDrop >= 0.f && !f.bare;
    const float LEAD = 0.13f;
    const bool rise = !down || (foreseen && music.toDrop < LEAD);
    pull_ = approach(pull_, foreseen && music.toDrop < 2.f * spb && !rise ? 1.f : 0.f, rise ? 14.f : 1.6f / spb, adt);
    const float base = run - 0.85f * pull_;
    {
        float& y = flood_; // over `run`
        const float topY = FLOOD_TOP - run;
        if (rise) {
            const float want = std::min(70.f, 3.f + (topY - y) * 7.f);
            floodV_ += (want - floodV_) * (1.f - std::exp(-adt * 40.f));
            y = std::min(topY, y + floodV_ * adt);
        } else if (y > 0.f || floodV_ < 0.f) {
            const float want = -std::min(34.f, 1.2f + y * 4.5f);
            floodV_ = std::max(want, floodV_ - adt * 60.f - (floodV_ > 0.f ? adt * 260.f : 0.f));
            y += floodV_ * adt;
            if (y <= 0.f) { y = 0.f; floodV_ = 0.f; }
        }
    }
    const float level = (flood_ > 0.f ? run : base) + flood_ + (flood_ > 0.f && flood_ < 1.f ? (base - run) * (1.f - flood_) : 0.f);
    const float share = saturate(flood_ / std::max(1.f, FLOOD_TOP - run));
    const bool covered = level > 11.5f;
    // the shafts open once under, over a second or so
    const bool sunny = rise && share > 0.5f;
    sunK_ = approach(sunK_, sunny ? 1.f : 0.f, sunny ? 2.8f : 3.2f, adt);
    if (share > 0.8f) wet_ = 1.f;
    else if (share <= 0.35f) wet_ = std::max(0.f, wet_ - adt / 5.f);

    // ---- The beats: the shafts sway to one side then the other, open wider on every other one; rings on the lake, a wave
    // of light through the ice on the bars.
    const double b = std::floor(beat);
    if (b != lastBeat_ && lastBeat_ >= 0.0 && !f.paused) {
        const long n = (long)b;
        swayTo_ += ((n >> 2) & 1 ? -1.f : 1.f) * 0.75f;
        if (n % 2 == 0) openTo_ = 1.f;
        const bool wave = lvl_ == 2 ? n % 4 == 0 : lvl_ == 1 ? n % 8 == 0 : n % 16 == 0;
        if (wave) { run_ = -8.f; runK_ = 0.35f + 0.25f * lvl_; }
        if (n % 4 == 0 && share < 0.1f && lvl_ > 0) ring(rng_.range(7.f, 24.f) * (rng_.uniform() < 0.5f ? -1.f : 1.f), rng_.range(-26.f, -4.f), 0.35f + 0.2f * lvl_);
        if (n % 2 == 0 && covered && bubbles_.size() < 8) {
            const float x = rng_.range(12.2f, 19.5f) * (rng_.uniform() < 0.5f ? -1.f : 1.f);
            for (int i = 0; i < 2; i++) bubbles_.push_back({x + rng_.range(-0.6f, 0.6f), -13.f - 1.1f * i, rng_.range(0.10f, 0.24f), rng_.range(4.2f, 5.6f), rng_.range(0.f, TAU)});
        }
    }
    lastBeat_ = b;
    sway_ = approach(sway_, swayTo_, 1.6f / spb, wdt);
    openTo_ = approach(openTo_, 0.f, 1.3f / spb, wdt);
    open2_ = approach(open2_, openTo_, 6.f, wdt); // (they open smoothly: nothing jumps)
    lightT_ += wdt * (0.35f + 0.95f * share); // (the beams of a chorus turn slowly)
    waterT_ += wdt * (1.f + 0.6f * share);
    run_ += wdt * 34.f;
    for (Ring& r : rings_) r.age += wdt;
    rings_.erase(std::remove_if(rings_.begin(), rings_.end(), [](const Ring& r) { return r.age > 5.f; }), rings_.end());

    // ---- Bubbles: a handful thrown up with the flood, then a pair now and then.
    if (floodV_ > 40.f && bubbles_.size() < 10 && !f.paused && rng_.uniform() < adt * 40.f)
        bubbles_.push_back({rng_.range(layout::compact ? 6.f : 12.f, 20.f) * (rng_.uniform() < 0.5f ? -1.f : 1.f), std::min(level, 8.f) - rng_.range(1.5f, 9.f), rng_.range(0.14f, 0.5f), rng_.range(5.f, 9.f), rng_.range(0.f, TAU)});
    for (Bubble& u : bubbles_) {
        u.y += (u.v + 5.f * std::sqrt(u.r)) * wdt;
        u.x += 0.5f * std::sin(u.ph + time_ * 5.f) * wdt;
    }
    bubbles_.erase(std::remove_if(bubbles_.begin(), bubbles_.end(), [&](const Bubble& u) { return u.y > std::min(level - u.r, 13.f); }), bubbles_.end());

    // ---- The walls drip after it, into the lake.
    if (wet_ > 0.f && share < 0.05f && !f.paused) {
        dripAcc_ += adt * 9.f * wet_ * wet_;
        while (dripAcc_ >= 1.f) {
            dripAcc_ -= 1.f;
            if (drops_.size() < 24) drops_.push_back({vec3(rng_.range(-34.f, 34.f), rng_.range(11.f, 16.f), rng_.range(-26.f, -4.f)), 0.f});
        }
    }
    for (Drop& d : drops_) {
        d.v += 26.f * wdt;
        d.p.y -= d.v * wdt;
        if (d.p.y < level) { if (share < 0.05f) ring(d.p.x, d.p.z, 0.45f); d.p.y = -99.f; }
    }
    drops_.erase(std::remove_if(drops_.begin(), drops_.end(), [](const Drop& d) { return d.p.y < -50.f; }), drops_.end());
    for (Melting& m : melting_) m.t += dt * clearPace_;
    melting_.erase(std::remove_if(melting_.begin(), melting_.end(), [](const Melting& m) { return m.t > MELT_T; }), melting_.end());

    const float bridge = smoothstepf(0.f, 1.f, saturate(bridge_.amount)), worldA = smoothstepf(0.f, 0.7f, bridge);
    const float reveal = smoothstepf(0.f, 0.85f, f.setup) * (1.f - smoothstepf(0.1f, 1.f, f.teardown)) * (1.f - 0.72f * overK_);
    const float wp = smoothstepf(1.f, 2.f, lv_), wm = smoothstepf(0.f, 1.f, lv_);

    bake(caves_[1], bandsOf()); // (its fine cave, a band a frame until it is whole)

    // =========================================================== the waves' light
    if (share > 0.f || sunK_ > 0.002f || wp > 0.f) {
        caustic_.bind();
        glDisable(GL_BLEND);
        glUseProgram(progCaustic_);
        set1f(progCaustic_, "uTime", lightT_);
        ugl::drawFullscreen();
        glBindTexture(GL_TEXTURE_2D, caustic_.tex);
        glGenerateMipmap(GL_TEXTURE_2D);
    }

    // =========================================================== the picture
    world_.bind();
    glDisable(GL_BLEND);
    const GLuint p = progWorld_;
    glUseProgram(p);
    const Cave& cave = caves_[caves_[1].done >= bandsOf() ? 1 : 0];
    const GLuint tex[4] = {cave.tex[0], cave.tex[1], cave.tex[2], caustic_.tex};
    const char* names[4] = {"uPlace", "uLightT", "uMatterT", "uCaustic"};
    for (int i = 0; i < 4; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, tex[i]);
        set1i(p, names[i], i);
    }
    glActiveTexture(GL_TEXTURE0);
    set2f(p, "uViewC", viewC_.x, viewC_.y);
    set2f(p, "uViewH", viewH_.x / scale_, viewH_.y / scale_);
    set3f(p, "uEye", eye_);
    set4f(p, "uOpenAt", open_.x, open_.y, open_.z, open_.w);
    set1f(p, "uTime", waterT_);
    set1f(p, "uPx", 2.f * viewH_.y / scale_ / world_.h);
    set1f(p, "uLevel", level);
    set1f(p, "uWave", (0.4f + 0.2f * wm + 0.2f * wp + 1.3f * pull_) * (1.f - 0.8f * overK_));
    set1f(p, "uTilt", 1.15f * saturate(std::fabs(floodV_) / 45.f) * smoothstepf(0.f, 0.12f, share));
    set4f(p, "uLook", look.gain * (0.66f + 0.10f * wm + 0.26f * wp + 0.10f * energyS_), run_, runK_, wet_ * (1.f - share));
    set4f(p, "uUnder", sunK_ * (0.80f + 0.30f * open2_ + 0.10f * energyS_) * (1.f - 0.5f * overK_), sway_, 0.f, share);
    set3f(p, "uGlow", look.glow);
    set3f(p, "uGlow2", lin(look.glow2));
    set3f(p, "uDie", look.die);
    set3f(p, "uSky", lin(look.sky));
    set3f(p, "uSkyHi", lin(look.skyHi));
    set3f(p, "uSun", lin(look.sun));
    set3f(p, "uWater", lin(look.water));
    set3f(p, "uSea", lin(look.sea));
    set3f(p, "uSea2", lin(look.sea2));
    set1f(p, "uHue", 0.10f * waterT_ + 0.10f * sway_);
    {
        // the lamp: beyond the opening, on the axis of its passage (as in BAKE_FS), so that its beams fan out from it
        const vec3 out(open_.x, open_.y, open_.z), in(open_.x * 0.6f, open_.y - 9.f, -40.f), axis = normalize(in - out);
        const vec3 mouth = lerp(out, in, 0.75f), lamp = mouth - normalize(axis + vec3(-0.24f, -0.30f, -0.12f)) * 34.f;
        set3f(p, "uLamp", lamp);
        set4f(p, "uMouth", mouth.x, mouth.y, mouth.z, open_.w * 1.05f);
        set3f(p, "uSunDir", normalize(lamp - eye_));
    }
    set1f(p, "uVar", (float)variant_);
    set1f(p, "uWhite", look.white);
    set1f(p, "uSoft", look.soft);
    set1f(p, "uBeam", wp * (1.f - share) * (1.f - overK_));
    set1f(p, "uSlow", slow_);
    set1f(p, "uReveal", reveal);
    set1f(p, "uLowQ", gfx::effectsLow() ? 1.f : 0.f);
    {
        float r[6][4] = {}, u[10][4] = {};
        for (size_t i = 0; i < rings_.size() && i < 6; i++) { r[i][0] = rings_[i].x; r[i][1] = rings_[i].z; r[i][2] = rings_[i].age; r[i][3] = rings_[i].k; }
        for (size_t i = 0; i < bubbles_.size() && i < 10; i++) { u[i][0] = bubbles_[i].x; u[i][1] = bubbles_[i].y; u[i][2] = bubbles_[i].r; u[i][3] = 1.f; }
        glUniform4fv(ugl::U(p, "uRip"), 6, &r[0][0]);
        glUniform4fv(ugl::U(p, "uBub"), 10, &u[0][0]);
    }
    const float bare = f.bare ? 1.f : 0.f; // (no columns to spare when the world is alone)
    auto col = [&](const char* n, const float (&c)[4]) { // (up past the top, but for an upright screen, whose opening is there)
        set4f(p, n, c[0] / scale_, ws(c[1]) + 60.f * bare, c[2] / scale_, (layout::compact ? ws(c[3]) + 0.3f : 20.f) + 60.f * bare);
    };
    col("uColL", layout::LEFT_COLUMN);
    col("uColR", layout::RIGHT_COLUMN);
    ugl::drawFullscreen();

    // =========================================================== on the screen
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progTone_);
    glBindTexture(GL_TEXTURE_2D, world_.tex);
    set1i(progTone_, "uTex", 0);
    set3f(progTone_, "uBridgeC", bridge_.color);
    set1f(progTone_, "uBridge", worldA);
    set1f(progTone_, "uDim", 1.f - 0.5f * dimT_);
    ugl::drawFullscreen();
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    // the specks in the sunlit water; the drops off the vault
    specks_.clear();
    const vec3 pale = hex(look.rim);
    if (sunK_ > 0.01f)
        for (int i = 0; i < 46; i++) {
            Rng r(0x5EA + 31 * i);
            const float z = r.range(-30.f, 6.f), k = eye_.z / (eye_.z - z);
            float x = r.range(-46.f, 46.f) + 1.2f * std::sin(time_ * 0.23f + i) + sway_ * 0.35f, y = r.range(-22.f, 22.f) + 0.30f * time_ * r.range(0.5f, 1.5f);
            y = std::fmod(y + 220.f, 44.f) - 22.f;
            const float sx = x * k, sy = eye_.y + (y - eye_.y) * k;
            const float tw = 0.45f + 0.55f * std::sin(time_ * r.range(0.4f, 0.9f) + i * 2.1f), a = 0.55f * sunK_ * tw * tw, h = 0.075f * k * r.range(0.6f, 1.2f);
            if (std::fabs(sx) < viewH_.x / scale_) specks_.push_back({{sx * scale_, (sy - viewC_.y) * scale_ + viewC_.y, h * scale_, h * scale_}, {pale.x, pale.y, pale.z, a}});
        }
    for (const Drop& d : drops_) {
        const float k = eye_.z / (eye_.z - d.p.z), sy = eye_.y + (d.p.y - eye_.y) * k;
        specks_.push_back({{d.p.x * k * scale_, (sy - viewC_.y) * scale_ + viewC_.y, 0.055f * k * scale_, (0.10f + 0.016f * d.v) * k * scale_}, {pale.x, pale.y, pale.z, 0.85f}});
    }
    if (!specks_.empty() && worldA < 1.f) {
        for (SpeckInst& s : specks_) s.b[3] *= (1.f - worldA) * reveal;
        glUseProgram(progSpeck_);
        ugl::setMat(progSpeck_, "uVP", vp_);
        glBindVertexArray(speckVao_);
        glBindBuffer(GL_ARRAY_BUFFER, speckVbo_);
        glBufferData(GL_ARRAY_BUFFER, specks_.size() * sizeof(SpeckInst), specks_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)specks_.size());
    }
    if (!f.bare) {
        glUseProgram(progCase_);
        set2f(progCase_, "uViewC", viewC_.x, viewC_.y);
        set2f(progCase_, "uViewH", viewH_.x, viewH_.y);
        set1f(progCase_, "uPx", 2.f * viewH_.y / height_);
        set1f(progCase_, "uA", 1.f);
        set1f(progCase_, "uPanes", 1.f - worldA);
        const vec3 bc = ugl::toSrgb(bridge_.color), bi = ugl::toSrgb(bridge_.ink);
        set3f(progCase_, "uWell", lerp(hex(look.well), bc, bridge));
        set3f(progCase_, "uRim", lerp(hex(look.rim), bi, bridge));
        set3f(progCase_, "uGrid", lerp(hex(look.rim), bi, bridge));
        const vec4 h = boxHold(), n = boxNext();
        set4f(progCase_, "uBoxH", h.x, h.y, h.z, h.w);
        set4f(progCase_, "uBoxN", n.x, n.y, n.z, n.w);
        ugl::drawFullscreen();

        cells_.clear();
        buildBoard(game);
        if (!cells_.empty()) {
            glUseProgram(progCell_);
            ugl::setMat(progCell_, "uVP", vp_);
            vec3 from[7]; // (the ice a change leaves)
            for (int i = 0; i < 7; i++) {
                const vec3 own = hex(LOOKS[variant_].piece[i]);
                from[i] = dropBlocks_ && dropBlocks_->back ? ugl::toSrgb(dropBlocks_->color[i]) : own;
            }
            glUniform3fv(ugl::U(progCell_, "uFrom"), 7, &from[0].x);
            set1f(progCell_, "uLit", 0.6f * sunK_);
            set3f(progCell_, "uLitC", hex(look.sun));
            set1f(progCell_, "uBridge", smoothstepf(0.2f, 0.9f, bridge));
            set3f(progCell_, "uBridgeInk", bi);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, ice_.tex);
            set1i(progCell_, "uIce", 0);
            glBindVertexArray(cellVao_);
            glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
            glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellInst), cells_.data(), GL_STREAM_DRAW);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
        }
    }
    if (!f.panels.empty()) {
        std::vector<float> v;
        for (const HudRect& r : f.panels) {
            const vec3 c = r.custom ? r.color : r.accent ? hex(look.accent) : hex(look.well);
            const float a = std::min(1.f, r.alpha);
            for (int i : {0, 1, 2, 0, 2, 3}) {
                const float q[6] = {r.x + (i == 1 || i == 2 ? r.w : 0.f), r.y + (i > 1 ? r.h : 0.f), c.x, c.y, c.z, a};
                v.insert(v.end(), q, q + 6);
            }
        }
        glUseProgram(progShape_);
        set2f(progShape_, "uRes", (float)width_, (float)height_);
        glBindVertexArray(shapeVao_);
        glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 6));
    }
    if (fade_ < 1.f || dimT_ > 0.001f) {
        // the start's fade over it all, the pause's shade on the blocks
        glUseProgram(progShape_);
        set2f(progShape_, "uRes", (float)width_, (float)height_);
        const float a = 1.f - fade_ * (1.f - 0.25f * dimT_), W = (float)width_, H = (float)height_;
        const float q[36] = {0, 0, 0, 0, 0, a, W, 0, 0, 0, 0, a, W, H, 0, 0, 0, a, 0, 0, 0, 0, 0, a, W, H, 0, 0, 0, a, 0, H, 0, 0, 0, a};
        glBindVertexArray(shapeVao_);
        glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_glacier() {
    static const WorldEntry e{
        "GLACIER", "a hollow melted in the blue ice of a glacier, open on the day, the blocks cut out of its whitened ice, their colours deep in the crevasses; the lake rises with the lines, and in the drop floods the whole cave at once, the sun coming down through the water",
        [] { return std::unique_ptr<World>(new GlacierWorld()); },
        // Fits most songs; the cold, airy, calmer ones a little better.
        [](const SongLook& l) { return 0.85f + 0.15f * l.airWeight + 0.1f * (1.f - l.density) + (l.minor ? 0.05f : 0.f); },
        [] {
            std::vector<std::string> v;
            for (const Look& x : LOOKS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
