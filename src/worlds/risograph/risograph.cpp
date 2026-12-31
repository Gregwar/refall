// RISOGRAPH: a two-ink risograph print.
//
// One world: the whole frame is a print of two spot inks on a paper stock, a third ink joining at the peaks: a few big
// flat forms on much paper (FORMS), discs, a half sun, a block. Each is laid by one drum, solid at one end and going down
// to round halftone dots at the other, with the drum's grain; where two inks cross they give a third colour. The drums
// slip slightly out of register, slowly; the crop marks show it, the pieces and the HUD never move. Near the well and the
// HUD's columns the dots shrink to nothing: the play area is bare paper.
// The song: calm prints two discs in light tints, the verse adds the half sun and a small disc over the first, still
// light, the peak has the inks full and the third one joining; a form's ink comes and goes by its dots growing and
// shrinking along it, and the dots swell with the kicks. In the drop (made ready ahead of the hit, dropmove.hpp) the dots
// are twice as big and the forms of each side turn slowly round one another, pushed on by the kicks, so that every ink
// crosses every other; a drop that lasts changes quietly now and then (dropTurnover).
//
// The pieces are flat ink shapes, each type its own ink recipe (a solid ink, the overprint of both, a solid with the
// other ink's dots, a hatched tint with a keyline...), so the seven types read by color and pattern in every variant; a
// pattern's ink is knocked out of the solid one, so that both stay clean side by side. The cells of one piece print as
// one clean shape and two pieces always keep a hairline of paper between them. A cleared row is torn off as a strip of
// paper (ragged edges, its dots shrinking away); a quad stamps the third ink's dots over the whole sheet; slow motion is a
// monotone print (one ink, the drums locked in register); game over runs the drum dry, the stack fading in streaks. A
// change of world lifts the ink off the paper, leaving the stack plain. Before a song a blank drum prints the forms on
// the blank sheet from the top down; after it, the drum runs dry, leaving the bare sheet.
//
// Rendering: the forms go into a buffer, the pieces and the marks into another (one channel per drum, screened where
// drawn); COMPOSITE_FS prints both on the paper (see shaders.hpp). The HUD is lettered by the host over the print, in the
// drums' inks and grain (hudLine).
//
// Layout contract: a flat orthographic view at the reference camera's scale on the board plane (like SUMI); the
// stack and the HUD are always printed in register.
#include "worlds/risograph/risograph.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "worlds/registry.hpp"
#include "worlds/risograph/shaders.hpp"

namespace {

// Space Mono (Bold and Regular), SIL Open Font License, see OFL-SpaceMono.txt.
const unsigned char FONT_BOLD[] = {
#include "worlds/risograph/SpaceMono-Bold.ttf.inc"
};
const unsigned char FONT_REGULAR[] = {
#include "worlds/risograph/SpaceMono-Regular.ttf.inc"
};

namespace shaders = risograph_shaders;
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
vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// The variants: an ink pair (A, the key: the darker or stronger ink, the HUD's; B, the second) and the third ink
// of the peaks (C), on white paper or, for two, on black paper where the inks lie like light. recipes: the pieces' table
// (see RECIPE). Inks after the riso ink library (blue, fluorescent pink, yellow, teal, red, federal blue, sunflower...).
struct VariantDef {
    const char* name;
    unsigned paper, a, b, c;
    bool dark;
    int recipes;
};
const VariantDef VARIANTS[] = {
    // papers: neutral stocks, never cream (a cool white, light grey, pale blue, pink and mint, two blacks)
    {"FLUO PINK & BLUE", 0xf3f4f5, 0x0078bf, 0xff48b0, 0xffe800, false, 0},
    {"TEAL & YELLOW", 0xf1f3f1, 0x008089, 0xffe800, 0xff48b0, false, 1},
    {"RED & FEDERAL BLUE", 0xe8f0f6, 0x2a4d9e, 0xff4b57, 0xffb511, false, 0},
    {"BLACK & FLUO PINK", 0xf7e9ee, 0x222222, 0xff48b0, 0x0078bf, false, 2},
    {"VIOLET & GREEN", 0xe9f5ee, 0x6a4cb4, 0x1cbd68, 0xff7477, false, 0},
    {"BURGUNDY & MINT", 0xf1f0f3, 0xa0386c, 0x62d8cf, 0xffb511, false, 1},
    {"YELLOW & PURPLE", 0x15161c, 0xffe800, 0x9d7ad2, 0xff48b0, true, 1},
    {"AQUA & ORANGE", 0x1a1a1a, 0x5ec8e5, 0xff6c2f, 0xffe800, true, 0},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

// The seven pieces (I O T S Z J L) as ink recipes: density of A, density of B, lines (0 none, 1 on A, 2 on B; 3: printed
// in C instead of A), keyline (0 none, 1 in A, 2 in B). Three tables: both inks strong; B alone not standing out from the
// paper (yellow on white, purple on black), backed by A; A black, on which nothing overprints.
const float RECIPE[3][7][4] = {
    {{0.f, 1.f, 0, 0},      // I: B solid
     {1.f, 0.f, 0, 0},      // O: A solid
     {1.f, 1.f, 0, 0},      // T: the overprint
     {0.34f, 1.f, 0, 0},    // S: B with A's dots
     {0.36f, 0.f, 1, 1},    // Z: A hatched, keyline
     {0.f, 0.30f, 0, 2},    // J: B dotted, keyline
     {1.f, 0.32f, 2, 0}},   // L: A with B's lines
    {{0.f, 1.f, 0, 1},      // I: B solid, an A keyline
     {1.f, 0.f, 0, 0},      // O: A solid
     {1.f, 1.f, 0, 0},      // T: the overprint
     {0.34f, 1.f, 0, 0},    // S: B with A's dots
     {0.36f, 0.f, 1, 1},    // Z: A hatched, keyline
     {0.f, 0.30f, 0, 1},    // J: B dotted, an A keyline
     {1.f, 0.32f, 2, 0}},   // L: A with B's lines
    {{0.f, 1.f, 0, 0},      // (as the first, but T)
     {1.f, 0.f, 0, 0},
     {1.f, 0.f, 3, 0},      // T: C solid
     {0.34f, 1.f, 0, 0},
     {0.36f, 0.f, 1, 1},
     {0.f, 0.30f, 0, 2},
     {1.f, 0.32f, 2, 0}},
};

// The pieces in a drop: printed again from the hit, the old dots shrinking as the new ones grow. In the drums' own inks still
// (a print has no other color), so dropcolors.inc has for these variants the colors those inks give.
// ONE ink for the seven (its density, 1 hatched, 1 a keyline), told apart by its solids, its dots, its lines ...
const float ONE_INK[7][3] = {{1.f, 0, 0}, {1.f, 0, 0}, {0.62f, 1, 1}, {0.30f, 0, 1}, {1.f, 0, 0}, {0.36f, 1, 1}, {0.62f, 0, 1}};
// ... or two of them, in plain flats: 0 A, 1 the other.
const int FLATS[7] = {1, 0, 0, 1, 0, 1, 0};
// Each variant's: 0 flats of A and B, 1 flats of A and C, 2 B alone, 3 C alone.
const int DROP_PRINT[VARIANT_COUNT] = {2, 1, 0, 2, 0, 0, 3, 0};
// The recipe of a piece in a drop (as RECIPE's; lines 3, 4: in C, plain, hatched).
void dropRecipe(int variant, int type, float (&r)[4]) {
    const int print = DROP_PRINT[variant];
    const float* o = ONE_INK[type];
    if (print == 0) { r[0] = FLATS[type] ? 0.f : 1.f; r[1] = 1.f - r[0]; r[2] = r[3] = 0.f; }
    else if (print == 1) { r[0] = 1.f; r[1] = r[3] = 0.f; r[2] = FLATS[type] ? 3.f : 0.f; }
    else if (print == 2) { r[0] = 0.f; r[1] = o[0]; r[2] = o[1] * 2.f; r[3] = o[2] * 2.f; }
    else { r[0] = o[0]; r[1] = 0.f; r[2] = 3.f + o[1]; r[3] = o[2]; }
}

// The forms of the print, on both sides of the sheet in both inks: type (0 disc, 1 block, 2 half disc), its drum (0 A, 1 B,
// 2 C), dens at the full end, far the share of it left at the other, toward gang. Each stands at `e` board units from its
// side's edge and floats there; in the drop the forms of a side turn round one another (orbit: its radius, at: its
// angle, spin: how far it rocks), so that every ink crosses every other. from: the level its ink is laid at; verse: its
// density up to there (and half of far), the chorus and the drop full.
struct Form {
    float side, e, y, sx, sy, rot, type, drum, dens, far, gang, from, orbit, at, spin, verse;
};
const Form FORMS[] = {
    // the right: B's big disc, A's half sun rising over it, C's disc between them
    {1, 3.7f, 4.4f, 6.6f, 0, 0, 0, 1, 1.f, 0.30f, -2.4f, 0, 2.7f, 2.1f, 0, 0.50f},
    {1, 6.0f, -13.0f, 7.8f, 0, 0.1f, 2, 0, 1.f, 0.12f, 1.57f, 1, 2.9f, 4.2f, 0.5f, 0.68f},
    {1, 7.4f, -3.6f, 3.5f, 0, 0, 0, 2, 1.f, 0.55f, 1.57f, 2, 3.2f, 0.f, 0, 0.68f},
    // the left: A's disc, B's small one over it, C's block across
    {-1, 3.4f, -2.2f, 4.9f, 0, 0, 0, 0, 1.f, 0.10f, 0.9f, 0, 2.6f, 0.6f, 0, 0.68f},
    {-1, 7.0f, 2.6f, 2.7f, 0, 0, 0, 1, 1.f, 0.35f, -1.2f, 1, 3.4f, 2.7f, 0, 0.68f},
    {-1, 5.2f, 2.2f, 1.5f, 6.2f, 0.35f, 1, 2, 1.f, 0.5f, 1.57f, 2, 1.2f, 4.7f, 1.f, 0.68f},
    {0, 0, 0.6f, 30.f, 0, 0, 0, 2, 0.3f, 1.f, 1.57f, 9, 0, 0, 0, 1.f}, // a quad's stamp: a tint of C over the whole sheet
};

// A drop that lasts: from its 20th beat, one quiet change every 16 beats, each over 8 of them, then back the same way: the
// screens turn a little, the forms' turn slows down and reverses, two forms of each side cross to each other's place.
// Which of the three (0..2), beats since the hit -> 0 the first way .. 1 the other.
float dropTurnover(int which, float beats) {
    const float t = std::fmod(std::max(0.f, beats - 20.f - 16.f * which), 96.f);
    return smoothstepf(0.f, 8.f, t) - smoothstepf(48.f, 56.f, t);
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool RisographWorld::init(int width, int height) {
    progForms_ = compile(ugl::FULLSCREEN_VS, shaders::FORMS_FS, "risograph forms");
    progMark_ = compile(shaders::MARK_VS, shaders::MARK_FS, "risograph marks");
    progPanel_ = compile(shaders::PANEL_VS, shaders::PANEL_FS, "risograph panel");
    progComp_ = compile(ugl::FULLSCREEN_VS, shaders::COMPOSITE_FS, "risograph print");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glGenVertexArrays(1, &markVao_);
    glGenBuffers(1, &markVbo_);
    glBindVertexArray(markVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, markVbo_);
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

    // the HUD's ink: the drums' grain (COMPOSITE_FS's: a soft mottle, a fine tooth, the odd missing speck), fixed
    // in the paper (uP0: the frame's top-left corner in board units, board units per pixel; uP1.x: the drum). The
    // print mixes its inks in linear light: so is the ink here, into the final picture (uP1.y: 0 multiplied into
    // the paper, -1 laid like light on the black stocks, 1 over the picture)
    riso_.glsl = R"(
vec4 letter(Letter L) {
    vec2 bp = uP0.xy + vec2(L.px.x, -L.px.y) * uP0.z;
    vec2 g = bp * 34.0;
    float mott = noise(bp * 1.3) * 0.5 + noise(bp * 3.7 + 7.0) * 0.5;
    float tooth = noise(g) * 0.6 + noise(g * 2.3 + 3.1) * 0.4;
    float ga = 1.0 - (0.10 * mott + 0.16 * smoothstep(0.45, 0.95, tooth) + 0.35 * step(0.93, noise(g * 0.71 + 11.0)));
    float gb = 1.0 - (0.10 * (1.0 - mott) + 0.16 * smoothstep(0.45, 0.95, noise(g + 17.0)) + 0.35 * step(0.93, noise(g * 0.67 + 29.0)));
    float a = L.std.a * (uP1.x < 0.5 ? ga : uP1.x < 1.5 ? gb : 0.5 * (ga + gb));
    if (uP1.y > 0.5) return vec4(L.ink.rgb, 1.0) * a;
    if (uP1.y < -0.5) return vec4(L.ink.rgb, 1.0) * pow(a, 1.0 / 2.2);
    return vec4(pow(vec3(1.0 - a) + a * pow(L.ink.rgb, vec3(2.2)), vec3(1.0 / 2.2)) - 1.0 + a, a);
}
)";
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void RisographWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = v2(hw, hh);
    viewC_ = v2(cam.target.x, cam.target.y);
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    px_ = 2.f * hh / height_;
    inkT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    formsT_.create(width_, height_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
}

RisographWorld::~RisographWorld() {
    inkT_.destroy();
    formsT_.destroy();
    for (GLuint p : {progForms_, progMark_, progPanel_, progComp_}) glDeleteProgram(p);
    for (GLuint v : {markVao_, panelVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, markVbo_, panelVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

// The print from the song: night songs (dark, minor) sometimes go to black paper; otherwise the key's hue picks
// the ink pair (warm keys the warm pairs, cool keys the cool ones).
int RisographWorld::pickVariant(const SongLook& t) const {
    float h = std::fmod(t.hue / TAU, 1.f);
    if (h < 0) h += 1.f;
    const bool night = t.hasSong && t.minor && t.brightness < 0.45f;
    int v;
    if (night && (t.seed % 3) != 0) v = h < 0.5f ? 7 : 6;
    else {
        static const int BY_HUE[6] = {0, 2, 1, 4, 3, 5}; // red, orange-yellow, green, cyan-blue, blue, violet
        v = BY_HUE[std::min(5, (int)(h * 6.f))];
        if (t.hasSong && t.dynamics > 0.7f && (t.seed & 1)) v = 3; // punchy songs like black and pink
    }
    if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 5)) % VARIANT_COUNT;
    return v;
}

void RisographWorld::setSong(const SongLook& look, float seconds) {
    variant_ = look.variant >= 0 ? look.variant % VARIANT_COUNT : pickVariant(look);
    rng_ = Rng(look.seed ^ 0x4150ull);
    // the drums' misregistration: a direction of their own per song, roughly diagonal
    dirB_ = rng_.range(0.35f, 1.05f) + (rng_.chance(0.5f) ? PI : 0.f);
    dirC_ = dirB_ + rng_.range(1.6f, 2.4f);
    if (seconds <= 0.f) palSet_ = false;
}

void RisographWorld::setLevel(int level, float, float seconds, float impact) {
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
    lvDur_ = std::clamp(seconds, rising ? 1.0f + 0.8f * (1.f - impact) : 2.5f, 6.f);
}

void RisographWorld::drop(float strength) {
    if (level_ >= 2) inDrop_ = true;
    dropWait_ = 0.f;
    dropT_ = 0.f;
    dropAmp_ = 0.6f + 0.4f * saturate(strength);
    lv_ = std::max(lv_, 1.6f);
}

void RisographWorld::refresh(float strength) { kickTgt_ = std::max(kickTgt_, 0.5f * strength); }

void RisographWorld::levelUp() { kickTgt_ = std::max(kickTgt_, 0.7f); }

vec2 RisographWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints RisographWorld::hints() const {
    const VariantDef& d = VARIANTS[variant_];
    TransitionHints h;
    h.background = ugl::toLinear(hex(d.paper));
    h.ink = ugl::toLinear(hex(d.a));
    h.accent = ugl::toLinear(hex(d.b));
    h.light = !d.dark;
    h.styles = TS_INK | TS_LUMA | TS_CURTAIN; // ink lifting off, paper
    return h;
}

// =====================================================================================================
// Game events
// =====================================================================================================

// Same-piece neighbors of a board cell, as the 8-bit mask MARK_FS expects (L R D U, LD RD LU RU; y up).
int RisographWorld::maskAt(const Game& g, int x, int y) const {
    const Cell& c = g.cell(x, y);
    const InkCell& ic = ink_[y][x];
    const bool known = ic.type == c.type && ic.id >= 0;
    const float off = g.rowOffset(y);
    auto same = [&](int nx, int ny) {
        if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) return false;
        const Cell& o = g.cell(nx, ny);
        if (o.type != c.type || std::fabs(g.rowOffset(ny) - off) > 0.01f) return false;
        const InkCell& oc = ink_[ny][nx];
        const bool oknown = oc.type == o.type && oc.id >= 0;
        if (known && oknown) return oc.id == ic.id;
        return !known && !oknown; // a stack inherited from another world: same types join
    };
    const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1}; // game y grows down
    int m = 0;
    for (int i = 0; i < 8; i++)
        if (same(x + dx[i], y + dy[i])) m |= 1 << i;
    return m;
}

void RisographWorld::onEvent(const GameEvent& ev, const Game&) {
    switch (ev.type) {
    case GameEvent::Lock: {
        const int id = pieceCounter_++;
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            ink_[c.y][c.x] = {id, c.type};
        }
        break;
    }
    case GameEvent::Clear: {
        bool cleared[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) cleared[c.y] = true;
        // torn off toward the side away from the piece that completed the rows
        const float dir = ev.x < 4.5f ? 1.f : -1.f;
        int order[Game::H];
        int n = 0;
        for (int y = Game::H - 1; y >= 0; y--)
            if (cleared[y]) order[y] = n++;
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            const InkCell& ic = ink_[c.y][c.x];
            const bool known = ic.type == c.type && ic.id >= 0;
            auto same = [&](int x) {
                if (x < 0 || x >= Game::W) return false;
                const InkCell& o = ink_[c.y][x];
                return known ? o.id == ic.id : (o.id < 0 && o.type == c.type);
            };
            int mask = 0;
            if (same(c.x - 1)) mask |= 1;
            if (same(c.x + 1)) mask |= 2;
            Strip s;
            s.x = c.x; s.row = c.y; s.type = std::clamp(c.type, 0, 6); s.mask = mask;
            s.y = layout::cellPos(0.f, (float)c.y).y;
            s.t = 0.f;
            s.delay = order[c.y] * 0.035f;
            s.dir = dir;
            s.drop = dropAt(c.x, c.y);
            strips_.push_back(s);
        }
        if (ev.count >= 4) { // the quad: the third ink stamped over the whole sheet
            stampT_ = 0.f;
        }
        // collapse the bookkeeping like the board
        InkCell next[Game::H][Game::W];
        int dst = Game::H - 1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (cleared[y]) continue;
            for (int x = 0; x < Game::W; x++) next[dst][x] = ink_[y][x];
            dst--;
        }
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) ink_[y][x] = next[y][x];
        break;
    }
    case GameEvent::BonusStart:
        kickTgt_ = std::max(kickTgt_, 0.7f);
        break;
    case GameEvent::TopOut: {
        // game over: the drum runs dry, the stack fades in streaks from the top
        int top = Game::H;
        for (auto& c : ev.cells) top = std::min(top, c.y);
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            const InkCell& ic = ink_[c.y][c.x];
            const bool known = ic.type == c.type && ic.id >= 0;
            int mask = 0;
            const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
            for (int i = 0; i < 8; i++) {
                const int nx = c.x + dx[i], ny = c.y + dy[i];
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) continue;
                for (auto& o : ev.cells)
                    if (o.x == nx && o.y == ny && o.type == c.type &&
                        (known ? ink_[ny][nx].id == ic.id : ink_[ny][nx].id < 0)) { mask |= 1 << i; break; }
            }
            Dying d;
            d.x = c.x; d.type = std::clamp(c.type, 0, 6); d.mask = mask;
            d.y = layout::cellPos(0.f, (float)c.y).y;
            d.t = 0.f;
            d.drop = dropAt(c.x, c.y);
            d.delay = 0.25f + (c.y - top) * 0.07f;
            dying_.push_back(d);
        }
        for (auto& row : ink_)
            for (auto& c : row) c = InkCell{};
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// Simulation
// =====================================================================================================

void RisographWorld::simulate(const Game& game, const MusicState& music, float dt, float wdt) {
    worldTime_ += wdt;
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 1.9f, lv_);

    dropT_ += dt;
    stampT_ += wdt;
    dropWait_ = std::max(0.f, dropWait_ - dt);

    // What the forms float on: nearly still at calm, a slow drift at mid, clearly moving at the peak; the drop gathers
    // pace over its first second or so. Eased twice: no jerk.
    {
        const float boost = dropT_ < 12.f ? 0.7f * smoothstepf(0.f, 1.2f, dropT_) * std::exp(-std::max(0.f, dropT_ - 1.2f) / 3.5f) * dropAmp_ : 0.f;
        const float tgt = (0.28f * wm + 0.72f * wp + boost) * (1.f - saturate(bridge_.amount));
        speedMid_ = approach(speedMid_, tgt, 2.2f, dt);
        speed_ = approach(speed_, speedMid_, 2.2f, dt);
        flow_ += speed_ * wdt;
    }

    // The kicks breathe the ink's density (from mid, fully at the peak): ~0.2 s in, ~0.5 s out, never a jump.
    const float kick = std::max(music.kick, kickIn_);
    kickIn_ = approach(kickIn_, 0.f, 6.f, dt);
    if (kick > 0.5f && prevKick_ <= 0.5f) kickTgt_ = std::max(kickTgt_, kick * (0.35f * wm + 0.65f * wp));
    prevKick_ = kick;
    kickTgt_ *= std::exp(-dt * 6.f);
    kickEnv_ = approach(kickEnv_, kickTgt_, kickTgt_ > kickEnv_ ? 9.f : 2.5f, dt);
    bass_ = approach(bass_, saturate(kickEnv_ * 1.6f), 14.f, dt);

    // The drop: under way ahead of its hit, all in place on it.
    if (move_.move(music.hasSong ? music.inDrop && !game.over() : inDrop_, music, !game.over(), wdt)) turn_ = dropBeats_ = 0.f;
    const float open = move_.s;
    const float beats = std::clamp(music.bpm, 40.f, 220.f) / 60.f; // a second
    if (move_.on) dropBeats_ += beats * wdt;
    // the forms' turn: about a whole one in 24 beats, pushed on by each kick
    const float way = 1.f - 2.f * dropTurnover(1, dropBeats_);
    turnV_ = approach(turnV_, open * way * TAU / 24.f * beats * (0.7f + 0.9f * bass_), 6.f, wdt);
    turn_ = std::fmod(turn_ + turnV_ * wdt, TAU);
    swell_ = std::fmod(swell_ + PI * beats * wdt, TAU);
    skew_ += (0.004f + 0.05f * open) * wdt;

    // The forms' inks: laid by their dots growing, one drum after the other as the song rises. A peak's downbeat is waited
    // for, its ink comes on it; a drop's comes with the way there.
    for (int i = 0; i < FORM_COUNT; i++) {
        const float from = FORMS[i].from;
        if (from > 2.f) continue;
        const bool peak = from >= 2.f, on = level_ >= (int)from || open > 0.02f;
        const bool wait = peak && dropWait_ > 0.f && open <= 0.02f;
        const float to = !on || wait ? 0.f : peak && level_ < 2 ? open : 1.f;
        lay_[i] = lay_[i] < to ? std::min(to, lay_[i] + wdt / (peak ? 1.1f : 2.2f)) : std::max(to, lay_[i] - wdt / (on ? 1.2f : 2.6f));
    }
    full_ = approach(full_, level_ >= 2 && dropWait_ <= 0.f ? 1.f : 0.f, level_ >= 2 ? 4.f : 1.2f, wdt);

    // The drums' registration: a little off, sliding slowly, more so as the song rises and in the drop; the stack and the
    // HUD always print in register.
    loose_ = approach(loose_, level_ >= 1 ? 1.f : 0.5f, 0.5f, wdt);
    const float m = (0.06f + 0.03f * std::sin(worldTime_ * 0.35f)) * loose_ * (1.f - slow_) * (1.f + 0.35f * open) * (1.f - saturate(bridge_.amount));
    off_[0] = v2(-std::cos(dirB_) * m * 0.4f, -std::sin(dirB_) * m * 0.4f);
    off_[1] = v2(std::cos(dirB_) * m, std::sin(dirB_) * m);
    off_[2] = v2(std::cos(dirC_) * m, std::sin(dirC_) * m);

    // Effects age.
    // a line clear runs at the real speed, even in slow motion (the row must not hide the stack for long)
    for (auto& s : strips_) s.t += dt * clearPace_;
    strips_.erase(std::remove_if(strips_.begin(), strips_.end(), [](const Strip& s) { return s.t > s.delay + 0.45f; }), strips_.end());
    for (auto& d : dying_) d.t += dt;
    dying_.erase(std::remove_if(dying_.begin(), dying_.end(), [](const Dying& d) { return d.t > d.delay + 1.4f; }), dying_.end());
}

// The forms, as they float, turn in the drop, and stand on a phone held upright.
void RisographWorld::drawForms() {
    static_assert(sizeof(FORMS) / sizeof(FORMS[0]) == FORM_COUNT, "a form a slot");
    constexpr int NS = 8; // FORMS_FS's NSHAPES
    float A[NS * 4] = {}, B[NS * 4] = {}, C[NS * 4] = {};
    const float world = 1.f - saturate(bridge_.amount);
    const float s = move_.s, wm = smoothstepf(0.2f, 1.f, lv_);
    const float fl = flow_ * 0.6f + worldTime_ * 0.12f;
    const float focus[2][2] = {{viewC_.x + viewH_.x - 5.2f, viewC_.y + 0.2f}, {viewC_.x - viewH_.x + 5.0f, viewC_.y - 0.2f}};
    const float cross = dropTurnover(2, dropBeats_);
    const bool tall = viewH_.x < viewH_.y;
    for (int i = 0; i < FORM_COUNT; i++) {
        const Form& f = FORMS[i];
        float x = viewC_.x + f.side * (viewH_.x - f.e), y = viewC_.y + f.y, rot = f.rot, dens = f.dens, far = f.far, size = 1.f;
        if (f.from < 9.f) {
            // floating at its place, slowly
            x += 0.7f * std::sin(fl * 0.5f + i * 2.1f);
            y += 0.5f * std::sin(fl * 0.41f + i * 1.3f + 1.f);
            rot += 0.10f * std::sin(fl * 0.33f + i);
            const float* c = focus[f.side > 0.f ? 0 : 1];
            // (a drop that lasts: the ones at i = 1 and 2, 4 and 5 cross to each other's place)
            const float to = i == 1 ? FORMS[2].at + TAU : i == 2 ? FORMS[1].at - TAU : i == 4 ? FORMS[5].at : i == 5 ? FORMS[4].at : f.at;
            const float an = lerpf(f.at, to, cross) + f.side * turn_;
            x = lerpf(x, c[0] + f.orbit * std::cos(an), s);
            y = lerpf(y, c[1] + 1.25f * f.orbit * std::sin(an), s);
            rot += f.spin * std::sin(turn_ + f.at) * s;
            if (tall) { // a phone held upright: the right's forms lie over the well, the left's under it, smaller
                const float k = f.side > 0.f ? 0.56f : 0.6f, dx = (x - c[0]) * k, dy = (y - c[1]) * k;
                size = k;
                if (f.side > 0.f) {
                    x = viewC_.x + viewH_.x * 0.52f + dy; y = viewC_.y + viewH_.y - 3.f + dx;
                    rot = PI * -0.5f - rot;
                } else { x = viewC_.x + viewH_.x * 0.66f + dx; y = viewC_.y - viewH_.y + 3.2f + dy; }
            }
            // calm: tints; the verse still light; the chorus and the drop with full inks
            const float full = std::max(s, full_);
            dens *= lerpf(lerpf(0.42f, f.verse, wm), 1.f, full);
            far *= lerpf(0.5f, 1.f, full);
        } else {
            const float st = stampT_;
            dens *= st < 0.25f ? smoothstepf(0.f, 0.25f, st) : 1.f - smoothstepf(0.45f, 2.2f, st);
        }
        const float grow = size * (1.f + 0.025f * bass_) * lerpf(1.f, f.type == 1.f ? 1.f : f.sx > 5.5f ? 0.8f : 1.f, s);
        A[i * 4] = x; A[i * 4 + 1] = y; A[i * 4 + 2] = f.sx * grow; A[i * 4 + 3] = f.sy * size;
        B[i * 4] = rot; B[i * 4 + 1] = f.type; B[i * 4 + 2] = f.drum; B[i * 4 + 3] = dens * world;
        C[i * 4] = f.gang; C[i * 4 + 1] = far; C[i * 4 + 2] = f.from < 9.f ? smoothstepf(0.f, 1.f, lay_[i]) : 1.f;
        C[i * 4 + 3] = (f.type == 1.f ? f.sy : f.sx) * size;
    }
    glUseProgram(progForms_);
    set4f(progForms_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    glUniform4fv(ugl::U(progForms_, "uShapeA"), NS, A);
    glUniform4fv(ugl::U(progForms_, "uShapeB"), NS, B);
    glUniform4fv(ugl::U(progForms_, "uShapeC"), NS, C);
    set1i(progForms_, "uCount", FORM_COUNT);
    set1f(progForms_, "uPx", px_);
    if (bare_) { // a break: the print right across the sheet
        for (const char* n : {"uWell", "uColL", "uColR"}) set4f(progForms_, n, 1e4f, 1e4f, 1.f, 1.f);
    } else {
        const float* l = layout::LEFT_COLUMN;
        const float* r = layout::RIGHT_COLUMN;
        set4f(progForms_, "uWell", 0.f, 0.f, 5.4f, 11.5f);
        set4f(progForms_, "uColL", 0.5f * (l[0] + l[2]) + 0.4f, 1.6f, 0.5f * (l[2] - l[0]) - 0.4f, 9.4f);
        set4f(progForms_, "uColR", 0.5f * (r[0] + r[2]) - 0.4f, 2.f, 0.5f * (r[2] - r[0]) - 0.4f, 8.4f);
    }
    set1f(progForms_, "uReach", tall ? 1.4f : 2.4f);
    glUniform2fv(ugl::U(progForms_, "uOff"), 3, &off_[0].x);
    // the screens: 45, 15 and 75 degrees; in the drop the dots grow twice as big, each screen turning its way
    const float n = 2.5f * std::exp(-0.75f * s);
    float scr[9];
    const float sk = skew_ + 0.4f * dropTurnover(0, dropBeats_) * s;
    const float ang[3] = {0.785f + sk, 0.262f - sk, 1.309f + 0.5f * sk};
    for (int k = 0; k < 3; k++) { scr[k * 3] = std::cos(ang[k]); scr[k * 3 + 1] = std::sin(ang[k]); scr[k * 3 + 2] = n; }
    glUniform3fv(ugl::U(progForms_, "uScreen"), 3, scr);
    if (tall) set4f(progForms_, "uFocus", viewC_.x, viewC_.y, viewC_.x, viewC_.y);
    else set4f(progForms_, "uFocus", focus[0][0], focus[0][1], focus[1][0], focus[1][1]);
    set4f(progForms_, "uOpen", s, swell_, 0.28f, bass_ * (1.f + 0.4f * s));
    ugl::drawFullscreen();
}

// =====================================================================================================
// Marks
// =====================================================================================================

void RisographWorld::rule(vec2 a, vec2 b, float width, const vec4& ink) {
    const float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
    Inst q{{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, len * 0.5f + 2.f * px_, width * 0.5f + 2.f * px_},
           {std::atan2(dy, dx), 1.f, 0.f, 0.f},
           {ink.x, ink.y, ink.z, ink.w},
           {len * 0.5f, width * 0.5f, 0.f, 0.f}};
    inst_.push_back(q);
}

void RisographWorld::ring(vec2 c, float r, float width, const vec4& ink) {
    const float h = r + width + 2.f * px_;
    inst_.push_back({{c.x, c.y, h, h}, {0.f, 2.f, 0.f, 0.f}, {ink.x, ink.y, ink.z, ink.w}, {r, width, 0.f, 0.f}});
}

void RisographWorld::cell(vec2 pos, float scale, float rot, int type, int mask, float alpha, float tear, float starve,
                             bool ghost, float seed) {
    if (alpha <= 0.003f) return;
    type = std::clamp(type, 0, 6);
    const float h = 0.65f * scale;
    const auto lay = [&](const float* r, float k) { // (k: how much of it is printed)
        if (k <= 0.004f) return;
        inst_.push_back({{pos.x, pos.y, h, h}, {rot, 0.f, (float)mask, alpha}, {r[0] * k, r[1] * k, r[2], k > 0.5f ? r[3] : 0.f},
                         {tear, starve, ghost ? 1.f : 0.f, seed}});
    };
    if (drop_ < 1.f) lay(RECIPE[VARIANTS[variant_].recipes][type], 1.f - drop_);
    if (drop_ > 0.f) {
        float r[4];
        dropRecipe(variant_, type, r);
        lay(r, drop_);
    }
}

// Cells this world did not see lock (a stack inherited from another world, a test board): grouped into
// pieces of up to four connected cells of the same type, so they print as piece shapes without fusing into blobs.
void RisographWorld::adoptUnknown(const Game& g) {
    for (int y = Game::H - 1; y >= 0; y--)
        for (int x = 0; x < Game::W; x++) {
            const int t = g.cell(x, y).type;
            if (t < 0 || (ink_[y][x].type == t && ink_[y][x].id >= 0)) continue;
            const int id = pieceCounter_++;
            int qx[4], qy[4], n = 0, head = 0;
            qx[n] = x; qy[n] = y; n++;
            ink_[y][x] = {id, t};
            while (head < n && n < 4) {
                const int cx = qx[head], cy = qy[head];
                head++;
                const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, -1, 0, 1};
                for (int k = 0; k < 4 && n < 4; k++) {
                    const int nx = cx + dx[k], ny = cy + dy[k];
                    if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) continue;
                    if (!g.samePiece(nx, ny, cx, cy) || (ink_[ny][nx].type == t && ink_[ny][nx].id >= 0)) continue;
                    if (std::fabs(g.rowOffset(ny) - g.rowOffset(cy)) > 0.01f) continue;
                    ink_[ny][nx] = {id, t};
                    qx[n] = nx; qy[n] = ny; n++;
                }
            }
        }
}

void RisographWorld::buildBoard(const Game& g) {
    adoptUnknown(g);
    // Locked cells, always in register.
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            drop_ = dropAt(x, y);
            cell(v2(p.x, p.y), 1.f, 0.f, c.type, maskAt(g, x, y), layout::shown(p.y));
        }
    // Cleared rows torn off: each strip lifts from its trailing end, slides away, its edges ripped and its dots
    // shrinking; gone in under half a second.
    for (Strip& s : strips_) {
        const float t = s.t - s.delay;
        s.drop = drop_ = thrownAt(s.drop);
        if (t < 0.f) {
            const vec3 p = layout::cellPos((float)s.x, (float)s.row);
            cell(v2(p.x, p.y), 1.f, 0.f, s.type, s.mask, 1.f);
            continue;
        }
        const float u = smoothstepf(0.f, 0.42f, t);
        const float ang = s.dir * 0.08f * u;
        const vec2 pivot = v2(-s.dir * 5.f, s.y);
        const vec3 cp = layout::cellPos((float)s.x, (float)s.row);
        const float rx = cp.x - pivot.x, ry = cp.y - pivot.y;
        const float ca = std::cos(ang), sa = std::sin(ang);
        const vec2 pos = v2(pivot.x + ca * rx - sa * ry + s.dir * 0.9f * u, pivot.y + sa * rx + ca * ry + 0.12f * u);
        const float tear = smoothstepf(0.f, 0.1f, t);
        const float fade = 1.f - smoothstepf(0.06f, 0.42f, t);
        cell(pos, 1.f, ang, s.type, s.mask, fade, std::max(tear, 0.01f), 0.f, false,
             (float)s.x + s.row * 37.f);
    }
    // Game over: the drum runs dry.
    for (const Dying& d : dying_) {
        const float k = smoothstepf(d.delay, d.delay + 1.1f, d.t);
        drop_ = d.drop;
        const vec3 p = layout::cellPos((float)d.x, 0.f);
        cell(v2(p.x, d.y), 1.f, 0.f, d.type, d.mask, 1.f, 0.f, 0.02f + k * 1.1f);
    }
    drop_ = dropLoose();
    // The falling piece and its ghost (a keyline and a light tint of the piece's main ink).
    auto pieceMask = [](int cells[4][2], int i) {
        int m = 0;
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        for (int b = 0; b < 8; b++)
            for (int j = 0; j < 4; j++)
                if (j != i && cells[j][0] - cells[i][0] == dx[b] && cells[j][1] - cells[i][1] == dy[b]) m |= 1 << b;
        return m;
    };
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            for (int i = 0; i < 4; i++) {
                if (gc[i][1] < 0) continue;
                const vec3 w = layout::cellPos((float)gc[i][0], (float)gc[i][1]);
                cell(v2(w.x, w.y), 1.f, 0.f, p.type, pieceMask(gc, i), 0.85f, 0.f, 0.f, true);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (int i = 0; i < 4; i++) {
            if (cells[i][1] < 0) continue;
            const vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
            cell(v2(w.x, w.y), 1.f, 0.f, p.type, pieceMask(cells, i), 1.f);
        }
    }
    // Previews.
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
        for (int i = 0; i < 4; i++) {
            const vec2 pos = v2(center.x + (cells[i][0] - (minx + maxx) * 0.5f) * sc, center.y - (cells[i][1] - (miny + maxy) * 0.5f) * sc);
            cell(pos, sc, 0.f, type, pieceMask(cells, i), alpha);
        }
    };
    preview(g.holdType(), v2(layout::HOLD_CENTER.x, layout::HOLD_CENTER.y), layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), v2(c.x, c.y), layout::previewScale(i), 1.f);
    }

    // The well: crop marks at its corners and a registration target under it, each drum laying its own (where the slip of
    // its sheet shows), the third one only while its ink is on.
    const float X = 5.f, Y = 10.f, gap = 0.28f, len = 0.85f, w = 0.04f;
    for (int k = 0; k < 3; k++) {
        const vec4 ink(k == 0 ? 1.f : 0.f, k == 1 ? 1.f : 0.f, k == 2 ? smoothstepf(0.f, 1.f, lay_[2]) : 0.f, 1.f);
        const vec2 o = off_[k];
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sy = -1; sy <= 1; sy += 2) {
                rule(v2(o.x + sx * (X + gap), o.y + sy * Y), v2(o.x + sx * (X + gap + len), o.y + sy * Y), w, ink);
                rule(v2(o.x + sx * X, o.y + sy * (Y + gap)), v2(o.x + sx * X, o.y + sy * (Y + gap + len * 0.6f)), w, ink);
            }
        const vec2 c = v2(o.x, o.y - Y - 0.95f);
        ring(c, 0.26f, 0.035f, ink);
        rule(v2(c.x - 0.45f, c.y), v2(c.x + 0.45f, c.y), 0.03f, ink);
        rule(v2(c.x, c.y - 0.45f), v2(c.x, c.y + 0.45f), 0.03f, ink);
    }
    // the trim lines of the well: hairlines in the key ink
    const vec4 trim(0.55f, 0.f, 0.f, 0.6f);
    rule(v2(-X - 0.06f, -Y - 0.06f), v2(-X - 0.06f, Y), 0.022f, trim);
    rule(v2(X + 0.06f, -Y - 0.06f), v2(X + 0.06f, Y), 0.022f, trim);
    rule(v2(-X - 0.06f, -Y - 0.06f), v2(X + 0.06f, -Y - 0.06f), 0.022f, trim);
}

// =====================================================================================================
// Text
// =====================================================================================================

namespace {
vec3 toSrgb(const vec3& c) {
    return {std::pow(std::max(c.x, 0.f), 1.f / 2.2f), std::pow(std::max(c.y, 0.f), 1.f / 2.2f), std::pow(std::max(c.z, 0.f), 1.f / 2.2f)};
}
} // namespace

// The HUD in RISOGRAPH's typography: Space Mono, like a riso zine's colophon. Everything in the key ink; the
// section, the notices and the line under a celebration in the second ink; the celebrations' big words printed
// by both drums. Lettered by the host in register, as ink: multiplied into the paper (laid like light on the black
// stocks), with the drums' grain fixed in the paper (riso_).
void RisographWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* bold = text::font(FONT_BOLD);
    text::Font* reg = text::font(FONT_REGULAR);
    const float s = height_ / 1080.f;
    const float base = h.scale * 12.f;
    const float alpha = saturate(h.alpha);
    enum { KEY = 0, SECOND = 1, BOTH = 2 };
    int drum = KEY;
    float a = alpha;
    // a run: its size and letter spacing in pixels
    auto put = [&](text::Font* f, const std::string& t, float size, float track) { out.add(t, f, size, vec3(1.f), track / size); };
    switch (h.role) {
    case HUD_WORLD: {
        // "RISOGRAPH" in the bold, the inks after it in the regular
        std::string name, var;
        text::splitWorld(h.text, name, var);
        const float sz = base * 0.95f, tr = base * 0.12f, vsz = base * 0.8f, vtr = base * 0.06f;
        a = saturate(0.35f + h.alpha * 1.6f);
        put(bold, name, sz, tr);
        if (!var.empty()) {
            put(reg, var, vsz, vtr);
            text::Span& v = out.spans.back();
            v.alpha = 0.85f;
            v.gap = (base * 0.9f - tr) / vsz; // (after the name's own spacing)
            // its cap line lower than the name's by three quarters of the difference
            v.dy = 0.75f * (sz - vsz) + text::capHeight(reg) * vsz - text::capHeight(bold) * sz;
        }
        break;
    }
    case HUD_TITLE: put(bold, h.text, base * 1.05f, 0.f); a = saturate(h.alpha * 1.3f); break;
    case HUD_INFO: put(reg, h.text, base * 0.78f, base * 0.04f); a = saturate(alpha * 1.2f) * 0.85f; break;
    case HUD_SECTION: put(bold, h.text, base * 1.0f, base * 0.18f); drum = SECOND; a = saturate(0.2f + h.alpha * 1.9f); break;
    case HUD_LABEL: put(reg, h.text, base * 0.72f, base * 0.22f); a = saturate(alpha * 1.2f) * 0.8f; break;
    case HUD_VALUE: put(bold, h.text, base * 1.02f, 0.f); break;
    case HUD_NOTICE: put(bold, h.text, base * 1.0f, base * 0.05f); drum = SECOND; break;
    case HUD_TOAST: put(bold, h.text, base * 1.3f, base * 0.12f); out.dy = -base * 0.1f; drum = BOTH; break;
    case HUD_TOAST_SUB: put(reg, h.text, base * 0.85f, base * 0.1f); drum = SECOND; break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) { put(bold, h.text, base * 1.1f, base * 0.08f); out.dy = -base * 0.1f; }
        else { put(reg, h.text, base * 0.85f, base * 0.03f); drum = h.accent ? SECOND : KEY; }
        break;
    default: put(reg, h.text, base * 0.82f, base * 0.02f); drum = h.accent ? SECOND : KEY; break;
    }
    // the drum's ink (slow motion: a monotone print, the second drum a lighter tone of the key ink)
    const vec3 inkB = lerp(inkB_, lerp(paper_, inkA_, 0.45f), slow_);
    const vec3 ink = drum == KEY ? inkA_ : drum == SECOND ? inkB : inkA_ * inkB;
    const bool dark = dark_ > 0.5f;
    vec3 col = toSrgb(ink);
    out.blend = dark ? text::BLEND_SCREEN : text::BLEND_MULTIPLY;
    float mode = dark ? -1.f : 0.f;
    const float b = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    if (b > 0.001f) {
        // the bridge: the stack and the HUD plain, in its ink
        const vec3 onPaper = dark ? vec3(1.f) - (vec3(1.f) - paper_) * (vec3(1.f) - ink) : paper_ * ink;
        col = toSrgb(lerp(onPaper, bridge_.ink, b));
        out.blend = text::BLEND_OVER;
        mode = 1.f;
    }
    for (text::Span& sp : out.spans) {
        sp.ink = col;
        sp.alpha *= a;
    }
    out.look.weight = 0.005f;
    riso_.p0 = vec4{viewC_.x - viewH_.x, viewC_.y + viewH_.y, px_, 0.f};
    riso_.p1 = vec4{(float)drum, mode, 0.f, 0.f};
    out.lettering = &riso_;
}

// The menus' panels: paper (the ink under it lifted) or a screened patch of the second ink.
void RisographWorld::drawPanels(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    glUseProgram(progPanel_);
    set2f(progPanel_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    for (const HudRect& r : panels) {
        const float q[12] = {r.x, r.y, r.x + r.w, r.y, r.x + r.w, r.y + r.h, r.x, r.y, r.x + r.w, r.y + r.h, r.x, r.y + r.h};
        glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STREAM_DRAW);
        if (r.accent) { // a screened patch of the second ink
            glBlendEquation(GL_MAX);
            glUniform4f(ugl::U(progPanel_, "uColor"), 0.f, 0.3f * r.alpha, 0.f, 0.f);
        } else { // paper: the ink under it lifted
            glBlendEquation(GL_FUNC_ADD);
            glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
            glUniform4f(ugl::U(progPanel_, "uColor"), 0.f, 0.f, 0.f, std::min(1.f, r.alpha * 1.1f));
        }
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    glBlendEquation(GL_MAX);
}

// =====================================================================================================
// Frame
// =====================================================================================================

void RisographWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    bare_ = f.bare;
    {
        const VariantDef& d = VARIANTS[variant_];
        const float k = palSet_ ? 1.f - std::exp(-dt * 1.2f) : 1.f;
        palSet_ = true;
        paper_ = lerp(paper_, ugl::toLinear(hex(d.paper)), k);
        inkA_ = lerp(inkA_, ugl::toLinear(hex(d.a)), k);
        inkB_ = lerp(inkB_, ugl::toLinear(hex(d.b)), k);
        inkC_ = lerp(inkC_, ugl::toLinear(hex(d.c)), k);
        dark_ = k >= 1.f ? (d.dark ? 1.f : 0.f) : approach(dark_, d.dark ? 1.f : 0.f, 0.8f, dt);
    }
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.4f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    if (!f.paused) simulate(game, music, dt, wdt);
    const float bridge = saturate(bridge_.amount);

    // ---- The picture's forms.
    formsT_.bind();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    drawForms();

    // ---- The pieces, the marks: each drum's coverage, the most ink wins; the menus' panels over them.
    inkT_.bind();
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT);

    inst_.clear();
    if (!bare_) buildBoard(game);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE); // (of no account to a maximum, but a driver may build the program again for another)
    glBlendEquation(GL_MAX);
    if (!inst_.empty()) {
        glUseProgram(progMark_);
        setMat(progMark_, "uVP", vp_);
        set1f(progMark_, "uPx", px_);
        glBindVertexArray(markVao_);
        glBindBuffer(GL_ARRAY_BUFFER, markVbo_);
        glBufferData(GL_ARRAY_BUFFER, inst_.size() * sizeof(Inst), inst_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)inst_.size());
    }
    drawPanels(f.panels);
    glBlendEquation(GL_FUNC_ADD);
    glDisable(GL_BLEND);

    // ---- The print.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progComp_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, inkT_.tex);
    set1i(progComp_, "uInk", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, formsT_.tex);
    set1i(progComp_, "uForms", 1);
    glActiveTexture(GL_TEXTURE0);
    // slow motion: a monotone print, everything in the key ink (the second drum a lighter tone of it)
    const vec3 monoB = lerp(paper_, inkA_, 0.45f), monoC = lerp(paper_, inkA_, 0.3f);
    set3f(progComp_, "uPaper", paper_);
    set3f(progComp_, "uInkA", inkA_);
    set3f(progComp_, "uInkB", lerp(inkB_, monoB, slow_));
    set3f(progComp_, "uInkC", lerp(inkC_, monoC, slow_));
    set1f(progComp_, "uDark", dark_);
    set4f(progComp_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(progComp_, "uBridge", smoothstepf(0.f, 1.f, bridge));
    set3f(progComp_, "uBridgeColor", bridge_.color);
    set3f(progComp_, "uBridgeInk", bridge_.ink);
    set1f(progComp_, "uDim", dimT_);
    set1f(progComp_, "uFade", saturate(f.fade));
    // the setup prints the background on the blank sheet from the top down; the teardown runs the drum dry (the
    // background's ink fading in streaks), leaving the bare sheet
    set2f(progComp_, "uPress", 1.2f * smoothstepf(0.1f, 0.85f, f.setup), smoothstepf(0.f, 0.8f, f.teardown));
    ugl::drawFullscreen();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_risograph() {
    static const WorldEntry e{
        "RISOGRAPH", "a two-ink risograph print", [] { return std::unique_ptr<World>(new RisographWorld()); },
        // Punchy, rhythmic songs suit the drums best (mid to fast tempo, strong dynamics and bass).
        [](const SongLook& l) {
            return 0.65f + 0.35f * smoothstepf(95.f, 135.f, l.bpm) + 0.25f * l.dynamics + 0.15f * l.bassWeight;
        },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
