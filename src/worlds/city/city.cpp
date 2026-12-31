// CITY: a dark city at night, the well the front of a skyscraper.
//
// We look across at a tall tower through a shift lens (the board's plane keeps the layout's pixels) from a little to its
// left: its side, its stepped crown, an avenue running away under us, the other towers black against an almost black
// sky, a window lit here and there, amber or white, that goes on or off now and then. The well's tower is the one
// place with colour: each cell is a window (a pier, a sill, a deep reveal, a framed pane, a room behind it traced per
// pixel), and a piece lights its rooms. A light is always in a window: a falling piece goes from floor to floor. A
// cleared floor goes dark from the middle, and its light runs up the tower's corners to the crown.
// It is one more tower of the avenue: the same boxes, shader, windows, light and air as its neighbours, a wall between
// it and the next house, a plain base of dark stone on the pavement. Only its lit windows are drawn apart, over the
// finished picture, cut on whole pixels: a room throws nothing outside its own opening. In a chorus a few more windows
// of the city light on each beat, for two; never the well's. No lamp is lit behind the HUD's columns.
//
// The drop has one idea: every window of the city goes out, and what is left of the towers is the outline of their
// fronts, thin lines of light in the night's own colour, the well's a little fainter. The windows go out one after the
// other over the last second before it (MusicState::toDrop), the outlines light on its first beat. On each beat a light
// climbs some of them; they turn a few degrees, slowly. Nothing else.
#include "worlds/city/city.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "layout.hpp"
#include "worlds/city/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
vec3 lin(unsigned v) { return ugl::toLinear(hex(v)); }
float ease(float a, float b, float x) { return smoothstepf(a, b, x); }
float hashf(float n) { const float v = std::sin(n * 12.9898f) * 43758.5453f; return v - std::floor(v); }

struct VariantDef {
    const char* name;
    unsigned skyTop, skyMid, skyHor, disc, hazeLow, hazeHigh, amb, moon, glowA, glowB; // glow: the streets', either side
    float ambK, moonK, glowK;
    vec3 discAt; float discR;
    unsigned stone[5], steel, crown, line, warm[5]; // line: the towers' edges in a drop
    unsigned front, frontSteel, flood;              // the well's tower: its stone, its steel, its lights
    unsigned ink, accent, veil;
    float haze, mist, stars, cloud, rain, snow, wet, lit, exposure, sat, bloom, style;
};
const VariantDef VARIANTS[] = {
    // the last blue of the evening low in the sky
    {"BLUE HOUR", 0x02050f, 0x081a4a, 0x1e3468, 0xfff0d0, 0x070b18, 0x030612, 0x4a68c8, 0x9ab4ff, 0xffa060, 0xff8870,
     0.034f, 0.012f, 0.030f, {15.6f, 9.4f, 0.f}, 0.0f,
     {0x8f93b8, 0x8a8a9c, 0x6f7eae, 0x8088a0, 0x7a8cb0}, 0x8fa4d8, 0xffc890, 0x7ab8ff, {0xffb060, 0xffc888, 0xff9a50, 0xffe4c0, 0xe0ecff},
     0xa2a4c8, 0x9fb2e8, 0xffc080,
     0xeef0fa, 0xffc46a, 0x03050f,
     0.0060f, 0.0030f, 0.25f, 0.5f, 0.f, 0.f, 0.25f, 0.050f, 1.10f, 1.10f, 0.8f, 0.f},
    // black and gold, the moon behind the towers
    {"MIDNIGHT", 0x010103, 0x04060e, 0x14110f, 0xf2e6c8, 0x070606, 0x030408, 0x5a6080, 0xd8dcf0, 0xffa848, 0xff9850,
     0.028f, 0.021f, 0.030f, {-12.3f, 8.3f, 0.f}, 0.032f,
     {0xa89c88, 0x8c8478, 0x9a8c78, 0x7c7c84, 0xb0a288}, 0xc0a878, 0xffc060, 0xffb84c, {0xffb04a, 0xffc470, 0xff9a40, 0xffe0a4, 0xfff2d8},
     0xb4aa98, 0xd8bc84, 0xffb858,
     0xf6eedc, 0xffbe50, 0x040405,
     0.0050f, 0.0026f, 0.60f, 0.35f, 0.f, 0.f, 0.20f, 0.050f, 1.12f, 1.08f, 0.8f, 0.f},
    // rain on glass towers, a breath of magenta low over the streets
    {"RAIN", 0x030208, 0x100720, 0x40164e, 0xe8dcff, 0x0b0612, 0x05040e, 0x5a60a8, 0x90a8ff, 0xff70b0, 0x60b8f0,
     0.034f, 0.009f, 0.028f, {15.6f, 9.4f, 0.f}, 0.0f,
     {0x4a5c94, 0x3c5088, 0x5a5c98, 0x3a6090, 0x54508c}, 0x9cc4f4, 0xff8cc8, 0xff62b4, {0xffb870, 0xffd8a8, 0xffa458, 0xffe8d0, 0xd8f0ff},
     0x6a80b4, 0xb8d8ff, 0x8cd4f0,
     0xeceefa, 0xff8ccc, 0x05040c,
     0.0064f, 0.0050f, 0.f, 0.6f, 1.f, 0.f, 0.9f, 0.055f, 1.12f, 1.10f, 0.85f, 1.f},
    // fog, a dark green, the far towers lost in it
    {"FOG", 0x020806, 0x061612, 0x12342b, 0xe0f0e4, 0x071612, 0x040e0c, 0x4c8478, 0xa8f0d8, 0xffc880, 0x80e0b8,
     0.031f, 0.009f, 0.028f, {-12.3f, 8.3f, 0.f}, 0.024f,
     {0x7c9c94, 0x84908a, 0x5c8488, 0x80907c, 0x6c9490}, 0xa0dccc, 0xffd890, 0x7cf0c4, {0xffbc68, 0xffd494, 0xffa858, 0xfff0c8, 0xe0fff0},
     0x90b0a6, 0xb4e4d4, 0xffd090,
     0xeaf6f0, 0xffcc70, 0x030a08,
     0.0100f, 0.0160f, 0.f, 0.35f, 0.f, 0.f, 0.35f, 0.050f, 1.08f, 1.10f, 0.9f, 0.f},
    // snow falling through the lamplight, brick towers
    {"SNOWFALL", 0x04040c, 0x0c0d22, 0x23213c, 0xfff0f0, 0x0c0c1a, 0x060713, 0x7078c0, 0xb8c0ff, 0xffb070, 0xffa090,
     0.034f, 0.012f, 0.028f, {15.6f, 9.4f, 0.f}, 0.0f,
     {0xa06468, 0x8a5a68, 0xa87468, 0x74648c, 0x966c74}, 0xc0b8e0, 0xffcc90, 0xffe2c4, {0xffb058, 0xffc880, 0xff9c50, 0xffe4b8, 0xffd4a8},
     0xa87880, 0xe0d4f0, 0xffc488,
     0xf2f0fa, 0xffc87c, 0x06060f,
     0.0066f, 0.0050f, 0.f, 0.5f, 0.f, 1.f, 0.25f, 0.060f, 1.08f, 1.08f, 0.85f, 0.f},
};
// The lights of the rooms, one for each piece (I O T S Z J L), from warm to cool, and how bright each: teal, warm white,
// violet, soft green, orange-red, ice blue, amber.
const unsigned LIGHTS[7] = {0x2ea8ae, 0xffe0ac, 0x9b74d4, 0xa6be50, 0xe04c2e, 0x98ccf4, 0xf59a30};
const float BRIGHT[7] = {0.80f, 0.95f, 0.78f, 0.75f, 0.90f, 0.85f, 0.90f};
vec3 roomLight(int type) { return lin(LIGHTS[type]) * (1.75f * BRIGHT[type]); }

constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

const vec3 EYE(-13.f, 4.f, 33.f);      // before the board, to its left: the tower shows its side, the avenue runs under us
constexpr float GROUND = -11.f; // (the board's floors are the tower's: a ground floor under them)
constexpr float AVENUE = -13.3f, ROAD = 3.3f; // the avenue's middle, half its width
constexpr int LINES = 13; // the towers whose edges are lit in a drop: the first of the plan
constexpr float RIVER0 = -96.f, RIVER1 = -130.f;

} // namespace

// =====================================================================================================
// GL
// =====================================================================================================

namespace {
struct V { vec3 p, n; };
void tri(std::vector<V>& o, const vec3& a, const vec3& b, const vec3& c, const vec3& out) {
    vec3 n = normalize(cross(b - a, c - a));
    if (dot(n, out) < 0.f) n = n * -1.f;
    o.push_back({a, n}); o.push_back({b, n}); o.push_back({c, n});
}
void quad(std::vector<V>& o, const vec3& a, const vec3& b, const vec3& c, const vec3& d, const vec3& out) {
    tri(o, a, b, c, out);
    tri(o, a, c, d, out);
}
// x, z -1..1 and y 0..1, its walls cut in n (a tower that wrings itself bends there)
void makeBox(std::vector<V>& o, int n) {
    const vec3 q[4] = {{-1, 0, 1}, {1, 0, 1}, {1, 0, -1}, {-1, 0, -1}}, out[4] = {{0, 0, 1}, {1, 0, 0}, {0, 0, -1}, {-1, 0, 0}};
    for (int s = 0; s < 4; s++)
        for (int i = 0; i < n; i++) {
            const vec3 a(0, (float)i / n, 0), b(0, (float)(i + 1) / n, 0);
            quad(o, q[s] + a, q[(s + 1) % 4] + a, q[(s + 1) % 4] + b, q[s] + b, out[s]);
        }
    const vec3 up(0, 1, 0);
    quad(o, q[0] + up, q[1] + up, q[2] + up, q[3] + up, up);
}
void makePyramid(std::vector<V>& o) {
    const vec3 A(-1, 0, -1), B(1, 0, -1), C(1, 0, 1), D(-1, 0, 1), T(0, 1, 0);
    tri(o, D, C, T, {0, .5f, 1}); tri(o, C, B, T, {1, .5f, 0}); tri(o, A, D, T, {-1, .5f, 0}); tri(o, B, A, T, {0, .5f, -1});
}
template <class R> void makeTurned(std::vector<V>& o, int n, int m, R radius) {
    for (int j = 0; j < m; j++)
        for (int i = 0; i < n; i++) {
            auto P = [&](int a, int b) { const float t = (float)b / m, r = radius(t), u = TAU * a / n; return vec3(r * std::cos(u), t, r * std::sin(u)); };
            auto N = [&](int a, int b) {
                const float t = clampf((float)b / m, 0.02f, 0.98f), u = TAU * a / n, k = (radius(t - 0.02f) - radius(t + 0.02f)) / 0.04f;
                return normalize(vec3(std::cos(u), k, std::sin(u)));
            };
            const V a{P(i, j), N(i, j)}, b{P(i + 1, j), N(i + 1, j)}, c{P(i + 1, j + 1), N(i + 1, j + 1)}, d{P(i, j + 1), N(i, j + 1)};
            for (const V& v : {a, b, c, a, c, d}) o.push_back(v);
        }
}
GLuint dataTexture(GLenum internal, int w, int h) {
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, GL_RGBA, internal == GL_RGBA8 ? GL_UNSIGNED_BYTE : GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
mat4 inverse(const mat4& M) {
    float a[4][8];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) { a[i][j] = M.at(i, j); a[i][j + 4] = i == j ? 1.f : 0.f; }
    for (int i = 0; i < 4; i++) {
        int p = i;
        for (int j = i + 1; j < 4; j++) if (std::fabs(a[j][i]) > std::fabs(a[p][i])) p = j;
        for (int j = 0; j < 8; j++) std::swap(a[i][j], a[p][j]);
        const float q = 1.f / a[i][i];
        for (int j = 0; j < 8; j++) a[i][j] *= q;
        for (int r = 0; r < 4; r++) if (r != i) { const float m = a[r][i]; for (int j = 0; j < 8; j++) a[r][j] -= m * a[i][j]; }
    }
    mat4 o{};
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) o.at(i, j) = a[i][j + 4];
    return o;
}
} // namespace

bool CityWorld::init(int width, int height) {
    namespace s = city;
    const std::string c = s::COMMON, w = c + s::WINDOW;
    std::string vs = c + s::THING_VS;
    if (gfx::light()) {
        vs.insert(vs.find('\n') + 1, "#define FIRST\n");
        std::string cut = s::THING_DEPTH_FS;
        cut.insert(cut.find('\n') + 1, "#define MIRROR\n");
        progDepth_ = ugl::program(vs.c_str(), s::THING_DEPTH_FS, "city depth");
        progMirrorDepth_ = ugl::program(vs.c_str(), cut.c_str(), "city depth upside down");
    }
    auto fsOf = [&](std::string f) { return progDepth_ ? f.insert(f.find('\n') + 1, "#define FIRST\n") : f; };
    progThing_ = ugl::program(vs.c_str(), fsOf(w + s::THING_FS).c_str(), "city towers");
    // (what shows upside down is cut at the ground, a program of its own: one that may drop a pixel is run on those
    // hidden too)
    std::string mirrored = w + s::THING_FS;
    mirrored.insert(mirrored.find('\n') + 1, std::string("#define MIRROR\n") + (progDepth_ ? "#define EARLY_DEPTH\n#define FIRST\n" : ""));
    progMirror_ = ugl::program(vs.c_str(), mirrored.c_str(), "city towers upside down");
    progSky_ = ugl::program(s::SKY_VS, (c + s::SKY_FS).c_str(), "city sky");
    progGround_ = ugl::program(s::GROUND_VS, (c + s::GROUND_FS).c_str(), "city streets");
    progTower_ = ugl::program(s::TOWER_VS, (w + s::TOWER_FS).c_str(), "city front");
    progCell_ = ugl::program(s::CELL_VS, (w + s::CELL_FS).c_str(), "city previews");
    progDot_ = ugl::program(s::DOT_VS, s::DOT_FS, "city lights");
    progDown_ = ugl::program(ugl::FULLSCREEN_VS, s::DOWN_FS, "city bloom");
    progBlur_ = ugl::program(ugl::FULLSCREEN_VS, s::BLUR_FS, "city blur");
    progFinal_ = ugl::program(ugl::FULLSCREEN_VS, s::FINAL_FS, "city final");
    progRing_ = ugl::program(s::TOWER_VS, s::RING_FS, "city gauge");
    progPlain_ = ugl::program(s::TOWER_VS, s::PLAIN_FS, "city bridge");

    std::vector<V> m;
    auto shape = [&](Shape k, auto make) { first_[k] = (int)m.size(); make(m); count_[k] = (int)m.size() - first_[k]; };
    shape(BLOCK, [](std::vector<V>& o) { makeBox(o, 24); });
    shape(BOX, [](std::vector<V>& o) { makeBox(o, 1); });
    shape(PYRAMID, makePyramid);
    shape(CONE, [](std::vector<V>& o) { makeTurned(o, 10, 1, [](float t) { return 1.f - t; }); });
    shape(DOME, [](std::vector<V>& o) { makeTurned(o, 20, 8, [](float t) { return std::sqrt(std::max(0.f, 1.f - t * t)); }); });
    shape(TREE, [](std::vector<V>& o) { makeTurned(o, 10, 6, [](float t) { return 1.05f * std::pow(std::max(0.f, std::sin(PI * std::pow(t, 0.62f))), 0.75f); }); });
    for (GLuint* b : {&shapeVbo_, &instVbo_, &dotVbo_}) glGenBuffers(1, b);
    for (GLuint* a : {&thingVao_, &dotVao_, &cellVao_, &emptyVao_}) glGenVertexArrays(1, a);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, m.size() * sizeof(V), m.data(), GL_STATIC_DRAW);
    auto four = [&](GLuint vao, int n) {
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, dotVbo_);
        for (int i = 0; i < n; i++) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, n * 16, (void*)(size_t)(i * 16));
            glVertexAttribDivisor(i, 1);
        }
    };
    four(dotVao_, 3);
    four(cellVao_, 2);
    glBindVertexArray(0);
    cellsTex_ = dataTexture(GL_RGBA16F, Game::W, Game::H);
    linksTex_ = dataTexture(GL_RGBA16F, Game::W, Game::H);
    low_ = gfx::effectsLow();
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void CityWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f);
    viewH_ = vec2{hh * width_ / height_, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    eye_ = EYE;
    // a shift lens: the board's plane keeps the layout's pixels, wherever the eye
    const float n = 6.f, fr = 1100.f, k = n / eye_.z;
    const float l = (viewC_.x - viewH_.x - eye_.x) * k, r = (viewC_.x + viewH_.x - eye_.x) * k;
    const float b = (viewC_.y - viewH_.y - eye_.y) * k, t = (viewC_.y + viewH_.y - eye_.y) * k;
    mat4 P{};
    P.at(0, 0) = 2 * n / (r - l);
    P.at(1, 1) = 2 * n / (t - b);
    P.at(0, 2) = (r + l) / (r - l);
    P.at(1, 2) = (t + b) / (t - b);
    P.at(2, 2) = -(fr + n) / (fr - n);
    P.at(2, 3) = -2 * fr * n / (fr - n);
    P.at(3, 2) = -1.f;
    mat4 v = mat4::identity();
    v.at(0, 3) = -eye_.x; v.at(1, 3) = -eye_.y; v.at(2, 3) = -eye_.z;
    vp_ = P * v;
    inv_ = inverse(vp_);
    const float s = low_ ? 0.75f : 1.f;
    const int lines = sceneHeight(height_), h = std::max(8, (int)(lines * s)), w = std::max(8, (int)((lines == height_ ? width_ : std::lround((double)width_ * lines / height_)) * s));
    ms_.create(w, h, gfx::msaa(4));
    auto make = [](ugl::Target& q, int a, int c, bool depth = false) { q.create(std::max(2, a), std::max(2, c), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, depth); };
    make(scene_, w, h);
    make(refl_, w / 2, h / 2, true);
    make(bloomA_, w / 4, h / 4);
    make(bloomB_, w / 4, h / 4);
    make(bloomC_, w / 16, h / 16);
    make(bloomD_, w / 16, h / 16);
}

CityWorld::~CityWorld() {
    ms_.destroy();
    for (ugl::Target* t : {&scene_, &refl_, &bloomA_, &bloomB_, &bloomC_, &bloomD_}) t->destroy();
    for (GLuint p : {progThing_, progMirror_, progDepth_, progMirrorDepth_, progSky_, progGround_, progTower_, progCell_, progDot_, progDown_, progBlur_, progFinal_, progRing_, progPlain_})
        glDeleteProgram(p);
    for (GLuint b : {shapeVbo_, instVbo_, dotVbo_}) glDeleteBuffers(1, &b);
    for (GLuint a : {thingVao_, dotVao_, cellVao_, emptyVao_}) glDeleteVertexArrays(1, &a);
    for (GLuint t : {cellsTex_, linksTex_}) glDeleteTextures(1, &t);
}

vec2 CityWorld::toScreen(const vec3& p) const {
    const float k = eye_.z / std::max(1.f, eye_.z - p.z);
    return {eye_.x + (p.x - eye_.x) * k, eye_.y + (p.y - eye_.y) * k};
}

// =====================================================================================================
// The plan
// =====================================================================================================

void CityWorld::plan() {
    towers_.clear();
    Rng r(0x51C7);
    // x, z: the front's middle; floors: from the start
    auto add = [&](float x, float z, float hw, float hd, float floors, int style, int crown, int tiers) {
        Tower t;
        t.x = x; t.z = z - hd; t.hw = hw; t.hd = hd; t.floors = floors;
        t.style = style; t.crown = crown; t.tiers = tiers;
        t.seed = r.range(0.f, 40.f); t.stone = r.irange(0, 4); t.phase = r.uniform();
        t.lit = r.range(0.4f, 1.6f);
        const vec2 s = toScreen(vec3(x, 0.f, z));
        // its outline in a drop: only where its whole front stands clear of the HUD's columns
        const float l = toScreen(vec3(x - hw, 0.f, z)).x, q = toScreen(vec3(x + hw, 0.f, z)).x;
        t.line = towers_.size() < LINES && towers_.size() != 3 && (q < -12.4f || l > 12.6f);
        t.far = saturate(std::hypot(s.x, 0.f) / 22.f);
        towers_.push_back(t);
    };
    // the near blocks: across the avenue on the left, beside the well's tower on the right
    add(-23.5f, 0.5f, 5.4f, 5.2f, 6.f, 2, 3, 0);
    add(-23.9f, -11.5f, 5.0f, 2.6f, 9.f, 0, 3, 0);
    add(9.9f, -1.6f, 4.4f, 4.6f, 7.f, 2, 3, 0); // (wall to wall with it)
    add(38.8f, -12.5f, 4.6f, 4.4f, 9.f, 2, 3, 1);
    // the blocks around
    add(28.f, -11.f, 5.4f, 4.4f, 9.f, 0, 3, 0);
    add(-23.6f, -30.f, 5.4f, 4.6f, 20.f, 0, 0, 1);
    add(47.5f, -34.f, 5.4f, 4.8f, 23.f, 0, 1, 1);
    add(-27.f, -62.f, 5.4f, 5.f, 31.f, 1, 2, 1);
    add(62.f, -66.f, 5.4f, 5.f, 27.f, 0, 5, 1);
    add(80.f, -58.f, 5.4f, 5.f, 24.f, 1, 4, 1);
    // landmarks, stepped and tall
    add(79.f, -74.f, 6.2f, 5.6f, 43.f, 0, 0, 3);
    add(-33.f, -47.f, 5.2f, 5.f, 30.f, 2, 5, 3);
    add(98.f, -84.f, 5.6f, 5.6f, 34.f, 1, 2, 2);
    // behind the well, the avenue's other side
    add(-3.5f, -30.f, 4.6f, 7.f, 25.f, 0, 1, 2);
    add(-4.f, -48.f, 4.8f, 7.f, 34.f, 1, 4, 1);
    add(28.f, -42.f, 5.5f, 5.f, 14.f, 2, 3, 1);
    // down the avenue
    for (float z = -78.f; z > -92.f; z -= 13.f)
        for (int s = -1; s <= 1; s += 2) add(AVENUE + s * r.range(11.f, 12.5f), z, 5.2f, 5.6f, r.range(16.f, 34.f), r.irange(0, 3), r.irange(0, 5), r.irange(0, 2));
    // the low quarter before the river
    for (int i = 0; i < 26; i++) add(30.f + 9.5f * (i % 13) + r.range(-2.f, 2.f), i < 13 ? -54.f : -78.f, r.range(3.2f, 4.4f), r.range(3.f, 5.f), r.range(3.f, 9.f), r.irange(0, 3), 3, 0);
    // the far bank: the great skyline
    for (int row = 0; row < 5; row++)
        for (int i = 0; i < 34; i++) {
            const float z = RIVER1 - 8.f - row * 24.f + r.range(-5.f, 5.f), x = -150.f + 12.5f * i + r.range(-3.f, 3.f) + 6.f * (row & 1);
            if (std::fabs(x - AVENUE) < 11.f) continue;
            // two crowds of towers, one low stretch between
            const float d = std::exp(-std::pow((x - 92.f) / 42.f, 2.f)) + 0.85f * std::exp(-std::pow((x + 50.f) / 34.f, 2.f)) + 0.35f * std::exp(-std::pow((x - 10.f) / 26.f, 2.f));
            const float h = r.range(8.f, 16.f) + d * r.range(14.f, 46.f) * (0.8f + 0.1f * row);
            add(x, z, r.range(3.6f, 5.6f), r.range(3.6f, 5.f), h, r.irange(0, 3), h > 26.f ? r.irange(0, 5) : 3, h > 26.f ? r.irange(1, 3) : 0);
        }
    // down the avenue beyond the river
    for (float z = RIVER1 - 6.f; z > -330.f; z -= 15.f)
        for (int s = -1; s <= 1; s += 2) add(AVENUE + s * r.range(10.5f, 12.f), z, 5.f, 6.f, r.range(14.f, 44.f), r.irange(0, 3), r.irange(0, 5), r.irange(0, 2));
}

// (a light is one color or the other, never between: the room goes dark for an instant, and is lit again in the other)
vec3 CityWorld::pieceLight(int type, float k, float& on) const {
    on = k <= 0.f || k >= 1.f ? 1.f : saturate(std::fabs(2.f * k - 1.f) * 1.25f - 0.1f);
    if (dropBlocks_ && dropBlocks_->back) on = std::max(on, 0.5f); // (at the drop's end all of them at once: never a dark well)
    return k < 0.5f ? roomLight(type) : blockColor(vec3(0.f), type, 1.f) * (1.75f * 0.88f);
}

// =====================================================================================================
// What happens on the board
// =====================================================================================================

void CityWorld::onEvent(const GameEvent& ev, const Game&) {
    if (ev.type == GameEvent::Clear) {
        bool row[Game::H] = {};
        for (const auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            row[c.y] = true;
            // its lights go out from the middle to the corners
            lit_[c.y][c.x].hold = (0.05f + 0.022f * std::fabs(c.x - 4.5f)) / clearPace_;
        }
        int n = 0;
        for (int y = 0; y < Game::H; y++)
            if (row[y]) rises_[nextRise_++ & 3] = {layout::cellPos(0.f, (float)y).y, -0.14f - 0.09f * n++, ev.count >= 4 ? 1.f : 0.6f};
    } else if (ev.type == GameEvent::TopOut) {
        for (const auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) lit_[c.y][c.x].hold = 0.05f + 0.05f * c.y + 0.03f * rng_.uniform();
    }
}

// =====================================================================================================
// The board's windows
// =====================================================================================================

void CityWorld::updateWindows(const Game* game, float dt) {
    const VariantDef& D = VARIANTS[variant_];
    std::vector<float> a(Game::W * Game::H * 4), b(Game::W * Game::H * 4, 0.f);
    auto upload = [&] {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, cellsTex_);
        ugl::texSub(Game::W, Game::H, GL_RGBA, GL_FLOAT, a.data());
        glBindTexture(GL_TEXTURE_2D, linksTex_);
        ugl::texSub(Game::W, Game::H, GL_RGBA, GL_FLOAT, b.data());
    };
    if (!game) { // the world alone: a few rooms still lit
        for (int i = 0; i < Game::W * Game::H; i++) {
            const float h = hashf(i * 1.37f + 0.5f), k = h < 0.20f ? ease(0.f, 0.15f, setup_ - 0.35f - 2.5f * h) * (1.f - ease(0.f, 0.15f, teardown_ - 0.1f - 2.f * h)) : 0.f;
            const vec3 c = lin(D.warm[(int)(h * 97.f) % 5]) * 1.1f;
            const float v[4] = {c.x, c.y, c.z, k};
            std::memcpy(&a[i * 4], v, 16);
        }
        upload();
        return;
    }
    const Game& g = *game;
    int id[Game::H][Game::W] = {}, type[Game::H][Game::W];
    float want[Game::H][Game::W] = {}, drop[Game::H][Game::W] = {}, ghost[Game::H][Game::W] = {};
    for (auto& r : type) for (int& t : r) t = -1;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            // (the floors over a cleared one step down window by window: a light is always in a window)
            const int r = (int)std::lround(y - g.rowOffset(y));
            if (r < 0 || r >= Game::H) continue;
            type[r][x] = c.type;
            id[r][x] = c.piece > 0 ? c.piece : -1 - c.type;
            drop[r][x] = dropAt(x, y);
            want[r][x] = 1.f + 0.30f * smoothstepf(0.90f, 1.f, c.flash);
        }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int c[4][2];
        Piece q = p;
        q.y = g.ghostY();
        float on = 1.f;
        ghostC_ = pieceLight(p.type, dropLoose(), on) * 0.62f;
        ghostC_ = ghostC_ * on;
        if (q.y > p.y) {
            g.pieceCells(q, c);
            for (auto& k : c) if (k[1] >= 0 && k[1] < Game::H && k[0] >= 0 && k[0] < Game::W) ghost[k[1]][k[0]] = 1.f;
        }
        g.pieceCells(p, c);
        for (auto& k : c)
            if (k[1] >= 0 && k[1] < Game::H && k[0] >= 0 && k[0] < Game::W) {
                type[k[1]][k[0]] = p.type;
                id[k[1]][k[0]] = 1 << 30;
                want[k[1]][k[0]] = 1.12f;
                drop[k[1]][k[0]] = dropLoose();
                ghost[k[1]][k[0]] = 0.f;
            }
    }
    // a light is on or off, at once: no window keeps a trace of a piece gone on
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            Lit& l = lit_[y][x];
            if (l.hold > 0.f && type[y][x] < 0) {
                l.hold -= dt;
                l.on = std::min(1.35f, l.on + dt * 6.f); // (a last flare)
                continue;
            }
            l.hold = 0.f;
            float on = 1.f;
            if (type[y][x] >= 0) l.c = pieceLight(type[y][x], drop[y][x], on);
            l.on = want[y][x] * on;
            l.ghost = ghost[y][x];
            auto same = [&](int a, int b) { return a >= 0 && a < Game::W && b >= 0 && b < Game::H && id[y][x] && id[b][a] == id[y][x]; };
            const bool r = same(x + 1, y), u = same(x, y - 1);
            l.right = r ? 1.f : 0.f;
            l.up = u ? 1.f : 0.f;
            l.corner = r && u && same(x + 1, y - 1) ? 1.f : 0.f;
        }
    for (int i = 0; i < Game::W * Game::H; i++) {
        const Lit& l = lit_[i / Game::W][i % Game::W];
        const float v[8] = {l.c.x, l.c.y, l.c.z, l.on, l.right, l.up, l.corner, l.ghost};
        std::memcpy(&a[i * 4], v, 16);
        std::memcpy(&b[i * 4], v + 4, 16);
    }
    upload();
}

void CityWorld::previews(const Game& g) {
    cells_.clear();
    auto show = [&](int type, const vec3& at, float sc, float light) {
        if (type < 0) return;
        const Piece p{type, 0, 0, 0};
        int c[4][2];
        g.pieceCells(p, c);
        float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (auto& q : c) {
            x0 = std::min(x0, (float)q[0]); x1 = std::max(x1, (float)q[0]);
            y0 = std::min(y0, (float)q[1]); y1 = std::max(y1, (float)q[1]);
        }
        float on = 1.f;
        vec3 col = pieceLight(type, dropLoose(), on);
        col = col * on;
        for (auto& q : c) {
            int m = 0;
            static const int N[8][2] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}, {-1, 1}, {1, 1}, {-1, -1}, {1, -1}};
            for (int k = 0; k < 8; k++)
                for (auto& o : c) if (o[0] == q[0] + N[k][0] && o[1] == q[1] + N[k][1]) m |= 1 << k;
            cells_.push_back({{at.x + (q[0] - (x0 + x1) * 0.5f) * sc, at.y - (q[1] - (y0 + y1) * 0.5f) * sc, sc, light, col.x, col.y, col.z, (float)m}});
        }
    };
    show(g.holdType(), layout::HOLD_CENTER, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) show(g.next(i), layout::nextCenter(i), layout::previewScale(i), 1.f);
}

// =====================================================================================================
// The song
// =====================================================================================================

void CityWorld::setSong(const SongLook& look, float) {
    int v = look.variant;
    if (v < 0 || v >= VARIANT_COUNT) {
        v = (int)(splitmix64(look.seed ^ 0xC17Eull) % VARIANT_COUNT);
        if (v == look.avoidVariant) v = (v + 1) % VARIANT_COUNT;
    }
    variant_ = v;
}
void CityWorld::setLevel(int level, float, float seconds, float) {
    lvTo_ = (float)level;
    if (seconds <= 0.1f) lv_ = lvTo_;
    lvRate_ = 2.6f / std::max(0.3f, seconds);
}
void CityWorld::refresh(float strength) {
    rises_[nextRise_++ & 3] = {-10.f, 0.f, 0.35f * strength}; // (a light up the corners)
}
void CityWorld::drop(float) {
    inDrop_ = true;
    dropT_ = 0.f;
}
TransitionHints CityWorld::hints() const {
    const VariantDef& D = VARIANTS[variant_];
    TransitionHints h;
    h.background = lin(D.skyTop);
    h.ink = lin(D.ink);
    h.accent = lin(D.accent);
    h.styles = TS_REBUILD | TS_LUMA | TS_CURTAIN;
    return h;
}
HudInk CityWorld::hudInk(const HudText&) {
    const VariantDef& D = VARIANTS[variant_];
    HudInk k;
    k.pale = k.deep = hex(D.ink); // one ink for the night
    k.accent = hex(D.accent);
    return k;
}

// =====================================================================================================
// The scene
// =====================================================================================================

void CityWorld::dot(const vec3& p, float r, const vec3& c, float a, int shape, const vec3& half) {
    if (a <= 0.003f) return;
    (shape == 1 || shape == 3 ? solids_ : dots_).push_back({{p.x, p.y, p.z, r, c.x, c.y, c.z, (float)shape, half.x, half.y, half.z, a}});
}

CityWorld::Inst& CityWorld::put(Shape s, const vec3& foot, float yaw, const vec3& size, float seed, const vec3& col, int kind) {
    Inst i{{foot.x, foot.y, foot.z, yaw, size.x, size.y, size.z, seed, col.x, col.y, col.z, (float)kind, 0, 1, -1, 0, 0, GROUND, 1, 0, foot.x, foot.z, 0, 0}};
    if (now_) {
        i.a[16] = now_->twist; i.a[18] = nowH_; i.a[19] = now_->edge; i.a[20] = now_->x; i.a[21] = now_->z;
    }
    things_[s].push_back(i);
    return things_[s].back();
}

// A front's outline in a drop: its two corners, its top.
void CityWorld::outline(float x, float y, float z, float hw, float h, float thin, float seed) {
    const vec3 c = lin(VARIANTS[variant_].line);
    for (int s = -1; s <= 1; s += 2) put(BLOCK, {x + s * hw, y, z}, 0.f, {thin, h, thin}, seed, c, 6).a[13] = 0.95f;
    put(BOX, {x, y + h - thin, z}, 0.f, {hw + thin, thin * 2.f, thin}, seed, c, 6).a[13] = 0.95f;
}

// The towers in a drop: they turn a few degrees about their axes, one way over two bars, then the other.
void CityWorld::dance(float dt) {
    const float beat = (float)std::fmod(beat_, 4096.0);
    int i = 0;
    for (Tower& t : towers_) {
        i++;
        const float want = inDrop_ ? (i & 1 ? 1.f : -1.f) * lerpf(0.11f, 0.20f, t.phase) * std::sin(TAU * beat / 16.f + 0.9f + t.phase) : 0.f;
        t.twist = approach(t.twist, want, inDrop_ ? 2.2f : 3.5f, dt);
        // lit from the foot to the top in a fifth of a second; put out the same way
        t.edge = inDrop_ ? std::min(1.6f, t.edge + dt * 7.f) : std::max(0.f, t.edge - dt * 2.4f);
    }
}

void CityWorld::build(Tower& t) {
    const VariantDef& D = VARIANTS[variant_];
    const vec3 stone = lin(D.stone[t.stone]), dark = stone * 0.45f;
    const float at = 0.02f + 0.45f * (0.5f * t.far + 0.5f * t.phase);
    const float up = ease(0.f, 1.f, (setup_ - at) / 0.34f) * (1.f - ease(0.f, 1.f, (teardown_ - 0.35f - 0.6f * at) / 0.28f));
    if (up < 0.01f) return;
    const float wake = ease(0.4f, 1.f, setup_ + 0.4f * (t.phase - 0.5f)) * (1.f - ease(0.f, 0.4f, teardown_ + 0.2f * (t.phase - 0.5f)));
    const float dim = 1.f - std::max(std::max(out_, party_), over_);
    const float lit = D.lit * t.lit * lerpf(0.6f, 1.f, 0.5f * lv_) * wake * dim;
    static const float CROWN[6] = {4.2f, 5.5f, 4.5f, 1.2f, 3.4f, 5.0f};
    now_ = &t;
    nowH_ = std::max(6.f, (t.floors + CROWN[t.crown]) * up);
    float y = GROUND, w = t.hw, d = t.hd;
    const float thin = std::max(0.045f, 0.0011f * (eye_.z - t.z)); // its edges: a line a pixel or two wide at any distance
    auto section = [&](float floors, float hw, float hd, float first) {
        if (floors * up < 0.05f) return;
        Inst& i = put(BLOCK, {t.x, y, t.z}, 0.f, {hw, floors * up, hd}, t.seed, stone, 0);
        i.a[12] = (float)t.style; i.a[13] = lit; i.a[15] = first;
        if (t.edge > 0.01f && t.line) outline(t.x, y, t.z + hd + 0.17f, hw, (floors + (t.crown == 3 && t.tiers == 0 ? 0.45f : 0.f)) * up, thin, t.phase);
        y += floors * up;
    };
    auto ledge = [&](float hw, float hd) { put(BOX, {t.x, y - 0.06f, t.z}, 0.f, {hw + 0.14f, 0.16f, hd + 0.14f}, t.seed, stone * 1.15f, 1); };
    if (t.tiers == 0) section(std::floor(t.floors), w, d, 0.f);
    else {
        const float f0 = std::floor(t.floors * (t.tiers > 1 ? 0.56f : 0.72f));
        section(f0, w, d, 0.f);
        ledge(w, d);
        float left = std::floor(t.floors) - f0, first = f0;
        for (int k = 1; k <= t.tiers; k++) {
            const float f = k == t.tiers ? left : std::floor(left * 0.55f);
            w = std::max(1.5f, w - 1.f);
            d = std::max(1.5f, d - 1.f);
            section(f, w, d, first);
            ledge(w, d);
            left -= f;
            first += f;
        }
    }
    ledge(w, d);
    // the crown
    const float shine = t.phase > 0.62f ? 0.16f * wake * dim : 0.f; // (a few have theirs lit)
    auto lamp = [&](Shape s, float hw, float h, float hd, float dy) { Inst& i = put(s, {t.x, y + dy * up, t.z}, 0.f, {hw, h * up, hd}, t.seed, dark, 2); i.a[13] = shine; };
    auto spire = [&](float from, float h) {
        put(CONE, {t.x, y + from * up, t.z}, 0.f, {0.16f, h * up, 0.16f}, t.seed, stone * 1.2f, 1);
        const float on = std::pow(0.5f + 0.5f * std::cos(PI * ((float)std::fmod(beat_, 64.0) * 0.5f + 2.f * t.phase)), 4.f);
        if (t.phase > 0.45f) dot({t.x, y + (from + h) * up, t.z + 0.1f}, 0.55f, {1.f, 0.10f, 0.08f}, (0.10f + 0.5f * on) * wake * (1.f - party_));
    };
    switch (t.crown) {
    case 0: // three steps, floodlit, and a spire
        for (int k = 0; k < 3; k++) lamp(BOX, w * (0.80f - 0.22f * k), 1.05f, d * (0.80f - 0.22f * k), 1.0f * k);
        spire(3.f, 2.6f);
        break;
    case 1: // a steep roof
        lamp(BOX, w * 0.88f, 0.9f, d * 0.88f, 0.f);
        put(PYRAMID, {t.x, y + 0.9f * up, t.z}, 0.f, {w * 0.92f, 3.4f * up, d * 0.92f}, t.seed, stone * 0.7f, 1);
        spire(3.9f, 1.8f);
        break;
    case 2: // a lantern under a dome
        lamp(BOX, w * 0.74f, 1.7f, d * 0.74f, 0.f);
        put(DOME, {t.x, y + 1.7f * up, t.z}, 0.f, {w * 0.70f, 2.0f * up, w * 0.70f}, t.seed, stone * 0.8f, 1);
        spire(3.6f, 1.6f);
        break;
    case 4: // two tall fins of light
        for (int s = -1; s <= 1; s += 2) {
            Inst& i = put(BOX, {t.x + s * w * 0.62f, y, t.z}, 0.f, {w * 0.16f, 3.2f * up, d * 0.75f}, t.seed, dark, 2);
            i.a[13] = shine;
        }
        put(BOX, {t.x, y, t.z}, 0.f, {w * 0.5f, 1.2f * up, d * 0.6f}, t.seed, dark, 1);
        break;
    case 5: // a stack of thinner and thinner drums
        for (int k = 0; k < 4; k++) lamp(DOME, w * (0.86f - 0.17f * k), 1.5f, w * (0.86f - 0.17f * k), 0.95f * k);
        spire(3.6f, 2.4f);
        break;
    default: { // a flat roof: its parapet, its machines, a water tank or a garden
        for (int q = 0; q < 4; q++) {
            const float s = q & 1 ? 1.f : -1.f;
            put(BOX, {t.x + (q < 2 ? s * (w - 0.1f) : 0.f), y, t.z + (q < 2 ? 0.f : s * (d - 0.1f))}, 0.f, q < 2 ? vec3(0.1f, 0.45f * up, d) : vec3(w, 0.45f * up, 0.1f), t.seed, stone, 1);
        }
        const float e = t.phase;
        put(BOX, {t.x + w * (e - 0.5f) * 0.7f, y, t.z - d * 0.35f}, 0.f, {w * 0.30f, 1.1f * up, d * 0.28f}, t.seed, dark, 1);
        if (t.z > -16.f) { // a garden up there
            Rng r((uint64_t)(t.phase * 1e6f));
            for (int q = 0; q < 7; q++) {
                const float gx = t.x + r.range(-0.85f, 0.85f) * w, gz = t.z + r.range(0.1f, 0.85f) * d;
                put(TREE, {gx, y, gz}, 0.f, {0.42f, r.range(0.8f, 1.4f) * up, 0.42f}, r.uniform() * 9.f, vec3(0.05f, 0.12f, 0.06f), 5);
            }
        }
        if (t.z > -90.f) {
            const float tx = t.x - w * (e - 0.5f) * 0.9f + (e > 0.5f ? 0.8f : -0.8f), tz = t.z + d * 0.1f;
            for (int q = 0; q < 4; q++) put(BOX, {tx + (q & 1 ? 0.42f : -0.42f), y, tz + (q & 2 ? 0.42f : -0.42f)}, 0.f, {0.05f, 1.f * up, 0.05f}, 1.f, dark, 1);
            put(DOME, {tx, y + 1.f * up, tz}, 0.f, {0.72f, 0.01f, 0.72f}, 1.f, dark, 1);
            put(BOX, {tx, y + 1.f * up, tz}, 0.4f, {0.60f, 1.2f * up, 0.60f}, 1.f, lerp(stone, vec3(0.30f, 0.14f, 0.07f), 0.5f), 1);
            put(PYRAMID, {tx, y + 2.2f * up, tz}, 0.4f, {0.74f, 0.55f * up, 0.74f}, 1.f, dark, 1);
        }
    }
    }
    now_ = nullptr;
}

void CityWorld::buildScene() {
    const VariantDef& D = VARIANTS[variant_];
    for (auto& t : things_) t.clear();
    dots_.clear();
    solids_.clear();
    for (Tower& t : towers_) build(t);
    const float beat = (float)std::fmod(beat_, 4096.0);
    const float up = ease(0.02f, 0.5f, setup_) * (1.f - ease(0.6f, 1.f, teardown_));
    const float on = (1.f - std::max(0.85f * party_, 0.8f * over_)) * ease(0.2f, 0.7f, setup_) * (1.f - ease(0.3f, 0.8f, teardown_));
    const vec3 lampC(1.f, 0.66f, 0.34f), stone = lin(D.stone[0]);

    // ---- The well's tower: one more tower of the avenue, its front on the board's plane, its floors and its bays the
    // board's rows and columns, two of them in its crown, a ground floor on the pavement under them.
    {
        const vec3 c = lin(D.stone[0]) * 1.3f; // (the nearest, a shade paler)
        const float hd = 4.6f;
        const int style = D.style > 0.5f ? 1 : 0;
        auto part = [&](float y, float floors, float hw, float d, float first) {
            Inst& i = put(BLOCK, {0, y, -d}, 0.f, {hw, floors, d}, 3.f, c, 0);
            i.a[12] = (float)style; i.a[13] = 0.f; i.a[15] = first; i.a[17] = y > GROUND ? 99.f : GROUND; i.a[23] = 1.f;
        };
        auto ledge = [&](float y, float hw, float d) { put(BOX, {0, y - 0.05f, -d}, 0.f, {hw + 0.10f, 0.12f, d + 0.06f}, 3.f, c * 1.15f, 1).a[23] = 1.f; };
        part(GROUND, 10.f - GROUND, 5.4f, hd, 0.f);
        part(10.f, 1.f, 4.4f, hd - 0.4f, 21.f);
        part(11.f, 1.f, 3.4f, hd - 0.8f, 22.f);
        ledge(-10.f, 5.4f, hd);
        ledge(10.f, 5.4f, hd);
        ledge(11.f, 4.4f, hd - 0.4f);
        ledge(12.f, 3.4f, hd - 0.8f);
        for (int k = 0; k < 3; k++) put(BOX, {0, 12.f + 0.95f * k, -hd}, 0.f, {2.6f - 0.6f * k, 1.f, 3.2f - 0.7f * k}, 1.f, c, 1);
        put(CONE, {0, 14.8f, -hd}, 0.f, {0.2f, 5.f, 0.2f}, 1.f, c, 1);
        // in a drop its own outline too, fainter: its corners, its steps
        if (towers_[0].edge > 0.01f) {
            const size_t n0 = things_[BLOCK].size(), n1 = things_[BOX].size();
            outline(0.f, GROUND, 0.04f, 5.4f, 10.f - GROUND, 0.028f, 0.3f);
            outline(0.f, 10.05f, 0.04f, 4.4f, 1.f, 0.028f, 0.3f);
            outline(0.f, 11.05f, 0.04f, 3.4f, 1.f, 0.028f, 0.3f);
            auto fix = [&](Inst& i) { i.a[13] = 0.55f; i.a[17] = GROUND; i.a[18] = 24.f; i.a[19] = towers_[0].edge; };
            for (size_t k = n0; k < things_[BLOCK].size(); k++) fix(things_[BLOCK][k]);
            for (size_t k = n1; k < things_[BOX].size(); k++) fix(things_[BOX][k]);
        }
    }

    // ---- The streets: lamps, trees, cars; the elevated line across the avenue.
    for (int k = 0; k < 26; k++) {
        const float z = 1.f - 7.f * k;
        if (z < RIVER0 + 2.f) break;
        for (int s = -1; s <= 1; s += 2) {
            const vec3 p(AVENUE + s * (ROAD + 0.45f), GROUND, z);
            put(BOX, p, 0.f, {0.05f, 2.3f * up, 0.05f}, 1.f, vec3(0.03f), 1);
            put(BOX, p + vec3(-s * 0.35f, 2.3f * up, 0), 0.f, {0.40f, 0.05f, 0.07f}, 1.f, lampC, 3).a[13] = 0.75f * on;
            dot(p + vec3(-s * 0.4f, 2.2f * up, 0.1f), 0.95f, lampC, 0.11f * on);
            if (z < -1.f && k % 2) put(TREE, p + vec3(s * 0.6f, 0.3f, -3.f), 0.f, {0.62f, 1.7f * up, 0.62f}, (float)k, vec3(0.05f, 0.11f, 0.06f), 5);
        }
    }
    {
        Rng r(515);
        const float speed[4] = {8.5f, 7.f, 7.5f, 9.f};
        for (int lane = 0; lane < 4; lane++) {
            const bool toUs = lane < 2;
            const float x = AVENUE + (lane - 1.5f) * 1.72f, len = 260.f;
            const int n = 7 + (int)(3.f * saturate(lv_ * 0.6f));
            for (int i = 0; i < 22; i++) {
                const float o = (i + r.range(-0.3f, 0.3f)) * len / 22.f, tint = r.uniform();
                const bool cab = r.chance(0.35f), bus = r.chance(0.08f);
                if (i % 22 >= n) continue;
                const float m = std::fmod(o + drive_ * speed[lane], len), z = toUs ? -len + 6.f + m : 6.f - m;
                if (up < 0.5f) continue;
                const float hl = bus ? 1.9f : 0.72f, k = eye_.z / (eye_.z - z);
                if (k > 0.22f) {
                    const vec3 c = cab ? vec3(0.75f, 0.45f, 0.05f) : tint < 0.4f ? vec3(0.03f, 0.03f, 0.04f) : tint < 0.7f ? vec3(0.30f, 0.32f, 0.36f) : vec3(0.30f, 0.05f, 0.06f);
                    if (bus) put(BOX, {x, GROUND + 0.15f, z}, 0.f, {0.40f, 1.0f, hl}, 1.f, vec3(0.06f), 4).a[13] = 0.35f * on;
                    else {
                        put(BOX, {x, GROUND + 0.12f, z}, 0.f, {0.33f, 0.24f, hl}, 1.f, c, 1);
                        put(BOX, {x, GROUND + 0.36f, z + (toUs ? 0.1f : -0.1f)}, 0.f, {0.27f, 0.20f, hl * 0.55f}, 1.f, c * 0.5f, 1);
                    }
                }
                const float face = z + hl + 0.03f;
                for (int s = -1; s <= 1; s += 2) {
                    const vec3 lc = toUs ? vec3(1.f, 0.90f, 0.70f) : vec3(1.f, 0.09f, 0.06f);
                    dot({x + s * 0.23f, GROUND + 0.27f, face}, toUs ? 0.42f : 0.30f, lc, (toUs ? 0.62f : 0.60f) * on);
                }
            }
        }
        for (int i = 0; i < 10; i++) { // the cross street
            const float dir = i & 1 ? 1.f : -1.f, len = 150.f, m = std::fmod(r.uniform() * len + drive_ * 6.5f, len);
            const vec3 p(dir > 0.f ? -60.f + m : 90.f - m, GROUND, -20.f - dir * 1.5f);
            if (up < 0.5f || (std::fabs(p.x - AVENUE) < ROAD + 0.5f && std::fmod(beat, 16.f) < 8.f)) continue;
            put(BOX, p + vec3(0, 0.12f, 0), 0.f, {0.72f, 0.40f, 0.32f}, 1.f, vec3(0.05f, 0.05f, 0.07f), 1);
            dot(p + vec3(dir * 0.75f, 0.27f, 0.2f), 0.40f, {1.f, 0.9f, 0.7f}, 0.5f * on);
            dot(p + vec3(-dir * 0.75f, 0.27f, 0.2f), 0.28f, {1.f, 0.09f, 0.06f}, 0.5f * on);
        }
    }
    for (int k = 0; k < 9; k++) { // the side street, on the right
        const vec3 p(19.5f + 5.5f * k, GROUND, -8.4f);
        put(BOX, p, 0.f, {0.05f, 2.1f * up, 0.05f}, 1.f, vec3(0.03f), 1);
        put(BOX, p + vec3(0, 2.1f * up, 0.3f), 0.f, {0.07f, 0.05f, 0.36f}, 1.f, lampC, 3).a[13] = 0.75f * on;
        dot(p + vec3(0, 2.0f * up, 0.45f), 0.95f, lampC, 0.11f * on);
        put(TREE, p + vec3(2.7f, 0.2f, 0.1f), 0.f, {0.75f, 2.0f * up, 0.75f}, (float)k, vec3(0.05f, 0.11f, 0.06f), 5);
        if (k > 2) continue;
        const float m = std::fmod(k * 23.7f + drive_ * (k & 1 ? 6.f : 7.f), 60.f), cx = k & 1 ? 18.5f + m : 78.f - m, cz = k & 1 ? -3.4f : -6.2f, s = k & 1 ? 1.f : -1.f;
        if (up < 0.5f) continue;
        put(BOX, {cx, GROUND + 0.12f, cz}, 0.f, {0.75f, 0.24f, 0.34f}, 1.f, k % 3 ? vec3(0.05f, 0.05f, 0.08f) : vec3(0.75f, 0.45f, 0.05f), 1);
        put(BOX, {cx - s * 0.1f, GROUND + 0.36f, cz}, 0.f, {0.40f, 0.20f, 0.28f}, 1.f, vec3(0.04f), 1);
        dot({cx + s * 0.8f, GROUND + 0.28f, cz + 0.3f}, 0.45f, {1.f, 0.9f, 0.7f}, 0.55f * on);
        dot({cx - s * 0.8f, GROUND + 0.28f, cz + 0.3f}, 0.34f, {1.f, 0.09f, 0.06f}, 0.55f * on);
    }
    {
        const float z = -25.5f, y = GROUND + 4.4f;
        const vec3 iron(0.045f, 0.055f, 0.08f);
        put(BOX, {20.f, y * up + GROUND * (1.f - up), z}, 0.f, {100.f, 0.42f, 0.95f}, 1.f, iron * 1.6f, 1);
        for (float x = -61.f; x < 90.f; x += 7.4f) {
            if (std::fabs(x - AVENUE) < ROAD) continue;
            put(BOX, {x, GROUND, z}, 0.f, {0.17f, 4.4f * up, 0.6f}, 1.f, iron, 1);
        }
        if (up >= 0.9f) { // its train
            const float head = -70.f + std::fmod(train_ * 13.f, 260.f);
            for (int k = 0; k < 5; k++) put(BOX, {head - k * 5.5f, y + 0.44f, z - 0.42f}, 0.f, {2.62f, 1.25f, 0.40f}, 1.f, vec3(0.22f, 0.24f, 0.30f), 4).a[13] = 0.30f * on;
            dot({head + 2.7f, y + 0.85f, z + 0.5f}, 0.55f, {1.f, 0.92f, 0.75f}, 0.4f * on);
        }
    }
    // ---- The bridge over the river, at the end of the avenue.
    {
        auto bridge = [&](const vec2& a, const vec2& b, float h, float w, const vec3& bulb) {
            const float dx = b.x - a.x, dz = b.y - a.y, len = std::hypot(dx, dz), yaw = std::atan2(dx, dz);
            const float cx = std::cos(yaw), sx = std::sin(yaw);
            const vec3 iron = stone * 0.7f;
            put(BOX, {(a.x + b.x) * 0.5f, GROUND + 0.7f, (a.y + b.y) * 0.5f}, yaw, {w, 0.35f, len * 0.5f}, 1.f, iron, 1);
            for (int e = 0; e < 2; e++) {
                const float t = e ? 0.78f : 0.22f;
                for (int s = -1; s <= 1; s += 2) put(BOX, {a.x + dx * t + s * cx * w, GROUND - 0.5f, a.y + dz * t - s * sx * w}, yaw, {0.45f, h * up, 0.45f}, 1.f, iron, 1);
                for (float q : {0.62f, 0.97f}) put(BOX, {a.x + dx * t, GROUND + (h * q - 0.5f) * up, a.y + dz * t}, yaw, {w, 0.5f, 0.35f}, 1.f, iron, 1);
            }
            for (int s = -1; s <= 1; s += 2) {
                auto P = [&](float t) {
                    float y;
                    if (t < 0.22f) y = lerpf(1.2f, h - 0.6f, std::pow(t / 0.22f, 1.5f));
                    else if (t > 0.78f) y = lerpf(1.2f, h - 0.6f, std::pow((1.f - t) / 0.22f, 1.5f));
                    else { const float q = (t - 0.5f) / 0.28f; y = lerpf(2.f, h - 0.6f, q * q); }
                    return vec3(a.x + dx * t + s * cx * w, GROUND + y * up, a.y + dz * t - s * sx * w);
                };
                for (int i = 0; i < 36; i++) {
                    const vec3 p = P(i / 36.f), q = P((i + 1) / 36.f);
                    dot((p + q) * 0.5f, 0.05f, iron, 1.f, 3, (q - p) * 0.5f);
                    if (i % 2 == 0) dot(p, 0.45f, bulb, 0.20f * on);
                }
            }
        };
        bridge({AVENUE, RIVER0 + 3.f}, {AVENUE, RIVER1 - 3.f}, 15.f, ROAD + 1.4f, lampC);
    }
    // ---- What falls.
    if (D.rain > 0.f || D.snow > 0.f)
        for (int i = 0; i < 380; i++) {
            Rng r(i * 77 + 5);
            const bool snow = D.snow > 0.f;
            const float z = r.range(-55.f, -1.2f), k = (eye_.z - z) / eye_.z, sp = snow ? r.range(1.f, 1.9f) : r.range(24.f, 32.f), ph = r.uniform() * 10.f;
            const float y0 = eye_.y + (viewC_.y - viewH_.y - eye_.y) * k, span = 2.f * viewH_.y * k + 3.f;
            const float y = y0 - 1.f + span - std::fmod(r.uniform() * span + sp * time_, span);
            const float cx = eye_.x + (viewC_.x - eye_.x) * k, wx = viewH_.x * k * 1.05f;
            float x = r.range(-1.f, 1.f) * wx + (snow ? 0.7f * std::sin(time_ * 0.7f + ph) + 0.35f * time_ : -0.10f * y);
            x = std::fmod(x + 41.f * wx, 2.f * wx) - wx + cx;
            if (y < GROUND) continue;
            if (snow) dot({x, y, z}, 0.06f + 0.09f * r.uniform(), {0.85f, 0.90f, 1.f}, 0.48f * D.snow, 1);
            else dot({x, y, z}, 0.016f, lerp(lin(D.skyHor), vec3(0.8f, 0.9f, 1.f), 0.6f), 0.10f * D.rain, 2, {0.045f, 0.62f, 0.f});
        }
}

// =====================================================================================================
// The frame
// =====================================================================================================

void CityWorld::common(GLuint p, bool mirror) {
    const VariantDef& D = VARIANTS[variant_];
    glUseProgram(p);
    setMat(p, "uVP", vp_);
    set3f(p, "uEye", eye_);
    const float black = 1.f - 0.55f * over_;
    set3f(p, "uAmb", lin(D.amb) * D.ambK * black);
    set3f(p, "uMoon", lin(D.moon) * D.moonK);
    set3f(p, "uMoonDir", normalize(vec3(0.45f, 0.55f, 0.55f)));
    const float glow = D.glowK * (0.9f + 0.1f * lv_) * (1.f - 0.4f * party_) * black * ease(0.f, 0.6f, setup_) * (1.f - ease(0.3f, 1.f, teardown_));
    set3f(p, "uGlowA", lin(D.glowA) * glow);
    set3f(p, "uGlowB", lin(D.glowB) * glow);
    const float air = black;
    set3f(p, "uHazeLow", lin(D.hazeLow) * (0.55f + 0.45f * glow / std::max(0.01f, D.glowK)) * air);
    set3f(p, "uHazeHigh", lin(D.hazeHigh) * air);
    set3f(p, "uSkyTop", lin(D.skyTop) * air);
    set3f(p, "uSkyMid", lin(D.skyMid) * air);
    set3f(p, "uSkyHor", lin(D.skyHor) * air);
    set3f(p, "uDisc", lin(D.disc));
    const vec3 dd = normalize(vec3(D.discAt.x - eye_.x, D.discAt.y - eye_.y, -eye_.z));
    set4f(p, "uDiscAt", dd.x, dd.y, dd.z, D.discR);
    set1f(p, "uTime", time_);
    set1f(p, "uHazeK", D.haze);
    set1f(p, "uMist", D.mist * (1.f + 0.6f * (1.f - saturate(lv_))));
    set1f(p, "uGround", GROUND);
    set1f(p, "uBeat", (float)std::fmod(beat_, 4096.0));
    set1f(p, "uStars", D.stars);
    set1f(p, "uCloud", D.cloud);
    set1f(p, "uSnow", D.snow);
    set1f(p, "uWet", D.wet);
    set1f(p, "uMirror", mirror ? 1.f : 0.f);
    set3f(p, "uSteel", lin(D.steel));
    set3f(p, "uAccent", lin(D.crown));
    auto many = [&](const char* n, const unsigned* c, int k) {
        float v[24];
        for (int i = 0; i < k; i++) { const vec3 q = lin(c[i]); v[i * 3] = q.x; v[i * 3 + 1] = q.y; v[i * 3 + 2] = q.z; }
        glUniform3fv(ugl::U(p, n), k, v);
    };
    set1f(p, "uExposure", D.exposure);
    set1f(p, "uSat", D.sat);
    const float ppu = width_ / (2.f * viewH_.x), ppv = height_ / (2.f * viewH_.y);
    set4f(p, "uGrid", ppu, width_ * 0.5f - viewC_.x * ppu, ppv, height_ * 0.5f - viewC_.y * ppv);
    set1f(p, "uChorus", saturate(lv_ - 1.f) * (1.f - party_) * (1.f - out_) * (1.f - over_));
    set1f(p, "uLamps", (1.f - 0.6f * party_) * black * ease(0.2f, 0.7f, setup_) * (1.f - ease(0.3f, 0.8f, teardown_)));
    set3f(p, "uFlood", lin(D.flood) * 0.5f);
    {
        float r[16];
        for (int i = 0; i < 4; i++) {
            const Rise& q = rises_[i];
            r[i * 4] = q.y; r[i * 4 + 1] = std::max(0.f, q.t); r[i * 4 + 2] = q.t >= 0.f && q.t < 4.f ? q.k : 0.f; r[i * 4 + 3] = 0.f;
        }
        glUniform4fv(ugl::U(p, "uRise"), 4, r);
    }
    many("uWarm", D.warm, 5);
}

void CityWorld::drawThings() {
    glBindVertexArray(thingVao_);
    std::vector<Inst> all;
    int at[SHAPES] = {};
    for (int i = 0; i < SHAPES; i++) { at[i] = (int)all.size(); all.insert(all.end(), things_[i].begin(), things_[i].end()); }
    if (all.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    for (int i = 0; i < 2; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, sizeof(V), (void*)(size_t)(i * 12));
    }
    glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
    glBufferData(GL_ARRAY_BUFFER, all.size() * sizeof(Inst), all.data(), GL_STREAM_DRAW);
    for (int i = 0; i < 6; i++) {
        glEnableVertexAttribArray(2 + i);
        glVertexAttribDivisor(2 + i, 1);
    }
    for (int k = 0; k < SHAPES; k++) {
        if (things_[k].empty()) continue;
        for (int i = 0; i < 6; i++) glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Inst), (void*)(at[k] * sizeof(Inst) + i * 16));
        glDrawArraysInstanced(GL_TRIANGLES, first_[k], count_[k], (int)things_[k].size());
    }
}

void CityWorld::drawDots(const std::vector<Dot>& d, bool mirror) {
    if (d.empty()) return;
    glUseProgram(progDot_);
    setMat(progDot_, "uVP", vp_);
    set1f(progDot_, "uMirror", mirror ? 1.f : 0.f);
    set1f(progDot_, "uGround", GROUND);
    glBindVertexArray(dotVao_);
    glBindBuffer(GL_ARRAY_BUFFER, dotVbo_);
    glBufferData(GL_ARRAY_BUFFER, d.size() * sizeof(Dot), d.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (int)d.size());
}

void CityWorld::render(const Frame& f, GLuint fbo) {
    const VariantDef& D = VARIANTS[variant_];
    if (sceneRescaled()) resize(width_, height_); // (the scene's buffers at its share of the resolution)
    const float real = f.paused ? 0.f : std::min(f.dt, 0.1f), dt = real;
    if (towers_.empty()) plan();
    beat_ = f.music.beat;
    lv_ = approach(lv_, lvTo_, lvRate_, dt);
    dropT_ += dt;
    if (!f.music.inDrop && f.music.hasSong && dropT_ > 0.5f) inDrop_ = false;
    party_ = approach(party_, inDrop_ ? 1.f : 0.f, inDrop_ ? 22.f : 6.f, dt);
    // the windows going out before a drop: with the song's seconds, whatever the clock; held on the hit until the drop has
    // taken over, taken back if it moved away (a seek, another song)
    const float to = f.music.toDrop, want = f.music.hasSong && to >= 0.f && to < 1.f ? 1.f - to : 0.f;
    if (!inDrop_ || party_ > 0.98f) out_ = want > out_ ? std::min(want, out_ + 5.f * dt) : std::max(want, out_ - 2.f * dt);
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 3.f, dt);
    over_ = approach(over_, f.game.over() ? 1.f : 0.f, f.game.over() ? 1.6f : 3.f, dt);
    dimT_ = approach(dimT_, f.paused || f.dim ? 1.f : 0.f, 8.f, std::min(f.dt, 0.1f));
    setup_ = f.setup;
    teardown_ = f.teardown;
    const float pace = dt * lerpf(1.f, 0.25f, slow_);
    time_ += pace;
    drive_ += pace * lerpf(0.7f, 1.25f, 0.5f * lv_);
    train_ += pace * lerpf(0.8f, 1.2f, 0.5f * lv_);
    dance(dt);
    for (Rise& r : rises_) r.t += real;
    updateWindows(f.bare ? nullptr : &f.game, real);
    buildScene();

    auto town = [&](bool mirror) {
        const bool first = progDepth_ != 0; // (a console: their depth, then only what shows of them)
        if (first) {
            glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            common(mirror ? progMirrorDepth_ : progDepth_, mirror);
            drawThings();
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glDepthMask(GL_FALSE);
        }
        common(mirror ? progMirror_ : progThing_, mirror);
        drawThings();
        glDepthMask(GL_TRUE);
    };
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_BLEND);
    // ---- The city upside down in the river and the wet streets.
    refl_.bind();
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    town(true);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    drawDots(dots_, true);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // ---- The view.
    ms_.bind();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    town(false);
    common(progGround_, false);
    set1f(progGround_, "uLevel", GROUND);
    set2f(progGround_, "uRes", (float)ms_.w, (float)ms_.h);
    set4f(progGround_, "uAvenue", AVENUE, ROAD, RIVER0, RIVER1);
    set1i(progGround_, "uRefl", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, refl_.tex);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    common(progSky_, false);
    setMat(progSky_, "uInvVP", inv_);
    set3f(progSky_, "uFrom", eye_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawDots(solids_, false);
    drawDots(dots_, false);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    ms_.resolve(scene_);

    // ---- Bloom.
    auto pass = [&](GLuint prog, GLuint tex, const ugl::Target& to, float x, float y, float knee) {
        to.bind();
        glUseProgram(prog);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        set1i(prog, "uTex", 0);
        set2f(prog, prog == progDown_ ? "uPx" : "uDir", x, y);
        if (prog == progDown_) set1f(prog, "uKnee", knee);
        ugl::drawFullscreen();
    };
    pass(progDown_, scene_.tex, bloomA_, 1.f / scene_.w, 1.f / scene_.h, 0.75f);
    pass(progBlur_, bloomA_.tex, bloomB_, 1.f / bloomA_.w, 0.f, 0.f);
    pass(progBlur_, bloomB_.tex, bloomA_, 0.f, 1.f / bloomA_.h, 0.f);
    pass(progDown_, bloomA_.tex, bloomC_, 1.f / bloomA_.w, 1.f / bloomA_.h, 0.f);
    for (int i = 0; i < 2; i++) {
        pass(progBlur_, bloomC_.tex, bloomD_, 1.2f / bloomC_.w, 0.f, 0.f);
        pass(progBlur_, bloomD_.tex, bloomC_, 0.f, 1.2f / bloomC_.h, 0.f);
    }

    // ---- The picture.
    const float bri = saturate(bridge_.amount), fade = f.fade * (1.f - 0.45f * dimT_), world = fade * (1.f - ease(0.f, 0.85f, bri));
    const GLuint whole = sceneScale() < 1.f ? ugl::fsrScene(scene_.tex, scene_.w, scene_.h, width_, height_) : scene_.tex;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progFinal_);
    const GLuint tex[3] = {whole, bloomA_.tex, bloomC_.tex};
    const char* names[3] = {"uScene", "uBloomA", "uBloomB"};
    for (int i = 2; i >= 0; i--) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, tex[i]);
        set1i(progFinal_, names[i], i);
    }
    set1f(progFinal_, "uExposure", D.exposure);
    set1f(progFinal_, "uBloomK", D.bloom);
    set1f(progFinal_, "uSat", D.sat);
    set1f(progFinal_, "uTime", time_);
    set1f(progFinal_, "uWorld", world);
    set3f(progFinal_, "uBack", ugl::toSrgb(bridge_.color) * bri);
    set3f(progFinal_, "uVeil", hex(D.veil));
    set1f(progFinal_, "uVeilK", f.bare ? 0.f : 1.f);
    {
        auto X = [&](float x) { return 0.5f + (x - viewC_.x) / (2.f * viewH_.x); };
        auto Y = [&](float y) { return 0.5f + (y - viewC_.y) / (2.f * viewH_.y); };
        const float left = viewC_.x - viewH_.x;
        const float q[16] = {X(-layout::COL_X), 3.2f / (2.f * viewH_.x), Y(-6.4f), 1.4f, X(layout::COL_X), 3.2f / (2.f * viewH_.x), Y(-4.4f), 1.4f,
                             X(left + 1.f), 10.5f / (2.f * viewH_.x), -1.f, Y(-8.9f), X(left + 1.f), 9.5f / (2.f * viewH_.x), Y(10.6f), 2.f};
        glUniform4fv(ugl::U(progFinal_, "uCols"), 4, q);
    }
    ugl::drawFullscreen();
    // ---- The board: the lit windows, over the finished picture, at the full resolution and with no bloom, so that each
    // ends on a pixel.
    {
        common(progTower_, false);
        set1f(progTower_, "uWorld", world);
        set3f(progTower_, "uBack", ugl::toSrgb(bridge_.color) * bri);
        set4f(progTower_, "uRect", -5.f, -10.f, 5.f, 12.f);
        set3f(progTower_, "uGhostC", ghostC_);
        set1f(progTower_, "uStyle", D.style);
        set1i(progTower_, "uCells", 0);
        set1i(progTower_, "uLinks", 1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, linksTex_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, cellsTex_);
        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    if (f.bare) return;

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(emptyVao_);
    if (bri > 0.f) { // the bridge: the stack plain
        glUseProgram(progPlain_);
        setMat(progPlain_, "uVP", vp_);
        set4f(progPlain_, "uRect", -5.f, -10.f, 5.f, 12.f);
        set1i(progPlain_, "uCells", 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, cellsTex_);
        set3f(progPlain_, "uInk", ugl::toSrgb(bridge_.ink));
        set3f(progPlain_, "uBack", ugl::toSrgb(bridge_.color));
        set1f(progPlain_, "uA", ease(0.1f, 0.9f, bri));
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    previews(f.game);
    if (!cells_.empty()) {
        common(progCell_, false);
        set3f(progCell_, "uStone", lin(D.front) * (lin(D.amb) * D.ambK * 1.1f + vec3(0.012f)));
        set3f(progCell_, "uSteel", lin(D.frontSteel) * 0.16f);
        set1f(progCell_, "uMul", world);
        glBindVertexArray(cellVao_);
        glBindBuffer(GL_ARRAY_BUFFER, dotVbo_);
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(Cell_), cells_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (int)cells_.size());
    }
    glUseProgram(progRing_);
    setMat(progRing_, "uVP", vp_);
    const vec3 gc = layout::GAUGE_CENTER;
    const float gr = layout::GAUGE_R;
    set4f(progRing_, "uRect", gc.x - gr * 1.1f, gc.y - gr * 1.1f, gc.x + gr * 1.1f, gc.y + gr * 1.1f);
    set4f(progRing_, "uRing", gc.x, gc.y, gr, f.game.bonusGauge());
    set3f(progRing_, "uInk", hex(D.ink));
    set3f(progRing_, "uAcc", hex(D.accent));
    set1f(progRing_, "uA", world);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_city() {
    static const WorldEntry e{
        "CITY", "a skyscraper's facade in a dark city, its lit rooms the blocks",
        [] { return std::unique_ptr<World>(new CityWorld()); },
        // Busy, driving songs suit it best (a city at night), any tempo.
        [](const SongLook& l) { return 0.75f + 0.25f * l.density + 0.15f * (1.f - l.brightness); },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }(),
        false, {{"FOG DAWN", 3}}}; // (a former name)
    return e;
}
