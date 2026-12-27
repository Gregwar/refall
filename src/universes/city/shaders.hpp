#pragma once
// CITY: its shaders (see city.cpp). The towers are plain boxes; their stone, their glass, their rooms and
// what is lit in them are drawn here.

namespace city {

// ---- Shared: noise, the night, its haze.
inline const char* COMMON = R"(#version 330 core
uniform vec3 uEye, uAmb, uMoon, uMoonDir, uGlowA, uGlowB, uHazeLow, uHazeHigh, uSkyTop, uSkyMid, uSkyHor, uDisc;
uniform vec4 uDiscAt;
uniform float uTime, uHazeK, uMist, uGround, uBeat, uStars, uCloud, uSnow, uWet;
float hash1(float n) { return fract(sin(n * 12.9898) * 43758.5453); }
float hash2(vec2 p) { p = fract(p * vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float hash3(vec3 p) { return hash2(vec2(hash2(p.xy + 17.3) * 311.7, p.z * 7.13 + 3.1)); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash2(i), hash2(i + vec2(1, 0)), f.x), mix(hash2(i + vec2(0, 1)), hash2(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) { return noise(p) * 0.5 + noise(p * 2.07 + 7.1) * 0.28 + noise(p * 4.3 + 3.7) * 0.15 + noise(p * 8.9) * 0.07; }
float cov(float d, float px) { return clamp(0.5 - d / px, 0.0, 1.0); }
float box2(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
vec3 sky(vec3 d) {
    vec3 c = mix(uSkyHor, uSkyMid, smoothstep(-0.02, 0.12, d.y));
    c = mix(c, uSkyTop, smoothstep(0.07, 0.30, d.y));
    float s = max(0.0, dot(d, uDiscAt.xyz));
    return c + uDisc * step(0.001, uDiscAt.w) * 0.010 * pow(s, 400.0);
}
vec3 haze(vec3 c, vec3 w) {
    float l = length(w - uEye), h = w.y - uGround;
    vec3 hz = mix(uHazeLow, uHazeHigh, smoothstep(2.0, 42.0, h));
    float f = 1.0 - exp(-pow(max(0.0, l - 36.0) * uHazeK, 1.15));
    f = 1.0 - (1.0 - f) * exp(-max(0.0, l - 34.0) * uMist * exp(-max(0.0, h) / 9.0));
    return mix(c, hz, clamp(f, 0.0, 1.0));
}
)";

// ---- A room behind a window, and the window itself: its reveal, its frame, its glass. The board's cells, the previews
// and the nearest towers all come from here.
inline const char* WINDOW = R"(
const vec2 HALF_STONE = vec2(0.42, 0.415), HALF_GLASS = vec2(0.462, 0.44); // a window's half size, in a bay one unit wide
const vec2 LAMPS = vec2(-13.3, 3.35); // the avenue's middle, its lamps either side
struct Win { vec3 light; float on; float ghost; vec3 ghostC; }; // the light of its room (a color), how much it is on
// The board's cells, to the pixel: nothing of a lit window may show outside its opening, not even half a pixel. uGrid:
// board units to pixels (scale, offset; x, y).
uniform vec4 uGrid;
vec2 toPx(vec2 p) { return floor(p * uGrid.xz + uGrid.yw + 0.5); }
bool within(vec2 lo, vec2 hi) { return gl_FragCoord.x > lo.x && gl_FragCoord.x < hi.x && gl_FragCoord.y > lo.y && gl_FragCoord.y < hi.y; }
// a window's casing and its bars (x, y: 1 there), whole pixels of the opening lo..hi, n wide
vec2 frameAt(vec2 lo, vec2 hi, float n) {
    vec2 f = gl_FragCoord.xy, e = min(f - lo, hi - f), at = floor(mix(lo, hi, vec2(0.5, 0.71)) - 0.5 * n + 0.5);
    float b = max(step(at.x, f.x) * step(f.x, at.x + n), step(at.y, f.y) * step(f.y, at.y + n));
    return vec2(step(min(e.x, e.y), n), b);
}
uniform float uExposure, uSat;
vec3 tone(vec3 c) { // as the picture's end (FINAL_FS): what is drawn over it, at the full resolution, with no bloom
    c *= uExposure;
    c = c * (1.0 + c / 9.0) / (1.0 + c * 0.62) * 1.12;
    return pow(max(vec3(0.0), mix(vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))), c, uSat)), vec3(1.0 / 2.2));
}
// p in the bay (-0.5..0.5, the floor's middle at 0), v the view (z = -1), h the half opening, id its own number; fm: its
// casing and bars (frameAt), or -1: worked out here, smooth (the other towers)
vec3 window(vec2 p, vec3 v, vec2 h, float px, Win w, vec3 stone, vec3 steel, vec3 id, float fine, vec2 fm) {
    const float DEEP = 1.15;
    bool sharp = fm.x >= 0.0, flush = sharp && w.on > 0.0; // (a lit one: its glass flush with the wall, its edge the block's)
    float REVEAL = flush ? 0.001 : 0.17;
    vec3 L = w.light * w.on;
    float r0 = hash3(id), r1 = hash3(id + 5.1), r2 = hash3(id + 9.7);
    // the reveal: where the look meets the opening's own sides before the glass
    float tx = (v.x > 0.0 ? h.x - p.x : -h.x - p.x) / (abs(v.x) < 1e-4 ? 1e-4 : v.x);
    float ty = (v.y > 0.0 ? h.y - p.y : -h.y - p.y) / (abs(v.y) < 1e-4 ? 1e-4 : v.y);
    float t = min(tx, ty);
    vec2 g = p + v.xy * REVEAL; // on the glass
    vec3 sideC = stone * (tx < ty ? 0.75 : v.y > 0.0 ? 0.45 : 1.15);
    vec3 side = sideC + L * (tx < ty ? 0.34 : v.y > 0.0 ? 0.24 : 0.62) * (0.35 + 0.65 * smoothstep(0.0, REVEAL, t));
    // the room
    vec3 o = vec3(g, 0.0);
    float X = 0.5, Y0 = -0.47, Y1 = 0.45;
    float rx = (v.x > 0.0 ? X - g.x : -X - g.x) / (abs(v.x) < 1e-4 ? 1e-4 : v.x);
    float ry = (v.y > 0.0 ? Y1 - g.y : Y0 - g.y) / (abs(v.y) < 1e-4 ? 1e-4 : v.y);
    float rt = min(DEEP, min(rx, ry));
    vec3 q = vec3(g + v.xy * rt, -rt);
    float a; // how pale the surface
    if (rt == ry) a = v.y > 0.0 ? 1.12 : 0.36;
    else if (rt == rx) a = 0.56;
    else {
        a = 0.96;
        float pic = box2(q.xy - vec2(0.22 * (r1 - 0.5), 0.10), vec2(0.13, 0.09));
        a = mix(a, r0 < 0.33 ? 0.55 : a, cov(pic, px));
        a = mix(a, 0.62, cov(q.y + 0.20, px) * step(0.33, r0)); // a wainscot, or a counter
    }
    vec3 lamp = vec3(0.0, Y1 - 0.05, -0.50);
    float d2 = dot(q - lamp, q - lamp);
    float lum = sharp ? (0.25 + 0.75 * a) * (0.34 + 1.20 / (1.0 + 3.8 * d2)) : a * (0.34 + 1.12 / (1.0 + 3.4 * d2)); // (the board's: light first, the room's shapes after)
    vec3 lit = mix(L * lum, vec3(dot(L, vec3(0.33))) * lum * 1.1, sharp ? 0.22 * smoothstep(0.5, 1.4, lum) : 0.10); // (paler near its lamp)
    vec3 dark = vec3(0.0);
    // what stands in it, against the light
    vec2 f = g + v.xy * 0.62;
    if (rt > 0.62) {
        float d = 9.0;
        if (r2 < 0.16) { // someone
            vec2 m = f - vec2(-0.08 + 0.16 * r0, 0.0);
            d = min(length(m - vec2(0.0, 0.02)) - 0.058, box2(m - vec2(0.0, -0.17), vec2(0.075 - 0.03 * smoothstep(0.0, -0.3, m.y), 0.10)) - 0.025);
            d = min(d, box2(m - vec2(0.0, -0.36), vec2(0.045, 0.12)) - 0.01);
        }
        else if (r2 < 0.40) d = min(box2(f - vec2(0.10, -0.30), vec2(0.20, 0.022)), min(box2(f - vec2(0.10, -0.17), vec2(0.085, 0.06)), box2(f - vec2(0.10, -0.39), vec2(0.015, 0.09)))); // a desk
        else if (r2 < 0.55) d = min(length((f - vec2(0.22, -0.14)) * vec2(1.25, 1.0)) - 0.13, box2(f - vec2(0.22, -0.38), vec2(0.05, 0.09))); // a plant
        else if (r2 < 0.68) d = box2(f - vec2(-0.24, -0.14), vec2(0.11, 0.33)); // shelves
        lit = mix(lit, L * 0.13, cov(d, px) * fine);
    }
    // the ceiling's light
    vec2 c = g + v.xy * 0.50;
    if (rt > 0.45) lit += (L * 0.75 + vec3(0.35) * w.on) * cov(box2(c - vec2(0.0, Y1 - 0.055), vec2(0.21, 0.022)), px) * 1.3;
    if (sharp) { // the lamp itself, white, its colour in the walls
        vec2 k = c - vec2(0.0, Y1 - 0.10);
        lit = mix(lit, (L * 0.35 + vec3(1.0, 0.93, 0.82) * 1.25 * dot(L, vec3(0.45))), 0.25 * exp(-dot(k * vec2(0.8, 1.0), k) * 22.0) * step(0.3, rt));
    }
    // blinds let down a little way
    float blind = r1 < 0.55 ? h.y * (0.30 + 0.8 * r0) : 0.0, by = h.y - g.y;
    float slat = 0.80 + 0.20 * smoothstep(0.25, 0.5, abs(fract(by * 15.0) - 0.5)) * smoothstep(0.05, 0.015, px);
    if (blind > 0.0) {
        float k = cov(by - blind, px);
        lit = mix(lit, L * 0.74 * slat, k);
        dark = mix(dark, steel * 0.30 * slat, k * 0.8);
    }
    // (the board's: the light thins out from the lamp to the corners of the pane, a window at night, not a tile)
    if (sharp) lit *= 1.28 - 0.82 * smoothstep(0.05, 0.70, length((g - vec2(0.0, 0.20)) * vec2(1.05, 0.95)));
    // the glass when nobody is in: the sky in it, the city's lights
    float up = g.y / h.y * 0.5 + 0.5;
    vec3 refl = mix(uGlowA * 0.07, mix(uSkyMid, uSkyHor, 0.18) * 0.42, smoothstep(0.0, 1.0, up + 0.25 * (r0 - 0.5)));
    vec2 b = vec2(g.x * 3.0 + v.x * 7.0 + id.x * 0.37, g.y * 4.0 + id.y * 0.61);
    refl += uGlowA * 0.30 * smoothstep(0.80, 1.0, hash2(floor(b * 2.0))) * smoothstep(0.30, 0.05, length(fract(b * 2.0) - 0.5)) * (1.0 - up);
    float sheen = smoothstep(0.10, 0.0, abs(g.x * 0.8 + g.y - 0.25 - 0.3 * (r2 - 0.5)) - 0.05); // a pale slant across the pane
    refl += uSkyHor * 0.10 * sheen;
    dark += refl + vec3(lum) * uAmb * 0.30;
    vec3 inside = mix(dark, lit, clamp(w.on * 1.4, 0.0, 1.0)) + w.ghostC * w.ghost * 0.10;
    // the frame: a stile, a transom, the casing
    float fr = min(abs(g.x), abs(g.y - h.y * 0.42)) - 0.016;
    float cas = min(h.x - abs(g.x), h.y - abs(g.y)) - 0.035;
    if (flush) return fm.x > 0.5 ? L * 0.80 : fm.y > 0.5 ? L * 0.40 : inside;
    float fk = sharp ? 0.0 : max(cov(fr, px) * 0.85 * fine, cov(cas, px));
    inside = mix(inside, steel * 0.55 + L * 0.30, fk);
    if (sharp) inside = mix(inside, steel * 0.55, max(fm.y * 0.85, cov(cas, px)));
    float open = cov(max(abs(g.x) - h.x, abs(g.y) - h.y), px);
    vec3 all_ = mix(side, inside, open);
    return sharp && w.ghost > 0.5 && fm.x > 0.5 ? w.ghostC : all_;
}
)";

// ---- The towers, and all that is built: one instanced vertex shader. A tower can wring itself: its floors turn about
// its middle, the higher the more.
inline const char* THING_VS = R"(
layout(location = 0) in vec3 aP;
layout(location = 1) in vec3 aN;
layout(location = 2) in vec4 a0; // foot (its middle), yaw
layout(location = 3) in vec4 a1; // half width, height, half depth, seed
layout(location = 4) in vec4 a2; // color, kind
layout(location = 5) in vec4 a3; // style, share of lit windows, -, its first floor
layout(location = 6) in vec4 a4; // twist, the tower's foot, its height, how far its edges are lit
layout(location = 7) in vec4 a5; // the tower's axis (x, z), -, light
uniform mat4 uVP;
uniform float uMirror;
#ifdef FIRST
invariant gl_Position;
#endif
out vec3 vL, vN, vW, vV;
flat out vec3 vNL;
flat out vec4 v1, v2, v3, v4, v5;
void main() {
    vec3 p = aP * vec3(a1.x, a1.y, a1.z);
    float c = cos(a0.w), s = sin(a0.w);
    vec3 w = vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z) + a0.xyz;
    vec3 n = normalize(aN / max(vec3(1e-3), vec3(a1.x, a1.y, a1.z)));
    n = vec3(c * n.x + s * n.z, n.y, -s * n.x + c * n.z);
    float up = clamp((w.y - a4.y) / max(1.0, a4.z), 0.0, 1.4);
    float t = a4.x * up;
    float ct = cos(t), st = sin(t);
    vec2 r = w.xz - a5.xy;
    w.xz = a5.xy + vec2(ct * r.x + st * r.y, -st * r.x + ct * r.y);
    n = vec3(ct * n.x + st * n.z, n.y, -st * n.x + ct * n.z);
    vL = aP; vNL = aN; vN = n; vW = w;
    float yaw = a0.w + t, cy = cos(yaw), sy = sin(yaw);
    vec3 v = w - uEye;
    vV = vec3(cy * v.x - sy * v.z, v.y, sy * v.x + cy * v.z);
    v1 = a1; v2 = a2; v3 = a3; v4 = a4; v5 = a5;
    if (uMirror > 0.5) w.y = 2.0 * uGround - w.y;
    gl_Position = uVP * vec4(w, 1.0);
}
)";
// (their depth alone, laid first on a console: only what shows is then shaded)
inline const char* THING_DEPTH_FS = R"(#version 330 core
#define DEPTH_ALONE
in vec3 vW;
uniform float uGround;
void main() {
#ifdef MIRROR
    if (vW.y < uGround) discard;
#endif
}
)";
inline const char* THING_FS = R"(
in vec3 vL, vN, vW, vV;
flat in vec3 vNL;
flat in vec4 v1, v2, v3, v4, v5;
out vec4 frag;
uniform vec3 uWarm[5], uSteel, uAccent;
uniform float uMirror, uChorus, uLamps;
uniform vec3 uFlood;
uniform vec4 uRise[4]; // the well's tower: cleared floors, their height, how long ago, how strong
void main() {
#ifdef MIRROR
    if (vW.y < uGround) discard;
#endif
    int kind = int(v2.w + 0.5);
    vec3 n = normalize(vN), a = v2.rgb, e = vec3(0.0);
    vec2 pf = abs(vNL.x) > 0.5 ? vec2(-vNL.x * vL.z * v1.z, vL.y * v1.y) : vec2(vNL.z * vL.x * v1.x, vL.y * v1.y);
    float px = max(1e-4, max(length(dFdx(pf)), length(dFdy(pf))) * 0.9);
    float shade = 1.0;
    if (kind == 0 && abs(vNL.y) < 0.5) {
        bool side = abs(vNL.x) > 0.5;
        float W = side ? v1.z * 2.0 : v1.x * 2.0, seed = v1.w + (side ? 13.7 : 0.0) + (vNL.x + vNL.z < 0.0 ? 5.3 : 0.0);
        int style = int(v3.x + 0.5);
        float edge = style == 1 && v5.w < 0.5 ? 0.10 : 0.40; // (the well's tower: its bays the board's columns)
        float nb = max(1.0, floor((W - 2.0 * edge) + 0.05)), bw = (W - 2.0 * edge) / nb;
        float u = (pf.x + W * 0.5 - edge) / bw, i = floor(u), y = pf.y + 0.0, f = floor(y) , q = fract(y) - 0.5;
        float fl = f + v3.w;
        bool in_ = i >= 0.0 && i < nb && !(v5.w > 0.5 && vW.y < uGround + 1.0); // (the well's tower: a plain base, no panes under the board)
        vec2 p = vec2((fract(u) - 0.5) * bw, q);
        vec2 h = style == 0 ? HALF_STONE : style == 1 ? HALF_GLASS : style == 2 ? vec2(0.34, 0.37) : vec2(bw * 0.5 - 0.004, 0.30);
        bool shop = vW.y < uGround + 1.0 && uGround > v4.y - 0.5; // on the street: shop windows, an entrance
        vec3 id = vec3(seed * 7.0, fl, i);
        // who is up: a few, here and there, each for a minute or two
        float h0 = hash3(id), turn = uTime / (50.0 + 70.0 * hash3(id + 2.0)) + 9.0 * h0, k = floor(turn), f0 = fract(turn);
        float was = step(hash3(id + 13.0 + k), v3.y), now = step(hash3(id + 14.0 + k), v3.y);
        float on = mix(was, now, smoothstep(0.0, 0.004, f0));
        // in a chorus, a few more on each beat, anywhere but in the well's tower, for two beats
        if (uChorus > 0.0 && v5.w < 0.5)
            for (int j = 0; j < 2; j++) {
                float b = floor(uBeat) - float(j), age = (fract(uBeat) + float(j)) * 0.5;
                on = max(on, step(hash3(id + vec3(b * 1.31, 5.0, b * 0.77)), 0.016) * uChorus * smoothstep(0.0, 0.06, age) * smoothstep(1.0, 0.45, age));
            }
        // lamps of every strength, a cold one now and then; often half a curtain drawn, or a blind down: no two alike, and
        // none a whole bright pane
        float r3 = hash3(id + 7.0), r4 = hash3(id + 17.0), leaf = step(0.0, p.x * (r4 < 0.3 ? 1.0 : -1.0));
        vec3 L = uWarm[int(hash3(id + 3.0) * 4.99)] * (0.28 + 1.05 * r3 * r3);
        float open_ = r4 < 0.6 ? mix(0.10, 1.0, leaf) : r4 < 0.82 ? mix(1.0, 0.12, smoothstep(-0.02 - px, -0.02 + px, p.y)) : 0.75;
        if (shop) {
            h = vec2(bw * 0.5 - 0.06, 0.42);
            on = max(on, 0.30 * step(hash3(id + 31.0), 0.22) * uLamps);
        }
        // no lamp is lit behind the HUD's columns, nor its corners: the scenery stays quiet there without being blurred
        vec3 mid = vW - (side ? vec3(0.0, p.y, -vNL.x * p.x) : vec3(vNL.z * p.x, p.y, 0.0)); // (a whole window or none)
        vec2 at = uEye.xy + (mid.xy - uEye.xy) * uEye.z / (uEye.z - mid.z);
        float ax = abs(at.x);
        on *= 1.0 - step(5.4, ax) * step(ax, 13.9 - 2.1 * step(-6.0, at.y));
        on *= 1.0 - step(at.x, -10.5) * max(step(10.4, at.y), step(at.y, -8.6));
        float fine = smoothstep(0.20, 0.05, px);
        a *= 0.90 + 0.18 * noise(pf * vec2(1.4, 0.5) + seed);
        float d = max(abs(p.x) - h.x, abs(p.y) - h.y);
        if (in_) {
            if (style == 0) { // piers of stone, dark panels between the floors
                float pier = abs(abs(p.x) - 0.5 * bw);
                a *= mix(0.62, 1.12, smoothstep(0.5 * bw - h.x + 0.01, 0.5 * bw - h.x - 0.02, pier));
                a *= 1.0 - 0.25 * cov(abs(abs(p.x) - h.x - 0.02) - 0.008, px) * fine;
            } else if (style == 1) a = mix(uSteel * 0.45, uSteel * 1.1, cov(abs(abs(p.x) - 0.5 * bw) - 0.03, px));
            else if (style == 2) {
                vec2 b = vec2(pf.x * 3.2 + 0.5 * mod(floor(pf.y * 9.0), 2.0), pf.y * 9.0);
                a *= 0.86 + 0.24 * hash2(floor(b)) * smoothstep(0.08, 0.02, px);
                a = mix(a, a * 1.7 + 0.02, cov(max(abs(p.x) - h.x - 0.06, abs(p.y + h.y + 0.05) - 0.03), px)); // sills
            } else a *= 1.15; // long bands
            a = mix(a, vec3(0.80, 0.86, 1.0), 0.7 * uSnow * cov(max(abs(p.x) - h.x, abs(p.y + h.y + 0.025) - 0.022), px)); // snow on the sills
            float c = cov(d, px);
#ifdef FIRST // (a light machine: the rooms behind the panes of the nearer towers only)
            if (px < 0.05) {
#else
            if (px < 0.10) {
#endif
                vec3 v = vec3(side ? vec2(0.0) : vV.xy, 0.0);
                float dz = max(1e-3, -(side ? -abs(vV.x) : vV.z * vNL.z));
                v = vec3(side ? -vNL.x * vV.z : vNL.z * vV.x, vV.y, 0.0) / dz;
                Win w = Win(L, on, 0.0, vec3(0.0));
                e = window(p, vec3(v.xy, -1.0), h, px, w, a * uAmb * 1.5, uSteel * uAmb * 1.6, id, fine, vec2(-1.0)) * c * mix(1.0, open_, min(1.0, on));
                a *= 1.0 - c;
            } else {
                float yy = p.y / h.y * 0.5 + 0.5;
                vec3 g = mix(uGlowA * 0.05, uSkyMid * 0.5, yy) * 0.8;
                e = mix(g, L * (0.42 + 0.55 * yy) * open_, min(1.0, on)) * max(1.0, on) * c;
                a *= 1.0 - c;
            }
            // what the lit rooms throw on the stone round them
            e += L * on * 0.10 * smoothstep(0.22, 0.0, d) * (1.0 - c) * smoothstep(0.25, 0.08, px);
        } else {
            a *= 1.10;
            if (v5.w > 0.5 && vW.y < uGround + 1.0) { // smooth dark stone, a thin quiet line of light under its cornice
                a *= 0.62;
                e = vec3(1.0, 0.62, 0.32) * 0.085 * uLamps * cov(abs(vW.y - uGround - 0.80) - 0.012, px);
            }
        }
        a *= 1.0 + 0.35 * smoothstep(0.12, 0.0, W * 0.5 - abs(pf.x)) * smoothstep(0.25, 0.05, px);
    } else if (kind == 0) a *= 0.55; // a roof
    else if (kind == 1) a *= 0.88 + 0.22 * noise(vW.xz * 1.1 + vW.y); // plain stone
    else if (kind == 2) { // a crown, lit from its foot
        float y = vL.y;
        float rib = abs(vNL.y) > 0.5 ? 1.0 : 0.55 + 0.45 * smoothstep(0.18, 0.30, abs(fract(pf.x * 1.5) - 0.5));
        e = uAccent * exp(-y * 2.4) * rib * v3.y;
    } else if (kind == 3) e = a * v3.y; // a light
    else if (kind == 4) { // a train, a bus: a band of windows
        if (abs(vNL.y) < 0.5) {
            float W = abs(vNL.x) > 0.5 ? v1.z * 2.0 : v1.x * 2.0, m = max(1.0, floor(W / 0.6)), u = (pf.x + W * 0.5) / W * m;
            float c = cov(max(abs(fract(u) - 0.5) * W / m - 0.23, abs(vL.y - 0.62) * v1.y - 0.22), px);
            e = vec3(1.0, 0.86, 0.62) * 1.5 * c * v3.y;
            a *= 1.0 - c;
        }
    } else if (kind == 5) { // leaves
        a *= 0.5 + 0.9 * noise(vec2(atan(vL.z, vL.x) * 5.0 + v1.w * 9.0, vL.y * 9.0)) * (0.4 + vL.y);
    } else if (kind == 6) { // a tower's edge, lit: the light runs up it, then on each beat a brighter stretch climbs a quarter of them
        float y = (vW.y - v4.y) / max(1.0, v4.z), run = fract((uBeat - floor(v1.w * 4.0)) * 0.25) * 2.6 - 0.1;
        e = a * v3.y * smoothstep(0.0, 0.10, v4.w - y) * (0.55 + 1.5 * exp(-pow((y - run) * 7.0, 2.0)));
        a = vec3(0.0);
    }
    float snow = uSnow * smoothstep(0.55, 0.85, n.y) * (kind == 3 || kind == 6 ? 0.0 : 1.0);
    a = mix(a, vec3(0.80, 0.86, 1.0), snow * 0.9);
    // the night's light: the sky, a pale moon, and the streets' glow rising along the walls
    float hgt = vW.y - uGround;
    vec3 c = a * (uAmb * (0.75 + 0.35 * n.y) + uMoon * max(0.0, dot(n, uMoonDir)));
    float low = exp(-max(0.0, hgt) / 7.0) * 0.9 + exp(-max(0.0, hgt) / 26.0) * 0.22;
    c += a * mix(uGlowA, uGlowB, clamp(0.5 + 0.5 * n.x, 0.0, 1.0)) * low * (0.75 - 0.35 * n.y) * (snow > 0.3 ? 0.6 : 1.0);
    // the avenue's lamps on the walls and their feet
    if (kind < 2 && vW.z > -90.0) {
        vec3 to = vec3(abs(vW.x - LAMPS.x) - LAMPS.y, hgt - 2.2, mod(vW.z - 1.0 + 3.5, 7.0) - 3.5);
        c += a * vec3(1.0, 0.66, 0.34) * uLamps * 0.10 / (0.8 + 0.22 * dot(to, to));
    }
    if (v5.w > 0.5) {
        // the well's tower: a cleared floor's light runs up its corners to the crown
        float x = abs(vW.x), y = vW.y, edge = smoothstep(4.98, 5.4, x) * step(y, 10.0) * step(0.5, vNL.z);
        for (int k = 0; k < 4; k++) {
            float t = uRise[k].y, head = uRise[k].x + 34.0 * t, top = exp(-max(0.0, t - (10.0 - uRise[k].x) / 34.0) * 2.6) * smoothstep(10.0, 13.0, head);
            float tail = smoothstep(head + 0.4, head - 0.6, y) * exp(-max(0.0, head - y) * 0.16) * edge * step(uRise[k].x - 1.0, y);
            c += a * uFlood * uRise[k].z * (6.5 * tail + 1.6 * top * step(10.0, y) * step(0.5, vNL.z));
        }
    }
    c += e;
    frag = vec4(haze(c, vW), 1.0);
}
)";

// ---- The sky.
inline const char* SKY_VS = R"(#version 330 core
uniform mat4 uInvVP;
uniform vec3 uFrom;
out vec3 vD;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    vec4 a = uInvVP * vec4(p, 1.0, 1.0);
    vD = a.xyz / a.w - uFrom;
    gl_Position = vec4(p, 1.0, 1.0);
}
)";
inline const char* SKY_FS = R"(
in vec3 vD;
out vec4 frag;
void main() {
    vec3 d = normalize(vD), c = sky(d);
    vec2 s = d.xy / max(0.2, -d.z);
    vec2 g = s * 80.0, i = floor(g), f = fract(g) - 0.5;
    float r = hash2(i + 40.0);
    vec2 o = vec2(hash2(i + 3.0), hash2(i + 9.0)) * 0.7 - 0.35;
    c += uStars * step(0.88, r) * smoothstep(0.10, 0.0, length(f - o)) * (0.3 + 1.6 * (r - 0.88) / 0.12) * smoothstep(0.08, 0.3, d.y) * (0.75 + 0.25 * sin(uTime * (1.0 + r) + r * 60.0));
    float a = length(s - uDiscAt.xy / -uDiscAt.z), w = fwidth(a) + 1e-5; // (round on the picture)
    float sp = fbm((s - uDiscAt.xy) * 40.0 + 9.0);
    c = mix(c, uDisc * (0.82 + 0.3 * sp), smoothstep(w, -w, a - uDiscAt.w));
    // clouds, lit from under by the city
    vec2 q = vec2(s.x * 1.7 + uTime * 0.006, s.y * 7.0);
    float wp = fbm(q * 0.6 + 3.0), n = fbm(q + vec2(0.9 * wp, 0.0)), u = fbm(q + vec2(0.9 * wp + 0.04, 0.42));
    float m = smoothstep(0.44, 0.70, n) * uCloud * smoothstep(-0.02, 0.06, d.y);
    vec3 lit = mix(uHazeHigh, uGlowA * 0.55 + uSkyHor * 0.4, 0.45), dk = uSkyTop * 0.75 + uSkyMid * 0.15;
    c = mix(c, mix(dk, lit, smoothstep(-0.14, 0.20, n - u) * smoothstep(0.42, 0.05, d.y)), m * 0.85);
    c = mix(c, uHazeLow, smoothstep(0.05, -0.02, d.y) * 0.8);
    frag = vec4(c, 1.0);
}
)";

// ---- The ground: the avenues, the river, the wet ground's mirror.
inline const char* GROUND_VS = R"(#version 330 core
uniform mat4 uVP;
uniform float uLevel;
out vec3 vW;
void main() {
    vec2 q[6] = vec2[6](vec2(-1, 0), vec2(1, 0), vec2(1, 1), vec2(-1, 0), vec2(1, 1), vec2(-1, 1));
    vec2 p = q[gl_VertexID];
    vW = vec3(p.x * 520.0, uLevel, mix(26.0, -700.0, p.y));
    gl_Position = uVP * vec4(vW, 1.0);
}
)";
inline const char* GROUND_FS = R"(
in vec3 vW;
out vec4 frag;
uniform sampler2D uRefl;
uniform vec2 uRes;
uniform float uLamps;
uniform vec4 uAvenue; // the avenue: its middle, half width; the river's near and far banks
void main() {
    vec3 v = vW - uEye;
    float l = length(v);
    v /= l;
    float px = max(fwidth(vW.x), fwidth(vW.z));
    float river = smoothstep(uAvenue.z + 0.5, uAvenue.z - 0.5, vW.z) * smoothstep(uAvenue.w - 0.5, uAvenue.w + 0.5, vW.z);
    float ax = abs(vW.x - uAvenue.x);
    float road = cov(ax - uAvenue.y, px), walk = cov(ax - uAvenue.y - 1.6, px) - road;
    float cross_ = max(cov(abs(vW.z + 20.0) - 3.6, px), cov(max(abs(vW.z + 4.8) - 2.9, 18.6 - vW.x), px));
    vec3 a = mix(vec3(0.10), vec3(0.055, 0.057, 0.070), max(road, cross_));
    a = mix(a, vec3(0.20, 0.19, 0.20), walk * (1.0 - cross_) * (0.8 + 0.2 * step(0.06, abs(fract(vW.z * 0.7) - 0.5))));
    float front = cov(max(-8.1 - vW.x, max(abs(vW.z - 0.4) - 1.9, vW.x - 15.6)), px);
    a = mix(a, vec3(0.20, 0.19, 0.20) * (0.80 + 0.20 * step(0.05, abs(fract(vW.x * 0.8) - 0.5)) * step(0.05, abs(fract(vW.z * 0.8) - 0.5))), front);
    float dash = cov(abs(abs(vW.x - uAvenue.x) - 1.75) - 0.05, px) * step(0.45, fract(vW.z * 0.25)) + cov(abs(vW.x - uAvenue.x) - 0.07, px);
    a += 0.5 * dash * road * (1.0 - cross_) * smoothstep(0.5, 0.1, px);
    // zebra crossings before and after the cross street
    float zb = cov(abs(abs(vW.z + 20.0) - 4.6) - 0.6, px) * step(0.5, fract(vW.x * 0.9)) * road;
    a += 0.35 * zb * smoothstep(0.4, 0.1, px);
    a = mix(a, vec3(0.62, 0.68, 0.80), uSnow * (0.85 - 0.6 * max(road, cross_)));
    vec3 c = a * (uAmb * 1.3 + (uGlowA + uGlowB) * 0.9);
    c += uGlowA * 0.10 * road;
    c *= 1.0 - 0.55 * smoothstep(0.55, 0.0, box2(vW.xz - vec2(0.0, -4.6), vec2(5.4, 4.6))); // the foot of the tower
    vec3 to = vec3(abs(vW.x - uAvenue.x) - uAvenue.y - 0.05, 2.2, mod(vW.z - 1.0 + 3.5, 7.0) - 3.5);
    c += a * vec3(1.0, 0.66, 0.34) * uLamps * 0.16 / (0.8 + 0.5 * dot(to, to)) * step(uAvenue.z, vW.z);
    vec2 g = vec2(noise(vW.xz * vec2(1.3, 0.7) + uTime * 0.3 * river), noise(vW.xz * vec2(1.1, 0.8) + 7.0 - uTime * 0.25 * river)) - 0.5;
    float wet = mix(uWet * (0.55 + 0.45 * smoothstep(0.35, 0.65, noise(vW.xz * 0.35))), 1.0, river);
    vec2 uv = gl_FragCoord.xy / uRes, off = vec2(g.x * 0.012, -abs(g.y) * 0.05) * (10.0 / (8.0 + 0.1 * l));
    vec4 r = vec4(0.0);
    for (int i = 0; i < 5; i++) r += texture(uRefl, uv + off * (0.4 + 0.5 * float(i)) + vec2(0.0, -0.006 * float(i) * (1.0 - river)));
    r *= 0.2;
    vec3 s = sky(normalize(reflect(v, normalize(vec3(g.x * 0.06, 1.0, g.y * 0.06)))));
    float fr = 0.25 + 0.75 * pow(1.0 - max(0.0, -v.y), 3.0);
    c = mix(c, vec3(0.012, 0.018, 0.035), river);
    c += (r.rgb + s * (1.0 - r.a) * 0.6) * wet * fr * 0.85;
    frag = vec4(haze(c, vW), 1.0);
}
)";

// ---- The board: the lit windows of the well's tower, and nothing else, over the finished picture (its stone, its dark
// panes are a tower's like any other, in the scene).
inline const char* TOWER_VS = R"(#version 330 core
uniform mat4 uVP;
uniform vec4 uRect;
out vec2 vP;
void main() {
    vec2 q[6] = vec2[6](vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 0), vec2(1, 1), vec2(0, 1));
    vP = mix(uRect.xy, uRect.zw, q[gl_VertexID]);
    gl_Position = uVP * vec4(vP, 0.0, 1.0);
}
)";
inline const char* TOWER_FS = R"(
const float EDGE = 0.018, GHOST = 0.036; // the bright casing of a lit window, the ghost's, in units (whole pixels)
in vec2 vP;
out vec4 frag;
uniform sampler2D uCells, uLinks; // a window's light and how much it is on; its joins (right, up, the corner), its ghost
uniform vec3 uGhostC, uBack;
uniform float uStyle, uWorld;
vec4 cellAt(ivec2 c) { return c.x < 0 || c.x > 9 || c.y < 0 || c.y > 21 ? vec4(0.0) : texelFetch(uCells, c, 0); }
vec4 linkAt(ivec2 c) { return c.x < 0 || c.x > 9 || c.y < 0 || c.y > 21 ? vec4(0.0) : texelFetch(uLinks, c, 0); }
void main() {
    float px = fwidth(vP.y), x = abs(vP.x), y = vP.y;
    if (y < -10.0 || x > (y > 11.0 ? 3.0 : y > 10.0 ? 4.0 : 5.0)) discard;
    vec3 v = vec3(vP, 0.0) - uEye;
    v /= -v.z;
    vec2 i = floor(vP + vec2(5.0, 10.0)), p = fract(vP) - 0.5, H = uStyle > 0.5 ? HALF_GLASS : HALF_STONE;
    ivec2 ic = ivec2(int(i.x), 21 - int(i.y));
    vec4 me = cellAt(ic), lk = linkAt(ic);
    // the opening, in whole pixels; the frames between two rooms of one piece are lit with them, nothing else is
    vec2 mid = i - vec2(4.5, 9.5), lo = toPx(mid - H), hi = toPx(mid + H);
    bool inX = gl_FragCoord.x > lo.x && gl_FragCoord.x < hi.x, inY = gl_FragCoord.y > lo.y && gl_FragCoord.y < hi.y;
    bool right = gl_FragCoord.x > hi.x, above = gl_FragCoord.y > hi.y;
    vec3 c;
    if (inX && inY) {
        if (me.a <= 0.0 && lk.a < 0.5) discard;
        Win w = Win(me.rgb, me.a, lk.a, uGhostC);
        vec2 fm = frameAt(lo, hi, max(1.0, floor((me.a > 0.0 ? EDGE : GHOST) * uGrid.x + 0.5)));
        c = window(p, vec3(v.xy, -1.0), H, px, w, vec3(0.010), vec3(0.016), vec3(i, 3.0), smoothstep(0.06, 0.03, px), fm);
    } else {
        float j = inY ? (right ? lk.r : linkAt(ic + ivec2(-1, 0)).r) : inX ? (above ? lk.g : linkAt(ic + ivec2(0, 1)).g)
                                                                         : linkAt(ic + ivec2(right ? 0 : -1, above ? 0 : 1)).b;
        if (j * me.a < 0.5) discard;
        c = me.rgb * 0.46;
    }
    c = mix(uBack, tone(c), uWorld);
    frag = vec4(c + (hash2(gl_FragCoord.xy) - 0.5) / 255.0, 1.0);
}
)";

// ---- The held piece and the next ones: their windows alone, in a frame of stone (over the finished picture).
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec4 a0; // middle, size, light
layout(location = 1) in vec4 a1; // color, neighbours
uniform mat4 uVP;
out vec2 vP;
flat out vec4 v0, v1;
void main() {
    vec2 q[6] = vec2[6](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1));
    vP = q[gl_VertexID] * 0.62;
    v0 = a0; v1 = a1;
    gl_Position = uVP * vec4(a0.xy + vP * a0.z, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(
in vec2 vP;
flat in vec4 v0, v1;
out vec4 frag;
uniform vec3 uStone, uSteel;
uniform float uMul;
void main() {
    float px = fwidth(vP.x), sz = v0.z;
    int m = int(v1.a + 0.5);
    vec2 p = vP, f = gl_FragCoord.xy;
    const vec2 H = vec2(0.42, 0.42);
    vec2 lo = toPx(v0.xy - H * sz), hi = toPx(v0.xy + H * sz), a = toPx(v0.xy - 0.5 * sz), b = toPx(v0.xy + 0.5 * sz);
    bool left = f.x < 0.5 * (lo.x + hi.x), low = f.y < 0.5 * (lo.y + hi.y);
    bool h = (m & (left ? 1 : 2)) != 0, v = (m & (low ? 4 : 8)) != 0, k = (m & (low ? (left ? 16 : 32) : (left ? 64 : 128))) != 0;
    // a cell's share ends at its own bounds where the next one goes on
    if (h && (f.x < a.x || f.x > b.x)) discard;
    if (v && (f.y < a.y || f.y > b.y)) discard;
    float rim = max(1.0, floor(0.13 * sz * uGrid.x));
    if (!within(lo - rim, hi + rim) && !(h && !(f.y < lo.y - rim || f.y > hi.y + rim)) && !(v && !(f.x < lo.x - rim || f.x > hi.x + rim)) && !(h && v)) discard;
    bool inX = f.x > lo.x && f.x < hi.x, inY = f.y > lo.y && f.y < hi.y;
    vec3 c = uStone;
    if (inX && inY) {
        Win w = Win(v1.rgb, v0.w, 0.0, vec3(0.0));
        vec3 look = normalize(vec3(0.25, -0.15, -1.0));
        c = window(p, vec3(look.xy, -1.0), H, px, w, uStone, uSteel, vec3(v0.xy, 1.0), 0.6, frameAt(lo, hi, 1.0));
    } else if (inY ? h : inX ? v : h && v && k) c = v1.rgb * v0.w * 0.46;
    frag = vec4(tone(c) * uMul, 1.0);
}
)";

// ---- Lights in the air: cars, lamps, beacons, rain, snow, a bridge's cables.
inline const char* DOT_VS = R"(#version 330 core
layout(location = 0) in vec4 a0; // place, radius
layout(location = 1) in vec4 a1; // color, shape (0 a glow, 1 a flake, 2 a streak of rain, 3 a length of cable)
layout(location = 2) in vec4 a2; // the streak or the cable's half length; strength
uniform mat4 uVP;
uniform float uMirror, uGround;
out vec2 vP;
flat out vec4 v1, v2;
void main() {
    vec2 q[6] = vec2[6](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1));
    vP = q[gl_VertexID];
    v1 = a1; v2 = a2;
    vec3 w = a0.xyz + vec3(vP * a0.w, 0.0);
    if (a1.w > 1.5) {
        vec2 e = normalize(a2.xy + 1e-5);
        w = a0.xyz + a2.xyz * vP.x + vec3(-e.y, e.x, 0.0) * vP.y * a0.w;
    }
    if (uMirror > 0.5) w.y = 2.0 * uGround - w.y;
    gl_Position = uVP * vec4(w, 1.0);
}
)";
inline const char* DOT_FS = R"(#version 330 core
in vec2 vP;
flat in vec4 v1, v2;
out vec4 frag;
void main() {
    float r = length(vP), s = v1.w;
    if (s < 0.5) {
        float g = exp(-r * r * 7.0) * smoothstep(1.0, 0.7, r) * 0.5 + smoothstep(0.24, 0.12, r);
        frag = vec4(v1.rgb * g * v2.w, 0.0);
    } else if (s < 1.5) {
        float g = smoothstep(1.0, 0.35, r) * v2.w;
        frag = vec4(v1.rgb * g, g);
    } else if (s < 2.5) {
        float g = max(0.0, 1.0 - abs(vP.y)) * smoothstep(1.0, 0.2, abs(vP.x)) * v2.w;
        frag = vec4(v1.rgb * g, 0.0);
    } else frag = vec4(v1.rgb * v2.w, v2.w);
}
)";

inline const char* DOWN_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uPx;
uniform float uKnee;
void main() {
    vec3 c = vec3(0.0);
    for (int i = 0; i < 4; i++) {
        vec3 t = min(texture(uTex, vUv + (vec2(i & 1, i >> 1) * 2.0 - 1.0) * uPx).rgb, vec3(10.0));
        float m = max(t.r, max(t.g, t.b));
        c += t * (uKnee > 0.0 ? smoothstep(uKnee, uKnee * 2.4, m) : 1.0);
    }
    frag = vec4(c * 0.25, 1.0);
}
)";
inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uDir;
void main() {
    vec3 c = texture(uTex, vUv).rgb * 0.227;
    c += (texture(uTex, vUv + uDir * 1.385).rgb + texture(uTex, vUv - uDir * 1.385).rgb) * 0.316;
    c += (texture(uTex, vUv + uDir * 3.231).rgb + texture(uTex, vUv - uDir * 3.231).rgb) * 0.0703;
    frag = vec4(c, 1.0);
}
)";
inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene, uBloomA, uBloomB;
uniform float uExposure, uBloomK, uWorld, uTime, uSat, uVeilK;
uniform vec3 uBack, uVeil;
uniform vec4 uCols[4]; // the HUD's columns and corners: middle x, half width, bottom, top (0..1)
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    float quiet = 0.0;
    for (int i = 0; i < 4; i++) {
        vec4 q = uCols[i];
        quiet = max(quiet, smoothstep(q.y, q.y * 0.2, abs(vUv.x - q.x)) * smoothstep(q.z - 0.10, q.z + 0.04, vUv.y) * smoothstep(q.w + 0.08, q.w - 0.03, vUv.y));
    }
    quiet *= uVeilK;
    c += (texture(uBloomA, vUv).rgb * 0.40 + texture(uBloomB, vUv).rgb * 0.60) * uBloomK;
    c *= uExposure;
    c = c * (1.0 + c / 9.0) / (1.0 + c * 0.62) * 1.12;
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = pow(max(vec3(0.0), mix(vec3(l), c, uSat)), vec3(1.0 / 2.2));
    c = mix(c, uVeil, quiet * 0.34);
    c = mix(uBack, c, uWorld);
    c += (hash(gl_FragCoord.xy + fract(uTime) * 61.0) - 0.5) / 200.0;
    frag = vec4(c, 1.0);
}
)";
inline const char* RING_FS = R"(#version 330 core
in vec2 vP;
out vec4 frag;
uniform vec3 uInk, uAcc;
uniform vec4 uRing;
uniform float uA;
void main() {
    vec2 q = (vP - uRing.xy) / uRing.z;
    float r = length(q), px = fwidth(r), a = atan(q.x, q.y) / 6.2831853;
    a = a < 0.0 ? a + 1.0 : a;
    float t = smoothstep(px, -px, abs(r - 0.94) - 0.022), on = smoothstep(px, -px, abs(r - 0.94) - 0.055) * step(a, uRing.w);
    float k = max(t * 0.5, on);
    frag = vec4(mix(uInk, uAcc, on) * k, k) * uA;
}
)";
// The board drawn plainly over the picture as the universe comes in or goes out (the bridge).
inline const char* PLAIN_FS = R"(#version 330 core
in vec2 vP;
out vec4 frag;
uniform sampler2D uCells;
uniform vec3 uInk, uBack;
uniform float uA;
void main() {
    if (abs(vP.x) > 5.0 || vP.y < -10.0) discard;
    vec2 i = floor(vP + vec2(5.0, 10.0)), q = abs(fract(vP) - 0.5);
    float on = texelFetch(uCells, ivec2(int(i.x), clamp(21 - int(i.y), 0, 21)), 0).a;
    float k = on * smoothstep(0.46, 0.43, max(q.x, q.y));
    frag = vec4(mix(uBack, uInk, clamp(k, 0.0, 1.0)), 1.0) * uA;
}
)";

} // namespace city
