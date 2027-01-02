// SAKURA: a landscape in ink and wash, seen from a slow train, while the song plays.
//
// Cream paper; a sky, a far mountain, hills, water, a near bank with its trees, each going by at its own pace like a painted
// hand scroll. What stands in them is drawn once from the run's seed as the world loads (scenery.cpp, brush.cpp), and set out
// along the way by themes that change every forty seconds or so: a lake, terraces, a coast, bamboo, a hamlet, a gate in the
// water, a bridge, reeds. Sober inks and washes; the water takes the reflections.
//
// The drop is the cherry trees' season: they come into bloom from their boughs outward, the washes turn to clear colors,
// petals go by on the wind; after it they fall and the colors drain. The slow motion is its winter: snow, hardly a color.
// A cleared row is wiped by a brush, and a word of the mangas is lettered in the landscape.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "layout.hpp"
#include "worlds/sakura/sakura.hpp"
#include "worlds/sakura/shaders.hpp"
#include "worlds/registry.hpp"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

using namespace sakura;

namespace {

// Klee One SemiBold, Yuji Boku (the words', its katakana only), SIL Open Font License, see OFL-KleeOne.txt and OFL-YujiBoku.txt.
const unsigned char FONT_KLEE[] = {
#include "worlds/sakura/KleeOne-SemiBold.ttf.inc"
};
const unsigned char FONT_YUJI[] = {
#include "worlds/sakura/YujiBoku-Regular.ttf.inc"
};

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
float ease(float t) { t = saturate(t); return t * t * (3.f - 2.f * t); }
float rnd(uint64_t seed, int i, int k) { return (float)(splitmix64(seed ^ splitmix64((uint64_t)(int64_t)i * 31 + (uint64_t)k * 7919 + 1)) >> 40) / 16777216.f; }
int wrap(int i, int n) { const int m = i % n; return m < 0 ? m + n : m; }

// A paper and its inks: the paper, the ink; the washes as each looks laid full on that paper (the sky's, the green, the
// earth, the blue) and the body colors (the blossom, the gates), sober, then in the drop; the well's paper, its lines, the
// accent; the sun or the moon (x, y in shares of the half view, its radius, how red); the pieces (I O T S Z J L).
struct Look { const char* name; unsigned c[17]; float disc[4]; float night; unsigned piece[7]; };
const Look LOOKS[] = {
    {"LAKE", {0xf7f2e6, 0x22252b, 0xb4ccd6, 0x7c8c6c, 0xa08c70, 0x607a94, 0xe6c8c4, 0xb4604c,
                0x9ed2ee, 0x86b650, 0xc49460, 0x5592c8, 0xf68cb0, 0xe84828, 0xfaf6ec, 0x8c8878, 0xb83c34}, {0, 0, 0, 0}, 0.f,
     {0xa3c8ce, 0xecd186, 0xb696c4, 0xacc88d, 0xe0806d, 0x7990c0, 0xeba971}},
    {"MIST", {0xe6e2d8, 0x2a2826, 0xb2b0a6, 0x84867a, 0x94887a, 0x70767a, 0xd4c8c4, 0x8c5c50,
                   0x98bcc8, 0x94a864, 0xb08c60, 0x6088a4, 0xe88ca4, 0xd05038, 0xf0ece2, 0x84807a, 0xa43c30}, {0, 0, 0, 0}, 0.f,
     {0x94b8c2, 0xdcc384, 0xac97bc, 0xa3bd94, 0xd08878, 0x7f8fb8, 0xdca074}},
    {"SUNSET", {0xf9e9dc, 0x341418, 0xe89c84, 0x987868, 0xb07058, 0x94606c, 0xf4d4c8, 0xa83028,
             0xf8a488, 0xb89050, 0xd07848, 0xb04c68, 0xff9cac, 0xd8281c, 0xfdf4ea, 0xa07c70, 0xc02c20}, {0.72f, 0.02f, 2.3f, 1.f}, 0.f,
     {0x8cc4c8, 0xf0c870, 0xb88cc8, 0xa8c884, 0xe2705c, 0x7c8ccc, 0xf0a05c}},
    {"MOONLIGHT", {0x8ea2c4, 0x0c1226, 0x30487c, 0x3c5470, 0x4c5470, 0x2c4070, 0xa8b4d0, 0x784c68,
              0x283c80, 0x407c80, 0x7c6484, 0x2c4c98, 0xffb4d0, 0xd84c5c, 0x161e38, 0x6c80ac, 0xf0788c}, {0.70f, 0.50f, 1.5f, 0.f}, 1.f,
     {0x58bcd4, 0xe0b04c, 0xa884dc, 0x74c07c, 0xe06c64, 0x6c90e4, 0xf09850}},
    {"INDIGO", {0xf2f4f4, 0x10204c, 0x88a8d0, 0x5c80ac, 0x7c94b8, 0x3c5c98, 0xd8e0f0, 0x3c4c88,
            0x5890dc, 0x4c90b0, 0x8c9cc8, 0x2450b0, 0xf8a8c0, 0xd05068, 0xfafbfa, 0x7c8cb0, 0xc84060}, {0, 0, 0, 0}, 0.f,
     {0x84c6e0, 0xeccc80, 0xac94dc, 0x92ceb4, 0xe4808e, 0x6484d4, 0xeca670}},
};
constexpr int LOOK_COUNT = (int)(sizeof(LOOKS) / sizeof(LOOKS[0]));
constexpr float GONE_S = 0.34f;

enum Theme { LAKE, TERRACES, COAST, BAMBOOS, VILLAGE, GATES, BRIDGES, MARSH, THEMES };
constexpr float THEME_W = 52.f; // how long a theme lasts, in units of the near bank

// The paintings, shared by the world's copies alive at once.
std::weak_ptr<Scenery> g_painted;

} // namespace

// =====================================================================================================
// The song
// =====================================================================================================

void SakuraWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % LOOK_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        static const int LIGHT[3] = {0, 2, 4};
        if (t.hasSong && t.minor && t.brightness < 0.42f) v = 3;
        else if (t.hasSong && t.brightness < 0.4f && t.dynamics < 0.5f) v = 1;
        else v = LIGHT[(int)(h * 3) % 3];
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % LOOK_COUNT;
    }
    variant_ = v;
    const Look& l = LOOKS[v];
    static_assert(PIECE == 17, "a color a name");
    for (int i = 0; i < PIECE; i++) tgt_[i] = hex(l.c[i]);
    for (int i = 0; i < 7; i++) tgt_[PIECE + i] = hex(l.piece[i]);
    discTo_ = vec4(l.disc[0], l.disc[1], l.disc[2], l.disc[3]);
    nightTo_ = l.night;
    colorRate_ = seconds > 0.1f ? 2.5f / clampf(seconds, 0.5f, 3.f) : -1.f;
    if (colorRate_ < 0.f) {
        for (int i = 0; i < N; i++) cur_[i] = tgt_[i];
        night_ = nightTo_;
        disc_ = discTo_;
        seed_ = splitmix64(t.seed + 11);
        dice_ = Dice(t.seed);
    }
    if (!scenery_) paint();
}

void SakuraWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy;
    (void)impact;
    lvTo_ = (float)std::clamp(level, 0, 2);
    if (!hasLevel_ || seconds < 0.1f) lv_ = lvTo_;
    hasLevel_ = true;
    lvRate_ = 1.2f / clampf(seconds, 0.6f, 4.f);
}

TransitionHints SakuraWorld::hints() const {
    TransitionHints h;
    const bool night = ugl::luma(cur_[WELL_C]) < 0.4f;
    h.background = ugl::toLinear(night ? lerp(cur_[SKY0], cur_[WELL_C], 0.5f) : cur_[PAPER_C]);
    h.ink = ugl::toLinear(night ? cur_[PAPER_C] : cur_[INK_C]);
    h.accent = ugl::toLinear(cur_[ACCENT_C]);
    h.light = !night;
    h.styles = TS_INK | TS_CURTAIN | TS_TILES;
    return h;
}

// =====================================================================================================
// The landscape
// =====================================================================================================

int SakuraWorld::theme(float way) const {
    const int k = (int)std::floor(way / THEME_W + 0.5f);
    // (each round of the themes in an order of its own, never twice the same in a row)
    const int round = (int)std::floor((float)k / (float)THEMES), i = wrap(k, THEMES);
    int order[THEMES];
    for (int j = 0; j < THEMES; j++) order[j] = j;
    for (int j = THEMES - 1; j > 0; j--) std::swap(order[j], order[(int)(rnd(seed_, round, 100 + j) * (float)(j + 1)) % (j + 1)]);
    return order[i];
}

// A drawing on the page, its zero at (x, y). far: how much air before it; mirror: its reflection under y; bloom: how far
// it has come into blossom.
void SakuraWorld::put(const Drawing& d, float x, float y, float k, float far, float mirror, float bloom) {
    if (!d.tex[0]) return;
    V2 a = px(x + d.x0 * k, y + d.y0 * k), b = px(x + d.x1 * k, y + d.y1 * k);
    if (mirror > 0.f) { a.y = px(0, y - d.y0 * k).y; b.y = px(0, y - d.y1 * k * 0.72f).y; }
    if (b.x < 0.f || a.x > (float)width_ || std::max(a.y, b.y) < 0.f || std::min(a.y, b.y) > (float)height_) return;
    ugl::set4f(sceneProg_, "uRect", a.x, a.y, b.x, b.y);
    const float slow = 1.f - 0.45f * slow_;
    ugl::set4f(sceneProg_, "uAmount", inked_ * (1.f - 0.25f * slow_), washed_ * slow, bloom, far);
    ugl::set3f(sceneProg_, "uMirror", vec3(mirror, 0.10f / std::max(1.f, (d.x1 - d.x0) * k), time_));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, d.tex[0]);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, d.tex[1]);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void SakuraWorld::landscape(const Frame& f, GLuint fbo) {
    (void)f;
    const bool tall = layout::compact;
    const float W = viewH_.x, top = viewC_.y + viewH_.y, low = viewC_.y - viewH_.y;
    const float spring = flood_ * (1.f - slow_), h = tall ? 12.3f : -4.3f, near = tall ? std::min(-15.2f, low + 3.1f) : low + 2.75f, mid = tall ? -12.2f : h - 1.15f;
    const float kFar = tall ? 0.52f : 1.f, kMid = tall ? 0.74f : 1.f, kNear = tall ? 0.74f : 1.f;
    const vec3 paper = lerp(cur_[PAPER_C], lerp(cur_[PAPER_C], vec3(0.80f, 0.85f, 0.92f), 0.6f), slow_);
    auto takes = [&](const vec3& c) { // what a wash of this look takes of the paper's light
        auto one = [](float x, float p) { return clampf(-std::log(std::max(0.02f, x) / std::max(0.02f, p)), -0.4f, 3.f); };
        return vec3(one(c.x, cur_[PAPER_C].x), one(c.y, cur_[PAPER_C].y), one(c.z, cur_[PAPER_C].z));
    };
    auto of = [&](int i) { return lerp(cur_[SKY0 + i], cur_[SKY1 + i], spring); };
    glBindVertexArray(quadVao_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, grain_);
    // ---- the sky and the water
    glUseProgram(skyProg_);
    ugl::set1i(skyProg_, "uGrain", 2);
    ugl::set3f(skyProg_, "uPaper", paper);
    ugl::set3f(skyProg_, "uSky", takes(of(0)));
    ugl::set3f(skyProg_, "uWater", takes(lerp(of(0), of(3), 0.45f)));
    ugl::set3f(skyProg_, "uRed", of(5));
    ugl::set4f(skyProg_, "uDisc", viewC_.x + disc_.x * W, tall ? top - 3.4f : viewC_.y + disc_.y * viewH_.y, disc_.z * (tall ? 0.8f : 1.f), disc_.w);
    ugl::set4f(skyProg_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    const float way = (float)scroll_;
    ugl::set4f(skyProg_, "uMove", h, std::fmod(way * 0.07f, 88.f * 41.f), std::fmod(way * 0.5f, 2170.f), unit_);
    ugl::set3f(skyProg_, "uAmount", vec3(washed_ * (1.f - 0.3f * slow_), night_, std::max(1.f, h - low)));
    ugl::drawFullscreen();
    // ---- what goes by
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(quadVao_);
    glUseProgram(sceneProg_);
    ugl::set1i(sceneProg_, "uWashT", 0);
    ugl::set1i(sceneProg_, "uInkT", 1);
    ugl::set1i(sceneProg_, "uGrain", 2);
    ugl::set2f(sceneProg_, "uRes", (float)width_, (float)height_);
    ugl::set1f(sceneProg_, "uUnit", unit_);
    ugl::set3f(sceneProg_, "uPaper", paper);
    ugl::set3f(sceneProg_, "uInk", cur_[INK_C]);
    const vec3 take[3] = {takes(of(1)), takes(of(2)), takes(of(3))};
    glUniform3fv(ugl::U(sceneProg_, "uTake"), 3, &take[0].x);
    ugl::set3f(sceneProg_, "uRose", of(4));
    ugl::set3f(sceneProg_, "uRed", of(5));
    const Scenery& s = *scenery_;
    // (a test hook: one drawing alone, "kind index spring")
    static const char* sheet = std::getenv("REFALL_SAKURA_SHEET");
    if (sheet) {
        int k = 0, i = 0, pink = 0;
        float z = 1.f;
        std::sscanf(sheet, "%d %d %d %f", &k, &i, &pink, &z);
        const auto& list = s.of[std::clamp(k, 0, (int)Scenery::KINDS - 1)];
        if (!list.empty()) {
            const Scenery::Item& it = list[(size_t)wrap(i, (int)list.size())];
            const float x = -0.5f * (it.plain.x0 + it.plain.x1) * z, y = -0.5f * (it.plain.y0 + it.plain.y1) * z;
            put(it.plain, x, y, z, 0.f);
            if (pink) put(it.bloom, x, y, z, 0.f, 0.f, 1.f);
        }
        return;
    }
    auto pick = [&](Scenery::Kind k, int i, int salt) -> const Scenery::Item& { const auto& l = s.of[k]; return l[(size_t)(rnd(seed_, i, salt) * (float)l.size()) % l.size()]; };
    // a layer: places every `step` units, going by at `pace` of the near bank's; the drawing's own way along the road
    auto layer = [&](float pace, float step, float reach, float shift, auto&& draw) {
        const float at = way * pace;
        const int i0 = (int)std::floor((at - W - reach - shift) / step), i1 = (int)std::ceil((at + W + reach - shift) / step);
        for (int i = i0; i <= i1; i++) draw(i, (float)i * step + shift - at, ((float)i * step + shift) / pace);
    };
    const float sky = top - h;
    layer(0.10f, tall ? 7.f : 13.f, 10.f, 4.f, [&](int i, float x, float) { // clouds, high
        if (rnd(seed_, i, 1) < 0.30f) return;
        put(pick(Scenery::CLOUD, i, 2).plain, x + 3.f * rnd(seed_, i, 3), h + sky * (0.34f + 0.34f * rnd(seed_, i, 4)), kFar * (0.55f + 0.35f * rnd(seed_, i, 5)), 0.14f);
    });
    if (!s.of[Scenery::BIRDS].empty()) layer(0.13f, 60.f, 4.f, 14.f, [&](int i, float x, float) { put(s.of[Scenery::BIRDS][0].plain, x + 20.f * rnd(seed_, i, 6), h + sky * 0.62f, kFar * 0.9f, 0.1f); });
    layer(0.19f, 33.f * kFar, 24.f, 33.f * kFar * rnd(seed_, 0, 40), [&](int i, float x, float road) { // the far mountains
        const bool great = wrap(i + (int)(seed_ % 3), 3) == 0;
        if (!great && rnd(seed_, i, 41) < 0.22f) return; // (now and then nothing but the sky)
        const Drawing& d = pick(great ? Scenery::FUJI : Scenery::RANGE, i, 7).plain;
        const float y = h - 0.15f * kFar, far = great ? 0.06f : 0.22f;
        (void)road;
        put(d, x, y, kFar * 0.98f, far);
        put(d, x, h, kFar * 0.98f, 0.35f, 0.38f);
    });
    layer(0.26f, 15.f * (tall ? 0.6f : 1.f), 12.f, 7.f, [&](int i, float x, float) { // clouds low on the horizon, mist
        const float r = rnd(seed_, i, 8);
        if (r < 0.34f) put(pick(Scenery::CLOUD, i, 9).plain, x, h + 0.3f, kFar * (0.60f + 0.35f * rnd(seed_, i, 10)), 0.08f);
        else if (r < 0.62f) put(pick(Scenery::WISP, i, 9).plain, x, h + (1.2f + 3.2f * rnd(seed_, i, 11)) * kFar, kFar, 0.f);
    });
    layer(0.40f, 13.5f * kFar, 14.f, 2.f, [&](int i, float x, float road) { // the hills
        const int t = theme(road);
        if (t == GATES || t == COAST) return; // (the open sea)
        const Scenery::Item& it = t == TERRACES ? pick(Scenery::TERRACE, i, 12) : pick(Scenery::HILL, i, 12);
        const float k = kFar * (0.82f + 0.25f * rnd(seed_, i, 13));
        put(it.plain, x, h - 0.1f, k, 0.10f);
        if (bloom_ > 0.f) put(it.bloom, x, h - 0.1f, k, 0.10f, 0.f, bloom_);
        put(it.plain, x, h - 0.1f, k, 0.3f, 0.45f);
    });
    layer(0.55f, 12.f, 8.f, 5.f, [&](int i, float x, float) { // the light on the water
        const Scenery::Item& it = pick(Scenery::RIPPLE, i, 14);
        put(it.plain, x + 4.f * rnd(seed_, i, 15), h - 1.9f * kMid - (tall ? 7.f * rnd(seed_, i, 16) : 0.f), 0.75f, 0.25f);
    });
    layer(0.66f, 17.f * (tall ? 0.8f : 1.f), 10.f, 9.f, [&](int i, float x, float road) { // the far shore
        static const Scenery::Kind BY[THEMES][3] = {
            {Scenery::SPIT, Scenery::GROVE, Scenery::CHERRYSPIT}, {Scenery::HAMLET, Scenery::CHERRYSPIT, Scenery::GROVE}, {Scenery::ROCKS, Scenery::SPIT, Scenery::ROCKS},
            {Scenery::HAMLET, Scenery::GROVE, Scenery::CHERRYSPIT}, {Scenery::HAMLET, Scenery::CHERRYSPIT, Scenery::HAMLET}, {Scenery::GATE, Scenery::ROCKS, Scenery::CHERRYSPIT},
            {Scenery::BRIDGE, Scenery::CHERRYSPIT, Scenery::SPIT}, {Scenery::GROVE, Scenery::SPIT, Scenery::CHERRYSPIT}};
        const int t = theme(road);
        const Scenery::Item& it = pick(BY[t][wrap(i, 3)], i, 17);
        const float y = mid - 0.5f * rnd(seed_, i, 18), k = kMid * (0.86f + 0.2f * rnd(seed_, i, 19)), o = x + 3.f * (rnd(seed_, i, 20) - 0.5f);
        put(it.plain, o, y, k, 0.16f, 0.50f);
        if (bloom_ > 0.f && it.bloom.tex[0]) put(it.bloom, o, y, k, 0.16f, 0.50f, bloom_);
        put(it.plain, o, y, k, 0.03f);
        if (bloom_ > 0.f && it.bloom.tex[0]) put(it.bloom, o, y, k, 0.03f, 0.f, bloom_);
    });
    layer(0.82f, 13.f, 8.f, 1.f, [&](int i, float x, float) {
        const Scenery::Item& it = pick(Scenery::RIPPLE, i, 21);
        const float y = (tall ? mid : h) - (3.6f + 0.9f * rnd(seed_, i, 22)) * (tall ? 0.8f : 1.f);
        put(it.plain, x, y, 1.f, 0.05f);
        if (bloom_ > 0.f) put(it.bloom, x, y, 1.f, 0.f, 0.f, bloom_);
    });
    layer(1.f, 34.f * kNear, 22.f * kNear, 8.f, [&](int i, float x, float road) { // the near bank
        const int t = theme(road);
        const float k = kNear;
        if (t == TERRACES && wrap(i, 2) == 0) { put(pick(Scenery::PADDY, i, 23).plain, x, near - 1.9f * k, k, 0.f); return; }
        const Scenery::Item& it = pick(Scenery::BANK, i, 24);
        const float y = near;
        // one cherry tree at least on each bank, and what the place grows
        static const Scenery::Kind GROWS[THEMES][2] = {{Scenery::PINE, Scenery::REEDS}, {Scenery::BUSH, Scenery::PINE}, {Scenery::PINE, Scenery::PINE}, {Scenery::BAMBOO, Scenery::BUSH},
                                                       {Scenery::BUSH, Scenery::PINE}, {Scenery::PINE, Scenery::BUSH}, {Scenery::REEDS, Scenery::PINE}, {Scenery::REEDS, Scenery::REEDS}};
        const bool flip = rnd(seed_, i, 25) < 0.5f;
        const int spots[3] = {flip ? 6 : 2, flip ? 2 : 6, rnd(seed_, i, 26) < 0.5f ? 4 : flip ? 8 : 0};
        for (int j = 2; j >= 0; j--) {
            Scenery::Kind kind = j == 0 ? Scenery::CHERRY : GROWS[t][j - 1];
            if (tall && kind == Scenery::BAMBOO) kind = Scenery::REEDS;
            if (j == 2 && (kind == Scenery::PINE || rnd(seed_, i, 27) < 0.25f)) continue; // (few things at a time)
            const Scenery::Item& tree = pick(kind, i * 3 + j, 28);
            const V2 a = it.plain.at[(size_t)spots[j]];
            const float z = k * (0.90f + 0.16f * rnd(seed_, i * 3 + j, 29)), ty = y + (a.y - 0.42f) * k;
            put(tree.plain, x + a.x * k, ty, z, 0.f);
            if (bloom_ > 0.f && tree.bloom.tex[0]) put(tree.bloom, x + a.x * k, ty, z, 0.f, 0.f, bloom_);
        }
        put(it.plain, x, y, k, 0.f);
        if (bloom_ > 0.f) put(it.bloom, x, y, k, 0.f, 0.f, bloom_);
    });
}

// The petals of the drop, the snow of the slow motion, all behind the well.
void SakuraWorld::leave(const Frame& f) {
    (void)f;
    const float W = viewH_.x + 2.f, H = viewH_.y + 1.5f;
    auto turnRound = [](float x) { return x - std::floor(x); };
    const int n = layout::compact ? 100 : 220;
    const vec3 rose = cur_[ROSE1];
    for (int i = 0; i < n; i++) {
        const float here = saturate(petals_ * (float)n - (float)i);
        if (here <= 0.f) break;
        const float a = rnd(9, i, 1), b = rnd(9, i, 2), c = rnd(9, i, 3), near = 0.55f + 0.75f * c * c;
        const float x = (1.f - 2.f * turnRound(a + windT_ * (0.030f + 0.030f * b) * near)) * W, y = (1.f - 2.f * turnRound(b * 7.f + fallT_ * (0.030f + 0.018f * a) * near)) * H;
        const float sway = std::sin(time_ * (0.9f + b) + a * 40.f), r = (0.125f + 0.06f * a) * near * (layout::compact ? 0.9f : 1.f);
        const V2 m = px(viewC_.x + x + 0.35f * sway, viewC_.y + y + 0.2f * std::sin(time_ * 1.3f + c * 30.f));
        // (turning over as it goes: one of its axes seen short)
        const float ang = a * TAU + time_ * (b - 0.5f) * 2.2f + 0.5f * sway, over = 0.35f + 0.65f * std::fabs(std::cos(time_ * (1.1f + 1.3f * c) + b * 20.f)), R = r * unit_;
        const V2 u = polar(ang, R * 1.15f), v = polar(ang + PI * 0.5f, R * 1.15f * over), q[4] = {m - u - v, m + u - v, m + u + v, m - u + v};
        const float uv[8] = {-1, -1, -1, 1, 1, 1, 1, -1};
        // (its axis along u)
        const float ax[8] = {uv[1], uv[0], uv[7], uv[6], uv[5], uv[4], uv[3], uv[2]};
        quad(q, ax, lerp(rose, vec3(1.f), 0.10f + 0.45f * a), 0.95f * here, PETAL);
    }
    if (slow_ > 0.01f)
        for (int i = 0; i < n; i++) {
            const float a = rnd(10, i, 1), b = rnd(10, i, 2), c = rnd(10, i, 3), near = 0.5f + c;
            const float x = (1.f - 2.f * turnRound(a + snowT_ * 0.006f * (b - 0.3f))) * W + 0.5f * std::sin(snowT_ * (0.5f + 0.5f * b) + a * 30.f), y = (1.f - 2.f * turnRound(b * 5.f + snowT_ * 0.030f * near)) * H;
            const V2 m = px(viewC_.x + x, viewC_.y + y);
            const float R = (0.055f + 0.075f * c) * unit_, uv[8] = {-1, -1, 1, -1, 1, 1, -1, 1};
            const V2 q[4] = {{m.x - R, m.y - R}, {m.x + R, m.y - R}, {m.x + R, m.y + R}, {m.x - R, m.y + R}};
            quad(q, uv, vec3(1.f, 0.995f, 0.98f), 0.95f * slow_, FLAKE);
        }
}

// =====================================================================================================
// The words
// =====================================================================================================

namespace {
struct Said { const char* kana; int rows; }; // (the smallest count of rows it is for)
// Real ones, each for what happens: シュッ a swish, スパッ a clean cut, サッ a quick wipe, ピタッ a perfect fit, パッ at once,
// ヒラッ a flutter; サラサラ a stream or leaves, スーッ gliding off, ザーッ a rush of water, ヒュー the wind; ザザーッ a wave
// breaking, ゴォーッ a gale, ドーン a boom; ドドーン, ズドーン great ones, バーン a slam.
const Said SAID[] = {{"シュッ", 1}, {"スパッ", 1}, {"サッ", 1}, {"ピタッ", 1}, {"パッ", 1}, {"ヒラッ", 1}, {"サラサラ", 2}, {"スーッ", 2}, {"ザーッ", 2}, {"ヒュー", 2},
                     {"ザザーッ", 3}, {"ゴォーッ", 3}, {"ドーン", 3}, {"ドドーン", 4}, {"ズドーン", 4}, {"バーン", 4}, {"ヒラヒラ", 5}};
constexpr int SAYS = (int)(sizeof(SAID) / sizeof(SAID[0]));
std::vector<int> points(const char* s) {
    std::vector<int> c;
    for (const unsigned char* q = (const unsigned char*)s; q[0] && q[1] && q[2]; q += 3) c.push_back(((q[0] & 15) << 12) | ((q[1] & 63) << 6) | (q[2] & 63));
    return c;
}
bool smallKana(int cp) { return cp == 0x30C3 || cp == 0x30E5 || cp == 0x30A9; } // ッ ュ ォ
// the letters' places along the word, in ems from its start, and its length
float advance(int cp) { return smallKana(cp) ? 0.74f : 0.98f; }
float extent(const std::vector<int>& c) { float l = 0.f; for (int p : c) l += advance(p); return l; }
} // namespace

// rows: 1 to 4 cleared at once.
void SakuraWorld::say(int rows) {
    std::vector<int> can;
    for (int i = 0; i < SAYS; i++) if ((SAID[i].rows == std::min(rows, 4) || (SAID[i].rows == 5 && rows <= 2 && bloom_ > 0.5f)) && i != lastWord_) can.push_back(i);
    if (can.empty()) return;
    const int w = can[(size_t)dice_.to((int)can.size())];
    const bool tall = layout::compact;
    const float W = viewH_.x, top = viewC_.y + viewH_.y, low = viewC_.y - viewH_.y, n = extent(points(SAID[w].kana));
    static const float SIZE[5] = {0.f, 1.75f, 2.2f, 3.0f, 3.7f}, HOLD[5] = {0.f, 0.75f, 0.9f, 1.2f, 1.6f};
    Word next;
    next.text = SAID[w].kana;
    next.rows = std::clamp(rows, 1, 4);
    next.hold = HOLD[next.rows];
    next.slant = (dice_.u() < 0.5f ? -1.f : 1.f) * dice_.in(0.03f, 0.13f);
    // where the scenery is free: at the two sides of the columns; upright, over and under the game
    struct Area { float x0, y0, x1, y1; } areas[2];
    bool upright = true;
    if (tall) { areas[0] = {-W + 0.3f, 12.9f, W - 0.3f, top - 0.3f}; areas[1] = {-W + 0.3f, low + 0.3f, W - 0.3f, -10.9f}; upright = false; }
    else if (W > 14.2f) { areas[0] = {-W + 0.5f, -4.2f, -11.3f, 10.2f}; areas[1] = {11.3f, -4.2f, W - 0.5f, 11.4f}; }
    else { areas[0] = areas[1] = {5.9f, -11.8f, W - 0.3f, -4.6f}; }
    float best = -1e9f;
    int chosen = 0;
    for (int i = 0; i < 60; i++) {
        const int side = (lastSpot_ < 0 ? dice_.to(2) : i < 40 ? 1 - lastSpot_ : lastSpot_);
        const Area& r = areas[side];
        float size = SIZE[next.rows] * (i < 20 ? dice_.in(0.9f, 1.15f) : dice_.in(0.6f, 1.f)) * (tall ? 0.95f : 1.f);
        const float along = n * size, a = std::fabs(next.slant);
        float hw = (upright ? size * 0.55f : along * 0.5f) + a * (upright ? along * 0.5f : size * 0.5f), hh = (upright ? along * 0.5f : size * 0.55f) + a * (upright ? size * 0.5f : along * 0.5f);
        const float fit = std::min(1.f, std::min((r.x1 - r.x0) * 0.5f / hw, (r.y1 - r.y0) * 0.5f / hh));
        size *= fit; hw *= fit; hh *= fit;
        const float x = lerpf(r.x0 + hw, r.x1 - hw, dice_.u()), y = lerpf(r.y0 + hh, r.y1 - hh, dice_.u());
        const V2 p0 = px(x - hw, y + hh), p1 = px(x + hw, y - hh);
        float score = fit - 0.02f * (float)(i >= 40);
        for (const vec4& b : taken_) if (p0.x < b.z && p1.x > b.x && p0.y < b.w && p1.y > b.y) score -= 2.f;
        if (score > best + 0.01f) { best = score; next.x = x; next.y = y; next.size = size; next.upright = upright; chosen = side; }
        if (score > 0.97f) break;
    }
    if (best < -0.5f) return; // (no room)
    lastSpot_ = chosen;
    lastWord_ = w;
    if (word_.text) { old_ = word_; old_.t = std::max(old_.t, 0.5f); old_.hold = 0.f; old_.hurry = true; }
    word_ = next;
}

void SakuraWorld::drawWord(Word& w, float dt) {
    if (!w.text) return;
    w.t += dt;
    const std::vector<int> c = points(w.text);
    const float STEP = 0.065f, in = STEP * (float)c.size() + 0.10f, out = w.hurry ? saturate((w.gone += dt) / 0.28f) : saturate((w.t - in - w.hold) / 0.9f);
    if (out >= 1.f || bridge_.amount > 0.6f) { w.text = nullptr; return; }
    const float total = extent(c), a = (1.f - ease(out)) * (1.f - ease(bridge_.amount * 2.f));
    const float drift = 0.10f * (1.f - std::exp(-w.t * 1.2f));
    const V2 along = w.upright ? V2{std::sin(w.slant), -std::cos(w.slant)} : V2{std::cos(w.slant), std::sin(w.slant)};
    const V2 across = w.upright ? V2{std::cos(w.slant), std::sin(w.slant)} : V2{-std::sin(w.slant), std::cos(w.slant)}; // (right, or up)
    const V2 right = w.upright ? across : along, up = w.upright ? V2{} - along : across;
    const bool night = night_ > 0.5f;
    const vec3 ink = night ? vec3(0.95f, 0.97f, 1.f) : cur_[INK_C], back = night ? cur_[INK_C] : cur_[PAPER_C];
    const float heavy[5] = {0.f, 0.055f, 0.065f, 0.085f, 0.10f};
    for (int pass = 0; pass < 2; pass++) { // (its rim of paper, then its ink)
        float at = -total * 0.5f;
        for (size_t i = 0; i < c.size(); i++) {
            const float adv = advance(c[i]), mid = at + adv * 0.5f;
            at += adv;
            const float k = saturate((w.t - STEP * (float)i) / 0.11f);
            const Glyph* g = nullptr;
            for (const Glyph& q : glyphs_) if (q.cp == c[i]) g = &q;
            if (k <= 0.f || !g) continue;
            V2 o = V2{w.x, w.y} + along * (mid * w.size) + V2{drift * (w.upright ? 0.f : 1.f), -drift * (w.upright ? 1.f : 0.f)};
            if (smallKana(c[i])) o = o + (w.upright ? right * (0.13f * w.size) : up * (-0.10f * w.size));
            const float z = w.size * (1.f + 0.05f * std::sin((float)i * 2.4f + w.x)), hw = g->w * 0.5f * z, hh = g->h * 0.5f * z;
            // (the long vowel stands up in a column)
            const bool bar = w.upright && c[i] == 0x30FC;
            const V2 ex = bar ? up * -1.f : right, ey = bar ? right : up;
            const float cut = lerpf(-1.f, 1.f, 1.f - ease(k)); // drawn in from its top (a bar from its start)
            V2 q[4];
            float uv[8];
            auto corner = [&](int j, float x, float y) { const V2 b = o + ex * (x * hw) + ey * (y * hh); q[j] = px(b.x, b.y); uv[j * 2] = lerpf(g->u0, g->u1, x * 0.5f + 0.5f); uv[j * 2 + 1] = lerpf(g->v0, g->v1, 0.5f - y * 0.5f); };
            if (bar) { corner(0, -1, 1); corner(1, -cut, 1); corner(2, -cut, -1); corner(3, -1, -1); }
            else { corner(0, -1, 1); corner(1, 1, 1); corner(2, 1, cut); corner(3, -1, cut); }
            const float sharpness = g->oy * z * unit_, weight = heavy[w.rows] - 0.10f * out * out;
            if (pass == 0) quad(q, uv, back, 0.80f * a, GLYPH, sharpness * 0.5f, weight + 0.13f, -1.f, 0.f);
            else quad(q, uv, ink, 0.96f * a, GLYPH, sharpness, weight, 1.f, w.slant * 9.f);
        }
    }
}

void SakuraWorld::letters() {
    stbtt_fontinfo font;
    const int AW = 1024, AH = 1024, PAD = 14;
    static std::vector<unsigned char> atlas; // (worked out once: a tenth of a second)
    static std::vector<Glyph> known;
    const bool first = atlas.empty();
    if (first) atlas.assign((size_t)AW * AH, 0);
    if (first && stbtt_InitFont(&font, FONT_YUJI, stbtt_GetFontOffsetForIndex(FONT_YUJI, 0))) {
        const float em = 104.f, k = stbtt_ScaleForMappingEmToPixels(&font, em);
        int x = 1, y = 1, row = 0;
        std::vector<int> all;
        for (const Said& s : SAID) for (int cp : points(s.kana)) if (std::find(all.begin(), all.end(), cp) == all.end()) all.push_back(cp);
        for (int cp : all) {
            int w, h, ox, oy;
            unsigned char* b = stbtt_GetCodepointSDF(&font, k, cp, PAD, 128, 128.f / PAD, &w, &h, &ox, &oy);
            if (!b) continue;
            if (x + w + 1 > AW) { x = 1; y += row + 1; row = 0; }
            if (y + h < AH) {
                for (int r = 0; r < h; r++) std::memcpy(&atlas[(size_t)(y + r) * AW + x], b + r * w, (size_t)w);
                // (its size in ems; how many pixels of a letter one em high the whole distance spans: 255 / 128 of the padding)
                known.push_back({cp, (float)x / AW, (float)y / AH, (float)(x + w) / AW, (float)(y + h) / AH, (float)w / em, (float)h / em, 0.f, 255.f / 128.f * PAD / em});
            }
            x += w + 1;
            row = std::max(row, h);
            stbtt_FreeSDF(b, nullptr);
        }
    }
    glyphs_ = known;
    glGenTextures(1, &atlas_);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, AW, AH, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

// =====================================================================================================
// The page and the game
// =====================================================================================================

void SakuraWorld::quad(const V2* q, const float* uv, const vec3& c, float a, int kind, float p0, float p1, float p2, float p3) {
    static const int I[6] = {0, 1, 2, 0, 2, 3};
    auto byte = [](float x) { return (uint8_t)(saturate(x) * 255.f + 0.5f); };
    Vert t{0, 0, 0, 0, {p0, p1, p2, p3}, {byte(c.x), byte(c.y), byte(c.z), byte(a)}, (float)kind};
    for (int i : I) {
        t.x = q[i].x; t.y = q[i].y;
        if (uv) { t.u = uv[i * 2]; t.v = uv[i * 2 + 1]; }
        verts_.push_back(t);
    }
}
void SakuraWorld::rect(float x0, float y0, float x1, float y1, const vec3& c, float a, int kind) {
    const V2 q[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    quad(q, nullptr, c, a, kind);
}

// A line ruled by pen, its width breathing a little.
void SakuraWorld::rule(const V2& a, const V2& b, float w, uint64_t seed, float a0, const vec3& c) {
    const V2 d = b - a;
    const float l = len(d);
    if (l < 1.f) return;
    const V2 u = d * (1.f / l), n{-u.y, u.x};
    const int k = std::max(2, (int)(l / (26.f * s_)));
    V2 p0, p1;
    float h0 = 0.f;
    for (int i = 0; i <= k; i++) {
        const float s = l * (float)i / (float)k, h = std::max(0.5f, w * s_ * 0.5f * (1.f + 0.20f * wave(seed, s / (70.f * s_)))), e = h + 1.f;
        const V2 m = a + u * s + n * (0.30f * s_ * wave(seed + 5, s / (110.f * s_)));
        const V2 q0 = m + n * e, q1 = m - n * e;
        if (i) { const V2 q[4] = {p0, q0, q1, p1}; const float e0 = h0 + 1.f, uv[8] = {e0, 0, e, 0, -e, 0, -e0, 0}; quad(q, uv, c, a0, LINE, 0.5f * (h + h0)); }
        p0 = q0; p1 = q1; h0 = h;
    }
}

void SakuraWorld::card(float x0, float y0, float x1, float y1, float a, uint64_t seed) {
    const V2 p = px(x0, y1), q = px(x1, y0);
    rect(std::round(p.x), std::round(p.y), std::round(q.x), std::round(q.y), cur_[WELL_C], a, PAPER);
    const vec3 ink = night_ > 0.5f ? cur_[PAPER_C] : cur_[INK_C];
    const float o = 5.f * s_; // (the strokes run past the corners)
    rule({p.x - o, p.y}, {q.x + o, p.y}, 1.7f, seed, 0.9f, ink);
    rule({q.x, p.y - o}, {q.x, q.y + o}, 1.7f, seed + 1, 0.9f, ink);
    rule({q.x + o, q.y}, {p.x - o, q.y}, 1.7f, seed + 2, 0.9f, ink);
    rule({p.x, q.y + o}, {p.x, p.y - o}, 1.7f, seed + 3, 0.9f, ink);
}

// The sheets the game lies on: the well in its two rules, a card a piece, one for the score.
void SakuraWorld::page(const Frame& f) {
    using namespace layout;
    // the section's caption, in the grass: a slip of paper under it
    if (f.hudBoxes && f.hudBoxes->size() == f.hud.size() && bridge_.amount < 0.5f) {
        vec4 r(1e9f, 1e9f, -1e9f, -1e9f);
        for (size_t i = 0; i < f.hud.size(); i++) {
            const vec4& b = (*f.hudBoxes)[i];
            if ((f.hud[i].role != HUD_SECTION && f.hud[i].role != HUD_WORLD) || f.hud[i].text.empty() || b.z <= b.x) continue;
            r = vec4(std::min(r.x, b.x), std::min(r.y, b.y), std::max(r.z, b.z), std::max(r.w, b.w));
        }
        if (r.z > r.x) {
            const float m = 11.f * s_;
            slipW_ = slipW_ <= 0.f ? r.z : approach(slipW_, r.z, 6.f, f.dt);
            auto un = [&](float x, float y) { return V2{(x - (float)width_ * 0.5f) / unit_ + viewC_.x, ((float)height_ * 0.5f - y) / unit_ + viewC_.y}; };
            const V2 a = un(r.x - m, r.w + m), b = un(slipW_ + m, r.y - m);
            card(a.x, a.y, b.x, b.y, 0.80f, 0xF0);
        }
    }
    const float hw = PANE_HW + 0.05f, veil = night_ > 0.5f ? 0.80f : 0.86f;
    const vec3 ink = night_ > 0.5f ? cur_[PAPER_C] : cur_[INK_C];
    const float hh = compact ? 1.10f : 1.32f;
    card(HOLD_CENTER.x - hw, HOLD_CENTER.y - hh, HOLD_CENTER.x + hw, HOLD_CENTER.y + hh, veil, 0xA0);
    for (int i = 0; i < 3; i++) { const vec3 c = nextCenter(i); card(c.x - hw, c.y - hh, c.x + hw, c.y + hh, veil, 0xB0 + 8 * (uint64_t)i); }
    const float foot = std::max(SCORE_FOOT - 0.45f, viewC_.y - viewH_.y + 0.3f);
    card(SCORE_ANCHOR.x - hw - (compact ? 0.f : 0.25f), foot, SCORE_ANCHOR.x + hw + (compact ? 0.f : 0.25f), SCORE_ANCHOR.y + 0.55f, veil, 0xC0);
    card(GAUGE_CENTER.x - hw, GAUGE_CENTER.y - GAUGE_R - (compact ? 1.05f : 1.15f), GAUGE_CENTER.x + hw, GAUGE_CENTER.y + GAUGE_R + 0.30f, veil, 0xD0);
    // the well
    const V2 a = px(-5.f, 10.f), b = px(5.f, -10.f);
    const float m = 0.36f * unit_, x0 = std::round(a.x), y0 = std::round(a.y), x1 = std::round(b.x), y1 = std::round(b.y);
    rect(std::round(x0 - m), std::round(y0 - m), std::round(x1 + m), std::round(y1 + m), cur_[WELL_C], 1.f, PAPER);
    const float w = std::max(1.f, std::round(s_));
    for (int i = 1; i < 10; i++) { const float x = std::round(px((float)i - 5.f, 0.f).x); rect(x, y0, x + w, y1, cur_[LINE_C], 0.30f); }
    for (int i = 1; i < 20; i++) { const float y = std::round(px(0.f, (float)i - 10.f).y); rect(x0, y, x1, y + w, cur_[LINE_C], 0.30f); }
    const float h = 1.5f * s_, o = 9.f * s_;
    rule({x0 - h, y0 - h}, {x1 + h, y0 - h}, 3.2f, 0xE0, 1.f, ink);
    rule({x1 + h, y0 - 2.f * h}, {x1 + h, y1 + 2.f * h}, 3.4f, 0xE1, 1.f, ink);
    rule({x1 + h, y1 + h}, {x0 - h, y1 + h}, 3.6f, 0xE2, 1.f, ink);
    rule({x0 - h, y1 + 2.f * h}, {x0 - h, y0 - 2.f * h}, 3.2f, 0xE3, 1.f, ink);
    rule({x0 - m - o, y0 - m}, {x1 + m + o, y0 - m}, 1.7f, 0xE4, 0.95f, ink);
    rule({x1 + m, y0 - m - o}, {x1 + m, y1 + m + o}, 1.7f, 0xE5, 0.95f, ink);
    rule({x1 + m + o, y1 + m}, {x0 - m - o, y1 + m}, 1.7f, 0xE6, 0.95f, ink);
    rule({x0 - m, y1 + m + o}, {x0 - m, y0 - m - o}, 1.7f, 0xE7, 0.95f, ink);
}

vec3 SakuraWorld::pieceInk(int type, float k) const {
    const vec3 own = cur_[PIECE + std::clamp(type, 0, 6)];
    return k > 0.f ? ugl::toSrgb(blockColor(ugl::toLinear(own), type, k)) : own;
}

// A cell, in pixels. drop: how far it has gone to its color in the drop: the new pigment let into the old (shaders.hpp).
// A cell's links (shaders.hpp, block()): the sides where its piece goes on (on: has one there), the corners in the open.
template <class On, class Full> static int linkMask(On on, Full full) {
    static const int SIDE[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}}, CORNER[4][2] = {{0, 2}, {1, 2}, {1, 3}, {0, 3}};
    int m = 0;
    for (int i = 0; i < 4; i++) if (on(SIDE[i][0], SIDE[i][1])) m |= 1 << i;
    for (int i = 0; i < 4; i++) {
        const int *u = SIDE[CORNER[i][0]], *v = SIDE[CORNER[i][1]];
        if (!full(u[0], u[1]) && !full(v[0], v[1])) m |= 16 << i;
    }
    return m;
}
static int linksOf(const int (*cells)[2], int i) {
    auto on = [&](int dx, int dy) {
        for (int j = 0; j < 4; j++) if (cells[j][0] == cells[i][0] + dx && cells[j][1] == cells[i][1] + dy) return true;
        return false;
    };
    return linkMask(on, on);
}
void SakuraWorld::cell(float l, float t, float r, float b, int type, float drop, float a, int seed, float wipe, int links) {
    if (a <= 0.002f) return;
    const float turn = dropturn::of(dropBlocks_, std::clamp(type, 0, 6), drop);
    const V2 q[4] = {{l, t}, {r, t}, {r, b}, {l, b}};
    static const float uv[8] = {0, 0, 1, 0, 1, 1, 0, 1};
    quad(q, uv, pieceInk(type, drop), a, BLOCK + 16 * links, r - l, (float)(seed % 97), turn, wipe);
}
void SakuraWorld::cellAt(float x, float y, int type, float drop, float a, int seed, float wipe, int links) {
    const vec3 p = layout::cellPos(x, y);
    const V2 q0 = px(p.x - 0.5f, p.y + 0.5f), q1 = px(p.x + 0.5f, p.y - 0.5f);
    cell(std::round(q0.x), std::round(q0.y), std::round(q1.x), std::round(q1.y), type, drop, a, seed, wipe, links);
}

void SakuraWorld::preview(const Game& g, int type, const vec3& c, float scale, float a) {
    if (type < 0) return;
    Piece p{type, 0, 0, 0};
    int cells[4][2];
    g.pieceCells(p, cells);
    float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
    for (auto& q : cells) {
        x0 = std::min(x0, (float)q[0]); x1 = std::max(x1, (float)q[0] + 1.f);
        y0 = std::min(y0, (float)q[1]); y1 = std::max(y1, (float)q[1] + 1.f);
    }
    const float S = std::round(unit_ * scale);
    const V2 m = px(c.x, c.y);
    const float l = std::round(m.x - 0.5f * (x1 - x0) * S), t = std::round(m.y - 0.5f * (y1 - y0) * S);
    for (int i = 0; i < 4; i++) {
        const int* q = cells[i];
        const float x = l + ((float)q[0] - x0) * S, y = t + ((float)q[1] - y0) * S;
        cell(x, y, x + S, y + S, type, dropLoose(), a, type * 13 + q[0] * 5, 0.f, linksOf(cells, i));
    }
}

void SakuraWorld::board(const Game& g) {
    const float br = ease(bridge_.amount);
    const vec3 ink = lerp(night_ > 0.5f ? cur_[PAPER_C] : cur_[INK_C], ugl::toSrgb(bridge_.ink), br);
    auto seedOf = [](int type, int x) { return type * 13 + x * 5; };
    if (g.hasPiece() && !g.over()) {
        Piece gp = g.piece();
        gp.y = g.ghostY();
        if (gp.y > g.piece().y) { // where it would land: a dashed line round a faint grey
            int c[4][2];
            g.pieceCells(gp, c);
            auto in = [&](int x, int y) {
                for (auto& q : c) if (q[0] == x && q[1] == y) return true;
                return false;
            };
            const float t = std::max(1.f, std::round(0.045f * unit_)), dash = unit_ / 6.f;
            for (auto& q : c) {
                if (q[1] < 0) continue;
                const vec3 p = layout::cellPos((float)q[0], (float)q[1]);
                const V2 a = px(p.x - 0.5f, p.y + 0.5f), b = px(p.x + 0.5f, p.y - 0.5f);
                const float l = std::round(a.x), u = std::round(a.y), r = std::round(b.x), d = std::round(b.y);
                rect(l, u, r, d, ink, 0.10f);
                for (int k = 0; k < 3; k++) { // (three dashes a side, half a gap at each end: they meet evenly from cell to cell)
                    const float s0 = std::round(((float)k * 2.f + 0.45f) * dash), s1 = std::round(((float)k * 2.f + 1.55f) * dash);
                    if (!in(q[0], q[1] - 1)) rect(l + s0, u, l + s1, u + t, ink, 0.78f);
                    if (!in(q[0], q[1] + 1)) rect(l + s0, d - t, l + s1, d, ink, 0.78f);
                    if (!in(q[0] - 1, q[1])) rect(l, u + s0, l + t, u + s1, ink, 0.78f);
                    if (!in(q[0] + 1, q[1])) rect(r - t, u + s0, r, u + s1, ink, 0.78f);
                }
            }
        }
    }
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float at = (float)y - g.rowOffset(y);
            auto on = [&](int dx, int dy) {
                const int nx = x + dx, ny = y + dy;
                return nx >= 0 && nx < Game::W && ny >= 0 && ny < Game::H && g.samePiece(x, y, nx, ny) && std::fabs(g.rowOffset(ny) - g.rowOffset(y)) < 1e-3f;
            };
            auto full = [&](int dx, int dy) { // (a row still coming down does not touch the ones under it)
                const int nx = x + dx, ny = y + dy;
                return nx < 0 || nx >= Game::W || ny >= Game::H || (ny >= 0 && g.cell(nx, ny).type >= 0 && std::fabs(g.rowOffset(ny) - g.rowOffset(y)) < 1e-3f);
            };
            cellAt((float)x, at, c.type, dropAt(x, y), Game::shown(at), seedOf(c.type, x), 0.f, linkMask(on, full));
        }
    for (Gone& o : gone_) {
        o.drop = thrownAt(o.drop);
        if (o.kind == 1) { cellAt((float)o.x, (float)o.y, o.type, o.drop, (1.f - smoothstepf(0.f, 0.7f, o.t)) * Game::shown((float)o.y), seedOf(o.type, o.x)); continue; }
        // the brush goes along the row
        const float k = saturate((o.t - 0.014f * (float)o.x) / (GONE_S - 0.14f));
        if (k < 1.f) cellAt((float)o.x, (float)o.y, o.type, o.drop, 1.f, seedOf(o.type, o.x), std::max(0.001f, k));
    }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        const float dx = g.pieceVisualX() - (float)p.x, dy = g.pieceVisualY() - (float)p.y;
        for (int i = 0; i < 4; i++) if (cells[i][1] >= 0) cellAt((float)cells[i][0] + dx, (float)cells[i][1] + dy, p.type, dropLoose(), 1.f, seedOf(p.type, cells[i][0]), 0.f, linksOf(cells, i));
    }
    preview(g, g.holdType(), layout::HOLD_CENTER, layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f);
    for (int i = 0; i < 3; i++) preview(g, g.next(i), layout::nextCenter(i), layout::previewScale(i), 1.f);
}

void SakuraWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    if (ev.type == GameEvent::Clear) {
        std::vector<int> rows;
        for (auto& c : ev.cells) {
            if (c.x < 0 || c.x >= Game::W || c.y < 0 || c.y >= Game::H) continue;
            if (std::find(rows.begin(), rows.end(), c.y) == rows.end()) rows.push_back(c.y);
            gone_.push_back({c.x, c.y, std::clamp(c.type, 0, 6), 0.f, 0, dropAt(c.x, c.y)});
        }
        if (!rows.empty()) say((int)rows.size());
    } else if (ev.type == GameEvent::TopOut) {
        over_ = 0.f;
        for (auto& c : ev.cells)
            if (c.x >= 0 && c.x < Game::W && c.y >= 0 && c.y < Game::H) gone_.push_back({c.x, c.y, std::clamp(c.type, 0, 6), -0.3f - 0.05f * (float)(c.y - Game::HIDDEN), 1, dropAt(c.x, c.y)});
    }
}

HudInk SakuraWorld::hudInk(const HudText& h) {
    (void)h;
    HudInk i;
    const bool night = night_ > 0.5f;
    i.pale = night ? lerp(cur_[PAPER_C], vec3(1.f), 0.6f) : cur_[PAPER_C];
    i.deep = cur_[INK_C];
    i.accent = cur_[ACCENT_C];
    return i;
}

void SakuraWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* klee = text::font(FONT_KLEE);
    const float base = h.scale * 12.f;
    float size = 0.95f, track = 0.02f, a = h.alpha;
    const bool night = night_ > 0.5f;
    const vec3 ink = night ? lerp(cur_[PAPER_C], vec3(1.f), 0.6f) : cur_[INK_C];
    vec3 c = h.accent ? cur_[ACCENT_C] : ink;
    switch (h.role) {
    case HUD_WORLD: track = 0.10f; a = 0.4f + h.alpha * 1.5f; break;
    case HUD_SECTION: size = 1.05f; track = 0.10f; a = 0.4f + h.alpha * 1.5f; break;
    case HUD_TITLE: size = 1.1f; a *= 1.6f; break;
    case HUD_INFO: a *= 1.3f; break;
    case HUD_LABEL: size = 0.84f; track = 0.12f; a *= 1.3f; break;
    case HUD_VALUE: size = 1.2f; break;
    case HUD_TOAST: size = 1.25f; c = cur_[ACCENT_C]; break;
    default: break;
    }
    out.add(h.role == HUD_TITLE || h.role == HUD_VALUE ? h.text : text::upper(h.text), klee, base * size, c, track, saturate(a));
    out.look.halo = night ? cur_[WELL_C] : cur_[PAPER_C];
    out.look.haloA = 0.8f;
    out.look.haloW = 0.12f;
    out.alpha = 1.f - smoothstepf(0.3f, 0.8f, bridge_.amount);
}

// =====================================================================================================
// Frame
// =====================================================================================================

void SakuraWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.8f, dt);
    dim_ = approach(dim_, f.paused ? 1.f : f.dim ? 0.6f : 0.f, 3.f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += wdt;
    lv_ = approach(lv_, lvTo_, lvRate_, dt);
    if (over_ >= 0.f && !f.bare) {
        if (!game.over()) {
            over_ = -1.f;
            gone_.erase(std::remove_if(gone_.begin(), gone_.end(), [](const Gone& g) { return g.kind == 1; }), gone_.end());
        } else over_ += dt;
    }
    if (colorRate_ > 0.f) {
        const float k = 1.f - std::exp(-dt * colorRate_);
        for (int i = 0; i < N; i++) cur_[i] = lerp(cur_[i], tgt_[i], k);
        night_ += (nightTo_ - night_) * k;
        disc_ = vec4(lerpf(disc_.x, discTo_.x, k), lerpf(disc_.y, discTo_.y, k), lerpf(disc_.z, discTo_.z, k), lerpf(disc_.w, discTo_.w, k));
    }
    for (Gone& g : gone_) g.t += dt * clearPace_;
    gone_.erase(std::remove_if(gone_.begin(), gone_.end(), [](const Gone& g) { return g.t >= (g.kind ? 0.75f : GONE_S); }), gone_.end());

    // ---- The season. A few petals come ahead of the drop; the trees open on its hit; after it all drains in some seconds.
    const bool in = (music.hasSong ? music.inDrop : dropOn_) && over_ < 0.f;
    const float soon = !in && music.toDrop >= 0.f && music.toDrop < 3.f ? 1.f - music.toDrop / 3.f : 0.f;
    if (!f.paused) {
        flood_ = in ? std::min(1.f, flood_ + dt / 0.45f) : std::max(0.f, flood_ - wdt / 5.5f);
        bloom_ = in ? bloom_ + (1.f - bloom_) * (1.f - std::exp(-dt * 4.2f)) : std::max(0.f, bloom_ - wdt / 6.5f);
        petals_ = in ? approach(petals_, 1.f, 2.4f, wdt) : std::max(0.06f * soon, petals_ - wdt / 8.f);
    }
    wind_ = approach(wind_, in ? 1.f : 0.45f + 0.3f * soon, 1.5f, wdt);
    windT_ += wdt * wind_ * 1.6f;
    fallT_ += wdt * (0.7f + 0.5f * wind_);
    snowT_ += f.paused ? 0.f : dt;
    scroll_ += (double)(wdt * (1.15f + 0.45f * ease(flood_)));
    // (the ink first, then the washes, as the world comes; the other way as it goes)
    inked_ = ease((f.setup - 0.05f) / 0.45f) * (1.f - ease((f.teardown - 0.45f) / 0.5f));
    washed_ = ease((f.setup - 0.35f) / 0.6f) * (1.f - ease(f.teardown / 0.6f)) * (0.74f + 0.10f * lv_ + 0.16f * ease(flood_));

    // ---- Where letters stand, this frame.
    taken_.clear();
    if (f.hudBoxes && f.hudBoxes->size() == f.hud.size())
        for (size_t i = 0; i < f.hud.size(); i++) {
            const vec4& b = (*f.hudBoxes)[i];
            const float m = 8.f * s_;
            if (!f.hud[i].text.empty() && b.z > b.x) taken_.push_back(vec4(b.x - m, b.y - m, b.z + m, b.w + m));
        }

    if (disc_.z > 0.1f) { // (nor over the sun or the moon)
        const V2 c = px(viewC_.x + disc_.x * viewH_.x, layout::compact ? viewC_.y + viewH_.y - 3.4f : viewC_.y + disc_.y * viewH_.y);
        const float r = disc_.z * unit_;
        taken_.push_back(vec4(c.x - r, c.y - r, c.x + r, c.y + r));
    }

    // ---- Draw.
    landscape(f, fbo);
    verts_.clear();
    leave(f);
    if (!f.bare) { drawWord(old_, f.paused ? 0.f : dt); drawWord(word_, f.paused ? 0.f : dt); page(f); }
    if (bridge_.amount > 0.001f) rect(0, 0, (float)width_, (float)height_, ugl::toSrgb(bridge_.color), ease(bridge_.amount));
    if (!f.bare) board(game);
    for (const HudRect& r : f.panels) rect(r.x, r.y, r.x + r.w, r.y + r.h, r.custom ? r.color : r.accent ? cur_[ACCENT_C] : cur_[WELL_C], std::min(1.f, r.alpha));
    if (dim_ > 0.004f) rect(0, 0, (float)width_, (float)height_, night_ > 0.5f ? cur_[WELL_C] : cur_[PAPER_C], 0.55f * dim_);
    if (f.fade < 0.999f) rect(0, 0, (float)width_, (float)height_, vec3(0.f), 1.f - saturate(f.fade));
    flush();
    glDisable(GL_BLEND);
}

void SakuraWorld::flush() {
    if (verts_.empty()) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(pageProg_);
    ugl::set2f(pageProg_, "uRes", (float)width_, (float)height_);
    ugl::set1i(pageProg_, "uGrain", 2);
    ugl::set1i(pageProg_, "uFont", 0);
    ugl::set3f(pageProg_, "uInk", night_ > 0.5f ? cur_[WELL_C] * 0.5f : cur_[INK_C]);
    ugl::set3f(pageProg_, "uPaper", cur_[WELL_C]);
    const vec3 b = ugl::toSrgb(bridge_.ink);
    ugl::set4f(pageProg_, "uBridge", b.x, b.y, b.z, ease(bridge_.amount));
    dropturn::from(pageProg_, dropBlocks_, [&](int i, float k) { return pieceInk(i, k); });
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, grain_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts_.size() * sizeof(Vert)), verts_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts_.size());
    glBindVertexArray(0);
    verts_.clear();
}

// The paper: its fine grain (r), a finer wash (g), a broad one (b), plain dice (a); it repeats.
static GLuint makeGrain() {
    const int S = 256;
    std::vector<uint8_t> t((size_t)S * S * 4);
    auto lattice = [](int x, int y, int period, uint64_t k) { return (float)(splitmix64((uint64_t)(wrap(x, period) * 733 + wrap(y, period)) * 7919 + k * 104729) >> 40) / 16777216.f; };
    auto noise = [&](float x, float y, int period, uint64_t k) {
        const float ix = std::floor(x), iy = std::floor(y);
        float u = x - ix, v = y - iy;
        u = u * u * (3 - 2 * u);
        v = v * v * (3 - 2 * v);
        const int i = (int)ix, j = (int)iy;
        return lerpf(lerpf(lattice(i, j, period, k), lattice(i + 1, j, period, k), u), lerpf(lattice(i, j + 1, period, k), lattice(i + 1, j + 1, period, k), u), v);
    };
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            const float u = (float)x / S, v = (float)y / S;
            auto fbm = [&](int from, uint64_t k) {
                float s = 0, a = 0.5f, w = 0;
                for (int o = 0; o < 5; o++) { const int p = from << o; s += a * noise(u * (float)p, v * (float)p, p, k + (uint64_t)o); w += a; a *= 0.5f; }
                return s / w;
            };
            const float n[4] = {0.55f * noise(u * 128.f, v * 128.f, 128, 1) + 0.25f * noise(u * 40.f, v * 90.f, 360, 2) + 0.2f * lattice(x, y, S, 3), fbm(16, 20), 0.5f + 1.6f * (fbm(4, 40) - 0.5f), lattice(x, y, S, 60)};
            for (int c = 0; c < 4; c++) t[((size_t)y * S + x) * 4 + c] = (uint8_t)(saturate(n[c]) * 255.f + 0.5f);
        }
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    return id;
}

bool SakuraWorld::init(int width, int height) {
    sceneProg_ = ugl::program(sakura_shaders::SCENE_VS, sakura_shaders::SCENE_FS, "sakura scene");
    skyProg_ = ugl::program(ugl::FULLSCREEN_VS, sakura_shaders::SKY_FS, "sakura sky");
    pageProg_ = ugl::program(sakura_shaders::PAGE_VS, sakura_shaders::PAGE_FS, "sakura page");
    glActiveTexture(GL_TEXTURE0);
    grain_ = makeGrain();
    letters();
    glGenVertexArrays(1, &quadVao_);
    glGenBuffers(1, &quadVbo_);
    glBindVertexArray(quadVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    static const float Q[8] = {0, 0, 1, 0, 0, 1, 1, 1};
    glBufferData(GL_ARRAY_BUFFER, sizeof Q, Q, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    auto attrib = [&](GLuint i, int n, GLenum type, size_t at) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, n, type, type == GL_UNSIGNED_BYTE, sizeof(Vert), (void*)at);
    };
    attrib(0, 2, GL_FLOAT, offsetof(Vert, x));
    attrib(1, 2, GL_FLOAT, offsetof(Vert, u));
    attrib(2, 4, GL_FLOAT, offsetof(Vert, p));
    attrib(3, 4, GL_UNSIGNED_BYTE, offsetof(Vert, c));
    attrib(4, 1, GL_FLOAT, offsetof(Vert, kind));
    glBindVertexArray(0);
    verts_.reserve(16000);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void SakuraWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f);
    viewH_ = vec2{hh * (float)width_ / (float)height_, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    unit_ = (float)height_ / (2.f * hh);
    s_ = unit_ / 43.5f;
    if (scenery_) paint();
}

// The drawings, for this size of screen; painted again only if it changed a lot.
void SakuraWorld::paint() {
    const float want = clampf(unit_ * (gfx::light() ? 0.75f : 1.f) * (layout::compact ? 0.8f : 1.f), 8.f, 72.f);
    auto fits = [&] { return scenery_ && std::fabs(scenery_->ppu / want - 1.f) < 0.2f; };
    if (fits()) return;
    scenery_ = g_painted.lock();
    if (fits()) return;
    scenery_ = std::make_shared<Scenery>();
    scenery_->paint(want, seed_);
    g_painted = scenery_;
}

SakuraWorld::~SakuraWorld() {
    for (GLuint p : {sceneProg_, skyProg_, pageProg_}) glDeleteProgram(p);
    for (GLuint v : {quadVao_, vao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, vbo_}) glDeleteBuffers(1, &b);
    for (GLuint t : {grain_, atlas_}) glDeleteTextures(1, &t);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_sakura() {
    static const WorldEntry e{
        "SAKURA", "a landscape in ink and wash that scrolls by like a painted hand scroll: lakes, hills, pines, a gate in the water; the drop is the cherry trees' season, and a cleared row letters a word of the mangas in the scenery",
        [] { return std::unique_ptr<World>(new SakuraWorld()); },
        // Quiet, then in full bloom: it suits songs with room in them and clear drops best.
        [](const SongLook& l) { return 0.8f + 0.25f * l.dynamics + 0.1f * l.airWeight; },
        [] {
            std::vector<std::string> v;
            for (const Look& x : LOOKS) v.push_back(x.name);
            return v;
        }(),
        false, {{"SHONEN", 0}, {"NEWSPRINT", 1}, {"AKA", 2}, {"YORU", 3}, {"AI", 4}}, false, {"MANGA"}};
    return e;
}
