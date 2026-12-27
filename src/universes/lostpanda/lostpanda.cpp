// LOST PANDA, a paper theatre: a little panda lost in the city at night walks home with the lines cleared, along the
// rainy street, the shopping street, down into the subway, through the tunnel and over the river at dawn, past the works, the fields and
// the bamboo forest, to its family in a glade at sunset (at 50 lines of a 3:20 song), in one shot, never cutting.
//
// All of it is cut out of coloured paper and lit from behind and above: the picture is built of sheets (the sky, the
// far and the middle distance, the houses, the way itself, the puppets, the nearest shapes), each drawn alone into one
// texture and laid on the ones behind it with its soft shadow, its lit cut edge and its fibres (shaders.hpp).
// The scenery of the next place stands up like a pop-up book's page as the camera nears it, and the last one folds down.
// The hour, the light and the colours follow the way (STAGE below); the variants are its seasons, each with its own
// weather, leaves, sky and seven papers for the pieces.
//
// The pieces: each one shape cut out of thick card, a washi paper of its own colour and pattern pasted on it. A cleared
// row folds flat and its paper becomes a little bird that flies out behind the well to the cub and keeps it company for
// the rest of the way: it set out alone, it comes home with a flock.
#include "universes/lostpanda/lostpanda.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "layout.hpp"
#include "universes/registry.hpp"
#include "universes/lostpanda/shaders.hpp"

namespace {

// Fraunces Soft Italic and Nunito SemiBold, SIL Open Font License, see OFL-Fraunces.txt and OFL-Nunito.txt.
const unsigned char FONT_ITAL[] = {
#include "universes/lostpanda/Fraunces-SoftItalic.ttf.inc"
};
const unsigned char FONT_SANS[] = {
#include "universes/lostpanda/Nunito-SemiBold.ttf.inc"
};

namespace sh = panda_paper;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

vec2 V(float x, float y) { return vec2{x, y}; }
vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
vec3 lin(unsigned c) { return ugl::toLinear(hex(c)); }


GLuint compile(const std::string& vs, std::string fs, const char* name) {
    for (auto& [mark, src] : {std::pair<const char*, std::string>{"//@COMMON", sh::COMMON}, {"//@ZONES", sh::ZONES}, {"//@TRAIN", sh::TRAIN}}) {
        const size_t at = fs.find(mark);
        if (at != std::string::npos) fs.replace(at, std::strlen(mark), src);
    }
    return ugl::program(vs.c_str(), fs.c_str(), name);
}

// ---- The variants: the seasons. The pieces' seven papers (I O T S Z J L), the leaves (dark, mid, light, blossom), what
// falls (rain, snow, leaves or petals), the sky's and the light's tint, the snow lying.
struct Season {
    const char* name;
    unsigned piece[7];
    unsigned leaf[4];
    float rain, snow, fall, lying;
    vec3 sky, light;
    unsigned accent;
};
const Season SEASONS[] = {
    {"LANTERN", {0x2fb4c4, 0xf6c437, 0xa65ad6, 0x5cb748, 0xe5445a, 0x4470de, 0xf0852e}, {0x0f6a52, 0x2f9a5a, 0xa8d050, 0xff8a4a},
     1.f, 0.f, 0.35f, 0.f, {1.f, 1.f, 1.f}, {1.f, 1.f, 1.f}, 0xffc46a},
    {"BLOSSOM", {0x4cc6bc, 0xffd257, 0xc766d6, 0x96c84c, 0xee4f7c, 0x6a78e8, 0xff9466}, {0x1f7a5a, 0x5aae5a, 0xc8dc6a, 0xff9ab8},
     0.45f, 0.f, 1.f, 0.f, {1.32f, 0.88f, 1.18f}, {1.10f, 0.96f, 1.06f}, 0xffb4cc},
    {"SNOW", {0x74d2ec, 0xffe08c, 0xb394f0, 0x5ccaa0, 0xf0647a, 0x4c82ea, 0xff9a5c}, {0x1a5a6a, 0x3f8f92, 0x9ad0c4, 0xe8f0ff},
     0.f, 1.f, 0.f, 1.f, {0.68f, 1.12f, 1.22f}, {0.88f, 1.04f, 1.14f}, 0xa8dcff},
    {"MAPLE", {0x24a9b8, 0xffc42a, 0x9a56c8, 0x7fae3a, 0xe23c36, 0x3f68c8, 0xf4762a}, {0x8a2c30, 0xd8542c, 0xf6a832, 0xff5a34},
     0.6f, 0.f, 0.9f, 0.f, {1.45f, 0.98f, 0.72f}, {1.16f, 0.99f, 0.82f}, 0xffa85a},
};
constexpr int SEASON_COUNT = (int)(sizeof(SEASONS) / sizeof(SEASONS[0]));
const Season& season(int v) { return SEASONS[((v % SEASON_COUNT) + SEASON_COUNT) % SEASON_COUNT]; }
const float PATTERN[7] = {0, 4, 3, 5, 6, 1, 2}; // each piece's washi pattern (CELL_FS)

// ---- The way home (lines on the 50-line scale of paceLines()).
constexpr int STAGES = 8;
const int LINES_AT[STAGES + 1] = {0, 7, 13, 19, 25, 32, 38, 45, 50};
constexpr double C_END = 1498.0;                     // the camera stops here (the glade); the family is on the right
const double WAY_AT[STAGES + 1] = {0, 46, 104, 128, 1327, 1381, 1431, 1476, C_END};
constexpr float GY = -7.0f;                          // the ground line on the screen (the cub's feet)
constexpr double GY0 = -7.0, PLAT_Y = -20.4;         // the street, the subway's platform (world y, as in the shaders)
constexpr double XB = 128.0, XA = 1327.0, DOOR = 30.0; // boarding, stepping out; the cub's door from the train's rear
constexpr double FLOOR = 0.52;                       // the train's floor over the track
constexpr float CLEAR_T = 0.34f;                     // a cleared row folds away in this long (real time)
constexpr float T_GAP = 6.f, T_ARRIVE_S = 9.f, T_DOOR_S = 1.2f, T_RIDE_S = 30.f;
constexpr double RIDE_ACC = 0.18, RIDE_BRK = 0.24;
double smd(double a, double b, double x) {
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
// the ride's course (0..1 of the way over 0..1 of its time): gathering speed, flat out, braking
double rideF(double u) {
    u = std::clamp(u, 0.0, 1.0);
    const double vc = 1.0 / (1.0 - 0.5 * (RIDE_ACC + RIDE_BRK));
    auto ramp = [](double t) { return t * t * t * (1.0 - 0.5 * t); };
    if (u < RIDE_ACC) return vc * RIDE_ACC * ramp(u / RIDE_ACC);
    if (u > 1.0 - RIDE_BRK) return 1.0 - vc * RIDE_BRK * ramp((1.0 - u) / RIDE_BRK);
    return vc * (0.5 * RIDE_ACC + u - RIDE_ACC);
}
// the camera's: it holds back as the train pulls out, catches up, runs a little ahead into the terminus
double rideCamF(double u) {
    const double f = rideF(u), behind = 1.0 - smd(0.03, 0.15, u), ahead = 0.05 * smd(0.7, 0.9, u);
    return f - f * behind + (1.0 - f) * ahead;
}
double wayOf(double lines) {
    if (lines <= 0) return 0.0;
    for (int s = 0; s < STAGES; s++)
        if (lines < LINES_AT[s + 1]) return WAY_AT[s] + (WAY_AT[s + 1] - WAY_AT[s]) * (lines - LINES_AT[s]) / (double)(LINES_AT[s + 1] - LINES_AT[s]);
    return C_END;
}
double trackY(double x) { return PLAT_Y + (GY0 - PLAT_Y) * smd(500.0, 640.0, x); }
constexpr double STAIR_X = 80.0, TREAD = 1.3, NSTEPS = 11.0;
// the cub's feet along the way: the street, the stairs step by step, the platform, a hop into the train and out of it
double pathY(double x) {
    if (x < STAIR_X - 0.3) return GY0;
    if (x < STAIR_X + TREAD * NSTEPS) {
        const double n = (x - (STAIR_X - 0.3)) / TREAD, i = std::floor(n), d = smd(0.0, 0.4, n - i), level = std::min(NSTEPS, i + d);
        return GY0 - (GY0 - PLAT_Y) / NSTEPS * level + (level < NSTEPS ? 0.18 * std::sin(PI * d) : 0.0);
    }
    if (x < XB - 0.9) return PLAT_Y;
    if (x < XB) {
        const double u = (x - (XB - 0.9)) / 0.9;
        return PLAT_Y + FLOOR * smd(0.0, 1.0, u) + 0.7 * std::sin(PI * u);
    }
    if (x < XA) return trackY(x) + FLOOR;
    if (x < XA + 0.9) {
        const double u = (x - XA) / 0.9;
        return GY0 + FLOOR * (1.0 - smd(0.0, 1.0, u)) + 0.6 * std::sin(PI * u);
    }
    return GY0;
}

// ---- The hour and the light of each place (sRGB; the light as plain multipliers of the papers' colours).
struct StageDef {
    const char* name;
    unsigned skyT, skyM, skyH, haze, sun, cloudA, cloudB, veil;
    vec3 light, rim;
    float sunX, sunY, sunR, sunA, day, stars, cloud, rain, mood;
};
const StageDef STAGE[] = {
    {"a rainy street", 0x0c1550, 0x27389a, 0x7a4cb0, 0x3f4a9e, 0xffe6a8, 0x1f2a78, 0x4a58b4, 0x12123a,
     {0.36f, 0.44f, 0.86f}, {1.0f, 0.62f, 0.28f}, 15.6f, 7.2f, 1.9f, 1.f, 0.f, 1.f, 0.8f, 1.f, 0.08f},
    {"the shopping street", 0x1a1050, 0x5a2a8a, 0xe0568a, 0x7a3a86, 0xffe0a0, 0x3a1c6a, 0x9a4a9a, 0x230f38,
     {0.62f, 0.46f, 0.74f}, {1.1f, 0.6f, 0.3f}, 15.6f, 7.4f, 1.9f, 1.f, 0.f, 1.f, 0.6f, 0.35f, 0.22f},
    {"the subway", 0x1a1050, 0x5a2a8a, 0xe0568a, 0x7a3a86, 0xffe0a0, 0x3a1c6a, 0x9a4a9a, 0x0c2036,
     {0.62f, 0.46f, 0.74f}, {0.9f, 0.7f, 0.4f}, 15.2f, 6.2f, 1.9f, 1.f, 0.f, 1.f, 0.8f, 0.2f, 0.30f},
    {"the night train", 0x14124c, 0x43308e, 0xb85098, 0x5a3a8e, 0xffe0a0, 0x2a2270, 0x6a4aa4, 0x141238,
     {0.50f, 0.46f, 0.80f}, {1.0f, 0.7f, 0.4f}, 15.2f, 5.0f, 1.9f, 1.f, 0.f, 1.f, 0.9f, 0.1f, 0.42f},
    {"over the river", 0x2c4aa6, 0xe87aa0, 0xffb765, 0xf09a96, 0xffe9a0, 0xb86aae, 0xffb0a0, 0x2a1c50,
     {1.00f, 0.76f, 0.74f}, {1.2f, 0.7f, 0.4f}, 15.6f, 0.2f, 2.6f, 1.f, 0.7f, 0.25f, 0.9f, 0.f, 0.55f},
    {"the works at dawn", 0x2596ae, 0xffc48a, 0xff8a6a, 0xffab8a, 0xfff0b8, 0xf08a7a, 0xffd8a8, 0x14304a,
     {1.02f, 0.86f, 0.80f}, {1.2f, 0.8f, 0.5f}, 14.6f, 1.8f, 2.7f, 1.f, 1.f, 0.f, 0.75f, 0.f, 0.60f},
    {"the fields", 0x1f9ad8, 0x7fd4e4, 0xfff2b4, 0xbfe8d4, 0xfff6c8, 0xd8f0f0, 0xffffff, 0x123c50,
     {1.06f, 1.02f, 0.92f}, {1.1f, 1.0f, 0.7f}, 14.6f, 6.0f, 2.2f, 1.f, 1.f, 0.f, 1.f, 0.f, 0.78f},
    {"the bamboo forest", 0x0f8070, 0x48c89a, 0xf2f29a, 0x86dcae, 0xfffbc8, 0x7ad8a8, 0xc8f0b8, 0x0a3030,
     {0.92f, 1.00f, 0.78f}, {1.2f, 1.1f, 0.6f}, 13.8f, 4.0f, 3.0f, 0.9f, 1.f, 0.f, 0.f, 0.f, 0.88f},
    {"home", 0x4c2c86, 0xe8508a, 0xffb84e, 0xf4848c, 0xfff0a8, 0xc04a92, 0xffa07a, 0x32123e,
     {1.06f, 0.78f, 0.70f}, {1.4f, 0.8f, 0.35f}, 15.6f, 2.6f, 3.6f, 1.f, 1.f, 0.35f, 0.9f, 0.f, 1.0f},
};
struct Key { double s; int stage; };
const Key KEYS[] = {{0, 0}, {28, 0}, {52, 1}, {82, 1}, {96, 2}, {130, 3}, {560, 3}, {690, 4}, {1130, 4}, {1290, 5}, {1346, 5}, {1378, 6}, {1396, 6}, {1420, 7}, {1452, 7}, {1484, 8}};
constexpr int NKEYS = (int)(sizeof(KEYS) / sizeof(KEYS[0]));
int placeOf(double s) {
    if (s < 40.0) return 0;
    if (s < 84.0) return 1;
    if (s < XB - 0.5) return 2;
    if (s < 640.0) return 3;
    if (s < XA + 0.5) return 4;
    if (s < 1366.0) return 5;
    if (s < 1410.0) return 6;
    if (s < 1466.0) return 7;
    return 8;
}

// Test hooks: REFALL_LOSTPANDA_LINES=N adds N lines to the way, REFALL_GROW_RATE=R adds R lines a second.
int extraLines(double t) {
    static const int n = std::getenv("REFALL_LOSTPANDA_LINES") ? std::atoi(std::getenv("REFALL_LOSTPANDA_LINES")) : 0;
    static const double rate = std::getenv("REFALL_GROW_RATE") ? std::atof(std::getenv("REFALL_GROW_RATE")) : 0.0;
    return n + (int)(rate * t);
}

enum Act { A_STAND, A_LOOK, A_LOOKUP, A_SIT, A_WIPE, A_STROLL, A_BIRD, A_HOP, A_SIGH, A_LOOKBACK, A_HUG, A_MUNCH, A_COUNT };

} // namespace

struct LostPandaUniverse::Look {
    vec3 skyT, skyM, skyH, haze, sun, cloudA, cloudB, veil, light, rim;
    float sunX, sunY, sunR, sunA, day, stars, cloud, rain, mood;
    static Look of(int s) {
        const StageDef& d = STAGE[s];
        return {lin(d.skyT), lin(d.skyM), lin(d.skyH), lin(d.haze), lin(d.sun), lin(d.cloudA), lin(d.cloudB), lin(d.veil), d.light, d.rim,
                d.sunX, d.sunY, d.sunR, d.sunA, d.day, d.stars, d.cloud, d.rain, d.mood};
    }
    static Look at(double s) {
        int i = 0;
        while (i < NKEYS - 1 && s >= KEYS[i + 1].s) i++;
        Look a = of(KEYS[i].stage);
        if (i == NKEYS - 1) return a;
        const Look b = of(KEYS[i + 1].stage);
        const float w = (float)smd(KEYS[i].s, KEYS[i + 1].s, s);
        float* pa = reinterpret_cast<float*>(&a);
        const float* pb = reinterpret_cast<const float*>(&b);
        for (size_t k = 0; k < sizeof(Look) / sizeof(float); k++) pa[k] += (pb[k] - pa[k]) * w;
        return a;
    }
};

// =====================================================================================================
// Setup
// =====================================================================================================

bool LostPandaUniverse::init(int width, int height) {
    look_ = std::make_unique<Look>(Look::at(0.0));
    const std::string fv = ugl::FULLSCREEN_VS;
    progSky_ = compile(fv, sh::SKY, "paperpanda sky");
    progFar_ = compile(fv, sh::FAR, "paperpanda far");
    progMid_ = compile(fv, sh::MID, "paperpanda mid");
    progNear_ = compile(fv, sh::NEAR, "paperpanda near");
    progStage_ = compile(fv, sh::STAGE, "paperpanda stage");
    progCars_ = compile(fv, sh::CARS, "paperpanda cars");
    progFront_ = compile(fv, sh::FRONT, "paperpanda front");
    progDream_ = compile(fv, sh::DREAM, "paperpanda dream");
    progLay_ = compile(fv, sh::LAY, "paperpanda lay");
    progPanda_ = compile(fv, sh::PANDA, "paperpanda panda");
    progSprite_ = compile(sh::SPRITE_VS, sh::SPRITE_FS, "paperpanda sprite");
    progWeather_ = compile(fv, sh::WEATHER, "paperpanda weather");
    progCell_ = compile(sh::CELL_VS, sh::CELL_FS, "paperpanda cell");
    progPost_ = compile(fv, sh::POST, "paperpanda post");
    progShape_ = compile(sh::SHAPE_VS, sh::SHAPE_FS, "paperpanda shape");
    fibre_ = ugl::bakeNoise("float hash(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }\n");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    auto instanced = [&](GLuint& vao, GLuint& vbo) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < 3; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 12, (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(spriteVao_, spriteVbo_);
    instanced(cellVao_, cellVbo_);
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    mom_.breath = 1.3f; mom_.blinkT = 3.1f; mom_.sit = 1.f; mom_.mood = 0.55f;
    dad_.breath = 2.6f; dad_.blinkT = 4.3f; dad_.sit = 1.f; dad_.mood = 0.55f;
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void LostPandaUniverse::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * (float)width_ / height_;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    pxPerUnit_ = height_ / (2.f * hh);
    // the cub's spot: in the free band left of the HUD's left column, as big as it allows
    const float bandL = viewC_.x - hw, bandW = std::max(3.f, layout::LEFT_COLUMN[0] + 0.7f - bandL);
    famS_ = std::clamp(bandW / 9.5f, 0.55f, 1.f);
    kidH_ = 5.4f * famS_;
    xP_ = bandL + std::min(4.9f * famS_, bandW * 0.5f);
    // the reunion, in the free band right of the HUD's right column
    const float bandR0 = layout::RIGHT_COLUMN[2] - 0.6f, bandRW = (viewC_.x + hw) - bandR0;
    kidEndX_ = bandR0 + 0.20f * bandRW;
    momEndX_ = bandR0 + 0.47f * bandRW;
    dadEndX_ = bandR0 + 0.76f * bandRW;
    // a phone held upright: no room beside the columns; the way runs under the well, the drop's moon rises over it
    lift_ = 0.f;
    if (layout::compact) {
        lift_ = 7.3f;
        famS_ = std::clamp((viewC_.y + hh - 10.f) / 9.f, 0.5f, 0.8f);
        kidH_ = 5.4f * famS_;
        xP_ = -0.42f * hw;
        kidEndX_ = 0.02f * hw; momEndX_ = 0.32f * hw; dadEndX_ = 0.66f * hw;
    }
    pEnd_ = C_END + (kidEndX_ - xP_);
    // the drop's moon, in the same band, over the family's heads
    const float mR = std::clamp(0.46f * bandRW, 1.2f, 4.7f);
    disc_ = vec3(bandR0 + 0.53f * bandRW, 1.9f, mR);
    if (layout::compact) { const float r = std::clamp(0.42f * (viewC_.y + hh - 10.f), 1.f, 3.4f); disc_ = vec3(0.f, viewC_.y + hh - 1.15f * r + lift_, r); }
    vpWorld_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y + lift_ - hh, viewC_.y + lift_ + hh, -1.f, 1.f);
    // (on a small GPU three quarters of it, enlarged by FSR: six sheets, each a whole screen's drawing, then as many laid)
    const int wh = std::max(180, std::min(1440, worldLines(gfx::effectsLow() ? height_ * 3 / 4 : height_)));
    const int ww = std::max(320, (int)std::lround((float)wh * width_ / height_));
    sheet_.create(ww, wh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    world_.create(ww, wh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    soft_.create(std::max(1, ww / 4), std::max(1, wh / 4), GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
    back_.create(std::max(1, ww / 2), std::max(1, wh / 2), GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    glBindTexture(GL_TEXTURE_2D, back_.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 5); // (the smallest read: the bloom, POST)
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

LostPandaUniverse::~LostPandaUniverse() {
    for (ugl::Target* t : {&sheet_, &soft_, &world_, &back_}) t->destroy();
    for (GLuint p : {progSky_, progFar_, progMid_, progNear_, progStage_, progCars_, progFront_, progDream_, progLay_, progPanda_, progSprite_, progWeather_, progCell_, progPost_, progShape_})
        glDeleteProgram(p);
    for (GLuint v : {spriteVao_, cellVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, spriteVbo_, cellVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
    glDeleteTextures(1, &fibre_);
}

// =====================================================================================================
// Song, level, events
// =====================================================================================================

void LostPandaUniverse::setSong(const SongLook& t, float) {
    int v;
    if (t.variant >= 0) v = t.variant % SEASON_COUNT;
    else {
        if (t.hasSong && !t.minor && t.brightness > 0.55f) v = 1;          // blossoms for bright songs
        else if (t.hasSong && t.airWeight > 0.6f) v = 2;                   // snow for airy ones
        else if (t.hasSong && t.minor && t.brightness < 0.45f) v = 0;      // the rainy night for dark ones
        else v = (int)((t.seed >> 5) % SEASON_COUNT);
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % SEASON_COUNT;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0x9A4DAull);
}

void LostPandaUniverse::setLevel(int level, float, float seconds, float) {
    level = std::clamp(level, 0, 2);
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
    lvDur_ = std::clamp(seconds, rising ? 1.5f : 3.f, 6.f);
}

void LostPandaUniverse::drop(float strength) {
    dropMode_ = true;
    swell_ = std::max(swell_, 0.5f + 0.5f * strength);
}

vec2 LostPandaUniverse::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints LostPandaUniverse::hints() const {
    const Look l = Look::at(C_);
    TransitionHints h;
    h.background = lerp(l.veil, l.haze, 0.35f);
    h.light = false;
    h.ink = lin(0xfff2de);
    h.accent = lin(season(variant_).accent);
    h.styles = TS_INK | TS_LUMA;
    return h;
}

void LostPandaUniverse::onEvent(const GameEvent& ev, const Game& game) {
    const Season& se = season(variant_);
    switch (ev.type) {
    case GameEvent::HardDrop: {
        // a few scraps of the piece's paper blown out from under it
        float yLo = 99.f;
        for (auto& c : ev.cells) yLo = std::min(yLo, layout::cellPos((float)c.x, (float)c.y).y);
        for (auto& c : ev.cells) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            if (p.y > yLo + 0.01f || scraps_.size() > 200) continue;
            Scrap s;
            s.p = V(p.x + rng_.range(-0.4f, 0.4f), p.y - 0.46f);
            s.v = V(rng_.range(-2.2f, 2.2f), rng_.range(0.4f, 1.4f));
            s.life = rng_.range(0.4f, 0.7f);
            s.size = rng_.range(0.07f, 0.12f);
            s.turn = rng_.range(0.f, 6.f);
            s.spin = rng_.range(-9.f, 9.f);
            s.col = lin(se.piece[std::clamp(c.type, 0, 6)]);
            scraps_.push_back(s);
        }
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        float px[Game::H] = {};
        for (auto& cl : ev.cells) {
            if (cl.y < Game::HIDDEN) continue;
            const vec3 p = layout::cellPos((float)cl.x, (float)cl.y);
            int mask = 0;
            for (auto& o : ev.cells)
                if (o.y == cl.y && o.type == cl.type && std::abs(o.x - cl.x) == 1) mask |= o.x < cl.x ? 4 : 8;
            fading_.push_back({p.x, p.y, std::clamp(cl.type, 0, 6), mask, -0.012f * std::fabs(cl.x - 4.5f)});
            if (cl.y < Game::H) { rows[cl.y] = true; px[cl.y] = (float)cl.type; }
        }
        // each row's paper folds into a bird: out from behind the well's left side, then to the cub
        const float head = GY + (float)(pathY(P_) - GY0) - viewY_ + kidH_ * 0.9f;
        int n = 0;
        for (int y = 0; y < Game::H; y++) {
            if (!rows[y]) continue;
            Bird b;
            const float ry = layout::cellPos(0.f, (float)y).y;
            b.p = V(-4.2f - xP_, ry + lift_ - head);
            b.v = V(-6.f - rng_.range(0.f, 3.f), rng_.range(2.f, 6.f));
            b.age = -0.14f * n++;
            b.seed = rng_.uniform();
            b.size = rng_.range(0.72f, 0.92f) * famS_;
            b.col = lin(se.piece[(int)px[y]]);
            b.face = -1.f;
            if (birds_.size() >= 26) birds_.erase(birds_.begin());
            birds_.push_back(b);
        }
        if (std::max(1, ev.count) >= 4) { joy_ = std::max(joy_, 0.9f); act_ = A_HOP; actT_ = 0.f; actDur_ = 2.6f; }
        watch_ = 1.6f;
        lineDelay_ = 0.8f;
        break;
    }
    case GameEvent::TopOut: overT_ = 0.f; break;
    default: break;
    }
    (void)game;
}

// =====================================================================================================
// The puppets' life
// =====================================================================================================

void LostPandaUniverse::chooseAct(float mood, int stage, bool home) {
    const float sad = 1.f - mood;
    float w[A_COUNT] = {};
    w[A_STAND] = 0.8f;
    w[A_LOOK] = 1.4f;
    w[A_LOOKUP] = 0.9f;
    w[A_SIT] = stage == 3 ? 0.f : 0.6f + 1.0f * sad;
    w[A_WIPE] = mood < 0.45f ? 1.6f * sad * sad : 0.f;
    w[A_STROLL] = home || stage == 3 ? 0.f : 0.7f;
    w[A_BIRD] = birds_.empty() ? 0.f : 1.2f;
    w[A_HOP] = 1.4f * mood * mood;
    w[A_SIGH] = 0.9f * sad;
    w[A_LOOKBACK] = 0.8f * sad;
    w[A_HUG] = home ? 3.0f : 0.f;
    w[A_MUNCH] = stage >= 6 && !home ? 1.6f : 0.f;
    int a = rng_.weighted(w);
    if (a == act_ && a != A_HUG) a = rng_.weighted(w);
    act_ = a;
    actT_ = 0.f;
    static const float DUR[A_COUNT][2] = {{2.5f, 4.f}, {4.f, 7.f}, {3.f, 5.f}, {6.f, 10.f}, {4.f, 5.f}, {3.f, 4.5f},
                                          {4.f, 6.f}, {2.4f, 3.f}, {3.f, 4.f}, {3.f, 5.f}, {6.f, 10.f}, {5.f, 8.f}};
    actDur_ = rng_.range(DUR[a][0], DUR[a][1]);
    if (a == A_STROLL) stroll_ = std::min(P_ + rng_.range(0.6f, 1.1f), lineTarget_ + 1.3);
}

void LostPandaUniverse::updatePose(Pose& p, float dt, const Pose& t, float rate) {
    const float headV = p.tilt;
    p.turn = approach(p.turn, t.turn, rate * 0.9f, dt);
    p.tilt = approach(p.tilt, t.tilt, rate, dt);
    p.lookX = approach(p.lookX, t.lookX, rate * 2.f, dt);
    p.lookY = approach(p.lookY, t.lookY, rate * 2.f, dt);
    p.sit = approach(p.sit, t.sit, rate * 1.1f, dt);
    p.wipe = approach(p.wipe, t.wipe, rate * 1.1f, dt);
    p.tear = approach(p.tear, t.tear, rate * 0.5f, dt);
    p.hop = approach(p.hop, t.hop, 22.f, dt);
    p.lean = approach(p.lean, t.lean, rate, dt);
    p.arms = approach(p.arms, t.arms, rate * 1.4f, dt);
    p.joy = approach(p.joy, t.joy, rate * 3.f, dt);
    p.hug = approach(p.hug, t.hug, rate * 0.7f, dt);
    p.munch = approach(p.munch, t.munch, 7.f, dt);
    p.surprise = approach(p.surprise, t.surprise, 6.f, dt);
    p.climb = approach(p.climb, t.climb, 14.f, dt);
    p.mood = approach(p.mood, t.mood, 0.5f, dt);
    p.breath += dt * (TAU / 3.4f) * (1.f + 0.6f * p.walk);
    p.blinkAge += dt;
    p.blinkT -= dt;
    if (p.blinkT <= 0.f) {
        p.blinkAge = 0.f;
        p.blinkT = rng_.chance(0.2f) ? 0.35f : rng_.range(2.2f, 5.5f);
    }
    p.blink = p.blinkAge < 0.18f ? std::sin(p.blinkAge / 0.18f * PI) : 0.f;
    // the ears bounce with the steps, the hops and the head
    const float target = 0.35f * std::fabs(std::sin(p.phase)) * p.walk + 3.f * p.hop + (p.tilt - headV) * 3.f;
    for (int i = 0; i < 2; i++) {
        float &e = i == 0 ? p.earN : p.earF, &v = i == 0 ? p.earVN : p.earVF;
        v += (120.f * (target - e) - 7.f * v) * dt;
        e = std::clamp(e + v * dt, -1.f, 1.f);
    }
    if (rng_.chance(dt * 0.25f)) (rng_.chance(0.5f) ? p.earVN : p.earVF) += rng_.range(-7.f, 7.f);
}

void LostPandaUniverse::updateKid(float dt, float stageMood) {
    Pose t;
    const bool home = P_ >= pEnd_ - 0.05;
    const float mood = std::clamp(stageMood + 0.35f * joy_ + 0.01f * (float)birds_.size() + 0.5f * reunion_ - (overT_ >= 0.f ? 0.5f : 0.f), 0.f, 1.f);
    t.mood = mood;
    t.turn = 0.55f; t.lookX = 0.5f; t.lookY = -0.4f * (1.f - mood); t.tilt = -0.05f * (1.f - mood);
    actT_ += dt;
    watch_ = std::max(0.f, watch_ - dt);
    if (overT_ >= 0.f) {
        t.sit = 1.f; t.tilt = -0.16f; t.turn = 0.15f; t.lookY = -1.f; t.tear = overT_ > 1.5f ? 1.f : 0.f;
    } else if (travelling_) {
        t.turn = 0.78f; t.tilt = -0.05f * (1.f - mood); t.lookX = 1.f; t.lookY = 0.f;
        t.lean = std::min(1.f, speed_ / 4.f);
        actT_ = 0.f; act_ = A_STAND; actDur_ = rng_.range(1.f, 2.5f);
    } else {
        if (actT_ > actDur_) chooseAct(mood, stageAt_, home);
        const float a = actT_, in = smoothstepf(0.f, 0.5f, a) * (1.f - smoothstepf(actDur_ - 0.6f, actDur_, a));
        switch (act_) {
        case A_LOOK: {
            const float k = std::sin(a * 0.9f);
            t.turn = 0.15f + 0.65f * smoothstepf(-0.5f, 0.5f, k); t.lookX = k > 0.f ? 1.f : -0.8f; t.tilt = 0.06f * k;
            break;
        }
        case A_LOOKUP: t.tilt = 0.17f * in; t.lookY = 1.f; t.turn = 0.35f; break;
        case A_SIT:
            t.sit = smoothstepf(0.2f, 0.6f, a) * (1.f - smoothstepf(actDur_ - 0.8f, actDur_ - 0.3f, a));
            t.turn = 0.2f + 0.2f * std::sin(a * 0.4f); t.lookY = -0.7f * (1.f - mood); t.tilt = 0.05f * std::sin(a * 0.7f);
            break;
        case A_WIPE:
            t.tear = a < 2.3f ? 1.f : 0.f; t.wipe = (a > 1.5f && a < 3.4f) ? 1.f : 0.f; t.tilt = -0.09f; t.turn = 0.12f; t.lookY = -0.8f;
            break;
        case A_STROLL: t.turn = 0.75f; t.lookX = 1.f; break;
        case A_BIRD: t.lookY = 0.9f; t.tilt = 0.12f; t.turn = 0.3f + 0.4f * std::sin(a * 0.8f); t.lookX = std::sin(a * 0.8f); t.joy = a > 2.f && a < 3.4f ? 1.f : 0.f; break;
        case A_HOP:
            t.hop = a < 2.0f ? 0.16f * std::fabs(std::sin(a * PI / 0.5f)) : 0.f; t.arms = 0.8f * in; t.joy = in > 0.5f; t.turn = 0.25f;
            break;
        case A_SIGH: t.tilt = -0.10f * in; t.lookY = -1.f; t.turn = 0.2f; t.lean = -0.2f * in; break;
        case A_LOOKBACK: t.turn = 0.55f - 0.95f * in; t.lookX = -1.f; break;
        case A_MUNCH: t.munch = in; t.turn = 0.3f; t.joy = std::fmod(a, 3.f) > 1.6f ? 1.f : 0.f; break;
        case A_HUG: t.joy = in > 0.4f; t.turn = 0.55f; t.tilt = -0.10f; t.lean = 0.5f; t.hug = 1.f; break;
        default: break;
        }
        if (watch_ > 0.f && act_ != A_HUG && act_ != A_HOP) { t.turn = 0.7f; t.lookX = 1.f; t.lookY = 0.9f; t.tilt = 0.13f; t.sit = t.wipe = 0.f; t.joy = 0.f; }
    }
    // the end: it sees its family, stops, then runs to them
    if (noticeT_ > 0.f && overT_ < 0.f) {
        t.sit = t.wipe = t.tear = 0.f;
        if (!home) {
            const bool stop = noticeT_ < 1.6f;
            t.turn = 0.8f; t.lookX = 1.f; t.lookY = 0.2f; t.tilt = stop ? 0.07f : 0.f; t.arms = stop ? 0.f : 0.7f;
            t.joy = stop ? 0.f : 1.f; t.surprise = stop ? 1.f : 0.f;
            t.hop = stop && noticeT_ > 0.8f ? 0.10f * std::fabs(std::sin((noticeT_ - 0.8f) * PI / 0.4f)) : 0.f;
            act_ = A_HUG; actT_ = 0.f; actDur_ = 9.f;
        } else { act_ = A_HUG; t.hug = 1.f; t.turn = 0.6f; }
    }
    // the drop: up on a shoot of bamboo that bursts from the ground under it, holding on, laughing (aboard, at the window)
    if (dropMode_ && dream_ > 0.02f && overT_ < 0.f && act_ != A_HUG) {
        const float b2 = std::sin((float)beat_ * PI);
        t.sit = t.wipe = t.tear = 0.f; t.mood = 1.f;
        t.joy = std::fmod(dreamBeat_, 8.f) > 3.f ? 1.f : 0.f; t.surprise = dreamBeat_ < 2.f ? 1.f : 0.f;
        t.turn = 0.5f; t.lookY = 0.7f; t.tilt = 0.06f + 0.05f * b2;
        if (stageAt_ == 3 || stageAt_ == 4) { t.arms = 0.8f; t.hop = 0.07f * std::fabs(b2); }
        else { t.climb = 1.f; t.arms = 0.f; }
    }
    t.phase = kid_.phase;
    updatePose(kid_, dt, t, 4.f);
}

void LostPandaUniverse::updateBirds(float dt) {
    const int n = (int)birds_.size();
    const float roomL = viewC_.x - viewH_.x + 0.8f - xP_, roomR = layout::compact ? 6.f : layout::LEFT_COLUMN[0] - 0.2f - xP_; // the band left of the HUD
    for (int i = 0; i < n; i++) {
        Bird& b = birds_[i];
        b.age += dt;
        if (b.age < 0.f) continue;
        b.out = approach(b.out, b.age > 0.9f ? 1.f : 0.f, 3.f, dt);
        // each its own slow round above the cub, wandering; gusts of joy lift them all
        const float s = b.seed * 40.f, w = 0.45f + 0.3f * b.seed;
        const float rad = 0.6f + 2.6f * std::fmod(b.seed * 7.3f, 1.f), hgt = 1.0f + 5.2f * std::fmod(b.seed * 3.7f + i * 0.13f, 1.f) * famS_;
        vec2 goal = V(0.2f + rad * std::cos(time_ * w + s) + 0.6f * std::sin(time_ * 0.31f + s * 2.f),
                      hgt + 0.7f * std::sin(time_ * w * 1.7f + s * 1.3f) + 2.2f * dream_);
        goal.x = std::clamp(goal.x, roomL, roomR);
        const float k = 1.6f + 1.2f * b.out;
        vec2 a = V((goal.x - b.p.x) * k - b.v.x * 1.5f, (goal.y - b.p.y) * k - b.v.y * 1.5f);
        const float al = std::sqrt(a.x * a.x + a.y * a.y), am = 26.f;
        if (al > am) a = V(a.x * am / al, a.y * am / al);
        b.v = V(b.v.x + a.x * dt, b.v.y + a.y * dt);
        b.p = V(b.p.x + b.v.x * dt, b.p.y + b.v.y * dt);
        // it beats its wings to climb, glides down
        const float effort = std::clamp(0.45f + 0.25f * b.v.y + 0.1f * a.y, 0.12f, 1.f);
        b.flap += dt * (5.f + 13.f * effort);
        if (std::fabs(b.v.x) > 0.25f) b.face = approach(b.face, b.v.x > 0.f ? 1.f : -1.f, 7.f, dt);
        b.perch = effort;
    }
}

// =====================================================================================================
// The way
// =====================================================================================================

float LostPandaUniverse::rideS() const { return T_RIDE_S * std::min(1.f, 1.f / paceScale()); }

// The game's lines -> where the cub should be; the train decides the rest: it comes on its own timetable, waits for the
// cub with its doors open, carries it to the works; lines cleared meanwhile are banked, it walks on with them.
void LostPandaUniverse::travel(const Frame& f, float wdt) {
    const Game& game = f.game;
    const float lines = f.bare ? lines_ : paceLines(game, (float)extraLines(time_));
    if (linesShown_ >= 0 && lines < lines_ && !game.over()) { // a new game: back to the street
        placed_ = false;
        birds_.clear();
        kid_.sit = 0.f;
    }
    lines_ = linesShown_ = lines;
    if (!placed_) {
        lineTarget_ = lines >= LINES_AT[STAGES] ? pEnd_ : wayOf(lines);
        P_ = lineTarget_;
        vel_ = 0.0;
        linesWalk_ = lines;
        noticeT_ = arriveT_ = leaveT_ = trainT_ = door_ = 0.f;
        if (P_ >= XA - 0.05) { train_ = T_GONE; trainX_ = -1000.0; P_ = std::max(P_, XA + 1.2); }
        else if (P_ > XB - 1.0) {
            const double want = (P_ - XB) / (XA - XB);
            double lo = 0.0, hi = 1.0;
            for (int i = 0; i < 40; i++) { const double m = 0.5 * (lo + hi); (rideF(m) < want ? lo : hi) = m; }
            train_ = T_RIDE; rideT_ = (float)(lo * rideS());
            trainX_ = XB - DOOR + (XA - XB) * rideF(lo);
            P_ = trainX_ + DOOR;
        } else { train_ = T_AWAY; trainX_ = XB - DOOR - 200.0; }
        stroll_ = P_;
        C_ = train_ == T_RIDE ? XB + (XA - XB) * rideCamF(rideT_ / rideS()) : std::min(P_, C_END);
        camY_ = (float)(pathY(P_) - GY0);
        placed_ = true;
    }
    lineDelay_ -= wdt;
    if (lineDelay_ <= 0.f) linesWalk_ = lines_;
    lineTarget_ = linesWalk_ >= LINES_AT[STAGES] ? pEnd_ : wayOf(linesWalk_);
    const bool riding = train_ == T_RIDE;
    double target = lineTarget_, cap = pEnd_;
    if (P_ < 78.0 || (P_ > XA + 2.0 && P_ < C_END - 2.0)) target = std::max(target, std::min(stroll_, lineTarget_ + 1.3));
    if (P_ < XB - 0.03) {
        cap = XB - 1.2;
        if (train_ == T_WAIT && door_ > 0.95f && lineTarget_ >= XB - 2.2) target = cap = XB;
        if (P_ > XB - 1.1) target = cap = XB;                               // (mid-step: it finishes the step)
    } else if (P_ < XA - 0.05) target = cap = P_;                           // aboard: the train carries it
    else {
        target = std::max(target, XA + 1.2);
        if (train_ == T_TERM && door_ < 0.95f && P_ < XA + 0.5) cap = XA;
    }
    // the end: the cub sees its family, stops a moment, then runs to them
    if (linesWalk_ >= LINES_AT[STAGES] && P_ >= C_END - 0.1) noticeT_ += wdt;
    if (noticeT_ < 1.6f) cap = std::min(cap, C_END);
    target = std::min(target, cap);
    if (overT_ >= 0.f && !riding) target = std::min(target, P_);
    if (dropMode_ && dream_ > 0.02f && noticeT_ <= 0.f && !riding && P_ < C_END) target = std::min(target, P_ + 0.01); // (up on its bamboo)
    const double dist = target - P_;
    const bool lineWalk = dist > 0.05;
    double vmax = lineWalk ? std::min(6.5, lerpf(1.6f, 2.6f, kid_.mood) + std::max(0.0, dist - 6.0) * 0.14) : 0.5;
    if (P_ > 79.0 && P_ < 95.0) vmax = std::min(vmax, 1.4);                 // careful on the stairs
    if ((P_ > XB - 1.2 && P_ < XB + 0.1) || (P_ > XA - 0.1 && P_ < XA + 1.0)) vmax = std::min(vmax, 1.1);
    if (noticeT_ >= 1.6f && P_ < pEnd_) vmax = 5.2;                         // running to them
    {   // (testing: with REFALL_GROW_RATE the cub keeps up with the growing lines)
        static const double grow = std::getenv("REFALL_GROW_RATE") ? std::atof(std::getenv("REFALL_GROW_RATE")) : 0.0;
        vmax += grow * 2.5;
    }
    if (!riding) {
        const double want = std::clamp(dist * 1.1, 0.0, vmax);
        vel_ += (want - vel_) * (1.0 - std::exp(-2.6 * wdt));
        if (dist < 0.002 && vel_ < 0.02) vel_ = 0.0;
        const double before = P_;
        P_ += vel_ * wdt;
        if (P_ > cap) { P_ = std::max(before, cap); vel_ = 0.0; }
    }
    // the train, on its own clock
    trainT_ += wdt;
    switch (train_) {
    case T_AWAY:
        trainX_ = XB - DOOR - 200.0;
        door_ = 0.f;
        if (trainT_ >= T_GAP) { train_ = T_ARRIVE; trainT_ = 0.f; }
        break;
    case T_ARRIVE: {
        const double u = std::min(1.0, trainT_ / (double)T_ARRIVE_S);
        trainX_ = XB - DOOR - 130.0 * (1.0 - u) * (1.0 - u);
        if (u >= 1.0) { train_ = T_WAIT; trainT_ = 0.f; }
        break;
    }
    case T_WAIT: {
        trainX_ = XB - DOOR;
        const bool closing = P_ >= XB - 0.03 && trainT_ > T_DOOR_S;
        door_ = std::clamp(door_ + wdt / T_DOOR_S * (closing ? -1.f : 1.f), 0.f, 1.f);
        if (closing && door_ <= 0.f) { train_ = T_RIDE; rideT_ = 0.f; }
        break;
    }
    case T_RIDE: {
        rideT_ += wdt;
        const double u = rideT_ / rideS(), x = XB - DOOR + (XA - XB) * rideF(u);
        vel_ = (x - trainX_) / std::max((double)wdt, 1e-4);
        trainX_ = x;
        door_ = 0.f;
        P_ = trainX_ + DOOR;
        if (u >= 1.0) { train_ = T_TERM; leaveT_ = 0.f; P_ = XA; vel_ = 0.0; }
        break;
    }
    case T_TERM:
        trainX_ = XA - DOOR;
        if (P_ > XA + 1.15) leaveT_ += wdt;
        door_ = std::clamp(door_ + wdt * (leaveT_ > 0.5f ? -1.f : 1.f), 0.f, 1.f);
        if (leaveT_ > 0.5f && door_ <= 0.f) { train_ = T_LEAVE; trainT_ = 0.f; }
        break;
    case T_LEAVE: {
        const double u = trainT_ / 14.0;
        trainX_ = XA - DOOR - 190.0 * u * u;
        if (u >= 1.0) train_ = T_GONE;
        break;
    }
    default: trainX_ = -1000.0; break;
    }
    speed_ = (float)std::min(vel_, 5.0);
    travelling_ = !riding && (lineWalk || vel_ > 0.12);
    const bool ridingNow = train_ == T_RIDE;
    const double c0 = C_;
    double cT = std::min(P_, C_END);
    if (ridingNow) {
        cT = XB + (XA - XB) * rideCamF(rideT_ / rideS());
        C_ += (XA - XB) * (rideCamF(rideT_ / rideS()) - rideCamF((rideT_ - wdt) / rideS()));
    }
    C_ += (cT - C_) * (1.0 - std::exp(-(ridingNow ? 2.5 : 1.1) * wdt));
    if (wdt > 0.f) camV_ = (C_ - c0) / wdt;
    camY_ = approach(camY_, (float)(pathY(P_) - GY0), ridingNow ? 3.f : 1.6f, wdt);
    const float stride = 0.52f * kidH_;
    if (!ridingNow) kid_.phase += (float)(vel_ * wdt) * TAU / stride;
    kid_.walk = approach(kid_.walk, ridingNow ? 0.f : saturate(speed_ / 1.1f), 6.f, wdt);
    reunion_ = smoothstepf((float)(C_END - 12.0), (float)pEnd_, (float)P_);
    arriveT_ = P_ >= pEnd_ - 0.05 ? arriveT_ + wdt : 0.f;
}

// =====================================================================================================
// Drawing helpers
// =====================================================================================================

void LostPandaUniverse::cell(float x, float y, float size, int mask, int type, float alpha, int mode, float fold, float flash) {
    if (alpha <= 0.003f) return;
    vec3 c = hex(season(variant_).piece[std::clamp(type, 0, 6)]) * (1.f - 0.45f * over_);
    cells_.push_back({{x, y, size, (float)mask}, {c.x, c.y, c.z, alpha}, {(float)mode, fold, PATTERN[std::clamp(type, 0, 6)], flash}});
}

void LostPandaUniverse::buildBoard(const Game& g) {
    // a cell's neighbours of the same piece: above, below, left, right, then the corners (above left, above right, below left, below right)
    static const int N8[8][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    auto pieceMask = [&](const int (&cs)[4][2], int i) {
        int m = 0;
        for (int k = 0; k < 8; k++)
            for (auto& c : cs)
                if (c[0] == cs[i][0] + N8[k][0] && c[1] == cs[i][1] + N8[k][1]) m |= 1 << k;
        return m;
    };
    for (int y = Game::HIDDEN; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            int m = 0;
            for (int k = 0; k < 8; k++) {
                const int xx = x + N8[k][0], yy = y + N8[k][1];
                if (xx >= 0 && xx < Game::W && yy >= 0 && yy < Game::H && g.rowOffset(yy) == g.rowOffset(y) && g.samePiece(x, y, xx, yy)) m |= 1 << k;
            }
            cell(p.x, p.y, 1.f, m, c.type, 1.f, 0, 0.f, c.flash * 0.5f);
        }
    for (const Fading& f : fading_) {
        const float u = saturate(f.t / CLEAR_T);
        cell(f.x, f.y, 1.f, f.mask, f.type, 1.f, 0, u * u);
    }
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
                if (gc[i][1] < Game::HIDDEN) continue;
                const vec3 w = layout::cellPos((float)gc[i][0], (float)gc[i][1]);
                cell(w.x, w.y, 1.f, pieceMask(gc, i), p.type, 0.8f, 1);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (int i = 0; i < 4; i++) {
            if (cells[i][1] < Game::HIDDEN - 1) continue;
            const vec3 w = layout::cellPos(cells[i][0] + dx, cells[i][1] + dy);
            cell(w.x, w.y, 1.f, pieceMask(cells, i), p.type, 1.f, 0);
        }
    }
    auto preview = [&](int type, vec2 center, float sc, float alpha) {
        if (type < 0) return;
        Piece p{type, 0, 0, 0};
        int cs[4][2];
        g.pieceCells(p, cs);
        float minx = 9, maxx = -9, miny = 9, maxy = -9;
        for (auto& c : cs) {
            minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
            miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
        }
        for (int i = 0; i < 4; i++)
            cell(center.x + (cs[i][0] - (minx + maxx) * 0.5f) * sc, center.y - (cs[i][1] - (miny + maxy) * 0.5f) * sc, sc, pieceMask(cs, i), type, alpha, 0);
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
    std::stable_sort(cells_.begin(), cells_.end(), [](const CellInst& a, const CellInst& b) { return a.c[0] > b.c[0]; }); // the ghost first
}

void LostPandaUniverse::sprite(vec2 p, float size, const vec3& col, float alpha, int mode, float turn, float flap) {
    if (alpha <= 0.004f || size <= 0.f) return;
    sprites_.push_back({{p.x, p.y, size, (float)mode}, {col.x, col.y, col.z, alpha}, {turn, flap, 0.f, 0.f}});
}

void LostPandaUniverse::drawSprites(const mat4& vp) {
    if (sprites_.empty()) return;
    glUseProgram(progSprite_);
    sheetUniforms(progSprite_, 1.f);
    setMat(progSprite_, "uVP", vp);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(spriteVao_);
    glBindBuffer(GL_ARRAY_BUFFER, spriteVbo_);
    glBufferData(GL_ARRAY_BUFFER, sprites_.size() * sizeof(SpriteInst), sprites_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)sprites_.size());
    sprites_.clear();
}

void LostPandaUniverse::sheetUniforms(GLuint pr, float k) {
    const Look& l = *look_;
    const Season& se = season(variant_);
    set2f(pr, "uViewC", viewC_.x, viewC_.y + lift_);
    set2f(pr, "uViewH", viewH_.x, viewH_.y);
    set1f(pr, "uD", (float)(C_ - xP_));
    set1f(pr, "uCamY", viewY_);
    set1f(pr, "uK", k);
    set1f(pr, "uPx", 2.f * viewH_.y / world_.h);
    set1f(pr, "uTime", time_);
    set1f(pr, "uBeat", (float)std::fmod(beat_, 4096.0));
    set1f(pr, "uPeak", smoothstepf(1.1f, 2.f, lv_));
    set1f(pr, "uDream", dream_);
    set1f(pr, "uDreamT", dreamBeat_);
    set3f(pr, "uDisc", disc_);
    set1f(pr, "uFold", fold_);
    set1f(pr, "uHome", inMoon_ ? 1.f : 0.f);
    set1f(pr, "uSnow", se.lying);
    set3f(pr, "uLight", l.light);
    set3f(pr, "uHaze", l.haze);
    set3f(pr, "uSkyT", l.skyT);
    set3f(pr, "uSkyM", l.skyM);
    set3f(pr, "uSkyH", l.skyH);
    set3f(pr, "uWarm", vec3(1.0f, 0.55f, 0.20f));
    float lf[16];
    for (int i = 0; i < 4; i++) { const vec3 c = lin(se.leaf[i]); lf[i * 4] = c.x; lf[i * 4 + 1] = c.y; lf[i * 4 + 2] = c.z; lf[i * 4 + 3] = 0.f; }
    glUniform4fv(ugl::U(pr, "uLeaf"), 4, lf);
}

// a sheet drawn alone, then laid on the picture: its shadow, its haze, its fibres
void LostPandaUniverse::beginSheet(GLuint pr, float k) {
    sheet_.bind();
    glDisable(GL_BLEND);
    glUseProgram(pr);
    sheetUniforms(pr, k);
}

void LostPandaUniverse::lay(const Lay& l) {
    // its coverage, small, for the shadow (a blit heeds the scissor)
    const GLboolean cutOut = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sheet_.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, soft_.fbo);
    glBlitFramebuffer(0, 0, sheet_.w, sheet_.h, 0, 0, soft_.w, soft_.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    if (cutOut) glEnable(GL_SCISSOR_TEST);
    world_.bind();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progLay_);
    sheetUniforms(progLay_, l.k);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sheet_.tex);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, soft_.tex);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, fibre_);
    glActiveTexture(GL_TEXTURE0);
    set1i(progLay_, "uSheet", 0);
    set1i(progLay_, "uSoft", 1);
    set1i(progLay_, "uFib", 2);
    set2f(progLay_, "uTexel", 1.f / sheet_.w, 1.f / sheet_.h);
    const float u = 0.5f / viewH_.x, v = 0.5f / viewH_.y;
    set2f(progLay_, "uDrop", l.dx * u, l.dy * v);
    set3f(progLay_, "uHz", look_->haze);
    set1f(progLay_, "uHazeA", l.haze);
    set1f(progLay_, "uShadow", l.shadow);
    set1f(progLay_, "uSoftR", l.soft * pxPerUnit_ * (float)world_.h / height_);
    set1f(progLay_, "uBlur", l.blur * u);
    set1f(progLay_, "uAlpha", l.alpha);
    set1f(progLay_, "uGrain", l.grain);
    const double ox = std::fmod((C_ - xP_) * l.k * 1080.0 / (2.0 * viewH_.y), 256.0 * 200.0);
    set2f(progLay_, "uGrainO", (float)std::floor(ox), (float)std::floor(viewY_ * l.k * 1080.f / (2.f * viewH_.y)) + 53.f * l.k * 10.f);
    ugl::drawFullscreen();
}

// the picture so far, half size and blurred down: the wet ground's mirror, the well's tracing paper, the lights' bloom
void LostPandaUniverse::backMips() {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, world_.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, back_.fbo);
    glBlitFramebuffer(0, 0, world_.w, world_.h, 0, 0, back_.w, back_.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, back_.tex);
    glGenerateMipmap(GL_TEXTURE_2D);
}

void LostPandaUniverse::drawPanda(const Pose& p, vec2 feet, float h, float face, float adult, float alpha, const vec3& light, float roll) {
    if (alpha <= 0.003f) return;
    const float x0 = feet.x - 0.75f * h, x1 = feet.x + 0.75f * h;
    if (x1 < viewC_.x - viewH_.x || x0 > viewC_.x + viewH_.x) return;
    GLuint pr = progPanda_;
    sheet_.bind();
    glDisable(GL_BLEND);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    // only its own part of the sheet, and of the picture
    const float sx = (float)sheet_.w / (2.f * viewH_.x), sy = (float)sheet_.h / (2.f * viewH_.y);
    const int bx = (int)((x0 - viewC_.x + viewH_.x) * sx) - 40, by = (int)((feet.y - 0.25f * h - viewC_.y - lift_ + viewH_.y) * sy) - 40;
    glEnable(GL_SCISSOR_TEST);
    glScissor(bx, by, (int)((x1 - x0) * sx) + 80, (int)(1.75f * h * sy) + 80);
    glUseProgram(pr);
    sheetUniforms(pr, 1.f);
    set3f(pr, "uLight", light);
    set3f(pr, "uRim", look_->rim);
    set2f(pr, "uPos", feet.x, feet.y);
    set1f(pr, "uH", h);
    set1f(pr, "uFace", face);
    set1f(pr, "uAdult", adult);
    set1f(pr, "uRoll", roll);
    set4f(pr, "uA", p.turn, p.walk, p.phase, p.sit);
    set4f(pr, "uB", p.mood, p.tilt, p.hop, p.lean);
    set4f(pr, "uE", p.blink, p.joy, p.surprise, p.munch);
    set4f(pr, "uF", p.arms, p.wipe, p.tear, p.hug);
    set4f(pr, "uG", p.lookX, p.lookY, p.breath, p.climb);
    set2f(pr, "uEars", p.earN, p.earF);
    ugl::drawFullscreen();
    lay({1.f, 0.f, 0.42f, 0.10f, 0.16f, -0.14f, 0.f, 0.55f, alpha});
    glDisable(GL_SCISSOR_TEST);
}

void LostPandaUniverse::drawHud(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    std::vector<float> v;
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? r.color : r.accent ? hex(season(variant_).accent) : ugl::toSrgb(look_->veil);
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

HudInk LostPandaUniverse::hudInk(const HudText&) {
    HudInk i;
    i.pale = lerp(hex(0xfff4e2), ugl::toSrgb(bridge_.ink), bridge_.amount);
    i.deep = hex(0x241634);
    i.accent = lerp(hex(season(variant_).accent), i.pale, 0.35f);
    return i;
}

void LostPandaUniverse::hudLine(const HudText& h, text::Line& out) {
    text::Font *sans = text::font(FONT_SANS), *ital = text::font(FONT_ITAL);
    const float b = smoothstepf(0.3f, 0.95f, bridge_.amount), dim = 1.f - dimT_ * 0.4f;
    const vec3 ink = lerp(hex(0xfff4e2), ugl::toSrgb(bridge_.ink), b) * dim, accent = lerp(hex(season(variant_).accent), ugl::toSrgb(bridge_.ink), b) * dim;
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_UNIVERSE: {
        std::string name, var;
        text::splitUniverse(h.text, name, var);
        size_t n = 1;
        while (n < var.size() && ((unsigned char)var[n] & 0xC0) == 0x80) n++;
        if (!var.empty()) var = var.substr(0, n) + text::lower(var.substr(n));
        const float sz = base * 0.95f, tr = sz * 0.28f, vsz = base * 1.3f, gap = base * 0.75f, a = saturate(0.35f + h.alpha * 1.6f);
        const float dy = -sz * 0.22f + text::capHeight(ital) * vsz - text::capHeight(sans) * sz;
        put(sans, name, sz, tr, ink, a);
        if (!var.empty()) {
            text::Span& v = out.add(var, ital, vsz, accent, 0.f, a * 0.9f);
            v.gap = (gap - tr) / vsz;
            v.dy = dy;
        }
        text::Span& st = out.add(stageName_, ital, vsz, ink, 0.f, a * 0.72f);
        st.gap = (gap * 1.3f - (var.empty() ? tr : 0.f)) / vsz;
        st.dy = dy;
        break;
    }
    case HUD_SECTION: put(sans, h.text, base * 0.9f, base * 0.45f, ink, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(ital, h.text, base * 1.65f, 0.f, ink, h.alpha * 1.3f, -base * 0.35f); break;
    case HUD_INFO: put(sans, h.text, base * 0.66f, base * 0.12f, ink, saturate(alpha * 1.3f) * 0.8f); break;
    case HUD_LABEL: put(sans, h.text, base * 0.78f, base * 0.42f, lerp(ink, accent, 0.5f), saturate(alpha * 1.2f) * 0.92f); break;
    case HUD_VALUE: put(sans, h.text, base * 1.05f, base * 0.04f, ink, alpha); break;
    case HUD_NOTICE: put(ital, h.text, base * 1.55f, 0.f, accent, alpha); break;
    case HUD_KEY: put(sans, h.text, base * 0.75f, base * 0.06f, ink, alpha); break;
    case HUD_TOAST: put(sans, h.text, base * 1.3f, base * 0.45f, ink, alpha, -base * 0.2f); break;
    case HUD_TOAST_SUB: put(ital, h.text, base * 1.4f, 0.f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * height_ / 1080.f) put(ital, h.text, base * 1.3f, 0.f, ink, alpha, -base * 0.1f);
        else put(sans, h.text, base * 0.85f, base * 0.14f, h.accent ? accent : ink, alpha);
        break;
    default: put(sans, h.text, base * 0.85f, base * 0.12f, h.accent ? accent : ink, alpha); break;
    }
    lettering_.glsl = sh::LETTER;
    lettering_.p0 = vec4(lerp(ugl::toSrgb(look_ ? look_->veil : vec3(0.f)), ugl::toSrgb(bridge_.color), b), 0.8f);
    out.lettering = &lettering_;
    out.alpha = saturate(fade_);
}

// =====================================================================================================
// The drop: home breaks through
// =====================================================================================================

void LostPandaUniverse::dreamLook(Look& l) const {
    // the sky of home comes with it: jade and gold over the city, rose and violet over the woods, each sheet about as
    // bright as the one it replaces
    const float woods = (float)(smd(1360.0, 1385.0, C_) * (1.0 - smd(1466.0, 1482.0, C_)));
    auto turn = [&](vec3& c, unsigned city, unsigned wood, float gain) {
        const vec3 t = lerp(lin(city), lin(wood), woods);
        const float k = std::clamp((ugl::luma(c) * gain + 0.012f) / std::max(0.01f, ugl::luma(t)), 0.05f, 1.6f);
        c = lerp(c, t * k, dream_ * 0.92f);
    };
    turn(l.skyT, 0x0a5080, 0x4a2a9a, 1.1f);
    turn(l.skyM, 0x0f9a90, 0xc84a9a, 1.15f);
    turn(l.skyH, 0x58d088, 0xffa060, 1.0f);
    turn(l.haze, 0x2aa890, 0xd870a0, 1.0f);
    turn(l.sun, 0xffe890, 0xfff0a0, 1.05f);
    turn(l.cloudA, 0x0f8a80, 0x8a3aa0, 1.1f);
    turn(l.cloudB, 0xc8d868, 0xff90a0, 1.2f);
    const float bar = std::fmod(dreamBeat_, 4.f), e = dream_ * dream_ * (3.f - 2.f * dream_);
    l.sunX = lerpf(l.sunX, disc_.x, e);
    l.sunY = lerpf(l.sunY, disc_.y + viewY_ * 0.05f, e);
    l.sunR = lerpf(l.sunR, disc_.z * (1.f + 0.05f * std::exp(-bar * 1.6f) * std::cos(bar * 5.f)), e);
    l.sunA = lerpf(l.sunA, 1.f, e);
    l.cloud *= 1.f - 0.5f * e;
    const vec3 warm = lerp(l.light, vec3(0.80f, 0.92f, 0.62f) * std::max(0.55f, ugl::luma(l.light)), 0.5f * dream_);
    l.light = warm;
}

float LostPandaUniverse::climbY() const {
    if (dream_ <= 0.f || kid_.climb < 0.01f) return 0.f;
    const float t = dreamBeat_ * 0.8f, spring = 1.f - std::exp(-6.f * t) * std::cos(7.f * t);
    const float top = (layout::compact ? 0.6f : camY_ < -3.f ? 2.6f : 5.2f) * famS_, bars = std::min(3.f, std::floor(dreamBeat_ / 4.f));
    const float step = bars > 0.f ? (1.f - std::exp(-std::fmod(dreamBeat_, 4.f) * 4.f)) : 1.f;
    const float down = smoothstepf(0.f, 1.f, dream_);
    return (top * spring + (layout::compact ? 0.f : 0.45f) * std::max(0.f, bars - 1.f + step)) * down * std::min(1.f, kid_.climb * 1.4f);
}

void LostPandaUniverse::drawDream(int plane) {
    const float k = plane == 0 ? 0.5f : plane == 1 ? 1.f : 1.35f;
    beginSheet(progDream_, k);
    const float floor = GY + (float)(pathY(P_) - GY0) - viewY_, rise = climbY();
    set1f(progDream_, "uWhich", (float)plane);
    set1f(progDream_, "uFloor", floor + 0.15f);
    set1f(progDream_, "uKidX", xP_ + (float)(P_ - C_) + 0.385f * kidH_);
    set1f(progDream_, "uKidTop", rise > 0.05f ? floor + rise + kidH_ * 1.02f : floor);
    ugl::drawFullscreen();
    const float blurV = (float)std::min(3.0, std::fabs(camV_) / 40.0);
    lay({k, plane == 0 ? 0.06f : 0.f, 0.42f, 0.4f, 0.4f, -0.3f, blurV * k, 0.9f, 1.f});
}

// =====================================================================================================
// Frame
// =====================================================================================================

void LostPandaUniverse::render(const Frame& f, GLuint fbo) {
    if (worldRescaled()) resize(width_, height_);
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = std::min(f.dt, 0.1f);
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !f.bare) {
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    over_ = approach(over_, overT_ >= 0.f ? saturate(overT_ / 2.5f) : 0.f, overT_ >= 0.f ? 3.f : 0.8f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.4f, slow_);
    time_ += wdt;
    const Season& se = season(variant_);

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wp = smoothstepf(1.1f, 2.f, lv_);
    if (music.hasSong) beat_ = music.beat;
    else if (!f.paused) beat_ = ownBeat_ += dt * 2.0;
    const bool isDrop = dropMode_ && overT_ < 0.f && (!music.hasSong || music.inDrop);
    if (isDrop && !wasDrop_) { dropBeat0_ = std::floor(beat_ + 0.5); joy_ = 1.f; }
    wasDrop_ = isDrop;
    dream_ = isDrop ? std::min(1.f, dream_ + dt / 0.10f) : std::max(0.f, dream_ - dt / 0.85f);
    if (isDrop) dreamBeat_ = (float)std::max(0.0, beat_ - dropBeat0_);
    swell_ = approach(swell_, 0.f, 0.5f, dt);
    joy_ = approach(joy_, 0.f, 0.22f, dt);
    // (in a chorus the cub nods along, every two beats)
    const float nod = std::exp(-(float)std::fmod(beat_ * 0.5, 1.0) * 5.f) * wp;

    // ---- The way, the light there.
    travel(f, wdt);
    Look& look = *look_;
    look = Look::at(C_);
    for (vec3* c : {&look.skyT, &look.skyM, &look.skyH, &look.haze}) *c = vec3(c->x * se.sky.x, c->y * se.sky.y, c->z * se.sky.z);
    // (the season's tint, deeper at night, where the lamps would drown it)
    const float dp = lerpf(4.f, 1.f, look.day);
    look.light = vec3(look.light.x * std::pow(se.light.x, dp), look.light.y * std::pow(se.light.y, dp), look.light.z * std::pow(se.light.z, dp));
    const float glowUp = 0.94f + 0.06f * smoothstepf(0.f, 1.f, lv_) + 0.06f * wp;
    look.light = look.light * glowUp;
    const float under = saturate(-(camY_ + 2.f) / 7.f);
    look.sunX = std::min(look.sunX, viewC_.x + viewH_.x - 1.15f * look.sunR); // (always in the picture, on a narrow one too)
    if (layout::compact) look.sunY += 6.f + lift_;
    if (dream_ > 0.f) dreamLook(look);
    stageAt_ = placeOf(P_);
    stageName_ = STAGE[stageAt_].name;

    // ---- The puppets.
    updateKid(wdt, look.mood);
    for (int i = 0; i < 2; i++) {
        Pose& fp = i == 0 ? mom_ : dad_;
        Pose t;
        const float tt = time_ * (i == 0 ? 0.35f : 0.27f) + i * 2.f;
        const bool seen = noticeT_ > 0.6f, arrived = arriveT_ > 0.f;
        t.mood = seen ? 1.f : 0.5f;
        t.sit = seen && (arriveT_ < 6.f || i == 1) ? 0.f : 1.f;
        t.turn = seen ? 0.6f : 0.30f + 0.30f * std::sin(tt);
        t.lookX = t.turn > 0.1f ? 1.f : -0.6f;
        t.lookY = arrived ? -0.6f : seen ? -0.1f : -0.2f;
        t.arms = seen && !arrived ? 0.9f : 0.f;
        t.hug = arrived ? (i == 0 ? 1.f : 0.8f) : 0.f;
        t.tilt = arrived ? -0.12f : 0.05f * std::sin(tt * 1.3f);
        t.lean = arrived ? 0.6f : 0.f;
        t.joy = arrived ? (std::sin(time_ * 0.31f + i * 2.1f + 1.f) > -0.4f ? 1.f : 0.f) : (seen && noticeT_ > 1.4f ? 1.f : 0.f);
        t.hop = seen && !arrived ? 0.05f * std::fabs(std::sin(noticeT_ * 5.f + i)) : 0.f;
        t.phase = fp.phase;
        updatePose(fp, wdt, t, 2.5f);
    }
    // the setup: the camera comes down out of the paper sky; the teardown: it rises back into it
    viewY_ = camY_ + 11.f * (1.f - smoothstepf(0.f, 0.85f, f.setup)) + 11.f * smoothstepf(0.05f, 1.f, f.teardown);
    // the scenery stands up out of the page as the camera comes down, and folds away at the end and in the drop
    fold_ = std::max(dream_ * dream_ * (3.f - 2.f * dream_), std::max(1.f - smoothstepf(0.25f, 1.f, f.setup), smoothstepf(0.05f, 0.9f, f.teardown)));
    inMoon_ = noticeT_ <= 0.f && C_ < C_END - 10.0;
    const float rise = climbY(); // (up on its bamboo in the drop)
    const vec2 kidFeet = V(xP_ + (float)(P_ - C_), GY + (float)(pathY(P_) - GY0) - viewY_ + rise);
    updateBirds(wdt);

    for (Scrap& s : scraps_) {
        s.age += dt;
        s.p = V(s.p.x + s.v.x * dt, s.p.y + s.v.y * dt);
        s.v = V(s.v.x * std::exp(-3.f * dt), s.v.y * std::exp(-3.f * dt) - 2.f * dt);
        s.turn += s.spin * dt;
    }
    scraps_.erase(std::remove_if(scraps_.begin(), scraps_.end(), [](const Scrap& s) { return s.age >= s.life; }), scraps_.end());
    for (auto& fd : fading_) fd.t += dt;
    fading_.erase(std::remove_if(fading_.begin(), fading_.end(), [](const Fading& x) { return x.t > CLEAR_T; }), fading_.end());
    cells_.clear();
    if (!f.bare) buildBoard(game);

    // =========================================================== the sheets
    const float blurV = (float)std::min(3.0, std::fabs(camV_) / 40.0);
    const double ud = C_ - xP_;
    world_.bind();
    glDisable(GL_BLEND);
    glUseProgram(progSky_);
    sheetUniforms(progSky_, 0.06f);
    set4f(progSky_, "uSun", look.sunX, look.sunY - viewY_ * 0.05f, look.sunR, look.day);
    set1f(progSky_, "uSunA", look.sunA);
    set3f(progSky_, "uSunC", look.sun);
    set3f(progSky_, "uCloudA", look.cloudA);
    set3f(progSky_, "uCloudB", look.cloudB);
    set1f(progSky_, "uStars", look.stars);
    set1f(progSky_, "uCloud", look.cloud);
    ugl::drawFullscreen();
    // the drop's moon holds its family, waving (each its own beat); not once it has come to them
    if (dream_ > 0.01f && inMoon_) {
        const vec3 ml(1.0f, 0.90f, 0.72f);
        const float mr = look.sunR;
        for (int i = 0; i < 2; i++) {
            Pose m;
            const float b2 = (float)beat_ * 0.5f + i * 0.5f, w = std::fabs(std::sin(b2 * PI));
            m.mood = 1.f; m.joy = 1.f; m.turn = i == 0 ? 0.35f : 0.15f; m.arms = 0.35f + 0.65f * w; m.tilt = 0.07f * std::sin(b2 * PI);
            m.hop = 0.045f * w; m.breath = time_ * 2.f;
            drawPanda(m, V(look.sunX + (i == 0 ? 0.30f : -0.32f) * mr, look.sunY - viewY_ * 0.05f - (0.66f - 0.03f * i) * mr), (i == 0 ? 1.18f : 1.04f) * mr, -1.f, 1.f, dream_, ml, 0.f);
        }
    }
    const bool flat = fold_ > 0.999f && (C_ < 1330.0 || C_ > 1515.0); // (all folded: nothing on these sheets)
    if (!flat) {
    beginSheet(progFar_, 0.10f);
    ugl::drawFullscreen();
    lay({0.10f, 0.10f, 0.20f, 0.35f, 0.30f, -0.25f, 0.f, 0.7f, 1.f});
    beginSheet(progMid_, 0.32f);
    ugl::drawFullscreen();
    lay({0.32f, 0.08f, 0.30f, 0.40f, 0.40f, -0.30f, blurV * 0.32f, 0.9f, 1.f});
    }
    if (dream_ > 0.001f) drawDream(0);
    if (!flat) {
    beginSheet(progNear_, 0.62f);
    ugl::drawFullscreen();
    lay({0.62f, 0.f, 0.42f, 0.45f, 0.45f, -0.35f, blurV * 0.62f, 1.f, 1.f});
    }
    backMips();
    beginSheet(progStage_, 1.f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, back_.tex);
    set1i(progStage_, "uBack", 0);
    const vec3 hall = vec3(0.96f, 0.86f, 0.74f);
    set3f(progStage_, "uHall", hall);
    set1f(progStage_, "uTrainX", (float)trainX_);
    set1f(progStage_, "uDoor", door_);
    ugl::drawFullscreen();
    lay({1.f, 0.f, 0.45f, 0.35f, 0.30f, -0.25f, blurV, 1.f, 1.f});

    const bool trainOn = std::fabs(trainX_ + 18.0 - ud) < viewH_.x + 40.0;
    const bool inside = (train_ == T_WAIT && P_ > XB - 0.45) || train_ == T_RIDE || (train_ == T_TERM && P_ < XA + 0.45);
    auto drawCars = [&](float nearSide) {
        if (!trainOn) return;
        beginSheet(progCars_, 1.f);
        set1f(progCars_, "uTrainX", (float)trainX_);
        set1f(progCars_, "uDoor", smoothstepf(0.f, 1.f, door_));
        set1f(progCars_, "uNear", nearSide);
        set1f(progCars_, "uNight", 1.f - (float)smd(560.0, 720.0, trainX_ + 18.0));
        set1f(progCars_, "uSway", train_ == T_RIDE ? 1.6f : 0.4f);
        ugl::drawFullscreen();
        lay({1.f, 0.f, 0.45f, 0.25f, 0.18f, -0.18f, 0.f, 0.8f, 1.f});
    };
    drawCars(0.f);
    if (!inside) drawCars(1.f);
    if (dream_ > 0.001f) drawDream(1);
    // the light on the cub: the hour's, the hall's lamps
    const float in2 = inside ? 0.6f : under;
    const vec3 kl = lerp(lerp(look.light, vec3(0.62f, 0.60f, 0.62f), 0.38f), hall, in2) * (1.f - 0.35f * dream_) + vec3(1.0f, 0.92f, 0.74f) * (0.35f * dream_);
    {
        const float shift = (float)(C_END - C_), fy = -viewY_;
        if (shift < 2.f * viewH_.x + 12.f) {
            drawPanda(dad_, V(dadEndX_ + shift, GY + 0.35f * famS_ + fy), 9.4f * famS_, -1.f, 1.f, 1.f, kl, 0.f);
            drawPanda(mom_, V(momEndX_ + shift - 0.5f * smoothstepf(0.f, 0.8f, arriveT_), GY + 0.12f * famS_ + fy), 8.4f * famS_, -1.f, 1.f, 1.f, kl, 0.f);
        }
        kid_.tilt += 0.05f * nod;
        kid_.hop += travelling_ ? 0.f : 0.022f * nod;
        const float roll = inside ? (float)std::atan((trackY(P_ + 3.0) - trackY(P_ - 3.0)) / 6.0) : 0.f;
        drawPanda(kid_, kidFeet, kidH_, 1.f, 0.f, 1.f, kl, roll);
        kid_.tilt -= 0.05f * nod;
        kid_.hop -= travelling_ ? 0.f : 0.022f * nod;
    }
    if (inside) drawCars(1.f);
    // the birds, the hearts, the fireflies
    {
        const vec2 hd = V(kidFeet.x, kidFeet.y + kidH_ * 0.9f);
        for (const Bird& b : birds_) {
            if (b.age < 0.f) continue;
            const float flap = std::sin(b.flap) * (0.35f + 0.65f * b.perch) + 0.12f;
            sprite(V(hd.x + b.p.x, hd.y + b.p.y), b.size * (0.6f + 0.4f * smoothstepf(0.f, 0.3f, b.age)) * (b.face < 0.f ? -1.f : 1.f),
                   vec3(b.col.x * lerpf(kl.x, 1.f, 0.35f), b.col.y * lerpf(kl.y, 1.f, 0.35f), b.col.z * lerpf(kl.z, 1.f, 0.35f)),
                   smoothstepf(0.f, 0.12f, b.age), 2, std::clamp(b.v.y * 0.07f, -0.5f, 0.5f), flap);
        }
        const float ff = (float)(smd(1402.0, 1440.0, P_)) * (0.8f + 0.2f * wp);
        for (int i = 0; i < 26 && ff > 0.01f; i++) {
            const float s = i * 1.618f, a = 0.5f + 0.5f * std::sin(time_ * (0.8f + 0.3f * std::sin(s * 3.f)) + s * 7.f);
            float x = std::fmod(s * 13.7f - (float)(C_ - 1400.0) * 0.8f + 4000.f, 2.f * viewH_.x) + viewC_.x - viewH_.x;
            sprite(V(x + 0.8f * std::sin(time_ * 0.3f + s * 4.f), GY + 0.6f + std::fmod(s * 7.3f, 10.f) + 0.6f * std::sin(time_ * 0.4f + s) - viewY_), 0.55f,
                   lin(0xffe070) * 1.2f, a * a * ff, 0);
        }
        if (arriveT_ > 0.15f && overT_ < 0.f && !f.paused) {
            heartT_ -= wdt;
            if (heartT_ <= 0.f && hearts_.size() < 30) {
                Scrap h;
                h.p = V(rng_.range(kidEndX_ - 0.5f, dadEndX_ + 0.5f), GY + rng_.range(4.5f, 8.5f) * famS_);
                h.life = rng_.range(3.f, 4.5f);
                h.size = rng_.range(0.40f, 0.72f) * famS_;
                h.spin = rng_.uniform();
                h.col = lerp(lin(0xff7a90), lin(0xe8344e), rng_.uniform());
                hearts_.push_back(h);
                heartT_ = arriveT_ < 4.f ? 0.22f : 0.7f;
            }
        }
        for (Scrap& h : hearts_) {
            h.age += wdt;
            h.p.y += wdt * (0.9f + 0.4f * h.spin);
            const float t = h.age / h.life;
            sprite(V(h.p.x + 0.35f * std::sin(h.age * 1.4f + h.spin * 6.f) + (float)(C_END - C_), h.p.y - viewY_), h.size * smoothstepf(0.f, 0.08f, t), h.col,
                   1.f - smoothstepf(0.7f, 1.f, t), 3, 0.2f * std::sin(h.age * 1.5f + h.spin * 9.f));
        }
        hearts_.erase(std::remove_if(hearts_.begin(), hearts_.end(), [](const Scrap& h) { return h.age >= h.life; }), hearts_.end());
        world_.bind();
        drawSprites(vpWorld_);
    }
    if (dream_ > 0.001f) drawDream(2);
    beginSheet(progFront_, 1.55f);
    set1f(progFront_, "uKid", kidFeet.x);
    ugl::drawFullscreen();
    lay({1.55f, 0.f, 0.40f, 0.7f, 0.6f, -0.4f, blurV * 1.4f, 0.7f, 1.f});
    {
        const float out = 1.f - saturate(-camY_ / 4.f);
        const float ride = train_ == T_RIDE ? 0.f : 1.f;
        const float wet = look.rain * out;
        glUseProgram(progWeather_);
        sheetUniforms(progWeather_, 1.f);
        set4f(progWeather_, "uRain", se.rain * wet, se.snow * out * ride, se.fall * out * ride * (1.f - 0.8f * wet), 1.f);
        set3f(progWeather_, "uRainC", lerp(look.haze, vec3(1.f), 0.45f) * 0.6f);
        if (out * std::max(se.rain * wet, std::max(se.snow, se.fall) * ride) > 0.01f) ugl::drawFullscreen();
    }
        glDisable(GL_BLEND);
    backMips();

    // =========================================================== the picture on the screen, the well, the pieces
    const float bridge = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    fade_ = f.fade;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progPost_);
    sheetUniforms(progPost_, 1.f);
    set2f(progPost_, "uViewC", viewC_.x, viewC_.y);
    set1f(progPost_, "uPx", 1.f / pxPerUnit_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, ugl::fsrWorld(world_.tex, world_.w, world_.h, width_, height_));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, back_.tex);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, fibre_);
    glActiveTexture(GL_TEXTURE0);
    set1i(progPost_, "uScene", 0);
    set1i(progPost_, "uGlow", 1);
    set1i(progPost_, "uFib", 2);
    set2f(progPost_, "uTexel", 1.f / width_, 1.f / height_);
    set3f(progPost_, "uVeil", look.veil);
    set3f(progPost_, "uFrame", ugl::toSrgb(lerp(vec3(1.f, 0.90f, 0.74f), look.haze, 0.25f)) * 0.86f);
    set3f(progPost_, "uBridgeC", ugl::toSrgb(bridge_.color));
    set3f(progPost_, "uBridgeInk", ugl::toSrgb(bridge_.ink));
    const float hw = layout::PANE_HW * (layout::compact ? 0.86f : 1.f);
    set4f(progPost_, "uCardL", -layout::COL_X - hw, layout::HOLD_CENTER.y - 1.35f, -layout::COL_X + hw, layout::HOLD_LABEL.y + 0.62f);
    set4f(progPost_, "uCardR", layout::COL_X - hw, layout::GAUGE_CENTER.y - layout::GAUGE_R - 1.25f, layout::COL_X + hw, layout::NEXT_LABEL.y + 0.62f);
    const float top = layout::SCORE_ANCHOR.y + 0.55f;
    set4f(progPost_, "uCardS", -layout::COL_X - hw, layout::LEFT_COLUMN[1] - 0.95f, -layout::COL_X + hw, top);
    set1f(progPost_, "uFade", saturate(f.fade));
    set1f(progPost_, "uDim", dimT_);
    set1f(progPost_, "uOver", smoothstepf(0.f, 1.f, over_));
    set1f(progPost_, "uBare", f.bare ? 1.f : 0.f);
    set1f(progPost_, "uBridge", bridge);
    set1f(progPost_, "uWell", 0.62f);
    set1f(progPost_, "uSlow", slow_);
    set1f(progPost_, "uSat", 1.04f + 0.08f * wp + 0.08f * dream_);
    ugl::drawFullscreen();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    const float dimK = (1.f - dimT_ * 0.5f) * saturate(f.fade);
    if (!cells_.empty()) {
        glUseProgram(progCell_);
        setMat(progCell_, "uVP", vp_);
        set1f(progCell_, "uCellPx", pxPerUnit_);
        set1f(progCell_, "uBridge", smoothstepf(0.2f, 0.9f, bridge));
        set1f(progCell_, "uDimK", dimK);
        set3f(progCell_, "uBridgeInk", ugl::toSrgb(bridge_.ink));
        glBindTexture(GL_TEXTURE_2D, fibre_);
        set1i(progCell_, "uFib", 0);
        glBindVertexArray(cellVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellInst), cells_.data(), GL_STREAM_DRAW);
        for (float pass : {1.f, 0.f}) {
            set1f(progCell_, "uShadowPass", pass);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
        }
    }
    if (!f.bare) {
        for (const Scrap& s : scraps_) sprite(s.p, s.size, ugl::toSrgb(s.col) * dimK, 1.f - smoothstepf(0.6f, 1.f, s.age / s.life), 4, s.turn, s.turn * 1.7f);
        drawSprites(vp_);
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    drawHud(f.panels);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const UniverseEntry& universe_lostpanda() {
    static const UniverseEntry e{
        "LOST PANDA", "a little panda lost in the city at night, cut out of coloured paper; every cleared line takes it further on its way home, through the subway, over the river at dawn and through the bamboo forest to its family",
        [] { return std::unique_ptr<Universe>(new LostPandaUniverse()); },
        // Fits most songs; the gentle, warm ones a little better.
        [](const SongLook& l) { return 0.85f + 0.15f * (1.f - l.density) + 0.1f * (1.f - l.bassWeight); },
        [] {
            std::vector<std::string> v;
            for (const Season& s : SEASONS) v.push_back(s.name);
            return v;
        }()};
    return e;
}
