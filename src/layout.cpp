#include "layout.hpp"

#include <algorithm>
#include <cstdlib>

#include "universe.hpp"

namespace layout {

Camera camera(int width, int height, float distScale, float yaw, float zNear, float zFar) {
    Camera c;
    const float aspect = (float)std::max(1, width) / std::max(1, height), share = area;
    const float half = c.fovDeg * 0.5f * PI / 180.f;
    // The board (20 rows + margins) fills the height; narrow windows back off to keep both HUD columns.
    float dist = 11.9f / std::tan(half);
    const float needW = FRAME_W / aspect * share * 1.05f;
    const float visH = 2.f * dist * std::tan(half);
    if (visH < needW) dist *= needW / visH;
    dist *= distScale / share; // (that much framed in the area, the rest under it)
    c.dist = dist;
    c.target = vec3(0, 0.4f - (1.f - share) * dist * std::tan(half), 0);
    c.eye = c.target + vec3(std::sin(yaw) * dist, 0.f, std::cos(yaw) * dist);
    c.view = mat4::lookAt(c.eye, c.target, vec3(0, 1, 0));
    c.proj = mat4::perspective(c.fovDeg * PI / 180.f, aspect, zNear, zFar);
    c.vp = c.proj * c.view;
    return c;
}

bool setScreen(int width, int height) {
    static const char* trial = std::getenv("REFALL_TEST_AREA");
    if (trial) area = (float)std::atof(trial);
    const bool c = (float)std::max(1, width) / std::max(1, height) < COMPACT_ASPECT;
    if (c == compact) return false;
    compact = c;
    // compact: the columns 3.6 wide from 0.5 off the well (5.5 .. 9.1), centered at 7.3; wide: 5.2 wide from 1
    const float x = c ? 7.3f : 8.6f, in = c ? 5.5f : 6.0f, out = c ? 9.1f : 11.2f;
    COL_X = x;
    HOLD_CENTER = vec3(-x, 7.2f, 0.f);
    HOLD_LABEL = vec3(-x, 9.4f, 0.f);
    NEXT_LABEL = vec3(x, 9.4f, 0.f);
    SCORE_ANCHOR = vec3(-x, 1.5f, 0.f);
    COMBO_ANCHOR = vec3(x, -4.5f, 0.f);
    GAUGE_CENTER = vec3(x, -2.1f, 0.f);
    GAUGE_R = c ? 0.8f : 1.f;
    PANE_HW = c ? 1.45f : 1.7f;
    const float L[4] = {-out, -6.8f, -in, 10.4f}, R[4] = {in, -3.6f, out, 10.4f};
    for (int i = 0; i < 4; i++) { LEFT_COLUMN[i] = L[i]; RIGHT_COLUMN[i] = R[i]; }
    FRAME_W = c ? 2.f * out + 0.6f : 23.5f;
    return true;
}

vec2 project(const mat4& vp, const vec3& p, int width, int height) {
    vec4 c = vp * vec4(p, 1.f);
    if (c.w <= 1e-4f) return {-1000, -1000};
    return {(c.x / c.w * 0.5f + 0.5f) * width, (0.5f - c.y / c.w * 0.5f) * height};
}

vec2 project(const vec3& p, int width, int height) { return project(camera(width, height).vp, p, width, height); }

Rect boardRect(int width, int height) {
    const mat4 vp = camera(width, height).vp;
    vec2 a = project(vp, vec3(-BOARD_W * 0.5f, -BOARD_H * 0.5f, 0), width, height);
    vec2 b = project(vp, vec3(BOARD_W * 0.5f, BOARD_H * 0.5f, 0), width, height);
    return {std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x), std::max(a.y, b.y)};
}

} // namespace layout

vec2 Universe::project(const vec3& p) const { return layout::project(p, width_, height_); }

// The key's hue walks the circle of fifths (neighbouring keys get neighbouring hues), +-30 degrees per run.
SongLook makeSongLook(const Footprint* fp, uint64_t seed) {
    SongLook l;
    Rng r(seed ^ 0x500C1001ull);
    l.seed = splitmix64(seed ^ (fp ? fp->hash : 0x5EEDull));
    if (!fp || !fp->hash) {
        l.hue = r.irange(0, 23) * TAU / 24.f;
        return l;
    }
    l.hasSong = true;
    const int fifths = (fp->key * 7) % 12;
    l.hue = (((fifths * 2 + r.irange(-2, 2)) % 24 + 24) % 24) * TAU / 24.f;
    l.key = fp->key;
    l.minor = fp->minor;
    l.bpm = fp->bpm;
    l.brightness = fp->brightness;
    l.bassWeight = fp->bassWeight;
    l.airWeight = fp->airWeight;
    l.dynamics = fp->dynamics;
    l.density = fp->density;
    l.duration = l.remaining = fp->duration;
    return l;
}

float sceneLinesFor(const SongLook& look) {
    static const float forced = std::getenv("REFALL_SCENE_LINES") ? (float)std::atof(std::getenv("REFALL_SCENE_LINES")) : 0.f;
    static const float perMin = std::getenv("REFALL_LINES_PER_MINUTE") ? (float)std::atof(std::getenv("REFALL_LINES_PER_MINUTE")) : 0.f;
    if (forced > 0.f) return forced;
    const float seconds = look.remaining > 0.f ? look.remaining : look.duration;
    if (!look.hasSong || seconds <= 0.f) return SCENE_REF_LINES;
    return std::clamp((perMin > 0.f ? perMin : linesPerMinute(look.difficulty)) * seconds / 60.f, SCENE_LINES_MIN, SCENE_LINES_MAX);
}
