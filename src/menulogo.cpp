// The game's logo (menulook.hpp): a banded blue planet, and three pieces of the game going slowly round it, each drawing a
// thin trail of its colour behind it and turning a little on itself. Modelled in 3D and seen straight on from a little above;
// all of it a function of the time alone, and nothing of it ever touches anything else.
#include <algorithm>
#include <cmath>
#include <vector>

#include "menulook.hpp"

namespace {
// (units, at scale 1)
constexpr float GLOBE = 162.f, WAY = 268.f, REACH = 325.f; // the planet; the pieces' way round it; all of it
constexpr float CELL = 34.f;                               // a cell of a piece
constexpr float TILT = -0.28f, LEAN = 0.34f;               // turned in the picture; how much of the way's top is seen (radians)
constexpr float SPEED = 0.24f, SPIN = 0.30f;               // radians a second: round the planet; round themselves
constexpr float TRAIL = 1.75f, WIDTH = 13.f;               // a trail: how far behind (radians), half its width at the piece
constexpr int N = 3;
const vec3 LIGHT(-0.50f, 0.62f, 0.60f); // (x right, y up, z to us), as on everything else in the menu

// The pieces: their cells along the way and up, their middle.
struct Shape { int cells[4][2]; float mx, my; uint32_t col; };
const Shape PIECES[N] = {{{{0, 0}, {1, 0}, {2, 0}, {1, 1}}, 1.f, 0.4f, 0xffcc54}, {{{0, 0}, {1, 0}, {2, 0}, {2, 1}}, 1.f, 0.4f, 0xff7ac2},
                         {{{0, 0}, {1, 0}, {0, 1}, {1, 1}}, 0.5f, 0.5f, 0x2fd6a6}};

// The way's own frame: u along its long axis, w toward us, h up from its plane.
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
struct Cube { vec3 c, along, up, away; float half; Col col; float depth; bool near; }; // its middle, its axes, half its side

const char* LOGO_FS = R"(#version 330 core
out vec4 o;
uniform vec2 uC;                       // its middle, pixels from the top left
uniform float uH, uK, uPart;           // the frame's height, pixels to a unit; 0 the trails' far half, 1 the planet, 2 their near half
uniform vec4 uView;                    // cos, sin of the tilt, cos, sin of the lean
uniform vec3 uLight;                   // (in the way's frame)
uniform vec4 uTrail[3];                // where its piece is (an angle), how far behind it goes, half its width, how much of it
uniform vec3 uTone[3];
uniform float uR, uWay;                // the planet, the way
const float TAU = 6.2831853;
const vec3 VIOLET = vec3(0.42, 0.33, 0.66), CREAM = vec3(1.0, 0.953, 0.863);
void main() {
    vec2 q = (vec2(gl_FragCoord.x, uH - gl_FragCoord.y) - uC) / uK;
    vec2 p = vec2(q.x * uView.x + q.y * uView.y, q.y * uView.x - q.x * uView.y); // (y down)
    float px = 1.0 / uK;
    if (uPart > 0.5 && uPart < 1.5) {
        float d = length(p), cover = smoothstep(0.6, -0.6, (d - uR) / px);
        if (cover <= 0.0) discard;
        vec2 l = p / uR;
        float z = sqrt(max(0.0, 1.0 - dot(l, l)));
        vec3 n = vec3(l.x, l.y * uView.w + z * uView.z, z * uView.w - l.y * uView.z); // its own upright: the way's
        float y = 0.13 - n.z, e = 0.7 * px / uR;
        float band = max(smoothstep(e, -e, abs(y + 0.30) - 0.13), max(smoothstep(e, -e, abs(y - 0.12) - 0.075), smoothstep(e, -e, abs(y - 0.55) - 0.12)));
        vec3 c = mix(vec3(0.310, 0.427, 1.0), vec3(0.525, 0.639, 1.0), band);
        float ln = dot(n, uLight);
        c *= mix(vec3(0.40, 0.31, 0.72), vec3(1.0), smoothstep(-0.30, 0.80, ln));
        c = mix(c, CREAM, 0.20 * smoothstep(0.72, 1.0, ln));
        o = vec4(c, 1.0) * cover;
        return;
    }
    // the trails: a line in the way's plane, thinner and fainter the farther behind its piece
    vec2 e = vec2(p.x, p.y / uView.w);
    float side = uPart > 1.5 ? 1.0 : -1.0;
    if (e.y * side < 0.0) discard;
    float r = length(e), across = mix(px, px / uView.w, abs(e.y) / max(r, 1.0)), at = atan(e.y, e.x); // (a pixel's size in it, here)
    if (abs(r - uWay) > 20.0) discard;
    vec4 sum = vec4(0.0);
    for (int i = 0; i < 3; i++) {
        float d = fract((uTrail[i].x - at) / TAU) * TAU;
        if (d > uTrail[i].y) continue;
        float k = 1.0 - d / uTrail[i].y, w = uTrail[i].z * pow(k, 0.8);
        float a = smoothstep(0.7, -0.7, (abs(r - uWay) - w) / across) * min(1.0, 1.4 * w / across) * pow(k, 1.25) * uTrail[i].w;
        sum = sum * (1.0 - a) + vec4(mix(uTone[i], vec3(1.0), 0.30 * k * k * k) * a, a);
    }
    if (sum.a <= 0.002) discard;
    o = sum;
}
)";
} // namespace

void MenuLook::makeLogo() {
    if (logoP_) return;
    p.beginCustom();
    logoP_ = ugl::program(ugl::FULLSCREEN_VS, LOGO_FS, "menu logo");
    p.endCustom();
}

// At (cx, cy) pixels: `opening`, the seconds since it began to come up (the planet, then the pieces with their trails).
void MenuLook::logo(float cx, float cy, float s, float opening) {
    const float reach = 1.06f * REACH * s * U;
    if (cx + reach < 0 || cx - reach > VW * U || cy + 0.7f * reach < 0 || cy - 0.7f * reach > VH * U) return;
    makeLogo();
    const float come = ss(0.5f, 1.7f, opening);
    const Tilted f(cx, cy, s * U);

    std::vector<Cube> cubes;
    float trail[4 * N] = {}, tone[3 * N] = {};
    for (int i = 0; i < N; i++) {
        const Shape& q = PIECES[i];
        const float grow = ss(1.5f + 0.3f * (float)i, 2.7f + 0.3f * (float)i, opening), cell = CELL * grow;
        const float a = v.t * SPEED + (float)i * TAU / (float)N + 0.9f;
        const Col c = hex(q.col);
        const float four[4] = {a, TRAIL * ss(1.7f + 0.3f * (float)i, 4.2f + 0.3f * (float)i, opening) + 1e-3f, WIDTH, 0.9f * grow};
        std::copy(four, four + 4, trail + 4 * i);
        tone[3 * i] = c.r; tone[3 * i + 1] = c.g; tone[3 * i + 2] = c.b;
        if (grow <= 0.f) continue;
        // it turns slowly on itself, and nods a little
        const float turn = a + v.t * SPIN + (float)i * 1.3f, nod = 0.22f * std::sin(v.t * 0.45f + (float)i * 2.1f), cn = std::cos(nod), sn = std::sin(nod);
        const vec3 at(std::cos(a) * WAY, std::sin(a) * WAY, 0.f), along(std::sin(turn), -std::cos(turn), 0.f), out(std::cos(turn), std::sin(turn), 0.f), z(0.f, 0.f, 1.f);
        const vec3 up = z * cn + out * sn, away = out * cn - z * sn;
        // (over all the rest but behind the planet: beside it, its own trail must not cross it)
        const bool near = at.y >= 0.f || std::hypot(at.x, at.y * f.sl) > GLOBE + 1.6f * CELL;
        for (const auto& k : q.cells) {
            const vec3 m = at + along * (((float)k[0] - q.mx) * cell) + up * (((float)k[1] - q.my) * cell);
            cubes.push_back({m, along, up, away, 0.468f * cell, c, f.depth(m), near});
        }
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
            if (c.near != near) continue;
            const vec3 ax[3] = {c.along, c.up, c.away};
            for (int i = 0; i < 3; i++) {
                const vec3 n = ax[i] * (f.depth(ax[i]) < 0.f ? -1.f : 1.f);
                if (f.depth(n) > 1e-3f) face(c.c + n * c.half, n, ax[(i + 1) % 3] * c.half, ax[(i + 2) % 3] * c.half, c.col);
            }
        }
    };

    // the rest, in the shader: the trails' far half (0), the planet (1), their near half (2)
    const int W = (int)std::round(VW * U), H = (int)std::round(VH * U);
    const auto draw = [&](float part) {
        p.beginCustom();
        glUseProgram(logoP_);
        ugl::set2f(logoP_, "uC", cx, cy);
        ugl::set1f(logoP_, "uH", (float)H);
        ugl::set1f(logoP_, "uK", f.k * (part == 1.f ? lerpf(0.92f, 1.f, come) : 1.f));
        ugl::set1f(logoP_, "uPart", part);
        ugl::set4f(logoP_, "uView", f.ct, f.st, f.cl, f.sl);
        ugl::set3f(logoP_, "uLight", f.light);
        ugl::set1f(logoP_, "uR", GLOBE);
        ugl::set1f(logoP_, "uWay", WAY);
        glUniform4fv(ugl::U(logoP_, "uTrail"), N, trail);
        glUniform3fv(ugl::U(logoP_, "uTone"), N, tone);
        const float far = (part == 1.f ? GLOBE : WAY + 20.f) * f.k + 3.f, tall = part == 1.f ? far : 0.62f * far; // (the box round it)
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
    draw(0.f);
    pieces(false);
    draw(1.f);
    draw(2.f);
    pieces(true);
}
