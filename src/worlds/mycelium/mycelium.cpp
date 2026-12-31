// MYCELIUM: a glowing fungal network grows over the forest floor at night with the cleared lines, from a single spore
// among the moss until it wraps the whole Earth in filaments of light.
//
// It starts as close as a macro lens: one spore glowing on the forest floor at dusk, its first germ tubes a tiny tuft
// a couple of millimeters across in a field about a centimeter and a half tall (the camera only pulls back once the
// network fills it), among things plainly bigger than it: dew drops, soil grains, pine needles, fallen leaves, moss
// sprigs and their capsules; the background out of focus (a thick mist behind the tuft, a soft tree line, the moon a
// blurred disc, few stars) until the network is some 30 cm across. Every cleared line spurts the network outward (it is
// grown once per game in log space: network.cpp, the same density of threads at every scale it reaches) and the camera
// rises and pulls back with it: the moss, the clearing, the forest, a valley with a village and hot-air balloons, the clouds, a region
// where the threads run over the land like veins of light, a continent, and at last the Earth seen from space on
// its night side, wrapped in a living web of light, the moon beyond. Mushrooms burst up where the threads run, each
// bigger than the last (a pin, then a cap opening with a little overshoot): caps among the moss, parasols taller than
// the trees, towers standing above the clouds, glowing pins all over the globe. The growth is G = ln(the network's
// reach in meters): 2 mm at the start, 1 m at ~8 lines, 500 m (the village) at ~20, 75 km at ~30, the planet a ball
// at ~43, wrapped at ~50 (one song).
//
// The look: a moonlit night in saturated colors, soft light with real matter. The network is the star: supple threads
// that never cross, a few cords and finer and finer ones between, lights running in them. The ground is moss at every
// scale (tufts in mounds that hide one another, then tree crowns, then hills), backlit by a low moon on the left of the
// well, mist between the plans; few trees, bushes and tufts, in groups; on the left a form at each scale (a stone,
// ferns, a great trunk). The mushrooms come up one family at a time on the right, translucent, lit from within, and
// light the ground around them. The sky, the planet, the moon and space are one ray-traced pass. The music: calm is a
// still network with a few lights in it; mid sends pulses of light out along some threads every two beats; a peak along
// all of them. **The drop** (a real one: the HUD's section, else the music's pace) is foreseen: the lights run back to
// the spore and gather there; on the hit a wave leaves it through the whole network and over the ground, another on
// each bar, lifting the threads, and each changes the network's color as it passes (TINTS), with the mushrooms, the
// spores and the light on the ground; the last one brings its own color back.
//
// The pieces are mycelium felt: deep translucent shapes woven of glowing threads. Cleared rows fray into light that
// flies to the network's heart, which pulses it out along the threads. Before a song the camera eases in as the
// network grows back out from its heart to the reach it had (the threads and mushrooms coming up as it passes); after
// it the threads draw back into the heart as the camera stands back, leaving the night.
//
// Cost: the world at a reduced resolution (at most 720 lines) with depth: one ray-traced sky pass, ~80k thread quads
// (most culled in the vertex shader: not yet born, or far under a pixel), the visible mushrooms turned on a lathe
// (~4.5k triangles each), a few thousand puffs and billboards, clouds; a quarter-resolution bloom; the stars, the veil,
// the pieces and the lettering at full resolution. Nothing is uploaded while the network grows (one upload a game).
#include "worlds/mycelium/mycelium.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "layout.hpp"
#include "worlds/mycelium/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

// Josefin Sans (light labels, regular numbers) and Yrsa Italic (the song, the notices), SIL Open Font License, see
// OFL-JosefinSans.txt and OFL-Yrsa.txt.
const unsigned char FONT_CAPS[] = {
#include "worlds/mycelium/JosefinSans-Light.ttf.inc"
};
const unsigned char FONT_CAPSB[] = {
#include "worlds/mycelium/JosefinSans-Regular.ttf.inc"
};
const unsigned char FONT_ITAL[] = {
#include "worlds/mycelium/Yrsa-Italic.ttf.inc"
};

namespace shaders = mycelium_shaders;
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
    f.insert(f.find('\n') + 1, baked() + shaders::COMMON_GLSL);
    std::string v(vs);
    v.insert(v.find('\n') + 1, shaders::COMMON_GLSL);
    const GLuint p = ugl::program(v.c_str(), f.c_str(), name);
    if (gfx::light()) ugl::Lattice::use(p);
    return p;
}
// A world shader: the light in both stages.
GLuint compileWorld(const char* vs, const char* fs, const char* name) {
    const std::string pre = std::string(shaders::COMMON_GLSL) + shaders::LIGHT_GLSL + shaders::WAVE_GLSL;
    std::string f(fs);
    f.insert(f.find('\n') + 1, baked() + pre);
    std::string v(vs);
    v.insert(v.find('\n') + 1, pre);
    const GLuint p = ugl::program(v.c_str(), f.c_str(), name);
    if (gfx::light()) ugl::Lattice::use(p);
    return p;
}

vec2 V(float x, float y) { return vec2{x, y}; }
vec2 add(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
vec2 lerp2(vec2 a, vec2 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
vec2 mul(vec2 a, float k) { return {a.x * k, a.y * k}; }
float sq(float x) { return x * x; }
vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// A variant (sRGB): the night (sky top, sky low, the dusk's glow on the horizon, mist, space, the nebula, the moon's
// light, the shade's light); the ground (moss, soil, fallen leaves, fields, forests, far land, ocean, town lights);
// the plants (foliage, moss), bark, stones; the threads (body, tips, pulses), three cap colors, the stems, the clouds
// (lit, shade); the HUD's ink and accent, the veil; the seven pieces; the glow, the pool of light under the land, the
// stars, the bloom.
struct VariantDef {
    const char* name;
    unsigned skyTop, skyLow, dusk, mist, spaceC, nebula, moonC, ambient;
    unsigned moss, soil, litter, field, forest, land, ocean, city;
    unsigned flora, floraLit, bark, rock;
    unsigned thread, threadTip, pulse, cap[3], stem, cloudLit, cloudShade;
    unsigned ink, accent, veil;
    unsigned piece[7];
    float glow, pool, stars, bloom;
};
const VariantDef VARIANTS[] = {
    // Ice-blue threads, turquoise, blue and mint caps under a deep blue night.
    {"GLACIER", 0x061234, 0x1c4684, 0x3c7cae, 0x0e2244, 0x02040e, 0x3a2a8a, 0xbcd4ff, 0x1a3066,
     0x1c5868, 0x1e2250, 0x7a5a4a, 0x28607c, 0x14443e, 0x2c6c54, 0x0a1e4a, 0xffc070,
     0x175470, 0x3ca49c, 0x2a2a3e, 0x56607a,
     0x2ad4ff, 0xb0fff8, 0xeaffff, {0x34e4ff, 0x6a86ff, 0x6affc4}, 0xb8ccd6, 0x8aa4d4, 0x24386a,
     0xe6f4ff, 0x7ae6ff, 0x030812,
     {0x4ee6ff, 0xffd84a, 0xb88cff, 0x6ef0a0, 0xff6e86, 0x5c8cff, 0xffa04a}, 1.f, 1.f, 1.f, 0.7f},
    // Magenta threads, pink, violet and coral caps in a plum night.
    {"ORCHID", 0x12082c, 0x44206e, 0x9a4686, 0x1c1230, 0x05020c, 0x8a2a8a, 0xffe0f4, 0x36205a,
     0x54286c, 0x2a1444, 0xb04c58, 0x5e3078, 0x2e1654, 0x4a2868, 0x160c36, 0xffb070,
     0x502a80, 0x9a4c9c, 0x2e2236, 0x6a5a72,
     0xff52d4, 0xffc0f0, 0xfff0fc, {0xff48b4, 0xa862ff, 0xff8466}, 0xd8c2d2, 0xb490c8, 0x3e2458,
     0xfff0fa, 0xff98de, 0x0c0512,
     {0x5ee0ff, 0xffe066, 0xd884ff, 0x7aef9a, 0xff6a8a, 0x6a8aff, 0xffa860}, 1.f, 0.75f, 1.f, 0.7f},
    // Amber threads, honey, gold and red caps in a teal night.
    {"EMBER", 0x04182a, 0x124a5a, 0x2e7c7a, 0x0a2a34, 0x020608, 0x1a6a6a, 0xfff0d6, 0x16424a,
     0x265c40, 0x36261c, 0x9a5c2a, 0x3a5e38, 0x10342e, 0x2c422a, 0x082430, 0xffd080,
     0x1c5a48, 0x5a8440, 0x2a241e, 0x5a5a54,
     0xffa02a, 0xffe090, 0xfff4da, {0xff9426, 0xffcc44, 0xff5836}, 0xe2ceb2, 0x92b8b8, 0x1e4048,
     0xfff4e4, 0xffc66e, 0x030e10,
     {0x4ee8e0, 0xffe04a, 0xc890ff, 0x8af06a, 0xff6a5a, 0x6a9cff, 0xffa040}, 1.f, 1.f, 1.f, 0.7f},
    // Green foxfire: lime threads, emerald and chartreuse caps.
    {"JADE", 0x041020, 0x103a46, 0x2c6a5a, 0x0a2226, 0x02060a, 0x2a6a4a, 0xe8ffee, 0x143a3c,
     0x1c6646, 0x12303a, 0x7a6430, 0x2e6040, 0x0c3630, 0x244a34, 0x061c2c, 0xffd080,
     0x166048, 0x4a8a3c, 0x24261e, 0x4e5a52,
     0x74ff54, 0xd8ffaa, 0xf2fff0, {0x94ff36, 0x36ffac, 0xe4ff56}, 0xccdcc4, 0x94b8ae, 0x1c3c3a,
     0xf0fff0, 0xb4ff86, 0x020a06,
     {0x4ee0ff, 0xffd84a, 0xc08cff, 0x6af0b0, 0xff6e8a, 0x6a8cff, 0xffa24a}, 1.f, 1.f, 1.f, 0.7f},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

using Palette = MyceliumWorld::Palette;
static_assert(sizeof(Palette) % sizeof(float) == 0, "a palette is floats only");
constexpr int PAL_FLOATS = (int)(sizeof(Palette) / sizeof(float));

// The drop's colors, far from the variant's own: three pairs, one a wave, the threads winding
// from one hue of the pair to the other.
const unsigned TINTS[VARIANT_COUNT][3][2] = {
    {{0xffb42a, 0xff4a7a}, {0xff48c0, 0x9a50ff}, {0xff6a3c, 0xffd850}},   // ice blue -> gold and rose, magenta and violet, coral and gold
    {{0x16e4d8, 0x7affa0}, {0xffd23c, 0xff8a2a}, {0x3a9cff, 0x2af0d0}},   // magenta -> turquoise and mint, gold and amber, azure and turquoise
    {{0x18e8d0, 0x3a90ff}, {0x9a62ff, 0xff52b8}, {0x5ad0ff, 0x48ffa8}},   // amber -> turquoise and azure, violet and rose, ice and mint
    {{0xff48a8, 0xaa58ff}, {0xffb42c, 0xff5a48}, {0x34b4ff, 0x8a68ff}},   // lime -> magenta and violet, amber and coral, azure and violet
};

int wrapV(int v) { return ((v % VARIANT_COUNT) + VARIANT_COUNT) % VARIANT_COUNT; }
Palette paletteOf(int v) {
    const VariantDef& d = VARIANTS[wrapV(v)];
    auto L = [](unsigned c) { return ugl::toLinear(hex(c)); };
    Palette p;
    p.skyTop = L(d.skyTop); p.skyLow = L(d.skyLow); p.dusk = L(d.dusk); p.mist = L(d.mist); p.spaceC = L(d.spaceC);
    p.nebula = L(d.nebula); p.moonC = L(d.moonC); p.ambient = L(d.ambient);
    p.moss = L(d.moss); p.soil = L(d.soil); p.litter = L(d.litter); p.field = L(d.field); p.forest = L(d.forest);
    p.land = L(d.land); p.ocean = L(d.ocean); p.city = L(d.city);
    p.flora = L(d.flora); p.floraLit = L(d.floraLit); p.bark = L(d.bark); p.rock = L(d.rock);
    p.thread = L(d.thread); p.threadTip = L(d.threadTip); p.pulse = L(d.pulse);
    for (int i = 0; i < 3; i++) p.cap[i] = L(d.cap[i]);
    p.stem = L(d.stem); p.cloudLit = L(d.cloudLit); p.cloudShade = L(d.cloudShade);
    p.ink = L(d.ink); p.accent = L(d.accent); p.veil = L(d.veil);
    for (int i = 0; i < 7; i++) p.piece[i] = L(d.piece[i]);
    p.glow = d.glow; p.pool = d.pool; p.stars = d.stars; p.bloom = d.bloom;
    return p;
}
void lerpPalette(Palette& a, const Palette& b, float k) {
    float* pa = reinterpret_cast<float*>(&a);
    const float* pb = reinterpret_cast<const float*>(&b);
    for (int i = 0; i < PAL_FLOATS; i++) pa[i] += (pb[i] - pa[i]) * k;
}

constexpr float CLEAR_T = 0.36f;     // a cleared row frays into light in this long (real time)
constexpr float FLOW_T = 1.2f;       // its light flies to the network's heart in this long
constexpr int MAX_MOTES = 1600;
constexpr int MAX_SPORES = 2400;
constexpr float MACRO_F = 0.008f;    // the start's framing (meters, half the frame's height at the spore)
constexpr float CLOUD_Y = 2000.f;    // the cloud layer (meters)
constexpr float CAM_AZ = 0.35f;      // the camera's side of the spore
const int LATHE_U = 40, LATHE_V = 56;
const float R_E = (float)myc::R_EARTH;

// Test hooks: REFALL_MYCELIUM_LINES=N adds N lines to the growth (to look at a late stage in a short shot); REFALL_GROW_RATE=R
// adds R more lines a second (a time-lapse).
int extraLines(double t) {
    static const int n = std::getenv("REFALL_MYCELIUM_LINES") ? std::atoi(std::getenv("REFALL_MYCELIUM_LINES")) : 0;
    static const double rate = std::getenv("REFALL_GROW_RATE") ? std::atof(std::getenv("REFALL_GROW_RATE")) : 0.0;
    return std::max(0, n) + (int)(rate * t);
}

// The camera for a growth: where it looks from and along, and how far it frames (its distance to the anchor).
// Close to the moss at first, the spore at the right of the well, low over the floor with the sky at the top; then
// rising and looking down more steeply as the network spreads (the clearing, the forest, the valley, the region),
// then out in space looking at the planet's night side, the moon beyond.
struct CamPose { vec3 eye, fwd; float D, tanH; };
CamPose cameraFor(float G, float aspect, float wobble, float spin = 0.f) {
    const float Rr = std::exp(G);
    const float kP = smoothstepf(std::log(4.e5f), std::log(5.e6f), G);    // the planet in the frame
    const float kO = smoothstepf(std::log(5.e6f), std::log(1.55e7f), G);  // pulling out to the moon
    const float kM = smoothstepf(std::log(0.03f), std::log(60.f), G);     // the floor -> the forest
    const float kR = smoothstepf(std::log(2000.f), std::log(1.e5f), G);   // the valley -> the region, more steeply down
    const float tanH = std::tan(lerpf(25.f, 27.f, kM) * PI / 180.f);
    float pitch = lerpf(-7.f, -17.f, kM);
    pitch = lerpf(pitch, -27.f, kR);
    pitch = lerpf(pitch, -60.f, kP);
    pitch *= PI / 180.f;
    // a macro floor on the framing: the first millimeters grow inside a field about a centimeter and a half tall (a
    // tiny tuft among soil grains and fallen leaves), and the camera only starts pulling back once the network fills it
    const float Fn = lerpf(1.05f, 0.82f, kM) * Rr;
    const float F = lerpf(std::sqrt(Fn * Fn + MACRO_F * MACRO_F), 0.95f * R_E, kP) * lerpf(1.f, 1.75f, kO);
    const vec3 anchor(0.f, lerpf(0.12f * Rr * (1.f - kR), -R_E, kP), 0.f);
    float sx = lerpf(lerpf(0.64f, 0.56f, kM) - 0.06f * kR, 0.52f, kP) - 0.04f * kO;
    float sy = lerpf(lerpf(-0.36f, -0.3f, kM) - 0.05f * kR, -0.42f, kP) + 0.3f * kO;
    if (aspect < 1.f) { // an upright screen: the spore under the well, the network spreading at its foot
        sx = lerpf(0.1f, sx, kP);
        sy = lerpf(-0.8f, sy, kP);
    }
    const float az = CAM_AZ + wobble + spin * kO;   // once out in space, slowly around the planet
    const float yaw = std::atan(sx * tanH * aspect / std::cos(pitch));
    const float phi = az + yaw;
    vec3 fwd(-std::sin(phi) * std::cos(pitch), std::sin(pitch), -std::cos(phi) * std::cos(pitch));
    const vec3 right = normalize(cross(fwd, vec3(0, 1, 0)));
    const vec3 upv = cross(right, fwd);
    const vec3 dirA = normalize(fwd + right * (sx * tanH * aspect) + upv * (sy * tanH));
    const float D = F / tanH;
    CamPose c;
    c.eye = anchor - dirA * D;
    c.fwd = fwd;
    c.D = D;
    c.tanH = tanH;
    return c;
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool MyceliumWorld::init(int width, int height) {
    if (gfx::light()) lattice_.make(shaders::COMMON_GLSL, "hash", "hash3");
    progSky_ = compileWorld(ugl::FULLSCREEN_VS, shaders::SKY_FS, "mycelium sky");
    progThread_ = compileWorld(shaders::THREAD_VS, shaders::THREAD_FS, "mycelium thread");
    progShroom_ = compileWorld(shaders::SHROOM_VS, shaders::SHROOM_FS, "mycelium shroom");
    progPuff_ = compileWorld(shaders::PUFF_VS, shaders::PUFF_FS, "mycelium puff");
    progGlow_ = compileWorld(shaders::GLOW_VS, shaders::GLOW_FS, "mycelium glow");
    progCloud_ = compileWorld(shaders::CLOUD_VS, shaders::CLOUD_FS, "mycelium cloud");
    progSea_ = compileWorld(ugl::FULLSCREEN_VS, shaders::SEA_FS, "mycelium sea");
    progComp_ = compile(ugl::FULLSCREEN_VS, shaders::COMP_FS, "mycelium comp");
    progBright_ = compile(ugl::FULLSCREEN_VS, shaders::BRIGHT_FS, "mycelium bright");
    progBlur_ = compile(ugl::FULLSCREEN_VS, shaders::BLUR_FS, "mycelium blur");
    progSprite_ = compile(shaders::SPRITE_VS, shaders::SPRITE_FS, "mycelium sprite");
    progVeil_ = compile(ugl::FULLSCREEN_VS, shaders::VEIL_FS, "mycelium veil");
    progCell_ = compile(shaders::CELL_VS, shaders::CELL_FS, "mycelium cell");
    progShape_ = compile(shaders::SHAPE_VS, shaders::SHAPE_FS, "mycelium shape");
    progPost_ = compile(ugl::FULLSCREEN_VS, shaders::POST_FS, "mycelium post");
    progUp_ = compile(ugl::FULLSCREEN_VS, ugl::UPSAMPLE_DEPTH_FS, "mycelium upsample");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    auto instanced = [&](GLuint& vao, GLuint& vbo, int attribs, int stride) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < attribs; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, stride, (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(threadVao_, threadVbo_, 4, sizeof(float) * 16);
    instanced(puffVao_, puffVbo_, 4, sizeof(float) * 16);
    instanced(glowVao_, glowVbo_, 3, sizeof(float) * 12);
    instanced(cloudVao_, cloudVbo_, 2, sizeof(float) * 8);
    instanced(spriteVao_, spriteVbo_, 2, sizeof(SpriteInst));
    instanced(cellVao_, cellVbo_, 3, sizeof(CellInst));
    // the mushrooms' lathe: (u around, v along the profile), instanced
    {
        std::vector<float> uv;
        std::vector<uint32_t> idx;
        for (int j = 0; j <= LATHE_V; j++)
            for (int i = 0; i <= LATHE_U; i++) {
                uv.push_back((float)i / LATHE_U);
                uv.push_back((float)j / LATHE_V);
            }
        for (int j = 0; j < LATHE_V; j++)
            for (int i = 0; i < LATHE_U; i++) {
                const uint32_t a = j * (LATHE_U + 1) + i, b = a + 1, c = a + LATHE_U + 1, d = c + 1;
                idx.insert(idx.end(), {a, b, d, a, d, c});
            }
        shroomIdx_ = (GLsizei)idx.size();
        glGenVertexArrays(1, &shroomVao_);
        glGenBuffers(1, &shroomVbo_);
        glGenBuffers(1, &shroomIbo_);
        glGenBuffers(1, &shroomInst_);
        glBindVertexArray(shroomVao_);
        glBindBuffer(GL_ARRAY_BUFFER, shroomVbo_);
        glBufferData(GL_ARRAY_BUFFER, uv.size() * sizeof(float), uv.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, shroomInst_);
        for (int i = 0; i < 5; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 20, (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shroomIbo_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(uint32_t), idx.data(), GL_STATIC_DRAW);
    }
    // shapes and text (pixels)
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    pal_ = basePal_ = paletteOf(0);
    resize(width, height);
    buildFlora();
    buildClouds();
    return glGetError() == GL_NO_ERROR;
}

void MyceliumWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    aspect_ = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect_;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    pxPerUnit_ = height_ / (2.f * hh);
    // the sky at a reduced resolution (at most 720 lines), with its depth
    const int sh = std::max(180, std::min(gfx::effectsLow() ? 540 : 720, (int)(sceneHeight(height_) * 0.66f)));
    const int sw = std::max(320, (int)std::lround((float)sh * width_ / height_));
    skyT_.create(sw, sh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    skyT_.attachDepthTexture();
    // the meshes: multisampled (4x) at the full resolution, up to 1440 lines
    const int wh = std::max(180, std::min(1440, sceneHeight(height_)));
    const int ww = std::max(320, (int)std::lround((float)wh * width_ / height_));
    msT_.create(ww, wh, 4);
    worldT_.create(ww, wh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    if (sceneSplit() > 1) worldT_.attachDepthTexture();
    split_.reset();
    // the bloom from the sky's resolution / 4, as before
    bloomA_.create(std::max(16, sw / 4), std::max(16, sh / 4), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    bloomB_.create(std::max(16, sw / 4), std::max(16, sh / 4), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    if (!net_.sites.empty()) planMushrooms(); // (placed for the screen's shape)
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

MyceliumWorld::~MyceliumWorld() {
    lattice_.destroy();
    for (ugl::Target* t : {&skyT_, &worldT_, &bloomA_, &bloomB_, &sceneT_}) t->destroy();
    msT_.destroy();
    for (GLuint p : {progSky_, progThread_, progShroom_, progPuff_, progGlow_, progCloud_, progSea_, progComp_, progBright_,
                     progBlur_, progSprite_, progVeil_, progCell_, progShape_, progPost_, progUp_})
        glDeleteProgram(p);
    for (GLuint v : {threadVao_, shroomVao_, puffVao_, glowVao_, cloudVao_, spriteVao_, cellVao_, shapeVao_})
        glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, threadVbo_, shroomVbo_, shroomIbo_, shroomInst_, puffVbo_, glowVbo_, cloudVbo_, spriteVbo_,
                     cellVbo_, shapeVbo_})
        glDeleteBuffers(1, &b);
}

// =====================================================================================================
// The world: the network, the mushrooms, the ground cover, the village, the clouds
// =====================================================================================================

void MyceliumWorld::uploadNet() {
    net_ = buildMycNet(netSeed_);
    glBindBuffer(GL_ARRAY_BUFFER, threadVbo_);
    glBufferData(GL_ARRAY_BUFFER, net_.seg.size() * sizeof(float), net_.seg.data(), GL_STATIC_DRAW);
    threadCount_ = (GLsizei)(net_.seg.size() / 16);
    planMushrooms();
    netDirty_ = false;
}

// The mushrooms, once per game: the first once the network is about a centimeter across (the start is threads
// alone), then one born every third of an e-fold of growth, at a site the threads reached a little
// before, at about half the network's reach, where the camera will see it in the open beside the well; each a third of
// the network's reach tall when it bursts up (capped at some 60 km: then glowing pins all over the globe), with two or
// three smaller ones at its foot.
void MyceliumWorld::planMushrooms() {
    shrooms_ = formShrooms_;
    Rng r(netSeed_ ^ 0x5A00ull);
    if (net_.sites.empty()) return;
    int n = 0;
    for (float Gi = myc::G_MIN + 1.5f; Gi < myc::G_MAX - 0.1f; Gi += r.range(0.75f, 1.f), n++) {
        const float reach = std::exp(Gi);
        // the camera as its cap opens
        const CamPose cp = cameraFor(Gi + 0.15f, aspect_, 0.f);
        const vec3 right = normalize(cross(cp.fwd, vec3(0, 1, 0)));
        const vec3 upv = cross(right, cp.fwd);
        int best = -1;
        float bestS = -1e9f;
        for (int k = 0; k < 400; k++) {
            const int si = r.irange(0, (int)net_.sites.size() - 1);
            const MycNet::Site& s = net_.sites[si];
            if (s.g > Gi - 0.15f) continue;
            const float rho = std::sqrt(s.x * s.x + s.z * s.z);
            const float lr = std::log(std::max(rho, 1e-6f) / (reach * 0.7f));
            if (std::fabs(lr) > 1.2f) continue;
            const vec3 w = myc::toWorld(s.x, s.z) + myc::normalAt(s.x, s.z) * (reach * 0.12f);
            const vec3 d = w - cp.eye;
            const float z = dot(d, cp.fwd);
            if (z <= 0.f) continue;
            const float sx = dot(d, right) / (z * cp.tanH * aspect_), sy = dot(d, upv) / (z * cp.tanH);
            float score = -std::fabs(lr) * 0.6f;
            if (aspect_ < 1.f) { // (upright: under the well)
                score -= std::fabs(sx - 0.1f) * 2.f + std::fabs(sy + 0.85f) * 3.f;
            } else { // to the right of NEXT and of the well, whole on the screen
                const float cap = reach * 0.22f / (z * cp.tanH * aspect_);
                score -= std::fabs(sx - 0.84f) * 3.f + std::fabs(sy + 0.4f) * 1.2f + std::max(0.f, sx + cap - 0.99f) * 25.f;
            }
            score += r.range(0.f, 0.5f);
            if (score > bestS) { bestS = score; best = si; }
        }
        if (best < 0) continue;
        const MycNet::Site& s = net_.sites[best];
        Mushroom m;
        m.x = s.x; m.z = s.z;
        m.g = Gi;
        m.h0 = std::min(reach * r.range(0.72f, 0.86f) * (aspect_ < 1.f ? 0.36f : 1.f), 1.1e5f);
        m.type = n % 3 == 0 ? 0 : n % 3 == 1 ? 2 : 1;
        m.capR = m.type == 0 ? r.range(0.3f, 0.36f) : m.type == 1 ? r.range(0.24f, 0.28f) : r.range(0.15f, 0.18f);
        m.color = (n + (int)(netSeed_ % 3)) % 3;
        m.seed = r.uniform();
        m.lean = r.range(0.06f, 0.16f);
        m.leanA = std::atan2(right.z, right.x) + PI + r.range(-1.3f, 1.3f);
        shrooms_.push_back(m);
        // its family, smaller: the same kind and color, leaning out from a common foot (not toward the screen's edge)
        const int c = r.irange(2, 4);
        const float edge = std::atan2(right.z, right.x);
        for (int i = 0; i < c; i++) {
            Mushroom q = m;
            float a = r.range(0.f, TAU);
            if (std::cos(a - edge) > -0.2f) a += PI * 0.8f * (std::sin(a - edge) > 0.f ? 1.f : -1.f);
            const float near = m.h0 * r.range(0.1f, 0.3f);
            q.x = m.x + std::cos(a) * near;
            q.z = m.z + std::sin(a) * near;
            q.g = Gi + r.range(0.05f, 0.3f);
            q.h0 = m.h0 * r.range(0.35f, 0.72f);
            q.capR = m.capR * r.range(0.85f, 1.05f);
            q.seed = r.uniform();
            q.lean = r.range(0.18f, 0.4f);
            q.leanA = a + r.range(-0.4f, 0.4f);
            shrooms_.push_back(q);
        }
    }
}

// The height: it bursts up when born, then keeps growing (some 2.6 times taller over the next scales).
float MyceliumWorld::shroomHeight(const Mushroom& m, float G) const {
    const float e = (G - m.g) / 0.45f;
    if (e < -0.3f) return 0.f;
    const float rise = smoothstepf(-0.3f, 0.35f, e);
    return m.h0 * rise * (1.f + 2.2f * smoothstepf(0.f, 3.5f, G - m.g));
}
float MyceliumWorld::shroomOpen(const Mushroom& m, float G) const {
    const float o = smoothstepf(0.05f, 1.f, (G - m.g) / 0.45f);
    return o * (1.f + 0.18f * std::sin(o * PI));
}

// Ground cover at every scale, around the spore: dew drops and moss sprigs with their capsules, moss cushions and
// pebbles, grass tufts, bushes, trees; each scale is shown while it is a sensible size on screen.
void MyceliumWorld::buildFlora() {
    plants_.clear();
    formShrooms_.clear();
    formShown_.clear();
    Rng r(0xF10Aull);
    for (int k = 0; k <= 10; k++) {
        const float s = 0.0006f * std::pow(3.f, (float)k);
        const int n = k <= 2 ? 90 : k <= 4 ? 46 : k <= 6 ? 60 : k <= 8 ? 42 : 95;
        float ga = 0.f, gd = 0.f;
        for (int i = 0; i < n; i++) {
            // in groups of five, open ground between
            const float a0 = r.range(0.f, TAU), d0 = s * std::exp(r.range(std::log(k >= 9 ? 3.f : 1.8f), std::log(k >= 9 ? 30.f : 45.f)));
            if (i % 5 == 0) { ga = a0; gd = d0; }
            const float a = ga + r.range(-0.16f, 0.16f), d = gd * r.range(0.82f, 1.2f);
            Plant p;
            p.x = std::cos(a) * d;
            p.z = std::sin(a) * d;
            p.s = s * r.range(0.7f, 1.3f);
            p.seed = r.uniform();
            if (k <= 2) p.kind = 0;                                   // moss sprigs
            else if (k <= 4) p.kind = r.chance(0.92f) ? 1 : 2;         // moss cushions, pebbles
            else if (k <= 6) p.kind = r.chance(0.6f) ? 3 : r.chance(0.85f) ? 1 : 2;   // grass, moss, stones
            else if (k <= 8) p.kind = r.chance(0.55f) ? 4 : 3;        // bushes, tall grass and ferns
            else p.kind = 5;                                          // trees
            plants_.push_back(p);
        }
    }
    // dew drops around the spore, a millimeter or two across: water the size of the first network
    for (int i = 0; i < 12; i++) {
        const float a = r.range(0.f, TAU), d = std::exp(r.range(std::log(0.007f), std::log(0.035f)));
        Plant p;
        p.x = std::cos(a) * d;
        p.z = std::sin(a) * d;
        p.s = r.range(0.00025f, 0.0008f);
        p.seed = r.uniform();
        p.kind = 6;
        plants_.push_back(p);
    }
    buildForms();
    // the village: houses gathered in a clearing ahead of the spore, on the left of the view
    houses_.clear();
    const vec3 fwdH(-std::sin(CAM_AZ), 0.f, -std::cos(CAM_AZ)), rightH(std::cos(CAM_AZ), 0.f, -std::sin(CAM_AZ));
    const vec3 vc = fwdH * 350.f - rightH * 1400.f;
    villageW_ = vc;
    for (int i = 0; i < 40; i++) {
        const float a = r.range(0.f, TAU), d = 200.f * std::sqrt(r.uniform());
        House h;
        h.x = vc.x + std::cos(a) * d;
        h.z = vc.z + std::sin(a) * d;
        h.w = r.range(10.f, 16.f);
        h.h = h.w * r.range(0.55f, 0.75f);
        h.seed = r.uniform();
        h.kind = 0;
        houses_.push_back(h);
    }
}

// The forms on the left of the view, one every 0.45 e-fold of growth, each placed where the camera will see it beside the
// scores, at that scale: it comes in from the edge as the view pulls back, and withdraws before it would pass behind the
// scores (formShown). A stone, ferns, a few mushrooms of their own, the foot of a great trunk, a grove.
void MyceliumWorld::buildForms() {
    Rng r(0xF0A5ull);
    auto at = [&](float G, float sx, float sy, float& x, float& z) { // the ground there on the screen; meters a half screen there
        const CamPose c = cameraFor(G, 16.f / 9.f, 0.f);
        const vec3 right = normalize(cross(c.fwd, vec3(0, 1, 0))), up = cross(right, c.fwd);
        const vec3 d = c.fwd + right * (sx * c.tanH * 16.f / 9.f) + up * (sy * c.tanH);
        const float t = -c.eye.y / d.y;
        x = c.eye.x + d.x * t;
        z = c.eye.z + d.z * t;
        return t * c.tanH;
    };
    auto put = [&](float G, float sx, float sy, float size, int kind) {
        Plant p;
        p.s = at(G, sx, sy, p.x, p.z) * size;
        p.seed = r.uniform();
        p.form = (int)formShown_.size() - 1;
        p.kind = kind;
        plants_.push_back(p);
    };
    int n = 0;
    for (float G = -5.9f; G < 6.1f; G += 0.45f, n++) {
        // 0 a stone, 1 ferns, 2 mushrooms, 3 ferns by a stone, 4 the foot of a great trunk, 5 a grove
        const int what = G > 2.6f ? 5 : G > 0.2f ? (n % 2 ? 4 : 3) : n % 3;
        formShown_.push_back({});
        if (what == 0) { // a stone, small ones at its foot, a tuft behind
            put(G, -0.74f, -0.38f, 1.15f, 2);
            put(G, -0.62f, -0.44f, 0.5f, 2);
            put(G, -0.86f, -0.43f, 0.6f, 1);
            put(G, -0.83f, -0.27f, 0.3f, 3);
        } else if (what == 1 || what == 3) { // ferns
            put(G, -0.8f, -0.36f, 0.34f, 7);
            put(G, -0.66f, -0.42f, 0.22f, 7);
            if (what == 3) put(G, -0.9f, -0.5f, 0.9f, 2);
        } else if (what == 4) { // the foot of a great trunk, ferns by it
            put(G, -0.86f, -0.3f, 1.35f, 8);
            put(G, -0.73f, -0.36f, 0.2f, 7);
            put(G, -0.95f, -0.42f, 0.24f, 7);
        } else if (what == 5) { // a grove
            put(G, -0.8f, -0.2f, 0.36f, 5);
            put(G, -0.9f, -0.26f, 0.42f, 5);
            put(G, -0.7f, -0.17f, 0.28f, 5);
        }
        if (what == 2 || what == 4) { // a few mushrooms, dimmer than the network's
            for (int i = 0; i < 3; i++) {
                Mushroom m;
                const float u = at(G, -0.76f + 0.05f * (i - 1) + (what == 4 ? 0.07f : 0.f), -0.42f - 0.03f * (i & 1), m.x, m.z);
                m.g = G - 1.4f;
                m.h0 = u * (i == 0 ? 0.4f : i == 1 ? 0.27f : 0.2f) * (what == 4 ? 0.6f : 1.f) / (1.f + 2.2f * smoothstepf(0.f, 3.5f, 1.4f));
                m.type = 2;
                m.capR = 0.2f;
                m.color = what == 4 ? 2 : 1;
                m.seed = r.uniform();
                m.lean = r.range(0.08f, 0.25f);
                m.leanA = r.range(0.f, TAU);
                m.dim = 0.5f;
                m.form = (int)formShown_.size() - 1;
                formShrooms_.push_back(m);
            }
        }
    }
}

void MyceliumWorld::buildClouds() {
    Rng r(0xC10Dull);
    clouds_.clear();
    const int near = 9, mid = 34, all = 70;
    for (int c = 0; c < all; c++) {
        const int band = c < near ? 0 : c < mid ? 1 : 2;
        const float a = r.range(0, TAU);
        const float d = band == 0 ? r.range(600.f, 4000.f) : band == 1 ? r.range(4000.f, 18000.f) : r.range(18000.f, 50000.f);
        const float big = (band == 0 ? r.range(110.f, 240.f) : band == 1 ? r.range(200.f, 450.f) : r.range(450.f, 950.f)) * 1.7f;
        const vec3 ctr(std::cos(a) * d, CLOUD_Y + r.range(-250.f, 350.f), std::sin(a) * d);
        const int n = r.irange(5, 8);
        const float ca = r.range(0, TAU);
        const vec3 ax(std::cos(ca), 0.f, std::sin(ca)), az(-std::sin(ca), 0.f, std::cos(ca));
        for (int i = 0; i < n; i++) {
            const float u = (i - (n - 1) * 0.5f) / std::max(1.f, (n - 1) * 0.5f);
            Puff p;
            p.r = big * r.range(0.55f, 0.85f) * (1.f - 0.45f * std::fabs(u));
            p.p = ctr + ax * (u * big * 1.9f) + az * (r.range(-0.4f, 0.4f) * big) +
                  vec3(0.f, r.range(0.f, 0.3f) * big * (1.f - std::fabs(u)) + p.r * 0.3f, 0.f);
            p.seed = r.uniform();
            clouds_.push_back(p);
        }
    }
}

// =====================================================================================================
// Camera
// =====================================================================================================

void MyceliumWorld::updateCamera(float dt) {
    if (gc_ < -50.f) { gc_ = g_; gcVel_ = 0.f; }
    {
        // a critically damped spring, slower than the growth's: the network spurts out, the camera follows
        const float w = 3.6f;
        gcVel_ += (w * w * (g_ - gc_) + 2.f * w * (0.85f * gVel_ - gcVel_)) * dt;
        gc_ += gcVel_ * dt;
    }
    macro_ = 1.f - smoothstepf(std::log(0.01f), std::log(0.3f), gc_);
    const CamPose c = cameraFor(gc_ + pull_, aspect_, 0.035f * std::sin(time_ * 0.021f), time_ * 0.03f);
    tanH_ = c.tanH;
    eye_ = c.eye;
    look_ = c.fwd;
    camD_ = c.D;
    camR_ = normalize(cross(look_, vec3(0, 1, 0)));
    camU_ = cross(camR_, look_);
    {
        const vec3 oc(eye_.x, eye_.y + R_E, eye_.z);
        alt_ = std::max(0.f, length(oc) - R_E);
        if (length(oc) < 1e7f) alt_ = std::max(0.f, eye_.y + (eye_.x * eye_.x + eye_.z * eye_.z) / (2.f * R_E));
    }
    // the moon: low over the forest from the ground, high beside the planet from space
    const float kP = smoothstepf(std::log(4.e5f), std::log(5.e6f), gc_);
    // beside the well on the left, over the horizon (it sinks behind the top as the view steepens; back in space)
    const float dip = std::atan2(std::sqrt(alt_ * (2.f * R_E + alt_)), R_E);
    const float hz = std::tan(std::asin(std::clamp(-look_.y, -1.f, 1.f)) - dip) / tanH_;
    const float sy = lerpf(std::max(0.6f, hz + 0.27f), 0.56f, kP);
    moonS_ = vec4((aspect_ < 1.f ? 0.2f : -0.575f) * tanH_ * aspect_, sy * tanH_, 0.105f * tanH_ * lerpf(1.f, 1.25f, kP), 0.f);
    const vec3 moonDir = normalize(look_ + camR_ * moonS_.x + camU_ * moonS_.y);
    // (its light a little higher than where it stands, to reach the ground)
    moonLight_ = normalize(moonDir + vec3(0.f, 0.45f, 0.f) * (1.f - kP));
    // the sun: deep under the spore's horizon, behind the planet seen from space (its day side a crescent)
    {
        const float kO = smoothstepf(std::log(5.e6f), std::log(1.55e7f), gc_);
        const CamPose P = cameraFor(myc::G_MAX, aspect_, 0.f, time_ * 0.03f * kO);
        const vec3 pr = normalize(cross(P.fwd, vec3(0, 1, 0))), pu = cross(pr, P.fwd);
        const vec3 toC = vec3(0.f, -R_E, 0.f) - P.eye;
        const vec3 dirC = normalize(toC);
        const float ang = std::asin(std::min(1.f, R_E / length(toC))) * 0.9f;
        sunDir_ = normalize(dirC * std::cos(ang) + normalize(pr * -0.75f + pu * 0.66f) * std::sin(ang));
    }
    const float zn = std::max(1e-6f, camD_ * 0.01f), zf = std::max({1.6e5f, camD_ * 1e4f});
    const mat4 view3 = mat4::lookAt(vec3(0.f), look_, vec3(0, 1, 0));
    proj3_ = mat4::perspective(2.f * std::atan(tanH_), aspect_, zn, zf);
    vp3_ = proj3_ * view3;
}

// A wave of light out from the spore, leaving the color `tint` behind it (-1: the variant's own); false: all four on
// their way (the caller tries again).
bool MyceliumWorld::launchWave(float amp, int tint) {
    Wave& w = waves_[waveNext_];
    if (w.paint) return false;
    w = {std::min(std::log(camD_ * 0.012f), g_ - 3.4f), amp, true, tint};
    waveNext_ = (waveNext_ + 1) % 4;
    return true;
}
// The network's color at a distance (as the shaders' tintAt), `own` where no wave left another; mix: its place in the pair.
vec3 MyceliumWorld::tintAt(float lr, float mix, const vec3& own) const {
    auto of = [&](int t) {
        if (t < 0) return own;
        const auto& p = TINTS[wrapV(variant_)][t % 3];
        return lerp(ugl::toLinear(hex(p[0])), ugl::toLinear(hex(p[1])), mix);
    };
    vec3 c = of(ground_);
    for (int i = 0; i < 4; i++) {
        const Wave& w = waves_[(waveNext_ + i) % 4];
        if (w.paint) c = lerp(c, of(w.tint), 1.f - smoothstepf(w.q - 0.3f, w.q + 0.03f, lr));
    }
    return c;
}

float MyceliumWorld::waveLight(float lr) const {
    float s = 0.f;
    for (const Wave& w : waves_)
        if (w.amp > 0.f) s += w.amp * std::exp(-sq((lr - w.q + 0.1f) / (lr > w.q - 0.1f ? 0.12f : 0.4f)));
    return s;
}

vec2 MyceliumWorld::toBoard(const vec3& w) const {
    const vec4 c = vp3_ * vec4(w - eye_, 1.f);
    if (c.w <= 1e-12f) return V(viewC_.x + viewH_.x, viewC_.y);
    return V(viewC_.x + c.x / c.w * viewH_.x, viewC_.y + c.y / c.w * viewH_.y);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void MyceliumWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.45f) v = 1;            // the plum night for dark, minor songs
        else if (t.hasSong && !t.minor && t.brightness > 0.58f) v = 2;      // the amber for bright, major ones
        else if (t.hasSong && t.airWeight > 0.6f) v = 0;                    // ice blue for airy ones
        else {
            static const int BY_HUE[] = {3, 0, 2, 1, 3, 0};
            v = BY_HUE[(int)(h * 6.f) % 6];
        }
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0x3C3Cull);
    if (netSeed_ == 0) { netSeed_ = seed_; netDirty_ = true; }
    if (seconds <= 0.f) palSet_ = false;
}

void MyceliumWorld::setLevel(int level, float energy, float seconds, float impact) {
    level = std::clamp(level, 0, 2);
    energy_ = energy;
    if (level < 2) dropMode_ = false;
    (void)impact;
    const bool instant = !hasLevel_ || seconds < 0.1f;
    if (instant) {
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
    lvDur_ = std::clamp(seconds, rising ? 1.5f : 3.f, 6.f);
}

void MyceliumWorld::drop(float strength) {
    dropMode_ = true;
    swell_ = std::max(swell_, 0.4f + 0.4f * strength);
}

void MyceliumWorld::refresh(float strength) { swell_ = std::max(swell_, 0.25f * strength); }

vec2 MyceliumWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints MyceliumWorld::hints() const {
    const Palette p = paletteOf(variant_);
    TransitionHints h;
    h.background = lerp(p.skyTop, p.mist, 0.5f);
    h.light = false;
    h.ink = p.ink;
    h.accent = p.thread;
    h.styles = TS_INK | TS_LUMA | TS_CURTAIN;
    return h;
}

// =====================================================================================================
// Game events
// =====================================================================================================

void MyceliumWorld::syncIds(const Game& g) {
    bool ok = true;
    for (int y = 0; y < Game::H && ok; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (ids_[y][x] != 0)) { ok = false; break; }
    if (ok) return;
    std::memset(ids_, 0, sizeof(ids_));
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
                const int dd[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& e : dd) {
                    const int nx = cx + e[0], ny = cy + e[1];
                    if (nx < 0 || ny < 0 || nx >= Game::W || ny >= Game::H || ids_[ny][nx]) continue;
                    if (!g.samePiece(nx, ny, x, y) || sp >= 8 || count + sp >= 4) continue;
                    ids_[ny][nx] = id;
                    stack[sp][0] = nx; stack[sp][1] = ny; sp++;
                }
            }
        }
}

void MyceliumWorld::addMote(const Mote& m) {
    if ((int)motes_.size() >= MAX_MOTES) return;
    motes_.push_back(m);
}

void MyceliumWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock: {
        const int id = nextId_++;
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) ids_[c.y][c.x] = id;
        break;
    }
    case GameEvent::HardDrop: {
        float yLo = 99.f;
        for (auto& c : ev.cells) yLo = std::min(yLo, layout::cellPos((float)c.x, (float)c.y).y);
        for (auto& c : ev.cells) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            if (p.y > yLo + 0.01f) continue;
            for (int i = 0; i < 2; i++) {
                Mote m;
                m.p = V(p.x + rng_.range(-0.4f, 0.4f), p.y - 0.5f);
                m.v = V(rng_.range(-0.6f, 0.6f), rng_.range(0.1f, 0.5f));
                m.life = rng_.range(0.6f, 1.1f);
                m.size = rng_.range(0.07f, 0.11f);
                m.col = lerp(pal_.piece[std::clamp(c.type, 0, 6)], pal_.threadTip, 0.4f);
                m.type = std::clamp(c.type, 0, 6);
                m.own = 0.6f;
                m.drop = dropAt(c.x, c.y);
                m.kind = 3;
                m.seed = rng_.uniform();
                addMote(m);
            }
        }
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        const int lines = std::max(1, ev.count);
        // the cells fray into light that flies to the network's heart
        vec2 to = toBoard(vec3(0.f));
        to.x = std::clamp(to.x, viewC_.x - viewH_.x + 1.f, viewC_.x + viewH_.x - 1.f);
        to.y = std::clamp(to.y, viewC_.y - viewH_.y + 1.f, viewC_.y + viewH_.y - 1.f);
        const float side = to.x >= 0.f ? 1.f : -1.f;
        for (auto& cl : ev.cells) {
            if (cl.y < 0) continue;
            const vec3 p = layout::cellPos((float)cl.x, (float)cl.y);
            const int id = ids_[cl.y][cl.x];
            int m = 0;
            if (id) {
                const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
                for (int i = 0; i < 8; i++) {
                    const int nx = cl.x + dx[i], ny = cl.y + dy[i];
                    if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H || !rows[ny]) continue;
                    if (ids_[ny][nx] == id) m |= 1 << i;
                }
            }
            fading_.push_back({p.x, p.y, std::clamp(cl.type, 0, 6), m, 0.f, dropAt(cl.x, cl.y)});
            Mote mt;
            mt.kind = 1;
            mt.from = V(p.x + rng_.range(-0.3f, 0.3f), p.y + rng_.range(-0.3f, 0.3f));
            mt.to = add(to, V(rng_.range(-0.5f, 0.5f), rng_.range(-0.4f, 0.4f)));
            mt.ctl = V(side * rng_.range(5.5f, 7.5f), std::max(mt.from.y, mt.to.y) + rng_.range(1.f, 4.f));
            mt.p = mt.from;
            mt.life = FLOW_T * rng_.range(0.8f, 1.1f);
            mt.age = -rng_.range(0.f, 0.25f) - (float)(side > 0 ? Game::W - 1 - cl.x : cl.x) * 0.015f;
            mt.size = rng_.range(0.075f, 0.12f);
            mt.col = lerp(pal_.piece[std::clamp(cl.type, 0, 6)], pal_.threadTip, 0.5f);
            mt.type = std::clamp(cl.type, 0, 6);
            mt.own = 0.5f;
            mt.drop = dropAt(cl.x, cl.y);
            mt.bright = 0.7f;
            mt.seed = rng_.uniform();
            addMote(mt);
        }
        {
            int nb[Game::H][Game::W] = {};
            int dst = Game::H - 1;
            for (int y = Game::H - 1; y >= 0; y--) {
                if (rows[y]) continue;
                std::memcpy(nb[dst], ids_[y], sizeof(ids_[y]));
                dst--;
            }
            std::memcpy(ids_, nb, sizeof(ids_));
        }
        // a spurt, the heart pulsing its light out through every thread (as the motes arrive)
        spurt_ = std::max(spurt_, 0.4f + 0.15f * lines);
        if ((int)pulses_.size() < 6) {
            const float q0 = std::log(camD_ * 0.004f);
            const float dur = lines >= 4 ? 1.8f : 1.5f;
            pulses_.push_back({q0 - (g_ + 0.6f - q0) / dur * 0.9f, (g_ + 0.6f - q0) / dur, lines >= 4 ? 1.3f : 0.7f, 1.f, 0.45f});
        }
        if (lines >= 4) { quadGlow_ = 1.f; burst_ = 1.f; }
        break;
    }
    case GameEvent::TopOut: {
        overT_ = 0.f;
        overCells_.clear();
        bool full[Game::H][Game::W] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) full[c.y][c.x] = true;
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.x < 0 || c.x >= Game::W || c.y >= Game::H) continue;
            const int id = ids_[c.y][c.x];
            int m = 0;
            const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
            for (int i = 0; i < 8; i++) {
                const int nx = c.x + dx[i], ny = c.y + dy[i];
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H || !full[ny][nx]) continue;
                if (id && ids_[ny][nx] == id) m |= 1 << i;
            }
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            overCells_.push_back({p.x, p.y, std::clamp(c.type, 0, 6), m, (float)c.y, dropAt(c.x, c.y)});
        }
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// Pieces
// =====================================================================================================

void MyceliumWorld::cell(float x, float y, float half, int mask, const vec3& tint, float alpha, int mode, float erase) {
    if (alpha <= 0.003f) return;
    cells_.push_back({{x, y, half, (float)mask}, {tint.x, tint.y, tint.z, alpha}, {(float)mode, erase, 0.f, 0.f}});
}

void MyceliumWorld::buildBoard(const Game& g) {
    // (drop: how far it is to the drop's color, more light in it than in the others: its own matter dims it)
    auto tintOf = [&](int t, float drop) { return blockColor(pal_.piece[std::clamp(t, 0, 6)], t, drop) * (1.f + 0.2f * drop); };
    auto maskOf = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            auto same = [&](int nx, int ny) {
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) return false;
                if (std::fabs(g.rowOffset(ny) - off) > 0.02f) return false;
                if (ids_[y][x] && ids_[ny][nx]) return ids_[ny][nx] == ids_[y][x];
                return g.cell(nx, ny).type == c.type;
            };
            const vec3 p = layout::cellPos((float)x, y - off);
            cell(p.x, p.y, 0.5f, maskOf(x, y, same), tintOf(c.type, dropAt(x, y)), layout::shownLit(p.y), 0, 0.f);
        }
    // game over: the stack's light drains from the top down
    if (overT_ >= 0.f)
        for (const Fading& o : overCells_) {
            const float rowFrac = (o.t - Game::HIDDEN) / (float)(Game::H - Game::HIDDEN);
            const float k = smoothstepf(rowFrac * 0.6f, rowFrac * 0.6f + 0.3f, over_);
            cell(o.x, o.y, 0.5f, o.mask, tintOf(o.type, o.drop), (1.f - 0.5f * smoothstepf(0.7f, 1.f, over_)) * layout::shownLit(o.y), 0, 0.f);
            cells_.back().c[3] = k;
        }
    for (Fading& f : fading_) cell(f.x, f.y, 0.5f, f.mask, tintOf(f.type, f.drop = thrownAt(f.drop)), 1.f, 0, saturate(f.t / CLEAR_T));
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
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
                cell(w.x, w.y, 0.5f, maskOf(c[0], c[1], inGhost), tintOf(p.type, dropLoose()), 0.5f, 1, 0.f);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (auto& c : cells) {
            if (c[1] < 0) continue;
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            cell(w.x, w.y, 0.5f, maskOf(c[0], c[1], inPiece), tintOf(p.type, dropLoose()), 1.f, 0, 0.f);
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
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        for (auto& c : cells) {
            const float px = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, py = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            cell(px, py, 0.5f * sc, maskOf(c[0], c[1], inPiece), tintOf(type, dropLoose()), alpha, 0, 0.f);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

void MyceliumWorld::sprite(vec2 p, float size, const vec3& col, float alpha) {
    if (alpha <= 0.004f || size <= 0.f) return;
    sprites_.push_back({{p.x, p.y, size, 0.f}, {col.x, col.y, col.z, alpha}});
}

// =====================================================================================================
// The HUD
// =====================================================================================================

void MyceliumWorld::drawHud(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    std::vector<float> v;
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? ugl::toLinear(r.color) : r.accent ? pal_.accent : pal_.veil;
        const float a = std::min(1.f, r.alpha);
        const float qd[6][6] = {{r.x, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y + r.h, c.x, c.y, c.z, a},
                                {r.x, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y + r.h, c.x, c.y, c.z, a}, {r.x, r.y + r.h, c.x, c.y, c.z, a}};
        for (auto& p : qd) v.insert(v.end(), p, p + 6);
    }
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 6));
}

// The lettering, by the host (text.hpp): Josefin Sans capitals, light and widely spaced, the numbers in its regular
// weight, the song, the variant and the notices in Yrsa italics; each line on a soft halo of the night's veil, in a
// glow of its ink. The inks are the scene's (linear), toned as the post tones the scene: dimmed, their highlights
// rolled off, to sRGB.
void MyceliumWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* caps = text::font(FONT_CAPS);
    text::Font* capsB = text::font(FONT_CAPSB);
    text::Font* ital = text::font(FONT_ITAL);
    const float s = height_ / 1080.f;
    const float b = smoothstepf(0.3f, 0.95f, bridge_.amount), dim = 1.f - dimT_ * 0.5f;
    auto tone = [&](const vec3& c0) {
        vec3 c = c0 * dim;
        for (float* v : {&c.x, &c.y, &c.z}) *v /= 1.f + std::max(*v - 0.75f, 0.f) * 0.7f;
        return ugl::toSrgb(c);
    };
    auto inkOf = [&](const vec3& c) { return tone(lerp(c, bridge_.ink, b)); };
    const vec3 ink = inkOf(pal_.ink), accent = inkOf(pal_.accent);
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    bool full = false; // the fuller halo
    // a run: its size and letter spacing in pixels, moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_WORLD: {
        // the name in spaced capitals, the variant in italics after it, a little higher
        std::string name, var;
        text::splitWorld(h.text, name, var);
        size_t n = 1;
        while (n < var.size() && ((unsigned char)var[n] & 0xC0) == 0x80) n++;
        if (!var.empty()) var = var.substr(0, n) + text::lower(var.substr(n));
        const float sz = base * 0.95f, tr = sz * 0.3f, vsz = base * 1.3f, gap = base * 0.7f;
        const float a = saturate(0.35f + h.alpha * 1.6f);
        put(caps, name, sz, tr, ink, a);
        if (!var.empty()) {
            // (the name's spacing stays after its last letter: the gap takes it back; each run was placed by its own
            // cap line)
            text::Span& v = out.add(var, ital, vsz, accent, 0.f, a * 0.9f);
            v.gap = (gap - tr) / vsz;
            v.dy = -sz * 0.2f + text::capHeight(ital) * vsz - text::capHeight(caps) * sz;
        }
        break;
    }
    case HUD_SECTION: put(caps, h.text, base * 0.85f, base * 0.55f, ink, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(ital, h.text, base * 1.55f, base * 0.02f, ink, h.alpha * 1.3f, -base * 0.3f); break;
    case HUD_INFO: put(caps, h.text, base * 0.68f, base * 0.25f, ink, saturate(alpha * 1.3f) * 0.85f); break;
    case HUD_LABEL: put(caps, h.text, base * 0.72f, base * 0.45f, inkOf(lerp(pal_.ink, pal_.accent, 0.5f)), saturate(alpha * 1.2f) * 0.92f); break;
    case HUD_VALUE: put(capsB, h.text, base * 1.08f, base * 0.1f, ink, alpha); break;
    case HUD_NOTICE: put(ital, h.text, base * 1.45f, base * 0.02f, accent, alpha); break;
    case HUD_KEY: put(capsB, h.text, base * 0.78f, base * 0.12f, ink, alpha); break;
    case HUD_TOAST: put(capsB, h.text, base * 1.2f, base * 0.5f, ink, alpha, -base * 0.15f); full = true; break;
    case HUD_TOAST_SUB: put(ital, h.text, base * 1.3f, base * 0.02f, accent, alpha * 0.9f); full = true; break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(capsB, h.text, base * 1.1f, base * 0.22f, ink, alpha, -base * 0.1f);
        else put(caps, h.text, base * 0.8f, base * 0.14f, h.accent ? accent : ink, alpha);
        full = true;
        break;
    default: put(caps, h.text, base * 0.8f, base * 0.12f, h.accent ? accent : ink, alpha); break;
    }
    // the letters as the scene drew them, on a halo of the veil, in a glow (gone with the bridge)
    text::Lettering& l = lettering_[full ? 1 : 0];
    l.glsl = shaders::LETTER_GLSL;
    l.p0 = vec4(tone(lerp(pal_.veil * 0.6f, bridge_.color, b)), full ? 0.85f : 0.6f);
    l.p1 = vec4(0.4f * (1.f - b), ugl::luma(lerp(pal_.veil, bridge_.color, b)) * dim, 0.f, 0.f);
    out.lettering = &l;
    out.look.weight = 0.2f / std::max(1.f, out.spans[0].size); // (small letters: as bold as linear blending made them)
    out.alpha = saturate(fade_);
}

// =====================================================================================================
// Frame
// =====================================================================================================

void MyceliumWorld::render(const Frame& f, GLuint fbo) {
    if (lattice_.tex2) lattice_.bind();
    if (sceneRescaled()) resize(width_, height_); // (the scene's buffers at its share of the resolution)
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    if (!f.bare) syncIds(game); // (a break's blank board keeps the stack's ids)
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !f.bare) { // (a break's blank board is never over)
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    over_ = approach(over_, overT_ >= 0.f ? saturate(overT_ / 3.5f) : 0.f, overT_ >= 0.f ? 10.f : 0.8f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += wdt;
    // around a song: the network drawn back into its heart (log reach), the camera standing back a little
    const float away = 1.f - smoothstepf(0.05f, 0.85f, f.setup) + smoothstepf(0.f, 0.85f, f.teardown);
    pull_ = 0.4f * away;

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    // a real drop, not a chorus (both rise into a peak): from the HUD's section, else from the music's pace
    bool sectionKnown = false, sectionDrop = false;
    for (const HudText& h : f.hud)
        if (h.role == HUD_SECTION) {
            sectionKnown = true;
            sectionDrop = h.text == "DROP";
        }
    const bool isDrop = dropMode_ && overT_ < 0.f && (sectionKnown ? sectionDrop : !music.hasSong || music.speed > 1.26f);

    // ---- The game's lines -> the growth (a new game grows a new network from a new spore).
    {
        // (on the 50-line scale: the song's pace, paceLines; a break: the growth as it was)
        const float lines = f.bare ? lines_ : paceLines(game, (float)extraLines(time_));
        if (netSeed_ == 0) { netSeed_ = seed_ ? seed_ : 1; netDirty_ = true; }
        if (linesShown_ >= 0 && lines < lines_ && !game.over()) {
            netSeed_ = splitmix64(netSeed_ + 0x9E37ull);
            netDirty_ = true;
            gBonus_ = 0.f;
            g_ = myc::growthOf(lines);
            gVel_ = 0.f;
            newT_ = 0.f;
            spores_.clear();
            pulses_.clear();
            for (Wave& w : waves_) w = Wave{};
            ground_ = -1;
        }
        lines_ = lines;
        if (netDirty_) uploadNet();
        if (isDrop && !wasDrop_) gBonus_ += 0.25f; // the drop spreads it a little farther
        gTarget_ = std::min(myc::G_MAX, myc::growthOf(lines) + gBonus_);
        if (linesShown_ < 0) { g_ = gTarget_; gVel_ = 0.f; }
        linesShown_ = lines;
        // a spurt: a critically damped spring toward the target, over a second or so
        const float w = 4.f;
        gVel_ += (w * w * (gTarget_ - g_) - 2.f * w * gVel_) * wdt;
        // capped (a line is a big step now the journey fits in one song): an early quad spreads a breath longer
        // instead of jolting the view
        gVel_ = std::min(gVel_, 3.f);
        g_ += gVel_ * wdt;
        if (g_ > gTarget_ + 0.001f && gVel_ > 0.f) { g_ = gTarget_; gVel_ = 0.f; }
        newT_ += dt;
    }
    spurt_ = approach(spurt_, 0.f, 1.2f, dt);
    burst_ = approach(burst_, 0.f, 0.8f, dt);
    // foreseen, the light draws in along the threads to the spore; on the hit it goes out as a wave through all of
    // the network, then another on each bar
    move_.move(isDrop, music, overT_ < 0.f && !f.bare, wdt);
    const bool coming = move_.how == DropMove::COMING;
    gather_ = approach(gather_, coming ? smoothstepf(0.f, 0.6f, move_.s) : 0.f, coming ? 6.f : 3.f, wdt);
    bool go = isDrop && !wasDrop_;
    if (go) barBeat_ = music.hasSong ? std::round(music.beat) : 0.0;
    else if (isDrop) {
        if (music.hasSong) { if (music.beat >= barBeat_ + 4.0 || music.beat < barBeat_ - 1.0) { go = true; barBeat_ = std::round(music.beat); } }
        else { barClock_ += wdt; if (barClock_ > 2.f) go = true; }
    }
    if (go) {
        barClock_ = 0.f;
        tintN_ = isDrop && !wasDrop_ ? 0 : tintN_ + 1;
        launchWave(1.f, (tintN_ < 4 ? tintN_ : 4 + (tintN_ - 4) / 2) % 3); // (a long drop: a color every other bar)
    }
    // the drop over: its own color comes back the same way
    if (!isDrop) {
        const int last = waves_[(waveNext_ + 3) % 4].paint ? waves_[(waveNext_ + 3) % 4].tint : ground_;
        if (last >= 0) launchWave(0.6f, -1);
    }
    wasDrop_ = isDrop;
    for (Wave& w : waves_) {
        if (w.amp <= 0.f && !w.paint) continue;
        w.q += 2.05f * wdt;
        if (w.paint && w.q > std::max(g_, gc_) + 1.6f) { ground_ = w.tint; w.paint = false; } // past the last thread and the light under it
        w.amp = std::max(0.f, w.amp - wdt * (w.q > g_ + 0.5f ? 0.9f : overT_ >= 0.f ? 2.f : 0.05f));
    }
    {
        const Palette target = paletteOf(variant_);
        if (!palSet_) { basePal_ = target; palSet_ = true; }
        else lerpPalette(basePal_, target, 1.f - std::exp(-dt * 1.0f));
        pal_ = basePal_;
        if (slow_ > 0.01f) {
            // slow motion: a hush, the night cooler and stiller, the moon brighter
            const float k = slow_;
            pal_.moonC = lerp(pal_.moonC, pal_.moonC * vec3(0.85f, 0.95f, 1.25f), k);
            pal_.mist = lerp(pal_.mist, pal_.mist * vec3(0.8f, 0.9f, 1.25f), k);
            pal_.dusk = lerp(pal_.dusk, pal_.dusk * vec3(0.6f, 0.8f, 1.2f), k);
        }
    }
    swell_ = approach(swell_, 0.f, 0.5f, dt);
    quadGlow_ = approach(quadGlow_, 0.f, 0.4f, dt);
    heart_ = approach(heart_, 0.f, 1.5f, dt);
    const float kick = std::max(music.kick, kickIn_);
    kickIn_ = approach(kickIn_, 0.f, 6.f, dt);
    kickGlow_ = std::max(approach(kickGlow_, 0.f, 4.f, dt), kick * wp);
    const float bridge = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    const float world = 1.f - smoothstepf(0.f, 0.7f, bridge);
    windPhase_ += wdt * (0.6f + 0.3f * wm + 0.4f * wp);

    // ---- The beat: pulses along the threads (mid: some of them every two beats; a peak: all of them, every beat).
    {
        bool beat = false;
        if (music.hasSong) {
            const double b = std::floor(music.beat);
            if (lastBeat_ < 0.0) lastBeat_ = b;
            if (b > lastBeat_) { lastBeat_ = b; beat = true; beatCount_++; }
        } else if (!f.paused) {
            beatClock_ += dt;
            if (beatClock_ > 0.5f) { beatClock_ -= 0.5f; beat = true; beatCount_++; }
        }
        if (beat && !f.paused && overT_ < 0.f && (int)pulses_.size() < 6) {
            const bool every = wp > 0.5f;
            if (wm > 0.4f && (every || beatCount_ % 2 == 0)) {
                const float q0 = std::log(camD_ * 0.01f);
                const float dur = every ? 1.6f : 2.2f;
                pulses_.push_back({q0, (g_ + 0.4f - q0) / dur, 0.35f + 0.25f * wp + 0.3f * kickGlow_, every ? 0.75f : 0.35f, 0.3f});
            }
        }
        for (Pulse& p : pulses_) p.q += p.speed * wdt;
        pulses_.erase(std::remove_if(pulses_.begin(), pulses_.end(), [&](const Pulse& p) { return p.q > g_ + 1.f; }), pulses_.end());
    }

    updateCamera(dt);
    const float G = g_;
    const float Gs = G - 2.5f * away; // the network as shown
    const float reach = std::exp(G);
    // meters per pixel per meter of distance (in the reduced resolution's pixels: the sizes under which things are culled
    // or held stay as they were)
    const float pxK = 2.f * tanH_ / skyT_.h;
    const vec3 fwdH(-std::sin(CAM_AZ), 0.f, -std::cos(CAM_AZ)), rightH(std::cos(CAM_AZ), 0.f, -std::sin(CAM_AZ));
    auto pxOf = [&](const vec3& p, float size) {
        const vec3 d = p - eye_;
        const float z = dot(d, look_);
        return z <= 0.f ? -1.f : size / (pxK * length(d));
    };
    auto inView = [&](const vec3& p, float rad) {
        const vec3 d = p - eye_;
        const float z = dot(d, look_);
        if (z < -rad) return false;
        const float zz = std::max(z, 1e-9f);
        const float sx = std::fabs(dot(d, camR_)) - rad, sy = std::fabs(dot(d, camU_)) - rad;
        return sx < zz * tanH_ * aspect_ * 1.1f && sy < zz * tanH_ * 1.1f;
    };

    // ---- The mushrooms: their state, the drop's wave reaching them, spores rising from their caps.
    const float capGlow = (0.8f + 0.1f * wm + 0.14f * wp + 0.1f * swell_ + 0.15f * quadGlow_ + 0.12f * kickGlow_) * pal_.glow * (1.f - 0.15f * gather_);
    minst_.clear();
    struct Light { vec3 p; float r; vec3 c; float score; };
    std::vector<Light> lights, auras; // (auras: the light in the air around the caps)
    std::vector<vec4> capSpots;   // where spores rise from (cap center, size)
    // (they come up as the camera gets there, a moment behind the network: never cut by the screen's edge)
    const float Gm = std::min(Gs, gc_ - 2.5f * away);
    for (Mushroom& m : shrooms_) {
        const float h = shroomHeight(m, Gm) * (m.form >= 0 ? formShown_[(size_t)m.form].k : 1.f);
        if (h <= 0.f) continue;
        const vec3 base = myc::toWorld(m.x, m.z, -0.03 * h);
        const vec3 up = myc::normalAt(m.x, m.z);
        // the drop's wave climbing it, the cap flaring, a cloud of spores
        const float mq = std::log(std::max(std::sqrt(m.x * m.x + m.z * m.z), 1e-6f));
        for (const Wave& w : waves_)
            if (w.amp > 0.3f && m.flareT > 1.f && w.q > mq && w.q < mq + 0.3f) m.flareT = 0.f;
        m.flareT += wdt;
        const float climb = m.flareT < 1.4f ? m.flareT / 0.9f : -1.f;
        m.flare = approach(m.flare, m.flareT > 0.7f && m.flareT < 2.f ? 1.f : 0.f, m.flareT < 2.f ? 4.f : 0.7f, dt);
        const vec3 capC = base + up * (h * 0.8f);
        const float px = pxOf(capC, h);
        if (m.flareT >= 0.8f && m.flareT - wdt < 0.8f) {
            for (int i = 0; i < 16 && (int)spores_.size() < MAX_SPORES; i++) {
                Spore s;
                s.p = capC + vec3(rng_.range(-1.f, 1.f), rng_.range(0.f, 0.3f), rng_.range(-1.f, 1.f)) * (h * m.capR);
                s.v = (up * rng_.range(0.15f, 0.45f) + vec3(rng_.range(-0.1f, 0.1f), 0.f, rng_.range(-0.1f, 0.1f))) * h;
                s.age = -rng_.range(0.f, 0.5f);
                s.life = rng_.range(3.f, 6.f);
                s.size = h * rng_.range(0.012f, 0.025f) * 0.7f;
                s.seed = rng_.uniform();
                s.col = lerp(tintAt(mq, m.color * 0.5f, pal_.cap[m.color]), pal_.pulse, 0.3f);
                spores_.push_back(s);
            }
        }
        if (px < 1.2f || !inView(capC, h)) continue;
        if (px > 0.f) capSpots.push_back(vec4(capC.x, capC.y, capC.z, h));
        const float open = shroomOpen(m, Gm);
        const vec3 capCol = tintAt(mq, m.color * 0.5f, pal_.cap[m.color]);
        const float wilt = smoothstepf(0.f, 1.f, over_);
        const float glow = capGlow * (1.f + 0.22f * m.flare) * (0.85f + 0.3f * m.seed) * m.dim;
        const vec3 lean(std::cos(m.leanA) * m.lean, 0.f, std::sin(m.leanA) * m.lean);
        const float v[20] = {base.x, base.y, base.z, h, up.x, up.y, up.z, m.capR,
                             capCol.x, capCol.y, capCol.z, (float)m.type,
                             open, glow, wilt, m.seed, lean.x, lean.y, lean.z, climb};
        minst_.insert(minst_.end(), v, v + 20);
        auras.push_back({capC + up * (h * 0.03f), h * m.capR * 3.4f, capCol, 0.1f * glow * open * (1.f - 0.8f * wilt)});
        if (open > 0.3f) {
            const vec3 lc = capCol * (glow * 0.55f * open * (1.f - 0.8f * wilt));
            lights.push_back({capC, h * m.capR * 1.3f, lc, px});
        }
    }
    std::sort(lights.begin(), lights.end(), [](const Light& a, const Light& b) { return a.score > b.score; });
    if (lights.size() > 6) lights.resize(6);

    // ---- Particles in the world: spores drifting up from the caps (from space: spore clouds drifting off).
    {
        const float rate = (1.f + 1.5f * wm + 3.f * wp + 10.f * burst_) * (overT_ >= 0.f ? 0.2f : 1.f);
        if (!f.paused) sporeAcc_ += rate * wdt;
        sporeAcc_ = std::min(sporeAcc_, 60.f);
        while (sporeAcc_ >= 1.f && !capSpots.empty() && (int)spores_.size() < MAX_SPORES) {
            sporeAcc_ -= 1.f;
            const vec4& c = capSpots[(size_t)rng_.irange(0, (int)capSpots.size() - 1)];
            const float h = c.w;
            const vec3 cp(c.x, c.y, c.z);
            const vec3 up = normalize(cp + vec3(0.f, R_E, 0.f));
            Spore s;
            s.p = cp + vec3(rng_.range(-0.3f, 0.3f), rng_.range(-0.05f, 0.1f), rng_.range(-0.3f, 0.3f)) * h;
            s.v = (up * rng_.range(0.05f, 0.15f) + vec3(rng_.range(-0.04f, 0.04f), 0.f, rng_.range(-0.04f, 0.04f))) * h;
            s.age = 0.f;
            s.life = rng_.range(4.f, 8.f);
            s.size = h * rng_.range(0.008f, 0.018f);
            s.seed = rng_.uniform();
            s.col = lerp(pal_.threadTip, pal_.cap[rng_.irange(0, 2)], 0.5f);
            spores_.push_back(s);
        }
        // from space: clouds of spores drifting off the glowing planet
        if (alt_ > 1.e5f && overT_ < 0.f && !f.paused) {
            const float k = smoothstepf(1.e5f, 1.e6f, alt_);
            spaceAcc_ += (6.f + 6.f * wp) * k * wdt;
            while (spaceAcc_ >= 1.f && (int)spores_.size() < MAX_SPORES) {
                spaceAcc_ -= 1.f;
                const float a = rng_.range(0.f, TAU), d = std::min(reach, 1.9e7f) * std::sqrt(rng_.uniform());
                const float x = std::cos(a) * d, z = std::sin(a) * d;
                Spore s;
                s.p = myc::toWorld(x, z, camD_ * 0.005f);
                const vec3 up = myc::normalAt(x, z);
                s.v = up * (camD_ * rng_.range(0.006f, 0.02f)) + vec3(rng_.range(-1.f, 1.f), 0.f, rng_.range(-1.f, 1.f)) * (camD_ * 0.003f);
                s.age = 0.f;
                s.life = rng_.range(5.f, 9.f);
                s.size = camD_ * rng_.range(0.0012f, 0.003f);
                s.seed = rng_.uniform();
                s.col = lerp(pal_.threadTip, pal_.cap[rng_.irange(0, 2)], rng_.range(0.2f, 0.7f));
                spores_.push_back(s);
            }
        }
        // the drop's waves lift spores off the ground as they pass: a veil of small lights that rises and drifts
        if (!f.paused)
            for (const Wave& w : waves_) {
                if (w.amp < 0.2f || w.q > g_ + 0.35f || w.q < g_ - 2.6f) continue;
                waveAcc_ += 150.f * w.amp * wdt;
                while (waveAcc_ >= 1.f && (int)spores_.size() < MAX_SPORES) {
                    waveAcc_ -= 1.f;
                    const float a = rng_.range(0.f, TAU), d = std::exp(w.q + rng_.range(-0.12f, 0.06f));
                    const float x = std::cos(a) * d, z = std::sin(a) * d;
                    if (!inView(myc::toWorld(x, z), d * 0.1f)) { waveAcc_ += 0.6f; continue; }
                    Spore s;
                    const float un = std::max(d, camD_ * 0.12f);
                    s.p = myc::toWorld(x, z, un * 0.01f);
                    s.v = myc::normalAt(x, z) * (un * rng_.range(0.03f, 0.13f)) + vec3(std::cos(a), 0.f, std::sin(a)) * (un * rng_.range(0.f, 0.05f));
                    s.age = 0.f;
                    s.life = rng_.range(2.5f, 5.5f);
                    s.size = camD_ * rng_.range(0.0016f, 0.0036f);
                    s.seed = rng_.uniform();
                    s.col = lerp(tintAt(w.q - 0.35f, rng_.uniform(), pal_.thread), vec3(1.f), rng_.range(0.05f, 0.35f)) * 0.9f;
                    spores_.push_back(s);
                }
            }
        // a quad: a burst of spores from the network's heart
        if (burst_ > 0.95f) {
            for (int i = 0; i < 60 && (int)spores_.size() < MAX_SPORES; i++) {
                Spore s;
                const float a = rng_.range(0.f, TAU), d = reach * std::sqrt(rng_.uniform()) * 0.7f;
                s.p = myc::toWorld(std::cos(a) * d, std::sin(a) * d, reach * 0.02f);
                const vec3 up = myc::normalAt(std::cos(a) * d, std::sin(a) * d);
                s.v = up * (reach * rng_.range(0.04f, 0.12f));
                s.age = -rng_.range(0.f, 0.6f);
                s.life = rng_.range(3.f, 5.f);
                s.size = reach * rng_.range(0.004f, 0.009f);
                s.seed = rng_.uniform();
                s.col = lerp(pal_.threadTip, pal_.pulse, rng_.uniform());
                spores_.push_back(s);
            }
            burst_ = 0.94f;
        }
        for (Spore& s : spores_) {
            s.age += wdt;
            const float fl = std::sin(time_ * 1.3f + s.seed * 40.f);
            s.p += (s.v + vec3(fl, 0.f, std::cos(time_ * 1.1f + s.seed * 20.f)) * (s.size * 0.6f)) * wdt;
        }
        spores_.erase(std::remove_if(spores_.begin(), spores_.end(), [](const Spore& s) { return s.age >= s.life; }), spores_.end());
    }

    // ---- 2D motes over the board.
    for (Mote& m : motes_) {
        m.drop = thrownAt(m.drop);
        m.age += dt;
        if (m.kind == 1) {
            const float t = smoothstepf(0.f, 1.f, saturate(m.age / m.life));
            const vec2 a = lerp2(m.from, m.ctl, t), b = lerp2(m.ctl, m.to, t);
            m.p = lerp2(a, b, t);
            if (m.age >= m.life && m.age - dt < m.life) heart_ = std::min(1.5f, heart_ + 0.08f);
        } else {
            m.p = add(m.p, mul(m.v, dt));
            if (m.kind == 3) m.v = mul(m.v, std::exp(-2.5f * dt));
        }
    }
    motes_.erase(std::remove_if(motes_.begin(), motes_.end(), [](const Mote& m) { return m.age >= m.life; }), motes_.end());
    for (auto& fd : fading_) fd.t += dt * clearPace_;
    fading_.erase(std::remove_if(fading_.begin(), fading_.end(), [](const Fading& x) { return x.t > CLEAR_T; }), fading_.end());

    sprites_.clear();
    for (const Mote& m : motes_) {
        if (m.age < 0.f || f.bare) continue; // (the motes over the board: none in a break)
        const float t = m.age / m.life;
        float a = smoothstepf(0.f, 0.12f, t) * (1.f - smoothstepf(0.6f, 1.f, t)) * m.bright;
        if (m.kind == 1) a = smoothstepf(0.f, 0.08f, t) * (1.f - smoothstepf(0.85f, 1.f, t)) * m.bright;
        sprite(m.p, m.size * (m.kind == 1 ? 2.f : 1.6f), moteColor(m), a * world);
    }
    cells_.clear();
    if (!f.bare) buildBoard(game); // (a break: the world alone)

    // ---- Ground cover, houses, things in the air: built for the view.
    finst_.clear();
    ginst_.clear();
    auto glow = [&](const vec3& p, float size, const vec3& c, float a, int mode, float seed, float spin, float param = 0.f) {
        a *= world;
        if (a <= 0.004f) return;
        const float q[12] = {p.x, p.y, p.z, size, c.x, c.y, c.z, a, (float)mode, seed, spin, param};
        ginst_.insert(ginst_.end(), q, q + 12);
    };
    auto puff = [&](const vec3& c, float r, const vec3& col, float seed, const vec3& clump, float a, int kind, float under) {
        a *= world;
        if (a <= 0.004f) return;
        const float q[16] = {c.x, c.y, c.z, r, col.x, col.y, col.z, seed, clump.x, clump.y, clump.z, a, (float)kind, under, 0.f, 0.f};
        finst_.insert(finst_.end(), q, q + 16);
    };
    {
        const float H = (float)skyT_.h;
        // the forms on the left: each withdraws, over a second, once it comes to the scores
        const float scoresX = (layout::LEFT_COLUMN[0] - viewC_.x) / viewH_.x;
        for (Form& fm : formShown_) fm.right = -9.f;
        auto reachR = [&](int form, float x, float zz, float half) { // its right side there
            const vec3 d = myc::toWorld(x, zz) - eye_;
            const float z = dot(d, look_);
            if (z > 0.f) formShown_[(size_t)form].right = std::max(formShown_[(size_t)form].right, (dot(d, camR_) + half) / (z * tanH_ * aspect_));
        };
        for (const Plant& pl : plants_) {
            static const float HALF[9] = {0.3f, 0.6f, 0.25f, 0.5f, 0.5f, 0.5f, 1.f, 0.95f, 0.3f}; // (their half widths, by kind)
            if (pl.form >= 0) reachR(pl.form, pl.x, pl.z, pl.s * HALF[pl.kind]);
        }
        for (const Mushroom& m : formShrooms_) reachR(m.form, m.x, m.z, m.h0 * 0.8f);
        for (Form& fm : formShown_) {
            const bool in = fm.right > -8.f && fm.right < scoresX + (fm.k > 0.5f ? 0.02f : 0.f);
            fm.k = std::clamp(fm.k + (in ? dt : -dt) / 1.1f, 0.f, 1.f);
        }
        for (const Plant& pl : plants_) {
            const float s = pl.s;
            const vec3 base = myc::toWorld(pl.x, pl.z);
            const float d = length(base - eye_);
            const float px = s / (pxK * std::max(d, 1e-9f));
            float a = smoothstepf(2.5f, 6.f, px) * (1.f - smoothstepf(H * 0.3f, H * 0.6f, px)) * smoothstepf(0.6f * s, 1.6f * s, d) *
                            smoothstepf(0.55f * camD_, 0.95f * camD_, d) *
                            (1.f - macro_ * smoothstepf(3.f * camD_, 8.f * camD_, d)) *   // out of focus far behind a macro
                            (pl.kind == 5 ? 1.f - smoothstepf(H * 0.1f, H * 0.2f, px) : pl.kind == 4 ? 1.f - smoothstepf(H * 0.14f, H * 0.26f, px) : 1.f);
            if (pl.form >= 0) // (a form on the left: it may stand large, and near)
                a = smoothstepf(2.5f, 6.f, px) * (pl.kind == 8 ? 1.f : 1.f - smoothstepf(H * 0.6f, H * 1.1f, px)) * smoothstepf(0.3f * camD_, 0.5f * camD_, d) *
                    smoothstepf(0.f, 1.f, formShown_[(size_t)pl.form].k);
            if (a <= 0.01f || !inView(base + vec3(0.f, s, 0.f), s * 3.f)) continue;
            const float rho = std::sqrt(pl.x * pl.x + pl.z * pl.z);
            float under = std::exp(-sq(rho / (reach * 0.8f))) * 0.9f * (1.f - over_) * pal_.glow;
            under = under * 0.55f + 0.9f * waveLight(std::log(std::max(rho, 1e-6f))) * smoothstepf(4.f, 1.f, rho / reach);
            Rng pr((uint64_t)(pl.seed * 1e9) + 7);
            const float sw = std::sin(windPhase_ * 1.3f + pl.seed * 30.f) * (0.06f + 0.1f * wp);
            switch (pl.kind) {
            case 0: {   // a moss sprig: a little clump, its capsules on their setae
                const vec3 cl = base + vec3(0.f, s * 0.15f, 0.f);
                for (int i = 0; i < 5; i++) {
                    const vec3 o(pr.range(-0.35f, 0.35f) * s, pr.range(0.05f, 0.3f) * s, pr.range(-0.35f, 0.35f) * s);
                    puff(base + o, s * pr.range(0.16f, 0.26f), pal_.floraLit * pr.range(0.8f, 1.2f), pr.uniform(), cl, a, 1, under);
                }
                if (pr.chance(0.35f)) {
                    const vec3 o(pr.range(-0.3f, 0.3f) * s, 0.f, pr.range(-0.3f, 0.3f) * s);
                    glow(base + o, s * pr.range(0.5f, 0.8f), lerp(pal_.litter, pal_.floraLit, 0.5f) * 0.6f, a * 0.7f, 10, pr.uniform(), 0.04f, 1.f);
                }
                break;
            }
            case 1: {   // a moss cushion
                // a cushion: low and round, a few balls sunk into one another
                const int n = pr.irange(5, 8);
                for (int i = 0; i < n; i++) {
                    const float aa = pr.range(0.f, TAU), dd = std::sqrt(pr.uniform()) * 0.5f * s, r0 = s * (0.4f - 0.36f * dd / s) * pr.range(0.8f, 1.1f);
                    puff(base + vec3(std::cos(aa) * dd, r0 * 0.25f, std::sin(aa) * dd), r0, lerp(pal_.moss, pal_.floraLit, pr.range(0.3f, 0.9f)), pr.uniform(),
                         base - vec3(0.f, s * 0.4f, 0.f), a, 1, under);
                }
                break;
            }
            case 2:     // a pebble
                puff(base + vec3(0.f, s * 0.02f, 0.f), s * pr.range(0.25f, 0.4f) * 0.6f, pal_.rock * pr.range(0.8f, 1.2f), pr.uniform(),
                     base - vec3(0.f, s, 0.f), a, 2, under);
                break;
            case 3:     // a grass tuft
                glow(base, s * 0.6f, lerp(pal_.flora, pal_.floraLit, 0.5f) * 0.9f, a * (1.f - smoothstepf(H * 0.12f, H * 0.25f, px)), 3, pl.seed, sw);
                break;
            case 4: {   // a bush
                // a bush: a full round mass down to the ground, small balls of leaves breaking its outline
                const int n = pr.irange(9, 13);
                const float wd = pr.range(0.34f, 0.5f), ht = pr.range(0.45f, 0.75f);
                for (int i = 0; i < n; i++) {
                    const float aa = i * 2.4f + pr.range(-0.4f, 0.4f), k = (i + 0.5f) / n, dd = std::sqrt(1.f - k * k) * wd * s;
                    puff(base + vec3(std::cos(aa) * dd, k * ht * s, std::sin(aa) * dd), s * lerpf(0.34f, 0.22f, k) * pr.range(0.8f, 1.2f),
                         lerp(pal_.flora, pal_.floraLit, 0.35f * k) * pr.range(0.8f, 1.2f), pr.uniform(), base + vec3(0.f, 0.1f * s, 0.f), a, 0, under);
                }
                break;
            }
            case 7:     // a fern
                glow(base - vec3(0.f, s * 0.06f, 0.f), s, lerp(pal_.flora, pal_.floraLit, 0.45f), a, 13, pl.seed, sw * 0.6f);
                break;
            case 8: {   // a great tree: its foot, its trunk, its crown far up
                glow(base - vec3(0.f, s * 0.05f, 0.f), s, lerp(pal_.bark, pal_.rock, 0.35f), a, 14, pl.seed, 0.f);
                for (int i = 0; i < 12; i++) {
                    const float k = (i + 0.5f) / 12.f, aa2 = i * 2.4f, rr = 0.6f * s * std::sin(PI * (0.2f + 0.7f * k));
                    puff(base + vec3(std::cos(aa2) * rr, s * lerpf(1.55f, 2.5f, k), std::sin(aa2) * rr), s * lerpf(0.5f, 0.32f, k), lerp(pal_.flora, pal_.floraLit, 0.3f * k), pr.uniform(),
                         base + vec3(0.f, 1.8f * s, 0.f), a, 0, under * 0.3f);
                }
                break;
            }
            case 6:     // a dew drop on the moss
                puff(base + vec3(0.f, s * 0.75f, 0.f), s, pal_.floraLit, pl.seed, base - vec3(0.f, s, 0.f), a, 3,
                     under);
                break;
            default: {  // a tree: a trunk, a round crown of puffs
                // a tall tree: a slender trunk, its leaves in a few tiers of balls, wide low down, light at the top
                const float th = s * pr.range(1.5f, 2.4f), cw = s * pr.range(0.3f, 0.44f), y0 = pr.range(0.42f, 0.6f);
                glow(base, th * 0.5f, lerp(pal_.bark, pal_.mist, 0.25f), a, 10, pl.seed, pr.range(0.028f, 0.045f), 0.f);
                const int n = pr.irange(8, 11);
                for (int i = 0; i < n; i++) {
                    const float k = (i + 0.5f) / n, aa = i * 2.4f + pr.range(-0.5f, 0.5f), rr = cw * std::sin(PI * (0.22f + 0.72f * k)) * pr.range(0.5f, 1.f);
                    puff(base + vec3(std::cos(aa) * rr, th * lerpf(y0, 1.02f, k), std::sin(aa) * rr), s * pr.range(0.24f, 0.36f) * lerpf(1.1f, 0.65f, k),
                         lerp(pal_.flora, pal_.floraLit, 0.3f * k) * pr.range(0.75f, 1.15f), pr.uniform(), base + vec3(0.f, th * 0.6f, 0.f), a, 0, under * 0.4f);
                }
                break;
            }
            }
        }
        // the village
        for (const House& h : houses_) {
            const vec3 p = myc::toWorld(h.x, h.z);
            const float px = h.w / (pxK * std::max(length(p - eye_), 1e-9f));
            const float a = smoothstepf(1.5f, 4.f, px) * (1.f - smoothstepf(120.f, 300.f, px));
            if (a > 0.01f && inView(p, h.w)) glow(p, h.h, lerp(pal_.bark, pal_.rock, 0.5f) * 0.8f, a * world, 11, h.seed, 0.f);
        }
        // hot-air balloons over the valley, glowing from their burners
        const float ballK = smoothstepf(25.f, 120.f, alt_); // (specks from the ground: none)
        if (alt_ < 4.e4f && ballK > 0.f) {
            Rng br(0xBA11ull);
            for (int i = 0; i < 4; i++) {
                const float f = br.range(600.f, 4500.f), rr = br.range(-3500.f, 800.f);
                const float hh = br.range(250.f, 1400.f);
                const vec3 q = fwdH * f + rightH * rr;
                const vec3 p = myc::toWorld(q.x + time_ * 1.2f, q.z, hh + std::sin(time_ * 0.3f + i) * 5.f);
                glow(p, br.range(11.f, 17.f), pal_.cap[i % 3] * 0.8f, world * ballK, 7, br.uniform(), time_ + i * 1.7f);
            }
        }
        // airliners at cruising height, their lights blinking
        if (alt_ > 300.f && alt_ < 3.e5f) {
            Rng ar(0xA1B2ull);
            for (int i = 0; i < 4; i++) {
                const float a = ar.range(0.f, TAU), d = ar.range(3000.f, 25000.f), dir = ar.range(0.f, TAU);
                const float hh = ar.range(9000.f, 11500.f);
                const float u = std::fmod(time_ * 240.f + ar.range(0.f, 6e4f), 6e4f) - 3e4f;
                const vec3 p = myc::toWorld(std::cos(a) * d + std::cos(dir) * u, std::sin(a) * d + std::sin(dir) * u, hh);
                glow(p, 30.f, pal_.cloudShade, world, 12, ar.uniform(), time_ + i);
            }
        }
        // satellites in orbit
        if (alt_ > 5.e4f) {
            Rng sr(0x5A7Eull);
            for (int i = 0; i < 7; i++) {
                const float h = sr.range(3.5e5f, 1.4e6f);
                const float tilt = sr.range(-0.5f, 0.5f), az = sr.range(0.f, TAU);
                const vec3 u = normalize(vec3(std::sin(tilt) * std::cos(az), std::cos(tilt), std::sin(tilt) * std::sin(az)));
                const vec3 v = normalize(cross(u, vec3(std::cos(az + 1.f), 0.f, std::sin(az + 1.f))));
                const float th = sr.range(-0.4f, 0.4f) + time_ * sr.range(0.004f, 0.012f) * (sr.chance(0.5f) ? 1.f : -1.f);
                const float rr = R_E + h;
                const vec3 p = vec3(0.f, -R_E, 0.f) + (u * std::cos(th) + v * std::sin(th)) * rr;
                glow(p, 2200.f * std::sqrt(h / 4.e5f), vec3(1.f), world * smoothstepf(5.e4f, 2.e5f, alt_), 6, sr.uniform(), time_ + i);
            }
        }
        // the spore: the network's heart, glowing
        {
            const float hs = std::max(0.00025f, camD_ * 0.004f);
            const float hb = (0.55f + 0.5f * heart_ + 0.3f * spurt_) * (1.f - 0.8f * over_) * std::exp(-std::max(0.f, G - 6.f) * 0.25f);
            glow(vec3(0.f, 0.00012f, 0.f), hs, lerp(pal_.threadTip, vec3(1.f), 0.3f), hb * world, 0, 0.f, 0.f);
            if (gather_ > 0.01f) glow(vec3(0.f, 0.00012f, 0.f), hs * (3.f + 5.f * gather_), lerp(tintAt(waves_[0].q - 9.f, 0.5f, pal_.thread), pal_.threadTip, 0.35f), 0.45f * gather_ * world, 0, 0.f, 0.f);
            if (heart_ > 0.05f) glow(vec3(0.f, 0.00012f, 0.f), hs * 2.5f, pal_.threadTip, heart_ * 0.5f * world, 9, 0.f, 0.f);
        }
        for (const Light& a : auras) glow(a.p, a.r, a.c, a.score, 0, 0.f, 0.f);
        for (const Spore& s : spores_) {
            if (s.age < 0.f) continue;
            const float t = s.age / s.life;
            const float a = smoothstepf(0.f, 0.1f, t) * (1.f - smoothstepf(0.6f, 1.f, t)) * (0.75f + 0.25f * std::sin(time_ * 3.f + s.seed * 40.f));
            glow(s.p, s.size, s.col, a * world, 0, s.seed, 0.f);
        }
    }

    split_.begin(sceneSplit(), f.time);
    // =========================================================== the world (the sky at a reduced resolution, the meshes
    // multisampled at the full resolution)
    // the macro start: the background out of focus (a thicker mist behind the tuft, a soft tree line and moon, few
    // stars), until the network is some 30 cm across
    const float macro = macro_;
    const float mistK = (1.f / (lerpf(lerpf(14.f, 40.f, smoothstepf(1.f, 300.f, camD_)), 4.5f, macro) * camD_)) *
                        (1.f - smoothstepf(1000.f, 20000.f, camD_));
    float wv[16] = {};
    float ta[20] = {}, tb[15] = {};
    auto putTint = [&](int i, int t) {
        const vec3 a = t < 0 ? pal_.thread : ugl::toLinear(hex(TINTS[wrapV(variant_)][t % 3][0])), b = t < 0 ? pal_.thread : ugl::toLinear(hex(TINTS[wrapV(variant_)][t % 3][1]));
        ta[i * 4] = a.x; ta[i * 4 + 1] = a.y; ta[i * 4 + 2] = a.z; ta[i * 4 + 3] = t < 0 ? 0.f : 1.f;
        tb[i * 3] = b.x; tb[i * 3 + 1] = b.y; tb[i * 3 + 2] = b.z;
    };
    putTint(0, ground_);
    for (int i = 0; i < 4; i++) { // the oldest first
        const Wave& w = waves_[(waveNext_ + i) % 4];
        wv[i * 4] = w.q; wv[i * 4 + 1] = w.amp; wv[i * 4 + 2] = w.paint ? 1.f : 0.f;
        putTint(i + 1, w.tint);
    }
    auto setLight = [&](GLuint p) {
        glUniform4fv(glGetUniformLocation(p, "uWaves"), 4, wv);
        glUniform4fv(glGetUniformLocation(p, "uTintA"), 5, ta);
        glUniform3fv(glGetUniformLocation(p, "uTintB"), 5, tb);
        set3f(p, "uEye", eye_);
        set3f(p, "uMoonDir", moonLight_);
        set3f(p, "uMoonC", pal_.moonC * (0.55f + 0.05f * wp));
        set3f(p, "uAmbC", pal_.ambient);
        set3f(p, "uMistC", pal_.mist);
        set3f(p, "uNetC", pal_.thread);
        set1f(p, "uFogK", 2.e-5f);
        set1f(p, "uMistK", mistK);
        set1f(p, "uMacro", macro);
        set1f(p, "uAlt", alt_);
        set1f(p, "uTime", time_);
        set1f(p, "uBridge", bridge);
        set3f(p, "uBridgeCol", bridge_.color);
    };
    skyT_.bind();
    glClearColor(0, 0, 0, 0);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    // the sky, the planet, space (it writes the planet's depth)
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(GL_TRUE);
    glUseProgram(progSky_);
    setLight(progSky_);
    setMat(progSky_, "uVP", vp3_);
    set3f(progSky_, "uLook", look_);
    set3f(progSky_, "uCamR", camR_);
    set3f(progSky_, "uCamU", camU_);
    set2f(progSky_, "uTan", tanH_ * aspect_, tanH_);
    set1f(progSky_, "uPix", pxK);
    set1f(progSky_, "uStars", pal_.stars);
    set4f(progSky_, "uMoonS", moonS_.x, moonS_.y, moonS_.z, 0.f);
    set3f(progSky_, "uMossLit", pal_.floraLit);
    set1f(progSky_, "uDrift", cloudDrift_ * 0.0012f);
    set1f(progSky_, "uCamD", camD_);
    set1f(progSky_, "uHills", 1.f - smoothstepf(30.f, 1500.f, alt_));
    set1f(progSky_, "uReach", reach);
    set1f(progSky_, "uPoolK", pal_.pool * (0.25f + 0.04f * wp + 0.1f * heart_ + 0.06f * swell_) * (1.f - 0.3f * gather_) * (1.f - 0.85f * over_));
    set3f(progSky_, "uSunDir", sunDir_);
    set3f(progSky_, "uSkyTop", pal_.skyTop);
    set3f(progSky_, "uSkyLow", pal_.skyLow);
    set3f(progSky_, "uDusk", pal_.dusk);
    set3f(progSky_, "uSpaceC", pal_.spaceC);
    set3f(progSky_, "uNebulaC", pal_.nebula);
    set3f(progSky_, "uMoss", pal_.moss);
    set3f(progSky_, "uSoil", pal_.soil);
    set3f(progSky_, "uLitter", pal_.litter);
    set3f(progSky_, "uField", pal_.field);
    set3f(progSky_, "uForest", pal_.forest);
    set3f(progSky_, "uLand", pal_.land);
    set3f(progSky_, "uOcean", pal_.ocean);
    set3f(progSky_, "uCity", pal_.city);
    {
        set4f(progSky_, "uVillage", villageW_.x, villageW_.y, villageW_.z, 230.f);
        float lp[24] = {}, lc[24] = {};
        for (size_t i = 0; i < lights.size(); i++) {
            lp[i * 4 + 0] = lights[i].p.x; lp[i * 4 + 1] = lights[i].p.y; lp[i * 4 + 2] = lights[i].p.z; lp[i * 4 + 3] = lights[i].r;
            lc[i * 4 + 0] = lights[i].c.x * world; lc[i * 4 + 1] = lights[i].c.y * world; lc[i * 4 + 2] = lights[i].c.z * world;
        }
        glUniform4fv(glGetUniformLocation(progSky_, "uLightP"), 6, lp);
        glUniform4fv(glGetUniformLocation(progSky_, "uLightC"), 6, lc);
    }
    ugl::drawFullscreen();

    // ---- the meshes, multisampled, over the sky upsampled with its depth
    msT_.bind();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(progUp_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, skyT_.tex);
    set1i(progUp_, "uColor", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, skyT_.depthTex);
    set1i(progUp_, "uDepth", 1);
    glActiveTexture(GL_TEXTURE0);
    ugl::drawFullscreen();

    glDepthFunc(GL_LESS);
    // the mushrooms
    if (!minst_.empty()) {
        glUseProgram(progShroom_);
        setLight(progShroom_);
        setMat(progShroom_, "uVP", vp3_);
        set3f(progShroom_, "uStemC", pal_.stem);
        set1f(progShroom_, "uCapGlow", world);
        glBindVertexArray(shroomVao_);
        glBindBuffer(GL_ARRAY_BUFFER, shroomInst_);
        glBufferData(GL_ARRAY_BUFFER, minst_.size() * sizeof(float), minst_.data(), GL_STREAM_DRAW);
        glDrawElementsInstanced(GL_TRIANGLES, shroomIdx_, GL_UNSIGNED_INT, nullptr, (GLsizei)(minst_.size() / 20));
    }
    // the ground cover's puffs
    if (!finst_.empty()) {
        glUseProgram(progPuff_);
        setLight(progPuff_);
        setMat(progPuff_, "uVP", vp3_);
        set3f(progPuff_, "uCamR", camR_);
        set3f(progPuff_, "uCamU", camU_);
        set1f(progPuff_, "uPx", pxK);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
        glBindVertexArray(puffVao_);
        glBindBuffer(GL_ARRAY_BUFFER, puffVbo_);
        glBufferData(GL_ARRAY_BUFFER, finst_.size() * sizeof(float), finst_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)(finst_.size() / 16));
        glDisable(GL_BLEND);
    }

    // ---- Transparent: the clouds (far to near), the sea of clouds, the threads, then the lights in the air.
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
    // The clouds drift with the wind (integrated: a change of pace never jumps the field). Each puff fades in and
    // out over a second or more on screen whatever the growth's speed: its wanted opacity (none too close to the
    // camera, under a pixel or two, or high in space) is only followed at a limited rate.
    cloudDrift_ += wdt * (5.f + 6.f * wm + 6.f * wp);
    seaDrift_ += wdt * (8.f + 10.f * wm + 10.f * wp);
    if (cloudA_.size() != clouds_.size()) cloudA_.assign(clouds_.size(), -1.f);
    // where the camera will be in a moment (its smoothed velocity): a puff it is heading into fades out before it
    // gets there, never all at once as it passes through
    if (dt > 1e-4f) {
        if (eyeSet_) eyeVel_ = lerp(eyeVel_, (eye_ - prevEye_) / dt, 1.f - std::exp(-dt * 12.f));
        prevEye_ = eye_;
        eyeSet_ = true;
    }
    const vec3 eyeAhead = eye_ + eyeVel_ * 1.3f;
    if (alt_ < 2.5e5f || cloudsOn_) {
        std::vector<std::pair<float, int>> order;
        order.reserve(clouds_.size());
        const float drift = cloudDrift_;
        const float highK = (1.f - smoothstepf(6.e4f, 2.e5f, alt_)) * smoothstepf(60.f, 500.f, alt_); // (from the ground: the sky shader's long thin ones alone)
        const float step = std::min(dt, 0.1f) / 1.2f;   // a full fade in some 1.2 s at least
        cloudsOn_ = false;
        for (size_t i = 0; i < clouds_.size(); i++) {
            const vec3 p = clouds_[i].p + vec3(drift, 0.f, 0.f);
            const vec3 d = p - eye_;
            const float d2 = dot(d, d);
            const float dEye = std::sqrt(d2);
            const float rPx = clouds_[i].r / std::max(pxK * dEye, 1e-9f);
            const float dAhead = length(p - eyeAhead);
            // and none while it sweeps across the view (the camera shooting up through the layer on a spurt or a
            // drop: its angular speed, the camera's speed over its distance), so it never flashes by
            const float sweep = length(eyeVel_) / std::max(dEye, 1.f);
            const float want = smoothstepf(clouds_[i].r * 1.2f, clouds_[i].r * 3.5f, std::min(dEye, dAhead)) * smoothstepf(0.6f, 2.f, rPx) *
                               (1.f - smoothstepf(0.25f, 0.8f, sweep)) * highK *
                               smoothstepf(1.4f, 2.6f, std::min(dEye, dAhead) / camD_); // (beyond the network, never over it)
            float& ca = cloudA_[i];
            // (out of the view it may change at once: nobody sees it, and it comes in faint if it sweeps in)
            ca = ca < 0.f || !inView(p, clouds_[i].r) ? want : ca + std::clamp(want - ca, -step, step);
            if (ca <= 0.002f) continue;
            cloudsOn_ = true;
            order.push_back({d2, (int)i});
        }
        std::sort(order.begin(), order.end(), [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first > b.first; });
        cinst_.clear();
        for (auto& o : order) {
            const Puff& pf = clouds_[o.second];
            const vec3 p = pf.p + vec3(drift, 0.f, 0.f);
            const float a = smoothstepf(0.f, 1.f, cloudA_[o.second]) * 0.9f;
            const float rho = std::sqrt(p.x * p.x + p.z * p.z);
            const float under = std::exp(-sq(rho / (reach * 0.8f))) * (1.f - over_);
            const float q[8] = {p.x, p.y, p.z, pf.r, pf.seed, a, under, 0.f};
            cinst_.insert(cinst_.end(), q, q + 8);
        }
        if (!cinst_.empty()) {
            glUseProgram(progCloud_);
            setLight(progCloud_);
            setMat(progCloud_, "uVP", vp3_);
            set3f(progCloud_, "uCamR", camR_);
            set3f(progCloud_, "uCamU", camU_);
            set3f(progCloud_, "uCloudLit", pal_.cloudLit);
            set3f(progCloud_, "uCloudShade", pal_.cloudShade);
            set1f(progCloud_, "uDepthMax", 2000.f * camD_);
            glBindVertexArray(cloudVao_);
            glBindBuffer(GL_ARRAY_BUFFER, cloudVbo_);
            glBufferData(GL_ARRAY_BUFFER, cinst_.size() * sizeof(float), cinst_.data(), GL_STREAM_DRAW);
            // the colors far to near without writing depth (far puffs share nearly the same compressed depth: a near
            // one must not be rejected by a far one drawn before it), then their depth alone, so the threads and the
            // lights drawn after stay behind them
            glDepthMask(GL_FALSE);
            glDepthFunc(GL_LEQUAL);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)(cinst_.size() / 8));
            glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_LESS);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)(cinst_.size() / 8));
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        }
    }
    {
        // the sea of clouds under the camera once above them, eased the same way
        const float want = smoothstepf(CLOUD_Y + 200.f, CLOUD_Y + 1800.f, std::min(eye_.y, eyeAhead.y));
        seaA_ = seaA_ < 0.f ? want : seaA_ + std::clamp(want - seaA_, -std::min(dt, 0.1f) / 1.2f, std::min(dt, 0.1f) / 1.2f);
    }
    if (eye_.y > CLOUD_Y + 200.f && seaA_ > 0.002f) {
        glUseProgram(progSea_);
        setLight(progSea_);
        setMat(progSea_, "uVP", vp3_);
        set3f(progSea_, "uLook", look_);
        set3f(progSea_, "uCamR", camR_);
        set3f(progSea_, "uCamU", camU_);
        set3f(progSea_, "uSunDir", sunDir_);
        set2f(progSea_, "uTan", tanH_ * aspect_, tanH_);
        set1f(progSea_, "uPix", pxK);
        set1f(progSea_, "uCloudY", CLOUD_Y);
        set1f(progSea_, "uDrift", seaDrift_);
        set1f(progSea_, "uFade", 0.42f * smoothstepf(0.f, 1.f, seaA_));
        set3f(progSea_, "uCloudLit", pal_.cloudLit);
        set3f(progSea_, "uCloudShade", pal_.cloudShade);
        glDepthMask(GL_FALSE); // (sheer: the threads shine through it)
        ugl::drawFullscreen();
    }
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    // the threads (additive)
    if (threadCount_ > 0) {
        float pu[24] = {};
        for (size_t i = 0; i < pulses_.size() && i < 6; i++) {
            pu[i * 4 + 0] = pulses_[i].q; pu[i * 4 + 1] = pulses_[i].amp; pu[i * 4 + 2] = pulses_[i].width; pu[i * 4 + 3] = pulses_[i].frac;
        }
        glUseProgram(progThread_);
        setLight(progThread_);
        setMat(progThread_, "uVP", vp3_);
        set3f(progThread_, "uCamR", camR_);
        set3f(progThread_, "uCamU", camU_);
        set1f(progThread_, "uG", Gs);
        set1f(progThread_, "uPx", pxK);
        set1f(progThread_, "uNear", camD_);
        set3f(progThread_, "uTipC", pal_.threadTip);
        set3f(progThread_, "uPulseC", pal_.pulse);
        flowDir_ = approach(flowDir_, gather_ > 0.02f && move_.how == DropMove::COMING ? -1.f : 1.f, 2.5f, dt);
        flow_ = std::fmod(flow_ + wdt * (0.16f + 0.12f * wm + 0.16f * wp) * flowDir_ * (flowDir_ < 0.f ? 2.2f : 1.f) + 64.f, 64.f);
        set1f(progThread_, "uFlow", flow_);
        set1f(progThread_, "uFlowDir", flowDir_);
        set1f(progThread_, "uFlowK", (0.6f + 0.25f * wm + 0.35f * wp + 0.5f * gather_) * (1.f - over_));
        set1f(progThread_, "uBright", (1.f + 0.06f * wm + 0.1f * wp + 0.1f * swell_ + 0.12f * quadGlow_ + 0.08f * heart_ - 0.25f * std::max(gather_, move_.s)) * (1.f + 0.3f * smoothstepf(1.e6f, 1.e7f, alt_)) * pal_.glow * world);
        set1f(progThread_, "uOver", smoothstepf(0.f, 1.f, over_));
        glUniform4fv(glGetUniformLocation(progThread_, "uPulse"), 6, pu);
        glBlendFunc(GL_ONE, GL_ONE);
        glBindVertexArray(threadVao_);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, threadCount_);
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
    }
    if (!ginst_.empty()) {
        glUseProgram(progGlow_);
        setLight(progGlow_);
        setMat(progGlow_, "uVP", vp3_);
        set3f(progGlow_, "uCamR", camR_);
        set3f(progGlow_, "uCamU", camU_);
        set1f(progGlow_, "uPx", pxK);
        set3f(progGlow_, "uMossF", pal_.floraLit);
        glBindVertexArray(glowVao_);
        glBindBuffer(GL_ARRAY_BUFFER, glowVbo_);
        glBufferData(GL_ARRAY_BUFFER, ginst_.size() * sizeof(float), ginst_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)(ginst_.size() / 12));
    }
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    msT_.resolve(worldT_, sceneSplit() > 1);

    // ---- The bloom (the sky's resolution / 4, its taps as far apart as before).
    bloomA_.bind();
    glUseProgram(progBright_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, worldT_.tex);
    set1i(progBright_, "uSrc", 0);
    set2f(progBright_, "uTexel", 1.f / skyT_.w, 1.f / skyT_.h);
    set1f(progBright_, "uThreshold", 0.3f);
    ugl::drawFullscreen();
    for (int pass = 0; pass < 2; pass++) {
        bloomB_.bind();
        glUseProgram(progBlur_);
        glBindTexture(GL_TEXTURE_2D, bloomA_.tex);
        set1i(progBlur_, "uSrc", 0);
        set2f(progBlur_, "uDir", 1.f / bloomA_.w, 0.f);
        ugl::drawFullscreen();
        bloomA_.bind();
        glBindTexture(GL_TEXTURE_2D, bloomB_.tex);
        set2f(progBlur_, "uDir", 0.f, 1.f / bloomA_.h);
        ugl::drawFullscreen();
    }
    split_.end({&worldT_, &bloomA_}, &vp3_, &eye_);

    // =========================================================== the scene (full resolution)
    sceneT_.bind();
    glUseProgram(progComp_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, ugl::fsrScene(split_.tex(worldT_), worldT_.w, worldT_.h, sceneT_.w, sceneT_.h)); // (FSR 1 where at a share of the resolution)
    set1i(progComp_, "uWorld", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, split_.tex(bloomA_));
    set1i(progComp_, "uBloomT", 1);
    glActiveTexture(GL_TEXTURE0);
    set3f(progComp_, "uLook", look_);
    set3f(progComp_, "uCamR", camR_);
    set3f(progComp_, "uCamU", camU_);
    set2f(progComp_, "uTan", tanH_ * aspect_, tanH_);
    set2f(progComp_, "uRes", (float)width_, (float)height_);
    set1f(progComp_, "uBloomK", pal_.bloom * (0.9f + 0.1f * wp + 0.15f * quadGlow_) * world);
    set1f(progComp_, "uTwinkle", 0.25f + 0.15f * wm + 0.2f * wp);
    set1f(progComp_, "uTime", time_);
    set1f(progComp_, "uSat", 1.08f);
    ugl::drawFullscreen();

    glEnable(GL_BLEND);
    // ---- The veil behind the well and the HUD's columns (none in a break).
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    if (!f.bare) {
        glUseProgram(progVeil_);
        set4f(progVeil_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
        set3f(progVeil_, "uVeil", lerp(pal_.veil, bridge_.color, bridge));
        set3f(progVeil_, "uRail", lerp(pal_.thread * 0.45f, bridge_.ink * 0.4f, bridge));
        set1f(progVeil_, "uWellA", 0.87f);
        set1f(progVeil_, "uColA", 0.5f * world);
        set1f(progVeil_, "uRailA", 0.5f);
        set1f(progVeil_, "uPx", pxPerUnit_);
        set4f(progVeil_, "uColL", layout::LEFT_COLUMN[0], layout::LEFT_COLUMN[1], -5.f, layout::LEFT_COLUMN[3]);
        set4f(progVeil_, "uColR", 5.f, layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[3]);
        ugl::drawFullscreen();
    }

    // ---- Pieces, previews, the motes over them, the HUD.
    if (!cells_.empty()) {
        glUseProgram(progCell_);
        setMat(progCell_, "uVP", vp_);
        set1f(progCell_, "uTime", time_);
        set3f(progCell_, "uLightC", lerp(pal_.threadTip, vec3(1.f), 0.4f));
        set1f(progCell_, "uBridge", smoothstepf(0.2f, 0.9f, bridge));
        set3f(progCell_, "uBridgeInk", bridge_.ink);
        glBindVertexArray(cellVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellInst), cells_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
    }
    if (!sprites_.empty()) {
        glBlendFunc(GL_ONE, GL_ONE);
        glUseProgram(progSprite_);
        setMat(progSprite_, "uVP", vp_);
        glBindVertexArray(spriteVao_);
        glBindBuffer(GL_ARRAY_BUFFER, spriteVbo_);
        glBufferData(GL_ARRAY_BUFFER, sprites_.size() * sizeof(SpriteInst), sprites_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)sprites_.size());
    }
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawHud(f.panels);
    fade_ = f.fade;
    glDisable(GL_BLEND);

    // ---- Post.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progPost_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progPost_, "uScene", 0);
    set1f(progPost_, "uFade", saturate(f.fade));
    set1f(progPost_, "uDim", dimT_);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_mycelium() {
    static const WorldEntry e{
        "MYCELIUM", "a glowing fungal network growing over the forest floor at night, from a single spore among the moss until it wraps the Earth in light",
        [] { return std::unique_ptr<World>(new MyceliumWorld()); },
        // Fits most songs; darker, denser ones a little better.
        [](const SongLook& l) { return 0.85f + 0.2f * (1.f - l.brightness) + 0.1f * l.density; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
