// RAIN: the street, its wet ground, the rain all over it, the storm, the sugar. See rain.cpp for the play.
//
// The street (the houses, their windows, the shops, the signs, those who go by) is painted in linear light into a texture
// of at most 900 lines, then its glow (two blurs). The picture puts it together at the full resolution: the wet ground in
// perspective mirrors it, broken by the rings of the drops, long under the signs; then the rain, a volume of drops each
// lit by the light it falls through, the well's glass, and the game over it.
//
// The drop: the storm. Its light comes along the street from the well outwards over the seconds before it
// (MusicState::toDrop), house after house, sign after sign, and holds the whole street on the first beat, with the
// downpour; every eight bars it goes over to its second mood the same way; after the drop it goes back.
//
// The signs say what the shops sell, in Japanese: 茶屋 (a teahouse), 甘味 (sweets), 花屋 (a florist), 傘屋 (an umbrella
// shop), 本屋 (a bookshop), 雨傘屋 (umbrellas for the rain); their characters are drawn here stroke by stroke, as the neon
// tubes they are.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "layout.hpp"
#include "worlds/rain/look.hpp"
#include "worlds/rain/rain.hpp"
#include "worlds/rain/shaders.hpp"

namespace {
namespace sh = rain_shaders;
using rain_look::Palette;
using rain_look::VARIANTS;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;

vec3 lin(unsigned v) { return ugl::toLinear(rain_look::hex(v)); }

constexpr float FOCAL = 26.f, EYE = 1.6f, EYE_OVER = 2.9f; // board units a metre at one metre; metres; the horizon over the houses' foot
constexpr float FOOT = -7.6f;                               // (H in the shaders)
constexpr int DROPS = 7000;

// ---- The signs' characters, their strokes on a square of 10 (y down; a stroke ends at -1)
enum Glyph { AME, CHA, HANA, KASA, YA, HON, AMA, MI, DOT, UMBRELLA, FLOWER, GLYPHS };
const float GLYPH[GLYPHS][120] = {
    /* 雨 */ {1, 1.2f, 9, 1.2f, -1, 1.3f, 9.2f, 1.3f, 3.2f, 8.7f, 3.2f, 8.7f, 9.2f, -1, 5, 1.2f, 5, 9.2f, -1,
              2.7f, 4.7f, 3.8f, 5.4f, -1, 2.7f, 6.9f, 3.8f, 7.6f, -1, 6.3f, 4.7f, 7.4f, 5.4f, -1, 6.3f, 6.9f, 7.4f, 7.6f, -1, -2},
    /* 茶 */ {0.8f, 1.8f, 9.2f, 1.8f, -1, 3.2f, 0.5f, 3.2f, 3.0f, -1, 6.8f, 0.5f, 6.8f, 3.0f, -1, 0.7f, 6.0f, 5, 3.1f, 9.3f, 6.0f, -1,
              2.5f, 6.3f, 7.5f, 6.3f, -1, 5, 4.9f, 5, 9.6f, -1, 4.0f, 7.3f, 2.1f, 9.0f, -1, 6.0f, 7.3f, 7.9f, 9.0f, -1, -2},
    /* 花 */ {0.8f, 1.8f, 9.2f, 1.8f, -1, 3.2f, 0.5f, 3.2f, 3.0f, -1, 6.8f, 0.5f, 6.8f, 3.0f, -1, 3.6f, 3.6f, 0.8f, 6.8f, -1, 2.6f, 5.0f, 2.6f, 9.6f, -1,
              8.6f, 4.5f, 5.0f, 6.6f, -1, 5.0f, 3.6f, 5.0f, 8.7f, 5.6f, 9.3f, 8.6f, 9.3f, 9.2f, 8.0f, -1, -2},
    /* 傘 */ {0.5f, 4.0f, 5, 0.5f, 9.5f, 4.0f, -1, 5, 3.0f, 5, 9.6f, -1, 1.2f, 7.4f, 8.8f, 7.4f, -1, 2.0f, 4.9f, 3.0f, 3.5f, 4.1f, 4.9f, -1,
              5.9f, 4.9f, 7.0f, 3.5f, 8.0f, 4.9f, -1, 2.0f, 6.7f, 3.0f, 5.3f, 4.1f, 6.7f, -1, 5.9f, 6.7f, 7.0f, 5.3f, 8.0f, 6.7f, -1, -2},
    /* 屋 */ {1.7f, 0.9f, 8.8f, 0.9f, 8.8f, 3.1f, 1.7f, 3.1f, -1, 1.7f, 0.9f, 1.7f, 5.2f, 0.5f, 9.4f, -1, 2.8f, 4.7f, 9.2f, 4.7f, -1,
              5.2f, 4.7f, 3.6f, 6.4f, 8.0f, 6.2f, -1, 7.1f, 5.5f, 8.6f, 6.9f, -1, 3.0f, 7.9f, 9.0f, 7.9f, -1, 5.9f, 6.4f, 5.9f, 9.5f, -1, 2.3f, 9.5f, 9.6f, 9.5f, -1, -2},
    /* 本 */ {0.8f, 2.9f, 9.2f, 2.9f, -1, 5, 0.6f, 5, 9.6f, -1, 4.8f, 3.1f, 0.8f, 7.5f, -1, 5.2f, 3.1f, 9.2f, 7.5f, -1, 3.1f, 7.4f, 6.9f, 7.4f, -1, -2},
    /* 甘 */ {0.6f, 2.9f, 9.4f, 2.9f, -1, 2.7f, 0.7f, 2.7f, 9.3f, 7.3f, 9.3f, 7.3f, 0.7f, -1, 2.7f, 6.1f, 7.3f, 6.1f, -1, -2},
    /* 味 */ {0.7f, 2.6f, 3.3f, 2.6f, 3.3f, 7.2f, 0.7f, 7.2f, 0.7f, 2.6f, -1, 4.7f, 2.7f, 9.1f, 2.7f, -1, 4.2f, 5.0f, 9.6f, 5.0f, -1, 6.9f, 0.6f, 6.9f, 9.6f, -1,
              6.7f, 5.2f, 4.2f, 8.5f, -1, 7.1f, 5.2f, 9.6f, 8.5f, -1, -2},
    /* a dot */ {4.6f, 4.6f, 5.4f, 4.6f, 5.4f, 5.4f, 4.6f, 5.4f, 4.6f, 4.6f, -1, -2},
    /* an umbrella */ {0.7f, 5.2f, 1.4f, 3.3f, 2.9f, 1.9f, 5, 1.4f, 7.1f, 1.9f, 8.6f, 3.3f, 9.3f, 5.2f, 7.8f, 4.5f, 6.4f, 5.2f, 5, 4.5f, 3.6f, 5.2f, 2.2f, 4.5f, 0.7f, 5.2f, -1,
                      5, 0.6f, 5, 8.5f, 4.5f, 9.3f, 3.7f, 9.3f, 3.2f, 8.5f, -1, -2},
    /* a flower */ {5, 4.0f, 3.9f, 2.6f, 4.1f, 1.2f, 5, 0.7f, 5.9f, 1.2f, 6.1f, 2.6f, 5, 4.0f, 6.9f, 3.4f, 8.2f, 3.8f, 8.4f, 4.9f, 7.6f, 5.6f, 6.2f, 5.5f, 5, 4.0f, -1,
                    5, 4.0f, 6.0f, 6.0f, 5.7f, 7.2f, 5, 7.6f, 4.3f, 7.2f, 4.0f, 6.0f, 5, 4.0f, 3.8f, 5.5f, 2.4f, 5.6f, 1.6f, 4.9f, 1.8f, 3.8f, 3.1f, 3.4f, 5, 4.0f, -1, -2},
};
// a word, its characters in base 16 (the shaders' letter())
constexpr float word(int a, int b, int c = -1, int d = -1, int e = -1) {
    return float((a + 1) + 16 * (b + 1) + 256 * (c + 1) + 4096 * (d + 1) + 65536 * (e + 1));
}
// Each character's distance to its strokes, side by side in one texture
GLuint bakeGlyphs() {
    constexpr int N = 64;
    std::vector<unsigned char> px(16 * N * N, 255);
    for (int g = 0; g < GLYPHS; g++)
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++) {
                const float qx = ((x + 0.5f) / N - 0.5f) * 1.24f, qy = ((y + 0.5f) / N - 0.5f) * 1.24f;
                float best = 9.f;
                const float* p = GLYPH[g];
                while (*p > -1.5f) {
                    for (; p[2] > -0.5f; p += 2) {
                        const float ax = p[0] * 0.1f - 0.5f, ay = 0.5f - p[1] * 0.1f, bx = p[2] * 0.1f - 0.5f, by = 0.5f - p[3] * 0.1f;
                        const float dx = bx - ax, dy = by - ay, t = saturate(((qx - ax) * dx + (qy - ay) * dy) / (dx * dx + dy * dy));
                        best = std::min(best, std::hypot(qx - ax - dx * t, qy - ay - dy * t));
                    }
                    p += 3;
                }
                px[(size_t)(y * 16 * N + g * N + x)] = (unsigned char)std::lround(saturate(best * 2.f) * 255.f);
            }
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 16 * N, N, 0, GL_RED, GL_UNSIGNED_BYTE, px.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
} // namespace

void RainWorld::initStreet() {
    const std::string common = sh::COMMON, tone = sh::TONE;
    glyphs_ = bakeGlyphs();
    progStreet_ = ugl::program(ugl::FULLSCREEN_VS, (common + sh::STREET_FS).c_str(), "rain street");
    progBlur_ = ugl::program(ugl::FULLSCREEN_VS, sh::BLUR_FS, "rain glow");
    progPic_ = ugl::program(ugl::FULLSCREEN_VS, (common + tone + sh::PICTURE_FS).c_str(), "rain picture");
    progWell_ = ugl::program(ugl::FULLSCREEN_VS, (common + sh::WELL_FS).c_str(), "rain well");
    progRain_ = ugl::program(sh::RAIN_VS, ("#version 330 core\n" + tone + sh::RAIN_FS).c_str(), "rain drops");
    progStreak_ = ugl::program(sh::STREAK_VS, ("#version 330 core\n" + tone + sh::RAIN_FS).c_str(), "rain streaks");
    progSugar_ = ugl::program(sh::SUGAR_VS, sh::SUGAR_FS, "rain sugar");
    glGenVertexArrays(1, &streakVao_);
    glGenBuffers(1, &streakVbo_);
    glBindVertexArray(streakVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, streakVbo_);
    for (int i = 0; i < 2; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Streak), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glBindVertexArray(0);
    move_.lead = 3.6f;
    move_.back = 3.f;
}

void RainWorld::resizeStreet() {
    const int lines = sceneHeight(std::min(height_, gfx::effectsLow() ? 540 : 900));
    const int w = std::max(1, (int)std::lround((double)lines * width_ / height_));
    street_.create(w, lines, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    const int gw = std::max(1, w * 180 / lines), ww = std::max(1, w * 45 / lines);
    glowA_.create(gw, 180, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    glowB_.create(gw, 180, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    wideA_.create(ww, 45, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    wideB_.create(ww, 45, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
}

void RainWorld::freeStreet() {
    for (GLuint p : {progStreet_, progBlur_, progPic_, progWell_, progRain_, progStreak_, progSugar_}) glDeleteProgram(p);
    glDeleteVertexArrays(1, &streakVao_);
    glDeleteBuffers(1, &streakVbo_);
    glDeleteTextures(1, &glyphs_);
    for (ugl::Target* t : {&street_, &glowA_, &glowB_, &wideA_, &wideB_}) t->destroy();
}

void RainWorld::palettes(GLuint p) const {
    float c[63], n[36];
    const float sn = smoothstepf(0.f, 1.f, slow_);
    for (int k = 0; k < 3; k++) {
        const Palette& P = VARIANTS[variant_].pal[k];
        for (int i = 0; i < 7; i++) {
            vec3 v = lin(P.c[i]);
            if (i != 5) v = lerp(v, v * vec3(0.5f, 0.62f, 1.05f), sn * 0.6f); // slow motion: a bluer night
            c[(k * 7 + i) * 3] = v.x; c[(k * 7 + i) * 3 + 1] = v.y; c[(k * 7 + i) * 3 + 2] = v.z;
        }
        for (int i = 0; i < 4; i++) {
            const vec3 v = lin(P.neon[i]);
            n[(k * 4 + i) * 3] = v.x; n[(k * 4 + i) * 3 + 1] = v.y; n[(k * 4 + i) * 3 + 2] = v.z;
        }
    }
    glUniform3fv(ugl::U(p, "uPal"), 21, c);
    glUniform3fv(ugl::U(p, "uNeonP"), 12, n);
    set1f(p, "uMood", move_.s);
    set1f(p, "uMoodB", moodB_);
    set1f(p, "uTime", std::fmod(time_, 3600.f));
    set1f(p, "uGlow", glow_);
    set1f(p, "uLit", lights_ * 1.001f);
    set1i(p, "uStyle", variant_);
    set4f(p, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
}

float RainWorld::slantNow() const { return VARIANTS[variant_].slant + 0.16f * storm_ + 0.02f * std::sin(gustT_ * 0.31f); }

// The storm: it comes with the song's clock, all of it there on the hit.
void RainWorld::stage(const Frame& f, float dt, float rdt) {
    const MusicState& m = f.music;
    const bool drop = (m.inDrop || (dropMode_ && level_ == 2)) && !f.game.over();
    const float p0 = move_.s;
    if (!f.paused) move_.move(drop, m, !f.game.over(), dt);
    if (move_.on && !wasDrop_) { hit_ = 0.f; dropBeat0_ = m.hasSong ? m.beat : time_ * 2.0; }
    wasDrop_ = move_.on;
    hit_ += f.paused ? 0.f : dt;
    if (p0 <= 0.f && move_.s <= 0.02f) moodB_ = 0.f;
    if (move_.on && !f.paused) {
        const long seg = (long)std::floor((m.beat - dropBeat0_ + 0.5) / 32.0);
        const float to = (seg & 1) ? 1.f : 0.f, step = dt / 4.f; // (four seconds along the street)
        moodB_ = to > moodB_ ? std::min(to, moodB_ + step) : std::max(to, moodB_ - step);
    }
    const float s = move_.s;
    storm_ = s;
    float target = level_ == 0 ? 0.10f + 0.12f * energy_ : level_ == 1 ? 0.32f : 0.74f;
    rain_ = approach(rain_, target, 0.7f, dt);
    const float r = std::max(rain_, lerpf(rain_, 1.f, s * s));
    rain_ = r;
    glow_ = approach(glow_, 0.80f + 0.10f * level_, 0.8f, dt);
    flood_ = smoothstepf(0.3f, 1.f, s);
    gustT_ += rdt;
    fallen_ += rdt * 9.5 * (1.f + 0.25f * s);
    // the light in the clouds: on the hit, then now and then on a bar, slow and soft
    const double beat = m.hasSong ? m.beat : time_ * 2.0;
    const long bar = (long)std::floor(beat / 4.0 + 0.001);
    if (move_.on && !f.paused && (hit_ <= dt * 1.5f || (bar != flashBar_ && rng_.chance(0.55f)))) {
        strikeT_ = 0.f;
        strikeAmp_ = hit_ <= dt * 1.5f ? 1.f : rng_.range(0.5f, 0.85f);
        const float sx = rng_.chance(0.5f) ? -1.f : 1.f;
        flashPos_ = vec2{sx * rng_.range(3.f, 12.f), rng_.range(6.f, 11.f)};
    }
    flashBar_ = bar;
    // the kick on the water: a ring from the well's foot, every two beats of the drop
    waveT_ += rdt;
    const long two = (long)std::floor(beat / 2.0 + 0.001);
    if (two != waveBeat_ && move_.on && !f.paused) { waveT_ = 0.f; waveA_ = 0.55f + 0.45f * saturate(std::max(m.kick, kickIn_)); }
    waveBeat_ = two;
    kickIn_ = approach(kickIn_, 0.f, 6.f, dt);
    strikeT_ += f.paused ? 0.f : dt;
    flash_ = strikeAmp_ * smoothstepf(0.f, 0.16f, strikeT_) * std::exp(-strikeT_ * 2.2f) * s;
}

void RainWorld::drawStreet(const Frame& f, GLuint fbo) {
    if (sceneRescaled()) resizeStreet();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    // ---- the houses, the signs: the same ones all along
    float houses[16][4], signs[12][4], signK[12][3];
    int nh = 0, ns = 0;
    {
        Rng r(911 + variant_ * 77);
        float x = -23.4f;
        while (x < 22.5f && nh < 16) {
            const float w = r.range(4.3f, 6.1f), mid = x + w * 0.5f;
            const float hi = variant_ == 1 ? 4.5f : 8.f, base = variant_ == 1 ? 8.8f : 9.6f;
            const float top = FOOT + base + hi * smoothstepf(5.f, 17.f, std::fabs(mid)) + r.range(-1.6f, 1.6f);
            const float h[4] = {x, x + w, top, (float)r.irange(1, 400)};
            std::copy(h, h + 4, houses[nh++]);
            x += w;
        }
        auto sign = [&](float sx, float y, float hw, float hh, int k, float seed, float text) {
            const float v[4] = {sx, y, hw, hh};
            std::copy(v, v + 4, signs[ns]);
            signK[ns][0] = (float)k; signK[ns][1] = seed; signK[ns++][2] = text;
        };
        sign(signPos_[0].x, signPos_[0].y, 0.52f, 2.7f, 1, 3.f, word(AMA, MI, DOT, CHA, YA));
        sign(signPos_[1].x, signPos_[1].y, 0.52f, 2.7f, 0, 8.f, variant_ == 1 ? word(FLOWER, HANA, YA, FLOWER) : word(UMBRELLA, AME, KASA, YA));
        if (variant_ == 0) {
            sign(signPos_[0].x + 1.75f, signPos_[0].y - 1.3f, 0.36f, 2.4f, 2, 12.f, word(HANA, YA, DOT, HON, YA));
            sign(signPos_[1].x - 1.8f, signPos_[1].y - 1.7f, 0.38f, 2.2f, 1, 17.f, word(CHA, YA, DOT, HON, YA));
        }
    }
    street_.bind();
    glUseProgram(progStreet_);
    palettes(progStreet_);
    glUniform4fv(ugl::U(progStreet_, "uHouse"), nh, &houses[0][0]);
    set1i(progStreet_, "uHouses", nh);
    glUniform4fv(ugl::U(progStreet_, "uSign"), ns, &signs[0][0]);
    glUniform3fv(ugl::U(progStreet_, "uSignK"), ns, &signK[0][0]);
    set1i(progStreet_, "uSigns", ns);
    set3f(progStreet_, "uFlash", lerp(lin(VARIANTS[variant_].pal[0].c[1]), lerp(lin(VARIANTS[variant_].pal[1].c[1]), lin(VARIANTS[variant_].pal[2].c[1]), moodB_), move_.s) * (1.6f * flash_) + vec3(0.10f, 0.11f, 0.13f) * flash_);
    set2f(progStreet_, "uFlashPos", flashPos_.x, flashPos_.y);
    set1f(progStreet_, "uStorm", move_.s);
    set2f(progStreet_, "uCols", bare_ ? 900.f : layout::RIGHT_COLUMN[0] + 0.4f, bare_ ? 901.f : layout::RIGHT_COLUMN[2]);
    set1f(progStreet_, "uLines", (float)street_.h);
    const float shops[3][6] = {
        {word(CHA, YA), word(HON, YA), word(AMA, MI, DOT, CHA, YA), word(UMBRELLA, KASA, YA), word(HANA, YA, FLOWER), word(AMA, MI)},
        {word(FLOWER, HANA, YA, FLOWER), word(HANA, YA), word(CHA, YA), word(FLOWER, HANA, YA), word(AMA, MI, DOT, CHA, YA), word(HANA, YA, FLOWER)},
        {word(CHA, YA), word(AME, KASA, UMBRELLA), word(HON, YA), word(AMA, MI), word(KASA, YA), word(CHA, YA)},
    };
    glUniform1fv(ugl::U(progStreet_, "uWords"), 6, shops[variant_]);
    set1i(progStreet_, "uGlyphs", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, glyphs_);
    ugl::drawFullscreen();
    // ---- its glow, near and wide
    glUseProgram(progBlur_);
    set1i(progBlur_, "uTex", 0);
    glActiveTexture(GL_TEXTURE0);
    auto blur = [&](GLuint tex, const ugl::Target& to, float dx, float dy) {
        to.bind();
        glBindTexture(GL_TEXTURE_2D, tex);
        set2f(progBlur_, "uStep", dx, dy);
        ugl::drawFullscreen();
    };
    blur(street_.tex, glowB_, 0.9f / glowA_.w, 0.f);
    blur(glowB_.tex, glowA_, 0.f, 0.9f / glowA_.h);
    blur(glowA_.tex, wideB_, 1.3f / wideA_.w, 0.f);
    blur(wideB_.tex, wideA_, 0.f, 1.3f / wideA_.h);
    blur(wideA_.tex, wideB_, 1.8f / wideA_.w, 0.f);
    blur(wideB_.tex, wideA_, 0.f, 1.8f / wideA_.h);
    // ---- the picture
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    auto textures = [&](GLuint p) {
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, street_.tex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, glowA_.tex);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, wideA_.tex);
        glActiveTexture(GL_TEXTURE0);
        set1i(p, "uTex", 0); set1i(p, "uGlowT", 1); set1i(p, "uWide", 2);
        set4f(p, "uColL", layout::LEFT_COLUMN[0], layout::LEFT_COLUMN[1], layout::LEFT_COLUMN[2], layout::LEFT_COLUMN[3]);
        set4f(p, "uColR", layout::RIGHT_COLUMN[0], layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[3]);
        set1f(p, "uExpo", 1.55f);
        set2f(p, "uRes", (float)width_, (float)height_);
    };
    const float well = bare_ ? 0.f : 1.f - smoothstepf(0.f, 0.8f, bridge_.amount);
    glUseProgram(progPic_);
    palettes(progPic_);
    textures(progPic_);
    set4f(progPic_, "uCam", FOCAL, FOOT + EYE_OVER, EYE, well);
    set1f(progPic_, "uRainT", std::fmod(rainT_, 3600.f));
    set1f(progPic_, "uRain", rain_ * shower_);
    set1f(progPic_, "uFlood", flood_);
    set1f(progPic_, "uUnitPx", unitPx_);
    set1f(progPic_, "uSat", 1.12f);
    set2f(progPic_, "uWave", waveT_, waveA_);
    const int nt = bare_ ? 0 : std::min(8, (int)textRects_.size());
    if (nt) glUniform4fv(ugl::U(progPic_, "uText"), nt, &textRects_[0].x);
    set1i(progPic_, "uTexts", nt);
    set3f(progPic_, "uBridge", ugl::toSrgb(bridge_.color));
    set1f(progPic_, "uBridgeK", smoothstepf(0.f, 1.f, saturate(bridge_.amount)));
    set1f(progPic_, "uDim", 0.55f * (1.f - smoothstepf(0.f, 0.4f, f.setup)) + 0.55f * smoothstepf(0.55f, 1.f, f.teardown));
    ugl::drawFullscreen();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawFarRain();
    if (well > 0.002f) {
        glUseProgram(progWell_);
        palettes(progWell_);
        textures(progWell_);
        set3f(progWell_, "uPanel", rain_look::hex(VARIANTS[variant_].panel));
        set1f(progWell_, "uUnitPx", unitPx_);
        set1f(progWell_, "uAlpha", well);
        ugl::drawFullscreen();
    }
}

void RainWorld::drawFarRain() {
    const float vis = (1.f - smoothstepf(0.f, 0.7f, bridge_.amount)) * (1.f - 0.5f * dimT_);
    if (vis <= 0.01f || shower_ <= 0.f) return;
    glUseProgram(progRain_);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, glowA_.tex);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, wideA_.tex);
    glActiveTexture(GL_TEXTURE0);
    set1i(progRain_, "uGlowT", 1); set1i(progRain_, "uWide", 2);
    set4f(progRain_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set4f(progRain_, "uCam", FOCAL, FOOT + EYE_OVER, EYE, 0.f);
    set2f(progRain_, "uRes", (float)width_, (float)height_);
    set2f(progRain_, "uWind", slantNow(), 0.f);
    set1f(progRain_, "uFall", (float)std::fmod(fallen_, 40.0 * 100.0));
    set1f(progRain_, "uAmt", lerpf(0.10f, 1.f, rain_) * shower_);
    set1f(progRain_, "uLen", lerpf(0.21f, 0.045f, slow_) * (1.f + 0.35f * storm_));
    set1f(progRain_, "uVis", vis);
    set1f(progRain_, "uGust", 0.35f + 0.65f * storm_);
    set1f(progRain_, "uRainT", gustT_);
    set1f(progRain_, "uGain", 1.f);
    set1f(progRain_, "uExpo", 1.55f);
    const bool hud = !bare_;
    const float* L = layout::LEFT_COLUMN; const float* R = layout::RIGHT_COLUMN;
    if (hud) {
        set4f(progRain_, "uColL", L[0], L[1], L[2], L[3]);
        set4f(progRain_, "uColR", R[0], R[1], R[2], R[3]);
        set4f(progRain_, "uWellR", -5.f, -10.f, 5.f, 10.f);
    } else
        for (const char* n : {"uColL", "uColR", "uWellR"}) set4f(progRain_, n, 900.f, 900.f, 901.f, 901.f);
    const int n = hud ? std::min(8, (int)textRects_.size()) : 0;
    if (n) glUniform4fv(ugl::U(progRain_, "uText"), n, &textRects_[0].x);
    set1i(progRain_, "uTexts", n);
    glBindVertexArray(shapeVao_); // (its first attribute: the corners)
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, DROPS);
}

void RainWorld::flushStreaks() {
    if (streaks_.empty()) return;
    glUseProgram(progStreak_);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, glowA_.tex);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, wideA_.tex);
    glActiveTexture(GL_TEXTURE0);
    set1i(progStreak_, "uGlowT", 1); set1i(progStreak_, "uWide", 2);
    set4f(progStreak_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set2f(progStreak_, "uRes", (float)width_, (float)height_);
    set1f(progStreak_, "uGain", 1.f);
    set1f(progStreak_, "uExpo", 1.55f);
    glBindVertexArray(streakVao_);
    glBindBuffer(GL_ARRAY_BUFFER, streakVbo_);
    glBufferData(GL_ARRAY_BUFFER, streaks_.size() * sizeof(Streak), streaks_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)streaks_.size());
    streaks_.clear();
}

// =====================================================================================================
// The sugar
// =====================================================================================================

int RainWorld::links(const Game& g, int x, int y) const {
    auto in = [&](int dx, int dy) { // (dy: up)
        const int u = x + dx, v = y - dy;
        return u >= 0 && u < Game::W && v >= 0 && v < Game::H && g.samePiece(x, y, u, v);
    };
    int m = 0;
    if (in(-1, 0)) m |= 1;
    if (in(1, 0)) m |= 2;
    if (in(0, -1)) m |= 4;
    if (in(0, 1)) m |= 8;
    if (in(-1, -1)) m |= 16;
    if (in(1, -1)) m |= 32;
    if (in(-1, 1)) m |= 64;
    if (in(1, 1)) m |= 128;
    return m;
}

namespace {
int linksOf(const int c[4][2], int i) {
    static const int D[8][2] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}, {-1, 1}, {1, 1}, {-1, -1}, {1, -1}};
    int m = 0;
    for (int k = 0; k < 8; k++)
        for (int j = 0; j < 4; j++)
            if (c[j][0] == c[i][0] + D[k][0] && c[j][1] == c[i][1] + D[k][1]) m |= 1 << k;
    return m;
}
} // namespace

void RainWorld::cell(float bx, float by, float half, const vec3& c, float a, float seed, float wet, bool plain, int mask) {
    const vec2 p = px(bx, by);
    tiles_.push_back({{p.x, p.y, half * unitPx_, half * unitPx_}, {c.x, c.y, c.z, a}, {seed, wet, plain ? 1.f : 0.f, 0.f},
                      {(float)mask, 0.f, 0.f, 0.f}, {1.f, 1.f, 0.f, 0.f}});
}

void RainWorld::ghost(const int c[4][2], const vec3& col) {
    for (int i = 0; i < 4; i++) {
        if (c[i][1] < 0) continue;
        const vec3 w = layout::cellPos((float)c[i][0], (float)c[i][1]);
        cell(w.x, w.y, 0.5f, col, 0.62f, 0.f, 0.f, true, linksOf(c, i));
        tiles_.back().e[1] = 1.f;
    }
}

void RainWorld::drawStack(const Game& g) {
    const vec3 bInk = ugl::toSrgb(bridge_.ink);
    const float bk = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            int m = links(g, x, y);
            // (rows on their way down apart: no link between two at different heights)
            if (y > 0 && std::fabs(g.rowOffset(y) - g.rowOffset(y - 1)) > 0.02f) m &= ~(8 | 64 | 128);
            if (y + 1 < Game::H && std::fabs(g.rowOffset(y) - g.rowOffset(y + 1)) > 0.02f) m &= ~(4 | 16 | 32);
            float k = dropAt(x, y);
            const float turn = dropturn::of(dropBlocks_, c.type, k);
            cell(p.x, p.y, 0.5f, lerp(pieceColor(c.type, k), bInk, bk), layout::shown(p.y), seeds_[y][x], wet_[y][x], false, m);
            tiles_.back().f[2] = turn;
        }
    if (g.hasPiece() && !g.over()) {
        int c[4][2];
        g.pieceCells(g.piece(), c);
        const float dx = g.pieceVisualX() - g.piece().x, dy = g.pieceVisualY() - g.piece().y;
        float k = dropLoose();
        const float turn = dropturn::of(dropBlocks_, g.piece().type, k);
        for (int i = 0; i < 4; i++) {
            if (c[i][1] < 0) continue;
            const vec3 w = layout::cellPos(c[i][0] + dx, c[i][1] + dy);
            cell(w.x, w.y, 0.5f, lerp(pieceColor(g.piece().type, k), bInk, bk), 1.f, 37.f + i * 11.f, 0.62f, false, linksOf(c, i));
            tiles_.back().f[2] = turn;
        }
    }
    flushTiles();
}

void RainWorld::drawPiece(const Game& g, int type, vec2 center, float sc, float alpha) {
    Piece p{type, 0, 0, 0};
    int c[4][2];
    g.pieceCells(p, c);
    int x0 = 9, x1 = -9, y0 = 9, y1 = -9;
    for (auto& k : c) { x0 = std::min(x0, k[0]); x1 = std::max(x1, k[0]); y0 = std::min(y0, k[1]); y1 = std::max(y1, k[1]); }
    float k = dropLoose();
    const float turn = dropturn::of(dropBlocks_, type, k);
    for (int i = 0; i < 4; i++) {
        cell(center.x + (c[i][0] - (x0 + x1) * 0.5f) * sc, center.y - (c[i][1] - (y0 + y1) * 0.5f) * sc, 0.5f * sc, pieceColor(type, k), alpha,
             type * 5.f + i, 0.25f, true, linksOf(c, i));
        tiles_.back().f[2] = turn;
    }
}

void RainWorld::flushTiles() {
    if (tiles_.empty()) return;
    glUseProgram(progSugar_);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, wideA_.tex);
    glActiveTexture(GL_TEXTURE0);
    set1i(progSugar_, "uWide", 2);
    set2f(progSugar_, "uRes", (float)width_, (float)height_);
    set4f(progSugar_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(progSugar_, "uUnitPx", unitPx_);
    dropturn::from(progSugar_, dropBlocks_, [&](int i, float k) { return pieceColor(i, k); });
    set1f(progSugar_, "uTime", std::fmod(rainT_, 3600.f));
    set1f(progSugar_, "uPlain", smoothstepf(0.4f, 1.f, saturate(bridge_.amount)));
    glBindVertexArray(tileVao_);
    glBindBuffer(GL_ARRAY_BUFFER, tileVbo_);
    glBufferData(GL_ARRAY_BUFFER, tiles_.size() * sizeof(Tile), tiles_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)tiles_.size());
    tiles_.clear();
}

void RainWorld::cube(float bx, float by, float hx, float hy, float angle, const vec3& c, float a, float seed, float melt, float light) {
    if (a <= 0.002f || std::max(hx, hy) * unitPx_ < 0.5f) return;
    const vec2 p = px(bx, by);
    const vec3 k = lerp(c, ugl::toSrgb(bridge_.ink), smoothstepf(0.f, 1.f, saturate(bridge_.amount)));
    tiles_.push_back({{p.x, p.y, hx * unitPx_, hy * unitPx_}, {k.x, k.y, k.z, a}, {seed, 0.5f, 0.f, angle}, {0.f, 0.f, melt, 0.f}, {3.f, light, 0.f, 0.f}});
}

void RainWorld::pool(float bx, float by, float r, const vec3& c, float a, float seed) {
    if (a <= 0.002f) return;
    const vec2 p = px(bx, by);
    tiles_.push_back({{p.x, p.y, r * unitPx_, r * 0.26f * unitPx_}, {c.x, c.y, c.z, a}, {seed, 1.f, 0.f, 0.f}, {0.f, 0.f, 0.f, 0.f}, {4.f, 1.f, 0.f, 0.f}});
}
