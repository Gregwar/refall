#include "dropglow.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "layout.hpp"
#include "ugl.hpp"
#include "universe.hpp"

namespace {

// The plane of the well (board space) to the screen: uPlane, the homography of its four corners.
const char* VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform mat3 uPlane;
out vec2 vP;
void main() {
    vP = aPos;
    vec3 q = uPlane * vec3(aPos, 1.0);
    gl_Position = vec4(q.xy, 0.0, q.z);
}
)";
const char* FS = R"(#version 330 core
in vec2 vP;
out vec4 frag;
uniform vec4 uEdge;         // the well's outer edge: half its width, its top, its corners' radius, 1: a shaft (no top)
uniform float uSteps;       // the storeys over it
uniform vec4 uLeft, uRight; // the scenery's lightness on each side, at four heights from the bottom up
uniform vec4 uWayL, uWayR;  // and which way the light goes there where it is a mid-grey: -1 deeper .. 1 paler
uniform vec2 uTop;          // both over the well
uniform float uOne;         // the same way all round, -1 .. 1 (0: each place its own)
uniform vec4 uLook;         // how far the light goes (0 .. 1), its strength at its foot and at its tip, the tip's own
uniform vec3 uShape;        // the way ahead's strength, the reach in cells, how far it stands off the bonus's halo
uniform float uAlpha;
uniform vec2 uPour;         // the light poured from the top: its height, how much wider the light is there
uniform vec2 uPiece[4];
uniform vec2 uWell;         // the well itself turned over: 1, how far down (board space)
float up(vec4 s, float y) { return y < 1.0 ? mix(s.x, s.y, y) : y < 2.0 ? mix(s.y, s.z, y - 1.0) : mix(s.z, s.w, y - 2.0); }
// (the lightness, the way)
vec2 sceneryAt(vec2 p) {
    float y = clamp((p.y + 10.0) / 5.0 - 0.5, 0.0, 3.0), z = floor(y) + smoothstep(0.0, 1.0, fract(y));
    vec2 side = p.x < 0.0 ? vec2(up(uLeft, y), up(uWayL, z)) : vec2(up(uRight, y), up(uWayR, z));
    return mix(side, uTop, smoothstep(9.0, 11.0, p.y) * (1.0 - smoothstep(3.5, 6.0, abs(p.x))) * (1.0 - uEdge.w));
}
void main() {
    if (uWell.x > 0.5) { frag = vec4(clamp((vP.y - uWell.y) / max(fwidth(vP.y), 1e-4) + 0.5, 0.0, 1.0)); return; }
    vec2 q = vec2(abs(vP.x), vP.y);
    // outside the well: the distance to its edge (its sides from the foot up, its top), rounded at its corners
    float r = uEdge.z;
    vec2 c = q - uEdge.xy + r;
    float d = c.x > 0.0 && c.y > 0.0 ? length(c) - r : max(c.x, c.y) - r;
    for (float n = 1.0; n <= uSteps; n += 1.0) {
        c = q - uEdge.xy - vec2(-n, n);
        d = min(d, max(c.x, c.y) > 0.0 ? length(max(c, 0.0)) : max(c.x, c.y));
    }
    float px = max(fwidth(vP.x), 1e-4);
    float cover = clamp(d / px + 0.5, 0.0, 1.0);
    if (cover <= 0.0) discard;
    d = max(d, 0.0);
    // along the way up a side and to the middle of the top; the light's front is soft
    float rise = uEdge.y + 10.0, len = rise + (uEdge.w > 0.5 ? 0.0 : uEdge.x), soft = 2.4;
    float s = q.y < uEdge.y - 1.0 || uEdge.w > 0.5 ? q.y + 10.0 : mix(q.y + 10.0, rise + uEdge.x - q.x, smoothstep(-1.5, 1.5, (q.y - uEdge.y) - (q.x - uEdge.x)));
    float f = mix(-soft, len, uLook.x);
    float lit = 1.0 - smoothstep(f, f + soft, s);
    float k = mix(uLook.y, uLook.z, clamp(s / max(f + soft, 1.0), 0.0, 1.0)) * lit;
    k += uLook.w * 0.45 * exp(-pow((s - f - 0.3 * soft) / 1.6, 2.0));
    k = max(k, uShape.x);
    // bright at the edge, falling off smoothly, nothing left at the reach's end
    float py = (vP.y - uPour.x) / (vP.y > uPour.x ? 3.5 : 1.6);
    float x = d / (uShape.y * (1.0 + uPour.y * exp(-py * py)));
    float fall = (0.62 * exp(-x * 5.5) + 0.38 * exp(-x * x * 6.0)) * (1.0 - smoothstep(0.7, 1.0, x));
    // (the bonus: its halo keeps the edge, the light starts beyond)
    fall = mix(fall, 0.55 * smoothstep(0.0, 0.3, x) * exp(-x * x * 3.5) * (1.0 - smoothstep(0.6, 1.0, x)), uShape.z);
    // (it dies away at the foot: floors, plinths and stands are in front of it)
    float i = k * fall * cover * smoothstep(-10.3, -8.2, vP.y);
    // behind the piece coming in over the well
    if (vP.y > uEdge.y - 1.0)
        for (int n = 0; n < 4; n++) i *= smoothstep(0.0, 0.18, length(max(abs(vP - uPiece[n]) - 0.5, 0.0)));
    // The picture in its negative: the blending, (1 - what is there) x rgb + what is there x (1 - a), turns it over as much as
    // rgb = a says; one of the two held back pushes it paler or deeper, near the grey its negative does not change.
    vec2 at = sceneryAt(vP);
    float way = at.y * 0.6 * (1.0 - smoothstep(0.1, 0.34, abs(at.x - 0.5)));
    // (one way all round: pushed all the more where the negative goes the other)
    float over = (at.x - 0.5) * sign(uOne);
    way = mix(way, sign(uOne) * (over > 0.0 ? mix(0.6, 1.0, smoothstep(0.0, 0.25, over)) : 0.6 * (1.0 - smoothstep(0.1, 0.34, -over))), abs(uOne));
    // (a full negative by the well, soon gone: half way between a color and its negative there is only grey)
    float m = 0.96 * smoothstep(0.0, 0.8, i * 1.15) * uAlpha;
    // (dithered: a slow gradient in 8 bits)
    float n = (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
    m = clamp(m + n * smoothstep(0.0, 0.02, m), 0.0, 1.0);
    // (under the bonus's look, all silver, its negative is warm: another light than that look's cold halo)
    vec3 warm = mix(vec3(1.0), vec3(1.0, 0.76, 0.46), uShape.z);
    frag = vec4(warm * m * (1.0 - max(-way, 0.0)), m * (1.0 - max(way, 0.0)));
}
)";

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
    {"ARCHITECT", {0.03f, 0.f, 0.f, false, 0, true}}, {"SHADOW", {0.67f, 0.29f}}, {"CRYSTAL CAVE", {0.11f, 0.f}}, {"MIRROR", {0.13f, 0.f}},
    {"SWISS POSTER", {0.45f, 0.f}}, {"LIMBO", {0.12f, 0.f}}, {"RAIN", {0.22f, 0.22f}}, {"NEON", {0.2f, 0.2f}},
    {"SONAR", {0.22f, 0.72f}}, {"GLOWING FOREST", {0.4f, 0.f, 0.f, true}}, {"DOCKS", {0.1f, 0.17f}}, {"BAUHAUS", {0.06f, 0.f}}, {"BRUTALIST", {0.04f, 0.f, 0.f, true}}, {"DIORAMA", {0.75f, 0.1f}},
    {"FRACTAL", {0.15f, 0.15f, 0.15f}}, {"PINK VIBE", {0.2f, 0.2f, 0.4f}}, {"CELESTIAL OCEAN", {0.1f, 0.11f}},
    {"ISLANDS", {0.06f, 0.f, 0.f, false, 0, true}}, {"RUINS", {0.f, 0.f}}, {"MANGA", {0.78f, 0.f, 0.f, true}}, {"TILES", {0.02f, 0.07f}},
    {"GIANT TREE", {0.f, 0.f}}, {"MYCELIUM", {0.02f, 0.f}}, {"TERRARIUM", {0.02f, 0.02f, 0.f, false, 0, true}}, {"MEGACITY", {0.f, 0.f}},
    {"ORBITAL STATION", {0.02f, 0.f}}, {"LIBRARY", {0.38f, 0.55f, 0.f, false, 0, true}}, {"SKY WHALE", {0.f, 0.f}}, {"TIDE POOL", {0.f, 0.f}},
    {"LOST PANDA", {0.15f, 0.14f, 0.12f}}, {"CORAL REEF", {0.1f, 0.12f}}, {"GLACIER", {0.1f, 0.08f}},
};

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

constexpr int VERTS = 18;
constexpr float POUR = 0.6f; // how much wider the light is where it is poured

} // namespace

namespace dropglow {

WellEdge wellEdge(const char* universe) {
    for (const Known& k : KNOWN)
        if (std::strcmp(k.name, universe) == 0) return k.edge;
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

Ground::Spot Ground::spot(const vec3& c) {
    // (as the eye has it: OKLab's)
    const auto linear = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
    const float r = linear(c.x), g = linear(c.y), b = linear(c.z);
    const float l = std::cbrt(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
    const float m = std::cbrt(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
    const float k = std::cbrt(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
    return {ugl::luma(c), 0.2104542553f * l + 0.793617785f * m - 0.0040720468f * k};
}

Glow::Look Glow::look(const State& s) {
    Look o;
    if (!s.on) return o;
    if (s.tau < 0.f) {
        const float in = saturate((s.tau + s.span) / 0.5f);
        o.fill = saturate(1.f + s.tau / s.span);
        o.path = 0.1f * in;
        o.foot = 0.45f * in;
        o.tip = o.spark = in;
        return o;
    }
    const float light = lerpf(1.f, 0.3f, saturate(1.f - s.left / s.out)) * smoothstepf(0.f, 1.f, s.left); // (going, at the end)
    o.fill = 1.f;
    o.tip = light;
    o.foot = lerpf(0.45f, 1.f, smoothstepf(0.f, 0.12f, s.tau)) * light;
    o.spark = (1.f - smoothstepf(0.f, 0.5f, s.tau)) * light;
    return o;
}

// Which way the light goes at each spot where the scenery is a mid-grey: paler or deeper than it, away from the well's own
// lightness, too; kept until the scenery is clearly on the other side.
void Glow::ways(const Ground& g, bool one) {
    pane_ = fresh_ ? g.pane : approach(pane_, g.pane, 1.f, dt_);
    const float turn = lerpf(0.75f, 0.56f, smoothstepf(0.35f, 0.65f, pane_)); // (0.6: a mid-grey, 0.5 in sRGB)
    float mean = 0.f;
    for (int i = 0; i < 9; i++) {
        const float light = (i < 4 ? g.left[i] : i < 8 ? g.right[i - 4] : g.top).light;
        mean += light / 9.f;
        if (fresh_ || std::fabs(light - turn) > 0.04f) side_[i] = light < turn ? 1.f : -1.f;
        way_[i] = fresh_ ? side_[i] : approach(way_[i], side_[i], 6.f, dt_);
    }
    // (the whole's way: by its lightness over a second or two, and kept, not to turn over in a drop)
    mean_ = fresh_ ? mean : approach(mean_, mean, 0.8f, dt_);
    if (fresh_ || std::fabs(mean_ - 0.66f) > 0.08f) whole_ = mean_ < 0.66f ? 1.f : -1.f;
    one_ = fresh_ ? (one ? whole_ : 0.f) : approach(one_, one ? whole_ : 0.f, 6.f, dt_);
}

void Glow::init() {
    prog_ = ugl::program(VS, FS, "drop glow");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, VERTS * 2 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    // drawn once with the states of play, transparent: no driver builds it later
    if (prog_) draw(64, 64, [](const vec3& p) { return vec2{32.f + p.x, 32.f - p.y}; }, {}, {}, nullptr, 1e-6f, 0.f);
    fresh_ = true;
}

bool Glow::step(float dt, bool playing) {
    if (!prog_) return false;
    dt_ = dt;
    // what it should be now, straight from the song's clock; where that jumps (a jump in the song, a game over, a drop's
    // middle entered), what shows glides there
    const State& s = want_;
    const Look goal = playing ? look(s) : Look{};
    const float now[5] = {goal.fill, goal.foot, goal.tip, goal.spark, goal.path};
    bool jumped = false;
    for (int i = 0; i < 5; i++) jumped |= std::fabs(now[i] - goal_[i]) > 0.2f;
    float shown[5];
    for (int i = 0; i < 5; i++) {
        if (jumped) off_[i] += goal_[i] - now[i];
        goal_[i] = now[i];
        off_[i] = approach(off_[i], 0.f, 6.f, dt);
        if (std::fabs(off_[i]) < 0.002f) off_[i] = 0.f;
        shown[i] = saturate(now[i] + off_[i]);
    }
    now_ = {shown[0], shown[1], shown[2], shown[3], shown[4]};
    const bool shows = now_.fill > 0.f && (now_.tip > 0.003f || now_.foot > 0.003f);
    if (!shows) fresh_ = true;

    // The beats, from the hit on: up in the last 60 ms before each, down softly to the next one; a bar's first the strongest.
    // Every second beat (the kick, not the snare that answers it), every one in a very slow song.
    pour_ = playing && s.on ? s.pour : vec2{0.f, 0.f};
    if (!s.on || s.tau < 0.f) {
        beat_ = approach(beat_, 0.f, 8.f, dt);
        swell_ = approach(swell_, 1.f, 8.f, dt);
    } else {
        const float every = s.beatSec < 0.75f ? 2.f : 1.f, len = every * s.beatSec;
        const float n = std::floor(s.beat / every), since = (s.beat / every - n) * len, to = len - since;
        const auto peak = [&](float k) { return std::fmod(k * every, 4.f) < 0.5f ? 1.f : 0.9f; };
        const float fall = 0.36f * len, rest = std::exp(-len / fall);
        beat_ = std::max(peak(n) * (std::exp(-since / fall) - rest) / (1.f - rest), peak(n + 1.f) * smoothstepf(0.06f, 0.f, to));
        // (deeper between the last ones, as the light goes)
        const float floor_ = lerpf(0.62f, 0.3f, smoothstepf(0.f, 0.4f, 1.f - s.left / s.out)), hit = std::exp(-s.tau / 0.5f);
        swell_ = lerpf(floor_ + (1.f - floor_) * beat_, 1.f, hit);
    }
    return shows;
}

void Glow::draw(int w, int h, const std::function<vec2(const vec3&)>& project, const WellEdge& e, const Ground& g,
                const vec2* piece, float alpha, float apart) {
    if (!prog_ || alpha <= 0.f) return;
    // the scenery behind, followed over a third of a second
    ways(g, e.one);
    const auto ease = [&](float& v, float to) { v = fresh_ ? to : approach(v, to, 5.f, dt_); };
    for (int i = 0; i < 4; i++) {
        ease(luma_[i], g.left[i].luma);
        ease(luma_[4 + i], g.right[i].luma);
    }
    ease(luma_[8], g.top.luma);
    fresh_ = false;
    dt_ = 0.f; // (drawn twice in a frame as the bonus comes and goes)
    float m[9];
    if (!plane(w, h, project, m)) return;
    const float reach = (layout::compact ? 1.9f : 2.5f) * (1.f + 0.3f * apart) * (0.84f + 0.32f * beat_);
    const float X = 5.f + e.side, T = e.shaft ? (layout::compact ? 12.f : 12.4f) : 10.f + e.top, in = 0.1f + e.round;
    const float wide = reach * (1.f + POUR * pour_.y);
    const float R[3][4] = {{-X - wide, -10.3f, -X + in, T + wide}, {X - in, -10.3f, X + wide, T + wide}, {-X + in, T - in, X - in, T + wide + e.steps}};
    float v[VERTS * 2], *o = v;
    const int quads = e.shaft ? 2 : 3;
    for (int i = 0; i < quads; i++) {
        const float *r = R[i], p[12] = {r[0], r[1], r[2], r[1], r[2], r[3], r[0], r[1], r[2], r[3], r[0], r[3]};
        o = std::copy(p, p + 12, o);
    }
    float pieces[8];
    for (int i = 0; i < 4; i++) {
        pieces[i * 2] = piece ? piece[i].x : -1e3f;
        pieces[i * 2 + 1] = piece ? piece[i].y : 0.f;
    }
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the frame's own alpha as it is)
    glUseProgram(prog_);
    glUniformMatrix3fv(ugl::U(prog_, "uPlane"), 1, GL_FALSE, m);
    ugl::set4f(prog_, "uEdge", X, T, e.round, e.shaft ? 1.f : 0.f);
    ugl::set1f(prog_, "uSteps", (float)e.steps);
    ugl::set4f(prog_, "uLeft", luma_[0], luma_[1], luma_[2], luma_[3]);
    ugl::set4f(prog_, "uRight", luma_[4], luma_[5], luma_[6], luma_[7]);
    ugl::set4f(prog_, "uWayL", way_[0], way_[1], way_[2], way_[3]);
    ugl::set4f(prog_, "uWayR", way_[4], way_[5], way_[6], way_[7]);
    ugl::set2f(prog_, "uTop", luma_[8], way_[8]);
    ugl::set1f(prog_, "uOne", one_);
    ugl::set4f(prog_, "uLook", now_.fill, now_.foot, now_.tip, now_.spark);
    ugl::set3f(prog_, "uShape", vec3(now_.path, reach, apart));
    ugl::set2f(prog_, "uPour", pour_.x, POUR * pour_.y);
    // (a negative half there is a grey: it beats a little in depth, more in reach)
    ugl::set1f(prog_, "uAlpha", alpha * lerpf(1.f, swell_, 0.35f));
    glUniform2fv(ugl::U(prog_, "uPiece"), 4, pieces);
    ugl::set2f(prog_, "uWell", 0.f, 0.f);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(quads * 12 * sizeof(float)), v);
    glDrawArrays(GL_TRIANGLES, 0, quads * 6);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_BLEND);
}

void Glow::turnWell(int w, int h, const std::function<vec2(const vec3&)>& project, const WellEdge& e) {
    const State& s = want_;
    float m[9];
    if (!prog_ || !s.on || s.tau < 0.f || !plane(w, h, project, m)) return;
    // from its mouth down in the hit's first moment, and back up at the end
    const float X = 5.f + e.side, T = e.shaft ? (layout::compact ? 12.f : 12.4f) : 10.f + e.top;
    const float down = std::min(smoothstepf(0.f, 0.14f, s.tau), smoothstepf(0.f, 0.3f, s.left * s.beatSec));
    const float v[12] = {-X, -10.f, X, -10.f, X, T, -X, -10.f, X, T, -X, T};
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glUseProgram(prog_);
    glUniformMatrix3fv(ugl::U(prog_, "uPlane"), 1, GL_FALSE, m);
    ugl::set2f(prog_, "uWell", 1.f, lerpf(T + 0.1f, -10.2f, down));
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, VERTS * 2 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(v), v);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_BLEND);
}

} // namespace dropglow
