// SWISS POSTER: a vintage travel poster in flat design, its landscape travelling by in parallax behind the well.
//
// One world: the landscape of a mid-century travel poster, all flat shapes with crisp edges (no photographic
// shading, a faint print grain), in seven depths. A flat sky gradient with a sun and its pale halos and flat clouds
// in three bands; a far range of peaks, each face lit or in shade, snow above a jagged snow line with rock showing
// through in flat patches, in massifs and gaps (the high massifs carry their glaciers lower); hero peaks (a snow
// horn, or a pale limestone tooth with cliff streaks and grass on its lower slopes); two nearer ranges in receding
// tones (aerial perspective: the farther, the paler, with a mist at their feet in the misty scenes); a lake with
// long glints and the sun's path on the water (everywhere in the lake scenes, in stretches elsewhere: between them
// its shore runs back in perspective and a valley floor of fields takes over); a meadow dotted with flowers and
// darker patches of grass; a foreground hill with big firs. No lettering on the poster.
//
// The camera travels to the right, steadily and forever, every depth at its share of the travel (sky 3 %, far range
// 8 %, then 16, 26, 38, 60 and 100 % for the foreground): a slow drift when calm, a little faster at mid and peak,
// much faster in a drop; the speed follows the eased level and drop light and eases once more, so it never jerks.
// The scenery loops, every depth periodic in x (its noises' lattices wrap at its period: 120 to 140 units for the
// ranges, 384 for the meadow, 576 for the foreground, many screen widths), and it changes as it goes: the meadow is a
// sequence of 16 stretches of 24 units in an order of the song's own (a village opens it), each lifting or sinking
// the ground and blended smoothly into the next: a village of chalets and houses (gable fronts lit, long sides in
// shade, red roof slabs, windows, a church with a clock and a spire) among cypresses and firs with a winding path
// down from it, a hamlet, a pasture with a hut, a forest, a valley with a river winding out of its floor, a valley
// spanned by a stone viaduct with a little train crossing it now and then, a chapel on a hill with a road zigzagging
// up, a pass with its switchbacks and a hut. Everything casts a flat shadow away from the sun. The clouds drift on
// their own, each band at its speed, and loop too; the trees' tips sway in the wind; the sun stands still.
//
// The well stands on a calm paper panel (the poster's own paper, nearly opaque) with two side rules and a baseline;
// the hold and next previews on small paper plates, the bonus gauge (the host's ring) on a paper disc. The pieces are
// flat, crisp color blocks taken from the scene's palette: one clean shape per piece (its cells merge, a narrow
// gutter around it), the falling piece exactly a locked one, the ghost a fine outline.
//
// Staging: calm is a hazier, softer light; mid and peak clear it, a peak warms it a little. The drop look holds only
// while the song plan's DROP section lasts (music.inDrop): the whole scene turns to the golden hour in about two
// seconds (and back over a few seconds after): every color leans toward its golden-hour tone (a peach and rose sky
// over a gold horizon, rosy-violet far ranges, mauve then amber nearer ones, pink-gold snow, warm walls, the windows
// lit, the trees' sunny sides catching an orange rim), the sun sinks low among the ranges and grows, throwing strong
// flat rays across the sky, a rim of light runs along the ridges' sunny faces, the cast shadows stretch long away
// from the sun, a light sweeps across the layers on the drop's start. The travel speeds up (about four times the
// calm drift) and the view pushes in, breathing over four bars (each depth scaled by its parallax share: the
// foreground most), eased in and out with its light; the clouds speed up, the pieces' colors
// deepen, and flocks of birds cross the sky every two bars (a big flock rises from both sides on the downbeat). A
// cleared row closes into a flat bar and slides out of the well sideways in 0.3 s, and a small flock of birds takes
// off from the meadow on one side and flies away outward (more birds for more lines).
// Slow motion stills the scene (the pan, the clouds and the birds slow down) and cools its light.
// Game over slides the stack out row by row from the top. Before a song the poster is laid out depth by depth: each
// range, the meadow, then the foreground slides up into place, back to front, under the sky; after it they sink away
// again, front to back, and the sky goes to dusk.
//
// Cost: one full-screen pass for the landscape (a few dozen elements tested per pixel), the board, plates and birds as
// instanced flat shapes.
//
// Layout contract: a flat orthographic view at the reference camera's scale on the board plane.
#include "universes/swiss/swiss.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "universes/registry.hpp"
#include "universes/swiss/shaders.hpp"

namespace {

// Inter (Bold: the values; Regular: the information, the labels), SIL Open Font License, see OFL-Inter.txt: the
// HUD's own lettering when the host does not unify it (REFALL_HUD=universe).
const unsigned char FONT_BOLD[] = {
#include "universes/swiss/Inter-Bold.ttf.inc"
};
const unsigned char FONT_REG[] = {
#include "universes/swiss/Inter-Regular.ttf.inc"
};

namespace shaders = swiss_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// A poster: its palette, its pieces, its scene.
struct VariantDef {
    const char* name;
    unsigned skyTop, skyBot, haze, cloud, sun;
    unsigned snow, snowSh, rock, rockSh;
    unsigned mid1, mid2, mid3;
    unsigned heroLit, heroSh, heroGrass;
    unsigned lake, lakeLit;
    unsigned meadow, meadowLit, meadowDk, fg, dot;
    unsigned path, wall, wallSh, roof, roofSh, timber, window;
    unsigned tree, treeLit, tree2, tree2Lit;
    unsigned paper, ink, accent;
    unsigned pieces[7];       // I O T S Z J L
    float farBase, snowLine, farHeight, round; // the far range
    int hero;                 // 0 none, 1 snow horn, 2 limestone
    float lakeY, mist;        // lake level (-99: none), mist at the ranges' feet
    int village;              // 0 a hut or two, 1 a village of houses and chalets, 2 a village of chalets
    int hasPath;
    float cloudFlat, cloudCover;
    float meadowY, fgY, midH;
    float sunX, sunY, sunR;   // the sun: x as a share of the half width on the hero's side, height, radius
    int trees;                // 0 cypresses and firs, 1 firs, 2 larches and firs
};

const VariantDef VARIANTS[] = {
    // Blue and white peaks over a green meadow, a village of red roofs, a church tower, cypresses (the reference).
    {"ALPINE VILLAGE",
     0x4f9fdc, 0xd8edf6, 0xbad9ee, 0xf7fbfe, 0xfff7dc,
     0xfafcfd, 0xa9cbe8, 0x3f84c8, 0x28609f,
     0x4a86c0, 0x336fa8, 0x285f8c,
     0xf3ead2, 0xa9b9c6, 0x5aa83c,
     0x3d8cc8, 0xd5ecf6,
     0x5ab43d, 0x86cc4a, 0x3d8c33, 0x47a23a, 0xf6f6e2,
     0xf3e9c8, 0xf6f2e6, 0xbcb6d2, 0xd8262c, 0x9b1c24, 0x5b2e24, 0x3b2c33,
     0x1f5848, 0x2f7a58, 0x2a6b3f, 0x3d8a4a,
     0xf5f2e9, 0x16233a, 0xd8262c,
     {0x2f6fb5, 0xe2a62a, 0xd8262c, 0x4ea83a, 0x1d3d6b, 0x2f8f86, 0x7b4630},
     4.0f, 5.5f, 6.5f, 0.0f, 1, -99.f, 0.15f, 1, 1, 0.0f, 0.42f, -4.4f, -9.0f, 5.0f, 0.62f, 9.8f, 0.85f, 0},
    // Teal and green: misty ridges, a lake, a pale limestone peak, firs, a yellow path, long cloud bands.
    {"GRAND SOM",
     0x3f9a92, 0xf2e7b4, 0xcae3c6, 0xdcefd6, 0xfff3c4,
     0xa8d4c3, 0x8cc2b4, 0x83bcab, 0x6eac9e,
     0x5aa596, 0x428e80, 0x2f7668,
     0xefdda2, 0xb9c197, 0x92c247,
     0x9fd0c2, 0xeef5e0,
     0x9cc43f, 0xc8d659, 0x6ea438, 0x5f9c3a, 0xeedb7e,
     0xe9c04a, 0xf0e8d0, 0xb7b89a, 0xc8552e, 0x8e3a22, 0x5a3a28, 0x3a3a30,
     0x2b6a4a, 0x3f8c58, 0x245c40, 0x357a50,
     0xf4f1df, 0x1d3a36, 0xe0662c,
     {0x2a8f86, 0xe8b53a, 0xe0662c, 0x6aa636, 0x2b5f4a, 0x3a78a8, 0x8a5a3a},
     2.4f, 99.f, 5.0f, 0.8f, 2, -1.6f, 0.55f, 0, 1, 1.0f, 0.62f, -4.2f, -8.9f, 4.6f, -0.62f, 9.0f, 1.1f, 1},
    // An indigo dusk over a lake: rose snow, violet ranges, the sun's path on the water, lit windows.
    {"LAKE AT DUSK",
     0x2c3a72, 0xf4b277, 0xd99a8c, 0xf2a58c, 0xffe2a8,
     0xf6cdbf, 0x9c88b8, 0x705f95, 0x584c82,
     0x5e4f88, 0x483f71, 0x37305b,
     0xf3ead2, 0xa9b9c6, 0x5aa83c,
     0x6d5b8e, 0xf7c48a,
     0x3c5c52, 0x557862, 0x2c4640, 0x263c3a, 0x86a088,
     0xc9a98a, 0xddc8c8, 0x8f7e9e, 0xa83e45, 0x6e2a3a, 0x3e2b36, 0xffcf74,
     0x1e3030, 0x2e4644, 0x1e3030, 0x2e4644,
     0xf6eee4, 0x2a2342, 0xe86a52,
     {0x3d4f96, 0xf0b44a, 0xe86a52, 0x2f8a86, 0x7a4a8a, 0xd987a0, 0x4a4070},
     2.6f, 7.6f, 6.0f, 0.3f, 0, -2.2f, 0.35f, 1, 0, 1.0f, 0.5f, -5.0f, -9.2f, 4.0f, 0.72f, 5.6f, 1.6f, 0},
    // Ochre meadows, orange larches, brown chalets under the first snow.
    {"AUTUMN VALLEY",
     0x7fb9d6, 0xf5e3bf, 0xe4d4bd, 0xfbf3e4, 0xfff1cc,
     0xfbfaf6, 0xbac4dd, 0x8f86a8, 0x6f6b92,
     0x8c819e, 0x72708c, 0x5d6a62,
     0xf3ead2, 0xa9b9c6, 0x5aa83c,
     0x3d8cc8, 0xd5ecf6,
     0xd7a53f, 0xe8c45c, 0xb07a2e, 0xa8692c, 0xf6e2a6,
     0xf3e6c8, 0xf2e7d2, 0xc0aa9a, 0x8a3a26, 0x5c2618, 0x6a3420, 0x3a2620,
     0x2f4f3a, 0x456a4a, 0xd8682a, 0xec8f3a,
     0xf6f0e3, 0x2e2420, 0xc8482a,
     {0x4f6f9a, 0xe6b43a, 0xc4482a, 0x7f8a3a, 0x6a3f2a, 0xe8892a, 0x8a4a6a},
     3.6f, 8.0f, 6.2f, 0.1f, 1, -99.f, 0.2f, 2, 1, 0.3f, 0.36f, -4.5f, -9.0f, 4.6f, 0.5f, 8.6f, 1.0f, 2},
    // Snow everywhere at dawn: white meadows, chalets under snowy roofs, dark firs, a pink horizon.
    {"WINTER MORNING",
     0x86b5df, 0xf1e5e2, 0xd8e2ee, 0xffffff, 0xfff4e2,
     0xffffff, 0xb0c8e4, 0x5f86b4, 0x48709f,
     0xa2bad7, 0x86a2c4, 0x6f8db1,
     0xf3ead2, 0xa9b9c6, 0x5aa83c,
     0x3d8cc8, 0xd5ecf6,
     0xf2f6fb, 0xffffff, 0xc6d6e9, 0xe4edf7, 0xd2dfee,
     0xc3d1e4, 0xf1e4cf, 0xa9a3bd, 0xfafcff, 0xb5c7dd, 0x6b3a2a, 0xffc85a,
     0x24463f, 0x3c6a5c, 0x24463f, 0x3c6a5c,
     0xf3f6f9, 0x1c2b44, 0xd23a3a,
     {0x4f9ad0, 0xe2a63a, 0xd23a3a, 0x2f8a6a, 0x24406e, 0x7a3f6a, 0x5f6f86},
     3.0f, 3.0f, 6.5f, 0.0f, 1, -99.f, 0.25f, 2, 1, 0.2f, 0.25f, -4.5f, -9.0f, 4.6f, -0.55f, 6.8f, 1.1f, 1},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

// The gutter around a piece (board units, each side), the clear's slide (seconds).
constexpr float GAP = 0.055f;
constexpr float WIPE_S = 0.3f;
// Each depth's share of the pan: sky, far range, hero and first range, second, third and lake, meadow, foreground.
constexpr float DEPTH[7] = {0.03f, 0.08f, 0.16f, 0.26f, 0.38f, 0.6f, 1.0f};
// Each depth's loop (its units; the shader's lattices wrap there): the sky's clouds loop band by band.
constexpr float PERIOD[7] = {0.f, 120.f, 130.f, 110.f, 140.f, 384.f, 576.f};
constexpr float P_FG = 576.f;

float ease(float t) {
    t = saturate(t);
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}

vec3 saturateColor(const vec3& c, float k) {
    const float l = ugl::luma(c);
    const vec3 o = vec3(l) + (c - vec3(l)) * (1.f + k);
    return {saturate(o.x), saturate(o.y), saturate(o.z)};
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool SwissUniverse::init(int width, int height) {
    progShape_ = ugl::program(shaders::SHAPE_VS, DropWaves::with(shaders::SHAPE_FS).c_str(), "swiss shapes");
    progLand_ = ugl::program(ugl::FULLSCREEN_VS, shaders::LAND_FS, "swiss landscape");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Shape), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glBindVertexArray(0);
    resize(width, height);
    return progShape_ && progLand_ && glGetError() == GL_NO_ERROR;
}

void SwissUniverse::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    unitPx_ = height_ / (2.f * hh);
    // the landscape at the world's share of the resolution (worldScale), upscaled under the paper and the game
    wH_ = worldLines(height_);
    wW_ = std::max(1, (int)std::lround((float)wH_ * width_ / height_));
    if (wW_ != width_ || wH_ != height_) landT_.create(wW_, wH_);
    else landT_.destroy();
    composeScene();
}

SwissUniverse::~SwissUniverse() {
    for (GLuint p : {progShape_, progLand_}) glDeleteProgram(p);
    glDeleteVertexArrays(1, &shapeVao_);
    for (GLuint b : {quadVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
    if (cullTex_) glDeleteTextures(1, &cullTex_);
    landT_.destroy();
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void SwissUniverse::setSong(const SongLook& t, float seconds) {
    (void)seconds;
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        static const int BRIGHT[3] = {0, 1, 3}, DARK[2] = {2, 4};
        if (t.hasSong && t.minor && t.brightness < 0.45f) v = DARK[(int)(h * 2) % 2];
        else v = BRIGHT[(int)(h * 3) % 3];
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0x5A155ull);
    composeScene();
}

void SwissUniverse::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy;
    (void)impact;
    level = std::clamp(level, 0, 2);
    if (!hasLevel_ || seconds < 0.1f) {
        hasLevel_ = true;
        level_ = level;
        lv_ = lvFrom_ = lvTo_ = (float)level;
        lvT_ = 1.f;
        return;
    }
    level_ = level;
    lvFrom_ = lv_;
    lvTo_ = (float)level;
    lvT_ = 0.f;
    lvDur_ = std::clamp(seconds, 1.f, 5.f);
}

// The drop's downbeat: a big flock rises from both sides (only if this is a real DROP section: see render).
void SwissUniverse::drop(float strength) {
    (void)strength;
    dropHit_ = true;
}

vec2 SwissUniverse::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints SwissUniverse::hints() const {
    const VariantDef& V = VARIANTS[variant_];
    TransitionHints h;
    const vec3 bg = lerp(hex(V.skyTop), hex(V.skyBot), 0.55f);
    h.background = ugl::toLinear(bg);
    h.ink = ugl::toLinear(hex(V.ink));
    h.accent = ugl::toLinear(hex(V.accent));
    h.light = ugl::luma(bg) > 0.4f;
    h.styles = TS_TILES | TS_CURTAIN | TS_REBUILD;
    return h;
}

// =====================================================================================================
// The scene
// =====================================================================================================

// The meadow's stretches, the roads and rivers, the village and the trees, in each depth's own units along its loop
// (sorted far to near: drawn in order). The stretches follow each other in an order of the song's own; each variant
// keeps its palette and season.
void SwissUniverse::composeScene() {
    const VariantDef& V = VARIANTS[variant_];
    Rng r(seed_ ^ 0xA1F5ull ^ ((uint64_t)variant_ << 32));
    std::vector<El> m, fg;
    roads_.clear();
    auto treeKind = [&](bool nearVillage) -> float {
        if (V.trees == 0) return nearVillage && r.chance(0.6f) ? 4.f : 3.f;
        if (V.trees == 2) return r.chance(0.55f) ? 6.f : 3.f;
        return 3.f;
    };
    auto tree = [&](float x, float d0, float d1, float s0, float s1, bool nearVillage) {
        m.push_back({x, r.range(d0, d1), r.range(s0, s1), treeKind(nearVillage)});
    };
    auto houseKind = [&](float pChalet) { return V.village == 2 || r.chance(pChalet) ? 0.f : 1.f; };
    // The order: a village first (the poster opens on it), then a shuffle of the other stretches, no two alike in a
    // row.
    std::vector<int> order = {ST_VILLAGE};
    {
        std::vector<int> bag = {ST_PASTURE, ST_FOREST, ST_VALLEY, ST_VIADUCT, ST_CHAPEL, ST_PASS, ST_HAMLET, ST_VILLAGE,
                                ST_FOREST, ST_PASTURE, ST_HAMLET, ST_VALLEY, ST_CHAPEL, ST_FOREST, ST_PASS};
        for (int tries = 0; tries < 200; tries++) {
            for (int k = (int)bag.size() - 1; k > 0; k--) std::swap(bag[k], bag[r.irange(0, k)]);
            bool ok = bag.front() != ST_VILLAGE && bag.back() != ST_VILLAGE;
            for (size_t k = 1; k < bag.size(); k++) ok = ok && bag[k] != bag[k - 1];
            if (ok) break;
        }
        order.insert(order.end(), bag.begin(), bag.end());
    }
    for (int k = 0; k < STRETCHES; k++) {
        const int st = order[k];
        const float c = ST_ORIGIN + (k + 0.5f) * SPAN; // the stretch's middle, meadow units
        static const float LIFT[] = {0.f, 0.5f, 0.3f, 0.7f, -2.3f, -2.2f, 2.0f, 1.3f};
        lift_[k] = LIFT[st] + r.range(-0.15f, 0.15f);
        switch (st) {
        case ST_VILLAGE:
        case ST_HAMLET: {
            const bool big = st == ST_VILLAGE && V.village > 0;
            if (V.village == 0) { // the pasture's huts
                m.push_back({c + r.range(-1.f, 1.f), 0.5f, 0.8f, 0.f});
                if (r.chance(0.6f)) m.push_back({c + r.range(2.f, 3.f), 0.9f, 0.7f, 0.f});
                for (int i = 0; i < 4; i++) tree(c + (i & 1 ? 1.f : -1.f) * r.range(4.f, 8.f), 0.1f, 1.2f, 0.55f, 0.85f, false);
                break;
            }
            const int nBack = big ? r.irange(4, 5) : 2, nFront = big ? r.irange(3, 4) : r.irange(1, 2);
            float x = c - (big ? 4.2f : 2.4f);
            for (int i = 0; i < nBack; i++) {
                x += r.range(1.2f, 1.8f);
                m.push_back({x, r.range(0.25f, 0.55f), r.range(0.68f, 0.82f), houseKind(0.45f)});
            }
            if (big || r.chance(0.5f)) m.push_back({c + r.range(-1.2f, 0.4f), 0.6f, big ? 0.82f : 0.7f, 2.f});
            x = c - (big ? 3.6f : 2.f);
            for (int i = 0; i < nFront; i++) {
                x += r.range(1.5f, 2.3f);
                m.push_back({x, r.range(1.15f, 1.75f), r.range(0.95f, 1.1f), houseKind(0.5f)});
            }
            const int nt = big ? 4 : 3;
            for (int i = 0; i < nt; i++) tree(c + (i & 1 ? 1.f : -1.f) * r.range(4.4f, 6.4f), 0.4f, 1.6f, 0.8f, 1.f, true);
            if (V.hasPath) roads_.push_back({c, 1.f});
            break;
        }
        case ST_PASTURE:
            m.push_back({c + r.range(-3.f, 3.f), r.range(0.3f, 0.9f), r.range(0.65f, 0.8f), 0.f});
            for (int i = 0; i < 3; i++) tree(c + r.range(-9.f, 9.f), 0.1f, 1.3f, 0.5f, 0.85f, false);
            m.push_back({c + r.range(-8.f, 8.f), r.range(0.6f, 1.5f), r.range(0.6f, 0.8f), 5.f});
            break;
        case ST_FOREST:
            for (int i = 0; i < 16; i++) tree(c + r.range(-11.f, 11.f), 0.02f, 1.8f, 0.5f, 1.f, false);
            break;
        case ST_VALLEY:
            roads_.push_back({c, 3.f});
            for (int i = 0; i < 4; i++) tree(c + (i & 1 ? 1.f : -1.f) * r.range(5.f, 10.f), 0.1f, 1.2f, 0.55f, 0.85f, false);
            if (r.chance(0.6f)) m.push_back({c + (r.chance(0.5f) ? 1.f : -1.f) * r.range(6.f, 9.f), 0.5f, 0.75f, houseKind(0.7f)});
            break;
        case ST_VIADUCT:
            roads_.push_back({c, 3.f});
            m.push_back({c, 0.9f, 1.f, 7.f});
            for (int i = 0; i < 3; i++) tree(c + (i & 1 ? 1.f : -1.f) * r.range(7.f, 10.5f), 0.1f, 1.3f, 0.55f, 0.85f, false);
            break;
        case ST_CHAPEL:
            m.push_back({c, 0.25f, 0.72f, 2.f});
            for (int i = 0; i < 2; i++) tree(c + (i & 1 ? 1.f : -1.f) * r.range(1.6f, 2.4f), 0.3f, 0.6f, 0.75f, 0.9f, true);
            for (int i = 0; i < 2; i++) tree(c + (i & 1 ? 1.f : -1.f) * r.range(7.f, 10.f), 0.2f, 1.2f, 0.55f, 0.85f, false);
            roads_.push_back({c, 2.f});
            break;
        case ST_PASS:
            m.push_back({c + r.range(-0.6f, 0.6f), 0.2f, 0.62f, 0.f});
            for (int i = 0; i < 6; i++) tree(c + (i & 1 ? 1.f : -1.f) * r.range(3.5f, 10.f), 0.05f, 1.5f, 0.5f, 0.9f, false);
            roads_.push_back({c, 2.f});
            break;
        }
    }
    std::sort(m.begin(), m.end(), [](const El& a, const El& b) { return a.depth < b.depth; });
    // the foreground: big trees in clumps along its loop, a dense run now and then, a few bushes
    for (float x = r.range(0.f, 10.f); x < P_FG - 12.f;) {
        const bool run = r.chance(0.15f);
        const int n = run ? r.irange(4, 5) : r.irange(1, 3);
        for (int i = 0; i < n; i++) {
            const float k = r.chance(0.2f) ? 5.f : treeKind(false);
            fg.push_back({x + r.range(-1.8f, 1.8f) * (run ? 2.f : 1.f), r.range(0.3f, 1.4f),
                          k == 5.f ? r.range(0.8f, 1.1f) : r.range(1.1f, 1.6f), k});
        }
        x += r.range(16.f, 34.f);
    }
    std::sort(fg.begin(), fg.end(), [](const El& a, const El& b) { return a.depth < b.depth; });
    els_.clear();
    for (const El& e : m) if (els_.size() < 112) els_.push_back(e);
    elFg_ = (int)els_.size();
    for (const El& e : fg) if (els_.size() < 160) els_.push_back(e);
    if (roads_.size() > 16) roads_.resize(16);
}

// The elements (houses, trees, their shadows) a band of CULL_B columns can see, per layer: a pixel's place in a layer
// depends on its column only, so each band keeps the few whose reach (the element's or its shadow's, the larger, with
// a margin) crosses its stretch of the layer, in their order. The shader goes through those instead of all of them:
// what it paints is the same.
constexpr int CULL_B = 32, CULL_ROWS = 161;
void SwissUniverse::uploadCull(float drop) {
    const int nb = (wW_ + CULL_B - 1) / CULL_B;
    cull_.assign((size_t)2 * nb * CULL_ROWS, 0);
    const float pu0 = (float)height_ / (unitPx_ * wH_); // (board units per pixel of the landscape's target, 1 / uView.z)
    const float shadowY = 1.f + 1.8f * drop;
    for (int layer = 0; layer < 2; layer++) {
        const int li = 5 + layer, i0 = layer ? elFg_ : 0, i1 = layer ? (int)els_.size() : elFg_;
        const float s = 1.f + zoom_ * DEPTH[li], period = PERIOD[li];
        for (int b = 0; b < nb; b++) {
            // the band's stretch of the layer (x only: lay() in the shader)
            const float fx0 = (float)(b * CULL_B), fx1 = (float)std::min(wW_, (b + 1) * CULL_B);
            auto layerX = [&](float fx) { return viewC_.x + (fx - 0.5f * wW_) * pu0 / s + layerOff_[li]; };
            const float x0 = layerX(fx0), x1 = layerX(fx1), c = 0.5f * (x0 + x1), half = 0.5f * std::fabs(x1 - x0);
            unsigned short* col = &cull_[(size_t)(layer * nb + b)];
            int n = 0;
            for (int i = i0; i < i1; i++) {
                const El& e = els_[i];
                const float reach = std::max(e.kind > 6.5f ? 6.5f : 4.f, e.kind > 6.5f ? 0.f : 3.f * (e.kind < 2.5f ? 1.6f : 0.8f) * shadowY) * e.size;
                float dx = std::fmod(c - e.x + 0.5f * period, period);
                if (dx < 0.f) dx += period;
                dx -= 0.5f * period;
                if (std::fabs(dx) > half + reach + 1.f) continue;
                col[(size_t)(1 + n) * 2 * nb] = (unsigned short)i;
                n++;
            }
            col[0] = (unsigned short)n;
        }
    }
    if (!cullTex_) {
        glGenTextures(1, &cullTex_);
        glBindTexture(GL_TEXTURE_2D, cullTex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    glBindTexture(GL_TEXTURE_2D, cullTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16UI, 2 * nb, CULL_ROWS, 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT, cull_.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

void SwissUniverse::drawLandscape() {
    const VariantDef& V = VARIANTS[variant_];
    const float W = viewH_.x;
    const float side = (seed_ >> 7) & 1 ? 1.f : -1.f;
    const GLuint p = progLand_;
    glUseProgram(p);
    set2f(p, "uRes", (float)wW_, (float)wH_);
    glUniform3f(ugl::U(p, "uView"), viewC_.x, viewC_.y, unitPx_ * wH_ / height_);
    set1f(p, "uTime", sceneT_);
    glUniform1fv(ugl::U(p, "uOff"), 7, layerOff_);
    glUniform1fv(ugl::U(p, "uSink"), 7, sink_);
    set1f(p, "uDusk", dusk_);
    glUniform3f(ugl::U(p, "uCloudOff"), cloudOff_[0], cloudOff_[1], cloudOff_[2]);
    set1f(p, "uSeed", (float)(seed_ % 997) * 0.37f);
    const float drop = smoothstepf(0.f, 1.f, dropAmt_);
    // Every color leans toward its golden-hour tone by its own share (the variant keeps a little of itself): a
    // peach and rose sky over a gold horizon, rosy-violet far ranges, mauve then amber nearer, pink-gold snow,
    // warm walls, lit windows, the trees' sunny sides catching an orange rim.
    auto c = [&](const char* n, unsigned v, unsigned gold, float k) { set3f(p, n, lerp(hex(v), hex(gold), k * drop)); };
    c("uSkyTop", V.skyTop, 0xe8876e, 0.85f);
    c("uSkyBot", V.skyBot, 0xffd59a, 0.9f);
    c("uHaze", V.haze, 0xf4b98e, 0.85f); c("uCloudC", V.cloud, 0xffd2a6, 0.85f); c("uSunC", V.sun, 0xfff1b8, 0.9f);
    c("uSnow", V.snow, 0xffdcc2, 0.8f); c("uSnowSh", V.snowSh, 0xc493b4, 0.8f);
    c("uRock", V.rock, 0x9c6f98, 0.75f); c("uRockSh", V.rockSh, 0x76568c, 0.75f);
    c("uMid1", V.mid1, 0xb98095, 0.75f); c("uMid2", V.mid2, 0x9a6a7e, 0.7f); c("uMid3", V.mid3, 0x8f6a4e, 0.65f);
    c("uHeroLit", V.heroLit, 0xffd7a0, 0.8f); c("uHeroSh", V.heroSh, 0xa87590, 0.75f); c("uHeroGrass", V.heroGrass, 0xc9a23e, 0.7f);
    c("uLake", V.lake, 0xb8708a, 0.75f); c("uLakeLit", V.lakeLit, 0xffe09a, 0.9f);
    c("uMeadow", V.meadow, 0xc9a43a, 0.6f); c("uMeadowLit", V.meadowLit, 0xffd36a, 0.75f);
    c("uMeadowDk", V.meadowDk, 0x86662c, 0.6f); c("uFg", V.fg, 0x8a5e2c, 0.6f); c("uDot", V.dot, 0xfff0b0, 0.6f);
    c("uPath", V.path, 0xffe0a0, 0.7f); c("uWall", V.wall, 0xffe4bc, 0.7f); c("uWallSh", V.wallSh, 0x9c7290, 0.7f);
    c("uRoof", V.roof, 0xe5532c, 0.6f); c("uRoofSh", V.roofSh, 0x8a2c34, 0.6f);
    c("uTimber", V.timber, 0x5a2a20, 0.4f); c("uWindow", V.window, 0xffd06a, 1.f);
    c("uTree", V.tree, 0x3a3428, 0.6f); c("uTreeLit", V.treeLit, 0xe39a48, 0.8f);
    c("uTree2", V.tree2, 0xc8602a, 0.5f); c("uTree2Lit", V.tree2Lit, 0xffb050, 0.8f);
    set1f(p, "uGold", drop);
    set1f(p, "uZoom", zoom_);
    glUniform2f(ugl::U(p, "uSweep"), sweepX_, sweepA_);
    set4f(p, "uP0", V.farBase, V.snowLine, V.farHeight, V.round);
    // a lake everywhere in the lake scenes, in stretches elsewhere (at the level of the scenes without one)
    const bool lake = V.lakeY > -50.f;
    set4f(p, "uP1", (float)V.hero, 0.f, lake ? V.lakeY : -2.0f, V.mist);
    set4f(p, "uP2", -side * 16.f, lake ? 1.f : 0.f, V.cloudFlat, V.cloudCover);
    set4f(p, "uP3", V.meadowY, V.fgY, 0.f, V.midH);
    glUniform1fv(ugl::U(p, "uLift"), STRETCHES, lift_);
    set1f(p, "uStOrg", ST_ORIGIN);
    {
        std::vector<float> rd;
        for (const vec2& q : roads_) rd.insert(rd.end(), {q.x, q.y, 0.f, 0.f});
        set1i(p, "uRoadN", (int)roads_.size());
        if (!roads_.empty()) glUniform4fv(ugl::U(p, "uRoad"), (GLsizei)roads_.size(), rd.data());
    }
    // the sun stands still in the sky; at the golden hour it sinks low behind the ranges and grows
    const float sunX = (V.sunR > 0.f ? -side * V.sunX : 0.55f * side) * W;
    glUniform3f(ugl::U(p, "uSun"), sunX, lerpf(V.sunY, 5.6f, drop), lerpf(std::max(V.sunR, 0.8f), 2.3f, drop));
    // long flat shadows away from the sun
    glUniform2f(ugl::U(p, "uShadow"), sunX > 0.f ? -1.f : 1.f, 1.f + 1.8f * drop);
    const float calm = 1.f - saturate(lv_);
    set4f(p, "uGrade", 0.1f * drop + 0.1f * smoothstepf(1.f, 2.f, lv_), 0.1f * calm, smoothstepf(0.f, 1.f, slow_), drop);
    set1f(p, "uWind", 0.5f + 0.4f * saturate(lv_ * 0.5f) + 0.8f * drop);
    std::vector<float> el;
    for (const El& e : els_) el.insert(el.end(), {e.x, e.depth, e.size, e.kind});
    set1i(p, "uElCount", (int)els_.size());
    set1i(p, "uElFg", elFg_);
    if (!els_.empty()) glUniform4fv(ugl::U(p, "uEl"), (GLsizei)els_.size(), el.data());
    uploadCull(drop);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, cullTex_);
    glActiveTexture(GL_TEXTURE0);
    set1i(p, "uCull", 3);
    set1i(p, "uCullB", CULL_B);
    set1i(p, "uCullN", (wW_ + CULL_B - 1) / CULL_B);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Birds
// =====================================================================================================

// A loose V of n birds from (x, y), flying toward dir (-1 left, 1 right), climbing at first.
void SwissUniverse::flock(float x, float y, int n, float dir, float climb) {
    const float speed = rng_.range(1.7f, 2.3f);
    for (int i = 0; i < n && birds_.size() < 96; i++) {
        const int k = (i + 1) / 2, s = (i & 1) ? 1 : -1;
        Bird b;
        b.p = vec2{x - dir * 0.55f * k + rng_.range(-0.2f, 0.2f), y + s * 0.35f * k + rng_.range(-0.2f, 0.2f)};
        b.v = vec2{dir * speed * rng_.range(0.92f, 1.08f), climb * rng_.range(0.8f, 1.2f)};
        b.phase = rng_.range(0.f, TAU);
        b.rate = rng_.range(9.f, 12.f);
        b.size = rng_.range(0.22f, 0.32f);
        b.glide = rng_.range(0.f, TAU);
        b.wob = rng_.range(0.f, TAU);
        birds_.push_back(b);
    }
}

void SwissUniverse::updateBirds(float dt) {
    for (Bird& b : birds_) {
        b.v.y = approach(b.v.y, 0.25f + 0.2f * std::sin(b.wob), 0.35f, dt);
        b.wob += dt * 0.6f;
        b.p = vec2{b.p.x + b.v.x * dt, b.p.y + b.v.y * dt};
        b.phase += b.rate * dt;
        b.glide += dt * 0.9f;
    }
    const float W = viewH_.x + 3.f, Ht = viewH_.y + 3.f;
    birds_.erase(std::remove_if(birds_.begin(), birds_.end(),
                                [&](const Bird& b) { return std::fabs(b.p.x - viewC_.x) > W || b.p.y - viewC_.y > Ht; }),
                 birds_.end());
}

// =====================================================================================================
// Game events
// =====================================================================================================

// Keeps the pieces' ids in step with the board (a new board, or one changed behind our back, gets fresh ids).
void SwissUniverse::syncIds(const Game& g) {
    int wrong = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (ids_[y][x] != 0)) wrong++;
    if (!wrong) return;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if (g.cell(x, y).type < 0) ids_[y][x] = 0;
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

void SwissUniverse::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock: {
        const int id = nextId_++;
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) ids_[c.y][c.x] = id;
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        // each cleared row closes into a flat bar and slides out sideways
        int k = 0;
        for (int y = Game::HIDDEN; y < Game::H; y++) {
            if (!rows[y]) continue;
            Wipe w;
            w.y = layout::cellPos(0.f, (float)y).y;
            for (int x = 0; x < Game::W; x++) { w.type[x] = -1; w.mask[x] = 0; }
            for (auto& c : ev.cells)
                if (c.y == y && c.x >= 0 && c.x < Game::W) w.type[c.x] = std::clamp(c.type, 0, 6);
            w.t = 0.f;
            w.delay = 0.f;
            w.dir = ((y + k) & 1) ? 1.f : -1.f;
            k++;
            wipes_.push_back(w);
        }
        // compact the ids like the game did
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
        // a flock takes off from the meadow on one side and flies away outward
        {
            const float s = rng_.chance(0.5f) ? 1.f : -1.f;
            const float x = viewC_.x + s * rng_.range(12.5f, std::max(13.f, viewH_.x - 2.f));
            const VariantDef& V = VARIANTS[variant_];
            flock(x, V.meadowY - 0.3f, 2 + 2 * std::min(ev.count, 4), s, rng_.range(1.0f, 1.4f));
        }
        break;
    }
    case GameEvent::TopOut:
        overT_ = 0.f;
        // the stack slides out row by row from the top
        for (int y = Game::HIDDEN; y < Game::H; y++) {
            Wipe w;
            bool any = false;
            w.y = layout::cellPos(0.f, (float)y).y;
            for (int x = 0; x < Game::W; x++) w.type[x] = -1;
            for (auto& c : ev.cells)
                if (c.y == y && c.x >= 0 && c.x < Game::W) {
                    w.type[c.x] = std::clamp(c.type, 0, 6);
                    any = true;
                }
            if (!any) continue;
            // the pieces keep their shapes until their row leaves
            for (int x = 0; x < Game::W; x++) {
                const int id = ids_[y][x];
                auto same = [&](int nx, int ny) {
                    return id && nx >= 0 && nx < Game::W && ny >= Game::HIDDEN && ny < Game::H && ids_[ny][nx] == id;
                };
                const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
                int m = 0;
                for (int i = 0; i < 8; i++)
                    if (same(x + dx[i], y + dy[i])) m |= 1 << i;
                w.mask[x] = m;
            }
            w.t = 0.f;
            w.delay = 0.5f + 0.06f * (y - Game::HIDDEN);
            w.dir = (y & 1) ? 1.f : -1.f;
            wipes_.push_back(w);
        }
        break;
    default: break;
    }
}

// =====================================================================================================
// Shapes
// =====================================================================================================

vec2 SwissUniverse::px(float x, float y) const {
    return {(x - viewC_.x) * unitPx_ + width_ * 0.5f, height_ * 0.5f - (y - viewC_.y) * unitPx_};
}

void SwissUniverse::rectPx(float x0, float y0, float x1, float y1, const vec3& c, float a) {
    const float clip[4] = {-1e5f, -1e5f, 1e5f, 1e5f};
    rectPxClip(x0, y0, x1, y1, c, a, clip);
}

void SwissUniverse::rectPxClip(float x0, float y0, float x1, float y1, const vec3& c, float a, const float clip[4]) {
    if (a <= 0.002f || x1 <= x0 || y1 <= y0) return;
    Shape s{{x0, y0, x1, y1}, {c.x, c.y, c.z, a}, {block_ ? 4.f : 0.f, ink_.x, ink_.y, ink_.z}, {clip[0], clip[1], clip[2], clip[3]}};
    shapes_.push_back(s);
}

void SwissUniverse::rectB(float x0, float y0, float x1, float y1, const vec3& c, float a) {
    const vec2 p0 = px(std::min(x0, x1), std::max(y0, y1)), p1 = px(std::max(x0, x1), std::min(y0, y1));
    rectPx(p0.x, p0.y, p1.x, p1.y, c, a);
}

void SwissUniverse::plateB(float x0, float y0, float x1, float y1, float radius, const vec3& c, float a) {
    if (a <= 0.002f) return;
    const vec2 p0 = px(std::min(x0, x1), std::max(y0, y1)), p1 = px(std::max(x0, x1), std::min(y0, y1));
    Shape s{{p0.x, p0.y, p1.x, p1.y}, {c.x, c.y, c.z, a}, {1, radius * unitPx_, 0, 0}, {-1e5f, -1e5f, 1e5f, 1e5f}};
    shapes_.push_back(s);
}

void SwissUniverse::discB(float cx, float cy, float r, const vec3& c, float a) {
    if (r <= 0.01f || a <= 0.002f) return;
    const vec2 p = px(cx, cy);
    const float rp = r * unitPx_;
    Shape s{{p.x - rp, p.y - rp, p.x + rp, p.y + rp}, {c.x, c.y, c.z, a}, {2, rp, 0, 0}, {-1e5f, -1e5f, 1e5f, 1e5f}};
    shapes_.push_back(s);
}

void SwissUniverse::birdB(float cx, float cy, float halfW, float beat, const vec3& c, float a) {
    const vec2 p = px(cx, cy);
    const float h = halfW * unitPx_;
    Shape s{{p.x - h, p.y - h, p.x + h, p.y + h}, {c.x, c.y, c.z, a}, {3, beat, 0, 0}, {-1e5f, -1e5f, 1e5f, 1e5f}};
    shapes_.push_back(s);
}

void SwissUniverse::flushShapes() {
    if (shapes_.empty()) return;
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    set2f(progShape_, "uBoard", height_ * 0.5f + viewC_.y * unitPx_, unitPx_);
    waves_.send(progShape_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, shapes_.size() * sizeof(Shape), shapes_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)shapes_.size());
    shapes_.clear();
}

// =====================================================================================================
// The board
// =====================================================================================================

// The seven types: the scene's own colors (roofs, sky, meadow, path...), deeper in a drop.
vec3 SwissUniverse::pieceColor(int type) const {
    const vec3 c = hex(VARIANTS[variant_].pieces[std::clamp(type, 0, 6)]);
    return saturateColor(c, 0.25f * smoothstepf(0.f, 1.f, dropAmt_));
}

vec3 SwissUniverse::waveInk(const vec3& c) {
    const auto lin = [](float x) { return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f); };
    const auto enc = [](float x) { return saturate(x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow(std::max(x, 0.f), 1.f / 2.4f) - 0.055f); };
    const float r = lin(c.x), g = lin(c.y), b = lin(c.z);
    // (OKLab: a lightness as the eye has it, the hue kept)
    float l = std::cbrt(0.41222147f * r + 0.53633254f * g + 0.05144599f * b), m = std::cbrt(0.21190350f * r + 0.68069955f * g + 0.10739696f * b),
          s = std::cbrt(0.08830246f * r + 0.28171884f * g + 0.62997870f * b);
    float L = 0.21045426f * l + 0.79361779f * m - 0.00407205f * s, A = 1.97799850f * l - 2.42859221f * m + 0.45059371f * s,
          B = 0.02590404f * l + 0.78277177f * m - 0.80867577f * s;
    const bool deeper = L > 0.53f;
    const float full = deeper ? 1.05f : 1.4f, blue = smoothstepf(0.04f, 0.12f, -B);
    // a yellow deepens into orange, not into a brown; a blue and a navy each keep clear of the other
    const float yellow = smoothstepf(0.66f, 0.73f, L) * smoothstepf(0.06f, 0.1f, B) * smoothstepf(-0.09f, -0.04f, A);
    const float warm = smoothstepf(0.04f, 0.1f, B) * smoothstepf(0.f, 0.08f, A); // (an orange, a coral stay so: no dark red)
    L += deeper ? lerpf(lerpf(-0.22f, -0.15f, std::max(blue, warm)), -0.14f, yellow) : 0.14f;
    A *= full;
    B *= full;
    const float turn = 0.52f * yellow, cs = std::cos(turn), sn = std::sin(turn), a = A * cs + B * sn;
    B = B * cs - A * sn;
    A = a;
    l = L + 0.39633778f * A + 0.21580376f * B, m = L - 0.10556135f * A - 0.06385417f * B, s = L - 0.08948418f * A - 1.29148555f * B;
    l = l * l * l, m = m * m * m, s = s * s * s;
    return {enc(4.07674166f * l - 3.30771159f * m + 0.23096993f * s), enc(-1.26843800f * l + 2.60975740f * m - 0.34131940f * s),
            enc(-0.00419609f * l - 0.70341861f * m + 1.70761470f * s)};
}

// One cell of a piece: a flat square, inset by the gutter on the sides it does not share with its piece, its corner
// cut where two shared sides meet around a missing diagonal (so the piece's outline stays clean). Edges snapped to
// pixels so the cells of a piece meet without a seam. mask bits: 1 left, 2 right, 4 below, 8 above, 16 below-left,
// 32 below-right, 64 above-left, 128 above-right.
// (in a drop, the ink of the waves passing over it: its own color, deeper; a dark one, whose deeper tone
// would not show, richer and clearer: never near the paper's)
void SwissUniverse::drawCell(float x, float y, float half, int m, const vec3& c, float a, bool snap) {
    struct Block { // (its rectangles are a block's until it is drawn)
        bool& on;
        ~Block() { on = false; }
    } block{block_};
    block_ = true;
    ink_ = waveInk(c);
    const float g = GAP * half * 2.f;
    const float x0 = x - half + ((m & 1) ? 0.f : g), x1 = x + half - ((m & 2) ? 0.f : g);
    const float yb = y - half + ((m & 4) ? 0.f : g), yt = y + half - ((m & 8) ? 0.f : g);
    vec2 p0 = px(x0, yt), p1 = px(x1, yb);
    vec2 gi = px(x0 + g, yt - g), go = px(x1 - g, yb + g);
    if (snap) {
        p0 = vec2{std::round(p0.x), std::round(p0.y)};
        p1 = vec2{std::round(p1.x), std::round(p1.y)};
        gi = vec2{std::round(gi.x), std::round(gi.y)};
        go = vec2{std::round(go.x), std::round(go.y)};
    }
    const bool cutBL = (m & 1) && (m & 4) && !(m & 16), cutBR = (m & 2) && (m & 4) && !(m & 32);
    const bool cutTL = (m & 1) && (m & 8) && !(m & 64), cutTR = (m & 2) && (m & 8) && !(m & 128);
    if (!cutBL && !cutBR && !cutTL && !cutTR) { rectPx(p0.x, p0.y, p1.x, p1.y, c, a); return; }
    // three slabs: top (y p0..gi), middle, bottom (go..p1)
    rectPx(cutTL ? gi.x : p0.x, p0.y, cutTR ? go.x : p1.x, gi.y, c, a);
    rectPx(p0.x, gi.y, p1.x, go.y, c, a);
    rectPx(cutBL ? gi.x : p0.x, go.y, cutBR ? go.x : p1.x, p1.y, c, a);
}

void SwissUniverse::drawBoard(const Game& g) {
    const VariantDef& V = VARIANTS[variant_];
    const float br = saturate(bridge_.amount);
    const vec3 bInk = ugl::toSrgb(bridge_.ink);
    const vec3 ink = hex(V.ink), paper = hex(V.paper);
    auto tone = [&](const vec3& c) { return lerp(c, bInk, smoothstepf(0.f, 1.f, br)); };
    auto mask8 = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };
    const float plate = 0.965f * (1.f - smoothstepf(0.f, 1.f, br));

    // the paper: the well's panel, the previews' plates, a disc under the gauge
    rectB(-5.45f, -10.45f, 5.45f, 10.f, paper, plate);
    plateB(layout::HOLD_CENTER.x - 1.9f, layout::HOLD_CENTER.y - 1.45f, layout::HOLD_CENTER.x + 1.9f,
           layout::HOLD_LABEL.y + 0.75f, 0.3f, paper, plate);
    plateB(layout::nextCenter(0).x - 1.9f, layout::nextCenter(2).y - 1.25f, layout::nextCenter(0).x + 1.9f,
           layout::NEXT_LABEL.y + 0.75f, 0.3f, paper, plate);
    discB(layout::GAUGE_CENTER.x, layout::GAUGE_CENTER.y, layout::GAUGE_R + 0.45f, paper, plate);

    // the well's frame: two rules at its sides, the baseline under it
    {
        const float th = std::max(1.f, height_ / 1080.f * 1.5f);
        const vec3 c = tone(ink);
        const vec2 a = px(-5.f, 10.f), b = px(5.f, -10.f);
        const float al = 0.55f * (1.f - 0.6f * br);
        rectPx(std::round(a.x) - 2.f * th, a.y, std::round(a.x) - th, b.y + th, c, al);
        rectPx(std::round(b.x) + th, a.y, std::round(b.x) + 2.f * th, b.y + th, c, al);
        rectPx(std::round(a.x) - 2.f * th, std::round(b.y) + th, std::round(b.x) + 2.f * th, std::round(b.y) + 2.f * th, c, al);
    }

    // the ghost: the piece's outline, a fine rule along the edge of the piece's flat shape (inset by the gutter like
    // a locked piece), one closed line: a side runs to the inset corner where the piece turns outward, straight on
    // into its neighbor's side where the piece continues, and across its neighbor's rule where the piece turns
    // inward (a concave corner), so every corner closes.
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            auto in = [&](int x, int y) {
                for (auto& c : gc)
                    if (c[0] == x && c[1] == y) return true;
                return false;
            };
            const float th = std::max(1.f, std::round(height_ / 1080.f * 2.f));
            const vec3 c = tone(lerp(paper, ink, 0.45f));
            auto X = [&](float bx) { return std::round(px(bx, 0.f).x); };
            auto Y = [&](float by) { return std::round(px(0.f, by).y); };
            const float gg = GAP;
            for (auto& cc : gc) {
                if (cc[1] < Game::HIDDEN) continue;
                const vec3 w = layout::cellPos((float)cc[0], (float)cc[1]);
                auto has = [&](int dx, int dy) { return in(cc[0] + dx, cc[1] + dy); };
                const float xl = w.x - 0.5f, xr = w.x + 0.5f, yb = w.y - 0.5f, yt = w.y + 0.5f;
                const float L = X(xl + gg), R = X(xr - gg), T = Y(yt - gg), B = Y(yb + gg);
                auto topEnd = [&](int ox) { return !has(0, -1) ? T : has(ox, -1) ? Y(yt + gg) - th : Y(yt); };
                auto botEnd = [&](int ox) { return !has(0, 1) ? B : has(ox, 1) ? Y(yb - gg) + th : Y(yb); };
                auto leftEnd = [&](int oy) { return !has(-1, 0) ? L : has(-1, oy) ? X(xl - gg) - th : X(xl); };
                auto rightEnd = [&](int oy) { return !has(1, 0) ? R : has(1, oy) ? X(xr + gg) + th : X(xr); };
                if (!has(-1, 0)) rectPx(L, topEnd(-1), L + th, botEnd(-1), c, 1.f);
                if (!has(1, 0)) rectPx(R - th, topEnd(1), R, botEnd(1), c, 1.f);
                if (!has(0, -1)) rectPx(leftEnd(-1), T, rightEnd(-1), T + th, c, 1.f);
                if (!has(0, 1)) rectPx(leftEnd(1), B - th, rightEnd(1), B, c, 1.f);
            }
        }
    }

    // locked pieces
    for (int y = Game::HIDDEN; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            auto same = [&](int nx, int ny) {
                if (nx < 0 || nx >= Game::W || ny < Game::HIDDEN || ny >= Game::H) return false;
                if (std::fabs(g.rowOffset(ny) - off) > 0.02f) return false;
                if (ids_[y][x] && ids_[ny][nx]) return ids_[ny][nx] == ids_[y][x];
                return false;
            };
            const vec3 p = layout::cellPos((float)x, y - off);
            drawCell(p.x, p.y, 0.5f, mask8(x, y, same), tone(pieceColor(c.type)), 1.f);
        }

    // cleared rows: a flat bar sliding out sideways, clipped at the well's edges
    {
        const vec2 a = px(-5.f, 10.f), b = px(5.f, -10.f);
        const float clip[4] = {std::round(a.x), -1e5f, std::round(b.x), 1e5f};
        for (const Wipe& w : wipes_) {
            if (w.t < w.delay) {
                for (int x = 0; x < Game::W; x++) {
                    if (w.type[x] < 0) continue;
                    const vec3 p = layout::cellPos((float)x, 0.f);
                    drawCell(p.x, w.y, 0.5f, w.mask[x], tone(pieceColor(w.type[x])), 1.f);
                }
                continue;
            }
            const float k = saturate((w.t - w.delay) / WIPE_S);
            const float dx = w.dir * (k * k) * 10.5f;
            for (int x = 0; x < Game::W; x++) {
                if (w.type[x] < 0) continue;
                const vec3 p = layout::cellPos((float)x, 0.f);
                block_ = true;
                ink_ = waveInk(tone(pieceColor(w.type[x])));
                vec2 p0 = px(p.x - 0.5f + dx, w.y + 0.5f - GAP), p1 = px(p.x + 0.5f + dx, w.y - 0.5f + GAP);
                rectPxClip(std::round(p0.x), std::round(p0.y), std::round(p1.x), std::round(p1.y),
                           tone(pieceColor(w.type[x])), 1.f, clip);
                block_ = false;
            }
        }
    }

    // the falling piece: exactly a locked piece
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        auto in = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (auto& c : cells) { // (whole above the well too: it spawns there)
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            drawCell(w.x, w.y, 0.5f, mask8(c[0], c[1], in), tone(pieceColor(p.type)), 1.f);
        }
    }

    // previews: small flat pieces on their plates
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
        auto in = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        for (auto& c : cells) {
            const float x = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, y = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            drawCell(x, y, 0.5f * sc, mask8(c[0], c[1], in), tone(pieceColor(type)), alpha);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
    flushShapes();
}

// =====================================================================================================
// The HUD (lettered by the host)
// =====================================================================================================

// The unified HUD's inks: the poster's paper over the dark parts of the scene, its ink over the light ones, the
// roofs' red (or the scene's accent).
HudInk SwissUniverse::hudInk(const HudText& h) {
    (void)h;
    const VariantDef& V = VARIANTS[variant_];
    HudInk k;
    k.pale = hex(V.paper);
    k.deep = hex(V.ink);
    k.accent = hex(V.accent);
    return k;
}

// The HUD's own lettering (REFALL_HUD=universe): Inter, labels small and spaced in capitals, values bold and set tight,
// in the poster's ink and accent.
void SwissUniverse::hudLine(const HudText& h, text::Line& out) {
    const VariantDef& V = VARIANTS[variant_];
    text::Font* bold = text::font(FONT_BOLD);
    text::Font* reg = text::font(FONT_REG);
    constexpr float CAP = 0.601f; // Inter's cap height (em)
    const float s = height_ / 1080.f, base = h.scale * 12.f;
    const vec3 ink = hex(V.ink), accent = hex(V.accent);
    const float vis = 1.f - smoothstepf(0.3f, 0.8f, bridge_.amount);
    const float alpha = saturate(h.alpha) * vis;
    auto put = [&](text::Font* f, const std::string& t, float cap, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, cap / CAP, c, track * CAP, saturate(a));
        out.dy = dy;
        out.look.halo = hex(V.paper);
        out.look.haloA = 0.6f;
        out.look.haloW = 0.18f;
    };
    switch (h.role) {
    case HUD_UNIVERSE: put(reg, text::upper(h.text), base * 0.5f, 0.08f, ink, saturate(0.35f + h.alpha * 1.4f) * vis, base * 0.1f); break;
    case HUD_SECTION: put(bold, text::upper(h.text), base * 0.55f, 0.06f, accent, saturate(0.4f + h.alpha * 1.5f) * vis, base * 0.05f); break;
    case HUD_TITLE: put(bold, h.text, base * 0.62f, -0.01f, ink, saturate(h.alpha * 1.6f) * vis, base * 0.02f); break;
    case HUD_INFO: put(reg, h.text, base * 0.48f, 0.06f, ink, saturate(alpha * 1.3f) * 0.8f, base * 0.1f); break;
    case HUD_LABEL: put(reg, text::upper(h.text), base * 0.42f, 0.14f, ink, saturate(alpha * 1.3f) * 0.75f, base * 0.12f); break;
    case HUD_VALUE: put(bold, h.text, base * 0.62f, -0.01f, ink, alpha, base * 0.02f); break;
    case HUD_NOTICE: put(bold, h.text, base * 0.55f, 0.02f, accent, alpha); break;
    case HUD_KEY: put(bold, h.text, base * 0.55f, 0.f, ink, alpha); break;
    case HUD_TOAST: put(bold, text::lower(h.text), base * 0.72f, -0.02f, ink, alpha, -base * 0.05f); break;
    case HUD_TOAST_SUB: put(reg, h.text, base * 0.5f, 0.04f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(bold, h.text, base * 0.62f, -0.01f, ink, alpha);
        else put(reg, h.text, base * 0.5f, 0.03f, h.accent ? accent : ink, alpha);
        break;
    default: put(reg, h.text, base * 0.5f, 0.02f, h.accent ? accent : ink, alpha); break;
    }
}

// =====================================================================================================
// Frame
// =====================================================================================================

void SwissUniverse::render(const Frame& f, GLuint fbo) {
    if (worldRescaled()) resize(width_, height_); // (the world's buffers at its share of the resolution)
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    const VariantDef& V = VARIANTS[variant_];
    bare_ = f.bare;
    waves_ = music.waves;
    if (!bare_) syncIds(game); // the world alone: the pieces' ids kept for the whole frame
    // the setup lays the depths out back to front (each slides up into place), the teardown sinks them front to back;
    // the farther a depth, the less it sinks: the far range only settles a little, so the poster never shows an
    // empty sky down to its foot (the nearer depths sink farther, the range behind always covering what they leave)
    static const float SINK[7] = {0.f, 4.f, 7.f, 10.f, 13.f, 16.f, 16.f};
    for (int i = 1; i < 7; i++) {
        const float in = 1.f - smoothstepf(0.04f + 0.08f * (i - 1), 0.36f + 0.08f * (i - 1), f.setup);
        const float out = smoothstepf(0.06f * (6 - i), 0.3f + 0.06f * (6 - i), f.teardown);
        sink_[i] = SINK[i] * (in * in + out * out);
    }
    dusk_ = smoothstepf(0.3f, 1.f, f.teardown);
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.5f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !bare_) {
        if (!game.over()) {
            overT_ = -1.f;
            wipes_.erase(std::remove_if(wipes_.begin(), wipes_.end(), [](const Wipe& w) { return w.delay > 0.f; }), wipes_.end());
        } else overT_ += dt;
    }
    time_ += dt;
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    // the scene's own clock: still when paused, slowed in slow motion
    const float sdt = f.paused ? 0.f : dt * (1.f - 0.8f * smoothstepf(0.f, 1.f, slow_));
    sceneT_ += sdt;

    // ---- The drop's look, only while the song plan's DROP section lasts.
    const bool inDrop = music.hasSong && music.inDrop;
    dropAmt_ = approach(dropAmt_, inDrop ? 1.f : 0.f, inDrop ? 1.9f : 0.45f, dt);
    const float W = viewH_.x;
    if (dropHit_) {
        dropHit_ = false;
        if (inDrop || dropAmt_ > 0.05f) {
            for (float s : {-1.f, 1.f}) flock(viewC_.x + s * rng_.range(13.f, std::max(13.5f, W - 2.f)), V.meadowY, 9, s, 1.3f);
        }
    }
    beat_ = music.hasSong ? music.beat : time_ * 2.0;
    if (inDrop && !wasDrop_) {
        if (dropAmt_ < 0.05f) dropBeat_ = beat_; // the camera's travel starts from here (unless one still runs)
        sweepT_ = 0.f;     // a light sweeps across the layers
    }
    wasDrop_ = inDrop;
    sweepT_ += sdt;
    {
        const float k = sweepT_ / 2.6f;
        sweepX_ = viewC_.x - W - 6.f + k * (2.f * W + 12.f);
        sweepA_ = k < 1.f ? 0.55f * std::sin(PI * k) : 0.f;
    }
    if (inDrop && !f.paused) {
        // a flock crossing the sky every two bars, from either side
        const float two = (float)std::floor(beat_ / 8.0);
        if (two != flockBar_) {
            flockBar_ = two;
            const float s = rng_.chance(0.5f) ? 1.f : -1.f;
            flock(viewC_.x - s * (W + 1.5f), rng_.range(5.5f, 10.5f), rng_.irange(4, 7), s, rng_.range(-0.1f, 0.3f));
        }
    }

    // ---- The travel: the camera runs steadily to the right, every depth at its share; a slow drift when calm,
    // faster at mid and peak, much faster in a drop (the speed follows the eased level and drop light, then eases
    // once more: never a jerk). Each depth's offset wraps at its loop's period.
    {
        const float g = smoothstepf(0.f, 1.f, dropAmt_);
        const float target = lerpf(0.5f + 0.22f * std::clamp(lv_, 0.f, 2.f), 2.2f, g); // foreground units / s
        speed_ = approach(speed_, target, 0.8f, sdt);
        scroll_ += (double)speed_ * sdt;
        for (int i = 0; i < 7; i++) layerOff_[i] = PERIOD[i] > 0.f ? (float)std::fmod(scroll_ * DEPTH[i], (double)PERIOD[i]) : 0.f;
        // the drop's push-in, breathing over four bars from its first beat (no sideways move)
        const double db = beat_ - dropBeat_;
        zoom_ = g * (0.1f + 0.09f * (0.5f - 0.5f * (float)std::cos(db / 16.0 * TAU)));
        // the clouds: their own drift (faster in a drop) and the sky's share of the travel, band by band
        const float cs = 1.f + 2.5f * g;
        const float speeds[3] = {0.11f, 0.17f, 0.25f};
        for (int i = 0; i < 3; i++) {
            cloudDrift_[i] += (double)sdt * speeds[i] * cs;
            cloudOff_[i] = (float)std::fmod(cloudDrift_[i] + scroll_ * DEPTH[0] * (1.0 + 0.6 * i), 12.0 * (10.0 + 3.0 * i));
        }
    }
    updateBirds(sdt);
    for (Wipe& w : wipes_) w.t += dt;
    wipes_.erase(std::remove_if(wipes_.begin(), wipes_.end(), [](const Wipe& w) { return w.t > w.delay + WIPE_S; }), wipes_.end());

    // ---- The landscape (at the world's share of the resolution: drawn there, then upscaled).
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    if (landT_.fbo) landT_.bind();
    else {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width_, height_);
    }
    drawLandscape();
    if (landT_.fbo) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width_, height_);
        ugl::drawTexture(landT_.tex);
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    // ---- The birds, over the landscape (behind the paper).
    if (!birds_.empty()) {
        const vec3 bc = lerp(hex(V.ink), hex(V.skyTop), 0.18f);
        for (const Bird& b : birds_) {
            const float gl = smoothstepf(0.2f, 0.8f, std::sin(b.glide)); // gliding stretches between wing beats
            const float beat = lerpf(std::sin(b.phase), 0.35f, gl);
            birdB(b.p.x, b.p.y + 0.04f * std::sin(b.phase), b.size, beat, bc, 0.92f);
        }
        flushShapes();
    }

    // ---- The bridge: the world gives way to the bridge's color (the stack turns to its ink in drawBoard).
    if (bridge_.amount > 0.001f) {
        rectPx(0, 0, (float)width_, (float)height_, ugl::toSrgb(bridge_.color), smoothstepf(0.f, 1.f, saturate(bridge_.amount)));
        flushShapes();
    }

    // ---- The game.
    if (!bare_) drawBoard(game);

    // ---- Dim (pause, game over screen) and the startup fade.
    {
        const float d = 0.45f * dimT_;
        if (d > 0.002f) rectPx(0, 0, (float)width_, (float)height_, hex(V.paper), d);
        if (f.fade < 0.999f) rectPx(0, 0, (float)width_, (float)height_, vec3(0.f), 1.f - saturate(f.fade));
        flushShapes();
    }
    if (!f.panels.empty() && !bare_) {
        for (const HudRect& r : f.panels) {
            const vec3 c = r.custom ? r.color : r.accent ? hex(V.accent) : hex(V.paper);
            rectPx(r.x, r.y, r.x + r.w, r.y + r.h, c, std::min(1.f, r.alpha));
        }
        flushShapes();
    }
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const UniverseEntry& universe_swiss() {
    static const UniverseEntry e{
        "SWISS POSTER", "a vintage travel poster in flat design: peaks, ranges, a lake, a village and firs in parallax behind a paper panel; birds rise on clears, the drop warms the light and sends flocks across the sky",
        [] { return std::unique_ptr<Universe>(new SwissUniverse()); },
        // Bright and calm: it suits most songs, airy, melodic ones best.
        [](const SongLook& l) { return 0.8f + 0.2f * l.brightness + 0.1f * (1.f - l.dynamics); },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
