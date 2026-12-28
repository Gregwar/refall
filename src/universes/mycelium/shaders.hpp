#pragma once
// MYCELIUM's shaders: the world (the planet, its night sky, the moon and space in one ray-traced pass; the glowing
// threads, the mushrooms turned on a lathe, the ground cover, clouds, the lights in the air) at a reduced resolution
// with depth, a soft bloom, the stars at full resolution, then the veil behind the well, the felt pieces, the lettering.
// Positions are in meters, drawn relative to the eye (uVP has the eye at its origin): the world spans from a
// millimeter of moss to the whole Earth.

namespace mycelium_shaders {

// Shared noise (prepended after the #version line).
inline const char* COMMON_GLSL = R"(
float sq(float x) { return x * x; }
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
// the stars' cells, thousands apart: a hash without sin (a GPU's sin loses its precision that far out, Intel's at
// least, and the stars line up)
float starHash(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
vec2 starHash2(vec2 p) { return vec2(starHash(p), starHash(p + 19.19)); }
float hash1(float n) { return fract(sin(n * 127.1 + 0.37) * 43758.5453); }
vec2 hash2(vec2 p) { return vec2(hash(p), hash(p + 19.19)); }
float vnoise(vec2 p) {
#ifdef LATTICE // (a light machine: the corners baked, one fetch; folded back far out, where the lattice does not close on itself)
    p = 127.0 - abs(mod(p + 127.0, 508.0) - 254.0);
#endif
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
#ifdef LATTICE
    vec4 k = corners(i);
    return mix(mix(k.x, k.y, f.x), mix(k.z, k.w, f.x), f.y);
#else
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
#endif
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = mat2(0.8, -0.6, 0.6, 0.8) * p * 2.03 + 1.7; a *= 0.5; }
    return s / 0.9375;
}
float hash3(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float vnoise3(vec3 p) {
#ifdef LATTICE
    p = 31.0 - abs(mod(p + 31.0, 124.0) - 62.0);
#endif
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
#ifdef LATTICE
    vec4 k0, k1;
    corners3(i, k0, k1);
    k0 = mix(k0, k1, f.z);
    k0.xy = mix(k0.xz, k0.yw, f.x);
    return mix(k0.x, k0.y, f.y);
#else
    float a = mix(hash3(i), hash3(i + vec3(1, 0, 0)), f.x), b = mix(hash3(i + vec3(0, 1, 0)), hash3(i + vec3(1, 1, 0)), f.x);
    float c = mix(hash3(i + vec3(0, 0, 1)), hash3(i + vec3(1, 0, 1)), f.x), d = mix(hash3(i + vec3(0, 1, 1)), hash3(i + vec3(1, 1, 1)), f.x);
    return mix(mix(a, b, f.y), mix(c, d, f.y), f.z);
#endif
}
float fbm3(vec3 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise3(p); p = p * 2.07 + vec3(1.7, 9.2, 3.1); a *= 0.5; }
    return s / 0.9375;
}
)";

// The world's light: a moonlit night; a night mist that scales with the view (a macro's haze close up), the air's own
// perspective farther out; nothing of either in space.
inline const char* LIGHT_GLSL = R"(
uniform vec3 uEye, uMoonDir, uMoonC, uAmbC, uMistC, uNetC;
uniform float uFogK, uMistK, uAlt, uBridge, uTime, uMacro; // uMacro: 1 at the macro start (the first centimeter)
uniform vec3 uBridgeCol;
float airDensity(float h0, float h1) {
    const float H = 8500.0;
    float x0 = max(h0, 0.0) / H, x1 = max(h1, 0.0) / H;
    float dx = abs(x1 - x0);
    return dx > 1e-3 ? (exp(-min(x0, x1)) - exp(-max(x0, x1))) / dx : exp(-x0);
}
float fogOf(vec3 wp) {
    vec3 d = wp - uEye;
    float L = length(d);
    return exp(-uFogK * L * airDensity(uAlt, wp.y) - uMistK * L);
}
vec3 atmos(vec3 col, vec3 wp) {
    col = mix(uMistC, col, fogOf(wp));
    return mix(col, uBridgeCol, uBridge);
}
)";

// The drop's waves (uWaves: ln of the distance from the spore, the strength): a crest with a sharp front and a long
// glow behind it.
inline const char* WAVE_GLSL = R"(
uniform vec4 uWaves[4]; // ln(distance), strength, 1 if it leaves a color behind it, - (the oldest first)
uniform vec4 uTintA[5]; // the network's colors, each a pair the threads wind between: what the waves run over (0), then
uniform vec3 uTintB[5]; // each wave's own (a: 1 where it isn't the variant's)
float lrOf(vec3 w) { // ln of the distance from the spore along the ground
    return log(max(dot(w, w) < 1.0e10 ? length(w.xz) : 6.371e6 * atan(length(w.xz), w.y + 6.371e6), 1e-6));
}
vec4 tintAt(float lr, float s) {
    vec4 c = vec4(mix(uTintA[0].rgb, uTintB[0], s), uTintA[0].a);
    for (int i = 0; i < 4; i++)
        c = mix(c, vec4(mix(uTintA[i + 1].rgb, uTintB[i + 1], s), uTintA[i + 1].a), uWaves[i].z * smoothstep(uWaves[i].x + 0.03, uWaves[i].x - 0.3, lr));
    return c;
}
float waveCrest(float lr) {
    float s = 0.0;
    for (int i = 0; i < 4; i++) {
        float x = lr - uWaves[i].x;
        s += uWaves[i].y * (x > 0.0 ? exp(-sq(x / 0.1)) : exp(-sq(x / 0.42)) * 0.55 + exp(x / 0.16) * 0.45);
    }
    return s;
}
)";

// ---------------------------------------------------------------- the sky, the planet, space
// Per pixel: the planet (a sphere under the spore: moss at every scale of the view, tufts in mounds that hide one
// another, then tree crowns, then hills; fallen leaves near the spore, a river, a village, continents and oceans, the
// cities' lights, the day side's crescent from space), backlit by the low moon, lit by the network over it in its
// colors and by the biggest mushrooms' caps, mist in its hollows; the night sky and its long thin clouds, the forest's
// edge along the horizon in three plans, the limb's glow, a faint river of light across space, the moon, round on the
// screen. Writes its depth (the planet's surface). Alpha: where the stars may shine.
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan;
uniform mat4 uVP;
uniform float uPix, uStars, uHills, uReach, uPoolK, uDrift, uCamD;
uniform vec3 uSunDir, uSkyTop, uSkyLow, uDusk, uSpaceC, uNebulaC;
uniform vec3 uMoss, uMossLit, uSoil, uLitter, uField, uForest, uLand, uOcean, uCity;
uniform vec4 uVillage;
uniform vec4 uMoonS;      // the moon on the screen (in the view's tangents): x, y, radius; its haze
uniform vec4 uLightP[6];
uniform vec4 uLightC[6];
const float R = 6.371e6;
vec3 rayDir(vec2 uv) { return normalize(uLook + uCamR * (uv.x * 2.0 - 1.0) * uTan.x + uCamU * (uv.y * 2.0 - 1.0) * uTan.y); }
// value noise and its slope
vec3 vnoised(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0), du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
    float a = hash(i), b = hash(i + vec2(1, 0)), c = hash(i + vec2(0, 1)), d = hash(i + vec2(1, 1));
    return vec3(a + (b - a) * u.x + (c - a) * u.y + (a - b - c + d) * u.x * u.y,
                du * vec2(b - a + (a - b - c + d) * u.y, c - a + (a - b - c + d) * u.x));
}
// The relief at p: rounded cushions with folds between, from the scales of the view (uCamD: they come in and out as it
// pulls back, so the ground is as rich from a millimeter as from a mountain, and shrink with the distance as they
// should). Its slope, how high in the cushions (0 a fold .. 1 a top), and the wide forms alone (hollows below 0.5).
vec2 relief(vec2 p, float foot, out float top, out float wide) {
    const float LAC = 2.3;
    float l = log(uCamD * uPix * 5.0) / log(LAC);
    float i0 = floor(l), fr = l - i0;
    vec2 sl = vec2(0.0);
    float t = 0.02, tw = 0.04, wd = 0.02, ww = 0.04;
    for (int j = 0; j < 7; j++) {
        float fj = float(j), k = i0 + fj;
        float w = (j == 0 ? 1.0 - fr : j == 6 ? fr : 1.0);
        float sc = pow(LAC, k);
        w *= smoothstep(0.45, 0.13, foot / sc);
        if (w <= 0.0) continue;
        // (each scale's lattice turned its own way: no direction shows)
        float an = k * 1.9, ca = cos(an), sa = sin(an);
        vec3 n = vnoised(vec2(ca * p.x + sa * p.y, -sa * p.x + ca * p.y) / sc + vec2(k * 7.31, k * -3.17));
        n.yz = vec2(ca * n.y - sa * n.z, sa * n.y + ca * n.z);
        float x = n.x * 2.0 - 1.0;
        float pos = fj - fr;
        if (j < 4) {
            // (round tops, soft folds between)
            float a = w * mix(0.5, 0.2, clamp(pos / 3.0, 0.0, 1.0));
            sl += sign(x) * smoothstep(0.0, 0.45, abs(x)) * 1.7 * n.yz * a;
            t += smoothstep(-0.05, 0.6, abs(x)) * a;
            tw += a;
        }
        if (j > 2) { wd += n.x * w; ww += w; }
    }
    top = t / tw;
    wide = wd / ww;
    return sl;
}
// The pile of the moss: a fine grain of little stars at the view's own scales (each comes in and out with the zoom), only
// where a pixel resolves it. -1..1.
float pile(vec2 p, float foot) {
    const float LAC = 2.0;
    float l = log(uCamD * uPix * 1.3) / log(LAC), i0 = floor(l), fr = l - i0, v = 0.0;
    for (int j = 0; j < 4; j++) {
        float k = i0 + float(j), sc = pow(LAC, k), w = (j == 0 ? 1.0 - fr : j == 3 ? fr : 1.0) * smoothstep(0.7, 0.25, foot / sc);
        if (w <= 0.0) continue;
        float an = k * 2.4, ca = cos(an), sa = sin(an);
        float n = vnoise(vec2(ca * p.x + sa * p.y, -sa * p.x + ca * p.y) / sc + k * 3.7) * 2.0 - 1.0;
        v += (1.0 - 2.0 * abs(n)) * w * 0.55;
    }
    return clamp(v, -1.0, 1.0);
}
// Mounds of moss (tree crowns, then hills, as the view pulls back): round heads side by side, each hiding the foot of
// the next. h: the height (0..1), its slope, the mound's own number.
vec4 moundsAt(vec2 p) {
    vec2 q = p - 0.5, i = floor(q), f = q - i;
    vec4 r = vec4(0.0);
    for (int k = 0; k < 4; k++) {
        vec2 o = vec2(k & 1, k >> 1), id = i + o;
        vec2 h2 = starHash2(id + 200.0);
        vec2 d = f - o - (h2 - 0.5) * 0.55;
        float vr = fract(h2.x * 7.7 + h2.y * 3.1), rr = 0.26 + 0.48 * vr * vr, h = 1.0 - dot(d, d) / (rr * rr);
        h *= 0.3 + 0.95 * rr;
        if (h > r.x) r = vec4(h, -2.0 * d / (rr * rr), fract(h2.x * 13.0 + h2.y * 5.0));
    }
    return r;
}
// Seen along the ray (flat: its way over the ground a meter down): where it meets the mounds. Moves p there.
vec4 mounds(inout vec2 p, vec2 flat_, float foot, out float on) {
    const float LAC = 2.6;
    float l = log(uCamD * 0.05) / log(LAC), i0 = floor(l), fr = smoothstep(0.25, 0.75, l - i0);
    vec4 best = vec4(0.0);
    vec2 p0 = p;
    on = 0.0;
    for (int j = 0; j < 2; j++) {
        float w = j == 0 ? 1.0 - fr : fr, sc = pow(LAC, i0 + float(j));
        w *= smoothstep(0.3, 0.08, foot / sc);
        if (w <= 0.01) continue;
        // (some places are bare)
        float H = 0.42 * w;
        // (its outline ragged with the moss's tufts)
        vec2 q = p0 / sc;
        q += (vec2(vnoise(q * 7.0), vnoise(q * 7.0 + 9.0)) - 0.5) * 0.3 + (vec2(vnoise(q * 19.0), vnoise(q * 19.0 + 5.0)) - 0.5) * 0.13;
        q += (i0 + float(j)) * 17.3;
        vec2 v = flat_ * H;
        vec4 m = vec4(0.0);
        float z = 1.0, dz = 1.0 / 6.0, prev = 0.0;
        for (int i = 0; i < 6; i++) {
            m = moundsAt(q - v * z);
            if (m.x > z) { z += dz * clamp((m.x - z) / max(m.x - z + prev, 1e-4), 0.0, 1.0); break; }
            prev = z - m.x;
            z -= dz;
        }
        z = clamp(z, 0.0, 1.0);
        m = moundsAt(q - v * z);
        if (m.x * w > best.x * on || on <= 0.0) { best = m; on = w; p = p0 - flat_ * H * z * sc; }
    }
    return best;
}
float riverAt(vec2 q) {
    vec2 w = vec2(fbm(q / 9000.0 + 3.0), fbm(q / 9000.0 + 8.0)) - 0.5;
    return abs(vnoise(q / 6000.0 + w * 1.6 + 2.0) - 0.5);
}
// fallen leaves and pine needles, for the scale of the first centimeters
vec3 litterAt(vec2 p, float foot, vec3 floorC) {
    for (int L = 0; L < 2; L++) {
        float s = L == 0 ? 0.035 : 0.013;
        vec2 cell = floor(p / s);
        float on = step(hash(cell + 7.1 + float(L)), 0.2);
        if (on < 0.5) continue;
        vec2 o = (cell + 0.5 + (hash2(cell + float(L) * 5.0) - 0.5) * 0.4) * s;
        float a = hash(cell + 2.3) * 6.2832;
        vec2 q = p - o;
        q = vec2(cos(a) * q.x + sin(a) * q.y, -sin(a) * q.x + cos(a) * q.y) / s;
        q.y += q.x * q.x * 0.35;                                       // a little curled
        float taper = 1.0 - 0.9 * q.x;
        float lr = length(q * vec2(2.5, 5.6 / max(taper, 0.3)));
        float aa = foot / s * 5.0;
        float leaf = smoothstep(1.0 + aa, 1.0 - aa, lr);
        float side = abs(fract(q.x * 9.0 - abs(q.y) * 11.0) - 0.5);
        float vein = max(smoothstep(0.018, 0.0, abs(q.y)), smoothstep(0.08, 0.0, side) * 0.45) * leaf;
        vec3 lc = uLitter * (0.35 + 0.5 * hash(cell + 3.3)) * (0.75 + 0.5 * smoothstep(-0.12, 0.12, q.y)) * (1.0 - 0.4 * smoothstep(0.6, 1.0, lr));
        float sh = smoothstep(1.5, 0.9, length((q + vec2(0.02, 0.05)) * vec2(2.5, 5.6)));
        float kL = smoothstep(s * 0.4, s * 0.08, foot);
        floorC *= 1.0 - 0.5 * sh * kL;
        floorC = mix(floorC, lc * (1.0 + 0.5 * vein), leaf * kL);
    }
    {
        float s = 0.05;
        vec2 cell = floor(p / s);
        vec2 o = (cell + 0.5 + (hash2(cell + 11.0) - 0.5) * 0.7) * s;
        float a = hash(cell + 5.9) * 6.2832;
        vec2 q = p - o;
        q = vec2(cos(a) * q.x + sin(a) * q.y, -sin(a) * q.x + cos(a) * q.y);
        q.y += q.x * q.x * 6.0;
        float w = 0.0005, dq = length(vec2(max(abs(q.x) - s * 0.42, 0.0), q.y)), aa = max(foot, 1e-5);
        float nd = smoothstep(w + aa, w - aa, dq) * step(hash(cell + 9.4), 0.4) * smoothstep(w * 4.0, w * 0.8, foot);
        floorC = mix(floorC, uLitter * 0.6 * (0.8 + 0.6 * smoothstep(w, 0.0, abs(q.y + w * 0.3))), nd);
    }
    return floorC;
}
void skyAt(vec3 d, vec2 sc, out vec4 fragC, out float fragD) {
    vec3 oc = vec3(uEye.x, uEye.y + R, uEye.z);
    float c0 = dot(uEye.xz, uEye.xz) + uEye.y * (uEye.y + 2.0 * R);
    float alt = c0 / (sqrt(c0 + R * R) + R);
    vec3 up = normalize(oc);
    float b = dot(d, oc);
    float disc = b * b - c0;
    vec3 col;
    float stars = 0.0;
    float depth = 1.0;
    // the light around the moon, in the air
    float md = length(sc - uMoonS.xy);
    float haze = exp(-max(md - uMoonS.z, 0.0) / (uMoonS.z * 2.2)) * 0.5 + 0.35 * exp(-md * 1.3);
    float inAir = 1.0 - smoothstep(1.0e4, 2.0e5, alt);
    if (disc > 0.0 && b < 0.0) {
        // ---- the planet
        float t = c0 / (-b + sqrt(disc));
        vec3 p = uEye + d * t;
        vec3 n = normalize(oc + d * t);
        if (length(p) < 1.0e4) n = normalize(vec3(p.x / R, 1.0, p.z / R));
        float foot = t * uPix;
        float dist = length(p) < 1.0e5 ? length(p.xz) : R * atan(length(n.xz), n.y);
        float ndv = max(-dot(n, d), 0.0);
        float ff = foot * pow(1.0 / max(ndv, 0.04), 0.55);
        float space = smoothstep(2.0e4, 1.5e6, alt);
        // the land: continents, the spore always on one
        float water = 0.0, shore = 0.0, cont = 0.6;
        if (foot > 60.0) {
            cont = fbm3(n * 2.6 + 11.0) + 0.5 * smoothstep(0.995, 0.99995, n.y);
            cont += (vnoise3(n * 60.0) - 0.5) * 0.03 + (vnoise3(n * 170.0) - 0.5) * 0.015;
            float cw = max(foot / 1.2e6, 0.0025);
            water = (1.0 - smoothstep(0.47 - cw, 0.47 + cw, cont)) * smoothstep(60.0, 200.0, foot);
            shore = exp(-abs(cont - 0.47) / 0.02);
        }
        float top, wide, onM = 0.0;
        vec4 md4 = vec4(0.0);
        vec2 gp = p.xz;
        if (water < 0.99 && space < 0.99) md4 = mounds(gp, d.xz / max(ndv, 0.3), foot, onM);
        onM *= (1.0 - water) * (1.0 - space);
        vec2 sl = relief(gp, ff, top, wide);
        // the mounds stand in patches, open ground between
        onM *= smoothstep(0.45, 0.58, wide);
        float head = smoothstep(0.0, 0.55, md4.x);
        sl = sl * mix(1.0, 0.7, onM) + md4.yz * 0.27 * onM * step(0.001, md4.x);
        top *= mix(1.0, 0.45 + 0.6 * head, onM);
        sl *= 1.0 - 0.5 * space;
        vec3 nb = normalize(n - vec3(sl.x, 0.0, sl.y) * (1.0 - water));
        // moss and soil, the canopy, the far land
        float kFloor = 1.0 - smoothstep(0.02, 0.6, foot), kFar = smoothstep(300.0, 6000.0, foot);
        float tone = smoothstep(0.36, 0.6, wide);
        vec3 lo = mix(uSoil, uMoss, tone), hi = mix(uMoss, uMossLit, tone);
        vec3 lo2 = mix(uForest * 0.8, uForest, tone), hi2 = mix(uForest * 1.5, uField * 1.3, tone);
        vec3 lo3 = mix(uForest, uLand, tone), hi3 = uLand * 1.25;
        vec3 alb = mix(mix(lo2, hi2, top), mix(lo, hi, top), kFloor);
        alb = mix(alb, mix(lo3, hi3, top), kFar) * mix(0.5, 1.0, top);
        // each mound its own green, a fine pile on them
        alb *= mix(1.0, 0.7 + 0.65 * md4.w, onM);
        float pl = pile(gp, ff) * (1.0 - space);
        alb *= 1.0 + 0.55 * pl;
        sl *= 1.0 + 0.5 * pl;
        if (foot < 0.004) alb = litterAt(gp, foot, alb);
        // a river winding through the valley
        float wet = 0.0;
        if (foot > 0.3 && foot < 110.0) {
            float raa = max(foot / 6000.0, 0.002);
            wet = smoothstep(0.014 + raa, 0.014 - raa, riverAt(p.xz)) * smoothstep(110.0, 25.0, foot) * smoothstep(120.0, 400.0, dist);
        }
        float wtr = max(water, wet);
        vec3 sea = mix(uOcean, uOcean * vec3(0.5, 0.7, 0.95), smoothstep(0.47, 0.3, cont));
        sea = mix(sea, uOcean * 1.7 + uSkyLow * 0.12, shore * 0.6);
        alb = mix(alb, sea, wtr);
        // the moon: low behind, it grazes the cushions; a velvet sheen where they turn away
        float ndm = dot(nb, uMoonDir);
        float lit = smoothstep(-0.1, 0.9, ndm);
        vec3 light = uAmbC * (0.55 + 0.45 * nb.y) + uMoonC * lit * 0.85;
        light += (uMoonC * 0.6 + 0.05) * space;
        float day = smoothstep(-0.06, 0.12, dot(n, uSunDir));
        light = mix(light, vec3(1.25, 1.18, 1.05), day * step(1.0e5, alt));
)"
R"(        col = alb * light;
        float sheen = pow(clamp(1.0 + dot(nb, d), 0.0, 1.0), 4.0) * (1.0 - wtr) * (1.0 - space);
        col += uMossLit * uMoonC * sheen * top * 0.35;
        // under the moon a path of dew on the moss, of light on the water
        vec3 mdir = normalize(uLook + uCamR * uMoonS.x + uCamU * uMoonS.y);
        vec3 rf = reflect(d, normalize(n - vec3(sl.x, 0.0, sl.y) * mix(0.22, 0.05, wtr)));
        float path = max(dot(rf, mdir), 0.0);
        col += (uMossLit * 0.5 + 0.06) * uMoonC * pow(path, 7.0) * top * 0.6 * (1.0 - wtr) * (1.0 - space);
        col += uMoonC * wtr * (pow(path, 40.0) * 0.9 + pow(max(1.0 - ndv, 0.0), 4.0) * 0.18 * inAir);
        col += wtr * vec3(1.0, 0.9, 0.75) * pow(max(dot(reflect(d, n), uSunDir), 0.0), 40.0) * 0.6 * day * space;
        // the network's light on the ground: it glows on the cushions' tops, their creases dark; the drop's waves
        // running over them, the slopes facing the spore catching each
        float lr = log(max(dist, 1e-6));
        float pr = dist / max(uReach, 1e-6);
        float pool = exp(-sq(pr / 0.8)) * uPoolK * (0.35 + 0.65 * smoothstep(0.3, 0.7, wide));
        vec2 toS = dist > 0.0 ? -p.xz / max(length(p.xz), 1e-9) : vec2(0.0);
        float face = clamp(0.45 - dot(sl, toS) * 0.9, 0.0, 1.4);
        float wave = waveCrest(lr) * smoothstep(3.2, 0.6, pr);
        vec4 poolC = tintAt(lr, 0.5 + 0.5 * sin(lr * 2.3 + 1.6 * toS.x));
        // (a light far from the moss's own color still shows on it)
        vec3 albT = mix(alb, vec3(dot(alb, vec3(0.3, 0.45, 0.25))) * 1.7, poolC.a);
        float poolL = (pool * mix(0.4, 1.0, top) + wave * face * 0.42) * (1.0 - day);
        // (and the moss under it takes its hue, at the same brightness, its folds too: no blue left to muddy a gold)
        vec3 hue = poolC.rgb / max(dot(poolC.rgb, vec3(0.2126, 0.7152, 0.0722)), 1e-3);
        col = mix(col, dot(col, vec3(0.2126, 0.7152, 0.0722)) * hue, poolC.a * smoothstep(0.0, 0.2, (pool + wave * 0.42) * (1.0 - day)) * 0.82);
        col += (albT * 3.2 + 0.012) * poolC.rgb * poolL;
        for (int i = 0; i < 6; i++) {
            if (uLightP[i].w <= 0.0) continue;
            vec3 L = uLightP[i].xyz - p;
            float dl = length(L), rr = uLightP[i].w;
            float lam = max(dot(nb, L / dl), 0.0) * 0.85 + 0.15;
            col += (alb * 3.0 + 0.01) * uLightC[i].rgb * lam / (1.0 + sq(dl / rr)) * smoothstep(rr * 9.0, rr * 3.0, dl);
        }
        // lights of the village, of the cities from high up
        float vd = length(p - uVillage.xyz), cityK = 0.0;
        if (foot > 2.0 && foot < 300.0 && vd < uVillage.w * 1.3) {
            vec2 hc = floor(p.xz / 16.0);
            vec2 ho = (hc + 0.5 + (hash2(hc) - 0.5) * 0.6) * 16.0;
            float on = step(hash(hc + 4.0), 0.3) * smoothstep(uVillage.w * 1.3, uVillage.w * 0.4, vd);
            cityK += on * smoothstep(max(foot * 0.8, 1.5), 0.0, length(p.xz - ho)) * 1.2;
        }
        if (foot > 1200.0) {
            float town = smoothstep(0.62, 0.86, vnoise3(n * 90.0)) * (0.35 + 0.65 * exp(-abs(cont - 0.5) / 0.05));
            float dots = smoothstep(0.62, 0.95, vnoise3(n * 2600.0)) + 0.05 * town;
            cityK += town * dots * smoothstep(3000.0, 9000.0, foot) * 1.1;
        }
        col += uCity * cityK * (1.0 - day) * (1.0 - water);
        // the air between: mist in the hollows, thicker far away; it takes the moon's light under it
        float od = 1.0e-5 * t * airDensity(alt, 0.0);
        vec3 hc = mix(mix(uMistC, uSkyLow, 0.5), uSkyLow * 1.6 + vec3(0.1, 0.14, 0.2), day * space);
        vec3 mist = uMistC + (uSkyLow * 0.5 + uMoonC * 0.05) * (haze * 0.9 + 0.12) * inAir;
        col = mix(hc * mix(1.0, 0.4, space * (1.0 - day)), col, exp(-od));
        float fogL = exp(-uMistK * t);
        float hollow = smoothstep(0.62, 0.3, wide) * (1.0 - space) * (1.0 - wtr * 0.5);
        col = mix(col, mist * 1.1, hollow * smoothstep(0.98, 0.75, fogL) * 0.55);
        col = mix(mist, col, fogL);
        // the limb: a thin shell of lit air from space
        col += (uSkyLow * 1.3 + uDusk * 0.3) * pow(max(1.0 - ndv, 0.0), 5.0) * space * 0.8;
        vec4 clip = uVP * vec4(p - uEye, 1.0);
        depth = clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
    } else {
)"
R"(        // ---- the sky: the night's air along the ray (its lowest point), space beyond
        float hc = b < 0.0 ? -disc / (sqrt(R * R - disc) + R) : alt;
        float air = exp(-hc / 18000.0);
        float dip = atan(sqrt(alt * (2.0 * R + alt)), R);
        float el = asin(clamp(dot(d, up), -1.0, 1.0)) + dip;
        float zk = smoothstep(0.0, 0.75, el);
        vec3 zen = mix(uSkyTop, uSkyTop * vec3(0.3, 0.35, 0.6), smoothstep(2000.0, 30000.0, alt));
        vec3 sky = mix(uSkyLow, zen, pow(zk, 0.55));
        sky += uDusk * (0.35 * exp(-max(el, 0.0) * 11.0)) * (1.0 - smoothstep(5000.0, 40000.0, alt));
        // long thin clouds, silver around the moon
        float high = (1.0 - smoothstep(400.0, 2500.0, alt)) * smoothstep(0.02, 0.12, el);
        float cl = 0.0;
        if (high > 0.0) {
            float az = atan(d.x, -d.z);
            vec2 q = vec2(az * 2.6 + uDrift, el * 13.0 + 0.6 * vnoise(vec2(az * 3.0 + uDrift, 4.0)));
            cl = smoothstep(0.5, 0.85, fbm(q) + 0.12 * vnoise(q * 7.0) - 0.06) * high;
        }
        sky *= 1.0 - 0.25 * cl;
        sky += (uMoonC * 0.55 + uSkyLow * 0.6) * cl * (0.06 + 0.8 * haze);
        sky += (uSkyLow * 0.55 + uMoonC * 0.1) * haze * inAir;
        float a = clamp(pow(air, 0.55) * 1.15, 0.0, 1.0);
        // space: a river of faint light across it
        vec3 sp = uSpaceC;
        float band = exp(-sq((dot(d, normalize(vec3(0.5, 0.75, 0.25))) + 0.05) / 0.2));
        float nb = fbm3(d * 3.2 + 4.0);
        sp += (uNebulaC * 0.5 + uNetC * 0.05) * band * smoothstep(0.3, 0.8, nb) * 0.3 + uNebulaC * smoothstep(0.5, 0.85, nb) * 0.05;
        col = mix(sp, sky, a);
        vec3 tn = normalize(oc - d * b);
        float lday = smoothstep(-0.25, 0.25, dot(tn, uSunDir));
        float lh = smoothstep(3000.0, 80000.0, alt) * step(0.0, -b);
        col += mix(uSkyLow * 2.0 + uDusk * 0.7, vec3(0.45, 0.7, 1.0) * 1.6, lday) * (exp(-hc / 6000.0) + 0.25 * exp(-hc / 60000.0)) * lh * (0.7 + 1.1 * lday);
        stars += (uStars * 0.5 + (1.0 - a)) * (1.0 - a * 0.8) * (1.0 - 0.6 * uMacro) * (1.0 - cl) * mix(1.0, 1.0 - haze, inAir);
        // the forest's edge along the horizon: three plans, each paler in the mist
        if (uHills > 0.0) {
            float az = atan(d.x, -d.z);
            float aa = mix(uPix * 1.2, 0.02, uMacro);
            vec3 mist = uMistC + (uSkyLow * 0.5 + uMoonC * 0.05) * (haze * 0.9 + 0.12);
            for (int i = 0; i < 3; i++) {
                float fi = float(i), fq = 1.0 + fi * 0.8;
                float h = (0.05 - 0.014 * fi) * (0.55 + 0.9 * fbm(vec2(az * 2.4 * fq + fi * 9.0, 1.0)));
                float tr = vnoise(vec2(az * 60.0 * fq, 3.0 + fi)), tw = abs(fract(az * 34.0 * fq + tr * 1.5) - 0.5) * 2.0;
                h += (0.019 - 0.004 * fi) * tr * (1.0 - tw * 0.8) + 0.004 * vnoise(vec2(az * 520.0 * fq, 5.0));
                float m = smoothstep(h + aa, h - aa, el) * uHills;
                vec3 pc = mix(mist * 1.0, uMistC * 0.4, 0.28 + 0.3 * fi);
                pc = mix(mist * 1.05, pc, smoothstep(-0.01, h, el));
                col = mix(col, pc, m * (1.0 - 0.35 * uMacro));
                stars *= 1.0 - m;
            }
        }
        float ang = acos(clamp(dot(d, uSunDir), -1.0, 1.0));
        col += vec3(1.0, 0.92, 0.8) * (exp(-ang / 0.03) * 0.4 + smoothstep(0.009, 0.007, ang) * 2.0) * smoothstep(2.0e4, 2.0e5, alt);
    }
    // the moon, round on the screen wherever it stands: its seas, a soft limb
    if (depth >= 1.0) {
        float behind = 1.0;
        if (uHills > 0.0) {
            float dip = atan(sqrt(alt * (2.0 * R + alt)), R);
            behind = mix(1.0, smoothstep(0.03, 0.06, asin(clamp(dot(d, up), -1.0, 1.0)) + dip), uHills);
        }
        vec2 q = (sc - uMoonS.xy) / uMoonS.z;
        float r2 = dot(q, q);
        col += uMoonC * 0.16 * exp(-max(md - uMoonS.z, 0.0) / (uMoonS.z * 0.8)) * (1.0 - inAir * 0.5) * behind;
        if (r2 < 1.1) {
            float aa = uPix / uMoonS.z * 1.5 + 0.02 + 0.1 * uMacro;
            vec3 mn = vec3(q, sqrt(max(1.0 - r2, 0.0)));
            float seas = smoothstep(0.42, 0.62, fbm3(mn * 1.7 + 5.3));
            float cr = vnoise3(mn * 9.0) * 0.6 + vnoise3(mn * 21.0) * 0.4;
            vec3 al = mix(vec3(1.0), vec3(0.6, 0.64, 0.74), seas * 0.75) * (0.85 + 0.3 * cr);
            float ml = smoothstep(-0.25, 0.75, dot(mn, normalize(vec3(0.55, 0.35, 0.7))));
            vec3 mc = al * uMoonC * (0.08 + 1.25 * ml) + uSkyTop * 0.3;
            float cov = smoothstep(1.0 + aa, 1.0 - aa, sqrt(r2)) * behind;
            col = mix(col, mc, cov);
            stars *= 1.0 - cov;
        }
    }
    col = mix(col, uBridgeCol, uBridge);
    fragD = depth;
    fragC = vec4(col, clamp(stars, 0.0, 1.0) * (1.0 - uBridge) * (depth < 1.0 ? 0.0 : 1.0));
}
// The planet's limb antialiased: within half a pixel of its edge, the planet and the sky beside it, blended by the
// pixel's coverage.
void main() {
    vec3 d = rayDir(vUv);
    vec2 sc = (vUv * 2.0 - 1.0) * uTan;
    vec3 oc = vec3(uEye.x, uEye.y + R, uEye.z);
    float c0 = dot(uEye.xz, uEye.xz) + uEye.y * (uEye.y + 2.0 * R);
    float b = dot(d, oc);
    float disc = b * b - c0;
    float k = c0 > 0.0 && b < 0.0 ? disc / ((R + sqrt(max(R * R - disc, 0.0))) * sqrt(c0) * uPix) : -1.0;
#ifdef LATTICE
    // (a light machine: at the limb, twice, just inside, just outside; called in one place: written out three times, a
    // console's driver takes three times as long to compile it)
    int turns = abs(k) >= 0.5 ? 1 : 2;
    vec3 toC = normalize(-oc - d * dot(-oc, d));
    vec4 c[2];
    float z[2];
    for (int i = 0; i < turns; i++) {
        vec4 ci;
        float zi;
        skyAt(turns == 1 ? d : normalize(d + toC * ((i == 0 ? max(k, 0.1) : min(k, -0.1)) - k) * uPix), sc, ci, zi);
        c[i] = ci;
        z[i] = zi;
    }
    if (turns == 1) {
        frag = c[0];
        gl_FragDepth = z[0];
        return;
    }
    float cov = clamp(k + 0.5, 0.0, 1.0);
    frag = mix(c[1], c[0], cov);
    gl_FragDepth = cov > 0.5 ? z[0] : z[1];
#else
    if (abs(k) >= 0.5) {
        skyAt(d, sc, frag, gl_FragDepth);
        return;
    }
    vec3 toC = normalize(-oc - d * dot(-oc, d));
    vec4 ci, co;
    float di, dout;
    skyAt(normalize(d + toC * (max(k, 0.1) - k) * uPix), sc, ci, di);
    skyAt(normalize(d + toC * (min(k, -0.1) - k) * uPix), sc, co, dout);
    float cov = clamp(k + 0.5, 0.0, 1.0);
    frag = mix(co, ci, cov);
    gl_FragDepth = cov > 0.5 ? di : dout;
#endif
}
)";

// ---------------------------------------------------------------- the threads
// Supple ribbons (each a chain of short pieces), a crisp core in a faint breath of light. The cords thicken as the
// network goes on past them. Light runs along them: small lights all the time, the beat's pulses, the drop's waves, which lift
// the threads off the ground as they pass.
inline const char* THREAD_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 i0; // A (world), width
layout(location = 2) in vec4 i1; // B (world), kind
layout(location = 3) in vec4 i2; // birth g0, g1, q0, q1
layout(location = 4) in vec4 i3; // hash, class (1 a cord .. 0 a hair), ln(distance), its slope along the piece
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
uniform float uG, uPx, uNear;
centroid out vec2 vL;
centroid out float vQ;
centroid out float vLr; // ln(distance)
centroid out float vT;
flat out float vLight;
flat out vec4 vInfo; // hash, class, alpha, tip
vec3 lifted(vec3 w, float lr, float rho) {
    float s = 0.0;
    for (int i = 0; i < 4; i++) s += uWaves[i].y * exp(-sq((lr - uWaves[i].x + 0.08) / 0.2));
    return w + normalize(w + vec3(0.0, 6.371e6, 0.0)) * (s * rho * 0.075);
}
void main() {
    float kind = i1.w;
    float f = clamp((uG - i2.x) / max(i2.y - i2.x, 1e-4), 0.0, 1.0);
    if (f <= 0.0) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    float rho = exp(i3.z), lr1 = i3.z, lr0 = i3.z - i3.w;
    vec3 B0 = i0.xyz + (i1.xyz - i0.xyz) * f;
    float age = max(uG - i2.y, 0.0), cls = i3.y;
    float w = i0.w * exp(min(age, 3.2) * 0.62 * cls * cls);
    float along = aPos.x * 0.5 + 0.5;
    // the young ends taper
    float ageAt = max(uG - mix(i2.x, i2.y, along * f), 0.0);
    w *= mix(0.25, 1.0, smoothstep(0.0, 0.45, ageAt));
    float dist = length(i0.xyz - uEye);
    float px = uPx * dist;
    float wp = w / px;
    if (wp < 0.045) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    vec3 A = lifted(i0.xyz, lr0, rho) - uEye, B = lifted(B0, mix(lr0, lr1, f), rho) - uEye;
    vec3 M = (A + B) * 0.5;
    float alpha = min(wp / 0.7, 1.0);
    float hw = max(w, px * 0.7) * 3.0;
    vec3 pw;
    if (kind > 3.5) {
        pw = A + (uCamR * aPos.x + uCamU * aPos.y) * hw * 1.1;
        vL = aPos;
        vT = 1.0;
    } else {
        vec3 dir = B - A;
        float len = length(dir);
        dir = len > 1e-12 ? dir / len : uCamR;
        vec3 side = cross(dir, M);
        float sl = length(side);
        side = sl > 1e-12 ? side / sl : uCamU;
        pw = A + (B - A) * along + side * aPos.y * hw;
        vL = aPos;
        vT = along;
    }
    vQ = mix(i2.z, mix(i2.z, i2.w, f), vT);
    vLr = mix(lr0, mix(lr0, lr1, f), vT);
    float tip = 1.0 - smoothstep(0.0, 0.3, age);
    alpha *= smoothstep(0.2 * uNear, 0.5 * uNear, dist);
    // seen edge on across the globe's limb they would pile up into a line
    vec3 upn = normalize(i0.xyz + vec3(0.0, 6.371e6, 0.0));
    alpha *= mix(1.0, smoothstep(0.0, 0.35, abs(dot(upn, M / max(dist, 1e-12)))), smoothstep(1.0e5, 3.0e6, uAlt));
    // the old threads by the spore quieter: no hot spot at the heart
    alpha *= mix(1.0, 0.4, smoothstep(1.6, 3.4, uG - lr1));
    vInfo = vec4(i3.x, cls, alpha, tip);
    vLight = exp(-uMistK * dist);
    gl_Position = uVP * vec4(pw * 0.995, 1.0);
}
)";
inline const char* THREAD_FS = R"(#version 330 core
centroid in vec2 vL;
centroid in float vQ;
centroid in float vLr;
centroid in float vT;
flat in float vLight;
flat in vec4 vInfo;
out vec4 frag;
uniform vec3 uTipC, uPulseC;
uniform float uBright, uOver, uFlow, uFlowDir, uFlowK;
uniform vec4 uPulse[6];   // q, amp, width, fraction of the threads
float comet(float x, float w) { return x > 0.0 ? exp(-sq(x / (w * 0.22))) : exp(x / w); }
void main() {
    float s = abs(vL.y);
    if (vT > 0.999 && vL.x < 0.999) s = length(vL);
    s = min(s, 1.0); // (nothing extrapolated past the edges)
    float core = exp(-sq(s * 3.0) * 1.1), halo = 0.09 * sq(1.0 - s);
    float cls = vInfo.y;
    // small lights running in the threads, head first
    float x = fract(vQ * 0.8 - uFlow + vInfo.x * 13.0);
    float run = pow(uFlowDir > 0.0 ? x : 1.0 - x, 16.0) * abs(uFlowDir) * uFlowK * step(fract(vInfo.x * 5.7), 0.75);
    float p = 0.0;
    for (int i = 0; i < 6; i++) {
        if (uPulse[i].y <= 0.0) continue;
        float on = step(fract(vInfo.x * 7.31 + float(i) * 0.37), uPulse[i].w);
        p += uPulse[i].y * comet(vQ - uPulse[i].x + (vInfo.x - 0.5) * 0.25, uPulse[i].z) * on;
    }
    float wave = waveCrest(vLr);
    float lum = mix(0.24, 1.0, cls * cls) * (0.7 + 0.6 * fract(vInfo.x * 13.7));
    float l = run * 0.9 + p + wave * 1.35;
    // its color, winding from one hue of the pair to the other along the way
    vec4 tn = tintAt(vLr, 0.5 + 0.5 * sin(vQ * 2.3 + vInfo.x * 3.0));
    vec3 tipC = mix(uTipC, mix(tn.rgb, vec3(1.0), 0.45), tn.a), pulseC = mix(mix(uTipC, uPulseC, 0.35), mix(tn.rgb, vec3(1.0), 0.6), tn.a);
    vec3 c = mix(tn.rgb, tipC, clamp(0.08 * cls + 0.3 * core * cls + 0.3 * vInfo.w, 0.0, 1.0));
    c = mix(c, pulseC, clamp(l * 0.5 * core, 0.0, 0.7));
    float v = (1.0 + 0.2 * tn.a) * (core + halo) * vInfo.z * (lum * (1.0 + 0.5 * vInfo.w) + (0.25 + 0.75 * cls) * l * 1.5) * uBright;
    v = clamp(v, 0.0, 4.0) * (1.0 - 0.85 * uOver);
    frag = vec4(c * v * vLight * (1.0 - uBridge), 0.0);
}
)";

// ---------------------------------------------------------------- the mushrooms
// The same lathe, finer: slender stems with a bend, caps whose rim waves a little; flesh that lets the light through
// (deep at the crown, bright where it thins toward the rim and over the gills), a wet touch of the moon.
inline const char* SHROOM_VS = R"(#version 330 core
layout(location = 0) in vec2 aUV;
layout(location = 1) in vec4 m0; // foot (world), height (m)
layout(location = 2) in vec4 m1; // up, cap radius (in heights)
layout(location = 3) in vec4 m2; // cap color, type
layout(location = 4) in vec4 m3; // open, glow, wilt, seed
layout(location = 5) in vec4 m4; // lean direction, climb (the drop's light up the stem)
uniform mat4 uVP;
centroid out vec3 vW;
centroid out vec3 vN;
centroid out vec2 vUV;
centroid out float vRegion;   // 0..1 the stem, 1..2 the gills, 2..3 the cap
flat out vec4 vCap;
flat out vec4 vInst; // open, glow, wilt, seed
flat out float vClimb;
vec2 profile(float v, float type, float open, float capR) {
    float rs = type < 0.5 ? 0.026 : type < 1.5 ? 0.031 : 0.02;
    float cr = mix(rs * 1.9, capR, open);
    float stemTop = type < 0.5 ? mix(0.55, 0.9, open) : type < 1.5 ? mix(0.5, 0.78, open) : mix(0.6, 0.82, open);
    float capH = (type < 0.5 ? mix(1.3, 0.42, open) : type < 1.5 ? mix(1.2, 0.8, open) : mix(1.8, 1.5, open)) * cr;
    float rimDrop = (type < 0.5 ? 0.3 : type < 1.5 ? 0.42 : 0.62) * capH;
    float yRim = stemTop - rimDrop;
    if (v < 0.36) {
        float t = v / 0.36;
        return vec2(rs * (0.85 + 0.9 * exp(-t * 7.0) + 0.35 * smoothstep(0.85, 1.0, t)), t * stemTop);
    } else if (v < 0.52) {
        // the gills, arched under the cap
        float t = (v - 0.36) / 0.16;
        return vec2(mix(rs * 1.1, cr, t), mix(stemTop, yRim, t * t * (0.6 + 0.4 * t)) + 0.1 * capH * sin(t * 3.1416));
    }
    float t = (v - 0.52) / 0.48;
    float a = t * 1.5708;
    if (type < 0.5) {
        // a parasol: a wide soft dome, a small umbo
        return vec2(cr * pow(max(cos(a), 0.0), 0.85), yRim + capH * (pow(max(sin(a), 0.0), 0.8) + 0.2 * smoothstep(0.8, 1.0, t)));
    } else if (type < 1.5) {
        return vec2(cr * cos(a) * (1.0 + 0.1 * sin(a * 2.0)), yRim + capH * sin(a));
    }
    // a bell, its skirt flaring out
    float r = cr * (pow(max(cos(a), 0.0), 0.75) * 0.72 + 0.28 * sq(1.0 - t) * (1.0 - t));
    return vec2(r, yRim + capH * mix(sin(a), t, 0.25));
}
void main() {
    float type = m2.w, open = m3.x, wilt = m3.z, seed = m3.w;
    float h = m0.w;
    vec3 up = m1.xyz;
    vec3 bx = normalize(cross(up, abs(up.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    vec3 bz = cross(bx, up);
    float v = aUV.y, u = aUV.x;
    float phi = u * 6.2831853;
    vec2 P = profile(v, type, open, m1.w);
    vec2 tg = profile(min(v + 0.004, 1.0), type, open, m1.w) - profile(max(v - 0.004, 0.0), type, open, m1.w);
    vec2 n2 = normalize(vec2(tg.y, -tg.x) + 1e-6);
    if (v >= 0.999) n2 = vec2(0.0, 1.0);
    float wv = v > 0.36 ? smoothstep(0.55, 1.0, P.x / max(m1.w, 1e-3)) * open : 0.0;
    P.x *= 1.0 + 0.035 * sin(phi * 3.0 + seed * 40.0) * wv + 0.02 * sin(phi * 7.0 + seed * 90.0) * wv;
    P.y += m1.w * 0.05 * sin(phi * 4.0 + seed * 60.0) * wv;
    P.y *= 1.0 - 0.5 * wilt;
    vec3 radial = bx * cos(phi) + bz * sin(phi);
    // the stem bends one way then straightens under the cap, which tips with it
    float y = P.y;
    vec3 lean = m4.xyz * (1.4 * y * (1.0 - 0.45 * y) - 0.35 * y * (1.0 - y)) * (1.0 + 1.6 * wilt);
    vec3 tip = m4.xyz * (0.6 + 1.6 * wilt) * step(0.36, v);
    vec3 off = radial * P.x + up * P.y;
    off -= up * dot(tip, radial) * P.x;
    vec3 p = m0.xyz + (off + lean) * h;
    vW = p;
    vN = normalize(radial * n2.x + up * n2.y + tip * n2.y);
    vUV = vec2(u, v);
    vRegion = v < 0.36 ? v / 0.36 : v < 0.52 ? 1.0 + (v - 0.36) / 0.16 : 2.0 + (v - 0.52) / 0.48;
    vCap = m2;
    vInst = m3;
    vClimb = m4.w;
    gl_Position = uVP * vec4(p - uEye, 1.0);
}
)";
inline const char* SHROOM_FS = R"(#version 330 core
centroid in vec3 vW;
centroid in vec3 vN;
centroid in vec2 vUV;
centroid in float vRegion;
flat in vec4 vCap;
flat in vec4 vInst;
flat in float vClimb;
out vec4 frag;
uniform vec3 uStemC;
uniform float uCapGlow;
void main() {
    vec3 n = normalize(vN);
    vec3 vd = normalize(uEye - vW);
    if (dot(n, vd) < 0.0) n = -n;
    float nv = clamp(abs(dot(n, vd)), 0.0, 1.0);
    float fres = pow(1.0 - nv, 2.5);
    float ndl = dot(n, uMoonDir);
    float glow = vInst.y * uCapGlow;
    float type = vCap.w, seed = vInst.w;
    vec3 capC = vCap.rgb;
    vec3 deep = capC * capC * 0.9 + capC * 0.1;                  // the flesh: a deeper, more saturated hue
    vec3 pale = mix(capC, vec3(1.0), 0.55);
    vec3 halfv = normalize(uMoonDir + vd);
    vec3 col;
    if (vRegion < 1.0) {
        float t = clamp(vRegion, 0.0, 1.0);
        float fib = 0.8 + 0.2 * vnoise(vec2(vUV.x * 44.0, t * 5.0 + seed * 9.0));
        // the cap's light coming down through it, the threads' at its foot
        col = mix(uStemC, capC, 0.35) * fib * (uAmbC * 0.5 + uMoonC * 0.22 * smoothstep(-0.3, 0.8, ndl));
        col += mix(deep, pale, 0.5) * glow * (0.07 + 0.75 * pow(t, 3.0)) * fib * (0.55 + 0.45 * nv);
        col += tintAt(lrOf(vW), 0.5).rgb * exp(-t * 7.0) * glow * 0.3;
        col += pale * exp(-sq((t - vClimb) / 0.16)) * 0.55 * step(-0.2, vClimb) * step(vClimb, 1.5);
        col *= 1.0 - 0.35 * smoothstep(0.9, 1.0, t);
    } else if (vRegion < 2.0) {
        // the gills: fine plates, the light between them brightest near the stem
        float t = clamp(vRegion - 1.0, 0.0, 1.0);
        float cnt = type < 1.5 ? 44.0 : 28.0;
        float w = fwidth(vUV.x * cnt);
        float g = mix(0.55, pow(max(0.5 + 0.5 * cos(vUV.x * 6.2832 * cnt), 0.0), 1.5), clamp(1.3 - w * 2.0, 0.0, 1.0));
        col = mix(capC, pale, 0.55 * (1.0 - t)) * glow * (0.5 + 0.85 * g) * mix(1.4, 0.8, t);
    } else {
        float t = clamp(vRegion - 2.0, 0.0, 1.0);                                 // 0 the rim .. 1 the crown
        float thin = exp(-t * 5.0);                              // the flesh thins toward the rim
        float cnt = type < 1.5 ? 44.0 : 28.0;
        float w = fwidth(vUV.x * cnt);
        float ray = mix(0.5, 0.5 + 0.5 * cos(vUV.x * 6.2832 * cnt + vnoise(vec2(vUV.x * 20.0, t * 3.0)) * 2.0), clamp(1.3 - w * 2.0, 0.0, 1.0));
        // looking through the flesh: more light where it faces us, a darker saturated edge, the lit rim
        float body = mix(0.14, 0.5, pow(nv, 1.2)) * mix(1.2, 0.42, smoothstep(0.1, 0.9, t));
        col = mix(deep, capC, 0.35 + 0.5 * nv) * glow * body;
        col += mix(capC, pale, 0.35) * glow * thin * (0.75 + 0.6 * ray);
        // a mottled skin
        float mot = vnoise(vec2(vUV.x * 26.0, t * 9.0) + seed * 31.0);
        col *= 0.8 + 0.35 * mot;
        if (type > 0.5 && type < 1.5) {
            // a few pale flecks of its veil
            vec2 sp = vec2(vUV.x * 11.0, t * 4.0) + vec2(0.0, seed * 11.0);
            vec2 ci = floor(sp);
            vec2 cf = fract(sp) - 0.5 - (hash2(ci) - 0.5) * 0.5;
            float sz = 0.1 + 0.14 * hash(ci + 6.0);
            float spot = smoothstep(sz, sz * 0.6, length(cf * vec2(1.0 - 0.6 * t, 1.0))) * step(hash(ci + 3.0), 0.55) * smoothstep(0.08, 0.2, t) * smoothstep(0.95, 0.8, t);
            col = mix(col, pale * glow * 0.8, spot * 0.7);
        }
        // the moon on its wet skin
        col += uMoonC * (pow(max(dot(n, halfv), 0.0), 60.0) * 0.45 + fres * smoothstep(-0.2, 0.6, ndl) * 0.3);
        col += mix(capC, pale, 0.4) * fres * glow * 0.2;
    }
    col *= 1.0 - 0.75 * vInst.z;
    frag = vec4(atmos(col, vW), 0.0); // (its alpha: where the stars show)
}
)";

// ---------------------------------------------------------------- puffs: moss, bushes, tree crowns, stones
// One billboard per puff, a sphere: a leafy edge of small lobes, its depth written as a sphere's so puffs cluster into
// round masses; the moon behind them on their tops, dark and soft inside, the network's light from below.
inline const char* PUFF_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 i0; // center, radius
layout(location = 2) in vec4 i1; // color, seed
layout(location = 3) in vec4 i2; // clump center, alpha
layout(location = 4) in vec4 i3; // kind (0 foliage, 1 moss, 2 pebble, 3 dew drop), glow from below, -, -
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
uniform float uPx;
out vec2 vLocal;
out vec3 vCtr;
out vec3 vClumpN;
flat out float vRad;
flat out vec4 vCol;
flat out vec4 vK;
void main() {
    vec3 c = i0.xyz;
    float r = i0.w;
    float dist = length(c - uEye);
    float s = max(r, uPx * dist * 0.6) * 1.15;
    vec3 w = c + (uCamR * aPos.x + uCamU * aPos.y) * s;
    vLocal = aPos * 1.15;
    vCtr = c;
    vRad = s / 1.15;
    vClumpN = normalize(c - i2.xyz + vec3(0.0, 1e-9, 0.0));
    vCol = i1;
    vK = vec4(i3.x, i3.y, i2.w, 0.0);
    gl_Position = uVP * vec4(w - uEye, 1.0);
}
)";
inline const char* PUFF_FS = R"(#version 330 core
in vec2 vLocal;
in vec3 vCtr;
in vec3 vClumpN;
flat in float vRad;
flat in vec4 vCol;
flat in vec4 vK;
out vec4 frag;
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
void main() {
    vec3 rimC = tintAt(lrOf(vCtr), 0.5).rgb * 0.6;
    vec2 l = vLocal;
    float rr = length(l), seed = vCol.w, kind = vK.x;
    float th = atan(l.y, l.x);
    bool leafy = kind < 1.5;
    float fq = kind > 0.5 ? 7.0 : 3.6;
    // leaves: small lobes over the ball, some of them past its edge
    float aa = max(fwidth(rr), 1e-4);
    float lod = clamp(1.4 - aa * fq * 1.3, 0.0, 1.0);
    vec2 lp = l * fq + seed * 31.0;
    float lf = 0.5, lf2 = 0.5;
    if (leafy && lod > 0.0) { lf = vnoise(lp); lf2 = vnoise(lp * 2.3 + 7.0); }
    float leaf = mix(0.5, lf * 0.65 + lf2 * 0.35, lod);
    float edge = leafy ? 0.8 + 0.75 * (leaf - 0.45) : 1.0;
    float cover = clamp(0.5 - (rr - edge) / aa, 0.0, 1.0) * vK.z;
    if (cover <= 0.01) discard;
    float rn = min(rr / edge, 1.0);
    float z = sqrt(max(1.0 - rn * rn, 0.0));
    vec3 fwd = normalize(uEye - vCtr);
    vec3 nS = normalize(uCamR * l.x / edge + uCamU * l.y / edge + fwd * z);
    vec4 clip = uVP * vec4(vCtr + nS * vRad - uEye, 1.0);
    gl_FragDepth = clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
    vec3 n = normalize(nS + vClumpN * (leafy ? 2.2 : 0.2) + (uCamR * (lf - 0.5) + uCamU * (lf2 - 0.5)) * 1.1 * lod);
    float ndl = dot(n, uMoonDir);
    vec3 alb = vCol.rgb * (0.55 + 0.9 * leaf);
    vec3 col = alb * uAmbC * (0.45 + 0.5 * smoothstep(-0.6, 0.9, n.y));
    col += alb * uMoonC * smoothstep(-0.1, 0.95, ndl) * 0.95;
    // the moon through the top leaves
    col += alb * uMoonC * smoothstep(0.35, 0.95, n.y) * smoothstep(0.35, 0.65, leaf) * 0.8;
    float below = smoothstep(0.5, -0.8, n.y);
    col += rimC * vK.y * (below * 0.7 + 0.12) * (0.02 + alb * 3.4);
    if (kind > 1.5 && kind < 2.5) {
        // a stone, moss on its top
        float ms = smoothstep(0.2, 0.7, n.y + (vnoise(l * 5.0 + seed * 9.0) - 0.5) * 0.9);
        col *= mix(vec3(1.0), vec3(0.55, 1.0, 0.75), ms);
        col *= 0.75 + 0.4 * vnoise(l * 9.0 + seed * 5.0);
    }
    if (kind > 2.5) {
        vec2 ld = normalize(vec2(dot(uMoonDir, uCamR), dot(uMoonDir, uCamU)) + 1e-4);
        float hi = smoothstep(0.17, 0.07, length(l / edge - ld * 0.5));
        float cres = smoothstep(0.45, 0.95, rn) * smoothstep(0.0, 0.8, dot(-l / edge, ld));
        col = alb * uAmbC * 0.9 * (1.0 - 0.5 * rn) + rimC * (0.05 + vK.y * (0.12 + 0.75 * cres)) + (alb * 0.8 + uMoonC * 0.12) * cres + uMoonC * hi * 1.5;
        col += uMoonC * smoothstep(0.86, 0.97, rn) * 0.12;
        cover *= 0.85;
    }
    frag = vec4(atmos(col, vCtr) * cover, cover);
}
)";

// ---------------------------------------------------------------- lights and things in the air
// World billboards (meters), premultiplied: 0 an orb of light (additive), 3 a grass tuft, 6 a satellite, 7 a hot-air
// balloon glowing from its burner, 9 a star burst, 10 a stalk (a trunk, a moss capsule's seta), 11 a house with lit
// windows, 12 an airliner's lights, 13 a fern, 14 the foot of a great trunk.
inline const char* GLOW_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 i0; // world position, size (meters, radius)
layout(location = 2) in vec4 i1; // rgb, alpha
layout(location = 3) in vec4 i2; // mode, seed, spin, param
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
uniform float uPx;
out vec2 vLocal;
flat out vec4 vB;
flat out vec4 vC;
out float vDim;
out float vFog;
void main() {
    vec3 rel = i0.xyz - uEye;
    float d = length(rel);
    vLocal = aPos;
    vB = i1;
    vC = i2;
    vFog = fogOf(i0.xyz);
    int mode = int(i2.x + 0.5);
    float px = i0.w / max(uPx * d, 1e-30);
    vec3 upW = normalize(i0.xyz + vec3(0.0, 6.371e6, 0.0));
    if (mode == 6 || mode == 7 || mode == 12) {
        vDim = smoothstep(0.6, 2.0, px);
        vec3 w = rel + (uCamR * aPos.x + uCamU * aPos.y) * max(i0.w, uPx * d * (mode == 12 ? 3.0 : 1.6));
        gl_Position = uVP * vec4(w, 1.0);
        return;
    }
    if (mode == 3 || mode == 10 || mode == 11 || mode == 13 || mode == 14) {
        // standing on its foot, facing the camera across
        vDim = smoothstep(0.8, 3.0, px);
        vec3 side = normalize(uCamR - upW * dot(uCamR, upW));
        float wk = mode == 3 || mode == 13 ? 1.2 : mode == 14 ? 1.0 : mode == 10 ? i2.z : 1.5;
        vec3 w = rel + side * aPos.x * i0.w * wk + upW * (aPos.y + 1.0) * i0.w;
        gl_Position = uVP * vec4(w, 1.0);
        return;
    }
    float minS = uPx * d * 1.6;
    float s = max(i0.w, minS);
    vDim = min(1.0, sq(i0.w / max(minS, 1e-30)) + 0.35);
    vec3 w = rel + (uCamR * aPos.x + uCamU * aPos.y) * s;
    gl_Position = uVP * vec4(w, 1.0);
}
)";
inline const char* GLOW_FS = R"(#version 330 core
uniform vec3 uMossF; // the moss on the trunk
in vec2 vLocal;
flat in vec4 vB;
flat in vec4 vC;
in float vDim;
in float vFog;
out vec4 frag;
void main() {
    int mode = int(vC.x + 0.5);
    float r = length(vLocal);
    if (mode == 13) {
        // a fern: fronds bowing out from one foot, small leaflets along each, finer to the tip
        vec2 q = vec2(vLocal.x * 1.25, vLocal.y + 0.96);
        float rr = length(q), th = atan(q.x, max(q.y, 1e-4));
        float cov = 0.0;
        vec3 c = vec3(0.0);
        for (int i = 0; i < 9; i++) {
            float fi = float(i), h1 = hash1(vC.y * 31.0 + fi), side = (fi - 4.0) / 4.0;
            // (the outer ones first, those standing up over them)
            float a0 = (i & 1) == 0 ? side : -side;
            float L = 1.05 + 0.7 * h1 - 0.35 * abs(a0), t = rr / L;
            if (t > 1.0) continue;
            float ang = a0 * 0.85 + (h1 - 0.5) * 0.3 + (a0 * 0.75 + vC.z) * t * t;
            float dl = (th - ang) * rr;
            float w = 0.2 * pow(t + 0.02, 0.45) * (1.0 - t) * 1.6;
            float ph = t * 15.0 - abs(dl) * 9.0;
            float lod = clamp(1.6 - fwidth(ph) * 2.0, 0.0, 1.0);
            float leaf = abs(fract(ph) - 0.5) * 2.0;
            float inside = smoothstep(w, w * 0.8, abs(dl)) * mix(0.7, smoothstep(0.95, 0.6, leaf + 0.25 * abs(dl) / max(w, 1e-3)), lod);
            inside = max(inside, smoothstep(0.02, 0.008, abs(dl)) * step(t, 0.98));
            if (inside <= 0.0) continue;
            vec3 fc = vB.rgb * (0.35 + 0.45 * h1 + 0.6 * t) * (dl * a0 > 0.0 ? 0.75 : 1.1);
            fc += vB.rgb * uMoonC * 0.8 * t * smoothstep(0.2, -0.7, sin(ang));
            c = mix(c, fc, inside);
            cov = max(cov, inside);
        }
        c = mix(uMistC, c * (0.4 + 0.6 * smoothstep(0.0, 0.5, rr)), vFog);
        float a = cov * vB.a * vDim;
        frag = vec4(c * a, a);
        return;
    }
    if (mode == 14) {
        // a trunk rising from its roots: ridged bark, moss climbing its foot, the moon down one side
        float y = vLocal.y + 1.0;
        float root = exp(-y * 7.0), wob = 0.02 * sin(y * 5.0 + vC.y * 9.0);
        float ang = asin(clamp((vLocal.x - wob) / (0.15 + 0.04 * exp(-y * 1.2) + 0.2 * root), -1.0, 1.0));
        float ridge = 0.5 + 0.5 * sin(ang * 5.0 + vC.y * 20.0 + 1.5 * vnoise(vec2(ang * 2.0, y * 2.0)));
        float w = 0.15 + 0.04 * exp(-y * 1.2) + root * (0.07 + 0.2 * ridge * ridge);
        float x = (vLocal.x - wob) / w;
        // its roots go under the moss at uneven heights
        float base = 0.05 * sin(vLocal.x * 9.0 + vC.y * 30.0) + 0.03 * vnoise(vec2(vLocal.x * 24.0, vC.y)) + 0.09 * abs(vLocal.x);
        float aa = max(fwidth(x), 1e-3);
        float cov = smoothstep(1.0 + aa, 1.0 - aa, abs(x)) * smoothstep(base, base + 0.03, y);
        if (cov <= 0.0) discard;
        float round_ = sqrt(max(1.0 - x * x, 0.0));
        float bark = vnoise(vec2(ang * 11.0 + 2.5 * vnoise(vec2(ang * 3.0, y * 9.0)), y * 9.0 + vC.y * 40.0));
        float fine = vnoise(vec2(ang * 34.0, y * 40.0));
        vec3 c = vB.rgb * (uAmbC * 1.6 + uMoonC * 0.75 * smoothstep(0.2, 1.0, x) * (0.4 + 0.6 * bark));
        c *= 0.45 + 0.75 * smoothstep(0.3, 0.7, bark) * (0.75 + 0.5 * fine);
        float moss = smoothstep(0.35, 0.95, vnoise(vec2(ang * 5.0, y * 11.0)) * 0.55 + 0.45 * vnoise(vec2(ang * 13.0, y * 34.0)) + 0.6 * exp(-y * 4.0) - 0.05);
        vec3 mc = uMossF * (uAmbC * 1.3 + uMoonC * (0.08 + 0.55 * smoothstep(0.0, 1.0, x))) * (0.35 + 0.9 * vnoise(vec2(ang * 40.0, y * 80.0)));
        c = mix(c, mc, moss * 0.7);
        c *= 0.35 + 0.65 * round_;
        c += uMoonC * smoothstep(0.75, 0.97, x) * 0.05;
        c = mix(uMistC, c, vFog);
        float a = cov * vB.a * vDim;
        frag = vec4(c * a, a);
        return;
    }
    if (mode == 6) {
        vec2 q = vLocal;
        float body = step(abs(q.x), 0.16) * step(abs(q.y), 0.2);
        float panel = step(abs(q.x), 0.92) * step(0.24, abs(q.x)) * step(abs(q.y), 0.13);
        float strut = step(abs(q.y), 0.025) * step(abs(q.x), 0.9);
        vec3 pc = mix(vec3(0.1, 0.2, 0.55), vec3(0.3, 0.5, 0.8), step(0.5, fract(q.x * 6.0)));
        vec3 col = body > 0.5 ? vec3(0.8, 0.62, 0.25) : panel > 0.5 ? pc : vec3(0.6);
        float a = max(max(body, panel), strut) * vB.a * vDim;
        col += vec3(1.0) * exp(-dot(q, q) * 30.0) * (0.5 + 0.5 * sin(vC.z * 3.0));
        frag = vec4(col * a, a);
        return;
    }
    if (mode == 7) {
        // a hot-air balloon at night, glowing from its burner
        vec2 q = vLocal - vec2(0.0, 0.15);
        float env = length(q * vec2(1.0, 0.92 + 0.25 * step(q.y, 0.0) * (-q.y)));
        float in_ = smoothstep(0.66, 0.62, env + max(-q.y - 0.35, 0.0) * 0.9);
        float stripe = step(0.5, fract((q.x / max(sqrt(max(0.42 - q.y * q.y, 0.02)), 0.1)) * 2.5 + 0.25));
        vec3 col = mix(vB.rgb, vec3(1.0, 0.92, 0.75), stripe * 0.6);
        float burn = 0.75 + 0.25 * sin(vC.z * 13.0) * sin(vC.z * 7.3);
        col *= (0.18 + 1.1 * smoothstep(0.55, -0.6, q.y) * burn) * (0.75 + 0.35 * smoothstep(0.4, -0.4, q.x));
        float basket = step(abs(vLocal.x), 0.1) * step(abs(vLocal.y + 0.83), 0.07);
        float flame = exp(-dot((vLocal - vec2(0.0, -0.66)) * vec2(9.0, 6.0), (vLocal - vec2(0.0, -0.66)) * vec2(9.0, 6.0))) * burn;
        col = basket > 0.5 ? vec3(0.12, 0.07, 0.04) : col;
        float a = max(in_, basket) * vB.a * vDim;
        frag = vec4((col * a + vec3(1.0, 0.7, 0.3) * flame * 1.5 * vB.a) * vFog, a);
        return;
    }
    if (mode == 12) {
        // an airliner at night: its lights (red and green at the wingtips, a white strobe, a beacon), the hull a
        // faint shape
        vec2 q = vLocal;
        float hull = step(abs(q.y), 0.05) * step(abs(q.x), 0.55) + step(abs(q.x + 0.05), 0.08) * step(abs(q.y), 0.5) * step(abs(q.y), 0.6 - abs(q.x) * 2.0);
        float blink = step(0.85, fract(vC.z * 0.9 + vC.y));
        vec3 c = vec3(1.0, 0.25, 0.2) * exp(-dot(q - vec2(-0.05, 0.52), q - vec2(-0.05, 0.52)) * 300.0) * 2.0
               + vec3(0.25, 1.0, 0.4) * exp(-dot(q - vec2(-0.05, -0.52), q - vec2(-0.05, -0.52)) * 300.0) * 2.0
               + vec3(1.0) * exp(-dot(q - vec2(0.5, 0.0), q - vec2(0.5, 0.0)) * 200.0) * 2.5
               + vec3(1.0, 0.3, 0.2) * exp(-dot(q, q) * 200.0) * 3.0 * blink;
        float a = clamp(hull, 0.0, 1.0) * 0.5 * vB.a * vDim;
        frag = vec4(vB.rgb * a + c * vB.a * vFog, a);
        return;
    }
    if (mode == 3) {
        // grass blades curving, darker at their foot, moonlit tips
        float y = vLocal.y * 0.5 + 0.5;
        float cov = 0.0, tip = 0.0;
        for (int i = 0; i < 9; i++) {
            float fi = float(i);
            float h = 0.55 + 0.45 * hash1(vC.y * 31.0 + fi);
            float x0 = (hash1(vC.y * 17.0 + fi * 3.1) - 0.5) * 1.1;
            float t = y / h;
            float bend = (hash1(vC.y * 7.0 + fi) - 0.5) * 1.3 + vC.z;
            float x = x0 + bend * t * t;
            float w = 0.055 * (1.0 - t * t);
            float inside = step(t, 1.0) * smoothstep(w, w * 0.6, abs(vLocal.x - x));
            if (inside > cov) { cov = inside; tip = t; }
        }
        vec3 c = mix(vB.rgb * 0.12, vB.rgb * 0.75 + uMoonC * 0.05, tip * tip);
        c = mix(uMistC, c, vFog);
        float a = cov * vB.a * vDim;
        frag = vec4(c * a, a);
        return;
    }
    if (mode == 10) {
        // a stalk: a tapered trunk or seta from its foot, a capsule at its top (vC.w > 0)
        float y = vLocal.y * 0.5 + 0.5;
        float bend = vC.z * 0.0;
        float w = mix(0.9, 0.35, y);
        float stalk = smoothstep(w, w * 0.6, abs(vLocal.x)) * step(y, 1.0);
        vec3 c = vB.rgb * (0.7 + 0.45 * smoothstep(0.6, -0.6, vLocal.x / max(w, 1e-3)));
        if (vC.w > 0.5) {
            stalk = smoothstep(0.22, 0.12, abs(vLocal.x)) * step(y, 0.86);
            vec2 cq = (vLocal - vec2(0.0, 0.84)) / vec2(0.55, 0.16);
            float cap = smoothstep(1.0, 0.8, length(cq));
            c = mix(c, vB.rgb * 1.6 + vec3(0.04), cap);
            stalk = max(stalk, cap);
        }
        c = mix(uMistC, c, vFog);
        float a = stalk * vB.a * vDim;
        frag = vec4(c * a, a);
        return;
    }
    if (mode == 11) {
        // a house: walls, a pitched roof, warm windows
        vec2 q = vLocal;
        float wall = step(abs(q.x), 0.8) * step(q.y, 0.15);
        float roof = step(q.y, 0.15 + (0.8 - abs(q.x)) * 0.85) * step(0.15, q.y) * step(abs(q.x), 0.92);
        float chim = step(abs(q.x - 0.45), 0.07) * step(q.y, 0.75) * step(0.3, q.y);
        float sh = max(max(wall, roof), chim);
        vec3 c = vB.rgb * (wall > 0.5 ? 1.0 : 0.6);
        vec2 wg = vec2(q.x * 2.5, (q.y + 0.4) * 3.0);
        vec2 wi = floor(wg);
        vec2 wf = fract(wg);
        float win = step(abs(wf.x - 0.5), 0.2) * step(abs(wf.y - 0.5), 0.22) * wall * step(-0.85, q.y);
        float lit = step(hash(wi + vC.y * 31.0), 0.65);
        c += vec3(1.0, 0.72, 0.36) * win * lit * 2.2;
        c = mix(uMistC, c, vFog);
        float a = sh * vB.a * vDim;
        frag = vec4(c * a, a);
        return;
    }
    if (mode == 9) {
        float rays = exp(-abs(vLocal.x) * 22.0) * exp(-abs(vLocal.y) * 2.5) + exp(-abs(vLocal.y) * 22.0) * exp(-abs(vLocal.x) * 2.5);
        float v = exp(-r * r * 30.0) * 1.5 + rays + 0.2 * exp(-r * r * 5.0);
        v *= smoothstep(1.0, 0.7, r);
        frag = vec4(vB.rgb * v * vB.a * vDim * vFog, 0.0);
        return;
    }
    float v = exp(-r * r * 14.0) * 1.2 + 0.4 * exp(-r * r * 3.0);
    v *= smoothstep(1.0, 0.8, r);
    frag = vec4(vB.rgb * v * vB.a * vDim * vFog * (1.0 - uBridge), 0.0);
}
)";

// ---------------------------------------------------------------- clouds
// Soft banks lit by the moon (world billboards, meters, sorted far to near), sheer at their edges, the network's glow on
// their bellies.
inline const char* CLOUD_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 i0; // world position, radius
layout(location = 2) in vec4 i1; // seed, alpha, glow from below, -
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
uniform float uDepthMax;
out vec2 vLocal;
out vec3 vW;
flat out vec4 vI;
void main() {
    vLocal = aPos;
    vI = i1;
    vec3 w = i0.xyz + (uCamR * aPos.x + uCamU * aPos.y) * i0.w;
    vW = w;
    vec3 rel = w - uEye;
    gl_Position = uVP * vec4(rel, 1.0);
    // its depth from a distance smoothly compressed under uDepthMax (monotonic, ~the true one up close): with the
    // macro start's tiny near plane a puff kilometers away otherwise lands within a step of the far plane's 1.0 and
    // flips in and out against the sky's depth from frame to frame
    float L = max(length(rel), 1e-6);
    vec4 cd = uVP * vec4(rel * (1.0 / (1.0 + L / uDepthMax)), 1.0);
    gl_Position.z = cd.z / cd.w * gl_Position.w;
}
)";
inline const char* CLOUD_FS = R"(#version 330 core
in vec2 vLocal;
in vec3 vW;
flat in vec4 vI;
out vec4 frag;
uniform vec3 uCloudLit, uCloudShade, uCamR, uCamU;
void main() {
    float r = length(vLocal * vec2(1.0, 1.25));
    float nz = fbm(vLocal * 2.6 + vI.x * 37.0);
    float cover = smoothstep(1.0, 0.25, r + (nz - 0.5) * 0.8);
    if (cover < 0.004) discard;
    vec3 fwd = normalize(uEye - vW);
    vec3 nrm = normalize(uCamR * vLocal.x + uCamU * (vLocal.y + (nz - 0.5) * 0.9) + fwd * sqrt(max(1.0 - min(r, 1.0) * min(r, 1.0), 0.0)) * 0.6);
    float ndl = dot(nrm, uMoonDir) * 0.7 + 0.45 * nrm.y;
    vec3 col = mix(uCloudShade, uCloudLit, smoothstep(-0.3, 1.0, ndl)) * 0.85;
    col += uCloudLit * (1.0 - cover) * 0.12;
    col += uNetC * vI.z * smoothstep(0.3, -0.8, vLocal.y) * 0.3;
    col = atmos(col, vW);
    float a = cover * vI.y * 0.6;
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- the sea of clouds: a few sheer banks, the land under them
inline const char* SEA_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uLook, uCamR, uCamU, uSunDir;
uniform vec2 uTan;
uniform mat4 uVP;
uniform float uCloudY, uDrift, uFade, uPix;
uniform vec3 uCloudLit, uCloudShade;
const float R = 6.371e6;
float dens(vec3 p, vec3 n, float foot) {
    float v = 0.0, w = 0.0, sc = 1300.0;
    vec2 q = p.xz + vec2(uDrift, uDrift * 0.3);
    for (int i = 0; i < 7; i++) {
        float k = smoothstep(sc * 0.7, sc * 0.12, foot);
        float nz = i < 3 ? vnoise(q / sc + float(i) * 5.1) : vnoise3(n * (R / sc) + float(i) * 3.3);
        float amp = 0.45 + 0.13 * float(i);
        v += (nz - 0.5) * amp * k;
        w += sq(amp * k);
        sc *= 2.9;
    }
    return 0.47 + v / sqrt(max(w, 1e-4)) * 0.3;
}
void main() {
    vec3 d = normalize(uLook + uCamR * (vUv.x * 2.0 - 1.0) * uTan.x + uCamU * (vUv.y * 2.0 - 1.0) * uTan.y);
    float Rc = R + uCloudY;
    vec3 oc = vec3(uEye.x, uEye.y + R, uEye.z);
    float h = uEye.y - uCloudY;
    float c0 = dot(uEye.xz, uEye.xz) + h * (h + 2.0 * Rc);
    float b = dot(d, oc);
    float disc = b * b - c0;
    if (c0 < 0.0 || disc <= 0.0 || b > 0.0) discard;
    float t = c0 / (-b + sqrt(disc));
    vec3 p = uEye + d * t;
    vec3 n = normalize(oc + d * t);
    float foot = t * uPix;
    float v = dens(p, n, foot);
    float cover = smoothstep(0.52, 0.86, v);
    if (cover < 0.004) discard;
    float e = max(foot * 3.0, 90.0);
    float vl = dens(p + normalize(uMoonDir - n * dot(uMoonDir, n) + 1e-5) * e, n, foot);
    float lit = clamp(0.5 + (v - vl) * 5.0, 0.0, 1.0);
    vec3 col = mix(uCloudShade, uCloudLit, 0.25 + 0.75 * lit);
    float day = smoothstep(-0.1, 0.12, dot(n, uSunDir));
    col = mix(col * 0.75, vec3(1.0, 0.98, 0.95), day);
    col = atmos(col, p);
    float a = cover * uFade * mix(0.75, 1.0, day) * smoothstep(0.0, 0.03, -dot(d, normalize(oc)));
    vec4 clip = uVP * vec4(p - uEye, 1.0);
    gl_FragDepth = clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- composite: the world upscaled, the bloom, stars
inline const char* COMP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWorld, uBloomT;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan, uRes;
uniform float uBloomK, uTwinkle, uTime, uSat;
vec3 rayDir(vec2 uv) { return normalize(uLook + uCamR * (uv.x * 2.0 - 1.0) * uTan.x + uCamU * (uv.y * 2.0 - 1.0) * uTan.y); }
void main() {
    vec4 w = texture(uWorld, vUv);
    vec3 c = w.rgb + texture(uBloomT, vUv).rgb * uBloomK;
    float vis = w.a;
    if (vis > 0.002) {
        // stars fixed on the sky, round on screen however the projection stretches (see GIANT TREE)
        vec3 d = rayDir(vUv);
        vec3 ad = abs(d);
        vec2 face = ad.x > ad.y && ad.x > ad.z ? d.yz / ad.x + vec2(7.0 * sign(d.x), 0.0)
                  : ad.y > ad.z ? d.xz / ad.y + vec2(0.0, 7.0 * sign(d.y)) : d.xy / ad.z + vec2(3.5 * sign(d.z), 3.5);
        vec2 sp = face * 300.0 * max(uRes.y / 1080.0, 0.5);
        mat2 J = mat2(dFdx(sp), dFdy(sp));
        float det = J[0][0] * J[1][1] - J[1][0] * J[0][1];
        mat2 Ji = abs(det) > 1e-8 ? inverse(J) : mat2(0.0);
        float px = sqrt(abs(det)) + 1e-4;
        vec3 st = vec3(0.0);
        for (int L = 0; L < 3; L++) {
            float cell = L == 0 ? 1.0 : L == 1 ? 3.1 : 9.7;
            float fade = smoothstep(4.0, 7.0, cell / px);
            if (fade <= 0.0) continue;
            vec2 g = floor(sp / cell);
            float rr = starHash(g + float(L) * 31.0);
            if (rr < (L == 0 ? 0.13 : 0.16)) {
                vec2 o = (g + 0.25 + 0.5 * starHash2(g + 3.1)) * cell;
                vec2 dd = Ji * (sp - o);
                float b = pow(starHash(g + 7.7), L == 0 ? 2.5 : 1.5);
                float rad = (L == 0 ? 0.5 : 0.65) + 0.45 * b * b;
                float tw = 1.0 + uTwinkle * sin(uTime * (1.2 + 3.0 * starHash(g + 1.3)) + rr * 80.0);
                vec3 tint = mix(vec3(0.7, 0.85, 1.0), vec3(1.0, 0.88, 0.7), starHash(g + 9.1));
                st += tint * exp(-dot(dd, dd) / (rad * rad)) * b * max(tw, 0.0) * (L == 0 ? 0.7 : 1.5) * fade;
            }
        }
        c += st * vis;
    }
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = max(mix(vec3(l), c, uSat), 0.0);
    frag = vec4(c, 1.0);
}
)";
inline const char* BRIGHT_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSrc;
uniform vec2 uTexel;
uniform float uThreshold;
void main() {
    vec3 c = vec3(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) c += texture(uSrc, vUv + vec2(x, y) * uTexel).rgb;
    c /= 9.0;
    float l = max(c.r, max(c.g, c.b));
    frag = vec4(c * max(l - uThreshold, 0.0) / max(l, 1e-3), 1.0);
}
)";
inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSrc;
uniform vec2 uDir;
void main() {
    const float w[5] = float[5](0.227, 0.194, 0.121, 0.054, 0.016);
    vec3 c = texture(uSrc, vUv).rgb * w[0];
    for (int i = 1; i < 5; i++) {
        c += texture(uSrc, vUv + uDir * float(i) * 1.5).rgb * w[i];
        c += texture(uSrc, vUv - uDir * float(i) * 1.5).rgb * w[i];
    }
    frag = vec4(c, 1.0);
}
)";

// ---------------------------------------------------------------- motes over the board
inline const char* SPRITE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, size (radius, board units)
layout(location = 2) in vec4 aB; // rgb, alpha
uniform mat4 uVP;
out vec2 vLocal;
flat out vec4 vA;
flat out vec4 vB;
void main() {
    vLocal = aPos;
    vA = aA; vB = aB;
    gl_Position = uVP * vec4(aA.xy + aPos * aA.z, 0.0, 1.0);
}
)";
inline const char* SPRITE_FS = R"(#version 330 core
in vec2 vLocal;
flat in vec4 vA;
flat in vec4 vB;
out vec4 frag;
void main() {
    float r = length(vLocal);
    vec3 c = vB.rgb;
    float v = exp(-r * r * 14.0) + 0.3 * exp(-r * r * 3.5);
    v *= smoothstep(1.0, 0.8, r);
    frag = vec4(c * v * vB.a, 0.0);
}
)";

// ---------------------------------------------------------------- the veil: the well and the HUD's columns
inline const char* VEIL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform vec3 uVeil, uRail;
uniform float uWellA, uColA, uRailA, uPx;
uniform vec4 uColL, uColR;
float box(vec2 p, vec2 c, vec2 h) { vec2 q = abs(p - c) - h; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0); }
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float dw = box(w, vec2(0.0), vec2(5.0, 10.0));
    float a = uWellA * (1.0 - smoothstep(-0.15, 0.9, dw));
    for (int i = 0; i < 2; i++) {
        vec4 r = i == 0 ? uColL : uColR;
        float dc = box(w, (r.xy + r.zw) * 0.5, (r.zw - r.xy) * 0.5);
        a = max(a, uColA * (1.0 - smoothstep(-1.5, 2.6, dc)));
    }
    float rail = clamp(1.0 - abs(dw) * uPx * 0.9, 0.0, 1.0) * 0.55 + exp(-abs(dw) * 3.0) * 0.12;
    rail *= smoothstep(10.3, 8.0, w.y) * 0.5 + 0.5;
    vec3 c = uVeil * a + uRail * rail * uRailA;
    frag = vec4(c, a);
}
)";

// ---------------------------------------------------------------- pieces: mycelium felt
// Each piece one shape (its cells merge) in one even color, a soft light from above on its edge, a few long fine threads
// woven in it, brighter where they cross; a crisp bright rim. The ghost is the rim alone; a cleared cell frays into light.
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, mask
layout(location = 2) in vec4 aB; // tint rgb, alpha
layout(location = 3) in vec4 aC; // mode (0 piece, 1 ghost), erase 0..1, -, drain
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vWorld;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
void main() {
    float ext = aA.z + 0.06;
    vec2 wp = aA.xy + aPos * ext;
    vLocal = aPos * ext / (2.0 * aA.z);
    vWorld = wp / (2.0 * aA.z);
    vA = aA; vB = aB; vC = aC;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vWorld;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
out vec4 frag;
uniform float uTime;
uniform vec3 uLightC;
uniform float uBridge;
uniform vec3 uBridgeInk;

bool has(int m, int b) { return ((m >> b) & 1) != 0; }
float shapeSdf(vec2 p, int m, float g) {
    const float r = 0.2, rc = 0.07;
    vec2 q = abs(p);
    bool hx = p.x < 0.0 ? has(m, 0) : has(m, 1);
    bool vy = p.y < 0.0 ? has(m, 2) : has(m, 3);
    int db = p.x < 0.0 ? (p.y < 0.0 ? 4 : 6) : (p.y < 0.0 ? 5 : 7);
    float c = 0.5 - g;
    if (!hx && !vy) { vec2 k = q - (c - r); return length(max(k, 0.0)) + min(max(k.x, k.y), 0.0) - r; }
    if (hx && !vy) return q.y - c;
    if (!hx && vy) return q.x - c;
    if (has(m, db)) return -1.0;
    return rc - length(max(vec2(c + rc) - q, 0.0));
}
// fine threads along one direction, wandering
float fibers(vec2 p, float ang, float freq, float seed) {
    vec2 d = vec2(cos(ang), sin(ang));
    vec2 n = vec2(-d.y, d.x);
    float u = dot(p, n) * freq + vnoise(vec2(dot(p, d) * 2.2, seed)) * 2.2 + vnoise(p * 3.0 + seed) * 0.8;
    return smoothstep(0.75, 1.0, abs(sin(u * 3.14159)));
}

void main() {
    int mode = int(vC.x + 0.5);
    float aa = max(length(fwidth(vLocal)) * 0.7071, 1e-4);
    int mk = int(vA.w + 0.5);
    {
        bool hx = vLocal.x < 0.0 ? has(mk, 0) : has(mk, 1);
        bool vy = vLocal.y < 0.0 ? has(mk, 2) : has(mk, 3);
        if ((hx && abs(vLocal.x - 0.0005) > 0.5005) || (vy && abs(vLocal.y - 0.0005) > 0.5005)) discard;
    }
    float sd = shapeSdf(vLocal, mk, 0.04);
    float inside = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, sd);
    float e = -sd;
    vec3 tint = vB.rgb;
    float rimW = max(aa * 1.4, 0.032);
    float rim = smoothstep(rimW + aa * 0.7, rimW - aa * 0.7, e) * inside;
    vec3 hi = mix(tint, vec3(1.0), 0.45);
    if (mode == 1) {
        float a = (rim * 0.8 + inside * 0.09) * vB.a;
        vec3 c = mix(hi, uBridgeInk, uBridge);
        frag = vec4(c * a, a);
        return;
    }
    vec2 p = vWorld;
    // the edge's slope, lit from above
    float w = 0.17;
    float k = clamp(1.0 - (e - rimW) / w, 0.0, 1.0);
    vec2 g = vec2(dFdx(sd), dFdy(sd));
    g /= max(length(g), 1e-6);
    float up = g.y * k * k;
    vec3 col = tint * (mix(0.62, 0.8, smoothstep(0.42, 0.1, e)) + 0.2 * up);
    col = mix(col, tint * tint * 0.55, 0.3 * k * smoothstep(0.2, -1.0, g.y));
    // the felt: long fine threads crossing, brighter where they meet
    float a1 = fibers(p, 0.5, 1.7, 1.0), a2 = fibers(p, 2.2, 2.1, 7.0), a3 = fibers(p, 1.3, 3.1, 3.0);
    float f = a1 * 0.5 + a2 * 0.4 + a3 * 0.25;
    float fade = smoothstep(0.03, 0.14, e) * clamp(1.5 - aa * 14.0, 0.0, 1.0);
    col += (mix(tint, uLightC, 0.35) * f * 0.3 + hi * a1 * a2 * 0.25) * fade;
    col = mix(col, hi * 1.08, rim);
    col = mix(col, vec3(dot(col, vec3(0.3, 0.5, 0.2))) * 0.35, vC.w);
    float keep = 1.0, erase = vC.y;
    if (erase > 0.0) {
        float n = vnoise(vWorld * 4.6) * 0.65 + vnoise(vWorld * 10.2) * 0.35;
        keep = smoothstep(erase * 1.4 - 0.45, erase * 1.4 - 0.05, n) * (1.0 - smoothstep(0.55, 1.0, erase));
        col = mix(col, hi * 1.25, smoothstep(0.0, 0.4, erase));
    }
    col = mix(col, uBridgeInk, uBridge);
    float a = inside * vB.a * keep;
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- lettering
inline const char* SHAPE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aCol;
uniform vec2 uRes;
out vec4 vCol;
void main() {
    vCol = aCol;
    gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
inline const char* SHAPE_FS = R"(#version 330 core
in vec4 vCol;
out vec4 frag;
void main() { frag = vec4(vCol.rgb * vCol.a, vCol.a); }
)";
// The HUD's lettering (text::Lettering, the host letters it over the post): the letters as they were drawn in the
// linear scene, over their halo of the veil (uP0: its color, sRGB, and amount) and in a glow of their ink (uP1.x),
// the field as baked then (64 px, 8 px of reach): the letter and its halo mixed in linear light, the glow added to
// the light under it (uP1.y: about the world's, linear).
inline const char* LETTER_GLSL = R"(
vec4 letter(Letter L) {
    float d = 0.5 + L.dist / L.em * 4.0157;
    float w = max(fwidth(d), 1e-3) * 0.75;
    float fill = smoothstep(0.47 - w, 0.47 + w, d);
    float halo = smoothstep(0.2, 0.45, d) * uP0.a;
    float a = max(fill, halo);
    vec3 ink = pow(L.ink.rgb, vec3(2.2));
    vec3 c = ink * fill + pow(uP0.rgb, vec3(2.2)) * (a - fill);
    vec3 under = c + uP1.y * (1.0 - a);
    vec3 glow = ink * (smoothstep(0.15, 0.47, d) * uP1.x * (1.0 - fill) * 0.35);
    vec3 col = pow(c / max(a, 1e-4), vec3(1.0 / 2.2)) * a + pow(under + glow, vec3(1.0 / 2.2)) - pow(under, vec3(1.0 / 2.2));
    return vec4(col, a) * L.ink.a;
}
)";

// ---------------------------------------------------------------- post
inline const char* POST_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uFade, uDim;
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    c *= (1.0 - uDim * 0.5) * uFade;
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.25 * dot(q, q) * 2.0;
    c = c / (1.0 + max(c - 0.75, 0.0) * 0.7);
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    c += (hash(gl_FragCoord.xy + 0.5) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

} // namespace mycelium_shaders
