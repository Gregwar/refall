#include "dropglow.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "world.hpp"

namespace {

struct Known { const char* name; dropglow::WellEdge edge; };
// (measured on each; one not listed here has the default)
const Known KNOWN[] = {
    {"VECTOR", {0.28f, 0.28f}}, {"SUMI", {0.4f, 0.2f}}, {"PIXEL", {0.4f, 0.f}}, {"ABYSS", {0.14f, 0.f, 0.f, true}},
    {"SMOKE", {0.2f, 0.22f}}, {"WHITE ROOM", {0.13f, 0.07f}}, {"WATERCOLOR", {0.28f, 0.28f}},
    {"POLAR NIGHT", {0.2f, 0.2f, 0.12f}}, {"RISOGRAPH", {0.07f, 0.f}}, {"KINTSUGI", {0.27f, 0.25f}},
    {"LASER SHOW", {0.21f, 0.21f}}, {"GARDEN", {0.15f, 0.22f}}, {"BIOME", {0.1f, 0.09f, 0.18f}}, {"FLUO", {0.12f, 0.f}},
    {"MARBLES", {0.04f, 0.04f}}, {"PRISM", {0.06f, 0.f, 0.f, true}}, {"LIGHTSOURCE", {0.16f, 0.f}}, {"NOTEPAD", {0.14f, 0.f}},
    {"CITY", {0.44f, 0.1f, 0.f, false, 2}}, {"TOPOGRAPHY", {0.4f, 0.42f}}, {"ELECTRON", {0.04f, 0.f}}, {"HEAT", {0.12f, 0.13f}},
    {"BLUEPRINT", {0.32f, 0.24f}}, {"RECYCLE", {0.07f, 0.08f}}, {"ORIGAMI", {0.2f, 0.f, 0.f, true}},
    {"RAINY WINDOW", {0.29f, 0.f, 0.f, true}}, {"BRICKS", {0.28f, 0.17f}}, {"PLANKS", {0.1f, 0.19f}},
    {"ARCHITECT", {0.03f, 0.f}}, {"SHADOW", {0.67f, 0.29f}}, {"CRYSTAL CAVE", {0.11f, 0.f}}, {"MIRROR", {0.13f, 0.f}},
    {"SWISS POSTER", {0.45f, 0.f}}, {"LIMBO", {0.12f, 0.f}}, {"RAIN", {0.22f, 0.22f}}, {"NEON", {0.2f, 0.2f}},
    {"SONAR", {0.22f, 0.72f}}, {"GLOWING FOREST", {0.4f, 0.f, 0.f, true}}, {"DOCKS", {0.1f, 0.17f}}, {"BAUHAUS", {0.06f, 0.f}}, {"BRUTALIST", {0.04f, 0.f, 0.f, true}}, {"DIORAMA", {0.75f, 0.1f}},
    {"FRACTAL", {0.15f, 0.15f, 0.15f}}, {"PINK VIBE", {0.2f, 0.2f, 0.4f}}, {"CELESTIAL OCEAN", {0.1f, 0.11f}},
    {"ISLANDS", {0.06f, 0.f}}, {"RUINS", {0.f, 0.f}}, {"MANGA", {0.08f, 0.f, 0.f, true}}, {"TILES", {0.02f, 0.07f}},
    {"GIANT TREE", {0.f, 0.f}}, {"MYCELIUM", {0.02f, 0.f}}, {"TERRARIUM", {0.02f, 0.02f}}, {"MEGACITY", {0.f, 0.f}},
    {"ORBITAL STATION", {0.02f, 0.f}}, {"LIBRARY", {0.38f, 0.55f}}, {"SKY WHALE", {0.f, 0.f}}, {"TIDE POOL", {0.f, 0.f}},
    {"LOST PANDA", {0.03f, 0.03f}}, {"CORAL REEF", {0.1f, 0.12f}}, {"GLACIER", {0.1f, 0.08f}}, {"VANILLA", {0.41f, 0.41f, 0.54f}},
};

} // namespace

namespace dropglow {

// The homography of the plane's square (-10, -10) .. (10, 10), to clip space.
bool plane(int w, int h, const std::function<vec2(const vec3&)>& project, float m[9]) {
    vec2 c[4];
    const vec3 at[4] = {{-10.f, -10.f, 0.f}, {10.f, -10.f, 0.f}, {10.f, 10.f, 0.f}, {-10.f, 10.f, 0.f}};
    for (int i = 0; i < 4; i++) {
        const vec2 p = project(at[i]);
        c[i] = vec2{p.x / w * 2.f - 1.f, 1.f - p.y / h * 2.f};
    }
    const float dx1 = c[1].x - c[2].x, dx2 = c[3].x - c[2].x, dx3 = c[0].x - c[1].x + c[2].x - c[3].x;
    const float dy1 = c[1].y - c[2].y, dy2 = c[3].y - c[2].y, dy3 = c[0].y - c[1].y + c[2].y - c[3].y;
    const float det = dx1 * dy2 - dx2 * dy1;
    if (std::fabs(det) < 1e-9f) return false;
    const float gg = (dx3 * dy2 - dx2 * dy3) / det, hh = (dx1 * dy3 - dx3 * dy1) / det;
    // (from the unit square; then u = x / 20 + 0.5)
    const float ux[3] = {c[1].x - c[0].x + gg * c[1].x, c[1].y - c[0].y + gg * c[1].y, gg};
    const float uy[3] = {c[3].x - c[0].x + hh * c[3].x, c[3].y - c[0].y + hh * c[3].y, hh};
    const float uo[3] = {c[0].x, c[0].y, 1.f};
    for (int i = 0; i < 3; i++) {
        m[i] = ux[i] * 0.05f;
        m[3 + i] = uy[i] * 0.05f;
        m[6 + i] = uo[i] + 0.5f * (ux[i] + uy[i]);
    }
    return true;
}

WellEdge wellEdge(const char* world) {
    for (const Known& k : KNOWN)
        if (std::strcmp(k.name, world) == 0) return k.edge;
    return {};
}

State at(const Analysis& an, double t) {
    State s;
    s.beatSec = 60.f / std::clamp(an.fp.bpm, 40.f, 220.f);
    const auto wholeBeats = [&](double room) { // about 4.5 s of whole beats: 16, 8 or 4, fewer where there is less room
        int best = 8;
        float far = 1e9f;
        for (int n : {4, 8, 16}) {
            const float d = std::fabs(std::log(n * s.beatSec / 4.5f));
            if (d < far) { far = d; best = n; }
        }
        while (best > 2 && best * s.beatSec > room) best /= 2;
        return (float)best;
    };
    double before = -1e9; // the end of the drop before
    for (size_t i = 0; i < an.segments.size(); i++) {
        if (an.segments[i].kind != SEG_DROP) continue;
        const double start = an.segments[i].start;
        double end = an.segments[i].end;
        for (size_t j = i + 1; j < an.segments.size() && an.segments[j].start < end + 4.0 * s.beatSec; j++)
            if (an.segments[j].kind == SEG_DROP) {
                end = an.segments[j].end;
                i = j;
            }
        if (end - start < 2.0 * DROP_OUT_LEAD) continue;
        s.span = wholeBeats(start - before) * s.beatSec;
        before = end;
        if (t >= end) continue;
        if (t < start - s.span) break;
        const double b0 = an.beatPosition(start), b = an.beatPosition(t);
        s.on = true;
        s.tau = (float)(t - start);
        s.beat = (float)(b - b0);
        s.left = (float)(an.beatPosition(end) - b);
        s.out = wholeBeats((end - start) / 3.0);
        break;
    }
    return s;
}

} // namespace dropglow
