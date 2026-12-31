// LANTERNS: paper lanterns floating on a dark lake, the pieces lit from inside.
//
// One world, in real 3D: a calm lake at night seen through the layout's camera raised to a low eye height (a lens
// shift keeps the board's plane on its pixels), the lake a true plane at the well's floor receding to a far shore of
// low hills, a few faint stars. The water reflects the sky through rippled normals and a planar reflection of the
// scene (rendered mirrored, drawn out into wobbly streaks), a finer chop near, and the glitter path of a low moon off
// the left of the frame. The well is a frame of light standing in the water (two uprights and a lintel, frosted
// threads of light) around a glass etched with the fine grid of the cells, and the stack floats on the lake; the hold
// box has a thin warm frame. The pieces are paper lanterns, one a piece: every cell a thin opaque box, the faces inside a
// piece removed, its paper stretched over the whole piece on bamboo hoops, a pale hem round it, lit to its edge (it must stand
// out from the night of the well: at least 5.5 to 1), a small candle flame in its heart, no line between its cells; each of the
// seven types its own paper. The cleared row becomes lanterns: each run of one piece
// in it slides out of the well to its side as a box of its paper (in the 0.3 s the row stays empty), folds into a box
// lantern as it floats down beside the well onto the water behind it, and drifts to a free place on the lake, where
// it stays lit for the whole song. So the lake fills up with the play. The drop tears hundreds of
// lanterns off the water in half a second: they turn round the well in a great whirl of four arms, mirrored in the
// lake, a surge on every beat, opening wider on the bars, and fly up and out in a second after it.
//
// The song is the water: a calm part is a mirror (still reflections, more stars); mid parts ripple the reflections on
// the beat grid (every two beats) and light far lanterns along the opposite shore; a peak ripples harder, lights more
// of them, and its kicks make candles flicker here and there. A lock is the piece's candle catching (a brief warm
// rise, on that piece only); a hard drop pushes a few embers out from under it. A quad sends a dozen lanterns up
// from the lake. Slow motion is moonlight (a full moon and its path on the water) and mist lying on the lake; game
// over puts the candles out one by one from the top. A new song lifts the old song's lanterns away.
//
// Around a song: in the setup the stars come out one by one and a few lanterns are released far across the lake;
// in the teardown the lake's lanterns lift away into the sky and the stars go out.
//
// Layout contract: a flat orthographic view at the reference camera's scale on the board plane.
#include "worlds/lanterns/lanterns.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "worlds/lanterns/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

// Josefin Sans (labels, numbers) and Cormorant Garamond Italic (the song, the section, the celebrations), SIL Open
// Font License, see OFL-JosefinSans.txt and OFL-CormorantGaramond.txt.
const unsigned char FONT_REG[] = {
#include "worlds/lanterns/JosefinSans-Regular.ttf.inc"
};
const unsigned char FONT_IT[] = {
#include "worlds/lanterns/CormorantGaramond-Italic.ttf.inc"
};

namespace shaders = lanterns_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
vec3 lin(unsigned v) { return ugl::toLinear(hex(v)); }

constexpr float EYE_Y = 3.0f;    // the camera's height: the horizon on screen (board units)
constexpr float WATER = -10.0f; // the lake's plane: the well's floor
constexpr float FLOAT_Y = 0.42f; // a floating lantern's center above the water
constexpr float CELL_D = 0.35f;  // a cell's depth behind the board's plane (cells: thin lantern panels)
constexpr int MAX_LAKE = 90;     // lanterns floating at once

// The nights: the sky (top, horizon), the near water, the far shore, the wood (the frames of the pieces and of the
// lanterns), the seven papers, the accent, the drop's sky (its top, the glow the lanterns throw on the horizon), and
// how bright the low moon's path of glitter is on the water (off the left of the frame).
struct VariantDef {
    const char* name;
    unsigned skyTop, skyHor, lake, shore, wood;
    unsigned paper[7]; // I O T S Z J L
    unsigned accent, dropTop, dropGlow;
    float glitter;
};
const VariantDef VARIANTS[] = {
    // a deep blue night, the classic papers
    {"MIDNIGHT", 0x060a17, 0x18223d, 0x03050c, 0x070a14, 0x3a3a40,
     {0xffb347, 0xfff0d2, 0xb68cff, 0x7fe0a0, 0xff5a3c, 0x6fa8ff, 0xff8fb8}, 0xffc46b, 0x150f2c, 0xff8a3d, 1.f},
    // a teal night over a lotus pond, pastel papers
    {"LOTUS POND", 0x041113, 0x0f3436, 0x02090a, 0x041012, 0x34403e,
     {0xffc39a, 0xfff6e0, 0xd8a6ff, 0xa6f0c0, 0xff7c8c, 0x8fcfff, 0xffe27a}, 0xff9fb0, 0x16122a, 0xff9a86, 0.8f},
    // a moonless night, black water, jewel papers
    {"MOONLESS", 0x040405, 0x131418, 0x020203, 0x060607, 0x2f2f33,
     {0xffa01a, 0xffe14d, 0xc24dff, 0x3ddc84, 0xff2d55, 0x3f7fff, 0xff6ec7}, 0xffe14d, 0x1a0b0c, 0xff6a1a, 0.3f},
    // dusk: a plum sky, the last light low on the water, warm papers
    {"DUSK", 0x0d0a21, 0x3a1e3c, 0x070519, 0x0b0819, 0x45384a,
     {0xffb070, 0xffeec8, 0xa6a0ff, 0x9fe8b8, 0xff6a5a, 0x7cc4ff, 0xffc24d}, 0xffb070, 0x2a1438, 0xffaa4a, 0.7f},
    // a winter night, ice papers and one warm one
    {"FROST", 0x060b12, 0x22303f, 0x04070c, 0x080c13, 0x48505c,
     {0x86d4ff, 0xf4f8ff, 0xc8b6ff, 0x96eed8, 0xff9a8a, 0x6c98ff, 0xffd58a}, 0xbfe6ff, 0x101a30, 0xffc890, 1.f},
    // a festival on the river: indigo night, red and gold papers
    {"FESTIVAL", 0x09081f, 0x281a46, 0x05041a, 0x08061a, 0x463a52,
     {0xff3b30, 0xffd04a, 0xff7ab0, 0x5fe0a0, 0xff9a2a, 0x5aa0ff, 0xfff0c8}, 0xffd04a, 0x2a1030, 0xff6040, 0.6f},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

// The pieces' papers in the well: the lanterns' own, their dark ones (reds, violets, blues) lighter, so that lit over the
// whole piece each stands out from the night behind it.
const unsigned PIECE_PAPER[VARIANT_COUNT][7] = {
    {0xffb440, 0xfff3d8, 0xcb9cff, 0x8ff0b0, 0xff7050, 0x72bcff, 0xffa0c4},
    {0xffac74, 0xfff6e0, 0xdea6ff, 0x9cf0b8, 0xff7c94, 0x84d4ff, 0xffea6c},
    {0xffa224, 0xffea60, 0xce80ff, 0x4fe693, 0xff5c70, 0x64a8ff, 0xff94dc},
    {0xff9c5c, 0xfff0d0, 0xbca8ff, 0x9fe8b0, 0xff6c74, 0x74d0ff, 0xffd84c},
    {0x7cdcff, 0xf4f8ff, 0xd6b0ff, 0x88f0c0, 0xff9484, 0x80acff, 0xffd878},
    {0xff6450, 0xffd840, 0xff94d0, 0x68ecac, 0xffa034, 0x74b8ff, 0xfff3d4},
};

// Mixes two display colors by an amount in display space (a blend toward a dark color stays rich, not grey).
vec3 mixDisplay(const vec3& a, const vec3& b, float t) { return ugl::toLinear(lerp(ugl::toSrgb(a), ugl::toSrgb(b), t)); }

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool LanternsWorld::init(int width, int height) {
    using shaders::withCommon;
    progEnv_ = ugl::program(ugl::FULLSCREEN_VS, withCommon(shaders::ENV_FS).c_str(), "lanterns env");
    progBox_ = ugl::program(shaders::BOX_VS, withCommon(shaders::BOX_FS).c_str(), "lanterns boxes");
    progSprite_ = ugl::program(shaders::SPRITE_VS, shaders::SPRITE_FS, "lanterns sprites");
    progBright_ = ugl::program(ugl::FULLSCREEN_VS, shaders::BRIGHT_FS, "lanterns bright");
    progBlur_ = ugl::program(ugl::FULLSCREEN_VS, shaders::BLUR_FS, "lanterns blur");
    progFinal_ = ugl::program(ugl::FULLSCREEN_VS, shaders::FINAL_FS, "lanterns final");
    progShape_ = ugl::program(shaders::SHAPE_VS, shaders::SHAPE_FS, "lanterns shape");

    // a unit cube, its six faces with their normals
    std::vector<float> cube;
    const float N[6][3] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
    for (auto& n : N) {
        // two tangents of the face
        const vec3 nv(n[0], n[1], n[2]);
        const vec3 u = std::fabs(nv.y) > 0.5f ? vec3(1, 0, 0) : normalize(cross(vec3(0, 1, 0), nv));
        const vec3 v = cross(nv, u);
        const float c[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
        for (auto& k : c) {
            const vec3 p = nv * 0.5f + u * (0.5f * k[0]) + v * (0.5f * k[1]);
            const float vtx[6] = {p.x, p.y, p.z, nv.x, nv.y, nv.z};
            cube.insert(cube.end(), vtx, vtx + 6);
        }
    }
    glGenBuffers(1, &cubeVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, cubeVbo_);
    glBufferData(GL_ARRAY_BUFFER, cube.size() * sizeof(float), cube.data(), GL_STATIC_DRAW);
    glGenVertexArrays(1, &boxVao_);
    glGenBuffers(1, &boxVbo_);
    glBindVertexArray(boxVao_);
    glBindBuffer(GL_ARRAY_BUFFER, cubeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));
    glBindBuffer(GL_ARRAY_BUFFER, boxVbo_);
    for (int i = 0; i < 5; i++) {
        glEnableVertexAttribArray(2 + i);
        glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(BoxInst), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(2 + i, 1);
    }

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glGenVertexArrays(1, &spriteVao_);
    glGenBuffers(1, &spriteVbo_);
    glBindVertexArray(spriteVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, spriteVbo_);
    for (int i = 0; i < 2; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(SpriteInst), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }

    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}


// The layout's reference camera raised to EYE_Y and looking straight ahead, its image shifted back down (a lens
// shift): the board's plane lands exactly on the reference camera's pixels, the horizon at EYE_Y on it, and the
// lake, a true plane at the well's floor, recedes up to it.
void LanternsWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera ref = layout::camera(width_, height_);
    const float aspect = (float)width_ / height_;
    const float half = ref.fovDeg * 0.5f * PI / 180.f;
    focal_ = 1.f / std::tan(half);
    dist_ = ref.dist;
    eye_ = vec3(ref.target.x, EYE_Y, ref.target.z + ref.dist);
    const mat4 view = mat4::lookAt(eye_, eye_ + vec3(0.f, 0.f, -1.f), vec3(0.f, 1.f, 0.f));
    mat4 shift = mat4::identity();
    shift_ = focal_ * (EYE_Y - ref.target.y) / ref.dist;
    shift.at(1, 3) = shift_;
    vp_ = shift * mat4::perspective(2.f * half, aspect, 0.5f, 4000.f) * view;
    mat4 mirror = mat4::identity();
    mirror.at(1, 1) = -1.f;
    mirror.at(1, 3) = 2.f * WATER;
    mirrorVp_ = vp_ * mirror;
    const float hh = ref.dist * std::tan(half), hw = hh * aspect;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{ref.target.x, ref.target.y};
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, true);
    reflT_.create(std::max(1, width_ / 2), std::max(1, height_ / 2), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, true);
    bloomA_.create(std::max(1, width_ / 4), std::max(1, height_ / 4), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    bloomB_.create(std::max(1, width_ / 4), std::max(1, height_ / 4), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
}

LanternsWorld::~LanternsWorld() {
    sceneT_.destroy();
    reflT_.destroy();
    bloomA_.destroy();
    bloomB_.destroy();
    for (GLuint p : {progEnv_, progBox_, progSprite_, progBright_, progBlur_, progFinal_, progShape_}) glDeleteProgram(p);
    for (GLuint v : {boxVao_, spriteVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {cubeVbo_, quadVbo_, boxVbo_, spriteVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

vec3 LanternsWorld::tint(int i, float k) const {
    const vec3 own = lin(VARIANTS[variant_].paper[std::clamp(i, 0, 6)]);
    return k > 0.f ? blockColor(own * (1.f / 1.55f), i, k) * 1.55f : own; // (in a drop the flames burn high)
}

vec3 LanternsWorld::paper(int i, float k) const {
    const vec3 own = lin(PIECE_PAPER[variant_][std::clamp(i, 0, 6)]);
    return k > 0.f ? blockColor(own * (1.f / 1.18f), i, k) * 1.18f : own;
}

vec3 LanternsWorld::skyHor() const {
    const VariantDef& V = VARIANTS[variant_];
    return lin(V.skyHor);
}

vec3 LanternsWorld::skyTop() const {
    const VariantDef& V = VARIANTS[variant_];
    return mixDisplay(lin(V.skyTop), lin(V.dropTop), smoothstepf(0.f, 1.f, dev_));
}

void LanternsWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.4f) v = h < 0.5f ? 2 : 4;       // moonless, frost
        else if (t.hasSong && t.brightness > 0.62f) v = h < 0.5f ? 5 : 1;            // festival, lotus
        else v = (int)(h * VARIANT_COUNT) % VARIANT_COUNT;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0x1A7ull);
    if (seconds <= 0.1f) {
        lanterns_.clear();
    } else {
        // a new song: the old song's lanterns are lifted away
        liftAll(4.f);
    }
}

void LanternsWorld::setLevel(int level, float energy, float seconds, float impact) {
    level = std::clamp(level, 0, 2);
    energy_ = energy;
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
    lvDur_ = std::clamp(seconds, rising ? 1.2f : 3.f, 6.f);
    (void)impact;
}

TransitionHints LanternsWorld::hints() const {
    TransitionHints h;
    h.background = mixDisplay(skyTop(), skyHor(), 0.4f);
    h.light = false;
    h.ink = lin(0xf3e6c8);
    h.accent = lin(VARIANTS[variant_].accent);
    h.styles = TS_RIPPLE | TS_LUMA | TS_INK;
    return h;
}


// The drop: hundreds of lanterns torn off the water, whirling round the well (buildWhirl).
void LanternsWorld::drop(float) {
    dropMode_ = true;
    if (whirl_ > 0.5f) return;
    whirlStart_ = true;
    whirlAge_ = 0.f;
}

// The whirl's clock, and the rings it sends over the water.
void LanternsWorld::updateWhirl(const MusicState& m, float dt) {
    whirlAge_ += dt;
    const double beat = m.hasSong ? m.beat : whirlAge_ * 2.0;
    if (whirlStart_) {
        whirlStart_ = false;
        whirlBeat0_ = m.hasSong ? std::floor(beat + 0.5) : 0.0;
        whirlBeat_ = -1;
    }
    whirl_ = dropMode_ ? std::min(1.f, whirl_ + dt / 0.1f) : std::max(0.f, whirl_ - dt);
    const float b = std::max(0.f, (float)(beat - whirlBeat0_)), ib = std::floor(b), u = b - ib, g = 1.f - u, inBar = b - 4.f * std::floor(b / 4.f);
    whirlTurn_ = ib + 0.22f * u + 0.78f * (1.f - g * g * g * g);
    whirlBar_ = smoothstepf(0.f, 0.3f, inBar) * std::exp(-1.3f * inBar);
    if (dropMode_ && (int)ib != whirlBeat_) {
        whirlBeat_ = (int)ib;
        const bool bar = whirlBeat_ % 4 == 0;
        rings_[whirlBeat_ % 4] = {0.f, -4.f, 0.5f, bar ? 0.16f : 0.07f, bar ? 70.f : 50.f};
    }
    for (Ring& r : rings_) {
        r.r += r.speed * dt;
        r.amp *= std::exp(-1.5f * dt);
    }
}

// Its lanterns, among the lake's own (sorted far to near), quiet behind the well's glass and the HUD.
void LanternsWorld::buildWhirl() {
    if (whirl_ <= 0.001f) return;
    Rng r(seed_ ^ 0x3417ull);
    const float in = 1.f - std::pow(1.f - saturate(whirlAge_ / 0.7f), 3.f), leave = dropMode_ ? 0.f : 1.f - whirl_;
    const float a = dropMode_ ? whirl_ : smoothstepf(0.f, 1.f, whirl_);
    const float open = 1.f + 0.2f * whirlBar_;
    for (int i = 0; i < 640; i++) {
        const float h = std::pow(r.uniform(), 0.85f), arm = (float)(i % 4), jit = r.range(-0.17f, 0.17f), jr = r.range(-1.f, 1.f);
        const int type = r.irange(0, 6);
        const float sd = r.uniform(), s = r.range(1.1f, 2.f);
        const float rad = (25.f + 19.f * h + 3.2f * jr) * open;
        const float an = arm * TAU / 4.f + 3.6f * h + jit + 0.3f * whirlTurn_ * (1.25f - 0.5f * h);
        const float y = WATER + 0.6f + (30.f * h + 1.5f * r.range(-1.f, 1.f) * h) * in + 9.f * leave * leave * (0.5f + sd);
        const vec3 p(rad * std::cos(an), std::max(y, WATER + 0.5f), -33.f + std::min(0.85f * rad, 27.f) * std::sin(an));
        const float dim = hudDim(p) * lerpf(0.2f, 1.f, smoothstepf(5.f, 6.6f, std::fabs(screenBoard(p).x)));
        const vec3 c = tint(type);
        lamps_.push_back({{p.x, p.y, p.z, 0.f}, {0.75f * s, 0.95f * s, 0.75f * s, 2.f}, {c.x, c.y, c.z, a * (0.25f + 0.75f * dim)},
                          {light_ * 0.68f * dim, 1.f, sd * 17.f, 0.f}, {1.f, 0.f, 0.f, 1.f}});
    }
    std::sort(lamps_.begin(), lamps_.end(), [](const BoxInst& a, const BoxInst& b) { return a.a[2] < b.a[2]; });
}

// A new section: a far lantern goes up.
void LanternsWorld::refresh(float strength) {
    if (strength > 0.3f && lv_ > 0.5f) spawnSky(rng_.chance(0.5f) ? 1 : -1, true);
}

void LanternsWorld::levelUp() {
    for (int i = 0; i < 4; i++) spawnSky(i % 2 ? 1 : -1, false);
}

vec2 LanternsWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

// =====================================================================================================
// The lanterns
// =====================================================================================================

vec2 LanternsWorld::screenBoard(const vec3& p) const {
    const vec2 s = project(p);
    return {viewC_.x + (s.x / width_ * 2.f - 1.f) * viewH_.x, viewC_.y + (1.f - s.y / height_ * 2.f) * viewH_.y};
}

// The HUD's lettering on screen (in the board plane's units): the score column down to its last value, the next
// column down to the gauge's word, the corner lines (the section, the world's name) and the song's title.
float LanternsWorld::hudDim(const vec3& p) const {
    if (bare_) return 1.f; // a break: only the corner title, nothing to keep clear
    const vec2 b = screenBoard(p);
    const float R[4][4] = {{-11.4f, -9.4f, -5.8f, 10.6f}, {5.8f, -5.9f, 11.4f, 10.6f}, {-23.f, -11.6f, -8.2f, -7.3f},
                           {-23.f, 8.3f, -12.f, 13.f}};
    float in = 0.f;
    for (auto& r : R) {
        const float d = std::min(std::min(b.x - r[0], r[2] - b.x), std::min(b.y - r[1], r[3] - b.y));
        in = std::max(in, smoothstepf(-0.4f, 0.4f, d));
    }
    return 1.f - 0.85f * in;
}

// A free place on the lake on one side (-1 left, 1 right), seen clear of the HUD and of the well: the best of a few
// candidates (the farthest from the lanterns already there).
bool LanternsWorld::pickTarget(int side, float& bx, float& bz) {
    const float xmax = viewC_.x + viewH_.x - 0.4f;
    float best = -1.f;
    for (int k = 0; k < 30; k++) {
        const float u = rng_.uniform();
        const float z = -6.f - std::pow(u, 1.5f) * 140.f;
        const float f = dist_ / (dist_ - z);
        const float ys = EYE_Y + (WATER + FLOAT_Y - EYE_Y) * f;  // the lantern on screen (board plane units)
        const float hs = 0.5f * f;                               // its half size on screen
        float lo;
        if (side > 0) lo = (ys + 1.2f * f < -6.2f) ? 6.1f : 11.9f;
        else {
            if (ys - hs < -6.9f) continue;                       // the corner lettering below the score
            lo = 11.9f;
        }
        lo += hs;
        const float hi = xmax - hs;
        if (lo >= hi) continue;
        const float x = side * rng_.range(lo, hi) / f;
        float dmin = 1e9f;
        for (const Lantern& L : lanterns_) {
            if (L.sky || L.state == L_RISE || L.dying) continue;
            const float dx = x - L.tx, dz = (z - L.tz) * 0.5f;
            dmin = std::min(dmin, dx * dx + dz * dz);
        }
        if (dmin > best) { best = dmin; bx = x; bz = z; }
    }
    return best >= 0.f;
}

// A sky lantern going up from the lake (a quad, a new section): far away or nearer, seen beside the well.
void LanternsWorld::spawnSky(int side, bool far) {
    const float xmax = viewC_.x + viewH_.x - 0.4f;
    Lantern L;
    L.sky = true;
    L.state = L_RISE;
    L.sx = L.sz = 0.8f;
    L.sy = 0.9f;
    L.type = rng_.irange(0, 6);
    L.phase = rng_.range(0.f, TAU);
    L.seed = rng_.uniform();
    L.z = far ? -40.f - rng_.range(0.f, 130.f) : -14.f - rng_.range(0.f, 30.f);
    const float f = dist_ / (dist_ - L.z);
    const float lo = rng_.chance(0.9f) ? 12.2f : 7.f;
    const float xs = rng_.range(lo, std::max(lo + 0.5f, xmax - 0.5f * f));
    L.x = side * xs / f;
    L.y = WATER + FLOAT_Y;
    L.alpha = 0.f;
    lanterns_.push_back(L);
}

// Every lantern on the lake lifts off the water, each in its own time within `spread` seconds.
void LanternsWorld::liftAll(float spread) {
    for (Lantern& L : lanterns_) {
        if (L.sky || L.state == L_RISE) continue;
        // still on its way: it lifts once there
        if (L.state != L_FLOAT) { L.pendingLift = true; continue; }
        liftOne(L, spread);
    }
}

void LanternsWorld::liftOne(Lantern& L, float spread) {
    const float near = saturate((L.z + 150.f) / 145.f);
    L.state = L_RISE;
    L.vy = 0.f;
    L.t = 0.f;
    L.delay = rng_.range(0.f, spread) * (0.4f + 0.6f * (1.f - near)) + rng_.range(0.f, 0.3f);
}

void LanternsWorld::updateLanterns(float dt, float wdt) {
    const float top = viewC_.y + viewH_.y + 1.5f;
    const float wm = smoothstepf(0.2f, 1.f, lv_);
    for (Lantern& L : lanterns_) {
        L.flick = approach(L.flick, 0.f, 2.5f, dt);
        if (L.dying) L.fade = std::min(1.f, L.fade + dt / 2.f);
        // the lanterns in the sky go out as they rise away
        else if (L.state == L_RISE && L.delay <= 0.f) L.fade = std::min(1.f, L.fade + wdt / 10.f);
        switch (L.state) {
        case L_LEAVE: {
            // the run slides out of the well to its side, a little back, in the time the row stays empty
            L.t += dt * clearPace_;
            const float e = smoothstepf(0.f, 1.f, L.t / L.dur);
            L.x = lerpf(L.x0, L.lx, e);
            L.z = lerpf(-0.5f * CELL_D, -1.7f, e);
            if (L.t >= L.dur) {
                L.state = L_DESCEND;
                L.t = 0.f;
                L.dur = 1.1f + 0.15f * L.slot;
                L.x0 = L.x; L.y0 = L.y; L.z0 = L.z;
                L.lx = L.lx > 0.f ? 1.f : -1.f; // the side, the landing place set below
                const float zl = -4.f - 1.6f * L.slot - rng_.range(0.f, 1.f);
                const float f = dist_ / (dist_ - zl);
                L.lx = L.lx * (5.8f + 0.3f * L.slot) / f;
                L.lz = zl;
            }
            break;
        }
        case L_DESCEND: {
            // it floats down beside the well to the water behind it, folding into a lantern on the way
            L.t += wdt;
            const float u = saturate(L.t / L.dur);
            const float ex = 1.f - (1.f - u) * (1.f - u), ey = smoothstepf(0.f, 1.f, u), es = smoothstepf(0.f, 0.7f, u);
            L.x = lerpf(L.x0, L.lx, ex);
            L.z = lerpf(L.z0, L.lz, ex);
            L.y = lerpf(L.y0, WATER + FLOAT_Y, ey);
            L.sx = lerpf(L.sx0, 0.75f, es);
            L.sy = lerpf(1.f, 0.9f, es);
            L.sz = lerpf(CELL_D, 0.75f, es);
            L.cap = smoothstepf(0.15f, 0.8f, u);
            if (u >= 1.f) {
                L.state = L_TRAVEL;
                L.t = 0.f;
                L.x0 = L.x; L.z0 = L.z;
                L.dur = 4.f + 0.07f * std::hypot(L.tx - L.x0, L.tz - L.z0) + rng_.range(0.f, 1.5f);
            }
            break;
        }
        case L_TRAVEL: {
            // then drifts across the lake to its place
            L.t += wdt;
            const float u = saturate(L.t / L.dur);
            const float k = 1.f - (1.f - u) * (1.f - u);
            L.x = lerpf(L.x0, L.tx, k);
            L.z = lerpf(L.z0, L.tz, k);
            L.y = WATER + FLOAT_Y + 0.03f * std::sin(worldTime_ * 1.3f + L.phase);
            if (u >= 1.f) {
                L.state = L_FLOAT;
                if (L.pendingLift) liftOne(L, 1.f);
            }
            break;
        }
        case L_FLOAT:
            L.x = L.tx + std::sin(worldTime_ * 0.05f + L.phase) * 0.3f;
            L.z = L.tz + std::sin(worldTime_ * 0.04f + L.phase * 1.7f) * 0.3f;
            // the water's slow swell, and the beat grid's ripple lifting it a little
            L.y = WATER + FLOAT_Y + 0.03f * std::sin(worldTime_ * 1.3f + L.phase) +
                  0.06f * pulse_ * wm * std::sin(worldTime_ * 2.f + L.phase * 3.f);
            break;
        case L_RISE: {
            if (L.delay > 0.f) { L.delay -= wdt; break; }
            L.t += wdt;
            L.alpha = std::min(1.f, L.alpha + wdt / 1.2f);
            // (as seen: far ones rise as visibly as near ones)
            const float fz = dist_ / (dist_ - L.z);
            const float speed = std::min(10.f, (0.8f + 0.6f * L.seed) / fz) * (liftedAway_ ? 2.6f : 1.6f);
            L.vy = lerpf(L.vy, speed, 1.f - std::exp(-wdt * 1.1f));
            L.y += L.vy * wdt;
            L.z -= 0.15f * L.vy * wdt;
            L.x += std::sin(L.t * 0.45f + L.phase) * 0.12f * wdt;
            break;
        }
        }
    }
    lanterns_.erase(std::remove_if(lanterns_.begin(), lanterns_.end(),
                                   [&](const Lantern& L) {
                                       if (L.fade >= 1.f) return true;
                                       if (L.state == L_RISE && L.delay <= 0.f &&
                                           screenBoard(vec3(L.x, L.y - 0.5f, L.z)).y > top) return true;
                                       return false;
                                   }),
                    lanterns_.end());
    for (Ember& e : embers_) {
        e.t += dt;
        e.x += e.vx * dt;
        e.y += e.vy * dt;
        e.vx *= std::exp(-2.5f * dt);
        e.vy = e.vy * std::exp(-2.f * dt) + 0.25f * dt;
    }
    embers_.erase(std::remove_if(embers_.begin(), embers_.end(), [](const Ember& e) { return e.t > e.life; }), embers_.end());
}

// The lanterns as boxes (far ones first), the far lights and the embers as points of light.
void LanternsWorld::buildLamps() {
    lamps_.clear();
    sprites_.clear();
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    std::vector<int> order(lanterns_.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = (int)i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return lanterns_[a].z < lanterns_[b].z; });
    for (int idx : order) {
        Lantern& L = lanterns_[idx];
        // (cleared in a drop, it keeps its color all across the lake)
        if (L.state == L_LEAVE || L.state == L_DESCEND || (L.drop > 0.f && L.drop < 1.f)) L.drop = thrownAt(L.drop);
        if (L.state == L_RISE && L.delay > 0.f && L.sky) continue;
        if (bare_ && (L.state == L_LEAVE || L.state == L_DESCEND)) continue; // a cleared run still by the well
        const vec3 c = lerp(paper(L.type, L.drop), tint(L.type, L.drop), L.cap) * (1.f - 0.35f * L.drop); // (its flame is bare: no brighter than the lake's)
        const float a = L.alpha * (1.f - L.fade);
        if (a <= 0.003f) continue;
        // the runs leaving the well keep the stack's light (the link must read); elsewhere, dimmed behind the HUD
        const float dim = (L.state == L_LEAVE || L.state == L_DESCEND) ? 1.f : hudDim(vec3(L.x, L.y, L.z));
        const float l = light_ * (1.f + 0.35f * L.flick) * dim;
        // a lantern lifted off the lake becomes a sky lantern as it rises: its paper rounds and swells a little
        const float round = L.sky ? 1.f : L.state == L_RISE ? smoothstepf(0.f, 1.5f, L.t) : 0.f;
        const float grow = 1.f + 0.3f * round;
        lamps_.push_back({{L.x, L.y, L.z, 0.f}, {L.sx * grow, L.sy * (grow + 0.15f * round), L.sz * grow, 2.f},
                          {c.x, c.y, c.z, a * (0.4f + 0.6f * dim)}, {l, L.cap, L.seed * 17.f, 0.f}, {round, 0.f, 0.f, 1.f}});
    }
    // far lanterns along the opposite shore: a few always, more of them as the song rises
    {
        const float amount = 0.2f + 0.4f * wm + 0.4f * wp + 0.25f * dev_;
        const float xmax = viewC_.x + viewH_.x - 0.4f;
        Rng r(seed_ ^ 0xFA11ull);
        for (int i = 0; i < 60; i++) {
            const int side = i % 2 ? 1 : -1;
            const float z = -500.f - r.range(0.f, 500.f);
            const float f = dist_ / (dist_ - z);
            const float xs = r.range(12.2f, std::max(12.3f, xmax));
            const float th = r.uniform() * 0.95f;
            const int type = r.irange(0, 6);
            const float ph = r.range(0.f, TAU);
            const float rate = 0.4f + 0.3f * r.uniform(); // (every draw made before skipping an unlit one: the
                                                          // stream stays the same, so no light ever moves)
            const float a = saturate((amount - th) * 5.f);
            if (a <= 0.f) continue;
            const float tw = 0.85f + 0.15f * std::sin(worldTime_ * rate + ph);
            const vec3 c = tint(type) * (light_ * tw * a * 0.8f);
            sprites_.push_back({{side * xs / f, WATER + 1.5f, z, 3.2f}, {c.x, c.y, c.z, 1.f}});
        }
    }
    for (Ember& e : embers_) {
        if (bare_) break;
        e.drop = thrownAt(e.drop);
        const float k = e.t / e.life;
        const vec3 c = tint(e.type, e.drop) * (1.4f * (1.f - k) * (1.f - k));
        sprites_.push_back({{e.x, e.y, e.z, 0.16f * (1.f - 0.5f * k)}, {c.x, c.y, c.z, 1.f}});
    }
    buildWhirl();
}

// =====================================================================================================
// Game events
// =====================================================================================================

// Keeps the pieces' ids in step with the board (a new board, or one changed behind our back, gets fresh ids).
void LanternsWorld::syncIds(const Game& g) {
    int wrong = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (ids_[y][x] != 0)) wrong++;
    // a piece's id over two papers (the board replaced behind our back): every id is made again
    bool mixed = false;
    for (int y = 0; y < Game::H && !mixed; y++)
        for (int x = 0; x + 1 < Game::W; x++)
            if (ids_[y][x] && ids_[y][x] == ids_[y][x + 1] && g.cell(x, y).type != g.cell(x + 1, y).type) { mixed = true; break; }
    for (int y = 0; y + 1 < Game::H && !mixed; y++)
        for (int x = 0; x < Game::W; x++)
            if (ids_[y][x] && ids_[y][x] == ids_[y + 1][x] && g.cell(x, y).type != g.cell(x, y + 1).type) { mixed = true; break; }
    if (mixed) {
        std::memset(ids_, 0, sizeof(ids_));
        wrong++;
    }
    if (!wrong) return;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if (g.cell(x, y).type < 0) { ids_[y][x] = 0; flare_[y][x] = 0.f; }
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


void LanternsWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock: {
        const int id = nextId_++;
        for (const auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            ids_[c.y][c.x] = id;
            flare_[c.y][c.x] = 0.3f * (1.f - dropLoose()); // the candle catching (in a drop, no flare: its color is the falling piece's)
        }
        break;
    }
    case GameEvent::HardDrop: {
        // a few embers pushed out from under the piece, at the contact
        int bottom = -1;
        float sx = 0.f;
        int n = 0;
        for (auto& c : ev.cells) bottom = std::max(bottom, c.y);
        for (auto& c : ev.cells)
            if (c.y == bottom) { sx += c.x; n++; }
        if (n == 0 || bottom < Game::HIDDEN) break;
        const vec3 p = layout::cellPos(sx / n, (float)bottom);
        const int type = ev.cells.empty() ? 0 : ev.cells[0].type;
        const float hw = 0.5f * n;
        for (int i = 0; i < 7; i++) {
            const float side = i % 2 ? 1.f : -1.f;
            Ember e;
            e.x = p.x + side * rng_.range(0.f, hw);
            e.y = p.y - 0.45f;
            e.z = 0.05f;
            e.vx = side * rng_.range(0.8f, 2.2f);
            e.vy = rng_.range(0.1f, 0.6f);
            e.t = 0.f;
            e.life = rng_.range(0.45f, 0.8f);
            e.type = type;
            e.drop = dropLoose();
            embers_.push_back(e);
        }
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        auto typeAt = [&](int x, int y) {
            for (auto& c : ev.cells)
                if (c.x == x && c.y == y) return std::clamp(c.type, 0, 6);
            return 0;
        };
        // The cleared row becomes lanterns: each run of one piece in it is a box of its paper that slides out of
        // the well to the nearer side (each half as one block, in the 0.3 s the row stays empty), then floats down
        // beside the well onto the water behind it as a lantern, and drifts to its place on the lake.
        int rowK = -1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (!rows[y]) continue;
            rowK++;
            struct Run { int x0, x1, type; };
            std::vector<Run> runs;
            int x = 0;
            while (x < Game::W) {
                const int id = ids_[y][x], type = typeAt(x, y);
                int x1 = x + 1;
                while (x1 < Game::W && (id ? ids_[y][x1] == id : (!ids_[y][x1] && typeAt(x1, y) == type))) x1++;
                runs.push_back({x, x1 - 1, type});
                x = x1;
            }
            // each side slides as one block: its innermost edge passes the frame
            float edgeL = -99.f, edgeR = 99.f;
            for (const Run& r : runs) {
                const float c = layout::cellPos(0.5f * (r.x0 + r.x1), (float)y).x;
                const float e0 = layout::cellPos((float)r.x0, (float)y).x - 0.5f, e1 = layout::cellPos((float)r.x1, (float)y).x + 0.5f;
                if (c < 0.f) edgeL = std::max(edgeL, e1);
                else edgeR = std::min(edgeR, e0);
            }
            int nRight = 0, iLeft = 0, iRight = 0;
            for (const Run& r : runs)
                if (layout::cellPos(0.5f * (r.x0 + r.x1), (float)y).x >= 0.f) nRight++;
            for (const Run& r : runs) {
                const vec3 p = layout::cellPos(0.5f * (r.x0 + r.x1), (float)y);
                const int side = p.x < 0.f ? -1 : 1;
                Lantern L;
                // its order on its side, nearest the frame first (several rows: the next row's after)
                L.slot = std::min(9, (side < 0 ? iLeft++ : nRight - 1 - iRight++) + 2 * rowK);
                L.type = r.type;
                L.drop = dropAt(r.x0, y);
                L.state = L_LEAVE;
                L.x = L.x0 = p.x;
                L.y = L.y0 = p.y;
                L.z = -0.5f * CELL_D;
                L.sx = L.sx0 = (float)(r.x1 - r.x0 + 1);
                L.sy = 1.f;
                L.sz = CELL_D;
                L.cap = 0.f;
                L.dur = 0.3f;
                L.lx = side < 0 ? p.x - (edgeL + 5.75f) : p.x + (5.75f - edgeR);
                L.phase = rng_.range(0.f, TAU);
                L.seed = rng_.uniform();
                if (!pickTarget(side, L.tx, L.tz)) { L.tx = side * 14.f; L.tz = -20.f; }
                lanterns_.push_back(L);
            }
        }
        {
            int nb[Game::H][Game::W] = {};
            float nf[Game::H][Game::W] = {};
            int dst = Game::H - 1;
            for (int y = Game::H - 1; y >= 0; y--) {
                if (rows[y]) continue;
                std::memcpy(nb[dst], ids_[y], sizeof(ids_[y]));
                std::memcpy(nf[dst], flare_[y], sizeof(flare_[y]));
                dst--;
            }
            std::memcpy(ids_, nb, sizeof(ids_));
            std::memcpy(flare_, nf, sizeof(flare_));
        }
        // too many on the lake: the oldest ones floating go out
        int floating = 0;
        for (const Lantern& q : lanterns_)
            if (!q.sky && q.state != L_RISE && !q.dying) floating++;
        for (Lantern& q : lanterns_) {
            if (floating <= MAX_LAKE) break;
            if (!q.sky && q.state == L_FLOAT && !q.dying) { q.dying = true; floating--; }
        }
        // a quad: a dozen lanterns go up from the lake
        if (ev.count >= 4)
            for (int i = 0; i < 12; i++) spawnSky(i % 2 ? 1 : -1, i % 3 == 2);
        break;
    }
    case GameEvent::TopOut: {
        // the stack stays on the water, its candles going out from the top down
        overT_ = 0.f;
        overCells_.clear();
        auto idAt = [&](int x, int y) { return (x < 0 || y < 0 || x >= Game::W || y >= Game::H) ? -1 : ids_[y][x]; };
        auto inEv = [&](int x, int y) {
            for (auto& c : ev.cells)
                if (c.x == x && c.y == y) return true;
            return false;
        };
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            const int id = ids_[c.y][c.x];
            int m = 0;
            const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, -1, -1, 1, 1}; // sides, then corners
            for (int i = 0; i < 8; i++) {
                const int nx = c.x + dx[i], ny = c.y + dy[i];
                if (id && idAt(nx, ny) == id && inEv(nx, ny)) m |= 1 << i;
            }
            float sx = 0.f, sy = 0.f;
            int n = 0;
            for (auto& o : ev.cells)
                if (id && o.y >= 0 && o.y < Game::H && o.x >= 0 && o.x < Game::W && ids_[o.y][o.x] == id) {
                    const vec3 q = layout::cellPos((float)o.x, (float)o.y);
                    sx += q.x; sy += q.y; n++;
                }
            OverCell oc;
            oc.x = p.x; oc.y = p.y; oc.row = c.y; oc.type = std::clamp(c.type, 0, 6); oc.mask = m;
            oc.cx = n ? sx / n : p.x; oc.cy = n ? sy / n : p.y; oc.r = 0.75f + 0.18f * std::max(n, 1);
            oc.seed = (float)(id % 97);
            oc.drop = dropAt(c.x, c.y);
            overCells_.push_back(oc);
        }
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// Geometry
// =====================================================================================================

void LanternsWorld::buildBoard(const Game& g) {
    stack_.clear();
    ghost_.clear();
    frame_.clear();
    glass_.clear();
    const float light = light_;
    auto maskOf = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, -1, -1, 1, 1}; // sides, then corners
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };
    // a cell: a box one cell deep behind the board's plane
    auto push = [&](std::vector<BoxInst>& v, float x, float y, float s, int mask, const vec3& c, float alpha, int kind,
                    float l, float seed, float cx, float cy, float r, float turn = 0.f) { // (turn: dropturn.hpp)
        if (alpha <= 0.003f) return;
        // the candle stands in the middle of a cell, or between two (the piece's plain middle fell on the edge of an L's hollow)
        const auto seat = [s](float c, float at) {
            const float f = (c - at) / s, n = std::round(f);
            return std::fabs(f - n) < 0.45f ? at + n * s : c;
        };
        cx = seat(cx, x);
        cy = seat(cy, y);
        v.push_back({{x, y, -0.5f * CELL_D * s, (float)mask}, {s, s, CELL_D * s, (float)kind}, {c.x, c.y, c.z, alpha}, {l, turn, seed, 0.f},
                     {cx, cy, -0.5f * CELL_D * s, r}});
    };
    // a rod of a frame of light (center, size), brighter toward its middle by `mid`
    auto rod = [&](std::vector<BoxInst>& v, float x, float y, float w, float h, const vec3& c, float mid) {
        v.push_back({{x, y, -0.5f * CELL_D, 0.f}, {w, h, 0.08f, 3.f}, {c.x, c.y, c.z, 1.f}, {1.f, mid, x + y, 0.f}, {0, 0, 0, 1}});
    };
    // the well's frame of light: its two uprights standing in the water and the lintel over them; the glass behind
    // the cells, the fine grid of the cells' lines etched in it
    {
        const vec3 rim = lin(0xc8e6ff);
        const float top = 0.5f * layout::BOARD_H + 0.06f, x = 0.5f * layout::BOARD_W + 0.06f;
        for (int side = -1; side <= 1; side += 2) rod(frame_, side * x, 0.5f * (WATER + top), 0.08f, top - WATER, rim, 0.f);
        rod(frame_, 0.f, top, 2.f * x + 0.08f, 0.08f, rim, 0.f);
        glass_.push_back({{0.f, 0.f, -CELL_D - 0.02f, 0.f}, {layout::BOARD_W, layout::BOARD_H, 0.01f, 4.f}, {rim.x, rim.y, rim.z, 1.f},
                          {1.f, 0.f, 0.f, 0.f}, {0, 0, 0, 1}});
    }
    // the candles' centers of the stack's pieces
    struct Ctr { int id; float sx, sy; int n; };
    std::vector<Ctr> ctr;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const int id = ids_[y][x];
            if (!id || g.cell(x, y).type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            bool found = false;
            for (Ctr& c : ctr)
                if (c.id == id) { c.sx += p.x; c.sy += p.y; c.n++; found = true; break; }
            if (!found) ctr.push_back({id, p.x, p.y, 1});
        }
    // the candles going out at game over, from the top down
    auto litOf = [&](int y) {
        if (overT_ < 0.f) return 1.f;
        const float t0 = 0.6f + 0.11f * (y - Game::HIDDEN);
        return 1.f - smoothstepf(t0, t0 + 0.5f, overT_);
    };
    // The stack at game over, its candles going out.
    if (overT_ >= 0.f)
        for (OverCell& o : overCells_) {
            o.drop = thrownAt(o.drop);
            push(stack_, o.x, o.y, 1.f, o.mask, paper(o.type, o.drop), 1.f, 0, light * litOf(o.row) * layout::shownLit(o.y), o.seed, o.cx, o.cy, o.r);
        }
    // The ghost.
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            auto inGhost = [&](int x, int y) {
                for (auto& c : gc)
                    if (c[0] == x && c[1] == y) return true;
                return false;
            };
            for (auto& c : gc) {
                if (c[1] < 0) continue;
                const vec3 w = layout::cellPos((float)c[0], (float)c[1]);
                push(ghost_, w.x, w.y, 1.f, maskOf(c[0], c[1], inGhost), paper(p.type, dropLoose()), 0.8f, 1, 1.f, 0.f, w.x, w.y, 1.f);
            }
        }
    }
    // The stack.
    if (!(overT_ >= 0.f && !overCells_.empty()))
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) {
                const Cell& c = g.cell(x, y);
                if (c.type < 0) continue;
                const float off = g.rowOffset(y);
                auto same = [&](int nx, int ny) {
                    if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) return false;
                    if (std::fabs(g.rowOffset(ny) - off) > 0.02f) return false;
                    if (g.cell(nx, ny).type != c.type) return false; // (stale ids never merge two papers)
                    if (ids_[y][x] && ids_[ny][nx]) return ids_[ny][nx] == ids_[y][x];
                    return g.cell(nx, ny).type == c.type;
                };
                const vec3 p = layout::cellPos((float)x, y - off);
                float cx = p.x, cy = p.y, r = 0.9f;
                for (const Ctr& q : ctr)
                    if (q.id == ids_[y][x]) { cx = q.sx / q.n; cy = q.sy / q.n; r = 0.75f + 0.18f * q.n; break; }
                const float l = light * (1.f + flare_[y][x]) * litOf(y) * layout::shownLit(p.y); // (over the well's top: its flame low)
                float k = dropAt(x, y);
                const float turn = dropturn::of(dropBlocks_, c.type, k);
                push(stack_, p.x, p.y, 1.f, maskOf(x, y, same), paper(c.type, k), 1.f, 0, l, (float)(ids_[y][x] % 97), cx, cy, r, turn);
            }
    // The falling piece.
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        float cx = 0.f, cy = 0.f;
        for (auto& c : cells) {
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            cx += w.x * 0.25f;
            cy += w.y * 0.25f;
        }
        // (its paper's fibers and its flame: those it keeps once locked, under the id it will take)
        float k = dropLoose();
        const float turn = dropturn::of(dropBlocks_, p.type, k);
        for (int i = 0; i < 4; i++) {
            const int* c = cells[i];
            if (c[1] < 0) continue;
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            push(stack_, w.x, w.y, 1.f, maskOf(c[0], c[1], inPiece), paper(p.type, k), 1.f, 0, light * 1.05f, (float)(nextId_ % 97), cx, cy, 1.5f, turn);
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
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        float k = dropLoose();
        const float turn = dropturn::of(dropBlocks_, type, k);
        float mx = 0.f, my = 0.f; // (its middle)
        for (int i = 0; i < 4; i++) {
            mx += center.x + (cells[i][0] - (minx + maxx) * 0.5f) * sc;
            my += center.y - (cells[i][1] - (miny + maxy) * 0.5f) * sc;
        }
        for (int i = 0; i < 4; i++) {
            const int* c = cells[i];
            const float px = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, py = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            push(stack_, px, py, sc, maskOf(c[0], c[1], inPiece), paper(type, k), 1.f, 0, light * alpha, 3.f, mx * 0.25f, my * 0.25f,
                 1.4f * sc, turn);
            // a preview is a thin panel (seen off axis in the margins, a deep box would show a slab of its side)
            BoxInst& b = stack_.back();
            b.b[2] = 0.3f * sc;
            b.a[2] = b.e[2] = -0.15f * sc;
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

// =====================================================================================================
// Text and the HUD
// =====================================================================================================

void LanternsWorld::flushShapes() {
    if (shapes_.empty()) return;
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, shapes_.size() * sizeof(float), shapes_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(shapes_.size() / 6));
    shapes_.clear();
}

// The HUD's inks (sRGB): warm paper light over the night on a dark halo (dark ink if the night ever got pale behind
// it).
void LanternsWorld::hudInks(vec3& ink, vec3& halo, vec3& accent) const {
    // the backdrop behind the HUD columns: the sky between the horizon and the top, as the shader draws it
    const vec3 bg = mixDisplay(skyHor(), skyTop(), 0.45f) + lin(VARIANTS[variant_].dropGlow) * (0.25f * dev_) * 0.15f;
    const bool pale = ugl::luma(bg) > 0.3f;
    ink = ugl::toSrgb(pale ? lin(0x1d1a22) : lin(0xf3e6c8));
    halo = ugl::toSrgb(pale ? lin(0xf3e6c8) : lin(0x05060b));
    accent = ugl::toSrgb(pale ? lin(0x7a3a10) : lin(VARIANTS[variant_].accent));
}

// The panels (the lettering: hudLine).
void LanternsWorld::drawHud(const std::vector<HudRect>& panels) {
    vec3 ink, halo, accent;
    hudInks(ink, halo, accent);
    if (!panels.empty() && !bare_) {
        for (const HudRect& r : panels) {
            const vec3 c = r.custom ? r.color : r.accent ? accent : halo;
            const float x0 = r.x, y0 = r.y, x1 = r.x + r.w, y1 = r.y + r.h, a = std::min(1.f, r.alpha);
            const float q[6][6] = {{x0, y0, c.x, c.y, c.z, a}, {x1, y0, c.x, c.y, c.z, a}, {x1, y1, c.x, c.y, c.z, a},
                                   {x0, y0, c.x, c.y, c.z, a}, {x1, y1, c.x, c.y, c.z, a}, {x0, y1, c.x, c.y, c.z, a}};
            for (auto& v : q) shapes_.insert(shapes_.end(), v, v + 6);
        }
        flushShapes();
    }
}

// The lettering, by the host (text.hpp): Josefin Sans for the labels and numbers, Cormorant Garamond Italic for the
// song, the section and the celebrations; warm paper light over the night on a dark halo (dark ink if the night
// ever got pale behind it).
void LanternsWorld::hudLine(const HudText& h, text::Line& out) {
    const float s = height_ / 1080.f;
    vec3 ink, halo, accent;
    hudInks(ink, halo, accent);
    text::Font* reg = text::font(FONT_REG);
    text::Font* it = text::font(FONT_IT);
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a run: its size and letter spacing in pixels, moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_WORLD: put(reg, text::upper(h.text), base * 0.74f, base * 0.2f, ink, 0.3f + h.alpha * 1.5f, base * 0.1f); break;
    case HUD_SECTION: put(it, h.text, base * 1.05f, base * 0.04f, accent, 0.25f + h.alpha * 1.7f, -base * 0.1f); break;
    case HUD_TITLE: put(it, h.text, base * 1.12f, 0.f, ink, h.alpha * 1.3f, -base * 0.12f); break;
    case HUD_INFO: put(reg, h.text, base * 0.7f, base * 0.08f, ink, saturate(alpha * 1.2f) * 0.7f); break;
    case HUD_LABEL: put(reg, text::upper(h.text), base * 0.66f, base * 0.26f, ink, saturate(alpha * 1.2f) * 0.7f, base * 0.06f); break;
    case HUD_VALUE: put(reg, h.text, base * 0.98f, base * 0.04f, ink, alpha); break;
    case HUD_NOTICE: put(it, h.text, base * 1.05f, base * 0.02f, accent, alpha, -base * 0.08f); break;
    case HUD_KEY: put(reg, h.text, base * 0.85f, 0.f, ink, alpha); break;
    case HUD_TOAST: put(it, h.text, base * 1.2f, base * 0.08f, ink, alpha, -base * 0.15f); break;
    case HUD_TOAST_SUB: put(it, h.text, base * 0.98f, base * 0.03f, accent, alpha * 0.9f, -base * 0.05f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(it, h.text, base * 1.12f, base * 0.04f, ink, alpha, -base * 0.1f);
        else put(reg, h.text, base * 0.8f, base * 0.04f, h.accent ? accent : ink, alpha);
        break;
    default: put(reg, h.text, base * 0.78f, base * 0.02f, h.accent ? accent : ink, alpha); break;
    }
    out.look.halo = halo;
    out.look.haloA = 0.45f;
    out.look.haloW = 0.062f;
    out.look.haloSmooth = true;
    out.alpha = 1.f - smoothstepf(0.4f, 0.9f, bridge_.amount);
}


// =====================================================================================================
// Frame
// =====================================================================================================

// How strongly the stack shows in the water under the well (its color and coverage in the mirrored render).
constexpr float STACK_REFLECTION = 0.45f;

void LanternsWorld::drawBoxes(const std::vector<BoxInst>& v, const mat4& vp, bool mirror, float stackA) {
    if (v.empty()) return;
    glUseProgram(progBox_);
    dropturn::from(progBox_, dropBlocks_, [&](int i, float k) { return paper(i, k); });
    setMat(progBox_, "uVP", vp);
    set1f(progBox_, "uDrop", dropLoose());
    set1f(progBox_, "uMirror", mirror ? 1.f : 0.f);
    set1f(progBox_, "uWater", WATER);
    set1f(progBox_, "uStackA", stackA);
    set1f(progBox_, "uSeed", (float)(seed_ % 1000) * 0.137f);
    set3f(progBox_, "uFlame", lin(0xfff1c8));
    set3f(progBox_, "uWood", lin(VARIANTS[variant_].wood) * 0.35f);
    set1f(progBox_, "uTime", worldTime_);
    glBindVertexArray(boxVao_);
    glBindBuffer(GL_ARRAY_BUFFER, boxVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(BoxInst), v.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 36, (GLsizei)v.size());
}

void LanternsWorld::drawSprites(const mat4& vp, bool mirror) {
    if (sprites_.empty()) return;
    glUseProgram(progSprite_);
    setMat(progSprite_, "uVP", vp);
    set1f(progSprite_, "uMirror", mirror ? 1.f : 0.f);
    set1f(progSprite_, "uWater", WATER);
    set3f(progSprite_, "uFlame", lin(0xfff1c8));
    glBindVertexArray(spriteVao_);
    glBindBuffer(GL_ARRAY_BUFFER, spriteVbo_);
    glBufferData(GL_ARRAY_BUFFER, sprites_.size() * sizeof(SpriteInst), sprites_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)sprites_.size());
}

void LanternsWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    // a break: the lake, its lanterns and the far lights alone (no frames, glass, stack, ghost nor previews; the
    // blank board leaves the pieces' ids as they are)
    bare_ = f.bare;
    if (!bare_) syncIds(game);
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f) {
        if (!game.over()) { overT_ = -1.f; overCells_.clear(); }
        else overT_ += dt;
    }
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += dt;
    worldTime_ += wdt;

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    updateWhirl(music, wdt);
    dev_ = 0.45f * whirl_;
    pulse_ = approach(pulse_, 0.f, 2.2f, dt);
    for (auto& row : flare_)
        for (float& v : row) v = approach(v, 0.f, 2.5f, dt);

    // ---- The beat grid (every two beats): a ripple through the water from mid on.
    if (!f.paused) {
        bool tick = false;
        if (music.hasSong) {
            const double hb = std::floor(music.beat / 2.0 + 1e-4);
            if (lastHalf_ < 0.0 || hb < lastHalf_ - 8.0) lastHalf_ = hb;
            if (hb > lastHalf_) { lastHalf_ = hb; tick = true; }
        } else {
            beatClock_ += wdt;
            if (beatClock_ > 1.f) { beatClock_ = 0.f; tick = true; }
        }
        if (tick && overT_ < 0.f) {
            if (lv_ > 0.6f) pulse_ = std::max(pulse_, 0.6f + 0.4f * wp);
        }
    }
    // ---- The kicks of a peak: candles flicker here and there (lanterns on the lake, one piece of the stack).
    const float kick = std::max(music.kick, kickIn_);
    kickIn_ = approach(kickIn_, 0.f, 6.f, dt);
    if (!f.paused && overT_ < 0.f && wp > 0.5f && kick > 0.45f && kickPrev_ <= 0.3f) {
        for (Lantern& L : lanterns_)
            if (rng_.chance(0.2f)) L.flick = std::max(L.flick, 0.6f * kick);
        int n = 0, pick = -1;
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++)
                if (ids_[y][x] && rng_.irange(0, n++) == 0) pick = ids_[y][x];
        if (pick >= 0)
            for (int y = 0; y < Game::H; y++)
                for (int x = 0; x < Game::W; x++)
                    if (ids_[y][x] == pick) flare_[y][x] = std::max(flare_[y][x], 0.22f * kick);
    }
    kickPrev_ = kick;
    // ---- The setup: a few lanterns released far across the lake as the night comes out of the dark; the teardown:
    // the lake's lanterns lifted away into the sky.
    if (f.setup < 0.6f && f.setup > 0.05f) {
        setupClock_ += dt;
        if (setupClock_ > 0.45f) {
            setupClock_ = 0.f;
            spawnSky(rng_.chance(0.5f) ? 1 : -1, true);
        }
    }
    if (f.teardown > 0.02f && !liftedAway_) { liftAll(1.2f); liftedAway_ = true; }
    else if (f.teardown <= 0.f) liftedAway_ = false;

    ripple_ = (0.1f + 0.5f * wm + 0.4f * wp + 0.5f * pulse_ * (0.3f + 0.7f * wm)) * (1.f - 0.85f * slow_);
    light_ = (0.92f + 0.05f * wm + 0.05f * wp) * (1.f - 0.1f * slow_);
    updateLanterns(dt, wdt);
    if (bare_) {
        stack_.clear();
        ghost_.clear();
        frame_.clear();
        glass_.clear();
    } else buildBoard(game);
    buildLamps();

    const VariantDef& V = VARIANTS[variant_];
    const float seedU = (float)(seed_ % 1000) * 0.137f;
    const vec3 glowCol = lin(V.dropGlow) * (0.012f + 0.02f * wp + 0.09f * dev_);
    glDisable(GL_CULL_FACE);

    // ---- The scene mirrored under the water (the stack, the well's frame, the lanterns, the lights).
    reflT_.bind();
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    drawBoxes(frame_, mirrorVp_, true, 1.f);
    drawBoxes(stack_, mirrorVp_, true, STACK_REFLECTION); // the stack mirrored faintly under the well
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawBoxes(lamps_, mirrorVp_, true, 1.f);
    glDepthMask(GL_FALSE);
    drawSprites(mirrorVp_, true);
    glDepthMask(GL_TRUE);

    // ---- The night: the sky and the lake.
    sceneT_.bind();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glUseProgram(progEnv_);
    set4f(progEnv_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set3f(progEnv_, "uEye", eye_);
    set1f(progEnv_, "uFocal", focal_);
    set1f(progEnv_, "uAspect", (float)width_ / height_);
    set1f(progEnv_, "uShift", shift_);
    set1f(progEnv_, "uSeed", seedU);
    set1f(progEnv_, "uWater", WATER);
    set1f(progEnv_, "uTime", worldTime_);
    set1f(progEnv_, "uRipple", ripple_);
    set1f(progEnv_, "uStars", (1.f - 0.5f * wp - 0.4f * dev_) * (1.f - 0.6f * slow_));
    set1f(progEnv_, "uStarsOn", std::min(smoothstepf(0.f, 0.6f, f.setup), 1.f - smoothstepf(0.2f, 0.95f, f.teardown)));
    set1f(progEnv_, "uMoon", smoothstepf(0.f, 1.f, slow_));
    set1f(progEnv_, "uPxAng", 2.f / (focal_ * height_));
    set3f(progEnv_, "uSkyTop", skyTop());
    set3f(progEnv_, "uSkyHor", skyHor());
    set3f(progEnv_, "uLake", lin(V.lake));
    set3f(progEnv_, "uShore", lin(V.shore));
    set3f(progEnv_, "uGlow", glowCol);
    if (bare_) {
        // no HUD columns to keep the stars from
        set4f(progEnv_, "uColL", 999.f, 999.f, 999.f, 999.f);
        set4f(progEnv_, "uColR", 999.f, 999.f, 999.f, 999.f);
    } else {
        set4f(progEnv_, "uColL", layout::LEFT_COLUMN[0], -9.4f, layout::LEFT_COLUMN[2], layout::LEFT_COLUMN[3]);
        set4f(progEnv_, "uColR", layout::RIGHT_COLUMN[0], layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[3]);
    }
    set4f(progEnv_, "uCorner", -23.f, 8.3f, -12.f, 13.f);
    set1f(progEnv_, "uGlitter", V.glitter * (1.f - 0.5f * slow_));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, reflT_.tex);
    set1i(progEnv_, "uRefl", 0);
    for (int i = 0; i < 4; i++)
        set4f(progEnv_, ("uRings[" + std::to_string(i) + "]").c_str(), rings_[i].x, rings_[i].z, rings_[i].r, rings_[i].amp);
    ugl::drawFullscreen();

    // ---- The frames, the stack (opaque, the stack's mask in alpha), the lanterns, the lights, the well's glass (behind
    // the cells), the ghost.
    glEnable(GL_DEPTH_TEST);
    drawBoxes(frame_, vp_, false, 0.f);
    drawBoxes(stack_, vp_, false, 1.f);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    drawBoxes(lamps_, vp_, false, 0.f);
    glDepthMask(GL_FALSE);
    drawSprites(vp_, false);
    drawBoxes(glass_, vp_, false, 0.f);
    drawBoxes(ghost_, vp_, false, 0.f);
    glDepthMask(GL_TRUE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);

    // ---- The glow of the lights.
    bloomA_.bind();
    glUseProgram(progBright_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progBright_, "uScene", 0);
    set2f(progBright_, "uTexel", 1.f / width_, 1.f / height_);
    ugl::drawFullscreen();
    glUseProgram(progBlur_);
    set1i(progBlur_, "uTex", 0);
    for (int pass = 0; pass < 2; pass++) {
        bloomB_.bind();
        glBindTexture(GL_TEXTURE_2D, bloomA_.tex);
        set2f(progBlur_, "uDir", (1.f + pass) / bloomA_.w, 0.f);
        ugl::drawFullscreen();
        bloomA_.bind();
        glBindTexture(GL_TEXTURE_2D, bloomB_.tex);
        set2f(progBlur_, "uDir", 0.f, (1.f + pass) / bloomA_.h);
        ugl::drawFullscreen();
    }

    // ---- The frame.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progFinal_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progFinal_, "uScene", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomA_.tex);
    set1i(progFinal_, "uBloom", 1);
    glActiveTexture(GL_TEXTURE0);
    set1f(progFinal_, "uBloomK", (0.45f + 0.08f * wp + 0.3f * slow_) * (1.f - saturate(bridge_.amount)));
    set1f(progFinal_, "uSlow", slow_ * 0.9f);
    set1f(progFinal_, "uHorizonV", (EYE_Y - (viewC_.y - viewH_.y)) / (2.f * viewH_.y));
    set3f(progFinal_, "uMist", lin(0x6a7a96) * 0.09f);
    set1f(progFinal_, "uDim", dimT_);
    set1f(progFinal_, "uFade", saturate(f.fade));
    set1f(progFinal_, "uBridge", smoothstepf(0.f, 1.f, saturate(bridge_.amount)));
    set3f(progFinal_, "uBridgeCol", bridge_.color);
    set3f(progFinal_, "uBridgeInk", bridge_.ink);
    ugl::drawFullscreen();

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawHud(f.panels);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_lanterns() {
    static const WorldEntry e{
        "LANTERNS", "paper lanterns on a night lake: the pieces lit from inside, each clear releasing its lanterns onto the water",
        [] { return std::unique_ptr<World>(new LanternsWorld()); },
        // Gentle and emotional songs suit the lake best; it fits most songs.
        [](const SongLook& l) { return 0.8f + 0.2f * (1.f - l.brightness) + 0.15f * (1.f - l.dynamics); },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}

