#pragma once
// LOST PANDA's paper theatre: the shaders. Every plane of the scenery is a sheet of cut paper, drawn alone
// into a texture (its own program below), then laid over the ones behind it by LAY_FS, which casts its soft shadow on
// them, lights its cut edge and gives it its fibres.

namespace panda_paper {

inline const char* COMMON = R"(
uniform vec2 uViewC, uViewH;          // the view: its center and half size (board units)
uniform float uD, uCamY, uK, uPx;     // the camera's place along the way, its height, the layer's parallax, a pixel
uniform float uTime, uBeat, uPeak, uDream, uDreamT;
uniform vec3 uLight, uHaze, uSkyT, uSkyM, uSkyH, uWarm;
uniform vec4 uLeaf[4];                // the season's leaves: dark, mid, light, blossom (w: 1 bare branches)
uniform float uSnow;                  // the season's snow on roofs and ground
uniform float uFold, uHome;           // the scenery folded flat (0..1: the setup, the drop); the family in the drop's moon
uniform vec3 uDisc;                   // the drop's great moon: its center, its radius
float sat(float x) { return clamp(x, 0.0, 1.0); }
float hash(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash2(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973)); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.xx + p3.yz) * p3.zy); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p), u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }
float box(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
float rbox(vec2 p, vec2 b, float r) { return box(p, b - r) - r; }
float seg(vec2 p, vec2 a, vec2 b) { vec2 pa = p - a, ba = b - a; float h = sat(dot(pa, ba) / dot(ba, ba)); return length(pa - ba * h); }
float ell(vec2 p, vec2 r) { float k = length(p / r); return (k - 1.0) * min(r.x, r.y); }
float smin(float a, float b, float k) { float h = max(k - abs(a - b), 0.0) / k; return min(a, b) - h * h * k * 0.25; }
vec3 C(int h) { vec3 c = vec3(float((h >> 16) & 255), float((h >> 8) & 255), float(h & 255)) / 255.0; return pow(c, vec3(2.2)); }
// an arch: a box with a round top (its base's middle at the origin)
float arch(vec2 p, float w, float h) { return p.y > h - w ? max(length(p - vec2(0.0, h - w)) - w, -p.y) : max(abs(p.x) - w, -p.y); }
// a pointed leaf from the origin along +x, length L, half width w, drooping by c
float leafD(vec2 q, float L, float w, float c) {
    float s = q.x / L;
    float y = q.y + c * s * s * L;
    float ss = sat(s);
    return max(abs(y) - w * 3.1 * sqrt(ss + 1e-4) * (1.0 - ss) * (0.55 + 0.45 * (1.0 - ss)), max(-q.x, q.x - L));
}
// ---- the sheet: premultiplied; a light adds itself with no coverage
vec4 gA;
float gP;                             // a pixel in this layer's units
void put(float d, vec3 c) { gA = mix(gA, vec4(c, 1.0), sat(0.5 - d / gP)); }
void puta(float d, vec3 c, float a) { float k = sat(0.5 - d / gP) * a; gA = vec4(mix(gA.rgb, c, k), gA.a + (1.0 - gA.a) * k * step(0.0, a)); }
void shade(float d, float r, float s) { gA.rgb *= 1.0 - s * exp(-max(d, 0.0) / r); }
// a piece of paper glued on the sheet: its soft shadow around it, its cut edge catching the light
void cut(float d, vec3 c, float r, float s) {
    shade(d, r, s * step(0.0, d + gP));
    put(d, c * (1.0 + 0.30 * smoothstep(-2.2 * gP, -0.6 * gP, d)));
}
void ink(float d, vec3 c, float a) { float k = sat(0.5 - d / gP) * a; gA.rgb = mix(gA.rgb, c * gA.a, k); }   // on the paper only
void glow(vec3 c, float a) { gA.rgb += c * a; }
vec2 screenP(vec2 uv) { return uViewC + (uv * 2.0 - 1.0) * uViewH; }
const float GY = -7.0;
// a round tree of layered paper: rings from dark to light, offset toward the light
void roundTree(vec2 q, float r, vec3 a, vec3 b, float seed) {
    float an = atan(q.y, q.x);
    float w = 0.055 * r * sin(an * 9.0 + seed * 20.0) + 0.035 * r * sin(an * 5.0 + seed * 7.0);
    cut(length(q) - r - w, a, 0.12 * r, 0.35);
    vec2 o = vec2(-0.12, 0.14) * r;
    cut(length(q - o) - r * 0.72 - w, mix(a, b, 0.45), 0.1 * r, 0.3);
    cut(length(q - o * 1.9) - r * 0.44 - w * 0.8, b, 0.08 * r, 0.25);
}
// paper lantern: round, ribbed, glowing
void lantern(vec2 q, float r, vec3 c, float on) {
    float d = ell(q, vec2(r, r * 0.86));
    glow(c * exp(-max(d, 0.0) / (r * 0.9)) * 0.55, on);
    vec3 col = c * (0.42 + on * 1.35 * exp(-dot(q, q) / (r * r) * 1.1));
    col *= 0.86 + 0.14 * smoothstep(-0.2, 0.5, cos(q.y / r * 11.0));
    put(d, col);
    put(box(q - vec2(0.0, r * 0.88), vec2(r * 0.34, r * 0.11)), C(0x3a2030));
    put(box(q + vec2(0.0, r * 0.88), vec2(r * 0.30, r * 0.10)), C(0x3a2030));
    put(box(q + vec2(0.0, r * 1.3), vec2(r * 0.05, r * 0.36)), c * 0.6);
}
// a bamboo culm: x the distance across, y along it (units of its radius r); its rings, a lighter strip of paper on it
void culm(vec2 q, float r, float segL, vec3 a, vec3 b, float seed, float ly) {
    float sy = q.y / segL + seed * 7.0, n = floor(sy + 0.5), f = (sy - n) * segL;
    float rr = r * (1.0 + 0.13 * exp(-abs(f) / (r * 0.35)));
    float d = abs(q.x) - rr;
    shade(d, r * 0.7, 0.35 * step(0.0, d));
    vec3 c = mix(a, b, 0.25 * hash(vec2(n, seed * 91.0)));
    put(d, c);
    float in1 = max(abs(q.x + r * 0.28) - r * 0.42, 0.16 * r - abs(f));
    puta(in1, mix(a, b, 0.75), 1.0);
    puta(max(abs(q.x + r * 0.45) - r * 0.10, 0.5 * r - abs(f)), b * 1.25, 1.0);
    puta(max(d, abs(f) - 0.05 * r), a * 0.45, 0.9);
}
// a spray of narrow leaves drooping from p0
void spray(vec2 q, float size, float dir, vec3 a, vec3 b, float seed) {
    if (dot(q, q) > size * size * 1.9) return;
    float wv = 0.05 * sin(uTime * 0.9 + seed * 30.0);
    for (int i = 0; i < 6; i++) {
        float h = hash(vec2(seed * 57.0, float(i)));
        float ang = (dir > 0.0 ? 0.0 : 3.14159) + dir * (0.55 - 0.33 * float(i) + 0.2 * h + wv);
        vec2 lq = rot(-ang) * q;
        float L = size * (0.75 + 0.45 * h);
        float d = leafD(lq, L, 0.075 * size, 0.18 * dir);
        cut(d, mix(a, b, 0.15 + 0.85 * h), 0.05 * size, 0.25);
        ink(max(abs(lq.y + 0.18 * dir * lq.x * lq.x / L) - 0.5 * gP, max(-lq.x, lq.x - L * 0.8)), a * 0.7, 0.5);
    }
}
)";

// ------------------------------------------------------------------------------------------------ the sky
inline const char* SKY = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
uniform vec4 uSun;       // x, y, radius, 0 moon .. 1 sun
uniform vec3 uSunC, uCloudA, uCloudB;
uniform float uStars, uCloud, uSunA;
// clouds: puffs of paper overlapping along a base line, each a lit rim over a softer body; `base` cuts them flat
void puff(vec2 q, float r, vec3 a, vec3 b, float al, float lineY) {
    q.x *= 0.84;
    float d = max(length(q) - r, lineY);
    gA.rgb *= 1.0 - 0.20 * al * exp(-max(d, 0.0) / (0.20 * r)) * step(0.0, d);
    vec3 c = mix(a, b, smoothstep(-0.7 * r, 0.9 * r, q.y));
    puta(d, c * (1.0 + 0.25 * smoothstep(-2.0 * gP, 0.0, d)), al);
    float d2 = max(length(q - vec2(-0.10, 0.10) * r) - 0.70 * r, lineY + 0.10 * r);
    puta(d2, mix(c, b, 0.38), al * 0.8);
}
void floating(vec2 p, float w, float y0, float sz, vec3 a, vec3 b, float seed, float dens) {
    float i = floor(p.x / w);
    for (int j = -1; j <= 1; j++) {
        float id = i + float(j);
        vec2 h = hash2(vec2(id, seed)), h2 = hash2(vec2(id, seed + 1.0));
        if (h.x > dens) continue;
        vec2 c = p - vec2((id + 0.5 + 0.4 * (h.y - 0.5)) * w, y0 + 3.2 * (h2.x - 0.5));
        float s = sz * (0.7 + 0.6 * h2.y);
        if (abs(c.x) > 4.2 * s || abs(c.y) > 3.0 * s) continue;
        for (int k = 0; k < 6; k++) {
            float fk = float(k), kk = k < 3 ? fk * 2.0 - 2.0 : (fk - 3.0) * 2.0 - 2.0;    // the back ones, then the front ones
            float hh = hash(vec2(id * 7.0 + fk, seed));
            vec2 o = k < 3 ? vec2(kk * 0.62 + 0.4 * (h2.x - 0.5), 0.42 + 0.30 * hh - 0.12 * abs(kk)) : vec2(kk * 0.98 + 0.5 * (hh - 0.5), 0.10 * hh - 0.05);
            float r = k < 3 ? 0.86 + 0.24 * hh - 0.10 * abs(kk) : 0.92 + 0.2 * hh - 0.16 * abs(kk);
            puff(c - o * s, r * s, a, b, 1.0, -(c.y + 0.22 * s + 0.07 * s * sin(c.x / s * 2.6 + id)));
        }
    }
}
void bank(vec2 p, float w, float y0, float amp, vec3 a, vec3 b, float seed, float al) {
    float i = floor(p.x / w);
    for (int k = 0; k < 6; k++) {
        float id = i + (k < 3 ? float(k) * 2.0 - 2.0 : float(k) * 2.0 - 7.0) - mod(i, 2.0);
        vec2 h = hash2(vec2(id, seed));
        puff(p - vec2((id + 0.5 + 0.3 * (h.x - 0.5)) * w, y0 + amp * h.y * (0.5 + 0.5 * sin(id * 0.6 + seed)) - 0.4 * w), w * (0.80 + 0.35 * h.x), a, b, al, -99.0);
    }
    float f = p.y - y0 + 0.45 * w;
    puta(f, a, al);
}
void main() {
    vec2 p = screenP(vUv);
    gP = uPx;
    p.y += uCamY * 0.06;
    float t = (p.y - GY) / 17.0;
    // strips of paper from the horizon up, their edges cut by hand
    float n = 7.0, wob = 0.05 * sin(p.x * 0.19 + 2.0) + 0.03 * sin(p.x * 0.43);
    float tt = clamp(t + wob * 0.8, 0.0, 1.0) * n, ti = floor(tt), tf = tt - ti;
    float tq = mix(t, (ti + 0.5) / n, 0.55);
    vec3 col = tq < 0.45 ? mix(uSkyH, uSkyM, smoothstep(0.0, 0.45, tq)) : mix(uSkyM, uSkyT, smoothstep(0.45, 1.0, tq));
    col *= 1.0 - 0.07 * smoothstep(0.75, 1.0, tf);
    gA = vec4(col, 1.0);
    // stars: pinholes in the paper, a light behind
    if (uStars > 0.01) {
        vec2 g = p * 0.62, id = floor(g);
        vec2 h = hash2(id);
        vec2 q = (fract(g) - 0.2 - 0.6 * h) / 0.62;
        float s = hash(id + 7.7);
        float tw = 0.65 + 0.35 * sin(uTime * (0.6 + s) + s * 40.0);
        float r = 0.035 + 0.075 * s * s * s;
        float on = step(0.45, h.x * h.y + 0.5 * s) * uStars * smoothstep(0.15, 0.6, t);
        float d = length(q) - r;
        if (s > 0.86) d = min(d, (abs(q.x) + abs(q.y)) * 0.75 + 1.6 * abs(q.x * q.y) / 0.1 - 0.2);
        glow(vec3(1.0, 0.9, 0.7) * exp(-max(d, 0.0) * 7.0) * 0.25, on * tw);
        puta(d, vec3(1.5, 1.35, 1.0) * tw, on);
    }
    // the moon or the sun in its rings: sheets with ever wider holes around it
    {
        vec2 q = p - uSun.xy;
        float r = length(q), R = uSun.z;
        float an = atan(q.y, q.x);
        float drift = 0.02 * sin(uTime * 0.25);
        for (int i = 4; i >= 1; i--) {
            float fi = float(i);
            float ri = R * (1.0 + fi * (0.52 + 0.05 * fi)) * (1.0 + drift * fi);
            float d = r - ri - R * 0.03 * sin(an * (7.0 + fi * 2.0) + fi);
            float a = uSunA * (0.62 - 0.11 * fi) * (1.0 - 0.45 * uDream);
            vec3 rc = mix(gA.rgb, mix(uSunC, uSkyH * 1.25, mix(0.55 - 0.45 * uSun.w, 0.9, uDream)), 0.30 * a + 0.02);
            float inside = sat(0.5 - d / gP);
            rc *= 1.0 - 0.16 * exp(min(d, 0.0) / (R * 0.10));      // the shadow of the sheet around the hole
            gA.rgb = mix(gA.rgb, rc, inside * uSunA);
        }
        float d = r - R;
        glow(uSunC * exp(-max(d, 0.0) / (R * mix(1.4, 0.40, uDream))) * mix(0.30, 0.13, uDream), uSunA);
        vec3 disc = uSunC * (1.25 + 0.35 * uSun.w);
        // the moon's face: soft seas of thinner paper
        float sea = min(length(q - vec2(-0.30, 0.25) * R) - 0.28 * R, min(length(q - vec2(0.32, -0.12) * R) - 0.19 * R, length(q - vec2(-0.12, -0.42) * R) - 0.15 * R));
        disc *= mix(1.0 - 0.12 * smoothstep(gP, -gP, sea), 1.0, uSun.w);
        puta(d, disc, uSunA);
        if (uDream * uHome > 0.0) {       // home, in the drop's moon: its hill, its bamboo
            float hl = max(q.y + 0.60 * R + 0.10 * R * (q.x / R) * (q.x / R), r - R);
            for (int i = 0; i < 6; i++) {
                float bx = (i < 3 ? -0.86 + 0.13 * float(i) : 0.60 + 0.13 * float(i - 3)) * R;
                float cu = max(max(abs(q.x - bx - 0.02 * q.y) - 0.020 * R, r - R), q.y - (0.55 - 0.23 * mod(float(i) * 1.7, 2.0)) * R);
                puta(cu, mix(disc, C(0x2f9a60), 0.55), uDream);
                puta(max(leafD(rot(i % 2 == 0 ? -0.5 : -2.6) * (q - vec2(bx, 0.3 * R - 0.12 * R * float(i % 3))), 0.32 * R, 0.035 * R, 0.2), r - R), mix(disc, C(0x2f9a60), 0.65), uDream);
            }
            puta(hl, mix(disc * 0.5, C(0x2f9a60), 0.6), uDream);
            puta(max(hl + 0.05 * R, r - R), mix(disc * 0.45, C(0x1f7a58), 0.7), uDream);
        }
    }
    if (uCloud > 0.01) {
        float x = p.x + uD * 0.05 + uTime * 0.10;
        floating(vec2(x, p.y), 13.0, 3.6, 0.95, mix(uCloudA, uSkyM, 0.35), mix(uCloudB, uSkyM, 0.25), 1.0, 0.75 * uCloud);
        bank(vec2(x * 1.25 + 9.0, p.y), 2.7, -3.4, 2.2, mix(uCloudA, uSkyH, 0.40), mix(uCloudB, uSkyH, 0.30), 3.0, uCloud);
        floating(vec2(x * 1.7 + uTime * 0.05, p.y), 19.0, 7.2, 1.25, uCloudA, uCloudB, 2.0, 0.65 * uCloud);
    }
    frag = vec4(gA.rgb, 1.0);
}
)";

// ------------------------------------------------------------------------------------------------ the far and middle sheets
// where each kind of scenery stands along the way (s: the way's x under it); things stand up like the pages of a
// pop-up book as their place comes
inline const char* ZONES = R"(
float zCity(float s) { return 1.0 - smoothstep(590.0, 640.0, s); }
float zShop(float s) { return smoothstep(34.0, 46.0, s) * (1.0 - smoothstep(110.0, 130.0, s)); }
float zRiver(float s) { return smoothstep(600.0, 650.0, s) * (1.0 - smoothstep(1222.0, 1250.0, s)); }
float zWorks(float s) { return smoothstep(1212.0, 1236.0, s) * (1.0 - smoothstep(1344.0, 1362.0, s)); }
float zField(float s) { return smoothstep(1346.0, 1364.0, s) * (1.0 - smoothstep(1396.0, 1412.0, s)); }
float zForest(float s) { return smoothstep(1384.0, 1408.0, s) * (1.0 - smoothstep(1456.0, 1472.0, s)); }
float zGlade(float s) { return smoothstep(1456.0, 1476.0, s); }
float pop0(float z) { z = sat(z); return z * z * (3.0 - 2.0 * z) * (1.0 + 0.12 * sin(z * 3.14159)); }
float pop(float z) { return pop0(z) * (1.0 - uFold); }      // (folded flat by the drop)
float popF(float z, float sx) { return pop0(z) * (1.0 - uDream * smoothstep(uDisc.z + 1.2, uDisc.z - 0.6, abs(sx - uDisc.x))); }   // (the forest opens on its moon)
// a lit window: its frame, its warm glass, sometimes someone behind it
void window(vec2 q, vec2 b, float h, float lit, vec3 frame, bool detail) {
    float d = h > 0.55 ? arch(q + vec2(0.0, b.y), b.x, 2.0 * b.y) : box(q, b);
    shade(d - 0.12, 0.12, 0.3);
    put(d - 0.13, frame);
    vec3 warm = mix(C(0xff9a3c), C(0xffe39a), sat(0.5 + 0.5 * q.y / b.y + 0.4 * (h - 0.5)));
    vec3 g = mix(C(0x2b4a86) * uLight, warm * 1.25, lit);
    glow(uWarm * exp(-max(d, 0.0) / 0.8) * 0.10, lit);
    put(d, g);
    if (detail) {
        float k = fract(h * 17.0);
        if (k < 0.16) {          // a cat on the sill
            vec2 c = q + vec2(-0.1, b.y - 0.02);
            float cat = min(ell(c - vec2(0.0, 0.28), vec2(0.26, 0.32)), length(c - vec2(0.05, 0.68)) - 0.19);
            cat = min(cat, min(leafD(rot(-1.9) * (c - vec2(-0.05, 0.75)), 0.24, 0.08, 0.0), leafD(rot(-1.25) * (c - vec2(0.12, 0.75)), 0.24, 0.08, 0.0)));
            cat = min(cat, seg(c, vec2(-0.2, 0.08), vec2(-0.42, 0.3 + 0.08 * sin(uTime * 1.3 + h * 40.0))) - 0.045);
            ink(max(cat, d), C(0x2a1830), 1.0);
        } else if (k < 0.34) {   // a plant
            vec2 c = q + vec2(0.08, b.y);
            float pl = box(c - vec2(0.0, 0.14), vec2(0.16, 0.15));
            for (int i = 0; i < 4; i++) pl = min(pl, leafD(rot(-(0.7 + 0.55 * float(i))) * (c - vec2(0.0, 0.26)), 0.55, 0.07, 0.0));
            ink(max(pl, d), C(0x2c4a3a), 0.9);
        } else if (k < 0.55) {   // curtains
            float cu = b.x * (0.45 + 0.35 * cos(q.y / b.y * 1.6 + 0.6));
            ink(max(cu - abs(q.x), d), mix(C(0xc2446a), C(0xe8a04a), step(0.45, k)) * (0.35 + 0.8 * lit), 0.85);
        }
        put(max(min(abs(q.x), abs(q.y - 0.15 * b.y)) - 0.045, d), frame);
        cut(box(q + vec2(0.0, b.y + 0.18), vec2(b.x + 0.24, 0.09)), frame * 1.15, 0.1, 0.35);
        if (k > 0.8) {           // a flower box
            for (int i = 0; i < 6; i++) {
                vec2 f = q + vec2(b.x * (1.0 - 0.4 * float(i)), b.y - 0.13 - 0.08 * hash(vec2(h, float(i))));
                cut(length(f) - 0.16, (i % 2 == 0 ? uLeaf[1].rgb : uLeaf[3].rgb) * uLight * 1.1, 0.08, 0.3);
            }
            cut(box(q + vec2(0.0, b.y + 0.30), vec2(b.x + 0.18, 0.18)), C(0x8a4630) * uLight, 0.1, 0.4);
        }
    }
}
)";

inline const char* FAR = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
//@ZONES
void skyline(vec2 p, float row) {
    float w = 3.1 - 0.6 * row, u = p.x + uD * uK * (1.0 - 0.3 * row) + row * 37.0;
    float i0 = floor(u / w);
    vec3 col = mix(uHaze, uSkyM, 0.18 + 0.30 * row) * (0.72 - 0.10 * row);
    if (row < 0.5) col = mix(uHaze, uSkyM, 0.45) * 0.95;
    for (int j = -1; j <= 1; j++) {
        float id = i0 + float(j);
        vec2 h = hash2(vec2(id, 3.0 + row));
        float cx = (id + 0.5 + 0.3 * (h.y - 0.5)) * w, sx = cx - uD * uK * (1.0 - 0.3 * row) - row * 37.0;
        float z = pop(zCity(uD + sx));
        if (z < 0.02) continue;
        float H = (6.0 + 8.5 * h.x * h.x - 2.0 * row) * z, W = w * (0.36 + 0.16 * h.y);
        vec2 q = vec2(u - cx, p.y - GY);
        float d = box(q - vec2(0.0, H * 0.5 - 4.0), vec2(W, H * 0.5 + 4.0));
        float k = fract(h.x * 13.0), top = q.y - H;
        if (k < 0.25) d = min(d, max(abs(q.x) * 1.7 + top - W * 1.7, -top));                                  // a pointed roof
        else if (k < 0.45) { d = min(d, max(length(vec2(q.x, top)) - W * 0.92, -top)); d = min(d, max(abs(q.x) - 0.05, abs(top - W) - 1.3)); }   // a dome and its spire
        else if (k < 0.7) { d = min(d, box(q - vec2(0.0, H + 0.6), vec2(W * 0.66, 0.6))); d = min(d, box(q - vec2(0.0, H + 1.6), vec2(W * 0.34, 0.9))); }   // steps
        else d = min(d, max(q.x * 0.55 + top - W * 0.3, max(abs(q.x) - W, -top)));
        cut(d, col * (0.92 + 0.16 * h.y) * mix(1.0, 0.8, smoothstep(0.0, 10.0, q.y)), 0.35, 0.22);
        vec2 g = vec2(q.x / 0.62, q.y / 0.78), gi = floor(g), gf = fract(g) - 0.5;
        float on = step(0.80 - 0.1 * row, hash(gi + id * 3.1)) * step(abs(q.x), W - 0.25) * step(q.y, H - 0.4);
        float wd = box(gf * vec2(0.62, 0.78), vec2(0.12, 0.19));
        vec3 wc = mix(C(0xffb050), C(0xffe6a8), hash(gi + 5.0));
        puta(max(wd, d), wc * 0.9, on);
    }
}
// mountains: folded paper peaks, one face in the light, their crests pale
void peaks(vec2 p, float row, float z) {
    float w = 11.0 - 2.5 * row, off = uD * uK * (0.6 + 0.35 * row) + row * 23.0, u = p.x + off;
    float i0 = floor(u / w);
    vec3 lit = mix(uHaze, mix(uSkyM, C(0x8a78c8), 0.35), 0.25 + 0.22 * row), dark = mix(lit, uSkyT, 0.45) * 0.86;
    for (int j = 0; j < 4; j++) {
        float id = i0 + float(j == 0 ? -1 : j == 1 ? 1 : j == 2 ? 0 : 2) ;
        vec2 h = hash2(vec2(id, 40.0 + row));
        float cx = (id + 0.5 + 0.5 * (h.y - 0.5)) * w, H = (12.0 - 2.7 * row) * (0.55 + 0.55 * h.x) * z;
        vec2 q = vec2(u - cx, p.y - GY + 1.0);
        float sl = H / (w * (0.62 + 0.2 * h.y));
        float jag = 0.16 * sin(q.y * 2.3 + id * 3.0) + 0.08 * sin(q.y * 5.1);
        float d = (abs(q.x + jag) * sl + q.y - H) / sqrt(1.0 + sl * sl);
        float ridge = q.x + 0.55 * sin(q.y * 0.9 + id * 5.0) * sat((H - q.y) * 0.25) + jag;
        vec3 c = mix(lit, dark, smoothstep(-0.04, 0.04, ridge));
        float cap = q.y - H * 0.72 + 0.45 * sin(q.x * 2.6 + id) - 0.2 * abs(fract(q.x * 0.9) - 0.5);
        c = mix(c, mix(c, vec3(1.0, 0.95, 0.9) * (0.25 + 0.75 * uLight), 0.75 - 0.35 * step(0.0, ridge)), step(0.0, cap) * step(row, 1.5) * (0.4 + 0.6 * h.x));
        c = mix(c, uHaze, 0.55 * smoothstep(6.0, 0.0, q.y));
        cut(d, c, 0.6, 0.18);
    }
}
void main() {
    vec2 p = screenP(vUv);
    gP = uPx; gA = vec4(0.0);
    p.y += uCamY * uK;
    float s = uD + p.x;
    float m = max(max(zRiver(uD), 0.85 * zWorks(uD)), max(zField(uD), max(zGlade(uD), 0.6 * zForest(uD))));
    if (m > 0.01) for (int r = 0; r < 3; r++) peaks(p, float(r), pop(m));
    if (zCity(uD - 25.0) > 0.0) { skyline(p, 0.0); skyline(p, 1.0); }
    // the forest's far wall: pale culms and crowns dissolving in the light
    float f = max(zForest(uD - 21.0), max(zForest(uD), zForest(uD + 21.0)));
    if (f > 0.01) {
        for (int r = 0; r < 2; r++) {
            float w = 1.25 + 0.55 * float(r), u = p.x + uD * uK * (1.0 + float(r)) + float(r) * 9.0, i0 = floor(u / w);
            for (int j = -1; j <= 1; j++) {
                float id = i0 + float(j);
                vec2 h = hash2(vec2(id, 70.0 + float(r)));
                float cx = (id + 0.5 + 0.7 * (h.x - 0.5)) * w, sx = cx - uD * uK * (1.0 + float(r)) - float(r) * 9.0;
                float z = popF(zForest(uD + sx), sx), top = GY + 26.0 * z - 1.0;
                vec2 q = vec2(u - cx - 0.02 * (h.y - 0.5) * (p.y - GY) * (p.y - GY) * 0.2, p.y);
                float rr = 0.10 + 0.09 * h.y + 0.05 * float(r);
                float nd = abs(fract(p.y / 2.1 + h.x * 9.0) - 0.5) * 2.1;
                float d = max(abs(q.x) - rr * (1.0 + 0.25 * exp(-(1.05 - nd) * 12.0)), p.y - top);
                put(d, mix(uHaze, mix(uLeaf[1].rgb, uLeaf[2].rgb, h.y), 0.22 + 0.2 * float(r)) * (0.95 + 0.2 * h.x));
            }
        }
    }
    frag = gA;
}
)";

inline const char* MID = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
//@ZONES
void town(vec2 p) {
    float w = 5.2, off = uD * uK, u = p.x + off, i0 = floor(u / w);
    for (int pass = 0; pass < 2; pass++)
    for (int j = -1; j <= 1; j++) {
        float id = i0 + float(j);
        if (int(mod(id, 2.0)) != pass) continue;
        vec2 h = hash2(vec2(id, 11.0)), h2 = hash2(vec2(id, 12.0));
        float cx = (id + 0.5 + 0.3 * (h.x - 0.5)) * w, z = pop(zCity(uD + cx - off));
        if (z < 0.02) continue;
        float W = 2.0 + 1.3 * h.y, H = (pass == 0 ? 11.0 : 8.5) + 4.5 * h2.x;
        vec2 q = vec2(u - cx, p.y - GY + (1.0 - z) * 20.0);
        q.x += (h2.y - 0.5) * 0.09 * q.y;
        vec3 wall = mix(uHaze, mix(C(0x5a3f9a), C(0x2f5f9a), h2.y), 0.55) * mix(0.62, 0.86, float(pass)) * (0.55 + 0.5 * uLight);
        float d = box(q - vec2(0.0, H * 0.5 - 6.0), vec2(W, H * 0.5 + 6.0));
        bool clock = h.x > 0.88;
        float k = fract(h.y * 9.0), top = q.y - H, rf;
        if (clock) { rf = max(abs(q.x) * 2.6 + top - W * 2.8, -top); }
        else if (k < 0.5) rf = max((abs(q.x) * 1.15 + top - (W + 0.35) * 1.15) * 0.66, -top);
        else if (k < 0.75) rf = max(abs(q.x) + top * 0.35 - W - 0.3, max(-top, top - 1.9));
        else rf = max(ell(vec2(q.x, top), vec2(W + 0.2, 2.2)), -top);
        vec3 roof = mix(wall, C(0x2a1a52), 0.5);
        cut(min(rf, d), wall, 0.4, 0.3);
        cut(rf, roof, 0.2, 0.25);
        ink(max(rf, 0.05 - abs(fract(top * 1.7) - 0.5) * 0.3), roof * 1.35, 0.6);
        if (k < 0.5 && !clock) cut(box(q - vec2(W * 0.5, H + 1.6), vec2(0.28, 1.0)), wall * 0.8, 0.15, 0.3);
        vec2 g = vec2((q.x + W) / (2.0 * W) * 3.0, q.y / 2.1), gi = floor(g);
        vec2 wq = (fract(g) - 0.5) * vec2(2.0 * W / 3.0, 2.1);
        float on = step(0.42, hash(gi + id * 7.3)) * step(gi.y, floor(H / 2.1) - 1.0) * step(0.0, gi.x) * step(gi.x, 2.0) * step(0.0, gi.y);
        float wd = arch(wq + vec2(0.0, 0.55), 0.32, 1.1);
        puta(wd, mix(C(0xff9c40), C(0xffdc90), hash(gi + 3.0 + id)) * 1.0, on);
        glow(uWarm * exp(-max(wd, 0.0) * 3.0) * 0.10 * sat(-d * 4.0), on);
        if (clock) {
            vec2 c = q - vec2(0.0, H - 1.6);
            float cd = length(c) - 1.15;
            glow(uWarm * exp(-max(cd, 0.0) * 0.9) * 0.25, 1.0);
            cut(cd - 0.16, roof, 0.1, 0.3);
            put(cd, C(0xfff0c0) * 1.2);
            float a1 = uTime * 0.05, a2 = uTime * 0.6;
            put(min(seg(c, vec2(0.0), 0.55 * vec2(sin(a1), cos(a1))), seg(c, vec2(0.0), 0.85 * vec2(sin(a2), cos(a2)))) - 0.07, roof * 0.6);
        }
    }
}
// smoke: a scroll of rings rising from (0, 0), leaning with the wind
void smoke(vec2 q, float r0, vec3 a, vec3 b, float seed) {
    if (q.y < -1.0 || abs(q.x - 0.45 * q.y) > 5.0) return;
    float ph = fract(uTime * 0.16 + seed);
    for (int i = 8; i >= 0; i--) {
        float t = (float(i) + ph) / 9.0;
        float r = r0 * (0.8 + 4.2 * t);
        vec2 c = vec2(t * t * 5.5 + 0.35 * sin(t * 9.0 + seed * 20.0), t * 9.0);
        float d = length(q - c) - r, al = smoothstep(0.0, 0.06, t) * (1.0 - smoothstep(0.55, 1.0, t));
        gA.rgb *= 1.0 - 0.15 * al * exp(-max(d, 0.0) / 0.25) * step(0.0, d);
        float k = floor(clamp(-d / r * 3.2, 0.0, 2.0));
        puta(d, mix(b, a, k * 0.5) * (1.0 + 0.2 * smoothstep(-2.0 * gP, 0.0, d)), al);
    }
}
void works(vec2 p) {
    float w = 8.5, off = uD * uK, u = p.x + off, i0 = floor(u / w);
    for (int pass = 0; pass < 2; pass++)
    for (int j = -1; j <= 1; j++) {
        float id = i0 + float(j);
        if (int(mod(id, 2.0)) != pass) continue;
        vec2 h = hash2(vec2(id, 21.0));
        float cx = (id + 0.5) * w, z = pop(zWorks(uD + cx - off));
        if (z < 0.02) continue;
        vec2 q = vec2(u - cx, p.y - GY + (1.0 - z) * 22.0);
        vec3 a = mix(uHaze, C(0x3a5f8a), 0.62) * (0.35 + 0.65 * uLight), b = mix(uHaze, C(0xd8604a), 0.75) * (0.35 + 0.65 * uLight);
        if (pass == 0) {      // a pair of tall chimneys and their smoke
            for (int c = 0; c < 2; c++) {
                float fc = float(c), H = 13.0 + 4.0 * h.x - 4.5 * fc;
                vec2 cq = q - vec2(-1.6 + 3.4 * fc, 0.0);
                float W = 0.85 - 0.028 * cq.y;
                smoke(cq - vec2(0.0, H), 0.55, mix(uHaze, vec3(1.0), 0.55), mix(uHaze, uSkyM, 0.35), h.y + fc * 0.37);
                float d = max(abs(cq.x) - W, cq.y - H);
                cut(d, mix(b, a, 0.15), 0.3, 0.3);
                float bd = fract(cq.y / 2.6 + 0.1);
                ink(max(d, 0.5 - bd), mix(uHaze, vec3(1.0, 0.92, 0.85), 0.8) * (0.4 + 0.6 * uLight), 1.0);
                ink(max(d, W * 0.25 - cq.x), a * 0.7, 0.28);
                cut(box(cq - vec2(0.0, H), vec2(W + 0.18, 0.2)), a * 0.8, 0.15, 0.3);
            }
        } else if (h.x < 0.5) {   // a gas holder in its frame
            float W = 3.3, H = 6.5 + 1.5 * h.y, rise = 4.6 + 1.2 * sin(uTime * 0.12 + h.y * 9.0);
            float d = box(q - vec2(0.0, rise * 0.5), vec2(W - 0.3, rise * 0.5));
            d = min(d, max(ell(q - vec2(0.0, rise), vec2(W - 0.3, 0.9)), rise - q.y));
            cut(d, mix(uHaze, C(0x2f9a94), 0.75) * (0.35 + 0.65 * uLight), 0.3, 0.3);
            ink(max(d, abs(fract(q.y / 1.5) - 0.5) * 1.5 - 0.07), a * 0.6, 0.5);
            ink(max(d, q.x + W * 0.35), vec3(1.0), 0.12);
            float fx = abs(fract(q.x / 1.65 + 0.5) - 0.5) * 1.65;
            float fr = max(fx - 0.08, max(abs(q.x) - W - 0.1, q.y - H));
            fr = min(fr, max(abs(abs(q.y - H * 0.5) - H * 0.5 + 0.1) - 0.09, abs(q.x) - W - 0.1));
            cut(fr, a * 0.62, 0.12, 0.2);
        } else {                  // halls with saw-tooth roofs
            float W = 4.3, H = 4.2 + 1.6 * h.y;
            float tx = fract((q.x + W) / 2.15), top = H + 1.7 * (1.0 - tx) * step(abs(q.x), W);
            float d = max(abs(q.x) - W, q.y - top);
            cut(d, mix(uHaze, C(0xa8486a), 0.7) * (0.35 + 0.65 * uLight), 0.3, 0.3);
            float gl = max(d, max(H + 0.12 - q.y, tx - 0.55));
            ink(gl + 0.1, mix(C(0xffd890), uSkyH, 0.4) * 1.05, 0.85);
            vec2 g = vec2(q.x / 1.4, q.y - H * 0.55);
            puta(max(box(vec2((fract(g.x) - 0.5) * 1.4, g.y), vec2(0.42, 0.75)), abs(q.x) - W + 0.3), mix(C(0xffc870) * 1.1, C(0x35588a) * uLight, step(0.45, hash(vec2(floor(g.x), id)))), 1.0);
        }
    }
}
// a hill of paper strips: fields in stripes following the slope
void hill(vec2 p, float y0, float amp, float freq, float seed, vec3 a, vec3 b, vec3 c3, float z, float stripes) {
    float x = p.x + seed * 17.0;
    float f = y0 + amp * (sin(x * freq) + 0.45 * sin(x * freq * 2.3 + seed)) - (1.0 - z) * 12.0;
    float sl = amp * freq * (cos(x * freq) + 1.03 * cos(x * freq * 2.3 + seed));
    float d = (p.y - f) / sqrt(1.0 + sl * sl);
    float dep = f - p.y;
    float fx = x + dep * (1.4 + 0.8 * sin(seed * 3.0)) ;             // furrows running down toward us
    float fld = floor(fx / 7.5), ff = fract(fx / 7.5);
    float hh = hash(vec2(fld, seed));
    vec3 c = hh < 0.36 ? a : hh < 0.7 ? b : c3;
    float per = 0.55 + 0.5 * hash(vec2(fld, seed + 2.0));
    float st = abs(fract((fx + dep * (hh - 0.5) * 2.0) / per / (1.0 + dep * 0.12)) - 0.5) * 2.0;
    c *= 1.0 - 0.20 * stripes * smoothstep(0.42, 0.58, st);
    c *= 1.0 - 0.28 * smoothstep(0.06, 0.0, min(ff, 1.0 - ff)) * stripes;
    c = mix(c, uHaze, 0.25 * smoothstep(3.0, 0.0, dep) );
    cut(d, c * uLight, 0.7, 0.28);
}
void main() {
    vec2 p = screenP(vUv);
    gP = uPx; gA = vec4(0.0);
    p.y += uCamY * uK;
    float off = uD * uK;
    if (zCity(uD - 26.0) > 0.0) town(p);
    if (max(zWorks(uD - 26.0), max(zWorks(uD), zWorks(uD + 26.0))) > 0.0) works(p);
    float zh = max(zField(uD), max(zGlade(uD), max(0.75 * zRiver(uD), 0.5 * zForest(uD))));
    if (zh > 0.01) {
        float zz = pop(zh);
        vec3 g1 = uLeaf[1].rgb, g2 = uLeaf[2].rgb, g3 = mix(C(0xf2c23a), uLeaf[3].rgb, 0.25);
        vec2 q = vec2(p.x + off * 0.75, p.y);
        hill(q, GY + 5.2, 1.3, 0.13, 1.0, mix(g1, uHaze, 0.35), mix(g2, uHaze, 0.35), mix(g3, uHaze, 0.35), zz, 0.5);
        // round trees and cypresses on the crest, a farm, a windmill
        float w = 5.0, u = p.x + off, i0 = floor(u / w);
        for (int j = -1; j <= 1; j++) {
            float id = i0 + float(j);
            vec2 h = hash2(vec2(id, 31.0));
            float cx = (id + 0.5 + 0.5 * (h.x - 0.5)) * w;
            float gy = GY + 2.6 + 1.1 * (sin((cx + 34.0) * 0.17) + 0.45 * sin((cx + 34.0) * 0.17 * 2.3 + 2.0)) - (1.0 - zz) * 14.0;
            vec2 t = vec2(u - cx, p.y - gy + 0.2);
            if (h.y < 0.13) {       // a windmill
                float d = max(abs(t.x) - 0.95 + 0.09 * t.y, abs(t.y - 1.8) - 2.6);
                cut(d, C(0xf6e6cc) * uLight, 0.3, 0.3);
                cut(max(abs(t.x) * 1.1 + t.y - 5.4, 4.2 - t.y), C(0xc0483a) * uLight, 0.2, 0.3);
                put(arch(t - vec2(0.0, 0.4), 0.3, 1.0), C(0x5a3040) * uLight);
                vec2 s = rot(uTime * 0.5 + h.x * 9.0) * (t - vec2(0.0, 4.1));
                vec2 as = abs(s);
                if (as.x < as.y) s = vec2(s.y, -s.x);
                s.x *= sign(s.x) ; 
                cut(max(box(s - vec2(1.75, 0.22), vec2(1.35, 0.26)), 0.0 - 1.0), C(0xfff4dc) * uLight, 0.2, 0.25);
                put(box(s - vec2(1.5, 0.0), vec2(1.5, 0.05)), C(0x6a3a3a) * uLight);
                put(length(t - vec2(0.0, 4.1)) - 0.18, C(0x6a3a3a) * uLight);
            } else if (h.y < 0.30) { // a farm
                cut(max(abs(t.x) - 1.5, abs(t.y - 0.9) - 1.1), C(0xfae8d0) * uLight, 0.3, 0.3);
                cut(max(abs(t.x) * 0.8 + t.y - 3.3, 1.9 - t.y), C(0xd2523a) * uLight, 0.2, 0.3);
                put(box(t - vec2(-0.6, 1.1), vec2(0.24, 0.32)), C(0x5a3a50) * uLight);
                put(box(t - vec2(0.55, 0.8), vec2(0.3, 0.7)), C(0x8a4a3a) * uLight);
            } else if (h.y < 0.62) {
                put(box(t - vec2(0.0, 0.8), vec2(0.13, 1.1)), C(0x5a3a3a) * uLight);
                roundTree(t - vec2(0.0, 2.2), 1.15 + 0.6 * h.x, mix(uLeaf[0].rgb, uHaze, 0.2) * uLight, mix(uLeaf[2].rgb, uHaze, 0.1) * uLight, h.x);
            } else if (h.y < 0.78) {
                cut(ell(t - vec2(0.0, 1.9), vec2(0.55, 2.3)), mix(uLeaf[0].rgb, uHaze, 0.2) * uLight, 0.2, 0.3);
                ink(ell(t - vec2(-0.15, 2.1), vec2(0.28, 1.8)), mix(uLeaf[1].rgb, uHaze, 0.1) * uLight, 0.9);
            }
        }
        hill(vec2(p.x + off, p.y), GY + 2.6, 1.1, 0.17, 2.0, g1, g2, g3, zz, 1.0);
    }
    // the forest's middle culms
    if (max(zForest(uD - 21.0), max(zForest(uD), zForest(uD + 21.0))) > 0.0) {
        for (int r = 0; r < 2; r++) {
            float fr = float(r), w = 2.5 + 0.8 * fr, u = p.x + off * (1.0 + 0.35 * fr) + 5.0 * fr, i0 = floor(u / w);
            for (int j = -2; j <= 2; j++) {
                float id = i0 + float(j);
                vec2 h = hash2(vec2(id, 50.0 + fr));
                float cx = (id + 0.5 + 0.6 * (h.x - 0.5)) * w, z = popF(zForest(uD + cx - off * (1.0 + 0.35 * fr) - 5.0 * fr), cx - off * (1.0 + 0.35 * fr) - 5.0 * fr);
                if (z < 0.02) continue;
                float bend = (h.y - 0.5) * 0.010 + 0.0012 * sin(uTime * 0.5 + id);
                float y = p.y - GY + (1.0 - z) * 24.0;
                vec2 q = vec2(u - cx - bend * y * y, y);
                float hz = 0.30 - 0.14 * fr;
                vec3 a = mix(uLeaf[0].rgb, uHaze, hz + 0.1) * uLight, b = mix(uLeaf[2].rgb, uHaze, hz) * uLight;
                culm(q, 0.20 + 0.12 * h.y + 0.05 * fr, 2.3 + h.x, a * 1.25, b, h.x, 0.0);
                for (int k = 0; k < 2; k++) {
                    float yy = 7.5 + 7.0 * float(k) + 5.0 * h.y;
                    spray(q - vec2(0.0, yy), 1.8 + 0.7 * h.x, (k == 0) == (h.x > 0.5) ? 1.0 : -1.0, a, b, h.y + float(k));
                }
            }
        }
        // a bank of ferns at their feet
        float z = zForest(uD), x = p.x + off * 1.4, f = GY + 1.6 + 0.5 * sin(x * 0.5) + 0.35 * sin(x * 1.3) - (1.0 - pop0(z)) * 10.0;
        cut(p.y - f - 0.35 * abs(sin(x * 2.4)), mix(uLeaf[0].rgb, uHaze, 0.12) * uLight, 0.5, 0.3);
    }
    frag = gA;
}
)";

// ------------------------------------------------------------------------------------------------ the near sheet: the street's houses...
inline const char* NEAR = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
//@ZONES
vec3 wallOf(float h) {
    return h < 0.17 ? C(0xb03a5a) : h < 0.34 ? C(0x2c8496) : h < 0.5 ? C(0xd8743c) : h < 0.67 ? C(0x5a4cb4) : h < 0.84 ? C(0xe0a03c) : C(0x3c8a68);
}
void shop(vec2 q, float W, vec2 h, vec3 wall) {
    float k = floor(h.x * 5.0);
    vec3 wood = mix(C(0x5a2440), C(0x204a5c), step(0.5, h.y)) * uLight * 1.2;
    cut(box(q - vec2(0.0, 2.3), vec2(W - 0.15, 2.45)), wood, 0.2, 0.3);
    // the shop window, glowing, its goods on two shelves
    vec2 g = q - vec2(-0.9, 2.35);
    float gw = W - 1.75, d = rbox(g, vec2(gw, 1.55), 0.25);
    glow(uWarm * exp(-max(d, 0.0) / 1.6) * 0.22, 1.0);
    put(d - 0.14, C(0xe8c890) * uLight * 1.2);
    put(d, mix(C(0xff8a30), C(0xffe2a0), sat(0.62 + 0.3 * g.y)) * 1.35);
    for (int s = 0; s < 2; s++) {
        float sy = -1.5 + 1.45 * float(s);
        ink(max(box(g - vec2(0.0, sy), vec2(gw, 0.07)), d), C(0x7a3a2a), 1.0);
        float sp = 0.86, gx = g.x / sp, gi = floor(gx);
        vec2 c = vec2((fract(gx) - 0.5) * sp, g.y - sy - 0.07);
        float r = hash(vec2(gi + 9.0 * float(s), h.y * 50.0));
        vec3 gc = r < 0.25 ? C(0xc22f4a) : r < 0.5 ? C(0x2a7f86) : r < 0.75 ? C(0x8a3f9a) : C(0xe06a2a);
        float it;
        if (k < 1.0) it = min(ell(c - vec2(0.0, 0.24), vec2(0.36, 0.25)), 9.0);                                       // loaves
        else if (k < 2.0) it = min(max(abs(c.x) - 0.10 - 0.1 * c.y, abs(c.y - 0.2) - 0.2), length(c - vec2(0.0, 0.66)) - 0.27);   // flowers in pots
        else if (k < 3.0) it = max(abs(fract(c.x * 4.6) - 0.5) / 4.6 - 0.085, max(abs(c.x) - 0.40, abs(c.y - 0.42) - 0.42 + 0.14 * hash(vec2(floor(c.x * 4.6 + gi * 4.0), r))));   // books
        else if (k < 4.0) it = min(ell(c - vec2(0.0, 0.3), vec2(0.27, 0.27)), min(abs(length(c - vec2(0.3, 0.34)) - 0.13) - 0.04, box(c - vec2(0.0, 0.62), vec2(0.06, 0.06))));   // teapots
        else it = min(length(c - vec2(0.0, 0.26)) - 0.26, min(length(c - vec2(-0.15, 0.6)) - 0.11, min(length(c - vec2(0.15, 0.6)) - 0.11, length(c - vec2(0.0, 0.5)) - 0.18)));   // little bears
        ink(max(it, d + 0.05), gc * 0.75, 1.0);
        ink(max(it + 0.12, max(d + 0.05, c.x + 0.05)), gc * 1.5, 0.7);
    }
    put(max(abs(g.x) - 0.05, d), C(0x7a3a2a) * uLight * 1.4);
    // the door, its panes lit
    vec2 dq = q - vec2(W - 1.25, 0.0);
    cut(arch(dq, 0.72, 3.5), C(0x8a3048) * uLight * 1.3, 0.15, 0.4);
    put(arch(dq - vec2(0.0, 1.35), 0.48, 1.85), C(0xffc468) * 1.2);
    put(length(dq - vec2(-0.5, 1.2)) - 0.08, C(0xffe0a0));
    // the awning: strips of two papers, scalloped
    float ay = q.y - 4.25, ax = q.x * (1.0 - 0.06 * ay), aw = W + 0.35;
    float str = ax / 0.62, si = floor(str), sf = fract(str) - 0.5;
    float sc = -0.02 - 0.32 * sqrt(max(0.0, 1.0 - 4.0 * sf * sf));
    float ad = max(abs(ax) - aw, max(ay - 1.25, sc - ay));
    vec3 ac = mix(wallOf(fract(h.y * 7.3)), C(0xfff0d8), step(0.5, fract(si * 0.5) * 2.0)) * uLight * 1.35;
    ac += uWarm * 0.10 * smoothstep(0.8, -0.3, ay);
    cut(ad, ac, 0.35, 0.5);
    ink(max(ad, abs(ay - 0.02) - 0.03), C(0x301030), 0.35);
    // a sign hung on its bracket
    vec2 sq = q - vec2(-W - 0.25, 6.7);
    sq = rot(0.05 * sin(uTime * 1.1 + h.x * 20.0)) * (sq - vec2(0.0, 0.9)) + vec2(0.0, 0.9);
    put(box(sq - vec2(0.35, 1.05), vec2(0.85, 0.06)), C(0x20142c));
    float sd = length(sq) - 0.86;
    glow(uWarm * exp(-max(sd, 0.0)) * 0.2, 1.0);
    cut(sd, C(0xffe8b8) * 1.05, 0.3, 0.4);
    float ic;
    if (k < 1.0) ic = max(length(sq) - 0.55, 0.42 - length(sq - vec2(0.3, 0.12)));                    // a croissant (or the moon)
    else if (k < 2.0) { float an = atan(sq.y, sq.x); ic = min(length(sq) - 0.36 - 0.16 * cos(an * 5.0), 9.0); }   // a flower
    else if (k < 3.0) ic = max(abs(abs(sq.x) - 0.27) - 0.23, abs(sq.y - 0.12 * abs(sq.x)) - 0.34);     // an open book
    else if (k < 4.0) ic = min(max(length(sq - vec2(-0.08, 0.12)) - 0.42, sq.y - 0.12), abs(length(sq - vec2(0.36, 0.0)) - 0.15) - 0.05);   // a cup
    else ic = min(max(ell(sq - vec2(-0.1, 0.0), vec2(0.45, 0.26)), -1.0), max(abs(sq.y) - (sq.x - 0.22) * 0.9, sq.x - 0.58));   // a fish
    ink(ic, wallOf(fract(h.x * 5.0 + 0.3)) * 0.8, 1.0);
}
void house(vec2 q, float id, vec2 h, float shopZ) {
    vec2 h2 = hash2(vec2(id, 5.0)), h3 = hash2(vec2(id, 6.0));
    float W = 3.1 + 1.2 * h.x, H = 7.4 + 5.0 * h.y + (shopZ > 0.5 ? 1.4 : 0.0);
    float ln = (h2.x - 0.5) * 0.085;
    q.x += ln * q.y + 0.14 * sin(q.y * 0.42 + h.y * 9.0);                      // it leans, like a house drawn by hand
    vec3 wall = wallOf(h2.y) * uLight;
    wall *= 0.92 + 0.16 * sat(q.y / H);
    float top = q.y - H, k = h3.x, rf;
    float d = box(q - vec2(0.0, H * 0.5 - 2.0), vec2(W, H * 0.5 + 2.0));
    float eave = W + 0.45;
    if (k < 0.34) rf = max((abs(q.x) * 1.35 + top - eave * 1.35) * 0.6, -top - 0.1);                                          // a steep gable
    else if (k < 0.55) rf = max(abs(q.x) + top * 0.28 - eave, max(-top - 0.1, top - 3.0));      // a mansard
    else if (k < 0.75) rf = max(ell(vec2(q.x, top), vec2(eave, 3.4)), -top - 0.1);                                             // a barrel
    else { float st = floor((eave - abs(q.x)) / 0.85) * 0.95; rf = max(abs(q.x) - W, max(top - min(st, 3.4), -top - 0.1)); }    // a stepped gable
    vec3 roof = (h2.x < 0.5 ? C(0x3a2f7a) : h2.x < 0.75 ? C(0x8a2f4a) : C(0x1f5a6e)) * uLight * 1.05;
    // chimney, its smoke
    vec2 cq = q - vec2(W * (h3.y > 0.5 ? 0.55 : -0.5), H + 2.0);
    cut(box(cq, vec2(0.42, 1.7)), wall * 0.75, 0.2, 0.3);
    cut(box(cq - vec2(0.0, 1.75), vec2(0.58, 0.18)), wall * 1.1, 0.12, 0.3);
    cut(d, wall, 0.5, 0.4);
    if (k >= 0.75) cut(rf, wall * 1.12, 0.3, 0.3);
    else {
        cut(rf, roof, 0.3, 0.4);
        float ty = top / 0.62, ti = floor(ty), tx = q.x / 0.72 + 0.5 * mod(ti, 2.0);                                            // paper scales
        vec2 tq = vec2((fract(tx) - 0.5) * 0.72, (fract(ty)) * 0.62);
        float sc = 0.60 - length(vec2(tq.x, (tq.y - 0.62) * 0.75)) * 1.4;
        ink(rf + 0.12, roof * (0.86 + 0.35 * hash(vec2(ti, floor(tx) + id))), 0.55);
        ink(max(abs(length(vec2(tq.x, tq.y - 0.60)) - 0.42) - 0.035, rf + 0.05), roof * 0.55, 0.7);
    }
    // snow lying on the roof
    if (uSnow > 0.01) cut(max(rf - 0.14, -(rf + 0.42 + 0.16 * sin(q.x * 2.7 + id * 3.0))) + (1.0 - uSnow) * 2.0 + 9.0 * step(top, 0.10), C(0xeaf2ff) * mix(uLight, vec3(0.75), 0.25), 0.2, 0.35);
    // the eave, string courses, a stone base
    cut(box(q - vec2(0.0, H), vec2(eave, 0.16)), wall * 1.35, 0.18, 0.4);
    // a round window in the gable
    if (k < 0.34 || k >= 0.75) window(q - vec2(0.0, H + 1.5), vec2(0.55), 0.9, step(0.35, h3.y), C(0xfff0d8) * uLight, false);
    else if (k < 0.55) { vec2 w = vec2(abs(q.x) - 1.5, top - 1.45); cut(max(abs(w.x) + w.y - 1.35, 0.9 - w.y), roof * 1.4, 0.15, 0.3); window(w, vec2(0.5, 0.75), 0.9, step(0.5, h3.y), C(0xfff0d8) * uLight, false); }
    // the windows
    float base = shopZ > 0.5 ? 6.0 : 1.2, st = 3.35, n = floor((H - base) / st), y = (q.y - base) / st, fi = floor(y);
    float nc = W > 3.7 ? 3.0 : 2.0, cw = 2.0 * W / nc, cx = (q.x + W) / cw, ci = floor(cx);
    if (fi >= 0.0 && fi < n && ci >= 0.0 && ci < nc) {
        vec2 wh = hash2(vec2(id * 3.0 + ci, fi + 20.0));
        bool door = shopZ < 0.5 && fi < 0.5 && ci == floor(h3.y * nc);
        vec2 wq = vec2((cx - ci - 0.5) * cw, (y - fi - 0.52) * st);
        if (!door && wh.y > 0.08) window(wq, vec2(0.60 + 0.12 * h.x, 0.98), h2.x > 0.4 ? 0.9 * wh.x + 0.1 * step(0.5, h2.x) : wh.x * 0.5, step(0.42, wh.y), C(0xffecd0) * uLight * 1.05, true);
        if (!door && h2.x < 0.4 && wh.y > 0.08) {                              // shutters
            float sh = box(vec2(abs(wq.x) - 1.02, wq.y), vec2(0.24, 0.98));
            cut(sh, roof * 1.5, 0.12, 0.35);
            ink(max(sh + 0.06, abs(fract(wq.y * 3.2) - 0.5) - 0.18), roof * 0.7, 0.6);
        }
    }
    if (shopZ > 0.5) shop(q, W, hash2(vec2(id, 8.0)), wall);
    else {                                                                      // the door, up two steps, a lamp over it
        float dc = -W + (floor(h3.y * nc) + 0.5) * cw;
        vec2 dq = q - vec2(dc, 0.0);
        cut(arch(dq - vec2(0.0, 0.5), 1.02, 4.0), C(0xffe6c0) * uLight, 0.2, 0.35);
        put(arch(dq - vec2(0.0, 0.5), 0.82, 3.75), wallOf(fract(h2.y + 0.45)) * uLight * 0.9);
        put(max(length(dq - vec2(0.0, 3.4)) - 0.66, 3.45 - dq.y), C(0xffc060) * 1.3);
        ink(min(box(vec2(abs(dq.x) - 0.36, dq.y - 2.55), vec2(0.22, 0.42)), box(vec2(abs(dq.x) - 0.36, dq.y - 1.35), vec2(0.22, 0.42))), vec3(0.0), 0.22);
        put(length(dq - vec2(0.55, 1.9)) - 0.09, C(0xffe0a0));
        glow(uWarm * exp(-length(dq - vec2(0.0, 3.9)) * 0.9) * 0.35, 1.0);
        cut(box(dq - vec2(0.0, 0.15), vec2(1.5, 0.18)), C(0xc8b8d8) * uLight, 0.15, 0.3);
        cut(box(dq - vec2(0.0, 0.42), vec2(1.2, 0.12)), C(0xd8c8e8) * uLight, 0.15, 0.3);
    }
    // ivy climbing a corner
    if (h2.x > 0.7) for (int i = 0; i < 9; i++) {
        vec2 v = vec2(W - 0.15 + 0.22 * sin(float(i) * 2.1), 0.6 + float(i) * 0.72);
        float a = float(i) * 2.4 + id;
        cut(length(q - v - 0.12 * vec2(cos(a), sin(a))) - 0.34 + 0.02 * float(i), mix(uLeaf[0].rgb, uLeaf[2].rgb, hash(vec2(id, float(i)))) * uLight, 0.1, 0.3);
    }
}
void street(vec2 p) {
    float w = 7.0, off = uD * uK, u = p.x + off, i0 = floor(u / w);
    for (int pass = 0; pass < 2; pass++)
    for (int j = -1; j <= 1; j++) {
        float id = i0 + float(j);
        if (int(mod(id, 2.0)) != pass) continue;
        vec2 h = hash2(vec2(id, 4.0));
        float cx = (id + 0.5) * w, s = uD + cx - off, z = pop(zCity(s));
        if (z < 0.02) continue;
        house(vec2(u - cx, p.y - GY - 0.45 + (1.0 - z) * 26.0), id, h, zShop(s));
    }
    // strings of lanterns over the shopping street
    float z = max(zShop(uD - 12.0), max(zShop(uD), zShop(uD + 12.0)));
    if (z > 0.01) for (int r = 0; r < 2; r++) {
        float span = 13.0 + 4.0 * float(r), x = u * (1.0 + 0.12 * float(r)) + 5.0 * float(r), si = floor(x / span), f = fract(x / span) - 0.5;
        float y0 = GY + 12.6 + 2.6 * float(r) + hash(vec2(si, 3.0));
        float line = y0 - 2.6 * (1.0 - 4.0 * f * f);
        put(abs(p.y - line) - 0.035 + 9.0 * step(0.3, uFold), C(0x180c24));
        float lp = 1.62, li = floor(x / lp), lx = (li + 0.5) * lp, lf = fract(lx / span) - 0.5;
        float ly = y0 - 2.6 * (1.0 - 4.0 * lf * lf) - 0.75;
        float on = zShop(uD + p.x) * (1.0 - uFold), sw = 0.10 * sin(uTime * 0.9 + li * 1.3);
        vec3 lc = hash(vec2(li, 9.0)) < 0.4 ? C(0xff5a3a) : hash(vec2(li, 9.0)) < 0.7 ? C(0xffb03a) : C(0xff7a9a);
        if (on > 0.4 && floor(lx / span) == si) lantern(vec2(x - lx - sw, p.y - ly), 0.56, lc * 1.25, 1.0);
    }
}
)" R"(
// ...the terminus's warehouses, crates and crane...
void yard(vec2 p) {
    float w = 10.5, off = uD * uK, u = p.x + off, i0 = floor(u / w);
    for (int j = -1; j <= 1; j++) {
        float id = i0 + float(j);
        vec2 h = hash2(vec2(id, 61.0));
        float cx = (id + 0.5) * w, z = pop(zWorks(uD + cx - off));
        if (z < 0.02) continue;
        vec2 q = vec2(u - cx, p.y - GY - 0.45 + (1.0 - z) * 22.0);
        if (h.x < 0.55) {      // a brick warehouse, its great arched windows, a gantry
            float W = 4.7, H = 6.2 + 2.0 * h.y, top = q.y - H;
            vec3 b = (h.y < 0.5 ? C(0xc2503a) : C(0xa83e58)) * uLight;
            float d = min(box(q - vec2(0.0, H * 0.5), vec2(W, H * 0.5)), max((abs(q.x) * 0.62 + top - W * 0.62) * 0.85, -top));
            cut(d, b, 0.5, 0.4);
            vec2 br = vec2(q.x / 0.9 + 0.5 * mod(floor(q.y / 0.42), 2.0), q.y / 0.42);
            ink(max(d + 0.1, 0.5 - step(0.82, hash(floor(br)))), b * 1.45, 0.5);
            cut(max(abs(abs(q.x) * 0.62 + top - W * 0.62) - 0.16, abs(q.x) - W - 0.3), b * 0.45, 0.2, 0.4);
            float cxw = q.x / 2.6, ci = floor(cxw + 0.5);
            vec2 wq = vec2((cxw - ci) * 2.6, q.y - 2.2);
            if (abs(ci) < 1.5) {
                float a = arch(wq, 0.85, 3.4);
                put(a - 0.16, C(0xf4e0c8) * uLight);
                put(a, mix(C(0x2a6a8a) * uLight, C(0xffcf80) * 1.15, step(0.4, hash(vec2(ci, id)))));
                put(max(min(abs(wq.x), abs(fract(wq.y / 0.9) - 0.5) * 0.9) - 0.045, a), C(0x5a2a3a) * uLight);
            }
            window(q - vec2(0.0, H + 1.15), vec2(0.6), 0.9, 1.0, C(0xf4e0c8) * uLight, false);
        } else {               // containers stacked by a crane
            for (int c = 0; c < 5; c++) {
                float fc = float(c);
                vec2 cc = c < 3 ? vec2(-3.1 + 3.2 * fc, 1.05) : vec2(-1.7 + 3.3 * (fc - 3.0), 3.15);
                vec2 b = q - cc;
                float d = rbox(b, vec2(1.52, 1.0), 0.1), hh = hash(vec2(id, fc));
                vec3 k = (hh < 0.25 ? C(0x2a8a94) : hh < 0.5 ? C(0xe0903a) : hh < 0.75 ? C(0xc2405a) : C(0x5a5ab4)) * uLight;
                cut(d, k, 0.3, 0.45);
                ink(max(d + 0.16, abs(fract(b.x * 2.4) - 0.5) - 0.2), k * 0.62, 0.8);
            }
            vec3 st = C(0xf0b030) * uLight;
            vec2 k = q - vec2(4.2, 0.0);
            cut(box(k - vec2(0.0, 5.5), vec2(0.28, 5.5)), st, 0.2, 0.35);
            cut(seg(k, vec2(-6.4, 11.2), vec2(2.4, 11.2)) - 0.26, st, 0.2, 0.35);
            put(min(seg(k, vec2(0.0, 12.6), vec2(-6.0, 11.2)), seg(k, vec2(0.0, 12.6), vec2(2.2, 11.2))) - 0.05, st * 0.5);
            float hy = 6.8 + 1.2 * sin(uTime * 0.23 + id);
            put(max(abs(k.x + 5.2) - 0.04, abs(k.y - 0.5 * (11.0 + hy)) - 0.5 * (11.0 - hy)), st * 0.4);
            cut(rbox(k - vec2(-5.2, hy - 0.8), vec2(1.2, 0.7), 0.1), C(0x2a8a94) * uLight, 0.2, 0.4);
        }
    }
}
// ...the fields' last rise, sunflowers and haystacks...
void meadow(vec2 p, float z, float gl) {
    float x = p.x + uD * uK, zz = pop(z);
    float f = GY + 1.5 + 0.5 * sin(x * 0.21) + 0.25 * sin(x * 0.53) - (1.0 - zz) * 8.0;
    float w = 3.4, i0 = floor(x / w);
    for (int j = -1; j <= 1; j++) {
        float id = i0 + float(j);
        vec2 h = hash2(vec2(id, 71.0));
        float cx = (id + 0.5 + 0.4 * (h.x - 0.5)) * w;
        vec2 q = vec2(x - cx, p.y - f);
        if (gl < 0.5 && h.y < 0.22) {          // a haystack in rolls
            float d = length(q - vec2(0.0, 1.0)) - 1.15;
            cut(d, C(0xf0b83a) * uLight, 0.3, 0.4);
            ink(max(d, abs(fract((length(q - vec2(0.0, 1.0)) - 0.12 * atan(q.y - 1.0, q.x) / 3.14159) * 3.2) - 0.5) - 0.2), C(0xc07a24) * uLight, 0.75);
        } else if (gl < 0.5 && h.y < 0.7) {    // sunflowers
            for (int s = 0; s < 3; s++) {
                float fs = float(s), hh = 1.9 + 0.9 * hash(vec2(id, fs + 3.0)), sx = -0.9 + 0.9 * fs;
                vec2 st = q - vec2(sx + 0.05 * sin(uTime * 0.8 + id + fs) * q.y, 0.0);
                put(max(abs(st.x) - 0.055, abs(st.y - hh * 0.5) - hh * 0.5), uLeaf[0].rgb * uLight);
                cut(leafD(rot(-0.6) * (st - vec2(0.0, hh * 0.4)), 0.75, 0.16, 0.2), uLeaf[1].rgb * uLight, 0.1, 0.3);
                vec2 c = st - vec2(0.0, hh);
                float an = atan(c.y, c.x), r = length(c);
                cut(r - 0.52 - 0.09 * cos(an * 13.0), C(0xffc022) * uLight, 0.15, 0.35);
                cut(r - 0.25, C(0x7a3418) * uLight, 0.1, 0.4);
            }
        } else if (h.y > (gl > 0.5 ? 0.45 : 0.86)) {
            put(box(q - vec2(0.0, 0.9), vec2(0.14, 1.2)), C(0x6a3a3a) * uLight);
            vec3 a = gl > 0.5 ? mix(uLeaf[0].rgb, uLeaf[3].rgb, 0.65) : uLeaf[0].rgb, b = gl > 0.5 ? uLeaf[3].rgb : uLeaf[2].rgb;
            roundTree(q - vec2(0.0, 2.9), 1.5 + 0.7 * h.x, a * uLight, b * uLight, h.x);
        }
    }
    cut(p.y - f - 0.18 * abs(sin(x * 3.1)), uLeaf[1].rgb * uLight * 0.95, 0.5, 0.35);
    cut(p.y - f + 0.75 - 0.15 * abs(sin(x * 2.3 + 1.0)), uLeaf[1].rgb * uLight * 0.72, 0.4, 0.3);
}
// ...the forest's big culms, its stone lanterns
void forest(vec2 p) {
    float w = 4.6, off = uD * uK, u = p.x + off, i0 = floor(u / w);
    for (int j = -2; j <= 2; j++) {
        float id = i0 + float(j);
        vec2 h = hash2(vec2(id, 81.0));
        float cx = (id + 0.5 + 0.55 * (h.x - 0.5)) * w, z = popF(zForest(uD + cx - off), cx - off);
        if (z < 0.02) continue;
        float y = p.y - GY + (1.0 - z) * 25.0, bend = (h.y - 0.5) * 0.007 + 0.0008 * sin(uTime * 0.45 + id * 2.0);
        vec2 q = vec2(u - cx - bend * y * y, y);
        vec3 a = uLeaf[0].rgb * uLight, b = uLeaf[2].rgb * uLight;
        culm(q, 0.42 + 0.16 * h.y, 3.2 + 1.2 * h.x, mix(uLeaf[0].rgb, uLeaf[1].rgb, 0.45) * uLight, uLeaf[2].rgb * uLight, h.x, 0.0);
        for (int k = 0; k < 3; k++) {
            float yy = 5.5 + 5.6 * float(k) + 2.5 * h.y;
            spray(q - vec2(0.0, yy), 2.5 + 0.9 * h.x, (k % 2 == 0) == (h.x > 0.5) ? 1.0 : -1.0, a, b, h.y + 1.7 * float(k));
        }
    }
    float z = max(zForest(uD), 0.0), x = u, f = GY + 0.8 + 0.35 * sin(x * 0.6) - (1.0 - pop0(z)) * 8.0;
    // ferns
    float fw = 2.6, fi = floor(x / fw);
    for (int j = -1; j <= 1; j++) {
        float id = fi + float(j);
        vec2 h = hash2(vec2(id, 91.0));
        vec2 q = vec2(x - (id + 0.5) * fw, p.y - f);
        for (int k = 0; k < 7; k++) {
            float a = 0.35 + 2.45 * float(k) / 6.0;
            cut(leafD(rot(-a) * q, 1.3 + 0.7 * h.x, 0.13, a < 1.57 ? 0.35 : -0.35), mix(uLeaf[0].rgb, uLeaf[2].rgb, 0.15 + 0.5 * hash(vec2(id, float(k)))) * uLight, 0.12, 0.3);
        }
    }
    cut(p.y - f - 0.15 * abs(sin(x * 2.6)), uLeaf[0].rgb * uLight * 0.9, 0.4, 0.35);
}
void main() {
    vec2 p = screenP(vUv);
    gP = uPx; gA = vec4(0.0);
    p.y += uCamY * uK;
    if (zCity(uD - 30.0) > 0.0) street(p);
    if (max(zWorks(uD - 26.0), max(zWorks(uD), zWorks(uD + 26.0))) > 0.0) yard(p);
    float zf = zField(uD), zg = zGlade(uD);
    if (max(zf, zg) > 0.0) meadow(p, max(zf, zg), step(zf, zg));
    if (max(zForest(uD - 25.0), max(zForest(uD), zForest(uD + 25.0))) > 0.0) forest(p);
    // a chorus: paper lanterns let go into the sky, rising slowly, one in four glowing up on each beat
    if (uPeak > 0.01 && uDream < 0.99) {
        for (int r = 0; r < 2; r++) {
            float fr = float(r), cw = 4.6 + 2.0 * fr;
            vec2 q = vec2(p.x + uD * uK * (0.8 + 0.3 * fr) + 7.0 * fr, p.y - uTime * (0.55 + 0.25 * fr));
            vec2 id = floor(q / cw), h = hash2(id + 40.0 * fr);
            if (h.x > 0.72) continue;
            vec2 c = (fract(q / cw) - 0.5) * cw - (h - 0.5) * vec2(0.5, 0.3) * cw - vec2(0.25 * sin(uTime * 0.5 + h.y * 30.0), 0.0);
            float on = uPeak * (1.0 - uDream) * smoothstep(-6.0, 1.0, p.y);
            float beat = exp(-fract(uBeat) * 3.5) * step(0.75, fract(h.y * 5.0 + 0.25 * floor(uBeat)));
            vec3 lc = h.y < 0.4 ? C(0xff9a40) : h.y < 0.7 ? C(0xffc860) : C(0xff7a70);
            vec4 k = gA;
            float rr = (0.42 + 0.22 * fr) * (0.8 + 0.4 * h.y);
            // a tapered lantern, its flame low inside
            float d = max(abs(c.x) - rr * (0.78 + 0.18 * c.y / rr), abs(c.y) - rr * 0.95) - 0.08 * rr;
            d = min(d, max(ell(c - vec2(0.0, 0.9 * rr), vec2(1.03 * rr, 0.5 * rr)), 0.85 * rr - c.y));
            glow(lc * exp(-max(d, 0.0) / (rr * 0.8)) * (0.35 + 0.35 * beat), smoothstep(0.5, 0.26, abs(fract(q.x / cw) - 0.5)) * smoothstep(0.5, 0.26, abs(fract(q.y / cw) - 0.5)));
            put(d, lc * (0.80 + 0.75 * exp(-length(c + vec2(0.0, 0.55 * rr)) / rr * 1.5) + 0.35 * beat));
            put(max(d, abs(c.y + rr * 1.0) - 0.05 * rr), lc * 0.45);
            gA = mix(k, gA, on);
        }
    }
    frag = gA;
}
)";

// ------------------------------------------------------------------------------------------------ the train
inline const char* TRAIN = R"(
uniform float uTrainX, uDoor;         // its rear's place, its doors open 0..1
const float PLAT = -20.4;
float trackY(float x) { float t = sat((x - 500.0) / 140.0); return PLAT + (GY - PLAT) * t * t * (3.0 - 2.0 * t); }
const float TL = 37.0;                // its length; the cub's door is 30 from the rear
// its outline: rounded ends, the front one a nose
float trainBody(vec2 l) {
    float d = rbox(l - vec2(TL * 0.5, 3.9), vec2(TL * 0.5, 3.45), 1.5);
    return max(d, (l.x - TL + 1.3) * 0.8 + (l.y - 6.0) * 0.42);
}
float carGap(vec2 l) { return abs(l.x - 17.6); }
// the big round-cornered windows of the near side; the door's opening
float winHoles(vec2 l) {
    float d = 1e3;
    float c = (l.x - 2.4) / 4.05, i = clamp(floor(c), 0.0, 7.0);
    float cx = 2.4 + (i + 0.5) * 4.05;
    if (i != 3.0 && i < 6.0) d = rbox(l - vec2(cx, 4.55), vec2(1.72, 1.55), 0.55);
    return d;
}
float doorHole(vec2 l) { return rbox(l - vec2(30.0, 3.7), vec2(2.15, 2.95), 0.5); }
)";

// ------------------------------------------------------------------------------------------------ the way itself (the near plane)
inline const char* STAGE = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
//@ZONES
//@TRAIN
uniform sampler2D uBack;              // what stands behind, to be mirrored in the wet ground and the water
uniform vec3 uHall;                   // the subway's light
vec3 mirror(vec2 p, float line, float amp, float str) {
    float dy = line - p.y;
    float wob = amp * (sin(p.y * 7.0 + uTime * 1.6 + 2.0 * sin(p.x * 0.6)) * 0.6 + sin(p.y * 15.0 - uTime * 2.1 + p.x) * 0.4) * (0.4 + dy * 0.25);
    vec2 q = vec2(p.x + wob, line + dy * str + 0.4);
    vec2 uv = (q - uViewC) / uViewH * 0.5 + 0.5;
    return textureLod(uBack, clamp(uv, 0.001, 0.999), 1.0).rgb;
}
// the earth's cut: strips of paper, things asleep in them
void earth(vec2 w, float top) {
    float dep = top - w.y;
    float wv = 0.35 * sin(w.x * 0.21) + 0.22 * sin(w.x * 0.57 + 1.0);
    float k = (dep + wv) / 1.75, i = floor(k), f = fract(k);
    vec3 a = C(0x8a4a3c), b = C(0x3a2350);
    vec3 c = mix(a, b, sat(i / 7.0));
    c = mix(c, C(0xc07a48), 0.30 * step(0.6, hash(vec2(i, 2.0))));
    c *= 1.0 - 0.35 * exp(-f * 1.75 / 0.22) * step(0.5, i);                  // each strip under the shadow of the one above
    c *= 1.0 + 0.22 * smoothstep(2.0 * gP / 1.75, 0.0, 1.0 - f);
    put(-1.0, c * mix(uLight, vec3(0.75, 0.68, 0.8), 0.55));
    // pebbles, shells, bones, a pot
    vec2 g = vec2(w.x / 3.3, (w.y + wv) / 2.1), id = floor(g);
    vec2 h = hash2(id + 17.0);
    vec2 q = (fract(g) - 0.5) * vec2(3.3, 2.1) - (h - 0.5) * vec2(1.6, 0.7);
    vec3 pc = mix(C(0xe8c090), C(0xb87ab0), h.y) * mix(uLight, vec3(0.75, 0.68, 0.8), 0.6) * 0.8;
    float r = length(q), an = atan(q.y, q.x), kd = hash(id + 3.0);
    if (dep > 1.2) {
        if (kd < 0.16) {                                                     // an ammonite
            cut(r - 0.52, pc, 0.12, 0.35);
            ink(max(r - 0.48, abs(fract(log(max(r, 0.02)) * 1.6 - an / 6.28318) - 0.5) - 0.13), pc * 0.45, 0.9);
        } else if (kd < 0.30) {                                              // a bone
            vec2 b2 = rot(h.x * 3.0) * q; b2.x = abs(b2.x);
            cut(min(box(b2, vec2(0.5, 0.09)), length(vec2(b2.x - 0.52, abs(b2.y) - 0.11)) - 0.14), pc * 1.15, 0.1, 0.35);
        } else if (kd < 0.62) cut(ell(rot(h.y * 3.0) * q, vec2(0.2 + 0.26 * h.x, 0.16 + 0.12 * h.y)), pc * 0.72, 0.1, 0.35);
        else if (kd < 0.68) { cut(min(ell(q, vec2(0.42, 0.40)), box(q - vec2(0.0, 0.42), vec2(0.22, 0.10))), C(0xd86a3a) * 0.62, 0.12, 0.35); ink(max(ell(q, vec2(0.42, 0.40)), abs(abs(q.y) - 0.1) - 0.03), C(0xffe0b0), 0.7); }
    }
}
// the cavity under the street: the stairs, the hall, the tunnel (< 0 inside)
const float SX = 80.0, TRD = 1.3, NST = 11.0;
float stairY(float x) { return GY - (GY - PLAT) / NST * clamp(floor((x - SX) / TRD) + 1.0, 0.0, NST); }
float cavity(vec2 w) {
    float slope = (GY - PLAT) / (NST * TRD);
    float fl = GY - (w.x - SX) * slope;
    float d = max(max(SX - 1.0 - w.x, w.x - 96.0), max(PLAT - w.y, w.y - fl - 8.6 / (0.7 + 0.3)));
    d = max(d, -(w.y - (fl - 1.4)));
    float bay = abs(fract((w.x - 95.0) / 13.0) - 0.5) * 13.0;
    float hall = max(max(93.0 - w.x, w.x - 160.0), max(PLAT - 1.4 - w.y, w.y - PLAT - 9.4 + 0.045 * bay * bay));
    float ty = w.x < 500.0 ? PLAT : trackY(w.x);
    float tun = max(max(-60.0 - w.x, w.x - 640.0), max(ty - 1.4 - w.y, w.y - ty - 7.9));
    return min(min(d, hall), tun);
}
vec3 poster(vec2 q, vec2 b, float h) {
    // a poster of home: a bamboo grove, a big sun, two round ears behind the hill
    vec3 c = mix(C(0xffb04a), C(0xff6a5a), sat(q.y / b.y * 0.5 + 0.5));
    if (h < 0.5) {
        c = mix(c, C(0xfff0c0), sat(0.5 - (length(q - vec2(0.1, 0.35)) - 0.6) / gP));
        float ear = min(min(length(q - vec2(-0.32, -0.02)) - 0.17, length(q - vec2(0.32, -0.02)) - 0.17), 9.0);
        c = mix(c, C(0x2a2038), sat(0.5 - ear / gP));
        c = mix(c, C(0xfff6e4), sat(0.5 - (ell(q - vec2(0.0, -0.35), vec2(0.48, 0.42))) / gP));
        c = mix(c, C(0x2f9a64), sat(0.5 - (q.y + 0.62 - 0.12 * sin(q.x * 3.0)) / gP));
        float cu = min(abs(q.x + 0.78) - 0.07, abs(q.x - 0.82) - 0.09);
        c = mix(c, C(0x1f7a54), sat(0.5 - cu / gP));
    } else {
        c = mix(C(0x2a5aa0), C(0x6ac0d0), sat(0.5 - q.y / b.y * 0.5));
        c = mix(c, C(0xffe8b0), sat(0.5 - (length(q - vec2(-0.3, 0.7)) - 0.26) / gP));
        c = mix(c, C(0x7a5ab0), sat(0.5 - (abs(q.x - 0.2) * 1.1 + q.y - 0.5) / gP));
        c = mix(c, C(0xe85a48), sat(0.5 - rbox(q - vec2(0.0, -0.62), vec2(0.8, 0.24), 0.14) / gP));
        c = mix(c, C(0xffe8b0), sat(0.5 - max(abs(fract(q.x * 2.4) - 0.5) - 0.28, abs(q.y + 0.56) - 0.08) / gP));
    }
    return c;
}
// the hall and the tunnel's back walls
void under(vec2 w) {
    float hall = smoothstep(94.0, 94.2, w.x) * (1.0 - smoothstep(159.8, 160.0, w.x)) + step(w.x, 94.2) * step(SX - 2.0, w.x);
    float ty = w.x < 500.0 ? PLAT : trackY(w.x);
    float y = w.y - ty;
    if (hall > 0.5) {
        float up = w.x < 94.2 ? w.y - max(PLAT, GY - (w.x - SX) * 0.937) : y;
        // glazed tiles, teal and cream
        vec2 g = vec2(w.x / 0.62 + 0.5 * mod(floor(up / 0.31), 2.0), up / 0.31);
        float t = hash(floor(g));
        vec3 c = mix(C(0x2a8a8c), C(0x1f6a80), smoothstep(0.0, 8.0, up)) * (0.90 + 0.22 * t);
        if (up < 2.1) c = C(0xc4503c) * (0.88 + 0.2 * t);
        if (abs(up - 2.25) < 0.17) c = C(0xffe2b0);
        if (abs(up - 6.35) < 0.10) c = C(0xffe2b0) * 0.9;
        vec2 e = abs(fract(g) - 0.5);
        c *= 1.0 - 0.18 * step(0.5 - 1.4 * gP / 0.31, e.y) - 0.14 * step(0.5 - 1.4 * gP / 0.62, e.x);
        put(-1.0, c * uHall);
        if (w.x > 94.2) {
            float b = (w.x - 95.0) / 13.0, bi = floor(b), bx = (fract(b) - 0.5) * 13.0;
            // posters in their frames; a clock; the station's roundel
            vec2 q = vec2(abs(bx) - 2.75, y - 4.25);
            float ps = sign(bx);
            float d = box(q, vec2(1.05, 1.42));
            cut(d - 0.16, C(0xffe8c0) * uHall, 0.2, 0.45);
            vec2 pq = vec2(q.x * ps, q.y);
            gA.rgb = mix(gA.rgb, poster(pq, vec2(1.05, 1.42), hash(vec2(bi, ps + 3.0))) * uHall * 1.15, sat(0.5 - d / gP));
            vec2 r = vec2(bx, y - 5.0);
            if (mod(bi, 2.0) < 0.5) {
                float cd = length(r) - 1.0;
                cut(cd - 0.2, C(0x5a2038) * uHall, 0.25, 0.5);
                put(cd, C(0xfff6dc) * 1.15 * uHall);
                float an = atan(r.x, r.y);
                ink(max(abs(length(r) - 0.82) - 0.08, abs(fract(an / 6.28318 * 12.0 + 0.5) - 0.5) - 0.07), C(0x3a2040), 1.0);
                float a2 = uTime * 0.105;
                put(min(seg(r, vec2(0.0), vec2(0.42, 0.18)) - 0.065, seg(r, vec2(0.0), 0.72 * vec2(sin(a2), cos(a2))) - 0.045), C(0x3a2040));
            } else {
                cut(abs(length(r) - 0.92) - 0.22, C(0xf0b040) * uHall * 1.2, 0.25, 0.5);
                cut(box(r, vec2(1.55, 0.27)), C(0xfff2d8) * uHall * 1.1, 0.2, 0.4);
                ink(max(box(r, vec2(1.3, 0.09)), abs(fract(r.x * 2.6) - 0.5) - 0.34), C(0x30406a), 1.0);
            }
            // a bench
            vec2 s = vec2(abs(bx) - 5.0, y);
            if (ps > 0.0) {
                cut(rbox(s - vec2(0.0, 1.05), vec2(1.35, 0.15), 0.1), C(0xe0a050) * uHall, 0.2, 0.4);
                cut(rbox(s - vec2(0.0, 1.95), vec2(1.35, 0.33), 0.12), C(0xd08a40) * uHall, 0.2, 0.4);
                put(box(vec2(abs(s.x) - 0.95, s.y - 0.5), vec2(0.09, 0.5)), C(0x3a2040) * uHall);
            }
            // the ribs of the vault, their globes
            float rb = 6.5 - abs(bx);
            cut(rb - 0.42 - 0.10 * step(y, 0.7) - 0.5 * smoothstep(6.4, 9.4, y), mix(C(0xf4d8b0), C(0xe8b888), smoothstep(0.42, 0.0, rb)) * uHall, 0.35, 0.5);
            vec2 gl = vec2(rb, y - 5.6);
            float gd = length(gl) - 0.52;
            glow(C(0xffd890) * exp(-max(gd, 0.0) * 0.45) * 0.34, 1.0);
            put(gd, C(0xfff0c8) * 1.6);
            put(box(gl - vec2(0.0, 0.6), vec2(0.2, 0.09)), C(0x5a2a3a));
        }
    } else {
        // the tunnel: rings of brick, niches, a lamp every nine
        float b = w.x / 9.0, bx = (fract(b) - 0.5) * 9.0;
        vec2 g = vec2(w.x / 0.95 + 0.5 * mod(floor(y / 0.42), 2.0), y / 0.42);
        float day = smoothstep(505.0, 575.0, w.x);
        vec3 base = mix(C(0x4a2f7a), C(0x2a1f5a), smoothstep(0.0, 8.0, y));
        base = mix(base, C(0xe08a5a), day * 0.6);
        vec3 c = base * (0.85 + 0.3 * hash(floor(g)));
        vec2 e = abs(fract(g) - 0.5);
        c *= 1.0 - 0.22 * step(0.5 - 1.4 * gP / 0.42, e.y);
        put(-1.0, c * 0.75);
        cut(abs(bx) - 0.5, C(0x6a4aa0) * 0.62, 0.35, 0.5);
        cut(arch(vec2(abs(bx) - 2.7, y), 0.85, 3.4), C(0x1a1238), 0.2, 0.3);
        vec2 l = vec2(bx, y - 6.3);
        glow(C(0xffb050) * exp(-length(l) * 0.55) * 0.85, 1.0 - 0.6 * day);
        put(length(l) - 0.34, C(0xffe0a0) * 1.7);
        for (int i = 0; i < 3; i++) put(abs(y - 7.15 - 0.22 * float(i) + 0.16 * cos(bx / 4.5 * 3.14159)) - 0.05, C(0x180f34));
    }
    // the light falling, the floor
    gA.rgb *= 0.62 + 0.38 * smoothstep(0.0, 5.0, y) + 0.1;
}
)" R"(
void lamp(vec2 q, float on, vec3 lc) {
    // a street lamp: a curled post, its cone of light, its pool
    float cone = max(abs(q.x - 0.0) - 0.35 - 0.30 * (6.4 - q.y), max(q.y - 6.4, -q.y));
    glow(lc * 0.17 * smoothstep(0.35, -0.7, cone) * smoothstep(-1.0, 6.4, q.y), on);
    glow(lc * 0.55 * exp(-length(q - vec2(0.0, 6.7)) * 0.75), on);
    vec3 post = C(0x1c1a3c) * (0.6 + uLight * 0.6);
    cut(box(q - vec2(1.25, 3.7), vec2(0.11, 3.7)), post, 0.2, 0.3);
    put(max(abs(length(q - vec2(0.62, 7.4)) - 0.63) - 0.08, 7.4 - q.y), post);
    cut(rbox(q - vec2(1.25, 0.4), vec2(0.27, 0.45), 0.08), post, 0.15, 0.3);
    cut(max(abs(q.x) - 0.35 - 0.35 * (7.2 - q.y), abs(q.y - 7.0) - 0.25), post * 1.4, 0.15, 0.3);
    put(ell(q - vec2(0.0, 6.62), vec2(0.42, 0.30)), mix(C(0x8a9ac0) * uLight, lc * 2.0, on));
}
void grassEdge(vec2 w, float y0, float hgt, vec3 a, vec3 b, float seed) {
    // tufts of blades along an edge
    if (w.y < y0 - 0.2 || w.y > y0 + 1.5 * hgt) return;
    for (int k = 0; k < 2; k++) {
        float cw = 0.55 + 0.2 * float(k), x = w.x + seed + float(k) * 0.3, i = floor(x / cw);
        for (int j = -1; j <= 1; j++) {
            float id = i + float(j), h = hash(vec2(id, seed + float(k)));
            vec2 q = vec2(x - (id + 0.5) * cw, w.y - y0);
            float ln = (h - 0.5) * 1.2 + 0.10 * sin(uTime * 1.1 + id * 0.6);
            put(leafD(rot(-(1.5708 + ln)) * q, hgt * (0.55 + 0.7 * fract(h * 7.0)), 0.075, 0.2 * sign(ln)), mix(a, b, fract(h * 13.0)));
        }
    }
}
void flowers(vec2 w, float y0, float dens, float seed) {
    if (w.y < y0 - 0.1 || w.y > y0 + 1.5) return;
    float cw = 0.9, x = w.x + seed, i = floor(x / cw);
    for (int j = -1; j <= 1; j++) {
        float id = i + float(j);
        vec2 h = hash2(vec2(id, seed));
        if (h.x > dens) continue;
        float hh = 0.45 + 0.65 * h.y;
        vec2 q = vec2(x - (id + 0.5) * cw - 0.06 * sin(uTime + id) * hh, w.y - y0);
        put(max(abs(q.x) - 0.03, abs(q.y - hh * 0.5) - hh * 0.5), uLeaf[0].rgb * uLight);
        vec2 c = q - vec2(0.0, hh);
        float an = atan(c.y, c.x), k = fract(h.y * 11.0);
        vec3 fc = k < 0.3 ? C(0xff5a5a) : k < 0.55 ? C(0xfff4e0) : k < 0.8 ? C(0xffc030) : C(0x9a6af0);
        cut(length(c) - 0.17 - 0.06 * cos(an * 5.0 + id), fc * uLight, 0.06, 0.3);
        put(length(c) - 0.065, C(0xffd040) * uLight);
    }
}
// the ground out of the city: strips of earth and grass coming toward us
void country(vec2 w, float zf, float zo, float zg) {
    vec3 g1 = uLeaf[0].rgb * uLight, g2 = uLeaf[1].rgb * uLight, g3 = uLeaf[2].rgb * uLight;
    vec3 sn = C(0xdceaff) * (0.12 + 0.88 * mix(uLight, vec3(0.72, 0.84, 1.10) * dot(uLight, vec3(0.33)), 0.6));
    g2 = mix(g2, sn, 0.80 * uSnow); g3 = mix(g3, sn * 0.9, 0.45 * uSnow); g1 = mix(g1, sn * 0.72, 0.62 * uSnow);
    vec3 path = mix(mix(C(0xf0c080), C(0xb08a5a), zo), C(0xf6b078), zg) * uLight;
    grassEdge(w, GY + 0.42, 0.9, g2, g3, 1.0);
    if (zo < 0.6) flowers(w, GY + 0.4, 0.45, 5.0);
    cut(w.y - GY - 0.45 - 0.07 * sin(w.x * 0.9), g2 * 0.92, 0.3, 0.3);
    cut(w.y - GY - 0.18 - 0.06 * sin(w.x * 0.7 + 1.0), path, 0.25, 0.4);
    vec2 st = vec2(w.x / 1.7, (w.y - GY + 0.5) / 0.55), si = floor(st);
    vec2 h = hash2(si + 3.0);
    cut(ell((fract(st) - 0.5 - 0.3 * (h - 0.5)) * vec2(1.7, 0.55), vec2(0.30 + 0.22 * h.x, 0.10 + 0.05 * h.y)) + step(0.0, w.y - GY - 0.02) + step(w.y, GY - 0.95), path * (0.72 + 0.2 * h.y), 0.08, 0.3);
    // strips in front, darker and darker
    for (int i = 0; i < 4; i++) {
        float fi = float(i), y0 = GY - 0.95 - 0.95 * fi + 0.12 * sin(w.x * (0.55 + 0.1 * fi) + fi * 2.0);
        if (w.y > y0 + 2.2 || (i < 3 && w.y < y0 - 1.5)) continue;                          // (above it, or under the next one)
        vec3 c = mix(g2, g1, 0.25 + 0.25 * fi) * (1.0 - 0.13 * fi);
        grassEdge(w, y0 - 0.1, 0.85 + 0.12 * fi, c * 0.95, mix(c, g3, 0.35), 10.0 + fi * 7.0);
        if (i < 3) flowers(w, y0, (zo > 0.5 ? 0.12 : 0.42) - 0.08 * fi, 20.0 + fi * 3.0);
        cut(w.y - y0, c, 0.4, 0.4);
    }
}
vec3 water(vec2 p, vec2 w, float line, vec3 tint) {
    vec3 m = mirror(p, line - uCamY, 0.35, 1.0);
    float k = (line - w.y);
    float s = sin(w.x * 0.8 + uTime * 0.5 + 3.0 * sin(k * 2.3)) * sin(k * 5.2 - uTime * 0.7 + sin(w.x * 0.35));
    vec3 c = mix(m, tint, 0.45 + 0.06 * k);
    c = mix(c, uSkyH * 1.1 + vec3(0.05), 0.55 * smoothstep(0.62, 0.70, s));
    c *= 1.0 - 0.10 * smoothstep(-0.55, -0.62, s);
    return c;
}
void main() {
    vec2 p = screenP(vUv);
    gP = uPx; gA = vec4(0.0);
    vec2 w = vec2(p.x + uD, p.y + uCamY);
    float x = w.x;
    vec3 stone = C(0x8f8ac8) * uLight;
    if (x < 640.0) {
        float cav = cavity(w);
        // the station's kiosk behind the stairs: a fan of coloured glass, a lantern sign
        if (x > 70.0 && x < 104.0) {
            vec2 q = w - vec2(84.5, GY - 12.0 * uFold);
            vec3 iron = C(0x1f4a4a) * (0.5 + uLight);
            float fan = max(ell(q - vec2(0.0, 4.9), vec2(7.6, 3.6)), 4.9 - q.y);
            float an = atan((q.y - 4.4) / 3.6, q.x / 7.6);
            glow(C(0xffb050) * exp(-max(fan, 0.0) * 0.5) * 0.25, 1.0);
            cut(fan - 0.22, iron, 0.4, 0.4);
            float seg0 = an / 3.14159 * 11.0, rr = length((q - vec2(0.0, 4.4)) / vec2(7.6, 3.6));
            vec3 gl = mix(C(0xffa03a), C(0xff5a4a), step(0.5, fract(floor(seg0) * 0.5)));
            if (rr < 0.62) gl = mix(C(0xffe09a), C(0xffb84a), step(0.5, fract(floor(seg0) * 0.5)));
            put(fan, gl * 1.1);
            ink(max(fan, min(abs(fract(seg0) - 0.5) < 0.0 ? 0.0 : (0.5 - abs(fract(seg0) - 0.5)) * 0.8 - 0.05, abs(rr - 0.62) * 4.0 - 0.09)), iron, 1.0);
            put(box(vec2(abs(q.x) - 7.1, q.y - 2.5), vec2(0.17, 2.5)), iron);
            cut(rbox(q - vec2(0.0, 5.1), vec2(3.4, 0.62), 0.2), C(0x7a2038) * 1.0, 0.3, 0.5);
            for (int i = 0; i < 5; i++) { vec2 o = q - vec2(-2.4 + 1.2 * float(i), 5.1); put(i == 2 ? min(length(o + vec2(0.0, 0.07)) - 0.28, length(vec2(abs(o.x) - 0.24, o.y - 0.2)) - 0.13) : length(o) - 0.17, C(0xffe2a0) * 1.4); }
            // the railing in front of the houses
            put(max(min(abs(fract(q.x * 1.1) - 0.5) / 1.1 - 0.05, abs(q.y - 1.9) - 0.09), max(abs(q.x) - 7.0, max(q.y - 2.0, -q.y))), iron);
        }
        // lamps, benches, post boxes along the pavement
        if (x < 600.0) {
            float lp = 19.0, li = floor(x / lp);
            vec2 q = vec2(x - (li + 0.5) * lp, w.y - GY - 0.3 + 12.0 * uFold);
            float lx = (li + 0.5) * lp;
            if (lx < 72.0 || lx > 102.0) {
                lamp(q, 1.0, uWarm);
                float h = hash(vec2(li, 41.0));
                vec2 b = q - vec2(-5.0, 0.0);
                if (h < 0.4) {        // a bench under a small tree
                    put(box(b - vec2(-2.4, 1.6), vec2(0.12, 1.6)), C(0x3a2050) * uLight);
                    roundTree(b - vec2(-2.4, 4.1), 1.55, uLeaf[0].rgb * uLight, uLeaf[2].rgb * uLight, h);
                    cut(rbox(b - vec2(-2.4, 0.4), vec2(0.7, 0.42), 0.1), C(0xb0603a) * uLight, 0.2, 0.4);
                    cut(rbox(b - vec2(0.0, 1.0), vec2(1.3, 0.13), 0.08), C(0xd08048) * uLight, 0.2, 0.4);
                    cut(rbox(b - vec2(0.0, 1.75), vec2(1.3, 0.24), 0.08), C(0xd08048) * uLight, 0.2, 0.4);
                    put(box(vec2(abs(b.x) - 1.0, b.y - 0.5), vec2(0.08, 0.5)), C(0x1c1a3c) * (0.6 + uLight));
                } else if (h < 0.65) {   // a post box
                    cut(rbox(b - vec2(0.0, 1.55), vec2(0.62, 1.5), 0.5), C(0xe0403a) * uLight * 1.1, 0.25, 0.45);
                    ink(box(b - vec2(0.0, 2.25), vec2(0.34, 0.06)), C(0x2a1030), 1.0);
                    ink(box(b - vec2(0.0, 1.6), vec2(0.26, 0.24)), C(0xffe8c0) * uLight, 1.0);
                    ink(abs(b.y - 0.35) - 0.08, C(0x2a1030), 0.35);
                } else if (h < 0.85) {   // a bicycle leaning on its stand
                    vec3 bc = C(0x38c0b0) * uLight;
                    put(abs(length(b - vec2(-0.85, 0.7)) - 0.62) - 0.06, C(0x17142e));
                    put(abs(length(b - vec2(0.95, 0.7)) - 0.62) - 0.06, C(0x17142e));
                    float fr = min(min(seg(b, vec2(-0.85, 0.7), vec2(-0.25, 1.6)), seg(b, vec2(-0.25, 1.6), vec2(0.72, 1.6))), min(seg(b, vec2(0.05, 0.7), vec2(0.72, 1.6)), min(seg(b, vec2(-0.85, 0.7), vec2(0.05, 0.7)), min(seg(b, vec2(0.95, 0.7), vec2(0.65, 2.0)), seg(b, vec2(0.05, 0.7), vec2(-0.32, 1.85))))));
                    cut(fr - 0.07, bc, 0.1, 0.3);
                    put(min(rbox(b - vec2(-0.35, 1.95), vec2(0.3, 0.09), 0.08), seg(b, vec2(0.65, 2.0), vec2(0.38, 2.12)) - 0.06), C(0x2a1838));
                    cut(rbox(b - vec2(1.05, 1.75), vec2(0.36, 0.26), 0.06), C(0xe0a058) * uLight, 0.1, 0.35);
                }
            }
        }
        // the pavement behind the cub
        if (x < 606.0) cut(max(w.y - GY - 0.42, GY - 2.2 - w.y), stone * 0.62, 0.3, 0.35);
        if (uSnow > 0.01 && x < 606.0) cut(max(w.y - GY - 0.50 - 0.10 * sin(x * 0.9) - 0.05 * sin(x * 2.3), GY - 0.1 - w.y) + (1.0 - uSnow), C(0xe4eeff) * (0.15 + 0.85 * uLight), 0.2, 0.35);
        // underground
        if (w.y < GY + 0.3 || x > 545.0) {
            if (cav < 0.2 && w.y < GY - 0.0) under(w);
            else if (cav < 0.2 && x > 540.0 && w.y < GY) under(w);
        }
    }
)" R"(
    // the river under the viaduct, the canal along the works
    float zr = smoothstep(603.0, 604.0, x) * (1.0 - smoothstep(1251.0, 1252.0, x));
    if (x > 596.0 && x < 1256.0) {
        float line = GY - 1.2;
        if (w.y < line && zr > 0.0) {
            put(-1.0, water(p, w, line, mix(uSkyT, C(0x2a78b8), 0.55) * 1.05));
            // little paper sails
            float bw = 23.0, sx = x - uD * 0.35 + uTime * 0.3, bi = floor(sx / bw);
            vec2 q = vec2(sx - (bi + 0.5) * bw, w.y - line + 1.5 + 0.06 * sin(uTime + bi));
            cut(max(abs(q.x) - 0.9 - 0.5 * q.y, abs(q.y - 0.12) - 0.16), C(0xc04a3a) * uLight, 0.15, 0.3);
            cut(max(max(-q.x + 0.06, q.x * 1.5 + q.y - 2.3), 0.4 - q.y), C(0xfff2dc) * uLight * 1.05, 0.15, 0.3);
            cut(max(max(q.x + 0.06, -q.x * 2.2 + q.y - 1.9), 0.4 - q.y), C(0xffb060) * uLight, 0.15, 0.3);
        }
        // the viaduct: arches of stone, a line of light on its edge
        float sp = 15.0, ax = (fract(x / sp) - 0.5) * sp, y = w.y - GY;
        float hole = ell(vec2(ax, y + 6.0), vec2(6.4, 4.7));
        if (y < -6.0) hole = abs(ax) - 6.4;
        float d = max(max(y, -hole), -(x - 600.0));
        d = max(d, x - 1252.0);
        vec3 vs = C(0xd88a78) * uLight;
        vec2 g = vec2(x / 1.5 + 0.5 * mod(floor(y / 0.7), 2.0), y / 0.7);
        cut(d, vs * (0.86 + 0.2 * hash(floor(g))), 0.6, 0.4);
        ink(max(d + 0.05, min(abs(fract(g.y) - 0.5) < 0.0 ? 1.0 : (0.5 - abs(fract(g.y) - 0.5)) * 0.7 - 0.02, 1.0)), vs * 0.7, 0.6);
        cut(max(abs(hole - 0.28) - 0.28, max(y + 0.6, 600.5 - x)), vs * 1.2, 0.25, 0.35);
        cut(max(abs(y + 0.28) - 0.28, abs(x - 926.0) - 326.0), vs * 1.32, 0.3, 0.45);
        // the wire's posts
        float px = (fract(x / 30.0) - 0.5) * 30.0;
        vec3 ir = C(0x4a3060) * uLight;
        if (x < 1290.0) {
            put(max(box(vec2(px, y - 5.0), vec2(0.13, 5.0)), 604.0 - x), ir);
            put(max(min(seg(vec2(px, y), vec2(0.0, 8.9), vec2(-2.4, 9.4)), seg(vec2(px, y), vec2(0.0, 9.9), vec2(-2.4, 9.4))) - 0.07, 604.0 - x), ir);
            put(max(abs(y - 9.3 + 0.35 * (1.0 - 4.0 * (px / 30.0) * (px / 30.0))) - 0.03, 604.0 - x), ir);
        }
    }
    // the terminus and the works' quay
    if (x > 1246.0 && x < 1366.0) {
        float y = w.y - GY;
        float end = x - 1350.0 + 0.5 * sin(w.y * 2.0);
        vec3 ir = C(0x2a4a6a) * uLight;
        float yq = y;
        y -= 14.0 * uFold;          // (it lifts away in the drop)
        if (x > 1290.0 && x < 1340.0) {      // the platform's canopy
            float cw = 9.0, cx = (fract((x - 1292.0) / cw) - 0.5) * cw;
            float roof = max(max(y - 9.6, 8.05 - y), abs(x - 1314.5) - 22.5 + (y - 8.0) * 0.9);
            cut(roof, C(0xd84a44) * uLight, 0.4, 0.4);
            ink(max(roof, abs(fract((x + (x - 1314.5) * (y - 8.0) * -0.03) / 1.1) - 0.5) - 0.25), C(0xb8343c) * uLight, 0.8);
            cut(max(abs(y - 9.62) - 0.14, abs(x - 1314.5) - 21.2), C(0xffd8a8) * uLight, 0.2, 0.3);
            float fr = max(abs(y - 7.75) - 0.42 + 0.22 * abs(sin(x * 2.6)), abs(x - 1314.5) - 22.5);
            cut(fr, C(0xffe8c8) * uLight, 0.2, 0.35);
            put(max(box(vec2(cx, y - 3.9), vec2(0.14, 3.9)), abs(x - 1314.5) - 21.0), ir);
            put(max(min(seg(vec2(abs(cx), y), vec2(0.0, 5.9), vec2(1.5, 7.4)), abs(length(vec2(abs(cx) - 0.72, y - 7.0)) - 0.3)) - 0.07, abs(x - 1314.5) - 21.0), ir);
            vec2 l = vec2(abs(cx) - 4.5, y - 6.7);
            if (abs(x - 1314.5) < 20.0) { glow(uWarm * exp(-length(l) * 0.8) * 0.35, 1.0); cut(length(l) - 0.34, C(0xffe0a0) * 1.4, 0.1, 0.3); put(box(l - vec2(0.0, 0.5), vec2(0.05, 0.3)), ir); }
            vec2 s = vec2(x - 1318.0, y - 5.6);  // its board: an arrow to the hills
            cut(rbox(s, vec2(2.6, 0.62), 0.15), C(0x2a6a7a) * uLight, 0.3, 0.45);
            ink(min(box(s + vec2(0.5, 0.0), vec2(1.2, 0.08)), max(abs(s.y) - (1.5 - s.x) * 0.6, 0.75 - s.x)), C(0xfff0c8) * 1.1, 1.0);
        }
        y = yq;
        // the quay's lamps and rails
        float lx = (fract((x - 1340.0) / 14.0) - 0.5) * 14.0;
        if (x > 1340.0 && x < 1354.0) lamp(vec2(lx, y - 0.3), 0.6, uWarm);
        vec3 qs = C(0xe0a088) * uLight;
        float line = GY - 2.0;
        if (w.y < line && x < 1350.0) put(-1.0, water(p, w, line, mix(uSkyT, C(0x207a90), 0.5)));
        float d = max(max(y - 0.36, -1.75 - y), max(1246.0 - x, end));
        cut(d, qs * 0.78, 0.4, 0.4);
        vec2 g = vec2(x / 1.15 + 0.5 * mod(floor(y / 0.55), 2.0), y / 0.55);
        ink(max(d, y + 0.35), qs * (0.74 + 0.34 * hash(floor(g))) , 0.75);
        cut(max(abs(y + 0.30) - 0.15, max(1246.0 - x, end)), qs * 1.25, 0.25, 0.4);
        if (x < 1331.0) put(max(abs(y - 0.40) - 0.07, x - 1330.0), ir * 1.4);
        cut(rbox(vec2(x - 1331.0, y - 0.95), vec2(0.45, 0.8), 0.1), C(0xe8503a) * uLight, 0.2, 0.4);
        // bollards
        vec2 b = vec2((fract(x / 8.0) - 0.5) * 8.0, y + 0.1);
        if (x > 1334.0 && end < -1.0) { cut(min(box(b - vec2(0.0, 0.2), vec2(0.18, 0.4)), rbox(b - vec2(0.0, 0.6), vec2(0.32, 0.14), 0.1)), ir * 0.8, 0.15, 0.35); }
    }
    if (x > 1346.0) {
        float zo = smoothstep(1392.0, 1406.0, x) * (1.0 - smoothstep(1462.0, 1474.0, x)), zg = smoothstep(1466.0, 1478.0, x);
        vec4 keep = gA;
        float y = w.y - GY;
        // a wooden fence in the fields; stone lanterns in the forest and the glade
        if (x < 1398.0) {
            float fx = (fract(x / 3.4) - 0.5) * 3.4;
            vec3 wd = C(0xd8915a) * uLight;
            cut(max(abs(y - 1.25 - 0.06 * sin(x)) - 0.13, 1356.0 - x), wd, 0.2, 0.35);
            cut(max(abs(y - 2.0 + 0.05 * sin(x * 1.3)) - 0.13, 1356.0 - x), wd, 0.2, 0.35);
            cut(max(box(vec2(fx, y - 1.2), vec2(0.17, 1.4)), 1356.0 - x), wd * 1.12, 0.2, 0.35);
        } else {
            float lp = 15.0, li = floor(x / lp);
            vec2 q = vec2(x - (li + 0.5) * lp, y - 0.2);
            vec3 st = mix(C(0x9ab0a0), C(0xd8a8a0), zg) * uLight;
            if ((li + 0.5) * lp < 1506.0) {
            glow(uWarm * exp(-length(q - vec2(0.0, 2.55)) * 0.55) * 0.55, 1.0);
            cut(box(q - vec2(0.0, 0.2), vec2(0.85, 0.25)), st * 0.8, 0.2, 0.4);
            cut(max(abs(q.x) - 0.32 - 0.06 * abs(q.y - 1.1), abs(q.y - 1.1) - 0.8), st * 0.9, 0.2, 0.4);
            cut(box(q - vec2(0.0, 1.98), vec2(0.78, 0.15)), st, 0.2, 0.4);
            cut(box(q - vec2(0.0, 2.55), vec2(0.60, 0.46)), st * 0.7, 0.2, 0.4);
            put(rbox(q - vec2(0.0, 2.55), vec2(0.38, 0.33), 0.1), C(0xffc050) * 1.9);
            put(box(q - vec2(0.0, 2.55), vec2(0.04, 0.33)), st * 0.5);
            cut(max(max(abs(q.x) * 0.55 + q.y - 3.75 - 0.10 * q.x * q.x, 3.0 - q.y), abs(q.x) - 1.55), st, 0.25, 0.45);
            cut(length(q - vec2(0.0, 3.75)) - 0.2, st * 1.1, 0.1, 0.3);
            cut(max(max(abs(q.x) * 0.55 + q.y - 3.75 - 0.10 * q.x * q.x, 3.32 - q.y + 0.1 * sin(q.x * 7.0)), abs(q.x) - 1.4), uLeaf[1].rgb * uLight, 0.1, 0.3);
            }
        }
        vec4 bk = gA;
        float blend = x - 1350.0 + 0.5 * sin(w.y * 2.0);
        // the stream and its bridge
        float sd = abs(x - 1461.0 + 0.8 * sin(w.y * 0.7)) - 4.2;
        country(w, 1.0 - zo - zg, zo, zg);
        if (x < 1352.0) gA = mix(keep, gA, sat(0.5 + blend / gP));
        if (abs(x - 1461.0) < 9.0) {
            float bankY = GY + 0.1;
            float dst = max(sd, w.y - bankY);
            gA.rgb = mix(gA.rgb, water(p, w, bankY, mix(uLeaf[1].rgb, C(0x3a9ac0), 0.6) * uLight), sat(0.5 - dst / gP));
            ink(max(dst, abs(fract((w.y) * 0.9 + 0.2 * sin(x * 2.0)) - 0.5) - 0.03), vec3(1.0) * uLight, 0.5);
            cut(max(abs(sd - 0.25) - 0.3 - 0.12 * sin(w.y * 5.0), w.y - bankY + 0.5), C(0x8a9a98) * uLight, 0.25, 0.4);
            // the bridge: a red arch of planks
            float by = GY - 0.12 , bx = x - 1461.0;
            vec3 rd = C(0xe04a34) * uLight;
            cut(max(abs(w.y - by + 0.28 ) - 0.28, abs(bx) - 6.0), rd, 0.4, 0.5);
            cut(max(abs(w.y - by - 1.75) - 0.12, abs(bx) - 6.2), rd * 1.15, 0.2, 0.4);
            float pq = (fract(bx / 2.0 + 0.5) - 0.5) * 2.0;
            cut(max(box(vec2(pq, w.y - by - 0.9), vec2(0.13, 1.05)), abs(bx) - 6.2), rd * 1.1, 0.2, 0.4);
        }
    }
    // the earth's cut under the street, the stairs, the floors; the train between the hall's wall and them
    if (x < 640.0) {
        float cav = cavity(w);
        float street = GY - 0.0;
        float solid = max(w.y - street, -cav);
        if (x > 598.0) solid = max(solid, x - 600.0);
        // the road, wet: it mirrors the street
        if (solid < 0.7) {
            shade(solid, 0.55, 0.55 * step(w.y, GY));
            vec4 b = gA;
            earth(w, GY - 1.9);
            if (w.y > GY - 2.25) {
                float ry = GY - w.y;
                vec3 m = mirror(p, GY + 0.35 - uCamY, 0.10, 1.35);
                vec3 rc = mix(stone * 0.42, m * 0.95, 0.62);
                // paving joints, the wet sheen broken into strips
                float pj = min(abs(fract(x / 2.4 + 0.18 * ry) - 0.5) * 2.4, 9.0);
                rc *= 1.0 - 0.25 * smoothstep(0.05, 0.02, 1.2 - pj);
                put(GY - 1.75 - w.y, rc);
                cut(max(abs(w.y - GY + 1.86) - 0.17, -9.0), stone * 1.15, 0.2, 0.5);
                put(abs(w.y - GY + 0.03) - 0.05, stone * 0.9);
            }
            gA = mix(b, gA, sat(0.5 - solid / gP));
        }
        // the stairs: steps of stone in section, their edge lit
        if (x > SX - 1.0 && x < SX + TRD * NST + 0.2 && w.y < GY) {
            float sy = stairY(x);
            float d = max(w.y - sy, sy - 2.2 - w.y);
            cut(d, C(0xe0b898) * uHall, 0.3, 0.45);
            ink(max(d, sy - 0.14 - w.y), C(0xfff0d0) * uHall * 1.1, 0.9);
            ink(max(d, fract((x - SX) / TRD) * TRD - 0.08), C(0xa06a5a) * uHall, 0.5);
            float ry = GY - (x - SX) * 0.937 + 2.6;   // the handrail
            put(abs(w.y - ry) * 0.73 - 0.09, C(0xf0b040) * uHall);
        }
        // the platform's edge, the track
        float ty = x < 500.0 ? PLAT : trackY(x);
        if (cav < 0.6 && w.y < ty && x > 60.0) {
            bool hall = x > SX + TRD * NST - 0.2 && x < 160.0;
            if (hall) {
                float y = w.y - PLAT;
                vec3 m = mirror(p, PLAT - uCamY, 0.03, 1.2);
                float d = max(y, -1.4 - y);
                cut(d, mix(C(0xd8b0a0) * uHall * 0.8, m, 0.4), 0.2, 0.3);
                cut(max(abs(y + 0.25) - 0.16, -9.0), C(0xffc030) * uHall, 0.15, 0.35);
                ink(max(abs(y + 0.25) - 0.16, abs(fract(x / 0.9) - 0.5) - 0.25), C(0x2a1838), 0.8);
            } else {
                float y = w.y - ty, tx = (fract(x / 1.7) - 0.5) * 1.7;
                cut(box(vec2(tx, y + 1.05), vec2(0.42, 0.16)), C(0x9a5a48) * 0.7, 0.15, 0.4);
                cut(abs(y + 0.75) - 0.10, C(0xffc890) * 0.9, 0.15, 0.4);
            }
        }
    }
    // the drop underground: the paper torn open on the sky of home
    if (uDream > 0.0 && uCamY < -1.0) {
        vec2 q = p - uDisc.xy;
        float an = atan(q.y, q.x), e = uDream * (2.0 - uDream);
        float jag = 0.30 * (vnoise(vec2(an * 5.0 + 9.0, 1.0)) - 0.5) + 0.22 * (vnoise(vec2(an * 17.0 + 60.0, 2.0)) - 0.5);
        float R = (uDisc.z * 1.22 + jag * 1.6) * e;
        float d = length(q) - R;
        put(max(d - 0.32 - 0.25 * vnoise(vec2(an * 23.0, 5.0)), -d), C(0xfff0dc) * 0.85);      // its torn white edge
        gA *= sat(0.5 + d / gP);
    }
    frag = gA;
}
)";

// the train in two sheets: its far side and seats (the scenery through its windows), then, over the cub, its near side
inline const char* CARS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
//@TRAIN
uniform float uNear, uNight, uSway;
void main() {
    vec2 p = screenP(vUv);
    gP = uPx; gA = vec4(0.0);
    vec2 w = vec2(p.x + uD, p.y + uCamY);
    vec2 l = vec2(w.x - uTrainX, w.y - trackY(w.x));
    if (l.x < -3.0 || l.x > TL + 16.0 || l.y > 12.0 || l.y < -2.0) { frag = vec4(0.0); return; }
    vec3 L = mix(uLight, vec3(0.80, 0.72, 0.85), uNight);
    float body = trainBody(l), hole = winHoles(l);
    float door = doorHole(l);
    bool hall = w.x > 94.0 && w.x < 160.0;
    if (uNear < 0.5) {
        // the lit inside
        float d = body + 0.12;
        vec3 c = mix(C(0xffcf8a), C(0xff9a4a), sat(l.y / 9.0)) * 0.95;
        float i = l.x / 4.05, fx = (fract((l.x - 2.4) / 4.05) - 0.5) * 4.05;
        float fw = l.x > 26.6 && l.x < 33.0 ? rbox(l - vec2(30.0, 4.6), vec2(1.95, 1.6), 0.6) : rbox(vec2(fx, l.y - 4.7), vec2(1.45, 1.25), 0.5);
        // the far windows stay open: the world goes by
        vec4 g0 = gA;
        put(d, c * (0.86 + 0.14 * smoothstep(0.42, 0.40, abs(fract(l.x / 1.35) - 0.5))));
        cut(max(abs(l.y - 7.0) - 0.12, d), C(0xffe8b0) * 1.7, 0.2, 0.1);
        cut(max(fw - 0.2, d), C(0xc84a3a) * 0.9, 0.2, 0.35);
        float ho = sat(0.5 - max(fw, d) / gP);
        gA *= 1.0 - ho;
        // seats, back to back; poles and straps
        float sx = (fract((l.x - 0.4) / 4.05) - 0.5) * 4.05;
        bool seats = l.x < 27.0 || l.x > 32.6;
        if (seats) {
            cut(max(rbox(vec2(sx, l.y - 1.9), vec2(0.30, 1.35), 0.25), d), C(0x2a7f86), 0.2, 0.35);
            cut(max(rbox(vec2(abs(sx) - 0.85, l.y - 1.25), vec2(0.75, 0.24), 0.2), d), C(0x38a09a), 0.2, 0.35);
        }
        vec2 st = vec2((fract(l.x / 1.35) - 0.5) * 1.35, l.y - 6.7);
        st = rot(0.10 * uSway * sin(uTime * 2.1 + floor(l.x / 1.35) * 0.4)) * st;
        put(max(max(abs(st.x) - 0.03, abs(st.y + 0.4) - 0.4), d), C(0x5a2a3a));
        put(max(abs(length(st + vec2(0.0, 0.98)) - 0.17) - 0.045, d), C(0xfff0d0));
        if (l.x > 27.6 && l.x < 32.4) put(max(abs(abs(l.x - 30.0) - 2.35) - 0.06, max(d, l.y - 7.0)), C(0xffd070) * 1.2);
        cut(max(abs(l.y - 0.28) - 0.24, d), C(0x7a3a3a), 0.2, 0.3);
    } else {
        // wheels and skirts
        float clipY = hall ? -l.y : -9.0;
        float bx = l.x < 17.6 ? abs(l.x - 8.8) : abs(l.x - 27.2);
        vec2 wq = vec2(abs(bx - 5.4) - 0.95, l.y + 0.05);
        cut(max(length(wq) - 0.62, clipY), C(0x2a2040) * L, 0.2, 0.3);
        cut(max(length(wq) - 0.3, clipY), C(0xffc890) * L, 0.1, 0.3);
        // the near side: coral over cream, its big windows cut out
        float shift = 4.2 * uDoor, leafEdge = l.x - 32.15 + shift;        // its one leaf slides back
        float opening = min(hole, max(door, -leafEdge) + 9.0 * step(uDoor, 0.01));
        float cab = rbox(l - vec2(35.0, 4.9), vec2(1.15, 1.35), 0.5);
        cab = max(cab, (l.x - TL + 2.0) * 0.8 + (l.y - 6.0) * 0.42);
        opening = min(opening, cab);
                float lw = max(max(rbox(vec2(l.x - 30.0 + shift, l.y - 4.45), vec2(1.88, 1.90), 0.7), door + 0.1), leafEdge + 0.1);
        opening = min(opening, lw);
        float side = max(max(body, -opening), 0.34 - carGap(l));
        side = max(side, clipY);
        vec3 red = C(0xe8483c) * L, cream = C(0xffecd0) * L, dk = C(0x6a1f3a) * L;
        shade(max(body, clipY), 0.4, 0.3);
        vec3 c = red * (0.92 + 0.12 * smoothstep(0.0, 7.0, l.y));
        c = mix(c, cream, smoothstep(gP, -gP, abs(l.y - 2.15) - 0.48));
        c = mix(c, dk, smoothstep(gP, -gP, abs(l.y - 1.52) - 0.07));
        c = mix(c, dk, smoothstep(gP, -gP, 0.75 - l.y) * 0.6);
        c = mix(c, cream * 0.92, smoothstep(-gP, gP, l.y - 6.75));
        float rim = opening;
        c = mix(c, cream * 1.05, smoothstep(gP, -gP, rim - 0.15));
        c *= 1.0 - 0.35 * exp(-max(rim - 0.15, 0.0) / 0.12) * step(0.15, rim);
        c *= 1.0 + 0.25 * smoothstep(-2.5 * gP, 0.0, body);
        put(side, c);
        // the gangway between the cars
        cut(max(max(carGap(l) - 0.34, abs(l.y - 3.8) - 3.0), clipY), C(0x2a2040) * L * (0.8 + 0.4 * step(0.5, fract(l.x * 7.0))), 0.1, 0.2);
        ink(max(door - 0.02, min(max(abs(leafEdge) - 0.05, 0.02 - uDoor), abs(door + 0.04) - 0.04)), dk, 0.8);
        // the glass: a slanting sheen, faint
        float gl = max(opening, body);
        float sh = smoothstep(0.15, 0.0, abs(fract((l.x + l.y * 0.5) / 4.05) - 0.35) - 0.10);
        float k = sat(0.5 - gl / gP) * 0.10 * sh * (1.0 - uDoor * step(abs(l.x - 30.0), 1.75));
        gA = vec4(gA.rgb + vec3(1.0, 0.95, 0.85) * k * L, gA.a + k * (1.0 - gA.a));
        // the driver
        vec2 q = l - vec2(34.7, 4.2);
        if (cab < 0.0) { ink(-1.0, vec3(0.0), 0.0); put(max(min(length(q - vec2(0.0, 0.35)) - 0.42, ell(q - vec2(0.0, -0.75), vec2(0.62, 0.75))), cab + 0.08), C(0x3a2550)); put(max(rbox(q - vec2(0.05, 0.72), vec2(0.46, 0.13), 0.08), cab + 0.08), C(0x20406a)); }
        // its lamp and the light it throws
        vec2 h = l - vec2(TL - 0.55, 2.3);
        cut(length(h) - 0.36, C(0xfff0c0) * 1.8, 0.15, 0.3);
        glow(C(0xffd080) * exp(-length(h) * 0.7) * 0.7, 1.0);
        float cone = max(abs(h.y + 0.05 * h.x) - 0.3 - 0.20 * h.x, -h.x);
        glow(C(0xffd080) * 0.30 * smoothstep(0.3, -0.8, cone) * exp(-max(h.x, 0.0) * 0.16), 0.3 + 0.7 * uNight);
        vec2 r = l - vec2(0.45, 2.3);
        cut(length(r) - 0.24, C(0xff3a3a) * 1.5, 0.1, 0.3);
        glow(C(0xff3030) * exp(-length(r) * 1.4) * 0.4, 1.0);
    }
    frag = gA;
}
)";

// ------------------------------------------------------------------------------------------------ the nearest sheet: dark shapes framing the picture
inline const char* FRONT = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
//@ZONES
uniform float uKid;
void main() {
    vec2 p = screenP(vUv);
    gP = uPx * 1.6; gA = vec4(0.0);
    p.y += uCamY * uK;
    float off = uD * uK, u = p.x + off;
    vec3 dk = mix(uSkyT, C(0x140a28), 0.6) * 0.55;
    float bot = uViewC.y - uViewH.y;
    if (zCity(uD) > 0.0) {
        float w = 21.0, i = floor(u / w);
        for (int j = -1; j <= 1; j++) {
            float id = i + float(j);
            vec2 h = hash2(vec2(id, 101.0));
            vec2 q = vec2(u - (id + 0.5 + 0.4 * (h.y - 0.5)) * w, p.y - bot);
            // (out of the way of the cub; none over the earth's cut)
            float z = pop(zCity(uD + p.x)) * smoothstep(-4.0, -0.5, uCamY), sx = u - q.x - off;
            if (z < 0.02) continue;
            q.y += 9.0 * (1.0 - z) + 8.5 * smoothstep(6.0, 3.2, abs(sx - uKid));
            float d;
            if (h.x < 0.35) {          // someone under an umbrella, passing by
                float bob = 0.08 * sin(uTime * 2.0 + id);
                vec2 b = q - vec2(0.0, bob);
                d = min(max(abs(b.x) - 1.75 + 0.27 * max(b.y, 0.0), b.y - 3.6), ell(b - vec2(0.0, 3.2), vec2(0.95, 0.8)));
                d = min(d, min(length(b - vec2(0.05, 4.55)) - 0.72, max(ell(b - vec2(0.05, 4.9), vec2(1.05, 0.75)), 4.75 - b.y)));
                float um = max(length((b - vec2(0.5, 5.0)) * vec2(1.0, 1.25)) - 2.9, 5.0 + 0.22 * abs(sin((b.x - 0.5) * 2.2)) - b.y);
                put(d, dk);
                put(seg(b, vec2(0.5, 2.0), vec2(0.5, 8.0)) - 0.06, dk);
                float seg0 = floor((b.x - 0.5) / 1.45 / max(0.35, 1.0) + 0.5);
                put(um, mix(dk, C(0xb02a4a) * 0.45, 0.75) * (1.0 + 0.12 * mod(seg0, 2.0)));
            } else if (h.x < 0.7) {    // potted shrubs
                roundTree(q - vec2(0.0, 1.6), 1.9, dk, mix(dk, uLeaf[0].rgb * uLight, 0.35), h.y);
                roundTree(q - vec2(2.3, 0.6), 1.4, dk, mix(dk, uLeaf[0].rgb * uLight, 0.35), h.y + 0.3);
            } else {                   // a sign post
                put(box(q - vec2(0.0, 2.6), vec2(0.16, 3.4)), dk);
                cut(max(box(q - vec2(0.7, 5.2), vec2(1.7, 0.5)), abs(q.y - 5.2) + q.x - 2.5), dk * 1.5, 0.2, 0.3);
                cut(max(box(q - vec2(-0.6, 3.9), vec2(1.7, 0.5)), abs(q.y - 3.9) - q.x - 2.4), dk * 1.8, 0.2, 0.3);
            }
        }
    }
    float zf = max(zField(uD), zGlade(uD));
    if (zf > 0.01 && p.y < bot + 5.6) { // tall grass and poppies against the light
        for (int k = 0; k < 2; k++) {
            float cw = 1.15 + 0.5 * float(k), x = u + 3.0 * float(k), i = floor(x / cw);
            for (int j = -2; j <= 2; j++) {
                float id = i + float(j);
                vec2 h = hash2(vec2(id, 111.0 + float(k)));
                float patchy = smoothstep(0.35, 0.65, vnoise(vec2(id * 0.17, 3.0)));
                vec2 q = vec2(x - (id + 0.5) * cw, p.y - bot + 0.8);
                float ln = (h.x - 0.5) * 0.9 + 0.06 * sin(uTime * 0.9 + id * 0.5), L = (1.6 + 3.4 * h.y) * (0.45 + patchy) * pop(zf) * (1.0 - 0.6 * smoothstep(4.0, 1.5, abs((id + 0.5) * cw - 3.0 * float(k) - off - uKid)));
                vec3 c = mix(dk, uLeaf[0].rgb * uLight, 0.35 + 0.2 * h.x);
                put(leafD(rot(-(1.5708 + ln)) * q, L, 0.13, 0.25 * sign(ln)), c);
                if (h.y > 0.72) {
                    vec2 t = L * vec2(-sin(ln), cos(ln)) + vec2(0.0, -0.1);
                    float an = atan(q.y - t.y, q.x - t.x);
                    cut(length(q - t) - 0.42 - 0.08 * cos(an * 4.0), mix(C(0xe03a3a), uLeaf[3].rgb, step(0.5, h.x)) * uLight * 0.8, 0.15, 0.3);
                    put(length(q - t) - 0.13, dk);
                }
            }
        }
    }
    float zo = zForest(uD);
    if (zo > 0.01) {                    // a few huge culms, their leaves hanging from above
        float w = 19.0, i = floor(u / w);
        for (int j = -1; j <= 1; j++) {
            float id = i + float(j);
            vec2 h = hash2(vec2(id, 121.0));
            float cx = (id + 0.5 + 0.5 * (h.x - 0.5)) * w, z = popF(zForest(uD + cx - off), cx - off);
            if (z < 0.05) continue;
            z *= smoothstep(3.0, 5.0, abs(cx - off - uKid));
            vec2 q = vec2(u - cx - 0.004 * (h.y - 0.5) * (p.y + 12.0) * (p.y + 12.0), p.y + 12.0 + (1.0 - z) * 27.0);
            vec3 a = mix(dk, uLeaf[0].rgb * uLight, 0.45), b = mix(dk, uLeaf[1].rgb * uLight, 0.65);
            culm(q, 0.95 + 0.25 * h.y, 6.5, a, b, h.x, 0.0);
            float away = cx - off - uKid, dr = abs(away) < 10.0 ? sign(away) : h.x > 0.5 ? 1.0 : -1.0;      // (never over the cub)
            spray(q - vec2(0.0, 15.0 + 4.0 * h.y), 5.0, dr, a, b, h.y);
            spray(q - vec2(0.0, 21.0 - 2.0 * h.x), 5.5, abs(away) < 10.0 ? dr : -dr, a, b, h.y + 0.4);
        }
    }
    frag = gA;
}
)";

// ------------------------------------------------------------------------------------------------ the drop: home breaks through
// Bamboo bursting out of whatever ground the cub stands on, lit from within, on three planes: giants behind the roofs,
// culms through the way itself, the nearest at the picture's sides. uDreamT: the beats since the drop; most shoot up on
// the first, more on each of the next ones; each bar unfurls another tier of leaves and lights its lanterns.
inline const char* DREAM = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
uniform float uWhich, uFloor, uKidX, uKidTop;
float grow(float t) { return t <= 0.0 ? 0.0 : 1.0 - exp(-9.0 * t) * cos(8.0 * t); }
void main() {
    vec2 p = screenP(vUv);
    gP = uPx * (uWhich > 1.5 ? 1.5 : 1.0); gA = vec4(0.0);
    float w = uWhich < 0.5 ? 2.7 : uWhich < 1.5 ? 4.3 : 7.0, base = uWhich < 0.5 ? GY - uCamY * uK : uWhich < 1.5 ? uFloor : uViewC.y - uViewH.y - 1.0;
    float out1 = uDream * uDream * (3.0 - 2.0 * uDream), beat = uDreamT;
    float u = p.x + uD * uK, i0 = floor(u / w);
    vec3 L = mix(uLight, vec3(1.0, 0.98, 0.9), 0.55);
    vec3 a = mix(uLeaf[0].rgb, C(0x1f9a5a), 0.35) * L, b = mix(uLeaf[2].rgb, C(0xffe070), 0.45) * L * 1.25;
    if (uWhich < 0.5) { a = mix(a, uHaze, 0.25); b = mix(b, uHaze, 0.10); }
    if (uWhich > 1.5) { a *= 0.45; b *= 0.55; }
    float pulse = exp(-fract(beat) * 5.0);
    for (int j = -2; j <= 2; j++) {
        if (uWhich > 0.5 && abs(j) > 1) continue;
        float id = i0 + float(j);
        vec2 h = hash2(vec2(id, 201.0 + uWhich)), h2 = hash2(vec2(id, 202.0 + uWhich));
        float cx = (id + 0.5 + 0.5 * (h.x - 0.5)) * w, sx = cx - uD * uK;
        float room = smoothstep(uDisc.z - 0.2, uDisc.z + 0.9, abs(sx - uDisc.x));       // the moon stays clear
        if (uWhich > 1.5) room *= step(uDisc.x, sx);
        if (uWhich > 0.5 && uWhich < 1.5 && abs(sx - uKidX - 0.6) < 1.9) continue;
        float birth = h.y < 0.72 ? 0.0 : 1.0 + floor((h.y - 0.72) * 25.0);
        float g = grow(beat - birth) * out1 * room;
        if (g < 0.01) continue;
        float H = (uWhich < 0.5 ? 17.0 + 6.0 * h2.x : uWhich < 1.5 ? 13.0 + 10.0 * h2.x : 30.0) * g;
        H += 0.35 * pulse * step(birth + 1.0, beat) * step(0.5, fract(0.5 * (id + floor(beat))) + 0.01) * out1;
        float y = p.y - base, bend = (h2.y - 0.5) * 0.012 + 0.002 * sin(uTime * 1.3 + id * 2.0);
        vec2 q = vec2(u - cx - bend * y * y, y);
        if (abs(q.x) > 4.6 + 3.0 * step(1.5, uWhich)) continue;
        float r = (uWhich < 0.5 ? 0.42 : uWhich < 1.5 ? 0.34 : 0.85) * (0.85 + 0.4 * h2.y);
        if (y > -1.0 && y < H + 2.5) {
            float nar = r * (1.0 - 0.45 * smoothstep(0.55, 1.0, y / max(H, 0.1)));
            glow(b * exp(-abs(q.x) / (r * 2.2)) * 0.22 * smoothstep(H + 1.0, H - 1.0, y) * smoothstep(-0.5, 1.0, y), 1.0);
            float tip = q.y - H + 1.6 * abs(q.x) / r * 0.5;
            if (tip < 0.3 && y > 0.0) {
                vec4 keep = gA;
                culm(vec2(q.x, y - H), nar, 2.4 + h.x, a * 1.3, b, h.x, 0.0);
                gA = mix(keep, gA, sat(0.5 - tip / gP));
            }
            // on every beat a light climbs the culms, one in two at a time
            if (uWhich < 1.5) {
                float tb = beat * 0.5 + 0.5 * mod(id, 2.0), k = fract(tb), ly = (k * 1.25 - 0.05) * H, on = step(birth + 0.5, beat) * out1 * smoothstep(1.0, 0.75, k);
                float ld = abs(y - ly);
                glow(C(0xffd870) * exp(-ld * 1.5) * exp(-abs(q.x) / (r * 1.8)) * 1.1, on);
            }
            // the tiers of leaves, one more each bar, each opening with a spring
            for (int k = 0; k < 4; k++) {
                float fk = float(k), ts = grow((beat - birth - 0.5 - fk * 4.0 + (k == 0 ? 0.35 : 0.0)) * 0.55) * out1;
                float yy = H * (0.93 - 0.20 * fk) - 0.6 * h2.y;
                if (ts < 0.02 || yy < 1.0) continue;
                float sz = (uWhich < 0.5 ? 2.2 : uWhich < 1.5 ? 2.4 : 4.6) * ts * (1.0 + 0.10 * pulse);
                float dr = uWhich > 1.5 || mod(fk + floor(h.x * 2.0), 2.0) < 0.5 ? 1.0 : -1.0;
                spray(q - vec2(0.0, yy), sz, dr, a * 1.15, b * 1.05, h2.y + fk * 0.37);
                if (k == 0 && uWhich < 1.5) spray(q - vec2(0.0, yy + 0.3), sz * 0.8, -dr, a * 1.15, b * 1.05, h2.x + 0.7);
                if (k > 0 && uWhich < 1.5 && fract(h.y * 7.0 + fk * 0.4) < 0.7) {
                    float lit = ts * (0.75 + 0.35 * pulse * step(0.5, fract(0.25 * (id + fk + floor(beat)))));
                    vec2 lq = q - vec2(dr * sz * 0.62, yy - 1.35 - 0.1 * sin(uTime * 1.5 + id));
                    put(max(abs(lq.x) - 0.03, abs(lq.y - 0.75) - 0.6), a * 0.4);
                    lantern(lq, 0.55 * ts, (fract(h.x * 9.0 + fk * 0.5) < 0.5 ? C(0xff6a3a) : C(0xffc040)) * 1.3, lit);
                }
            }
        }
        // the ground torn open at its foot
        if (uWhich > 0.5 && uWhich < 1.5) {
            float m = max(ell(q, vec2(r * 3.2, 0.62 * sat(g * 1.4))), -0.1 - q.y);
            float an = atan(q.y, q.x);
            cut(m - 0.12 * abs(sin(an * 6.0 + id)) * sat(g), mix(C(0x8a5a4a), C(0x5a3a5a), h.x) * L, 0.2, 0.4);
        }
    }
    // the cub's own shoot
    if (uWhich > 0.5 && uWhich < 1.5 && uKidTop > uFloor + 0.05) {
        vec2 q = vec2(p.x - uKidX - 0.06 * sin(uTime * 1.4) * (p.y - uFloor) * 0.25, p.y - uFloor);
        float H = uKidTop - uFloor;
        glow(b * exp(-abs(q.x) / 0.9) * 0.28 * smoothstep(H + 1.0, H - 1.0, q.y) * smoothstep(-0.5, 1.0, q.y), 1.0);
        if (q.y > 0.0 && q.y < H) culm(vec2(q.x, q.y - H), 0.36, 2.2, a * 1.3, b, 0.3, 0.0);
        spray(q - vec2(0.0, H - 0.1), 1.9, 1.0, a * 1.15, b, 0.21);
        spray(q - vec2(0.0, H), 1.7, -1.0, a * 1.15, b, 0.63);
        cut(max(ell(q, vec2(1.3, 0.6)), -0.1 - q.y) - 0.12 * abs(sin(atan(q.y, q.x) * 6.0)), C(0x7a4a4a) * L, 0.2, 0.4);
    }
    frag = gA;
}
)";

// ------------------------------------------------------------------------------------------------ laying a sheet on the picture
inline const char* LAY = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
uniform sampler2D uSheet, uSoft, uFib; // the sheet, its blurred small copy, the paper's fibres
uniform vec2 uTexel, uDrop;            // a pixel; the shadow's offset
uniform vec3 uHz;
uniform float uHazeA, uShadow, uBlur, uSoftR, uAlpha, uGrain;
uniform vec2 uGrainO;
float fib(vec2 q) { return textureLod(uFib, q / 256.0, 0.0).r; }
void main() {
    vec2 uv = vUv;
    vec2 gp = gl_FragCoord.xy * uTexel.y * 1080.0 + uGrainO;
    vec4 t;
    if (uBlur > 0.0005) {
        t = vec4(0.0);
        float j = hash(gl_FragCoord.xy);
        for (int i = 0; i < 12; i++) t += textureLod(uSheet, uv + vec2((float(i) + j) / 12.0 - 0.5, 0.0) * uBlur, 0.0);
        t /= 12.0;
    } else t = textureLod(uSheet, uv, 0.0);
    float a = t.a;
    // fibres: a fine tooth, long soft flocks
    float g = (fib(gp * 1.0) - 0.5) * 0.55 + (fib(gp * vec2(0.23, 0.31)) - 0.5) * 0.5 + (fib(gp * 0.05 + 30.0) - 0.5) * 0.45;
    float g2 = (fib(gp * 1.0 + vec2(0.9, 0.9)) - 0.5) * 0.55 + (fib(gp * vec2(0.23, 0.31) + 0.3) - 0.5) * 0.5;
    vec3 c = t.rgb;
    float sh = 0.0;
    c *= 1.0 + uGrain * (0.10 * g + 0.45 * (g2 - g * 0.78));
    // the cut edge: lit from above on the left, dark under
    float e1 = textureLod(uSheet, uv + vec2(-1.3, 1.3) * uTexel, 0.0).a, e2 = textureLod(uSheet, uv + vec2(1.3, -1.3) * uTexel, 0.0).a;
    if (uBlur < 0.0005) c *= 1.0 + 0.45 * sat(a - e1) - 0.30 * sat(a - e2);
    // its shadow on what is behind
    vec2 r = uTexel * uSoftR;
    vec2 su = vUv - uDrop;
    sh = textureLod(uSoft, su, 0.0).a * 2.0 + textureLod(uSoft, su + r * vec2(1.0, 0.4), 0.0).a + textureLod(uSoft, su + r * vec2(-0.4, 1.0), 0.0).a
       + textureLod(uSoft, su + r * vec2(-1.0, -0.4), 0.0).a + textureLod(uSoft, su + r * vec2(0.4, -1.0), 0.0).a
       + textureLod(uSoft, su + r * vec2(1.4, -1.4), 0.0).a + textureLod(uSoft, su + r * vec2(-1.4, 1.4), 0.0).a;
    sh = sh / 8.0 * uShadow;
    c = mix(c, uHz * a, uHazeA);
    float oa = 1.0 - (1.0 - a) * (1.0 - sh);
    frag = vec4(c, oa) * uAlpha;
}
)";

// ------------------------------------------------------------------------------------------------ the pandas
// A paper puppet: a big round head on a chubby body, its parts cut in cream and in night-blue paper, each laid on the
// other with its little shadow. The face slides round the head as it turns; everything else is its pose.
inline const char* PANDA = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
uniform vec2 uPos;
uniform float uH, uFace, uAdult, uRoll;
uniform vec4 uA, uB, uE, uF, uG;      // turn walk phase sit | mood tilt hop lean | blink joy surprise munch | arms wipe tear hug | look x y breath climb
uniform vec2 uEars;
uniform vec3 uRim;
vec3 CR, CR2, NV, NV2;
float limb(vec2 q, vec2 a, vec2 b, float ra, float rb) {
    vec2 pa = q - a, ba = b - a; float h = sat(dot(pa, ba) / dot(ba, ba));
    return length(pa - ba * h) - mix(ra, rb, h);
}
void part(float d, vec3 c) { cut(d, c, 0.022, 0.42); }
void foot(vec2 q, float sole, float s) {      // sitting, its sole toward us: the pads
    float d = ell(q, vec2(0.082, 0.088) * s);
    part(d, NV);
    if (sole > 0.4) {
        put(ell(q + vec2(0.0, 0.016), vec2(0.040, 0.033)), NV2 * 1.5);
        put(min(length(q - vec2(0.0, 0.045)), min(length(q - vec2(-0.038, 0.030)), length(q - vec2(0.038, 0.030)))) - 0.014, NV2 * 1.5);
    }
}
void main() {
    vec2 p = screenP(vUv);
    vec2 q = (p - uPos) / uH;
    gP = uPx / uH; gA = vec4(0.0);
    if (abs(q.x) > 0.75 || q.y < -0.2 || q.y > 1.5) { frag = vec4(0.0); return; }
    q.x *= uFace;
    float t = uA.x, at = abs(t), walk = uA.y, ph = uA.z, sit = uA.w, mood = uB.x, sad = 1.0 - mood, climb = uG.w, A = uAdult;
    vec3 L = uLight * 1.05 + 0.03;
    CR = C(0xfff4e2) * L; CR2 = C(0xffe4c6) * L; NV = C(0x33294e) * (0.35 + 0.75 * L) ; NV2 = C(0x8a6a92) * L;
    q = rot(-uRoll) * q;
    q.y -= uB.z;
    // squash and stretch in a hop
    float sq = clamp(uB.z * 0.9, 0.0, 0.05);
    q.x *= 1.0 + sq; q.y *= 1.0 - sq * 0.6;
    float rock = sin(ph) * 0.075 * walk - uB.w * 0.10;
    float br = 0.010 * sin(uG.z);
    // legs, on the ground (they do not rock)
    float s1 = sin(ph), c1 = cos(ph);
    vec2 fN = vec2(mix(-0.115, -0.075, at) + t * 0.13 * s1 * walk, 0.068 + 0.060 * max(0.0, c1) * walk);
    vec2 fF = vec2(mix(0.115, 0.080, at) - t * 0.13 * s1 * walk, 0.068 + 0.060 * max(0.0, -c1) * walk);
    fN = mix(fN, vec2(-0.165 + 0.05 * t, 0.085), sit); fF = mix(fF, vec2(0.165 + 0.05 * t, 0.085), sit);
    fN = mix(fN, vec2(0.31, 0.07), climb); fF = mix(fF, vec2(0.37, 0.18), climb);
    vec2 b = rot(-rock) * (q - vec2(0.0, 0.10)) + vec2(0.0, 0.10);
    b.y -= walk * 0.022 * abs(s1);
    float sd = 0.075 * sit;
    b.y += sd;
    vec2 hipN = vec2(-0.10, 0.20 - sd), hipF = vec2(0.10, 0.20 - sd);
    // head
    float hs = 1.0 - 0.10 * A;
    vec2 neck = vec2(0.0, 0.47);
    float tilt = uB.y + rock * 0.55;
    vec2 h = rot(-tilt) * (b - neck - vec2(0.0, br * 0.8 - 0.012 * sad)) - vec2(0.035 * t, 0.185 * hs + 0.02 * A);
    h /= hs;
    // arms: hands from the pose
    float sw = 0.10 * s1 * walk;
    vec2 shN = vec2(-0.175 + 0.12 * max(climb, uF.w), 0.400), shF = vec2(0.180 - 0.05 * at, 0.405);
    vec2 hN = vec2(-0.235 + 0.05 * at - t * sw * 1.4, 0.265 + 0.04 * abs(sw)), hF = vec2(0.235 - 0.02 * at + t * sw * 1.4, 0.265);
    hN = mix(hN, vec2(-0.165, 0.19), sit * 0.7); hF = mix(hF, vec2(0.165, 0.19), sit * 0.7);
    float wv = 0.03 * sin(uTime * 9.0);
    hN = mix(hN, vec2(-0.41, 0.56 + wv), uF.x); hF = mix(hF, vec2(0.41, 0.56 - wv), uF.x);
    hN = mix(hN, vec2(-0.13 + 0.17 * t, 0.63 + 0.012 * sin(uTime * 8.0)), uF.y);
    hN = mix(hN, vec2(-0.075 + 0.20 * t, 0.475), uE.w); hF = mix(hF, vec2(0.085 + 0.18 * t, 0.485), uE.w);
    hN = mix(hN, vec2(0.16, 0.345), uF.w); hF = mix(hF, vec2(0.33, 0.39), uF.w);
    hN = mix(hN, vec2(0.37, 0.345), climb); hF = mix(hF, vec2(0.40, 0.47), climb);
    bool over = uF.y > 0.35 || uE.w > 0.35 || climb > 0.3;
    // ---- far arm, legs, tail
    if (!over) part(limb(b, shF, hF, 0.070, 0.074), NV * 0.86);
    if (at > 0.3) part(length(b - vec2(-0.255 * sign(t), 0.19)) - 0.052 * smoothstep(0.3, 0.6, at), CR2);
    if (sit < 0.5) {
        part(limb(q, hipF, fF, 0.090, 0.066), NV * 0.86);
        part(ell(q - fF - vec2(0.022 * t, -0.012), vec2(0.096, 0.056)), NV * 0.86);
        part(limb(q, hipN, fN, 0.090, 0.066), NV);
        part(ell(q - fN - vec2(0.022 * t, -0.012), vec2(0.096, 0.056)), NV);
    }
    // ---- body: a pear of cream paper, its shoulders in blue, a paler belly
    vec2 bw = vec2(0.250 + br * 0.6 + 0.018 * A, 0.225 - br * 0.3);
    float body = smin(ell(b - vec2(0.0, 0.295), bw), length((b - vec2(0.0, 0.43)) * vec2(1.0, 1.1)) - 0.170, 0.12);
    part(body, mix(CR2, CR, sat((b.y - 0.08) * 4.0)));
    float belly = ell(b - vec2(0.035 * t, 0.255), vec2(0.165, 0.150));
    ink(max(belly, body + 0.01), CR * 1.05, 0.8);
    float band = max(body, 0.335 + 1.1 * (b.x - 0.02 * t) * (b.x - 0.02 * t) - b.y);
    if (body < 0.0) gA.rgb *= 1.0 - 0.30 * exp(-max(band, 0.0) / 0.014) * step(0.0, band);
    put(band, NV);
    if (sit >= 0.5) { foot(q - fF, sit, 1.0); foot(q - fN, sit, 1.0); }
    if (!over) part(limb(b, shN, hN, 0.070, 0.076), NV * 1.06);
    // ---- ears
    float drop1 = 0.05 * sad;
    for (int i = 0; i < 2; i++) {
        float sd2 = i == 0 ? -1.0 : 1.0;
        vec2 e = vec2(sd2 * 0.232 - 0.055 * t, 0.212 - drop1) + vec2(sd2 * 0.10, 1.0) * (i == 0 ? uEars.x : uEars.y) * 0.05 + vec2(sd2 * drop1 * 0.4, 0.0);
        float d = ell(rot(-sd2 * (0.2 + sad * 0.5)) * (h - e), vec2(0.100, 0.096));
        part(d, NV);
        put(ell(h - e - vec2(0.012 * t, -0.012), vec2(0.056, 0.052)), NV2);
    }
    // ---- head: round, fuller at the cheeks, a tuft
    float ta = 0.10 * sat(h.y / 0.27);
    float hd = ell(h, vec2(0.335 * (1.0 - ta), 0.272));
    hd = smin(hd, min(length(h - vec2(-0.195 + 0.03 * t, -0.085)), length(h - vec2(0.195 + 0.03 * t, -0.085))) - 0.158, 0.09);
    hd = min(hd, min(leafD(rot(-1.75) * (h - vec2(-0.012 + 0.03 * t, 0.252)), 0.062, 0.020, 0.35), leafD(rot(-1.15) * (h - vec2(0.012 + 0.03 * t, 0.252)), 0.050, 0.018, 0.35)));
    part(hd, mix(CR2, CR, sat(0.75 + h.y * 2.2)));
    // light from the scene on one side
    gA.rgb += uRim * 0.35 * CR * smoothstep(-0.045, 0.0, hd) * smoothstep(0.0, -0.004, hd) * sat(0.4 + h.x * 3.0) * gA.a;
    float T = t * 0.66;
    // the muzzle
    float sx = 0.285 * sin(T), sc = cos(T);
    // cheeks
    for (int i = 0; i < 2; i++) {
        float a = (i == 0 ? -0.93 : 0.93) + T, c = cos(a);
        if (c > 0.1) puta(max(ell(h - vec2(0.300 * sin(a), -0.108), vec2(0.056 * (0.35 + 0.65 * c), 0.034)), hd + 0.004), C(0xff8a8a) * L, 0.60 + 0.25 * mood);
    }
    // eyes in their patches
    float joy = uE.y, blink = uE.x, sur = uE.z;
    for (int i = 0; i < 2; i++) {
        float sd2 = i == 0 ? -1.0 : 1.0;
        float a = sd2 * 0.50 + T, c = cos(a);
        if (c < 0.12) continue;
        vec2 ec = vec2(0.290 * sin(a), -0.002 - 0.012 * sad);
        vec2 e = h - ec; e.x /= (0.30 + 0.70 * c);
        vec2 pe = rot(sd2 * (0.52 + 0.30 * sad)) * (e - vec2(sd2 * 0.008, -0.010));
        float pd = max(ell(pe, vec2(0.082, 0.108)), hd + 0.006);
        shade(pd, 0.012, 0.18);
        put(pd, NV);
        vec2 g = e - vec2(-sd2 * 0.004, 0.010);
        float r = 0.056 * (1.0 + 0.16 * sur);
        if (joy > 0.5) {                      // ^ ^
            float arc = max(abs(length(g + vec2(0.0, 0.030)) - 0.046) - 0.0105, -g.y - 0.018);
            put(arc, C(0xfff4e2) * (0.3 + L * 0.8));
        } else {
            float open = 1.0 - blink;
            float ew = length(g) - r;
            float lid = (g.y - r * (2.2 * open - 1.0)) + sad * sd2 * g.x * 0.12;
            float eye = max(ew, lid);
            put(eye, C(0xfffaf0) * (0.35 + 0.75 * L));
            vec2 lk = vec2(uG.x * 0.010, uG.y * 0.009);
            vec2 pp = g - lk - vec2(-sd2 * 0.003, -0.001);
            float pu = max(length(pp) - r * 0.88, lid);
            put(pu, C(0x160d22) * (0.4 + L));
            put(max(max(length(pp) - r * 0.76, abs(length(pp - vec2(0.0, 0.016)) - r * 0.80) - 0.010), max(lid, pp.y + 0.004)), C(0xa05a34) * (0.35 + L));   // a warm light low in the iris
            put(max(length(pp - vec2(0.017, 0.019)) - 0.0175 * (1.0 + 0.2 * sur), lid), vec3(1.0) * (0.55 + 0.6 * L));
            put(max(length(pp - vec2(-0.017, -0.020)) - 0.0085 * (1.0 + 0.7 * sad), lid), vec3(1.0) * (0.45 + 0.5 * L));
            if (sad > 0.5) put(max(max(abs(length(g) - r * 0.93) - 0.006, g.y + 0.012), lid), C(0xa8e0ff) * (0.4 + L) * (sad));    // welling up
            if (blink > 0.7) put(max(abs(length(g - vec2(0.0, 0.02)) - 0.045) - 0.006, g.y + 0.004), C(0xc8b8d8) * L);
        }
        // a brow, worried or lifted
        vec2 bo = h - vec2(0.27 * sin(a), 0.150 + 0.018 * (mood + sur));
        bo = rot(sd2 * mix(0.70, -0.10, mood)) * (bo + vec2(sd2 * 0.03, -0.012) * sad);
        put(ell(bo, vec2(0.036 * c, 0.0115 + 0.004 * sad)), mix(CR2 * 0.45, NV, 0.45));
    }
    vec2 m = h - vec2(sx, -0.078); m.x /= sc;
    ink(max(ell(m - vec2(0.0, -0.022), vec2(0.088, 0.058)), hd), CR * 1.10, 0.9);
    float nose = smin(ell(m - vec2(0.0, 0.006), vec2(0.036, 0.022)), length(m + vec2(0.0, 0.010)) - 0.012, 0.02);
    part(nose, C(0x2a1c38) * (0.45 + L));
    put(ell(m - vec2(0.010, 0.013), vec2(0.011, 0.005)), vec3(0.75) * L + 0.05);
    vec2 mo = m + vec2(0.0, 0.046);
    vec3 mk = C(0x4a2438) * (0.45 + L);
    float hap = max(joy, smoothstep(0.62, 0.9, mood)) * (1.0 - uE.w) * (1.0 - sur);
    if (uE.w > 0.3) {
        float ch = 0.006 * sin(uTime * 13.0);
        put(ell(mo - vec2(0.0, ch), vec2(0.020, 0.012 + ch)), mk);
    } else if (sur > 0.4) put(ell(mo + vec2(0.0, 0.006), vec2(0.018, 0.024)), mk);
    else {
        float w1 = abs(length(vec2(abs(mo.x) - 0.021, mo.y - 0.006)) - 0.021) - 0.0050;
        if (mood > 0.35) {
            if (hap > 0.3) {
                float op = max(ell(mo - vec2(0.0, 0.0), vec2(0.034, 0.045 * hap)), mo.y + 0.004);
                put(op, mk);
                put(max(ell(mo + vec2(0.0, 0.040 * hap), vec2(0.022, 0.020)), op + 0.003), C(0xff7a86) * L * 1.1);
            }
            put(max(w1, mo.y - 0.006), mk);
        } else put(max(abs(length(mo + vec2(0.0, 0.022)) - 0.021) - 0.0048, -mo.y - 0.014), mk);
    }
    // a tear
    if (uF.z > 0.02) {
        float a = -0.55 + T;
        vec2 tr = h - vec2(0.29 * sin(a), -0.085 - 0.05 * fract(uTime * 0.6) * uF.z);
        put(smin(length(tr) - 0.017 * uF.z, leafD(rot(-1.5708) * (tr - vec2(0.0, 0.004)), 0.045 * uF.z, 0.010, 0.0), 0.01), C(0xa8e4ff) * (0.5 + L));
    }
    // ---- arms in front of the face
    if (over) {
        if (uE.w > 0.35) {                    // a stick of bamboo between its paws
            vec2 s0 = 0.5 * (hN + hF) + vec2(0.0, 0.035), sq2 = rot(-0.18) * (b - s0);
            part(box(sq2, vec2(0.16, 0.021)), uLeaf[2].rgb * L * 1.1);
            put(max(abs(abs(sq2.x) - 0.06) - 0.006, abs(sq2.y) - 0.021), uLeaf[0].rgb * L);
            part(leafD(rot(-0.7) * (sq2 - vec2(0.15, 0.0)), 0.13, 0.024, 0.2), uLeaf[1].rgb * L * 1.2);
        }
        part(limb(b, shF, hF, 0.066, 0.070), NV * 0.95);
        part(limb(b, shN, hN, 0.066, 0.070), NV * 1.06);
    }
    frag = gA;
}
)";

// ------------------------------------------------------------------------------------------------ small things
inline const char* SPRITE_VS = R"(#version 330 core
layout(location = 0) in vec2 aQ;
layout(location = 1) in vec4 aA;      // x, y, size, mode
layout(location = 2) in vec4 aB;      // color, alpha
layout(location = 3) in vec4 aC;      // turn, flap, -, -
uniform mat4 uVP;
out vec2 vQ;
flat out vec4 vCol;
flat out vec4 vPar;
flat out float vMode;
void main() {
    vQ = aQ * 1.15; vCol = aB; vPar = vec4(aC.xy, aA.z, 0.0); vMode = aA.w;
    float c = cos(aC.x), s = sin(aC.x);
    vec2 r = vec2(c * vQ.x - s * vQ.y, s * vQ.x + c * vQ.y);
    gl_Position = uVP * vec4(aA.xy + r * aA.z, 0.0, 1.0);
}
)";
inline const char* SPRITE_FS = R"(#version 330 core
in vec2 vQ;
flat in vec4 vCol;
flat in vec4 vPar;
flat in float vMode;
out vec4 frag;
//@COMMON
void main() {
    vec2 q = vQ;
    gP = uPx / vPar.z; gA = vec4(0.0);
    if (vMode < 0.5) {                    // a soft light
        float r = length(q);
        gA = vec4(vCol.rgb * (exp(-r * r * 5.0) * 0.55 + smoothstep(0.24, 0.14, r)) * smoothstep(1.1, 0.7, r), 0.0);
    } else if (vMode < 1.5) {             // a petal, a leaf
        float w = max(0.15, abs(cos(vPar.y)));
        float d = leafD(vec2(q.x + 0.8, q.y / w), 1.6, 0.42, 0.0) * w;
        put(d, vCol.rgb * (0.8 + 0.35 * step(0.0, q.y)));
    } else if (vMode < 2.5) {             // a paper bird: two wings, a folded body
        float f = vPar.y;                 // the wings, -1 down .. 1 up
        vec3 c = vCol.rgb;
        float ang = f * 1.15;
        put(leafD(rot(-1.75 - ang * 0.9) * (q - vec2(0.10, 0.06)) * vec2(1.0, sign(f + 0.001)), 0.80, 0.17, 0.18), c * 0.55);      // the far wing
        put(min(leafD(rot(3.35) * (q + vec2(0.30, 0.0)), 0.62, 0.075, 0.12), leafD(rot(2.95) * (q + vec2(0.30, 0.0)), 0.62, 0.075, -0.12)), c * 0.72);     // the tail's fork
        float bd = min(ell(rot(-0.10) * q, vec2(0.44, 0.185)), length(q - vec2(0.38, 0.085)) - 0.165);
        cut(bd, c * 1.05, 0.05, 0.3);
        ink(max(ell(q - vec2(0.05, -0.10), vec2(0.42, 0.13)), bd), vec3(1.0, 0.94, 0.82) * max(max(c.r, c.g), c.b), 0.75);
        put(leafD(rot(0.15) * (q - vec2(0.50, 0.085)), 0.20, 0.045, 0.0), C(0xffb030) * max(max(c.r, c.g), c.b));
        put(length(q - vec2(0.42, 0.125)) - 0.036, C(0x1a1028));
        cut(leafD(rot(-1.95 - ang) * (q - vec2(0.06, 0.05)) * vec2(1.0, sign(f + 0.001)), 0.92, 0.19, 0.20), c * 1.22, 0.05, 0.35);                  // the near wing
    } else if (vMode < 3.5) {             // a heart
        vec2 h = vec2(abs(q.x), q.y + 0.15);
        float d = h.x + h.y > 0.75 ? length(h - vec2(0.36, 0.40)) - 0.42 : max((h.x + abs(h.y - 0.0) * 1.0 - 0.72) * 0.707, -9.0);
        d = h.y < 0.0 ? (h.x - h.y - 0.72) * 0.707 : d;
        cut(d, vCol.rgb, 0.1, 0.3);
        put(length(q - vec2(-0.32, 0.36)) - 0.10, vCol.rgb * 1.5 + 0.15);
    } else {                              // a scrap of paper
        float w = max(0.12, abs(cos(vPar.y)));
        put(box(vec2(q.x, q.y / w), vec2(0.5)), vCol.rgb * (0.7 + 0.5 * w));
    }
    frag = gA * vCol.a;
}
)";
// the weather: rain in threads, snow, leaves or petals, on three depths
inline const char* WEATHER = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
uniform vec4 uRain;                   // rain, snow, leaves, how fast
uniform vec3 uRainC;
void main() {
    vec2 p = screenP(vUv);
    gP = uPx; gA = vec4(0.0);
    p += vec2(uD * 0.9, uCamY);
    if (uRain.x > 0.01) for (int i = 0; i < 3; i++) {
        float fi = float(i), z = 1.0 + 0.6 * fi;
        vec2 q = p * z; q.x += q.y * 0.16; q += vec2(fi * 17.0, uTime * (26.0 + 5.0 * fi));
        vec2 g = vec2(q.x / 1.05, q.y / 6.5); g.y += hash(vec2(floor(g.x), fi)) * 9.0;
        vec2 id = floor(g); vec2 h = hash2(id + fi * 31.0);
        vec2 f = (fract(g) - 0.5) * vec2(1.05, 6.5);
        float len = 0.5 + 0.9 * h.y;
        float d = max(abs(f.x - (h.x - 0.5) * 0.8) - 0.020 * z, abs(f.y) - len);
        gA += vec4(uRainC, 0.25) * sat(0.5 - d / gP / z) * step(0.35, h.y) * uRain.x * (0.55 - 0.13 * fi) * smoothstep(-len, len, f.y);
    }
    if (uRain.y + uRain.z > 0.01) for (int i = 0; i < 4; i++) {
        float fi = float(i), z = 0.62 + 0.34 * fi, cs = 2.6;
        vec2 q = p * z; q += vec2(fi * 13.0 - uTime * (0.5 + 0.2 * fi), uTime * (uRain.y > 0.5 ? 1.7 : 1.35) * (1.0 + 0.2 * fi));
        vec2 id = floor(q / cs), h = hash2(id + fi * 7.0);
        float a = uTime * (0.7 + h.x) + h.y * 40.0;
        vec2 f = (fract(q / cs) - 0.5) * cs - (h - 0.5) * 1.2 - 0.35 * vec2(sin(a), 0.5 * cos(a * 0.8));
        float on = step(hash(id + 5.0 + fi), max(uRain.y * 0.75, uRain.z * 0.34));
        if (on < 0.5) continue;
        if (uRain.y > uRain.z) puta((length(f) - 0.06 - 0.11 * h.x) , C(0xf4f8ff) * mix(uLight, vec3(1.0), 0.45), uRain.y * 0.92);
        else {
            vec2 l = rot(a * 0.8) * f; float w = 0.3 + 0.7 * abs(cos(a * 1.3));
            float d = leafD(vec2(l.x + 0.24, l.y / w), 0.52, 0.085, 0.15) * w;
            puta(d, mix(uLeaf[3].rgb, uLeaf[2].rgb, step(0.75, h.x)) * mix(uLight, vec3(1.0), 0.15) * (0.85 + 0.3 * step(0.0, l.y)), uRain.z);
        }
    }
    frag = gA;
}
)";

// ------------------------------------------------------------------------------------------------ the pieces
// Each piece one shape cut out of thick card: a cream cut edge, a washi paper of its own colour pasted on, its pattern
// tone on tone (waves, hemp leaves, rice grains...), a soft shadow under it.
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aQ;
layout(location = 1) in vec4 aA;      // x, y, size, mask of the neighbours of its piece (8 bits)
layout(location = 2) in vec4 aB;      // color, alpha
layout(location = 3) in vec4 aC;      // mode, fold, kind, flash
uniform mat4 uVP;
uniform float uShadowPass;
out vec2 vQ;
out vec2 vW;
flat out vec4 vB, vC;
flat out float vN;
void main() {
    vec2 q = aQ * (uShadowPass > 0.5 ? 0.78 : 0.5);
    vQ = q; vB = aB; vC = aC; vN = aA.w; vW = aA.xy / aA.z + q;
    vec2 k = q;
    k.y *= max(0.0, 1.0 - aC.y);
    gl_Position = uVP * vec4(aA.xy + k * aA.z, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(#version 330 core
in vec2 vQ;
in vec2 vW;
flat in vec4 vB, vC;
flat in float vN;
out vec4 frag;
uniform float uShadowPass, uCellPx, uBridge, uDimK;
uniform vec3 uBridgeInk;
uniform sampler2D uFib;
float hash(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float bit(float n, float b) { return mod(floor(n / b), 2.0); }
// the piece's outline within this cell, moved in by e, its corners rounded by r
float shape(vec2 q, float e, float r) {
    float sx = q.x < 0.0 ? 4.0 : 8.0, sy = q.y > 0.0 ? 1.0 : 2.0;
    float dg = q.y > 0.0 ? (q.x < 0.0 ? 16.0 : 32.0) : (q.x < 0.0 ? 64.0 : 128.0);
    bool ox = bit(vN, sx) < 0.5, oy = bit(vN, sy) < 0.5, od = bit(vN, dg) < 0.5;
    vec2 a = abs(q);
    float m = 0.5 - e;
    if (ox && oy) { vec2 d = a - (m - r); return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - r; }
    if (ox) return a.x - m;
    if (oy) return a.y - m;
    if (od) { float rr = 0.06; return (rr + e) - length(max(vec2(0.5 + rr) - a, 0.0)); }
    return -0.5;
}
float S(float d, float w) { return smoothstep(w, -w, d); }
float pattern(vec2 p, float kind, float w) {
    if (kind < 0.5) {                     // bamboo joints
        vec2 g = vec2(p.x * 3.0, p.y * 1.5 + 0.5 * mod(floor(p.x * 3.0), 2.0));
        vec2 f = abs(fract(g) - 0.5);
        return max(S((0.5 - f.x) / 3.0 - 0.018, w), S((0.5 - f.y) / 1.5 - 0.022, w));
    }
    if (kind < 1.5) {                     // waves
        vec2 g = p * vec2(2.0, 4.0); float r = 0.0;
        float row = floor(g.y);
        float best = 0.0;
        for (int k = 0; k <= 2; k++) {
            float rw = row - float(k);
            vec2 c = vec2(floor(g.x - 0.5 * mod(rw, 2.0)) + 0.5 + 0.5 * mod(rw, 2.0), rw);
            vec2 d = (vec2(g.x, g.y) - c) / vec2(2.0, 4.0);
            float l = length(d);
            if (l < 0.25) best = max(S(abs(l - 0.232) - 0.018, w), max(S(abs(l - 0.155) - 0.016, w), S(l - 0.065, w)));
            else continue;
            if (l < 0.25) r = best;
        }
        return r;
    }
    if (kind < 2.5) {                     // checks of two small squares
        vec2 f = abs(fract(p * 2.0) - 0.5) / 2.0;
        return max(S(max(f.x, f.y) - 0.075, w), S(abs(f.x + f.y - 0.25) - 0.012, w));
    }
    if (kind < 3.5) {                     // hemp leaves
        vec2 g = p * 2.0; vec2 f = fract(g) - 0.5;
        float d = min(min(abs(f.x), abs(f.y)), min(abs(f.x + f.y), abs(f.x - f.y)) * 0.707);
        d = min(d, 0.5 - max(abs(f.x), abs(f.y)));
        return S(d / 2.0 - 0.012, w);
    }
    if (kind < 4.5) {                     // rice grains
        vec2 g = p * vec2(3.0, 3.0); g.x += 0.5 * mod(floor(g.y), 2.0);
        vec2 f = (fract(g) - 0.5) / 3.0;
        return S(length(f) - 0.050, w);
    }
    if (kind < 5.5) {                     // arrow feathers
        float x = p.x * 2.0, f = abs(fract(x) - 0.5);
        float y = p.y * 2.0 + f * 1.4;
        return max(S((abs(fract(y) - 0.5) - 0.25) / 2.6, w), S((0.5 - f) / 2.0 - 0.010, w) * 0.8);
    }
    vec2 g = p * 2.0; g.x += 0.5 * mod(floor(g.y), 2.0);   // blossoms
    vec2 f = (fract(g) - 0.5) / 2.0;
    float a = atan(f.y, f.x), l = length(f);
    return max(S(l - 0.115 - 0.040 * cos(a * 5.0 + 1.57), w) - S(l - 0.030, w), 0.0);
}
void main() {
    float w = 0.75 / uCellPx;
    if (uShadowPass > 0.5) {              // the shadow under the piece, on the well and on its neighbours
        if (vC.x > 0.5) discard;
        vec2 d = abs(vQ - vec2(0.05, -0.06)) - 0.43;
        float s = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
        frag = vec4(0.0, 0.0, 0.0, smoothstep(0.16, -0.05, s) * 0.45 * vB.a * (1.0 - vC.y) * (1.0 - uBridge));
        return;
    }
    vec3 col = vB.rgb;                    // sRGB
    float d = shape(vQ, 0.018, 0.15);
    float a = S(d, w);
    if (vC.x > 0.5) {                     // the ghost: the piece's place, a thin dashed cut
        float line = S(abs(d + 0.045) - 0.030, w);
        vec3 g = mix(col, vec3(1.0, 0.96, 0.88), 0.45);
        float f = a * 0.24;
        float o = max(line, f);
        vec3 c = mix(g, uBridgeInk, uBridge);
        frag = vec4(c * o, o) * vB.a * uDimK;
        frag.a = o * vB.a;
        return;
    }
    vec2 gp = vW * uCellPx * (45.0 / max(uCellPx, 1.0));
    float g = textureLod(uFib, gp / 256.0, 0.0).r - 0.5, g2 = textureLod(uFib, (gp + 1.0) / 256.0, 0.0).r - 0.5, gl = textureLod(uFib, gp * 0.12 / 256.0, 0.0).r - 0.5;
    vec3 card = vec3(1.0, 0.955, 0.87);
    float lit = 0.5 + 0.5 * clamp((vQ.y - vQ.x) * 1.2, -1.0, 1.0);
    vec3 c = card * (0.80 + 0.22 * lit);
    float in1 = shape(vQ, 0.075, 0.105);
    // the coloured paper set in its card, a hair of shadow round it
    vec3 pc = col;
    float pt = pattern(vW + vec2(0.5), vC.z, w * 1.1);
    pc = mix(pc, mix(pc, vec3(1.0, 0.97, 0.9), 0.30), pt * 0.85);
    pc *= 0.94 + 0.10 * lit;
    pc *= 1.0 - 0.28 * smoothstep(-0.055, 0.0, shape(vQ + vec2(0.012, -0.012) * 1.4, 0.075, 0.105)) * S(in1, w);
    c = mix(c, pc, S(in1, w));
    c *= 1.0 + 0.10 * g + 0.30 * (g2 - g) + 0.08 * gl;
    c *= 1.0 - 0.45 * vC.y;
    c += vC.w * 0.18;
    c = mix(c, uBridgeInk, uBridge);
    frag = vec4(c * a * uDimK, a) * vB.a;
}
)";

// ------------------------------------------------------------------------------------------------ the last pass
// The picture toned, its lights blooming; the well: a sheet of dark tracing paper set in the scenery (what is behind
// it dimmed and blurred), a thin card frame; the two columns' own smaller sheets.
inline const char* POST = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//@COMMON
uniform sampler2D uScene, uGlow, uFib;
uniform vec3 uVeil, uFrame, uBridgeC, uBridgeInk;
uniform vec4 uCardL, uCardR, uCardS;  // the hold's, the next pieces' and the score's sheets (x0 y0 x1 y1)
uniform vec2 uTexel;
uniform float uFade, uDim, uOver, uBare, uBridge, uWell, uSat, uSlow;
vec3 tone(vec3 c) {
    c = c / (1.0 + max(max(c.r, max(c.g, c.b)) - 0.80, 0.0) * 0.72);
    return pow(max(c, 0.0), vec3(1.0 / 2.2));
}
void main() {
    vec2 p = screenP(vUv);
    vec3 c = textureLod(uScene, vUv, 0.0).rgb;
    vec3 b1 = textureLod(uGlow, vUv, 1.0).rgb, b3 = textureLod(uGlow, vUv, 3.0).rgb, b5 = textureLod(uGlow, vUv, 5.0).rgb;
    c += max(b3 - 0.50, 0.0) * 0.28 + max(b5 - 0.42, 0.0) * 0.30;
    vec3 blur = b3;
    if (uSlow > 0.001) c = mix(c, vec3(dot(c, vec3(0.25, 0.6, 0.15))) * vec3(0.50, 0.72, 1.25), 0.32 * uSlow) * mix(vec3(1.0), vec3(0.72, 0.86, 1.12), uSlow);
    float l = dot(c, vec3(0.3, 0.59, 0.11));
    c = max(mix(vec3(l), c, uSat), 0.0);
    c = mix(c, vec3(l) * vec3(0.32, 0.38, 0.62), 0.75 * uOver);
    vec2 v = vUv - 0.5;
    c *= 1.0 - 0.42 * dot(v, v);
    vec3 s = tone(c);
    if (uBare < 0.999) {
        float k = 1.0 - uBare, px = uPx;
        // a soft shade in the two corners that hold lettering on the scenery
        vec2 co = vec2(uViewC.x - uViewH.x, abs(p.y - uViewC.y) - uViewH.y);
        float shade = smoothstep(11.0, 3.0, p.x - co.x) * smoothstep(-4.6, -1.2, co.y);
        s *= mix(vec3(1.0), vec3(0.40, 0.36, 0.50), shade * k);
        float dw = rbox(p, vec2(5.0, 10.0) + 0.16, 0.22);
        float dl = rbox(p - 0.5 * (uCardL.xy + uCardL.zw), 0.5 * (uCardL.zw - uCardL.xy), 0.35);
        float dr = rbox(p - 0.5 * (uCardR.xy + uCardR.zw), 0.5 * (uCardR.zw - uCardR.xy), 0.35);
        float dt = rbox(p - 0.5 * (uCardS.xy + uCardS.zw), 0.5 * (uCardS.zw - uCardS.xy), 0.35);
        float dc = min(dt, min(dl, dr));
        // their shadows on the scenery
        float ds = min(rbox(p - vec2(0.22, -0.28), vec2(5.0, 10.0) + 0.16, 0.3), min(rbox(p - vec2(0.16, -0.2) - 0.5 * (uCardL.xy + uCardL.zw), 0.5 * (uCardL.zw - uCardL.xy), 0.35), rbox(p - vec2(0.16, -0.2) - 0.5 * (uCardR.xy + uCardR.zw), 0.5 * (uCardR.zw - uCardR.xy), 0.35)));
        ds = min(ds, rbox(p - vec2(0.16, -0.2) - 0.5 * (uCardS.xy + uCardS.zw), 0.5 * (uCardS.zw - uCardS.xy), 0.35));
        s *= 1.0 - 0.42 * k * smoothstep(0.75, -0.1, ds) * (1.0 - uBridge);
        float g = textureLod(uFib, gl_FragCoord.xy * uTexel.y * 1080.0 / 256.0, 0.0).r - 0.5, gg = textureLod(uFib, gl_FragCoord.xy * uTexel.y * 1080.0 * 0.06 / 256.0, 0.0).r - 0.5;
        vec3 bl = tone(mix(blur, b5, 0.35));
        vec3 deep = pow(uVeil, vec3(1.0 / 2.2));
        vec3 wl = mix(deep, deep * 0.55 + bl * 0.42, 1.0 - uWell) * (1.0 + 0.05 * g + 0.10 * gg);
        // the columns of the well, barely
        float cx = abs(fract(p.x + 0.5) - 0.5);
        if (dw < 0.0 && abs(p.x) < 4.7) wl += 0.014 * smoothstep(px * 1.3, 0.0, 0.5 - abs(fract(p.x) - 0.5));
        vec3 cd = mix(deep * 0.8 + bl * 0.24, deep, 0.35) * (1.0 + 0.05 * g + 0.10 * gg);
        float aw = sat(0.5 - dw / px), ac = sat(0.5 - dc / px);
        s = mix(s, mix(cd, uBridgeC, uBridge), ac * 0.86 * k * (1.0 - 0.9 * uBridge));
        s = mix(s, mix(wl, uBridgeC, uBridge), aw * 0.97 * k);
        // the frame: a strip of card
        float fr = max(dw, -dw - 0.085);
        vec3 fc = uFrame * (0.92 + 0.16 * step(0.0, p.y - p.x * 0.4)) * (1.0 + 0.08 * g);
        s = mix(s, mix(fc, uBridgeInk * 0.6, uBridge), sat(0.5 - fr / px) * k);
        s *= 1.0 - 0.35 * k * aw * exp(-max(-dw - 0.085, 0.0) / 0.12) * step(0.085, -dw) * step(0.0, p.y - 9.0);
        float cr = max(dc, -dc - 0.045);
        s = mix(s, uFrame, 0.55 * sat(0.5 - cr / px) * k * (1.0 - uBridge));
    }
    s *= (1.0 - uDim * 0.5) * uFade;
    s += (hash(gl_FragCoord.xy + 0.5) - 0.5) / 255.0;
    frag = vec4(s, 1.0);
}
)";

// the HUD's flat rectangles
inline const char* SHAPE_VS = R"(#version 330 core
layout(location = 0) in vec2 aP;
layout(location = 1) in vec4 aCol;
uniform vec2 uRes;
out vec4 vCol;
void main() { vCol = aCol; gl_Position = vec4(aP.x / uRes.x * 2.0 - 1.0, 1.0 - aP.y / uRes.y * 2.0, 0.0, 1.0); }
)";
inline const char* SHAPE_FS = R"(#version 330 core
in vec4 vCol;
out vec4 frag;
void main() { frag = vec4(vCol.rgb * vCol.a, vCol.a); }
)";
inline const char* LETTER = R"(
vec4 letter(Letter L) {
    float d = 0.5 + L.dist / L.em * 4.0157;
    float w = max(fwidth(d), 1e-3) * 0.75;
    float fill = pow(smoothstep(0.47 - w, 0.47 + w, d), 1.0 / 2.2);
    float halo = 1.0 - pow(1.0 - smoothstep(0.15, 0.45, d) * uP0.a, 1.0 / 2.2);
    float a = max(fill, halo);
    return vec4(L.ink.rgb * fill + uP0.rgb * (a - fill), a) * L.ink.a;
}
)";

} // namespace panda_paper
