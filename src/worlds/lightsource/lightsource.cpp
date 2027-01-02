// LIGHTSOURCE: the blocks are the only light, over a sea of clouds at night.
//
// The well floats in the dark, low over the clouds (clouds.hpp), and what lights them is the game: the stack's two
// hues, one on each side of the well, slowly (a piece landing never makes the sky swing), and close by, softly, the
// falling piece. In the well itself the light is worked out in the board's plane, as an area light (the piece's four
// cells) with a soft falloff and real shadows: the stack's blocks shadow each other and the smoked air behind them, the
// holes under an overhang stay in the dark. The blocks facing the light catch it on their bevels, their far faces stay
// dark.
//
// When a piece locks it keeps shining for a few seconds, then dims smoothly (its color cooling, nothing blinks) while
// the next piece already falls: two or three lights at once for a while. The cells keep a faint ember for a while after.
//
// Staging: a break draws the light in, a verse shows the clouds close by, a chorus lights them nearly twice as far; the
// sea drifts ahead and heaves with the bass and the bars. Before a drop the light draws in; on its first beat it runs
// out over the clouds to the horizon while we rise above them, and rolls on in long swells, one a bar; the stack shines
// brighter, in its own colors; then it all comes back. A cleared row's blocks flare up into white light and burn out
// inside the well (at the real speed even in slow motion), a quad warms the stack's embers, slow motion turns the light
// cold and lets the lamps linger. Game over puts the stack's lights out from the top.
//
// Layout contract: a flat orthographic view at the reference camera's scale on the board plane (like PRISM); the sky is
// seen in perspective through that same plane, so the well never moves in it.
#include "worlds/lightsource/lightsource.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "worlds/lightsource/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

// Sora, SIL Open Font License, see OFL-Sora.txt.
const unsigned char FONT_SORA[] = {
#include "worlds/lightsource/Sora.ttf.inc"
};

namespace shaders = lightsource_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

GLuint compile(const char* vs, const char* fs, const char* name) {
    std::string f(fs);
    f.insert(f.find('\n') + 1, shaders::COMMON_GLSL);
    return ugl::program(vs, f.c_str(), name);
}

vec2 v2(float x, float y) { return vec2{x, y}; }
float lum(const vec3& c) { return 0.3f * c.x + 0.5f * c.y + 0.2f * c.z; }
vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
vec3 mulv(const vec3& a, const vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }

// The variants: the smoked air of the well (air) and its frame (rail), its ambient fill, the lamps' light (and how much
// each piece tints it), the drop's light, the HUD's text and accent, and the seven pieces (I O T S Z J L).
// Each variant's pieces are a two-color palette: side A (I T Z L) in one hue, side B (O J S) in the other, the
// pieces of a side told apart by their value (SHADE below).
struct VariantDef {
    const char* name;
    unsigned air, rail, ambient, light, dropLight, text, accent;
    float tintK;
    unsigned piece[7];
};
const VariantDef VARIANTS[] = {
    // dusk: coral lamps against violet
    {"DUSK", 0x685868, 0x867488, 0x7a78b4, 0xffcdb4, 0xd0bcff, 0xf4e6e6, 0xff9a7c, 0.85f,
     {0xffbfa4, 0xdccaff, 0xff8266, 0x6e4ce6, 0xfa5850, 0xa98eff, 0xe23e54}},
    // neon: hot magenta against cyan (complementary)
    {"NEON", 0x48505e, 0x6a7486, 0x5c6cb4, 0xffffff, 0xff7ae0, 0xdfe6f4, 0x7ae8ff, 0.85f,
     {0xff8ee8, 0xa0f4ff, 0xff40c8, 0x1c8ed0, 0xd01aa0, 0x30d6ff, 0xb01c8c}},
    // candlelight: the flame's orange against a cool sea green
    {"CANDLE", 0x6a5040, 0x86684e, 0x9a6a48, 0xffa848, 0xff7038, 0xf2dcc4, 0xffb060, 0.6f,
     {0xffc070, 0xa2e2cc, 0xf08a3c, 0x3a907e, 0xd05c2a, 0x56b6a2, 0xb44c28}},
    // silver: moonlight, pale blush against pale ice
    {"SILVER", 0x5c5f64, 0x7c8088, 0x8890a4, 0xf4f6ff, 0xa8c4ff, 0xe8eaee, 0xffffff, 0.4f,
     {0xfbe2d8, 0xdeeefa, 0xecb2a4, 0x7a98be, 0xcc8c80, 0xa8c6e6, 0xb07a72}},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

constexpr float FLOOR_Y = -10.06f;
constexpr float EMIT = 0.56f;
constexpr float FACE = 1.25f; // the falling piece's face, against a lamp's
constexpr float FADE = 1.8f; // a lamp dimming to its ember
// Which side of the palette each piece type is on (I O T S Z J L): 0 = A, 1 = B.
const int SIDE[7] = {0, 1, 0, 1, 0, 1, 0};
// each piece type's value within its side (I O T S Z J L)
const float SHADE[7] = {1.f, 1.f, 0.74f, 0.42f, 0.52f, 0.68f, 0.34f};

float hashf(float x) {
    const float s = std::sin(x * 127.1f + 311.7f) * 43758.5453f;
    return s - std::floor(s);
}

// the burn starts at the row's middle and runs to its ends (seconds, a column)
float burnDelay(int x) { return std::fabs(x - 4.5f) * 0.008f; }

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool LightsourceWorld::init(int width, int height) {
    progLight_ = compile(ugl::FULLSCREEN_VS, shaders::LIGHT_FS, "lightsource light");
    progScene_ = compile(ugl::FULLSCREEN_VS, shaders::SCENE_FS, "lightsource scene");
    progBlock_ = compile(shaders::BLOCK_VS, shaders::BLOCK_FS, "lightsource block");
    progFx_ = compile(shaders::FX_VS, shaders::FX_FS, "lightsource fx");
    progFinal_ = compile(ugl::FULLSCREEN_VS, shaders::FINAL_FS, "lightsource final");
    glGenTextures(1, &ownTex_);
    glBindTexture(GL_TEXTURE_2D, ownTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32I, Game::W, Game::H, 0, GL_RGBA_INTEGER, GL_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    progPanel_ = compile(shaders::PANEL_VS, shaders::PANEL_FS, "lightsource panel");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glGenVertexArrays(1, &instVao_);
    glGenBuffers(1, &instVbo_);
    glBindVertexArray(instVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Inst), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glGenVertexArrays(1, &panelVao_);
    glGenBuffers(1, &panelVbo_);
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindVertexArray(0);

    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) { ids_[y][x] = 0; lockAt_[y][x] = -99.f; }
    for (int y = 0; y < Game::H; y++) { rowLive_[y] = y; rowT_[y] = 0.f; rowY_[y] = layout::cellPos(0.f, (float)y).y; }
    clouds_.init(compile);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void LightsourceWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = v2(hw, hh);
    viewC_ = v2(cam.target.x, cam.target.y);
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    px_ = 2.f * hh / height_;
    // the light buffer: half resolution, at most 540 lines, 450 on an integrated GPU (the shadows are soft, the cost is per pixel)
    const float ls = std::min(0.5f, (gfx::effectsLow() ? 450.f : 540.f) / height_);
    lightW_ = std::max(1, (int)std::lround(width_ * ls));
    lightH_ = std::max(1, (int)std::lround(height_ * ls));
    if (lightFbo_) glDeleteFramebuffers(1, &lightFbo_);
    if (lightTex_) glDeleteTextures(1, &lightTex_);
    if (dirTex_) glDeleteTextures(1, &dirTex_);
    glGenFramebuffers(1, &lightFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, lightFbo_);
    GLuint* texs[2] = {&lightTex_, &dirTex_};
    for (int i = 0; i < 2; i++) {
        glGenTextures(1, texs[i]);
        glBindTexture(GL_TEXTURE_2D, *texs[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, lightW_, lightH_, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, *texs[i], 0);
    }
    const GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, bufs);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    sceneT_.destroy();
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
}

LightsourceWorld::~LightsourceWorld() {
    sceneT_.destroy();
    if (lightFbo_) glDeleteFramebuffers(1, &lightFbo_);
    if (lightTex_) glDeleteTextures(1, &lightTex_);
    if (dirTex_) glDeleteTextures(1, &dirTex_);
    if (ownTex_) glDeleteTextures(1, &ownTex_);
    for (GLuint p : {progLight_, progScene_, progBlock_, progFx_, progFinal_, progPanel_}) glDeleteProgram(p);
    for (GLuint v : {instVao_, panelVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, instVbo_, panelVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void LightsourceWorld::setSong(const SongLook& t, float seconds) {
    if (t.variant >= 0) variant_ = t.variant % VARIANT_COUNT;
    else {
        // warm songs (major, bright) get the tungsten or the candle, night songs the neon or the silver
        int v;
        const bool night = t.minor && t.brightness < 0.5f;
        if (night) v = (t.bpm > 118.f || t.airWeight > 0.55f) ? 1 : 3;
        else v = (t.brightness > 0.55f || t.bassWeight < 0.45f) ? 0 : 2;
        if ((t.seed % 5) == 0) v = (v + 1 + (int)((t.seed >> 8) % 3)) % VARIANT_COUNT;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
        variant_ = v;
    }
    rng_ = Rng(t.seed ^ 0x11647ull);
    if (seconds <= 0.f) palSet_ = false;
}

void LightsourceWorld::setLevel(int level, float, float seconds, float impact) {
    level = std::clamp(level, 0, 2);
    if (level < 2) inDrop_ = false;
    if (!hasLevel_ || seconds < 0.1f) {
        hasLevel_ = true;
        level_ = level;
        dropWait_ = 0.f;
        lv_ = lvFrom_ = lvTo_ = (float)level;
        lvT_ = 1.f;
        return;
    }
    const bool rising = level > level_;
    if (rising && level >= 2) dropWait_ = 1.f; // the peak is announced just before its downbeat: wait for drop()
    level_ = level;
    lvFrom_ = lv_;
    lvTo_ = (float)level;
    lvT_ = 0.f;
    lvDur_ = std::clamp(seconds, rising ? 0.8f + 0.8f * (1.f - impact) : 2.5f, 6.f);
}

void LightsourceWorld::drop(float strength) {
    if (level_ >= 2) inDrop_ = true;
    if (open_ > 0.6f) wave_ = 2.f; // (already in one: another wave of light)
    dropWait_ = 0.f;
    dropT_ = 0.f;
    dropAmp_ = 0.6f + 0.4f * saturate(strength);
}

void LightsourceWorld::refresh(float strength) {
    // (nothing lights up on its own: a block brightening out of the blue reads as a glitch)
    (void)strength;
}

vec2 LightsourceWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints LightsourceWorld::hints() const {
    const VariantDef& d = VARIANTS[variant_];
    TransitionHints h;
    h.background = ugl::toLinear(hex(d.air)) * 0.06f;
    h.ink = ugl::toLinear(hex(d.text)) * 0.7f;
    h.accent = ugl::toLinear(hex(d.light));
    h.light = false;
    h.styles = TS_LUMA | TS_INK | TS_REBUILD;
    return h;
}

// =====================================================================================================
// The board, the lamps
// =====================================================================================================

void LightsourceWorld::syncBoard(const Game& g) {
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (g.cell(x, y).type < 0) ids_[y][x] = 0;
        }
    // cells of unknown origin (a board filled for a review, a stack inherited from another world): grouped into
    // pieces of at most four cells of one color, so that they light like pieces
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (g.cell(x, y).type < 0 || ids_[y][x] != 0) continue;
            const int id = nextSynth_++;
            if (nextSynth_ > SYNTH_ID + 1000000) nextSynth_ = SYNTH_ID;
            int todo[8][2], nt = 0, n = 0;
            todo[nt][0] = x; todo[nt][1] = y; nt++;
            while (nt > 0 && n < 4) {
                nt--;
                const int cx = todo[nt][0], cy = todo[nt][1];
                if (ids_[cy][cx] != 0) continue;
                ids_[cy][cx] = id;
                lockAt_[cy][cx] = -99.f;
                n++;
                const int nb[4][2] = {{cx + 1, cy}, {cx - 1, cy}, {cx, cy + 1}, {cx, cy - 1}};
                for (auto& q : nb)
                    if (q[0] >= 0 && q[0] < Game::W && q[1] >= 0 && q[1] < Game::H && nt < 8 && ids_[q[1]][q[0]] == 0 &&
                        g.samePiece(q[0], q[1], x, y)) { todo[nt][0] = q[0]; todo[nt][1] = q[1]; nt++; }
            }
        }
}

// The rows shown this frame: the game's own, or for a clear's first instants the board as it was before it.
void LightsourceWorld::showRows(const Game& g) {
    held_ = goneT_ < GONE_FADE && !g.over();
    int r = Game::H - 1;
    for (int d = Game::H - 1; d >= 0 && held_; d--) {
        rowLive_[d] = gone_[d] ? -1 : r--;
        // (the rows above still where they were: else the stack is already falling, or is another one)
        if (!gone_[d] && g.rowOffset(r + 1) < (r + 1 - d) - 0.02f) held_ = false;
    }
    if (!held_) goneT_ = 99.f;
    for (int d = 0; d < Game::H; d++) {
        if (!held_) rowLive_[d] = d;
        rowT_[d] = rowLive_[d] < 0 ? smoothstepf(0.f, GONE_FADE, goneT_) : 0.f;
        // (a gone row stays at the height it was last seen at)
        if (rowLive_[d] >= 0) rowY_[d] = layout::cellPos(0.f, rowLive_[d] - g.rowOffset(rowLive_[d])).y;
    }
}

// The stack's pieces and, in a drop, how much each one shines.
void LightsourceWorld::buildPieces(const Game& g, float dropK) {
    pieces_.clear();
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const int id = shownId(x, y);
            if (id <= 0 || shownType(g, x, y) < 0) continue;
            PieceInfo* pi = nullptr;
            for (PieceInfo& q : pieces_)
                if (q.id == id) { pi = &q; break; }
            if (!pi) {
                PieceInfo q{};
                q.id = id;
                q.type = shownType(g, x, y);
                pieces_.push_back(q);
                pi = &pieces_.back();
            }
            if (pi->n < 4) {
                pi->cells[pi->n][0] = x;
                pi->cells[pi->n][1] = y;
                pi->w[pi->n] = shownLight(y);
                pi->sum += pi->w[pi->n];
                pi->n++;
            }
        }
    for (PieceInfo& q : pieces_) {
        vec2 c = v2(0.f, 0.f);
        for (int i = 0; i < q.n; i++) {
            const float k = q.w[i] / std::max(1e-4f, q.sum);
            c.x += layout::cellPos((float)q.cells[i][0], 0.f).x * k;
            c.y += rowY_[q.cells[i][1]] * k;
        }
        q.c = c;
        q.level = 0.f;
        if (dropK < 0.002f) continue;
        const float seed = hashf((float)(q.id % 100003) * 0.371f + 1.3f);
        // in a drop the whole stack shines, each piece breathing slowly at its own pace
        q.level = dropK * (0.5f + 0.12f * std::sin(world_ * TAU / (2.6f + 2.4f * seed) + seed * TAU));
    }
}

float LightsourceWorld::pieceLevel(int id) const {
    for (const PieceInfo& q : pieces_)
        if (q.id == id) return q.level;
    return 0.f;
}

void LightsourceWorld::collapseRows(const bool cleared[Game::H]) {
    int ni[Game::H][Game::W];
    float nl[Game::H][Game::W];
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) { ni[y][x] = 0; nl[y][x] = -99.f; }
    int dst = Game::H - 1;
    for (int y = Game::H - 1; y >= 0; y--) {
        if (cleared[y]) continue;
        for (int x = 0; x < Game::W; x++) { ni[dst][x] = ids_[y][x]; nl[dst][x] = lockAt_[y][x]; }
        dst--;
    }
    std::memcpy(ids_, ni, sizeof(ids_));
    std::memcpy(lockAt_, nl, sizeof(lockAt_));
}

// A lamp's intensity: the impact's small flare, the steady light (slowly tiring), a smooth fade.
float LightsourceWorld::lampLevel(const Lamp& l) const {
    const float a = l.age;
    // it takes over the falling piece's light exactly (no flash on the lock), slowly tiring
    if (a < l.hold) return l.power * (1.f - 0.14f * a / std::max(0.1f, l.hold));
    // then it dims smoothly (an eased fade, its color cooling) down to its ember
    const float u = (a - l.hold) / FADE;
    return l.power * 0.86f * (1.f - smoothstepf(0.f, 1.f, u));
    // (0.86: where the steady light ends)
}

bool LightsourceWorld::lampAlive(const Lamp& l) const {
    return l.age < l.hold + FADE;
}

void LightsourceWorld::onEvent(const GameEvent& ev, const Game& g) {
    switch (ev.type) {
    case GameEvent::HardDrop:
        hardPending_ = true;
        break;
    case GameEvent::Spawn:
        pieceOn_ = 0.f;
        break;
    case GameEvent::Lock: {
        // (no syncBoard here: the game has already compacted the board when a clear follows, while ids_ is only
        // collapsed by the Clear event; syncing now would mismatch the two and split the pieces above the clear)
        const int id = nextId_++;
        if (nextId_ > 1000000) nextId_ = 1;
        int type = 0;
        float lowY = 1e9f, x0 = 1e9f, x1 = -1e9f;
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            ids_[c.y][c.x] = id;
            lockAt_[c.y][c.x] = time_;
            type = c.type;
            const vec3 w = layout::cellPos((float)c.x, (float)c.y);
            if (w.y < lowY - 0.1f) { lowY = w.y; x0 = x1 = w.x; }
            else if (std::fabs(w.y - lowY) < 0.1f) { x0 = std::min(x0, w.x); x1 = std::max(x1, w.x); }
        }
        Lamp l;
        l.id = id;
        l.type = type;
        l.seed = rng_.uniform();
        // the steady light lasts a few seconds: longer in a break, shorter in a drop (more lights come and go)
        l.hold = lerpf(lerpf(3.0f, 2.5f, smoothstepf(0.f, 1.f, lv_)), lerpf(2.2f, 1.7f, drop_), smoothstepf(1.f, 2.f, lv_));
        l.power = 1.f;
        lamps_.push_back(l);
        // too many lamps at once: the oldest ones start dying now
        int n = 0;
        for (int i = (int)lamps_.size() - 1; i >= 0; i--)
            if (++n > 4 && lamps_[i].age < lamps_[i].hold) lamps_[i].age = lamps_[i].hold;
        // a small glow where the piece touched down (a hard drop: brighter, longer)
        if (lowY < 1e8f) {
            Contact c;
            c.a = v2(x0 - 0.45f, lowY - 0.5f);
            c.b = v2(x1 + 0.45f, lowY - 0.5f);
            c.c = lightOf(type, dropLoose());
            c.power = hardPending_ ? 1.0f : 0.5f;
            c.life = hardPending_ ? 0.4f : 0.28f;
            contacts_.push_back(c);
        }
        hardPending_ = false;
        break;
    }
    case GameEvent::Clear: {
        bool cleared[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) cleared[c.y] = true;
        const bool quadClear = ev.count >= 4;
        // the rows as they were, for the first instants (see gone_)
        for (int y = 0; y < Game::H; y++) {
            gone_[y] = cleared[y];
            for (int x = 0; x < Game::W; x++) { goneId_[y][x] = ids_[y][x]; goneLock_[y][x] = lockAt_[y][x]; goneType_[y][x] = -1; }
        }
        goneT_ = 0.f;
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            goneType_[c.y][c.x] = c.type;
            goneDrop_[c.y][c.x] = dropAt(c.x, c.y);
            Burn b;
            const vec3 w = layout::cellPos((float)c.x, (float)c.y);
            b.p = v2(w.x, rowY_[c.y]); // (where it is seen: the stack may still be settling from the clear before)
            b.type = c.type;
            b.drop = dropAt(c.x, c.y);
            b.row = c.y;
            b.life = quadClear ? 0.55f : 0.42f;
            b.delay = burnDelay(c.x);
            b.power = quadClear ? 1.3f : 1.f;
            b.seed = rng_.uniform();
            burns_.push_back(b);
        }
        {
            // the afterlight: as strong as the falling piece's light it replaces, fading over a second
            float ys = 0.f;
            int ny = 0;
            vec3 col(0.f);
            for (int y = 0; y < Game::H; y++)
                if (cleared[y]) { ys += layout::cellPos(0.f, (float)y).y; ny++; }
            for (auto& c : ev.cells) col += lightOf(c.type, dropAt(c.x, c.y)) * (1.f / std::max<size_t>(1, ev.cells.size()));
            if (ny > 0) {
                for (int k = 0; k < 4; k++) {
                    const vec3 w = layout::cellPos(1.f + k * 2.33f, 0.f);
                    afterPts_[k] = v2(w.x, ys / ny);
                }
                afterCol_ = col;
                afterT_ = 0.f;
            }
        }
        collapseRows(cleared);
        if (quadClear) quadT_ = 0.f;
        break;
    }
    case GameEvent::TopOut: {
        goneT_ = 99.f;
        // game over: the stack's lights go out, row by row from the top
        int top = Game::H;
        for (auto& c : ev.cells) top = std::min(top, c.y);
        for (auto& c : ev.cells) {
            Burn b;
            const vec3 w = layout::cellPos((float)c.x, (float)c.y);
            b.p = v2(w.x, w.y);
            b.type = c.type;
            b.drop = dropAt(c.x, c.y);
            b.row = c.y;
            b.over = true;
            b.life = 0.9f;
            b.delay = (c.y - top) * 0.07f + rng_.range(0.f, 0.05f);
            b.power = 0.55f;
            b.seed = rng_.uniform();
            burns_.push_back(b);
        }
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) ids_[y][x] = 0;
        lamps_.clear();
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// Lights
// =====================================================================================================

// The light a piece's lamp throws: the variant's light, tinted by the piece; the drop's light, slow motion's cold.
vec3 LightsourceWorld::lightOf(int type, float k) const {
    vec3 p = pieceCol(type, 0.f);
    p = p * (1.f / std::max(0.05f, std::max(p.x, std::max(p.y, p.z))));
    vec3 c = lerp(light_, p, tintK_);
    c = lerp(c, lerp(dropLight_, p, tintK_ * 0.5f), 0.55f * drop_);
    if (k > 0.f) c = blockColor(c * (0.6f / std::max(0.05f, lum(c))), type, k); // (the drop's: its own color, pure)
    c = lerp(c, vec3(0.62f, 0.76f, 1.f), 0.55f * slow_);
    return c * (0.6f / std::max(0.05f, lum(c)));
}

// A lamp's face: the piece's own color (the pieces stay apart), a little of the light's.
vec3 LightsourceWorld::emitOf(int type, float k) const {
    vec3 p = pieceCol(type, k);
    p = p * (1.f / std::max(0.05f, std::max(p.x, std::max(p.y, p.z))));
    vec3 c = lerp(p, lightOf(type, k) * (1.f / 0.6f) * 0.75f, 0.3f);
    // the pieces of a side read apart by their value 
    const int t = type < 0 ? 0 : type > 6 ? 6 : type;
    return c * (0.5f / std::max(0.05f, lum(c)) * lerpf(1.f, SHADE[t], 0.5f));
}

vec3 LightsourceWorld::pieceCol(int type, float k) const { return blockColor(piece_[type < 0 ? 0 : type > 6 ? 6 : type], type, k); }

void LightsourceWorld::buildRows(const Game& g) {
    rowMin_ = Game::H;
    for (int r = 0; r < Game::H; r++) {
        int m = 0;
        for (int x = 0; x < Game::W; x++)
            if (shownType(g, x, r) >= 0) m |= 1 << x;
        rowMask_[r] = m;
        if (m && rowMin_ == Game::H) rowMin_ = r;
    }
    // each cell's piece: the cells sharing its id (a piece spans at most 4 rows); a cell of no known piece: itself
    for (int r = 0; r < Game::H; r++)
        for (int x = 0; x < Game::W; x++) {
            int* o = own_[r][x];
            o[0] = r; o[1] = 1 << x; o[2] = 0; o[3] = 0;
            const int id = shownId(x, r);
            if (id == 0 || shownType(g, x, r) < 0) continue;
            int r0 = r;
            for (int y = std::max(0, r - 3); y < r; y++)
                for (int c = 0; c < Game::W; c++)
                    if (shownId(c, y) == id && shownType(g, c, y) >= 0 && y < r0) r0 = y;
            o[0] = r0; o[1] = 0;
            for (int y = r0; y < std::min(Game::H, r0 + 4); y++)
                for (int c = 0; c < Game::W; c++)
                    if (shownId(c, y) == id && shownType(g, c, y) >= 0) o[1 + (y - r0) / 2] |= 1 << (c + 10 * ((y - r0) & 1));
            o[(r - r0) / 2 + 1] |= 1 << (x + 10 * ((r - r0) & 1));
        }
    glBindTexture(GL_TEXTURE_2D, ownTex_);
    ugl::texSub(Game::W, Game::H, GL_RGBA_INTEGER, GL_INT, own_);
}

void LightsourceWorld::setRowUniforms(GLuint prog) {
    glUniform1fv(ugl::U(prog, "uRowY"), Game::H, rowY_);
    glUniform1iv(ugl::U(prog, "uRowMask"), Game::H, rowMask_);
    glUniform1fv(ugl::U(prog, "uRowT"), Game::H, rowT_);
    set1i(prog, "uRowMin", rowMin_);
    set1f(prog, "uTopY", rowMin_ < Game::H ? rowY_[rowMin_] + 0.5f : -99.f);
}

// =====================================================================================================
// The play: blocks, ghost, previews
// =====================================================================================================

void LightsourceWorld::block(vec2 pos, float scale, const vec3& alb, float kind, const vec3& em, int conn, float alpha,
                                float seed, float burnT, float hot) {
    if (alpha <= 0.003f) return;
    blocks_.push_back({{pos.x, pos.y, scale, alpha}, {alb.x, alb.y, alb.z, kind}, {em.x, em.y, em.z, (float)conn}, {seed, burnT, hot, 0.f}});
}

// A cell's neighbors inside its piece: left 1, right 2, up 4, down 8, and the diagonals up-left 16, up-right 32,
// down-left 64, down-right 128 (game rows: up is y - 1).
int LightsourceWorld::connMask(int cc[4][2], int i) {
    int conn = 0;
    for (int j = 0; j < 4; j++) {
        if (j == i) continue;
        const int dx = cc[j][0] - cc[i][0], dy = cc[j][1] - cc[i][1];
        if (dy == 0 && dx == -1) conn |= 1;
        if (dy == 0 && dx == 1) conn |= 2;
        if (dx == 0 && dy == -1) conn |= 4;
        if (dx == 0 && dy == 1) conn |= 8;
        if (dx == -1 && dy == -1) conn |= 16;
        if (dx == 1 && dy == -1) conn |= 32;
        if (dx == -1 && dy == 1) conn |= 64;
        if (dx == 1 && dy == 1) conn |= 128;
    }
    return conn;
}

void LightsourceWorld::buildBlocks(const Game& g, float ember) {
    // the lamps' levels by lock id
    auto lampOf = [&](int id) -> const Lamp* {
        if (id <= 0) return nullptr;
        const Lamp* best = nullptr;
        for (const Lamp& l : lamps_)
            if (l.id == id && (!best || l.level > best->level)) best = &l;
        return best;
    };
    const float albK = 0.85f;
    // What a face gives, in the drop's color: always the same, just under where a core would burn out.
    const auto lit = [&](const vec3& own, int type, float k) { return k > 0.f ? blockColor(own * (1.f / 0.9f), type, k) * 0.9f : own; };
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const int type = shownType(g, x, y);
            if (type < 0) continue;
            const vec3 p(layout::cellPos((float)x, 0.f).x, rowY_[y], 0.f);
            const int id = shownId(x, y);
            const bool gone = rowLive_[y] < 0;
            int conn = 0, cut = 0; // (cut: the sides joined to a gone cell)
            if (id > 0) {
                if (x > 0 && shownId(x - 1, y) == id) conn |= 1;
                if (x < Game::W - 1 && shownId(x + 1, y) == id) conn |= 2;
                if (y > 0 && shownId(x, y - 1) == id && std::fabs(rowY_[y - 1] - rowY_[y] - 1.f) < 0.02f) conn |= 4;
                if (y < Game::H - 1 && shownId(x, y + 1) == id && std::fabs(rowY_[y] - rowY_[y + 1] - 1.f) < 0.02f) conn |= 8;
                // the diagonals (a concave corner of the piece is carved where both sides are the piece and the
                // diagonal is not)
                auto same = [&](int xx, int yy) {
                    return xx >= 0 && xx < Game::W && yy >= 0 && yy < Game::H && shownId(xx, yy) == id;
                };
                if (same(x - 1, y - 1)) conn |= 16;
                if (same(x + 1, y - 1)) conn |= 32;
                if (same(x - 1, y + 1)) conn |= 64;
                if (same(x + 1, y + 1)) conn |= 128;
                if (!gone && y > 0 && rowLive_[y - 1] < 0) cut |= conn & (4 | 16 | 32);
                if (!gone && y < Game::H - 1 && rowLive_[y + 1] < 0) cut |= conn & (8 | 64 | 128);
            }
            vec3 em(0.f);
            float hot = 0.f;
            const float drop = shownDrop(x, y);
            const vec3 lc = emitOf(type, drop);
            const Lamp* l = lampOf(id);
            float on = 0.f;
            if (l) {
                on = l->level;
                // a dying lamp's filament cools toward a deeper, warmer color
                const float cool = smoothstepf(l->hold, l->hold + 1.8f, l->age);
                // fresh from its fall it is still the falling piece's bright face, easing into a lamp's
                const float fr = 1.f - smoothstepf(0.f, l->hold, l->age);
                em = mulv(lerp(lc, mulv(lc, vec3(1.f, 0.6f, 0.38f)), cool), vec3(EMIT * on * lerpf(1.f, FACE, fr)));
                hot = lerpf(0.25f, 0.6f, fr) * saturate(on);
            }
            // brighter in a drop
            {
                const float dl = pieceLevel(id);
                if (dl > 0.002f) {
                    const vec3 dc = lc * (EMIT * 0.55f * dl);
                    if (lum(dc) > lum(em)) { em = dc; hot = 0.2f * dl; }
                }
            }
            // the ember: a faint glow kept for a while after the lamp went out
            const float age = time_ - (gone ? goneLock_[y][x] : lockAt_[rowLive_[y]][x]);
            if (id > 0 && age > 0.f) {
                const float e = ember * 0.07f * std::exp(-std::max(0.f, age - 4.f) / 16.f);
                const vec3 ec = mulv(lc, vec3(1.f, 0.7f, 0.5f)) * e;
                if (lum(ec) > lum(em)) em = ec;
            }
            // a gone cell stays under its burning one until that covers it; a piece cut by the clear gets its new edge softly
            const float over = smoothstepf(0.f, RISE, goneT_ - (gone ? burnDelay(x) : 0.f));
            const float top = layout::shownLit(p.y), alpha = gone ? (1.f - smoothstepf(0.5f, 1.f, over)) * top : top;
            // (in a drop's color a piece shines the same from NEXT to the stack: no flare as it lands, no ember)
            em = lit(em, type, drop);
            hot *= 1.f - drop;
            block(v2(p.x, p.y), 1.f, pieceCol(type, drop) * (albK * (1.f - 0.85f * drop)), 0.f, em, conn & ~cut, alpha, 0.f, 0.f, hot);
            if (cut) block(v2(p.x, p.y), 1.f, pieceCol(type, drop) * (albK * (1.f - 0.85f * drop)), 0.f, em, conn, (1.f - over) * top, 0.f, 0.f, hot);
        }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        auto connOf = [&](int cc[4][2], int i) { return connMask(cc, i); };
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            // the ghost: self-lit in the falling piece's hue (readable far from any light), on a dark rim (readable
            // over a lit cloud too)
            vec3 ghostCol = lightOf(p.type, dropLoose());
            ghostCol = ghostCol * (0.32f / std::max(0.05f, lum(ghostCol)));
            int gc[4][2];
            g.pieceCells(gp, gc);
            for (int i = 0; i < 4; i++) {
                if (gc[i][1] < 0) continue;
                const vec3 w = layout::cellPos((float)gc[i][0], (float)gc[i][1]);
                block(v2(w.x, w.y), 1.f, ghostCol, 1.f, vec3(0.f), connOf(gc, i), 1.f);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        const vec3 lc = emitOf(p.type, dropLoose()) * lerpf(0.35f, 1.f, smoothstepf(0.f, 1.f, pieceOn_));
        for (int i = 0; i < 4; i++) {
            if (cells[i][1] < 0) continue;
            const vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
            block(v2(w.x, w.y), 1.f, pieceCol(p.type, dropLoose()) * (albK * (1.f - 0.85f * dropLoose())), 0.f, lit(lc * (EMIT * FACE), p.type, dropLoose()), connOf(cells, i), 1.f, 0.f, 0.f, 0.6f * (1.f - dropLoose()));
        }
    }
    // the burning cells of a cleared row (or of the game over)
    for (Burn& b : burns_) {
        b.drop = thrownAt(b.drop);
        if (b.delay > 0.f) {
            if (b.over) block(b.p, 1.f, pieceCol(b.type, b.drop) * albK, 0.f, vec3(0.f), 0, layout::shownLit(b.p.y));
            continue;
        }
        const float u = b.progress();
        const vec3 lc = emitOf(b.type, b.drop);
        if (b.over) {
            // the light goes out: the block fades into the dark
            const float fl = 1.f - smoothstepf(0.f, 1.f, u);
            block(b.p, 1.f, pieceCol(b.type, b.drop) * albK * (1.f - u), 0.f, lc * (EMIT * 0.7f * fl * (1.f - u)), 0, (1.f - smoothstepf(0.6f, 1.f, u)) * layout::shownLit(b.p.y));
            continue;
        }
        block(b.p, 1.f, vec3(0.f), 3.f, lc * (EMIT * 1.9f * b.power), 0, b.rise(), b.seed, u, 0.35f);
    }
    // the previews: unlit lamps waiting, the next one warming up
    auto preview = [&](int type, vec2 center, float sc, float alpha, float warm) {
        if (type < 0) return;
        Piece p{type, 0, 0, 0};
        int cells[4][2];
        g.pieceCells(p, cells);
        float minx = 9, maxx = -9, miny = 9, maxy = -9;
        for (auto& c : cells) {
            minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
            miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
        }
        // (the palette's deepest values lifted a little: a small piece in the dark must still read)
        vec3 pc = pieceCol(type, dropLoose());
        pc = pc * std::min(1.f / std::max(0.05f, std::max(pc.x, std::max(pc.y, pc.z))), std::max(1.f, 0.2f / std::max(0.01f, lum(pc))));
        for (int i = 0; i < 4; i++) {
            const int conn = connMask(cells, i);
            const vec2 pos = v2(center.x + (cells[i][0] - (minx + maxx) * 0.5f) * sc, center.y - (cells[i][1] - (miny + maxy) * 0.5f) * sc);
            block(pos, sc, pc * (albK * (1.f - dropLoose())), 2.f, lit(lightOf(type, dropLoose()) * warm, type, dropLoose()), conn, alpha);
        }
    };
    preview(g.holdType(), v2(layout::HOLD_CENTER.x, layout::HOLD_CENTER.y), layout::previewScale(0), g.holdUsed() ? 0.65f : 1.f, 0.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), v2(c.x, c.y), layout::previewScale(i), 1.f, i == 0 ? 0.08f : 0.f);
    }
}

// =====================================================================================================
// Text
// =====================================================================================================

// The HUD's panels (its lettering: hudLine, the host letters it).
void LightsourceWorld::drawHud(const std::vector<HudRect>& panels, float mul) {
    if (panels.empty()) return;
    const float bridge = saturate(bridge_.amount);
    const vec3 acc = lerp(accent_, bridge_.ink, bridge) * mul;
    const vec3 shadow = ugl::toSrgb(lerp(air_ * 0.004f, bridge_.color, bridge));
    glUseProgram(progPanel_);
    set2f(progPanel_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    for (const HudRect& r : panels) {
        const float q[12] = {r.x, r.y, r.x + r.w, r.y, r.x + r.w, r.y + r.h, r.x, r.y, r.x + r.w, r.y + r.h, r.x, r.y + r.h};
        glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STREAM_DRAW);
        const vec3 c = r.custom ? r.color : r.accent ? ugl::toSrgb(acc) : shadow;
        const float a = saturate(r.accent ? r.alpha * 0.35f : r.alpha * 0.9f);
        glUniform4f(ugl::U(progPanel_, "uColor"), c.x * a, c.y * a, c.z * a, a);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
}

// The HUD in LIGHTSOURCE's typography, lettered by the host (text.hpp): Sora, small widely tracked capitals for the
// labels, the numbers plain and pale, each line on a soft shadow of the night's dark (it reads over a lit
// cloud); the section, the notices and the world's name in the variant's light.
void LightsourceWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* sora = text::font(FONT_SORA);
    const float bridge = saturate(bridge_.amount);
    const vec3 ink = ugl::toSrgb(lerp(text_, bridge_.ink, bridge) * hudMul_);
    const vec3 acc = ugl::toSrgb(lerp(accent_, bridge_.ink, bridge) * hudMul_);
    const float s = height_ / 1080.f;
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a bias on the old distance field (8 px of spread at 64 px), in em
    constexpr float BIAS = 255.f / 16.f / 64.f;
    float bias = 0.02f, shadowA = 0.9f;
    auto put = [&](const std::string& t, float size, float track, float dy, const vec3& c, float a, float b) {
        out.add(t, sora, size, c, track / size, saturate(a));
        out.dy = dy;
        bias = b;
    };
    switch (h.role) {
    case HUD_WORLD: {
        // the name in the accent, the variant smaller and quieter after it
        std::string name, var;
        text::splitWorld(h.text, name, var);
        const float sz = base * 0.86f, tr = base * 0.36f, vsz = base * 0.66f, vtr = base * 0.28f;
        const float a = saturate(0.35f + h.alpha * 1.6f);
        put(name, sz, tr, 0.f, acc, a, 0.03f);
        shadowA = 0.85f;
        if (!var.empty()) {
            out.add("", sora, base, acc, (base * 0.9f - tr) / base); // the gap
            // its cap line (sz - vsz) * 0.75 lower (Sora's capitals: 0.579 of its size)
            out.add(var, sora, vsz, ink, vtr / vsz, a * 0.7f).dy = (0.75f - 0.579f) * (sz - vsz);
        }
        break;
    }
    case HUD_TITLE: put(h.text, base * 0.98f, base * 0.03f, 0.f, ink, h.alpha * 1.3f, 0.03f); break;
    case HUD_INFO: put(h.text, base * 0.9f, base * 0.12f, 0.f, ink, alpha * 0.6f, 0.01f); break;
    case HUD_SECTION: put(h.text, base * 0.86f, base * 0.42f, 0.f, acc, 0.2f + h.alpha * 1.9f, 0.04f); break;
    case HUD_LABEL: put(h.text, base * 0.6f, base * 0.4f, 0.f, ink, alpha * 0.55f, 0.01f); break;
    case HUD_VALUE: put(h.text, base * 1.0f, base * 0.05f, 0.f, ink, alpha * 0.95f, 0.02f); break;
    case HUD_NOTICE: put(h.text, base * 0.95f, base * 0.14f, 0.f, acc, alpha, 0.03f); break;
    case HUD_TOAST: put(h.text, base * 1.15f, base * 0.34f, -base * 0.1f, acc, alpha, 0.04f); break;
    case HUD_TOAST_SUB: put(h.text, base * 0.8f, base * 0.14f, 0.f, ink, alpha, 0.02f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(h.text, base * 1.05f, base * 0.2f, -base * 0.1f, ink, alpha, 0.03f);
        else put(h.text, base * 0.8f, base * 0.06f, 0.f, h.accent ? acc : ink, alpha, 0.02f);
        break;
    default: put(h.text, base * 0.78f, base * 0.05f, 0.f, h.accent ? acc : ink, alpha, 0.02f); break;
    }
    // a soft shadow under the letters (bias .3, softness .34 on the old field), then the fill
    out.look.weight = bias * BIAS;
    out.look.shadow = ugl::toSrgb(lerp(air_ * 0.004f, bridge_.color, bridge));
    out.look.shadowA = shadowA;
    out.look.shadowW = 0.3f * BIAS;
    out.look.shadowSoft = 0.34f * BIAS;
}

// =====================================================================================================
// Frame
// =====================================================================================================

void LightsourceWorld::drawInst(const std::vector<Inst>& v) {
    if (v.empty()) return;
    glBindVertexArray(instVao_);
    glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Inst), v.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)v.size());
}

void LightsourceWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    {
        const VariantDef& d = VARIANTS[variant_];
        const float k = palSet_ ? 1.f - std::exp(-dt * 1.2f) : 1.f;
        palSet_ = true;
        air_ = lerp(air_, ugl::toLinear(hex(d.air)), k);
        rail_ = lerp(rail_, ugl::toLinear(hex(d.rail)), k);
        ambient_ = lerp(ambient_, ugl::toLinear(hex(d.ambient)), k);
        light_ = lerp(light_, ugl::toLinear(hex(d.light)), k);
        dropLight_ = lerp(dropLight_, ugl::toLinear(hex(d.dropLight)), k);
        text_ = lerp(text_, ugl::toLinear(hex(d.text)), k);
        accent_ = lerp(accent_, ugl::toLinear(hex(d.accent)), k);
        tintK_ = lerpf(tintK_, d.tintK, k);
        for (int i = 0; i < 7; i++) piece_[i] = lerp(piece_[i], ugl::toLinear(hex(d.piece[i])), k);
    }
    // the section, from the HUD (a drop, or any other peak: a chorus)
    sectionKnown_ = false;
    for (const HudText& h : f.hud)
        if (h.role == HUD_SECTION) {
            sectionKnown_ = true;
            sectionDrop_ = h.text == "DROP";
        }
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.3f, slow_);
    const float bridge = saturate(bridge_.amount);
    // a break's frame: the clouds alone; the board given is blank, the stack's pieces are kept as they are
    const bool bare = f.bare;
    if (!bare) syncBoard(game);

    if (!f.paused) {
        time_ += dt;
        world_ += wdt;
        if (lvT_ < 1.f) {
            lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
            lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
        }
        dropT_ += dt;
        quadT_ += dt;
        dropWait_ = std::max(0.f, dropWait_ - dt);
        const bool dropish = sectionKnown_ ? sectionDrop_
                                           : (music.hasSong ? music.speed > 1.33f || (inDrop_ && music.speed > 1.26f) : inDrop_);
        const bool hot = level_ >= 2 && dropWait_ <= 0.f && dropish;
        drop_ = hot ? std::min(1.f, drop_ + dt / 0.35f) : std::max(0.f, drop_ - dt / 2.5f);
        chorus_ = approach(chorus_, level_ >= 2 && !hot ? 1.f : 0.f, 1.0f, dt);
        // the lamps age with the world (slow motion lets them linger)
        for (Lamp& l : lamps_) l.age += wdt;
        lamps_.erase(std::remove_if(lamps_.begin(), lamps_.end(), [&](const Lamp& l) { return !lampAlive(l); }), lamps_.end());
        // effects at the real speed (a clear never hangs in slow motion)
        for (Burn& b : burns_) {
            if (b.delay > 0.f) b.delay -= dt * clearPace_;
            else b.t += dt * clearPace_;
        }
        burns_.erase(std::remove_if(burns_.begin(), burns_.end(), [](const Burn& b) { return b.delay <= 0.f && b.t >= b.end(); }), burns_.end());
        afterT_ += dt;
        goneT_ += dt;
        pieceOn_ = std::min(1.f, pieceOn_ + dt / 0.35f);
        for (Contact& c : contacts_) c.t += dt;
        contacts_.erase(std::remove_if(contacts_.begin(), contacts_.end(), [](const Contact& c) { return c.t >= c.life; }), contacts_.end());
        stepSky(f, dt);
    }
    for (Lamp& l : lamps_) l.level = lampLevel(l);
    const float swell = inDrop_ && dropT_ < 12.f ? smoothstepf(0.f, 0.25f, dropT_) * std::exp(-std::max(0.f, dropT_ - 0.25f) / 2.2f) * dropAmp_ : 0.f;
    const float tet = quadT_ < 6.f ? smoothstepf(0.f, 0.3f, quadT_) * std::exp(-std::max(0.f, quadT_ - 0.3f) / 0.9f) : 0.f;

    // ---- The staging: the light's power, its softness and reach, the well's fill.
    const float lvm = smoothstepf(0.f, 1.f, lv_), lvp = smoothstepf(1.f, 2.f, lv_);
    const float worldOn = (1.f - smoothstepf(0.f, 0.8f, bridge)) * (1.f - 0.35f * dimT_);
    const float power = (lerpf(0.75f, 1.f, lvm) + 0.1f * chorus_ * lvp + 0.18f * drop_ + 0.3f * swell) * worldOn;
    const float spread = lerpf(lerpf(1.0f, 0.75f, lvm), 0.6f, lvp * chorus_) * (1.f - 0.4f * drop_);
    const float reach = lerpf(3.5f, 5.f, lvm) + 1.f * chorus_ * lvp + 0.5f * drop_;
    const float ambK = lerpf(0.8f, 1.f, lvm) * (1.f - 0.12f * drop_) * (1.f - 0.25f * slow_) *
                       lerpf(0.2f, 1.f, smoothstepf(0.25f, 0.9f, f.setup) * (1.f - smoothstepf(0.2f, 0.9f, f.teardown)));
    const float ember = (1.f + 2.f * swell + 4.f * tet) * worldOn;

    // ---- The lights.
    showRows(game);
    buildRows(game);
    buildPieces(game, drop_ * worldOn);
    lights_.clear();
    glows_.clear();
    auto cellsOf = [&](int id, LightDef& L) {
        int n = 0;
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++)
                if (shownId(x, y) == id && shownType(game, x, y) >= 0 && n < 4) {
                    L.pts.push_back(vec3(layout::cellPos((float)x, 0.f).x, rowY_[y], shownLight(y)));
                    L.own[n][0] = x;
                    L.own[n][1] = y;
                    n++;
                }
        return n;
    };
    if (game.hasPiece() && !game.over() && !bare) {
        const Piece& p = game.piece();
        int cells[4][2];
        game.pieceCells(p, cells);
        const float dx = game.pieceVisualX() - p.x, dy = game.pieceVisualY() - p.y;
        LightDef L;
        for (int i = 0; i < 4; i++) {
            const vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
            L.pts.push_back(vec3(w.x, w.y, 1.f));
        }
        // the well's first light: stronger and farther-reaching than any lamp, a smaller source (crisper shadows),
        // its energy more in the far term than in the close pool (the cells beside it do not burn out)
        L.color = lightOf(p.type, dropLoose()) * (1.05f * power * smoothstepf(0.f, 1.f, pieceOn_));
        L.reach = reach * 1.35f;
        L.spread = spread * 0.7f;
        L.nearW = 0.6f + 0.1f * drop_;
        L.sub = 4;
        L.rank = 100.f;
        lights_.push_back(L);
    }
    for (const Lamp& l : lamps_) {
        if (l.level < 0.02f || bare) continue;
        LightDef L;
        if (cellsOf(l.id, L) == 0) continue;
        int type = l.type;
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++)
                if (ids_[y][x] == l.id) type = game.cell(x, y).type >= 0 ? game.cell(x, y).type : type;
        const vec3 lc = lightOf(type, dropLoose());
        const float cool = smoothstepf(l.hold, l.hold + 1.8f, l.age);
        // a fresh lamp is exactly the falling piece's light it takes over (the same power, reach and softness: the
        // well does not dim on the lock), then eases into a lamp's
        const float fr = 1.f - smoothstepf(0.f, l.hold, l.age);
        L.color = lerp(lc, mulv(lc, vec3(1.f, 0.6f, 0.38f)), cool) * (l.level * power * lerpf(0.85f, 1.05f, fr));
        L.reach = reach * lerpf(1.f, 1.35f, fr);
        L.spread = spread * lerpf(1.f, 0.7f, fr);
        L.nearW = lerpf(0.8f, 0.6f, fr) + 0.1f * drop_;
        L.sub = 4; // (switching the sample count would pop the shadows)
        L.rank = l.level;
        lights_.push_back(L);
    }
    {
        // the cleared rows burning: one light for them all (r = -1: a light a row would take the slots of a drop's
        // pieces, whose shadows would jump), rising as the light of the blocks they were goes; a game over's: a row each
        for (int r = -1; r < Game::H && !bare; r++) {
            LightDef L;
            vec3 c(0.f);
            float I = 0.f;
            for (const Burn& b : burns_) {
                if ((b.over ? b.row : -1) != r || (b.over && b.delay > 0.f) || L.pts.size() >= (b.over ? 10 : 40)) continue;
                const float u = b.progress();
                const float k = b.over ? 0.35f * (1.f - u) : b.power * b.rise() * (1.f - smoothstepf(0.15f, 1.f, u));
                L.pts.push_back(vec3(b.p.x, b.p.y, 1.f));
                c += lightOf(b.type, b.drop) * k;
                I = std::max(I, k);
            }
            if (L.pts.empty() || I < 0.02f) continue;
            L.color = c * (1.7f / (float)L.pts.size()) * worldOn;
            L.reach = 5.f;
            L.spread = 0.f;
            L.sub = 1;
            L.height = 0.6f;
            L.rank = 50.f * I;
            lights_.push_back(L);
        }
    }
    if (afterT_ < 1.4f && !game.over() && !bare) {
        // (it takes over as the burning rows die out: the burns carry the first instants)
        LightDef L;
        for (int k = 0; k < 4; k++) L.pts.push_back(vec3(afterPts_[k].x, afterPts_[k].y, 1.f));
        L.color = afterCol_ * (1.05f * power * smoothstepf(0.05f, 0.35f, afterT_) * (1.f - smoothstepf(0.35f, 1.4f, afterT_)));
        L.reach = reach * 1.35f;
        L.spread = spread * 0.7f;
        L.nearW = 0.6f + 0.1f * drop_;
        L.height = 1.2f;
        L.sub = 4;
        L.rank = 90.f;
        lights_.push_back(L);
    }
    if (!bare) {
        // a drop: the stack's brightest pieces are lights with shadows, the others glow without (cheap). Which ones
        // cast shadows is eased (each piece's share crossfades between its shadowed light and its glow), so that
        // nothing pops when the order changes; at most as many as the free light slots.
        std::vector<const PieceInfo*> lit;
        for (const PieceInfo& q : pieces_)
            if (q.level > 0.01f) lit.push_back(&q);
        std::sort(lit.begin(), lit.end(), [](const PieceInfo* a, const PieceInfo* b) { return a->level > b->level; });
        const int K = std::max(0, std::min(5, MAXL - 1 - (int)lights_.size()));
        std::vector<std::pair<int, float>> nw;
        for (size_t i = 0; i < lit.size(); i++) {
            float w = 0.f;
            for (auto& e : shadowW_)
                if (e.first == lit[i]->id) w = e.second;
            w = approach(w, (int)i < K ? 1.f : 0.f, 4.f, f.paused ? 0.f : dt);
            nw.push_back({lit[i]->id, w});
        }
        shadowW_ = nw;
        for (size_t i = 0; i < lit.size(); i++) {
            const PieceInfo* q = lit[i];
            const float w = nw[i].second;
            const vec3 lc = lightOf(q->type, dropLoose()) * (q->level * power * 0.3f);
            if (w > 0.01f) {
                LightDef L;
                for (int k = 0; k < q->n; k++) {
                    L.pts.push_back(vec3(layout::cellPos((float)q->cells[k][0], 0.f).x, rowY_[q->cells[k][1]], q->w[k]));
                    L.own[k][0] = q->cells[k][0];
                    L.own[k][1] = q->cells[k][1];
                }
                L.color = lc * w;
                L.reach = 3.5f;
                L.nearW = 0.85f;
                L.height = 1.1f;
                L.spread = 0.f;
                L.sub = 1;
                L.rank = 0.01f; // last: if the slots run out, these become glows
                lights_.push_back(L);
            }
            if (w < 0.99f && (int)glows_.size() < MAXG) glows_.push_back({q->c, lc * (q->sum * 0.85f * (1.f - w)), 1.1f});
        }
    }
    std::stable_sort(lights_.begin(), lights_.end(), [](const LightDef& a, const LightDef& b) { return a.rank > b.rank; });

    // ---- The light pass (the well only, a little round it: nothing else reads it).
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, lightFbo_);
    glViewport(0, 0, lightW_, lightH_);
    glUseProgram(progLight_);
    set4f(progLight_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    setRowUniforms(progLight_);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, ownTex_);
    set1i(progLight_, "uOwn", 3);
    glActiveTexture(GL_TEXTURE0);
    {
        float col[MAXL * 4] = {}, par[MAXL * 4] = {}, par2[MAXL * 4] = {}, own[MAXL * 8], pts[MAXP * 3] = {};
        for (float& o : own) o = -1.f;
        int nl = 0, np = 0;
        for (const LightDef& L : lights_) {
            if (lum(L.color) < 0.002f) continue;
            if (nl >= MAXL || np + (int)L.pts.size() > MAXP) {
                // no slot left: it still shines, without shadows (never dropped: that would pop)
                if ((int)glows_.size() < MAXG && !L.pts.empty()) {
                    vec2 c = v2(0.f, 0.f);
                    float sum = 1e-4f;
                    for (const vec3& p : L.pts) { c.x += p.x * p.z; c.y += p.y * p.z; sum += p.z; }
                    glows_.push_back({v2(c.x / sum, c.y / sum), L.color * (sum * L.nearW), L.height});
                }
                continue;
            }
            col[nl * 4 + 0] = L.color.x; col[nl * 4 + 1] = L.color.y; col[nl * 4 + 2] = L.color.z; col[nl * 4 + 3] = L.reach;
            par[nl * 4 + 0] = (float)np; par[nl * 4 + 1] = (float)L.pts.size(); par[nl * 4 + 2] = (float)L.sub; par[nl * 4 + 3] = L.spread;
            par2[nl * 4 + 0] = L.height; par2[nl * 4 + 1] = L.nearW;
            for (int k = 0; k < 4; k++) { own[nl * 8 + k * 2] = (float)L.own[k][0]; own[nl * 8 + k * 2 + 1] = (float)L.own[k][1]; }
            for (const vec3& p : L.pts) { pts[np * 3] = p.x; pts[np * 3 + 1] = p.y; pts[np * 3 + 2] = p.z; np++; }
            nl++;
        }
        set1i(progLight_, "uNL", nl);
        glUniform4fv(ugl::U(progLight_, "uLColor"), MAXL, col);
        glUniform4fv(ugl::U(progLight_, "uLParam"), MAXL, par);
        glUniform4fv(ugl::U(progLight_, "uLParam2"), MAXL, par2);
        glUniform4fv(ugl::U(progLight_, "uLOwn"), MAXL * 2, own);
        glUniform3fv(ugl::U(progLight_, "uPts"), MAXP, pts);
        float gp[MAXG * 4] = {}, gc[MAXG * 4] = {};
        const int ng = std::min((int)glows_.size(), (int)MAXG);
        for (int i = 0; i < ng; i++) {
            gp[i * 4] = glows_[i].p.x; gp[i * 4 + 1] = glows_[i].p.y; gp[i * 4 + 2] = glows_[i].r;
            gc[i * 4] = glows_[i].c.x; gc[i * 4 + 1] = glows_[i].c.y; gc[i * 4 + 2] = glows_[i].c.z;
        }
        set1i(progLight_, "uNG", ng);
        glUniform4fv(ugl::U(progLight_, "uGPos"), MAXG, gp);
        glUniform4fv(ugl::U(progLight_, "uGCol"), MAXG, gc);
    }
    {
        const auto px = [&](float x) { return (int)std::lround((x - viewC_.x + viewH_.x) / (2.f * viewH_.x) * lightW_); };
        const auto py = [&](float y) { return (int)std::lround((y - viewC_.y + viewH_.y) / (2.f * viewH_.y) * lightH_); };
        glEnable(GL_SCISSOR_TEST);
        glScissor(px(-5.6f), py(-10.6f), px(5.6f) - px(-5.6f), py(13.f) - py(-10.6f));
        ugl::drawFullscreen();
        glDisable(GL_SCISSOR_TEST);
    }

    // ---- The clouds, then the scene (HDR): the clouds, the well's air, the blocks, the glows.
    const float ltx = 1.f / lightW_, lty = 1.f / lightH_;
    // (the darkest places never crushed: holes and shadowed blocks read)
    const vec3 amb = ambient_ * (0.19f * ambK / std::max(0.02f, lum(ambient_)));
    drawSky(f);
    sceneT_.bind();
    glUseProgram(progScene_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, clouds_.tex());
    set1i(progScene_, "uSky", 1);
    {
        float qc[8];
        for (int i = 0; i < 2; i++) {
            const float* r = i ? layout::RIGHT_COLUMN : layout::LEFT_COLUMN;
            qc[i * 4] = (i ? 1.f : -1.f) * layout::COL_X; qc[i * 4 + 1] = 0.5f * (r[1] + r[3]);
            qc[i * 4 + 2] = 1.2f; qc[i * 4 + 3] = 0.5f * (r[3] - r[1]) - 0.8f;
        }
        glUniform4fv(ugl::U(progScene_, "uQuiet"), 2, qc);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, lightTex_);
    set1i(progScene_, "uLight", 0);
    set2f(progScene_, "uLightTexel", ltx, lty);
    set4f(progScene_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(progScene_, "uPx", px_);
    set3f(progScene_, "uAir", air_);
    set3f(progScene_, "uRail", rail_);
    set1f(progScene_, "uWell", bare ? 0.f : 1.f);
    set3f(progScene_, "uAmbient", amb);
    set1f(progScene_, "uFloorY", FLOOR_Y);
    set1f(progScene_, "uBridge", smoothstepf(0.f, 1.f, bridge));
    set3f(progScene_, "uBridgeColor", bridge_.color);
    setRowUniforms(progScene_);
    ugl::drawFullscreen();

    blocks_.clear();
    if (!bare) buildBlocks(game, ember);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progBlock_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, lightTex_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, dirTex_);
    glActiveTexture(GL_TEXTURE0);
    set1i(progBlock_, "uLight", 0);
    set1i(progBlock_, "uLightDir", 1);
    set2f(progBlock_, "uLightTexel", ltx, lty);
    set2f(progBlock_, "uRes", (float)width_, (float)height_);
    setMat(progBlock_, "uVP", vp_);
    set1f(progBlock_, "uPx", px_);
    set3f(progBlock_, "uAmbient", amb);
    set1f(progBlock_, "uAmbBlock", 2.7f);
    set1f(progBlock_, "uBridge", smoothstepf(0.f, 1.f, bridge));
    set3f(progBlock_, "uBridgeInk", bridge_.ink);
    drawInst(blocks_);

    // the glows: a faint halo around the lamps (light in the air), the contacts
    fx_.clear();
    if (game.hasPiece() && !game.over()) {
        const Piece& p = game.piece();
        int cells[4][2];
        game.pieceCells(p, cells);
        const float dx = game.pieceVisualX() - p.x, dy = game.pieceVisualY() - p.y;
        // its bloom: a tight bright halo on each cell and a wide faint one around the piece
        const vec3 c = lightOf(p.type, dropLoose()) * (0.05f * power * pieceOn_);
        vec2 ctr = v2(0.f, 0.f);
        for (int i = 0; i < 4; i++) {
            const vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
            ctr.x += 0.25f * w.x;
            ctr.y += 0.25f * w.y;
            fx_.push_back({{w.x, w.y, 0.f, 0.f}, {1.25f, 1.f, 0.f, 0.f}, {c.x, c.y, c.z, 0.f}, {0.f, 0.f, 0.f, 0.f}});
        }
        const vec3 c2 = c * 0.45f;
        fx_.push_back({{ctr.x, ctr.y, 0.f, 0.f}, {3.6f, 1.f, 0.f, 0.f}, {c2.x, c2.y, c2.z, 0.f}, {0.f, 0.f, 0.f, 0.f}});
    }
    // (a piece just locked keeps that bloom an instant: it goes out softly, not at once)
    for (const Lamp& l : lamps_) {
        const float k = 1.f - smoothstepf(0.f, 0.3f, l.age);
        if (k <= 0.f || bare || game.over()) continue;
        const vec3 c = lightOf(l.type, dropLoose()) * (0.05f * power * k);
        vec3 ctr(0.f);
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) {
                if (shownId(x, y) != l.id) continue;
                const float wx = layout::cellPos((float)x, 0.f).x, s = shownLight(y);
                ctr += vec3(wx * s, rowY_[y] * s, s);
                fx_.push_back({{wx, rowY_[y], 0.f, 0.f}, {1.25f, 1.f, 0.f, 0.f}, {c.x * s, c.y * s, c.z * s, 0.f}, {0.f, 0.f, 0.f, 0.f}});
            }
        const vec3 c2 = c * (0.45f * std::min(1.f, ctr.z * 0.25f));
        if (ctr.z > 0.01f) fx_.push_back({{ctr.x / ctr.z, ctr.y / ctr.z, 0.f, 0.f}, {3.6f, 1.f, 0.f, 0.f}, {c2.x, c2.y, c2.z, 0.f}, {0.f, 0.f, 0.f, 0.f}});
    }
    for (const Contact& ct : contacts_) {
        if (bare) break;
        const float u = ct.t / ct.life;
        const float k = ct.power * smoothstepf(0.f, 0.08f, u) * (1.f - u) * (1.f - u) * worldOn;
        const vec3 c = ct.c * 0.9f;
        fx_.push_back({{ct.a.x, ct.a.y, ct.b.x, ct.b.y}, {0.16f + 0.1f * u, k, 0.f, 0.f}, {c.x, c.y, c.z, 1.f}, {0.f, 0.f, 0.f, 0.f}});
    }
    glBlendFunc(GL_ONE, GL_ONE);
    glUseProgram(progFx_);
    setMat(progFx_, "uVP", vp_);
    drawInst(fx_);
    glDisable(GL_BLEND);

    // ---- The final pass, then the HUD.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progFinal_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progFinal_, "uScene", 0);
    const float fade = (1.f - 0.5f * dimT_) * saturate(f.fade);
    set1f(progFinal_, "uMul", fade);
    ugl::drawFullscreen();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    hudMul_ = fade;
    if (!bare) drawHud(f.panels, fade);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// The sky: the clouds, and how the blocks light them
// =====================================================================================================

// A lamp's hue: the piece's own, deeper than on its face, the same light whatever the hue.
vec3 LightsourceWorld::lampHue(int type, float k) const {
    vec3 c = pieceCol(type, k);
    c = c * (1.f / std::max(0.05f, std::max(c.x, std::max(c.y, c.z))));
    const float deep = c.x >= c.z ? 1.25f : 1.7f; // (an amber as deep as a blue would be a red)
    c = {std::pow(c.x, deep), std::pow(c.y, deep), std::pow(c.z, deep)};
    return c * (0.5f / std::max(0.08f, lum(c)));
}

void LightsourceWorld::stepSky(const Frame& f, float dt) {
    const Game& g = f.game;
    const float td = f.music.toDrop;
    const float ready = !inDrop_ && td >= 0.f && td < 1.6f ? smoothstepf(1.6f, 0.f, td) : 0.f;
    if (wave_ > 0.f) wave_ = wave_ > 1500.f ? 0.f : wave_ + dt * (120.f + wave_ * 3.2f);
    draw_ = std::max(ready, draw_ * std::exp(-dt * 6.f)); // the light draws in, and is let go
    if (inDrop_) { open_ = std::min(1.f, open_ + dt / 0.25f); front_ = std::min(6000.f, std::max(front_, 55.f) + dt * (420.f + front_ * 5.f)); }
    else { front_ = std::max(0.f, std::min(front_, 2500.f) - dt * (60.f + front_ * 2.6f)); open_ = std::max(0.f, open_ - dt / 1.6f); }
    // the sea drifts ahead, faster in a drop, and we rise over it (a spring, its landing soft)
    glideV_ = approach(glideV_, inDrop_ ? 26.f : 3.f + 1.5f * chorus_, 1.6f, dt);
    riseV_ += (((inDrop_ ? 1.f : 0.f) - rise_) * 9.f - riseV_ * 5.4f) * std::min(dt, 0.05f);
    rise_ += riseV_ * std::min(dt, 0.05f);
    glide_ += glideV_ * dt * lerpf(1.f, 0.3f, slow_);
    // a swell a bar, pushed a little on each beat
    const double fb = std::floor(f.music.beat);
    const float fr = (float)(f.music.beat - fb);
    swell_ = 0.5f * PI * ((float)std::fmod(fb, 4096.0) + 0.5f * fr + 0.5f * (1.f - (1.f - fr) * (1.f - fr)));
    bassSlow_ = approach(bassSlow_, saturate(0.5f * (f.music.bandsFast[0] + f.music.bandsFast[1])), 2.f, dt);
    float n[2] = {0.f, 0.f};
    vec3 s[2] = {vec3(0.f), vec3(0.f)};
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const int t = g.cell(x, y).type;
            if (t < 0) continue;
            s[SIDE[t]] += layout::cellPos((float)x, y - g.rowOffset(y));
            n[SIDE[t]] += 1.f;
        }
    for (int i = 0; i < 2; i++) {
        vec3 p = n[i] > 0.f ? s[i] * (1.f / n[i]) : vec3(0.f, -9.f, 0.f);
        p = vec3(i ? 4.f : -4.f, lerpf(p.y, -3.f, 0.6f), 0.f);
        // (the clouds of the two sides stay lit as they are, through a drop too)
        const vec3 c = lampHue(i ? 5 : 2, 0.f) * (g.over() ? 0.25f : 0.7f + 0.3f * std::min(1.f, n[i] / 12.f));
        const float e = skySet_ ? 1.f - std::exp(-dt / 1.6f) : 1.f;
        slowP_[i] = lerp(slowP_[i], p, e);
        slowC_[i] = lerp(slowC_[i], c, e);
    }
    vec3 q = nearP_, c(0.f);
    if (g.hasPiece() && !f.bare) {
        q = vec3(g.pieceVisualX() + 1.f - 4.f, layout::cellPos(0.f, g.pieceVisualY() + 1.f).y, 0.f);
        c = lampHue(g.piece().type, dropLoose());
    }
    const float e = skySet_ ? 1.f - std::exp(-dt / 0.35f) : 1.f;
    nearP_ = lerp(nearP_, q, e);
    nearC_ = lerp(nearC_, c, e);
    skySet_ = true;
}

void LightsourceWorld::drawSky(const Frame& f) {
    lightsource_clouds::View v;
    v.w = width_; v.h = height_;
    v.view = vec4(viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    const float sway = smoothstepf(0.f, 1.f, open_);
    // (in a drop we rise over the sea, its banks lower under us and the horizon opening; the eye sways slowly: the
    // well's plane never moves)
    v.eye = vec3(0.8f * std::sin(world_ * 0.21f) + 6.f * sway * std::sin(world_ * 0.40f), 2.f + 0.6f * std::sin(world_ * 0.17f) + rise_ * (1.8f + 0.7f * std::sin(world_ * 0.29f)), 34.f);
    const float on = (1.f - smoothstepf(0.f, 0.8f, saturate(bridge_.amount))) * smoothstepf(0.f, 0.8f, f.setup) * (1.f - smoothstepf(0.1f, 0.9f, f.teardown));
    // (deeper hues than the blocks'; SILVER in moonlight: silver on one side, ice blue on the other)
    const auto deep = [&](vec3 c, int side) {
        const float l = lum(c);
        c = variant_ != 3 ? vec3(l) + (c - vec3(l)) * 1.18f : lerp(c, (side ? vec3(0.22f, 1.02f, 2.12f) : vec3(0.76f, 0.95f, 1.73f)) * l, 0.85f);
        return vec3(std::max(0.f, c.x), std::max(0.f, c.y), std::max(0.f, c.z));
    };
    // (from the verse on, the clouds close by are well seen; a drop keeps its own light)
    const float lvm = smoothstepf(0.f, 1.f, lv_), full = (variant_ == 3 ? 1.95f : 2.2f) * (1.f + 0.32f * lvm * (1.f - open_)) * on;
    v.hue[0] = deep(slowC_[0], 0) * full; v.hue[1] = deep(slowC_[1], 1) * full;
    v.hue[2] = deep(nearC_, nearC_.z > nearC_.x ? 1 : 0) * (0.8f * on);
    v.near = nearP_;
    v.lamp = v2(0.5f * (slowP_[0].x + slowP_[1].x), 0.5f * (slowP_[0].y + slowP_[1].y));
    v.reach = (lerpf(22.f, 45.f, lvm) + 36.f * chorus_) * (1.f - 0.45f * draw_) * (0.92f + 0.10f * std::sin(swell_ * 0.5f) + 0.22f * bassSlow_);
    v.front = front_; v.open = open_; v.time = world_; v.swell = swell_;
    v.swing = 0.5f * sway * std::sin(swell_ * 0.25f);
    v.rise = rise_; v.wave = wave_; v.glide = glide_; v.bass = bassSlow_;
    v.keep = inDrop_ && front_ < 3000.f ? 0.04f : 0.11f; // (the light is running out: no trail behind it)
    v.dt = f.paused ? 0.f : f.dt;
    clouds_.draw(v);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_lightsource() {
    static const WorldEntry e{
        "LIGHTSOURCE", "the blocks are the only light, over a sea of clouds at night",
        [] { return std::unique_ptr<World>(new LightsourceWorld()); },
        // Darker songs with contrast suit it best (a light in the dark), any tempo.
        [](const SongLook& l) { return 0.7f + 0.3f * (1.f - l.brightness) + 0.2f * l.dynamics; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }(),
        false, {{"TUNGSTEN", 0}}};
    return e;
}
