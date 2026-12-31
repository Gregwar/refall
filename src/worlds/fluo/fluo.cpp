// FLUO: fluorescent paint splashed on a dark wall.
//
// The wall is matter seen under a lamp that moves slowly along it: old bricks under black paint, cast concrete, split
// slate, trowelled plaster. When a line clears, its blocks burst into gobs of their paint, thrown out of the well
// to one side; they land as one splash made of the line's own colors: a swollen body, rays, a long whip flung onward in
// the direction it came from, fine drops, runs that drip slowly down. Each finds its place on the wall by what is
// there already, so that a painting composes itself with calm between its parts. The paint is thick and glossy, gives
// its light to the wall around it, blends where it meets paint still wet, and after half a minute has sunk into the
// wall: a deep stain, the wall's relief on it. So the wall never fills up. Behind the well, the HUD's columns and its lines
// the paint is held back.
//
// The drop is the light's: nothing new is laid on the wall. Foreseen (MusicState::toDrop: src/dropmove.hpp), the lamp goes
// down first and leaves the wall all but dark; on the hit, and on each bar, a wave of black light (its hue the variant's own)
// leaves the foot of the well and crosses the wall: the paint it reaches gives its color back in full, the stains sunk
// into the wall of late give theirs again, and all of it floods the wall far around with its light. Where the wall is still
// bare of the lines' paint, old splashes hidden in it show (layHidden); after the drop they sink slowly.
//
// Slow motion drains the paint of its color; a game over throws the whole stack on the wall, clean again about six
// seconds later; a new song in FLUO lets what is there sink; a change of world arrives on a clean wall. Around a song:
// the lamp comes up on the clean wall (the setup); it goes, and the painting glows a last time (the teardown).
//
// Layout contract: a flat orthographic view at the reference camera's scale on the board plane (like RISOGRAPH).
#include "worlds/fluo/fluo.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "layout.hpp"
#include "worlds/fluo/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

// Syne, SIL Open Font License, see OFL-Syne.txt.
const unsigned char FONT_SYNE[] = {
#include "worlds/fluo/Syne.ttf.inc"
};

namespace shaders = fluo_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

// (a light machine: its noises read from a baked lattice, ugl::Lattice)
std::string baked() { return gfx::light() ? "#define LATTICE\n" + std::string(ugl::LATTICE_GLSL) : ""; }
GLuint compile(const char* vs, const char* fs, const char* name) {
    std::string f(fs);
    const size_t at = f.find("//FIELD");
    if (at != std::string::npos) f.replace(at, 7, shaders::FIELD_GLSL);
    f.insert(f.find('\n') + 1, baked() + shaders::COMMON_GLSL);
    const GLuint p = ugl::program(vs, f.c_str(), name);
    if (gfx::light()) ugl::Lattice::use(p);
    return p;
}

vec2 v2(float x, float y) { return vec2{x, y}; }
vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// The variants: the wall (two tones, its kind: see WALL_FS), the color it takes under the black light, the HUD's text
// and accent, and the seven fluorescent paints of the pieces (I O T S Z J L).
struct VariantDef {
    const char* name;
    unsigned wallA, wallB, uv, text, accent;
    int kind;
    unsigned piece[7];
};
const VariantDef VARIANTS[] = {
    // old bricks painted black: the classic fluo set
    {"BLACKLIGHT", 0x34343a, 0x1b1b21, 0x23105c, 0xe9e7ec, 0xff2d8a, 0,
     {0x00eaff, 0xfff200, 0xb44dff, 0x3dff2e, 0xff2d8a, 0x3a7dff, 0xff8a00}},
    // raw cast concrete: acid paints
    {"CONCRETE", 0x5c5a57, 0x37373a, 0x0c2266, 0xe7e5e0, 0xd4ff1f, 1,
     {0x19ffd1, 0xffe81a, 0xff3df0, 0x9cff1f, 0xff2e4d, 0x7375ff, 0xff7a1a}},
    // green-black split slate: warm paints
    {"SLATE", 0x2f423c, 0x16211e, 0x053a3c, 0xe2e9e5, 0xff4fd8, 2,
     {0x29d8ff, 0xffef2e, 0xff4fd8, 0x45ff7a, 0xff4a3d, 0xa070ff, 0xff9a1f}},
    // night-blue plaster: cool paints
    {"NIGHT BLUE", 0x223766, 0x121d3c, 0x4e0e4c, 0xe4e9f4, 0x00ffe1, 3,
     {0x00ffe1, 0xfff700, 0xc05cff, 0x8aff2b, 0xff2e6e, 0x38b8ff, 0xff8a1a}},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

const vec2 LIFE = {7.f, 32.f}; // the paint is fresh until, has sunk into the wall by (s)
constexpr float STAIN = 110.f;  // and its stain is gone by

float easeOut(float t) {
    t = saturate(t);
    return 1.f - (1.f - t) * (1.f - t) * (1.f - t);
}
// a drop of paint landing: it swells a little too far, and settles
float swell(float t) {
    if (t <= 0.f) return 0.f;
    return 1.f - std::exp(-5.5f * t) * std::cos(4.2f * t);
}
float len2(vec2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool FluoWorld::init(int width, int height) {
    if (gfx::light()) lattice_.make(shaders::COMMON_GLSL, "hash12");
    progWall_ = compile(ugl::FULLSCREEN_VS, shaders::WALL_FS, "fluo wall");
    progField_ = compile(shaders::FIELD_VS, shaders::FIELD_FS, "fluo field");
    progStamp_ = compile(ugl::FULLSCREEN_VS, shaders::STAMP_FS, "fluo stamp");
    progGlow_ = compile(ugl::FULLSCREEN_VS, shaders::GLOW_FS, "fluo glow");
    progBlur_ = compile(ugl::FULLSCREEN_VS, shaders::BLUR_FS, "fluo blur");
    progComp_ = compile(ugl::FULLSCREEN_VS, shaders::COMPOSITE_FS, "fluo composite");
    progPlay_ = compile(shaders::PLAY_VS, shaders::PLAY_FS, "fluo play");
    progPanel_ = compile(shaders::PANEL_VS, shaders::PANEL_FS, "fluo panel");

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

    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void FluoWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = v2(hw, hh);
    viewC_ = v2(cam.target.x, cam.target.y);
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    px_ = 2.f * hh / height_;
    for (ugl::Target& t : wall_) t.create(width_, height_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
    wallDirty_ = true;
    wallMix_ = 1.f;
    // the paint is kept across a resize (scaled into the new buffers)
    auto remake = [&](ugl::Target& t, GLenum internal, GLenum format) {
        ugl::Target old = t;
        t = ugl::Target{};
        t.create(width_, height_, internal, format, GL_HALF_FLOAT);
        glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
        glClearColor(0.f, 0.f, 0.f, 0.f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (old.fbo) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, old.fbo);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, t.fbo);
            glBlitFramebuffer(0, 0, old.w, old.h, 0, 0, t.w, t.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            old.destroy();
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    };
    for (int i = 0; i < 2; i++) {
        remake(paint_[i], GL_RGBA16F, GL_RGBA);
        remake(coat_[i], GL_RG16F, GL_RG);
    }
    // (a light machine: the wet paint, a soft field of many layers, at half the size)
    const int part = gfx::light() ? 2 : 1;
    for (ugl::Target* t : {&field_, &field2_}) t->create((width_ + part - 1) / part, (height_ + part - 1) / part, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    hidden_[0].create(width_, height_);
    hidden_[1].create(width_, height_, GL_R16F, GL_RED, GL_HALF_FLOAT);
    hiddenDue_ = true;
    laidT_ = 1.f;
    const int gh = std::max(24, std::min(135, height_ / 8)), gw = std::max(24, (int)(gh * aspect));
    for (ugl::Target& t : flood_) t.create(gw, gh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    for (ugl::Target& t : glow_) t.create(gw, gh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    glowDirty_ = true;
}

FluoWorld::~FluoWorld() {
    lattice_.destroy();
    for (auto* p : {wall_, paint_, coat_, glow_, flood_, hidden_})
        for (int i = 0; i < 2; i++) p[i].destroy();
    field_.destroy();
    field2_.destroy();
    for (GLuint p : {progWall_, progField_, progStamp_, progGlow_, progBlur_, progComp_, progPlay_, progPanel_}) glDeleteProgram(p);
    for (GLuint v : {instVao_, panelVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, instVbo_, panelVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void FluoWorld::setSong(const SongLook& t, float seconds) {
    if (t.variant >= 0) variant_ = t.variant % VARIANT_COUNT;
    else {
        // the key's hue picks the wall; night songs (minor, dark) lean to the black or night-blue ones
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        static const int BY_HUE[6] = {0, 1, 2, 3, 0, 2};
        int v = BY_HUE[std::min(5, (int)(h * 6.f))];
        if (t.hasSong && t.minor && t.brightness < 0.42f && (t.seed % 3) != 0) v = (t.seed & 1) ? 0 : 3;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
        variant_ = v;
    }
    rng_ = Rng(t.seed ^ 0xF1000ull);
    hiddenSeed_ = t.seed ^ 0x41DDull;

    side_ = rng_.chance(0.5f) ? 1.f : -1.f;
    bpm_ = t.bpm > 1.f ? t.bpm : 120.f;
    if (seconds <= 0.f) {
        palSet_ = false;
        clearPaint();
    } else {
        // a new song in the same room: what is on the wall sinks into it, faster
        flies_.clear();
        dying_.clear();
        wipe_ = 3.f;
    }
}

void FluoWorld::clearPaint() {
    flies_.clear();
    dying_.clear();
    splashes_.clear();
    laid_.clear();
    laidT_ = 1.f;
    stay_ = 0.f;
    over_ = 0.f;
    marks_.clear();
    cleared_ = true; // done on the next frame (GL)
}

void FluoWorld::setLevel(int level, float, float seconds, float impact) {
    level = std::clamp(level, 0, 2);
    if (level < 2) inDrop_ = false;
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
    lvDur_ = std::clamp(seconds, rising ? 1.4f + 0.8f * (1.f - impact) : 2.5f, 6.f);
}

void FluoWorld::drop(float) {
    inDrop_ = true;
    waves_ = 0;
    dropT_ = 0.f;
}

vec2 FluoWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints FluoWorld::hints() const {
    const VariantDef& d = VARIANTS[variant_];
    TransitionHints h;
    h.background = ugl::toLinear(hex(d.wallB));
    h.ink = ugl::toLinear(hex(d.accent));
    h.accent = ugl::toLinear(hex(d.piece[0]));
    h.light = false;
    h.styles = TS_INK | TS_RIPPLE | TS_LUMA;
    return h;
}

// =====================================================================================================
// Paint
// =====================================================================================================

void FluoWorld::add(Splash& s, vec2 a, vec2 b, float ra, float rb, float at, float grow, const Tint& c, float rough) {
    s.strokes.push_back({a, b, ra, rb, at, grow, c, rough});
    const float r = std::max(ra, rb) * 1.4f + 0.3f;
    s.lo = v2(std::min(s.lo.x, std::min(a.x, b.x) - r), std::min(s.lo.y, std::min(a.y, b.y) - r));
    s.hi = v2(std::max(s.hi.x, std::max(a.x, b.x) + r), std::max(s.hi.y, std::max(a.y, b.y) + r));
    s.end = std::max(s.end, at + std::max(grow * 2.5f, 0.5f));
}

// Paint running down from p: a thin trail, a bead at its end.
void FluoWorld::addRun(Splash& s, vec2 p, float w, float len, float at, const Tint& c) {
    Run r{p, w, len, at, rng_.range(0.9f, 1.7f) * std::sqrt(std::max(len, 0.5f)), rng_.range(0.f, 100.f), c};
    s.runs.push_back(r);
    s.lo.y = std::min(s.lo.y, p.y - len - 0.6f);
    s.end = std::max(s.end, at + r.tau * 3.f);
}

// A ray flung from p: a ligament tapering to a thread, a drop at its tip, others flown further on the same line.
void FluoWorld::ray(Splash& s, vec2 p, float ang, float len, float w, float at, float speed, const Tint& c, float sag) {
    Rng& r = rng_;
    const vec2 d = v2(std::cos(ang), std::sin(ang));
    auto on = [&](float l) { return v2(p.x + d.x * l, p.y + d.y * l - sag * l * l); };
    const int n = std::clamp((int)(len / 0.45f), 2, 7);
    const float bulge = r.range(0.3f, 0.7f);
    vec2 prev = p;
    float rp = w;
    for (int i = 1; i <= n; i++) {
        const float u = (float)i / n;
        const vec2 q = on(len * u);
        float rr = w * (0.16f + 0.84f * std::pow(1.f - u, 2.2f));
        if (std::fabs(u - bulge) < 0.5f / n) rr *= 1.5f; // the thread gathers into a bead here and there
        add(s, prev, q, rp, rr, at + len * (u - 1.f / n) / speed, len / n / speed, c, 0.25f);
        prev = q;
        rp = rr;
    }
    const float tip = std::max(0.045f, w * r.range(0.34f, 0.62f));
    add(s, prev, on(len + tip * 0.7f), tip * 0.8f, tip, at + len / speed, 0.12f, c, 0.12f);
    float l = len + tip * 2.f;
    for (int k = r.irange(0, 4); k > 0; k--) {
        l += r.range(0.18f, 0.7f) * (0.6f + 0.25f * len);
        const float rr = tip * r.range(0.3f, 0.85f), st = rr * r.range(0.3f, 2.2f);
        add(s, on(l), on(l + st), rr, rr * 0.8f, at + l / speed, 0.1f, c, 0.1f);
    }
}

// Fine drops thrown about `ang`, thick near it and near the source, rare far away.
void FluoWorld::spatter(Splash& s, vec2 p, float ang, float cone, float reach, int n, float size, float at, float speed, const Tint& c) {
    Rng& r = rng_;
    for (int i = 0; i < n; i++) {
        const float g = r.uniform() + r.uniform() + r.uniform() - 1.5f;
        const float a = ang + g * cone, u = r.uniform();
        const float l = reach * (0.12f + 0.88f * u * u);
        const float v = r.uniform(), rr = size * (0.25f + 1.0f * v * v * v);
        const vec2 q = v2(p.x + std::cos(a) * l, p.y + std::sin(a) * l);
        const float st = rr * r.range(0.f, 1.6f);
        add(s, q, v2(q.x + std::cos(a) * st, q.y + std::sin(a) * st), rr, rr * 0.8f, at + l / speed, 0.1f, c, 0.1f);
    }
}

// Paint thrown along a path (0..1, L long) in `seconds`: several strands side by side, W wide in all at its fullest,
// weaving, holes opening between them, thinning and breaking into drops at the end.
void FluoWorld::whip(Splash& s, const std::function<vec2(float)>& path, float seconds, float W, int strands,
                     const std::vector<Tint>& colors, float at, float threads) {
    Rng& r = rng_;
    float L = 0.f;
    for (int i = 0; i < 24; i++) { const vec2 a = path(i / 24.f), b = path((i + 1) / 24.f); L += len2(v2(b.x - a.x, b.y - a.y)); }
    L = std::max(L, 0.2f);
    const float speed = L / seconds;
    auto way = [&](float u) { const vec2 a = path(u - 0.004f), b = path(u + 0.004f); const vec2 d = v2(b.x - a.x, b.y - a.y); const float l = std::max(1e-5f, len2(d)); return v2(d.x / l, d.y / l); };
    // (it slows on its way: fast at first)
    auto when = [&](float u) { return at + seconds * (0.72f * u + 0.28f * u * u); };
    for (int k = 0; k < strands; k++) {
        const float f = strands > 1 ? (float)k / (strands - 1) * 2.f - 1.f : 0.f;
        const float w0 = W * (strands > 1 ? 0.62f : 1.f) * (1.f - 0.4f * std::fabs(f)) * r.range(0.8f, 1.15f);
        const float ph = r.range(0.f, 50.f), waves = L / (5.f * (0.4f + W)), open_ = r.range(0.45f, 0.8f);
        const Tint c = colors[(size_t)k % colors.size()];
        const float breaks = r.range(0.66f, 0.88f), end = r.range(0.88f, 1.f);
        auto off = [&](float u) { // across the path: gathered at the start, opening, crossing
            const float o = smoothstepf(0.02f, 0.45f, u) * (1.f - 0.35f * smoothstepf(0.6f, 1.f, u));
            return W * (f * (0.25f + 1.15f * o) + open_ * o * std::sin(ph + u * waves * 3.f) + 0.25f * o * std::sin(ph * 2.f + u * waves * 7.1f));
        };
        auto pos = [&](float u) { const vec2 p = path(u), d = way(u); const float o = off(u); return v2(p.x - d.y * o, p.y + d.x * o); };
        auto width = [&](float u) {
            const float env = std::pow(std::max(0.f, 1.f - u), 0.7f) * (0.55f + 0.45f * smoothstepf(0.f, 0.16f, u)) + 0.04f;
            const float beads = 1.f + 0.30f * std::sin(ph * 3.f + u * waves * 5.3f) + 0.22f * std::sin(ph * 5.f + u * waves * 12.7f);
            return std::max(0.035f, w0 * env * beads);
        };
        vec2 prev = pos(0.f);
        float rp = width(0.f), u = 0.f;
        while (u < end) {
            const float step = std::clamp(rp * 0.9f, 0.16f, 0.7f) / L;
            const float u1 = std::min(end, u + step);
            const vec2 q = pos(u1), d = way(u1);
            const float rr = width(u1), dir = std::atan2(d.y, d.x), t = when(u), t1 = when(u1);
            const bool gone = u1 > breaks && r.chance(0.35f + 0.6f * (u1 - breaks) / (1.f - breaks)); // it breaks into drops
            if (!gone) add(s, prev, q, rp, rr, t, std::max(0.10f, (t1 - t) * 1.6f), c, 0.3f);
            // threads leaving it, thrown outward
            if (r.chance(threads) && u1 > 0.08f && rr > 0.07f)
                ray(s, q, dir + (r.chance(0.5f) ? 1.f : -1.f) * r.range(0.2f, 0.8f), (0.6f + 2.6f * r.uniform() * r.uniform()) * (0.6f + W),
                    std::min(rr * 0.5f, 0.17f), t1, std::max(6.f, 0.7f * speed), c, 0.02f);
            if (r.chance(threads * 0.8f)) spatter(s, q, dir, 0.6f, 2.6f + 1.8f * W, r.irange(2, 6), 0.09f, t1, std::max(6.f, speed), c);
            prev = q;
            rp = rr;
            u = u1;
        }
        // drops flown on, past its end
        const vec2 d = way(end);
        spatter(s, prev, std::atan2(d.y, d.x), 0.18f, 2.5f + 3.f * W, r.irange(5, 10), 0.13f, when(end), std::max(6.f, speed), c);
    }
}

// A line's splash at c, coming in along dir, R its size, made of the line's colors (the first its main one). No two
// alike: struck head on, a heavy body and its crown of rays; struck slantwise, drawn out, a long whip flung onward.
void FluoWorld::splash(vec2 c, vec2 dir, float R, const std::vector<Tint>& colors, float delay, float drop) {
    Rng& r = rng_;
    Splash s;
    s.birth = clock_;
    s.id = splashId_++;
    s.drop = drop;
    s.lands = delay + 0.1f;
    const float l = std::max(1e-3f, len2(dir)), a0 = std::atan2(dir.y / l, dir.x / l);
    const vec2 d = v2(std::cos(a0), std::sin(a0)), n = v2(-d.y, d.x);
    const Tint main = colors[0], second = colors.size() > 1 ? colors[1] : colors[0];
    const float V = 26.f;                  // how fast the paint spreads
    const float slant = r.uniform();       // 0 head on .. 1 slantwise
    const float heavy = lerpf(1.f, 0.62f, slant);
    // the body: a few heavy strokes, drawn out along the way it came
    const int nb = r.irange(4, 6);
    for (int i = 0; i < nb; i++) {
        const float x = R * r.range(-0.6f, 0.8f) * (1.f + 0.9f * slant), y = R * 0.7f * heavy * (r.uniform() + r.uniform() - 1.f);
        const vec2 a = v2(c.x + d.x * x + n.x * y, c.y + d.y * x + n.y * y);
        const float L = R * r.range(0.4f, 1.1f) * (1.f + slant), da = a0 + r.range(-0.6f, 0.6f) * (1.2f - slant);
        const float rr = R * r.range(0.30f, 0.55f) * heavy;
        add(s, a, v2(a.x + std::cos(da) * L, a.y + std::sin(da) * L), rr, rr * r.range(0.4f, 0.8f), delay + std::fabs(x) / V, 0.22f,
            i < nb - 1 ? main : second, 0.6f);
    }
    // the crown: in tufts, short behind, long ahead
    const int tufts = r.irange(4, 6);
    for (int k = 0; k < tufts; k++) {
        const float mid = r.range(0.f, TAU), wide = r.range(0.25f, 0.7f), strong = r.uniform();
        const int m = r.irange(2, 5);
        for (int i = 0; i < m; i++) {
            const float a = mid + wide * ((i + 0.5f) / m * 2.f - 1.f) + r.range(-0.08f, 0.08f);
            const float ahead = std::cos(a - a0), u = r.uniform();
            if (ahead < -0.2f && r.chance(0.75f * slant)) continue;
            const float L = R * (0.25f + (0.5f + 1.3f * strong * strong) * u + 1.3f * std::max(0.f, ahead) * u * u);
            const float base = R * (0.5f + 0.35f * std::fabs(ahead)) * (std::fabs(ahead) > 0.7f ? 1.f + 0.7f * slant : heavy);
            const vec2 p = v2(c.x + std::cos(a) * base, c.y + std::sin(a) * base);
            ray(s, p, a + 0.25f * std::sin(a0 - a) * ahead, L, R * r.range(0.09f, 0.24f) * (0.6f + 0.4f * heavy), delay + base / V, V, main, 0.012f);
        }
    }
    // the whip flung onward, curving down as it goes
    if (slant > 0.3f) {
        const float len = R * lerpf(2.5f, 7.f, slant), a1 = a0 + r.range(-0.25f, 0.25f), fall = r.range(0.2f, 0.5f) * len;
        const vec2 p0 = v2(c.x + d.x * R * 0.5f, c.y + d.y * R * 0.5f), v = v2(std::cos(a1) * len, std::sin(a1) * len);
        whip(s, [=](float t) { return v2(p0.x + v.x * t, p0.y + v.y * t - fall * t * t); }, 0.25f + 0.25f * slant, R * r.range(0.30f, 0.42f),
             slant > 0.6f ? 2 : 1, {main, second}, delay + 0.03f, 0.10f);
    }
    spatter(s, c, a0, 0.8f, R * 4.6f, r.irange(12, 20), 0.075f, delay, V, main);
    spatter(s, c, a0 + r.range(-0.5f, 0.5f), 0.3f, R * 5.5f, r.irange(6, 11), 0.07f, delay, V, second);
    // the runs, from under it
    const int nd = r.irange(1, slant > 0.6f ? 2 : 4);
    for (int i = 0; i < nd; i++) {
        const float x = R * r.range(-0.7f, 0.7f) * heavy;
        const float len = R * (0.8f + 4.f * r.uniform() * r.uniform());
        addRun(s, v2(c.x + x, c.y - R * r.range(0.2f, 0.45f) * heavy), 0.03f + R * r.range(0.06f, 0.11f), len, delay + r.range(0.5f, 2.2f), main);
    }
    marks_.push_back({v2(c.x + d.x * R * slant * 1.5f, c.y + d.y * R * slant * 1.5f), R * (1.7f + 0.8f * slant), clock_});
    splashes_.push_back(std::move(s));
}

// The old splashes hidden in the wall, of the same hand as the lines': the drop's black light shows them where the wall is
// still bare.
void FluoWorld::layHidden() {
    std::vector<Splash> kept;
    std::vector<Mark> marks;
    kept.swap(splashes_);
    marks.swap(marks_);
    const Rng keep = rng_;
    rng_ = Rng(hiddenSeed_);
    for (int k = 0; k < 2; k++) {
        const float s = k ? 1.f : -1.f, edge = viewH_.x, wide = edge - 12.f;
        static const float AT[4][4] = {{0.42f, 0.10f, 1.75f, 0.5f}, {0.30f, 0.66f, 1.15f, 0.8f}, {0.55f, -0.52f, 1.45f, -0.4f}, {0.86f, 0.46f, 0.85f, 0.6f}}; // across, up, size, its way
        int c = rng_.irange(0, 6);
        for (const auto& a : AT) {
            const vec2 at = layout::compact ? v2((a[0] - 0.55f) * 2.f * edge * s, viewC_.y + s * (viewH_.y - 4.5f + a[1])) : v2(s * (12.f + wide * a[0]), viewC_.y + viewH_.y * (a[1] + 0.05f * s));
            const int d = (c + rng_.irange(1, 6)) % 7;
            splash(at, v2(s * 0.8f, a[3]), a[2] * (layout::compact ? 0.6f : 1.f), {pieceTint(c), pieceTint(d)}, 0.f);
            c = d;
        }
    }
    std::vector<const Splash*> of;
    for (Splash& s : splashes_) { s.t = 100.f; of.push_back(&s); }
    std::vector<Inst> q;
    buildWet(of, q);
    drawField(field_, q);
    glUseProgram(progStamp_);
    setPaintTextures(progStamp_, true);
    set1f(progStamp_, "uKeep", 0.f); // (alone)
    set1f(progStamp_, "uBirth", 0.f);
    for (int out = 0; out < 2; out++) {
        hidden_[out].bind();
        set1i(progStamp_, "uOut", out);
        ugl::drawFullscreen();
    }
    rng_ = keep;
    splashes_.swap(kept);
    marks_.swap(marks);
}

// Where a splash of size R goes, on this side, from a line at this height: beside what is fresh there, touching it at
// times, never on it, out of the HUD's way, near the height it came from.
vec2 FluoWorld::landing(float side, float y, float R) {
    Rng& r = rng_;
    const float edge = std::fabs(viewC_.x * side + viewH_.x);
    const float x0 = std::min(12.6f + R * 0.4f, edge * 0.8f), x1 = std::max(x0 + 0.3f, edge - 1.2f - R * 0.5f);
    const float y0 = viewC_.y - viewH_.y + 2.5f, y1 = viewC_.y + viewH_.y - 2.6f;
    vec2 best = v2(side * (x0 + x1) * 0.5f, y);
    float top = -1e9f;
    for (int i = 0; i < 60; i++) {
        vec2 p = v2(side * r.range(x0, x1), r.range(y0, y1));
        if (layout::compact) { // an upright screen: over the well, or under it, the columns left alone
            p.x = side * r.range(0.5f, std::max(1.f, edge - 1.f));
            p.y = r.chance(0.6f) ? r.range(std::min(12.f + R, y1), y1 + 1.f) : r.range(y0 - 1.f, std::max(-12.f - R, y0));
        }
        float s = -0.035f * std::fabs(p.y - (0.5f * y + 5.5f)) + r.range(0.f, 0.35f);
        if (p.x < -10.5f && (p.y > y1 - 1.5f || p.y < y0 + 3.f)) s -= 1.2f; // the song's name, the world's
        for (const Mark& m : marks_) {
            const float age = clock_ - m.birth;
            if (age > LIFE.y * 0.9f) continue;
            const float d = len2(v2(p.x - m.p.x, p.y - m.p.y)) / (m.r + R);
            s -= (1.f - age / LIFE.y) * (d < 1.f ? 2.4f * (1.f - d) : 0.25f * std::min(1.f, d - 1.f));
        }
        if (s > top) { top = s; best = p; }
    }
    return best;
}

// Cleared (or dying) cells bursting: the runs of one color along a row become gobs of paint, thrown together out of the
// well, to land as one splash of their colors: one side, then the other; three lines or more, both.
void FluoWorld::burst(const std::vector<GameEvent::CellInfo>& cells, int lines, float delay0, float rowDelay) {
    Rng& r = rng_;
    std::vector<GameEvent::CellInfo> cs;
    for (auto& c : cells)
        if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) cs.push_back(c);
    if (cs.empty()) return;
    std::sort(cs.begin(), cs.end(), [](const auto& a, const auto& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    const int top = cs.front().y;
    const bool both = lines >= 3;
    for (int k = 0; k < (both ? 2 : 1); k++) {
        const float side = both ? (k ? 1.f : -1.f) : side_;
        if (!both) side_ = -side_;
        int count[7] = {};
        float y = 0.f, drop = 0.f;
        int n = 0;
        std::vector<Fly> gobs;
        for (size_t i = 0; i < cs.size();) {
            size_t j = i + 1;
            while (j < cs.size() && j - i < 4 && cs[j].y == cs[i].y && cs[j].x == cs[j - 1].x + 1 && cs[j].type == cs[i].type) j++;
            const vec3 p = layout::cellPos((cs[i].x + cs[j - 1].x) * 0.5f, (float)cs[i].y);
            if (!both || p.x * side >= -0.6f) {
                const int m = (int)(j - i), ty = std::clamp(cs[i].type, 0, 6);
                count[ty] += m;
                y += p.y * m;
                n += m;
                Fly f;
                f.a = v2(p.x, p.y);
                f.delay = delay0 + (cs[i].y - top) * rowDelay + r.range(0.f, 0.02f) + 0.006f * std::fabs(side * 5.f - p.x);
                f.r = 0.20f + 0.075f * m;
                f.color = pieceTint(ty);
                f.drop = dropAt(cs[i].x, cs[i].y);
                drop = std::max(drop, f.drop);
                f.seed = r.range(0.f, 100.f);
                gobs.push_back(f);
            }
            i = j;
        }
        if (!n) continue;
        y /= n;
        std::vector<Tint> colors;
        for (int c = 0; c < 2; c++) { // the line's two main colors
            const int m = (int)(std::max_element(count, count + 7) - count);
            if (count[m] > 0) colors.push_back(pieceTint(m));
            count[m] = 0;
        }
        const float u = r.uniform();
        const float R = lines >= 4 ? r.range(1.8f, 2.2f) : lines >= 2 ? r.range(1.25f, 1.7f) : 0.72f + 0.85f * u * u;
        const vec2 to = landing(side, y, R);
        const float dist = std::fabs(to.x - side * 5.f);
        const vec2 ctrl = v2(lerpf(side * 5.f, to.x, 0.5f), lerpf(std::max(y, to.y) + dist * 0.35f, std::min(y, to.y) - dist * 0.05f, r.uniform()));
        for (Fly& f : gobs) {
            f.ctrl = v2(ctrl.x, ctrl.y + r.range(-0.5f, 0.5f));
            f.b = v2(to.x + r.range(-0.5f, 0.5f) * R, to.y + r.range(-0.4f, 0.4f) * R);
            f.dur = (0.30f + 0.012f * dist) * r.range(0.88f, 1.f);
            flies_.push_back(f);
        }
        const float D = std::max(1.f, len2(v2(to.x - ctrl.x, to.y - ctrl.y)));
        splash(to, v2((to.x - ctrl.x) / D, (to.y - ctrl.y) / D), R, colors, delay0 + 0.30f + 0.012f * dist, drop);
    }
}

void FluoWorld::updatePaint(float dt) {
    clock_ += dt;
    for (Fly& f : flies_) { f.t += dt; f.drop = thrownAt(f.drop); }
    flies_.erase(std::remove_if(flies_.begin(), flies_.end(), [](const Fly& f) { return f.t >= f.delay + f.dur; }), flies_.end());
    for (Dying& d : dying_) { d.t += dt; d.drop = thrownAt(d.drop); }
    dying_.erase(std::remove_if(dying_.begin(), dying_.end(), [](const Dying& d) { return d.t >= d.delay; }), dying_.end());
    for (Splash& s : splashes_) {
        s.t += dt;
        if (s.t < s.lands || (s.drop > 0.f && s.drop < 1.f)) s.drop = thrownAt(s.drop); // (on the wall, its color stays)
    }
    marks_.erase(std::remove_if(marks_.begin(), marks_.end(), [&](const Mark& m) { return clock_ - m.birth > LIFE.y; }), marks_.end());
}

bool FluoWorld::touch(const Splash& a, const Splash& b) {
    return a.lo.x < b.hi.x && b.lo.x < a.hi.x && a.lo.y < b.hi.y && b.lo.y < a.hi.y;
}

// The strokes and the runs of these splashes as they are now.
void FluoWorld::buildWet(const std::vector<const Splash*>& of, std::vector<Inst>& out) const {
    out.clear();
    float under = 0.f; // how many splashes came after this one, over it
    auto put = [&](vec2 a, vec2 b, float ra, float rb, float rough, const Tint& own, float drop) {
        const vec3 c = now(own, drop);
        out.push_back({{a.x, a.y, b.x, b.y}, {ra, rb, rough, 40.f * own.c.x + 23.f * own.c.y + 71.f * own.c.z}, {c.x, c.y, c.z, under}, {0.f, 0.f, 0.f, 0.f}});
    };
    for (size_t i = 0; i < of.size(); i++) {
        const Splash* s = of[i];
        under = 0.f;
        for (size_t j = i + 1; j < of.size(); j++)
            if (touch(*s, *of[j])) under += smoothstepf(0.f, 1.5f, of[j]->t);
        under = std::min(under, 3.f);
        for (const Stroke& k : s->strokes) {
            const float u = (s->t - k.at) / k.grow;
            if (u <= 0.f) continue;
            const float e = easeOut(u), w = swell(u * 0.7f);
            const vec2 b = v2(lerpf(k.a.x, k.b.x, e), lerpf(k.a.y, k.b.y, e));
            put(k.a, b, k.ra * w, lerpf(k.ra, k.rb, e) * w, k.rough, k.color, s->drop);
        }
        for (const Run& k : s->runs) {
            const float t = s->t - k.at;
            if (t <= 0.f) continue;
            // it gathers, lets go, and slows as it thins, in small starts
            const float u = t / k.tau;
            float L = k.len * (1.f - std::exp(-u * u * 0.9f / (0.35f + u)));
            L += 0.05f * k.len * std::sin(u * 5.f + k.seed) * u * std::exp(-u * 1.6f);
            L = std::max(0.f, L);
            const float frac = L / std::max(k.len, 1e-3f);
            auto at = [&](float y) { return v2(k.p.x + 0.06f * std::sin(k.seed + y * 1.3f) + 0.03f * std::sin(k.seed * 2.f + y * 3.1f), k.p.y - y); };
            const float gather = std::min(1.f, u * 2.5f);
            const int n = std::clamp((int)std::ceil(L / 0.6f), 1, 12);
            vec2 a = at(0.f);
            float ra = k.w * 1.5f * gather;
            for (int j = 1; j <= n; j++) {
                const float v = (float)j / n;
                const vec2 b = at(L * v);
                const float rb = k.w * gather * (0.62f + 0.3f * v * v + 0.55f * std::exp(-L * v * 3.f));
                put(a, b, ra, rb, 0.f, k.color, s->drop);
                a = b;
                ra = rb;
            }
            const float bead = k.w * gather * (1.55f - 0.25f * frac);
            const vec2 e = at(L + bead * 0.5f);
            put(a, e, bead * 0.72f, bead, 0.f, k.color, s->drop);
        }
    }
}

void FluoWorld::drawField(const ugl::Target& to, const std::vector<Inst>& q) {
    to.bind();
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (q.empty()) return;
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_ONE, GL_ONE);
    glUseProgram(progField_);
    setMat(progField_, "uVP", vp_);
    glBindVertexArray(instVao_);
    glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
    glBufferData(GL_ARRAY_BUFFER, q.size() * sizeof(Inst), q.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)q.size());
    glDisable(GL_BLEND);
}

void FluoWorld::setPaintTextures(GLuint prog, bool wet, bool before) {
    const int k = before ? 1 - cur_ : cur_;
    const GLuint tex[3] = {paint_[k].tex, coat_[k].tex, before ? field2_.tex : field_.tex};
    const char* names[3] = {"uPaint", "uCoat", "uField"};
    for (int i = 0; i < 3; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, tex[i]);
        set1i(prog, names[i], i);
    }
    glActiveTexture(GL_TEXTURE0);
    set1i(prog, "uWetOn", wet ? 1 : 0);
    set1f(prog, "uPx", px_);
    set1f(prog, "uClock", clock_);
    set1f(prog, "uKeep", 1.f);
    set4f(prog, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
}

// These splashes, still, laid into the persistent coat over what is there.
void FluoWorld::lay(const std::vector<const Splash*>& of, float birth) {
    std::vector<Inst> q;
    buildWet(of, q);
    drawField(field_, q);
    glUseProgram(progStamp_);
    setPaintTextures(progStamp_, true);
    set1f(progStamp_, "uBirth", birth);
    for (int out = 0; out < 2; out++) {
        (out ? coat_ : paint_)[1 - cur_].bind();
        set1i(progStamp_, "uOut", out);
        ugl::drawFullscreen();
    }
    cur_ = 1 - cur_;
}

// =====================================================================================================
// Game events
// =====================================================================================================

// Same-piece neighbors of a board cell, as the 8-bit mask PLAY_FS expects (L R D U, LD RD LU RU; y up).
int FluoWorld::maskAt(const Game& g, int x, int y) const {
    const Cell& c = g.cell(x, y);
    const PCell& ic = cells_[y][x];
    const bool known = ic.type == c.type && ic.id >= 0;
    const float off = g.rowOffset(y);
    auto same = [&](int nx, int ny) {
        if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) return false;
        const Cell& o = g.cell(nx, ny);
        if (o.type != c.type || std::fabs(g.rowOffset(ny) - off) > 0.01f) return false;
        const PCell& oc = cells_[ny][nx];
        const bool oknown = oc.type == o.type && oc.id >= 0;
        if (known && oknown) return oc.id == ic.id;
        return !known && !oknown;
    };
    const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1}; // game y grows down
    int m = 0;
    for (int i = 0; i < 8; i++)
        if (same(x + dx[i], y + dy[i])) m |= 1 << i;
    return m;
}

// Cells this world did not see lock (a stack inherited from another world): grouped into pieces of up to
// four connected cells of the same type.
void FluoWorld::adoptUnknown(const Game& g) {
    for (int y = Game::H - 1; y >= 0; y--)
        for (int x = 0; x < Game::W; x++) {
            const int t = g.cell(x, y).type;
            if (t < 0 || (cells_[y][x].type == t && cells_[y][x].id >= 0)) continue;
            const int id = pieceCounter_++;
            int qx[4], qy[4], n = 0, head = 0;
            qx[n] = x; qy[n] = y; n++;
            cells_[y][x] = {id, t, -9.f};
            while (head < n && n < 4) {
                const int cx = qx[head], cy = qy[head];
                head++;
                const int dx[4] = {1, 0, -1, 0}, dy[4] = {0, -1, 0, 1};
                for (int k = 0; k < 4 && n < 4; k++) {
                    const int nx = cx + dx[k], ny = cy + dy[k];
                    if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) continue;
                    if (!g.samePiece(nx, ny, cx, cy) || (cells_[ny][nx].type == t && cells_[ny][nx].id >= 0)) continue;
                    if (std::fabs(g.rowOffset(ny) - g.rowOffset(cy)) > 0.01f) continue;
                    cells_[ny][nx] = {id, t, -9.f};
                    qx[n] = nx; qy[n] = ny; n++;
                }
            }
        }
}

void FluoWorld::onEvent(const GameEvent& ev, const Game&) {
    switch (ev.type) {
    case GameEvent::HardDrop:
        hardK_ = std::min(1.f, 0.5f + ev.count * 0.05f);
        break;
    case GameEvent::Lock: {
        const int id = pieceCounter_++;
        // a hard drop's impact: a few specks of paint flicked out sideways from under the piece's lowest cells
        float lowY[Game::W];
        int lowT[Game::W];
        for (int x = 0; x < Game::W; x++) { lowY[x] = 1e9f; lowT[x] = 0; }
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            cells_[c.y][c.x] = {id, c.type, time_};
            const vec3 w = layout::cellPos((float)c.x, (float)c.y);
            if (w.y < lowY[c.x]) { lowY[c.x] = w.y; lowT[c.x] = c.type; }
        }
        float minY = 1e9f;
        for (int x = 0; x < Game::W; x++) minY = std::min(minY, lowY[x]);
        const float k = 1.f + 0.7f * hardK_;
        for (int x = 0; x < Game::W && hardK_ > 0.f; x++) { // (a hard drop's only: a piece set down gently flicks none)
            if (lowY[x] > minY + 0.1f) continue; // only where the piece touched down first
            const vec3 cp = layout::cellPos((float)x, 0.f);
            const int n = rng_.irange(2, 3);
            for (int i = 0; i < n; i++) {
                Speck s;
                const float sd = rng_.chance(0.5f) ? 1.f : -1.f;
                s.p = v2(cp.x + rng_.range(-0.4f, 0.4f), lowY[x] - 0.5f);
                s.v = v2(sd * rng_.range(1.0f, 3.0f) * k, rng_.range(0.6f, 2.2f) * k);
                s.color = pieceTint(lowT[x]);
                s.drop = dropLoose();
                s.t = 0.f;
                s.life = rng_.range(0.22f, 0.38f);
                s.r = rng_.range(0.035f, 0.07f);
                specks_.push_back(s);
            }
        }
        hardK_ = 0.f;
        break;
    }
    case GameEvent::Clear: {
        bool cleared[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) cleared[c.y] = true;
        burst(ev.cells, ev.count, 0.f, 0.f);
        // a few specks where each block was
        for (auto& c : ev.cells)
            for (int i = 0; i < 2 && c.y >= 0; i++) {
                const vec3 w = layout::cellPos((float)c.x, (float)c.y);
                specks_.push_back({v2(w.x + rng_.range(-0.4f, 0.4f), w.y + rng_.range(-0.4f, 0.4f)),
                                   v2(rng_.range(-1.5f, 1.5f) + 0.5f * w.x, rng_.range(0.5f, 3.f)), pieceTint(c.type), 0.f,
                                   rng_.range(0.2f, 0.36f), rng_.range(0.04f, 0.09f), dropAt(c.x, c.y)});
            }
        // collapse the bookkeeping like the board
        PCell next[Game::H][Game::W];
        int dst = Game::H - 1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (cleared[y]) continue;
            for (int x = 0; x < Game::W; x++) next[dst][x] = cells_[y][x];
            dst--;
        }
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) cells_[y][x] = next[y][x];
        break;
    }
    case GameEvent::TopOut: {
        // game over: the whole stack goes onto the wall, from the top down, three rows a splash, each cell staying on
        // until its gob leaves (the board is already empty), one shape with its piece's cells
        dying_.clear();
        over_ = 14.f;
        int top = Game::H;
        for (auto& c : ev.cells) top = std::min(top, c.y);
        top = std::max(top, 0);
        for (int y = top; y < Game::H; y += 3) {
            std::vector<GameEvent::CellInfo> some;
            for (auto& c : ev.cells)
                if (c.y >= y && c.y < y + 3) some.push_back(c);
            burst(some, 2, 0.25f + (y - top) * 0.07f, 0.07f);
        }
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W)
                dying_.push_back({c.x, c.y, c.type, cells_[c.y][c.x].type == c.type ? cells_[c.y][c.x].id : -1, 0.f,
                                  0.27f + (c.y - top) * 0.07f, dropAt(c.x, c.y)});
        for (auto& row : cells_)
            for (auto& c : row) c = PCell{};
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// The play: pieces, ghost, previews, specks
// =====================================================================================================

void FluoWorld::cellInst(vec2 pos, float scale, int type, float drop, int mask, float alpha, float flash, bool ghost) {
    if (alpha <= 0.003f) return;
    const float turn = ghost ? 0.f : dropturn::of(dropBlocks_, type, drop);
    const vec3 c = now(pieceTint(type), drop);
    const float h = 0.5f * scale + 0.25f * scale; // room for the glow
    play_.push_back({{pos.x, pos.y, h, h}, {c.x, c.y, c.z, alpha}, {ghost ? 1.f : 0.f, (float)mask, 0.f, 1.f},
                     {scale, flash, turn, 0.f}});
}

void FluoWorld::buildPlay(const Game& g, float) {
    adoptUnknown(g);
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            const float age = time_ - cells_[y][x].lockT;
            const float flash = age >= 0.f && age < 0.18f ? 0.3f * (1.f - dropAt(x, y)) * (1.f - age / 0.18f) : 0.f;
            cellInst(v2(p.x, p.y), 1.f, c.type, dropAt(x, y), maskAt(g, x, y), layout::shown(p.y), flash, false);
        }
    // game over's stack, each cell until its gob leaves, swelling bright just before (joined to its piece's cells
    // still there)
    if (!dying_.empty()) {
        const Dying* at[Game::H][Game::W] = {};
        for (const Dying& d : dying_) at[d.y][d.x] = &d;
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        for (const Dying& d : dying_) {
            if (d.y < 0) continue;
            int m = 0;
            for (int i = 0; i < 8; i++) {
                const int nx = d.x + dx[i], ny = d.y + dy[i];
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H || !at[ny][nx]) continue;
                const Dying& o = *at[ny][nx];
                if (o.type == d.type && o.id == d.id) m |= 1 << i;
            }
            const vec3 p = layout::cellPos((float)d.x, (float)d.y);
            cellInst(v2(p.x, p.y), 1.f, d.type, d.drop, m, layout::shown(p.y), 0.5f * smoothstepf(d.delay - 0.15f, d.delay, d.t), false);
        }
    }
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
                cellInst(v2(w.x, w.y), 1.f, p.type, dropLoose(), pieceMask(gc, i), 0.55f, 0.f, true);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (int i = 0; i < 4; i++) {
            if (cells[i][1] < 0) continue;
            const vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
            cellInst(v2(w.x, w.y), 1.f, p.type, dropLoose(), pieceMask(cells, i), 1.f, 0.f, false);
        }
    }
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
            cellInst(pos, sc, type, dropLoose(), pieceMask(cells, i), alpha, 0.f, false);
        }
    };
    preview(g.holdType(), v2(layout::HOLD_CENTER.x, layout::HOLD_CENTER.y), layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), v2(c.x, c.y), layout::previewScale(i), 1.f);
    }
    // the well: two faint hairlines and its floor, the wall's own chalk
    {
        const vec3 c = text_;
        const float a = 0.16f;
        play_.push_back({{-5.12f, 0.f, 0.05f, 10.1f}, {c.x, c.y, c.z, a}, {4.f, 0.f, 0.f, 0.f}, {0.012f, 10.05f, 0.f, 0.f}});
        play_.push_back({{5.12f, 0.f, 0.05f, 10.1f}, {c.x, c.y, c.z, a}, {4.f, 0.f, 0.f, 0.f}, {0.012f, 10.05f, 0.f, 0.f}});
        play_.push_back({{0.f, -10.1f, 5.2f, 0.05f}, {c.x, c.y, c.z, a * 1.4f}, {4.f, 0.f, 0.f, 0.f}, {5.13f, 0.014f, 0.f, 0.f}});
    }
}

void FluoWorld::buildFlight() {
    // specks of paint flicked by the locks
    for (Speck& s : specks_) {
        s.drop = thrownAt(s.drop);
        const vec3 col = now(s.color, s.drop);
        const float a = 1.f - smoothstepf(0.5f, 1.f, s.t / s.life);
        play_.push_back({{s.p.x, s.p.y, s.r + 0.05f, s.r + 0.05f}, {col.x, col.y, col.z, a}, {3.f, 0.f, 0.f, 0.f},
                         {s.r * (1.f - 0.4f * s.t / s.life), 0.f, 0.f, 0.f}});
    }
}

// =====================================================================================================
// Text
// =====================================================================================================

// The HUD's panels (its lettering: hudLine, the host letters it).
void FluoWorld::drawHud(const std::vector<HudRect>& panels, float mul) {
    if (panels.empty()) return;
    const float bridge = saturate(bridge_.amount);
    const vec3 acc = lerp(accent_, bridge_.ink, bridge) * mul;
    const vec3 shadow = ugl::toSrgb(lerp(wallB_ * 0.5f, bridge_.color, bridge));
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

// The HUD in FLUO's typography, lettered by the host (text.hpp): Syne, wide and a little wild, in chalk white on the
// wall; the section, the notices and the celebrations in the variant's accent paint. Each line sits on a soft
// shadow of the wall, so it reads over the paint.
void FluoWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* syne = text::font(FONT_SYNE);
    const float bridge = saturate(bridge_.amount);
    const vec3 ink = ugl::toSrgb(lerp(text_, bridge_.ink, bridge) * hudMul_);
    const vec3 acc = ugl::toSrgb(lerp(accent_, bridge_.ink, bridge) * hudMul_);
    const float s = height_ / 1080.f;
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a bias on the old distance field (8 px of spread at 64 px), in em
    constexpr float BIAS = 255.f / 16.f / 64.f;
    float bias = 0.02f;
    auto put = [&](const std::string& t, float size, float track, float dy, const vec3& c, float a, float b) {
        out.add(t, syne, size, c, track / size, saturate(a));
        out.dy = dy;
        bias = b;
    };
    switch (h.role) {
    case HUD_WORLD: {
        // the name in the accent, the variant smaller in chalk after it
        std::string name, var;
        text::splitWorld(h.text, name, var);
        const float sz = base * 1.0f, tr = base * 0.1f, vsz = base * 0.75f, vtr = base * 0.12f;
        const float a = saturate(0.35f + h.alpha * 1.6f);
        put(name, sz, tr, 0.f, acc, a, 0.06f);
        if (!var.empty()) {
            out.add("", syne, base, acc, (base * 0.8f - tr) / base); // the gap
            // its cap line (sz - vsz) * 0.75 lower (Syne's capitals: 0.542 of its size)
            out.add(var, syne, vsz, ink, vtr / vsz, a * 0.8f).dy = (0.75f - 0.542f) * (sz - vsz);
        }
        break;
    }
    case HUD_TITLE: put(h.text, base * 1.05f, 0.f, 0.f, ink, h.alpha * 1.3f, 0.05f); break;
    case HUD_INFO: put(h.text, base * 0.78f, base * 0.05f, 0.f, ink, alpha * 0.7f, 0.02f); break;
    case HUD_SECTION: put(h.text, base * 1.0f, base * 0.2f, 0.f, acc, 0.2f + h.alpha * 1.9f, 0.06f); break;
    case HUD_LABEL: put(h.text, base * 0.68f, base * 0.24f, 0.f, ink, alpha * 0.6f, 0.02f); break;
    case HUD_VALUE: put(h.text, base * 1.05f, base * 0.02f, 0.f, ink, alpha, 0.05f); break;
    case HUD_NOTICE: put(h.text, base * 1.0f, base * 0.06f, 0.f, acc, alpha, 0.05f); break;
    case HUD_TOAST: put(h.text, base * 1.3f, base * 0.12f, -base * 0.1f, acc, alpha, 0.07f); break;
    case HUD_TOAST_SUB: put(h.text, base * 0.85f, base * 0.1f, 0.f, ink, alpha, 0.03f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(h.text, base * 1.1f, base * 0.08f, -base * 0.1f, ink, alpha, 0.05f);
        else put(h.text, base * 0.85f, base * 0.03f, 0.f, h.accent ? acc : ink, alpha, 0.02f);
        break;
    default: put(h.text, base * 0.82f, base * 0.02f, 0.f, h.accent ? acc : ink, alpha, 0.02f); break;
    }
    // a soft shadow of the wall under the letters (bias .24, softness .3 on the old field), then the fill
    out.look.weight = bias * BIAS;
    out.look.shadow = ugl::toSrgb(lerp(wallB_ * 0.5f, bridge_.color, bridge));
    out.look.shadowA = 0.8f;
    out.look.shadowW = 0.24f * BIAS;
    out.look.shadowSoft = 0.3f * BIAS;
}

// =====================================================================================================
// Frame
// =====================================================================================================

void FluoWorld::render(const Frame& f, GLuint fbo) {
    if (lattice_.tex2) lattice_.bind();
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    const VariantDef& d = VARIANTS[variant_];
    {
        const float k = palSet_ ? 1.f - std::exp(-dt * 1.2f) : 1.f;
        palSet_ = true;
        wallA_ = lerp(wallA_, ugl::toLinear(hex(d.wallA)), k);
        wallB_ = lerp(wallB_, ugl::toLinear(hex(d.wallB)), k);
        uvTint_ = lerp(uvTint_, ugl::toLinear(hex(d.uv)), k);
        text_ = lerp(text_, ugl::toLinear(hex(d.text)), k);
        accent_ = lerp(accent_, ugl::toLinear(hex(d.accent)), k);
        for (int i = 0; i < 7; i++) piece_[i] = lerp(piece_[i], ugl::toLinear(hex(d.piece[i])), k);
    }
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.4f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    const float bridge = saturate(bridge_.amount);

    // a change of world arrives on a clean wall
    if (bridge_.entering && bridge > 0.9f && !cleanedForEntry_) { clearPaint(); cleanedForEntry_ = true; }
    if (bridge < 0.01f) cleanedForEntry_ = false;

    // the setup: the lamp comes up on the clean wall; the teardown: the lamp goes, the painting glows a last time
    const float roomOn = lerpf(0.12f, 1.f, smoothstepf(0.f, 0.6f, f.setup)), uvOn = smoothstepf(0.f, 0.45f, f.teardown);

    if (!f.paused) {
        time_ += dt * lerpf(1.f, 0.35f, slow_);
        if (lvT_ < 1.f) {
            lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
            lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
        }
        light_ = approach(light_, 0.80f + 0.14f * smoothstepf(0.f, 1.f, lv_) + 0.16f * smoothstepf(1.f, 2.f, lv_), 0.8f, dt);
        bpm_ = music.hasSong ? music.bpm : bpm_;
        const bool playing = !f.dim && !f.bare;
        if (move_.move(inDrop_, music, playing, dt)) {
            // how bare the wall is, as the drop comes
            float have[2] = {0.f, 0.f};
            for (const Mark& m : marks_)
                if (clock_ - m.birth < 40.f) have[layout::compact ? m.p.y > viewC_.y : m.p.x > 0.f] += std::min(m.r, 3.f);
            for (int k = 0; k < 2; k++) lackTo_[k] = 1.f - smoothstepf(2.5f, 8.f, have[k]);
            if (stay_ <= 0.f) for (int k = 0; k < 2; k++) lack_[k] = lackTo_[k];
            for (int i = 0; i < 3; i++) waveT_[i] = -1.f;
            waves_ = 0;
        }
        for (int k = 0; k < 2; k++) lack_[k] = approach(lack_[k], lackTo_[k], 1.5f, dt);
        stay_ = std::max(move_.s, stay_ - dt / 26.f);
        const float bar = 240.f / std::clamp(bpm_, 60.f, 200.f);
        if (move_.on) {
            // its waves: one on the hit, fast, then one on each bar
            const double beat = music.hasSong ? music.beat : (double)(dropT_ * bpm_ / 60.f);
            const bool hit = waves_ == 0;
            if (hit) hitBeat_ = std::floor(beat + 0.5);
            else if (beat < hitBeat_ - 1.0) hitBeat_ = std::floor(beat) - 4.0 * waves_ + 4.0; // (a seek)
            if (hit || beat >= hitBeat_ + 4.0 * waves_) waveT_[waves_++ % 3] = 0.f;
            dropT_ += dt;
        }
        for (int i = 0; i < 3; i++)
            if (waveT_[i] >= 0.f) waveT_[i] += dt;
        wave_[3] = 0.f;
        for (int i = 0; i < 3; i++) {
            const float reach = 1.35f * len2(viewH_), T = i == 0 && waves_ <= 3 ? 0.80f * bar : 0.90f * bar, u = waveT_[i] / T;
            wave_[i] = waveT_[i] < 0.f ? 0.f : reach * (u < 1.f ? 1.f - (1.f - u) * (1.f - u) : 1.f) + std::max(0.f, u - 1.f) * 0.4f * reach;
            wave_[3] = std::max(wave_[3], wave_[i]);
        }
        if (waves_ > 3) wave_[3] = 1e3f;
        for (Speck& s : specks_) {
            s.t += dt;
            s.v.y -= 14.f * dt;
            s.p.x += s.v.x * dt;
            s.p.y += s.v.y * dt;
        }
        specks_.erase(std::remove_if(specks_.begin(), specks_.end(), [](const Speck& s) { return s.t >= s.life; }), specks_.end());
        updatePaint(dt);
        if (over_ > 0.f) { // a game over's paint is not kept long
            over_ -= dt;
            if (over_ < 12.f) clock_ += dt * 9.f;
        }
        if (wipe_ > 0.f) { // a new song: what is there ages at once
            wipe_ -= dt;
            clock_ += dt * STAIN / 3.f;
        }
    }

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);

    // ---- The wall (once per size and variant; a new variant's comes through the last one).
    if (wallDirty_ || wallKind_ != d.kind) {
        if (!wallDirty_ && wallKind_ >= 0) { wallCur_ = 1 - wallCur_; wallMix_ = 0.f; }
        wallKind_ = d.kind;
        wallDirty_ = false;
        wall_[wallCur_].bind();
        glUseProgram(progWall_);
        set4f(progWall_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
        set2f(progWall_, "uRes", (float)width_, (float)height_);
        set1i(progWall_, "uKind", wallKind_);
        ugl::drawFullscreen();
        glBindTexture(GL_TEXTURE_2D, wall_[wallCur_].tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    wallMix_ = std::min(1.f, wallMix_ + dt / 2.f);

    // ---- The paint: cleaned; what is still laid for good; the rest drawn wet.
    if (cleared_) {
        glClearColor(0.f, 0.f, 0.f, 0.f);
        for (int i = 0; i < 2; i++) {
            paint_[i].bind();
            glClear(GL_COLOR_BUFFER_BIT);
            coat_[i].bind();
            glClear(GL_COLOR_BUFFER_BIT);
        }
        cleared_ = false;
        glowDirty_ = true;
        clock_ = 0.f;
        hiddenDue_ = true;
    }
    if (!f.paused && laidT_ < 1.f) {
        laidT_ = std::min(1.f, laidT_ + dt / 0.6f);
        if (laidT_ >= 1.f) laid_.clear();
    }
    if (hiddenDue_) { layHidden(); hiddenDue_ = false; }
    if (laidT_ >= 1.f) {
        // a splash is laid once all of it is still, and soon no other one still moving touches it (they are one liquid)
        std::vector<const Splash*> done;
        float age = LIFE.x;
        std::vector<char> go(splashes_.size(), 0), over(splashes_.size(), 0);
        for (size_t i = 0; i < splashes_.size(); i++) {
            const Splash& a = splashes_[i];
            over[i] = (wipe_ > 0.f || (over_ > 0.f && over_ < 12.f)) && a.t > 0.8f; // (sinking at once: laid, whatever still runs)
            go[i] = a.t >= a.end || over[i];
        }
        for (bool again = true; again;) {
            again = false;
            for (size_t i = 0; i < splashes_.size(); i++)
                for (size_t j = 0; go[i] && j < splashes_.size(); j++)
                    if (!go[j] && !over[i] && splashes_[i].t < splashes_[i].end + 2.f && touch(splashes_[i], splashes_[j])) { go[i] = 0; again = true; }
        }
        for (size_t i = 0; i < splashes_.size(); i++)
            if (go[i]) { done.push_back(&splashes_[i]); age = std::min(age, splashes_[i].t); }
        if (!done.empty()) {
            lay(done, clock_ - age);
            std::vector<Splash> left;
            for (size_t i = 0; i < splashes_.size(); i++)
                (go[i] ? laid_ : left).push_back(std::move(splashes_[i]));
            splashes_.swap(left);
            laidT_ = 0.f;
            glowDirty_ = true;
        }
    }
    {
        wet2_.clear();
        // the gobs in flight, drawn out along their way, a drop behind each: under the well and the HUD like all the paint
        for (const Fly& fl : flies_) {
            const float u = (fl.t - fl.delay) / fl.dur;
            if (u < 0.f || u >= 1.f) continue;
            auto at = [&](float x) {
                const float w = 1.f - x;
                return v2(w * w * fl.a.x + 2.f * w * x * fl.ctrl.x + x * x * fl.b.x, w * w * fl.a.y + 2.f * w * x * fl.ctrl.y + x * x * fl.b.y);
            };
            const vec3 col = now(fl.color, fl.drop);
            const float sd = 40.f * fl.color.c.x + 23.f * fl.color.c.y + 71.f * fl.color.c.z;
            auto put = [&](float x0, float x1, float r0, float r1) {
                const vec2 a = at(x0), b = at(x1);
                wet2_.push_back({{a.x, a.y, b.x, b.y}, {r0, r1, 0.15f, sd}, {col.x, col.y, col.z, 0.f}, {}});
            };
            const float tail = 0.24f * smoothstepf(0.f, 0.3f, u);
            put(std::max(0.f, u - tail * 0.45f), u, fl.r * 0.45f, fl.r);
            put(std::max(0.f, u - tail), std::max(0.f, u - tail * 0.45f), fl.r * 0.12f, fl.r * 0.45f);
            if (u > tail + 0.08f) put(u - tail - 0.06f, u - tail - 0.05f, fl.r * 0.2f, fl.r * 0.24f);
        }
        // (over them, the splashes, in the order they came)
        const std::vector<Inst> flying = wet2_;
        std::vector<const Splash*> all;
        for (const Splash& s : splashes_) all.push_back(&s);
        buildWet(all, wet_);
        wet_.insert(wet_.end(), flying.begin(), flying.end());
        if (!wet_.empty()) { drawField(field_, wet_); glowDirty_ = true; }
        if (laidT_ < 1.f) {
            for (const Splash& s : laid_) all.push_back(&s);
            std::sort(all.begin(), all.end(), [](const Splash* a, const Splash* b) { return a->id < b->id; });
            buildWet(all, wet2_);
            wet2_.insert(wet2_.end(), flying.begin(), flying.end());
            drawField(field2_, wet2_);
        }
    }

    // ---- Its light on the wall: small, blurred.
    if (glowDirty_ || move_.s > 0.f || clock_ - glowAt_ > 0.25f) {
        glow_[0].bind();
        glUseProgram(progGlow_);
        setPaintTextures(progGlow_, !wet_.empty());
        set2f(progGlow_, "uStep", 1.f / glow_[0].w, 1.f / glow_[0].h);
        set2f(progGlow_, "uLife", LIFE.x, LIFE.y);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, hidden_[0].tex);
        set1i(progGlow_, "uHidden", 3);
        glActiveTexture(GL_TEXTURE0);
        set1f(progGlow_, "uUpright", layout::compact ? 1.f : 0.f);
        set2f(progGlow_, "uLack", lack_[0], lack_[1]);
        set1f(progGlow_, "uFlare", smoothstepf(0.f, 1.f, move_.s));
        ugl::drawFullscreen();
        glUseProgram(progBlur_);
        set1i(progBlur_, "uTex", 0);
        const float reach = 3.4f / 7.f / (2.f * viewH_.y); // (board units, a seventh each tap)
        for (int i = 0; i < 2; i++) {
            glow_[1 - i].bind();
            glBindTexture(GL_TEXTURE_2D, glow_[i].tex);
            set2f(progBlur_, "uDir", i ? 0.f : reach * viewH_.y / viewH_.x, i ? reach : 0.f);
            ugl::drawFullscreen();
        }
        if (move_.s > 0.f) { // the drop: it floods the wall far around
            const float far = 9.5f / 7.f / (2.f * viewH_.y);
            for (int i = 0; i < 2; i++) {
                flood_[i].bind();
                glBindTexture(GL_TEXTURE_2D, i ? flood_[0].tex : glow_[0].tex);
                set2f(progBlur_, "uDir", i ? 0.f : far * viewH_.y / viewH_.x, i ? far : 0.f);
                ugl::drawFullscreen();
            }
        }
        glowDirty_ = false;
        glowAt_ = clock_;
    }

    // ---- The wall and its paint.
    const float dark = std::max(smoothstepf(0.f, 1.f, move_.s), uvOn) * (1.f - bridge);
    if (!f.paused) lampT_ += dt;
    const vec3 lamp(viewC_.x + viewH_.x * 0.85f * std::sin(lampT_ * 0.09f + 1.3f),
                    viewC_.y + viewH_.y * (0.45f + 0.45f * std::sin(lampT_ * 0.061f + 0.4f)), 6.f);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progComp_);
    setPaintTextures(progComp_, !wet_.empty());
    const GLuint more[6] = {wall_[wallCur_].tex, wall_[1 - wallCur_].tex, glow_[0].tex, hidden_[0].tex, hidden_[1].tex, flood_[1].tex};
    const char* names[6] = {"uWall", "uWall2", "uGlowTex", "uHidden", "uHiddenCoat", "uFlood"};
    for (int i = 0; i < 6; i++) {
        glActiveTexture(GL_TEXTURE3 + i);
        glBindTexture(GL_TEXTURE_2D, more[i]);
        set1i(progComp_, names[i], 3 + i);
    }
    glActiveTexture(GL_TEXTURE0);
    set1f(progComp_, "uWallMix", smoothstepf(0.f, 1.f, wallMix_));
    set1f(progComp_, "uWallLod", std::max(0.f, std::log2(0.11f / px_)));
    set2f(progComp_, "uTexel", 1.f / width_, 1.f / height_);
    set3f(progComp_, "uLamp", lamp);
    set3f(progComp_, "uWallA", wallA_);
    set3f(progComp_, "uWallB", wallB_);
    set3f(progComp_, "uUvTint", uvTint_);
    set1f(progComp_, "uLight", light_ * (1.f - 0.15f * slow_) * roomOn);
    set1f(progComp_, "uDark", dark);
    const float flare = smoothstepf(0.f, 1.f, move_.s) * (1.f - bridge);
    set1f(progComp_, "uFlare", flare);
    set4f(progComp_, "uWaves", wave_[0], wave_[1], wave_[2], wave_[3]);
    {
        float how[3];
        for (int i = 0; i < 3; i++) how[i] = waveT_[i] < 0.f ? 0.f : i == 0 && waves_ <= 3 ? 1.4f : 1.f; // (the hit's own, stronger)
        set3f(progComp_, "uWaveHow", vec3(how[0], how[1], how[2]));
    }
    set1f(progComp_, "uUpright", layout::compact ? 1.f : 0.f);
    set2f(progComp_, "uWaveFrom", 0.f, viewC_.y - viewH_.y * 0.9f);
    set1f(progComp_, "uStay", stay_ * (1.f - bridge));
    set2f(progComp_, "uLack", lack_[0], lack_[1]);
    set1f(progComp_, "uShiver", 0.16f * move_.s * (move_.on ? 1.f : 0.8f));
    set1f(progComp_, "uTime", time_);
    set4f(progComp_, "uLife", LIFE.x, LIFE.y, LIFE.y, STAIN);
    set1f(progComp_, "uSlow", slow_ * (1.f - dark));
    set4f(progComp_, "uWell", 0.f, 0.f, 5.f, 10.f);
    set1f(progComp_, "uPanel", f.bare ? 0.f : 1.f);
    set1f(progComp_, "uColHold", layout::compact ? 0.95f : 0.80f);
    set4f(progComp_, "uColL", layout::LEFT_COLUMN[0], layout::LEFT_COLUMN[1], layout::LEFT_COLUMN[2], layout::LEFT_COLUMN[3]);
    set4f(progComp_, "uColR", layout::RIGHT_COLUMN[0], layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[3]);
    {
        // the HUD's lines (as the host letters them), as board rects: the paint is held back under them
        float rects[32 * 4];
        int n = 0;
        for (size_t i = 0; f.hudBoxes && i < f.hud.size() && i < f.hudBoxes->size(); i++) {
            const HudText& h = f.hud[i];
            if (n >= 32) break;
            if (h.alpha <= 0.05f || h.text.empty()) continue;
            const vec4& b = (*f.hudBoxes)[i];
            const float size = h.scale * 12.f * 1.1f;
            const float x0 = b.x - size * 0.5f, x1 = b.z + size * 0.5f;
            const float y0 = b.y - size * 0.25f, y1 = std::max(b.w, b.y + size * 1.05f);
            rects[n * 4 + 0] = viewC_.x + (x0 / width_ * 2.f - 1.f) * viewH_.x;
            rects[n * 4 + 1] = viewC_.y + (1.f - y1 / height_ * 2.f) * viewH_.y;
            rects[n * 4 + 2] = viewC_.x + (x1 / width_ * 2.f - 1.f) * viewH_.x;
            rects[n * 4 + 3] = viewC_.y + (1.f - y0 / height_ * 2.f) * viewH_.y;
            n++;
        }
        if (n > 0) glUniform4fv(ugl::U(progComp_, "uText"), n, rects);
        set1i(progComp_, "uTextN", n);
    }
    set1f(progComp_, "uBridge", smoothstepf(0.f, 1.f, bridge));
    set3f(progComp_, "uBridgeColor", bridge_.color);
    set1f(progComp_, "uDim", dimT_);
    set1f(progComp_, "uFade", saturate(f.fade));
    if (laidT_ < 1.f) { // the paint just laid: the image before it, then this one through it
        setPaintTextures(progComp_, true, true);
        ugl::drawFullscreen();
        setPaintTextures(progComp_, !wet_.empty());
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
        glBlendColor(0.f, 0.f, 0.f, smoothstepf(0.f, 1.f, laidT_));
    }
    ugl::drawFullscreen();
    glDisable(GL_BLEND);

    // ---- The play, over the wall.
    const float mul = (1.f - 0.55f * dimT_) * saturate(f.fade);
    play_.clear();
    buildFlight(); // (under the pieces)
    if (!f.bare) buildPlay(game, time_); // a break: no stack, previews or well lines
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    if (!play_.empty()) {
        glUseProgram(progPlay_);
        dropturn::from(progPlay_, dropBlocks_, [&](int i, float k) { return now(pieceTint(i), k); });
        setMat(progPlay_, "uVP", vp_);
        set1f(progPlay_, "uPx", px_);
        set1f(progPlay_, "uMul", mul);
        set1f(progPlay_, "uBridge", smoothstepf(0.f, 1.f, bridge));
        set3f(progPlay_, "uBridgeInk", bridge_.ink);
        glBindVertexArray(instVao_);
        glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
        glBufferData(GL_ARRAY_BUFFER, play_.size() * sizeof(Inst), play_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)play_.size());
    }
    hudMul_ = mul;
    if (!f.bare) drawHud(f.panels, mul);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_fluo() {
    static const WorldEntry e{
        "FLUO", "fluorescent paint splashed on a dark wall", [] { return std::unique_ptr<World>(new FluoWorld()); },
        // Energetic, punchy songs with drops suit it best (the blacklight); slow, airy ones less.
        [](const SongLook& l) {
            return 0.55f + 0.3f * smoothstepf(95.f, 130.f, l.bpm) + 0.3f * l.dynamics + 0.2f * l.bassWeight;
        },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
