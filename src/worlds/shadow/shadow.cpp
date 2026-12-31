// SHADOW: the game is a shadow.
//
// One world: a dark room. At the bottom left, on a table, stands a little model of the game: a wooden well with
// little glass blocks in it, the falling piece moving and turning in it, lit by a vintage projector standing beside
// it. The big board on screen is that model's shadow, cast on the plaster wall behind, cell for cell (the model is
// built at the board's own scale, so its shadow lands exactly on the grid): the frame's posts and base in solid
// shadow, each glass block a pool of pure colored light with a deep rim, a fine bright line inside it and a clear
// heart. The ghost is an outline in its color, the previews are small shadows beside it. The beam links them:
// haze and dust drifting near the lamp (never over the well or the HUD).
//
// Staging: the lamp is steady, whatever the music; the dust in its beam swirls on the kicks, more at a peak. In a drop
// glass pieces tumble between the lamp, opened wide and turned to another color, and the wall: their giant see-through
// shadows rush out over the sides on the beats (storm.hpp), never over the well.
// A cleared row's shadow shrinks away while, on the model, its blocks are lifted out and set aside on the table,
// sorted on stacks by color: the table fills up with spent blocks over the song. Slow motion turns the lamp to a cool
// moonlight; game over dims it.
//
// Around a song, the projector is switched on and off. In the setup the model stands first in a faint room light,
// the game's stack already in its well; the projector is rolled in beside it and swung round to the wall; its lamp
// warms up from a dull red filament and its iris opens, throwing the shadow askew (keystoned, turned, shifted) and
// out of focus; a few small nudges align it and the focus is pulled sharp, until the shadow is the playfield, cell
// for cell. In the teardown the iris closes back to a spot and the lamp cools down to dark.
//
// Layout contract: a flat orthographic view of the wall at the reference camera's scale on the board plane; the
// model is ray marched in its own corner with a camera of its own.
#include "worlds/shadow/shadow.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "worlds/registry.hpp"
#include "worlds/shadow/shaders.hpp"

namespace {

// Marcellus, SIL Open Font License, see OFL-Marcellus.txt.
const unsigned char FONT_MARCELLUS[] = {
#include "worlds/shadow/Marcellus-Regular.ttf.inc"
};

namespace shaders = shadow_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;

GLuint compile(const char* vs, const char* fs, const char* name, bool common) {
    std::string f(fs);
    if (common) f.insert(f.find('\n') + 1, shaders::COMMON_GLSL);
    return ugl::program(vs, f.c_str(), name);
}

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
vec3 lin(unsigned v) { return ugl::toLinear(hex(v)); }

struct VariantDef {
    const char* name;
    unsigned light, light2;          // the lamp on the model; what the drop turns it to
    unsigned white, near, far, wide; // the wall as it comes out on screen: lit, the dark near the circle and far, the drop's
    unsigned gel[7];                 // the glass blocks (I O T S Z J L)
    unsigned wood, table, body, room;
    float tableKind;
    unsigned inkDark, inkLight, accent;
};
const VariantDef VARIANTS[] = {
    // a tungsten lamp on a plaster wall in a brown dark, walnut and birch; the drop: a cold blue light
    {"CINEMA", 0xffd29c, 0x6aa8ff, 0xf4e7d2, 0x4a2418, 0x1c0d0f, 0x2e60c0,
     {0x12c4d6, 0xffd018, 0xa43cf0, 0x3ecc3a, 0xf4202c, 0x2458ff, 0xff7a10},
     0xc89a64, 0x7a5034, 0x1f1c1a, 0x070504, 0.f, 0x2b2119, 0xeadcc6, 0xffcf8a},
    // a cold daylight lamp on drafting paper in Prussian blue, a blue-grey board; the drop: an amber light
    {"BLUEPRINT", 0xd2e6ff, 0xffaa55, 0xe9f1f8, 0x1c4272, 0x0a1a36, 0xaa6618,
     {0x10d0ee, 0xffde30, 0x9660ff, 0x18d498, 0xfa4656, 0x2050f0, 0xff8f28},
     0xd9c9a8, 0x5f7686, 0x9cadb9, 0x040608, 1.f, 0x1b2733, 0xdde8f2, 0xa8d4ff},
    // a white stage lamp on a hung screen in a violet dark, black velvet, theatre gels; the drop: a magenta light
    {"COLOR GEL", 0xfff3e4, 0xff4fb4, 0xf5f2ee, 0x3c2a5c, 0x140f26, 0xa83a80,
     {0x00d6e4, 0xffda00, 0xcc24dc, 0x40dc24, 0xff1836, 0x2242ff, 0xff7600},
     0xb89870, 0x2c2930, 0x6a1c1a, 0x050405, 2.f, 0x1d1a1f, 0xeee8e2, 0xffb0dc},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

// the light that comes out of the final pass as this color (its curve undone)
vec3 inkOfLight(const vec3& c) {
    auto f = [](float v) { return -std::log(1.f - std::min(v, 0.97f)) / 1.6f; };
    return {f(c.x), f(c.y), f(c.z)};
}
vec3 glow(unsigned v) { return inkOfLight(lin(v)); }
// the light through a block's glass: a little under its color's, the color a touch richer
vec3 glassGlow(const vec3& c) {
    const float m = std::max(c.x, std::max(c.y, c.z));
    auto f = [&](float x) { return 0.88f * m * std::pow(x / m, 1.03f); };
    return inkOfLight({f(c.x), f(c.y), f(c.z)});
}

const vec3 MOON(0.42f, 0.58f, 1.0f);
constexpr float TABLE_Y = -10.8f, PILE_S = 0.44f;
constexpr int SPILL_W = 32, SPILL_H = 52; // the pieces' light on the wall: x -8 .. 8, y -13 .. 13
constexpr int MAX_FLIGHTS = 24, MAX_SHRINKS = 40;
// the spent blocks stay low: two layers per color in the tray, then the oldest go into the box (three layers)
constexpr int TRAY_MAX = 18, BOX_MAX = 48;
const vec2 BOX_C{7.2f, 1.9f};

float easeInOut(float t) { t = saturate(t); return t * t * (3.f - 2.f * t); }

// A piece's cell joined to its neighbours (the shader's cellShape mask): +x, -x, up, down, and the 2 x 2 corners.
float joinMask(const int cells[4][2], int i) {
    int m = 0;
    for (int j = 0; j < 4; j++) {
        if (j == i) continue;
        const int dx = cells[j][0] - cells[i][0], dy = cells[j][1] - cells[i][1];
        if (dx == 1 && dy == 0) m |= 1;
        if (dx == -1 && dy == 0) m |= 2;
        if (dx == 0 && dy == -1) m |= 4;
        if (dx == 0 && dy == 1) m |= 8;
    }
    for (int k = 0; k < 4; k++) {
        const int sx = (k & 1) ? -1 : 1, sy = (k & 2) ? 1 : -1;
        const int bx = sx > 0 ? 1 : 2, by = sy < 0 ? 4 : 8;
        bool diag = false;
        for (int j = 0; j < 4; j++) diag |= cells[j][0] == cells[i][0] + sx && cells[j][1] == cells[i][1] + sy;
        if ((m & bx) && (m & by) && diag) m |= 16 << k;
    }
    return (float)m;
}
} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool ShadowWorld::init(int width, int height) {
    storm_.init();
    progWall_ = compile(ugl::FULLSCREEN_VS, shaders::WALL_FS, "shadow wall", true);
    progModel_ = compile(shaders::RECT_VS, shaders::MODEL_FS, "shadow model", true);
    progHaze_ = compile(ugl::FULLSCREEN_VS, shaders::HAZE_FS, "shadow haze", false);
    progMatter_ = compile(ugl::FULLSCREEN_VS, shaders::MATTER_FS, "shadow matter", false);
    progCaustic_ = compile(ugl::FULLSCREEN_VS, shaders::CAUSTIC_FS, "shadow caustic", false);
    progGlow_ = compile(ugl::FULLSCREEN_VS, shaders::GLOW_FS, "shadow glow", false);
    glGenTextures(1, &spillTex_);
    glBindTexture(GL_TEXTURE_2D, spillTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, SPILL_W, SPILL_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    for (GLenum f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, f, GL_LINEAR);
    for (GLenum f : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, f, GL_CLAMP_TO_EDGE);
    progFinal_ = compile(ugl::FULLSCREEN_VS, shaders::FINAL_FS, "shadow final", false);
    progCompose_ = compile(shaders::RECT_VS, shaders::COMPOSE_FS, "shadow compose", false);
    progPanel_ = compile(shaders::PANEL_VS, shaders::PANEL_FS, "shadow panel", false);

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glGenVertexArrays(1, &rectVao_);
    glBindVertexArray(rectVao_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glGenVertexArrays(1, &panelVao_);
    glGenBuffers(1, &panelVbo_);
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindVertexArray(0);

    glGenTextures(1, &cellsTex_);
    glBindTexture(GL_TEXTURE_2D, cellsTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, Game::W, Game::H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    // test hook: REFALL_SHADOW_SPENT=N starts with N spent blocks set aside (a late still)
    if (const char* s = std::getenv("REFALL_SHADOW_SPENT"))
        for (int i = 0, n = std::atoi(s); i < n; i++) {
            const int type = (i * 3 + i / 7) % 7, dest = pileDest(type);
            pile_[dest] = std::min(dest >= 7 ? BOX_MAX : TRAY_MAX, pile_[dest] + 1);
        }
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void ShadowWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    // the model's corner: from the screen's left edge to the HUD column, from the bottom up
    modelRect_[0] = viewC_.x - hw - 0.2f;
    corner_ = modelRect_[0] < -14.f; // (an upright screen has no room for the model)
    modelRect_[0] = std::min(modelRect_[0], -21.97f); // (on a narrower screen the model keeps its place by the well)
    sceneT_.destroy();
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    const float pxPerUnit = height_ / (2.f * hh);
    static const float forced = std::getenv("REFALL_SHADOW_SS") ? (float)std::atof(std::getenv("REFALL_SHADOW_SS")) : 0.f;
    // (supersampled: ray marched, it has no other anti-aliasing; less on an integrated GPU, not on a light machine)
    const float ss = forced > 0.f ? forced : gfx::light() ? 0.85f : gfx::effectsLow() ? 1.2f : 1.5f;
    const int mw = std::max(8, (int)std::lround((modelRect_[2] - modelRect_[0]) * pxPerUnit * ss));
    const int mh = std::max(8, (int)std::lround((modelRect_[3] - modelRect_[1]) * pxPerUnit * ss));
    modelT_.destroy();
    modelT_.create(mw, mh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    setupModelCamera();
    storm_.resize(width_, height_, viewC_, viewH_);
    bakeMatter();
}

void ShadowWorld::setupModelCamera() {
    // the camera looks at the model from the front right, a little from above; the projector stands at its left
    const vec3 target(-4.4f, -3.4f, 2.f);
    eye_ = vec3(12.f, 11.5f, 66.f);
    fwd_ = normalize(target - eye_);
    right_ = normalize(cross(fwd_, vec3(0, 1, 0)));
    up_ = cross(right_, fwd_);
    const float aspect = (modelRect_[2] - modelRect_[0]) / (modelRect_[3] - modelRect_[1]);
    tan_.y = std::tan(15.5f * PI / 180.f);
    tan_.x = tan_.y * aspect;
    lensPos0_ = vec3(-11.f, -5.2f, 9.5f);
    lensDir0_ = normalize(vec3(0.f, -0.8f, -0.6f) - lensPos0_);
    placeLens(lensPos0_, lensDir0_);
    if (std::getenv("REFALL_SHADOW_DEBUG")) std::fprintf(stderr, "[shadow] lens on screen %.2f %.2f\n", lensScreen_.x, lensScreen_.y);
}

void ShadowWorld::placeLens(const vec3& pos, const vec3& dir) {
    lensPos_ = pos;
    lensDir_ = dir;
    // where the lens is on screen (board space)
    const vec3 q = lensPos_ - eye_;
    const float z = dot(q, fwd_);
    const float nx = dot(q, right_) / (z * tan_.x), ny = dot(q, up_) / (z * tan_.y);
    lensScreen_ = vec2{lerpf(modelRect_[0], modelRect_[2], nx * 0.5f + 0.5f), lerpf(modelRect_[1], modelRect_[3], ny * 0.5f + 0.5f)};
}

ShadowWorld::~ShadowWorld() {
    storm_.destroy();
    sceneT_.destroy();
    modelT_.destroy();
    matterT_.destroy();
    foldsT_.destroy();
    for (ugl::Target& t : glowT_) t.destroy();
    if (spillTex_) glDeleteTextures(1, &spillTex_);
    for (GLuint p : {progWall_, progModel_, progHaze_, progFinal_, progCompose_, progPanel_, progMatter_, progCaustic_, progGlow_}) glDeleteProgram(p);
    for (GLuint v : {rectVao_, panelVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, panelVbo_}) glDeleteBuffers(1, &b);
    if (cellsTex_) glDeleteTextures(1, &cellsTex_);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void ShadowWorld::setSong(const SongLook& t, float seconds) {
    (void)seconds;
    if (t.variant >= 0) variant_ = t.variant % VARIANT_COUNT;
    else {
        // dark or minor songs get the tungsten cinema, airy bright ones the blueprint, dense punchy ones the gels
        int v = 0;
        if (t.dynamics > 0.6f || t.density > 0.62f) v = 2;
        else if (t.brightness > 0.55f && !t.minor) v = 1;
        if ((t.seed % 4) == 0) v = (v + 1 + (int)((t.seed >> 8) % 2)) % VARIANT_COUNT;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 2)) % VARIANT_COUNT;
        variant_ = v;
    }
    seed_ = t.seed;
    rng_ = Rng(t.seed ^ 0x5AD0ull);
}

void ShadowWorld::setLevel(int level, float energy, float seconds, float impact) {
    level = std::clamp(level, 0, 2);
    (void)energy;
    if (seconds < 0.1f) {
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
    lvDur_ = std::clamp(seconds, rising ? 0.8f + 0.8f * (1.f - impact) : 2.5f, 6.f);
}

void ShadowWorld::drop(float strength) {
    (void)strength;
    storm_.hit();
    swirlAmp_ = std::max(swirlAmp_, 1.2f);
}

vec2 ShadowWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints ShadowWorld::hints() const {
    const VariantDef& d = VARIANTS[variant_];
    TransitionHints h;
    h.background = lin(d.white);
    h.ink = lin(d.inkDark);
    h.accent = lin(d.accent);
    h.light = true;
    h.styles = TS_LUMA | TS_CURTAIN | TS_INK;
    return h;
}

// =====================================================================================================
// The board
// =====================================================================================================

void ShadowWorld::syncIds(const Game& g) {
    // an id is kept only while its cells are one piece's: filled, one type, at most four (anything else, such as a
    // board filled for a review or a stack inherited from another world, is grouped again below)
    int wrong = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (g.cell(x, y).type < 0) { if (ids_[y][x]) { ids_[y][x] = 0; wrong++; } continue; }
            if (!ids_[y][x]) { wrong++; continue; }
            int n = 0;
            bool mixed = false;
            for (int yy = 0; yy < Game::H; yy++)
                for (int xx = 0; xx < Game::W; xx++)
                    if (ids_[yy][xx] == ids_[y][x]) { n++; mixed |= g.cell(xx, yy).type != g.cell(x, y).type; }
            if (n > 4 || mixed) {
                const int bad = ids_[y][x];
                for (int yy = 0; yy < Game::H; yy++)
                    for (int xx = 0; xx < Game::W; xx++)
                        if (ids_[yy][xx] == bad) ids_[yy][xx] = 0;
                wrong++;
            }
        }
    if (!wrong) return;
    // cells of unknown origin (a filled board, a stack inherited from another world): grouped into pieces of at
    // most four cells of one color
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

void ShadowWorld::uploadBoard(const Game& g) {
    unsigned char data[Game::H][Game::W][4];
    for (int y = 0; y < Game::H; y++) {
        rowY_[y] = layout::cellPos(0.f, y - g.rowOffset(y)).y;
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            const int id = ids_[y][x];
            int m = 0;
            if (c.type >= 0 && id) {
                if (x + 1 < Game::W && ids_[y][x + 1] == id) m |= 1;
                if (x > 0 && ids_[y][x - 1] == id) m |= 2;
                if (y > 0 && ids_[y - 1][x] == id && std::fabs(g.rowOffset(y - 1) - g.rowOffset(y)) < 0.02f) m |= 4;
                if (y + 1 < Game::H && ids_[y + 1][x] == id && std::fabs(g.rowOffset(y + 1) - g.rowOffset(y)) < 0.02f) m |= 8;
                // the diagonals of a 2 x 2 square of one piece (+x+y, -x+y, +x-y, -x-y)
                for (int k = 0; k < 4; k++) {
                    const int sx = (k & 1) ? -1 : 1, sy = (k & 2) ? 1 : -1; // (board +y is game row y - 1)
                    const int bx = sx > 0 ? 1 : 2, by = sy < 0 ? 4 : 8;
                    const int xx = x + sx, yy = y + sy;
                    if ((m & bx) && (m & by) && xx >= 0 && xx < Game::W && yy >= 0 && yy < Game::H && ids_[yy][xx] == id) m |= 16 << k;
                }
            }
            board_[y][x] = c.type;
            // (its type + 1, and how far it has changed for the drop's color in 31 steps)
            const float drop = c.type >= 0 ? dropAt(x, y) : 0.f;
            data[y][x][0] = (unsigned char)(c.type + 1 + 8 * (int)std::lround(31.f * drop));
            data[y][x][1] = (unsigned char)m;
            data[y][x][2] = (unsigned char)std::lround(255.f * saturate(c.flash * c.flash) * (1.f - 0.8f * drop)); // (in the drop its color holds as it lands)
            data[y][x][3] = (unsigned char)std::lround(255.f * layout::shown(rowY_[y])); // (fainter over the well's top)
        }
    }
    static const bool check = std::getenv("REFALL_SHADOW_CHECK") != nullptr;
    if (check) {
        // (test hook: every join between two cells must be one piece's: same id, same type)
        int bad = 0;
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) {
                const int m = data[y][x][1];
                const int t = g.cell(x, y).type;
                if ((m & 1) && g.cell(x + 1, y).type != t) bad++;
                if ((m & 4) && g.cell(x, y - 1).type != t) bad++;
                if (t >= 0 && !ids_[y][x]) bad++;
            }
        if (bad) std::fprintf(stderr, "[shadow] check: %d bad joins\n", bad);
    }
    for (int s = 0; s < 24; s++) {
        const float yc = 11.5f - s;
        int best = -1;
        float bd = 1.5f;
        for (int r = 0; r < Game::H; r++) {
            const float dd = std::fabs(rowY_[r] - yc);
            if (dd < bd) { bd = dd; best = r; }
        }
        slot_[s] = (float)best;
    }
    glBindTexture(GL_TEXTURE_2D, cellsTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    ugl::texSub(Game::W, Game::H, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    // the falling piece and its ghost
    for (float& v : piece_) v = 0.f;
    for (float& v : ghost_) v = 0.f;
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        pieceType_ = (float)p.type + 0.9f * dropLoose();
        for (int i = 0; i < 4; i++) {
            const float yy = cells[i][1] + dy;
            const vec3 c = layout::cellPos(cells[i][0] + dx, yy);
            piece_[i * 4 + 0] = c.x; piece_[i * 4 + 1] = c.y; piece_[i * 4 + 2] = joinMask(cells, i);
            piece_[i * 4 + 3] = 1.f; // (above the well too: it spawns there)
        }
        const int gy = g.ghostY();
        if (gy > p.y + 0) {
            for (int i = 0; i < 4; i++) {
                const vec3 c = layout::cellPos((float)cells[i][0], (float)(cells[i][1] - p.y + gy));
                ghost_[i * 4 + 0] = c.x; ghost_[i * 4 + 1] = c.y; ghost_[i * 4 + 2] = joinMask(cells, i);
                ghost_[i * 4 + 3] = 1.f;
            }
        }
    }
    // the previews: small shadows at the HOLD / NEXT anchors
    prev_.clear();
    auto preview = [&](int type, const vec3& center, float scale) {
        if (type < 0 || type >= PIECE_COUNT) return;
        Piece p;
        p.type = type; p.rot = 0; p.x = 0; p.y = 0;
        int cells[4][2];
        g.pieceCells(p, cells);
        float x0 = 99, x1 = -99, y0 = 99, y1 = -99;
        for (auto& c : cells) { x0 = std::min(x0, (float)c[0]); x1 = std::max(x1, (float)c[0]); y0 = std::min(y0, (float)c[1]); y1 = std::max(y1, (float)c[1]); }
        const float cx = 0.5f * (x0 + x1), cy = 0.5f * (y0 + y1);
        for (int i = 0; i < 4; i++) {
            prev_.push_back(center.x + (cells[i][0] - cx) * scale);
            prev_.push_back(center.y - (cells[i][1] - cy) * scale);
            prev_.push_back(scale);
            prev_.push_back((float)type + 8.f * joinMask(cells, i)); // (the type and the join mask)
        }
    };
    preview(g.holdType(), layout::HOLD_CENTER, layout::previewScale(0));
    for (int i = 0; i < 3; i++) preview(g.next(i), layout::nextCenter(i), layout::previewScale(i));
}

vec2 ShadowWorld::pileCenter(int type) const {
    // a low tray at the table's front right, out of the beam: four stacks in front, three behind
    if (type < 4) return vec2{1.6f + type * 1.55f, 6.0f};
    return vec2{2.4f + (type - 4) * 1.55f, 4.45f};
}

int ShadowWorld::pileDest(int type) const {
    return pile_[type] + reserved_[type] < TRAY_MAX ? type : 7;
}

int ShadowWorld::slotOf(int dest, int n) {
    if (dest >= 7 && n >= BOX_MAX) return BOX_MAX - 16 + n % 16; // (a full box: on its top layer)
    return std::min(n, dest >= 7 ? BOX_MAX - 1 : TRAY_MAX - 1);
}

vec3 ShadowWorld::dropGel(int type) const { return blockColor(lin(VARIANTS[variant_].gel[std::clamp(type, 0, 6)]), type, 1.f); }

vec3 ShadowWorld::pileSlot(int dest, int n) const {
    const bool box = dest >= 7;
    const int N = box ? 4 : 3, per = N * N;
    n = slotOf(dest, n);
    const vec2 c = box ? BOX_C : pileCenter(dest);
    const int layer = n / per, i = n % per;
    const float H = 0.5f * N * PILE_S;
    return vec3(c.x - H + (i % N + 0.5f) * PILE_S, TABLE_Y + 0.12f + (layer + 0.5f) * PILE_S, c.y - H + (i / N + 0.5f) * PILE_S);
}

void ShadowWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock:
    case GameEvent::Fill: {
        const int id = nextId_++;
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) ids_[c.y][c.x] = id;
        break;
    }
    case GameEvent::Clear: {
        // lifted out of the model, row by row from the bottom, from the middle out, and set on their stacks
        int rowsSeen[Game::H] = {};
        int k = 0;
        for (int y = Game::H - 1; y >= 0; y--) {
            bool any = false;
            for (auto& c : ev.cells) any |= c.y == y;
            if (any) rowsSeen[y] = ++k;
        }
        // the piece ids follow the rows down exactly as the game compacts its board (else stale ids would merge
        // cells of different pieces, and the model's and the shadow's shapes would no longer be the pieces')
        {
            bool full[Game::H] = {};
            for (auto& c : ev.cells)
                if (c.y >= 0 && c.y < Game::H) full[c.y] = true;
            // a piece cut by the clear: each part keeps its own id (the part above falls by more rows than the
            // part below, and stays a separate shape even once they touch again)
            int below[Game::H] = {};
            for (int y = Game::H - 2; y >= 0; y--) below[y] = below[y + 1] + (full[y + 1] ? 1 : 0);
            std::vector<std::pair<long long, int>> remap;
            for (int y = 0; y < Game::H; y++)
                for (int x = 0; x < Game::W; x++) {
                    if (full[y] || !ids_[y][x] || below[y] == 0) continue;
                    const long long key = (long long)ids_[y][x] * 64 + below[y];
                    int nid = 0;
                    for (auto& r : remap) if (r.first == key) nid = r.second;
                    if (!nid) { nid = nextId_++; remap.push_back({key, nid}); }
                    ids_[y][x] = nid;
                }
            int nb[Game::H][Game::W] = {};
            int dst = Game::H - 1;
            for (int y = Game::H - 1; y >= 0; y--) {
                if (full[y]) continue;
                std::memcpy(nb[dst], ids_[y], sizeof(ids_[y]));
                dst--;
            }
            std::memcpy(ids_, nb, sizeof(ids_));
        }
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H) continue;
            const int type = std::clamp(c.type, 0, 6);
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            const float order = (rowsSeen[c.y] - 1) * 0.22f + std::fabs(c.x - 4.5f) * 0.035f;
            if ((int)shrinks_.size() < MAX_SHRINKS) shrinks_.push_back({p.x, p.y, -std::fabs(c.x - 4.5f) * 0.012f, type, dropAt(c.x, c.y)});
            const int dest = pileDest(type);
            const int n = pile_[dest] + reserved_[dest];
            if ((int)flights_.size() < MAX_FLIGHTS) {
                Flight f;
                f.from = vec3(p.x, p.y, 0.f);
                f.to = pileSlot(dest, n);
                f.dest = dest;
                f.slot = slotOf(dest, n);
                f.drop = dropAt(c.x, c.y);
                f.axis = normalize(vec3(rng_.uniform() - 0.5f, rng_.uniform() - 0.5f, rng_.uniform() - 0.5f) + vec3(0.f, 0.f, 0.3f));
                f.t = -order;
                f.dur = 1.05f + 0.15f * rng_.uniform();
                f.spin = (rng_.uniform() < 0.5f ? -1.f : 1.f) * (1.f + rng_.uniform()) * PI * 0.5f;
                f.type = type;
                flights_.push_back(f);
                reserved_[dest]++;
            } else pile_[dest] = std::min(dest >= 7 ? BOX_MAX : TRAY_MAX, pile_[dest] + 1);
        }
        if (ev.count >= 4) swirlAmp_ = std::max(swirlAmp_, 1.5f);
        break;
    }
    case GameEvent::TopOut: overT_ = 0.f; break;
    default: break;
    }
}

// =====================================================================================================
// Text
// =====================================================================================================

float ShadowWorld::wallLightAt(float px, float py) const {
    // (the CPU twin of the wall's circle: is this pixel on the lit wall or in the dark around it?)
    const float bx = viewC_.x + (px / width_ * 2.f - 1.f) * viewH_.x;
    const float by = viewC_.y + (1.f - py / height_ * 2.f) * viewH_.y;
    const float qx = bx / 13.6f, qy = (by - 0.3f) / 12.9f;
    const float r = std::sqrt(qx * qx + qy * qy);
    return smoothstepf(1.02f, 0.9f, r) * (by > TABLE_Y ? 1.f : 0.f);
}

// The HUD's panels (its lettering: hudLine, the host letters it).
void ShadowWorld::drawHud(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    const vec3 acc = hex(VARIANTS[variant_].accent);
    glUseProgram(progPanel_);
    set2f(progPanel_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    for (const HudRect& r : panels) {
        const float q[12] = {r.x, r.y, r.x + r.w, r.y, r.x + r.w, r.y + r.h, r.x, r.y, r.x + r.w, r.y + r.h, r.x, r.y + r.h};
        glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STREAM_DRAW);
        const vec3 c = r.custom ? r.color : r.accent ? acc : vec3(0.03f, 0.025f, 0.02f);
        const float a = saturate(r.accent ? r.alpha * 0.35f : r.alpha * 0.9f);
        glUniform4f(ugl::U(progPanel_, "uColor"), c.x * a, c.y * a, c.z * a, a);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
}

// The HUD in SHADOW's typography, lettered by the host (text.hpp): Marcellus, set on the wall like the titles of a
// magic-lantern slide. On the lit wall the letters are dark (shadows themselves), in the dark around the circle they
// are pale, each on a soft halo of the other.
void ShadowWorld::hudLine(const HudText& h, text::Line& out) {
    const VariantDef& d = VARIANTS[variant_];
    const vec3 dark = hex(d.inkDark), pale = hex(d.inkLight), acc = hex(d.accent);
    text::Font* marcellus = text::font(FONT_MARCELLUS);
    const float s = height_ / 1080.f, mul = hudMul_;
    const float base = h.scale * 12.f;
    const float alpha = saturate(h.alpha) * mul;
    // a bias on the old distance field (8 px of spread at 64 px), in em
    constexpr float BIAS = 255.f / 16.f / 64.f;
    out.look.shadowW = 0.25f * BIAS;
    out.look.shadowSoft = 0.3f * BIAS;
    out.look.weight = 0.02f * BIAS;
    auto put = [&](const std::string& t, float size, float track, float dy, bool accent, float a) {
        out.add(t, marcellus, size, vec3(1.f), track / size, saturate(a));
        out.dy = dy;
        // how lit the wall is under the line's middle (its width roughly from its letters)
        size_t n = 0;
        for (unsigned char c : t) n += (c & 0xC0) != 0x80;
        const float w = n * (size * 0.6f + track);
        const float lit = wallLightAt(ugl::hudLeft(h, w, width_) + w * 0.5f, h.y + size * 0.5f);
        out.spans.back().ink = (accent ? lerp(acc, dark * 1.2f, lit) : lerp(pale, dark, lit)) * mul;
        out.look.shadow = lerp(vec3(0.02f, 0.018f, 0.015f), pale, lit);
        out.look.shadowA = lerpf(0.7f, 0.25f, lit);
    };
    switch (h.role) {
    case HUD_WORLD: {
        // the name in the accent, the variant smaller and pale after it, on a dark halo
        std::string name, var;
        text::splitWorld(h.text, name, var);
        const float sz = base * 0.9f, tr = base * 0.34f, vsz = base * 0.68f, vtr = base * 0.26f;
        const float a = saturate(0.35f + h.alpha * 1.6f) * mul;
        out.add(name, marcellus, sz, acc * mul, tr / sz, a);
        if (!var.empty()) {
            out.add("", marcellus, base, acc, (base * 0.9f - tr) / base); // the gap
            // its cap line (sz - vsz) * 0.75 lower (Marcellus' capitals: 0.558 of its size)
            out.add(var, marcellus, vsz, pale * mul, vtr / vsz, a * 0.75f).dy = (0.75f - 0.558f) * (sz - vsz);
        }
        out.look.shadow = vec3(0.02f);
        out.look.shadowA = 0.7f;
        out.look.weight = 0.03f * BIAS;
        break;
    }
    case HUD_TITLE: put(h.text, base * 1.0f, base * 0.04f, 0.f, false, saturate(h.alpha * 1.3f) * mul); break;
    case HUD_INFO: put(h.text, base * 0.74f, base * 0.12f, 0.f, false, alpha * 0.65f); break;
    case HUD_SECTION: put(h.text, base * 0.88f, base * 0.42f, 0.f, true, saturate(0.2f + h.alpha * 1.9f) * mul); break;
    case HUD_LABEL: put(h.text, base * 0.66f, base * 0.42f, 0.f, false, saturate(alpha * 1.3f)); break;
    case HUD_VALUE: put(h.text, base * 1.05f, base * 0.05f, 0.f, false, alpha); break;
    case HUD_NOTICE: put(h.text, base * 0.95f, base * 0.14f, 0.f, true, alpha); break;
    case HUD_TOAST: put(h.text, base * 1.2f, base * 0.34f, -base * 0.1f, false, alpha); break;
    case HUD_TOAST_SUB: put(h.text, base * 0.82f, base * 0.14f, 0.f, false, alpha); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(h.text, base * 1.05f, base * 0.2f, -base * 0.1f, false, alpha);
        else put(h.text, base * 0.8f, base * 0.06f, 0.f, h.accent, alpha);
        break;
    default: put(h.text, base * 0.8f, base * 0.05f, 0.f, h.accent, alpha); break;
    }
}

// =====================================================================================================
// Frame
// =====================================================================================================

void ShadowWorld::setCommon(GLuint prog) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, cellsTex_);
    set1i(prog, "uCells", 0);
    glUniform1fv(ugl::U(prog, "uRowY"), 22, rowY_);
    glUniform1fv(ugl::U(prog, "uSlot"), 24, slot_);
    glUniform4fv(ugl::U(prog, "uPiece"), 4, piece_);
    set1f(prog, "uPieceType", pieceType_);
}

// The setup's choreography, from its progress (0 .. 1, ~5.2 s: the black lifting over its first 0.38, the game
// coming in over its last 0.31). Only from `setup`, so the world alone and the whole frame always agree; all of it
// at rest at 1.
ShadowWorld::Setup ShadowWorld::setupAt(float s) const {
    Setup u;
    const float t = s * 5.2f; // (seconds)
    // a faint cool room light while the projector is off: the model on its table, dim, its stack in the well barely
    // readable (it comes to life in the lamp's light)
    u.fill = smoothstepf(0.f, 0.22f, s) * (1.f - smoothstepf(0.42f, 0.62f, s));
    // the projector rolled in from the left on its stand, swung round toward the wall, settling with a small sway
    const float r = saturate((s - 0.08f) / 0.34f);
    const float roll = 1.f + 2.2f * (r - 1.f) * (r - 1.f) * (r - 1.f) + 1.2f * (r - 1.f) * (r - 1.f); // (eased out, overshooting a touch)
    // then aimed: misaligned when its lamp comes on, nudged in a few small corrections, eased to rest
    const float a = 1.f - easeInOut((s - 0.54f) / 0.36f);
    const float focus = 1.f - easeInOut((s - 0.6f) / 0.32f); // (the focus pulled a little after)
    const float nudge = a * (0.55f * std::sin(t * 6.1f) + 0.3f * std::sin(t * 10.7f + 1.3f)) * smoothstepf(0.44f, 0.54f, s);
    const float yaw = 0.75f * (1.f - roll) + 0.07f * a + 0.025f * nudge, pitch = -0.45f * (1.f - roll) - 0.05f * a + 0.02f * nudge;
    auto rotY = [](vec3 v, float g) { return vec3(v.x * std::cos(g) + v.z * std::sin(g), v.y, -v.x * std::sin(g) + v.z * std::cos(g)); };
    vec3 d = rotY(lensDir0_, yaw);
    d = normalize(d + vec3(0.f, pitch, 0.f));
    u.lensDir = d;
    u.lensPos = lensPos0_ + vec3(-11.f, 0.4f, 3.5f) * (1.f - roll);
    u.lamp = smoothstepf(0.38f, 0.56f, s);
    u.iris = smoothstepf(0.41f, 0.6f, s);
    // its shadow on the wall: thrown askew (keystoned toward the far side, turned, shifted, stretched), out of focus
    u.key = vec2{0.014f * a, 0.017f * a};
    u.rot = 0.075f * a + 0.025f * nudge;
    u.off = vec2{-1.6f * a + 0.4f * nudge, -1.2f * a + 0.3f * nudge};
    u.scale = vec2{1.f + 0.05f * a, 1.f + 0.09f * a};
    u.blur = std::max(0.f, 0.7f * focus + 0.2f * focus * std::sin(t * 4.3f));
    return u;
}

// =====================================================================================================
// The wall, the model's glow
// =====================================================================================================

// The wall's matter for this size of the screen, and the glow's buffers.
void ShadowWorld::bakeMatter() {
    GLint fbo = 0, vp[4];
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_VIEWPORT, vp);
    matterT_.destroy();
    matterT_.create(width_, height_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    if (!foldsT_.tex) {
        foldsT_.create(512, 512, GL_R8, GL_RED);
        foldsT_.bind();
        glUseProgram(progCaustic_);
        ugl::drawFullscreen();
        glBindTexture(GL_TEXTURE_2D, foldsT_.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        for (GLenum w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, w, GL_REPEAT);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    matterT_.bind();
    glUseProgram(progMatter_);
    set2f(progMatter_, "uViewC", viewC_.x, viewC_.y);
    set2f(progMatter_, "uViewH", viewH_.x, viewH_.y);
    set2f(progMatter_, "uFrom", -30.f, -16.f);
    ugl::drawFullscreen();
    const float m = 2.5f; // (its halo goes past the model's corner)
    glowRect_[0] = modelRect_[0]; glowRect_[1] = modelRect_[1];
    glowRect_[2] = modelRect_[2] + m; glowRect_[3] = modelRect_[3] + m;
    const float px = height_ / (2.f * viewH_.y) / 5.f;
    for (ugl::Target& t : glowT_) {
        t.destroy();
        t.create(std::max(4, (int)((glowRect_[2] - glowRect_[0]) * px)), std::max(4, (int)((glowRect_[3] - glowRect_[1]) * px)), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
}

// The pieces' light on the wall round them: each cell's color on a small grid, blurred.
void ShadowWorld::uploadSpill() {
    static thread_local float a[SPILL_H][SPILL_W][4], b[SPILL_H][SPILL_W][4];
    std::memset(a, 0, sizeof(a));
    vec3 c[7], to[7];
    for (int i = 0; i < 7; i++) {
        c[i] = lin(VARIANTS[variant_].gel[i]);
        c[i] = c[i] * (1.f / std::max(c[i].x, std::max(c[i].y, c[i].z)));
        to[i] = dropGel(i);
        to[i] = to[i] * (1.f / std::max(to[i].x, std::max(to[i].y, std::max(to[i].z, 1e-3f))));
    }
    auto put = [&](float x, float y, int type, float drop, float k) {
        const vec3 g = drop > 0.f ? lerp(c[type], to[type], drop) : c[type];
        const float gx = (x - 0.5f + 8.f) * 2.f, gy = (y - 0.5f + 13.f) * 2.f;
        const int ix = (int)std::floor(gx), iy = (int)std::floor(gy);
        for (int j = 0; j < 3; j++)
            for (int i = 0; i < 3; i++) {
                const int xx = ix + i, yy = iy + j;
                if (xx < 0 || yy < 0 || xx >= SPILL_W || yy >= SPILL_H) continue;
                const float w = k * saturate(std::min(gx + 2.f, xx + 1.f) - std::max(gx, (float)xx)) * saturate(std::min(gy + 2.f, yy + 1.f) - std::max(gy, (float)yy));
                float* t = a[yy][xx];
                t[0] += g.x * w; t[1] += g.y * w; t[2] += g.z * w; t[3] += w;
            }
    };
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if (board_[y][x] >= 0) put(x - 4.5f, rowY_[y], board_[y][x], dropAt(x, y), 1.f);
    for (int i = 0; i < 4; i++)
        if (piece_[i * 4 + 3] > 0.5f) put(piece_[i * 4], piece_[i * 4 + 1], (int)pieceType_, dropLoose(), 1.f);
    const float K[6] = {0.176f, 0.161f, 0.123f, 0.079f, 0.042f, 0.007f};
    for (int y = 0; y < SPILL_H; y++)
        for (int x = 0; x < SPILL_W; x++)
            for (int k = 0; k < 4; k++) {
                float s = a[y][x][k] * K[0];
                for (int i = 1; i < 6; i++) s += K[i] * ((x >= i ? a[y][x - i][k] : 0.f) + (x + i < SPILL_W ? a[y][x + i][k] : 0.f));
                b[y][x][k] = s;
            }
    unsigned char px[SPILL_H][SPILL_W][4];
    for (int y = 0; y < SPILL_H; y++)
        for (int x = 0; x < SPILL_W; x++)
            for (int k = 0; k < 4; k++) {
                float s = b[y][x][k] * K[0];
                for (int i = 1; i < 6; i++) s += K[i] * ((y >= i ? b[y - i][x][k] : 0.f) + (y + i < SPILL_H ? b[y + i][x][k] : 0.f));
                px[y][x][k] = (unsigned char)(255.f * std::sqrt(saturate(s)) + 0.5f);
            }
    glBindTexture(GL_TEXTURE_2D, spillTex_);
    ugl::texSub(SPILL_W, SPILL_H, GL_RGBA, GL_UNSIGNED_BYTE, px);
}

void ShadowWorld::drawWall(const Setup& su, const vec3& lamp, const float* circle, bool model, bool bare, const std::vector<float>& clr) {
    uploadSpill();
    const GLuint p = progWall_;
    const VariantDef& V = VARIANTS[variant_];
    glUseProgram(p);
    setCommon(p);
    set2f(p, "uViewC", viewC_.x, viewC_.y);
    set2f(p, "uViewH", viewH_.x, viewH_.y);
    set3f(p, "uLamp", lamp);
    set3f(p, "uWhite", glow(V.white));
    set3f(p, "uNear", glow(V.near));
    set3f(p, "uFar", glow(V.far));
    set3f(p, "uKind", vec3(variant_ == 0 ? 1.f : 0.f, variant_ == 1 ? 1.f : 0.f, variant_ == 2 ? 1.f : 0.f));
    set4f(p, "uCircle1", circle[0], circle[1], circle[2], circle[3]);
    set1f(p, "uBare", model ? 0.f : 1.f);
    set1f(p, "uBlur", su.blur);
    set4f(p, "uWarp", su.key.x, su.key.y, su.rot, 0.f);
    set4f(p, "uWarpS", su.off.x, su.off.y, su.scale.x, su.scale.y);
    vec3 gel[7];
    for (int i = 0; i < 7; i++) gel[i] = glassGlow(lin(V.gel[i]));
    glUniform3fv(ugl::U(p, "uGel"), 7, &gel[0].x);
    for (int i = 0; i < 7; i++) gel[i] = glassGlow(dropGel(i));
    glUniform3fv(ugl::U(p, "uDropGel"), 7, &gel[0].x);
    set1f(p, "uLoose", dropLoose());
    glUniform4fv(ugl::U(p, "uGhost"), 4, ghost_);
    set1f(p, "uGhostA", bare ? 0.f : 1.f);
    const int prevN = std::min(16, (int)prev_.size() / 4), clrN = std::min(40, (int)clr.size() / 4);
    if (prevN) glUniform4fv(ugl::U(p, "uPrev"), prevN, prev_.data());
    set1i(p, "uPrevN", prevN);
    if (clrN) glUniform4fv(ugl::U(p, "uClr"), clrN, clr.data());
    set1i(p, "uClrN", clrN);
    storm_.wallUniforms(p);
    set3f(p, "uWide", glow(V.wide) * ugl::luma(lamp));
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, matterT_.tex);
    set1i(p, "uMatter", 2);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, spillTex_);
    set1i(p, "uSpill", 3);
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D, foldsT_.tex);
    set1i(p, "uFolds", 4);
    set1f(p, "uFoldLod", std::log2(foldsT_.w * 0.165f * 2.f * viewH_.y / height_));
    glActiveTexture(GL_TEXTURE0);
    ugl::drawFullscreen();
}

// The model's glow (three small passes): added over it, past its corner.
void ShadowWorld::drawGlow(const vec3& light1) {
    glUseProgram(progGlow_);
    set1i(progGlow_, "uTex", 0);
    glActiveTexture(GL_TEXTURE0);
    for (int i = 0; i < 3; i++) {
        glowT_[i & 1].bind();
        glBindTexture(GL_TEXTURE_2D, i == 0 ? modelT_.tex : glowT_[(i + 1) & 1].tex);
        const float sx = (glowRect_[2] - glowRect_[0]) / (modelRect_[2] - modelRect_[0]), sy = (glowRect_[3] - glowRect_[1]) / (modelRect_[3] - modelRect_[1]);
        set4f(progGlow_, "uMap", 0.f, 0.f, i ? 1.f : sx, i ? 1.f : sy);
        set4f(progGlow_, "uLens", (lensScreen_.x - glowRect_[0]) / (glowRect_[2] - glowRect_[0]), (lensScreen_.y - glowRect_[1]) / (glowRect_[3] - glowRect_[1]),
              0.55f / (glowRect_[2] - glowRect_[0]), 0.55f / (glowRect_[3] - glowRect_[1]));
        set3f(progGlow_, "uLight1", light1);
        set2f(progGlow_, "uStep", i == 1 ? 1.f / glowT_[0].w : 0.f, i == 2 ? 1.f / glowT_[0].h : 0.f);
        ugl::drawFullscreen();
    }
}

void ShadowWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = std::min(f.dt, 0.1f);
    const VariantDef& V = VARIANTS[variant_];
    const bool bare = f.bare;
    // in the setup, the world alone already shows the model with the game's stack in its well (the falling piece,
    // the ghost, the previews and the HUD come with the game)
    const bool model = !bare || (f.live && f.setup < 1.f && f.teardown <= 0.f);
    const Game& board = bare && model ? *f.live : game;

    // ---- Time, staging.
    if (model) syncIds(board);
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f) overT_ += dt;
    if (overT_ > 4.f) overT_ = -1.f;
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += f.paused ? 0.f : dt;
    worldTime_ += wdt;
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, easeInOut(lvT_));
    }
    const float peak = saturate(lv_ - 1.f);
    storm_.step(music, wdt, seed_);
    // the kicks: the dust swirls
    if (!f.paused) {
        const float k = std::max(kickIn_, music.kick * 0.8f);
        if (k > 0.05f) swirlAmp_ = std::max(swirlAmp_, k * lerpf(0.25f, 1.1f, peak));
    }
    kickIn_ = 0.f;
    swirlAmp_ = approach(swirlAmp_, 0.f, 0.9f, dt);
    swirl_ += wdt * (0.15f + 2.2f * swirlAmp_);
    // the scene's setup and teardown: the projector rolled in beside the model and switched on (its lamp warming up
    // from a dull filament, its iris opening on the wall), its shadow first thrown askew and blurred, then aligned
    // and focused; switched off (the iris closing, the lamp cooling down)
    const Setup su = setupAt(f.setup);
    placeLens(su.lensPos, su.lensDir);
    const float lamp = std::min(su.lamp, 1.f - smoothstepf(0.4f, 0.95f, f.teardown));
    const float iris = 0.12f + 0.88f * std::min(su.iris, 1.f - smoothstepf(0.05f, 0.7f, f.teardown));
    // (steady: the lamp follows neither the music nor the level)
    float intensity = lamp * lamp;
    if (overT_ >= 0.f) intensity *= 1.f - 0.5f * smoothstepf(0.f, 0.6f, overT_) * (1.f - smoothstepf(2.2f, 4.f, overT_));
    const vec3 warmth = lerp(vec3(1.f, 0.35f, 0.08f), vec3(1.f), lamp) * intensity;
    const vec3 wallLamp = lerp(vec3(1.f), vec3(0.42f, 0.6f, 1.05f), 0.75f * slow_) * warmth;
    const vec3 light1 = lerp(lin(V.light) * warmth, MOON * 0.8f * intensity, 0.75f * slow_);
    const vec3 light2 = lin(V.light2) * 0.5f * intensity;

    // ---- The clears: lifted blocks, shrinking shadows (at the real speed, even in slow motion).
    for (auto& s : shrinks_) { s.t += dt * clearPace_; s.drop = thrownAt(s.drop); }
    shrinks_.erase(std::remove_if(shrinks_.begin(), shrinks_.end(), [](const Shrink& s) { return s.t > 0.5f; }), shrinks_.end());
    std::vector<float> fly, flyR, flyS;
    for (auto& fl : flights_) {
        fl.t += dt * clearPace_;
        fl.drop = thrownAt(fl.drop);
        if (fl.t >= fl.dur) {
            int& bits = pileDrop_[fl.dest + (fl.slot >= 24 ? 1 : 0)];
            const int bit = 1 << (fl.slot % 24);
            bits = fl.drop > 0.5f ? bits | bit : bits & ~bit;
            pile_[fl.dest] = std::min(fl.dest >= 7 ? BOX_MAX : TRAY_MAX, pile_[fl.dest] + 1); reserved_[fl.dest]--; fl.type = -1;
        }
    }
    flights_.erase(std::remove_if(flights_.begin(), flights_.end(), [](const Flight& fl) { return fl.type < 0; }), flights_.end());
    for (auto& fl : flights_) {
        // lifted straight out of the well toward the lamp's side, then carried in an arc and set down
        const float t = std::max(0.f, fl.t);
        const float lift = 0.28f;
        vec3 p;
        float ang = 0.f, sc = 1.f;
        if (t < lift) {
            const float u = easeInOut(t / lift);
            p = fl.from + vec3(0.f, 0.35f, 1.8f) * u;
        } else {
            const float u = easeInOut((t - lift) / (fl.dur - lift));
            const vec3 a = fl.from + vec3(0.f, 0.35f, 1.8f);
            p = lerp(a, fl.to, u);
            p.y += std::sin(u * PI) * (3.f + 0.15f * std::fabs(fl.to.x - a.x));
            ang = fl.spin * std::sin(u * PI * 0.5f) * (1.f - u) * 2.f;
            sc = lerpf(1.f, 0.5f * PILE_S / 0.42f, u);
        }
        fly.insert(fly.end(), {p.x, p.y, p.z, (float)fl.type + 0.9f * fl.drop});
        flyR.insert(flyR.end(), {fl.axis.x, fl.axis.y, fl.axis.z, ang});
        flyS.push_back(sc);
    }
    std::vector<float> clr;
    for (auto& s : shrinks_) {
        const float u = saturate(s.t / 0.42f);
        const float sc = 1.f - u * u * (3.f - 2.f * u);
        clr.insert(clr.end(), {s.x, s.y, s.t < 0.f ? 1.f : sc, (float)s.type + 0.9f * s.drop});
    }

    // ---- The board.
    uploadBoard(board);
    if (bare) { for (float& v : piece_) v = 0.f; for (float& v : ghost_) v = 0.f; prev_.clear(); }

    vec3 gelModel[7], gelDrop[7]; // (the model's glass takes the drop's colors with its shadow)
    for (int i = 0; i < 7; i++) { gelModel[i] = lin(V.gel[i]); gelDrop[i] = dropGel(i); }
    const float circle1[4] = {0.f, 0.3f, 13.6f * iris, 12.9f * iris};
    storm_.cast(light1, light2, gelModel);

    // ---- The wall.
    sceneT_.bind();
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    drawWall(su, wallLamp, circle1, model, bare, clr);

    // ---- The model, in its corner.
    if (corner_) {
        modelT_.bind();
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(progModel_);
        setCommon(progModel_);
        set4f(progModel_, "uRect", -1.f, -1.f, 1.f, 1.f);
        set3f(progModel_, "uEye", eye_);
        set3f(progModel_, "uFwd", fwd_);
        set3f(progModel_, "uRight", right_);
        set3f(progModel_, "uUp", up_);
        set2f(progModel_, "uTan", tan_.x, tan_.y);
        set3f(progModel_, "uLensPos", lensPos_);
        set3f(progModel_, "uLensDir", lensDir_);
        const vec3 lensS = normalize(cross(lensDir_, vec3(0.f, 1.f, 0.f)));
        set3f(progModel_, "uLensS", lensS);
        set3f(progModel_, "uLensU", cross(lensS, lensDir_));
        set3f(progModel_, "uLight1", light1);
        set3f(progModel_, "uLight2", storm_.col);
        set3f(progModel_, "uL2Pos", vec3(22.f, 8.f, 18.f));
        set1f(progModel_, "uDrop", storm_.env);
        set1f(progModel_, "uBare", model ? 0.f : 1.f);
        set1f(progModel_, "uTime", worldTime_);
        glUniform3fv(ugl::U(progModel_, "uGelC"), 7, &gelModel[0].x);
        glUniform3fv(ugl::U(progModel_, "uGelD"), 7, &gelDrop[0].x);
        glUniform1iv(ugl::U(progModel_, "uPileD"), 9, pileDrop_);
        set3f(progModel_, "uWood", lin(V.wood));
        set3f(progModel_, "uTable", lin(V.table));
        set3f(progModel_, "uBody", lin(V.body));
        // (in the setup the room is darker until the lamp is up: the model comes to life in its light)
        set3f(progModel_, "uRoom", lin(V.room) * (0.3f + 0.7f * su.lamp) + light1 * 0.006f);
        set3f(progModel_, "uFill", vec3(0.55f, 0.66f, 0.9f) * 0.014f * su.fill);
        set1f(progModel_, "uTableKind", V.tableKind);
        const int flyN = (int)flyS.size();
        if (flyN) {
            glUniform4fv(ugl::U(progModel_, "uFly"), flyN, fly.data());
            glUniform4fv(ugl::U(progModel_, "uFlyR"), flyN, flyR.data());
            glUniform1fv(ugl::U(progModel_, "uFlyS"), flyN, flyS.data());
        }
        set1i(progModel_, "uFlyN", flyN);
        float piles[28];
        for (int i = 0; i < 7; i++) {
            const vec2 c = pileCenter(i);
            piles[i * 4 + 0] = c.x; piles[i * 4 + 1] = c.y; piles[i * 4 + 2] = (float)pile_[i]; piles[i * 4 + 3] = (float)i;
        }
        glUniform4fv(ugl::U(progModel_, "uPile"), 7, piles);
        set4f(progModel_, "uBasket", BOX_C.x, BOX_C.y, (float)pile_[7], 0.f);
        glBindVertexArray(rectVao_);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        drawGlow(light1);
    }

    // the beam's haze and dust, behind the model: its glass keeps its colors
    sceneT_.bind();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glUseProgram(progHaze_);
    set2f(progHaze_, "uViewC", viewC_.x, viewC_.y);
    set2f(progHaze_, "uViewH", viewH_.x, viewH_.y);
    set2f(progHaze_, "uLens", lensScreen_.x, lensScreen_.y);
    set4f(progHaze_, "uCircle1", circle1[0], circle1[1], circle1[2], circle1[3]);
    set3f(progHaze_, "uLight1", light1);
    set1f(progHaze_, "uTime", worldTime_);
    set1f(progHaze_, "uSwirl", swirl_);
    set1f(progHaze_, "uSwirlAmp", 0.3f + swirlAmp_);
    ugl::drawFullscreen();
    // the model over them, then its glow
    if (corner_) {
        auto compose = [&](GLuint tex, const float* b) {
            glBindTexture(GL_TEXTURE_2D, tex);
            set4f(progCompose_, "uRect", (b[0] - viewC_.x) / viewH_.x, (b[1] - viewC_.y) / viewH_.y, (b[2] - viewC_.x) / viewH_.x, (b[3] - viewC_.y) / viewH_.y);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        };
        glUseProgram(progCompose_);
        glActiveTexture(GL_TEXTURE0);
        set1i(progCompose_, "uTex", 0);
        glBindVertexArray(rectVao_);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        compose(modelT_.tex, modelRect_);
        glBlendFunc(GL_ONE, GL_ONE);
        compose(glowT_[0].tex, glowRect_);
    }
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
    set1f(progFinal_, "uTime", time_);
    set1f(progFinal_, "uExposure", 1.f);
    ugl::drawFullscreen();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    hudMul_ = fade;
    if (!bare) drawHud(f.panels);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_shadow() {
    static const WorldEntry e{
        "SHADOW", "a little model of the game on a table, lit by a projector: the playfield is its shadow on the wall",
        [] { return std::unique_ptr<World>(new ShadowWorld()); },
        // A quiet, cinematic world: suits most songs, a little more the moodier ones.
        [](const SongLook& l) { return 0.8f + 0.2f * (1.f - l.brightness) + 0.1f * l.dynamics; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
