// ABYSS: the deep sea, lit only by living things.
//
// One world: near-black water with a soft light falling into it from one side, marine snow at every distance, a seabed
// going up into the dark with a few quiet lights, and one or two animals at a time passing far off, slow (creatures.hpp:
// all of that is in 3D). The pieces are translucent gelatinous blocks lit from within (a bright membrane, a pattern of
// their own). Each variant has its own water, its own animals and its own ground.
//
// The song sets how much light there is, never how many things: calm is deep silence (one of them, barely lit, god rays
// far above), a verse brings the second one, a chorus lights them, the colonies and the water. A lock makes the jelly
// quiver; a hard drop also stirs a few motes from under it; a cleared row's jelly breaks into bubbles that gather, rise
// a little and go; a quad makes the plankton bloom all through the water at once. In the drop a giant comes up out of the
// dark, all but unlit, and lights up on the hit (creatures.hpp). Slow motion puts every light out but the pieces' (long
// slow glows) and an anglerfish's lure; game over sinks the stack into the dark, its lights going out one by one. It
// leaves and enters by the water closing over it. Before a song the scene sinks in from the surface (its light overhead
// fading, the snow streaming up), then the living lights come on; after it they go out and the water closes to black.
//
// Layout contract: a flat orthographic view at the reference camera's scale on the board plane, so the well, the
// previews and the HUD anchors sit exactly where the layout puts them.
#include "worlds/abyss/abyss.hpp"

#include "layout.hpp"
#include "ugl.hpp"
#include "worlds/abyss/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

// Cantarell Light (the HUD's humanist sans, converted from its CFF outlines to TrueType ones for stb_truetype) and EB Garamond 12 Italic (the world's name, sections, toasts), SIL
// Open Font License, see OFL-*.txt beside this file.
const unsigned char FONT_SANS[] = {
#include "worlds/abyss/Cantarell-Light.ttf.inc"
};
const unsigned char FONT_SERIF[] = {
#include "worlds/abyss/EBGaramond12-Italic.ttf.inc"
};

namespace shaders = abyss_shaders;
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

constexpr float BUBBLE_LIFE = 1.5f; // seconds (a cleared row's)
constexpr float WELL_X = 5.1f, WELL_BOT = -10.1f, WELL_TOP = 10.1f;

vec2 v2(float x, float y) { return vec2{x, y}; }
vec2 operator+(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
vec2 operator-(vec2 a, vec2 b) { return {a.x - b.x, a.y - b.y}; }
vec2 operator*(vec2 a, float k) { return {a.x * k, a.y * k}; }
vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// The variants: each a palette (sRGB here, linear once loaded) and a place of its own. The colors: the deep (bottom), the
// water where the light falls, the far surface's light (god rays), the two living glows, the marine snow, the seven jelly
// hues (I O T S Z J L); then where the light falls from (board x), who passes, the ground.
struct VariantDef {
    const char* name;
    unsigned deep, water, surf, glow, glow2, snow;
    unsigned piece[7];
    float from;
    AbyssCreatures::Scene scene;
};
enum { PLUMES = 1, ANEMONES, SPONGES, CHIMNEYS };
using C = AbyssCreatures;
const VariantDef VARIANTS[] = {
    {"CYAN LANTERN", 0x010609, 0x07414f, 0x7fe8ff, 0x2ff0ff, 0x2f8bff, 0xb8f0ff,
     {0x45f3ff, 0xf2f26a, 0xa57dff, 0x3dffa0, 0xff5fae, 0x3d7dff, 0xffa84a},
     -15.f, {C::WHALE, C::MEDUSA, -13.f, 1.f, 11.f, 5.f, ANEMONES, 6}},
    {"VIOLET VEIL", 0x050210, 0x30125c, 0xb59bff, 0xc65cff, 0xff4fb8, 0xe0ccff,
     {0x5fe2ff, 0xffd257, 0xc053ff, 0x5dffb0, 0xff4590, 0x636dff, 0xff8a4a},
     14.f, {C::SQUID, C::PARASOL, -13.5f, -1.f, 13.f, 4.f, PLUMES, 6}},
    {"EMERALD TRENCH", 0x010805, 0x064a34, 0x9cffd8, 0x3dff9e, 0xb4ff4a, 0xc8ffe6,
     {0x3ff0f0, 0xf4f45a, 0xb07dff, 0x45ff70, 0xff6a92, 0x479cff, 0xffb23d},
     0.f, {C::OARFISH, C::SQUID, -16.f, 0.f, 26.f, 7.f, SPONGES, 7}},
    {"EMBER VENT", 0x070204, 0x3a0e12, 0xffa884, 0xff5a2e, 0xffb43a, 0xffd8c0,
     {0x5fe8ff, 0xffdc40, 0xdf5cff, 0x93f552, 0xff3535, 0x8a7bff, 0xff8a24},
     17.f, {C::PARASOL, C::SQUID, -13.f, -1.f, 6.f, 5.f, CHIMNEYS, 6}},
    {"ICE LIGHT", 0x02070f, 0x164f7e, 0xe6f6ff, 0xa6ecff, 0x5fa8ff, 0xffffff,
     {0x74ecff, 0xffee8c, 0xb99cff, 0x7dffc2, 0xff8ab2, 0x6c9aff, 0xffbc7a},
     -9.f, {C::SQUID, C::WHALE, -12.f, 1.f, 5.f, 2.6f, SPONGES, 6}},
    {"ULTRAMARINE", 0x01030f, 0x0c2290, 0x6f8cff, 0x47ff9c, 0x5c86ff, 0xb5c4ff,
     {0x48e8ff, 0xe6f552, 0xa56bff, 0x40ff8a, 0xff5488, 0x4a6cff, 0xffa63d},
     10.f, {C::OARFISH, C::MEDUSA, -11.5f, 1.f, 1.5f, 2.f, PLUMES, 4}},
    {"CORAL GHOST", 0x02050d, 0x0b2f4e, 0x9cd4ff, 0xff6a86, 0xffb45c, 0xffe0e0,
     {0x5ee8ff, 0xffdc62, 0xc082ff, 0x6cfab4, 0xff4d6c, 0x7285ff, 0xff9a4c},
     -17.f, {C::PARASOL, C::OARFISH, -13.f, 1.f, 16.f, 5.f, ANEMONES, 8}},
    {"MOON JELLY", 0x03040f, 0x1c2660, 0xd0d6ff, 0xffd49a, 0xb494ff, 0xeeeaff,
     {0x7ce4ff, 0xffe080, 0xb98eff, 0x80f0b4, 0xff84b0, 0x7e92ff, 0xffb070},
     4.f, {C::MEDUSA, C::MEDUSA, -13.f, -1.f, 9.f, 3.5f, SPONGES, 5}},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

AbyssWorld::Palette paletteOf(int v) {
    const VariantDef& d = VARIANTS[((v % VARIANT_COUNT) + VARIANT_COUNT) % VARIANT_COUNT];
    auto L = [](unsigned c) { return ugl::toLinear(hex(c)); };
    AbyssWorld::Palette p;
    p.deep = L(d.deep); p.water = L(d.water); p.surf = L(d.surf); p.glow = L(d.glow); p.glow2 = L(d.glow2);
    p.snow = L(d.snow);
    for (int i = 0; i < 7; i++) p.piece[i] = L(d.piece[i]);
    return p;
}

void lerpPalette(AbyssWorld::Palette& a, const AbyssWorld::Palette& b, float k) {
    vec3* pa[] = {&a.deep, &a.water, &a.surf, &a.glow, &a.glow2, &a.snow};
    const vec3* pb[] = {&b.deep, &b.water, &b.surf, &b.glow, &b.glow2, &b.snow};
    for (int i = 0; i < 6; i++) *pa[i] = lerp(*pa[i], *pb[i], k);
    for (int i = 0; i < 7; i++) a.piece[i] = lerp(a.piece[i], b.piece[i], k);
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool AbyssWorld::init(int width, int height) {
    progWorld_ = compile(ugl::FULLSCREEN_VS, shaders::WORLD_FS, "abyss world");
    progTile_ = compile(shaders::TILE_VS, shaders::TILE_FS, "abyss tile");
    progSprite_ = compile(shaders::SPRITE_VS, shaders::SPRITE_FS, "abyss sprite");
    progShape_ = compile(shaders::SHAPE_VS, shaders::SHAPE_FS, "abyss shape");
    progDown_ = compile(ugl::FULLSCREEN_VS, shaders::DOWN_FS, "abyss down");
    progUp_ = compile(ugl::FULLSCREEN_VS, shaders::UP_FS, "abyss up");
    progPost_ = compile(ugl::FULLSCREEN_VS, shaders::POST_FS, "abyss post");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);

    auto instanced = [&](GLuint& vao, GLuint& vbo, int vec4s, size_t stride) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < vec4s; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)stride, (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(tileVao_, tileVbo_, 4, sizeof(Tile));
    instanced(spriteVao_, spriteVbo_, 3, sizeof(Sprite));

    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    pal_ = paletteOf(0);
    creatures_.init();
    creatures_.setScene(VARIANTS[0].scene, 1);
    resize(width, height);


    return glGetError() == GL_NO_ERROR;
}

void AbyssWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = v2(hw, hh);
    viewC_ = v2(cam.target.x, cam.target.y);
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    px_ = 2.f * hh / height_;
    creatures_.resize(width_, height_, viewC_, viewH_, cam.dist, cam.fovDeg);
    createTargets();
}

void AbyssWorld::destroyTargets() {
    if (sceneFbo_) { glDeleteFramebuffers(1, &sceneFbo_); glDeleteTextures(1, &sceneTex_); }
    for (int i = 0; i < BLOOM_MIPS; i++)
        if (bloomFbo_[i]) { glDeleteFramebuffers(1, &bloomFbo_[i]); glDeleteTextures(1, &bloomTex_[i]); }
    sceneFbo_ = sceneTex_ = 0;
    for (int i = 0; i < BLOOM_MIPS; i++) bloomFbo_[i] = bloomTex_[i] = 0;
}

void AbyssWorld::createTargets() {
    destroyTargets();
    auto makeTex = [](GLuint& fbo, GLuint& tex, int w, int h) {
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    };
    makeTex(sceneFbo_, sceneTex_, width_, height_);
    int w = width_, h = height_;
    for (int i = 0; i < BLOOM_MIPS; i++) {
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
        bloomW_[i] = w;
        bloomH_[i] = h;
        makeTex(bloomFbo_[i], bloomTex_[i], w, h);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

AbyssWorld::~AbyssWorld() {
    destroyTargets();
    creatures_.destroy();
    for (GLuint p : {progWorld_, progTile_, progSprite_, progShape_, progDown_, progUp_, progPost_})
        glDeleteProgram(p);
    for (GLuint v : {tileVao_, spriteVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, tileVbo_, spriteVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level, bonus
// =====================================================================================================

// The variant from the song: the key's hue picks the palette's family; dark minor songs go to the deepest
// palettes, bright major ones to the pale lights.
int AbyssWorld::pickVariant(const SongLook& t) const {
    float h = std::fmod(t.hue / TAU, 1.f);
    if (h < 0) h += 1.f;
    const bool dark = t.hasSong && t.minor && t.brightness < 0.45f;
    const bool pale = t.hasSong && !t.minor && t.brightness > 0.6f;
    int v;
    if (dark) v = (h < 0.12f || h > 0.9f) ? 3 : (h < 0.45f ? 2 : (h < 0.7f ? 5 : 1));
    else if (pale) v = (h < 0.3f) ? 6 : (h < 0.62f ? 4 : 7);
    else if (h < 0.07f) v = 3;
    else if (h < 0.16f) v = 6;
    else if (h < 0.26f) v = 7;
    else if (h < 0.42f) v = 2;
    else if (h < 0.56f) v = 0;
    else if (h < 0.64f) v = 4;
    else if (h < 0.74f) v = 5;
    else if (h < 0.92f) v = 1;
    else v = 0;
    if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    return v;
}

void AbyssWorld::setSong(const SongLook& look, float seconds) {
    variant_ = look.variant >= 0 ? look.variant % VARIANT_COUNT : pickVariant(look);
    seed_ = look.seed;
    creatures_.setScene(VARIANTS[variant_].scene, look.seed);
    rng_ = Rng(look.seed ^ 0xab755ull);
    if (seconds <= 0.f) palSet_ = false; // snap on the first frame
    else flash_ = std::max(flash_, 0.6f);
}

void AbyssWorld::setLevel(int level, float, float seconds, float) {
    level = std::clamp(level, 0, 2);
    if (!hasLevel_ || seconds < 0.1f) {
        hasLevel_ = true;
        level_ = level;
        lv_ = lvFrom_ = lvTo_ = (float)level;
        lvT_ = 1.f;
        const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
        life_ = wm;
        peak_ = wp;
        rays_ = 1.f - 0.8f * wm;
        return;
    }
    const bool rising = level > level_;
    level_ = level;
    lvFrom_ = lv_;
    lvTo_ = (float)level;
    lvT_ = 0.f;
    lvDur_ = std::clamp(seconds, rising ? 0.6f : 1.5f, 5.f);
}

void AbyssWorld::setBonus(bool on) {
    if (on == slowOn_) return;
    slowOn_ = on;
    slowT_ = 0.f;
}

void AbyssWorld::levelUp() {
    flash_ = std::max(flash_, 0.8f);
}

vec2 AbyssWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints AbyssWorld::hints() const {
    const Palette p = paletteOf(variant_);
    TransitionHints h;
    h.background = lerp(p.deep, p.water, 0.35f);
    h.ink = p.glow * 0.8f;
    h.accent = p.glow2;
    h.light = false;
    h.styles = TS_INK | TS_LUMA; // an organic glowing dissolve, darks first (no rings: nothing expanding)
    return h;
}

// =====================================================================================================
// Game events
// =====================================================================================================

void AbyssWorld::onEvent(const GameEvent& ev, const Game&) {
    switch (ev.type) {
    case GameEvent::HardDrop: {
        if (ev.cells.empty()) break;
        // A hard drop (the piece where it lands): at the contact, a few motes of plankton stirred up from under it (not
        // when a piece settles otherwise: the jelly quivers alone, in the shader).
        {
            int bottom = -1;
            for (auto& q : ev.cells) bottom = std::max(bottom, q.y);
            float x0 = 1e9f, x1 = -1e9f;
            for (auto& q : ev.cells)
                if (q.y == bottom) { x0 = std::min(x0, (float)q.x); x1 = std::max(x1, (float)q.x); }
            const vec3 a = layout::cellPos(x0, (float)bottom), b = layout::cellPos(x1, (float)bottom);
            const vec3 col = pal_.piece[std::clamp(ev.cells[0].type, 0, 6)];
            const int n = 3 + (int)(x1 - x0) * 2;
            for (int i = 0; i < n; i++) {
                Spark s;
                s.x = rng_.range(a.x - 0.4f, b.x + 0.4f);
                s.y = a.y - 0.48f;
                s.vx = (s.x - (a.x + b.x) * 0.5f) * 0.9f + rng_.range(-0.2f, 0.2f);
                s.vy = rng_.range(0.05f, 0.35f);
                s.t = 0.f; s.life = rng_.range(0.4f, 0.7f); s.delay = 0.f; s.size = rng_.range(0.035f, 0.055f);
                s.col = lerp(col, vec3(1.f), 0.2f); s.twinkle = rng_.range(0.f, 10.f); s.kind = 1;
                s.type = std::clamp(ev.cells[0].type, 0, 6); s.drop = dropLoose();
                sparks_.push_back(s);
            }
        }
        break;
    }
    case GameEvent::Clear: {
        const bool quadClear = ev.count >= 4;
        for (auto& c : ev.cells) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            const int type = std::clamp(c.type, 0, 6);
            // the jelly dissolves into a stream of small air bubbles rimmed with its color, rising off the top
            const float delay = std::fabs(c.x - 4.5f) * 0.025f;
            Dying d;
            d.x = p.x; d.y = p.y; d.t = 0.f; d.delay = delay; d.out = 0.f;
            d.vx = d.vy = 0.f; d.type = type; d.mask = 0; d.sink = false; d.drop = dropAt(c.x, c.y);
            dying_.push_back(d);
            // deep down, the air bursts out of the jelly as a spray of tiny bubbles: flung outward fast, braked
            // hard by the water; touching ones merge into bigger bubbles, which rise slowly
            const int n = 9;
            for (int i = 0; i < n; i++) {
                Bubble m;
                const float a = rng_.range(0.f, TAU), sp = rng_.range(8.f, 18.f);
                m.x = p.x + rng_.range(-0.2f, 0.2f); m.y = p.y + rng_.range(-0.2f, 0.2f);
                m.vx = std::cos(a) * sp; m.vy = std::sin(a) * sp; m.t = 0.f; m.delay = delay + rng_.range(0.f, 0.04f);
                m.r = rng_.range(0.055f, 0.105f); m.seed = rng_.range(0.f, 10.f); m.type = type;
                m.buoy = 2.5f + 10.f * m.r; // its rising speed: the bigger, the faster
                m.rd = m.r;
                m.drop = d.drop;
                bubbles_.push_back(m);
            }
        }
        if (quadClear) {
            // the plankton blooms all through the water at once (no front sweeping the screen): bursts of light
            quadT_ = 0.f;
            const float bot = viewC_.y - viewH_.y;
            for (int i = 0; i < 120; i++) {
                Spark s;
                s.x = rng_.range(-viewH_.x, viewH_.x);
                s.y = rng_.range(bot, viewC_.y + viewH_.y);
                s.vx = rng_.range(-0.3f, 0.3f);
                s.vy = rng_.range(0.2f, 0.9f);
                s.t = 0.f; s.life = rng_.range(1.0f, 2.0f); s.delay = rng_.range(0.f, 0.35f); s.size = rng_.range(0.04f, 0.11f);
                s.col = lerp(pal_.glow, pal_.glow2, rng_.uniform()); s.twinkle = rng_.range(0.f, 10.f); s.kind = 0;
                sparks_.push_back(s);
            }
        }
        break;
    }
    case GameEvent::TopOut: {
        // The stack sinks into the dark, its lights going out one by one.
        auto typeAt = [&](int x, int y) {
            for (auto& o : ev.cells)
                if (o.x == x && o.y == y) return o.type;
            return -1;
        };
        for (auto& c : ev.cells) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            Dying d;
            d.x = p.x; d.y = p.y; d.t = 0.f; d.delay = 0.f;
            d.out = rng_.range(0.3f, 3.2f);
            d.vx = rng_.range(-0.15f, 0.15f);
            d.vy = 0.f;
            d.type = std::clamp(c.type, 0, 6);
            d.mask = 0;
            if (typeAt(c.x - 1, c.y) == c.type) d.mask |= 1;
            if (typeAt(c.x + 1, c.y) == c.type) d.mask |= 2;
            if (typeAt(c.x, c.y - 1) == c.type) d.mask |= 4;
            if (typeAt(c.x, c.y + 1) == c.type) d.mask |= 8;
            d.sink = true;
            d.drop = dropAt(c.x, c.y);
            dying_.push_back(d);
        }
        overT_ = 0.f;
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// Simulation
// =====================================================================================================

void AbyssWorld::simulate(float dt, float wdt) {
    worldTime_ += wdt;
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    life_ = approach(life_, wm, 0.4f, dt);
    peak_ = approach(peak_, wp, 0.5f, dt);
    rays_ = approach(rays_, 1.f - 0.8f * wm, 0.3f, dt);

    flash_ = approach(flash_, 0.f, 1.5f, dt);
    // (the light eased in, not stepping up in one frame)
    flashS_ += (flash_ - flashS_) * (1.f - std::exp(-dt * (flash_ > flashS_ ? 6.f : 20.f)));
    quadT_ += dt;

    // Effects.
    for (Spark& s : sparks_) {
        s.t += dt;
        const float t = s.t - s.delay;
        if (t < 0.f) continue;
        const float drag = s.kind == 1 ? 2.8f : 1.1f;
        s.vx *= std::exp(-drag * dt);
        s.vy *= std::exp(-drag * dt);
        if (s.kind == 0) {
            s.vy += 0.35f * dt; // buoyant: plankton drifts up
            s.vx += 0.25f * std::sin(s.t * 2.f + s.twinkle) * dt;
        }
        s.x += s.vx * dt;
        s.y += s.vy * dt;
    }
    sparks_.erase(std::remove_if(sparks_.begin(), sparks_.end(), [](const Spark& s) { return s.t > s.delay + s.life; }),
                  sparks_.end());
    if (sparks_.size() > 1800) sparks_.erase(sparks_.begin(), sparks_.begin() + (sparks_.size() - 1800));
    for (Dying& d : dying_) {
        d.t += dt * clearPace_;
        if (d.sink) {
            d.vy -= 0.55f * dt;
            d.vy *= std::exp(-0.4f * dt);
            d.y += d.vy * dt;
            d.x += d.vx * dt;
        }
    }
    dying_.erase(std::remove_if(dying_.begin(), dying_.end(), [](const Dying& d) {
        return d.sink ? d.t > 7.f : d.t > d.delay + 0.5f;
    }), dying_.end());

    // Bubbles: they rise at their own speed, zigzagging a little, and leave through the top of the screen.
    {
        const float top = viewC_.y + viewH_.y;
        for (Bubble& b : bubbles_) {
            b.t += dt;
            if (b.t < b.delay) continue;
            // the water brakes the burst quickly; then the bubble settles into its slow rise, wobbling
            const float k = 1.f - std::exp(-7.f * dt);
            b.vy += (b.buoy - b.vy) * k;
            b.vx += -b.vx * k + 1.2f * std::sin(b.t * (3.f + 4.f * (0.25f - b.r)) + b.seed) * dt;
            b.x += b.vx * dt;
            b.y += b.vy * dt;
            // what a merge left: the drawn bubble glides to its new centre and swells to its new size
            const float e = 1.f - std::exp(-9.f * dt);
            b.ox -= b.ox * e; b.oy -= b.oy * e;
            b.rd += (b.r - b.rd) * e;
        }
        // touching bubbles merge (their air adds up: the radius of the summed volume); swept along x
        std::sort(bubbles_.begin(), bubbles_.end(), [](const Bubble& a, const Bubble& b) { return a.x < b.x; });
        for (size_t i = 0; i < bubbles_.size(); i++) {
            Bubble& a = bubbles_[i];
            if (a.r <= 0.f || a.t < a.delay + 0.12f) continue;
            for (size_t j = i + 1; j < bubbles_.size() && bubbles_[j].x - a.x < 0.6f; j++) {
                Bubble& b = bubbles_[j];
                if (b.r <= 0.f || b.t < b.delay + 0.12f) continue;
                const float dx = b.x - a.x, dy = b.y - a.y, rr = (a.r + b.r) * 1.05f;
                const float d2 = dx * dx + dy * dy;
                // young bubbles near each other drift together (the spray gathers into fewer, bigger bubbles)
                if (d2 < 0.36f && d2 > rr * rr && a.t - a.delay < 2.5f && b.t - b.delay < 2.5f) {
                    const float d = std::sqrt(d2), f = 3.f * (1.f - d / 0.6f) * dt / d;
                    const float wa = b.r * b.r * b.r / (a.r * a.r * a.r + b.r * b.r * b.r);
                    a.vx += dx * f * wa; a.vy += dy * f * wa;
                    b.vx -= dx * f * (1.f - wa); b.vy -= dy * f * (1.f - wa);
                }
                if (d2 > rr * rr || a.r + b.r > 0.5f) continue;
                const float va = a.r * a.r * a.r, vb = b.r * b.r * b.r, v = va + vb;
                const float nx = (a.x * va + b.x * vb) / v, ny = (a.y * va + b.y * vb) / v;
                // the drawing stays where the larger of the two was drawn, then glides (no jump on the merge)
                const Bubble& big = vb > va ? b : a;
                a.ox = big.x + big.ox - nx; a.oy = big.y + big.oy - ny;
                a.rd = std::max(a.rd, b.rd);
                a.x = nx; a.y = ny;
                a.vx = (a.vx * va + b.vx * vb) / v; a.vy = (a.vy * va + b.vy * vb) / v;
                a.r = std::cbrt(v);
                a.buoy = 2.5f + 10.f * a.r;
                if (vb > va) { a.type = b.type; a.drop = b.drop; }
                b.r = 0.f;
            }
        }
        bubbles_.erase(std::remove_if(bubbles_.begin(), bubbles_.end(), [&](const Bubble& b) { return b.r <= 0.f || b.y - b.r > top || b.t - b.delay > BUBBLE_LIFE; }),
                       bubbles_.end());
        if (bubbles_.size() > 3000) bubbles_.erase(bubbles_.begin(), bubbles_.begin() + (bubbles_.size() - 3000));
    }

    // The anglerfish's lure wanders slowly beside the well while the bonus lasts.
    lureX_ = -13.8f + 1.3f * std::sin(slowT_ * 0.23f) ;
    lureY_ = -3.4f + 1.f * std::sin(slowT_ * 0.37f + 1.f);
}

// =====================================================================================================
// Geometry builders
// =====================================================================================================

void AbyssWorld::tile(float x, float y, float hw, float hh, const vec3& c, float alpha, int kind, float age, int type,
                         int mask, float scale, float light, float e2, float e3) {
    Tile t{{x, y, hw, hh}, {c.x, c.y, c.z, alpha}, {(float)kind, age, (float)type, (float)mask}, {scale, light, e2, e3}};
    tiles_.push_back(t);
}

void AbyssWorld::sprite(std::vector<Sprite>& out, int kind, vec2 a, vec2 b, float size, const vec3& c, float alpha,
                           float p0, float p1) {
    if (alpha <= 0.003f) return;
    Sprite s{{a.x, a.y, b.x, b.y}, {c.x, c.y, c.z, alpha}, {(float)kind, size, p0, p1}};
    out.push_back(s);
}

void AbyssWorld::buildBoard(const Game& g) {
    // Locked cells: same-type neighbors merge into one jelly mass (a faint seam stays at the cells' edges).
    auto sameAt = [&](int x, int y, int type, float off) {
        if (x < 0 || x >= Game::W || y < 0 || y >= Game::H) return false;
        const Cell& c = g.cell(x, y);
        return c.type == type && std::fabs(g.rowOffset(y) - off) < 0.01f;
    };
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            vec3 p = layout::cellPos((float)x, y - off);
            int mask = 0;
            if (sameAt(x - 1, y, c.type, off)) mask |= 1;
            if (sameAt(x + 1, y, c.type, off)) mask |= 2;
            if (sameAt(x, y - 1, c.type, off)) mask |= 4;
            if (sameAt(x, y + 1, c.type, off)) mask |= 8;
            const float age = c.flash > 0.f ? (1.f - c.flash) * Game::LOCK_FX_SECONDS : -1.f;
            tile(p.x, p.y, 0.5f, 0.5f, jelly(c.type, dropAt(x, y)), layout::shownLit(p.y), 0, age, c.type, mask, 1.f, 1.f);
        }
    // Cleared cells bursting; a topped-out stack sinking, its lights going out.
    for (Dying& d : dying_) {
        d.drop = thrownAt(d.drop);
        const vec3 col = jelly(d.type, d.drop);
        if (d.sink) {
            const float on = 1.f - smoothstepf(d.out - 0.05f, d.out + 0.05f, d.t);
            // a last flicker before the light goes out
            const float flick = (d.t > d.out - 0.35f && d.t < d.out) ? (std::sin(d.t * 60.f + d.x * 3.f) > 0.f ? 1.f : 0.4f) : 1.f;
            const float a = 1.f - smoothstepf(3.f, 7.f, d.t);
            tile(d.x, d.y, 0.5f, 0.5f, col, a * layout::shownLit(d.y), 0, -1.f, d.type, d.mask, 1.f, 0.08f + 0.92f * on * flick);
            continue;
        }
        const float k = smoothstepf(0.f, 0.3f, d.t - d.delay);
        tile(d.x, d.y, 0.5f, 0.5f, col, 1.f - k, 0, -1.f, d.type, 0, 1.f - 0.35f * k, 1.f);
    }
    // Air bubbles rising from the cleared rows.
    for (Bubble& b : bubbles_) {
        b.drop = thrownAt(b.drop);
        const float t = b.t - b.delay;
        if (t < 0.f) continue;
        const float form = smoothstepf(0.f, 0.08f, t) * (1.f - smoothstepf(0.45f, 1.f, t / BUBBLE_LIFE)); // (gone before they are in the way)
        const float r = b.rd * lerpf(0.4f, 1.f, form);
        tile(b.x + b.ox, b.y + b.oy, r + 0.06f, r + 0.06f, jelly(std::clamp(b.type, 0, 6), b.drop), lerpf(1.f, 0.55f, smoothstepf(0.08f, 0.2f, b.rd)) * form, 5, b.t, b.type, 0, r, b.seed);
    }
    // The falling piece and its ghost.
    if (g.hasPiece()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        const vec3 col = jelly(p.type, dropLoose());
        auto pieceMask = [&](int (&cs)[4][2], int i) {
            int m = 0;
            for (int j = 0; j < 4; j++) {
                if (j == i) continue;
                const int dx = cs[j][0] - cs[i][0], dy = cs[j][1] - cs[i][1];
                if (dx == -1 && dy == 0) m |= 1;
                if (dx == 1 && dy == 0) m |= 2;
                if (dx == 0 && dy == -1) m |= 4;
                if (dx == 0 && dy == 1) m |= 8;
            }
            return m;
        };
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            for (auto& c : gc) {
                if (c[1] < 0) continue;
                vec3 w = layout::cellPos((float)c[0], (float)c[1]);
                tile(w.x, w.y, 0.5f, 0.5f, col, 0.8f, 1, -1.f, p.type, 0);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (int i = 0; i < 4; i++) {
            // (every cell, the rows above the well too: the screen shows two of them here, and a cell left out cut
            // the piece flat on top as it came in)
            if (cells[i][1] < 0) continue;
            vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
            tile(w.x, w.y, 0.5f, 0.5f, col, 1.f, 3, -1.f, p.type, pieceMask(cells, i), 1.f, 1.2f);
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
            int m = 0;
            for (int j = 0; j < 4; j++) {
                const int ddx = cells[j][0] - cells[i][0], ddy = cells[j][1] - cells[i][1];
                if (ddx == -1 && ddy == 0) m |= 1;
                if (ddx == 1 && ddy == 0) m |= 2;
                if (ddx == 0 && ddy == -1) m |= 4;
                if (ddx == 0 && ddy == 1) m |= 8;
            }
            vec2 pos = v2(center.x + (cells[i][0] - (minx + maxx) * 0.5f) * sc, center.y - (cells[i][1] - (miny + maxy) * 0.5f) * sc);
            tile(pos.x, pos.y, 0.5f * sc, 0.5f * sc, jelly(type, dropLoose()), alpha, 3, -1.f, type, m, sc, 1.f);
        }
    };
    preview(g.holdType(), v2(layout::HOLD_CENTER.x, layout::HOLD_CENTER.y), layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), v2(c.x, c.y), layout::previewScale(i), i == 0 ? 1.f : 0.7f);
    }
}

void AbyssWorld::buildFx() {
    const float world = 1.f - saturate(bridge_.amount);
    // The well's glass: a thin line on its walls and under it.
    if (!bare_) {
        const vec3 c = lerp(pal_.glow, pal_.snow, 0.25f) * 0.30f * (1.f - 0.6f * slow_);
        const float a = 1.f - 0.5f * saturate(bridge_.amount), w = std::max(0.03f, 1.2f * px_);
        sprite(back_, 3, v2(-WELL_X, WELL_BOT), v2(-WELL_X, WELL_TOP), w, c, a);
        sprite(back_, 3, v2(WELL_X, WELL_BOT), v2(WELL_X, WELL_TOP), w, c, a);
        sprite(back_, 3, v2(-WELL_X, WELL_BOT), v2(WELL_X, WELL_BOT), w, c, a);
    }
    for (Spark& s : sparks_) {
        s.drop = thrownAt(s.drop);
        const float t = s.t - s.delay;
        if (t < 0.f || (bare_ && s.kind == 1)) continue; // (a break: no motes off the stack)
        const float k = t / s.life;
        const float a = smoothstepf(0.f, 0.08f, t) * (1.f - k) * (1.f - k) * (0.65f + 0.35f * std::sin(s.t * 7.f + s.twinkle));
        sprite(fx_, s.kind == 1 ? 4 : 0, v2(s.x, s.y), v2(0, 0), s.size, (s.type < 0 ? s.col : s.col + (jelly(s.type, s.drop) - pal_.piece[s.type]) * 0.8f) * (1.6f - 0.6f * k), a * world);
    }
}

// =====================================================================================================
// The HUD
// =====================================================================================================

// The panels under the HUD text (the text itself: hudLine, lettered by the host).
void AbyssWorld::drawPanels(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    std::vector<float> v;
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? ugl::toLinear(r.color) : r.accent ? pal_.glow * 0.35f : pal_.deep * 0.6f;
        const float a = r.accent || r.custom ? r.alpha : std::min(1.f, r.alpha * 1.2f);
        const float pts[6][2] = {{r.x, r.y}, {r.x + r.w, r.y}, {r.x + r.w, r.y + r.h}, {r.x, r.y}, {r.x + r.w, r.y + r.h}, {r.x, r.y + r.h}};
        for (auto& p : pts) v.insert(v.end(), {p[0], p[1], c.x, c.y, c.z, a});
    }
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 6));
}

// A scene color (linear) as the post shows it: the soft shoulder (none at the bridge), then the screen's gamma.
vec3 AbyssWorld::display(const vec3& linear) const {
    vec3 c = linear;
    const float over = std::max(c.x - 1.f, 0.f) + std::max(c.y - 1.f, 0.f) + std::max(c.z - 1.f, 0.f);
    c = c + vec3(over * 0.12f);
    const float K = 0.55f;
    auto tone = [&](float x) { return x < K ? x : K + (1.f - K) * (1.f - std::exp(-(x - K) / (1.f - K))); };
    const vec3 t(tone(c.x), tone(c.y), tone(c.z));
    return ugl::toSrgb(lerp(t, linear, saturate(bridge_.amount)));
}

// The HUD in ABYSS's typography, like a nature film's titles: Cantarell Light, widely spaced, for labels and
// numbers, EB Garamond Italic for the world's name, the song's section and the celebrations; each line on a
// soft dark halo, no glow. The bridge turns the inks to the bridge's.
void AbyssWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* sans = text::font(FONT_SANS);
    text::Font* serif = text::font(FONT_SERIF);
    // the sans' cap height sets every line (the italic's baseline too): the italic's own, taller, moved back down
    constexpr float CAP_SANS = 0.578f, CAP_SERIF = 0.653f;
    const float s = height_ / 1080.f, base = h.scale * 12.f;
    const float br = smoothstepf(0.3f, 0.95f, bridge_.amount);
    const vec3 pale = lerp(vec3(0.85f, 0.95f, 1.f), pal_.snow, 0.5f), glowC = pal_.glow;
    auto ink = [&](const vec3& c) { return display(lerp(c, bridge_.ink, br)); };
    float weight = 0.f, shadow = 0.6f, alpha = saturate(h.alpha);
    // a run: its size and letter spacing in pixels; a serif one sits on the sans' baseline
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c) {
        out.add(t, f, size, ink(c), track / size, alpha);
        out.dy = f == serif ? (CAP_SANS - CAP_SERIF) * size : 0.f;
    };
    switch (h.role) {
    case HUD_WORLD: {
        // "Abyss" in italic, the variant in small spaced capitals after it
        std::string name, var;
        text::splitWorld(h.text, name, var);
        const float sz = base * 1.6f, vsz = base * 0.72f;
        out.add(text::titleCase(name), serif, sz, ink(lerp(pale, glowC, 0.35f)), 0.f, saturate(0.35f + h.alpha * 1.6f));
        out.dy = -base * 0.1f + (CAP_SANS - CAP_SERIF) * sz;
        if (!var.empty()) {
            text::Span& v = out.add(var, sans, vsz, ink(glowC * 0.9f), 0.3f, saturate(0.3f + h.alpha * 1.5f));
            v.gap = (base * 0.8f) / vsz; // the gap
            v.dy = base * 0.35f + CAP_SANS * (vsz - sz); // its own baseline, lower
        }
        weight = 0.01f;
        break;
    }
    case HUD_SECTION:
        alpha = saturate(0.2f + h.alpha * 1.9f);
        put(serif, text::titleCase(h.text), base * 1.35f, base * 0.02f, lerp(glowC, pale, 0.3f));
        break;
    case HUD_TITLE:
        alpha = saturate(h.alpha * 1.2f);
        put(sans, h.text, base * 0.95f, base * 0.06f, pale);
        weight = 0.03f;
        break;
    case HUD_INFO:
        alpha = saturate(h.alpha * 1.3f);
        put(sans, h.text, base * 0.8f, base * 0.22f, lerp(pal_.glow2, pale, 0.4f) * 0.85f);
        weight = 0.03f;
        break;
    case HUD_LABEL:
        alpha = saturate(h.alpha * 1.4f);
        put(sans, h.text, base * 0.78f, base * 0.34f, glowC * 0.95f);
        weight = 0.04f;
        break;
    case HUD_VALUE:
        put(sans, h.text, base * 1.1f, base * 0.06f, pale);
        weight = 0.02f;
        break;
    case HUD_NOTICE:
        put(serif, text::titleCase(h.text), base * 1.05f, base * 0.02f, lerp(glowC, pale, 0.4f));
        out.dy += base * 0.2f;
        break;
    case HUD_KEY:
        put(sans, h.text, base * 0.95f, base * 0.05f, vec3(1.f));
        weight = 0.06f; shadow = 1.f;
        break;
    case HUD_TOAST:
        put(serif, text::titleCase(h.text), base * 1.3f, base * 0.03f, lerp(pale, glowC, 0.25f) * 1.1f);
        out.dy -= base * 0.3f; // the italic sits higher, clear of the line under it
        break;
    case HUD_TOAST_SUB:
        put(sans, h.text, base * 0.9f, base * 0.2f, pal_.glow2);
        weight = 0.03f;
        break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) {
            put(serif, text::titleCase(h.text), base * 1.3f, base * 0.02f, lerp(pale, glowC, 0.25f));
        } else {
            put(sans, h.text, base * 0.9f, base * 0.12f, h.accent ? glowC : pale);
            weight = 0.03f;
        }
        break;
    default: // hints, help, plain
        put(sans, h.text, base * 0.85f, base * 0.1f, h.accent ? glowC : pale * 0.85f);
        weight = 0.04f; shadow = 0.9f;
        break;
    }
    // (the old field: 10 px of distance at 64 px, so one unit of it is 0.31 em; its wide edge left the small
    // letters a little heavier)
    text::Look& k = out.look;
    k.weight = weight * 0.31f + 0.15f / std::max(1.f, out.spans[0].size);
    k.halo = vec3(0.f);
    k.haloA = shadow * 0.7f;
    k.haloW = 0.1f;
    k.haloSmooth = true;
    // the opacities as they were, blended in the scene's linear light (a lighter veil than over sRGB)
    for (text::Span& sp : out.spans) sp.alpha = std::pow(saturate(sp.alpha), 1.f / 2.2f);
}

// =====================================================================================================
// Frame
// =====================================================================================================

// The well and the HUD columns, where the sea quiets down behind the game (a break: nowhere, far off screen).
void AbyssWorld::setBoxes(GLuint p) const {
    if (bare_) {
        for (const char* n : {"uWell", "uColL", "uColR"}) set4f(p, n, 1e4f, 1e4f, 1e4f + 1.f, 1e4f + 1.f);
        return;
    }
    set4f(p, "uWell", -WELL_X, WELL_BOT, WELL_X, WELL_TOP + 8.f);
    set4f(p, "uColL", layout::LEFT_COLUMN[0], layout::LEFT_COLUMN[1], layout::LEFT_COLUMN[2], layout::LEFT_COLUMN[3]);
    set4f(p, "uColR", layout::RIGHT_COLUMN[0], layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[3]);
}

void AbyssWorld::drawWorld() {
    glUseProgram(progWorld_);
    // (the descent: the water's view starts higher up)
    set4f(progWorld_, "uView", viewC_.x, viewC_.y + 10.f * descent_ * descent_, viewH_.x, viewH_.y);
    set1f(progWorld_, "uSurface", descent_);
    set1f(progWorld_, "uClose", closing_);
    set1f(progWorld_, "uPx", px_);
    set1f(progWorld_, "uTime", worldTime_);
    set3f(progWorld_, "uDeep", pal_.deep);
    set3f(progWorld_, "uWater", pal_.water);
    set3f(progWorld_, "uSurf", pal_.surf);
    set3f(progWorld_, "uGlow", pal_.glow);
    set1f(progWorld_, "uFrom", VARIANTS[variant_].from);
    set1f(progWorld_, "uLevel", (0.4f * life_ + 0.6f * peak_) * (1.f - slow_) * (1.f - phaseOut_));
    set1f(progWorld_, "uRays", rays_);
    set1f(progWorld_, "uFlash", flashS_);
    set1f(progWorld_, "uQuad", quadT_);
    set3f(progWorld_, "uQuadCol", lerp(pal_.glow, pal_.glow2, 0.3f));
    set1f(progWorld_, "uSlow", slow_);
    const float lure = smoothstepf(0.3f, 1.f, slow_) * (1.f - saturate(bridge_.amount)) * (1.f - over_);
    set4f(progWorld_, "uLure", lureX_, lureY_, lure, 1.f);
    set3f(progWorld_, "uLureCol", lerp(pal_.glow2, vec3(1.f, 0.9f, 0.7f), 0.35f));
    set1f(progWorld_, "uOver", over_);
    set1f(progWorld_, "uBridge", saturate(bridge_.amount));
    set3f(progWorld_, "uBridgeCol", bridge_.color);
    setBoxes(progWorld_);
    ugl::drawFullscreen();
}

void AbyssWorld::drawSprites(const std::vector<Sprite>& v) {
    if (v.empty()) return;
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progSprite_);
    setMat(progSprite_, "uVP", vp_);
    set1f(progSprite_, "uPx", px_);
    set1f(progSprite_, "uTime", worldTime_);
    glBindVertexArray(spriteVao_);
    glBindBuffer(GL_ARRAY_BUFFER, spriteVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Sprite), v.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)v.size());
}

void AbyssWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    bare_ = f.bare;
    // the setup: the descent from the surface, then the lights coming on; the teardown: they go out, the water closes
    descent_ = 1.f - smoothstepf(0.f, 0.6f, f.setup);
    phaseOut_ = std::max(1.f - smoothstepf(0.3f, 0.9f, f.setup), smoothstepf(0.f, 0.75f, f.teardown));
    closing_ = smoothstepf(0.35f, 1.f, f.teardown);
    {
        const Palette target = paletteOf(variant_);
        if (!palSet_) { pal_ = target; palSet_ = true; }
        else lerpPalette(pal_, target, 1.f - std::exp(-dt * 0.45f));
    }
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, slowOn_ ? 1.2f : 0.8f, dt);
    slowT_ += dt;
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.55f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !bare_) {
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    over_ = approach(over_, overT_ >= 0.f ? smoothstepf(0.3f, 3.5f, overT_) : 0.f, overT_ >= 0.f ? 2.f : 0.6f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    if (!f.paused) {
        simulate(dt, wdt);
        creatures_.step(inDrop_, !game.over(), music, 0.5f * life_ + 0.5f * peak_, descent_, dt, wdt);
    }
    const float world = 1.f - saturate(bridge_.amount);

    tiles_.clear();
    back_.clear();
    fx_.clear();
    if (!bare_) buildBoard(game);
    buildFx();

    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    glViewport(0, 0, width_, height_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    drawWorld();

    glEnable(GL_BLEND);
    {
        AbyssCreatures::Look k;
        k.water = pal_.water; k.glow = pal_.glow; k.glow2 = pal_.glow2; k.snow = pal_.snow;
        const float boxes[3][4] = {{-WELL_X, WELL_BOT, WELL_X, WELL_TOP + 8.f},
                                   {layout::LEFT_COLUMN[0], layout::LEFT_COLUMN[1], layout::LEFT_COLUMN[2], layout::LEFT_COLUMN[3]},
                                   {layout::RIGHT_COLUMN[0], layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[3]}};
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 4; j++) k.boxes[i][j] = bare_ ? 1e4f + (j > 1) : boxes[i][j];
        k.level = 0.5f * life_ + 0.5f * peak_;
        k.light = (1.f - slow_) * (1.f - 0.85f * over_) * (1.f - phaseOut_);
        k.there = world * world * (1.f - slow_) * (1.f - closing_) * (1.f - descent_);
        creatures_.draw(k, sceneFbo_);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    drawSprites(back_);
    drawTiles(tiles_);
    drawSprites(fx_);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawPanels(f.panels);
    glDisable(GL_BLEND);
    bloomAndPost(f, fbo, world);
}

void AbyssWorld::drawTiles(const std::vector<Tile>& tiles) {
    if (!tiles.empty()) {
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(progTile_);
        setMat(progTile_, "uVP", vp_);
        set1f(progTile_, "uPx", px_);
        set1f(progTile_, "uTime", worldTime_);
        const vec4 lit = creatures_.lit();
        set4f(progTile_, "uLit", lit.x, lit.y, lit.z, lit.w);
        set1f(progTile_, "uSlow", slow_);
        set1f(progTile_, "uBridge", saturate(bridge_.amount));
        set3f(progTile_, "uBridgeInk", bridge_.ink);
        set3f(progTile_, "uGlow", pal_.glow);
        set3f(progTile_, "uDeep", pal_.deep);
        set1f(progTile_, "uWave", smoothstepf(0.f, 0.15f, quadT_) * (1.f - smoothstepf(0.3f, 2.f, quadT_)));
        glBindVertexArray(tileVao_);
        glBindBuffer(GL_ARRAY_BUFFER, tileVbo_);
        glBufferData(GL_ARRAY_BUFFER, tiles.size() * sizeof(Tile), tiles.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)tiles.size());
    }
}

void AbyssWorld::bloomAndPost(const Frame& f, GLuint fbo, float world) {
    // ---- Bloom: the living lights, blurred down and back up.
    glUseProgram(progDown_);
    set1i(progDown_, "uTex", 0);
    set4f(progDown_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    setBoxes(progDown_);
    glActiveTexture(GL_TEXTURE0);
    GLuint src = sceneTex_;
    int sw = width_, sh = height_;
    for (int i = 0; i < BLOOM_MIPS; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_[i]);
        glViewport(0, 0, bloomW_[i], bloomH_[i]);
        glBindTexture(GL_TEXTURE_2D, src);
        set2f(progDown_, "uTexel", 0.5f / sw, 0.5f / sh);
        set1f(progDown_, "uThreshold", i == 0 ? 0.7f : 0.f);
        ugl::drawFullscreen();
        src = bloomTex_[i];
        sw = bloomW_[i];
        sh = bloomH_[i];
    }
    glUseProgram(progUp_);
    set1i(progUp_, "uTex", 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    for (int i = BLOOM_MIPS - 1; i > 0; i--) {
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_[i - 1]);
        glViewport(0, 0, bloomW_[i - 1], bloomH_[i - 1]);
        glBindTexture(GL_TEXTURE_2D, bloomTex_[i]);
        set2f(progUp_, "uTexel", 1.f / bloomW_[i], 1.f / bloomH_[i]);
        ugl::drawFullscreen();
    }
    glDisable(GL_BLEND);

    // ---- Post.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progPost_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTex_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomTex_[0]);
    glActiveTexture(GL_TEXTURE0);
    set1i(progPost_, "uScene", 0);
    set1i(progPost_, "uBloom", 1);
    set2f(progPost_, "uRes", (float)width_, (float)height_);
    set1f(progPost_, "uTime", (float)f.time);
    set1f(progPost_, "uFade", saturate(f.fade));
    set1f(progPost_, "uDim", dimT_);
    set1f(progPost_, "uBridge", saturate(bridge_.amount));
    set1f(progPost_, "uBloomAmt", 0.75f * (0.4f + 0.6f * world));
    set1f(progPost_, "uSlow", slow_ * world);
    set1f(progPost_, "uOver", over_);
    set4f(progPost_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    setBoxes(progPost_);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_abyss() {
    static const WorldEntry e{
        "ABYSS", "the deep sea, lit only by living things", [] { return std::unique_ptr<World>(new AbyssWorld()); },
        // Slow, dark, spacious songs suit the deep best; anything still sinks in, faster songs less often.
        [](const SongLook& l) {
            return 0.55f + 0.45f * (1.f - smoothstepf(95.f, 140.f, l.bpm)) + 0.3f * (1.f - l.brightness) +
                   (l.minor ? 0.15f : 0.f) + 0.15f * (1.f - l.density);
        },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
