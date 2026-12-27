// RECYCLE: the pieces are assembled from heaps of cubes beside the well, and a cleared row goes back to them.
//
// One world: a table seen from straight above under one raking light, the well sunk in it, and on both sides stepped
// heaps of loose cubes, the same cubes the pieces are made of, in the table's own neutral matter, more precious the higher
// they stand (a blue glaze, gold, pale maple, a lamp's light). Nothing is created or destroyed: the world holds a fixed
// number of cubes. A new piece takes its four cubes from the top of a heap: they go up along the margin and come in over
// the well's open top, turning over on the way from their neutral face to the piece's color, and weld into it. A cleared
// row slides out of the well along its own row, the outer cubes first, half to each side, and goes round the HUD's
// columns to the heaps, low over the table; a moment after it has landed, each cube turns over to its neutral face. The
// heaps shrink as the stack grows. The previews are small pieces laid on the table.
//
// The song: a break is still; in mid parts a soft ripple goes through the heaps every bar; at a chorus they open into a
// field of cubes, a low dome that breathes, a slow swell wandering through it. A drop is foreseen (DropMove): the cubes
// are laid out in the field ahead of it, the light goes lower and the swell quiets; on the hit a wave leaves the well on
// both sides, every cube rising and turning over to its color as it passes, then back; then a wave every bar on each
// side, the right one answering the left two beats later, two bars each way (a spiral, rings, aslant), while the light
// turns slowly about. The last waves go to their end. The pieces keep their colors throughout. Slow motion is a low
// evening light, game over sends the whole stack back. Around a song the heaps are rained in onto the bare table, bottom
// layer first, and lifted away after it, top first.
//
// Layout contract: the eye is straight above the layout's center, high up (a long lens): the tops of the cubes at rest in
// the well lie on z = 0, exactly on the layout; what stands higher leans away from the middle a little, as it should.
#include "universes/recycle/recycle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "universes/registry.hpp"
#include "universes/recycle/shaders.hpp"

namespace {

// Outfit (Light for names and numbers, Medium for labels), SIL Open Font License, see OFL-Outfit.txt.
const unsigned char FONT_LIGHT[] = {
#include "universes/recycle/Outfit-Light.ttf.inc"
};
const unsigned char FONT_MEDIUM[] = {
#include "universes/recycle/Outfit-Medium.ttf.inc"
};

namespace shaders = recycle_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// A table (sRGB): the table, the well's floor, HUD ink, accent, the heaps' cubes, the light, the shade's light (their sum
// about 1 on the table), the stone's veins; the seven piece colors (I O T S Z J L); the drop's waves (from, to); dark,
// the table's polish, the cubes' gloss, veined stone, terrazzo's chips, wood on the heaps' cubes and on the pieces, light
// through the matter, grain, the light's falloff, its softness, the glow of what stands high, of the pieces, of
// the drop's waves; the color a cube takes as it stands high, how much.
struct VariantDef {
    const char* name;
    unsigned table, tray, ink, accent, pile;
    vec3 key, amb;
    unsigned vein;
    unsigned piece[7], ramp[4][2];
    float dark, tableGloss, gloss, stone, chips, wood, woodPiece, sheer, grain, lamp, soft, glow, glowPiece, waveGlow;
    unsigned high;
    float tone;
};
const VariantDef VARIANTS[] = {
    // Porcelain: white glazed cubes on a powder-blue table in the morning sun, the well's floor white; glazes for the pieces.
    {"PORCELAIN", 0xb9c6d2, 0xf1efe9, 0x222a35, 0x1f57c8, 0xe2dfd8,
     {0.80f, 0.73f, 0.63f}, {0.24f, 0.29f, 0.37f}, 0xffffff,
     {0x25b3c8, 0xf4b41a, 0x8d4ac8, 0x5cab35, 0xd8323c, 0x2348c0, 0xee7420},
     {{0x1b3fae, 0x3fb4dc}, {0xe2453f, 0xf7bb3a}, {0x5a3bb8, 0xe85f9c}, {0x11808c, 0xc2d94a}},
     0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.10f, 0.018f, 0.16f, 0.24f, 0.f, 0.f, 0.f, 0x5f9ddb, 0.85f},
    // Onyx: polished black stone, veined in pale gold, a cold sharp light; jewels for the pieces.
    {"ONYX", 0x141518, 0x0c0d10, 0xe3e2de, 0xf2c14e, 0x36373d,
     {0.98f, 0.92f, 0.84f}, {0.22f, 0.25f, 0.32f}, 0xc9a468,
     {0x35cfe6, 0xffcb2e, 0xa765ff, 0x62d143, 0xff3550, 0x3560ff, 0xff8524},
     {{0xffb52e, 0xff4a36}, {0x16b7c9, 0x2f55e8}, {0xe23a78, 0x7a3bea}, {0x9bd63a, 0x0f9f8a}},
     1.f, 0.55f, 1.9f, 1.f, 0.f, 0.f, 0.f, 0.35f, 0.02f, 0.30f, 0.16f, 0.f, 0.05f, 0.35f, 0xdda63e, 0.85f},
    // Terrazzo: honey-oak blocks on a terrazzo floor in the late sun; painted wood for the pieces.
    {"TERRAZZO", 0xded6c8, 0xf1ece2, 0x2c241c, 0xa83c1a, 0xc48a50,
     {0.84f, 0.72f, 0.57f}, {0.24f, 0.28f, 0.35f}, 0xffffff,
     {0x2f9fb0, 0xe8ae22, 0x7c3f9c, 0x6d9a2c, 0xc2331f, 0x21469c, 0xe2701a},
     {{0x1c5f86, 0x58bfae}, {0x27459a, 0x74bfe2}, {0x7a2f58, 0xe5714a}, {0xb8321c, 0xf6c445}},
     0.f, 0.f, 0.32f, 0.f, 1.f, 1.f, 0.42f, 0.04f, 0.022f, 0.20f, 0.20f, 0.f, 0.f, 0.f, 0xf3dcae, 0.75f},
    // Night: frosted cubes on a deep blue table under the moon, lit from inside the higher they stand; the pieces lit too.
    {"NIGHT", 0x1b2547, 0x0e1428, 0xdfe5f5, 0xffcf87, 0x52608f,
     {0.58f, 0.68f, 0.92f}, {0.20f, 0.23f, 0.38f}, 0xffffff,
     {0x5fdcf0, 0xffd755, 0xb884ff, 0x84dc5c, 0xff5f78, 0x5478ff, 0xff9d4d},
     {{0xff7a3c, 0xffd36b}, {0x2fd3c4, 0x4a7dff}, {0xff5f9a, 0x9a6bff}, {0xffb347, 0xff5a7a}},
     1.f, 0.f, 0.5f, 0.f, 0.f, 0.f, 0.f, 0.12f, 0.02f, 0.50f, 0.26f, 1.f, 0.25f, 0.6f, 0xffc27a, 0.87f},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

using Palette = RecycleUniverse::Palette;
static_assert(sizeof(Palette) % sizeof(float) == 0, "a palette is floats only");
constexpr int PAL_FLOATS = (int)(sizeof(Palette) / sizeof(float));

Palette paletteOf(int v) {
    const VariantDef& d = VARIANTS[((v % VARIANT_COUNT) + VARIANT_COUNT) % VARIANT_COUNT];
    auto L = [](unsigned c) { return ugl::toLinear(hex(c)); };
    Palette p;
    p.table = L(d.table); p.tray = L(d.tray); p.ink = L(d.ink); p.accent = L(d.accent); p.pile = L(d.pile);
    p.key = d.key; p.amb = d.amb; p.vein = L(d.vein);
    for (int i = 0; i < 7; i++) p.piece[i] = L(d.piece[i]);
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 2; k++) p.ramp[i][k] = L(d.ramp[i][k]);
    p.dark = d.dark; p.tableGloss = d.tableGloss; p.gloss = d.gloss; p.stone = d.stone; p.chips = d.chips; p.wood = d.wood;
    p.woodPiece = d.woodPiece; p.sheer = d.sheer; p.grain = d.grain; p.lamp = d.lamp; p.soft = d.soft; p.glow = d.glow;
    p.glowPiece = d.glowPiece; p.waveGlow = d.waveGlow; p.high = L(d.high); p.tone = d.tone;
    return p;
}

void lerpPalette(Palette& a, const Palette& b, float k) {
    float* pa = reinterpret_cast<float*>(&a);
    const float* pb = reinterpret_cast<const float*>(&b);
    for (int i = 0; i < PAL_FLOATS; i++) pa[i] += (pb[i] - pa[i]) * k;
}

// (heights are the cubes' centers')
constexpr float EYE = 85.f;                 // the eye's height
constexpr float TOP = -0.10f, FLOOR = -1.f; // the table, the well's floor
constexpr float REST = -0.4825f;            // a cube at rest in the well: its top on the layout's plane
constexpr float ON_TABLE = TOP + 0.4825f;   // a cube at rest on the table
constexpr float COURSE = 0.968f;            // a cube laid on another
constexpr float HOVER = REST + 0.30f;       // the falling piece
constexpr float PITCH = 0.985f, FIELD_PITCH = 1.17f; // cubes side by side in a heap, in the field
constexpr float DOME = 1.7f;                // the field's height in its middle
constexpr float ROUND = 0.085f;             // the cubes' edges
constexpr float CREST_BEATS = 2.5f;         // a wave lifts a cube, and puts it back
const vec2 SUN = {-0.62f, 0.785f};          // the light's side (upper left)

float u01(float v) { return saturate(v * 0.5f + 0.5f); }
float ease2(float u) { return 0.5f - 0.5f * std::cos(PI * saturate(u)); }
float smooth(float u) { u = saturate(u); return u * u * u * (u * (u * 6.f - 15.f) + 10.f); }

// Who goes where: n things to n places, the sum of the costs the least (the Hungarian method). For each place, its thing.
template <class Cost>
std::vector<int> shortest(int n, Cost cost) {
    std::vector<float> u(n + 1, 0.f), v(n + 1, 0.f), least(n + 1);
    std::vector<int> p(n + 1, 0), way(n + 1, 0);
    std::vector<char> used(n + 1);
    for (int i = 1; i <= n; i++) {
        p[0] = i;
        int j0 = 0;
        std::fill(least.begin(), least.end(), 1e18f);
        std::fill(used.begin(), used.end(), (char)0);
        do {
            used[j0] = 1;
            const int i0 = p[j0];
            float delta = 1e18f;
            int j1 = 0;
            for (int j = 1; j <= n; j++) {
                if (used[j]) continue;
                const float c = cost(i0 - 1, j - 1) - u[i0] - v[j];
                if (c < least[j]) { least[j] = c; way[j] = j0; }
                if (least[j] < delta) { delta = least[j]; j1 = j; }
            }
            for (int j = 0; j <= n; j++)
                if (used[j]) { u[p[j]] += delta; v[j] -= delta; }
                else least[j] -= delta;
            j0 = j1;
        } while (p[j0] != 0);
        do { const int j1 = way[j0]; p[j0] = p[j1]; j0 = j1; } while (j0);
    }
    std::vector<int> of(n);
    for (int j = 1; j <= n; j++) of[j - 1] = p[j] - 1;
    return of;
}

float ease(float u) {
    u = saturate(u);
    return u < 0.5f ? 4.f * u * u * u : 1.f - std::pow(-2.f * u + 2.f, 3.f) * 0.5f;
}
// A way through some points, its corners rounded, and a point a share of the way along it.
float lengthOf(const std::vector<vec2>& p) {
    float l = 0.f;
    for (size_t i = 1; i < p.size(); i++) l += std::hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
    return l;
}
vec2 along(std::vector<vec2> p, float share) {
    for (int k = 0; k < 3; k++) { // (Chaikin's cut corners)
        std::vector<vec2> q{p.front()};
        for (size_t i = 1; i < p.size(); i++) {
            const vec2 a = p[i - 1], b = p[i];
            // (a corner takes a unit and a half at most: the lanes stay straight)
            const float l = std::max(1e-4f, std::hypot(b.x - a.x, b.y - a.y)), c = std::min(0.25f, 1.5f / (l * (1 << k)));
            if (i > 1) q.push_back({lerpf(a.x, b.x, c), lerpf(a.y, b.y, c)});
            if (i + 1 < p.size()) q.push_back({lerpf(b.x, a.x, c), lerpf(b.y, a.y, c)});
        }
        q.push_back(p.back());
        p.swap(q);
    }
    float left = saturate(share) * lengthOf(p);
    for (size_t i = 1; i < p.size(); i++) {
        const float l = std::hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
        if (left <= l || i + 1 == p.size()) {
            const float k = l > 1e-5f ? std::min(1.f, left / l) : 1.f;
            return {lerpf(p[i - 1].x, p[i].x, k), lerpf(p[i - 1].y, p[i].y, k)};
        }
        left -= l;
    }
    return p.back();
}
float easeOut(float u) {
    u = saturate(u);
    return 1.f - (1.f - u) * (1.f - u) * (1.f - u);
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool RecycleUniverse::init(int width, int height) {
    progMatter_ = ugl::program(ugl::FULLSCREEN_VS, shaders::MATTER_FS.c_str(), "recycle matter");
    progTable_ = ugl::program(ugl::FULLSCREEN_VS, shaders::TABLE_FS.c_str(), "recycle table");
    progShadow_ = ugl::program(shaders::SHADOW_VS.c_str(), shaders::SHADOW_FS.c_str(), "recycle shadow");
    progCube_ = ugl::program(shaders::CUBE_VS.c_str(), shaders::CUBE_FS.c_str(), "recycle cube");
    progSpread_ = ugl::program(shaders::CUBE_VS.c_str(), shaders::SPREAD_FS.c_str(), "recycle spread");
    progFlat_ = ugl::program(shaders::FLAT_VS.c_str(), shaders::FLAT_FS.c_str(), "recycle flat");
    progShape_ = ugl::program(shaders::SHAPE_VS.c_str(), shaders::SHAPE_FS.c_str(), "recycle shape");
    progPost_ = ugl::program(ugl::FULLSCREEN_VS, shaders::POST_FS.c_str(), "recycle post");

    // a cube's box, cut finer along its edges (the shader rounds them); the top face first (the flat marks use it alone)
    std::vector<float> v;
    std::vector<unsigned short> ix;
    const float cut[6] = {-0.5f, -0.5f + 0.586f * ROUND, -0.5f + ROUND, 0.5f - ROUND, 0.5f - 0.586f * ROUND, 0.5f};
    for (int face = 0; face < 6; face++) {
        const int axis = face < 2 ? 2 : (face < 4 ? 0 : 1);
        const float s = (face & 1) ? -0.5f : 0.5f;
        const int first = (int)v.size() / 3;
        for (int j = 0; j < 6; j++)
            for (int i = 0; i < 6; i++) {
                float p[3];
                p[axis] = s;
                p[(axis + 1) % 3] = cut[i];
                p[(axis + 2) % 3] = cut[j];
                v.insert(v.end(), p, p + 3);
            }
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 5; i++) {
                const int a = first + j * 6 + i, b = a + 1, c = a + 6, d = c + 1;
                const int t[6] = {a, b, d, a, d, c}, r[6] = {a, d, b, a, c, d}; // (seen from outside, counterclockwise)
                for (int k = 0; k < 6; k++) ix.push_back((unsigned short)(s > 0.f ? t[k] : r[k]));
            }
    }
    meshN_ = (int)ix.size();
    glGenVertexArrays(1, &instVao_);
    glGenBuffers(1, &meshVbo_);
    glGenBuffers(1, &meshIbo_);
    glGenBuffers(1, &instVbo_);
    glBindVertexArray(instVao_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, meshIbo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * sizeof(ix[0]), ix.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, meshVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
    for (int i = 0; i < 5; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Inst), (void*)(sizeof(float) * 4 * i));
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

    pal_ = basePal_ = paletteOf(0);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void RecycleUniverse::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    const bool changed = std::fabs(hw - viewH_.x) > 0.01f;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    ms_.create(width_, height_, gfx::effectsLow() ? 2 : 4, GL_RGBA16F);
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    matterT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    matterOf_[7] = 0.f; // (to be drawn)
    // the heights and glows seen from above: 90 lines are enough for a shade
    const int sh = 180, sw = std::max(1, (int)(sh * aspect));
    spreadT_.create(sw, sh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, true, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, spreadT_.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    // the shadow map: the view and a margin
    if (shadowTex_) glDeleteTextures(1, &shadowTex_);
    if (!shadowFbo_) glGenFramebuffers(1, &shadowFbo_);
    const int big = gfx::shadowSize(2048);
    shadowW_ = aspect >= 1.f ? big : std::max(1, (int)(big * aspect));
    shadowH_ = aspect >= 1.f ? std::max(1, (int)(big / aspect)) : big;
    glGenTextures(1, &shadowTex_);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowW_, shadowH_, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (changed && !piles_.empty()) switchForm(form_, 0.f); // the margins changed: lay the heaps out again
}

RecycleUniverse::~RecycleUniverse() {
    ms_.destroy();
    sceneT_.destroy();
    spreadT_.destroy();
    matterT_.destroy();
    if (shadowFbo_) glDeleteFramebuffers(1, &shadowFbo_);
    if (shadowTex_) glDeleteTextures(1, &shadowTex_);
    for (GLuint p : {progMatter_, progTable_, progShadow_, progCube_, progSpread_, progFlat_, progShape_, progPost_}) glDeleteProgram(p);
    for (GLuint v : {instVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {meshVbo_, meshIbo_, instVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// The heaps
// =====================================================================================================

// The formations, in each margin (u: from the well's side outward, v: up), clear of the HUD's corners.
void RecycleUniverse::buildForm(Form f, std::vector<Pile>& out) {
    out.clear();
    const float X0 = 12.4f, W = std::max(5.f, std::min(viewH_.x - 0.9f, 21.4f) - X0);
    Rng r(0xC0BEull + (uint64_t)f * 977u);
    for (int side = -1; side <= 1; side += 2) {
        auto pos = [&](float u, float v, float z) { return vec3(side * (X0 + u), v, z); };
        if (f == F_HEAPS) {
            // two stepped heaps, a great one and a small one, square courses a cube smaller all round each time; they
            // face each other across the well, the great one high on the left, low on the right
            const int base[2] = {7, 5};
            const float cu[2] = {0.50f * W, 0.62f * W};
            const float cv[2] = {side < 0 ? 3.5f : -2.9f, side < 0 ? -4.4f : 4.5f};
            for (int h = 0; h < 2; h++) {
                Pile p;
                p.side = side;
                for (int L = 0, nb = base[h]; nb > 0; L++, nb -= 2)
                    for (int j = 0; j < nb; j++)
                        for (int i = 0; i < nb; i++) {
                            const float du = i - (nb - 1) * 0.5f, dv = j - (nb - 1) * 0.5f;
                            Slot s;
                            s.home = pos(cu[h] + du * PITCH + r.range(-0.012f, 0.012f), cv[h] + dv * PITCH + r.range(-0.012f, 0.012f), ON_TABLE + L * COURSE);
                            s.rot = r.range(-0.016f, 0.016f);
                            // a course fills row by row, from the bottom, each row from the outside in
                            s.key = L * 100.f + j * nb + (nb - 1 - i);
                            s.u = du / 3.f;
                            s.v = dv / 3.f;
                            p.slots.push_back(s);
                        }
                std::sort(p.slots.begin(), p.slots.end(), [](const Slot& a, const Slot& b) { return a.key < b.key; });
                p.weight = -(float)(h + 1); // the heaps fill one after the other
                out.push_back(std::move(p));
            }
        } else {
            // a field of cubes, room between them to turn over; it fills from its middle out, so whatever is on the
            // board it keeps a whole, rounded shape; what is left lies on the middle, a second course
            Pile p;
            p.side = side;
            const int cols = std::clamp((int)((W + 0.2f) / FIELD_PITCH), 4, 6), rows = 14;
            for (int L = 0; (int)p.slots.size() < 126; L++)
                for (int j = 0; j < rows; j++)
                    for (int i = 0; i < cols; i++) {
                        const float du = i - (cols - 1) * 0.5f, dv = j - (rows - 1) * 0.5f;
                        const float a = std::fabs(du) / (cols * 0.5f), b = std::fabs(dv) / (rows * 0.5f);
                        const float out = std::pow(std::pow(a, 3.f) + std::pow(b, 3.f), 1.f / 3.f);
                        if (i % (cols - 1) == 0 && j % (rows - 1) == 0) continue; // (its corners cut)
                        Slot s;
                        s.u = du / ((cols - 1) * 0.5f);
                        s.v = dv / ((rows - 1) * 0.5f);
                        // (wider at its waist, its rows bowed: a cushion, not a grid)
                        const float bow = 0.75f * s.v * (1.f - s.u * s.u), wide = 1.055f - 0.115f * s.v * s.v;
                        s.home = pos(W * 0.5f + du * FIELD_PITCH * wide, 0.35f + dv * FIELD_PITCH * 0.965f + bow, ON_TABLE + L * COURSE);
                        s.rot = side * std::atan(-1.5f * s.v * s.u / ((cols - 1) * 0.5f * FIELD_PITCH)) * 0.8f;
                        s.key = L * 100.f + out + (du + side * dv * 0.3f) * 1e-4f;
                        p.slots.push_back(s);
                    }
            std::sort(p.slots.begin(), p.slots.end(), [](const Slot& a, const Slot& b) { return a.key < b.key; });
            p.weight = 1.f;
            out.push_back(std::move(p));
        }
    }
    for (Pile& p : out) p.occ.assign(p.slots.size(), Occ{});
}

// ---- The choreography.

// The field's own relief: a low dome, 1 in its middle, 0 at its rim.
static float dome(float u, float v) {
    const float q = saturate(1.f - 0.62f * u * u - 0.92f * v * v);
    return q * q * (3.f - 2.f * q);
}

// How late a wave reaches a slot, 0 .. 1: from the well outward, turning round the middle as a spiral, in rings, aslant.
float RecycleUniverse::front(int way, float u, float v, int side) {
    const float x = u * 2.9f, y = v * 7.6f, r = std::sqrt(x * x + y * y);
    switch (way) {
    case 0: return 0.85f * (u + 1.f) * 0.5f + 0.15f * std::fabs(v);
    case 1: {
        const float a = std::atan2(y, x) / TAU * side + 0.07f * r;
        return a - std::floor(a);
    }
    case 2: return r / 7.8f;
    default: return saturate((x * 1.2f + y + 9.2f) / 18.4f);
    }
}

RecycleUniverse::Show RecycleUniverse::show(const Pile& p, int i) const {
    const Slot& s = p.slots[i];
    Show r;
    r.up = r.under = pal_.pile;
    if (form_ != F_FIELD) return r;
    // the chorus: one slow swell through the field
    const float t = (float)std::fmod(beat_ / 16.0, 1.0);
    r.still = 0.8f * DOME * dome(s.u, s.v) + 0.6f * (s.home.z - ON_TABLE);
    r.z = DOME * dome(s.u, s.v) + 2.f * swell_ * (1.f - still_) * (0.5f - 0.5f * std::cos(TAU * (1.1f * front(2, s.u, s.v, p.side) + 0.25f * s.u * p.side - t)));
    // the drop's waves: as one passes, a cube rises and turns over to its color, stays a moment, and turns back
    double free = -1e9; // when the wave before has done with it
    for (const Wave& w : waves_) {
        const float d = front(w.way, s.u, s.v, p.side);
        const double start = std::max(free, w.start[p.side > 0] + w.cross * d);
        free = start + CREST_BEATS;
        const float x = (float)((beat_ - start) / CREST_BEATS);
        if (x <= 0.f || x >= 1.f) continue;
        const int far = p.side > 0;
        const float along = w.way == 0 ? (u01(s.v)) : (w.way == 1 ? saturate(std::sqrt(s.u * s.u * 8.4f + s.v * s.v * 58.f) / 7.8f) : d);
        const vec3 col = lerp(pal_.ramp[w.ramp][far], pal_.ramp[w.ramp][1 - far], smoothstepf(0.f, 1.f, along));
        const float in = saturate(x / 0.36f), out = saturate((x - 0.64f) / 0.36f), k = out > 0.f ? 1.f - out : in; // (k: how far over)
        const float h = std::sin(PI * std::min(1.f, x)), crest = h * h * (1.f + 0.25f * (1.f - h * h));
        r.z = lerpf(r.z, w.high + 0.5f * DOME * dome(s.u, s.v), crest);
        r.up = lerp(pal_.pile, col, smoothstepf(0.85f, 1.f, k)); // (what is under shows on the sides while it turns only)
        r.under = lerp(pal_.pile, col, smoothstepf(0.f, 0.15f, k));
        r.turn = k > 0.f && k < 1.f ? PI * smooth(k) * (out > 0.f ? -1.f : 1.f) : 0.f;
        r.lit = smoothstepf(0.f, 0.8f, k);
    }
    return r;
}

float RecycleUniverse::toneAt(const Pile& p, int i, float z) const {
    const Occ& o = p.occ[i];
    return z - show(p, i).still * (o.dur > 0.f ? smooth((o.t - o.delay) / o.dur) : 1.f);
}

vec3 RecycleUniverse::slotPos(const Pile& p, int i) const {
    const Occ& o = p.occ[i];
    vec3 q = p.slots[i].home;
    q.z += show(p, i).z;
    if (o.t < o.delay + o.dur) {
        const float u = saturate((o.t - o.delay) / o.dur);
        q = lerp(o.from, q, smooth(u));
        q.z += o.arc * 4.f * u * (1.f - u) * (1.f - 0.3f * (1.f - 4.f * u * (1.f - u)));
    }
    const float h = (o.hopT - o.hopDelay) / 0.46f;
    if (h > 0.f && h < 1.f) q.z += o.hopA * std::sin(PI * h) * std::sin(PI * h);
    return q;
}

void RecycleUniverse::switchForm(Form f, float seconds) {
    std::vector<Pile> np;
    buildForm(f, np);
    for (int side = -1; side <= 1; side += 2) {
        // the cubes on this side, where they are and how they look
        struct C { vec3 p; const Occ* o; };
        std::vector<C> cs;
        for (Pile& p : piles_)
            if (p.side == side)
                for (size_t i = 0; i < p.slots.size(); i++)
                    if (p.occ[i].state == FULL) cs.push_back({slotPos(p, (int)i), &p.occ[i]});
        // the places they take: heaps filling in order, each one full before the next
        struct T { int pile, slot; };
        std::vector<T> ts;
        int left = (int)cs.size();
        for (int k = 0; k < (int)np.size(); k++)
            if (np[k].side == side)
                for (int s = 0; s < (int)np[k].slots.size() && left > 0; s++, left--) ts.push_back({k, s});
        // each to its place by the shortest ways taken together, so the ways never cross and the heap opens like a hand
        const int n = (int)std::min(cs.size(), ts.size());
        std::vector<int> of = shortest(n, [&](int c, int t) {
            const vec3 d = cs[c].p - np[ts[t].pile].slots[ts[t].slot].home;
            return d.x * d.x + d.y * d.y + 0.3f * d.z * d.z;
        });
        float far = 0.1f;
        auto way = [&](int k) {
            const vec3 d = cs[of[k]].p - np[ts[k].pile].slots[ts[k].slot].home;
            return std::sqrt(d.x * d.x + d.y * d.y);
        };
        for (int k = 0; k < n; k++) far = std::max(far, way(k));
        for (int k = 0; k < n; k++) {
            const C& c = cs[of[k]];
            Occ& o = np[ts[k].pile].occ[ts[k].slot];
            const vec3 home = np[ts[k].pile].slots[ts[k].slot].home;
            const float d = way(k);
            o = *c.o;
            o.hopT = 9.f;
            o.from = c.p;
            o.rotFrom = o.rotShown;
            if (seconds > 0.f) {
                // opening, the farthest leave first and make room; closing, the lowest course lands first
                const float order = f == F_HEAPS ? 0.7f * (home.z - ON_TABLE) / (3.f * COURSE) + 0.3f * d / far : 1.f - d / far;
                o.t = 0.f;
                o.delay = 0.42f * seconds * saturate(order);
                o.dur = 0.58f * seconds;
                o.arc = 0.35f + 0.10f * d + 0.25f * std::fabs(home.z - o.from.z);
            } else { o.t = 1.f; o.dur = 0.001f; o.delay = 0.f; o.arc = 0.f; }
            o.shown = o.from;
        }
    }
    piles_ = std::move(np);
    form_ = f;
    // cubes on their way to a heap: a slot in the new formation
    for (Flight& fl : flights_) {
        if (fl.target != T_PILE) continue;
        int pi, si;
        const int side = fl.last.x < 0.f ? -1 : 1;
        if (reserveSlot(side, pi, si) || reserveSlot(-side, pi, si)) {
            fl.a = pi; fl.b = si;
            if (fl.t > fl.delay) {
                fl.from = fl.last;
                fl.path = 0;
                fl.coast = true;
                fl.dur = std::max(0.35f, fl.dur - (fl.t - fl.delay));
                fl.t = 0.f; fl.delay = 0.f;
            }
        } else fl.a = -1;
    }
}

bool RecycleUniverse::takeCube(int side, vec3& pos, float& rot, vec3& col) {
    // from the last heap holding cubes, the last one laid
    for (int k = (int)piles_.size() - 1; k >= 0; k--) {
        Pile& p = piles_[k];
        if (p.side != side) continue;
        for (int i = (int)p.occ.size() - 1; i >= 0; i--)
            if (p.occ[i].state == FULL) {
                pos = slotPos(p, i);
                rot = p.occ[i].rotShown;
                const Show w = show(p, i);
                col = p.occ[i].tintAge < 0.8f ? p.occ[i].tint : lerp(toned(w.up, toneAt(p, i, pos.z)), w.up, w.lit);
                p.occ[i] = Occ{};
                return true;
            }
    }
    return false;
}

bool RecycleUniverse::reserveSlot(int side, int& pile, int& slot) {
    for (int k = 0; k < (int)piles_.size(); k++) {
        Pile& p = piles_[k];
        if (p.side != side) continue;
        for (int i = 0; i < (int)p.occ.size(); i++)
            if (p.occ[i].state == EMPTY) {
                p.occ[i] = Occ{};
                p.occ[i].state = RESERVED;
                pile = k;
                slot = i;
                return true;
            }
    }
    return false;
}

int RecycleUniverse::boardCubes(const Game& g) const {
    int n = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) n += g.cell(x, y).type >= 0;
    return n;
}

// A hop rippling through the heaps, outward from the well.
void RecycleUniverse::ripple(float amp, float spread, float delay) {
    for (Pile& p : piles_)
        for (size_t i = 0; i < p.occ.size(); i++) {
            Occ& o = p.occ[i];
            if (o.state != FULL) continue;
            const vec3 h = p.slots[i].home;
            o.hopT = 0.f;
            o.hopDelay = delay + spread * saturate((std::fabs(h.x) - 12.f) / 9.f);
            o.hopA = amp * (0.35f + 0.3f * h.z);
        }
}

// =====================================================================================================
// Cubes in the air
// =====================================================================================================

vec3 RecycleUniverse::targetPos(const Flight& fl, const Game& g) const {
    if (fl.target == T_PIECE) {
        if (g.hasPiece() && pieceIn_) {
            int c[4][2];
            g.pieceCells(g.piece(), c);
            const float dx = g.pieceVisualX() - g.piece().x, dy = g.pieceVisualY() - g.piece().y;
            const vec3 w = layout::cellPos(c[fl.a][0] + dx, c[fl.a][1] + dy);
            return {w.x, w.y, HOVER};
        }
        return fl.last;
    }
    if (fl.target == T_SPAWN) {
        int c[4][2];
        g.pieceCells(Piece{fl.b, 0, fl.b == O ? 4 : 3, 1}, c);
        const vec3 w = layout::cellPos((float)c[fl.a & 3][0], (float)c[fl.a & 3][1]);
        return {w.x, w.y, HOVER};
    }
    if (fl.target == T_CELL) {
        const vec3 w = layout::cellPos((float)fl.a, fl.b - g.rowOffset(fl.b));
        return {w.x, w.y, REST};
    }
    if (fl.a >= 0 && fl.a < (int)piles_.size() && fl.b < (int)piles_[fl.a].slots.size()) {
        vec3 q = piles_[fl.a].slots[fl.b].home;
        q.z += show(piles_[fl.a], fl.b).z;
        return q;
    }
    return fl.last;
}

// The way of a cube between the well and the heaps, seen from above: never over a HUD column, but along the lanes
// beside it, under it or over it, and up or down the margin.
std::vector<vec2> RecycleUniverse::way(const Flight& fl, const vec3& to) const {
    const bool out = fl.path == 1;
    const float s = (out ? to.x : fl.from.x) < 0.f ? -1.f : 1.f;
    const float in = s * (5.05f + layout::COL_X - layout::PANE_HW) * 0.5f, off = s * (layout::COL_X + layout::PANE_HW + 1.9f);
    const float low = (s < 0.f ? layout::LEFT_COLUMN[1] : layout::RIGHT_COLUMN[1] - 1.2f) - 1.5f, high = 11.1f;
    const vec2 a{fl.from.x, fl.from.y}, b{to.x, to.y};
    if (!out) return {a, {off, std::min(a.y + 2.f, high)}, {off, high}, {s * 5.f, high}, b};
    if (a.y < low + 0.5f) return {a, {off, a.y}, b};
    const float y = a.y - low < high - a.y + 4.f ? low : high; // (the nearer end)
    return {a, {in, a.y}, {in, y}, {off, y}, b};
}

void RecycleUniverse::sendHome(const vec3& from, int type, float delay, float dur, float arc, bool realTime, int floor) {
    int side = from.x < -0.01f ? -1 : (from.x > 0.01f ? 1 : (rng_.chance(0.5f) ? -1 : 1));
    int pi, si;
    if (!reserveSlot(side, pi, si) && !reserveSlot(-side, pi, si)) return; // no room: never (capacity > cubes)
    Flight fl;
    fl.from = from;
    fl.target = T_PILE;
    fl.a = pi; fl.b = si;
    fl.delay = delay;
    fl.dur = dur;
    fl.arc = arc;
    fl.type = type;
    fl.fromCol = pieceCol(type);
    fl.path = 1;
    fl.floor = floor;
    fl.dur = std::max(dur, std::min(1.1f, 0.42f + lengthOf(way(fl, piles_[pi].slots[si].home)) / 42.f));
    fl.realTime = realTime;
    fl.last = from;
    flights_.push_back(fl);
}

// A new piece: four cubes from the top of a heap fly to it.
void RecycleUniverse::assemblePiece(const Game& g, bool instant) {
    pieceIn_ = true;
    fallAge_ = 0.f;
    pieceType_ = g.piece().type;
    for (int k = 0; k < 4; k++) pieceArrived_[k] = instant;
    if (instant) {
        for (int k = 0; k < 4; k++) {
            vec3 p, col; float rot;
            if (!takeCube(1, p, rot, col)) takeCube(-1, p, rot, col);
        }
        return;
    }
    // the cubes already sent to the top for it (preassemble) carry on to it
    bool pre = false;
    for (Flight& fl : flights_)
        if (fl.target == T_SPAWN && fl.a >= 0) {
            if (fl.b == pieceType_) { fl.target = T_PIECE; pre = true; }
        }
    if (pre) return;
    sendSpawnHome();
    // the cubes land within about two rows of the piece's fall (0.45 s at a calm pace, down to 0.09 s); in a hyperdrop
    // (no fall to measure) in 0.2 s, to the piece already on the stack, its place drawn dotted until they are there
    const float pace = g.twentyG() ? 0.4f : std::clamp(2.f / (std::max(fallRate_, 0.1f) * 0.45f), 0.2f, 1.f);
    launchCubes(g, g.piece(), T_PIECE, pace);
}

void RecycleUniverse::launchCubes(const Game& g, const Piece& piece, Target target, float pace) {
    // from the fuller side (both sides take turns when they are even)
    int nl = 0, nr = 0;
    for (const Pile& p : piles_)
        for (const Occ& o : p.occ) (p.side < 0 ? nl : nr) += o.state == FULL;
    static int alt = 0;
    alt ^= 1;
    const int side = std::abs(nl - nr) > 6 ? (nl > nr ? -1 : 1) : (alt ? -1 : 1);
    int c[4][2];
    g.pieceCells(piece, c);
    // the cell nearest the heaps gets the first cube
    int order[4] = {0, 1, 2, 3};
    std::sort(order, order + 4, [&](int a, int b) { return c[a][0] * side > c[b][0] * side; });
    for (int j = 0; j < 4; j++) {
        const int k = order[j];
        Flight fl;
        float rot = 0.f;
        vec3 col = pal_.pile;
        if (!takeCube(side, fl.from, rot, col) && !takeCube(-side, fl.from, rot, col))
            fl.from = vec3(side * 16.f, 0.f, 6.f); // (never: the world holds more cubes than the well)
        fl.rotFrom = rot;
        fl.target = target;
        fl.a = k;
        fl.b = piece.type;
        fl.delay = 0.03f * j * pace;
        fl.dur = (0.36f + 0.02f * j) * pace;
        fl.arc = 1.3f * (0.5f + 0.5f * pace);
        fl.type = piece.type;
        fl.fromCol = col;
        fl.path = 2;
        fl.realTime = true;
        fl.last = fl.from;
        flights_.push_back(fl);
    }
}

// The next piece: its cubes leave the heaps as a piece locks, to its place at the top, so it appears whole (a line's
// clear leaves them half a second).
void RecycleUniverse::preassemble(const Game& g, float window) {
    sendSpawnHome();
    const int type = g.next(0);
    if (type < 0 || g.over()) return;
    // (timed to the piece's coming, whatever the fall's speed: they land as it appears, a line's clear done; the
    // flights take 0.51 s at pace 1)
    const float pace = std::clamp(0.95f * window / 0.51f, 0.2f, 1.2f);
    launchCubes(g, Piece{type, 0, type == O ? 4 : 3, 1}, T_SPAWN, pace);
}

void RecycleUniverse::sendSpawnHome() {
    for (Flight& fl : flights_)
        if (fl.target == T_SPAWN && fl.a >= 0) {
            int pi, si;
            const int side = fl.last.x < 0 ? -1 : 1;
            if (reserveSlot(side, pi, si) || reserveSlot(-side, pi, si)) {
                fl.target = T_PILE; fl.a = pi; fl.b = si; fl.from = fl.last; fl.coast = true; fl.t = 0.f; fl.delay = 0.f; fl.dur = 0.5f;
            } else fl.a = -1;
        }
}

// The stack as the game has it vs as we know it (a board filled behind our back, a universe entering mid-game):
// cubes fly in from the heaps, or back to them.
void RecycleUniverse::reconcile(const Game& g) {
    if (fresh_) {
        fresh_ = false;
        flights_.clear();
        std::memset(incoming_, 0, sizeof(incoming_));
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) mirror_[y][x] = g.cell(x, y).type >= 0;
        buildForm(form_, piles_);
        const int n = std::max(0, total_ - boardCubes(g) - (g.hasPiece() ? 4 : 0));
        // n cubes in the slots, half on each side, then shared out between the piles by weight
        for (Pile& p : piles_) std::fill(p.occ.begin(), p.occ.end(), Occ{});
        {
            int left = n;
            for (int side = -1; side <= 1; side += 2) {
                int want = side < 0 ? n / 2 : n - n / 2;
                for (Pile& p : piles_) {
                    if (p.side != side) continue;
                    for (size_t i = 0; i < p.occ.size() && want > 0 && left > 0; i++) {
                        p.occ[i].state = FULL;
                        p.occ[i].shown = p.slots[i].home;
                        p.occ[i].rotShown = p.slots[i].rot;
                        want--;
                        left--;
                    }
                }
            }
            switchForm(form_, 0.f);
        }
        pieceIn_ = g.hasPiece();
        pieceType_ = g.hasPiece() ? g.piece().type : -1;
        for (bool& a : pieceArrived_) a = true;
        return;
    }
    int k = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const bool has = g.cell(x, y).type >= 0;
            if (has == mirror_[y][x]) continue;
            mirror_[y][x] = has;
            const vec3 w = layout::cellPos((float)x, (float)y);
            if (has) {
                Flight fl;
                float rot = 0.f;
                vec3 col = pal_.pile;
                const int side = x < 5 ? -1 : 1;
                if (!takeCube(side, fl.from, rot, col) && !takeCube(-side, fl.from, rot, col)) continue;
                fl.rotFrom = rot;
                fl.target = T_CELL;
                fl.a = x; fl.b = y;
                fl.delay = 0.006f * k++;
                fl.dur = 0.45f;
                fl.arc = 1.5f;
                fl.type = g.cell(x, y).type;
                fl.fromCol = col;
                fl.last = fl.from;
                flights_.push_back(fl);
                incoming_[y][x] = true;
            } else {
                if (incoming_[y][x]) {
                    for (Flight& fl : flights_)
                        if (fl.target == T_CELL && fl.a == x && fl.b == y) {
                            int pi, si;
                            const int side = fl.last.x < 0 ? -1 : 1;
                            if (reserveSlot(side, pi, si) || reserveSlot(-side, pi, si)) {
                                fl.target = T_PILE; fl.a = pi; fl.b = si;
                                fl.from = fl.last; fl.coast = true; fl.t = 0.f; fl.delay = 0.f;
                            }
                        }
                    incoming_[y][x] = false;
                } else sendHome(vec3(w.x, w.y, REST), g.cell(x, y).type, 0.006f * k++, 0.55f, 1.6f, true);
            }
        }
    if (g.hasPiece() && !g.over() && !pieceIn_) assemblePiece(g, false);
    // no piece in play (one just locked, a line clearing, the level starting): the next one's cubes leave for the top
    if (!g.hasPiece() && !g.over() && !pieceIn_) {
        bool sent = false;
        for (const Flight& fl : flights_) sent = sent || (fl.target == T_SPAWN && fl.a >= 0);
        if (!sent) preassemble(g, g.spawnIn());
    }
    if (g.over()) sendSpawnHome();
    if ((!g.hasPiece() || g.over()) && pieceIn_) {
        // the piece went away without locking (game over): its cubes go back
        for (Flight& fl : flights_)
            if (fl.target == T_PIECE) {
                int pi, si;
                const int side = fl.last.x < 0 ? -1 : 1;
                if (reserveSlot(side, pi, si) || reserveSlot(-side, pi, si)) {
                    fl.target = T_PILE; fl.a = pi; fl.b = si; fl.from = fl.last; fl.coast = true; fl.t = 0.f; fl.delay = 0.f;
                } else fl.a = -1;
            }
        if (lastPieceOk_)
            for (int j = 0; j < 4; j++)
                if (pieceArrived_[j]) sendHome(lastPiece_[j], lastPieceType_, 0.05f * j, 0.6f, 1.6f, true);
        pieceIn_ = false;
    }
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void RecycleUniverse::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.45f) v = h < 0.5f ? 1 : 3;
        else if (t.hasSong && !t.minor && t.brightness > 0.55f) v = h < 0.6f ? 0 : 2;
        else v = (int)(h * VARIANT_COUNT) % VARIANT_COUNT;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    }
    variant_ = v;
    rng_ = Rng((t.seed ? t.seed : 1) ^ 0x2EC7ull);
    if (seconds <= 0.f) palSet_ = false;
}

void RecycleUniverse::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy;
    level = std::clamp(level, 0, 2);
    (void)impact;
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
    lvDur_ = std::clamp(seconds, rising ? 1.5f : 3.f, 6.f);
}

// The drop: on the hit a wave leaves the well on both sides (see show()); the next ones, each bar, in render().
void RecycleUniverse::drop(float strength) {
    (void)strength;
    dropMode_ = true;
    hit_ = true;
}

void RecycleUniverse::dropEnd() {
    if (move_.to >= 0.f && move_.to < 4.f) return; // another one at once: the waves go on to it
    dropMode_ = false;                             // (those on their way go to their end)
}

void RecycleUniverse::refresh(float strength) { ripple(0.25f + 0.3f * strength, 0.5f); }

void RecycleUniverse::levelUp() { ripple(0.45f, 0.6f); }

vec2 RecycleUniverse::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints RecycleUniverse::hints() const {
    const Palette p = paletteOf(variant_);
    TransitionHints h;
    h.background = p.table;
    h.light = p.dark < 0.5f;
    h.ink = p.dark > 0.5f ? p.piece[0] : p.ink;
    h.accent = p.accent;
    h.styles = TS_REBUILD | TS_TILES | TS_LUMA;
    return h;
}

// =====================================================================================================
// Game events
// =====================================================================================================

void RecycleUniverse::onEvent(const GameEvent& ev, const Game& game) {
    if (fresh_) return; // the first frame takes the board as it is
    switch (ev.type) {
    case GameEvent::Spawn:
        if (pieceIn_) {
            // held: the old piece's cubes go back to the heaps
            for (Flight& fl : flights_)
                if (fl.target == T_PIECE) {
                    int pi, si;
                    const int side = fl.last.x < 0 ? -1 : 1;
                    if (reserveSlot(side, pi, si) || reserveSlot(-side, pi, si)) {
                        fl.target = T_PILE; fl.a = pi; fl.b = si; fl.from = fl.last; fl.coast = true; fl.t = 0.f; fl.delay = 0.f;
                        fl.dur = 0.5f;
                    } else fl.a = -1;
                }
            if (lastPieceOk_)
                for (int j = 0; j < 4; j++)
                    if (pieceArrived_[j]) sendHome(lastPiece_[j], lastPieceType_, 0.02f * j, 0.5f, 1.3f, true);
            pieceIn_ = false;
        }
        if (game.hasPiece()) assemblePiece(game, false);
        break;
    case GameEvent::Lock: {
        for (int k = 0; k < (int)ev.cells.size() && k < 4; k++) {
            const auto& c = ev.cells[k];
            const bool in = c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W;
            if (in) mirror_[c.y][c.x] = true;
            for (Flight& fl : flights_)
                if (fl.target == T_PIECE && fl.a == k) {
                    if (in) { fl.target = T_CELL; fl.a = c.x; fl.b = c.y; incoming_[c.y][c.x] = true; }
                    else {
                        int pi, si;
                        if (reserveSlot(fl.last.x < 0 ? -1 : 1, pi, si)) {
                            fl.target = T_PILE; fl.a = pi; fl.b = si; fl.from = fl.last; fl.coast = true; fl.t = 0.f; fl.delay = 0.f;
                        } else fl.a = -1;
                    }
                }
        }
        pieceIn_ = false;
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        const bool quadClear = ev.count >= 4;
        auto below = [&](int y) { // the cleared rows under this one
            int n = 0;
            for (int k = y + 1; k < Game::H; k++) n += rows[k];
            return n;
        };
        // each cube lifts out of its row and flies back to the heaps on its side
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H) continue;
            const vec3 w = layout::cellPos((float)c.x, (float)c.y);
            const float delay = 0.026f * (4.5f - std::fabs(c.x - 4.5f)) + (quadClear ? 0.03f * (Game::H - 1 - c.y) : 0.f);
            if (incoming_[c.y][c.x]) {
                for (Flight& fl : flights_)
                    if (fl.target == T_CELL && fl.a == c.x && fl.b == c.y) {
                        int pi, si;
                        const int side = c.x < 5 ? -1 : 1;
                        if (reserveSlot(side, pi, si) || reserveSlot(-side, pi, si)) {
                            fl.target = T_PILE; fl.a = pi; fl.b = si; fl.from = fl.last; fl.coast = true; fl.t = 0.f; fl.delay = 0.f;
                            fl.dur = 0.6f;
                        } else fl.a = -1;
                    }
                incoming_[c.y][c.x] = false;
            } else {
                sendHome(vec3(w.x - (c.x < 5 ? 0.001f : -0.001f), w.y, REST), c.type, delay,
                         0.7f, quadClear ? 0.5f : 0.15f, true, below(c.y));
            }
        }
        // compact like the game did (our view of the stack, the cubes still flying to it)
        int newY[Game::H];
        {
            bool nm[Game::H][Game::W] = {}, ni[Game::H][Game::W] = {};
            int dst = Game::H - 1;
            for (int y = Game::H - 1; y >= 0; y--) {
                newY[y] = -1;
                if (rows[y]) continue;
                std::memcpy(nm[dst], mirror_[y], sizeof(mirror_[y]));
                std::memcpy(ni[dst], incoming_[y], sizeof(incoming_[y]));
                newY[y] = dst;
                dst--;
            }
            std::memcpy(mirror_, nm, sizeof(mirror_));
            std::memcpy(incoming_, ni, sizeof(incoming_));
        }
        for (Flight& fl : flights_)
            if (fl.target == T_CELL && fl.b >= 0 && fl.b < Game::H && newY[fl.b] >= 0) fl.b = newY[fl.b];
        if (quadClear) ripple(0.7f, 0.5f, 0.75f);
        break;
    }
    case GameEvent::TopOut: {
        // the whole stack is recycled, from the top down
        int k = 0;
        std::vector<GameEvent::CellInfo> cs = ev.cells;
        std::sort(cs.begin(), cs.end(), [](const GameEvent::CellInfo& a, const GameEvent::CellInfo& b) { return a.y < b.y; });
        for (auto& c : cs) {
            if (c.y < 0 || c.y >= Game::H) continue;
            if (incoming_[c.y][c.x]) continue;
            const vec3 w = layout::cellPos((float)c.x, (float)c.y);
            sendHome(vec3(w.x, w.y, REST), c.type, 0.25f + 0.012f * k++, 0.8f, 1.8f, true);
        }
        for (Flight& fl : flights_)
            if (fl.target == T_CELL) {
                int pi, si;
                if (reserveSlot(fl.last.x < 0 ? -1 : 1, pi, si)) {
                    fl.target = T_PILE; fl.a = pi; fl.b = si; fl.from = fl.last; fl.coast = true; fl.t = 0.f; fl.delay = 0.f;
                } else fl.a = -1;
            }
        std::memset(mirror_, 0, sizeof(mirror_));
        std::memset(incoming_, 0, sizeof(incoming_));
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// Drawing
// =====================================================================================================

void RecycleUniverse::addCube(const vec3& p, float side, const vec3& up, const vec3& under, float split, float glow, float yaw,
                              float turn, float axis, int mask, float seed, float squash, bool piece) {
    if (side <= 0.02f) return;
    cubes_.push_back({{p.x, p.y, p.z, side}, {up.x, up.y, up.z, glow}, {under.x, under.y, under.z, split}, {yaw, turn, axis, (float)mask},
                      {seed, squash, piece ? 1.f : 0.f, 0.f}});
}

// The higher a cube stands, the more it takes its table's precious color (a blue glaze, gold, pale maple, a lamp's light).
static float rise(float z) { return smoothstepf(ON_TABLE + 0.35f, ON_TABLE + 3.1f, z); }
vec3 RecycleUniverse::toned(const vec3& c, float z) const { return lerp(c, pal_.high, pal_.tone * rise(z)); }
float RecycleUniverse::glowOf(float z) const { return pal_.glow * (0.02f + 0.85f * rise(z)); }

void RecycleUniverse::buildScene(const Game& g, bool bare) {
    const float bridgeA = 1.f - smoothstepf(0.f, 0.8f, bridge_.amount);
    auto maskOf = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };
    auto flat = [&](float x, float y, int mask, const vec3& col, float alpha, float fill) {
        if (alpha <= 0.003f) return;
        flat_.push_back({{x, y, 0.f, 0.5f}, {col.x, col.y, col.z, alpha}, {fill, (float)mask, 0.f, 0.f}, {}, {}});
    };
    // ---- The heaps.
    for (Pile& p : piles_)
        for (size_t i = 0; i < p.occ.size(); i++) {
            Occ& o = p.occ[i];
            if (o.state != FULL) continue;
            const Slot& s = p.slots[i];
            vec3 q = slotPos(p, (int)i);
            Show w = show(p, (int)i);
            float rot = s.rot;
            if (o.t < o.delay + o.dur) rot = lerpf(o.rotFrom, rot, ease(saturate((o.t - o.delay) / o.dur)));
            // back from the board: a moment in its piece's color, then it turns over to its heap's
            if (o.tintAge < 1.3f) {
                const float x = saturate((o.tintAge - 0.5f) / 0.65f);
                bool covered = false;
                for (size_t j = i + 1; j < p.occ.size() && !covered; j++)
                    covered = p.occ[j].state != EMPTY && p.slots[j].home.z > s.home.z + 0.5f && std::fabs(p.slots[j].home.x - s.home.x) < 1.2f &&
                              std::fabs(p.slots[j].home.y - s.home.y) < 1.2f;
                if (covered) {
                    const float k = smoothstepf(0.f, 1.f, x);
                    w.up = lerp(o.tint, w.up, k);
                    w.under = lerp(o.tint, w.under, k);
                } else {
                    const vec3 own = w.up;
                    w.up = lerp(o.tint, own, smoothstepf(0.85f, 1.f, x));
                    w.under = lerp(o.tint, own, smoothstepf(0.f, 0.15f, x));
                    w.turn = x > 0.f && x < 1.f ? PI * smooth(x) : 0.f;
                    q.z += 1.15f * std::sin(PI * x) * std::sin(PI * x);
                }
            }
            o.shown = q;
            o.rotShown = rot;
            // the setup: the heaps are rained in from above, bottom layer first; the teardown: they are lifted away,
            // the top first (the cubes shown in the air, the heaps themselves untouched)
            const float at = toneAt(p, (int)i, q.z);
            float a = bridgeA;
            {
                const float u = (float)i / std::max<size_t>(1, p.occ.size()) + 0.08f * (float)((i * 37 + p.side * 11) % 97) / 97.f;
                const float in = saturate((setup_ - 0.06f - 0.42f * u) / 0.16f);
                const float out = saturate((teardown_ - 0.36f - 0.45f * (1.08f - u)) / 0.16f);
                q.z += 12.f * ((1.f - in) * (1.f - in) + out * out);
                a *= smoothstepf(0.f, 0.5f, in) * (1.f - smoothstepf(0.4f, 1.f, out));
            }
            // it turns over away from the well
            const float lamp = glowOf(at);
            const float own = (1.f - w.lit) * (o.tintAge < 1.3f ? smoothstepf(0.5f, 1.15f, o.tintAge) : 1.f);
            w.up = lerp(w.up, toned(w.up, at), own);
            w.under = lerp(w.under, toned(w.under, at), own);
            addCube(q, a, w.up, w.under, 1.f, std::max(lamp, pal_.waveGlow * w.lit), rot, w.turn * p.side, PI * 0.5f, 0, (float)((i * 37 + (p.side + 1) * 11) % 97), 0.f, false);
        }
    // A break shows the table and its heaps alone (and the cubes moving between heaps): the rest is the game.
    // ---- The stack: cubes resting in the well, those of a piece welded (a hard drop squashes them a little as they land).
    for (int y = Game::HIDDEN; y < Game::H && !bare; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0 || incoming_[y][x]) continue;
            const vec3 w = layout::cellPos((float)x, y - g.rowOffset(y));
            const float age = c.flash > 0.f ? (1.f - c.flash) * Game::LOCK_FX_SECONDS : 9.f;
            const float z = lerpf(HOVER, REST, smoothstepf(0.f, 0.07f, age));
            const float sq = c.dropped && age < 0.25f ? 0.035f * (1.f - age / 0.25f) * smoothstepf(0.f, 0.05f, age) : 0.f;
            const int mask = maskOf(x, y, [&](int nx, int ny) {
                return nx >= 0 && nx < Game::W && ny >= 0 && ny < Game::H && !incoming_[ny][nx] && g.samePiece(x, y, nx, ny) &&
                       std::fabs(g.rowOffset(ny) - g.rowOffset(y)) < 0.01f;
            });
            const vec3 col = pieceCol(c.type);
            addCube(vec3(w.x, w.y, z), 1.f, col, col, 0.f, pal_.glowPiece, 0.f, 0.f, 0.f, mask, (float)((x * 7 + y * 13) % 97), sq, true);
        }
    // ---- The ghost (an outline over the well) and the piece, hovering.
    if (!bare) lastPieceOk_ = false;
    if (!bare && g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        const vec3 col = pieceCol(p.type);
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
                if (c[1] < Game::HIDDEN) continue;
                const vec3 w = layout::cellPos((float)c[0], (float)c[1]);
                flat(w.x, w.y, maskOf(c[0], c[1], inGhost), pal_.dark > 0.5f ? col : col * 0.8f, 0.95f, 0.13f);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (int k = 0; k < 4; k++) {
            const vec3 w = layout::cellPos(cells[k][0] + dx, cells[k][1] + dy);
            lastPiece_[k] = vec3(w.x, w.y, HOVER);
            if (!pieceIn_ || !pieceArrived_[k]) continue;
            if (cells[k][1] < Game::HIDDEN - 1) continue;
            const int mask = maskOf(cells[k][0], cells[k][1], [&](int nx, int ny) {
                for (int j = 0; j < 4; j++)
                    if (cells[j][0] == nx && cells[j][1] == ny) return pieceArrived_[j];
                return false;
            });
            addCube(lastPiece_[k], 1.f, col, col, 0.f, pal_.glowPiece, 0.f, 0.f, 0.f, mask, (float)(k * 29 % 97), 0.f, true);
        }
        // its cubes still coming (a fast fall, a hyperdrop): the piece's place outlined, where they are going
        if (pending_ > 0.003f) {
            auto inPiece = [&](int x, int y) {
                for (auto& c : cells)
                    if (c[0] == x && c[1] == y) return true;
                return false;
            };
            for (auto& c : cells) {
                if (c[1] < Game::HIDDEN - 1) continue;
                const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
                flat(w.x, w.y, maskOf(c[0], c[1], inPiece), col, 0.9f * pending_, 0.25f);
            }
        }
        lastPieceOk_ = true;
        lastPieceType_ = p.type;
    }
    // ---- Cubes on their way.
    for (Flight& fl : flights_) {
        if (fl.a < 0 || (bare && fl.target != T_PILE)) continue;
        const vec3 to = targetPos(fl, g);
        const float u = saturate((fl.t - fl.delay) / fl.dur);
        const float e = fl.coast ? easeOut(u) : (fl.path == 1 ? 0.5f - 0.5f * std::cos(PI * std::pow(u, 0.85f)) : fl.path == 2 ? ease2(u) : smooth(u));
        const float hump = 4.f * u * (1.f - u);
        vec3 q = lerp(fl.from, to, e);
        if (fl.path != 0 && !fl.coast) {
            const vec2 p = along(way(fl, to), e);
            q.x = p.x;
            q.y = p.y;
            if (fl.path == 1) { // low over the table, clear of the well's rim, each row at its own height
                const float over = TOP + 0.62f + 1.02f * fl.floor;
                q.z = std::max(lerpf(fl.from.z, over, smoothstepf(0.f, 0.12f, u)), lerpf(over, to.z, smoothstepf(0.6f, 1.f, e)));
            }
        }
        q.z += fl.arc * hump;
        fl.last = q;
        float rot = 0.f, a = 1.f;
        if (fl.target == T_PILE) {
            a = bridgeA;
            if (fl.a < (int)piles_.size() && fl.b < (int)piles_[fl.a].slots.size()) rot = piles_[fl.a].slots[fl.b].rot;
        }
        rot = lerpf(fl.rotFrom, rot, e);
        const bool home = fl.target == T_PILE;
        const bool turns = !home || (form_ == F_FIELD && fl.type >= 0); // (into the field: turned over on the way)
        float high = to.z, homeGlow = glowOf(to.z);
        vec3 toC = fl.type >= 0 ? pieceCol(fl.type) : fl.fromCol;
        if (home && turns && fl.a < (int)piles_.size() && fl.b < (int)piles_[fl.a].slots.size()) {
            const Show w = show(piles_[fl.a], fl.b);
            high = to.z - w.still;
            toC = lerp(toned(w.up, high), w.up, w.lit);
            homeGlow = std::max(glowOf(high), pal_.waveGlow * w.lit);
        }
        const float glow = lerpf(home ? pal_.glowPiece * (fl.type >= 0 ? 1.f : 0.f) : glowOf(fl.from.z), home ? homeGlow : pal_.glowPiece, e);
        addCube(q, a, turns ? lerp(fl.fromCol, toC, smoothstepf(0.85f, 1.f, u)) : toC, toC, 1.f, glow, rot, turns ? PI * smooth(u) : 0.f,
                PI * 0.5f, 0, (float)(((size_t)&fl - (size_t)flights_.data()) / sizeof(Flight) % 97), 0.f, true);
    }
    // ---- Previews: small pieces laid on the table.
    auto preview = [&](int type, vec2 center, float sc, float fade) {
        if (type < 0 || bare) return;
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
        const vec3 col = lerp(pal_.table, pieceCol(type), fade);
        for (auto& c : cells) {
            const float px = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, py = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            addCube(vec3(px, py, TOP + 0.4825f * sc), sc * bridgeA, col, col, 0.f, pal_.glowPiece * fade, 0.f, 0.f, 0.f, maskOf(c[0], c[1], inPiece),
                    (float)((c[0] * 7 + c[1] * 13 + type * 5) % 97), 0.f, true);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.3f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

void RecycleUniverse::drawInst(GLuint prog, const std::vector<Inst>& v, int count) {
    if (v.empty()) return;
    glUseProgram(prog);
    set4f(prog, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(prog, "uEye", EYE);
    set1f(prog, "uR", ROUND);
    glBindVertexArray(instVao_);
    glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Inst), v.data(), GL_STREAM_DRAW);
    glDrawElementsInstanced(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, nullptr, (GLsizei)v.size());
}

// The light and its maps, for the table and the cubes.
void RecycleUniverse::lightUniforms(GLuint p, float bridge) const {
    glUseProgram(p);
    const float ev = slow_;
    set3f(p, "uL", light_);
    // (the evening of the slow motion: a low, golden light, bluer shades)
    set3f(p, "uKey", lerp(pal_.key, vec3(pal_.key.x * 1.02f, pal_.key.y * 0.72f, pal_.key.z * 0.42f), ev));
    set3f(p, "uAmb", lerp(pal_.amb, vec3(pal_.amb.x * 0.8f, pal_.amb.y * 0.85f, pal_.amb.z * 1.1f), ev));
    set1f(p, "uSoft", pal_.soft);
    set4f(p, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(p, "uEye", EYE);
    set1f(p, "uTop", TOP);
    set1f(p, "uFloor", FLOOR);
    set4f(p, "uMapView", viewC_.x, viewC_.y, viewH_.x + 2.5f, viewH_.y + 2.5f);
    set1i(p, "uShadow", 0);
    set1i(p, "uSpread", 1);
    const bool low = gfx::effectsLow();
    set1i(p, "uTaps", low ? 4 : 16);
    set1i(p, "uSeek", low ? 3 : 8);
    set1i(p, "uRing", low ? 3 : 10);
    set1f(p, "uGlowAmt", std::max({pal_.glow, pal_.glowPiece, pal_.waveGlow}) > 0.001f ? 1.f : 0.f);
    set3f(p, "uVein", pal_.vein);
    set1f(p, "uStone", pal_.stone);
    set1f(p, "uBridge", bridge);
    set3f(p, "uBridgeCol", bridge_.color);
    set3f(p, "uBridgeInk", bridge_.ink);
}

// =====================================================================================================
// The HUD
// =====================================================================================================

// The HUD's plates (its lettering: hudLine, the host's).
void RecycleUniverse::drawHud(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    std::vector<float> v;
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? ugl::toLinear(r.color) : r.accent ? pal_.accent : pal_.table;
        const float a = std::min(1.f, r.alpha);
        const float q[6][6] = {{r.x, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y + r.h, c.x, c.y, c.z, a},
                               {r.x, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y + r.h, c.x, c.y, c.z, a}, {r.x, r.y + r.h, c.x, c.y, c.z, a}};
        for (auto& p : q) v.insert(v.end(), p, p + 6);
    }
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 6));
}

// The HUD in RECYCLE's lettering, by the host (text.hpp): Outfit, light and generous for names and numbers, small
// spaced capitals for labels, like the labels on a designer's storage boxes; plain ink on the table. (The palette is
// linear: the lettering, over the post now, takes it to sRGB.)
void RecycleUniverse::hudLine(const HudText& h, text::Line& out) {
    text::Font* light = text::font(FONT_LIGHT);
    text::Font* medium = text::font(FONT_MEDIUM);
    const float s = height_ / 1080.f;
    const float b = smoothstepf(0.3f, 0.95f, bridge_.amount);
    const vec3 ink = ugl::toSrgb(lerp(pal_.ink, bridge_.ink, b)), accent = ugl::toSrgb(lerp(pal_.accent, bridge_.ink, b));
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    // a run: its size and letter spacing in pixels, moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_UNIVERSE: {
        std::string name, var;
        text::splitUniverse(h.text, name, var);
        const float sz = base * 1.2f, vsz = base * 0.6f, gap = base * 0.7f, a = saturate(0.35f + h.alpha * 1.6f);
        out.add(text::titleCase(name), light, sz, ink, 0.02f, a);
        out.dy = -base * 0.1f;
        if (!var.empty()) {
            // the variant in small spaced capitals after a gap (the name's own spacing counts in it), its cap line
            // a third of the base under the name's
            text::Span& v = out.add(var, medium, vsz, ink, 0.34f, a * 0.75f);
            v.gap = (gap - 0.02f * sz) / vsz;
            v.dy = base * 0.22f + text::capHeight(medium) * vsz - (-base * 0.1f + text::capHeight(light) * sz);
        }
        break;
    }
    case HUD_SECTION: put(medium, h.text, base * 0.9f, base * 0.42f, ink, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(light, h.text, base * 1.15f, 0.f, ink, h.alpha * 1.3f, -base * 0.1f); break;
    case HUD_INFO: put(medium, h.text, base * 0.68f, base * 0.16f, ink, saturate(alpha * 1.2f) * 0.7f); break;
    case HUD_LABEL: put(medium, h.text, base * 0.66f, base * 0.4f, ink, saturate(alpha * 1.2f) * 0.62f); break;
    case HUD_VALUE: put(light, h.text, base * 1.12f, base * 0.04f, ink, alpha); break;
    case HUD_NOTICE: put(light, h.text, base * 1.1f, 0.f, accent, alpha); break;
    case HUD_KEY: put(medium, h.text, base * 0.8f, base * 0.1f, ink, alpha); break;
    case HUD_TOAST: put(medium, h.text, base * 1.25f, base * 0.5f, ink, alpha, -base * 0.15f); break;
    case HUD_TOAST_SUB: put(light, h.text, base * 0.95f, 0.f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(light, h.text, base * 1.25f, 0.f, ink, alpha, -base * 0.1f);
        else put(medium, h.text, base * 0.82f, base * 0.1f, h.accent ? accent : ink, alpha);
        break;
    default: put(medium, h.text, base * 0.78f, base * 0.06f, h.accent ? accent : ink, alpha); break;
    }
    // a line fading in or out as it did, blended in linear light over the table (its translucent ink lighter on a
    // light table, brighter on a dark one); light letters on the dark a touch bolder for the same reason
    const float li = ugl::luma(pal_.ink), lt = ugl::luma(pal_.table);
    const float si = std::pow(li, 1.f / 2.2f), st = std::pow(lt, 1.f / 2.2f);
    if (std::fabs(si - st) > 0.05f)
        for (text::Span& sp : out.spans) sp.alpha = saturate((std::pow(lerpf(lt, li, sp.alpha), 1.f / 2.2f) - st) / (si - st));
    out.look.weight = li > lt ? 0.008f : 0.f;
    // the post's dim and fade in, which the lettering was under
    out.alpha = (1.f - dimT_ * 0.5f) * fade_;
}

// =====================================================================================================
// Frame
// =====================================================================================================

void RecycleUniverse::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    {
        const Palette target = paletteOf(variant_);
        if (!palSet_) { basePal_ = target; palSet_ = true; }
        else lerpPalette(basePal_, target, 1.f - std::exp(-dt * 1.0f));
    }
    pal_ = basePal_;
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 0.9f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    const float rdt = f.paused ? 0.f : dt;                       // real time (the play: clears, new pieces)
    const float wdt = rdt * lerpf(1.f, 0.4f, slow_);              // the world's time (slower in slow motion)
    // the fall speed, from the piece's own motion in its first half second (the time the cubes take to come;
    // hard drops and new pieces left out)
    fallAge_ += rdt;
    {
        bool missing = false;
        if (pieceIn_ && game.hasPiece())
            for (bool a : pieceArrived_) missing = missing || !a;
        pending_ = missing ? 1.f : std::max(0.f, pending_ - rdt / 0.12f);
    }
    // (a break's blank board neither moves the piece nor brings the cubes: the stack stays as it is)
    if (!f.bare && game.hasPiece() && rdt > 0.f) {
        const float y = game.pieceVisualY(), dy = std::abs(y - fallY_);
        if (fallOk_ && dy < 2.f && fallAge_ < 0.5f) fallRate_ = lerpf(fallRate_, dy / rdt, 1.f - std::exp(-rdt * 1.5f));
        fallY_ = y;
        fallOk_ = true;
    } else if (!f.bare) fallOk_ = false;

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const bool song = music.hasSong;
    if (song) {
        if (music.beat < beat_ - 0.5 || music.beat > beat_ + 8.0) { // a jump in the song: the waves go with it
            const double jump = music.beat - beat_;
            hitBeat_ += jump;
            for (Wave& w : waves_) { w.start[0] += jump; w.start[1] += jump; }
        }
        beat_ = music.beat;
    } else beat_ += wdt * 2.0;
    move_.move(dropMode_, music, !game.over() || f.bare, f.paused ? 1e-5f : dt);
    if (dropMode_ && !song) dropMode_ = false;
    // the waves: on the hit, from the well, on both sides; then one a bar on each, the right two beats after the left,
    // two bars each way
    if (hit_) {
        hit_ = false;
        waves_.push_back({{beat_, beat_}, 0, 0, 1.9f, 3.4f});
        hitBeat_ = beat_;
        sent_ = 0;
    }
    while (dropMode_ && beat_ >= hitBeat_ + 4.0 * sent_ + 2.0) {
        const double b = hitBeat_ + 4.0 * sent_ + 2.0;
        const int n = sent_++ / 2, way = 1 + n % 3;
        waves_.push_back({{b, b + 2.0}, way, (n + 1) % 4, 4.f, 3.0f});
    }
    // (kept a good while after: a wave late on a cube holds the next one back)
    while (!waves_.empty() && beat_ > waves_.front().start[1] + 24.0) waves_.erase(waves_.begin());
    // (the hush before the hit; a light swell under the waves)
    still_ = approach(still_, dropMode_ ? 0.55f : 0.f, 0.8f, wdt);
    if (move_.how == DropMove::COMING) still_ = std::max(still_, move_.s);
    swell_ = approach(swell_, level_ == 2 ? 1.f : 0.f, 0.9f, wdt);

    if (!f.bare || fresh_) reconcile(game); // (the heaps are laid out on the first frame, even a bare one)

    // the field for a chorus and for a drop, ahead of it; the heaps otherwise
    const bool coming = move_.how == DropMove::COMING;
    const Form want = level_ == 2 || dropMode_ || coming || (!waves_.empty() && beat_ < waves_.back().start[1] + 9.5) ? F_FIELD : F_HEAPS;
    if (want != form_ && !piles_.empty() && !f.paused && !game.over())
        switchForm(want, want == F_HEAPS ? 2.6f : (coming ? std::clamp(move_.to - 0.35f, 0.7f, 2.4f) : 1.1f) * lerpf(1.f, 0.4f, coming ? slow_ : 0.f));

    // ---- The heaps get tidied: a cube goes from one to another, every bar.
    if (!f.paused && song && !piles_.empty()) {
        const double tick = std::floor(music.beat / 4.0 + 1e-4);
        if (lastTick_ < 0.0 || tick < lastTick_ - 4.0) lastTick_ = tick;
        if (tick > lastTick_) {
            lastTick_ = tick;
            if (form_ == F_HEAPS && lv_ > 0.5f && !coming) ripple(0.28f, 0.7f);
        }
    }

    // ---- Time.
    for (Pile& p : piles_)
        for (Occ& o : p.occ) {
            if (o.state != FULL) continue;
            o.t += wdt;
            o.hopT += wdt;
            o.tintAge += rdt;
        }
    for (Flight& fl : flights_) {
        fl.t += fl.realTime ? rdt : wdt;
        // a cube coming back takes the lowest free place of its heap (cubes were taken meanwhile): no cube left
        // hanging over a gap
        if (fl.target == T_PILE && fl.a >= 0 && fl.a < (int)piles_.size() && fl.t < fl.delay + 0.5f * fl.dur) {
            std::vector<Occ>& oc = piles_[fl.a].occ;
            for (int i = 0; i < fl.b && i < (int)oc.size(); i++)
                if (oc[i].state == EMPTY) {
                    oc[i].state = RESERVED;
                    oc[fl.b] = Occ{};
                    fl.b = i;
                    break;
                }
        }
    }
    // landed
    for (Flight& fl : flights_) {
        if (fl.t < fl.delay + fl.dur || fl.a < 0) continue;
        if (fl.target == T_SPAWN) { fl.t = fl.delay + fl.dur; continue; } // (waiting at the top for its piece)
        if (fl.target == T_PIECE) {
            if (fl.a >= 0 && fl.a < 4) pieceArrived_[fl.a] = true;
        } else if (fl.target == T_CELL) {
            if (fl.b >= 0 && fl.b < Game::H) incoming_[fl.b][fl.a] = false;
        } else if (fl.a < (int)piles_.size() && fl.b < (int)piles_[fl.a].occ.size()) {
            Occ& o = piles_[fl.a].occ[fl.b];
            o = Occ{};
            o.state = FULL;
            o.tint = fl.type >= 0 ? pieceCol(fl.type) : fl.fromCol;
            o.tintAge = form_ == F_FIELD ? 99.f : 0.f;
            o.rotShown = piles_[fl.a].slots[fl.b].rot;
        }
        fl.a = -1;
    }
    flights_.erase(std::remove_if(flights_.begin(), flights_.end(), [](const Flight& x) { return x.a < 0; }), flights_.end());

    // a heap left short while others were still coming (its cubes taken meanwhile): the last cube of the side goes over
    // to the gap, one after the other
    for (int side = -1; side <= 1; side += 2) {
        Pile *to = nullptr, *from = nullptr;
        int gap = -1, last = -1;
        bool busy = false;
        for (Pile& p : piles_) {
            if (p.side != side) continue;
            for (int i = 0; i < (int)p.occ.size(); i++) {
                const Occ& o = p.occ[i];
                if (o.state == EMPTY && !to) { to = &p; gap = i; }
                if (o.state == FULL) { from = &p; last = i; busy = busy || o.t < o.delay + 0.5f * o.dur; }
                busy = busy || o.state == RESERVED;
            }
        }
        if (busy || !to || !from || from < to || (from == to && last < gap)) continue;
        Occ o = from->occ[last];
        o.from = slotPos(*from, last);
        o.rotFrom = o.rotShown;
        o.t = 0.f;
        o.delay = 0.f;
        o.dur = from == to ? 0.5f : 0.7f;
        o.arc = from == to ? 0.6f : 1.4f;
        from->occ[last] = Occ{};
        to->occ[gap] = o;
    }

    // ---- The light: raking; lower for a drop and turning slowly about all along it; lower still in slow motion.
    {
        const float d = smoothstepf(0.f, 1.f, move_.s);
        const float b = dropMode_ ? (float)(beat_ - hitBeat_) : 0.f;
        sweep_ = approach(sweep_, dropMode_ ? std::sin(TAU * b / 40.f) : 0.f, 1.2f, wdt);
        const float turn = 0.30f * d - 0.75f * sweep_;
        const float reach = lerpf(lerpf(0.78f, 1.0f, d), 1.7f, slow_); // a shadow's length per unit of height
        const float c = std::cos(turn), s = std::sin(turn);
        light_ = normalize(vec3((SUN.x * c - SUN.y * s) * reach, (SUN.x * s + SUN.y * c) * reach, 1.f));
    }

    // ---- Geometry.
    cubes_.clear();
    flat_.clear();
    setup_ = f.setup;
    teardown_ = f.teardown;
    buildScene(game, f.bare);
    const float bridge = smoothstepf(0.f, 1.f, saturate(bridge_.amount));

    // ---- Shadows: the cubes along the light's rays.
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glViewport(0, 0, shadowW_, shadowH_);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(progShadow_);
    set3f(progShadow_, "uL", light_);
    set4f(progShadow_, "uMapView", viewC_.x, viewC_.y, viewH_.x + 2.5f, viewH_.y + 2.5f);
    drawInst(progShadow_, cubes_, meshN_);

    // ---- The heights and glows seen from above.
    spreadT_.bind();
    glClearColor(0.f, 0.f, 0.f, FLOOR);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawInst(progSpread_, cubes_, meshN_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, spreadT_.tex);
    if (std::max({pal_.glow, pal_.glowPiece, pal_.waveGlow}) > 0.001f) glGenerateMipmap(GL_TEXTURE_2D);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);

    // ---- The table's matter, when it changes.
    {
        const float now[8] = {pal_.table.x, pal_.table.y, pal_.table.z, pal_.vein.x, pal_.vein.y, pal_.stone, pal_.chips, 1.f};
        float far = 0.f;
        for (int i = 0; i < 8; i++) far = std::max(far, std::fabs(now[i] - matterOf_[i]));
        if (far > 1e-4f) {
            std::copy(now, now + 8, matterOf_);
            matterT_.bind();
            glDisable(GL_DEPTH_TEST);
            lightUniforms(progMatter_, 0.f);
            set2f(progMatter_, "uRes", (float)width_, (float)height_);
            set3f(progMatter_, "uTable", pal_.table);
            set1f(progMatter_, "uChips", pal_.chips);
            ugl::drawFullscreen();
        }
    }

    // ---- The table, the cubes.
    ms_.bind();
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    lightUniforms(progTable_, bridge);
    set2f(progTable_, "uRes", (float)width_, (float)height_);
    set3f(progTable_, "uTray", pal_.tray);
    set1f(progTable_, "uLamp", pal_.lamp);
    set1f(progTable_, "uGloss", pal_.tableGloss);
    set1i(progTable_, "uMatter", 2);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, matterT_.tex);
    glActiveTexture(GL_TEXTURE0);
    set1f(progTable_, "uGrain", pal_.grain);
    set1f(progTable_, "uWell", f.bare ? 0.f : 1.f); // a break: no well
    ugl::drawFullscreen();
    glEnable(GL_DEPTH_TEST);
    lightUniforms(progCube_, smoothstepf(0.2f, 0.9f, bridge));
    set1f(progCube_, "uWell", f.bare ? 0.f : 1.f);
    set1f(progCube_, "uGloss", pal_.gloss);
    set1f(progCube_, "uWood", pal_.wood);
    set1f(progCube_, "uWoodPiece", pal_.woodPiece);
    set1f(progCube_, "uSheer", pal_.sheer);
    drawInst(progCube_, cubes_, meshN_);

    // ---- The ghost, over the well.
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progFlat_);
    setMat(progFlat_, "uVP", vp_);
    set1f(progFlat_, "uLineW", std::max(1.2f, 2.f * height_ / 1080.f));
    set1f(progFlat_, "uBridge", smoothstepf(0.2f, 0.9f, bridge));
    set3f(progFlat_, "uBridgeInk", bridge_.ink);
    drawInst(progFlat_, flat_, 150); // (the top face alone)
    drawHud(f.bare ? std::vector<HudRect>{} : f.panels);
    fade_ = saturate(f.fade);
    glDisable(GL_BLEND);
    ms_.resolve(sceneT_);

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

const UniverseEntry& universe_recycle() {
    static const UniverseEntry e{
        "RECYCLE", "a table seen from above: pieces assembled from heaps of cubes, cleared rows recycled into them",
        [] { return std::unique_ptr<Universe>(new RecycleUniverse()); },
        // Rhythmic songs suit its waves best; it fits most songs.
        [](const SongLook& l) { return 0.8f + 0.25f * l.dynamics + 0.1f * l.density; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
