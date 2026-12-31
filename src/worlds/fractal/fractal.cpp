// FRACTAL: an infinite flower of cut paper, a Julia set zoomed for ever.
//
// The whole screen is the filled Julia set of z -> z^2 + c for c at the center of the Mandelbrot set's 1/4 bulb (a
// flower of four petals meeting at every pinch point), its bands cut out of sheets of paper laid one over the other: the
// petals' sheets hold smaller and smaller ones, the last a rosette of five petals; outside, one looks down into the flower
// from sheet to sheet. Each has its shadow, an edge that catches the light, a white line along the cut; what is finer than
// some pixels, along the frilled contour, is a sheet of its own at the bottom, so the endless detail never shimmers
// (shaders.hpp, PAPER_FS). Behind the HUD's columns the paper calms down: no small thing, little contrast.
//
// The camera goes down into the flower for ever and never comes back out (descent.hpp): into a point of the set round
// which every level is the same picture, then, now and then (a change of section), into another one in view. The bands'
// count follows the levels, so a sheet keeps its color as it grows.
//
// The music: the descent never stops, very slow in calm sections; a line clear makes it accelerate (a burst eased in and
// out, more for a quad). The drop is the night (DropMove): it falls on the paper over the bars before, from the well
// outward, the red going last like a sunset, the descent holding its breath; the light comes through the cuts from behind,
// three colors a palette; on the hit the descent surges then glides on, the light runs from sheet to sheet, and the whole
// flower sways, its parameter going round its rest, the petals turning one inside the other. It goes back as smoothly.
// Slow motion is dusk (the colors drained toward lilac, the descent slowed); game over greys the stack from the top.
//
// Around a song: the setup dives from the whole flower down to its point; the teardown pulls back out to the whole flower,
// in the middle of the picture.
//
// The well is a calm panel inside a slim line, a soft shadow under it, pale by day in the pale palettes, dark by night. The
// blocks are truly flat: a single flat color (no shading, no highlight), the cells of a piece one joined shape (each locked
// cell keeps its piece, its ids following the rows down on a clear; a side shared with a cell of the same piece runs on
// into it, an inner corner fills only where the diagonal cell is in the piece too), a hairline gap between pieces, only the
// shape's outer corners barely rounded; the falling piece, the previews and the cleared cells (which shrink away together)
// the same. Seven colors a palette, one per piece type; an outline while the well goes from pale to dark (setNight). The
// ghost is a faint wash of the piece's color inside one thin line of it, around the piece's shape.
//
// Seven palettes (SUNSHINE, APRICOT, SAGE, MIDNIGHT: a deep night, RAINBOW, and two near-black ones, OBSIDIAN: graphite
// sheets and silver lines, EMBERS: brown-black and oxblood, ember lines), from the key, mode, brightness and air: the
// darkest minor songs take the near-black ones (EMBERS for a warm key's hue, OBSIDIAN for a cool one). Cost: one
// fullscreen pass, 0.3 ms of GPU at 1080p on an RTX 4090 (0.1 in low effects), the blocks as instanced quads.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "layout.hpp"
#include "ugl.hpp"
#include "worlds/fractal/descent.hpp"
#include "worlds/fractal/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

// Fraunces Soft Italic (a soft, Windsor-like 70s serif) and Comfortaa Bold (rounded), SIL Open Font License, see
// OFL-Fraunces.txt and OFL-Comfortaa.txt: the world's own lettering (REFALL_HUD=world).
const unsigned char FONT_DISPLAY[] = {
#include "worlds/fractal/Fraunces-SoftItalic.ttf.inc"
};
const unsigned char FONT_ROUND[] = {
#include "worlds/fractal/Comfortaa-Bold.ttf.inc"
};

namespace sh = fractal_shaders;
using ugl::set1f;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using fractal_descent::cplx;

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// A palette's colors (sRGB), by slot: the outer sheets' six tones by day and by night, the petals' three, the rosettes' in
// their hearts (outer .. inner), the night's three lights, the contour's by day and by night, the cuts' line, the shadows'
// tint, the well and its line by day and by night, the seven pieces (I O T S Z J L), the accent, the HUD's two inks.
enum Slot {
    DAY = 0, NIGHT = 6, PETAL = 12, NPETAL = 15, HEART = 18, GLOW = 21, WASH = 24, NWASH, LINE, SHADE, WELL, NWELL,
    WELL_LINE, NWELL_LINE, PIECE0, ACCENT = PIECE0 + 7, HUD_PALE, HUD_DEEP, SLOTS
};
struct VariantDef {
    const char* name;
    unsigned c[SLOTS];
};
const VariantDef VARIANTS[] = {
    // butter, apricot, coral, sky, pink round white and yellow flowers; the night: coral and gold light in plum
    {"SUNSHINE",
     {0xfbd06a, 0xf79a6b, 0xef6f6c, 0xf9e0b8, 0x7cc3df, 0xf29fb5, 0x5a2440, 0x4a1b3d, 0x3a1638, 0x6b2b41, 0x2a2a52, 0x502048,
      0xfffdf6, 0xfff4dd, 0xffeccb, 0x4a2040, 0x5a2845, 0x6e3048, 0xffe3a0, 0xffc861, 0xf79a3c, 0xffb84d, 0xff7d5e, 0xff8fb0,
      0xfffaf0, 0x5c2138, 0xfffbf2, 0xb36b73, 0xfffaf1, 0x2a1428, 0xe0ad94, 0xc46a6a,
      0x3aa5d8, 0xf5b120, 0xa765b8, 0x2fa37f, 0xe2483d, 0x3565ad, 0xf6812f,
      0xd9573a, 0xfff7e8, 0x55392f}},
    // apricot, rose, lilac, sand; the night: rose and lilac light in aubergine
    {"APRICOT",
     {0xf7a56e, 0xe8707c, 0xb88ad2, 0xfbd6a8, 0xf0895c, 0xdc9ccb, 0x45204a, 0x521f3e, 0x2e2152, 0x5a2a3e, 0x4d2036, 0x3a2656,
      0xfff5ec, 0xffe6d8, 0xfcd5cc, 0x3f2048, 0x522644, 0x662c46, 0xffd3a4, 0xf58a5e, 0xcf4f6e, 0xff9a62, 0xff7fa6, 0xc99cff,
      0xfff4ec, 0x4a1f42, 0xfff8f2, 0xa36180, 0xfff6f0, 0x26142a, 0xd7a3a3, 0xa86a9a,
      0x5aa2dc, 0xf0a42a, 0x9561c2, 0x3f9e86, 0xd63f5a, 0x47549f, 0xf0793c,
      0xc4515b, 0xfff4ec, 0x4b2c37}},
    // sage, lagoon, cream, honey, leaf, mint; the night: mint, lime and gold light in a deep forest green
    {"SAGE",
     {0x8fcba3, 0x4fb3ad, 0xf6efd0, 0xf2cf6e, 0xa6d06c, 0x5fb98f, 0x15423e, 0x103a4a, 0x2c4a3a, 0x44461f, 0x264a2a, 0x14463c,
      0xfcfbee, 0xeff6de, 0xdcedd0, 0x15403a, 0x1e4a3c, 0x2a5640, 0xf7e58e, 0xf0b63c, 0xe2733a, 0x7fe6c4, 0xd6e87c, 0xffcf78,
      0xfbfaf0, 0x123a34, 0xfdfdf4, 0x628278, 0xfbfbf3, 0x0e2422, 0xa9bfa2, 0x4f9a86,
      0x36a9b4, 0xe3a41e, 0x9367b2, 0x5a9c3e, 0xcc3f2f, 0x2f6595, 0xea7f34,
      0xb4572f, 0xfbf9ef, 0x2f3a31}},
    // indigo, violet, mauve, blue, rose; the night: cyan, violet and pink light in midnight blue
    {"MIDNIGHT",
     {0x443f88, 0x6a4c9e, 0x9a64a8, 0x34508f, 0xb56c92, 0x5560ac, 0x16143a, 0x221747, 0x2f1a4c, 0x122046, 0x351a42, 0x1c1f50,
      0xaea2dc, 0x978bcc, 0x8078bc, 0x251f55, 0x30265f, 0x3c2d6a, 0xc69ede, 0xdb7fae, 0xf4a184, 0x6cd6f2, 0xb49aff, 0xff8ccb,
      0x1f1a3c, 0x191540, 0xcdc2f2, 0x5c5280, 0x221c35, 0x15112a, 0x8f80b4, 0x8a7ad0,
      0x6cc6f0, 0xf7c44a, 0xc48eea, 0x4cc296, 0xf0594f, 0x5f86f2, 0xff9448,
      0xf3b6a0, 0xf6ead6, 0x221c35}},
    // peach, pink, lilac, sky, mint, butter; the night: coral, violet and cyan light
    {"RAINBOW",
     {0xfaa070, 0xf07fa8, 0xa98ce2, 0x6cb8ee, 0x7cd6ae, 0xfadb6c, 0x5a2838, 0x4c1e4c, 0x2a2466, 0x16406a, 0x154c4a, 0x4c4226,
      0xfffdf8, 0xfdf0f4, 0xe9effc, 0x34245a, 0x402a62, 0x4e306a, 0xffe492, 0xff9fb0, 0xa98ce2, 0xff9a70, 0xc08cff, 0x5fd4ea,
      0xfffaf4, 0x33204e, 0xfffcf8, 0x947594, 0xfffaf4, 0x1d1630, 0xd8b2bd, 0x9a70c4,
      0x35b0e4, 0xf7b717, 0x975fd6, 0x2caf79, 0xe9435e, 0x3a62c6, 0xf98429,
      0xd0566e, 0xfff7ee, 0x4a3242}},
    // black, graphite, silver flowers; the night: an opal light (pink, green, gold)
    {"OBSIDIAN",
     {0x121214, 0x29292e, 0x404046, 0x1a1a1d, 0x33323a, 0x222328, 0x09090b, 0x17161b, 0x201e26, 0x0d0d10, 0x1b1a20, 0x121216,
      0x66656c, 0x55545b, 0x45444b, 0x1c1b21, 0x24222a, 0x2d2a34, 0x807d80, 0xa8a3a0, 0xe6c2cc, 0xf2bcd2, 0xb8ead2, 0xf0d9a0,
      0x0b0b0c, 0x121116, 0xd8d4ce, 0x4d4d54, 0x0f0f10, 0x0b0b0d, 0x8a8682, 0x9c9894,
      0x8fd2e0, 0xecca74, 0xc29ce0, 0x7ccb9c, 0xec7f86, 0x8b9cec, 0xf4a566,
      0xe6c2cc, 0xf0ece6, 0x0f0f10}},
    // brown black, oxblood, flowers like coals; the night: the coals blown on
    {"EMBERS",
     {0x160c0a, 0x38180f, 0x561b1a, 0x220f0d, 0x451a20, 0x30190f, 0x0d0605, 0x2a0e08, 0x3e120c, 0x160807, 0x331013, 0x210e08,
      0x6e3018, 0x5a2418, 0x481b1a, 0x2a0e08, 0x38130a, 0x4a190c, 0xa8501f, 0xdb762c, 0xffc06a, 0xff9238, 0xffc870, 0xea4a26,
      0x0e0807, 0x190a07, 0xe08a4a, 0x5c4242, 0x100b0a, 0x0c0605, 0x9a4f2c, 0xb8602e,
      0xefe2c4, 0xf4b72c, 0xd8709e, 0x9dc05a, 0xe23f2f, 0x9188dc, 0xf6842f,
      0xf2a04c, 0xf6e4d0, 0x100b0a}},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));
constexpr int V_SUNSHINE = 0, V_APRICOT = 1, V_SAGE = 2, V_MIDNIGHT = 3, V_RAINBOW = 4, V_OBSIDIAN = 5, V_EMBERS = 6;
bool darkVariant(int v) { return v == V_MIDNIGHT || v >= V_OBSIDIAN; }
// The near-black palette the darkest songs take, from the key's hue `h` (0 .. 1): a warm one (reds, oranges, yellows)
// the embers, a cool one the obsidian.
int nearBlackVariant(float h) { return h < 0.2f || h > 0.9f ? V_EMBERS : V_OBSIDIAN; }

constexpr float CLEAR_T = 0.4f;   // a cleared cell shrinks away in this long (real time)

float ease(float t) {
    t = saturate(t);
    return t * t * (3.f - 2.f * t);
}

// The zoom, in e-folds: a second in the calm, a cleared line, each line more at once.
constexpr float ZOOM_CALM = 0.012f, ZOOM_LINE = 0.24f, ZOOM_LINE_MORE = 0.1f;

// The neighbours of a cell of the same piece, as the blocks' mask (1 left, 2 right, 4 up, 8 down, 16 up left, 32 up
// right, 64 down left, 128 down right; up on screen: the row above).
template <class F> int neighbourMask(int x, int y, F same) {
    const int d[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    int m = 0;
    for (int k = 0; k < 8; k++)
        if (same(x + d[k][0], y + d[k][1])) m |= 1 << k;
    return m;
}
// A piece's cell's mask, from the piece's four cells.
int pieceMask(const int (*k)[2], int x, int y) {
    return neighbourMask(x, y, [&](int a, int b) {
        for (int i = 0; i < 4; i++)
            if (k[i][0] == a && k[i][1] == b) return true;
        return false;
    });
}

class FractalWorld : public World {
public:
    ~FractalWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override { return layout::project(vp_, p, width_, height_); }
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool dropColors() const override { return true; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;
    HudInk hudInk(const HudText& h) override;

private:
    // ---- Blocks.
    struct CellInst { float a[4], b[4], c[4]; };
    std::vector<CellInst> cells_;
    void cell(float x, float y, int type, float drop, float alpha, int mode, float scale, float k, int mask);
    void buildBoard(const Game& g);
    struct Pop { float x, y; int type; float t; int mask; float cx, cy, drop; };   // (cx, cy: its shape's center; drop: World::thrownAt)
    std::vector<Pop> pops_;
    // each cell's piece (its lock's number * 8 + its type + 1; 0 empty, < 0 alone): the cells of a piece one shape
    int ids_[Game::H][Game::W] = {};
    int lockCount_ = 0;
    void syncCells(const Game& g);
    int gridMask(const Game& g, int x, int y) const;

    // ---- The HUD's plates (its lettering: the host's).
    float fade_ = 1.f;
    void drawHud(const std::vector<HudRect>& panels);

    // ---- GL.
    GLuint progPaper_ = 0, progCell_ = 0, progSolid_ = 0;
    GLuint quadVbo_ = 0, cellVao_ = 0, cellVbo_ = 0;
    mat4 vp_;
    vec2 viewC_{0, 0}, viewH_{21, 11.9f};
    void solid(float r, float g, float b, float a);

    // ---- Song, palette, colors (sRGB, eased on a change of song).
    int variant_ = 0;
    vec3 col_[SLOTS];
    bool colSet_ = false;
    Rng rng_{0xF2AC7u};
    vec3 piece_[7], well_, ink_;   // as the night has them: the pieces, the well, the pieces' outline while the well turns
    float inkA_ = 0.f;

    // ---- The descent.
    fractal_descent::Descent way_;
    float burst_ = 0.f;       // the clears' zoom still to come (e-folds)
    float burstV_ = 0.f;      // its speed (e-folds a second)
    double rock_ = 0.0;       // the slow rocking's clock
    float slide_ = 0.f;       // on the way to another point: quicker
    float sinceLeave_ = 0.f;
    int weighing_ = -1;       // the point whose ways are being weighed (leave), -1 none
    double weighed_ = 0.0;    // the bands' count then
    fractal_descent::Descent::Leave best_;
    void leave();
    void weigh();
    void setNight(float night);
    void paper(const Frame& f, const MusicState& music, float dt, float wdt, bool inDrop);

    // ---- The drop: the night's move, the breath held before it, the surge after the hit, the flower's sway and its
    // clock, the rosettes' turn, the light's.
    DropMove move_;
    float lead_ = 0.f, surge_ = 0.f, sway_ = 0.f, swayT_ = 0.f, turnH_ = 0.f, light_ = 0.f;
    float holdHalo_ = 0.f;    // the hold preview's halo, shown while a piece is held

    // ---- Staging.
    int level_ = 1;
    float lv_ = 1.f;
    bool slowOn_ = false;
    float slow_ = 0.f;
    float overT_ = -1.f, over_ = 0.f;
    float dimT_ = 0.f;
};

// =====================================================================================================
// Setup
// =====================================================================================================

bool FractalWorld::init(int width, int height) {
    const std::string head = "#version 330 core\n";
    progPaper_ = ugl::program(ugl::FULLSCREEN_VS, (head + sh::PAINT_GLSL + sh::PAPER_FS).c_str(), "fractal paper");
    progCell_ = ugl::program(sh::CELL_VS, (head + sh::PAINT_GLSL + sh::CELL_FS).c_str(), "fractal blocks");
    progSolid_ = ugl::program(ugl::FULLSCREEN_VS, sh::SOLID_FS, "fractal solid");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glGenVertexArrays(1, &cellVao_);
    glGenBuffers(1, &cellVbo_);
    glBindVertexArray(cellVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
    for (int i = 0; i < 3; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(CellInst), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glBindVertexArray(0);

    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void FractalWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
}

FractalWorld::~FractalWorld() {
    for (GLuint p : {progPaper_, progCell_, progSolid_}) glDeleteProgram(p);
    glDeleteVertexArrays(1, &cellVao_);
    for (GLuint b : {quadVbo_, cellVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level, events
// =====================================================================================================

void FractalWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.26f) v = nearBlackVariant(h);   // a very dark one: near black
        else if (t.hasSong && t.minor && t.brightness < 0.42f) v = V_MIDNIGHT;       // a dark song: night
        else if (t.hasSong && !t.minor && t.brightness > 0.6f) v = V_SUNSHINE;       // a bright, major one
        else if (t.hasSong && t.airWeight > 0.6f) v = V_SAGE;                        // airy
        else {
            static const int BY_HUE[] = {V_SUNSHINE, V_APRICOT, V_RAINBOW, V_SAGE, V_APRICOT, V_RAINBOW};
            v = BY_HUE[(int)(h * 6.f) % 6];
        }
        if (v == t.avoidVariant) // (a near-black one to the other; else never to a near-black one)
            v = v >= V_OBSIDIAN ? (v == V_OBSIDIAN ? V_EMBERS : V_OBSIDIAN) : (v + 1 + (int)(t.seed % 3)) % (V_RAINBOW + 1);
    }
    variant_ = v;
    rng_ = Rng((t.seed ? t.seed : 1) ^ 0xF2AC7ull);
    if (seconds <= 0.f) {
        // the first song: straight in, at its own point (test hook: REFALL_FRACTAL_TARGET=i starts at point i)
        colSet_ = false;
        const int n = (int)fractal_descent::cycles().size();
        int c = rng_.irange(0, n - 1);
        if (const char* e = std::getenv("REFALL_FRACTAL_TARGET")) c = std::clamp(std::atoi(e), 0, n - 1);
        way_.start(c);
    } else leave();   // a new song in the same world: off to another point
}

void FractalWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy;
    (void)impact;
    level = std::clamp(level, 0, 2);
    // a change of section (not into a drop): now and then, off to another point
    if (level != level_ && level < 2 && seconds > 0.1f && sinceLeave_ > 30.f) leave();
    level_ = level;
}

void FractalWorld::refresh(float strength) {
    (void)strength;
    if (level_ < 2 && sinceLeave_ > 50.f) leave();
}

TransitionHints FractalWorld::hints() const {
    const VariantDef& V = VARIANTS[variant_];
    TransitionHints h;
    h.background = ugl::toLinear(lerp(hex(V.c[WASH]), hex(V.c[DAY + 2]), 0.35f));
    h.ink = ugl::toLinear(hex(V.c[darkVariant(variant_) ? HUD_PALE : HUD_DEEP]));
    h.accent = ugl::toLinear(hex(V.c[ACCENT]));
    h.light = !darkVariant(variant_);
    h.styles = TS_RIPPLE | TS_INK;
    return h;
}

void FractalWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock:
    case GameEvent::Fill: {
        // each cell keeps its piece (the cells of a bigger lock, a filled board, each alone)
        lockCount_++;
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            ids_[c.y][c.x] = ev.cells.size() <= 4 ? lockCount_ * 8 + std::clamp(c.type, 0, 6) + 1 : -1 - (c.y * Game::W + c.x);
        }
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        // a popping cell stays joined to the cells of its piece that pop with it: they shrink together, toward the
        // center of their shape
        auto popping = [&](int a, int b, int id) {
            return id > 0 && a >= 0 && a < Game::W && b >= 0 && b < Game::H && rows[b] && ids_[b][a] == id;
        };
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            const int id = ids_[c.y][c.x];
            const int m = neighbourMask(c.x, c.y, [&](int a, int b) { return popping(a, b, id); });
            // its shape: the cells it joins, step by step
            bool seen[Game::H][Game::W] = {};
            int q[Game::H * Game::W][2], n = 0;
            float sx = 0.f, sy = 0.f;
            q[n][0] = c.x; q[n][1] = c.y; n++;
            seen[c.y][c.x] = true;
            for (int i = 0; i < n; i++) {
                const int x = q[i][0], y = q[i][1];
                sx += x; sy += y;
                const int d[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                for (auto& k : d)
                    if (popping(x + k[0], y + k[1], id) && !seen[y + k[1]][x + k[0]]) {
                        seen[y + k[1]][x + k[0]] = true;
                        q[n][0] = x + k[0]; q[n][1] = y + k[1]; n++;
                    }
            }
            const vec3 o = layout::cellPos(sx / n, sy / n);
            pops_.push_back({p.x, p.y, std::clamp(c.type, 0, 6), 0.f, m, o.x, o.y, dropAt(c.x, c.y)});
        }
        // the pieces' ids follow their rows down
        int ni[Game::H][Game::W] = {};
        int dst = Game::H - 1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (rows[y]) continue;
            std::memcpy(ni[dst], ids_[y], sizeof(ids_[y]));
            dst--;
        }
        std::memcpy(ids_, ni, sizeof(ids_));
        // the zoom accelerates: a burst of about a level a line (more for a quad), eased in and out (render)
        burst_ += ZOOM_LINE + ZOOM_LINE_MORE * (std::min(ev.count, 4) - 1);
        break;
    }
    case GameEvent::TopOut: overT_ = 0.f; break;
    default: break;
    }
}

// =====================================================================================================
// Board
// =====================================================================================================

void FractalWorld::syncCells(const Game& g) {
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const bool full = g.cell(x, y).type >= 0;
            // (a cell not seen locked, or not the one locked there (the board filled anew): its piece as the game knows it)
            if (full && (ids_[y][x] == 0 || (ids_[y][x] > 0 && ids_[y][x] % 8 != g.cell(x, y).type + 1))) ids_[y][x] = foreignPieceId(g, x, y);
            if (!full) ids_[y][x] = 0;
        }
}

// A stack cell's mask (a row still falling after a clear joins its piece's cells once it has landed).
int FractalWorld::gridMask(const Game& g, int x, int y) const {
    const int id = ids_[y][x];
    if (id <= 0) return 0;
    return neighbourMask(x, y, [&](int a, int b) {
        return a >= 0 && a < Game::W && b >= 0 && b < Game::H && ids_[b][a] == id &&
               std::fabs(g.rowOffset(b) - g.rowOffset(y)) < 1e-3f;
    });
}

void FractalWorld::cell(float x, float y, int type, float drop, float alpha, int mode, float scale, float k, int mask) {
    if (alpha <= 0.003f || scale <= 0.f) return;
    vec3 c = piece_[std::clamp(type, 0, 6)];
    if (drop > 0.f) c = ugl::toSrgb(blockColor(ugl::toLinear(c), type, drop)); // (its papers are in sRGB)
    cells_.push_back({{x, y, 0.5f, 0.f}, {(float)mask, alpha, (float)mode, scale}, {c.x, c.y, c.z, k}});
}

void FractalWorld::buildBoard(const Game& g) {
    syncCells(g);
    const float overRows = over_ * 26.f;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            const float k = over_ > 0.f ? 0.7f * saturate(overRows - (y - Game::HIDDEN)) : 0.f;
            cell(p.x, p.y, c.type, dropAt(x, y), layout::shown(p.y), 0, 1.f, k, gridMask(g, x, y));
        }
    for (Pop& p : pops_) {
        p.drop = thrownAt(p.drop);
        const float t = saturate(p.t / CLEAR_T), s = 1.f - 0.6f * ease(t);
        cell(p.cx + (p.x - p.cx) * s, p.cy + (p.y - p.cy) * s, p.type, p.drop, 1.f - ease((t - 0.5f) / 0.5f), 0, s,
             -0.35f * (1.f - t), p.mask);
    }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cs[4][2];
        g.pieceCells(p, cs);
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            for (auto& c : gc) {
                if (c[1] < 0) continue;
                const vec3 w = layout::cellPos((float)c[0], (float)c[1]);
                cell(w.x, w.y, p.type, dropLoose(), 1.f, 1, 1.f, 0.f, pieceMask(gc, c[0], c[1]));
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (auto& c : cs) {
            if (c[1] < 0) continue;
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            cell(w.x, w.y, p.type, dropLoose(), 1.f, 0, 1.f, 0.f, pieceMask(cs, c[0], c[1]));
        }
    }
    auto preview = [&](int type, vec2 center, float sc, float alpha) {
        if (type < 0) return;
        Piece p{type, 0, 0, 0};
        int cs[4][2];
        g.pieceCells(p, cs);
        float minx = 9, maxx = -9, miny = 9, maxy = -9;
        for (auto& c : cs) {
            minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
            miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
        }
        for (auto& c : cs)
            cell(center.x + (c[0] - (minx + maxx) * 0.5f) * sc, center.y - (c[1] - (miny + maxy) * 0.5f) * sc, type, dropLoose(),
                 alpha, 0, sc, 0.f, pieceMask(cs, c[0], c[1]));
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

void FractalWorld::solid(float r, float g, float b, float a) {
    if (a <= 0.002f) return;
    glUseProgram(progSolid_);
    set4f(progSolid_, "uColor", r * a, g * a, b * a, a);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Text
// =====================================================================================================

// The HUD's plates: plain rectangles in the well's color (its lettering: the host's).
void FractalWorld::drawHud(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    glUseProgram(progSolid_);
    glEnable(GL_SCISSOR_TEST);
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? r.color : r.accent ? col_[ACCENT] : well_;
        glScissor((GLint)r.x, (GLint)(height_ - r.y - r.h), (GLsizei)std::max(0.f, r.w), (GLsizei)std::max(0.f, r.h));
        solid(c.x, c.y, c.z, std::min(1.f, r.alpha));
    }
    glDisable(GL_SCISSOR_TEST);
}

// The unified HUD's inks: a warm cream, the palette's deep tone, its accent.
HudInk FractalWorld::hudInk(const HudText& h) {
    (void)h;
    HudInk k;
    k.pale = col_[HUD_PALE];
    k.deep = col_[HUD_DEEP];
    k.accent = col_[ACCENT];
    return k;
}

// The world's own lettering (REFALL_HUD=world): the deep ink on the pastel bands (cream on the dark ones), a soft
// halo; Comfortaa for the labels and numbers, Fraunces' soft italics for the song, the notices and the toasts.
void FractalWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* disp = text::font(FONT_DISPLAY);
    text::Font* round = text::font(FONT_ROUND);
    const vec3 ink = darkVariant(variant_) ? col_[HUD_PALE] : col_[HUD_DEEP];
    const vec3 acc = col_[ACCENT];
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_WORLD: {
        std::string name, var;
        text::splitWorld(h.text, name, var);
        if (!var.empty()) {
            size_t n = 1;
            while (n < var.size() && ((unsigned char)var[n] & 0xC0) == 0x80) n++;
            var = var.substr(0, n) + text::lower(var.substr(n));
        }
        const float sz = base * 0.95f, vsz = base * 1.3f, gap = base * 0.7f, a = saturate(0.35f + h.alpha * 1.6f);
        const float vdy = -sz * 0.22f + text::capHeight(disp) * vsz - text::capHeight(round) * sz;
        out.add(name, round, sz, ink, 0.18f, a);
        if (!var.empty()) {
            text::Span& v = out.add(var, disp, vsz, acc, 0.f, a);
            v.dy = vdy;
            v.gap = (gap - 0.18f * sz) / vsz;
        }
        break;
    }
    case HUD_SECTION: put(round, h.text, base * 0.9f, base * 0.3f, acc, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(disp, h.text, base * 1.7f, 0.f, ink, h.alpha * 1.3f, -base * 0.35f); break;
    case HUD_INFO: put(round, h.text, base * 0.7f, base * 0.08f, ink, alpha * 1.3f); break;
    case HUD_LABEL: put(round, h.text, base * 0.8f, base * 0.28f, acc, alpha * 1.2f); break;
    case HUD_VALUE: put(round, h.text, base * 1.1f, base * 0.04f, ink, alpha); break;
    case HUD_NOTICE: put(disp, h.text, base * 1.6f, 0.f, acc, alpha); break;
    case HUD_KEY: put(round, h.text, base * 0.75f, base * 0.06f, ink, alpha); break;
    case HUD_TOAST: put(disp, h.text, base * 1.6f, base * 0.06f, acc, alpha, -base * 0.3f); break;
    case HUD_TOAST_SUB: put(round, h.text, base * 1.1f, base * 0.1f, ink, alpha * 0.95f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * height_ / 1080.f) put(disp, h.text, base * 1.3f, 0.f, ink, alpha, -base * 0.1f);
        else put(round, h.text, base * 0.85f, base * 0.1f, h.accent ? acc : ink, alpha);
        break;
    default: put(round, h.text, base * 0.85f, base * 0.08f, h.accent ? acc : ink, alpha); break;
    }
    out.look.halo = darkVariant(variant_) ? well_ : col_[HUD_PALE];
    out.look.haloA = 0.6f;
    out.look.haloW = 0.14f;
    out.alpha = saturate(fade_);
}

// =====================================================================================================
// The flower
// =====================================================================================================

// Off to another point of the flower (descent.hpp): the ways to each are weighed, one a frame (weigh), then the best taken,
// a little at random.
void FractalWorld::leave() {
    if (weighing_ >= 0) return;
    weighing_ = 0;
    best_ = {};
    sinceLeave_ = 0.f;
}
void FractalWorld::weigh() {
    if (weighing_ < 0) return;
    if (way_.count != weighed_) { weighing_ = 0; best_ = {}; weighed_ = way_.count; }   // (a level passed: begin again)
    fractal_descent::Descent::Leave l = way_.look(weighing_);
    if (l.cost < 1e8) l.cost += rng_.range(0.f, 0.5f);
    if (l.cost < best_.cost) best_ = l;
    if (++weighing_ < (int)fractal_descent::cycles().size()) return;
    weighing_ = -1;
    if (best_.cost > 2.2) { sinceLeave_ = 25.f; return; }   // (no fair way from here: again before long)
    const fractal_descent::Descent::Leave now = way_.look(best_.next);   // (as the view is now)
    if (now.cost > 1e8) return;
    if (std::getenv("REFALL_FRACTAL_LOG")) std::fprintf(stderr, "[fractal] off to point %d (cost %.2f)\n", now.next, now.cost);
    way_.take(now);
}

// The well's share of the night, of the paper's: it turns in the thick of the dusk, in about two thirds of a second.
float wellNight(float night) { return smoothstepf(0.32f, 0.57f, night); }

// The well and the pieces at this hour. A pale palette's well has to cross every tone the pieces have: while it does, each
// piece wears a crisp outline in the coming night's ink, drawn before the well moves and gone once it is dark, and the
// pieces lighten with it.
void FractalWorld::setNight(float night) {
    const float w = wellNight(night);
    // (the red goes last, as on the paper: a sunset on the way)
    const vec3 a = col_[WELL], b = col_[NWELL];
    well_ = vec3(lerpf(a.x, b.x, std::pow(w, 1.2f)), lerpf(a.y, b.y, w), lerpf(a.z, b.z, std::pow(w, 0.85f)));
    const float pale = darkVariant(variant_) ? 0.f : 1.f;
    ink_ = b * 0.4f;
    inkA_ = pale * smoothstepf(0.22f, 0.36f, night) * (1.f - smoothstepf(0.57f, 0.74f, night));
    for (int i = 0; i < 7; i++) {
        const vec3 c = col_[PIECE0 + i] * (1.f + 0.07f * pale * w);
        piece_[i] = lerp(vec3(std::min(c.x, 1.f), std::min(c.y, 1.f), std::min(c.z, 1.f)), vec3(1.f), (0.06f * pale + 0.17f * inkA_) * w);
    }
}

void FractalWorld::paper(const Frame& f, const MusicState& music, float dt, float wdt, bool inDrop) {
    // ---- The drop: night falls on the paper over the last bars before it, from the well outward, the descent holding its
    // breath, and the light comes through the cuts; on the hit the descent surges, then glides on, and the whole flower
    // sways: its parameter goes round its rest, the petals turning one inside the other.
    const bool playing = overT_ < 0.f && f.teardown <= 0.f && f.setup >= 1.f;
    if (!f.paused) move_.move(inDrop, music, playing, dt);
    // (the night at an even pace: the move's own ease in and out undone)
    const float s = move_.s, night = 0.5f - std::sin(std::asin(std::clamp(1.f - 2.f * s, -1.f, 1.f)) / 3.f);
    setNight(night);
    lead_ = approach(lead_, !move_.on && move_.how != DropMove::BACK ? s : 0.f, 6.f, dt);
    const float goal = move_.on ? 0.22f + 0.28f * std::exp(-move_.since * 0.8f) : 0.f;
    surge_ = approach(surge_, goal, move_.on ? 5.f : 1.1f, dt);
    sway_ = approach(sway_, move_.on ? 1.f : 0.f, move_.on ? 1.6f : 0.8f, dt);
    const float beat = std::clamp(music.hasSong ? music.bpm : 110.f, 60.f, 200.f) / 60.f;
    swayT_ += wdt * beat * TAU / 16.f;
    light_ = std::fmod(light_ + wdt * beat * TAU / 4.f, TAU * 25.f);
    turnH_ += wdt * (0.05f + 0.35f * sway_);

    // ---- The descent.
    const float wm = smoothstepf(0.2f, 1.f, lv_);
    burstV_ = approach(burstV_, burst_ * 1.6f, 3.f, wdt);
    float step = std::min(burst_, burstV_ * wdt);
    burst_ -= step;
    step *= 1.f - 0.6f * sway_;   // (the drop is fast enough)
    const float stop = 1.f - smoothstepf(0.f, 0.15f, f.teardown);
    // (on the way to another point, quicker: there it is all wide sheets, until the flower closes round it again)
    slide_ = approach(slide_, way_.crossing(), 0.8f, dt);
    const float slide = 0.11f * slide_ * (1.f - s);
    rock_ += wdt;
    way_.turn = 0.16 * std::sin(0.1 * rock_);   // (to and fro: each point has the turn that suits it)
    const double zoom = (((ZOOM_CALM * (1.3f + 0.7f * wm) + slide) * (1.f - 0.7f * lead_) + surge_) * wdt + step) * stop;
    const double sw = 0.019 * ease(sway_);
    way_.update(zoom, wdt * stop, fractal_descent::C0 + std::polar(sw, (double)swayT_));
    sinceLeave_ += wdt;
    if (!move_.on && f.teardown <= 0.f && f.setup >= 1.f) weigh();   // (not in a drop: the camera has its own way there)
    fractal_descent::cplx mul = way_.mul;
    vec2 eye = way_.screen;
    {
        const float away = std::max(1.f - smoothstepf(0.f, 0.8f, f.setup), smoothstepf(0.f, 1.f, f.teardown));
        if (away > 0.f) {
            const double la = std::log(std::abs(mul)), lo = std::max(la, std::log(0.15));
            mul *= std::exp((lo - la) * ease(away) * way_.spiral());   // (turning as the levels do: each looks its best)
            // (and, near the end of it, the whole flower to the middle of the picture)
            const fractal_descent::cplx o = way_.center / mul;
            const float w = smoothstepf(std::log(0.02f), std::log(0.15f), (float)std::log(std::abs(mul)));
            eye.x += (viewC_.x + (float)o.real() - eye.x) * w;
            eye.y += (viewC_.y + (float)o.imag() - eye.y) * w;
        }
    }

    // ---- The frame.
    const GLuint g = progPaper_;
    glUseProgram(g);
    set4f(g, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(g, "uH", (float)height_);
    float v[WASH * 3];
    for (int i = 0; i < WASH; i++) { v[i * 3] = col_[i].x; v[i * 3 + 1] = col_[i].y; v[i * 3 + 2] = col_[i].z; }
    glUniform3fv(ugl::U(g, "uBand"), 6, v + DAY * 3);
    glUniform3fv(ugl::U(g, "uNBand"), 6, v + NIGHT * 3);
    glUniform3fv(ugl::U(g, "uPetal"), 3, v + PETAL * 3);
    glUniform3fv(ugl::U(g, "uNPetal"), 3, v + NPETAL * 3);
    glUniform3fv(ugl::U(g, "uHeart"), 3, v + HEART * 3);
    glUniform3fv(ugl::U(g, "uGlow"), 3, v + GLOW * 3);
    set3f(g, "uWash", col_[WASH]);
    set3f(g, "uNWash", col_[NWASH]);
    set3f(g, "uLine", col_[LINE]);
    set3f(g, "uShade", col_[SHADE]);
    set3f(g, "uWellFill", well_);
    set3f(g, "uWellLine", lerp(col_[WELL_LINE], col_[NWELL_LINE], wellNight(night)));
    set2f(g, "uCenter", eye.x, eye.y);
    set2f(g, "uC", (float)way_.c.real(), (float)way_.c.imag());
    set2f(g, "uFix", (float)way_.center.real(), (float)way_.center.imag());
    set2f(g, "uMul", (float)mul.real(), (float)mul.imag());
    set2f(g, "uSink", (float)way_.sink.real(), (float)way_.sink.imag());
    float ref[(fractal_descent::REF + 1) * 2];
    way_.orbit(ref);
    glUniform2fv(ugl::U(g, "uRef"), fractal_descent::REF + 1, ref);
    set1f(g, "uColOff", (float)way_.count);
    set1f(g, "uR", 0.3f);
    set1f(g, "uTurn", turnH_);
    set1f(g, "uHeartK", 1.f - 0.4f * way_.open);
    set1f(g, "uNight", night);
    set1f(g, "uT", light_);
    glUniform1i(ugl::U(g, "uMax"), gfx::effectsLow() ? 130 : 200);
    glUniform1i(ugl::U(g, "uLooks"), gfx::effectsLow() ? 1 : 4);
    set1f(g, "uDesat", 0.45f * slow_ + 0.2f * over_);
    set1f(g, "uGrain", darkVariant(variant_) ? 0.045f : 0.02f);
    set4f(g, "uWell", 5.15f, 10.15f, 0.3f, f.bare ? 0.f : 1.f);
    holdHalo_ = approach(holdHalo_, f.game.holdType() >= 0 ? 1.f : 0.f, 4.f, dt);
    float pv[16] = {layout::HOLD_CENTER.x, layout::HOLD_CENTER.y, 1.15f, holdHalo_};
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        pv[4 + i * 4] = c.x; pv[5 + i * 4] = c.y; pv[6 + i * 4] = i == 0 ? 1.15f : 0.95f; pv[7 + i * 4] = 1.f;
    }
    glUniform4fv(ugl::U(g, "uPrev"), 4, pv);
    float cm[8];
    for (int i = 0; i < 2; i++) {
        const float* b = i ? layout::RIGHT_COLUMN : layout::LEFT_COLUMN;
        cm[i * 4] = 0.5f * (b[0] + b[2]); cm[i * 4 + 1] = 0.5f * (b[1] + b[3]);
        cm[i * 4 + 2] = 0.5f * (b[2] - b[0]); cm[i * 4 + 3] = 0.5f * (b[3] - b[1]);
    }
    glUniform4fv(ugl::U(g, "uCalm"), 2, cm);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Frame
// =====================================================================================================

void FractalWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = std::min(f.dt, 0.1f);

    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !f.bare) {
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    over_ = approach(over_, overT_ >= 0.f ? saturate(overT_ / 2.5f) : 0.f, overT_ >= 0.f ? 3.f : 1.f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);

    // ---- The colors: the palette's, eased in on a change of song.
    {
        const VariantDef& V = VARIANTS[variant_];
        const float k = colSet_ ? 1.f - std::exp(-dt * 1.2f) : 1.f;
        colSet_ = true;
        for (int i = 0; i < SLOTS; i++) col_[i] = lerp(col_[i], hex(V.c[i]), k);
    }

    // ---- Staging: the level eased, the drop (music.inDrop only).
    lv_ = approach(lv_, (float)level_, 0.5f, dt);
    // (not in the teardown: the camera pulls back out; a drop running at the song's end is let go)
    const bool inDrop = music.inDrop && overT_ < 0.f && f.teardown <= 0.f;

    for (Pop& p : pops_) p.t += dt * clearPace_;
    pops_.erase(std::remove_if(pops_.begin(), pops_.end(), [](const Pop& p) { return p.t > CLEAR_T; }), pops_.end());

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    paper(f, music, dt, wdt, inDrop);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    if (!f.bare) {
        // =========================================================== the blocks
        cells_.clear();
        buildBoard(game);
        if (!cells_.empty()) {
            glUseProgram(progCell_);
            ugl::setMat(progCell_, "uVP", vp_);
            set3f(progCell_, "uShine", vec3(1.f, 0.98f, 0.94f));
            set1f(progCell_, "uGap", 0.06f);
            set1f(progCell_, "uLine", 0.05f);
            set4f(progCell_, "uInk", ink_.x, ink_.y, ink_.z, inkA_);
            glBindVertexArray(cellVao_);
            glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
            glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellInst), cells_.data(), GL_STREAM_DRAW);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
        }
    }
    solid(0.f, 0.f, 0.f, 0.4f * dimT_);
    drawHud(f.panels);
    fade_ = f.fade;
    solid(0.f, 0.f, 0.f, 1.f - saturate(f.fade));
    glDisable(GL_BLEND);
}

} // namespace

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_fractal() {
    static const WorldEntry e{
        "FRACTAL", "an infinite flower of cut paper: a Julia set zoomed for ever, its contour revealing finer petals",
        [] { return std::unique_ptr<World>(new FractalWorld()); },
        // Bright, happy, easy songs suit it best.
        [](const SongLook& l) { return 0.65f + 0.35f * l.brightness + (l.minor ? 0.f : 0.15f) + 0.1f * (1.f - l.bassWeight); },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
