#include "worlds/vanilla/drops.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace vanilla {
namespace {

// Places and lengths are in cells of the board.
const char* HEAD = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uGround, uHue[3];
uniform vec4 uView;               // its foot on the left, its size
uniform vec4 uWell;               // half its size, its corners, a pixel
uniform float uBeats, uWay, uGone, uFar, uMuch;
vec3 hue(float i) { i = mod(i + 0.5, 3.0); return i < 1.0 ? uHue[0] : i < 2.0 ? uHue[1] : uHue[2]; }
vec3 calm(vec3 c) { return mix((uHue[0] + uHue[1] + uHue[2]) / 3.0, c, 0.5); } // (side by side: nearer each other)
float inside(float d) { return clamp(0.5 - d / uWell.w, 0.0, 1.0); }
float box(vec2 p, vec2 h, float r) { vec2 q = abs(p) - h + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }
float well(vec2 p) { return box(p, uWell.xy, uWell.z); }
float out3(float t) { t = 1.0 - clamp(t, 0.0, 1.0); return 1.0 - t * t * t; }  // (fast, then settling)
float ease(float t) { return smoothstep(0.0, 1.0, t); }
vec4 over(vec4 c, vec3 rgb, float a) { // (one more, laid over what the drop has so far)
    float all = a + c.a * (1.0 - a);
    return vec4(mix(c.rgb * c.a, rgb, a) / max(all, 1e-4), all);
}
vec4 layer(vec2 p);
void main() {
    vec4 c = layer(uView.xy + vUv * uView.zw);
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
    c.a = clamp(c.a, 0.0, 1.0) * uMuch;
    frag = vec4(max(c.rgb * c.a + n * c.a / 255.0, 0.0), c.a);
}
)";

struct Drop { const char* name; Drops::Kind kind; const char* glsl; };
const Drop DROPS[] = {
    // The well's own outline steps away from it in flat tints, a step every two beats; at the end no more come, the last goes.
    {"STEPS", Drops::ALONE, R"(
vec4 layer(vec2 p) {
    const float W = 6.4;
    float d = max(well(p), 0.0), n = d / W - uWay, i = floor(n), f = (n - i) * W / uWell.w;
    vec3 c = mix(hue(i - 1.0), hue(i), clamp(f + 0.5, 0.0, 1.0));
    c = mix(c, hue(i + 1.0), clamp(f - W / uWell.w + 0.5, 0.0, 1.0));
    float a = inside(d - uFar * out3(uBeats / 1.6)) * (1.0 - inside(d - uFar * uGone * 1.05 + 0.1));
    return vec4(calm(c), a * 0.92);
}
)"},
    // Three great flat discs come out from behind the well and go round it, a third color where two meet.
    {"DISCS", Drops::OVER, R"(
vec4 layer(vec2 p) {
    float in1 = out3(uBeats / 1.5) * (1.0 - ease(uGone)), turn = uWay / 12.0;
    vec2 s = uView.zw * 0.5;
    float R = 0.62 * min(max(s.x, s.y), 1.5 * min(s.x, s.y));
    vec4 c = vec4(0.0);
    for (int i = 0; i < 3; i++) {
        float t = (float(i) / 3.0 + turn + 0.07) * 6.2831853;
        vec2 at = (uView.xy + s + vec2(cos(t), sin(t)) * max(s * 0.62, vec2(5.0))) * in1;
        float a = 0.72 * inside(length(p - at) - R * in1 * (1.0 + 0.07 * sin(t * 2.0 + float(i)))) * ease(in1 * 3.0);
        c = over(c, hue(float(i)), a);
    }
    return c;
}
)"},
    // Wide slanted bands open like a blind, slide by a little at every push, and close to nothing.
    {"BANDS", Drops::ALONE, R"(
vec4 layer(vec2 p) {
    const float W = 9.5;
    float u = dot(p, vec2(0.8480481, 0.5299192)) / W + 0.5 - uWay * 0.4, i = floor(u);
    float wide = 0.5 * out3(uBeats / 1.3) * (1.0 - ease(uGone));
    float a = clamp((wide - abs(u - i - 0.5)) * W / uWell.w + 0.5, 0.0, 1.0);
    return vec4(calm(hue(i)), a * 0.92 * step(1e-4, wide));
}
)"},
    // Four great rounded squares, the game's own shape, spring up round the well one after the other and turn at the pushes.
    {"BLOCKS", Drops::OVER, R"(
vec4 layer(vec2 p) {
    vec2 s = uView.zw * 0.5;
    p -= uView.xy + s;
    if (s.x < s.y) { p = p.yx; s = s.yx; } // (upright: the same, lying down)
    vec4 c = vec4(0.0);
    for (int i = 0; i < 4; i++) {
        float k = float(i), side = mod(k, 2.0) * 2.0 - 1.0, n = floor(k * 0.5); // (left, right, left, right)
        float up = out3((uBeats - 0.14 * k) / 1.3) * (1.0 - ease(uGone * 1.45 - 0.15 * k));
        vec2 at = vec2(side * (0.52 + 0.33 * n) * s.x, side * (0.42 - 1.0 * n) * s.y + 0.9 * sin(uBeats * 0.2 + k * 2.1));
        float t = 0.35 + 0.8 * k + side * uWay * 0.2, size = s.y * (0.66 - 0.16 * n) * up;
        vec2 q = p - at;
        q = vec2(q.x * cos(t) + q.y * sin(t), q.y * cos(t) - q.x * sin(t));
        float a = 0.78 * inside(box(q, vec2(size), size * 0.36)) * ease(up * 3.0);
        c = over(c, hue(k), a);
    }
    return c;
}
)"},
    // Flat hills of tints rise from the foot of the picture, a slow swell in their lines.
    {"HORIZON", Drops::ALONE, R"(
vec4 layer(vec2 p) {
    float y = (p.y - uView.y) / uView.w, x = p.x / 12.0;
    vec4 c = vec4(0.0);
    for (int i = 0; i < 4; i++) {
        float k = float(i), up = out3((uBeats - 0.09 * k) / 1.25) * (1.0 - ease(uGone * 1.45 - 0.15 * k));
        float line = (0.82 - 0.2 * k) * up + 0.055 * up * sin(x * (1.1 - 0.12 * k) * 2.0 + k * 1.9 + uWay * (mod(k, 2.0) < 0.5 ? 1.5 : -1.2)) + 0.06 * (up - 1.0);
        float a = inside((y - line) * uView.w);
        c = over(c, calm(hue(k)), a);
    }
    return vec4(c.rgb, c.a * 0.92);
}
)"},
    // The ground in upright pleats, lit one after the other from the well outwards; a wave of tints goes along them.
    {"PLEATS", Drops::UNDER, R"(
vec4 layer(vec2 p) {
    const float W = 2.7;
    // (upright: lying down, over the well and under it)
    float x = max(uView.z < uView.w ? abs(p.y) - uWell.y : abs(p.x) - uWell.x, 0.0) / W, i = floor(x), k = i * W / uFar;
    float w = mod(i / 3.0 - uWay * 0.75, 3.0);
    vec3 c = mix(calm(hue(floor(w))), calm(hue(floor(w) + 1.0)), fract(w));
    float a = ease((uBeats - 0.9 * k) / 0.4) * (1.0 - ease(uGone * 1.9 - 0.9 * k));
    return vec4(mix(uGround, c, 1.0 - 0.2 * (x - i)), a * 0.92);
}
)"},
};
constexpr int COUNT = (int)(sizeof(DROPS) / sizeof(DROPS[0]));

} // namespace

Drops::~Drops() { for (GLuint p : prog_) glDeleteProgram(p); }

bool Drops::init() {
    bool ok = true;
    for (const Drop& d : DROPS) {
        prog_.push_back(ugl::program(ugl::FULLSCREEN_VS, (std::string(HEAD) + d.glsl).c_str(), "vanilla drop"));
        ok = ok && prog_.back();
    }
    return ok;
}

int Drops::count() { return COUNT; }
const char* Drops::name(int i) { return DROPS[i].name; }
Drops::Kind Drops::kind(int i) { return DROPS[i].kind; }

std::vector<int> Drops::parse(const std::string& what) {
    std::vector<int> v;
    for (size_t at = 0; at <= what.size();) {
        const size_t end = std::min(what.find('+', at), what.size());
        std::string one = what.substr(at, end - at);
        for (char& c : one) c = (char)std::toupper((unsigned char)c);
        for (int i = 0; i < COUNT; i++) if (one == DROPS[i].name || std::atoi(one.c_str()) == i + 1) v.push_back(i);
        at = end + 1;
    }
    return v;
}

void Drops::draw(int i, const DropTime& t, const DropLook& l) const {
    const GLuint p = prog_[(size_t)i];
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(p);
    ugl::set3f(p, "uGround", l.ground);
    glUniform3fv(ugl::U(p, "uHue"), 3, &l.hue[0].x);
    ugl::set4f(p, "uView", l.x0, l.y0, l.wide, l.high);
    ugl::set4f(p, "uWell", l.well.x, l.well.y, l.round, l.px);
    ugl::set1f(p, "uBeats", t.beats);
    ugl::set1f(p, "uWay", t.way);
    ugl::set1f(p, "uGone", t.gone);
    // (the farthest place of the ground from the well)
    const float dx = std::max(-l.x0, l.x0 + l.wide) - l.well.x, dy = std::max(-l.y0, l.y0 + l.high) - l.well.y;
    ugl::set1f(p, "uFar", std::hypot(std::max(dx, 0.f), std::max(dy, 0.f)) + l.round);
    ugl::set1f(p, "uMuch", l.much);
    ugl::drawFullscreen();
    glDisable(GL_BLEND);
}

} // namespace vanilla
