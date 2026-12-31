// ARCHITECT: an arena built round the well over one song, out of the blocks of the cleared rows, by tower cranes.
//
// One world, an architectural rendering in real 3D: soft sun with a shadow map, sky and ground ambient, screen-space
// ambient occlusion, aerial perspective, a filmic tone map. Its camera is the board's own, raised, with a shift lens: the
// well's plane falls on the very same pixels, so the well stands in the world, on the ground, and a block thrown out of
// it leaves from where it was, at its size.
//
// A cleared row's blocks are thrown out from behind the well, tumble and pile up on the ground on either side of it; the
// cranes come and take them there, up to eight at a time, and lay them: two curved arms of arcades in storeys, embracing the
// well like an amphitheatre, stepping down toward it, the blocks' colours going round it in the order of the rainbow
// (works.cpp, site.cpp, yard.cpp). The light follows the works, morning to late afternoon.
//
// In the drop a day goes by (day.hpp): the low sun rises on the hit behind the arcades, crosses the sky before the camera and
// sets as the drop ends, every shadow turning over the ground; in a long one the moon follows, then the sun again. A quad
// throws harder and lights the cranes' lamps. Slow motion is a hushed, misty blue hour. Game over: the pieces grey
// out from the top; the next game starts from the bare court again (the arena goes back into the ground). Around a song
// the camera comes down onto the site from high and far, and rises and draws back after it.
//
// The pieces are pigmented architectural concrete, one block per cell: chamfered, a cloudy mottle, fine pores and the
// four tie holes of its formwork, one strong pigment per piece type, a crisp darker rim, a soft contact shadow on the
// deep backing of the well. Out of it they are the same blocks (shaders.hpp, material 20).
#include "worlds/architect/architect.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "layout.hpp"
#include "worlds/architect/shaders.hpp"
#include "worlds/registry.hpp"

namespace {

// Josefin Sans (Regular and Light), SIL Open Font License, see OFL-JosefinSans.txt.
const unsigned char FONT_REG[] = {
#include "worlds/architect/JosefinSans-Regular.ttf.inc"
};
const unsigned char FONT_LIGHT[] = {
#include "worlds/architect/JosefinSans-Light.ttf.inc"
};

namespace shaders = architect_shaders;
namespace as = arch_site;
using as::Q;
using as::qAxis;
using as::qMul;
using as::qRot;
using as::qYaw;
using ugl::set1f;
using ugl::set1i;
using ugl::set3f;
using ugl::setMat;

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
vec3 lin(unsigned v) { return ugl::toLinear(hex(v)); }
vec3 mixDisplay(const vec3& a, const vec3& b, float t) { return ugl::toLinear(lerp(ugl::toSrgb(a), ugl::toSrgb(b), t)); }

float hashf(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return (x & 0xFFFFFF) / 16777216.f;
}
// Test hooks: REFALL_ARCHITECT_LINES=N starts the works at N rows' blocks (stills of a stage), REFALL_GROW_RATE=R throws R rows
// a second out of the well by themselves.
float hookLines() {
    static const float n = std::getenv("REFALL_ARCHITECT_LINES") ? (float)std::atof(std::getenv("REFALL_ARCHITECT_LINES")) : 0.f;
    return n;
}
float hookRate() {
    static const float r = std::getenv("REFALL_GROW_RATE") ? (float)std::atof(std::getenv("REFALL_GROW_RATE")) : 0.f;
    return r;
}

// A mat4 inverse (general).
mat4 inverse(const mat4& mm) {
    const float* a = mm.m;
    float inv[16];
    inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
    inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
    inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
    inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
    inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
    inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
    inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
    inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
    inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
    inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
    inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
    inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
    inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
    inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
    inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
    inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
    float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
    mat4 r{};
    if (std::fabs(det) < 1e-12f) return mat4::identity();
    det = 1.f / det;
    for (int i = 0; i < 16; i++) r.m[i] = inv[i] * det;
    return r;
}

// ---------------------------------------------------------------- the variants
struct VariantDef {
    const char* name;
    // the land: the meadow (two greens, its dry tufts), the court's gravel, the far hills
    unsigned grassA, grassB, dry, soil, hill, hill2;
    float hillK, cloudK;
    bool sea;
    unsigned seaCol;
    // the works' concrete; the trees; the cranes' paint
    unsigned concrete;
    unsigned leaf, leaf2, bark, crane;
    int flora;
    // the well: its backing, the seven pieces (I O T S Z J L), the accent
    unsigned backing;
    unsigned piece[7];
    unsigned accent;
};
const VariantDef VARIANTS[] = {
    // the Riviera: olive trees, stone pines and cypresses, the sea behind
    {"RIVIERA", 0x5f7d36, 0x7c8e42, 0xae9e6a, 0xcdbfa2, 0x8a9a92, 0x74855e, 0.8f, 0.55f, true, 0x2c6f96,
     0xb9b5ad, 0x8b9c6a, 0x5c7040, 0x6a5a4a, 0xf0bf2c, 0,
     0x1b2029, {0x5aa8d8, 0xeab84a, 0x9c78c6, 0x84aa48, 0xd65e3c, 0x3a62b4, 0xea8a38}, 0xd65e3c},
    // the north: firs and birches, misty hills
    {"PINEWOOD", 0x4e7a3a, 0x6a8c3e, 0x8c8a54, 0xa89c88, 0x557a6a, 0x3c5c40, 1.2f, 0.7f, false, 0,
     0xb4b2ac, 0x6a9a4a, 0x2e5a32, 0x5a4636, 0xd2463a, 1,
     0x161d1a, {0x5cb4b2, 0xdeb244, 0x9060a2, 0x70a04a, 0xc64c3a, 0x4a6cae, 0xd67a40}, 0xd67a40},
    // the tropics: palms, the lagoon behind
    {"TROPICS", 0x4c8638, 0x62963e, 0x8ea05a, 0xd2bda0, 0x3f7a5a, 0x2e6a46, 0.9f, 0.6f, true, 0x1c8aa6,
     0xbab6ae, 0x4ea040, 0x2e7a34, 0x8a7a66, 0xeeeeea, 2,
     0x10222a, {0x34c2cc, 0xf4bc38, 0xc464b2, 0x4cb058, 0xee6450, 0x3a7ad4, 0xf48c3e}, 0xee6450},
    // the desert: cacti and agaves, red mesas
    {"MESA", 0xbc9e6e, 0xcaa97a, 0xa88a5c, 0xdcbf96, 0xb8735a, 0x9c5e46, 1.1f, 0.35f, false, 0,
     0xc4b8a6, 0x6a9a5a, 0x7a8a50, 0x7a6650, 0xe8822e, 3,
     0x231b18, {0x4cb2bc, 0xe2b24e, 0xa278ac, 0x78aa5c, 0xca563a, 0x4a5cac, 0xe4884a}, 0xe4884a},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

// ---------------------------------------------------------------- the hour: morning to late afternoon over the song (then the drop's)
struct Hour {
    float t;
    float sx, sy, sz;       // toward the sun
    unsigned sun;           // the sun's color
    float sunK;             // its strength
    unsigned top, hor, low; // the sky
};
const Hour HOURS[] = {
    {0.00f, -0.62f, 0.34f, 0.71f, 0xffe2c0, 2.2f, 0x4a86d0, 0xbcd4e6, 0xb0c4c8},
    {0.30f, -0.30f, 0.80f, 0.52f, 0xfff2e2, 2.5f, 0x2f6fcf, 0xaacbe8, 0xa8bcc4},
    {0.62f, 0.24f, 0.60f, 0.76f, 0xffe8cc, 2.4f, 0x3a74c6, 0xc2d6e2, 0xb4c0c0},
    {0.82f, 0.46f, 0.30f, 0.84f, 0xffc080, 2.3f, 0x4c6eae, 0xf0cc98, 0xc8b8a0},
    {0.93f, 0.62f, 0.05f, -0.78f, 0xff9a5a, 1.7f, 0x3e5088, 0xf0a070, 0x9a8090},
    {1.00f, 0.55f, -0.07f, -0.83f, 0xd07a5a, 0.35f, 0x18224a, 0x6e5a80, 0x3a3a58},
};
constexpr int HOUR_COUNT = (int)(sizeof(HOURS) / sizeof(HOURS[0]));

struct Sky {
    vec3 sunDir, sunCol, top, hor, low;
};
Sky skyAt(float t) {
    t = saturate(t);
    int i = 0;
    while (i + 1 < HOUR_COUNT - 1 && HOURS[i + 1].t < t) i++;
    const Hour& a = HOURS[i];
    const Hour& b = HOURS[i + 1];
    const float u = smoothstepf(0.f, 1.f, saturate((t - a.t) / std::max(1e-4f, b.t - a.t)));
    Sky s;
    s.sunDir = normalize(lerp(vec3(a.sx, a.sy, a.sz), vec3(b.sx, b.sy, b.sz), u));
    s.sunCol = lerp(lin(a.sun) * a.sunK, lin(b.sun) * b.sunK, u);
    s.top = mixDisplay(lin(a.top), lin(b.top), u);
    s.hor = mixDisplay(lin(a.hor), lin(b.hor), u);
    s.low = mixDisplay(lin(a.low), lin(b.low), u);
    return s;
}

// The drop's light: `at` as arch_day::Day's, the sun (or the moon, one crossing out of two) low before the camera.
struct Light {
    Sky sky;
    vec3 fog;
    float t;    // its hour
    float high; // the sun: 0 at the horizon .. 1 at its height; 0 for the moon
};
Light dayLight(float at) {
    const float x = at - std::floor(at), up = std::sin(PI * x);
    const bool moon = ((int)std::floor(at) & 1) != 0;
    const float az = lerpf(-31.f, 31.f, x) * PI / 180.f, el = (1.f + 14.5f * up) * PI / 180.f;
    Light l;
    l.high = moon ? 0.f : smoothstepf(0.05f, 0.85f, up);
    l.t = moon ? 0.945f + 0.055f * smoothstepf(0.f, 0.35f, up) : lerpf(0.945f, 0.78f, l.high);
    l.sky = skyAt(l.t);
    // rose and violet as the sun rises, a clear blue at its height; a moonlit blue at night
    const float night = moon ? smoothstepf(0.f, 0.5f, up) : 0.f;
    const vec3 top = mixDisplay(l.sky.top, lin(0x5a4c9c), 0.6f), hor = mixDisplay(l.sky.hor, lin(0xf49a82), 0.5f),
               low = mixDisplay(l.sky.low, lin(0x7a6a98), 0.7f);
    l.sky.top = mixDisplay(mixDisplay(top, lin(0x2f78d4), l.high), lin(0x2c4a96), night);
    l.sky.hor = mixDisplay(mixDisplay(hor, lin(0xb4d2ea), l.high), lin(0x7a80c0), night);
    l.sky.low = mixDisplay(mixDisplay(low, lin(0xb0c2cc), l.high), lin(0x545c94), night);
    l.fog = mixDisplay(mixDisplay(lin(0x9a7aa2), lin(0xc6d4d8), l.high), lin(0x6470aa), night);
    const float in = smoothstepf(0.f, 0.16f, up); // (none at the horizon: the sun gone, the moon not yet there)
    l.sky.sunCol = moon ? lin(0xa8c4ff) * (1.5f * in) : lerp(lin(0xff8a4c) * 2.2f, lin(0xffdcae) * 3.f, l.high) * in;
    l.sky.sunDir = vec3(std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el));
    return l;
}

constexpr float HOUR0 = 0.08f, HOUR1 = 0.68f; // the works' first hour and their last
constexpr float BACK_Z = -0.62f;  // the well's backing (board space)

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool ArchitectWorld::init(int width, int height) {
    using shaders::with;
    const std::string common = std::string(shaders::COMMON) + shaders::SHADOW_GLSL;
    progBg_ = ugl::program(ugl::FULLSCREEN_VS, with(shaders::WORLD_BG_FS, common.c_str()).c_str(), "architect world");
    {
        std::string fs = with(shaders::INST_FS, common.c_str(), shaders::INST_COMMON);
        fs.insert(fs.find('\n') + 1, "#define EARLY_DEPTH\n"); // (their depth is laid before them, see progDepth_)
        progInst_ = ugl::program(shaders::INST_VS, fs.c_str(), "architect solids");
    }
    progShadow_ = ugl::program(shaders::INST_VS, with(shaders::SHADOW_FS, shaders::INST_COMMON).c_str(), "architect shadow");
    progPre_ = ugl::program(shaders::INST_VS, with(shaders::PRE_FS, shaders::INST_COMMON).c_str(), "architect prepass");
    progDepth_ = ugl::program(shaders::INST_VS, with(shaders::DEPTH_FS, shaders::INST_COMMON).c_str(), "architect depth");
    if (gfx::light()) {
        // (what has no hole in it drawn by programs that drop no pixel: one that may is run on every pixel hidden too)
        auto whole = [](const char* f) {
            std::string fs = with(f, shaders::INST_COMMON);
            return fs.insert(fs.find('\n') + 1, "#define WHOLE\n");
        };
        progShadowW_ = ugl::program(shaders::INST_VS, whole(shaders::SHADOW_FS).c_str(), "architect shadow whole");
        progPreW_ = ugl::program(shaders::INST_VS, whole(shaders::PRE_FS).c_str(), "architect prepass whole");
        progDepthW_ = ugl::program(shaders::INST_VS, whole(shaders::DEPTH_FS).c_str(), "architect depth whole");
    }
    progPreGround_ = ugl::program(ugl::FULLSCREEN_VS, shaders::PRE_GROUND_FS, "architect prepass ground");
    progSsao_ = ugl::program(ugl::FULLSCREEN_VS, shaders::SSAO_FS, "architect ssao");
    progBlur_ = ugl::program(ugl::FULLSCREEN_VS, shaders::BLUR_FS, "architect blur");
    progGlow_ = ugl::program(shaders::GLOW_VS, shaders::GLOW_FS, "architect glow");
    progBlock_ = ugl::program(shaders::INST_VS, with(shaders::BLOCK_FS, shaders::INST_COMMON).c_str(), "architect blocks");
    progFlat_ = ugl::program(shaders::FLAT_VS, shaders::FLAT_FS, "architect flat");
    progFinal_ = ugl::program(ugl::FULLSCREEN_VS, shaders::FINAL_FS, "architect final");
    progShape_ = ugl::program(shaders::SHAPE_VS, shaders::SHAPE_FS, "architect shape");
    progPane_ = ugl::program(shaders::PANE_VS, shaders::PANE_FS, "architect panes");
    progFrost_ = ugl::program(ugl::FULLSCREEN_VS, shaders::FROST_FS, "architect frost");
    progDof_ = ugl::program(ugl::FULLSCREEN_VS, shaders::DOF_FS, "architect dof");
    progDofComp_ = ugl::program(ugl::FULLSCREEN_VS, shaders::DOF_COMP_FS, "architect dof comp");

    // ---- the meshes: pos, normal (object space, unit sized)
    std::vector<float> mesh[as::MESH_COUNT];
    auto V = [&](std::vector<float>& m, const vec3& p, const vec3& n) {
        const float v[6] = {p.x, p.y, p.z, n.x, n.y, n.z};
        m.insert(m.end(), v, v + 6);
    };
    {   // box
        const float N[6][3] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
        for (auto& n : N) {
            const vec3 nv(n[0], n[1], n[2]);
            const vec3 u = std::fabs(nv.y) > 0.5f ? vec3(1, 0, 0) : normalize(cross(vec3(0, 1, 0), nv));
            const vec3 v = cross(nv, u);
            const float c[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
            for (auto& k : c) V(mesh[as::BOX], nv * 0.5f + u * (0.5f * k[0]) + v * (0.5f * k[1]), nv);
        }
    }
    {   // sphere (radius 0.5)
        const int SU = 32, SV = 20;
        auto P = [&](int i, int j) {
            const float th = PI * j / SV, ph = TAU * i / SU;
            return vec3(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
        };
        for (int j = 0; j < SV; j++)
            for (int i = 0; i < SU; i++) {
                const vec3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), d = P(i, j + 1);
                for (const vec3& p : {a, c, b, a, d, c}) V(mesh[as::SPHERE], p * 0.5f, p);
            }
    }
    {   // cylinder and cone (radius 0.5, y -0.5..0.5)
        const int S = 20;
        for (int cone = 0; cone < 2; cone++) {
            std::vector<float>& m = mesh[cone ? as::CONE : as::CYL];
            const float rt = cone ? 0.f : 0.5f;
            const float slope = cone ? 0.5f : 0.f;
            for (int i = 0; i < S; i++) {
                const float a0 = TAU * i / S, a1 = TAU * (i + 1) / S;
                const vec3 d0(std::cos(a0), 0, std::sin(a0)), d1(std::cos(a1), 0, std::sin(a1));
                const vec3 n0 = normalize(d0 + vec3(0, slope, 0)), n1 = normalize(d1 + vec3(0, slope, 0));
                const vec3 b0 = d0 * 0.5f + vec3(0, -0.5f, 0), b1 = d1 * 0.5f + vec3(0, -0.5f, 0);
                const vec3 t0 = d0 * rt + vec3(0, 0.5f, 0), t1 = d1 * rt + vec3(0, 0.5f, 0);
                V(m, b0, n0); V(m, t1, n1); V(m, b1, n1);
                V(m, b0, n0); V(m, t0, n0); V(m, t1, n1);
                V(m, vec3(0, -0.5f, 0), vec3(0, -1, 0)); V(m, b1, vec3(0, -1, 0)); V(m, b0, vec3(0, -1, 0));
                if (!cone) { V(m, vec3(0, 0.5f, 0), vec3(0, 1, 0)); V(m, t0, vec3(0, 1, 0)); V(m, t1, vec3(0, 1, 0)); }
            }
        }
    }
    auto instAttribs = [&](GLuint vbo) {
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < 5; i++) {
            glEnableVertexAttribArray(2 + i);
            glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(Inst), (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(2 + i, 1);
        }
    };
    for (int m = 0; m < as::MESH_COUNT; m++) {
        glGenVertexArrays(1, &meshVao_[m]);
        glGenBuffers(1, &meshVbo_[m]);
        glGenBuffers(1, &instVbo_[m]);
        glBindVertexArray(meshVao_[m]);
        glBindBuffer(GL_ARRAY_BUFFER, meshVbo_[m]);
        glBufferData(GL_ARRAY_BUFFER, mesh[m].size() * sizeof(float), mesh[m].data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));
        instAttribs(instVbo_[m]);
        meshCount_[m] = (int)(mesh[m].size() / 6);
    }
    glGenVertexArrays(1, &blockVao_);
    glGenBuffers(1, &blockVbo_);
    glBindVertexArray(blockVao_);
    glBindBuffer(GL_ARRAY_BUFFER, meshVbo_[as::BOX]);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3));
    instAttribs(blockVbo_);

    // the glows: a quad per sprite
    glGenVertexArrays(1, &glowVao_);
    glGenBuffers(1, &glowQuad_);
    glGenBuffers(1, &glowVbo_);
    glBindVertexArray(glowVao_);
    glBindBuffer(GL_ARRAY_BUFFER, glowQuad_);
    const float quadV[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadV), quadV, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, glowVbo_);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 8, nullptr);
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 8, (void*)(sizeof(float) * 4));
    glVertexAttribDivisor(2, 1);

    glGenVertexArrays(1, &flatVao_);
    glGenBuffers(1, &flatVbo_);
    glBindVertexArray(flatVao_);
    glBindBuffer(GL_ARRAY_BUFFER, flatVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 11, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 11, (void*)(sizeof(float) * 3));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 11, (void*)(sizeof(float) * 7));
    glGenVertexArrays(1, &paneVao_);
    glGenBuffers(1, &paneVbo_);
    glBindVertexArray(paneVao_);
    glBindBuffer(GL_ARRAY_BUFFER, paneVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 7, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 7, (void*)(sizeof(float) * 2));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(float) * 7, (void*)(sizeof(float) * 6));
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    // the sun's shadow map
    glGenTextures(1, &shadowTex_);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowSize_, shadowSize_, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &shadowFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    GLint maxS = 4;
    glGetIntegerv(GL_MAX_SAMPLES, &maxS);
    samples_ = gfx::msaa(std::min(4, (int)maxS));

    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void ArchitectWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    // the scene at its share of the resolution (sceneScale): drawn there, upscaled into a full resolution
    // multisampled target where the well and the pieces are drawn sharp
    wH_ = sceneHeight(height_);
    wW_ = std::max(1, (int)std::lround((float)wH_ * width_ / height_));
    split_.reset();
    if (wW_ != width_ || wH_ != height_ || sceneSplit() > 1) {
        lowT_.create(wW_, wH_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false);
        if (sceneSplit() > 1) lowT_.attachDepthTexture(GL_DEPTH_COMPONENT24); // (for the scene's drawing over several frames)
        upT_.create(width_, height_, samples_, GL_RGBA16F);
    } else {
        lowT_.destroy();
        upT_.destroy();
    }
    const layout::Camera ref = layout::camera(width_, height_);
    bvp_ = ref.vp;
    beye_ = ref.eye;
    updateCamera();

    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false);
    aoW_ = std::max(1, wW_ / 2); // (the occlusion at half the world's resolution)
    aoH_ = std::max(1, wH_ / 2);
    for (auto& t : aoT_) t.create(aoW_, aoH_, GL_R8, GL_RED, GL_UNSIGNED_BYTE, false);
    halfT_.create(std::max(1, width_ / 2), std::max(1, height_ / 2), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false);
    for (ugl::Target* t : {&frostA_, &frostB_})
        t->create(std::max(1, width_ / 4), std::max(1, height_ / 4), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false);
    dofRes_.create(wW_, wH_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false);
    for (ugl::Target* t : {&dofA_, &dofB_}) t->create(aoW_, aoH_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false);
    if (msFbo_) {
        glDeleteFramebuffers(1, &msFbo_);
        glDeleteRenderbuffers(1, &msColor_);
        glDeleteRenderbuffers(1, &msDepth_);
    }
    glGenFramebuffers(1, &msFbo_);
    glGenRenderbuffers(1, &msColor_);
    glGenRenderbuffers(1, &msDepth_);
    glBindRenderbuffer(GL_RENDERBUFFER, msColor_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples_, GL_RGBA16F, wW_, wH_);
    glBindRenderbuffer(GL_RENDERBUFFER, msDepth_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples_, GL_DEPTH_COMPONENT24, wW_, wH_);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msColor_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDepth_);

    // the prepass (half resolution): view-space positions and normals for the occlusion
    if (preFbo_) {
        glDeleteFramebuffers(1, &preFbo_);
        glDeleteTextures(1, &prePos_);
        glDeleteTextures(1, &preNrm_);
        glDeleteRenderbuffers(1, &preDepth_);
    }
    glGenFramebuffers(1, &preFbo_);
    glGenTextures(1, &prePos_);
    glGenTextures(1, &preNrm_);
    glGenRenderbuffers(1, &preDepth_);
    auto tex = [&](GLuint t, GLenum internal, GLenum type) {
        glBindTexture(GL_TEXTURE_2D, t);
        glTexImage2D(GL_TEXTURE_2D, 0, internal, aoW_, aoH_, 0, GL_RGBA, type, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    tex(prePos_, GL_RGBA32F, GL_FLOAT);
    tex(preNrm_, GL_RGBA16F, GL_HALF_FLOAT);
    glBindRenderbuffer(GL_RENDERBUFFER, preDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, aoW_, aoH_);
    glBindFramebuffer(GL_FRAMEBUFFER, preFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, prePos_, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, preNrm_, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, preDepth_);
    const GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, bufs);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

ArchitectWorld::~ArchitectWorld() {
    sceneT_.destroy();
    for (auto& t : aoT_) t.destroy();
    for (ugl::Target* t : {&halfT_, &frostA_, &frostB_, &dofRes_, &dofA_, &dofB_}) t->destroy();
    if (msFbo_) glDeleteFramebuffers(1, &msFbo_);
    if (msColor_) glDeleteRenderbuffers(1, &msColor_);
    if (msDepth_) glDeleteRenderbuffers(1, &msDepth_);
    if (preFbo_) glDeleteFramebuffers(1, &preFbo_);
    if (preDepth_) glDeleteRenderbuffers(1, &preDepth_);
    if (shadowFbo_) glDeleteFramebuffers(1, &shadowFbo_);
    for (GLuint t : {prePos_, preNrm_, shadowTex_})
        if (t) glDeleteTextures(1, &t);
    for (GLuint p : {progShadowW_, progPreW_, progDepthW_, progBg_, progInst_, progShadow_, progPre_, progDepth_, progPreGround_, progSsao_, progBlur_, progGlow_, progBlock_,
                     progFlat_, progFinal_, progShape_, progPane_, progFrost_, progDof_, progDofComp_})
        glDeleteProgram(p);
    for (int m = 0; m < as::MESH_COUNT; m++) {
        glDeleteVertexArrays(1, &meshVao_[m]);
        glDeleteBuffers(1, &meshVbo_[m]);
        glDeleteBuffers(1, &instVbo_[m]);
    }
    for (GLuint v : {blockVao_, glowVao_, flatVao_, shapeVao_, paneVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {blockVbo_, glowQuad_, glowVbo_, flatVbo_, shapeVbo_, paneVbo_}) glDeleteBuffers(1, &b);
}

// The world's camera: the board's (the layout's), raised and a little to one side, its lens shifted back so that the plane
// of the well stays on the very same pixels: the horizon higher, the ground seen from above, the verticals upright. Around
// a song it rises, draws back and looks down on the site.
void ArchitectWorld::updateCamera() {
    const layout::Camera ref = layout::camera(width_, height_, 1.f, 0.f, 0.5f, 3000.f);
    const float up = layout::compact ? 14.f : 3.2f, R = camRise_;
    const vec3 e0 = ref.eye + vec3(camSide_, as::WELL_Y + up, 0.f);
    eye_ = e0 + vec3(-14.f * R, 20.f * R, 26.f * R);
    const float pitch = 0.3f * R, yaw = 0.18f * R;
    const vec3 fwd(std::sin(yaw) * std::cos(pitch), -std::sin(pitch), -std::cos(yaw) * std::cos(pitch));
    view_ = mat4::lookAt(eye_, eye_ + fwd, vec3(0, 1, 0));
    proj_ = ref.proj;
    proj_.at(0, 2) = -ref.proj.at(0, 0) * camSide_ / ref.dist * (1.f - R);
    proj_.at(1, 2) = -ref.proj.at(1, 1) * up / ref.dist * (1.f - R);
    vp_ = proj_ * view_;
    invVp_ = inverse(vp_);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

vec3 ArchitectWorld::backdrop() const {
    const Sky s = skyAt(lerpf(HOUR0, HOUR1, p_));
    return mixDisplay(s.hor, lin(VARIANTS[variant_].grassA), 0.4f);
}

vec3 ArchitectWorld::pieceCol(int t, float k) const { return blockColor(lin(VARIANTS[variant_].piece[std::clamp(t, 0, 6)]), t, k); }

void ArchitectWorld::setSong(const SongLook& t, float seconds) {
    newSong_ = seconds > 0.f && laidN_ > 0; // (the same world into another song: another arena)
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (!t.hasSong) v = 0;
        else if (t.minor && t.brightness < 0.45f) v = 1;                          // pinewood
        else if (t.brightness > 0.58f && t.airWeight > 0.45f) v = 0;              // riviera
        else if (t.bpm > 112.f && t.bassWeight > 0.55f) v = 2;                    // tropics
        else if (t.bassWeight > 0.6f && t.airWeight < 0.4f) v = 3;                // mesa
        else v = (int)(h * VARIANT_COUNT) % VARIANT_COUNT;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
}

void ArchitectWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)impact;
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
}

// The drop: all is ready already (day.hpp), the sun rises.
void ArchitectWorld::drop(float strength) {
    (void)strength;
    dropMode_ = true;
}

void ArchitectWorld::refresh(float strength) { swell_ = std::max(swell_, 0.2f * strength); }

vec2 ArchitectWorld::project(const vec3& p) const { return layout::project(bvp_, p, width_, height_); }

TransitionHints ArchitectWorld::hints() const {
    TransitionHints h;
    const VariantDef& V = VARIANTS[variant_];
    h.background = backdrop();
    h.light = ugl::luma(h.background) > 0.2f;
    h.ink = h.light ? lin(0x23262b) : lin(0xf2ece0);
    h.accent = lin(V.accent);
    h.styles = TS_REBUILD | TS_CURTAIN | TS_LUMA;
    return h;
}

// =====================================================================================================
// The site
// =====================================================================================================

void ArchitectWorld::buildLand() {
    const VariantDef& V = VARIANTS[variant_];
    as::Palette& P = pal_;
    P.concrete = lin(V.concrete);
    P.leaf = lin(V.leaf);
    P.leaf2 = lin(V.leaf2);
    P.bark = lin(V.bark);
    P.crane = lin(V.crane);
    P.flora = V.flora;
    scenery_ = as::scenery(P, seed_);
    builtVariant_ = variant_;
}

void ArchitectWorld::push(const Part& p) {
    inst_[p.mesh].push_back({{p.c.x, p.c.y, p.c.z, hashf((uint32_t)(p.c.x * 131.f + p.c.z * 977.f + p.c.y * 37.f)) + 0.001f},
                             {p.s.x, p.s.y, p.s.z, (float)p.mat},
                             {p.col.x, p.col.y, p.col.z, p.param},
                             {p.q.x, p.q.y, p.q.z, p.q.w},
                             {0.f, 0.f, 0.f, 0.f}});
}
void ArchitectWorld::pushRaw(int mesh, const vec3& c, const vec3& s, const Q& q, int mat, const vec3& col) {
    inst_[mesh].push_back({{c.x, c.y, c.z, 0.37f}, {s.x, s.y, s.z, (float)mat}, {col.x, col.y, col.z, 0.f}, {q.x, q.y, q.z, q.w}, {0.f, 0.f, 0.f, 0.f}});
}

void ArchitectWorld::glow(const vec3& p, float size, const vec3& col, float soft) {
    const float v[8] = {p.x, p.y, p.z, size, col.x, col.y, col.z, soft};
    glows_.insert(glows_.end(), v, v + 8);
}

// =====================================================================================================
// The well
// =====================================================================================================

void ArchitectWorld::syncCells(const Game& g) {
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const bool full = g.cell(x, y).type >= 0;
            if (full && seeds_[y][x] == 0.f) seeds_[y][x] = 0.001f + hashf((uint32_t)(x * 131 + y * 977 + (int)(time_ * 10.f)));
            if (!full) seeds_[y][x] = 0.f;
        }
}

void ArchitectWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock: {
        // a small puff of concrete dust from under the piece, at its contact
        int maxY = -1;
        for (auto& c : ev.cells) maxY = std::max(maxY, c.y);
        float x0 = 99.f, x1 = -99.f;
        for (auto& c : ev.cells)
            if (c.y == maxY) { x0 = std::min(x0, (float)c.x); x1 = std::max(x1, (float)c.x); }
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            seeds_[c.y][c.x] = 0.001f + hashf((uint32_t)(c.x * 31 + c.y * 131 + (int)(time_ * 100.f)));
        }
        if (maxY >= Game::HIDDEN && hardPending_) {
            const vec3 l = layout::cellPos(x0, (float)maxY), r = layout::cellPos(x1, (float)maxY);
            for (int k = 0; k < 6; k++) {
                const bool right = k % 2;
                Dust d;
                d.p = (right ? r + vec3(0.45f, -0.45f, 0.1f) : l + vec3(-0.45f, -0.45f, 0.1f));
                d.v = vec3((right ? 1.f : -1.f) * rng_.range(0.4f, 1.1f), rng_.range(0.05f, 0.35f), 0.f);
                d.t = 0.f;
                d.life = rng_.range(0.45f, 0.7f);
                d.size = rng_.range(0.18f, 0.3f);
                dust_.push_back(d);
            }
        }
        hardPending_ = false;
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        int rowK = 0;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (!rows[y]) continue;
            for (auto& c : ev.cells) {
                if (c.y != y) continue;
                clearing_.push_back({c.x, y, std::clamp(c.type, 0, 6), seeds_[y][c.x] > 0.f ? seeds_[y][c.x] : 0.5f, 0.f,
                                     0.035f * (4.5f - std::fabs(c.x - 4.5f)) + 0.05f * rowK, 1.f + 0.06f * (ev.count - 1), dropAt(c.x, y)});
            }
            rowK++;
        }
        float ns[Game::H][Game::W] = {};
        int dst = Game::H - 1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (rows[y]) continue;
            std::memcpy(ns[dst], seeds_[y], sizeof(seeds_[y]));
            dst--;
        }
        std::memcpy(seeds_, ns, sizeof(seeds_));
        if (ev.count >= 4) {
            for (auto& c : cranes_) c.beacon = 1.f; // (a quad: the cranes' lamps)
            swell_ = std::max(swell_, 0.5f);
        }
        break;
    }
    case GameEvent::HardDrop: hardPending_ = true; break;
    case GameEvent::TopOut: // (the board is emptied: its stack stays here, going grey)
        overT_ = 0.f;
        lost_.clear();
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) lost_.push_back({c.x, c.y, std::clamp(c.type, 0, 6), seeds_[c.y][c.x] > 0.f ? seeds_[c.y][c.x] : 0.5f, 0.f, 0.f, 1.f, dropAt(c.x, c.y)});
        break;
    default: break;
    }
}

void ArchitectWorld::quad(const vec3& c, float hw, float hh, const vec3& col, float a, float sx, float sy) {
    const float q[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    for (auto& k : q) {
        const float v[11] = {c.x + k[0] * hw, c.y + k[1] * hh, c.z, col.x, col.y, col.z, a, k[0], k[1], sx, sy};
        flat_.insert(flat_.end(), v, v + 11);
    }
}
void ArchitectWorld::line(float x0, float y0, float x1, float y1, float z, float w, const vec3& col, float a) {
    const float ex = x1 - x0, ey = y1 - y0, l = std::sqrt(ex * ex + ey * ey);
    if (l < 1e-5f) return;
    const float nx = -ey / l * w * 0.5f, ny = ex / l * w * 0.5f;
    const float v[6][2] = {{x0 - nx, y0 - ny}, {x1 - nx, y1 - ny}, {x1 + nx, y1 + ny}, {x0 - nx, y0 - ny}, {x1 + nx, y1 + ny}, {x0 + nx, y0 + ny}};
    for (auto& p : v) {
        const float vv[11] = {p[0], p[1], z, col.x, col.y, col.z, a, 0.f, 0.f, 0.f, 0.f};
        flat_.insert(flat_.end(), vv, vv + 11);
    }
}

void ArchitectWorld::buildBoard(const Game& g) {
    blocks_.clear();
    flat_.clear();
    if (bare_) return;
    const VariantDef& V = VARIANTS[variant_];
    const vec3 back = lin(V.backing) * 0.7f; // (the panes' tint)
    // (the backing: the well's pane of smoked glass, drawPanes; here the soft shade around it)
    quad(vec3(0.f, 0.f, BACK_Z - 0.01f), 5.9f, 10.9f, vec3(0.f), 0.28f, 0.14f, 0.075f);

    const float CS = 0.93f, CD = 0.5f;
    // (drop: how far it has changed for the drop's color)
    auto block = [&](const vec3& c, float sc, int type, float drop, float seed, float dull, float lift, float shadowA, float top = 0.f) {
        const float turn = dropturn::of(dropBlocks_, type, drop);
        const vec3 col = layout::over(pieceCol(type, drop), top); // (top: the height a stack's block is seen at, paler over the well's)
        blocks_.push_back({{c.x, c.y, c.z - CD * 0.5f * sc, seed}, {CS * sc, CS * sc, CD * sc, 0.f},
                           {col.x, col.y, col.z, 0.f}, {0.f, 0.f, 0.f, 1.f}, {dull, lift, turn, 0.f}});
        if (shadowA > 0.f) quad(vec3(c.x + 0.07f * sc, c.y - 0.1f * sc, BACK_Z + 0.004f), 0.56f * sc, 0.56f * sc, vec3(0.f), shadowA, 0.45f, 0.45f);
    };
    // the dull of a game over, from the top down
    auto dullAt = [&](int y) {
        if (overT_ < 0.f) return 0.f;
        return smoothstepf(0.f, 0.5f, overT_ - 0.05f * (float)(y - Game::HIDDEN));
    };
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            block(p, 1.f, c.type, dropAt(x, y), seeds_[y][x] > 0.f ? seeds_[y][x] : 0.3f, dullAt(y), 0.f, 0.4f, p.y);
        }
    if (overT_ >= 0.f)
        for (const ClearCell& c : lost_) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            block(p, 1.f, c.type, c.drop, c.seed, dullAt(c.y), 0.f, 0.4f, p.y);
        }
    // the cleared rows: the blocks pushed back through the well's pane; behind it they are thrown (works.cpp)
    for (ClearCell& cc : clearing_) {
        cc.drop = thrownAt(cc.drop);
        const float u = saturate((cc.t - cc.delay) / 0.13f);
        block(layout::cellPos((float)cc.x, (float)cc.y) + vec3(0.f, 0.f, -0.7f * u * u), 1.f, cc.type, cc.drop, cc.seed, 0.f, 0.f, 0.f);
    }
    // the falling piece and its ghost
    if (g.hasPiece() && !g.over()) {
        const Piece& pc = g.piece();
        int cells[4][2];
        g.pieceCells(pc, cells);
        const float dx = g.pieceVisualX() - pc.x, dy = g.pieceVisualY() - pc.y;
        for (int i = 0; i < 4; i++) {
            const auto& c = cells[i];
            if (c[1] < 0) continue;
            block(layout::cellPos(c[0] + dx, c[1] + dy), 1.f, pc.type, dropLoose(), 0.17f + 0.13f * i, 0.f, 0.f, 0.35f);
        }
        Piece gp = pc;
        gp.y = g.ghostY();
        if (gp.y > pc.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            auto inG = [&](int x, int y) {
                for (auto& c : gc)
                    if (c[0] == x && c[1] == y) return true;
                return false;
            };
            const vec3 ink = mixDisplay(back, lin(0xf4efe6), 0.45f);
            const float in = 0.08f, w = 0.05f, zz = BACK_Z + 0.006f;
            for (auto& c : gc) {
                if (c[1] < 0) continue;
                const vec3 p = layout::cellPos((float)c[0], (float)c[1]);
                const float l = p.x - 0.5f + in, r = p.x + 0.5f - in, t = p.y + 0.5f - in, b = p.y - 0.5f + in;
                const int x = c[0], y = c[1];
                const bool L = inG(x - 1, y), R = inG(x + 1, y), U = inG(x, y - 1), D = inG(x, y + 1);
                // an edge runs on to the next cell's edge, or turns at a corner: inset at an outer corner, past the
                // cell boundary by the inset at an inner one (where the diagonal neighbour is in the piece), so the
                // contour stays closed
                auto endX = [&](bool side, int sx, int sy, float inner, float edge) {
                    return !side ? inner : inG(x + sx, y + sy) ? edge + sx * in : edge;
                };
                auto endY = [&](bool side, int sx, int sy, float inner, float edge) {
                    return !side ? inner : inG(x + sx, y + sy) ? edge - sy * in : edge;
                };
                const float xl = p.x - 0.5f, xr = p.x + 0.5f, yt = p.y + 0.5f, yb = p.y - 0.5f;
                if (!L) line(l, endY(D, -1, 1, b, yb), l, endY(U, -1, -1, t, yt), zz, w, ink, 0.8f);
                if (!R) line(r, endY(D, 1, 1, b, yb), r, endY(U, 1, -1, t, yt), zz, w, ink, 0.8f);
                if (!U) line(endX(L, -1, -1, l, xl), t, endX(R, 1, -1, r, xr), t, zz, w, ink, 0.8f);
                if (!D) line(endX(L, -1, 1, l, xl), b, endX(R, 1, 1, r, xr), b, zz, w, ink, 0.8f);
            }
        }
    }
    // the dust of a hard drop
    for (const Dust& d : dust_) {
        const float u = saturate(d.t / d.life);
        const vec3 p = d.p + d.v * (d.t * (1.f - 0.4f * u));
        quad(p, d.size * (1.f + 1.6f * u), d.size * (1.f + 1.6f * u), mixDisplay(back, lin(0xd8d2c8), 0.7f), 0.3f * (1.f - u) * smoothstepf(0.f, 0.08f, d.t), 1.f, 1.f);
    }
    // the previews
    auto preview = [&](int type, vec2 center, float sc, float dim) {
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
            const auto& c = cells[i];
            const float px = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, py = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            block(vec3(px, py, 0.f), sc, type, dropLoose(), 0.11f + 0.17f * i + 0.05f * type, dim, 0.f, 0.f);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.6f : 0.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 0.f);
    }
}

// =====================================================================================================
// Text and the HUD
// =====================================================================================================

void ArchitectWorld::flushShapes() {
    if (shapes_.empty()) return;
    glUseProgram(progShape_);
    ugl::set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, shapes_.size() * sizeof(float), shapes_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(shapes_.size() / 6));
    shapes_.clear();
}

const char* ArchitectWorld::stageName() const {
    const float k = (float)laidN_ / std::max(1, plan_.need);
    return k <= 0.f ? "setting out" : k < 0.3f ? "the first arches" : k < 0.75f ? "rising" : k < 1.f ? "the last courses" : "completed";
}

// The HUD's inks (sRGB): a dark graphite by day, a warm white at dusk, the halo the other.
void ArchitectWorld::hudInks(vec3& ink, vec3& halo, vec3& accent) const {
    const VariantDef& V = VARIANTS[variant_];
    const float dark = inkDark_;
    ink = ugl::toSrgb(lerp(lin(0x22252a), lin(0xf4eee2), dark));
    halo = ugl::toSrgb(lerp(lin(0xf6f3ee), lin(0x0c0e14), dark));
    accent = ugl::toSrgb(dark > 0.5f ? lin(V.accent) : mixDisplay(lin(V.accent), lin(0x000000), 0.15f));
}

// The panes: the well's (with its drawing grid) and the HUD's two round its columns, level with the well's top, at
// the depth of the well's backing; smoked glass over the frost (render).
void ArchitectWorld::drawPanes() {
    const VariantDef& V = VARIANTS[variant_];
    const float hw = layout::PANE_HW + 0.3f, top = 10.12f;
    // (HOLD's comes down behind the numbers too: the works behind them are too busy to read them on)
    const float foot = std::min(layout::SCORE_FOOT, layout::RIGHT_COLUMN[1] - 0.6f) - 0.6f, holdY = foot;
    const float R[3][5] = {{-5.12f, -10.12f, 5.12f, top, 1.f},
                           {-layout::COL_X - hw, holdY, -layout::COL_X + hw, top, 0.f},
                           {layout::COL_X - hw, foot, layout::COL_X + hw, top, 0.f}};
    std::vector<float> v;
    for (const auto& r : R) {
        const float c[6][2] = {{r[0], r[1]}, {r[2], r[1]}, {r[2], r[3]}, {r[0], r[1]}, {r[2], r[3]}, {r[0], r[3]}};
        for (const auto& p : c) {
            const float q[7] = {p[0], p[1], r[0], r[1], r[2], r[3], r[4]};
            v.insert(v.end(), q, q + 7);
        }
    }
    glUseProgram(progPane_);
    setMat(progPane_, "uVP", bvp_);
    set1f(progPane_, "uZ", BACK_Z);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, frostA_.tex);
    set1i(progPane_, "uFrost", 0);
    ugl::set2f(progPane_, "uRes", (float)width_, (float)height_);
    set3f(progPane_, "uTint", lin(V.backing) * 0.7f);
    set3f(progPane_, "uLine", lin(0xeef2f4));
    set1f(progPane_, "uGlass", 0.08f);
    glBindVertexArray(paneVao_);
    glBindBuffer(GL_ARRAY_BUFFER, paneVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 7));
}

// The panels (the lettering: hudLine).
void ArchitectWorld::drawHud(const std::vector<HudRect>& panels) {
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

// The lettering, by the host (text.hpp): Josefin Sans, Regular for the names and the labels, Light for the rest,
// the works' stage after the world's name.
void ArchitectWorld::hudLine(const HudText& h, text::Line& out) {
    const float s = height_ / 1080.f;
    vec3 ink, halo, accent;
    hudInks(ink, halo, accent);
    text::Font* reg = text::font(FONT_REG);
    text::Font* light = text::font(FONT_LIGHT);
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a run: its size and letter spacing in pixels, moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_WORLD:
        put(reg, text::upper(h.text), base * 0.7f, base * 0.22f, ink, 0.3f + h.alpha * 1.5f, base * 0.1f);
        // the site's stage after it (on the left only), its cap line on the name's
        if (h.x >= 0 && !h.center) {
            out.add("", reg, base * 0.7f, ink, 0.08f / 0.7f); // (a gap of 0.3 base after the name in all)
            text::Span& st = out.add(std::string("  ") + stageName(), light, base * 0.74f, accent, 0.06f / 0.74f,
                                     saturate(0.3f + h.alpha * 1.5f) * 0.95f);
            st.dy = base * 0.02f;
        }
        break;
    case HUD_SECTION: put(reg, text::upper(h.text), base * 0.86f, base * 0.2f, accent, 0.25f + h.alpha * 1.7f); break;
    case HUD_TITLE: put(light, h.text, base * 1.12f, base * 0.02f, ink, h.alpha * 1.3f, -base * 0.1f); break;
    case HUD_INFO: put(light, h.text, base * 0.72f, base * 0.08f, ink, saturate(alpha * 1.2f) * 0.8f); break;
    case HUD_LABEL: put(reg, text::upper(h.text), base * 0.6f, base * 0.3f, ink, saturate(alpha * 1.2f) * 0.8f, base * 0.06f); break;
    case HUD_VALUE: put(light, h.text, base * 1.04f, base * 0.04f, ink, alpha); break;
    case HUD_NOTICE: put(reg, h.text, base * 0.95f, base * 0.06f, accent, alpha); break;
    case HUD_KEY: put(reg, h.text, base * 0.85f, 0.f, ink, alpha); break;
    case HUD_TOAST: put(reg, text::upper(h.text), base * 1.1f, base * 0.2f, ink, alpha, -base * 0.1f); break;
    case HUD_TOAST_SUB: put(light, h.text, base * 0.95f, base * 0.05f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(reg, h.text, base * 1.05f, base * 0.08f, ink, alpha, -base * 0.08f);
        else put(light, h.text, base * 0.82f, base * 0.04f, h.accent ? accent : ink, alpha);
        break;
    default: put(light, h.text, base * 0.8f, base * 0.03f, h.accent ? accent : ink, alpha); break;
    }
    out.look.halo = halo;
    out.look.haloA = 0.75f;
    out.look.haloW = 0.08f;
    out.look.haloSmooth = true;
    out.alpha = 1.f - smoothstepf(0.4f, 0.9f, bridge_.amount);
}

// =====================================================================================================
// Frame
// =====================================================================================================

// (`whole`: the program for what has no hole in it, the first whole_[m] of each mesh, prog drawing the others)
void ArchitectWorld::drawInstances(GLuint prog, GLuint whole) {
    for (const GLuint p : {whole, prog}) {
        if (!p) continue;
        glUseProgram(p);
        for (int m = 0; m < as::MESH_COUNT; m++) {
            const size_t from = whole && p == prog ? whole_[m] : 0, to = whole && p == whole ? whole_[m] : inst_[m].size();
            if (to <= from) continue;
            set1i(p, "uMesh", m);
            glBindVertexArray(meshVao_[m]);
            if (whole) {
                glBindBuffer(GL_ARRAY_BUFFER, instVbo_[m]);
                for (int i = 0; i < 5; i++)
                    glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(Inst), (void*)(from * sizeof(Inst) + sizeof(float) * 4 * i));
            }
            glDrawArraysInstanced(GL_TRIANGLES, 0, meshCount_[m], (GLsizei)(to - from));
            if (from)
                for (int i = 0; i < 5; i++)
                    glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(Inst), (void*)(sizeof(float) * 4 * i));
        }
    }
}

void ArchitectWorld::render(const Frame& f, GLuint fbo) {
    if (sceneRescaled()) resize(width_, height_); // (the scene's buffers at its share of the resolution)
    const Game& game = f.game;
    // REFALL_GPUTIME: the GPU time of a frame, printed every 120 frames
    static const bool gpuTime = std::getenv("REFALL_GPUTIME") != nullptr;
    static GLuint gpuQ = 0;
    if (gpuTime && !gpuQ) glGenQueries(1, &gpuQ);
    if (gpuQ) glBeginQuery(GL_TIME_ELAPSED, gpuQ);
    const MusicState& music = f.music;
    const float dt = std::min(f.dt, 0.1f);
    bare_ = f.bare;
    if (builtVariant_ != variant_) buildLand();
    if (!bare_) syncCells(game);
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += f.paused ? 0.f : dt;
    worldTime_ += wdt;

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    swell_ = approach(swell_, 0.f, 0.3f, dt);
    day_.update(dropMode_, music, overT_ < 0.f && !game.over(), f.paused ? 0.f : dt);

    // ---- The works: from the cleared rows alone (works.cpp).
    paceLines(game); // (what this scene has to bring: sceneLines)
    if (laid_.empty() || (brought_ == 0 && siteLines_ != (int)std::lround(sceneLines()))) {
        const bool first = laid_.empty();
        newSite((int)std::lround(sceneLines()));
        if (first && hookLines() > 0.f) layAtOnce((int)(hookLines() * 10.f));
    }
    if (!bare_) {
        const int lines = game.lines();
        if (lastLines_ >= 0 && lines < lastLines_ && !game.over() && sink_ <= 0.f) sink_ = 1e-3f; // a new game
        lastLines_ = lines;
        if (hookRate() > 0.f && !f.paused)
            for (rowAcc_ += hookRate() * dt; rowAcc_ >= 1.f; rowAcc_ -= 1.f)
                for (int x = 0; x < Game::W; x++) clearing_.push_back({x, 20, rng_.irange(0, 6), rng_.range(0.001f, 1.f), 0.f, 0.035f * (4.5f - std::fabs(x - 4.5f)), 1.f});
    }
    if (newSong_ && (f.setup < 0.05f || f.teardown > 0.97f)) {
        newSong_ = false;
        newSite((int)std::lround(sceneLines()));
    }
    if (overT_ >= 0.f) {
        if (!game.over()) {
            overT_ = -1.f;
            if (brought_ > 0 && sink_ <= 0.f && !bare_) sink_ = 1e-3f;
        } else overT_ += dt;
    }
    updateWorks(f.paused ? 0.f : dt, wdt);
    for (Dust& d : dust_) d.t += dt;
    dust_.erase(std::remove_if(dust_.begin(), dust_.end(), [](const Dust& d) { return d.t > d.life; }), dust_.end());

    // ---- The hour.
    float tod = lerpf(HOUR0, HOUR1, p_);
    Sky sky = skyAt(tod);
    inkDark_ = night_ = 0.f;
    // the drop's: from the site's hour to it, the sun going high over the site between the two
    const float day = day_.s;
    vec3 dayFog(0.f), hillTint(1.f);
    float lowSun = 0.f; // (or the moon)
    if (day > 0.f) {
        const Light l = dayLight(day_.at);
        sky.sunDir = normalize(lerp(sky.sunDir, l.sky.sunDir, day) + vec3(0.f, 1.4f * day * (1.f - day), 0.f));
        sky.sunCol = lerp(sky.sunCol, l.sky.sunCol, day);
        sky.top = mixDisplay(sky.top, l.sky.top, day);
        sky.hor = mixDisplay(sky.hor, l.sky.hor, day);
        sky.low = mixDisplay(sky.low, l.sky.low, day);
        const float dark = smoothstepf(0.9f, 1.f, l.t);
        night_ = lerpf(night_, 0.75f * dark, day);
        inkDark_ = lerpf(inkDark_, 0.f, smoothstepf(0.35f, 0.65f, day)); // (the scores are on their pane: one ink all along)
        hillTint = lerp(vec3(1.f), lerp(vec3(1.f), vec3(0.28f, 0.32f, 0.5f), dark), day);
        dayFog = l.fog;
        lowSun = (1.f - l.high) * day;
        tod = lerpf(tod, l.t, day);
    }
    // slow motion: a hushed, misty blue hour
    sky.sunCol = lerp(sky.sunCol, sky.sunCol * vec3(0.55f, 0.62f, 0.85f) * 0.7f, slow_);
    sky.hor = lerp(sky.hor, mixDisplay(sky.hor, lin(0x8a9ab8), 0.6f), slow_);
    sky.top = lerp(sky.top, mixDisplay(sky.top, lin(0x4a5a88), 0.5f), slow_);
    const VariantDef& V = VARIANTS[variant_];
    const vec3 skyAmb = mixDisplay(sky.top, sky.hor, 0.45f);
    const vec3 ambSky = mixDisplay(skyAmb, vec3(ugl::luma(skyAmb)) * vec3(1.05f, 1.f, 0.92f), 0.45f) * (0.42f + 0.1f * swell_) * (1.f + 0.5f * day + 1.1f * lowSun);
    const vec3 ambGround = lin(V.grassA) * (0.06f + 0.18f * saturate(sky.sunDir.y + 0.1f)) * (0.5f + 0.5f * sky.sunCol.x / 3.f);
    const vec3 fogCol = lerp(lerp(sky.hor, dayFog, day), mixDisplay(sky.hor, lin(0xc8ccd4), 0.4f), slow_);
    const vec3 fill = mixDisplay(sky.hor, lin(0xfff0e0), 0.5f) * (0.30f * day);
    const float fogDist = lerpf(450.f, 150.f, slow_) * (V.flora == 1 ? 0.75f : 1.f);

    // ---- The camera: it drifts slowly from side to side. The setup: it comes down from high and far onto the site; the
    // teardown: it rises and draws back.
    camSide_ = 1.5f * std::sin(worldTime_ * TAU / 90.f);
    {
        const float in = 1.f - smoothstepf(0.f, 0.7f, f.setup), out = smoothstepf(0.25f, 1.f, f.teardown);
        camRise_ = in * in + out * out;
    }
    updateCamera();

    // ---- Geometry.
    for (auto& v : inst_) v.clear();
    glows_.clear();
    for (const Part& p : scenery_) push(p);
    drawWorks();
    drawCranes();
    if (!bare_) // the well's plinth
        pushRaw(as::BOX, vec3(0.f, 0.17f, -0.3f), vec3(11.2f, 0.34f, 1.7f), Q{}, as::CONCRETE, pal_.concrete);

    // ---- Shadows: the sun over the site.
    const vec3 L = sky.sunDir.y > 0.02f ? sky.sunDir : normalize(vec3(sky.sunDir.x, 0.02f, sky.sunDir.z));
    {
        const vec3 center(0.f, 6.f, -12.f);
        const mat4 lv = mat4::lookAt(center + L * 150.f, center, std::fabs(L.y) > 0.98f ? vec3(0, 0, 1) : vec3(0, 1, 0));
        // (wider in the drop: a low sun's shadows run far)
        const float xs[2] = {lerpf(-46.f, -64.f, day), lerpf(46.f, 64.f, day)}, ys[2] = {-1.f, 30.f}, zs[2] = {lerpf(-44.f, -72.f, day), lerpf(10.f, 14.f, day)};
        float mn[3] = {1e9f, 1e9f, 1e9f}, mx[3] = {-1e9f, -1e9f, -1e9f};
        for (int a = 0; a < 2; a++)
            for (int b = 0; b < 2; b++)
                for (int c = 0; c < 2; c++) {
                    const vec4 p = lv * vec4(xs[a], ys[b], zs[c], 1.f);
                    const float cc[3] = {p.x, p.y, p.z};
                    for (int i = 0; i < 3; i++) { mn[i] = std::min(mn[i], cc[i]); mx[i] = std::max(mx[i], cc[i]); }
                }
        lightVp_ = mat4::ortho(mn[0], mx[0], mn[1], mx[1], -mx[2] - 60.f, -mn[2] + 10.f) * lv;
    }
    split_.begin(sceneSplit(), f.time);
    for (int m = 0; m < as::MESH_COUNT; m++) {
        if (progShadowW_) { // (lattices, fronds)
            auto holes = [&](const Inst& i) { const int mat = (int)(i.b[3] + 0.5f); return (mat == 7 && m == 0) || mat == 15; };
            whole_[m] = std::stable_partition(inst_[m].begin(), inst_[m].end(), [&](const Inst& i) { return !holes(i); }) - inst_[m].begin();
        }
        glBindBuffer(GL_ARRAY_BUFFER, instVbo_[m]);
        glBufferData(GL_ARRAY_BUFFER, inst_[m].size() * sizeof(Inst), inst_[m].data(), GL_STREAM_DRAW);
    }
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glViewport(0, 0, shadowSize_, shadowSize_);
    glClearDepth(1.0);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.f);
    for (const GLuint p : {progShadow_, progShadowW_}) {
        if (!p) continue;
        glUseProgram(p);
        setMat(p, "uVP", lightVp_);
        setMat(p, "uView", view_);
        set1f(p, "uWind", worldTime_);
    }
    drawInstances(progShadow_, progShadowW_);
    glDisable(GL_POLYGON_OFFSET_FILL);

    const float seedU = (float)(seed_ % 1000) * 0.137f;
    auto common = [&](GLuint p) {
        set1f(p, "uSeed", seedU);
        set1f(p, "uTime", worldTime_);
        set3f(p, "uSunDir", sky.sunDir);
        set3f(p, "uSunCol", sky.sunCol * (1.f + 0.08f * swell_));
        set3f(p, "uSkyTop", sky.top);
        set3f(p, "uSkyHor", sky.hor);
        set3f(p, "uSkyLow", sky.low);
        set3f(p, "uFogCol", fogCol);
        set3f(p, "uAmbSky", ambSky);
        set3f(p, "uAmbGround", ambGround);
        set3f(p, "uEye", eye_);
        ugl::set2f(p, "uInvRes", 1.f / wW_, 1.f / wH_); // (the world's programs: its resolution)
        set1f(p, "uFogDist", fogDist);
        set1f(p, "uNight", night_);
        set1f(p, "uGlowK", lerpf(1.f, 0.22f, day));
        set1f(p, "uSea", V.sea ? 1.f : 0.f);
        set1f(p, "uSeaZ", -230.f);
        set3f(p, "uSeaCol", lin(V.seaCol) * (0.4f + 0.6f * saturate(sky.sunCol.x / 2.5f)));
        setMat(p, "uLightVP", lightVp_);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, shadowTex_);
        set1i(p, "uShadow", 1);
        set1f(p, "uSoft", 2.6f / (float)shadowSize_);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, aoT_[0].tex);
        set1i(p, "uAO", 3);
        glActiveTexture(GL_TEXTURE0);
    };
    // ---- The prepass (half resolution) and the occlusion.
    glBindFramebuffer(GL_FRAMEBUFFER, preFbo_);
    glViewport(0, 0, aoW_, aoH_);
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(progPreGround_);
    setMat(progPreGround_, "uInvVP", invVp_);
    setMat(progPreGround_, "uView", view_);
    setMat(progPreGround_, "uVP", vp_);
    ugl::drawFullscreen();
    for (const GLuint p : {progPre_, progPreW_}) {
        if (!p) continue;
        glUseProgram(p);
        setMat(p, "uVP", vp_);
        setMat(p, "uView", view_);
        set1f(p, "uWind", worldTime_);
    }
    drawInstances(progPre_, progPreW_);
    glDisable(GL_DEPTH_TEST);
    aoT_[0].bind();
    glUseProgram(progSsao_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, prePos_);
    set1i(progSsao_, "uPos", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, preNrm_);
    set1i(progSsao_, "uNrm", 1);
    setMat(progSsao_, "uProj", proj_);
    set1f(progSsao_, "uRadius", 1.1f);
    set1f(progSsao_, "uStrength", 1.15f);
    ugl::drawFullscreen();
    for (int pass = 0; pass < 2; pass++) {
        aoT_[1 - pass].bind();
        glUseProgram(progBlur_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, aoT_[pass].tex);
        set1i(progBlur_, "uAO", 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, prePos_);
        set1i(progBlur_, "uPos", 1);
        ugl::set2f(progBlur_, "uDir", pass == 0 ? 1.f / aoW_ : 0.f, pass == 0 ? 0.f : 1.f / aoH_);
        ugl::drawFullscreen();
    }
    // (the result is in aoT_[0]; the main pass reads it at half resolution)
    glBindTexture(GL_TEXTURE_2D, aoT_[0].tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // ---- The world (multisampled): the sky and the ground, the solids, the glows.
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    glViewport(0, 0, wW_, wH_);
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(GL_TRUE);
    glUseProgram(progBg_);
    common(progBg_);
    setMat(progBg_, "uInvVP", invVp_);
    setMat(progBg_, "uVP", vp_);
    set3f(progBg_, "uGrassA", lin(V.grassA));
    set3f(progBg_, "uGrassB", lin(V.grassB));
    set3f(progBg_, "uDry", lin(V.dry));
    set3f(progBg_, "uSoil", lin(V.soil));
    set3f(progBg_, "uHill", lin(V.hill) * hillTint);
    set3f(progBg_, "uHill2", lin(V.hill2) * hillTint);
    set1f(progBg_, "uCourt", as::COURT);
    set1f(progBg_, "uFlowers", V.flora == 3 ? 0.f : 1.f);
    ugl::set4f(progBg_, "uPlan", as::RADIUS, as::RADIUS + plan_.layers * as::PITCH, plan_.angle0, plan_.step);
    set1i(progBg_, "uPiers", as::PIERS);
    set1f(progBg_, "uHillK", V.hillK);
    set1f(progBg_, "uCloudK", V.cloudK * (1.f - 0.4f * night_));
    set1f(progBg_, "uStarK", night_);
    ugl::set2f(progBg_, "uDisc", lerpf(0.99955f, 0.99905f, day), lerpf(6.f, 3.f, day));
    ugl::drawFullscreen();
    glDepthFunc(GL_LEQUAL);
    // the solids' depth first (their cut's discard keeps the GPU from dropping what is hidden before shading it: with
    // the depth already there and not written again, it does)
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    for (const GLuint p : {progDepth_, progDepthW_}) {
        if (!p) continue;
        glUseProgram(p);
        setMat(p, "uVP", vp_);
        setMat(p, "uView", view_);
        set1f(p, "uWind", worldTime_);
    }
    drawInstances(progDepth_, progDepthW_);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_FALSE);
    glUseProgram(progInst_);
    common(progInst_);
    setMat(progInst_, "uVP", vp_);
    setMat(progInst_, "uView", view_);
    set1f(progInst_, "uWind", worldTime_);
    set3f(progInst_, "uFill", fill);
    drawInstances(progInst_);
    glDepthMask(GL_TRUE);
    if (!glows_.empty()) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDepthMask(GL_FALSE);
        glUseProgram(progGlow_);
        setMat(progGlow_, "uVP", vp_);
        const vec3 fwd(-view_.at(2, 0), -view_.at(2, 1), -view_.at(2, 2));
        const vec3 right = normalize(cross(fwd, vec3(0, 1, 0))), up = cross(right, fwd);
        set3f(progGlow_, "uRight", right);
        set3f(progGlow_, "uUp", up);
        glBindVertexArray(glowVao_);
        glBindBuffer(GL_ARRAY_BUFFER, glowVbo_);
        glBufferData(GL_ARRAY_BUFFER, glows_.size() * sizeof(float), glows_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)(glows_.size() / 8));
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // ---- The depth of field: the trees soft, the cranes a little (the prepass's mask), the rest sharp.
    {
        glDisable(GL_DEPTH_TEST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dofRes_.fbo);
        glBlitFramebuffer(0, 0, wW_, wH_, 0, 0, wW_, wH_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, dofRes_.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dofA_.fbo);
        glBlitFramebuffer(0, 0, wW_, wH_, 0, 0, aoW_, aoH_, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glUseProgram(progDof_);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, preNrm_);
        set1i(progDof_, "uMask", 1);
        glActiveTexture(GL_TEXTURE0);
        set1i(progDof_, "uTex", 0);
        dofB_.bind();
        glBindTexture(GL_TEXTURE_2D, dofA_.tex);
        set1i(progDof_, "uFirst", 1);
        ugl::set2f(progDof_, "uStep", 0.8f / aoW_, 0.f);
        ugl::drawFullscreen();
        dofA_.bind();
        glBindTexture(GL_TEXTURE_2D, dofB_.tex);
        set1i(progDof_, "uFirst", 0);
        ugl::set2f(progDof_, "uStep", 0.f, 0.8f / aoH_);
        ugl::drawFullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
        glViewport(0, 0, wW_, wH_);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        glUseProgram(progDofComp_);
        glBindTexture(GL_TEXTURE_2D, dofA_.tex);
        set1i(progDofComp_, "uTex", 0);
        set1f(progDofComp_, "uK", 1.f - smoothstepf(0.f, 0.6f, camRise_));
        ugl::drawFullscreen();
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

    // (the world upscaled under the well and the pieces)
    const bool low = wW_ != width_ || wH_ != height_ || sceneSplit() > 1;
    if (sceneSplit() > 1) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, lowT_.fbo);
        glBlitFramebuffer(0, 0, wW_, wH_, 0, 0, wW_, wH_, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
        split_.end({&lowT_}, &vp_);
        upT_.bind();
        glDisable(GL_DEPTH_TEST);
        ugl::drawTexture(split_.tex(lowT_));
        glEnable(GL_DEPTH_TEST);
    } else if (low) ugl::upscaleScene(msFbo_, wW_, wH_, lowT_, upT_);
    // ---- The panes' frost: the world as shown, halved, quartered, blurred.
    if (!bare_) {
        GLuint src;
        if (sceneSplit() > 1) src = split_.tex(lowT_);
        else if (low) src = lowT_.tex;
        else {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneT_.fbo);
            glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            src = sceneT_.tex;
        }
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        halfT_.bind();
        ugl::drawTexture(src);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, halfT_.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, frostA_.fbo);
        glBlitFramebuffer(0, 0, halfT_.w, halfT_.h, 0, 0, frostA_.w, frostA_.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glUseProgram(progFrost_);
        glActiveTexture(GL_TEXTURE0);
        set1i(progFrost_, "uTex", 0);
        frostB_.bind();
        glBindTexture(GL_TEXTURE_2D, frostA_.tex);
        ugl::set2f(progFrost_, "uStep", 1.f / frostA_.w, 0.f);
        ugl::drawFullscreen();
        frostA_.bind();
        glBindTexture(GL_TEXTURE_2D, frostB_.tex);
        ugl::set2f(progFrost_, "uStep", 0.f, 1.f / frostA_.h);
        ugl::drawFullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, low ? upT_.fbo : msFbo_);
        glViewport(0, 0, width_, height_);
        glEnable(GL_DEPTH_TEST);
    }
    // ---- The well, through the layout's camera.
    buildBoard(game);
    if (!bare_) {
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        glUseProgram(progFlat_);
        setMat(progFlat_, "uVP", bvp_);
        glBindVertexArray(flatVao_);
        glBindBuffer(GL_ARRAY_BUFFER, flatVbo_);
        glBufferData(GL_ARRAY_BUFFER, flat_.size() * sizeof(float), flat_.data(), GL_STREAM_DRAW);
        // the shade round the well, then the panes (they write their depth: the cleared panels slide back behind
        // the well's), then the rest, only blended
        glDepthMask(GL_FALSE);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        drawPanes();
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        glUseProgram(progFlat_);
        glBindVertexArray(flatVao_);
        glDepthMask(GL_FALSE);
        glDrawArrays(GL_TRIANGLES, 6, (GLsizei)(flat_.size() / 11) - 6);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        if (!blocks_.empty()) {
            glUseProgram(progBlock_);
            setMat(progBlock_, "uVP", bvp_);
            set1i(progBlock_, "uMesh", 0);
            dropturn::from(progBlock_, dropBlocks_, [&](int i, float k) { return pieceCol(i, k); });
            set3f(progBlock_, "uKeyDir", normalize(vec3(-0.45f, 0.62f, 0.64f)));
            const vec3 key = lerp(vec3(1.f, 0.97f, 0.92f), vec3(1.f, 0.86f, 0.72f), smoothstepf(0.7f, 0.95f, tod));
            set3f(progBlock_, "uKeyCol", key * 0.95f);
            set3f(progBlock_, "uAmbTop", vec3(0.5f, 0.53f, 0.58f));
            set3f(progBlock_, "uAmbBot", vec3(0.24f, 0.24f, 0.25f));
            set3f(progBlock_, "uEyeB", beye_);
            set3f(progBlock_, "uRimCol", vec3(0.5f));
            set1f(progBlock_, "uDull", 1.f);
            glBindBuffer(GL_ARRAY_BUFFER, blockVbo_);
            glBufferData(GL_ARRAY_BUFFER, blocks_.size() * sizeof(Inst), blocks_.data(), GL_STREAM_DRAW);
            glBindVertexArray(blockVao_);
            glDrawArraysInstanced(GL_TRIANGLES, 0, meshCount_[as::BOX], (GLsizei)blocks_.size());
        }
    }
    glDisable(GL_DEPTH_TEST);

    // ---- Resolve, then the frame.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, low ? upT_.fbo : msFbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneT_.fbo);
    glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progFinal_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progFinal_, "uScene", 0);
    set1f(progFinal_, "uExposure", lerpf(0.82f, 1.4f, night_) * (1.f + 0.06f * swell_) * (1.f + 0.25f * lowSun));
    set1f(progFinal_, "uSlow", slow_ * 0.5f);
    set3f(progFinal_, "uSlowTint", vec3(0.82f, 0.9f, 1.08f));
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
    if (gpuQ) {
        glEndQuery(GL_TIME_ELAPSED);
        GLuint64 ns = 0;
        glGetQueryObjectui64v(gpuQ, GL_QUERY_RESULT, &ns);
        static double acc = 0.0;
        static int n = 0;
        acc += ns * 1e-6;
        if (++n == 120) {
            std::fprintf(stderr, "[architect] gpu %.2f ms/frame (brought %d, laid %d of %d, heaps %d %d)\n", acc / n, brought_, laidN_, plan_.need, heapCount(0), heapCount(1));
            acc = 0.0;
            n = 0;
        }
    }
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_architect() {
    static const WorldEntry e{
        "ARCHITECT", "the cleared blocks thrown out of the well pile up beside it, and tower cranes build an arena round it with them",
        [] { return std::unique_ptr<World>(new ArchitectWorld()); },
        // Calm, warm, steady songs suit the slow construction best; it fits most songs.
        [](const SongLook& l) { return 0.85f + 0.2f * (1.f - l.dynamics) + 0.1f * l.brightness; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
