// SONAR's drop: the ancient city drawn over its ruins (see ancient.hpp).
#include "universes/sonar/ancient.hpp"

#include <algorithm>
#include <cmath>

#include "universes/sonar/shaders.hpp"

using namespace sonar_scene;
using ugl::set1f;
using ugl::set3f;
using ugl::setMat;

namespace {

// ---------------------------------------------------------------- shaders
// What of the ghost stands: `d` from the eye, `h` over its ground, its layer (each bar's wave brings one more).
const char* STANDING = R"(
uniform vec3 uEye;
uniform float uFocal, uBeat;       // (uBeat: beats since the hit)
uniform float uSince, uWave, uWaveK, uBack, uRun, uFade;
uniform vec3 uBars;                // how far the waves of the second, third and fourth bars have gone
uniform vec3 uTint;
// how high it has risen out of the sand there (it comes up whole on the hit, the nearest a breath before the farthest)
float risen(float d, float layer) {
    float t = layer < 0.5 ? uSince - d * 0.0016 : ((layer < 1.5 ? uBars.x : layer < 2.5 ? uBars.y : uBars.z) - d) / 60.0;
    return t <= 0.0 ? -1.0 : 34.0 * (1.0 - exp(-t / (layer < 0.5 ? 0.11 : 0.22)));
}
)";

const char* LINE_VS = R"(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA;   // a, its radius (a silhouette)
layout(location = 2) in vec4 aB;   // b, its radius
layout(location = 3) in vec4 aC;   // weight, the space around it (units), side (-1, 1; 0: a plain line), ground
layout(location = 4) in vec4 aD;   // the light's place along it (at a, at b; < -900: none), layer
uniform mat4 uWVP;
uniform vec2 uHalf;                // half the picture, in pixels
uniform float uScale;              // pixels, against a picture 720 high
out vec3 vP;
out vec4 vL;                       // across (pixels), half width (pixels), alpha, layer
out vec2 vU;                       // the light's place, height over the ground
void main() {
    vec3 a = aA.xyz, b = aB.xyz;
    if (aC.z != 0.0) {
        // the outline of a round shape about the axis a-b, as seen from here
        vec3 ax = normalize(b - a);
        vec3 sa = cross(ax, a - uEye), sb = cross(ax, b - uEye);
        a += sa / max(length(sa), 1e-3) * aA.w * aC.z;
        b += sb / max(length(sb), 1e-3) * aB.w * aC.z;
    }
    float d = distance(0.5 * (a + b), uEye);
    // a hair nearer than the stone it is drawn on
    a = uEye + (a - uEye) * (1.0 - 0.004);
    b = uEye + (b - uEye) * (1.0 - 0.004);
    vec4 ca = uWVP * vec4(a, 1.0), cb = uWVP * vec4(b, 1.0);
    const float NEAR = 0.35;
    float t0 = 0.0, t1 = 1.0;
    if (ca.w < NEAR) t0 = (NEAR - ca.w) / max(cb.w - ca.w, 1e-4);
    if (cb.w < NEAR) t1 = (NEAR - ca.w) / min(cb.w - ca.w, -1e-4);
    float px = aC.y * uFocal / max(d, 0.5) / uScale;
    float lod = smoothstep(2.5, 8.5, px);
    float al = aC.x * lod;
    if ((ca.w < NEAR && cb.w < NEAR) || al < 0.01 || d > 130.0) { gl_Position = vec4(0.0, 0.0, 9.0, 1.0); vP = vec3(0.0); vL = vec4(0.0); vU = vec2(0.0); return; }
    vec4 pa = mix(ca, cb, t0), pb = mix(ca, cb, t1);
    vec2 sa = pa.xy / pa.w * uHalf, sb = pb.xy / pb.w * uHalf, dir = sb - sa;
    float l = length(dir);
    dir = l > 1e-4 ? dir / l : vec2(1.0, 0.0);
    float hw = 0.5 * uScale * mix(0.85, 1.5, clamp(aC.x, 0.0, 1.0)) * mix(0.8, 1.15, smoothstep(40.0, 8.0, d));
    float e = aPos.x < 0.0 ? 0.0 : 1.0, w = hw + 1.0;
    vec4 p = e < 0.5 ? pa : pb;
    p.xy += (vec2(-dir.y, dir.x) * aPos.y * w + dir * aPos.x * 0.4) / uHalf * p.w;
    gl_Position = p;
    float t = mix(t0, t1, e);
    vP = mix(a, b, t);
    vL = vec4(aPos.y * w, hw, al, aD.z);
    vU = vec2(mix(aD.x, aD.y, t), vP.y - aC.w);
}
)";
const char* LINE_FS = R"(
in vec3 vP;
in vec4 vL;
in vec2 vU;
out vec4 frag;
// out of the well's own column: nothing of the ship's crosses behind the board
float offBoard() {
    float x = uView.x + (gl_FragCoord.x / uRes.x * 2.0 - 1.0) * uView.z;
    return smoothstep(5.4, 6.8, abs(x));
}
void main() {
    bool rigging = vL.w > 9.5; // (the ship's lines: the glide goes by among them, they go out before it)
    float d = distance(vP, uEye), h = risen(d, rigging ? vL.w - 10.0 : vL.w);
    if (vU.y > h || d > uBack) discard;
    float aa = 1.0 - smoothstep(max(vL.y - 0.6, 0.0), vL.y + 0.6, abs(vL.x));
    // each bar's wave draws it again; a light runs along the cornices on the beats
    float w = d - uWave;
    float wave = uWaveK * (exp(-w * w / 7.0) + (w < 0.0 ? 0.45 * exp(w / 13.0) : 0.0));
    float run = 0.0;
    if (vU.x > -900.0) { float x = fract((vU.x - uRun) / 13.0) * 13.0; run = exp(-x * x / 0.5) + 0.8 * exp(-(13.0 - x) / 2.2); }
    float tip = h < 33.0 ? exp(-(h - vU.y) / 1.2) : 0.0;
    float edge = exp(-(uBack - d) / 1.5);
    float a = aa * vL.z * (1.9 + 1.0 * wave + 1.8 * run + 2.0 * tip + 0.8 * edge);
    a *= exp(-d / 80.0) * (rigging ? smoothstep(6.0, 14.0, d) * offBoard() : smoothstep(1.2, 5.0, d) * (0.8 + 0.2 * smoothstep(6.0, 17.0, d))) * quietDrop(gl_FragCoord.xy) * uFade;
    vec3 c = mix(uTint, vec3(1.0), clamp(0.5 * run + 0.25 * wave, 0.0, 0.6));
    frag = vec4(c * a, 0.0);
}
)";
// The faces: the depth alone, then a breath of light on them (rows of dots, as the sonar has everything).
const char* FACE_VS = R"(
layout(location = 0) in vec3 aP;
layout(location = 1) in vec3 aN;
layout(location = 2) in vec2 aG;   // ground, layer
uniform mat4 uWVP;
out vec3 vP, vN;
out vec2 vG;
void main() { vP = aP; vN = aN; vG = aG; gl_Position = uWVP * vec4(aP, 1.0); }
)";
const char* FACE_FS = R"(
in vec3 vP, vN;
in vec2 vG;
out vec4 frag;
// the echo's dense rows of dots; cell: the dots' and the rows' spacing
float rowsOf(vec2 uv, vec2 cell) {
    vec2 g = uv / cell, fg = fwidth(g), cp = abs(fract(g) - 0.5);
    float rowL = 1.0 - smoothstep(0.08, 0.24 + fg.y, cp.y);
    float dotL = 1.0 - smoothstep(0.12, 0.3 + fg.x, cp.x);
    return mix(rowL * mix(1.0, dotL, 0.85), 0.16, smoothstep(0.3, 0.8, max(fg.x, fg.y)));
}
void main() {
    float d = distance(vP, uEye);
    if (vP.y - vG.x > risen(d, vG.y) || d > uBack || d < 3.0) discard;
    vec3 n = normalize(vN), V = (uEye - vP) / d;
    vec2 uv;
    if (abs(n.y) > 0.6) uv = vP.xz;
    else { vec2 tg = normalize(vec2(-n.z, n.x) + 1e-5); uv = vec2(dot(vP.xz, tg), vP.y); }
    float pat = rowsOf(uv, vec2(0.10, 0.2));
    float w = d - uWave;
    float wave = uWaveK * (exp(-w * w / 10.0) + (w < 0.0 ? 0.4 * exp(w / 9.0) : 0.0));
    float face = 0.35 + 0.65 * max(dot(n, normalize(vec3(0.45, 0.6, -0.5))), 0.0);
    float a = (0.05 * pat * face + 0.003) * (0.5 + 2.6 * wave) * exp(-d / 45.0) * smoothstep(2.0, 7.0, d);
    frag = vec4(uTint * a * quietDrop(gl_FragCoord.xy) * uFade, 0.0);
}
)";
const char* LAMP_VS = R"(
layout(location = 0) in vec4 aP;   // place, layer
layout(location = 1) in vec2 aG;   // ground, its own phase
uniform mat4 uWVP;
uniform float uScale;
out float vA;
void main() {
    float d = distance(aP.xyz, uEye);
    float on = step(aP.y - aG.x + 2.0, risen(d, aP.w)) * step(d, uBack);
    float bp = fract(uBeat + 0.001), own = step(fract(aG.y + floor(uBeat + 0.001) * 0.381), 0.34);
    vA = on * (0.5 + 0.9 * own * exp(-bp * 3.0)) * exp(-d / 60.0) * smoothstep(3.0, 9.0, d) * uFade;
    gl_Position = vA < 0.004 ? vec4(0.0, 0.0, 9.0, 1.0) : uWVP * vec4(aP.xyz, 1.0);
    gl_PointSize = clamp(1.5 * uFocal / max(d, 1.0), 5.0 * uScale, 70.0 * uScale);
}
)";
const char* LAMP_FS = R"(
in float vA;
out vec4 frag;
void main() {
    vec2 q = gl_PointCoord * 2.0 - 1.0;
    float r2 = dot(q, q);
    if (r2 > 1.0) discard;
    float g = (exp(-r2 * 60.0) * 1.6 + exp(-r2 * 7.0) * 0.22) * (1.0 - r2);
    frag = vec4(mix(uTint, vec3(1.0, 0.72, 0.38), 0.55) * g * vA * quietDrop(gl_FragCoord.xy), 0.0);
}
)";

// ---------------------------------------------------------------- the drawing
struct Line { float a[4], b[4], c[4], d[4]; };
struct Face { float p[3], n[3], g[2]; };
struct LampAt { float p[4], g[2]; };

const vec3 UP(0, 1, 0);

struct Draw {
    std::vector<Line> lines;
    std::vector<Face> verts;
    std::vector<uint32_t> idx;
    std::vector<LampAt> lamps;
    float ground = 0.f, layer = 0.f;
    float dim = 1.f; // a monument drawn lighter

    // w: its weight (1 an outline, 0.3 a detail); room: the empty space beside it, so that it goes out once too small
    void line(const vec3& a, const vec3& b, float w, float room, float u0 = -999.f, float u1 = -999.f) {
        lines.push_back({{a.x, a.y, a.z, 0}, {b.x, b.y, b.z, 0}, {w * dim, room, 0, ground}, {u0, u1, layer, 0}});
    }
    void outline(const vec3& a, float ra, const vec3& b, float rb, float w, float room) {
        for (float s : {-1.f, 1.f}) lines.push_back({{a.x, a.y, a.z, ra}, {b.x, b.y, b.z, rb}, {w * dim, room, s, ground}, {-999, -999, layer, 0}});
    }
    void face(const vec3* p, int n) {
        vec3 nn = cross(p[1] - p[0], p[n - 1] - p[0]);
        const float l = length(nn);
        if (l < 1e-6f) return;
        nn = nn / l;
        const uint32_t at = (uint32_t)verts.size();
        for (int i = 0; i < n; i++) verts.push_back({{p[i].x, p[i].y, p[i].z}, {nn.x, nn.y, nn.z}, {ground, layer}});
        for (int i = 1; i + 1 < n; i++) for (uint32_t k : {0u, (uint32_t)i, (uint32_t)i + 1}) idx.push_back(at + k);
    }
    void quad(const vec3& a, const vec3& b, const vec3& c, const vec3& d) { const vec3 p[4] = {a, b, c, d}; face(p, 4); }

    // a box about f.o; `run`: a light runs along its top edges
    void slab(const Fr& f, float hx, float hy, float hz, float w, bool run = false, float room = 0.f) {
        vec3 p[8];
        for (int i = 0; i < 8; i++) p[i] = f.at(vec3(i & 1 ? hx : -hx, i & 2 ? hy : -hy, i & 4 ? hz : -hz));
        static const int Q[6][4] = {{0, 1, 3, 2}, {5, 4, 6, 7}, {4, 0, 2, 6}, {1, 5, 7, 3}, {2, 3, 7, 6}, {4, 5, 1, 0}};
        for (auto& q : Q) quad(p[q[0]], p[q[1]], p[q[2]], p[q[3]]);
        const float r = room > 0.f ? room : 2.f * hy;
        const float X = 2 * hx, Z = 2 * hz;
        auto e = [&](int a, int b, float ww, float rm, float u0, float u1) { line(p[a], p[b], ww, rm, run ? u0 : -999.f, run ? u1 : -999.f); };
        e(2, 3, w, 2 * r, 0, X); e(3, 7, w, 2 * r, X, X + Z); e(7, 6, w, 2 * r, X + Z, 2 * X + Z); e(6, 2, w, 2 * r, 2 * X + Z, 2 * X + 2 * Z);
        line(p[0], p[1], 0.6f * w, r); line(p[1], p[5], 0.6f * w, r); line(p[5], p[4], 0.6f * w, r); line(p[4], p[0], 0.6f * w, r);
        const float v = 2.f * std::min(hx, hz);
        for (int i : {0, 1, 4, 5}) line(p[i], p[i + 2], 0.8f * w, std::min(v, 6.f * r));
    }
    void ring(const vec3& c, const vec3& X, const vec3& Z, float r, int n, float w, float room, bool run = false) {
        for (int i = 0; i < n; i++) {
            const float a = TAU * i / n, b = TAU * (i + 1) / n;
            line(c + X * (r * std::cos(a)) + Z * (r * std::sin(a)), c + X * (r * std::cos(b)) + Z * (r * std::sin(b)), w, room,
                 run ? r * a : -999.f, run ? r * b : -999.f);
        }
    }
    void tube(const Fr& f, float r0, float r1, float y0, float y1, int n) { // (faces only)
        for (int i = 0; i < n; i++) {
            const float a = TAU * i / n, b = TAU * (i + 1) / n;
            const vec3 A = f.x * std::cos(a) + f.z * std::sin(a), B = f.x * std::cos(b) + f.z * std::sin(b);
            quad(f.o + A * r0 + f.y * y0, f.o + B * r0 + f.y * y0, f.o + B * r1 + f.y * y1, f.o + A * r1 + f.y * y1);
        }
    }
    // a column on f.o, H to the top of its abacus, as the ruins' own (radius 0.42 for 7.5)
    void column(const Fr& f, float H, float r) {
        const float q = r / 0.42f;
        slab(f.moved(vec3(0, 0.15f * q, 0)), 0.62f * q, 0.15f * q, 0.62f * q, 0.55f);
        const float y0 = 0.45f * q, y1 = H - 0.3f * q;
        ring(f.o + f.y * y0, f.x, f.z, 1.15f * r, 14, 0.4f, 0.7f * r);
        outline(f.o + f.y * y0, r, f.o + f.y * y1, r, 1.f, 5.f * r);
        ring(f.o + f.y * (y1 - 0.45f * q), f.x, f.z, r, 14, 0.4f, 0.8f * r);
        outline(f.o + f.y * (y1 - 0.25f * q), r, f.o + f.y * y1, 1.38f * r, 0.7f, 1.2f * r);
        slab(f.moved(vec3(0, H - 0.15f * q, 0)), 0.6f * q, 0.15f * q, 0.6f * q, 0.75f);
        for (int i = 0; i < 12; i++) {
            const float a = TAU * (i + 0.5f) / 12;
            const vec3 d = (f.x * std::cos(a) + f.z * std::sin(a)) * r;
            line(f.o + d + f.y * (y0 + 0.1f), f.o + d + f.y * (y1 - 0.5f * q), 0.26f, 0.42f * r);
        }
        tube(f, 0.96f * r, 0.96f * r, 0.f, H, 10);
    }
    // the three bands over the columns, along f.x at f.o (the abacus's top): half length, half depth; s: its scale
    void entablature(const Fr& f, float hx, float hz, float s, bool run = true) {
        slab(f.moved(vec3(0, 0.25f * s, 0)), hx, 0.25f * s, hz, 0.6f);
        slab(f.moved(vec3(0, 0.74f * s, 0)), hx - 0.04f * s, 0.24f * s, hz - 0.04f * s, 0.4f);
        slab(f.moved(vec3(0, 1.11f * s, 0)), hx + 0.34f * s, 0.13f * s, hz + 0.34f * s, 1.f, run, 0.5f * s);
        // the frieze's triglyphs, the cornice's teeth
        auto ticks = [&](const vec3& c, const vec3& X, float h) {
            const int n = std::max(1, (int)std::lround(2.f * h / (0.95f * s)));
            for (int i = 0; i <= n; i++)
                for (int k = -1; k <= 1; k++) {
                    const vec3 p = c + X * (-h + 2.f * h * i / n + 0.12f * s * k);
                    line(p + f.y * (0.52f * s), p + f.y * (0.95f * s), 0.32f, 0.22f * s);
                }
        };
        for (float d : {-1.f, 1.f}) {
            ticks(f.o + f.z * (d * (hz - 0.02f * s)), f.x, hx - 0.2f * s);
            ticks(f.o + f.x * (d * (hx - 0.02f * s)), f.z, hz - 0.2f * s);
        }
    }
    void palmette(const vec3& p, const vec3& X, float h) {
        for (int i = -2; i <= 2; i++) {
            const float a = 0.42f * i, l = h * (1.f - 0.09f * i * i);
            const vec3 m = p + (X * (std::sin(a) * 0.62f) + UP * (0.55f * std::cos(a))) * l, t = p + (X * (std::sin(a) * 1.15f) + UP * std::cos(a)) * l;
            line(p, m, 0.5f, 0.3f * h);
            line(m, t, 0.5f, 0.3f * h);
        }
    }
    // a roof on f.o (the cornice's top), its gables facing +z and -z
    void roof(const Fr& f, float hx, float hz, float s, float slope = 0.25f, bool front = true, bool back = true) {
        const float ph = hx * slope * 1.05f;
        const vec3 r0 = f.at(vec3(0, ph, -hz)), r1 = f.at(vec3(0, ph, hz));
        line(r0, r1, 0.8f, ph * 2.f);
        for (float d : {-1.f, 1.f}) {
            const vec3 e0 = f.at(vec3(d * hx, 0, -hz)), e1 = f.at(vec3(d * hx, 0, hz));
            quad(e0, e1, r1, r0);
            const int n = std::max(2, (int)std::lround(2.f * hz / (0.8f * s)));
            for (int i = 1; i < n; i++) line(lerp(r0, r1, (float)i / n), lerp(e0, e1, (float)i / n), 0.2f, 0.34f * s);
            palmette(e0, f.z, 0.5f * s);
            palmette(e1, f.z, 0.5f * s);
        }
        for (int k = 0; k < 2; k++) {
            if (k ? !front : !back) continue;
            const float z = k ? hz : -hz;
            const vec3 L = f.at(vec3(-hx, 0, z)), R = f.at(vec3(hx, 0, z)), T = f.at(vec3(0, ph, z));
            const vec3 tri[3] = {L, R, T};
            face(tri, 3);
            const float hl = std::sqrt(hx * hx + ph * ph);
            line(L, T, 1.f, 1.2f * s, 0.f, hl);
            line(R, T, 1.f, 1.2f * s, 0.f, hl);
            // the raking cornice's lower edge, the field's own frame, a round shield in it
            const float in = 0.34f * s, k1 = in / slope;
            const vec3 l = f.at(vec3(-hx + k1, 0.04f * s, z)), r = f.at(vec3(hx - k1, 0.04f * s, z)), t = f.at(vec3(0, ph - in, z));
            line(l, t, 0.55f, 0.6f * s);
            line(r, t, 0.55f, 0.6f * s);
            const float sr = 0.27f * ph;
            ring(f.at(vec3(0, 0.40f * ph, z)), f.x, f.y, sr, 18, 0.5f, sr);
            ring(f.at(vec3(0, 0.40f * ph, z)), f.x, f.y, 0.55f * sr, 14, 0.35f, 0.45f * sr);
            for (float d : {-1.f, 1.f}) {
                // reclining figures: a curve or two on each side
                vec3 p = f.at(vec3(d * hx * 0.80f, 0.06f * ph, z));
                for (int i = 1; i <= 6; i++) {
                    const float u = i / 6.f;
                    const vec3 q = f.at(vec3(d * hx * (0.80f - 0.55f * u), ph * (0.06f + 0.42f * u * u * (0.8f + 0.2f * std::sin(u * 9.f))), z));
                    line(p, q, 0.4f, 0.2f * ph);
                    p = q;
                }
            }
            palmette(T, f.x, 0.62f * s);
        }
    }
    void steps(const Fr& f, float hx, float hz, int n, float rise, float tread) { // f.o: the top step's top
        for (int i = 0; i < n; i++) slab(f.moved(vec3(0, -(i + 0.5f) * rise, 0)), hx + i * tread, 0.5f * rise, hz + i * tread, i ? 0.55f : 0.75f);
    }
    // a flight of steps going down along +z from f.o
    void flight(const Fr& f, float hx, float fall, float run) {
        const int n = std::max(3, (int)std::lround(fall / 0.3f));
        const vec3 a = f.at(vec3(-hx, 0, 0)), b = f.at(vec3(hx, 0, 0)), c = f.at(vec3(hx, -fall, run)), d = f.at(vec3(-hx, -fall, run));
        quad(a, b, c, d);
        for (int i = 1; i <= n; i++) line(lerp(a, d, (float)i / n), lerp(b, c, (float)i / n), 0.4f, 0.3f);
        for (float s : {-1.f, 1.f}) {
            const vec3 o = f.x * (s * hx), h = UP * 0.7f;
            line(f.o + o, f.at(vec3(s * hx, -fall, run)), 0.5f, 1.f);
            line(f.o + o + h, f.at(vec3(s * hx, -fall, run)) + h, 0.8f, 1.f);
            line(f.at(vec3(s * hx, -fall, run)), f.at(vec3(s * hx, -fall, run)) + h, 0.8f, 1.f);
        }
    }
    // a draped figure on its plinth, one arm raised with a staff
    void statue(const Fr& f, float plinth, float h) {
        slab(f.moved(vec3(0, 0.5f * plinth, 0)), 0.24f * h, 0.5f * plinth, 0.24f * h, 0.65f);
        const float Y[10] = {0, 0.16f, 0.42f, 0.56f, 0.72f, 0.80f, 0.835f, 0.875f, 0.93f, 0.985f};
        const float R[10] = {0.165f, 0.145f, 0.115f, 0.10f, 0.145f, 0.12f, 0.045f, 0.055f, 0.066f, 0.02f};
        const vec3 o = f.o + UP * plinth;
        for (int i = 0; i < 9; i++) {
            outline(o + UP * (Y[i] * h), R[i] * h, o + UP * (Y[i + 1] * h), R[i + 1] * h, 0.8f, 0.4f * h);
            Fr g = f;
            g.o = o;
            tube(g, 0.95f * R[i] * h, 0.95f * R[i + 1] * h, Y[i] * h, Y[i + 1] * h, 7);
        }
        for (int i = 0; i < 5; i++) {
            const float a = 0.5f + 0.55f * i;
            const vec3 d = f.x * std::cos(a) - f.z * std::sin(a), e = f.x * std::cos(a + 0.35f) - f.z * std::sin(a + 0.35f);
            line(o + d * (0.15f * h) + UP * (0.02f * h), o + e * (0.105f * h) + UP * (0.55f * h), 0.3f, 0.07f * h);
            line(o - d * (0.15f * h) + UP * (0.02f * h), o - e * (0.105f * h) + UP * (0.55f * h), 0.3f, 0.07f * h);
        }
        const vec3 sh = o + f.x * (0.13f * h) + UP * (0.76f * h), el = sh + f.x * (0.13f * h) + UP * (0.02f * h), ha = el + f.x * (0.03f * h) + UP * (0.17f * h);
        outline(sh, 0.035f * h, el, 0.03f * h, 0.6f, 0.2f * h);
        outline(el, 0.03f * h, ha, 0.022f * h, 0.6f, 0.2f * h);
        line(ha + UP * (0.32f * h), ha - UP * (0.93f * h), 0.6f, 0.4f * h);
    }
    void lamp(const vec3& p) {
        const float h = (float)((splitmix64((uint64_t)lamps.size() * 77 + 5) >> 40) & 1023) / 1023.f;
        lamps.push_back({{p.x, p.y, p.z, layer}, {ground, h}});
    }

    // ---- whole buildings
    // a temple on f.o, columns all round (nx in front, nz deep, sp apart), its fronts facing +z and -z
    void temple(Fr f, int nx, int nz, float sp, float H, float r, int nsteps) {
        const float s = r / 0.42f, W = 0.5f * (nx - 1) * sp, Z = 0.5f * (nz - 1) * sp, rise = 0.36f * s;
        f = f.moved(vec3(0, rise * nsteps, 0));
        steps(f, W + 0.95f * s, Z + 0.95f * s, nsteps, rise, 0.5f * s);
        for (int i = 0; i < nx; i++)
            for (int k = 0; k < nz; k++)
                if (i == 0 || k == 0 || i == nx - 1 || k == nz - 1) column(f.moved(vec3(-W + i * sp, 0, -Z + k * sp)), H, r);
        entablature(f.moved(vec3(0, H, 0)), W + 0.5f * s, Z + 0.5f * s, s);
        roof(f.moved(vec3(0, H + 1.24f * s, 0)), W + 0.84f * s, Z + 0.84f * s, s);
        // the room inside, its doors, its lamps
        const float cx = W - 0.95f * sp, cz = Z - 1.05f * sp;
        slab(f.moved(vec3(0, 0.5f * H, 0)), cx, 0.5f * H, cz, 0.4f);
        for (float d : {-1.f, 1.f}) {
            const float dw = 0.34f * cx + 0.3f * s, dh = 0.72f * H;
            const vec3 a = f.at(vec3(-dw, 0, d * (cz + 0.02f))), b = f.at(vec3(dw, 0, d * (cz + 0.02f))), h = f.y * dh;
            line(a, a + h, 0.5f, dw); line(b, b + h, 0.5f, dw); line(a + h, b + h, 0.5f, dw);
            line(f.at(vec3(0, 0, d * (cz + 0.02f))), f.at(vec3(0, dh, d * (cz + 0.02f))), 0.3f, 0.6f * dw);
            lamp(f.at(vec3(0, 0.5f * H, d * (cz + 0.5f * sp))));
        }
        for (int k = 2; k + 2 < nz; k += 3)
            for (float d : {-1.f, 1.f}) lamp(f.at(vec3(d * (W - 0.5f * sp), 0.45f * H, -Z + (k + 0.5f) * sp)));
    }
    // a porch against a wall: f.o at the wall's foot, +z out of it; n columns `out` before it, the roof running `back`
    void porch(const Fr& f, int n, float half, float out, float back, float H, float r) {
        const float s = r / 0.42f;
        for (int i = 0; i < n; i++) column(f.moved(vec3(-half + 2.f * half * i / (n - 1), 0, out)), H, r);
        Fr m = f.moved(vec3(0, H, 0.5f * (out - back)));
        const float hz = 0.5f * (out + back);
        entablature(m, half + 0.5f * s, hz + 0.5f * s, s);
        roof(m.moved(vec3(0, 1.24f * s, 0)), half + 0.84f * s, hz + 0.84f * s, s);
        lamp(f.at(vec3(0, 0.5f * H, 0.5f * out)));
    }
    // one bay of an arcade across f.x, the arch's middle at f.o
    void bay(const Fr& f, float half, float ph, float pier, float dz, float top, bool leftPier, bool rightPier, float w = 1.f) {
        const int N = 20;
        auto pt = [&](float a, float r, float z) { return f.at(vec3(r * std::cos(a), ph + r * std::sin(a), z)); };
        for (float z : {-dz, dz}) {
            for (int i = 0; i < N; i++) {
                const float a = PI * i / N, b = PI * (i + 1) / N;
                line(pt(a, half, z), pt(b, half, z), w, 0.8f * half);
                line(pt(a, half + 1.1f * pier, z), pt(b, half + 1.1f * pier, z), 0.45f * w, pier);
                // the wall over it
                const vec3 p = pt(a, half, z), q = pt(b, half, z);
                vec3 p1 = p, q1 = q;
                p1.y = q1.y = f.o.y + top;
                quad(p, q, q1, p1);
            }
            for (int i = 1; i < 11; i++) line(pt(PI * i / 11, half, z), pt(PI * i / 11, half + 1.1f * pier, z), 0.35f * w, 0.35f * pier + 0.12f * half);
        }
        for (int i = 0; i < N; i++) quad(pt(PI * i / N, half, -dz), pt(PI * (i + 1) / N, half, -dz), pt(PI * (i + 1) / N, half, dz), pt(PI * i / N, half, dz));
        for (float s : {-1.f, 1.f}) {
            if (s < 0 ? !leftPier : !rightPier) continue;
            const float x = s * (half + pier);
            slab(f.moved(vec3(x, 0.5f * (ph - 0.3f), 0)), pier, 0.5f * (ph - 0.3f), dz, 0.8f * w);
            slab(f.moved(vec3(x, ph - 0.15f, 0)), pier + 0.14f, 0.15f, dz + 0.14f, 0.65f * w);
            for (float z : {-dz, dz}) quad(f.at(vec3(x - pier, ph, z)), f.at(vec3(x + pier, ph, z)), f.at(vec3(x + pier, top, z)), f.at(vec3(x - pier, top, z)));
        }
    }
    void cornice(const Fr& f, float hx, float hz, float s, float w = 1.f) { // a moulding on top of a wall, f.o its foot
        slab(f.moved(vec3(0, 0.12f * s, 0)), hx + 0.12f * s, 0.12f * s, hz + 0.12f * s, 0.5f * w);
        slab(f.moved(vec3(0, 0.36f * s, 0)), hx + 0.32f * s, 0.12f * s, hz + 0.32f * s, w, true, 0.6f * s);
    }
    void dome(const Fr& f, float r, int ribs, float w) {
        const int N = 9;
        auto at = [&](int k) { const float a = 0.5f * PI * k / N; return vec2{r * std::cos(a), r * std::sin(a)}; };
        for (int k = 0; k < N; k++) {
            const vec2 a = at(k), b = at(k + 1);
            outline(f.o + f.y * a.y, a.x, f.o + f.y * b.y, b.x, w, r);
            tube(f, 0.985f * a.x, 0.985f * b.x, a.y, b.y, 20);
            for (int i = 0; i < ribs; i++) {
                const float t = TAU * i / ribs;
                const vec3 d = f.x * std::cos(t) + f.z * std::sin(t);
                line(f.o + d * a.x + f.y * a.y, f.o + d * b.x + f.y * b.y, 0.35f * w, TAU * a.x / ribs * 0.6f);
            }
            if (k % 2) ring(f.o + f.y * a.y, f.x, f.z, a.x, 32, 0.3f * w, 0.12f * r);
        }
    }
    // a round building: a ring of columns about f.o carrying its bands
    void rotunda(const Fr& f, float R, int n, float H, float r, float phase = 0.f) {
        const float s = r / 0.42f;
        for (int i = 0; i < n; i++) {
            const float a = TAU * (i + phase) / n;
            Fr c = f.moved(vec3(R * std::cos(a), 0, R * std::sin(a)));
            c.z = f.x * std::cos(a) + f.z * std::sin(a);
            c.x = cross(UP, c.z);
            column(c, H, r);
        }
        bands(f.moved(vec3(0, H, 0)), R, s);
    }
    void bands(const Fr& f, float R, float s) {
        const float Y[4] = {0.f, 0.5f * s, 0.98f * s, 1.24f * s}, E[4] = {0.5f * s, 0.5f * s, 0.84f * s, 0.84f * s};
        for (int i = 0; i < 4; i++) ring(f.o + UP * Y[i], f.x, f.z, R + E[i], 48, i == 3 ? 1.f : 0.5f, i == 3 ? 2.f * s : 0.45f * s, i == 3);
        tube(f, R + 0.46f * s, R + 0.46f * s, 0, 0.98f * s, 40);
        tube(f, R + 0.8f * s, R + 0.8f * s, 0.98f * s, 1.24f * s, 40);
        tube(f, R + 0.8f * s, std::max(0.2f, R - 1.5f), 1.22f * s, 1.22f * s, 40);
        const int n = (int)(TAU * R / (0.95f * s));
        for (int i = 0; i < n; i++) {
            const float a = TAU * i / n;
            const vec3 d = (f.x * std::cos(a) + f.z * std::sin(a)) * (R + 0.48f * s);
            line(f.o + d + UP * (0.52f * s), f.o + d + UP * (0.95f * s), 0.35f, 0.4f * s);
        }
    }
};

Fr facing(const vec3& o, vec3 z) { // upright, +z toward `z`
    Fr f;
    z.y = 0;
    f.o = o;
    f.z = normalize(z);
    f.y = UP;
    f.x = cross(UP, f.z);
    return f;
}

// =====================================================================================================
// Each ruin as it was
// =====================================================================================================

struct City : Draw {
    const Scene& sc;
    explicit City(const Scene& s) : sc(s) {}

    float bed(const Fr& f, float x, float z) const { const vec3 p = f.at(vec3(x, 0, z)); return sc.height(p.x, p.z); }
    float low(const Fr& f, float hx, float hz) const {
        float g = 1e9f;
        for (int i = -2; i <= 2; i++) for (int k = -2; k <= 2; k++) g = std::min(g, bed(f, 0.5f * i * hx, 0.5f * k * hz));
        return g;
    }

    // The avenue: every column whole again, its bands running over the row, statues on the cornice.
    void avenue(const std::vector<const Ruin*>& row, float side) {
        for (size_t i = 0; i < row.size(); i++) {
            const Ruin& a = *row[i];
            ground = a.f.o.y;
            layer = 0;
            column(a.f, 7.5f, 0.42f);
            const vec3 out = sc.station(a.frac).x * side, top = a.f.o + vec3(0, 7.5f, 0);
            if (i + 1 < row.size()) {
                const Ruin& b = *row[i + 1];
                const vec3 t2 = b.f.o + vec3(0, 7.5f, 0), d = t2 - top;
                Fr e;
                e.o = (top + t2) * 0.5f;
                e.x = normalize(d);
                e.z = normalize(cross(e.x, UP));
                e.y = cross(e.z, e.x);
                band(e, 0.5f * length(d), (float)i * 3.4f);
                lamp((a.f.o + b.f.o) * 0.5f + out * 1.9f + vec3(0, 3.4f, 0));
            }
            if (i % 3 == 1) {
                layer = 1;
                statue(facing(top + vec3(0, 1.26f, 0), out * -1.f), 0.5f, 2.3f);
            }
        }
    }
    void band(const Fr& e, float h, float u) {
        const float Y[5] = {0, 0.5f, 0.98f, 1.0f, 1.24f}, D[5] = {0.5f, 0.5f, 0.46f, 0.84f, 0.84f};
        for (float z : {-1.f, 1.f})
            for (int k = 0; k < 5; k++) {
                const vec3 p = e.at(vec3(-h, Y[k], z * D[k])), q = e.at(vec3(h, Y[k], z * D[k]));
                line(p, q, k == 4 ? 1.f : k == 0 ? 0.7f : 0.45f, k == 4 ? 1.2f : 0.4f, k == 4 ? u : -999.f, k == 4 ? u + 2 * h : -999.f);
                if (k < 4) quad(p, q, e.at(vec3(h, Y[k + 1], z * D[k + 1])), e.at(vec3(-h, Y[k + 1], z * D[k + 1])));
            }
        for (float z : {-1.f, 1.f})
            for (int i = 0; i < 4; i++)
                for (int k = -1; k <= 1; k++) {
                    const float x = -h + 2 * h * (i + 0.5f) / 4 + 0.12f * k;
                    line(e.at(vec3(x, 0.52f, z * 0.48f)), e.at(vec3(x, 0.95f, z * 0.48f)), 0.32f, 0.22f);
                }
    }

    void tower(const Ruin& r) {
        ground = r.f.o.y;
        layer = 0;
        const float w = r.a, h = r.b, d = r.c;
        const Fr& f = r.f;
        slab(f.moved(vec3(0, 0.45f, 0)), w + 0.45f, 0.45f, d + 0.45f, 0.7f);
        const int n = std::max(1, (int)std::lround(h / 6.f));
        for (int i = 1; i < n; i++) cornice(f.moved(vec3(0, h * i / n - 0.2f, 0)), w, d, 0.7f, 0.7f);
        entablature(f.moved(vec3(0, h - 0.6f, 0)), w + 0.12f, d + 0.12f, 0.62f);
        // pilasters on its corners and faces
        for (int i = 0; i < 4; i++)
            for (int k = 0; k < 2; k++) {
                const float x = -1.f + 2.f * i / 3.f;
                for (float e : {-0.14f, 0.14f}) {
                    const float px = clampf(x * w + e, -w, w), pz = clampf(x * d + e, -d, d);
                    const float z = k ? d + 0.05f : -d - 0.05f, xx = k ? w + 0.05f : -w - 0.05f;
                    line(f.at(vec3(px, 0.9f, z)), f.at(vec3(px, h - 0.6f, z)), 0.42f, 0.6f);
                    line(f.at(vec3(xx, 0.9f, pz)), f.at(vec3(xx, h - 0.6f, pz)), 0.42f, 0.6f);
                }
            }
        // the open pavilion around its broken top, a pointed roof
        const float hw = 0.80f * w, hd = 0.80f * d, H = 2.7f, cr = 0.15f, y = h + 0.16f;
        for (int i = 0; i < 4; i++)
            for (int k = 0; k < 4; k++)
                if (i % 3 == 0 || k % 3 == 0) column(f.moved(vec3(hw * (-1 + 2 * i / 3.f), y, hd * (-1 + 2 * k / 3.f))), H, cr);
        entablature(f.moved(vec3(0, y + H, 0)), hw + 0.18f, hd + 0.18f, 0.4f);
        const vec3 T = f.at(vec3(0, y + H + 0.5f + 0.85f * w, 0));
        for (int i = 0; i < 4; i++) {
            const vec3 a = f.at(vec3((i == 0 || i == 3 ? -1 : 1) * (hw + 0.3f), y + H + 0.5f, (i < 2 ? -1 : 1) * (hd + 0.3f)));
            const int j = (i + 1) % 4;
            const vec3 b = f.at(vec3((j == 0 || j == 3 ? -1 : 1) * (hw + 0.3f), y + H + 0.5f, (j < 2 ? -1 : 1) * (hd + 0.3f)));
            line(a, T, 0.9f, 1.5f);
            const vec3 t[3] = {a, b, T};
            face(t, 3);
        }
        lamp(f.at(vec3(hw * 0.9f, y + 1.3f, 0)));
        lamp(f.at(vec3(-hw * 0.9f, y + 1.3f, 0)));
        layer = 2;
        statue(facing(T, f.x * -1.f), 0.2f, 2.2f);
    }

    void obelisk(const Ruin& r) {
        const float b = r.a, t = r.b, h = r.c;
        layer = 0;
        for (int k = 0; k < 2; k++) {
            Fr f = r.f;
            if (k) { // its twin across the way
                const Fr st = sc.station(r.frac);
                f = st.moved(vec3(6.5f, 0, 0));
                f.o.y = low(f, 1.6f, 1.6f) - 0.3f;
            }
            ground = f.o.y;
            steps(f.moved(vec3(0, 0.8f, 0)), 1.75f, 1.75f, 3, 0.36f, 0.55f);
            slab(f.moved(vec3(0, 0.4f, 0)), 1.6f, 0.4f, 1.6f, 0.5f);
            const vec3 A = f.at(vec3(0, 10.9f, 0));
            for (int i = 0; i < 4; i++) {
                const float x0 = (i == 0 || i == 3) ? -1.f : 1.f, z0 = i < 2 ? -1.f : 1.f, x1 = i == 1 || i == 0 ? 1.f : -1.f, z1 = i == 1 || i == 2 ? 1.f : -1.f;
                const vec3 a = f.at(vec3(x0 * b, 0.8f, z0 * b)), c = f.at(vec3(x0 * t, 0.8f + h, z0 * t));
                const vec3 a2 = f.at(vec3(x1 * b, 0.8f, z1 * b)), c2 = f.at(vec3(x1 * t, 0.8f + h, z1 * t));
                line(a, c, 1.f, 1.2f);
                line(c, A, 1.f, 0.9f);
                line(c, c2, 0.8f, 0.9f);
                quad(a, a2, c2, c);
                const vec3 tr[3] = {c, c2, A};
                face(tr, 3);
                // the signs carved down its faces
                for (int g = 1; g < 12; g++) {
                    const float u = g / 12.f, hw = lerpf(b, t, u) * 0.42f;
                    const vec3 m = lerp(lerp(a, a2, 0.5f), lerp(c, c2, 0.5f), u), X = normalize(a2 - a);
                    line(m - X * hw, m + X * (g % 3 ? hw : -0.2f * hw), 0.35f, 0.4f);
                    if (g % 2) line(m, m + UP * 0.45f, 0.35f, 0.4f);
                }
            }
            lamp(A);
        }
    }

    // The arch over the way: one bay of an aqueduct that crosses the whole sea on two tiers.
    void aqueduct(const Ruin& r) {
        const float half = r.a, ph = r.b, pier = 0.65f, dz = 0.75f, pitch = 2.f * (half + pier), top = ph + half + 1.55f;
        const float base = r.f.o.y;
        for (int k = -6; k <= 2; k++) {
            layer = 0;
            Fr f = r.f.moved(vec3(k * pitch, 0, 0));
            ground = base;
            // (deeper piers where the seabed falls away)
            const float g = std::min(base, low(f, half + 1.3f, 1.f) - 0.3f), extra = base - g;
            Fr d = f;
            d.o.y = g;
            bay(d, half, ph + extra, pier, dz, top + extra, k == -6, true, k ? 1.f : 0.8f);
            layer = 1;
            const float p2 = pitch / 3.f, y2 = top + 0.48f, h2 = 2.5f;
            for (int j = -1; j <= 1; j++) bay(f.moved(vec3(j * p2, y2, 0)), 0.5f * p2 - 0.38f, h2, 0.38f, dz - 0.1f, h2 + 1.75f, k == -6 && j < 0, true, 0.8f);
        }
        // the two mouldings, whole from end to end
        const Fr m = r.f.moved(vec3(-2.f * pitch, 0, 0));
        cornice(m.moved(vec3(0, top + 0.48f + 2.5f + 1.75f, 0)), 4.5f * pitch, dz, 0.8f);
        layer = 0;
        cornice(m.moved(vec3(0, top, 0)), 4.5f * pitch, dz + 0.1f, 1.f);
    }
    // The broken arch: the harbour's gate, columns before it, an attic, statues against the sky.
    void gate(const Ruin& r) {
        const Fr& f = r.f;
        ground = f.o.y;
        layer = 0;
        const float half = r.a, ph = r.b, dz = 0.75f, top = 12.5f;
        bay(f, half, ph, 0.65f, dz, top, true, true);
        for (float s : {-1.f, 1.f}) {
            bay(f.moved(vec3(s * 7.6f, 0, 0)), 1.35f, 4.2f, 0.48f, dz, top, s < 0, s > 0, 0.8f);
            for (float z : {-1.f, 1.f})
                for (float x : {5.35f, 9.55f}) {
                    slab(f.moved(vec3(s * x, 0.8f, z * 1.45f)), 0.72f, 0.8f, 0.6f, 0.7f);
                    column(f.moved(vec3(s * x, 1.6f, z * 1.45f)), top - 1.6f, 0.46f);
                }
            // a round relief over each side arch
            for (float z : {-1.f, 1.f}) { ring(f.at(vec3(s * 7.6f, 8.6f, z * dz)), f.x, f.y, 1.0f, 24, 0.6f, 1.f); ring(f.at(vec3(s * 7.6f, 8.6f, z * dz)), f.x, f.y, 0.75f, 20, 0.4f, 0.5f); }
        }
        entablature(f.moved(vec3(0, top, 0)), 10.3f, 1.95f, 1.05f);
        slab(f.moved(vec3(0, top + 2.6f, 0)), 9.4f, 1.3f, 1.2f, 0.7f);
        cornice(f.moved(vec3(0, top + 3.9f, 0)), 9.4f, 1.2f, 0.9f);
        for (float z : {-1.21f, 1.21f}) for (int i = 0; i < 4; i++) {
            const float y = top + 1.9f + 0.45f * i;
            line(f.at(vec3(-4.4f + 0.25f * (i % 2), y, z)), f.at(vec3(4.4f - 0.5f * ((i + 1) % 2), y, z)), 0.4f, 0.45f);
        }
        layer = 1;
        for (float x : {-8.6f, -3.f, 3.f, 8.6f}) statue(f.moved(vec3(x, top + 4.35f, 0)), 0.4f, 2.8f);
    }

    void rounddome(const Ruin& r, bool front) {
        const Fr& f = r.f;
        ground = f.o.y;
        layer = 0;
        const float rr = r.a, h = r.b, R = rr + 1.5f, cr = 0.29f, s = cr / 0.42f, H = h + 0.4f - 1.24f * s;
        steps(f.moved(vec3(0, 0.35f, 0)), R + 0.5f, R + 0.5f, 1, 0.35f, 0.4f);
        rotunda(f, R, 20, H, cr);
        dome(f.moved(vec3(0, h + 0.4f, 0)), rr * 1.012f, 24, 0.9f);
        ring(f.o + UP * (h + 0.85f), f.x, f.z, rr * 1.07f, 40, 0.5f, 0.5f);
        for (int i = 0; i < 10; i++) { const float a = TAU * i / 10; lamp(f.at(vec3((rr + 0.7f) * std::cos(a), 0.5f * H, (rr + 0.7f) * std::sin(a)))); }
        if (front) {
            const Fr g = facing(f.o + f.x * (-r.side * (R - 0.6f)), f.x * -r.side);
            porch(g, 4, 2.3f, 1.9f, 1.f, H + 0.05f, cr);
        }
        layer = 1;
        statue(facing(f.o + UP * (h + 0.4f + rr + (front ? 1.9f : 0.1f)), f.x * -r.side), 0.3f, 2.4f);
    }

    // A length of broken wall: the front of a small treasury, its porch on the way.
    void treasury(const Ruin& r) {
        ground = r.f.o.y;
        layer = 0;
        const float half = std::max(r.a, 1.75f), H = 4.3f;
        const Fr g = facing(r.f.o, r.f.x * -r.side);
        slab(g.moved(vec3(0, 0.5f * H, -2.1f)), half, 0.5f * H, 2.4f, 0.55f);
        const float dw = 0.55f;
        line(g.at(vec3(-dw, 0, 0.32f)), g.at(vec3(-dw * 0.9f, 2.9f, 0.32f)), 0.6f, 1.f);
        line(g.at(vec3(dw, 0, 0.32f)), g.at(vec3(dw * 0.9f, 2.9f, 0.32f)), 0.6f, 1.f);
        line(g.at(vec3(-dw, 2.9f, 0.32f)), g.at(vec3(dw, 2.9f, 0.32f)), 0.6f, 1.f);
        porch(g, 4, half - 0.1f, 1.2f, 4.2f, H, 0.24f);
    }
    void house(const Ruin& r) {
        ground = r.f.o.y;
        layer = 0;
        const Fr g = facing(r.f.o + r.f.x * r.a, r.f.x);
        const float H = std::max(r.b, 3.2f) + 0.1f;
        slab(g.moved(vec3(0, 0.5f * H, -r.a)), r.c, 0.5f * H, r.a, 0.6f);
        porch(g, 4, r.c, 1.35f, 2.f * r.a, H, 0.24f);
    }
    void votive(const Ruin& r) {
        const float cr = r.a > 0.f ? 0.45f : 0.42f;
        const Fr f = facing(r.f.o, sc.station(r.frac).x * -r.side);
        ground = f.o.y;
        layer = 0;
        steps(f.moved(vec3(0, 0.7f, 0)), 1.15f, 1.15f, 3, 0.3f, 0.35f);
        column(f.moved(vec3(0, 0.7f, 0)), 7.9f, cr);
        statue(f.moved(vec3(0, 8.6f, 0)), 0.35f, 2.5f);
    }

    // The wreck afloat again: its mast whole, the yard, the sail full, the stays.
    void ship(const Fr& f, bool hull) {
        ground = -20.f;
        const vec3 foot = f.at(vec3(0, 0.4f, 1.04f)), head = f.at(vec3(0, 11.2f, 0.4f));
        outline(foot, 0.14f, head, 0.08f, 0.9f, 1.f);
        const vec3 y0 = f.at(vec3(-4.6f, 9.6f, 0.75f)), y1 = f.at(vec3(4.6f, 9.6f, 0.75f));
        outline(y0, 0.05f, y1, 0.05f, 0.8f, 0.6f);
        const int NX = 8, NY = 7;
        auto sp = [&](int i, int j) {
            const float u = -1.f + 2.f * i / NX, v = (float)j / NY;
            return f.at(vec3(u * (4.4f - 0.5f * v), 9.5f - 6.4f * v + 0.45f * u * u * v, 0.8f + 2.f * (1.f - 0.7f * u * u) * std::sin(PI * std::pow(v, 0.8f) * 0.9f)));
        };
        // (its outline and two seams; it hides nothing behind it)
        for (int i : {0, 3, 5, NX}) for (int j = 0; j < NY; j++) line(sp(i, j), sp(i, j + 1), i == 0 || i == NX ? 1.f : 0.3f, 2.f);
        for (int i = 0; i < NX; i++) line(sp(i, NY), sp(i + 1, NY), 1.f, 2.f);
        const vec3 bow = f.at(vec3(0, 2.3f, 6.6f)), stern = f.at(vec3(0, 1.6f, -6.4f));
        line(head, bow, 0.6f, 1.5f);
        line(head, stern, 0.6f, 1.5f);
        // the rail all round, the stern's curl
        vec3 pl, pr, dl, dr;
        const int N = 18;
        for (int k = 0; k <= N; k++) {
            const float t = (float)k / N;
            float sx = t < 0.55f ? 1.f : 1.f - 0.97f * std::pow((t - 0.55f) / 0.45f, 1.6f);
            if (t < 0.1f) sx *= 0.9f + t;
            const float y = 1.5f + 0.55f * t * t + 0.55f, z = (t - 0.5f) * 13.f, x = 2.1f * sx;
            const vec3 l = f.at(vec3(-x, y, z)), rr = f.at(vec3(x, y, z)), l0 = f.at(vec3(-x, y - 0.55f, z)), r0 = f.at(vec3(x, y - 0.55f, z));
            line(l0, l, 0.4f, 0.7f);
            line(r0, rr, 0.4f, 0.7f);
            if (k) {
                line(pl, l, 0.9f, 1.f, (k - 1) * 0.72f, k * 0.72f); line(pr, rr, 0.9f, 1.f, (k - 1) * 0.72f, k * 0.72f);
                if (hull) {
                    // (a ship of the ghost alone: its strakes under the rail)
                    for (int m = 0; m < 4; m++) {
                        auto st = [&](float xx, float yy, float zz, float sg) { const float a = 0.33f * m; return f.at(vec3(sg * xx * std::cos(a * 1.1f), yy - 0.55f - 2.6f * std::sin(a * 1.1f), zz)); };
                        const float t0 = (float)(k - 1) / N;
                        float s0 = t0 < 0.55f ? 1.f : 1.f - 0.97f * std::pow((t0 - 0.55f) / 0.45f, 1.6f);
                        if (t0 < 0.1f) s0 *= 0.9f + t0;
                        const float yp = 1.5f + 0.55f * t0 * t0 + 0.55f, zp = (t0 - 0.5f) * 13.f;
                        for (float sg : {-1.f, 1.f}) line(st(2.1f * s0, yp, zp, sg), st(x, y, z, sg), m ? 0.4f : 0.7f, 0.6f);
                    }
                    quad(dl, l0, f.at(vec3(0, -1.2f, z)), f.at(vec3(0, -1.2f, z - 0.72f)));
                    quad(dr, r0, f.at(vec3(0, -1.2f, z)), f.at(vec3(0, -1.2f, z - 0.72f)));
                }
            }
            pl = l; pr = rr; dl = l0; dr = r0;
        }
        vec3 p = stern;
        for (int i = 1; i <= 8; i++) {
            const float a = i / 8.f * 2.4f;
            const vec3 q = f.at(vec3(0, 1.6f + 1.6f * std::sin(a * 0.75f), -6.4f - 1.3f * std::sin(a) + 0.5f * (a > 1.6f ? a - 1.6f : 0.f)));
            line(p, q, 0.9f, 1.f);
            p = q;
        }
        layer = 0;
        lamp(p);
    }

    // The stepped mound: steps up its front, and on its terrace the temple they led to.
    void mound(const Ruin& r) {
        const Fr& f = r.f;
        ground = f.o.y;
        layer = 0;
        for (int i = 0; i < 3; i++) cornice(f.moved(vec3(0, 1.5f * (i + 1) - 0.38f, 0)), 7.5f - 1.15f * i, 7.5f - 1.15f * i, 0.7f, 0.75f);
        const Fr g = facing(f.o + UP * 4.5f, f.x * -r.side);
        flight(g.moved(vec3(0, 0, 5.2f)), 2.0f, 4.5f, 5.0f);
        temple(g, 6, 6, 1.74f, 6.4f, 0.31f, 1);
        layer = 1;
        for (float s : {-1.f, 1.f}) statue(g.moved(vec3(s * 3.1f, -4.5f, 10.2f)), 1.4f, 2.8f);
    }
    void tholos(const Ruin& r) {
        const Fr& f = r.f;
        ground = f.o.y;
        layer = 0;
        for (int i = 0; i < 3; i++) {
            ring(f.o + UP * (0.7f - 0.3f * (i + 1) + 0.3f), f.x, f.z, 5.0f + 0.55f * i, 40, 0.6f, 0.6f);
            tube(f, 5.0f + 0.55f * i, 5.0f + 0.55f * i, -1.f, 0.7f - 0.3f * i, 32);
        }
        for (int i = 0; i < 10; i++) { const float a = TAU * i / 10; column(f.moved(vec3(std::cos(a) * r.a, 0.7f, std::sin(a) * r.a)), r.b + 0.3f, 0.42f); }
        bands(f.moved(vec3(0, 6.2f, 0)), 4.2f, 0.62f);
        dome(f.moved(vec3(0, 6.97f, 0)), 4.6f, 28, 0.9f);
        for (int i = 0; i < 20; i++) { const float a = TAU * i / 20; const vec3 d = f.x * std::cos(a) + f.z * std::sin(a); palmette(f.o + d * 4.7f + UP * 6.97f, cross(UP, d), 0.4f); }
        slab(f.moved(vec3(0, 1.3f, 0)), 0.7f, 0.6f, 0.7f, 0.5f);
        lamp(f.at(vec3(0, 2.4f, 0)));
        layer = 1;
        statue(facing(f.o + UP * 11.5f, f.x * -r.side), 0.4f, 2.6f);
    }

    // ---- beyond the ruins: a few great monuments, each with room around it
    Fr place(float frac, float x, float yaw, float hx, float hz, float sink = 0.4f) const {
        Fr f = sc.station(frac).moved(vec3(x, 0, 0));
        f.z = f.z * -1.f; // (its front to whoever comes)
        f.x = f.x * -1.f;
        f = f.rotY(yaw);
        f.o.y = low(f, hx, hz) - sink;
        return f;
    }
    void hill(float frac, float x, float yaw, int nx, int nz, float sp, float H, float r, float up) {
        const float W = 0.5f * (nx - 1) * sp, Z = 0.5f * (nz - 1) * sp;
        Fr f = place(frac, x, yaw, W + 3, Z + 3);
        ground = f.o.y;
        layer = 0;
        // a terrace with niches, the way up
        const float h = up;
        if (h > 0.f) {
            slab(f.moved(vec3(0, 0.5f * h, 0)), W + 3.4f, 0.5f * h, Z + 3.4f, 0.8f);
            cornice(f.moved(vec3(0, h - 0.4f, 0)), W + 3.4f, Z + 3.4f, 0.9f, 0.9f);
            const int n = (int)((Z + 3.4f) / 1.5f);
            for (float s : {-1.f, 1.f})
                for (int i = 0; i < n; i++) {
                    const float z = -(Z + 3.4f) + (i + 0.5f) * 2.f * (Z + 3.4f) / n, xx = s * (W + 3.45f), y = 0.5f * h;
                    vec3 p = f.at(vec3(xx, 0, z - 0.7f));
                    for (int k = 0; k <= 8; k++) { const float a = PI * k / 8; const vec3 q = f.at(vec3(xx, y + 0.7f * std::sin(a), z - 0.7f * std::cos(a))); line(p, q, 0.45f, 1.1f); p = q; }
                    line(p, f.at(vec3(xx, 0, z + 0.7f)), 0.45f, 1.1f);
                }
            flight(f.moved(vec3(0, h, Z + 3.4f)), 0.62f * W, h, h * 1.7f);
        }
        temple(f.moved(vec3(0, h, 0)), nx, nz, sp, H, r, 3);
    }
    // a long portico on two floors
    void stoa(float frac, float x, float yaw, int n, float sp) {
        const float W = 0.5f * (n - 1) * sp;
        Fr f = place(frac, x, yaw, W, 3.f);
        ground = f.o.y;
        layer = 0;
        steps(f.moved(vec3(0, 0.9f, 0)), W + 0.8f, 3.4f, 3, 0.3f, 0.45f);
        float y = 0.9f;
        const float H[2] = {4.6f, 3.4f}, R[2] = {0.3f, 0.22f};
        for (int fl = 0; fl < 2; fl++) {
            for (int i = 0; i < n; i++) column(f.moved(vec3(-W + i * sp, y, 2.9f)), H[fl], R[fl]);
            y += H[fl];
            entablature(f.moved(vec3(0, y, 0)), W + 0.4f, 3.2f, R[fl] / 0.42f);
            y += 1.24f * R[fl] / 0.42f;
            for (int i = 1; i < n; i += 3) lamp(f.at(vec3(-W + (i + 0.5f) * sp, y - 0.6f * H[fl], 1.f)));
        }
        slab(f.moved(vec3(0, 0.5f * y, -1.6f)), W + 0.2f, 0.5f * y, 1.6f, 0.4f);
        const vec3 a = f.at(vec3(-W - 0.6f, y, 3.5f)), b = f.at(vec3(W + 0.6f, y, 3.5f)), c = f.at(vec3(W + 0.6f, y + 1.3f, 0)), d = f.at(vec3(-W - 0.6f, y + 1.3f, 0));
        quad(a, b, c, d);
        line(d, c, 0.9f, 1.5f);
        for (int i = 0; i <= 2 * n; i++) line(lerp(a, b, i / (2.f * n)), lerp(d, c, i / (2.f * n)), 0.22f, 0.6f);
    }
    void lighthouse(float frac, float x) {
        const Fr f = place(frac, x, 0.35f, 6.f, 6.f);
        ground = f.o.y;
        layer = 0;
        slab(f.moved(vec3(0, 0.9f, 0)), 5.6f, 0.9f, 5.6f, 0.8f);
        cornice(f.moved(vec3(0, 1.8f, 0)), 5.6f, 5.6f, 0.8f, 0.8f);
        const Fr a = f.moved(vec3(0, 2.2f, 0));
        const float h1 = 9.f, w0 = 2.9f, w1 = 2.4f;
        for (int i = 0; i < 4; i++) {
            const float sx[4] = {-1, 1, 1, -1}, sz[4] = {-1, -1, 1, 1};
            const int j = (i + 1) % 4;
            const vec3 p = a.at(vec3(sx[i] * w0, 0, sz[i] * w0)), q = a.at(vec3(sx[j] * w0, 0, sz[j] * w0)), p1 = a.at(vec3(sx[i] * w1, h1, sz[i] * w1)), q1 = a.at(vec3(sx[j] * w1, h1, sz[j] * w1));
            line(p, p1, 1.f, 3.f);
            quad(p, q, q1, p1);
            for (int k = 1; k < 5; k++) for (int m = 1; m < 4; m++) {
                const float u = k / 5.f, v = m / 4.f;
                const vec3 c = lerp(lerp(p, q, v), lerp(p1, q1, v), u), X = normalize(q - p) * 0.22f, Y = UP * 0.7f;
                line(c - X, c - X + Y, 0.45f, 0.5f); line(c + X, c + X + Y, 0.45f, 0.5f); line(c - X + Y, c + X + Y, 0.45f, 0.5f);
            }
        }
        entablature(a.moved(vec3(0, h1, 0)), w1 + 0.1f, w1 + 0.1f, 0.6f);
        const Fr b = a.moved(vec3(0, h1 + 0.75f, 0));
        for (int i = 0; i < 8; i++) {
            const float t = TAU * (i + 0.5f) / 8, t2 = TAU * (i + 1.5f) / 8;
            const vec3 p = b.at(vec3(1.7f * std::cos(t), 0, 1.7f * std::sin(t))), q = b.at(vec3(1.7f * std::cos(t2), 0, 1.7f * std::sin(t2)));
            line(p, p + UP * 4.f, 0.8f, 1.2f);
            quad(p, q, q + UP * 4.f, p + UP * 4.f);
        }
        bands(b.moved(vec3(0, 4.f, 0)), 1.6f, 0.45f);
        const Fr c = b.moved(vec3(0, 4.55f, 0));
        rotunda(c, 1.05f, 8, 2.2f, 0.13f);
        dome(c.moved(vec3(0, 2.6f, 0)), 1.2f, 10, 0.8f);
        for (int i = 0; i < 4; i++) lamp(c.at(vec3(0, 1.1f, 0)));
        layer = 1;
        statue(c.moved(vec3(0, 3.8f, 0)), 0.1f, 1.8f);
    }

    void build() {
        for (float s : {-1.f, 1.f}) {
            std::vector<const Ruin*> row;
            for (const Ruin& r : sc.ruins) if (r.kind == R_COLUMN && r.side == s) row.push_back(&r);
            avenue(row, s);
        }
        for (const Ruin& r : sc.ruins) switch (r.kind) {
            case R_TOWER: tower(r); break;
            case R_OBELISK: obelisk(r); break;
            case R_ARCH: if (r.broken) gate(r); else aqueduct(r); break;
            case R_DOME: rounddome(r, true); break;
            case R_HEART: rounddome(r, false); break;
            case R_WALL: treasury(r); break;
            case R_FALLEN: votive(r); break;
            case R_WRECK: layer = 10; dim = 0.75f; ship(r.f, false); dim = 1.f; break;
            case R_PYRAMID: mound(r); break;
            case R_HOUSE: house(r); break;
            case R_ROUND: tholos(r); break;
            default: break;
        }
        hill(0.115f, -27.f, -0.55f, 6, 11, 2.0f, 6.2f, 0.36f, 1.6f);
        hill(0.235f, -30.f, -0.5f, 6, 9, 2.3f, 7.2f, 0.42f, 2.8f);
        lighthouse(0.55f, -27.f);
        stoa(0.47f, -24.f, -0.9f, 13, 1.9f);
        stoa(0.735f, -25.f, -1.1f, 15, 1.9f);
        hill(0.90f, -28.f, -0.6f, 6, 10, 2.1f, 6.6f, 0.38f, 2.f);
        hill(0.02f, -27.f, -0.7f, 4, 7, 2.0f, 5.4f, 0.33f, 1.2f);
        // a second ship at its mooring
        Fr m = sc.station(0.505f).moved(vec3(-15.f, 0, 4.f)).rotY(0.5f);
        m.o.y = low(m, 3, 6) + 1.6f;
        ship(m, true);
    }
};

} // namespace

// =====================================================================================================
// Its life
// =====================================================================================================

void AncientCity::update(float dt, double beat, float spb, const MusicState& music, bool playing) {
    const bool on = music.inDrop && playing;
    beat_ = beat;
    spb_ = spb;
    if (on && !on_) {
        // (another drop before the last one's city is gone: what stands stays, the rest comes back)
        const bool still = k_ > 0.05f;
        if (!still) { back_ = 1e3f; beat0_ = std::floor(beat + 0.5); }
        since_ = still ? 9.f : 0.f;
    }
    if (!on && on_) out_ = 0.f;
    on_ = on;
    since_ += dt;
    if (on_) {
        k_ += (1.f - k_) * (1.f - std::exp(-dt / 0.045f));
        back_ = std::min(1e3f, back_ + 170.f * dt);
        front_ = std::min({400.f, back_, 6.f + 170.f * since_});
    } else if (k_ > 0.f) {
        // it goes from the far to the near
        out_ += dt;
        const float u = saturate(out_ / 1.5f);
        back_ = std::min(back_, 110.f * (1.f - u) * (1.f - u));
        front_ = std::min(front_, back_);
        k_ = std::min(k_, 1.f - smoothstepf(0.75f, 1.f, u));
    }
    // the ping a little before the hit, one with it, then one a bar
    const float LEAD = 1.4f;
    const double bt = std::max(0.0, beat - beat0_);
    if (on_) {
        const float bar = (float)std::fmod(bt, 4.0) * spb;
        ring_ = bt < 4.0 ? 10.f + 170.f * bar : 58.f * bar;
        ringK_ = 0.65f * saturate(bar / 0.08f) * std::exp(-bar / 1.1f);
    } else if (playing && music.hasSong && music.toDrop > 0.f && music.toDrop < LEAD) {
        const float u = 1.f - music.toDrop / LEAD;
        ring_ = 3.f + 85.f * u * u * (1.6f - 0.6f * u);
        ringK_ = 0.9f * smoothstepf(0.f, 0.15f, u);
    } else {
        ringK_ = approach(ringK_, 0.f, 6.f, dt);
        if (ringK_ < 0.002f) ringK_ = 0.f;
    }
    // the eye raised to it, on a critically damped spring
    const int n = std::max(1, (int)std::ceil(dt * 120.f));
    for (int i = 0; i < n; i++) {
        pitchV_ += (2.56f * ((on_ ? 0.06f : 0.f) - pitch_) - 3.2f * pitchV_) * (dt / n);
        pitch_ += pitchV_ * (dt / n);
    }
    const float bp = (float)(bt - std::floor(bt));
    light_ = k_ * (0.55f + 0.9f * std::exp(-bp * 3.5f) * saturate(bp / 0.06f));
}

// =====================================================================================================
// Drawing
// =====================================================================================================

AncientCity::~AncientCity() {
    for (GLuint p : {lineProg_, faceProg_, lampProg_}) if (p) glDeleteProgram(p);
    for (GLuint v : {lineVao_, faceVao_, lampVao_}) if (v) glDeleteVertexArrays(1, &v);
    for (GLuint b : {lineVbo_, quad_, faceVbo_, faceIbo_, lampVbo_}) if (b) glDeleteBuffers(1, &b);
}

void AncientCity::init(const Scene& scene) {
    City c(scene);
    c.build();
    lineCount_ = (GLsizei)c.lines.size();
    faceCount_ = (GLsizei)c.idx.size();
    lampCount_ = (GLsizei)c.lamps.size();
    auto make = [&](const char* vs, const char* fs, const char* name) {
        const std::string v = std::string("#version 330 core\n") + STANDING + vs;
        const std::string f = sonar_shaders::withCommon("#version 330 core\n", true) + STANDING + fs;
        return ugl::program(v.c_str(), f.c_str(), name);
    };
    lineProg_ = make(LINE_VS, LINE_FS, "sonar ancient lines");
    faceProg_ = make(FACE_VS, FACE_FS, "sonar ancient faces");
    lampProg_ = make(LAMP_VS, LAMP_FS, "sonar ancient lamps");
    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quad_);
    glGenVertexArrays(1, &lineVao_);
    glGenBuffers(1, &lineVbo_);
    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(c.lines.size() * sizeof(Line)), c.lines.data(), GL_STATIC_DRAW);
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Line), (void*)(size_t)(16 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glGenVertexArrays(1, &faceVao_);
    glGenBuffers(1, &faceVbo_);
    glGenBuffers(1, &faceIbo_);
    glBindVertexArray(faceVao_);
    glBindBuffer(GL_ARRAY_BUFFER, faceVbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(c.verts.size() * sizeof(Face)), c.verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, faceIbo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(c.idx.size() * 4), c.idx.data(), GL_STATIC_DRAW);
    for (int i = 0; i < 3; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, i == 2 ? 2 : 3, GL_FLOAT, GL_FALSE, sizeof(Face), (void*)(size_t)(12 * i));
    }
    glGenVertexArrays(1, &lampVao_);
    glGenBuffers(1, &lampVbo_);
    glBindVertexArray(lampVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lampVbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(c.lamps.size() * sizeof(LampAt)), c.lamps.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(LampAt), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(LampAt), (void*)16);
    glBindVertexArray(0);
}

void AncientCity::mesh(GLuint p) const {
    set1f(p, "uCityK", k_);
    set1f(p, "uFront", front_);
    set1f(p, "uRing", ring_);
    set1f(p, "uRingK", ringK_);
}

void AncientCity::draw(const View& v) const {
    const double bt = std::max(0.0, beat_ - beat0_);
    const float bp = (float)(bt - std::floor(bt)), reach = 60.f * spb_;
    auto use = [&](GLuint p) {
        glUseProgram(p);
        v.world(p);
        setMat(p, "uWVP", v.wvp);
        set3f(p, "uEye", v.cam);
        set1f(p, "uFocal", v.focal);
        set1f(p, "uBeat", (float)bt);
        set1f(p, "uSince", since_);
        set1f(p, "uWave", ring_);
        set1f(p, "uWaveK", on_ ? ringK_ : 0.f);
        set1f(p, "uBack", back_);
        set1f(p, "uRun", 6.5f * ((float)std::fmod(std::floor(bt), 1024.0) + smoothstepf(0.f, 0.85f, std::sqrt(bp))));
        set3f(p, "uBars", vec3((float)(bt - 4.0), (float)(bt - 8.0), (float)(bt - 12.0)) * reach);
        set3f(p, "uTint", v.tint);
        set1f(p, "uFade", v.fade * std::min(1.f, 2.f * k_));
        ugl::set2f(p, "uHalf", v.half.x, v.half.y);
        set1f(p, "uScale", v.half.y / 360.f);
    };
    // the faces: their depth, a hair behind the stone they are drawn on, then their breath of light
    use(faceProg_);
    glBindVertexArray(faceVao_);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.f, 2.f);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDrawElements(GL_TRIANGLES, faceCount_, GL_UNSIGNED_INT, nullptr);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE); // (its alpha is the stack's)
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_EQUAL);
    glDrawElements(GL_TRIANGLES, faceCount_, GL_UNSIGNED_INT, nullptr);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthFunc(GL_LEQUAL);
    glBlendEquation(GL_MAX); // (lines that meet do not add up)
    use(lineProg_);
    glBindVertexArray(lineVao_);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, lineCount_);
    glBlendEquation(GL_FUNC_ADD);
    use(lampProg_);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glBindVertexArray(lampVao_);
    glDrawArrays(GL_POINTS, 0, lampCount_);
    glDisable(GL_PROGRAM_POINT_SIZE);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}
