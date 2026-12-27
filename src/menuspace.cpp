// What the menu draws with OpenGL (menulook.hpp): the levels' little planets, the game's ringed planet, the stars and the
// galaxy; and its colours.
#include <algorithm>
#include <cmath>

#include "menulook.hpp"
#include "text.hpp"
#include "universes/registry.hpp"

namespace {
// eight colours that go together on the ground and cream, each with the one that goes with it on a planet
constexpr uint32_t PALETTE[9][2] = {{0xff5c5c, 0xffb06a}, {0xff9142, 0xffdc7a}, {0xffcb47, 0xff9142}, {0x7ed957, 0x2fae8e}, {0x2fd6a6, 0x2c86dc},
                                    {0x45c4ff, 0x4a6cf5}, {0xa27bff, 0xff8ccb}, {0xff7ac2, 0xa27bff}, {0xfff3dc, 0xffb06a}};

const char* BODY_VS = R"(#version 330 core
layout(location = 0) in vec2 aP;
layout(location = 1) in vec4 iA; // x, y, r, kind
layout(location = 2) in vec4 iB; // seed, lit, ringed, turn
layout(location = 3) in vec4 iC; // alpha, c1
layout(location = 4) in vec3 iD; // c2
layout(location = 5) in vec3 iE; // gold, glint, its tilt when ringed
uniform vec2 uRes;
out vec2 vL;
flat out vec4 vA, vB, vC;
flat out vec3 vD;
flat out vec3 vE;
void main() {
    float m = iA.w < 0.5 ? iA.z + 1.5 : iA.w < 1.5 ? iA.z + 2.0 : iA.z * max(mix(mix(1.60, 1.10, iB.y), 1.72, iB.z), 1.0 + 0.55 * iE.x) + 3.0;
    vL = aP * m;
    vA = iA; vB = iB; vC = iC; vD = iD; vE = iE;
    vec2 p = iA.xy + vL;
    gl_Position = vec4(p.x / uRes.x * 2.0 - 1.0, 1.0 - p.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
const char* BODY_FS = R"(#version 330 core
in vec2 vL;
flat in vec4 vA, vB, vC;
flat in vec3 vD;
flat in vec3 vE;
out vec4 o;
void main() {
    float R = vA.z, d = length(vL), alpha = vC.x;
    vec3 c1 = vC.yzw, c2 = vD;
    if (vA.w < 0.5) { // a star
        float a = clamp(R + 0.6 - d, 0.0, 1.0) * alpha;
        o = vec4(c1 * a, a);
    } else if (vA.w < 1.5) { // a ball, a soft light on it from the top left
        vec2 l = vL / R;
        float cv = clamp(R - d + 0.5, 0.0, 1.0), px = 0.7 / R, c_ = cos(vB.w), s_ = sin(vB.w), z = sqrt(max(0.0, 1.0 - dot(l, l)));
        vec2 e = vec2(l.x * c_ + l.y * s_, l.y * c_ - l.x * s_); // (its own upright)
        vec3 c = c1;
        if (vB.z > 0.5) { // banded, seen from a little above
            float y = e.y * 0.977 - 0.214 * z + 0.18;
            c = mix(c, c2, max(smoothstep(px, -px, abs(y + 0.30) - 0.13), max(smoothstep(px, -px, abs(y - 0.12) - 0.075), smoothstep(px, -px, abs(y - 0.55) - 0.12))));
        }
        float ln = dot(vec3(l.x, -l.y, z), vec3(-0.50, 0.62, 0.60));
        c *= mix(vec3(0.40, 0.31, 0.72), vec3(1.0), smoothstep(-0.30, 0.80, ln));
        c = mix(c, vec3(1.0, 0.953, 0.863), 0.20 * smoothstep(0.72, 1.0, ln));
        if (vB.z > 0.5) { // its ring's shadow
            vec2 q = vec2(e.x, e.y - 0.15) / vec2(2.3, 0.493);
            float r = length(q);
            c *= mix(vec3(1.0), vec3(0.56, 0.45, 0.80), smoothstep(0.70, 0.80, r) * smoothstep(1.06, 0.96, r) * step(0.0, q.y));
        }
        o = vec4(c * cv * alpha, cv * alpha);
    } else { // a little planet, its face, its ring
        vec2 l = vL / R;
        float sd = vB.x, lit = vB.y, px = 1.0 / R;
        #define H(k) fract(sin(sd * 12.9898 + (k) * 78.233) * 43758.5453)
        #define EDGE(x) smoothstep(-0.7, 0.7, (x) / max(fwidth(x), 1e-5))
        const vec3 CREAM = vec3(1.0, 0.953, 0.863), DARK = vec3(0.150, 0.112, 0.390);
        float tilt = vB.z > 0.5 ? vE.z : (H(1.0) < 0.5 ? -1.0 : 1.0) * (0.16 + 0.40 * H(2.0)), ct = cos(tilt), st = sin(tilt);
        vec2 e = vec2(l.x * ct + l.y * st, l.y * ct - l.x * st); // (its own upright)
        float z = sqrt(max(0.0, 1.0 - dot(l, l))), cover = clamp(R - d + 0.5, 0.0, 1.0);
        vec3 n = vec3(e.x, -e.y, z), g = vec3(n.x, n.y * 0.951 + n.z * 0.309, n.z * 0.951 - n.y * 0.309);
        float cr = cos(vB.w), sr = sin(vB.w);
        vec3 q = vec3(g.x * cr + g.z * sr, g.y, g.z * cr - g.x * sr);
        int face = int(mod(sd + 0.5, 6.0));
        vec3 c = c1, deep = mix(c1, vec3(0.32, 0.20, 0.62), 0.42), pale = mix(c1, CREAM, 0.55);
        if (face == 0) { // bands, and a storm
            c = mix(c, c2, EDGE(0.15 - abs(q.y - 0.42)));
            c = mix(c, pale, EDGE(0.07 - abs(q.y - 0.02)));
            c = mix(c, c2, EDGE(0.13 - abs(q.y + 0.52)));
            vec3 s = vec3(0.90 * sin(0.4), -0.28, 0.90 * cos(0.4));
            for (int i = 0; i < 2; i++) {
                vec3 w = (q - s) * vec3(1.0, 1.75, 1.0);
                c = mix(c, pale, EDGE(0.40 - length(w)));
                c = mix(c, deep, EDGE(0.25 - length(w)));
                s.xz = -s.xz;
            }
        } else if (face == 1) { // two wide bands with a wave
            float y = q.y + 0.07 * sin(atan(q.x, q.z) * 3.0);
            c = mix(c, c2, EDGE(0.24 - abs(y - 0.14)));
            c = mix(c, deep, EDGE(-0.44 - y));
            c = mix(c, pale, EDGE(y - 0.70));
        } else if (face == 2) { // craters
            for (int i = 0; i < 9; i++) {
                float a = float(i) * 2.399 + sd, y = 0.80 - 0.2 * float(i), r = 0.15 + 0.17 * H(float(i) + 10.0), s = sqrt(1.0 - y * y);
                vec3 w = vec3(s * sin(a), y, s * cos(a));
                float t = length(q - w);
                c = mix(c, mix(c1, vec3(0.22, 0.12, 0.52), 0.52), EDGE(r - t));
                c = mix(c, mix(c1, vec3(0.22, 0.12, 0.52), 0.28), EDGE(r * 0.80 - length(q - w - vec3(0.0, -0.05, 0.0))));
            }
        } else { // lands: (3) wide continents, (4) isles under an ice cap, (5) one cap and a belt
            float f = -1.0;
            int N = face == 3 ? 7 : face == 4 ? 9 : 0;
            for (int i = 0; i < N; i++) {
                float a = float(i) * 2.399 + sd, y = 0.62 - 1.3 * float(i) / float(N - 1), r = (face == 3 ? 0.40 : 0.24) + 0.16 * H(float(i) + 10.0), s = sqrt(1.0 - y * y);
                float t = r - length((q - vec3(s * sin(a), y, s * cos(a))) * vec3(1.0, 1.25, 1.0));
                f = i == 0 ? t : max(f, t) + 0.10 * max(0.0, 1.0 - abs(f - t) / 0.22); // (melted together)
            }
            if (N > 0) c = mix(c, c2, EDGE(f));
            if (face == 5) { c = mix(c, c2, EDGE(0.20 - abs(q.y + 0.10))); c = mix(c, deep, EDGE(0.05 - abs(q.y + 0.10))); }
            if (face != 3) c = mix(c, CREAM, EDGE(q.y + 0.05 * sin(atan(q.x, q.z) * 4.0) - 0.66));
            if (face == 5) c = mix(c, CREAM, EDGE(-0.72 - q.y));
        }
        vec3 m = vec3(l.x, -l.y, z), L = normalize(mix(vec3(-0.70, 0.76, -0.62), vec3(-0.50, 0.62, 0.60), lit));
        float ln = dot(m, L), s = smoothstep(-0.30, 0.80, ln);
        c *= mix(vec3(0.40, 0.31, 0.72), vec3(1.0), s);
        c = mix(c, CREAM, 0.20 * smoothstep(0.72, 1.0, ln) * lit);
        // still in shadow: its face hardly there, its edge alight on the sun's side
        float dark = 1.0 - lit;
        c = mix(c, mix(DARK, c, 0.24), dark);
        float side = smoothstep(-1.0, 0.85, dot(l / max(length(l), 1e-3), vec2(-0.67, -0.74)));
        float rim = smoothstep(1.0 - mix(0.06, 0.30, side * side) - px, 1.0 - 0.02, length(l) + 0.0) * dark;
        c = mix(c, mix(vec3(1.0, 0.78, 0.36), vec3(1.0, 0.95, 0.80), smoothstep(0.86, 0.99, length(l))), rim * mix(0.5, 1.0, side));
        // one of a perfect clear's: a gold rim, thin, a warmer light; as it takes them, a glint going across uncovers them
        float across = dot(l, vec2(0.92, 0.39)), at = vE.y * 3.0 - 1.5, seen = vE.x, pass = 0.0;
        if (vE.y >= 0.0) {
            seen *= smoothstep(at + 0.25, at - 0.25, across);
            pass = exp(-pow((across - at) / 0.22, 2.0)) * vE.x;
        }
        vec3 gilt = mix(vec3(0.93, 0.62, 0.16), vec3(1.0, 0.90, 0.56), smoothstep(-0.9, 0.7, dot(l, vec2(-0.62, -0.78))));
        c = mix(c, c * vec3(1.10, 1.0, 0.80) + vec3(0.05, 0.03, 0.0), 0.5 * seen);
        float band = max(0.085, min(2.0 / R, 0.20));
        c = mix(c, gilt, seen * smoothstep(1.0 - band - px, 1.0 - band + px, length(l)));
        c = mix(c, vec3(1.0, 0.94, 0.70), 0.85 * pass);
        vec4 back = vec4(0.0), front = vec4(0.0);
        if (vB.z > 0.5) {
            float qy = 0.20 + 0.16 * H(3.0), ro = 1.50 + 0.12 * H(4.0), ri = max(1.20, ro - 0.20 - 0.16 * H(5.0));
            vec2 k = vec2(e.x, e.y / qy);
            float r = length(k), w = max(fwidth(r), 1e-5);
            float a = smoothstep(-0.6, 0.6, (r - ri) / w) * smoothstep(-0.6, 0.6, (ro - r) / w);
            float mid = mix(ri, ro, 0.62);
            vec3 rc = mix(mix(c2, CREAM, 0.30), mix(c1, CREAM, 0.72), smoothstep(-0.6, 0.6, (r - mid) / w));
            // the planet's shadow over its far side
            vec2 al = normalize(vec2(0.62, -0.78));
            float sh = smoothstep(1.08, 0.92, abs(dot(k, vec2(al.y, -al.x)))) * smoothstep(0.0, 0.3, dot(k, al));
            rc *= mix(vec3(1.0), vec3(0.42, 0.33, 0.72), sh);
            rc = mix(rc, mix(DARK * 1.7, rc, 0.30), dark);
            float f = step(0.0, e.y);
            front = vec4(rc, 1.0) * a * f;
            back = vec4(rc, 1.0) * a * (1.0 - f);
            // its shadow on the planet
            vec2 ks = vec2(e.x, (e.y - 0.13) / qy);
            float rs = length(ks);
            c *= mix(vec3(1.0), vec3(0.56, 0.45, 0.80), lit * smoothstep(-0.12, 0.12, rs - ri) * smoothstep(-0.12, 0.12, ro - rs) * step(0.0, e.y - 0.13));
        }
        o = back;
        o = mix(o, vec4(c, 1.0), cover);
        o = o * (1.0 - front.a) + front;
        // (a breath of light round the edge alight)
        o.rgb += vec3(1.0, 0.86, 0.62) * dark * (0.35 + 0.65 * side) * 0.50 * exp(-max(d - R, 0.0) / (R * 0.10 + 0.8)) * (1.0 - o.a);
        float off = max(d - R, 0.0) / R; // (the gold's halo, close)
        o.rgb += vec3(1.0, 0.74, 0.26) * (0.55 * seen + 0.75 * pass) * exp(-off / 0.13) * smoothstep(0.54, 0.30, off) * (1.0 - o.a);
        o *= alpha;
    }
}
)";

// The planet's ring, its far half or its near one: two plain bands lit round from the left, the planet's soft shadow over
// its far side.
const char* RING_FS = R"(#version 330 core
out vec4 o;
uniform vec2 uC, uAx, uR;  // its centre (pixels, from the top left), its long axis, its two radii
uniform float uH, uFront, uPlanet, uSweep; // the frame's height, the half drawn, the planet's radius to its own, how far round it has opened
void main() {
    vec2 p = vec2(gl_FragCoord.x, uH - gl_FragCoord.y) - uC;
    vec2 e = vec2(dot(p, uAx), dot(p, vec2(-uAx.y, uAx.x))) / uR;
    float r = length(e), w = max(fwidth(r), 1e-5);
    if (r < 0.70 || r > 1.02 || (e.y >= 0.0) != (uFront > 0.5)) discard;
    float a = smoothstep(0.76 - w * 0.5, 0.76 + w * 0.5, r) * smoothstep(1.0 + w * 0.5, 1.0 - w * 0.5, r);
    a *= step(fract((atan(e.y, e.x) + 3.14159265) / 6.2831853), uSweep);
    vec3 c = mix(vec3(0.95, 0.55, 0.22), vec3(1.0, 0.80, 0.33), smoothstep(0.865 - w * 0.5, 0.865 + w * 0.5, r));
    vec2 sd = vec2(0.80, -0.60);
    float sh = smoothstep(uPlanet + 0.05, uPlanet - 0.05, abs(dot(e, vec2(sd.y, -sd.x)))) * smoothstep(0.0, 0.25, dot(e, sd));
    c *= mix(vec3(1.0), vec3(0.90, 0.80, 0.84), 0.5 - 0.5 * cos(atan(e.y, e.x) + 2.3));
    c *= mix(vec3(1.0), vec3(0.42, 0.30, 0.62), sh);
    o = vec4(c * a, a);
}
)";

// The galaxy: a spiral that is itself again once turned and grown (log r goes with the angle), so that the camera can go
// along the arm with the cursor and the picture never changes: the level chosen always at the same place, as large, the
// way ahead winding into the heart, the way done going out past the edge. Three sheets one over the other, each with its
// soft shadow on the one below, the lowest sliding slower.
const char* GALAXY_FS = R"(#version 330 core
out vec4 o;
uniform vec2 uC, uFar;           // the heart, pixels from the top left; where the arms go fainter
uniform float uH, uR, uSquash;   // the frame's height, the chosen level's distance to the heart, how much the disc leans away
uniform float uTight, uAt, uSlide, uHeart, uShow, uLoud; // how fast it winds in, the chosen level's angle, the lowest sheet's turn, the heart's radius, the show, the music
void main() {
    vec2 p = vec2(gl_FragCoord.x, uH - gl_FragCoord.y) - uC;
    p.y /= uSquash;
    float r = length(p) / uR, l = log(max(r, 1e-4));
    float a = atan(p.y, p.x) - uAt - l / uTight; // 0 on the way's arm, pi on the other
    float g = uShow, f = max(fwidth(l) * 2.4 / uTight, 1e-4);
    vec2 q = p + vec2(-0.030, -0.046) * length(p); // (toward the light)
    float ls = log(max(length(q) / uR, 1e-4)), as = atan(q.y, q.x) - uAt - ls / uTight, back = uSlide;
    float w3 = cos(a * 2.0 + back), w1 = cos(a * 2.0), s1 = cos(as * 2.0);
    vec4 c = vec4(0.0); // (over the ground, whose stars show between the arms)
    #define OVER(col, a) c = mix(c, vec4(col, 1.0), a)
    const vec3 SH = vec3(0.060, 0.034, 0.200);
    float far = 1.0 - 0.80 * smoothstep(uFar.x, uFar.y, r * uR); // (fainter past the way, where words may stand)
    float t3 = smoothstep(-f, f, w3 - mix(1.05, 0.10, g));
    OVER(vec3(0.128, 0.093, 0.348), t3 * far);
    float t1 = smoothstep(-f, f, w1 - mix(1.05, 0.02, g)), t2 = smoothstep(-f, f, w1 - mix(1.05, 0.66, g));
    OVER(SH, 0.50 * g * far * smoothstep(-0.55, 0.45, s1 - 0.02) * (1.0 - t1));
    OVER(vec3(0.153, 0.113, 0.396) * (1.0 + 0.14 * (w1 - 0.35)), t1 * far);
    OVER(SH, 0.34 * g * far * smoothstep(-0.42, 0.30, s1 - 0.66) * t1 * (1.0 - t2));
    OVER(vec3(0.200, 0.147, 0.478) * (1.0 + 0.07 * (w1 - 0.8) / 0.2), t2 * far);
    // the heart: three balls one in the other, a gentle light round them
    vec2 e = p / uHeart;
    float h = length(e) * 0.150, px = fwidth(h), k = g * (1.0 + 0.05 * uLoud), lit = clamp(dot(e, vec2(-0.55, -0.70)), -1.0, 1.0);
    c.rgb += vec3(1.0, 0.50, 0.42) * g * (0.20 + 0.06 * uLoud) * exp(-max(h - 0.10, 0.0) / 0.105);
    OVER(vec3(0.400, 0.275, 0.750) * (1.0 + 0.16 * lit), smoothstep(px, -px, h - 0.150 * k));
    OVER(vec3(1.0, 0.569, 0.290) * (1.0 + 0.14 * lit), smoothstep(px, -px, h - 0.098 * k));
    OVER(mix(vec3(1.0, 0.878, 0.541), vec3(1.0, 0.96, 0.82), smoothstep(0.052, 0.0, h)), smoothstep(px, -px, h - 0.052 * k));
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))); // (no steps in the shades)
    o = vec4(max(c.rgb + (n - 0.5) / 255.0, 0.0), c.a);
}
)";

// The pieces that ride the ringed planet's ring, as cells (x, y).
const int CELLS[5][4][2] = {{{-1, 0}, {0, 0}, {1, 0}, {0, 1}}, {{-1, 0}, {0, 0}, {1, 0}, {1, 1}}, {{-1, 0}, {0, 0}, {0, 1}, {1, 1}},
                            {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, {{-1, 0}, {0, 0}, {1, 0}, {2, 0}}};

// The ringed planet: its radius, its ring's radii and tilt (units, at scale 1).
constexpr float R = 150, RX = 345, RY = 74, TILT = -0.24f;
} // namespace

MenuLook::~MenuLook() {
    for (GLuint q : {bodyP_, ringP_, galaxyP_}) if (q) glDeleteProgram(q);
    for (GLuint q : {quad_, inst_}) if (q) glDeleteBuffers(1, &q);
    if (vao_) glDeleteVertexArrays(1, &vao_);
}

void MenuLook::make() {
    if (bodyP_) return;
    p.beginCustom();
    bodyP_ = ugl::program(BODY_VS, BODY_FS, "menu planets");
    ringP_ = ugl::program(ugl::FULLSCREEN_VS, RING_FS, "menu ring");
    galaxyP_ = ugl::program(ugl::FULLSCREEN_VS, GALAXY_FS, "menu galaxy");
    const float Q[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    glGenBuffers(1, &quad_);
    glGenBuffers(1, &inst_);
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, quad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(Q), Q, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, (void*)0);
    glBindBuffer(GL_ARRAY_BUFFER, inst_);
    static const GLint SIZE[5] = {4, 4, 4, 3, 3};
    size_t at = 0;
    for (GLuint i = 0; i < 5; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, SIZE[i], GL_FLOAT, GL_FALSE, sizeof(Body), (void*)(sizeof(float) * at));
        glVertexAttribDivisor(1 + i, 1);
        at += (size_t)SIZE[i];
    }
    p.endCustom();
}

// ---- discs

void MenuLook::body(const Body& b) {
    const float r = b.r * 2.1f;
    if (b.alpha <= 0.f || b.r <= 0.f || b.x + r < 0 || b.y + r < 0 || b.x - r > VW * U || b.y - r > VH * U) return;
    bodies_.push_back(b);
}

void MenuLook::flush() {
    if (bodies_.empty()) return;
    make();
    p.beginCustom();
    glUseProgram(bodyP_);
    ugl::set2f(bodyP_, "uRes", std::round(VW * U), std::round(VH * U));
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, inst_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(bodies_.size() * sizeof(Body)), bodies_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)bodies_.size());
    bodies_.clear();
    p.endCustom();
}

MenuLook::PlanetBody MenuLook::PlanetBody::of(int i) {
    PlanetBody b;
    b.ringed = (i * 7 + 3) % 9 < 2;
    b.mooned = !b.ringed && (i * 5 + 2) % 7 == 0;
    b.tilt = (i * 13 % 8 < 4 ? -1.f : 1.f) * (0.16f + 0.05f * (float)(i * 11 % 9));
    b.size = b.ringed ? 0.90f : b.mooned ? 0.94f : 1.f;
    return b;
}

// A level's planet: its face, its ring and its moon go by its number, so that it never changes.
void MenuLook::planet(int i, Col own, float x, float y, float r, float lit, float alpha, float gold, float glint) {
    const PlanetBody b = PlanetBody::of(i);
    r *= b.size;
    const Col pair = pairOf(own), mc = mixc(hex(0x3a2f86), hex(0xe9e2f5), lit);
    const float turn = v.t * 0.10f * (i % 2 ? 1.f : -1.f) + (float)i * 1.7f, th = v.t * 0.25f + (float)i * 2.f;
    const Body moon{x + PlanetBody::MOON_WAY * r * std::cos(th), y - 0.30f * r * std::cos(th) + 0.36f * r * std::sin(th), PlanetBody::MOON * r, BALL, 0, 1, 0, 0, alpha,
                    {mc.r, mc.g, mc.b}, {mc.r, mc.g, mc.b}, 0, -1, 0};
    if (b.mooned && std::sin(th) < 0.f) body(moon); // (gone behind)
    body({x, y, r, PLANET, (float)(i * 6 + (i * 5 + i / 6 * 2) % 6), lit, b.ringed ? 1.f : 0.f, turn, alpha, {own.r, own.g, own.b}, {pair.r, pair.g, pair.b}, gold, glint, b.tilt});
    if (b.mooned && std::sin(th) >= 0.f) body(moon);
}

void MenuLook::levelPlanet(int w, int h, int level, const std::string& universe, float x, float y, float r, float lit, float alpha, float gold, float glint) {
    U = h > w ? (float)w / 1080.f : std::min((float)w / 1920.f, (float)h / 1080.f);
    VW = (float)w / U;
    VH = (float)h / U;
    v.t = m.time_;
    planet(level, palette(universeCol(universeName(universe))), x, y, r, lit, alpha, gold, glint);
    flush();
}

void MenuLook::shadow(float x, float y, float r, float a) { p.circle(x, y, r * 0.72f, hex(0x120a3c, std::min(1.f, a)), r * 0.75f); }

// ---- the stars: many small and far, a few near that go by faster

void MenuLook::stars() {
    if (stars_.empty()) {
        uint32_t s = 95028u;
        auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (float)(s >> 8) / 16777216.f; };
        for (int i = 0; i < 40; i++) { const float x = rnd(), y = rnd(); stars_.push_back({x, y}); }
    }
    const float dx = cam_.now.x / VW - 0.5f - 0.10f * drift_, dy = cam_.now.y / VH - 0.4f + 0.03f * drift_, on = there(Menu::CAMPAIGN), home = there(Menu::TITLE);
    const float page = std::max({there(Menu::VOYAGES), there(Menu::FREE), there(Menu::SLOTS), there(Menu::OPTIONS)});
    for (size_t i = 0; i < stars_.size(); i++) {
        const bool near = i % 4 == 0;
        const float d = near ? 0.16f : 0.045f;
        const auto wrap = [](float x) { return x - 1.2f * std::floor(x / 1.2f) - 0.1f; };
        const float x = wrap(stars_[i].x * 1.2f + dx * d * 1.2f) * VW, y = wrap(stars_[i].y * 1.2f + dy * d * 1.2f) * VH;
        // (none under the words of the title and of the voyage, faint among the rows of the others)
        const bool words = on > 0.5f ? v.portrait ? y > TOP + 1090 || y < TOP + 180 : (x < 720 && y > 270 && y < 720) || (x < 1600 && y > 945)
                                     : v.portrait ? y > TOP + 0.24f * (BOT - TOP) + 270 : std::fabs(x - VW * 0.5f) < 340 && y > 520;
        const float a = page > 0.5f ? 1.f - 0.75f * ss(0.5f, 1.f, page) * (y > 90 && (v.portrait || (x > 100 && x < 1500)) ? 1.f : 0.f) : words ? 1.f - ss(0.5f, 1.f, on > 0.5f ? on : home) : 1.f;
        const Col c = near ? hex(0xfff3dc) : hex(0x8d80e0);
        body({x * U, y * U, (near ? 3.4f : 1.7f) * U, STAR, 0, 1, 0, 0, a, {c.r, c.g, c.b}, {c.r, c.g, c.b}, 0, -1, 0});
    }
    flush();
}

// ---- the ringed planet

void MenuLook::ring(float cx, float cy, float s, bool front, float sweep) {
    if (sweep <= 0.f) return;
    const float rx = RX * s * U, ry = RY * s * U, c = std::cos(TILT), sn = std::sin(TILT), H = std::round(VH * U);
    // (only the box round it)
    const float ex = std::hypot(rx * c, ry * sn) * 1.02f + 2, ey = std::hypot(rx * sn, ry * c) * 1.02f + 2;
    const int x0 = std::max(0, (int)(cx - ex)), x1 = std::min((int)(VW * U + 0.5f), (int)(cx + ex) + 1);
    const int y0 = std::max(0, (int)(cy - ey)), y1 = std::min((int)H, (int)(cy + ey) + 1);
    if (x1 <= x0 || y1 <= y0) return;
    make();
    p.beginCustom();
    glUseProgram(ringP_);
    ugl::set2f(ringP_, "uC", cx, cy);
    ugl::set2f(ringP_, "uAx", c, sn);
    ugl::set2f(ringP_, "uR", rx, ry);
    ugl::set1f(ringP_, "uH", H);
    ugl::set1f(ringP_, "uFront", front ? 1.f : 0.f);
    ugl::set1f(ringP_, "uPlanet", R / RX);
    ugl::set1f(ringP_, "uSweep", sweep);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x0, (int)H - y1, x1 - x0, y1 - y0);
    ugl::drawFullscreen();
    glDisable(GL_SCISSOR_TEST);
    p.endCustom();
}

// The game's logo at (cx, cy) pixels: `opening`, the seconds since it began to come up.
void MenuLook::ringedPlanet(float cx, float cy, float s, float opening) {
    if (cx + 1.1f * RX * s * U < 0 || cx - 1.1f * RX * s * U > VW * U || cy - 1.3f * R * s * U > VH * U || cy + 1.3f * R * s * U < 0) return;
    const float come = ss(0.5f, 1.7f, opening), sweep = ss(1.1f, 2.7f, opening), t = v.t, c = std::cos(TILT), sn = std::sin(TILT);
    // The pieces riding the ring stand on its plane, seen from above: wherever one is, it hides the ring under it, and only
    // the planet can hide it. So all are drawn over the whole ring, but those passing behind the planet, drawn before it.
    static const struct { int shape; uint32_t col; float th, spin; } RIDE[5] = {
        {0, 0x45c4ff, 0.35f, 0.5f}, {1, 0xff9142, 1.62f, -0.4f}, {2, 0xa27bff, 2.85f, 0.35f}, {4, 0x2fd6a6, 4.15f, -0.3f}, {3, 0xff5c5c, 5.35f, 0.45f}};
    struct Rider { int i; float x, y, size, dep, a; bool behind; } q[5];
    for (int i = 0; i < 5; i++) {
        const float th = std::fmod(RIDE[i].th + t * 0.09f, TAU), dep = std::sin(th), size = 20.f + 4.f * dep;
        const float ex = RX * 0.93f * std::cos(th), ey = RY * 0.93f * dep - size * 0.6f; // (lifted onto it)
        q[i] = {i, cx + (ex * c - ey * sn) * s * U, cy + (ex * sn + ey * c) * s * U, size * s * U, dep,
                ss(2.3f + 0.25f * (float)i, 3.0f + 0.25f * (float)i, opening), dep < 0.f && std::fabs(ex) < R + 2.3f * size};
    }
    std::sort(q, q + 5, [](const Rider& x, const Rider& y) { return x.dep < y.dep; });
    auto riders = [&](bool behind) {
        for (const Rider& r : q) // (their shadows on the ring, under all of them)
            if (r.behind == behind)
                for (int j = -1; j < 2; j++) shadow(r.x + (0.35f + 0.8f * (float)j) * r.size * c, r.y + (1.15f + 0.8f * (float)j * sn) * r.size, r.size * 0.72f, 0.42f * r.a);
        for (const Rider& r : q)
            if (r.behind == behind && r.a > 0.f) piece(RIDE[r.i].shape, r.x, r.y, r.size, t * RIDE[r.i].spin * 0.45f + (float)r.i, hex(RIDE[r.i].col), r.a);
    };
    ring(cx, cy, s, false, sweep);
    riders(true);
    const Col a = hex(0x4f6dff), b = hex(0x86a3ff);
    body({cx, cy, R * s * U * lerpf(0.92f, 1.f, come), BALL, 0, 1, 1, TILT, come, {a.r, a.g, a.b}, {b.r, b.g, b.b}, 0, -1, 0});
    flush();
    ring(cx, cy, s, true, sweep);
    riders(false);
}

// A piece: a slab with a little thickness, away from the light, its face lit from the top left, turned in its plane.
void MenuLook::piece(int shape, float cx, float cy, float size, float turn, Col c, float alpha) {
    const float cs = std::cos(turn), sn = std::sin(turn), e = 0.445f, hy = 0.30f * size, hx = 0.55f * hy;
    float mx = 0, my = 0;
    for (const auto& q : CELLS[shape]) { mx += (float)q[0] * 0.25f; my += (float)q[1] * 0.25f; }
    c.a = alpha;
    const Col low = mixc(c, withA(hex(0x2a1a6e), alpha), 0.42f), L[4] = {low, low, low, low};
    const auto corners = [&](const int* q, float P[4][2]) {
        for (int j = 0; j < 4; j++) {
            const float a = (float)q[0] - mx + (j == 0 || j == 3 ? -e : e), b = (float)q[1] - my + (j < 2 ? -e : e);
            P[j][0] = cx + (a * cs - b * sn) * size;
            P[j][1] = cy + (a * sn + b * cs) * size;
        }
    };
    const auto quad = [&](const float P[4][2], const Col C[4]) {
        p.tri(P[0][0], P[0][1], P[1][0], P[1][1], P[2][0], P[2][1], C[0], C[1], C[2]);
        p.tri(P[0][0], P[0][1], P[2][0], P[2][1], P[3][0], P[3][1], C[0], C[2], C[3]);
        if (alpha > 0.98f) for (int j = 0; j < 4; j++) p.line(P[j][0], P[j][1], P[(j + 1) % 4][0], P[(j + 1) % 4][1], 0.9f, C[j], 1.f); // (smooth edges)
    };
    float A[4][2];
    for (const auto& q : CELLS[shape]) { // its sides, its underside
        corners(q, A);
        for (int j = 0; j < 4; j++) {
            const int i = (j + 1) % 4;
            const float S[4][2] = {{A[j][0], A[j][1]}, {A[i][0], A[i][1]}, {A[i][0] + hx, A[i][1] + hy}, {A[j][0] + hx, A[j][1] + hy}};
            quad(S, L);
        }
        const float B[4][2] = {{A[0][0] + hx, A[0][1] + hy}, {A[1][0] + hx, A[1][1] + hy}, {A[2][0] + hx, A[2][1] + hy}, {A[3][0] + hx, A[3][1] + hy}};
        quad(B, L);
    }
    for (const auto& q : CELLS[shape]) {
        corners(q, A);
        Col C[4];
        for (int j = 0; j < 4; j++) {
            const float g = std::clamp(0.5f - 0.30f * ((A[j][0] - cx) * 0.55f + (A[j][1] - cy) * 0.83f) / size, 0.f, 1.f); // (1 toward the light)
            C[j] = withA(mixc(mixc(c, hex(0x4a2f9e), 0.15f * (1.f - g)), hex(0xfff3dc), 0.26f * g), alpha);
        }
        quad(A, C);
    }
}

// ---- the galaxy: `farFrom` .. `farTo` (pixels from its heart) where it goes fainter, `slide` the lowest sheet's turn

void MenuLook::galaxy(const Arm& a, float farFrom, float farTo, float slide, float show) {
    make();
    p.beginCustom();
    glUseProgram(galaxyP_);
    ugl::set2f(galaxyP_, "uC", a.c.x * U, a.c.y * U);
    ugl::set1f(galaxyP_, "uH", std::round(VH * U));
    ugl::set1f(galaxyP_, "uR", a.r * U);
    ugl::set1f(galaxyP_, "uSquash", a.squash);
    ugl::set1f(galaxyP_, "uTight", a.tight);
    ugl::set1f(galaxyP_, "uAt", a.at);
    ugl::set1f(galaxyP_, "uHeart", a.heart * U);
    ugl::set2f(galaxyP_, "uFar", farFrom * U, farTo * U);
    ugl::set1f(galaxyP_, "uSlide", slide);
    ugl::set1f(galaxyP_, "uShow", show);
    ugl::set1f(galaxyP_, "uLoud", loud);
    ugl::drawFullscreen();
    p.endCustom();
}

// ---- colours

Col MenuLook::universeCol(const std::string& name) {
    static const std::unordered_map<std::string, uint32_t> C = {
        {"PRISM", 0x8f7bff}, {"WATERCOLOR", 0xffb45e}, {"TOPOGRAPHY", 0x2f7fe0}, {"ORIGAMI", 0x3cc7a0}, {"SMOKE", 0xd8bf94}, {"NOTEPAD", 0x7ec8ff},
        {"LIGHTSOURCE", 0xff8a3c}, {"FRACTAL", 0xf0d770}, {"GARDEN", 0x4fd06a}, {"BRICKS", 0xff6a5a}, {"WHITE ROOM", 0x3fd6e6}, {"RISOGRAPH", 0xff7fb8},
        {"CITY", 0x3d6dff}, {"MANGA", 0xe8ecf5}, {"PINK VIBE", 0xff4fa3}, {"MIRROR", 0xb06bff}, {"ORBITAL STATION", 0xe8803c}, {"LIBRARY", 0x5ad0c0},
        {"NEON", 0xff3b2f}, {"POLAR NIGHT", 0x4df0a8}, {"ISLANDS", 0x2cc3f0}, {"SUMI", 0xe2573f}, {"FLUO", 0x9dff3a}, {"BRUTALIST", 0xd0905e},
        {"MEGACITY", 0xff2fa0}, {"PIXEL", 0x6fb8ff}, {"RUINS", 0x86bf6c}, {"RAINY WINDOW", 0x6a86e8}, {"LIMBO", 0xd5d8de}, {"GLACIER", 0x2fe0c0},
        {"DIORAMA", 0x5a74ff}, {"BIOME", 0x38c070}, {"ABYSS", 0x8a3cff}, {"DOCKS", 0xff5c6e}, {"HEAT", 0xff6a1a}, {"LASER SHOW", 0x23e07a},
        {"TILES", 0xe0a05a}, {"PLANKS", 0xf0c27a}, {"TERRARIUM", 0x8fcc5a}, {"GLOWING FOREST", 0xff9a2e}, {"GIANT TREE", 0x6ad81c}, {"RAIN", 0xff5fae},
        {"MARBLES", 0x3f8cff}, {"SONAR", 0xffa53a}, {"CELESTIAL OCEAN", 0xd24bff}, {"RECYCLE", 0x58d0a0}, {"BAUHAUS", 0xf2382a}, {"LOST PANDA", 0x4a5cff},
        {"CORAL REEF", 0xff7d66}, {"ARCHITECT", 0xb8d04a}, {"CRYSTAL CAVE", 0xff8030}, {"LANTERNS", 0xffc24a}, {"KINTSUGI", 0xe8b84a}, {"BLUEPRINT", 0x9db4ff},
        {"TIDE POOL", 0x9a6bff}, {"SWISS POSTER", 0xffcf3f}, {"MYCELIUM", 0x2a9be0}, {"VECTOR", 0x35c9ff}, {"SHADOW", 0xe6cfa0}, {"SKY WHALE", 0xff6f52}};
    const std::string base = name.substr(0, name.find(':'));
    auto it = C.find(base);
    if (it != C.end()) return hex(it->second);
    uint32_t h = 2166136261u; // (another universe: a hue of its own from its name)
    for (char c : base) h = (h ^ (unsigned char)c) * 16777619u;
    return hex(PALETTE[h % 8u][0]);
}

std::string MenuLook::universeName(const std::string& spec) {
    int variant = 0;
    const int idx = spec.empty() ? -1 : universes::parse(spec, &variant);
    return idx >= 0 ? text::upper(universes::entry(idx).name) : spec.empty() ? "SURPRISE" : text::upper(spec);
}

Col MenuLook::palette(Col c) {
    auto hue = [](Col q, float& h, float& s) {
        const float mx = std::max({q.r, q.g, q.b}), mn = std::min({q.r, q.g, q.b}), d = mx - mn;
        s = mx > 0.f ? d / mx : 0.f;
        h = d < 1e-4f ? 0.f : mx == q.r ? std::fmod((q.g - q.b) / d + 6.f, 6.f) : mx == q.g ? (q.b - q.r) / d + 2.f : (q.r - q.g) / d + 4.f;
    };
    float ch, cs, best = 1e9f;
    hue(c, ch, cs);
    if (cs < 0.14f) return hex(PALETTE[8][0]); // (the pale ones: cream)
    int at = 0;
    for (int i = 0; i < 8; i++) {
        float ph, ps;
        hue(hex(PALETTE[i][0]), ph, ps);
        if (const float d = std::fabs(std::remainder(ph - ch, 6.f)); d < best) { best = d; at = i; }
    }
    return hex(PALETTE[at][0]);
}

Col MenuLook::pairOf(Col c) {
    for (const auto& q : PALETTE) {
        const Col a = hex(q[0]);
        if (std::fabs(a.r - c.r) + std::fabs(a.g - c.g) + std::fabs(a.b - c.b) < 0.02f) return hex(q[1]);
    }
    return lighten(c, 0.4f);
}
