// ISLANDS: one continuous flight over an endless tropical archipelago, behind the well, like drone footage.
//
// The world (archipelago.cpp) is procedural and endless: a route steered through the sea, hero islands placed along it
// (a white villa with its pool, its deck and its jetty, little sandy cays with a few palms, atolls with their
// lagoon and their reef, a rocky islet with its lighthouse, a village with its bungalows on stilts, big green
// volcanic islands with cliffs and a waterfall, a gap between two of them), filler islands all around for the
// vistas, each island one terrain mesh at its level of detail (built on a worker thread) and its instanced content.
// Life: sailboats, catamarans, speedboats and kayaks with their wakes, a seaplane, flocks of seabirds, clouds.
//
// The camera flies it like a drone: one continuous flight along the route, its altitude, speed, heading, pitch
// and bank each on a critically damped spring (smooth to the second order), its altitude in log space (a climb and a
// dive are each one smooth move). The horizon stands in the upper part of the picture, the sea open under it. It turns
// its view to keep the island it passes in the band beside the well, banks a little into the route's turns, and follows
// the terrain and what stands on it ahead (it rises over a hill, a palm, a roof well before it). The music: calm parts
// are high, wide, slow shots; mid is cruising, dipping low past the islands; a peak skims the waves.
// Before a song the drone's camera tilts down from the sky onto the sea and its islands; after it the camera tilts
// back up into the sky.
// Every cleared row releases a flock of seabirds beside the well (at night, it lights lanterns along the shore too).
//
// The look is a clean 3D one: one sun (or the moon) and the sky, white beaches, forests of round crowns, bedded rock, the
// sand seen through clear shallows that deepen to the blue, cumulus painted once all round, a thin haze over the
// distances. Each island carries its own shadow, worked out with its mesh; the detail comes from small textures.
// The variants (look.hpp) are hours: midday, the pink hour, sunset, the moon; each its light and its archipelago.
//
// The drop (under.cpp): the camera comes down to the sea, goes through its surface on the first beat, and explores under it
// for the whole section, the reef along the route made ahead; then it comes back up.
//
// The well is a dense dark pane, HOLD and NEXT in matching ones, pale lettering; the pieces are painted shells, their
// growth lines following each piece's outline.
#include "worlds/islands/islands.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cstring>

#include "layout.hpp"
#include "worlds/islands/look.hpp"
#include "worlds/islands/shaders.hpp"
#include "worlds/islands/under_shaders.hpp"
#include "worlds/registry.hpp"

namespace isl {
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
    inv[13] = a[0] * a[9] * a[14] - a[0] * a[11] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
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
    if (std::fabs(det) < 1e-20f) return mat4::identity();
    det = 1.f / det;
    for (int i = 0; i < 16; i++) r.m[i] = inv[i] * det;
    return r;
}
} // namespace isl

namespace {

// Outfit (Medium, Light) and Playfair Display Italic, SIL Open Font License, see OFL-Outfit.txt, OFL-PlayfairDisplay.txt.
const unsigned char FONT_MED[] = {
#include "worlds/islands/Outfit-Medium.ttf.inc"
};
const unsigned char FONT_LIGHT[] = {
#include "worlds/islands/Outfit-Light.ttf.inc"
};
const unsigned char FONT_ITAL[] = {
#include "worlds/islands/PlayfairDisplay-Italic.ttf.inc"
};

namespace sh = islands_shaders;
using isl::hex;
using isl::inverse;
using isl::lin;
using isl::VariantDef;
using isl::VARIANT_COUNT;
using isl::VARIANTS;
using isl::Q;
using isl::qAxis;
using isl::qMul;
using isl::qRot;
using isl::qYaw;
using ugl::set1f;
using ugl::set1i;
using ugl::set3f;
using ugl::setMat;

vec3 mixDisplay(const vec3& a, const vec3& b, float t) { return ugl::toLinear(lerp(ugl::toSrgb(a), ugl::toSrgb(b), t)); }
float wrapPi(float a) {
    while (a > PI) a -= TAU;
    while (a < -PI) a += TAU;
    return a;
}

// The variants' former names (saved settings, campaigns, --world): each to the one nearest its look.
const std::vector<std::pair<std::string, int>> FORMER_VARIANTS = {
    {"CARIBBEAN", 0}, {"FLAT", 0}, {"TRIP", 0}, {"CORAL", 1}, {"POLYNESIA", 1}, {"GOLDEN", 2}, {"MEDITERRANEAN", 2}, {"ULTRAVIOLET", 3}};

vec3 sunOf(int v) {
    const float el = VARIANTS[v].sunElev * PI / 180.f, az = VARIANTS[v].sunAz;
    return vec3(std::cos(az) * std::cos(el), std::sin(el), std::sin(az) * std::cos(el));
}

isl::Style styleFor(int v) {
    isl::Style s{};
    using namespace isl;
    const int world = VARIANTS[v].world;
    const float base[6] = {0.26f, 0.26f, 0.16f, 0.14f, 0.09f, 0.09f};
    for (int i = 0; i < 6; i++) s.w[i] = base[i];
    const int bagCar[8] = {T_VILLA, T_CAY, 100 + T_ISLET, T_VOLCANO, T_ATOLL, 200, T_VILLAGE, 100 + T_VILLA};
    const int bagPoly[8] = {T_ATOLL, T_VILLAGE, 100 + T_CAY, T_VOLCANO, 200, T_VILLA, 100 + T_ATOLL, T_ISLET};
    const int bagMed[8] = {T_VILLA, T_ISLET, 100 + T_VILLAGE, T_VOLCANO, 200, T_VILLAGE, 100 + T_ISLET, T_VILLA};
    const int* bag = world == 1 ? bagPoly : world == 2 ? bagMed : bagCar;
    for (int i = 0; i < 8; i++) s.heroBag[i] = bag[i];
    s.sun = sunOf(v);
    s.fillP = 0.72f;
    s.dry = world == 2;
    s.thatch = world == 1;
    s.villageWalls[0] = lin(0xf2c6c0);
    s.villageWalls[1] = lin(0xf4dc90);
    s.villageWalls[2] = lin(0xa8dcc8);
    s.villageWalls[3] = lin(0x9cc4ec);
    s.roof = lin(0xb84a34);
    s.hull[0] = lin(0xf6f4ee);
    s.hull[1] = lin(0x1c2c4c);
    s.hull[2] = lin(0xb03028);
    s.sailCol = lin(0xf6f2e8);
    s.canvas[0] = lin(0xe8483c);
    s.canvas[1] = lin(0x2a8ac8);
    s.canvas[2] = lin(0xf2b830);
    s.accentWood = lin(0xa87650);
    if (world == 1) { // atolls and bungalows: volcanoes and atolls, few cays
        const float w[6] = {0.3f, 0.12f, 0.3f, 0.08f, 0.12f, 0.08f};
        for (int i = 0; i < 6; i++) s.w[i] = w[i];
        s.accentWood = lin(0x9a6a44);
    }
    if (world == 2) { // limestone: rocky islands, villages, no atolls
        const float w[6] = {0.42f, 0.06f, 0.f, 0.26f, 0.16f, 0.1f};
        for (int i = 0; i < 6; i++) s.w[i] = w[i];
        s.fillP = 0.66f;
        s.canvas[0] = lin(0x1e50c0);
        s.canvas[1] = lin(0xf4f2ee);
        s.canvas[2] = lin(0x2a8ac8);
        s.accentWood = lin(0x9c7a5a);
    }
    return s;
}

// Test hooks: REFALL_ISLANDS_ALT=A holds the altitude (m), REFALL_ISLANDS_S=S starts the flight S meters along the route.
float hookAlt() {
    static const float v = std::getenv("REFALL_ISLANDS_ALT") ? (float)std::atof(std::getenv("REFALL_ISLANDS_ALT")) : -1.f;
    return v;
}
float hookS() {
    static const float v = std::getenv("REFALL_ISLANDS_S") ? (float)std::atof(std::getenv("REFALL_ISLANDS_S")) : 0.f;
    return v;
}

constexpr float BACK_Z = -0.3f;
// The panes, the well's and the HUD's as dense (the world barely through: about 88 % in
// display terms), blended in the scene's linear light (the corner lines, the title and the section, have none)
constexpr float PANE_A = 0.982f, HUD_PANE_A = PANE_A;

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool IslandsWorld::init(int width, int height) {
    light_ = gfx::light();
    using sh::with;
    auto above = [&](const char* fs) { return with(fs, sh::FILM, sh::COMMON); };
    auto below = [&](const char* fs) { return with(fs, sh::FILM, sh::UNDER); };
    progSky_ = ugl::program(ugl::FULLSCREEN_VS, above(sh::SKY_FS).c_str(), "islands sky");
    progClouds_ = ugl::program(ugl::FULLSCREEN_VS, sh::CLOUDS_FS, "islands clouds");
    progTerrain_ = ugl::program(sh::TERRAIN_VS, above(sh::TERRAIN_FS).c_str(), "islands terrain");
    progSeabed_ = ugl::program(sh::TERRAIN_VS, sh::SEABED_FS, "islands seabed");
    progShade_ = ugl::program(sh::SHADE_VS, sh::SHADE_FS, "islands tree shadows");
    progObj_ = ugl::program(sh::OBJ_VS, above(sh::OBJ_FS).c_str(), "islands objects");
    progWater_ = ugl::program(ugl::FULLSCREEN_VS, above(sh::WATER_FS).c_str(), "islands water");
    progFall_ = ugl::program(sh::FALL_VS, above(sh::FALL_FS).c_str(), "islands cascades");
    progFoam_ = ugl::program(sh::FOAM_VS, above(sh::FOAM_FS).c_str(), "islands spray");
    progGlow_ = ugl::program(sh::GLOW_VS, sh::GLOW_FS, "islands glow");
    progReef_ = ugl::program(sh::REEF_VS, below(sh::REEF_FS).c_str(), "islands reef");
    progLife_ = ugl::program(sh::LIFE_VS, below(sh::LIFE_FS).c_str(), "islands reef life");
    progBlue_ = ugl::program(ugl::FULLSCREEN_VS, below(sh::BLUE_FS).c_str(), "islands under the surface");
    progShaft_ = ugl::program(ugl::FULLSCREEN_VS, sh::SHAFT_FS, "islands shafts");
    progBubble_ = ugl::program(sh::BUBBLE_VS, below(sh::BUBBLE_FS).c_str(), "islands bubbles");
    progMask_ = ugl::program(ugl::FULLSCREEN_VS, with(sh::MASK_FS, sh::LINE_GLSL).c_str(), "islands waterline mask");
    progEdge_ = ugl::program(ugl::FULLSCREEN_VS, with(sh::EDGE_FS, sh::LINE_GLSL).c_str(), "islands waterline");
    progFlat_ = ugl::program(sh::FLAT_VS, sh::FLAT_FS, "islands flat");
    progPiece_ = ugl::program(sh::PIECE_VS, sh::PIECE_FS, "islands pieces");
    progFinal_ = ugl::program(ugl::FULLSCREEN_VS, sh::FINAL_FS, "islands final");
    progShape_ = ugl::program(sh::SHAPE_VS, sh::SHAPE_FS, "islands shape");
    isl::bakeTextures(tex_);

    // ---- the object meshes (pos, normal, aux) and their instance buffers, above and under the water
    auto object = [&](const std::vector<float>& v, GLuint& vao, GLuint& vbo, GLuint& ivbo) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ivbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 8, nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 8, (void*)(sizeof(float) * 3));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 8, (void*)(sizeof(float) * 6));
        glBindBuffer(GL_ARRAY_BUFFER, ivbo);
        for (int i = 0; i < 4; i++) {
            glEnableVertexAttribArray(3 + i);
            glVertexAttribPointer(3 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(Inst), (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(3 + i, 1);
        }
        return (int)(v.size() / 8);
    };
    for (int m = 0; m < isl::M_COUNT; m++) meshCount_[m] = object(isl::buildMesh(m), meshVao_[m], meshVbo_[m], instVbo_[m]);
    for (int m = 0; m < isl::R_COUNT; m++) lifeCount_[m] = object(isl::buildLife(m), lifeVao_[m], lifeVbo_[m], lifeInst_[m]);
    // ---- the reef's stretches: their buffers, filled as they come
    {
        std::vector<unsigned short> idx;
        for (int j = 0; j + 1 < isl::REEF_ROWS; j++)
            for (int i = 0; i + 1 < isl::REEF_COLS; i++) {
                const int a = j * isl::REEF_COLS + i, b = a + 1, c = a + isl::REEF_COLS, d = c + 1;
                for (int k : {a, c, b, b, c, d}) idx.push_back((unsigned short)k);
            }
        reefIdxCount_ = (int)idx.size();
        glGenBuffers(1, &reefIdx_);
        glGenVertexArrays(isl::REEF_SLOTS, reefVao_);
        glGenBuffers(isl::REEF_SLOTS, reefVbo_);
        for (int k = 0; k < isl::REEF_SLOTS; k++) {
            glBindVertexArray(reefVao_[k]);
            glBindBuffer(GL_ARRAY_BUFFER, reefVbo_[k]);
            glBufferData(GL_ARRAY_BUFFER, isl::REEF_ROWS * isl::REEF_COLS * sizeof(isl::ReefVert), nullptr, GL_DYNAMIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(isl::ReefVert), nullptr);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(isl::ReefVert), (void*)12);
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(isl::ReefVert), (void*)16);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, reefIdx_);
            if (!k) glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned short), idx.data(), GL_STATIC_DRAW);
        }
        glBindVertexArray(0);
    }
    // ---- the terrain grids' indices, one per level of detail
    for (int l = 0; l < isl::LOD_COUNT; l++) {
        const int n = isl::LOD_N[l];
        std::vector<unsigned> idx;
        idx.reserve((size_t)(n - 1) * (n - 1) * 6);
        for (int j = 0; j + 1 < n; j++)
            for (int i = 0; i + 1 < n; i++) {
                const unsigned a = (unsigned)(j * n + i), b = a + 1, c = a + (unsigned)n, d = c + 1;
                idx.insert(idx.end(), {a, c, b, b, c, d});
            }
        glGenBuffers(1, &idx_[l]);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, idx_[l]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned), idx.data(), GL_STATIC_DRAW);
        idxCount_[l] = (int)idx.size();
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    // ---- sprites: the lights, the spray, the bubbles, the trees' shadows, the pieces' cells (one quad, instanced)
    const float quadV[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadV), quadV, GL_STATIC_DRAW);
    auto sprite = [&](GLuint& vao, GLuint& vbo, int vec4s) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < vec4s; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 4 * vec4s, (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    sprite(glowVao_, glowVbo_, 2);
    sprite(bubbleVao_, bubbleVbo_, 2);
    sprite(shadeVao_, shadeVbo_, 2);
    sprite(pieceVao_, pieceVbo_, 3);
    sprite(foamVao_, foamVbo_, 2);
    // the cascades: position, across, down (meters), seed
    glGenVertexArrays(1, &fallVao_);
    glGenBuffers(1, &fallVbo_);
    glBindVertexArray(fallVao_);
    glBindBuffer(GL_ARRAY_BUFFER, fallVbo_);
    for (int i = 0; i < 2; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 3 * i));
    }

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
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    GLint maxS = 4;
    glGetIntegerv(GL_MAX_SAMPLES, &maxS);
    samples_ = gfx::msaa(std::min(4, (int)maxS));

    // the clouds' panoramas (the one shown, the next one painted meanwhile)
    for (ugl::Target& t : clouds_) {
        t.create(light_ ? 2048 : 4096, light_ ? 256 : 512, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false);
        glBindTexture(GL_TEXTURE_2D, t.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    }
    archipelago_.reset(new isl::Archipelago());
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void IslandsWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera ref = layout::camera(width_, height_);
    bvp_ = ref.vp;
    beye_ = ref.eye;
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false);
    // the scene at its share of the resolution (sceneScale): drawn there, then upscaled under the well and the pieces
    wH_ = sceneHeight(height_);
    wW_ = std::max(1, (int)std::lround((float)wH_ * width_ / height_));
    split_.reset();
    if (wW_ != width_ || wH_ != height_ || sceneSplit() > 1) {
        lowT_.create(wW_, wH_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false);
        if (sceneSplit() > 1) lowT_.attachDepthTexture(GL_DEPTH_COMPONENT24); // (for the scene's drawing over several frames)
    } else lowT_.destroy();
    shaftT_.create(std::max(1, wW_ / 4), std::max(1, wH_ / 4), GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false);
    // the seabed's target, the world's resolution (the shore's lines are crisp), and its depth buffer
    seabedT_.create(wW_, wH_, GL_RGBA32F, GL_RGBA, GL_FLOAT, false);
    if (seabedDepth_) glDeleteRenderbuffers(1, &seabedDepth_);
    glGenRenderbuffers(1, &seabedDepth_);
    glBindRenderbuffer(GL_RENDERBUFFER, seabedDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, wW_, wH_);
    glBindFramebuffer(GL_FRAMEBUFFER, seabedT_.fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, seabedDepth_);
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
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

IslandsWorld::~IslandsWorld() {
    archipelago_.reset();
    std::vector<unsigned> vaos, vbos;
    isl::takeGraveyard(vaos, vbos);
    for (unsigned v : vaos) glDeleteVertexArrays(1, &v);
    for (unsigned b : vbos) glDeleteBuffers(1, &b);
    sceneT_.destroy();
    seabedT_.destroy();
    lowT_.destroy();
    shaftT_.destroy();
    for (ugl::Target& t : clouds_) t.destroy();
    if (seabedDepth_) glDeleteRenderbuffers(1, &seabedDepth_);
    if (msFbo_) glDeleteFramebuffers(1, &msFbo_);
    if (msColor_) glDeleteRenderbuffers(1, &msColor_);
    if (msDepth_) glDeleteRenderbuffers(1, &msDepth_);
    for (GLuint p : {progSky_, progClouds_, progTerrain_, progSeabed_, progShade_, progObj_, progWater_, progGlow_, progFall_, progFoam_, progReef_, progLife_, progBlue_,
                     progShaft_, progBubble_, progMask_, progEdge_, progFlat_, progPiece_, progFinal_, progShape_})
        glDeleteProgram(p);
    for (int m = 0; m < isl::M_COUNT; m++) {
        glDeleteVertexArrays(1, &meshVao_[m]);
        glDeleteBuffers(1, &meshVbo_[m]);
        glDeleteBuffers(1, &instVbo_[m]);
    }
    for (int m = 0; m < isl::R_COUNT; m++) {
        glDeleteVertexArrays(1, &lifeVao_[m]);
        glDeleteBuffers(1, &lifeVbo_[m]);
        glDeleteBuffers(1, &lifeInst_[m]);
    }
    glDeleteVertexArrays(isl::REEF_SLOTS, reefVao_);
    glDeleteBuffers(isl::REEF_SLOTS, reefVbo_);
    glDeleteBuffers(1, &reefIdx_);
    glDeleteTextures(4, tex_);
    for (int l = 0; l < isl::LOD_COUNT; l++) glDeleteBuffers(1, &idx_[l]);
    for (GLuint v : {glowVao_, bubbleVao_, shadeVao_, pieceVao_, foamVao_, fallVao_, flatVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, glowVbo_, bubbleVbo_, shadeVbo_, pieceVbo_, foamVbo_, fallVbo_, flatVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

vec3 IslandsWorld::backdrop() const { return mixDisplay(lin(VARIANTS[variant_].pal[4]), lin(VARIANTS[variant_].pal[16]), 0.5f); }
vec3 IslandsWorld::pieceCol(int t, float k) const { return blockColor(lin(VARIANTS[variant_].piece[std::clamp(t, 0, 6)]), t, k); }

void IslandsWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (!t.hasSong) v = 0;
        else if ((t.minor && t.brightness < 0.48f) || t.bpm < 88.f) v = 2;          // the sunset
        else if (t.bassWeight > 0.58f && t.density > 0.5f) v = 3;                  // the moon
        else if (t.airWeight > 0.55f && t.brightness > 0.5f && !t.minor) v = 1;    // the pink hour
        else if (t.brightness > 0.55f) v = 0;                                      // lagoon
        else v = (int)(h * VARIANT_COUNT) % VARIANT_COUNT;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    }
    const bool changed = v != variant_ || builtVariant_ < 0;
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    if (changed && seconds > 0.f) builtVariant_ = -2; // rebuilt on the next frame (a new archipelago)
}

void IslandsWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)impact;
    level = std::clamp(level, 0, 2);
    energy_ = energy;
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
    lvDur_ = std::clamp(seconds, rising ? 1.5f : 3.f, 7.f);
}

vec2 IslandsWorld::project(const vec3& p) const { return layout::project(bvp_, p, width_, height_); }

TransitionHints IslandsWorld::hints() const {
    TransitionHints h;
    const VariantDef& V = VARIANTS[variant_];
    h.background = backdrop();
    h.light = ugl::luma(h.background) > 0.2f;
    h.ink = h.light ? lin(0x0e2238) : lin(0xf4efe4);
    h.accent = lin(V.accent);
    h.styles = TS_RIPPLE | TS_CURTAIN | TS_LUMA;
    return h;
}

// =====================================================================================================
// The world
// =====================================================================================================

void IslandsWorld::buildWorld() {
    isl::Style st = styleFor(variant_);
    archipelago_->reset(seed_, st);
    reef_.reset(seed_);
    shoals_.clear();
    bubbles_.clear();
    turtle_ = ray_ = Swimmer{};
    bakeClouds(builtVariant_ == -1);
    boats_.clear();
    flocks_.clear();
    lanterns_.clear();
    plane_ = Plane{};
    planeWait_ = 12.f;
    s_ = hookS();
    camInit_ = false;
    builtVariant_ = variant_;
    // the world around the start, all of it at once (later islands stream in a few a frame): the first boats are
    // placed on a sea whose islands are all there
    archipelago_->update(vec3(0, 60, 0), s_, 9000.f);
    {
        const isl::RoutePt r0 = archipelago_->route(s_);
        for (int i = 0; i < 80; i++) {
            const size_t n = archipelago_->islands.size();
            archipelago_->update(vec3(r0.x, 60, r0.z), s_, 9000.f);
            if (i > 4 && archipelago_->islands.size() == n) break;
        }
    }
    fleet_.clear();
    // Test hook: REFALL_ISLANDS_FLEET=N starts with a fleet of N boats (as if N rows had been cleared)
    if (const char* fl = std::getenv("REFALL_ISLANDS_FLEET")) {
        const int n = std::atoi(fl);
        for (int i = 0; i < n; i++) {
            std::vector<int> row;
            for (int k = 0; k < 10; k++) row.push_back(rng_.irange(0, 6));
            launchBoat(row, i % 12 == 11);
            Boat& b = fleet_.back();
            b.sb = s_ + rng_.range(-60.f, 1100.f);
            b.latN = (rng_.chance(0.5f) ? 1.f : -1.f) * rng_.range(60.f, 260.f);
            b.launchT = 99.f;
            b.unfurl = 1.f;
            b.place = true;
        }
        flocks_.clear();
    }
    if (std::getenv("REFALL_ISLANDS_DEBUG"))
        for (const isl::Hero& h : archipelago_->heroes)
            if (h.sc < 12000.0)
                std::fprintf(stderr, "[islands] hero at s %.0f: type %d%s%s\n", h.sc, h.isl ? h.isl->type : -1, h.orbit ? " (orbit)" : "", h.gap ? " (gap)" : "");
}

void IslandsWorld::uploadMeshes() {
    std::vector<std::shared_ptr<isl::Island>> ready;
    archipelago_->collectReady(ready);
    for (auto& I : ready) {
        if (I->ready.empty()) continue;
        if (!I->vao) {
            glGenVertexArrays(1, &I->vao);
            glGenBuffers(1, &I->vbo);
        }
        glBindVertexArray(I->vao);
        glBindBuffer(GL_ARRAY_BUFFER, I->vbo);
        glBufferData(GL_ARRAY_BUFFER, I->ready.size() * sizeof(isl::TerrainVert), I->ready.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 1, GL_FLOAT, GL_FALSE, sizeof(isl::TerrainVert), nullptr);
        for (int k = 0; k < 2; k++) {
            glEnableVertexAttribArray(1 + k);
            glVertexAttribPointer(1 + k, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(isl::TerrainVert), (void*)(size_t)(4 + 4 * k));
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, idx_[I->readyLod]);
        glBindVertexArray(0);
        I->lod = I->readyLod;
        I->ready.clear();
        I->ready.shrink_to_fit();
    }
    std::vector<unsigned> vaos, vbos;
    isl::takeGraveyard(vaos, vbos);
    for (unsigned v : vaos) glDeleteVertexArrays(1, &v);
    for (unsigned b : vbos) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// The flight
// =====================================================================================================

// A critically damped spring toward the target (implicit, stable at any step).
void IslandsWorld::Spring::step(float target, float omega, float dt) {
    if (dt <= 0.f) return;
    const float f = 1.f + 2.f * dt * omega, oo = omega * omega, hoo = dt * oo, hhoo = dt * hoo;
    const float inv = 1.f / (f + hhoo);
    const float nx = (f * x + dt * v + hhoo * target) * inv;
    const float nv = (v + hoo * (target - x)) * inv;
    x = nx;
    v = nv;
}

// The altitude the route ahead needs: well over every hill, palm, roof and boat the camera must pass (it looks down
// on them), with an easy climb toward it (it rises well before); `hard`, the least it may be now (a small margin and
// a steeper climb, a support under the flight: never into a slope the easy climb was too slow for). The ground as
// drawn (its facets stand above the height function where it dips between their vertices), around the route, a
// little along the view too (no hillside right in front of the lens), and the boats where they will be when the
// camera gets there.
float IslandsWorld::floorAhead(const vec3& from, float yaw, float v, float& hard) const {
    float need = 3.2f;
    hard = 0.f;
    const float reach = std::max(1200.f, v * 25.f);
    // (what is this near held at its full height: a sample's spacing, and the lag of the spring easing it in)
    const float slack = 6.f + 0.7f * v;
    std::vector<const Boat*> near;
    for (const std::vector<Boat>* list : {&boats_, &fleet_})
        for (const Boat& b : *list) {
            const float dx = b.p.x - from.x, dz = b.p.z - from.z;
            if (boatTop(b) > 0.f && dx * dx + dz * dz < 400.f * 400.f) near.push_back(&b);
        }
    for (int i = 0; i <= 70; i++) {
        const float d = i < 40 ? i * 6.f : 240.f + (i - 40) * (reach - 240.f) / 30.f;
        const isl::RoutePt r = archipelago_->route(s_ + d);
        // (around the samples near, where the eye and its near plane will be; along the line further on)
        const float h = i < 40 ? archipelago_->groundMax(r.x, r.z, d < slack + 18.f ? 4.f : 0.f) : archipelago_->obstacle(r.x, r.z);
        if (h > 0.3f) {
            need = std::max(need, h + 45.f - d * 0.26f);
            hard = std::max(hard, h + 8.f - std::max(0.f, d - slack) * 0.6f);
        }
        // (and what rises beside the route: never flying along a cliff or a peak's flank close by, looking into it;
        // the further aside, the less over it)
        if ((i % 2 == 0 || i >= 40) && archipelago_->landNear(r.x, r.z, 90.f)) {
            for (const float rr : {15.f, 40.f, 80.f}) {
                const float w = archipelago_->groundMax(r.x, r.z, rr);
                if (w > 0.3f) need = std::max(need, w + 40.f - d * 0.26f - 0.25f * rr);
                if (rr < 20.f && i < 40 && w > 0.3f) hard = std::max(hard, w + 2.f - std::max(0.f, d - slack) * 0.6f);
            }
        }
        if (i < 40)
            for (const Boat* b : near) {
                const float t = d / std::max(v, 1.f);
                const vec3 at = b->p + vec3(std::cos(b->head), 0.f, std::sin(b->head)) * (b->speed * std::min(t, 8.f));
                float rad;
                const float top = boatTop(*b, &rad);
                rad += 0.6f * b->speed * std::min(t, 8.f);
                const float dx = at.x - r.x, dz = at.z - r.z;
                if (dx * dx + dz * dz < rad * rad) {
                    need = std::max(need, top + 12.f - d * 0.26f);
                    hard = std::max(hard, top + 2.5f - std::max(0.f, d - slack) * 0.6f);
                }
            }
    }
    // (along the view: a hillside it looks at from close fills the picture; it rises to look down on it instead)
    for (int i = 1; i <= 20; i++) {
        const float d = i * 15.f;
        const float h = archipelago_->groundMax(from.x + std::cos(yaw) * d, from.z + std::sin(yaw) * d, 0.f);
        if (h > 0.3f) need = std::max(need, (h + 35.f - std::max(0.f, d - 120.f) * 0.3f) * (1.f - low_));
    }
    return need;
}

// The top of a boat's mast (or cabin) and how far it reaches around (with a margin), as drawn, or as it will be
// drawn once grown while it fades in (a boat appearing under the camera must not lift it at once); 0 when gone.
float IslandsWorld::boatTop(const Boat& b, float* reach) const {
    const float k = b.appear < 1.f && b.sink <= 0.f ? std::max(b.scale, b.size) : b.scale;
    if (reach) *reach = k > 0.02f ? 0.6f * b.len * k + 4.f : 0.f;
    const float top = b.kind == 0 ? 0.9f + 1.35f * b.len : b.kind == 1 ? 1.2f + 1.3f * b.len : b.kind == 2 ? 2.2f : 1.2f;
    return k > 0.02f ? top * k : 0.f;
}

void IslandsWorld::fly(float dt, float wdt, const std::string& section) {
    (void)dt;
    const float wc = 1.f - smoothstepf(0.f, 1.f, lv_), wp = smoothstepf(1.f, 2.f, lv_);
    const float wm = std::max(0.f, 1.f - wc - wp);
    calmPhase_ += wdt * wc / 100.f;
    cruisePhase_ += wdt / 30.f;
    const isl::Hero* hero = archipelago_->heroNear(s_, 1100.0, 200.0);

    // ---- the altitude wanted, always well above the sea (a drone looking down on it): calm wide (and only now and then
    // a climb above the clouds), mid cruising with climbs and dives, a peak at its lowest, still well above the water
    const float cyc = 0.5f - 0.5f * std::cos(calmPhase_ * TAU);
    float aCalm = std::exp(lerpf(std::log(75.f), std::log(300.f), smoothstepf(0.55f, 0.95f, cyc)) + 0.2f * std::sin(cruisePhase_ * TAU * 1.3f));
    float aMid = std::max(32.f, 62.f * std::exp(0.75f * std::sin(cruisePhase_ * TAU) + 0.35f * std::sin(cruisePhase_ * TAU * 2.7f + 1.f)));
    float aPeak = 26.f + 6.f * std::sin(cruisePhase_ * TAU * 3.1f);
    if (hero && !hero->gap) {
        // a pass: down toward the island, over the water beside its beach, its deck, its palms (or an orbit)
        const float ds = (float)(hero->sc - s_);
        float k = smoothstepf(900.f, 260.f, ds) * smoothstepf(-260.f, -70.f, ds);
        if (hero->orbit) k = smoothstepf((float)(hero->s0), (float)(hero->s0 + 300.0), (float)s_) * smoothstepf((float)hero->s1, (float)(hero->s1 - 200.0), (float)s_);
        aMid = std::exp(lerpf(std::log(aMid), std::log(hero->orbit ? 55.f : 26.f), k * 0.92f));
        aCalm = std::exp(lerpf(std::log(aCalm), std::log(hero->orbit ? 120.f : 50.f), k * 0.8f));
    }
    float target = wc * std::log(aCalm) + wm * std::log(aMid) + wp * std::log(aPeak);
    const float omega0 = 0.42f;
    float omega = omega0;
    // (making ready for the water, or in it: its height is the dive's own)
    if (dive_.how != ABOVE) target = std::log(std::clamp(dive_.y, 24.f, 90.f));
    if (hookAlt() > 0.f) target = std::log(hookAlt());
    // ahead: the terrain and what stands on it
    float hard = 0.f;
    const float fl = floorAhead(vec3(archipelago_->route(s_).x, 0.f, archipelago_->route(s_).z), yaw_, vel_, hard);
    if (std::log(fl) > target) {
        target = std::log(fl);
        // (quicker the further below it is: a hillside rising in the view is climbed over before it fills it)
        omega = std::max(omega, lerpf(1.f, 1.8f, smoothstepf(0.1f, 0.6f, target - logAlt_.x)));
    }
    if (!camInit_) {
        logAlt_.x = target;
        logAlt_.v = 0.f;
        tgtPrev_ = std::log(fl);
        tgtVel_ = 0.f;
    }
    // (the floor rising steadily, over a slope: followed without the spring's lag, its rate eased and added ahead,
    // while it is what the flight follows and only while it rises)
    if (wdt > 0.f) {
        const float lf = std::log(fl);
        tgtVel_ = approach(tgtVel_, std::clamp((lf - tgtPrev_) / wdt, -1.f, 1.f), 3.f, wdt);
        tgtPrev_ = lf;
    }
    const float lead = std::log(fl) >= target - 1e-4f ? std::min(0.4f, std::max(0.f, tgtVel_) * 2.f / omega) : 0.f;
    logAlt_.step(target + lead, omega, wdt);
    alt_ = std::exp(logAlt_.x);
    // the least altitude, as a support under the flight (smooth: its own fast spring, and a soft max with the
    // altitude wanted; sampled at points along the route, it would rise in small steps as a narrow peak or a palm
    // passes from one sample to the next; the check under the eye below holds the margin meanwhile)
    if (!camInit_) { hardS_.x = hard; hardS_.v = 0.f; }
    hardS_.step(hard, 4.f, wdt);
    {
        const float x = hardS_.x - alt_;
        alt_ += 0.5f * (x + std::sqrt(x * x + 1.f));
    }
    if (dive_.how != ABOVE) alt_ = std::max(0.6f, dive_.y);
    // ---- the speed: from the altitude (the same sense of speed high and low) and the music
    float vT = (9.f + 3.f * std::sqrt(alt_)) * (0.62f + 0.42f * lv_ + 0.25f * energy_) * (hero && hero->orbit ? 0.85f : 1.f) * lerpf(1.f, 0.35f, slow_);
    {
        // never a fast turn: the speed is capped by the route's curvature a little ahead (a turn rate under ~7 deg/s)
        float k = 0.f;
        for (int i = 0; i <= 8; i++) k = std::max(k, std::fabs(archipelago_->route(s_ + i * std::max(25.f, vel_ * 0.8f)).curv));
        vT = std::min(vT, 0.19f / std::max(k, 1e-5f));
        // (slower as it comes down to the water; under it a glide, swelling a little with the music)
        vT = lerpf(vT, std::min(vT, 12.f), low_);
        if (dive_.how == DEEP || dive_.y < 0.f) vT = (6.2f + 1.6f * energy_) * (1.f + 0.16f * (swell_ - 0.35f)) * lerpf(1.f, 0.4f, slow_);
    }
    if (!camInit_) { speed_.x = vT; speed_.v = 0.f; }
    speed_.step(vT, lerpf(0.6f, 1.1f, low_), wdt);
    vel_ = std::max(0.f, speed_.x);
    s_ += (double)(vel_ * wdt);

    // ---- the position and the heading (the route a moment ahead)
    const isl::RoutePt rp = archipelago_->route(s_);
    const isl::RoutePt ra = archipelago_->route(s_ + std::max(30.f, vel_ * 1.6f));
    eye_ = vec3(rp.x, alt_, rp.z);
    // never into a hill, a roof, a boat: the eye kept above the ground as drawn where it is now (the floor ahead
    // makes it climb well before; this only catches what it missed), with room for the near plane
    {
        float here = std::max({0.f, archipelago_->groundMax(eye_.x, eye_.z, 4.f), archipelago_->groundMax(eye_.x, eye_.z, 12.f) - 2.f});
        for (const std::vector<Boat>* list : {&boats_, &fleet_})
            for (const Boat& b : *list) {
                float rad;
                const float top = boatTop(b, &rad);
                const float dx = b.p.x - eye_.x, dz = b.p.z - eye_.z;
                if (dx * dx + dz * dz < rad * rad) here = std::max(here, top);
            }
        here += 2.5f;
        if (alt_ < here && dive_.how == ABOVE) {
            alt_ = here;
            eye_.y = alt_;
            logAlt_.x = std::log(alt_);
            logAlt_.v = std::max(logAlt_.v, 0.f);
        }
        clear_ = alt_ - (here - 2.5f);
    }
    if (dive_.how != ABOVE) {
        eye_.y = dive_.y;
        clear_ = 1.f;
    }
    const float travel = 0.5f * (rp.head + ra.head);

    // ---- the view: the island passed kept in the band beside the well
    float offT = 0.f, pitchF = 0.f, wF = 0.f;
    if (hero && !hero->gap && hero->isl) {
        const vec3 F = hero->isl->focus;
        const float dx = F.x - eye_.x, dz = F.z - eye_.z;
        const float hd = std::sqrt(dx * dx + dz * dz);
        const float rel = wrapPi(std::atan2(dz, dx) - travel);
        const float side = rel >= 0.f ? 1.f : -1.f;
        const float want = rel - side * 0.52f;
        wF = smoothstepf(2600.f, 1100.f, hd) * (1.f - smoothstepf(1.7f, 2.35f, std::fabs(rel)));
        offT = std::clamp(want, -1.05f, 1.05f) * wF * (1.f - low_);
        pitchF = std::atan2(F.y - alt_, std::max(hd, 1.f));
    }
    heroW_ = wF;
    offT += 0.2f * low_ * std::sin(worldTime_ * TAU / 31.f);
    // the target itself moves slowly (a pan never whips, even passing close by)
    if (!camInit_) offTgt_ = offT;
    offTgt_ += std::clamp(offT - offTgt_, -0.24f * wdt, 0.24f * wdt);
    if (!camInit_) { yawOff_.x = offTgt_; yawOff_.v = 0.f; }
    yawOff_.step(offTgt_, 0.75f, wdt);
    yaw_ = travel + yawOff_.x;
    // the pitch: looking down on the sea and the islands at any height, the horizon kept in view high in the picture
    // (from very high, a little less: the curved sea's horizon dips)
    const float la = std::log(alt_);
    float p = -lerpf(0.19f, 0.25f, smoothstepf(std::log(30.f), std::log(300.f), la));
    if (wF > 0.f) p = lerpf(p, std::clamp(pitchF * 0.5f + p * 0.5f, -1.f, 0.f), wF * smoothstepf(std::log(400.f), std::log(30.f), la) * 0.6f);
    if (!camInit_) { pitch_.x = p; pitch_.v = 0.f; }
    // (the dive: it looks where it goes, down to the water, up to the light as it leaves)
    if (dive_.how != ABOVE) {
        const float in = smoothstepf(1.f, -2.f, dive_.y);
        p = lerpf(p, -0.02f + 0.07f * std::sin(worldTime_ * TAU / 23.f), in) + (dive_.v > 0.f ? 0.42f * smoothstepf(5.f, 0.f, dive_.y) : 0.5f) * std::atan2(dive_.v, std::max(vel_, 5.f));
    }
    pitch_.step(p, lerpf(0.55f, 1.5f, low_), wdt);
    // the bank: into the route's turns, a coordinated turn's angle, gentle
    const float bankT = std::clamp(std::atan(vel_ * vel_ * rp.curv / 9.81f) * 0.5f, -0.12f, 0.12f);
    if (!camInit_) { bank_.x = bankT; bank_.v = 0.f; }
    bank_.step(bankT, 1.f, wdt);
    camInit_ = true;
    static const bool dbg = std::getenv("REFALL_ISLANDS_DEBUG") != nullptr;
    static float dbgT = 0.f;
    dbgT += dt;
    if (dbg && dbgT > 1.f) {
        dbgT = 0.f;
        std::fprintf(stderr, "[islands] s %.0f alt %.1f (target %.1f, floor %.1f) v %.1f pitch %.2f yawOff %.2f lv %.2f sec %s hero %d islands %zu, land under it %.1f, reef %.1f\n",
                     s_, eye_.y, std::exp(target), fl, vel_, pitch_.x, yawOff_.x, lv_, section.c_str(), hero ? (hero->orbit ? 2 : 1) : 0,
                     archipelago_->islands.size(), archipelago_->terrain(eye_.x, eye_.z), reef_.height(s_, 0.f));
    }

    const float cp = std::cos(pitch_.x);
    fwd_ = normalize(vec3(std::cos(yaw_) * cp, std::sin(pitch_.x), std::sin(yaw_) * cp));
    const vec3 rightOfTravel(-std::sin(travel), 0.f, std::cos(travel));
    const vec3 upW = normalize(vec3(0, 1, 0) + rightOfTravel * std::tan(bank_.x));
    right_ = normalize(cross(fwd_, upW));
    up_ = cross(right_, fwd_);
    // Test hook: REFALL_ISLANDS_TRACE=FILE writes the camera of every frame (smoothness checks)
    static FILE* trace = std::getenv("REFALL_ISLANDS_TRACE") ? std::fopen(std::getenv("REFALL_ISLANDS_TRACE"), "w") : nullptr;
    if (trace && wdt > 0.f)
        std::fprintf(trace, "%.4f %.3f %.3f %.3f %.5f %.5f %.5f %.3f %.2f\n", wdt, eye_.x, eye_.y, eye_.z, yaw_, pitch_.x, bank_.x, vel_, lv_);
}

// =====================================================================================================
// Life: boats, the seaplane, birds, lanterns, clouds
// =====================================================================================================

// The water is open at (x, z) for a hull reaching r around it: deeper than `depth` there and at eight points around
// it, nothing standing in it either (jetties, stilts, rocks).
bool IslandsWorld::seaClear(float x, float z, float r, float depth) const {
    if (!archipelago_->landNear(x, z, r)) return true;
    if (archipelago_->solid(x, z) > -depth) return false;
    for (int k = 0; k < 8; k++) {
        const float a = (float)k * (TAU / 8.f);
        if (archipelago_->solid(x + std::cos(a) * r, z + std::sin(a) * r) > -depth) return false;
    }
    return true;
}

// A boat touching land: the water under its middle, bow, stern or sides (its hull as drawn) too shallow, by the
// height function or by the facets drawn (coarser far away).
bool IslandsWorld::aground(const Boat& b) const {
    const vec3 d(std::cos(b.head), 0.f, std::sin(b.head)), sd(-d.z, 0.f, d.x);
    const float L = 0.5f * b.len * b.size, W = 0.5f * b.beam * b.size;
    if (!archipelago_->landNear(b.p.x, b.p.z, L + W)) return false;
    const vec3 pts[5] = {b.p, b.p + d * L, b.p - d * L, b.p + sd * W, b.p - sd * W};
    for (const vec3& q : pts)
        if (archipelago_->solid(q.x, q.z) > -0.3f || archipelago_->groundMax(q.x, q.z, 0.f) > -0.3f) return true;
    return false;
}

// How far from the camera's track (the route it flies, from a little behind it to well ahead) a point is.
float IslandsWorld::trackDist(const vec3& q, vec3* nearest) const {
    float best = 1e9f;
    for (size_t i = 0; i + 1 < track_.size(); i++) {
        const vec3 a = track_[i], ab = track_[i + 1] - a;
        const float t = std::clamp(dot(q - a, ab) / std::max(dot(ab, ab), 1e-4f), 0.f, 1.f);
        const vec3 c = a + ab * t;
        const float dd = length(vec3(q.x - c.x, 0.f, q.z - c.z));
        if (dd < best) {
            best = dd;
            if (nearest) *nearest = c;
        }
    }
    return best;
}

// How far a boat can sail on a heading (up to `look`): open water under its bow and a margin on each side of its
// hull all along, and (keep > 0) never nearer the camera's track than that, unless it is moving away from it (the
// camera overtakes the fleet: a boat stays off its way, and one caught on it gets off).
float IslandsWorld::seaRun(const Boat& b, float head, float look, float keep) const {
    const vec3 d(std::cos(head), 0.f, std::sin(head)), sd(-d.z, 0.f, d.x);
    const float S = b.len * b.size;
    const float bow = 0.5f * S + 2.f, half = 0.5f * b.beam * b.size + 2.f + 0.12f * S;
    const float depth = b.kind == 3 ? 0.4f : 1.f;
    static std::vector<const isl::Island*> near; // (the islands along the way, once: many tests there)
    archipelago_->islandsNear(b.p.x + d.x * (0.5f * look + bow), b.p.z + d.z * (0.5f * look + bow), 0.5f * look + bow + half, near);
    const bool land = !near.empty();
    if (!land && keep <= 0.f) return look;
    auto solid = [&](const vec3& q) { return isl::Archipelago::solidAmong(near, q.x, q.z); };
    float prevTrack = keep > 0.f ? trackDist(b.p) : 0.f;
    if (prevTrack > look + bow + half + keep) keep = 0.f; // (far from it whatever the heading)
    if (!land && keep <= 0.f) return look;
    const int n = std::clamp((int)(look / std::max(8.f, bow)), 6, 18); // (steps short enough not to miss a reef's spit)
    for (int i = 1; i <= n; i++) {
        const float t = look * (float)i / (float)n;
        const vec3 q = b.p + d * (t + bow);
        const vec3 l = q - sd * half, r = q + sd * half;
        bool closed = land && (solid(q) > -depth || solid(l) > -depth || solid(r) > -depth);
        if (keep > 0.f && !closed) {
            const float td = trackDist(q);
            closed = td < keep && td < prevTrack;
            prevTrack = td;
        }
        if (closed) return look * (float)(i - 1) / (float)n;
    }
    return look;
}

// The helm: a boat only ever moves along its heading (bow first, never sideways). A few times a second it looks for
// the open heading nearest the course it wants (land and a margin ahead, far enough to turn before the shore), it
// turns toward it no faster than its rate (the rudder eased in and out), and it slows down while the way is closed.
void IslandsWorld::steer(Boat& b, float goal, float cruise, float keep, float dt) {
    const float rate = (b.kind == 2 ? 0.45f : b.kind == 3 ? 0.6f : 0.28f) / std::sqrt(std::max(1.f, b.size));
    const float look = std::min(650.f, b.len * b.size * 1.2f + std::max(b.speed, 0.5f * cruise) * (6.f + 2.f / rate));
    b.plan -= dt;
    if (b.plan <= 0.f) {
        b.plan = 0.12f + 0.05f * std::fmod(b.len * 7.13f, 1.f);
        float best = goal, bestCost = 1e9f, longest = -1.f, longestH = b.head;
        auto consider = [&](float h) {
            const float run = seaRun(b, h, look, keep);
            if (run > longest + 1e-3f) { longest = run; longestH = h; }
            if (run < look) return;
            // (the nearest the course wanted, and a little the nearest its heading: it keeps to the side it took)
            const float cost = std::fabs(std::remainder(h - goal, TAU)) + 0.25f * std::fabs(std::remainder(h - b.head, TAU));
            if (cost < bestCost) { bestCost = cost; best = h; }
        };
        consider(goal);
        if (bestCost > 1e8f) {
            static const float fan[] = {0.3f, 0.6f, 0.9f, 1.25f, 1.6f, 2.f, 2.5f};
            for (float o : fan) { consider(b.head + o); consider(b.head - o); }
            consider(b.head + PI);
        }
        b.open = bestCost < 1e8f ? 1.f : longest / look;
        b.want = bestCost < 1e8f ? best : longestH;
        b.ahead = seaRun(b, b.head, look, keep);
    }
    const float maxRate = rate * (b.open < 1.f ? 1.6f : 1.f);
    const float wantRate = std::clamp(std::remainder(b.want - b.head, TAU) * 0.8f, -maxRate, maxRate);
    b.turn += std::clamp(wantRate - b.turn, -maxRate * 1.5f * dt, maxRate * 1.5f * dt);
    b.head += b.turn * dt;
    // (never faster than it could stop short of what is ahead on its present heading: it brakes while it turns away,
    // boxed in it comes to a stop and comes about)
    const float v = std::min(cruise * (b.open < 1.f ? lerpf(0.3f, 0.8f, b.open) : 1.f), b.ahead / 4.f);
    b.speed = approach(b.speed, v, b.speed > v ? 1.5f : 0.8f, dt);
    b.p = b.p + vec3(std::cos(b.head), 0.f, std::sin(b.head)) * (b.speed * dt);
}

void IslandsWorld::spawnBoat(bool initial) {
    for (int tries = 0; tries < 16; tries++) {
        Boat b;
        const float r = rng_.uniform();
        vec3 p;
        bool shallow = rng_.chance(0.35f);
        if (shallow) {
            // near an island ahead: kayaks off its beach, a catamaran anchored in its shallows
            std::vector<std::shared_ptr<isl::Island>> near;
            for (const auto& I : archipelago_->islands) {
                const float dx = I->x - eye_.x, dz = I->z - eye_.z;
                const float d = std::sqrt(dx * dx + dz * dz);
                if (d > 2600.f || d < 100.f) continue;
                if ((dx * fwd_.x + dz * fwd_.z) < 0.f && !initial) continue;
                if (I->type == isl::T_ISLET) continue;
                near.push_back(I);
            }
            if (near.empty()) continue;
            const auto& I = near[(size_t)(rng_.uniform() * near.size()) % near.size()];
            const float a = rng_.range(0.f, TAU);
            const float d = I->R * rng_.range(1.05f, I->type == isl::T_CAY ? 2.6f : 1.5f);
            p = vec3(I->x + std::cos(a) * d, 0.f, I->z + std::sin(a) * d);
            const float h = archipelago_->terrain(p.x, p.z);
            if (h > -0.9f || h < -6.f) continue;
            b.kind = rng_.chance(0.55f) ? 3 : 1;
            b.moored = b.kind == 1 || rng_.chance(0.3f);
            b.head = a + PI * 0.5f + rng_.range(-0.4f, 0.4f);
        } else {
            const float d = initial ? rng_.range(150.f, 2600.f) : rng_.range(1300.f, 3000.f);
            const float a = yaw_ + rng_.range(-1.f, 1.f);
            p = vec3(eye_.x + std::cos(a) * d, 0.f, eye_.z + std::sin(a) * d);
            b.kind = r < 0.45f ? 0 : r < 0.62f ? 1 : 2;
            b.head = rng_.range(0.f, TAU);
        }
        switch (b.kind) {
        case 0: b.len = rng_.range(9.f, 13.f); b.beam = b.len * 0.32f; b.cruise = rng_.range(3.f, 5.f); break;
        case 1: b.len = rng_.range(11.f, 14.f); b.beam = b.len * 0.5f; b.cruise = rng_.range(3.5f, 5.5f); break;
        case 2: b.len = rng_.range(7.f, 10.f); b.beam = b.len * 0.34f; b.cruise = rng_.range(11.f, 17.f); break;
        default: b.len = 4.f; b.beam = 0.65f; b.cruise = 1.2f; break;
        }
        // its whole hull on open water with a margin around it (in the shallows, water deep enough to float)
        if (!seaClear(p.x, p.z, 0.65f * b.len + 2.f, shallow ? (b.kind == 3 ? 0.4f : 0.8f) : 3.f)) continue;
        if (!initial) {
            // never born inside the view unless far in the haze (and even then it fades in)
            const vec3 d(p.x - eye_.x, 0.f, p.z - eye_.z);
            const float dl = length(d);
            const vec3 fh = normalize(vec3(fwd_.x, 0, fwd_.z));
            if (dl < 2600.f && dot(d / std::max(dl, 1.f), fh) > 0.55f) continue;
            b.appear = 0.f;
        }
        b.scale = b.appear; // (born invisible: its first frame must not show it at full size)
        b.p = p;
        b.phase = rng_.range(0.f, 50.f);
        if (b.moored) b.cruise = 0.f;
        b.speed = b.cruise;
        b.goal = b.want = b.head;
        const isl::Style st = styleFor(variant_);
        const float c = rng_.uniform();
        if (b.kind == 3) {
            const unsigned kc[4] = {0xf2b21e, 0xe8402e, 0x2aa8d8, 0x44c060};
            b.col = lin(kc[rng_.irange(0, 3)]);
        } else b.col = c < 0.6f ? st.hull[0] : c < 0.85f ? st.hull[1] : st.hull[2];
        b.stripe = b.kind == 2 ? rng_.irange(1, 3) : (b.col.x > 0.5f ? rng_.irange(0, 2) : 0);
        boats_.push_back(b);
        return;
    }
}

void IslandsWorld::updateBoats(float dt) {
    for (Boat& b : boats_) {
        b.phase += dt;
        b.age += dt;
        // found touching land (an island streamed in under it): it fades out where it is, another is born elsewhere
        // (looked at a few times a second)
        b.check -= dt;
        if (b.check <= 0.f) {
            b.check = 0.2f + 0.1f * std::fmod(b.len * 3.7f, 1.f);
            if (b.sink <= 0.f && aground(b)) b.sink = 0.001f;
        }
        if (b.sink > 0.f) {
            if (b.speed > 0.05f) steer(b, b.want, 0.f, 0.f, dt); // (fading out: it slows to a stop, still steering clear)
        } else if (b.cruise > 0.f) {
            // its course wanders slowly; turned away from land, it slowly takes the course it found
            b.goal += 0.03f * std::sin(b.phase * 0.07f + b.len) * dt;
            if (std::fabs(std::remainder(b.want - b.goal, TAU)) > 0.05f) b.goal += std::remainder(b.want - b.goal, TAU) * std::min(1.f, 0.08f * dt);
            steer(b, b.goal, b.cruise, 0.f, dt);
        }
    }
    // they fade in when born and fade out before they go (never a pop at a distance threshold)
    for (Boat& b : boats_) {
        const float dx = b.p.x - eye_.x, dz = b.p.z - eye_.z;
        const float d2 = dx * dx + dz * dz;
        const bool behind = dx * fwd_.x + dz * fwd_.z < -900.f;
        if (b.sink <= 0.f && (d2 > 4200.f * 4200.f || behind)) b.sink = 0.001f;
        if (b.sink > 0.f) b.sink += dt;
        b.appear = std::min(1.f, b.appear + dt / 2.f);
        b.scale = smoothstepf(0.f, 1.f, b.appear) * (1.f - smoothstepf(0.f, 2.f, b.sink));
    }
    boats_.erase(std::remove_if(boats_.begin(), boats_.end(), [&](const Boat& b) { return b.sink > 2.f; }), boats_.end());
    const int want = 22;
    int live = 0;
    for (const Boat& b : boats_) live += b.sink <= 0.f;
    for (int k = 0; k < 2 && live + k < want; k++) spawnBoat(false);
}

void IslandsWorld::boatParts(const Boat& b) {
    using namespace isl;
    const float bob = 0.07f * std::sin(b.phase * 1.3f);
    const float pitch = 0.025f * std::sin(b.phase * 1.1f + 1.f) + (b.kind == 2 ? 0.05f * saturate(b.speed / 12.f) : 0.f);
    const float heel = (b.kind == 0 ? 0.13f : 0.02f) * (b.cruise > 0.f ? 1.f : 0.f) + 0.025f * std::sin(b.phase * 0.9f);
    const Q q = qMul(qMul(qYaw(-b.head), qAxis(vec3(0, 0, 1), pitch)), qAxis(vec3(1, 0, 0), heel));
    const float K = b.scale;
    auto at = [&](float x, float y, float z) { return b.p + vec3(0, bob * K, 0) + qRot(q, vec3(x, y, z) * K); };
    auto add = [&](int mesh, int mat, const vec3& p, const vec3& s, const Q& qq, const vec3& col, float param = 0.f) {
        inst_[mesh].push_back(isl::inst(mat, p, s * K, qq, col, param, b.len * 0.37f));
    };
    const vec3 white(0.95f, 0.95f, 0.93f), metal(0.75f);
    // the sails: white, or (the fleet) in bands of the colors of the row that launched it, unfurling
    const vec3 sail = b.sailCode > 0.f ? b.sailCol : lin(0xf6f2e8), jib = b.sailCode > 0.f ? b.jibCol : lin(0xf6f2e8);
    const float uf = b.unfurl, ufx = 0.25f + 0.75f * b.unfurl;
    const float trim = 0.32f * (std::sin(b.head * 3.f) > 0.f ? 1.f : -1.f);
    switch (b.kind) {
    case 0: { // a sailboat
        const float L = b.len, B = b.beam;
        add(M_HULL, MAT_HULL, at(0, 0.8f, 0), vec3(L, 1.6f, B), q, b.col, (float)b.stripe);
        add(M_BOX, MAT_RENDER, at(-0.05f * L, 1.15f, 0), vec3(0.3f * L, 0.7f, 0.6f * B), q, white);
        add(M_BOX, MAT_GLASS, at(-0.05f * L, 1.25f, 0), vec3(0.22f * L, 0.2f, 0.62f * B), q, vec3(1.f), 0.f);
        const float mx = 0.08f * L, mh = 1.35f * L;
        add(M_CYL, MAT_METAL, at(mx, 0.8f + mh * 0.5f, 0), vec3(0.13f, mh, 0.13f), q, metal);
        const Q qs = qMul(q, qYaw(trim));
        const vec3 piv = at(mx, 2.f, 0);
        add(M_CYL, MAT_METAL, piv + qRot(qs, vec3(-0.21f * L, 0, 0)), vec3(0.1f, 0.42f * L, 0.1f), qMul(qs, qAxis(vec3(0, 0, 1), PI * 0.5f)), metal);
        add(M_SAIL, MAT_SAIL, piv, vec3(0.42f * L * ufx, (mh - 1.6f) * uf, 1.f), qs, sail, b.sailCode);
        add(M_JIB, MAT_SAIL, at(0.46f * L, 1.2f, 0), vec3(0.9f * L * ufx, (mh - 1.f) * uf, 1.f), qMul(q, qYaw(trim * 0.8f)), jib);
        break;
    }
    case 1: { // a catamaran
        const float L = b.len, B = b.beam;
        for (int s = -1; s <= 1; s += 2) add(M_HULL, MAT_HULL, at(0, 0.75f, s * B * 0.4f), vec3(L, 1.3f, 0.19f * B), q, white, 0.f);
        add(M_BOX, MAT_RENDER, at(-0.08f * L, 1.12f, 0), vec3(0.5f * L, 0.4f, 0.85f * B), q, white);
        add(M_BOX, MAT_RENDER, at(-0.1f * L, 1.75f, 0), vec3(0.3f * L, 0.95f, 0.65f * B), q, white);
        add(M_BOX, MAT_GLASS, at(0.05f * L, 1.85f, 0), vec3(0.04f * L, 0.5f, 0.6f * B), q, vec3(1.f), 0.f);
        add(M_BOX, MAT_PAINT, at(0.27f * L, 1.0f, 0), vec3(0.3f * L, 0.05f, 0.75f * B), q, vec3(0.18f));
        if (b.cruise > 0.f || b.kind == 1) {
            const float mx = 0.06f * L, mh = 1.3f * L;
            add(M_CYL, MAT_METAL, at(mx, 1.2f + mh * 0.5f, 0), vec3(0.15f, mh, 0.15f), q, metal);
            if (b.cruise > 0.f) {
                const Q qs = qMul(q, qYaw(trim * 0.7f));
                add(M_SAIL, MAT_SAIL, at(mx, 2.2f, 0), vec3(0.42f * L * ufx, (mh - 1.8f) * uf, 1.f), qs, sail, b.sailCode);
                add(M_JIB, MAT_SAIL, at(0.45f * L, 1.3f, 0), vec3(0.75f * L * ufx, (mh - 1.4f) * uf, 1.f), qMul(q, qYaw(trim * 0.6f)), jib);
            }
        }
        break;
    }
    case 2: { // a speedboat
        const float L = b.len, B = b.beam;
        add(M_HULL, MAT_HULL, at(0, 0.7f, 0), vec3(L, 1.25f, B), q, b.col, (float)b.stripe);
        add(M_BOX, MAT_GLASS, at(0.08f * L, 1.15f, 0), vec3(0.06f * L, 0.55f, 0.75f * B), qMul(q, qAxis(vec3(0, 0, 1), 0.55f)), vec3(1.f), 0.f);
        add(M_BOX, MAT_RENDER, at(0.0f, 0.98f, 0), vec3(0.14f * L, 0.6f, 0.4f * B), q, white);
        add(M_BOX, MAT_PAINT, at(-0.22f * L, 0.92f, 0), vec3(0.22f * L, 0.42f, 0.75f * B), q, lin(0xe8e0d0));
        break;
    }
    default: { // a kayak and its paddler
        add(M_HULL, MAT_HULL, at(0, 0.15f, 0), vec3(4.f, 0.32f, 0.62f), q, b.col, 0.f);
        add(M_CYL, MAT_PAINT, at(0, 0.45f, 0), vec3(0.36f, 0.6f, 0.3f), q, lin(0xf4f0e6));
        add(M_SPHERE, MAT_PAINT, at(0, 0.88f, 0), vec3(0.24f), q, lin(0x8a5a3c));
        const float sw = std::sin(b.phase * 2.6f) * 0.6f;
        add(M_CYL, MAT_METAL, at(0.2f, 0.62f, 0), vec3(0.04f, 2.3f, 0.04f), qMul(q, qMul(qAxis(vec3(1, 0, 0), PI * 0.5f + sw), qAxis(vec3(0, 1, 0), 0.f))), vec3(0.2f));
        break;
    }
    }
}

void IslandsWorld::updatePlane(float dt) {
    using namespace isl;
    if (!plane_.on) {
        planeWait_ -= dt;
        if (planeWait_ > 0.f || alt_ > 1500.f) return;
        // across the view ahead, from one side to the other, at a few hundred meters
        const float side = rng_.chance(0.5f) ? 1.f : -1.f;
        const float dist = std::clamp(alt_ * 2.f + 500.f, 500.f, 1600.f);
        const vec3 fh = normalize(vec3(fwd_.x, 0, fwd_.z));
        const vec3 rh = normalize(vec3(right_.x, 0, right_.z));
        const vec3 c = eye_ + fh * dist;
        plane_.on = true;
        plane_.p = c - rh * (side * dist * 1.6f); // (beside, outside the view: it flies into it)
        plane_.p.y = std::clamp(alt_ * 0.6f + 60.f, 80.f, 420.f);
        plane_.v = normalize(rh * side + fh * 0.25f) * 46.f;
        plane_.t = 0.f;
        plane_.bank = 0.f;
        return;
    }
    plane_.t += dt;
    // a slow turn and a gentle bank
    const float turn = 0.05f * std::sin(plane_.t * 0.15f);
    const float c = std::cos(turn * dt), s = std::sin(turn * dt);
    plane_.v = vec3(plane_.v.x * c - plane_.v.z * s, 0.f, plane_.v.x * s + plane_.v.z * c);
    plane_.bank = approach(plane_.bank, -turn * 4.f, 0.5f, dt);
    plane_.p = plane_.p + plane_.v * dt;
    const float dx = plane_.p.x - eye_.x, dz = plane_.p.z - eye_.z;
    if (plane_.t > 72.f || dx * dx + dz * dz > 5200.f * 5200.f) {
        plane_.on = false;
        planeWait_ = rng_.range(35.f, 60.f);
    }
}

// A flock of seabirds rises beside the well (the sides alternate), flying along with the camera, drifting outward
// and up, and leaves after a few seconds.
void IslandsWorld::releaseFlock(int n, bool big) {
    Flock f;
    const int side = flockSide_;
    flockSide_ = -flockSide_;
    const float D = std::clamp(vel_ * 1.4f + 26.f, 34.f, 150.f);
    // from the island nearest that band if there is one close, else over the water
    const vec3 band = normalize(fwd_ + right_ * (0.58f * side));
    vec3 c = eye_ + band * D;
    for (const auto& I : archipelago_->islands)
        for (const vec3& bs : I->birdSpots) {
            const vec3 d = bs - eye_;
            const float l = length(d);
            if (l < 40.f || l > D * 1.6f) continue;
            const vec3 dn = d / l;
            if (dot(dn, fwd_) < 0.55f) continue;
            const float sideK = dot(dn, right_) * side;
            if (sideK < 0.36f || sideK > 0.6f) continue;
            c = bs;
            break;
        }
    c.y = std::max(c.y, std::max(3.f, eye_.y - D * 0.35f));
    f.c = c;
    const vec3 rh = normalize(vec3(right_.x, 0, right_.z));
    const vec3 fh = normalize(vec3(fwd_.x, 0, fwd_.z));
    f.v = fh * (vel_ * 0.9f) + rh * (side * (2.5f + 0.02f * vel_)) + vec3(0, 2.f, 0);
    f.life = big ? 13.f : 9.f;
    f.scale = std::max(1.4f, 0.026f * D);
    f.frigate = variant_ != 2 && rng_.chance(0.25f);
    f.follow = true;
    for (int i = 0; i < n; i++) {
        Bird b;
        const float r = std::sqrt(rng_.uniform()) * (6.f + n * 0.5f) * f.scale;
        const float a = rng_.range(0.f, TAU);
        b.off = vec3(std::cos(a) * r, rng_.range(-2.f, 2.f) * f.scale, std::sin(a) * r);
        b.phase = rng_.range(0.f, 100.f);
        b.glide = rng_.uniform();
        b.size = rng_.range(0.85f, 1.15f) * (f.frigate ? 1.8f : 1.2f) * f.scale;
        f.birds.push_back(b);
    }
    flocks_.push_back(f);
}

// A burst of seabirds rising from a point on the sea (a boat's launch), flying with the camera, outward and up.
void IslandsWorld::releaseFlockAt(const vec3& c0, int n) {
    Flock f;
    const vec3 d = c0 - eye_;
    const float D = std::max(30.f, length(d));
    const float side = dot(d, right_) >= 0.f ? 1.f : -1.f;
    f.c = c0 + vec3(0, std::max(4.f, 0.04f * D), 0);
    const vec3 rh = normalize(vec3(right_.x, 0, right_.z));
    const vec3 fh = normalize(vec3(fwd_.x, 0, fwd_.z));
    f.v = fh * (vel_ * 0.9f) + rh * (side * (3.f + 0.02f * vel_)) + vec3(0, 4.f, 0);
    f.life = 8.f;
    f.scale = std::max(1.6f, 0.03f * D);
    f.frigate = false;
    f.follow = true;
    for (int i = 0; i < n; i++) {
        Bird b;
        const float r = std::sqrt(rng_.uniform()) * (5.f + n * 0.4f) * f.scale;
        const float a = rng_.range(0.f, TAU);
        b.off = vec3(std::cos(a) * r, rng_.range(0.f, 3.f) * f.scale, std::sin(a) * r);
        b.phase = rng_.range(0.f, 100.f);
        b.glide = rng_.uniform();
        b.size = rng_.range(0.85f, 1.15f) * 1.3f * f.scale;
        f.birds.push_back(b);
    }
    flocks_.push_back(f);
}

// A point on the sea in the band beside the well (side -1 left, +1 right), about `dist` away (or where the band's
// ray meets the sea, from high up).
vec3 IslandsWorld::seaPointInBand(int side, float dist) const {
    const vec3 dir = normalize(fwd_ + right_ * (0.62f * side) - up_ * 0.12f);
    if (dir.y < -0.03f) {
        const float t = eye_.y / -dir.y;
        if (t < std::max(dist * 3.f, 9000.f)) return vec3(eye_.x + dir.x * t, 0.f, eye_.z + dir.z * t);
    }
    const vec3 dh = normalize(vec3(dir.x, 0.f, dir.z));
    return vec3(eye_.x + dh.x * dist, 0.f, eye_.z + dh.z * dist);
}

// A cleared row launches a sailboat: from the shore nearest the camera in the band beside the well (or from the
// open sea there), its sails unfurling in bands of the row's piece colors, a burst of seabirds; then it joins the
// fleet sailing along the route with the camera. The fleet grows over the song.
void IslandsWorld::launchBoat(const std::vector<int>& types, bool big) {
    const int side = flockSide_;
    flockSide_ = -flockSide_;
    const float dist = std::clamp(vel_ * 2.2f + 70.f, 80.f, 320.f);
    vec3 p = seaPointInBand(side, dist);
    const vec3 band = p;
    // from a beach near that point, out into the water
    float bd = 260.f * spread_;
    vec3 shore = p;
    bool found = false;
    for (const auto& I : archipelago_->islands)
        for (const vec3& sp : I->shore) {
            const float dd = length(vec3(sp.x - p.x, 0, sp.z - p.z));
            if (dd < bd) { bd = dd; shore = sp; found = true; }
        }
    // (far enough out for its whole hull, as drawn, and a margin; it sails out bow first)
    const float size = std::clamp(1.f + alt_ / 160.f, 1.f, 10.f) * (big ? 1.25f : 1.f);
    const float reach = (big ? 17.f : 11.f) * size * 0.65f + 2.f;
    vec3 out = normalize(vec3(fwd_.x, 0, fwd_.z));
    if (found) {
        std::shared_ptr<isl::Island> I = archipelago_->nearestIsland(shore, 50.f);
        out = I ? normalize(vec3(shore.x - I->x, 0, shore.z - I->z)) : normalize(vec3(p.x - eye_.x, 0, p.z - eye_.z));
        p = vec3(shore.x, 0, shore.z);
        for (int k = 0; k < 60 && !seaClear(p.x, p.z, reach, 1.2f); k++) p = p + out * std::max(5.f, 0.25f * reach);
    }
    for (int k = 0; k < 40 && !seaClear(p.x, p.z, reach, 1.2f); k++) {
        const vec3 away = normalize(vec3(p.x - eye_.x, 0, p.z - eye_.z));
        p = p + away * std::max(12.f, 0.4f * reach);
        out = away;
    }
    {
        // (never on the camera's track: out away from it, then open water further out; it sails out away from it)
        vec3 c = p;
        const float keep = 50.f * spread_ + reach;
        const float td = trackDist(p, &c);
        if (td < keep) {
            vec3 away = td > 1.f ? normalize(vec3(p.x - c.x, 0.f, p.z - c.z)) : normalize(vec3(band.x - eye_.x, 0.f, band.z - eye_.z));
            if (td <= 1.f) away = normalize(vec3(-away.z, 0.f, away.x) * (dot(band - eye_, vec3(-fwd_.z, 0.f, fwd_.x)) >= 0.f ? 1.f : -1.f));
            p = c + away * keep;
            out = away;
            for (int k = 0; k < 40 && !seaClear(p.x, p.z, reach, 1.2f); k++) p = p + away * std::max(12.f, 0.4f * reach);
        }
    }
    // the sails: the row's piece types by how many cells each has, up to four bands (base 8 digits, type + 1)
    int count[7] = {};
    for (int t : types) count[std::clamp(t, 0, 6)]++;
    int order[7] = {0, 1, 2, 3, 4, 5, 6};
    std::sort(order, order + 7, [&](int a, int b) { return count[a] != count[b] ? count[a] > count[b] : a < b; });
    float code = 0.f;
    int n = 0;
    for (int i = 0; i < 4 && count[order[i]] > 0; i++, n++) code = code * 8.f + (float)(order[i] + 1);
    if (n == 0) code = 1.f;
    Boat b;
    b.kind = big ? 1 : 0;
    b.len = big ? 17.f : rng_.range(9.5f, 12.f);
    b.beam = big ? b.len * 0.5f : b.len * 0.32f;
    b.cruise = b.speed = big ? 8.f : rng_.range(6.f, 7.5f);
    b.col = rng_.chance(0.75f) ? lin(0xf6f4ee) : lin(0x1c2c4c);
    b.stripe = rng_.irange(0, 2);
    b.sailCode = 1.f + code;
    auto pal = [&](int t) { return lerp(pieceCol(t), vec3(1.f), 0.12f); };
    b.sailCol = pal(order[0]);
    b.jibCol = pal(count[order[1]] > 0 ? order[1] : order[0]);
    b.big = big;
    b.phase = rng_.range(0.f, 50.f);
    // its place in the fleet: along the route, beside it (normalized by the fleet's spread)
    const vec3 fh = normalize(vec3(fwd_.x, 0, fwd_.z)), rh(-fh.z, 0.f, fh.x);
    const vec3 d = p - eye_;
    b.sb = s_ + dot(d, fh);
    float lat = dot(d, rh);
    if (std::fabs(lat) < 60.f * spread_) lat = (lat < 0.f ? -60.f : 60.f) * spread_;
    b.latN = lat / spread_;
    b.launchP = p;
    b.launchT = 0.f;
    b.appear = 0.f;
    b.unfurl = 0.f;
    b.head = b.goal = b.want = std::atan2(out.z, out.x);
    b.p = p;
    b.scale = b.size = size;
    // (no open water found there, a coast all around: it joins the fleet at its place instead, fading in)
    b.place = !seaClear(p.x, p.z, reach, 1.2f);
    // past the cap, the oldest boat sails away (sinks into the haze)
    int live = 0;
    for (const Boat& f : fleet_) live += f.sink <= 0.f;
    if (live >= 48)
        for (Boat& f : fleet_)
            if (f.sink <= 0.f && f.launchT > 12.f) { f.sink = 0.001f; break; }
    fleet_.push_back(b);
    releaseFlockAt(p, big ? 22 : 10);
}

void IslandsWorld::updateFleet(float dt) {
    spread_ = approach(spread_, std::clamp(1.f + alt_ / 420.f, 1.f, 5.f), 0.25f, dt);
    const float scaleT = std::clamp(1.f + alt_ / 160.f, 1.f, 10.f);
    track_.clear();
    {
        const float ahead = std::min(2400.f, 1600.f * spread_), step = std::max(40.f, ahead / 32.f);
        for (float d = -60.f; d <= ahead; d += step) {
            const isl::RoutePt r = archipelago_->route(s_ + d);
            track_.push_back(vec3(r.x, 0.f, r.z));
        }
    }
    for (Boat& b : fleet_) {
        b.phase += dt;
        b.launchT += dt;
        b.unfurl = b.launchT > 50.f ? 1.f : smoothstepf(0.3f, 2.8f, b.launchT);
        b.size = scaleT * (b.big ? 1.25f : 1.f);
        const float cruise = b.cruise * (0.8f + 0.25f * lv_);
        // its place in the fleet sails along the route at its speed; the boat itself follows it (see the helm)
        b.sb += (double)(cruise * dt);
        const double rel = b.sb - s_;
        // recycled ahead (it sails in again from the haze): behind the camera at once, ahead (in view) only once
        // it has faded out
        if (b.launchT > 10.f && rel > 1500.0 * spread_) b.moored = true; // (the field marks a boat fading out)
        // touching land (grown with the altitude near a shore, an island streamed in) or far astray: it fades out
        // (the water under it and its place in the fleet looked at a few times a second)
        b.check -= dt;
        const bool look = b.check <= 0.f || b.place;
        if (look) b.check = 0.2f + 0.1f * std::fmod(b.len * 3.7f, 1.f);
        if (look && !b.moored && b.sink <= 0.f && !b.place && b.appear > 0.f && aground(b)) b.moored = true;
        if (b.moored) {
            // (fading out: it slows to a stop, still steering clear)
            b.age += dt;
            if (b.speed > 0.05f) steer(b, b.want, 0.f, 0.f, dt);
            if (b.age > 1.5f) { b.sb = s_ + rng_.range(750.f, 1150.f) * spread_; b.place = true; b.moored = false; b.age = 0.f; }
        } else if (b.launchT > 10.f && rel < -150.0 * spread_) {
            b.sb = s_ + rng_.range(750.f, 1150.f) * spread_;
            b.place = true;
        }
        const isl::RoutePt rp = archipelago_->route(b.sb);
        const vec3 rr(-std::sin(rp.head), 0.f, std::cos(rp.head)), rf(std::cos(rp.head), 0.f, std::sin(rp.head));
        // its place beside the route; on land, the nearest open water aside (the detour, latOff, held while needed)
        float lat0 = b.latN * spread_;
        // (inside a tight turn, an orbit's loop, never across to the other side of the loop)
        if (lat0 * rp.curv > 0.f) lat0 = std::clamp(lat0, -0.45f / std::max(std::fabs(rp.curv), 1e-5f), 0.45f / std::max(std::fabs(rp.curv), 1e-5f));
        const float reach = 0.65f * b.len * b.size + 2.f;
        auto wet = [&](float lat) { return seaClear(rp.x + rr.x * lat, rp.z + rr.z * lat, reach, 1.4f); };
        if (!look) {
        } else if (!wet(lat0 + b.latOff)) {
            for (int k = 1; k <= 14; k++) {
                const float step = 22.f * k * std::sqrt(spread_);
                const float clear = 50.f * spread_; // (never onto the route: the camera flies there)
                if (std::fabs(lat0 + step) > clear && wet(lat0 + step)) { b.latOff = step; break; }
                if (std::fabs(lat0 - step) > clear && wet(lat0 - step)) { b.latOff = -step; break; }
            }
        } else if (b.latOff != 0.f && wet(lat0)) b.latOff = 0.f;
        const float lat = lat0 + b.latOff;
        const vec3 slot(rp.x + rr.x * lat, 0.f, rp.z + rr.z * lat);
        if (b.place) {
            // (unseen: put at its place, on its course; on land there, its place moves on until it is open water)
            b.appear = 0.f;
            if (!seaClear(slot.x, slot.z, reach, 1.4f)) b.sb += 30.0 * spread_;
            else {
                b.p = slot;
                b.head = b.goal = b.want = rp.head;
                b.turn = 0.f;
                b.speed = cruise;
                b.plan = 0.f;
                b.ahead = 1e9f;
                b.place = false;
            }
        } else if (b.sink <= 0.f && !b.moored) {
            // the helm: out from the shore it was launched from first, then toward a point a little ahead of its place
            // (faster when behind it, slower when ahead), never closer to the camera than it should loom
            const float lead = std::max(40.f * std::sqrt(spread_), cruise * 6.f);
            const isl::RoutePt ra = archipelago_->route(b.sb + lead);
            const vec3 aim(ra.x - std::sin(ra.head) * lat, 0.f, ra.z + std::cos(ra.head) * lat);
            float goal = std::atan2(aim.z - b.p.z, aim.x - b.p.x);
            if (b.launchT < 2.5f) goal = b.goal;
            const float behind = dot(slot - b.p, rf);
            const float v = cruise * std::clamp(1.f + behind / (lead * 1.5f), 0.55f, 1.6f);
            steer(b, goal, v, 45.f * spread_ * (b.big ? 1.4f : 1.f), dt);
            // (far astray from its place, around an island: it fades out and comes back at its place)
            if (b.launchT > 10.f && length(slot - b.p) > 700.f * spread_) b.moored = true;
        }
        if (!b.place) b.appear = std::min(1.f, b.appear + dt / 1.8f);
        float k = b.size * smoothstepf(0.f, 1.f, b.appear);
        if (b.sink > 0.f) {
            b.sink += dt;
            k *= 1.f - smoothstepf(0.f, 2.5f, b.sink);
        }
        if (b.moored) k *= 1.f - smoothstepf(0.f, 1.5f, b.age);
        k *= 1.f - smoothstepf(6500.f, 8500.f, length(vec3(b.p.x - eye_.x, 0.f, b.p.z - eye_.z)));
        b.scale = k;
    }
    fleet_.erase(std::remove_if(fleet_.begin(), fleet_.end(), [](const Boat& b) { return b.sink > 2.5f; }), fleet_.end());
}

// Test hook: REFALL_ISLANDS_POPCHECK=1 reports a boat that pops (its size or place jumps in one frame) while in view.
void IslandsWorld::popCheck(std::vector<Boat>& list, const char* what, float dt) {
    static const bool on = std::getenv("REFALL_ISLANDS_POPCHECK") != nullptr;
    for (Boat& b : list) {
        if (on && b.prevS >= 0.f && dt > 0.f) {
            const vec3 d = b.p - eye_;
            const float dl = length(d);
            const bool inView = dl < 6000.f && dot(d / std::max(dl, 1.f), fwd_) > 0.6f;
            const float jump = length(b.p - b.prevP) - (b.speed + vel_) * dt * 1.5f - 2.f;
            const bool teleported = length(b.p - b.prevP) > 50.f; // (a recycle while invisible: not a pop)
            const bool appears = b.scale - b.prevS > 0.15f * std::max(1.f, b.scale);
            const bool vanishes = !teleported && b.prevS - b.scale > 0.15f * std::max(1.f, b.prevS);
            if (inView && (appears || vanishes || (jump > 0.f && b.scale > 0.05f && b.prevS > 0.05f)))
                std::fprintf(stderr, "[islands] POP %s at %.0f m: scale %.2f -> %.2f, moved %.1f m (appear %.2f sink %.2f)\n", what, dl, b.prevS, b.scale, length(b.p - b.prevP), b.appear, b.sink);
        }
        b.prevS = b.scale;
        b.prevP = b.p;
    }
}

void IslandsWorld::updateBirds(float dt) {
    for (Flock& f : flocks_) {
        f.age += dt;
        // they keep up with the camera, slowly rising and drifting out
        if (f.follow) {
            const vec3 fh = normalize(vec3(fwd_.x, 0, fwd_.z));
            const float along = dot(f.v, fh);
            const vec3 keep = f.v + fh * (vel_ * 0.85f - along);
            f.v = lerp(f.v, keep, 1.f - std::exp(-0.6f * dt));
        }
        f.v.y = approach(f.v.y, 2.5f, 0.3f, dt);
        f.c = f.c + f.v * dt;
    }
    flocks_.erase(std::remove_if(flocks_.begin(), flocks_.end(), [](const Flock& f) { return f.age > f.life; }), flocks_.end());
}

void IslandsWorld::lightLanterns(int n) {
    // along the shore of the nearest island in view (the lights at night)
    std::shared_ptr<isl::Island> best;
    float bd = 1e9f;
    for (const auto& I : archipelago_->islands) {
        if (I->shore.empty()) continue;
        const vec3 d = vec3(I->x, 0, I->z) - eye_;
        const float l = length(d);
        if (l > 3000.f || dot(d / std::max(l, 1.f), fwd_) < 0.2f) continue;
        if (l < bd) { bd = l; best = I; }
    }
    if (!best) return;
    int lit = 0;
    for (const vec3& p : best->shore) {
        bool already = false;
        for (const Lantern& l : lanterns_)
            if (std::fabs(l.p.x - p.x) < 0.5f && std::fabs(l.p.z - p.z) < 0.5f) { already = true; break; }
        if (already) continue;
        lanterns_.push_back({p + vec3(0, 1.4f, 0), -0.25f * lit, rng_.uniform(), best});
        if (++lit >= n) break;
    }
}

void IslandsWorld::glow(const vec3& world, float size, const vec3& col, float soft) {
    const vec3 r = world - eye_;
    const float v[8] = {r.x, r.y - 0.5f * curv_ * (r.x * r.x + r.z * r.z), r.z, size, col.x, col.y, col.z, soft};
    glows_.insert(glows_.end(), v, v + 8);
}

void IslandsWorld::push(const isl::Part& p) { inst_[p.mesh].push_back(p.in); }

// The islands in view (and around where the camera looks: their lights and beams reach into the view): their level
// of detail (requested from the worker), their content.
void IslandsWorld::gatherIslands() {
    draws_.clear();
    for (auto& v : inst_) v.clear();
    shades_.clear();
    // the view frustum's planes (relative to the eye)
    float pl[6][4];
    {
        const mat4& m = vp_;
        auto row = [&](int r, int c) { return m.at(r, c); };
        for (int i = 0; i < 3; i++)
            for (int s = 0; s < 2; s++) {
                float* p = pl[i * 2 + s];
                const float sg = s ? -1.f : 1.f;
                for (int c = 0; c < 4; c++) p[c] = row(3, c) + sg * row(i, c);
                const float l = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
                for (int c = 0; c < 4; c++) p[c] /= std::max(l, 1e-6f);
            }
    }
    const float nearR = std::clamp(alt_ * 1.6f + 140.f, 180.f, 5000.f);
    const vec3 shC = eye_ + vec3(fwd_.x, 0, fwd_.z) * std::clamp(alt_ * 1.2f, 60.f, 2600.f);
    const float objDist = lerpf(4200.f, 3600.f, smoothstepf(900.f, 1500.f, alt_));
    for (const auto& Ip : archipelago_->islands) {
        isl::Island& I = *Ip;
        const float dx = I.x - eye_.x, dz = I.z - eye_.z;
        const float dc = std::sqrt(dx * dx + dz * dz + eye_.y * eye_.y);
        const float dmin = std::max(0.f, dc - I.ext * 1.2f);
        if (dmin > far_) continue;
        // the level of detail: the vertex spacing grows with the distance
        const float spacing = std::max(std::max(2.2f, I.ext / (light_ ? 64.f : 128.f)), dmin * (light_ ? 0.012f : 0.007f));
        const float need = 2.f * I.ext / spacing;
        int want = 0;
        while (want < isl::LOD_COUNT - 1 && (float)(isl::LOD_N[want] - 1) < need) want++;
        if (!I.busy && (I.lod < 0 || want > I.lod || want < I.lod - 1)) archipelago_->requestMesh(Ip, want);
        if (I.lod < 0) continue;
        // in view? (the bound: a sphere around the island, its height)
        const vec3 c(dx, std::max(I.top, 1.f) * 0.5f - eye_.y - 0.5f * curv_ * (dx * dx + dz * dz), dz);
        const float rad = I.ext * 1.42f + I.top;
        bool vis = true;
        for (auto& p : pl)
            if (p[0] * c.x + p[1] * c.y + p[2] * c.z + p[3] < -rad) { vis = false; break; }
        const float sx = I.x - shC.x, sz = I.z - shC.z;
        if (!vis && std::sqrt(sx * sx + sz * sz) > nearR + I.ext * 1.42f) continue;
        draws_.push_back({&I, dc});
        if (dmin < 1500.f)
            for (const isl::Island::Shade& s : I.shades) {
                const vec3 r = s.p - eye_;
                const float a = s.dark * (1.f - smoothstepf(1000.f, 1500.f, length(r)));
                if (a > 0.01f) shades_.insert(shades_.end(), {r.x, r.y, r.z, s.w, s.sx, s.sz, s.len, a});
            }
        if (dmin < objDist) {
            for (const isl::Part& p : I.parts) {
                // (each kind fades out, shrinking, over the last stretch before its cut: no pop; the forest's trees near only,
                // the ground wears their crowns further on)
                const bool tree = p.mesh == isl::M_LUMP;
                const float cut = p.mesh >= isl::M_PALM0 && p.mesh <= isl::M_PALM2 ? (light_ ? 1500.f : 2400.f) : tree ? (light_ ? 420.f : 800.f) : objDist;
                if (dmin > cut) continue;
                float d = dmin;
                if (tree) {
                    const float px = p.in.a[0] - eye_.x, pz = p.in.a[2] - eye_.z;
                    d = std::sqrt(px * px + pz * pz);
                }
                const float k = 1.f - smoothstepf(cut * (tree ? 0.5f : 0.8f), cut, d);
                if (k < 0.01f) continue;
                isl::Part q = p;
                for (int i = 0; i < 3; i++) q.in.b[i] *= k;
                push(q);
            }
        }
    }
    std::sort(draws_.begin(), draws_.end(), [](const Draw& a, const Draw& b) { return a.dist < b.dist; });
}

// =====================================================================================================
// The well
// =====================================================================================================

void IslandsWorld::syncCells(const Game& g) {
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const bool full = g.cell(x, y).type >= 0;
            // (a cell not seen locked, or not the one locked there (the board filled anew): its piece as the game knows it)
            if (full && (ids_[y][x] == 0 || (ids_[y][x] > 0 && ids_[y][x] % 8 != g.cell(x, y).type + 1))) {
                ids_[y][x] = foreignPieceId(g, x, y);
                loc_[y][x] = -1;
            }
            if (!full) ids_[y][x] = 0;
        }
    // (their places in their pieces, from each one's corner)
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (loc_[y][x] >= 0 || !ids_[y][x]) continue;
            int mx = x, my = y;
            for (int b = std::max(0, y - 3); b <= std::min(Game::H - 1, y + 3); b++)
                for (int a = std::max(0, x - 3); a <= std::min(Game::W - 1, x + 3); a++)
                    if (ids_[b][a] == ids_[y][x]) { mx = std::min(mx, a); my = std::min(my, b); }
            loc_[y][x] = -2 - (x - mx + (y - my) * 8 + (std::abs(ids_[y][x] / 8) % 64) * 64);
        }
    for (auto& row : loc_)
        for (int& l : row)
            if (l <= -2) l = -2 - l;
}

void IslandsWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Fill: // (a filled board: each blob one piece)
        lockCount_++;
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) {
                ids_[c.y][c.x] = lockCount_ * 8 + std::clamp(c.type, 0, 6) + 1;
                loc_[c.y][c.x] = -1; // (worked out in syncCells)
            }
        break;
    case GameEvent::Lock: {
        int maxY = -1, minX = 99, minY = 99;
        for (auto& c : ev.cells) {
            maxY = std::max(maxY, c.y);
            minX = std::min(minX, c.x);
            minY = std::min(minY, c.y);
        }
        float x0 = 99.f, x1 = -99.f;
        for (auto& c : ev.cells)
            if (c.y == maxY) { x0 = std::min(x0, (float)c.x); x1 = std::max(x1, (float)c.x); }
        // each cell keeps its piece (its tile runs on into the piece's other cells; the cells of a bigger lock, a
        // filled board, each alone)
        lockCount_++;
        for (size_t i = 0; i < ev.cells.size(); i++) {
            const auto& c = ev.cells[i];
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            ids_[c.y][c.x] = ev.cells.size() <= 4 ? lockCount_ * 8 + std::clamp(c.type, 0, 6) + 1 : -1 - (c.y * Game::W + c.x);
            loc_[c.y][c.x] = ((c.x - minX) & 7) + ((c.y - minY) & 7) * 8 + (lockCount_ % 64) * 64;
        }
        if (maxY >= Game::HIDDEN && hardPending_) {
            // a puff of fine sand pushed out from under the piece
            const vec3 l = layout::cellPos(x0, (float)maxY), r = layout::cellPos(x1, (float)maxY);
            for (int k = 0; k < 8; k++) {
                const bool right = k % 2;
                Grain d;
                d.p = (right ? r + vec3(0.42f, -0.46f, 0.05f) : l + vec3(-0.42f, -0.46f, 0.05f));
                d.v = vec3((right ? 1.f : -1.f) * rng_.range(0.5f, 1.4f), rng_.range(0.1f, 0.6f), 0.f);
                d.t = 0.f;
                d.life = rng_.range(0.4f, 0.65f);
                d.size = rng_.range(0.05f, 0.09f);
                grains_.push_back(d);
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
                clearing_.push_back({c.x, y, std::clamp(c.type, 0, 6), 0.f,
                                     0.018f * std::fabs(c.x - 4.5f) + 0.025f * rowK, gridMask(c.x, y), (float)loc_[y][c.x], dropAt(c.x, y)});
            }
            rowK++;
        }
        int ni[Game::H][Game::W] = {}, nl[Game::H][Game::W] = {};
        int dst = Game::H - 1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (rows[y]) continue;
            std::memcpy(ni[dst], ids_[y], sizeof(ids_[y]));
            std::memcpy(nl[dst], loc_[y], sizeof(loc_[y]));
            dst--;
        }
        std::memcpy(ids_, ni, sizeof(ids_));
        std::memcpy(loc_, nl, sizeof(loc_));
        // the world: a flock of seabirds per clear (bigger with the rows), lanterns along the shore at night
        // a sailboat launched for each cleared row (its sails in the row's colors), a big catamaran for a quad
        if (ev.count >= 4) {
            std::vector<int> all;
            for (auto& c : ev.cells) all.push_back(c.type);
            launchBoat(all, true);
            releaseFlock(24, true);
        } else
            for (int y = 0; y < Game::H; y++) {
                if (!rows[y]) continue;
                std::vector<int> row;
                for (auto& c : ev.cells)
                    if (c.y == y) row.push_back(c.type);
                launchBoat(row, false);
            }
        if (lights_ > 0.25f) lightLanterns(ev.count >= 4 ? 30 : 5 * ev.count);
        break;
    }
    case GameEvent::HardDrop: hardPending_ = true; break;
    case GameEvent::TopOut: overT_ = 0.f; break;
    default: break;
    }
}

void IslandsWorld::quad(const vec3& c, float hw, float hh, const vec3& col, float a, float sx, float sy) {
    const float q[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    for (auto& k : q) {
        const float v[11] = {c.x + k[0] * hw, c.y + k[1] * hh, c.z, col.x, col.y, col.z, a, k[0], k[1], sx, sy};
        flat_.insert(flat_.end(), v, v + 11);
    }
}
// The neighbours of a cell of the same piece, as the tiles' mask (1 left, 2 right, 4 up, 8 down, 16 up left, 32 up
// right, 64 down left, 128 down right; up on screen: the row above).
template <class F> static float neighbourMask(int x, int y, F same) {
    const int d[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    int m = 0;
    for (int k = 0; k < 8; k++)
        if (same(x + d[k][0], y + d[k][1])) m |= 1 << k;
    return (float)m;
}
float IslandsWorld::gridMask(int x, int y) const {
    const int id = ids_[y][x];
    if (id <= 0) return 0.f;
    return neighbourMask(x, y, [&](int a, int b) { return a >= 0 && a < Game::W && b >= 0 && b < Game::H && ids_[b][a] == id; });
}

void IslandsWorld::buildBoard(const Game& g) {
    flat_.clear();
    pieces_.clear();
    if (bare_) return;
    const VariantDef& V = VARIANTS[variant_];
    const vec3 back = lin(V.backing);
    // a plain deep pane, sharp cornered, no rule, dense (the world barely shows through: the pieces read over it, in the
    // calm and under the water); HOLD and NEXT in the same, lighter (the score's column and the bonus gauge without), the
    // lettering pale
    const float soft = 1.6f * layout::BOARD_H / std::max(1.f, layout::boardRect(width_, height_).y1 - layout::boardRect(width_, height_).y0);
    auto pane = [&](float x, float y, float hw, float hh, float a = HUD_PANE_A) { quad(vec3(x, y, BACK_Z), hw, hh, back, a, soft / hw, soft / hh); };
    pane(0.f, 0.f, 5.1f, 10.1f, PANE_A);
    const float x0 = layout::HOLD_CENTER.x, x1 = layout::nextCenter(0).x;
    pane(x0, 7.9f, layout::PANE_HW, 2.1f);
    {
        // NEXT alone (its three pieces, as deep under the last as HOLD under its piece); the score's column and the
        // bonus gauge stand on the sea, no pane
        const float top = 10.f, bottom = layout::nextCenter(2).y - (layout::HOLD_CENTER.y - 5.8f);
        pane(x1, (top + bottom) * 0.5f, layout::PANE_HW, (top - bottom) * 0.5f);
    }
    // (under the water, where the reef is busy: the letters without a pane have a breath of shade behind them, no edge)
    {
        const float k = smoothstepf(0.55f, 0.95f, line_);
        const float top = layout::SCORE_ANCHOR.y + 1.4f, foot = layout::SCORE_FOOT - 0.6f;
        if (k > 0.f) {
            quad(vec3(layout::SCORE_ANCHOR.x, (top + foot) * 0.5f, BACK_Z), layout::PANE_HW * 1.45f, (top - foot) * 0.5f + 0.8f, back, 0.5f * k, 0.9f, 0.4f);
            quad(vec3(layout::GAUGE_CENTER.x, layout::GAUGE_CENTER.y - 0.5f, BACK_Z), layout::PANE_HW * 1.45f, 2.3f, back, 0.42f * k, 0.9f, 0.7f);
        }
    }
    auto dullAt = [&](int y) {
        if (overT_ < 0.f) return 0.f;
        return smoothstepf(0.f, 0.5f, overT_ - 0.05f * (float)(y - Game::HIDDEN));
    };
    // a cell of a piece (kind 0 the shell, 1 the ghost, 2 its shadow on the well), its place in it (see loc_)
    std::vector<float> over;
    auto cell = [&](std::vector<float>& out, const vec3& p, float sc, const vec3& col, float mask, float dull, float alpha, float kind, float loc) {
        const float v[12] = {p.x, p.y, p.z, sc, col.x, col.y, col.z, mask, dull, alpha, kind, loc};
        out.insert(out.end(), v, v + 12);
    };
    // (drop: how far it has changed for the drop's color)
    auto tile = [&](const vec3& c, float sc, int type, float drop, float dull, float alpha, bool shadow, float mask, float loc) {
        if (shadow) cell(pieces_, c + vec3(0.09f, -0.11f, 0.f) * sc, sc, vec3(0.f), mask, 0.f, 0.42f * alpha, 2.f, loc);
        const float turn = dropturn::of(dropBlocks_, type, drop);
        cell(over, c, sc, pieceCol(type, drop), mask, turn < 0.f ? turn : dull, alpha, 0.f, loc);
    };
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            tile(p, 1.f, c.type, dropAt(x, y), dullAt(y), layout::shown(p.y), true, gridMask(x, y), (float)loc_[y][x]);
        }
    // the cleared rows: the tiles shrink and melt away in their own colours, under half a second
    for (ClearCell& cc : clearing_) {
        const float u = saturate((cc.t - cc.delay) / 0.32f);
        cc.drop = thrownAt(cc.drop);
        tile(layout::cellPos((float)cc.x, (float)cc.y), 1.f - 0.35f * u * u, cc.type, cc.drop, 0.f, 1.f - smoothstepf(0.45f, 1.f, u), false, cc.mask, cc.loc);
    }
    // the falling piece and its ghost
    if (g.hasPiece() && !g.over()) {
        const Piece& pc = g.piece();
        int cells[4][2];
        g.pieceCells(pc, cells);
        const float dx = g.pieceVisualX() - pc.x, dy = g.pieceVisualY() - pc.y;
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        int mx = 99, my = 99;
        for (auto& c : cells) { mx = std::min(mx, c[0]); my = std::min(my, c[1]); }
        const int seed = ((lockCount_ + 1) % 64) * 64;
        for (auto& c : cells) {
            if (c[1] < 0) continue;
            tile(layout::cellPos(c[0] + dx, c[1] + dy), 1.f, pc.type, dropLoose(), 0.f, 1.f, true, neighbourMask(c[0], c[1], inPiece), (float)(c[0] - mx + (c[1] - my) * 8 + seed));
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
            const vec3 ink = mixDisplay(pieceCol(pc.type, dropLoose()), vec3(1.f), 0.22f);
            for (auto& c : gc)
                if (c[1] >= 0) cell(pieces_, layout::cellPos((float)c[0], (float)c[1]), 1.f, ink, neighbourMask(c[0], c[1], inG), 0.f, 1.f, 1.f, 0.f);
        }
    }
    // the sand of a hard drop
    for (const Grain& d : grains_) {
        const float u = saturate(d.t / d.life);
        const vec3 p = d.p + d.v * (d.t * (1.f - 0.45f * u)) + vec3(0, -0.6f * d.t * d.t, 0);
        quad(p, d.size, d.size, lin(0xf0e2c4), 0.75f * (1.f - u) * smoothstepf(0.f, 0.06f, d.t), 1.f, 1.f);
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
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        for (int i = 0; i < 4; i++) {
            const auto& c = cells[i];
            const float px = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, py = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            tile(vec3(px, py, 0.f), sc, type, dropLoose(), dim, 1.f, true, neighbourMask(c[0], c[1], inPiece), (float)(c[0] + c[1] * 8 + type * 64));
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.55f : 0.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 0.f);
    }
    pieces_.insert(pieces_.end(), over.begin(), over.end());
}

// =====================================================================================================
// Text and the HUD
// =====================================================================================================

void IslandsWorld::flushShapes() {
    if (shapes_.empty()) return;
    glUseProgram(progShape_);
    ugl::set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, shapes_.size() * sizeof(float), shapes_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(shapes_.size() / 6));
    shapes_.clear();
}

const char* IslandsWorld::hourName() const { return VARIANTS[variant_].hour; }

void IslandsWorld::hudInks(vec3& ink, vec3& halo, vec3& accent) const {
    ink = hex(0xf6f4ee);
    halo = hex(0x0c1c30);
    accent = hex(0x9fe0ee);
}

// The panels (the lettering: hudLine).
void IslandsWorld::drawHud(const Game& g, const std::vector<HudRect>& panels) {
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

// The lettering, by the host (text.hpp): Outfit Medium for the names and labels, Light for the numbers and hints,
// Playfair Display Italic for the song, the notices and the hour after the world's name; a warm white on the navy
// panes, a faint dark halo.
void IslandsWorld::hudLine(const HudText& h, text::Line& out) {
    const float s = height_ / 1080.f;
    vec3 ink, halo, accent;
    hudInks(ink, halo, accent);
    text::Font* med = text::font(FONT_MED);
    text::Font* light = text::font(FONT_LIGHT);
    text::Font* ital = text::font(FONT_ITAL);
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a run: its size and letter spacing in pixels, moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_WORLD:
        put(med, text::upper(h.text), base * 0.68f, base * 0.26f, ink, 0.3f + h.alpha * 1.5f, base * 0.1f);
        // the hour after it (on the left only), its cap line a little above the name's
        if (h.x >= 0 && !h.center) {
            out.add("", med, base * 0.68f, ink, 0.04f / 0.68f); // (a gap of 0.3 base after the name in all)
            text::Span& hr = out.add(std::string("  ") + hourName(), ital, base * 0.86f, accent, 0.f,
                                     saturate(0.3f + h.alpha * 1.5f) * 0.95f);
            hr.dy = -base * 0.04f;
        }
        break;
    case HUD_SECTION: put(med, text::upper(h.text), base * 0.82f, base * 0.26f, accent, 0.25f + h.alpha * 1.7f); break;
    case HUD_TITLE: put(ital, h.text, base * 1.2f, base * 0.01f, ink, h.alpha * 1.3f, -base * 0.16f); break;
    case HUD_INFO: put(light, h.text, base * 0.72f, base * 0.1f, ink, saturate(alpha * 1.2f) * 0.85f); break;
    case HUD_LABEL: put(med, text::upper(h.text), base * 0.66f, base * 0.24f, ink, saturate(alpha * 1.2f) * 0.85f, base * 0.04f); break;
    case HUD_VALUE: put(light, h.text, base * 1.06f, base * 0.04f, ink, alpha); break;
    case HUD_NOTICE: put(ital, h.text, base * 1.f, 0.f, accent, alpha); break;
    case HUD_KEY: put(med, h.text, base * 0.85f, 0.f, ink, alpha); break;
    case HUD_TOAST: put(med, text::upper(h.text), base * 1.1f, base * 0.24f, ink, alpha, -base * 0.1f); break;
    case HUD_TOAST_SUB: put(ital, h.text, base * 1.f, 0.f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(med, h.text, base * 1.05f, base * 0.08f, ink, alpha, -base * 0.08f);
        else put(light, h.text, base * 0.84f, base * 0.04f, h.accent ? accent : ink, alpha);
        break;
    default: put(light, h.text, base * 0.82f, base * 0.03f, h.accent ? accent : ink, alpha); break;
    }
    out.look.halo = halo;
    out.look.haloA = 0.35f;
    out.look.haloW = 0.095f;
    out.look.haloSmooth = true;
    out.alpha = 1.f - smoothstepf(0.4f, 0.9f, bridge_.amount);
}

// =====================================================================================================
// Frame
// =====================================================================================================

void IslandsWorld::setCommon(GLuint p) {
    const VariantDef& V = VARIANTS[variant_];
    set3f(p, "uSunDir", sunDir_);
    set3f(p, "uEye", eye_);
    set1f(p, "uCurv", curv_);
    set1f(p, "uTime", worldTime_);
    set1f(p, "uDip", std::sqrt(2.f * std::max(eye_.y, 0.f) * curv_));
    set1f(p, "uHaze", V.haze);
    float pal[isl::PAL_COUNT * 3];
    for (int i = 0; i < isl::PAL_COUNT; i++) {
        const vec3 c = lin(V.pal[i]);
        pal[i * 3] = c.x; pal[i * 3 + 1] = c.y; pal[i * 3 + 2] = c.z;
    }
    glUniform3fv(ugl::U(p, "uPal"), isl::PAL_COUNT, pal);
    set1i(p, "uNoiseT", 1);
    set1i(p, "uWaveT", 2);
    set1i(p, "uCrownT", 3);
    set1i(p, "uCausT", 4);
    set1i(p, "uCloudT", 5);
}

// The clouds for the hour: all at once while the world is made, else a strip a frame, then shown.
void IslandsWorld::bakeClouds(bool whole) {
    if (whole || cloudRow_ < 0) cloudRow_ = 0;
    const ugl::Target& t = clouds_[1 - cloudOn_];
    const int rows = whole ? t.h : t.h / 64;
    t.bind();
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, cloudRow_, t.w, rows);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(progClouds_);
    set3f(progClouds_, "uSunDir", sunOf(variant_));
    set1f(progClouds_, "uCover", VARIANTS[variant_].cover);
    set1i(progClouds_, "uSteps", light_ ? 56 : 96);
    ugl::drawFullscreen();
    glDisable(GL_SCISSOR_TEST);
    cloudRow_ += rows;
    if (cloudRow_ >= t.h) {
        cloudOn_ = 1 - cloudOn_;
        cloudRow_ = -1;
    }
}

void IslandsWorld::drawTerrain(GLuint prog, bool seabed) {
    glUseProgram(prog);
    setMat(prog, "uVP", vp_);
    set1f(prog, "uCurv", curv_);
    set1f(prog, "uDry", VARIANTS[variant_].world == 2 ? 1.f : 0.f);
    const GLint uOff = ugl::U(prog, "uOff"), uSeed = ugl::U(prog, "uSeed"), uGrid = ugl::U(prog, "uGrid");
    for (const Draw& d : draws_) {
        const isl::Island& I = *d.I;
        if (seabed && I.type == isl::T_ISLET && d.dist > 6000.f) continue;
        const int n = isl::LOD_N[I.lod];
        glUniform3f(uOff, I.x - eye_.x, -eye_.y, I.z - eye_.z);
        glUniform3f(uGrid, I.ext, 2.f * I.ext / (float)(n - 1), (float)n);
        glUniform1f(uSeed, (float)(I.seed % 97u) * 0.37f);
        glBindVertexArray(I.vao);
        glDrawElements(GL_TRIANGLES, idxCount_[I.lod], GL_UNSIGNED_INT, nullptr);
    }
}

// What is out of the view, or under a pixel, left out of the objects; on a light machine the nearest first.
void IslandsWorld::sift() {
    auto row = [&](int i) { return std::sqrt(vp_.at(i, 0) * vp_.at(i, 0) + vp_.at(i, 1) * vp_.at(i, 1) + vp_.at(i, 2) * vp_.at(i, 2)); };
    const float sx = row(0), sy = row(1);
    std::vector<std::pair<float, int>> order;
    std::vector<Inst> kept;
    for (std::vector<Inst>& all : inst_) {
        order.clear();
        for (int i = 0; i < (int)all.size(); i++) {
            const Inst& in = all[i];
            const float r = 1.2f * std::sqrt(in.b[0] * in.b[0] + in.b[1] * in.b[1] + in.b[2] * in.b[2]) + 0.3f;
            vec3 c(in.a[0] - eye_.x, in.a[1] - eye_.y, in.a[2] - eye_.z);
            c.y -= 0.5f * curv_ * (c.x * c.x + c.z * c.z);
            const vec4 q = vp_ * vec4(c.x, c.y, c.z, 1.f);
            if (q.w < -r || std::fabs(q.x) > std::max(q.w, 0.f) + r * (sx + 1.f) || std::fabs(q.y) > std::max(q.w, 0.f) + r * (sy + 1.f)) continue;
            if (q.w > 0.f && r * sy * (float)wH_ < 0.9f * q.w) continue;
            order.push_back({q.w, i});
        }
        if (light_) std::sort(order.begin(), order.end());
        kept.clear();
        for (const auto& [w, i] : order) kept.push_back(all[i]);
        all.swap(kept);
    }
}

void IslandsWorld::drawObjects(GLuint prog) {
    glUseProgram(prog);
    for (int m = 0; m < isl::M_COUNT; m++) {
        if (inst_[m].empty()) continue;
        glBindVertexArray(meshVao_[m]);
        glDrawArraysInstanced(GL_TRIANGLES, 0, meshCount_[m], (GLsizei)inst_[m].size());
    }
}

void IslandsWorld::render(const Frame& f, GLuint fbo) {
    if (sceneRescaled()) resize(width_, height_); // (the scene's buffers at its share of the resolution)
    const Game& game = f.game;
    static const bool gpuTime = std::getenv("REFALL_GPUTIME") != nullptr;
    static GLuint gpuQ = 0;
    if (gpuTime && !gpuQ) glGenQueries(1, &gpuQ);
    if (gpuQ) glBeginQuery(GL_TIME_ELAPSED, gpuQ);
    const auto cpu0 = std::chrono::steady_clock::now();
    const MusicState& music = f.music;
    const float dt = std::min(f.dt, 0.1f);
    bare_ = f.bare;
    if (builtVariant_ != variant_) buildWorld();
    if (!bare_) syncCells(game);
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.4f, slow_);
    time_ += f.paused ? 0.f : dt;
    worldTime_ += wdt;
    const VariantDef& V = VARIANTS[variant_];

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    std::string section;
    for (const HudText& h : f.hud)
        if (h.role == HUD_SECTION) section = h.text;
    // ---- The light: the variant's hour, always the same (bent as it goes into the water).
    sunDir_ = sunOf(variant_);
    sunUnder_ = vec3(sunDir_.x / 1.33f, 0.f, sunDir_.z / 1.33f);
    sunUnder_.y = std::sqrt(1.f - sunUnder_.x * sunUnder_.x - sunUnder_.z * sunUnder_.z);
    lights_ = V.lights;
    if (cloudRow_ >= 0) bakeClouds(false);

    // ---- The flight, the world streaming around it.
    updateDive(music, wdt);
    fly(dt, wdt, section);
    // the setup tilts the view down from the sky onto the sea, the teardown back up (the look only, not the flight)
    {
        const float in = 1.f - smoothstepf(0.f, 0.8f, f.setup), out = smoothstepf(0.05f, 0.95f, f.teardown);
        const float tilt = 0.5f * (in * in + out * out);
        if (tilt > 0.f) {
            fwd_ = normalize(fwd_ * std::cos(tilt) + up_ * std::sin(tilt));
            up_ = cross(right_, fwd_);
        }
    }
    curv_ = lerpf(1.f / 6.4e6f, 1.f / 1.3e5f, smoothstepf(250.f, 2600.f, alt_));
    archipelago_->update(eye_, s_, std::clamp(alt_ * 6.f, 9000.f, 14000.f));
    if (std::fabs(eye_.x) > 50000.f || std::fabs(eye_.z) > 50000.f) {
        // (far from the origin: everything moves back, in whole 4096 m steps)
        const float dx = std::round(eye_.x / 4096.f) * 4096.f, dz = std::round(eye_.z / 4096.f) * 4096.f;
        archipelago_->rebase(dx, dz);
        reef_.rebase(dx, dz);
        for (Hull& h : hulls_) { h.p.x -= dx; h.p.z -= dz; }
        for (Bubble& b : bubbles_) { b.p.x -= dx; b.p.z -= dz; }
        for (std::vector<Boat>* list : {&boats_, &fleet_})
            for (Boat& b : *list) {
                b.p.x -= dx; b.p.z -= dz;
                b.prevP.x -= dx; b.prevP.z -= dz;
                b.launchP.x -= dx; b.launchP.z -= dz;
            }
        for (Flock& fl : flocks_) { fl.c.x -= dx; fl.c.z -= dz; }
        for (Lantern& l : lanterns_) { l.p.x -= dx; l.p.z -= dz; }
        plane_.p.x -= dx;
        plane_.p.z -= dz;
        eye_.x -= dx;
        eye_.z -= dz;
    }
    uploadMeshes();
    updateUnder(wdt);
    if (boats_.empty()) for (int k = 0; k < 18; k++) spawnBoat(true);
    updateBoats(wdt);
    updatePlane(wdt);
    updateBirds(wdt);
    updateFleet(wdt);
    popCheck(boats_, "boat", wdt);
    popCheck(fleet_, "fleet boat", wdt);
    for (Lantern& l : lanterns_) l.t += dt;
    lanterns_.erase(std::remove_if(lanterns_.begin(), lanterns_.end(), [&](const Lantern& l) {
                        const float dx = l.p.x - eye_.x, dz = l.p.z - eye_.z;
                        return dx * dx + dz * dz > 6000.f * 6000.f || lights_ < 0.05f;
                    }),
                    lanterns_.end());
    for (ClearCell& c : clearing_) c.t += dt * clearPace_;
    clearing_.erase(std::remove_if(clearing_.begin(), clearing_.end(), [](const ClearCell& c) { return c.t > c.delay + 0.34f; }), clearing_.end());
    for (Grain& d : grains_) d.t += dt;
    grains_.erase(std::remove_if(grains_.begin(), grains_.end(), [](const Grain& d) { return d.t > d.life; }), grains_.end());
    if (overT_ >= 0.f) {
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }

    // ---- Which side of the surface the picture is on: across it for a moment, over the waterline and under it.
    fov_ = lerpf(lerpf(52.f, 48.f, smoothstepf(200.f, 2000.f, alt_)), 58.f, smoothstepf(6.f, -5.f, eye_.y));
    const float eyeY = eye_.y;
    {
        const float sp = fwd_.y, cp = std::sqrt(std::max(1e-3f, 1.f - sp * sp));
        line_ = 0.5f + 0.5f * (-eyeY / 1.5f - sp) / (cp * std::tan(fov_ * PI / 360.f));
        lineTilt_ = -bank_.x;
    }
    const bool over = line_ < 1.06f, beneath = line_ > -0.06f;
    // (each drawn from its own side, never from the surface itself)
    if (over) eye_.y = std::max(eyeY, 0.25f);

    // ---- The camera's matrices (the eye at the origin).
    // (the near plane well inside the clearance over the ground: high over a summit, it never cuts into the hill)
    near_ = std::clamp(std::min(alt_ * 0.06f, clear_ * 0.4f), 0.25f, 40.f);
    far_ = std::clamp(std::sqrt(2.f * alt_ / curv_) + 12000.f, 16000.f, 60000.f);
    view_ = mat4::lookAt(vec3(0, 0, 0), fwd_, up_);
    proj_ = mat4::perspective(fov_ * PI / 180.f, (float)width_ / height_, near_, far_);
    vp_ = proj_ * view_;
    invVp_ = inverse(vp_);

    if (over) {
        // ---- The geometry of the frame: islands, boats, the seaplane, birds, clouds, glows.
        gatherIslands();
        for (const Boat& b : boats_) {
            if (b.scale > 0.01f) {
                boatParts(b);
            }
        }
        // the fleet (the boats the cleared rows launched)
        for (const Boat& b : fleet_) {
            const float dx = b.p.x - eye_.x, dz = b.p.z - eye_.z;
            if (dx * dx + dz * dz > 9000.f * 9000.f || b.scale < 0.02f) continue;
            boatParts(b);
        }
        if (plane_.on) {
            using namespace isl;
            const float head = std::atan2(plane_.v.z, plane_.v.x);
            const Q q = qMul(qYaw(-head), qAxis(vec3(1, 0, 0), plane_.bank));
            // (it fades in as it arrives and out before it goes)
            const float pdx = plane_.p.x - eye_.x, pdz = plane_.p.z - eye_.z;
            const float kp = smoothstepf(0.f, 1.5f, plane_.t) * (1.f - smoothstepf(70.f, 72.f, plane_.t)) * (1.f - smoothstepf(4200.f, 5200.f, std::sqrt(pdx * pdx + pdz * pdz)));
            auto at = [&](float x, float y, float z) { return plane_.p + qRot(q, vec3(x, y, z) * kp); };
            auto add = [&](int mesh, int mat, const vec3& p, const vec3& s, const Q& qq, const vec3& col, float param = 0.f) {
                inst_[mesh].push_back(isl::inst(mat, p, s * kp, qq, col, param, 0.3f));
            };
            const vec3 white(0.95f), red = lin(0xd8342c);
            add(M_SPHERE, MAT_PAINT, at(0, 0, 0), vec3(9.f, 1.5f, 1.4f), q, white);
            add(M_SPHERE, MAT_GLASS, at(2.2f, 0.45f, 0), vec3(2.4f, 0.9f, 1.15f), q, vec3(1.f), 0.f);
            add(M_BOX, MAT_PAINT, at(0.8f, 0.85f, 0), vec3(1.7f, 0.15f, 13.f), q, white);
            for (int s = -1; s <= 1; s += 2) add(M_BOX, MAT_PAINT, at(0.8f, 0.86f, s * 6.1f), vec3(1.72f, 0.16f, 0.9f), q, red);
            add(M_BOX, MAT_PAINT, at(-4.f, 1.0f, 0), vec3(1.6f, 1.8f, 0.14f), q, red);
            add(M_BOX, MAT_PAINT, at(-4.f, 0.35f, 0), vec3(1.2f, 0.12f, 4.f), q, white);
            for (int s = -1; s <= 1; s += 2) {
                add(M_HULL, MAT_HULL, at(0.4f, -1.9f, s * 1.6f), vec3(6.f, 0.6f, 0.62f), q, white, 0.f);
                add(M_BOX, MAT_METAL, at(1.2f, -1.f, s * 1.1f), vec3(0.1f, 1.5f, 0.1f), qMul(q, qAxis(vec3(1, 0, 0), s * 0.35f)), vec3(0.3f));
                add(M_BOX, MAT_METAL, at(-0.6f, -1.f, s * 1.1f), vec3(0.1f, 1.5f, 0.1f), qMul(q, qAxis(vec3(1, 0, 0), s * 0.35f)), vec3(0.3f));
            }
        }
        for (const Flock& fl : flocks_) {
            const float fade = smoothstepf(0.f, 0.8f, fl.age) * (1.f - smoothstepf(fl.life - 2.f, fl.life, fl.age));
            if (fade < 0.02f) continue;
            const float head = std::atan2(fl.v.z, fl.v.x);
            for (const Bird& b : fl.birds) {
                const float t = fl.age + b.phase;
                const vec3 wob(std::sin(t * 0.7f) * 2.f, std::sin(t * 0.9f + 1.f) * 1.2f, std::cos(t * 0.6f) * 2.f);
                const vec3 p = fl.c + b.off * (1.f + 0.4f * smoothstepf(0.f, 6.f, fl.age)) + wob * fl.scale;
                const float flap = std::sin(t * 0.35f + b.glide * 6.f) > -0.2f ? 1.f : 0.f;
                const Q q = qMul(qYaw(-head), qAxis(vec3(1, 0, 0), 0.25f * std::sin(t * 0.5f)));
                inst_[isl::M_BIRD].push_back(isl::inst(isl::MAT_BIRD, p, vec3(b.size * fade), q, fl.frigate ? vec3(0.07f) : vec3(0.95f), flap, b.phase));
            }
        }
        buildCascades();
        glows_.clear();
        {
            // the lights at night: windows, lamps, the pools, the lighthouses and their beams; the lanterns lit by the clears
            if (lights_ > 0.01f)
                for (const Draw& d : draws_) {
                    if (d.dist > 5000.f) continue;
                    for (isl::Light l : d.I->lights) {
                        if (l.kind == 3) {
                            glow(l.p, 3.f + d.dist * 0.004f, vec3(1.f, 0.85f, 0.6f) * (3.f * lights_), 0.4f);
                            const float a = worldTime_ * 0.9f + d.I->seed;
                            const vec3 dir(std::cos(a), -0.02f, std::sin(a));
                            for (float r = 1.6f; r < 260.f; r *= 1.075f) { // (soft sprites well into one another: one beam, widening as it thins)
                                glow(l.p + dir * r, 0.9f + r * 0.085f, vec3(1.f, 0.9f, 0.7f) * (0.085f * lights_ * (1.f - r / 260.f)), 1.f);
                            }
                        } else if (l.kind == 2) glow(l.p, l.size, vec3(0.2f, 1.f, 0.95f) * (0.5f * lights_), 0.9f);
                        else glow(l.p, l.size * (l.kind == 1 ? 1.4f : 1.f), l.col * (1.2f * lights_), 0.5f);
                    }
                }
            for (const Lantern& l : lanterns_) {
                if (l.t < 0.f) continue;
                const float on = smoothstepf(0.f, 0.6f, l.t) * lights_;
                const float fl = 0.85f + 0.15f * std::sin(worldTime_ * 7.f + l.seed * 40.f);
                glow(l.p, 1.2f, vec3(1.f, 0.62f, 0.3f) * (2.2f * on * fl), 0.45f);
            }
            if (plane_.on) glow(plane_.p + vec3(0, -0.5f, 0), 0.6f, vec3(1.f, 0.2f, 0.15f) * (2.f * std::max(lights_, 0.2f)), 0.2f);
            // the fleet's lanterns at night: at each masthead and over the stern, a field of warm lights on the sea
            if (lights_ > 0.01f)
                for (const Boat& b : fleet_) {
                    if (b.scale < 0.05f) continue;
                    const Q q = qYaw(-b.head);
                    const float fl = 0.9f + 0.1f * std::sin(worldTime_ * 5.f + b.phase * 7.f);
                    const float far = std::max(1.f, length(b.p - eye_) / 400.f);
                    glow(b.p + qRot(q, vec3(0.08f * b.len, 0.9f + 1.3f * b.len, 0.f) * b.scale), 0.9f * b.scale * far, vec3(1.f, 0.7f, 0.4f) * (1.6f * lights_ * fl), 0.4f);
                    glow(b.p + qRot(q, vec3(-0.45f * b.len, 1.6f, 0.f) * b.scale), 1.4f * b.scale * far, vec3(1.f, 0.6f, 0.3f) * (1.8f * lights_ * fl), 0.5f);
                }
        }
        sift();
        // (one of each, nothing of it seen, where there is none: every program drawn from the start, in every state)
        if (shades_.empty()) shades_.assign(8, 0.f);
        if (glows_.empty()) glows_.assign(8, 0.f);
        if (falls_.empty()) falls_.assign(18, 0.f);
        if (foam_.empty()) foam_.push_back({vec3(0.f), 0.f, 0.f, 0.f});
    }
    split_.begin(sceneSplit(), f.time);
    for (int k = 1; k < 6; k++) {
        glActiveTexture(GL_TEXTURE0 + k);
        glBindTexture(GL_TEXTURE_2D, k < 5 ? tex_[k - 1] : clouds_[cloudOn_].tex);
    }
    glActiveTexture(GL_TEXTURE0);
    for (int m = 0; over && m < isl::M_COUNT; m++) {
        glBindBuffer(GL_ARRAY_BUFFER, instVbo_[m]);
        glBufferData(GL_ARRAY_BUFFER, inst_[m].size() * sizeof(Inst), inst_[m].data(), GL_STREAM_DRAW);
    }

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    auto objUniforms = [&](GLuint p) {
        setCommon(p);
        set1f(p, "uWind", 0.4f + 0.6f * lv_ * 0.5f);
        set3f(p, "uWater", lin(0x36d6e0));
        set3f(p, "uWaterGlow", lin(0x20e8f0) * 0.8f);
        set3f(p, "uRoomNight", vec3(1.f, 0.66f, 0.34f) * 1.8f);
        set1f(p, "uLights", lights_);
        {
            float pal[21];
            for (int t = 0; t < 7; t++) {
                const vec3 c = lerp(pieceCol(t), vec3(1.f), 0.12f);
                pal[t * 3] = c.x; pal[t * 3 + 1] = c.y; pal[t * 3 + 2] = c.z;
            }
            glUniform3fv(ugl::U(p, "uSailPal"), 7, pal);
        }
    };

    // (across the surface: only the part of the picture on this side is drawn)
    const bool crossing = over && beneath;
    const int cutY = crossing ? std::clamp((int)((line_ - 0.05f) * wH_), 0, wH_) : 0;
    if (over) {
        if (cutY > 0) {
            glEnable(GL_SCISSOR_TEST);
            glScissor(0, cutY, wW_, wH_ - cutY);
        }
        // ---- The seabed: the terrain under the water, its height and distance (the sea sees the sand through it).
        seabedT_.bind();
        glClearColor(0.f, 0.f, 0.f, 0.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        drawTerrain(progSeabed_, true);
        // ---- The main pass (multisampled): the islands, what stands on them, the sky, the sea, the lights.
        glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
        glViewport(0, 0, wW_, wH_);
        glClearDepth(1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(progObj_);
        objUniforms(progObj_);
        setMat(progObj_, "uVP", vp_);
        drawObjects(progObj_);
        glUseProgram(progTerrain_);
        setCommon(progTerrain_);
        drawTerrain(progTerrain_, false);
        if (!shades_.empty()) {
            // the trees' shadows
            glEnable(GL_BLEND);
            glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ZERO, GL_ONE);
            glDepthMask(GL_FALSE);
            glUseProgram(progShade_);
            setMat(progShade_, "uVP", vp_);
            set3f(progShade_, "uSunDir", sunDir_);
            set1f(progShade_, "uCurv", curv_);
            const vec3 su = lin(V.pal[0]) * sunDir_.y, am = lin(V.pal[1]);
            set3f(progShade_, "uTone", vec3(am.x / (am.x + su.x), am.y / (am.y + su.y), am.z / (am.z + su.z)));
            glBindVertexArray(shadeVao_);
            glBindBuffer(GL_ARRAY_BUFFER, shadeVbo_);
            glBufferData(GL_ARRAY_BUFFER, shades_.size() * sizeof(float), shades_.data(), GL_STREAM_DRAW);
            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)(shades_.size() / 8));
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
        // the sky, where nothing stands before it
        glDepthRange(1.0, 1.0);
        glDepthMask(GL_FALSE);
        glUseProgram(progSky_);
        setCommon(progSky_);
        setMat(progSky_, "uInvVP", invVp_);
        set1f(progSky_, "uStars", V.stars);
        set1f(progSky_, "uDisc", V.disc);
        set1f(progSky_, "uDiscR", V.discR);
        ugl::drawFullscreen();
        glDepthRange(0.0, 1.0);
        glDepthMask(GL_TRUE);
        // the sea
        glUseProgram(progWater_);
        setCommon(progWater_);
        setMat(progWater_, "uInvVP", invVp_);
        setMat(progWater_, "uVP", vp_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, seabedT_.tex);
        set1i(progWater_, "uSeabed", 0);
        ugl::set2f(progWater_, "uInvRes", 1.f / wW_, 1.f / wH_);
        set3f(progWater_, "uSigma", vec3(V.sigma[0], V.sigma[1], V.sigma[2]));
        set1f(progWater_, "uWave", V.wave);
        {
            // the nearest boats' wakes
            std::vector<std::pair<float, const Boat*>> near;
            for (const Boat& b : boats_) {
                const float dx = b.p.x - eye_.x, dz = b.p.z - eye_.z;
                near.push_back({dx * dx + dz * dz, &b});
            }
            for (const Boat& b : fleet_) {
                if (b.scale < 0.3f) continue;
                const float dx = b.p.x - eye_.x, dz = b.p.z - eye_.z;
                near.push_back({(dx * dx + dz * dz) * 0.7f, &b});
            }
            std::sort(near.begin(), near.end(), [](const std::pair<float, const Boat*>& a, const std::pair<float, const Boat*>& b) { return a.first < b.first; });
            float A[24 * 4], B[24 * 4];
            int n = 0;
            for (const auto& pb : near) {
                if (n >= 24) break;
                const Boat& b = *pb.second;
                A[n * 4] = b.p.x; A[n * 4 + 1] = b.p.z; A[n * 4 + 2] = b.head; A[n * 4 + 3] = b.speed;
                B[n * 4] = b.len * b.scale; B[n * 4 + 1] = b.beam * b.scale; B[n * 4 + 2] = (float)b.kind; B[n * 4 + 3] = 0.f;
                n++;
            }
            set1i(progWater_, "uNumBoats", n);
            if (n) {
                glUniform4fv(ugl::U(progWater_, "uBoats"), n, A);
                glUniform4fv(ugl::U(progWater_, "uBoatsB"), n, B);
            }
        }
        ugl::drawFullscreen();
        drawCascades();
        if (!glows_.empty()) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);
            glDepthMask(GL_FALSE);
            glUseProgram(progGlow_);
            setMat(progGlow_, "uVP", vp_);
            set3f(progGlow_, "uRight", right_);
            set3f(progGlow_, "uUp", up_);
            glBindVertexArray(glowVao_);
            glBindBuffer(GL_ARRAY_BUFFER, glowVbo_);
            glBufferData(GL_ARRAY_BUFFER, glows_.size() * sizeof(float), glows_.data(), GL_STREAM_DRAW);
            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)(glows_.size() / 8));
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        if (cutY > 0) glDisable(GL_SCISSOR_TEST);
    }
    if (beneath) drawUnder(crossing);
    eye_.y = eyeY;

    // ---- Resolved, upscaled where the scene is at a share of the resolution; then the well over it, through the layout's
    // camera (its edges smoothed by their own shaders).
    const bool low = wW_ != width_ || wH_ != height_ || sceneSplit() > 1;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, low ? lowT_.fbo : sceneT_.fbo);
    glBlitFramebuffer(0, 0, wW_, wH_, 0, 0, wW_, wH_, low && sceneSplit() > 1 ? GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (low) split_.end({&lowT_}, &vp_, &eye_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    sceneT_.bind();
    if (low) {
        const GLuint up = ugl::fsrScene(split_.tex(lowT_), lowT_.w, lowT_.h, sceneT_.w, sceneT_.h); // (FSR 1 where at a share of the resolution)
        sceneT_.bind();
        ugl::drawTexture(up);
    }
    buildBoard(game);
    if (!bare_) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        glUseProgram(progFlat_);
        setMat(progFlat_, "uVP", bvp_);
        glBindVertexArray(flatVao_);
        glBindBuffer(GL_ARRAY_BUFFER, flatVbo_);
        glBufferData(GL_ARRAY_BUFFER, flat_.size() * sizeof(float), flat_.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(flat_.size() / 11));
        if (!pieces_.empty()) {
            // (their alpha marks them: kept out of the bridge's color)
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(progPiece_);
            dropturn::from(progPiece_, dropBlocks_, [&](int i, float k) { return pieceCol(i, k); });
            setMat(progPiece_, "uVP", bvp_);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, tex_[0]);
            glActiveTexture(GL_TEXTURE0);
            set1i(progPiece_, "uNoiseT", 1);
            glBindVertexArray(pieceVao_);
            glBindBuffer(GL_ARRAY_BUFFER, pieceVbo_);
            glBufferData(GL_ARRAY_BUFFER, pieces_.size() * sizeof(float), pieces_.data(), GL_STREAM_DRAW);
            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)(pieces_.size() / 12));
        }
        glDisable(GL_BLEND);
    }

    // ---- The frame.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progFinal_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progFinal_, "uScene", 0);
    set1f(progFinal_, "uSlow", slow_ * 0.45f);
    set3f(progFinal_, "uSlowTint", vec3(0.90f, 1.f, 1.10f));
    set1f(progFinal_, "uDim", dimT_);
    set1f(progFinal_, "uFade", saturate(f.fade));
    set1f(progFinal_, "uBridge", smoothstepf(0.f, 1.f, saturate(bridge_.amount)));
    set3f(progFinal_, "uBridgeCol", bridge_.color);
    set3f(progFinal_, "uBridgeInk", bridge_.ink);
    ugl::drawFullscreen();

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawHud(game, f.panels);
    glDisable(GL_BLEND);
    if (gpuQ) {
        const double cpuMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - cpu0).count();
        glEndQuery(GL_TIME_ELAPSED);
        GLuint64 ns = 0;
        glGetQueryObjectui64v(gpuQ, GL_QUERY_RESULT, &ns);
        static double acc = 0.0, cpuAcc = 0.0;
        cpuAcc += cpuMs;
        static int n = 0;
        acc += ns * 1e-6;
        if (++n == 120) {
            std::fprintf(stderr, "[islands] gpu %.2f ms/frame, cpu %.2f ms (at %.0f m, %d islands drawn)\n", acc / n, cpuAcc / n, eye_.y, (int)draws_.size());
            cpuAcc = 0.0;
            acc = 0.0;
            n = 0;
        }
    }
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_islands() {
    static const WorldEntry e{
        "ISLANDS", "a drone's flight over an endless tropical archipelago; in the drops the camera dives through the surface and explores the reef under it, then comes back up; the pieces painted shells",
        [] { return std::unique_ptr<World>(new IslandsWorld()); },
        // bright, airy, flowing songs suit the flight best; it fits most songs
        [](const SongLook& l) { return 0.85f + 0.2f * l.brightness + 0.1f * l.airWeight; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }(),
        false,
        FORMER_VARIANTS};
    return e;
}
