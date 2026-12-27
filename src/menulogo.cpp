// The game's logo (menulook.hpp): a banded blue planet, a wide gold ring round it, and five pieces of the game standing just
// over the ring, along its way, their shadows sliding on it. Modelled in 3D and seen straight on from a little above; all of
// it goes round by one angle, a function of the time alone, and nothing of it ever touches anything else.
#include <algorithm>
#include <cmath>
#include <vector>

#include "menulook.hpp"

namespace {
// (units, at scale 1)
constexpr float GLOBE = 150.f, INNER = 256.f, MIDDLE = 300.f, OUTER = 345.f, THICK = 8.f; // the planet; the ring's two bands
constexpr float CELL = 30.f, OVER = 17.f; // a cell of a piece; how high over the ring they stand
constexpr float TILT = -0.24f, LEAN = 0.27f, SPEED = 0.11f; // turned in the picture; how much of the ring's top is seen (radians)
const Col GOLD = hex(0xffcc54), AMBER = hex(0xf28c38);
const vec3 LIGHT(-0.50f, 0.62f, 0.60f); // (x right, y up, z to us), as on everything else in the menu

// The pieces: their cells along the way and up.
struct Shape { int cells[4][2]; int wide; uint32_t col; };
const Shape PIECES[5] = {{{{0, 0}, {1, 0}, {2, 0}, {1, 1}}, 3, 0x45c4ff}, {{{0, 0}, {1, 0}, {2, 0}, {2, 1}}, 3, 0xff7ac2}, {{{0, 0}, {1, 0}, {1, 1}, {2, 1}}, 3, 0xa27bff},
                         {{{0, 0}, {1, 0}, {0, 1}, {1, 1}}, 2, 0xff5c5c}, {{{0, 0}, {1, 0}, {2, 0}, {3, 0}}, 4, 0x2fd6a6}};

// The ring's own frame: u along its long axis, w toward us, h up from its plane.
struct Tilted {
    float cx, cy, k; // pixels, pixels to a unit
    float ct = std::cos(TILT), st = std::sin(TILT), cl = std::cos(LEAN), sl = std::sin(LEAN);
    vec3 light;
    Tilted(float x, float y, float scale) : cx(x), cy(y), k(scale) {
        const float X = LIGHT.x * ct - LIGHT.y * st, Y = LIGHT.x * st + LIGHT.y * ct; // (turned back)
        light = normalize(vec3(X, LIGHT.z * cl - Y * sl, Y * cl + LIGHT.z * sl));
    }
    void at(const vec3& p, float& x, float& y) const {
        const float X = p.x, Y = p.y * sl - p.z * cl;
        x = cx + (X * ct - Y * st) * k;
        y = cy + (X * st + Y * ct) * k;
    }
    float depth(const vec3& p) const { return p.y * cl + p.z * sl; }
    // the light on a face, the planet's shadow
    Col shade(Col c, const vec3& p, const vec3& n) const {
        const float ln = dot(n, light), s = smoothstepf(-0.35f, 0.85f, ln);
        Col q{c.r * lerpf(0.42f, 1.f, s), c.g * lerpf(0.33f, 1.f, s), c.b * lerpf(0.66f, 1.f, s), 1.f};
        q = mixc(q, hex(0xfff3dc), 0.12f * smoothstepf(0.70f, 1.f, ln));
        const float along = dot(p, light);
        if (along >= 0.f) return q;
        const float d = smoothstepf(GLOBE + 9.f, GLOBE - 9.f, std::sqrt(std::max(0.f, dot(p, p) - along * along)));
        return {q.r * lerpf(1.f, 0.42f, d), q.g * lerpf(1.f, 0.32f, d), q.b * lerpf(1.f, 0.62f, d), 1.f};
    }
};
struct Cube { vec3 c, along, up, away; float half; Col col; float depth; }; // its middle, its axes, half its side

const char* LOGO_FS = R"(#version 330 core
out vec4 o;
uniform vec2 uC;                       // its middle, pixels from the top left
uniform float uH, uK, uPart, uSweep, uThick; // the frame's height, pixels to a unit; 0 a band's far half, 1 the planet, 2 a band's near half
uniform vec4 uView;                    // cos, sin of the tilt, cos, sin of the lean
uniform vec3 uLight, uTone;            // (in the ring's frame); the band's colour
uniform vec2 uBand, uCast;             // its radii; the whole ring's
uniform vec4 uShade[5];                // the pieces' shadows: along its long axis, toward us, half their length, which way they lie
uniform float uWide[5];                // half their width
const float R = 150.0;
const vec3 VIOLET = vec3(0.42, 0.33, 0.66), CREAM = vec3(1.0, 0.953, 0.863);
float ring(float r, float w) { return smoothstep(-0.6, 0.6, (r - uBand.x) / w) * smoothstep(-0.6, 0.6, (uBand.y - r) / w); }
void main() {
    vec2 q = (vec2(gl_FragCoord.x, uH - gl_FragCoord.y) - uC) / uK;
    vec2 p = vec2(q.x * uView.x + q.y * uView.y, q.y * uView.x - q.x * uView.y); // (y down)
    float px = 1.0 / uK;
    if (uPart > 0.5 && uPart < 1.5) {
        float d = length(p), cover = smoothstep(0.6, -0.6, (d - R) / px);
        if (cover <= 0.0) discard;
        vec2 l = p / R;
        float z = sqrt(max(0.0, 1.0 - dot(l, l)));
        vec3 n = vec3(l.x, l.y * uView.w + z * uView.z, z * uView.w - l.y * uView.z); // its own upright: the ring's
        float y = 0.13 - n.z, e = 0.7 * px / R;
        float band = max(smoothstep(e, -e, abs(y + 0.30) - 0.13), max(smoothstep(e, -e, abs(y - 0.12) - 0.075), smoothstep(e, -e, abs(y - 0.55) - 0.12)));
        vec3 c = mix(vec3(0.310, 0.427, 1.0), vec3(0.525, 0.639, 1.0), band);
        float ln = dot(n, uLight);
        c *= mix(vec3(0.40, 0.31, 0.72), vec3(1.0), smoothstep(-0.30, 0.80, ln));
        c = mix(c, CREAM, 0.20 * smoothstep(0.72, 1.0, ln));
        if (n.z < 0.0) { // its ring shades it
            vec3 s = n * R - uLight * (n.z * R / uLight.z);
            float r = length(s.xy);
            c *= mix(vec3(1.0), vec3(0.56, 0.45, 0.80), smoothstep(uCast.x - 9.0, uCast.x + 9.0, r) * smoothstep(uCast.y + 9.0, uCast.y - 9.0, r) * uSweep);
        }
        o = vec4(c, 1.0) * cover;
        return;
    }
    // a band: its top, and under it its edge, a few times lower down
    vec2 e = vec2(p.x, p.y / uView.w);
    float r = length(e), w = max(px / uView.w, 1e-4), side = uPart > 1.5 ? 1.0 : -1.0;
    float across = mix(px, w, abs(e.y) / max(r, 1.0)); // (a pixel's size in it, here)
    float top = ring(r, across) * step(0.0, e.y * side), edge = 0.0;
    for (int i = 1; i <= 4; i++) {
        vec2 g = vec2(p.x, (p.y - uThick * uView.z * float(i) * 0.25) / uView.w);
        edge = max(edge, ring(length(g), across) * step(0.0, g.y * side));
    }
    float a = max(top, edge);
    if (a <= 0.0) discard;
    float turn = fract((atan(e.y, e.x) + 3.14159265) / 6.2831853);
    a *= step(turn, uSweep);
    vec3 P = vec3(e, 0.0);
    float along = dot(P, uLight), off = sqrt(max(0.0, dot(P, P) - along * along)), dusk = step(along, 0.0) * smoothstep(R + 9.0, R - 9.0, off);
    vec3 c = uTone * mix(vec3(0.92, 0.84, 0.86), vec3(1.0), 0.5 + 0.5 * cos(atan(e.y, e.x) + 2.3));
    for (int i = 0; i < 5; i++) { // the pieces' shadows
        vec4 s = uShade[i];
        if (s.z <= 0.0) continue;
        vec2 u = vec2(cos(s.w), sin(s.w)), t = vec2(-u.y, u.x), v = e - s.xy;
        vec2 b = abs(vec2(dot(v, t), dot(v, u))) - vec2(s.z, uWide[i]);
        float far = length(max(b, 0.0)) + min(max(b.x, b.y), 0.0);
        c *= mix(vec3(0.56, 0.36, 0.52), vec3(1.0), smoothstep(-9.0, 9.0, far));
    }
    c = mix(uTone * vec3(0.62, 0.42, 0.50), c, top);
    c *= mix(vec3(1.0), vec3(0.42, 0.30, 0.62), dusk);
    o = vec4(c * a, a);
}
)";
} // namespace

void MenuLook::makeLogo() {
    if (logoP_) return;
    p.beginCustom();
    logoP_ = ugl::program(ugl::FULLSCREEN_VS, LOGO_FS, "menu logo");
    p.endCustom();
}

// At (cx, cy) pixels: `opening`, the seconds since it began to come up (the planet, its ring sweeping round it, the pieces).
void MenuLook::ringedPlanet(float cx, float cy, float s, float opening) {
    const float reach = 1.06f * OUTER * s * U;
    if (cx + reach < 0 || cx - reach > VW * U || cy + 0.6f * reach < 0 || cy - 0.6f * reach > VH * U) return;
    makeLogo();
    const float come = ss(0.5f, 1.7f, opening), sweep = ss(1.1f, 2.9f, opening);
    const Tilted f(cx, cy, s * U);

    // the pieces, and their shadows on the ring
    std::vector<Cube> cubes;
    float shade[20] = {}, wide[5] = {};
    for (int i = 0; i < 5; i++) {
        const Shape& q = PIECES[i];
        const float grow = ss(2.3f + 0.22f * (float)i, 3.1f + 0.22f * (float)i, opening), cell = CELL * grow;
        if (grow <= 0.f) continue;
        const float a = v.t * SPEED + (float)i * TAU / 5.f + 0.35f;
        const float turn = a + 0.28f * std::sin(2.f * a); // (along the way, but a little toward us, quick where it would be seen edge-on)
        const vec3 at(std::cos(a) * MIDDLE, std::sin(a) * MIDDLE, 0.f), along(-std::sin(turn), std::cos(turn), 0.f), away(std::cos(turn), std::sin(turn), 0.f), up(0.f, 0.f, 1.f);
        const float low = OVER + 2.5f * std::sin(v.t * 0.9f + (float)i * 1.9f);
        for (const auto& c : q.cells) { // (from in front, read from the left)
            const vec3 m = at - along * (((float)c[0] - 0.5f * (float)(q.wide - 1)) * cell) + up * (low + ((float)c[1] + 0.5f) * cell);
            cubes.push_back({m, along, up, away, 0.468f * cell, hex(q.col), f.depth(m)});
        }
        const vec3 foot = at - f.light * ((low + 0.35f * CELL) / f.light.z);
        shade[i * 4] = foot.x;
        shade[i * 4 + 1] = foot.y;
        shade[i * 4 + 2] = 0.5f * (float)q.wide * cell;
        shade[i * 4 + 3] = turn;
        wide[i] = 0.42f * cell;
    }
    std::sort(cubes.begin(), cubes.end(), [](const Cube& a, const Cube& b) { return a.depth < b.depth; });
    const auto face = [&](const vec3& m, const vec3& n, const vec3& a, const vec3& b, Col c) {
        const vec3 P[4] = {m - a - b, m + a - b, m + a + b, m - a + b};
        float x[4], y[4];
        Col q[4];
        for (int i = 0; i < 4; i++) { f.at(P[i], x[i], y[i]); q[i] = f.shade(c, P[i], n); }
        p.tri(x[0], y[0], x[1], y[1], x[2], y[2], q[0], q[1], q[2]);
        p.tri(x[0], y[0], x[2], y[2], x[3], y[3], q[0], q[2], q[3]);
        for (int i = 0; i < 4; i++) p.line(x[i], y[i], x[(i + 1) % 4], y[(i + 1) % 4], 0.9f, q[i], 1.f); // (smooth edges)
    };
    const auto pieces = [&](bool near) {
        for (const Cube& c : cubes) {
            if ((c.depth >= 0.f) != near) continue;
            const vec3 ax[3] = {c.along, c.up, c.away};
            for (int i = 0; i < 3; i++) {
                const vec3 n = ax[i] * (f.depth(ax[i]) < 0.f ? -1.f : 1.f);
                if (f.depth(n) > 1e-3f) face(c.c + n * c.half, n, ax[(i + 1) % 3] * c.half, ax[(i + 2) % 3] * c.half, c.col);
            }
        }
    };

    // the rest, in the shader: a band's far half (0), the planet (1), a band's near half (2)
    const int W = (int)std::round(VW * U), H = (int)std::round(VH * U);
    const auto draw = [&](float part, float r0, float r1, Col tone) {
        if (part != 1.f && sweep <= 0.f) return;
        p.beginCustom();
        glUseProgram(logoP_);
        ugl::set2f(logoP_, "uC", cx, cy);
        ugl::set1f(logoP_, "uH", (float)H);
        ugl::set1f(logoP_, "uK", f.k * (part == 1.f ? lerpf(0.92f, 1.f, come) : 1.f));
        ugl::set1f(logoP_, "uPart", part);
        ugl::set1f(logoP_, "uSweep", sweep);
        ugl::set1f(logoP_, "uThick", THICK);
        ugl::set4f(logoP_, "uView", f.ct, f.st, f.cl, f.sl);
        ugl::set3f(logoP_, "uLight", f.light);
        ugl::set3f(logoP_, "uTone", vec3(tone.r, tone.g, tone.b));
        ugl::set2f(logoP_, "uBand", r0, r1);
        ugl::set2f(logoP_, "uCast", INNER, OUTER);
        glUniform4fv(glGetUniformLocation(logoP_, "uShade"), 5, shade);
        glUniform1fv(glGetUniformLocation(logoP_, "uWide"), 5, wide);
        const float far = (part == 1.f ? GLOBE : r1 + THICK) * f.k + 3.f, tall = part == 1.f ? far : 0.5f * far; // (the box round it)
        const int x0 = std::max(0, (int)(cx - far)), x1 = std::min(W, (int)(cx + far) + 1), y0 = std::max(0, (int)(cy - tall)), y1 = std::min(H, (int)(cy + tall) + 1);
        if (x1 > x0 && y1 > y0) {
            if (part == 1.f && come < 1.f) { glBlendColor(come, come, come, come); glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA); }
            glEnable(GL_SCISSOR_TEST);
            glScissor(x0, H - y1, x1 - x0, y1 - y0);
            ugl::drawFullscreen();
            glDisable(GL_SCISSOR_TEST);
        }
        p.endCustom();
    };
    draw(0.f, MIDDLE, OUTER, GOLD);
    draw(0.f, INNER, MIDDLE, AMBER);
    pieces(false);
    draw(1.f, 0.f, 0.f, GOLD);
    draw(2.f, INNER, MIDDLE, AMBER);
    draw(2.f, MIDDLE, OUTER, GOLD);
    pieces(true);
}
