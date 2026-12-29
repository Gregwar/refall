#pragma once
// SKY WHALE's shaders: the world (the sky, the planet with its pond, river and sea, and space in one ray-traced pass
// at a reduced resolution with its depth; the creature, the props, the toon trees, clouds, the lights in the air, the
// aurora multisampled at the full resolution over it), a soft bloom, the stars at full resolution, then the veil behind the well, the koi-scale pieces, the
// lettering. Positions are in meters, drawn relative to the eye (uVP has the eye at its origin): the creature spans
// from a hand's width to a million kilometers.

namespace skywhale_shaders {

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
#ifndef LATTICE
vec4 corners(vec2 i) { return vec4(hash(i), hash(i + vec2(1, 0)), hash(i + vec2(0, 1)), hash(i + vec2(1, 1))); }
#endif
// (the baked lattice is the hash's about the origin, and does not close on itself: far out it is folded back)
float vnoise(vec2 p) {
#ifdef LATTICE
    p = abs(mod(p + 127.0, 508.0) - 254.0) - 127.0;
#endif
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 k = corners(i);
    return mix(mix(k.x, k.y, f.x), mix(k.z, k.w, f.x), f.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = mat2(0.8, -0.6, 0.6, 0.8) * p * 2.03 + 1.7; a *= 0.5; }
    return s / 0.9375;
}
// (no sin: it keeps its precision far out, where the planet's noises are sampled at large coordinates)
float hash3(vec3 p) { p = fract(p * 0.1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
#ifndef LATTICE
void corners3(vec3 i, out vec4 a, out vec4 b) {
    a = vec4(hash3(i), hash3(i + vec3(1, 0, 0)), hash3(i + vec3(0, 1, 0)), hash3(i + vec3(1, 1, 0)));
    b = vec4(hash3(i + vec3(0, 0, 1)), hash3(i + vec3(1, 0, 1)), hash3(i + vec3(0, 1, 1)), hash3(i + vec3(1, 1, 1)));
}
#endif
float vnoise3(vec3 p) {
#ifdef LATTICE
    p = abs(mod(p + 31.0, 124.0) - 62.0) - 31.0;
#endif
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 a, b;
    corners3(i, a, b);
    a = mix(a, b, f.z);
    a.xy = mix(a.xz, a.yw, f.x);
    return mix(a.x, a.y, f.y);
}
float fbm3(vec3 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise3(p); p = p * 2.07 + vec3(1.7, 9.2, 3.1); a *= 0.5; }
    return s / 0.9375;
}
// (the continents': never wrapped by the baked lattice, the geography as it is)
float fbm3x(vec3 p) {
    float s = 0.0, a = 0.5;
    for (int k = 0; k < 4; k++) {
        vec3 i = floor(p), f = fract(p);
        f = f * f * (3.0 - 2.0 * f);
        vec4 u = vec4(hash3(i), hash3(i + vec3(1, 0, 0)), hash3(i + vec3(0, 1, 0)), hash3(i + vec3(1, 1, 0)));
        vec4 v = vec4(hash3(i + vec3(0, 0, 1)), hash3(i + vec3(1, 0, 1)), hash3(i + vec3(0, 1, 1)), hash3(i + vec3(1, 1, 1)));
        u = mix(u, v, f.z);
        u.xy = mix(u.xz, u.yw, f.x);
        s += a * mix(u.x, u.y, f.y);
        p = p * 2.07 + vec3(1.7, 9.2, 3.1);
        a *= 0.5;
    }
    return s / 0.9375;
}
)";

// The world's light: uniforms shared by the world's shaders. Toon light: crisp bands, a cool tinted shade, the
// aerial perspective in color (an exponential atmosphere: nothing of it is left in space). The water: what lies
// under its surface is absorbed along its path in it (in body lengths, so the creature reads at every size), then
// the surface reflects the sky (Fresnel) and the sun's glint.
inline const char* LIGHT_GLSL = R"(
uniform vec3 uEye, uSunDir, uSunC, uShadowC, uSunGlow, uHazeC, uRimC;
uniform float uFogK, uAlt, uNight, uBridge, uTime;
uniform vec3 uBridgeCol;
uniform vec3 uZenithC, uHorizonC, uWaterC, uDeepC;
uniform float uWaterK, uRippleS, uRippleA, uFlowT, uReflK;
uniform vec3 uMidC, uShallowC;      // the sky's middle, the lit water
uniform float uRush;                // the water running by, on a surge
uniform float uLite;                // low effects, an integrated GPU: fewer steps, fewer layers
uniform vec3 uKeyDir;               // the creature's own key light (toward the camera's side: it always reads)
uniform vec4 uWGlow;                // the creature's light on what is round it: its center (from the eye), its reach
uniform vec3 uWGlowC;
// ---- THE LEAP's dive: the waterline across the lens (pixels: its height, its ripple), the medium under it (water,
// cloud, light, dust: its color near the surface and deep down), the surface's up, how deep the eye is (lengths).
uniform vec3 uLens;
uniform vec3 uMedA, uMedB, uStN;
uniform float uEyeZ;
uniform vec3 uCamRL;
uniform vec4 uWhaleR;               // the creature: its place from the eye, its length
bool lensUnder(vec2 px) { return px.y < uLens.x + uLens.y * (sin(px.x * uLens.z + uTime * 2.1) + 0.6 * sin(px.x * uLens.z * 2.3 - uTime * 1.7)); }
// ---- THE SONG: x: the night it falls on (0..1), y: seconds since the hit (-1: not yet), z: from one wave to the next,
// w: how much. The waves leave the creature and go out to the horizon, up the sky; what they have crossed glows on.
uniform vec4 uSong;
uniform vec3 uSongC, uSongC2;
float songM(vec3 rel) { float d = length(rel - uWhaleR.xyz) / uWhaleR.w; return 1.3 * (1.0 - 1.0 / (1.0 + d * 0.25)); }
float songMd(vec3 dir) { return 0.1 + 0.95 * acos(clamp(dot(dir, normalize(uWhaleR.xyz)), -1.0, 1.0)); }
// at m on their way: x: the glow left there, y: the wave passing
vec2 songAt(float m) {
    float t = uSong.y - m * 1.25;
    if (uSong.w <= 0.0 || t <= 0.0) return vec2(0.0);
    float f = fract(t / uSong.z);
    return vec2(smoothstep(0.0, 1.0, t) * (0.5 + 0.5 * (1.0 - exp(-t * 0.25))), smoothstep(0.0, 0.16, f) * exp(-f * 4.0)) * uSong.w;
}
float gSongK = 1.0;   // (the creatures stay lit)
vec3 songNight(vec3 c, float k) {
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    vec3 c0 = c;
    float b = 1.0 / (1.0 + 1.5 * max(l - 0.2, 0.0));   // (the lightest eased down: as deep over a pale picture)
    c *= b;
    l *= b;
    return mix(c0, mix(vec3(l) * vec3(0.09, 0.145, 0.35), c * vec3(0.12, 0.16, 0.33), 0.5), k);
}
vec3 songOn(vec3 c, vec2 s) {
    if (uSong.x + s.x <= 0.0) return c;
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = songNight(c, uSong.x * gSongK);
    return c + mix(uSongC, uSongC2, 0.35) * (s.x * (0.02 + 0.22 * l) + s.y * (0.05 + 0.5 * l)) * gSongK;
}
float airDensity(float h0, float h1) {
    const float H = 8500.0;
    float x0 = max(h0, 0.0) / H, x1 = max(h1, 0.0) / H;
    float dx = abs(x1 - x0);
    return dx > 1e-3 ? (exp(-min(x0, x1)) - exp(-max(x0, x1))) / dx : exp(-x0);
}
vec3 atmos(vec3 col, vec3 wp) {
    vec3 d = wp - uEye;
    float L = length(d);
    float hw = length(vec3(wp.x, wp.y + 6.371e6, wp.z)) - 6.371e6;
    float od = uFogK * L * airDensity(uAlt, hw);
    vec3 v = d / max(L, 1e-3);
    vec3 hc = mix(uHazeC, uSunGlow, pow(max(dot(v, uSunDir), 0.0), 6.0) * 0.45);
    col = mix(hc, col, exp(-od));
    if (uSong.x > 0.0 || uSong.w > 0.0) col = songOn(col, songAt(songM(d)));
    return mix(col, uBridgeCol, uBridge);
}
// three tones: the shade (cool), the light, the full sun
float toonBand(float ndl) { return smoothstep(-0.05, 0.03, ndl) * 0.6 + smoothstep(0.42, 0.5, ndl) * 0.4; }
vec3 toonLight(float ndl, float ao) { return mix(uShadowC * mix(0.7, 1.0, ao), uSunC, toonBand(ndl)) * mix(0.82, 1.0, ao); }
// The sky's gradient by the height over the horizon (0 .. 1), sd: toward the sun.
vec3 skyGrad(float h, float sd) {
    h = clamp(h, 0.0, 1.0);
    vec3 c = mix(uHorizonC, uMidC, smoothstep(0.0, 0.3, h));
    c = mix(c, uZenithC, smoothstep(0.16, 0.85, h));
    float s = max(sd, 0.0);
    return c + uSunGlow * (pow(s, 5.0) * 0.28 + pow(s, 24.0) * 0.35) * (1.0 - 0.45 * uNight) * (1.0 - 0.6 * smoothstep(0.1, 0.8, h));
}
// the sky seen in the water
vec3 skyRefl(vec3 r) { return skyGrad(asin(clamp(r.y, 0.0, 1.0)), dot(r, uSunDir)); }
// The creature's light at a point (from the eye), falling off with the distance.
float whaleLight(vec3 rel) { vec3 q = (rel - uWGlow.xyz) / uWGlow.w; return exp(-dot(q, q)); }
// A scale s as the power of two under it, w: how far toward the next (patterns are drawn at both and crossfaded: a
// pattern scaled with the growing creature would stream past, far from the origin).
float level(float s, out float w) { float l = log2(s), f = floor(l); w = smoothstep(0.3, 1.0, l - f); return exp2(f); }
// The water's slope: a long swell and its ripples, at scales fixed in the world, each coming and going with the
// creature's size, and gone before a pixel stops resolving it (far out: calm).
vec2 waterSlope(vec2 q, float foot, out float rough, out vec2 broad) {
    vec2 sl = vec2(0.0);
    broad = vec2(0.0);
    vec2 fl = vec2(-uFlowT, uFlowT * 0.3) * 0.7;
    rough = 0.0;
    float top = floor(log2(uRippleS) + 3.2);
    for (int i = 0; i < 5; i++) {
        float o = top - float(i), lam = exp2(o), lg = o - log2(uRippleS);
        float amp = uRippleA * 0.8 * exp2((lg - 2.2) * 0.62) * smoothstep(3.2, 2.2, lg) * smoothstep(-1.8, -0.8, lg);
        float k = smoothstep(0.55, 0.12, foot / lam);
        if (uLite > 0.5 && i > 2) k = 0.0;   // (the finest left out)
        rough += amp * (1.0 - k);
        if (k * amp > 0.0) {
            float a = o * 0.31;
            vec2 r = vec2(cos(a) * q.x - sin(a) * q.y, sin(a) * q.x + cos(a) * q.y);
            if (abs(a) > 0.35) { a = sin(a) * 0.35; r = vec2(cos(a) * q.x - sin(a) * q.y, sin(a) * q.x + cos(a) * q.y); }
            vec2 p = r * vec2(0.42, 1.0) / lam + fl + o * 7.7;
            float e = 0.22;
            float h0 = vnoise(p), hx = vnoise(p + vec2(e, 0.0)), hy = vnoise(p + vec2(0.0, e));
            vec2 g = vec2(hx - h0, hy - h0) / e * amp * k;
            sl += g;
            broad += g * smoothstep(0.3, 1.1, lg);
        }
    }
    return sl;
}
vec2 gSlope = vec2(0.0);  // (a swell's own slope, THE LEAP's)
// The surface at s, seen along v, a pixel's size there foot: the sky's reflection in soft long patches, the light
// through the slopes turned to the eye, the sun's path in fine sparkles.
vec3 waterSurface(vec3 col, vec3 s, vec3 v, float foot) {
    float rough;
    vec2 br;
    vec2 sl = waterSlope(s.xz, foot, rough, br) + gSlope;
    vec3 n = normalize(vec3(-sl.x, 1.0, -sl.y));
    float cosi = max(dot(-v, n), 0.0);
    float fr = (0.025 + 0.9 * pow(1.0 - cosi, 5.0) / (1.0 + 3.0 * rough)) * uReflK;
    vec3 r = reflect(v, n);
    r.y = abs(r.y) + rough * 0.25;
    r = normalize(r);
    // the light in the water: brighter, greener where a slope faces the eye
    float through = clamp(dot(br, normalize(v.xz + 1e-5)) * 1.4 + 0.15, 0.0, 1.0);
    col += uShallowC * through * through * 0.3 * (uSunC * 0.6 + 0.4);
    col = mix(col, skyRefl(r), clamp(fr, 0.0, 1.0));
    // (the sun's path breaks in fine flakes)
    float lw, lf = level(uRippleS * 0.17, lw);
    vec2 ff = vec2(-uFlowT * 2.0, uFlowT), pf = s.xz * vec2(0.5, 1.0) / lf + ff, pg = s.xz * vec2(0.5, 1.0) / (2.0 * lf) + ff;
    float fk = smoothstep(1.0, 0.3, foot / lf);
    vec2 fv = vec2(vnoise(pf), vnoise(pf + 31.0));
    if (lw > 0.0) fv = mix(fv, vec2(vnoise(pg), vnoise(pg + 31.0)), lw);
    vec3 rg = normalize(r + vec3(fv.x - 0.5, 0.0, fv.y - 0.5) * (0.5 + 0.5 * fk) * 0.34 * smoothstep(0.05, 0.6, uRippleS));
    float g = dot(rg, uSunDir);
    float sp = smoothstep(0.9925, 0.998, g) * 0.8 * (1.0 - uRush) + smoothstep(0.9, 1.0, g) * 0.14;
    col += (uSunC * 0.5 + uSunGlow) * sp * (0.25 + 0.75 * smoothstep(0.85, 0.35, cosi)) * (1.0 - 0.35 * uNight);
    return col;
}
// The light's net (toon caustics): cells drifting, their edges bright.
float caustics(vec2 p, float t) {
    p += 0.7 * vec2(vnoise(p * 0.8 + t * 0.21), vnoise(p * 0.8 + 9.0 - t * 0.17));
    if (uLite < 0.5) p += 0.16 * vec2(vnoise(p * 2.9 - t * 0.4), vnoise(p * 2.9 + 21.0 + t * 0.4));
    vec2 ci = floor(p), f = fract(p);
    float d1 = 9.0, d2 = 9.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(x, y);
            vec2 h = hash2(ci + g);
            vec2 o = g + 0.5 + 0.38 * sin(t * (0.7 + 0.6 * h.yx) + h * 6.283) - f;
            float dd = dot(o, o);
            if (dd < d1) { d2 = d1; d1 = dd; } else d2 = min(d2, dd);
        }
    return sqrt(d2) - sqrt(d1);
}
// Inside the medium, along d: the deep under, the light over, slow shafts from where the sun is, the surface from below.
vec3 medium(vec3 d) {
    float u = dot(d, uStN);
    vec3 c = mix(uMedB, uMedA, smoothstep(-0.7, 0.75, u));
    vec3 S = normalize(uSunDir * 0.6 + uStN * 0.8);
    vec3 x = normalize(cross(S, abs(S.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0))), y = cross(S, x);
    float ph = atan(dot(d, x), dot(d, y)), th = acos(clamp(dot(d, S), -1.0, 1.0));
    float beam = vnoise(vec2(ph * 6.0 + 40.0, uTime * 0.13)) * vnoise(vec2(ph * 15.0 + 80.0, uTime * 0.2 + 7.0));
    vec3 lc = uMedA * 1.6 + uSunGlow * 0.12;
    c += lc * (smoothstep(0.12, 0.6, beam) * exp(-th * 1.1) * 0.9 + exp(-th * 2.2) * 0.35);
    if (u > 0.03) {
        vec3 q = (d / u - uStN) * uEyeZ;
        vec2 p = vec2(dot(q, uCamRL), dot(q, cross(uStN, uCamRL)));
        float cn = caustics(p * 1.7, uFlowT * 2.2);
        float far = exp(-length(p) * 0.3);
        c += lc * (smoothstep(0.16, 0.0, cn) * 0.7 + smoothstep(0.7, 0.0, cn) * 0.35) * far * smoothstep(0.03, 0.2, u);
        c += (uMidC * 0.35 + uSunC * 0.2) * smoothstep(0.6, 0.78, u) * 0.5;
    }
    return c;
}
// The height above the sea (the planet's curve, locally): the creature cruises kilometers out to sea.
float seaH(vec3 p) { return p.y + dot(p.xz, p.xz) / 1.2742e7; }
// A point under the water (below the sea) seen from above: absorbed along its path in the water, then the surface
// (softly: the creature there stays clear).
vec3 underWater(vec3 col, vec3 wp, float foot) {
    float he = seaH(uEye), hp = seaH(wp);
    if (he <= 0.0 || hp >= 0.0) return col;
    vec3 d = wp - uEye;
    float t0 = he / max(he - hp, 1e-6);
    vec3 s = uEye + d * t0;
    float path = min(length(d) * (1.0 - t0), -hp * 2.4);   // (a grazing look does not lose it)
    float k = path * uWaterK;
    col = mix(col, col * uWaterC, 1.0 - exp(-k * 2.0));
    col = mix(mix(uDeepC, uShallowC, 0.55 * exp(-k)), col, exp(-k * 0.42));
    return mix(col, waterSurface(col, s, normalize(d), foot), 0.14);
}
)";

inline const char* GEO_GLSL = R"(
uniform float uCoastX, uHeadZ;    // the coast's line (x, meters) and the headland's place along it
// The local geography (the same functions as swgeo:: in skywhale.cpp): the pond, the river, the sea.
float pondR(vec2 q) { float a = atan(q.y, q.x); return 2.4 * (1.0 + 0.07 * sin(3.0 * a + 0.5) + 0.04 * sin(5.0 * a + 2.0)); }
float riverZ(float x) { return 0.16 * x * sin(0.95 * log(x + 4.0) + 0.6) * (1.0 - smoothstep(uCoastX * 0.6, uCoastX * 1.6, x)); }
float riverHW(float x) { return 0.55 + 0.17 * x + 0.85 * exp(-x / 6.0); }
float coastX(float z) { return uCoastX + 14.0 * sin(z / 37.0) + 6.0 * sin(z / 11.0 + 1.0) + 70.0 * exp(-sq((z - uHeadZ) / 30.0)); }
// signed distance to the shore (meters, positive in the water), the water's depth, how calm it is
float waterE(vec2 q, out float depth, out float calm) {
    float ep = pondR(q) - length(q);
    float x = max(q.x, 0.0);
    float hw = riverHW(x);
    float er = q.x > 1.0 ? hw - abs(q.y - riverZ(x)) : -1e9;
    float es = q.x - coastX(q.y);
    float e = max(ep, max(er, es));
    depth = 0.0;
    calm = 0.0;
    if (ep > 0.0) { depth = 0.12 + 0.5 * smoothstep(0.0, 1.4, ep); calm = 1.0; }
    if (er > 0.0) { depth = max(depth, 0.08 + hw * 0.35 * smoothstep(0.0, hw * 0.7, er)); calm = max(calm, smoothstep(hw * 0.25, 0.0, er) * smoothstep(60.0, 5.0, x)); }
    if (es > 0.0) depth = max(depth, 0.3 + es * 0.4);
    return e;
}
)";

// ---------------------------------------------------------------- the sky, the planet, the water, space
// Per pixel: the planet (a sphere under the pond: the pond, the river, the sea and their banks at local scale, continents
// and oceans farther), its atmosphere, the painted sky, the sun, the aurora, space. Under the lens' waterline, the medium
// THE LEAP dives in. Writes its depth (the water's floor, the land, the pads). Alpha: where the stars may shine.
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan;
uniform mat4 uVP;
uniform float uDiscK, uPix, uSunSize, uStars, uHills, uDeep, uGlow, uSpaceK, uAurora;
uniform vec3 uSpaceC, uNebulaC, uNebula2C, uAuroraC, uAurora2C;
uniform vec3 uCloudLitS, uCloudShadeS, uTreeShS;
uniform vec3 uGroundA, uGroundB, uOceanC, uLandC, uDesertC, uFlowerC, uSandC, uPadC, uLotusC;
uniform vec4 uMoon;               // center (meters), radius
uniform vec3 uGalaxyDir;
uniform vec3 uWhaleA, uWhaleB;    // the creature's snout and tail (meters)
uniform float uWhaleW, uWakeK, uShadowK, uFoamBody;
uniform vec4 uSplash;             // a breach's splash: center, age (seconds)
uniform vec4 uLant[6];            // floating lanterns: position, light
uniform vec3 uLantC;
const float R = 6.371e6;
vec3 rayDir(vec2 uv) { return normalize(uLook + uCamR * (uv.x * 2.0 - 1.0) * uTan.x + uCamU * (uv.y * 2.0 - 1.0) * uTan.y); }
void basis(vec3 a, out vec3 x, out vec3 y) {
    x = normalize(cross(a, abs(a.y) < 0.95 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    y = cross(x, a);
}
// The continents' finer outline (their coasts, bays, islands), each octave as soon as a pixel resolves it.
float contDetail(vec3 n, float foot) {
    float v = 0.0, f = 41.6, amp = 0.075;
    for (int i = 0; i < 5; i++) {
        float sz = R / f;
        float k = smoothstep(sz * 0.5, sz * 0.15, foot);
        if (k <= 0.0) break;
        v += (vnoise3(n * f + float(i) * 4.7) - 0.5) * amp * k;
        f *= 2.0;
        amp *= 0.62;
    }
    return v;
}
// The mountain ranges seen from high up: ridged, in belts, their octaves as the pixel resolves them.
float ranges(vec3 n, float foot) {
    float belt = smoothstep(0.5, 0.68, vnoise3(n * 9.0 + 21.0));
    float h = 0.0, f = 45.0, amp = 1.0;
    for (int i = 0; i < 4; i++) {
        float sz = R / f;
        float k = smoothstep(sz * 0.6, sz * 0.15, foot);
        if (k <= 0.0) break;
        h += pow(1.0 - abs(vnoise3(n * f + float(i) * 9.1) * 2.0 - 1.0), 2.0) * amp * k;
        f *= 2.1;
        amp *= 0.5;
    }
    return h * belt;
}
// The ground's color at p (n: the planet's normal there, t: the distance, foot: a pixel's size there).
vec3 landColor(vec3 p, vec3 n, float t, float foot, float e) {
    float c0 = fbm3x(n * 2.6 + 11.0);
    vec3 land = mix(uLandC, uDesertC, smoothstep(0.52, 0.62, fbm3x(n * 5.0 + 3.0)) * 0.6);
    land *= mix(1.0, 0.62, smoothstep(0.55, 0.7, fbm3(n * 14.0 + 7.0)));   // forests
    // seen from high up (orbit): the regions' finer mosaic (forests, plains, dry lands) at every scale a pixel
    // resolves, crisp; the mountain ranges in relief under the sun, their snow (none near: the meadows have it all)
    float farL = smoothstep(1.0e5, 6.0e5, length(p.xz));
    if (farL > 0.0 && foot > 30.0) {
        float m = 0.0, f = 30.0, amp = 0.5;
        for (int i = 0; i < 5; i++) {
            float sz = R / f;
            float k = smoothstep(sz * 0.6, sz * 0.15, foot);
            if (k <= 0.0) break;
            m += (vnoise3(n * f + float(i) * 7.3 + 40.0) - 0.5) * amp * k;
            f *= 2.2;
            amp *= 0.6;
        }
        float dw = max(foot / 6.0e5, 0.02);
        vec3 mos = land;
        mos = mix(mos, land * vec3(0.62, 0.78, 0.6), smoothstep(0.02 - dw, 0.02 + dw, m) * 0.85);          // forest
        mos = mix(mos, mix(land, uDesertC, 0.75) * 1.08, smoothstep(-0.12 + dw, -0.12 - dw, m) * 0.8);   // dry plains
        mos *= 1.0 + 0.5 * (vnoise3(n * 700.0) - 0.5) * smoothstep(9000.0, 2500.0, foot);               // fields
        // the ranges: lit on their sunward slopes, shaded beyond, snow on the high ridges
        vec3 sT = uSunDir - n * dot(uSunDir, n);
        float ep = max(foot * 1.5, 2000.0) / R;
        float h0 = ranges(n, foot);
        float h1 = ranges(normalize(n + normalize(sT + 1e-6) * ep), foot);
        float sl = (h0 - h1) / (ep * R) * 15000.0;
        vec3 rock = mix(land, vec3(0.5, 0.44, 0.4), 0.55);
        mos = mix(mos, rock, smoothstep(0.25, 0.6, h0));
        mos *= clamp(1.0 + sl * 0.9, 0.55, 1.35);
        mos = mix(mos, vec3(0.95, 0.96, 1.0) * clamp(1.0 + sl * 0.6, 0.7, 1.15), smoothstep(0.95, 1.05, h0) * 0.9);
        land = mix(land, mos, farL);
    }
    // the meadow's patches, crisp, at every scale the pixel resolves
    float v = 0.0;
    float sc = 1.4;
    for (int i = 0; i < 7; i++) {
        float k = smoothstep(sc * 0.6, sc * 0.12, foot);
        vec2 q = p.xz / sc + float(i) * 17.3;
        v += (vnoise(q) - 0.5) * k * (i < 2 ? 0.8 : 1.0);
        sc *= 7.0;
    }
    float tone = smoothstep(-0.03, 0.03, v);
    vec3 meadow = mix(uGroundB, uGroundA, tone);
    float kNear = 1.0 - smoothstep(6.0e3, 8.0e4, length(p.xz));
    // (the patches are mapped on the plane: none at the planet's scale, where they would streak)
    land = mix(land * mix(0.85, 1.12, mix(0.5, tone, 1.0 - smoothstep(1.0e5, 6.0e5, length(p.xz)))), meadow, kNear);
    // the shore: a band of sand and pebbles along the water
    float band = max(0.35, 0.05 * max(p.x, 4.0));
    float sand = smoothstep(-band - foot, -band * 0.6, e) * kNear;
    land = mix(land, uSandC * (0.9 + 0.2 * vnoise(p.xz / max(band * 0.3, foot * 2.0))), sand);
    // snow on the far mountains and the poles
    float snow = smoothstep(0.82, 0.9, abs(n.z) + 0.1 * fbm3(n * 9.0)) + smoothstep(0.68, 0.72, c0) * 0.8;
    land = mix(land, vec3(0.97, 0.98, 1.0), clamp(snow, 0.0, 1.0) * (1.0 - kNear));
    // flowers in the near grass
    if (foot < 0.02 && e < -0.4) {
        vec2 cell = floor(p.xz / 0.16);
        vec2 o = (cell + 0.25 + 0.5 * hash2(cell)) * 0.16;
        float h = hash(cell + 3.7);
        float fl = step(h, 0.05) * smoothstep(0.035, 0.022, length(p.xz - o));
        vec3 fc = h < 0.02 ? vec3(1.0, 0.95, 0.4) : h < 0.035 ? uFlowerC : vec3(1.0);
        land = mix(land, fc, fl * smoothstep(0.02, 0.008, foot));
    }
    return land;
}
// A lily pad at q (cells of 0.3 m): its cover; rr: the distance from its middle (in radii), ang: round it, id: its hash
float lilyPad(vec2 q, out float rr, out float ang, out float id) {
    vec2 ci = floor(q);
    vec2 o = ci + 0.36 + 0.28 * hash2(ci + 1.3) + 0.012 * vec2(sin(uTime * 0.5 + ci.x * 2.0), cos(uTime * 0.43 + ci.y * 3.0));
    float hpad = hash(ci + 8.1);
    float rp = 0.2 + 0.14 * hash(ci + 3.3);
    // (fewer on the koi's round: it stays in sight)
    vec2 cw = o * 0.3 - vec2(-0.3, 0.1);
    float lane = smoothstep(0.42, 0.2, abs(length(cw) - 0.95));
    vec2 f = q - o;
    rr = length(f) / rp;
    float a0 = hash(ci + 4.4) * 6.283;
    ang = mod(atan(f.y, f.x) - a0 + 3.14159, 6.28318) - 3.14159;
    id = hash(ci + 6.6);
    if (hpad > mix(0.55, 0.1, lane)) { rr = 9.0; return 0.0; }
    float w = fwidth(rr) + 0.01;
    // (its notch, its edge softly waved)
    float ed = 1.0 + 0.025 * sin(ang * 7.0 + a0 * 3.0);
    return smoothstep(ed, ed - w * 1.5, rr) * smoothstep(0.02, 0.02 + w * 1.5, abs(ang) * rr - 0.16 * rr * rr);
}
// the shallow floor: sand and weed in broad soft tones, rounded pebbles here and there, the light's net, the
// shadows of the pads and of the creature
vec3 floorColor(vec3 fp, float foot, float depth) {
    float t1 = vnoise(fp.xz / 0.55 + 3.0) + 0.5 * vnoise(fp.xz / 0.21 + 8.0);
    vec3 c = mix(mix(uSandC * 0.75, uShallowC * 1.3, 0.55), mix(uSandC, uShallowC * 1.6, 0.25), smoothstep(0.5, 1.0, t1));
    c = mix(c, uPadC * 0.35 + uShallowC * 0.5, smoothstep(0.62, 0.3, t1) * 0.75);
    vec2 q = fp.xz / 0.13;
    vec2 ci = floor(q);
    float h = hash(ci + 2.0);
    vec2 f = fract(q) - 0.5 - (hash2(ci) - 0.5) * 0.35;
    float el = length(f * vec2(1.0, 1.25 + 0.3 * h)) / (0.2 + 0.2 * hash(ci + 7.0));
    float on = step(0.72, h) * smoothstep(0.05, 0.012, foot);
    vec3 st = mix(uSandC * 0.62, vec3(0.62, 0.6, 0.64), hash(ci + 5.0)) * mix(0.75, 1.15, smoothstep(0.5, -0.6, dot(f, vec2(0.6, -0.8)) / 0.3));
    c *= 1.0 - 0.3 * on * smoothstep(1.5, 0.9, el);
    c = mix(c, st, on * smoothstep(1.0, 0.86, el));
    // the light's net
    float cw, cs = level(max(0.26, uRippleS * 1.6), cw);
    float ck = smoothstep(0.22 * cs, 0.04 * cs, foot);
    if (ck > 0.0) {
        float cn = caustics(fp.xz / cs, uFlowT * 1.6);
        if (cw > 0.0) cn = mix(cn, caustics(fp.xz / (cs * 2.0), uFlowT * 1.6), cw);
        float net = smoothstep(0.12, 0.0, cn) * 1.0 + smoothstep(0.6, 0.0, cn) * 0.4;
        net *= 0.1 + 1.0 * smoothstep(0.3, 0.8, vnoise(fp.xz / (cs * 3.4) + uFlowT * 0.3)) * (0.5 + 0.7 * vnoise(fp.xz / (cs * 0.8) - uFlowT * 0.4));
        c += (uSunC * 0.55 + uShallowC * 0.4) * net * 0.95 * ck * (1.0 - uNight * 0.35);
        c += uWGlowC * net * whaleLight(fp - uEye) * 1.2;
    }
    // the pads' shadows, cast by the light
    vec2 sh = -uSunDir.xz / max(uSunDir.y, 0.35) * depth * 0.5;
    if (foot < 0.03 && uLite < 0.5) {
        float rr, an, id;
        float ps = lilyPad((fp.xz - sh) / 0.3, rr, an, id);
        c *= 1.0 - 0.38 * smoothstep(1.3, 0.6, rr) * step(rr, 8.0);
    }
    // the creature's shadow, under it
    if (uShadowK > 0.0) {
        vec2 a = uWhaleA.xz - sh * 0.4, b = uWhaleB.xz - sh * 0.4, pq = fp.xz - b, ab = a - b;
        float h = clamp(dot(pq, ab) / max(dot(ab, ab), 1e-6), 0.0, 1.0);
        float dd = length(pq - ab * h);
        float w = uWhaleW * (0.35 + 0.65 * sin(3.14159 * clamp(1.0 - h * 0.9, 0.0, 1.0)));
        c *= 1.0 - 0.5 * uShadowK * smoothstep(w * 1.9, w * 0.5, dd);
    }
    return c;
}
// A bank of cumulus at q (azimuth, elevation; radians), layer i: circles heaped on one another, three sizes. x: its
// cover, y: the height in the heap, zw: the circle's relief there.
vec4 cumulus(vec2 q, int i) {
    float W = i == 0 ? 0.26 : 0.15, H = (i == 0 ? 0.2 : 0.1) * (1.0 - 0.3 * uNight);
    vec2 wob = vec2(vnoise(q * 34.0 + 3.0), vnoise(q * 34.0 + 47.0)) - 0.5;
    q += wob * 0.012 + (vec2(vnoise(q * 90.0), vnoise(q * 90.0 + 21.0)) - 0.5) * 0.004;
    float best = 0.0, br = 1.0;
    vec4 o = vec4(0.0);
    for (int k = 0; k < 3; k++) {
        float w = W * (k == 0 ? 0.8 : k == 1 ? 0.48 : 0.27);
)"
R"(        float c0 = floor(q.x / w);
        for (int j = -1; j <= 1; j++) {
            float id = c0 + float(j);
            vec2 h = hash2(vec2(id, 7.0 + float(k) * 5.0 + float(i) * 23.0));
            float cx = (id + 0.5 + (h.x - 0.5) * 0.7) * w;
            float env = smoothstep(0.42, 0.85, vnoise(vec2(cx / W * 0.55, 3.0 + float(i) * 9.0)));
            if (env <= 0.02) continue;
            float r = w * (0.5 + 0.35 * h.y) * (0.45 + 0.55 * env);
            float cy = H * env * (k == 0 ? 0.25 + 0.3 * h.y : k == 1 ? 0.35 + 0.5 * h.x : 0.5 + 0.55 * h.y);
            vec2 v = (q - vec2(cx, cy)) / r;
            float s = 1.0 - length(v);
            if (s > best) { best = s; br = r; o = vec4(1.0, q.y / (H * env + 0.02), v); }
        }
    }
    o.x = smoothstep(0.0, (uPix * 1.4 + 0.0012) / br, best);
    return o;
}
// The sky along d (the atmosphere along the ray, its lowest point; space beyond; the aurora, the limb, far hills).
vec3 skyColor(vec3 d, float b, float disc, float alt, vec3 up, inout float stars) {
    vec3 col;
    vec2 song = uSong.w > 0.0 ? songAt(songMd(d)) : vec2(0.0);
    stars = 1.0;
    // ---- the sky: the atmosphere along the ray (its lowest point), space beyond
    float hc = b < 0.0 ? -disc / (sqrt(R * R - disc) + R) : alt;
    float air = exp(-hc / 18000.0);
    float dip = atan(sqrt(alt * (2.0 * R + alt)), R);
    float el = asin(clamp(dot(d, up), -1.0, 1.0)) + dip;   // above the limb
    vec3 zen = mix(uZenithC, uZenithC * vec3(0.25, 0.3, 0.55), smoothstep(2000.0, 30000.0, alt));
    float sdk = dot(d, uSunDir);
    vec3 sky = skyGrad(el, sdk);
    sky = mix(sky, zen, smoothstep(2000.0, 30000.0, alt) * smoothstep(0.1, 0.8, el));
    float az2 = atan(d.x, d.z);
    // painted skies: long high veils of cloud, lit from under; banks of cumulus far along the horizon, layer over
    // layer, their heads lit on the sun's side, their feet in the haze (seen from the ground and the first air)
    float low = 1.0 - smoothstep(2500.0, 9000.0, alt);
    if (low > 0.0 && el > -0.01 && el < 1.1) {
        float drift = uTime * 0.0012;
        vec2 cq = vec2(az2 * 1.6 + drift + el * 1.1, el * 7.0 - az2 * 0.9);
        float cw = fbm(cq * vec2(0.8, 0.5) + 2.0);
        float ci = fbm(cq + vec2(cw * 1.6, cw * 0.7));
        float cm = smoothstep(0.47, 0.78, ci) * smoothstep(0.1, 0.24, el) * smoothstep(1.0, 0.45, el);
        vec3 cc = mix(uMidC * 1.1 + uHazeC * 0.25, uSunGlow * 0.55 + uSunC * 0.5, smoothstep(0.42, 0.0, el) * 0.6 + 0.4 * pow(max(sdk, 0.0), 2.0));
        sky = mix(sky, cc, cm * 0.5 * low * (1.0 - 0.45 * uNight));
        if (el < 0.36) for (int i = uLite > 0.5 ? 1 : 0; i < 2; i++) {
            vec4 cb = cumulus(vec2(az2 + drift * (1.0 + float(i)), el), i);
            cb.x *= 1.0 - 0.8 * song.x;   // (the song opens the clouds)
            if (cb.x <= 0.0) continue;
            // round heads in the light of the sun's side, their feet in the haze
            vec2 toS = normalize(vec2(sin(atan(uSunDir.x, uSunDir.z) - az2), max(uSunDir.y - d.y, 0.0) * 1.2 + 0.55));
            float li = smoothstep(-0.95, 0.8, dot(cb.zw, toS) + 0.35 * cb.w + (cb.y - 0.4) * 0.5);
            vec3 shd = mix(uCloudShadeS, uMidC, 0.45);
            vec3 cl = mix(shd, uCloudLitS, li * (0.7 + 0.3 * max(sdk, 0.0)));
            cl += uSunGlow * smoothstep(0.75, 1.0, length(cb.zw)) * (0.06 + 0.45 * pow(max(sdk, 0.0), 6.0));
            cl = mix(cl, sky, clamp(smoothstep(0.1, 0.0, el) * 0.75 + (i == 0 ? 0.32 : 0.1), 0.0, 1.0));
            sky = mix(sky, cl, cb.x * low * (1.0 - 0.3 * uNight));
            stars *= 1.0 - cb.x * low;
        }
    }
    float a = clamp(pow(air, 0.55) * 1.15, 0.0, 1.0);
    vec3 sp = uSpaceC;
    float az = atan(d.x, d.z);
    float nb = fbm3(d * 2.2 + 4.0);
    float neb = smoothstep(0.45, 0.8, nb) * (0.35 + 0.65 * smoothstep(0.3, 0.9, fbm3(d * 5.0 + 1.0)));
    sp += mix(uNebulaC, uNebula2C, fbm3(d * 3.7 + 9.0)) * neb * (0.08 + 0.5 * uDeep);
    if (uDeep > 0.0) {
        vec3 bx, by;
        basis(uGalaxyDir, bx, by);
        vec2 g = vec2(dot(d, bx), dot(d, by)) / 0.22;
        if (dot(d, uGalaxyDir) > 0.0) {
            vec2 gq = vec2(g.x * 0.9 + g.y * 0.43, (-g.x * 0.43 + g.y * 0.9) / 0.45);
            float gr = length(gq), ga = atan(gq.y, gq.x);
            float arms = 0.5 + 0.5 * cos(2.0 * (ga - log(gr + 0.05) * 2.6));
            float gb = exp(-gr * 2.6) * (0.35 + 0.65 * arms * smoothstep(0.0, 0.25, gr)) + exp(-gr * 14.0) * 1.2;
            gb *= 0.75 + 0.5 * vnoise(gq * 14.0);
            sp += mix(uNebula2C * 1.3, vec3(1.0, 0.92, 0.8), exp(-gr * 5.0)) * gb * uDeep * 0.9;
        }
    }
    col = mix(sp, sky, a);
    if (uSong.x > 0.0) { col = songNight(col, uSong.x); }
    float auK = uAurora + song.x * 1.9 + song.y * 0.9;
    // the polar aurora, in curtains over the sky (the aurora variant; under the song, everywhere, up to the zenith)
    if (auK > 0.0 && el > 0.0) {
        float x = az * 2.2 + 0.5 * sin(az * 3.0 + uTime * 0.05);
        float curtain = smoothstep(0.25, 0.75, fbm(vec2(x * 1.3, uTime * 0.03))) ;
        float rays = 0.55 + 0.45 * vnoise(vec2(az * 70.0, uTime * 0.25));
        float h = (el - 0.06 - 0.08 * fbm(vec2(x * 2.0, 1.0))) / mix(0.45, 0.85, song.x);
        float body = smoothstep(0.0, 0.06, h) * exp(-max(h, 0.0) * 2.4);
        vec3 ac = mix(uAuroraC, uAurora2C, smoothstep(0.1, 0.9, h));
        col += ac * body * mix(curtain, 0.35 + 0.65 * curtain, song.x) * rays * (uAurora * a + auK - uAurora) * 0.9;
        col += uSongC2 * song.y * 0.12;
        stars *= 1.0 - 0.6 * body * curtain;
    }
    // the limb, glowing (seen from high up)
    float limb = exp(-hc / 6000.0) * smoothstep(3000.0, 60000.0, alt) * step(0.0, -b + 0.0);
    col += uHorizonC * limb * 0.7;
    stars *= mix((uStars + (1.0 - a)) * (1.0 - a * 0.85), 1.0, uSong.x * 0.85);
    // far hills along the horizon, on the land's side (seen from near the ground)
    if (uHills > 0.0) {
        float side = smoothstep(0.55, -0.1, d.x);
        float h1 = 0.012 + 0.022 * fbm(vec2(az * 2.6, 1.0)) + 0.012 * fbm(vec2(az * 9.0, 7.0));
        float h2 = 0.004 + 0.016 * fbm(vec2(az * 4.3 + 9.0, 3.0)) + 0.006 * fbm(vec2(az * 17.0, 2.0));
        float aa = uPix * 1.2;
        float m1 = smoothstep(h1 + aa, h1 - aa, el) * uHills * side, m2 = smoothstep(h2 + aa, h2 - aa, el) * uHills * side;
        vec3 far = mix(mix(uHazeC, uMidC, 0.4), uGroundB * 0.7 + uZenithC * 0.3, 0.32);
        vec3 near = mix(mix(uHazeC, uMidC, 0.3), uGroundB, 0.55);
        col = mix(col, songNight(far, uSong.x), m1);
        col = mix(col, songNight(near, uSong.x), m2);
        stars *= 1.0 - max(m1, m2);
    }
    return col;
}
void main() {
    vec3 d = rayDir(vUv);
    if (lensUnder(gl_FragCoord.xy)) {
        vec3 mc = medium(d);
        // (the waterline itself: a fine bright lip)
        gl_FragDepth = 1.0;
        frag = vec4(mix(mc, uBridgeCol, uBridge), 0.0);
        return;
    }
    vec3 oc = vec3(uEye.x, uEye.y + R, uEye.z);
)"
R"(    float c0 = max(dot(uEye.xz, uEye.xz) + uEye.y * (uEye.y + 2.0 * R), 1.0);   // |oc|^2 - R^2, without cancellation
    float alt = c0 / (sqrt(c0 + R * R) + R);
    vec3 up = normalize(oc);
    float b = dot(d, oc);
    float disc = b * b - c0;
    vec3 col;
    float stars = 0.0;
    float depth = 1.0;
    bool hit = false;
#ifdef LIMB_ONCE
    float limb = 0.0;
#endif
    float sd = dot(d, uSunDir);
    if (disc > 0.0 && b < 0.0) {
        // ---- the planet
        hit = true;
        float t = c0 / (-b + sqrt(disc));
        vec3 p = uEye + d * t;
        vec3 n = normalize(oc + d * t);
        float foot = t * uPix;
        float ndl = dot(n, uSunDir);
        float lit = smoothstep(-0.08, 0.12, ndl);
        float band = smoothstep(-0.05, 0.03, ndl) * 0.55 + smoothstep(0.35, 0.45, ndl) * 0.45;
        vec3 light = mix(uShadowC, uSunC, band);
        // land or water: the local geography near the pond, the continents farther
        float dist0 = length(p.xz);
        float kLocal = 1.0 - smoothstep(3.0e4, 8.0e4, dist0);
        float wdepth, calm;
        float e = waterE(p.xz, wdepth, calm);
        // the sea east of the pond, on the continents' scale: its shore runs straight by the pond only, then wanders by
        // gulfs and capes, more and more with the distance (straight, it cut a continent as with a ruler on the globe)
        float wander = smoothstep(1.0e5, 1.2e6, dist0);
        float east = p.x - uCoastX + wander * ((vnoise3(n * 5.0 + 3.7) - 0.5) * 3.2e6 + (vnoise3(n * 13.0 + 8.1) - 0.5) * 1.1e6
                                                      + (vnoise3(n * 31.0 + 1.9) - 0.5) * 6.0e5 + (vnoise3(n * 70.0 + 5.3) - 0.5) * 3.5e5);
        float shoreW = mix(2.0e5, 6.0e5, wander);
        float cont = fbm3x(n * 2.6 + 11.0) - 0.75 * smoothstep(-shoreW, shoreW, east) * (1.0 - smoothstep(1.2e6, 3.4e6, dist0));
        // (the far coasts' finer outline; none around the pond, its own geography)
        cont += contDetail(n, foot) * smoothstep(1.0e5, 6.0e5, dist0);
        float cw = max(foot / 3.0e6, 0.004);
        float wFar = 1.0 - smoothstep(0.47 - cw, 0.47 + cw, cont);
        float aa = max(foot * 0.7, 1e-4);
        float water = mix(wFar, smoothstep(-aa, aa, e), kLocal);
        vec3 land = landColor(p, n, t, foot, mix(-1e3, e, kLocal)) * light;
        vec3 wcol, songGl = vec3(0.0);
        vec3 fp = p;
        {
            // under the water: the shallow floor (pebbles, caustics, shadow), the deep; then the surface
            float dep = mix(1e5, max(wdepth, 0.02), kLocal);
            float cosv = max(-dot(d, n), 0.03);
            fp = p + d * (dep / cosv);
            vec3 fl = floorColor(fp, foot / cosv, dep) * mix(light, vec3(dot(light, vec3(0.33))) + 0.25, 0.35);
            float path = dep / cosv;
            float wk = uWaterK * (kLocal > 0.0 ? 1.0 : 1.0);
            // (the lit water over the floor, then the deep)
            vec3 wbody = mix(uShallowC, uDeepC, smoothstep(0.3, 5.0, path * wk)) * mix(vec3(0.95), uSunC, 0.4);
            // slow shafts of light through it
            vec2 sdr = normalize(uSunDir.xz + 1e-4);
            float across = dot(p.xz, vec2(-sdr.y, sdr.x)) / 1.1, alongS = dot(p.xz, sdr) / 7.0;
            float sh1 = vnoise(vec2(across + uTime * 0.05, alongS - uTime * 0.03)) * vnoise(vec2(across * 2.3 - uTime * 0.07, alongS * 1.7 + 4.0));
            wbody += uShallowC * smoothstep(0.22, 0.62, sh1) * 0.55 * smoothstep(1.2, 0.1, foot / max(uRippleS * 2.0, 1e-3)) * (1.0 - smoothstep(0.4, 1.4, uRippleS));
            wbody += uWGlowC * whaleLight(p - uEye) * 0.26;
            vec3 under = mix(wbody, fl * mix(vec3(1.0), uWaterC, 1.0 - exp(-path * wk * 1.5)), exp(-path * wk * 0.72));
            // far: the ocean seen from high up (its own blue, the glint)
            float hi = smoothstep(800.0, 2.0e4, alt);
            vec3 ocean = mix(uOceanC, uOceanC * vec3(0.55, 0.75, 1.0), smoothstep(0.47, 0.3, cont));
            // the shelves along the coasts, paler, turquoise
            ocean = mix(ocean, uOceanC * vec3(1.05, 1.35, 1.25) + vec3(0.0, 0.03, 0.03), smoothstep(0.43, 0.465, cont) * 0.7 * smoothstep(1.0e5, 6.0e5, dist0));
            ocean *= light;
            ocean = mix(ocean, ocean * vec3(0.7, 1.15, 1.1) + vec3(0.0, 0.03, 0.03), smoothstep(-200.0, 0.0, -(p.x - coastX(p.z)) - 300.0) * kLocal);
            vec2 gSong = uSong.w > 0.0 ? songAt(songM(p - uEye)) : vec2(0.0);
            if (gSong.x + gSong.y > 0.0) {
                float vs = uWhaleR.w * 0.32, vk = smoothstep(0.35 * vs, 0.05 * vs, foot);
                float vw, vl = level(vs, vw);
                float vn = 0.3;
                if (vk > 0.0) {
                    float c1 = vw < 1.0 ? caustics(p.xz / vl, uTime * 0.5) : 0.0;
                    if (vw > 0.0) c1 = mix(c1, caustics(p.xz / (vl * 2.0), uTime * 0.5), vw);
                    vn = mix(0.3, smoothstep(0.13, 0.0, c1) + smoothstep(0.65, 0.0, c1) * 0.45, vk);
                }
                vec3 gc = mix(uSongC, uSongC2, smoothstep(0.35, 0.65, vnoise(p.xz / (vl * 4.0))));
                songGl = gc * vn * (gSong.x * 0.55 + gSong.y * 1.2) + gc * (gSong.x * 0.07 + gSong.y * 0.25);
                float gz = pow(1.0 - abs(d.y), 4.0);
                songGl = songGl * (1.0 - 0.7 * gz) + mix(uSongC, uSongC2, 0.35 + 0.3 * sin(d.x * 9.0)) * gz * (gSong.x * 0.4 + gSong.y * 0.3) * (0.5 + 0.7 * vnoise(vec2(atan(d.x, d.z) * 9.0, p.z / (vl * 2.0) + uTime * 0.2)));
            }
            wcol = waterSurface(under, p, d, foot);
            // the far bank's trees, in the river's mirror
            if (p.x > 1.5 && p.x < uCoastX * 0.9 && e > 0.0 && kLocal > 0.5 && foot < 0.5) {
                float gz = 1.0 - max(-d.y, 0.0);
                float hw = riverHW(p.x);
                float dirz = sign(d.z);
                float toB = max(hw - dirz * (p.z - riverZ(p.x)), 0.0) / max(abs(d.z), 0.2);
                float hr = toB * (-d.y) / max(length(d.xz), 0.1);           // the mirrored ray's height at the bank
                float th = (0.6 + 0.3 * hw) * (0.6 + 1.1 * vnoise(vec2((p.x + d.x * toB) * 1.1 / (0.6 + 0.2 * hw) + 0.35 * vnoise(p.xz * 2.5 + uFlowT), 3.0)));
                float mr = smoothstep(th, th * 0.55, hr) * smoothstep(0.35, 0.75, gz) * 0.62 * smoothstep(uCoastX * 0.85, uCoastX * 0.4, p.x);
                wcol = mix(wcol, mix(uTreeShS, uDeepC, 0.35) * (light * 0.6 + 0.4), mr);
            }
            wcol = mix(wcol, ocean + uSunGlow * pow(max(dot(reflect(d, n), uSunDir), 0.0), 40.0) * 0.6 * lit, hi);
            // floating lanterns: their light on the water, in long reflections
            for (int i = 0; i < 6; i++) {
                if (uLant[i].w <= 0.0) continue;
                vec3 m = vec3(uLant[i].x, -uLant[i].y, uLant[i].z);
                vec3 lv = m - uEye;
                float tq = uEye.y / max(uEye.y - m.y, 1e-4);
                vec3 Q = uEye + lv * tq;
                vec2 dq = p.xz - Q.xz;
                vec2 ax = normalize(Q.xz - uEye.xz + 1e-5);
                float al = dot(dq, ax), pe = dot(dq, vec2(-ax.y, ax.x));
                float r = 0.06 + 0.02 * vnoise(vec2(al * 30.0, uTime * 2.0));
                wcol += uLantC * uLant[i].w * exp(-sq(pe / (r * 0.6)) - sq(al / (r * 4.0))) * 0.45;
                wcol += uLantC * uLant[i].w * exp(-dot(p.xz - uLant[i].xz, p.xz - uLant[i].xz) / 0.03) * 0.2;
            }
            // foam: the wake of the creature (a V of crests and a broken trail), a breach's splash ring
            if (uWakeK > 0.0) {
                vec2 hd = normalize(uWhaleA.xz - uWhaleB.xz + 1e-6);
                vec2 rel = p.xz - uWhaleB.xz;
                float back = -dot(rel, hd), side = abs(dot(rel, vec2(-hd.y, hd.x)));
                float Lw = length(uWhaleA - uWhaleB);
                float trail = smoothstep(-0.1 * Lw, 0.2 * Lw, back) * smoothstep(5.0 * Lw, 1.0 * Lw, back);
                float bw = uWhaleW * 1.2 + back * 0.12;
                float fn = vnoise(rel / max(uWhaleW * 0.25, foot * 2.0) + vec2(uFlowT * 0.3, 0.0));
                float ff = fn + 0.25 * smoothstep(bw, 0.0, side);
                float fw = max(fwidth(ff), 0.025);
                float foam = smoothstep(bw, bw * 0.5, side) * smoothstep(0.575 - fw, 0.575 + fw, ff) * trail;
                // the Kelvin V, from the snout
                vec2 relA = p.xz - uWhaleA.xz;
                float bA = -dot(relA, hd), sA = abs(dot(relA, vec2(-hd.y, hd.x)));
                float vline = abs(sA - bA * 0.36) / max(uWhaleW * 0.25 + bA * 0.02, foot);
                foam = max(foam, smoothstep(1.0, 0.4, vline) * smoothstep(0.0, 0.2 * Lw, bA) * smoothstep(2.5 * Lw, 0.3 * Lw, bA) * smoothstep(0.475 - fw - 0.05, 0.475 + fw + 0.05, fn) * 0.3);
                // around the body where it meets the water
                vec2 ab = uWhaleA.xz - uWhaleB.xz, pq = p.xz - uWhaleB.xz;
                float hh = clamp(dot(pq, ab) / max(dot(ab, ab), 1e-6), 0.0, 1.0);
                float dd = length(pq - ab * hh);
                foam = max(foam, smoothstep(uWhaleW * 1.7, uWhaleW * 1.0, dd) * smoothstep(0.425 - fw - 0.05, 0.425 + fw + 0.05, fn) * 0.8 * uFoamBody);
                wcol = mix(wcol, vec3(1.0, 0.99, 0.97) * mix(light, vec3(1.0), 0.3), foam * uWakeK * 0.85);
            }
            if (uSplash.w >= 0.0 && uSplash.w < 6.0) {
                float rr = length(p.xz - uSplash.xz);
                float R0 = uWhaleW * (1.5 + uSplash.w * 2.2);
                float ring = smoothstep(uWhaleW * 0.5, 0.0, abs(rr - R0)) * smoothstep(6.0, 1.0, uSplash.w);
                float fn = vnoise(p.xz / max(uWhaleW * 0.2, foot * 2.0));
                wcol = mix(wcol, vec3(1.0) * mix(light, vec3(1.0), 0.3), ring * step(0.4, fn) * 0.8);
            }
        }
        col = mix(land, wcol, water);
        // lily pads on the calm water, a lotus here and there (they hide what swims under them)
        if (water > 0.5 && calm > 0.0 && foot < 0.03 && kLocal > 0.5) {
            float rr, ang, id;
            float pad = lilyPad(p.xz / 0.3, rr, ang, id) * smoothstep(0.12, 0.3, e) * step(0.25, calm);
            // the pad's soft contact with the water
            if (rr < 1.3) col *= 1.0 - 0.3 * smoothstep(1.3, 1.0, rr) * smoothstep(0.12, 0.3, e) * step(0.25, calm);
            if (pad > 0.01) {
                float vf = abs(fract(ang * 1.91 + 0.5) - 0.5) * rr / 1.91;
                float vein = smoothstep(0.02 + fwidth(vf), 0.0, vf) * smoothstep(0.05, 0.25, rr) * smoothstep(1.0, 0.7, rr);
                // a shallow dish: its middle deep, its rim turned to the light
                vec2 rd = vec2(cos(ang + 1.0), sin(ang + 1.0));
                float tilt = dot(rd, normalize(uSunDir.xz + 1e-4)) * smoothstep(0.3, 1.0, rr);
                vec3 pc = uPadC * mix(0.62, 1.05, smoothstep(0.0, 0.9, rr)) * (0.88 + 0.28 * id);
                pc = mix(pc, pc * vec3(1.35, 1.2, 0.7), smoothstep(0.4, 0.9, vnoise(p.xz * 9.0 + id * 40.0)) * 0.35);
                pc *= 1.0 + 0.26 * tilt;
                pc += (uPadC * 0.5 + 0.06) * vein * 0.5;
                pc = mix(pc, uPadC * 1.5 + uSunC * 0.14, smoothstep(0.9, 0.97, rr) * 0.7);
                // a lotus: three rows of pointed petals, pale at their tips, a gold heart
                if (id < 0.3) {
                    vec3 lc = vec3(0.0);
                    float lm = 0.0;
                    for (int i = 0; i < 3; i++) {
                        float fi = float(i);
                        float R0 = 0.66 - 0.17 * fi;
                        float pa = ang + fi * 0.35;
                        float sec = 6.28318 / (8.0 - fi);
                        float w = abs(mod(pa, sec) / sec - 0.5) * 2.0;           // 0 the petal's middle .. 1 its edge
                        float pr = R0 * (1.0 - 0.42 * pow(w, 1.7));
                        float fw = fwidth(rr) + 0.004;
                        float m = smoothstep(pr + fw, pr - fw, rr);
                        float k = clamp(rr / R0, 0.0, 1.0);
                        vec3 c = mix(uLotusC * 0.86, mix(uLotusC, vec3(1.0), 0.72), smoothstep(0.25, 1.0, k));
                        c *= mix(1.0, 0.8, smoothstep(0.45, 1.0, w)) * (0.9 + 0.08 * fi);
                        lc = mix(lc, c, m);
                        lm = max(lm, m);
                    }
                    lc = mix(lc, vec3(1.0, 0.8, 0.3), smoothstep(0.17, 0.11, rr));
                    pc = mix(pc * mix(1.0, 0.6, smoothstep(0.85, 0.5, rr)), lc * 1.08, lm);
                }
                col = mix(col, pc * mix(light, vec3(1.0), 0.15) + uWGlowC * whaleLight(p - uEye) * 0.12, pad);
                if (pad > 0.5) fp = p;
                songGl *= 1.0 - 0.9 * pad;
            }
        }
        // the night side: dark blue, the cities' lights
        float night = 1.0 - lit;
        col = mix(col, col * uShadowC * 0.3, night * smoothstep(1e4, 2e5, alt));
        if (foot > 800.0) {
            vec3 cn = n * 900.0;
            float city = step(0.78, vnoise3(cn)) * step(0.6, vnoise3(cn * 3.1 + 5.0)) * (1.0 - water);
            col += vec3(1.0, 0.8, 0.45) * city * night * smoothstep(1e5, 6e5, alt) * 0.9;
        }
        if (uSong.x > 0.0 || uSong.w > 0.0) {
            vec2 s = songAt(songM(p - uEye));
            col = songNight(col, uSong.x) + songGl * water;
            // the land: threads of light in its grass, over its plains
            float ls = max(uWhaleR.w * 0.25, foot * 6.0), lw, l0 = level(ls, lw);
            float th = dist0 < 1.0e5 ? abs(vnoise(p.xz / l0) - 0.5) : abs(vnoise3(n * (R / l0)) - 0.5);
            col += mix(uSongC, uSongC2, 0.3) * (1.0 - water) * (smoothstep(0.06, 0.0, th) * (s.x * 0.5 + s.y) + 0.04 * s.x);
            col += uSongC * s.y * 0.1;
        }
        // the air between: the aerial perspective, the limb's glow
)"
R"(        float od = 1.0e-5 * t * airDensity(alt, 0.0);
        vec3 hc = mix(mix(uHazeC, uZenithC, 0.3), uSunGlow, pow(max(sd, 0.0), 6.0) * 0.5);
        col = mix(songNight(hc, uSong.x) * mix(1.0, 0.25, night * smoothstep(1e4, 3e5, alt)), col, exp(-od));
        // depth: the floor under the water (so what swims there shows), else the surface
        vec3 dp = water > 0.5 ? fp : p;
        vec4 clip = uVP * vec4(dp - uEye, 1.0);
        depth = water > 0.5 && length(dp - uEye) > 5.0e4 ? 1.0 : clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
        // the limb antialiased: within a pixel and a half of it, toward the sky behind
        float gap = disc / (R + sqrt(max(R * R - disc, 0.0)));
        float wl = 1.0 - smoothstep(0.0, 1.6 * uPix * sqrt(max(c0, 1.0)), gap);
#ifdef LIMB_ONCE // (a light machine: the sky worked out in one place, below; twice over, a console's driver takes much longer)
        limb = wl;
    }
    if (!hit || limb > 0.002) {
        float st = 0.0;
        vec3 sky = skyColor(d, b, hit ? 0.0 : disc, alt, up, st);
        col = hit ? mix(col, sky, limb) : sky;
        if (!hit) stars = st;
    }
#else
        if (wl > 0.002) {
            float st = 0.0;
            col = mix(col, skyColor(d, b, 0.0, alt, up, st), wl);
        }
    } else {
        col = skyColor(d, b, disc, alt, up, stars);
    }
#endif
    // the sun, low and large, its light melting into the sky; at night a full moon in its halo
    {
        float ang = acos(clamp(sd, -1.0, 1.0));
        float aa = uPix * 1.2;
        {   // (its disc as drawn on the picture: round, not stretched by the lens)
            vec2 sp = vec2(dot(d, uCamR), dot(d, uCamU)) / max(dot(d, uLook), 1e-3), sq0 = vec2(dot(uSunDir, uCamR), dot(uSunDir, uCamU)) / max(dot(uSunDir, uLook), 1e-3);
            if (dot(uSunDir, uLook) > 0.2 && dot(d, uLook) > 0.1) ang = mix(length(sp - sq0), ang, smoothstep(0.08, 0.3, ang));
        }
        float disc = smoothstep(uSunSize + aa, uSunSize - aa, ang) * (1.0 - uSpaceK * uNight);
        float glow = exp(-ang / max(uSunSize * 2.2, 1e-3)) * 0.55 + exp(-ang * 3.2) * 0.22;
        col += uSunGlow * glow * (1.0 - 0.85 * uSong.x) * (1.0 + 0.4 * uGlow) * (1.0 - uNight * 0.45) * (hit ? 0.0 : 1.0) * (1.0 - 0.8 * uSpaceK * uNight);
        vec3 dc = uSunC * 1.25 + uSunGlow * 0.35 + 0.1;
        if (uNight > 0.5) {
            // its seas, painted
            vec3 bx, by;
            basis(uSunDir, bx, by);
            vec2 mq = vec2(dot(d, bx), dot(d, by)) / uSunSize;
            float ma = fbm(mq * 1.5 + 4.0);
            dc = mix(vec3(1.05, 1.08, 1.12), vec3(0.6, 0.7, 0.88), smoothstep(0.45, 0.62, ma) * 0.7) * (1.0 - 0.25 * dot(mq, mq) * 0.6);
        }
        dc = mix(dc, dc * vec3(0.62, 0.7, 0.95), uSong.x);
        col = mix(col, dc, disc * (hit ? 0.0 : 1.0) * uDiscK);
        stars *= 1.0 - clamp(glow * 1.5 + disc * uDiscK, 0.0, 1.0);
    }
    // the moon: a sphere, its terminator crisp, its craters
    if (!hit) {
        vec3 mo = uEye - uMoon.xyz;
        float mb = dot(d, mo);
        float md = mb * mb - (dot(mo, mo) - uMoon.w * uMoon.w);
        if (md > 0.0 && mb < 0.0) {
            float t = -mb - sqrt(md);
            vec3 mn = normalize(mo + d * t);
            float cr = fbm3(mn * 3.0 + 2.0);
            float crater = 0.0;
            for (int i = 0; i < 3; i++) {
                vec3 cp = mn * (4.0 + 5.0 * float(i));
                vec3 ci = floor(cp);
                vec3 cf = fract(cp) - 0.5 - (vec3(hash3(ci), hash3(ci + 3.1), hash3(ci + 7.7)) - 0.5) * 0.5;
                float rr = length(cf);
                float s = 0.18 + 0.14 * hash3(ci + 1.7);
                crater += smoothstep(s, s * 0.7, rr) * 0.35 - smoothstep(s * 1.15, s, rr) * smoothstep(s * 0.85, s, rr) * 0.25;
            }
            vec3 alb = mix(vec3(0.93, 0.92, 1.0), vec3(0.62, 0.62, 0.78), smoothstep(0.5, 0.62, cr)) * (1.0 - crater * 0.6);
            float ml = smoothstep(-0.03, 0.03, dot(mn, uSunDir));
            vec3 mc = alb * mix(vec3(0.12, 0.13, 0.25), vec3(1.15, 1.12, 1.05), ml);
            float edge = smoothstep(0.0, 0.08, -dot(mn, d));
            float a = clamp(pow(exp(-alt / 9000.0), 0.55), 0.0, 1.0);
            col = mix(col, mc + col * 0.35 * a, edge * (1.0 - 0.55 * a));
            stars = 0.0;
        }
    }
    col = mix(col, uBridgeCol, uBridge);
    gl_FragDepth = depth;
    frag = vec4(col, clamp(stars, 0.0, 1.0) * (1.0 - uBridge) * (hit ? 0.0 : 1.0));
}
)";


// ---------------------------------------------------------------- the finale: the Moon's landscape
// Ray-marched per pixel (at the sky's resolution) over the Moon's sphere, in Moon radii: grey regolith,
// darker maria, mountain ranges (ridged), craters at six scales (bowls, raised rims, ejecta blankets, central peaks in
// the great ones, the young ones bright with rays), rilles; a low sun, hard shadows marched toward it, the creature's
// own shadow on the ground; the black sky with the Earth hanging in it. Writes its depth.
inline const char* LUNAR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan;
uniform mat4 uVP;
uniform float uPix;
uniform vec3 uLC;          // the Moon's center - the eye (meters)
uniform float uRL;         // its radius (meters)
uniform vec3 uEarthDir;
uniform float uEarthR;     // the Earth's angular radius
uniform float uEarthK;     // the Earth drawn (the finale)
uniform float uMoonK;      // the Moon's opacity
uniform float uDay;        // in the day's sky: a pale moon, its dark side lost in the sky's light
uniform vec3 uSpaceC, uNebulaC, uRegA, uRegB;
uniform vec3 uWhaleA, uWhaleB;
uniform float uWhaleW;
vec3 rayDir(vec2 uv) { return normalize(uLook + uCamR * (uv.x * 2.0 - 1.0) * uTan.x + uCamU * (uv.y * 2.0 - 1.0) * uTan.y); }
void basisL(vec3 a, out vec3 x, out vec3 y) {
    x = normalize(cross(a, abs(a.y) < 0.95 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    y = cross(x, a);
}
// The ground's height (Moon radii) at the direction n; alb: its albedo's offset. foot: a pixel's size there (the
// detail it resolves); lo: the cheap form for the marches. Each octave of craters shows as soon as a pixel can tell
// it: first its albedo (a bright rim, its rays, a darker floor: a spot on the disc), then its relief as it grows past
// a few pixels. The full form also casts each bowl's shadow toward the sun (gSunL) analytically, into gCast (1 lit ..
// 0), so the craters keep their shadows at every distance (the marched shadows only resolve the near ground).
vec3 gSunL = vec3(0.0, 1.0, 0.0);
float gCast = 1.0;
// A crater's cell (ci, at octave i): there or not, its offset in the cell, its radius (cell units), its peak's
// hash, young (bright, rayed)
struct Crater { bool on; vec3 jo; float R; float hpk; bool young; };
Crater crater(vec3 ci, int i) {
    Crater c;
    c.on = hash3(ci + 1.7) < (i < 0 ? 0.45 : (i < 3 ? 0.6 : 0.62 - 0.1 * float(i)));
    if (!c.on) return c;
    c.jo = (vec3(hash3(ci), hash3(ci + 3.1), hash3(ci + 7.7)) - 0.5) * 0.3;
    c.R = min(0.12 + 0.24 * pow(hash3(ci + 5.3), 1.5), (0.4 - max(max(abs(c.jo.x), abs(c.jo.y)), abs(c.jo.z))) / 1.25);
    c.hpk = hash3(ci + 2.2);
    c.young = hash3(ci + 9.9) <= 0.3;
    return c;
}
// a crater's relief at P (cell units; its cell ci, its crater c, octave i): x its distance in radii, win its cell's
// window, prof its profile; the height it adds (times R cell dr 2 k win, by the caller)
float craterProf(vec3 P, vec3 ci, Crater c, int i, out float x, out float win, out float prof, out vec3 f) {
    vec3 o = ci + 0.5 + c.jo;
    f = P - o;
    // a crater lives in its cell: its rim kept clear of the cell's faces, its ejecta and rays fading out before
    // them (cut there, they showed as straight lines and squares across the ground)
    vec3 fc = abs(P - ci - 0.5);
    win = smoothstep(0.5, 0.4, max(max(fc.x, fc.y), fc.z));
    x = length(f) / c.R;
    prof = 0.0;
    if (x >= 2.7 || win <= 0.0) return 0.0;
    prof = x < 1.0 ? (x * x - 1.0) : 0.0;
    prof += 0.32 * exp(-sq((x - 1.0) / 0.17));
    prof += 0.14 * smoothstep(0.85, 1.05, x) * exp(-max(x - 1.0, 0.0) * 2.0);
    float peak = i < 3 ? 0.5 * exp(-sq(x / 0.15)) * (1.0 - 0.5 * c.hpk) : 0.0;
    return prof + peak;
}
float craterDr(int i) { return i < 0 ? 0.05 : (i < 2 ? 0.09 : 0.16); }
// the cheap form, for the marches: the maria's swell, the ranges, the four coarse octaves of craters
float terrainLo(vec3 n, float foot) {
    float big = vnoise3(n * 2.3 + 5.0);
    float h = (big - 0.5) * 0.006;
    float rg = 1.0 - abs(vnoise3(n * 7.0 + 2.0) * 2.0 - 1.0);
    h += pow(rg, 3.0) * 0.0045 * smoothstep(0.45, 0.62, big);
    float cell = 0.085 / 0.42;
    for (int j = 0; j < 4; j++) {
        int i = j - 1;
        float k = smoothstep(cell * 0.6, cell * 0.15, foot);
        if (k <= 0.0) break;
        vec3 P = n / cell;
        vec3 ci = floor(P);
        Crater c = crater(ci, i);
        if (c.on) {
            float x, win, prof;
            vec3 f;
            float pp = craterProf(P, ci, c, i, x, win, prof, f);
            h += pp * c.R * cell * craterDr(i) * 2.0 * k * win;
        }
        cell *= 0.42;
    }
    return h;
}
// The cheap form baked around the ground under the camera (HMAP_BAKE_FS): a gnomonic map of +-uHExt about uHC
// (its axes uHE1, uHE2), uHN texels a side; where the march's or the shadows' footprint keeps every octave whole
// (k 1: foot under 0.002), read there (bilinear by hand, exact float heights), else worked out.
uniform highp sampler2D uHMap;
uniform vec3 uHC, uHE1, uHE2;
uniform float uHExt, uHN;
float hLo(vec3 n, float foot) {
    float dn = dot(n, uHC);
    if (uHExt > 0.0 && foot < 0.002 && dn > 0.5) {
        vec2 uv = vec2(dot(n, uHE1), dot(n, uHE2)) / dn / uHExt;
        if (all(lessThan(abs(uv), vec2(0.998)))) {
            vec2 s = (uv * 0.5 + 0.5) * uHN - 0.5;
            ivec2 i0 = ivec2(floor(s));
            vec2 f = s - vec2(i0);
            float a = texelFetch(uHMap, i0, 0).r, b = texelFetch(uHMap, i0 + ivec2(1, 0), 0).r;
            float c = texelFetch(uHMap, i0 + ivec2(0, 1), 0).r, d = texelFetch(uHMap, i0 + ivec2(1, 1), 0).r;
            return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
        }
    }
    return terrainLo(n, foot);
}
// the full form at three nearby points (a point and two beside it: its slope), each crater worked out once for the
// three (another's only where a point is in another cell); the albedo and the bowls' cast shadow (gCast) at the first
float smoothH(vec3 n, float foot, out float maria) {
    float big = fbm3(n * 2.3 + 5.0);
    maria = smoothstep(0.5, 0.4, big);
    float h = (big - 0.5) * 0.006;
    float rg = 1.0 - abs(vnoise3(n * 7.0 + 2.0) * 2.0 - 1.0);
    h += pow(rg, 3.0) * 0.0045 * smoothstep(0.45, 0.62, big);
    float rg2 = 1.0 - abs(vnoise3(n * 26.0 + 7.0) * 2.0 - 1.0);
    h += pow(rg2, 3.0) * 0.0012 * (1.0 - 0.7 * maria) * smoothstep(0.02, 0.004, foot);
    float rl = abs(vnoise3(n * 16.0 + 31.0) - 0.5);
    h -= 0.0011 * smoothstep(0.03, 0.0, rl) * smoothstep(0.55, 0.65, vnoise3(n * 3.0 + 9.0)) * smoothstep(0.01, 0.003, foot);
    return h;
}
vec3 terrain3(vec3 n0, vec3 n1, vec3 n2, float foot, out float alb) {
    gCast = 1.0;
    float maria, m1, m2;
    vec3 h = vec3(smoothH(n0, foot, maria), smoothH(n1, foot, m1), smoothH(n2, foot, m2));
    // the mottled regolith (what the eye reads on the disc between the craters)
    alb = 0.06 * (vnoise3(n0 * 11.0 + 3.0) - 0.5) + 0.05 * (vnoise3(n0 * 23.0 + 13.0) - 0.5) * smoothstep(0.03, 0.01, foot);
    alb += 0.04 * (vnoise3(n0 * 60.0) - 0.5) * smoothstep(0.004, 0.001, foot);
    alb -= 0.13 * maria;
    // the sun over the local ground (for the bowls' cast shadows): its direction along it, its elevation's tangent
    vec3 sT = gSunL - n0 * dot(gSunL, n0);
    float sTl = length(sT);
    vec3 sDir = sT / max(sTl, 1e-5);
    float tanEl = max(dot(gSunL, n0), 0.0) / max(sTl, 1e-3);
    // the great basins (sparse, shallow), then six octaves of craters
    float cell = 0.085 / 0.42;
    for (int j = 0; j < 7; j++) {
        int i = j - 1;
        // its relief once it spans a few pixels; its albedo already from about a pixel
        float k = smoothstep(cell * 0.6, cell * 0.15, foot);
        float ka = smoothstep(cell * 1.6, cell * 0.5, foot);
        if (ka <= 0.0) break;
        float dr = craterDr(i);
        vec3 P0 = n0 / cell;
        vec3 ci0 = floor(P0);
        Crater c0 = crater(ci0, i);
        if (c0.on) {
            float x, win, prof;
            vec3 f;
            float pp = craterProf(P0, ci0, c0, i, x, win, prof, f);
            h.x += pp * c0.R * cell * dr * 2.0 * k * win;
            if (x < 2.7 && win > 0.0) {
                // its albedo: a bright rim and ejecta, a darker floor; the young ones bright, with rays
                float young = c0.young ? 1.0 : 0.0;
                alb += (0.07 * exp(-sq((x - 1.0) / 0.22)) + 0.03 * exp(-max(x - 1.0, 0.0) * 3.0) * step(1.0, x)
                        - 0.04 * smoothstep(0.95, 0.7, x) * (1.0 - young)) * ka * win;
                if (c0.young) {
                    vec3 fd = normalize(f + 1e-5);
                    float ray = pow(vnoise3(fd * 9.0 + ci0 * 0.37), 3.0) * 2.0;
                    alb += (ray * exp(-max(x - 1.0, 0.0) * 1.1) * smoothstep(0.95, 1.1, x) + 0.1 * step(x, 1.0)) * 0.3 * ka * win;
                }
                // the bowl's shadow: its floor behind the sunward rim, where the rim stands above the sun's line
                if (x < 1.0 && k > 0.0) {
                    vec3 fx = f / c0.R;
                    float bb = dot(fx, sDir);
                    float dR = -bb + sqrt(max(bb * bb - (dot(fx, fx) - 1.0), 0.0)); // to the rim (crater radii)
                    float drop = (0.32 - prof) * dr * 2.0;                          // the rim above (crater radii)
                    gCast = min(gCast, mix(1.0, smoothstep(-0.03, 0.03, dR * tanEl - drop), k * win));
                }
            }
        }
        if (k > 0.0) {
            // (the two points beside: the same crater, unless one is in another cell)
            for (int q = 1; q < 3; q++) {
                vec3 P = (q == 1 ? n1 : n2) / cell;
                vec3 ci = floor(P);
                Crater c = c0; // (WebGL: no ?: on a struct)
                if (any(notEqual(ci, ci0))) c = crater(ci, i);
                if (!c.on) continue;
                float x, win, prof;
                vec3 f;
                float d = craterProf(P, ci, c, i, x, win, prof, f) * c.R * cell * dr * 2.0 * k * win;
                if (q == 1) h.y += d; else h.z += d;
            }
        }
        cell *= 0.42;
    }
    return h;
}
#ifdef HMAP_BAKE
// (the height map's bake: the cheap form at each texel's direction, every octave whole)
void main() {
    vec2 uv = (gl_FragCoord.xy / uHN) * 2.0 - 1.0;
    vec3 n = normalize(uHC + (uHE1 * uv.x + uHE2 * uv.y) * uHExt);
    frag = vec4(terrainLo(n, 0.0), 0.0, 0.0, 1.0);
}
#else
void main() {
    vec3 d = rayDir(vUv);
    if (lensUnder(gl_FragCoord.xy)) discard;
    vec3 o = -uLC / uRL;
    float b = dot(o, d);
    const float HM = 0.03;
    float c = dot(o, o) - sq(1.0 + HM);
    float disc = b * b - c;
    bool hit = false;
    float t = 0.0;
    float pixA = uPix;
    float gBest = 1e9, tBest = 0.0;   // the nearest miss (in pixels): the rim's coverage
    if (disc > 0.0) {
        float sq_ = sqrt(disc);
        float t1 = -b + sq_;
        t = max(0.0, -b - sq_);
        for (int i = 0; i < 72; i++) {
            vec3 p = o + d * t;
            float r = length(p);
            float hh = hLo(p / r, t * pixA * 3.0);
            float gap = r - (1.0 + hh);
            if (gap < 0.0004 * t + 1e-6) { hit = true; break; }
            float gp = gap / max(t * pixA, 1e-9);
            if (gp < gBest) { gBest = gp; tBest = t; }
            t += max(gap * 0.6, 1e-5 + t * 0.001);
            if (t > t1) break;
        }
    }
    vec3 col = vec3(0.0);
    float depth = 1.0;
    // a ray passing within a pixel and a half of the ground: the rim, partly covered (antialiased)
    float cov = hit ? 1.0 : 1.0 - smoothstep(0.0, 1.5, gBest);
    if (!hit && cov > 0.0) t = tBest;
    if (cov > 0.0) {
        vec3 p = o + d * t;
        vec3 n = normalize(p);
        float foot = t * pixA;
        vec3 e1, e2;
        basisL(n, e1, e2);
        float eps = max(foot * 1.5, 1.5e-5);
        // near: the low sun itself, crisp light, hard shadows marched toward it; from afar its phase turned gibbous
        // (lit from nearer behind the eye: a bright disc, never a dark spot) and its terminator softer, but the relief
        // still lit by it at every distance (the craters' walls, their shadows: never a flat disc)
        float alt = length(o) - 1.0;
        float nearK = smoothstep(0.4, 0.06, alt);
        vec3 sunM = normalize(mix(uSunDir, -d, 0.6 * smoothstep(0.5, 6.0, alt)));
        gSunL = sunM;
        float a0;
        vec3 n1 = normalize(n + e1 * eps), n2 = normalize(n + e2 * eps);
        vec3 h3 = terrain3(n, n1, n2, foot, a0);   // (its cast shadow in gCast)
)"
R"(        float h0 = h3.x, h1 = h3.y, h2 = h3.z;
        float castS = gCast;
        vec3 P0 = n * (1.0 + h0), P1 = n1 * (1.0 + h1), P2 = n2 * (1.0 + h2);
        vec3 N = normalize(cross(P1 - P0, P2 - P0));
        if (dot(N, n) < 0.0) N = -N;
        // the regolith: grey, darker maria, bright young craters
        vec3 alb = mix(uRegB, uRegA, clamp(0.55 + a0 * 2.2, 0.0, 1.0));
        // (from afar the slopes' light exaggerated a little, so the relief reads on the disc whatever the phase)
        float ndl0 = dot(n, sunM);
        float ndl = ndl0 + (dot(N, sunM) - ndl0) * mix(2.2, 1.0, nearK);
        float lit = smoothstep(-0.02, 0.06, ndl) * (0.4 + 0.6 * clamp(ndl * mix(1.1, 2.2, nearK), 0.0, 1.0));
        lit *= mix(smoothstep(-0.1, 0.25, ndl0), 1.0, nearK);
        float sh = 1.0;
        // (hard shadows near; from afar the terminator alone, the marched shadows would be noise)
        if (lit > 0.0 && foot < 0.02 && nearK > 0.0) {
            // (from the marches' own ground where it stands above this one: it would shade itself in great blots)
            vec3 q = n * (1.0 + max(h0, hLo(n, foot * 2.0)) + 4e-5);
            float ts = 1.5e-4;
            for (int i = 0; i < 28; i++) {
                vec3 s = q + uSunDir * ts;
                float r = length(s);
                if (r > 1.0 + HM) break;
                float gap = r - (1.0 + hLo(s / r, foot * 2.0 + ts * pixA));
                sh = min(sh, smoothstep(-ts * 0.02, 1e-5 + ts * 0.04, gap));
                if (sh <= 0.0) break;
                ts += max(gap * 0.7, 2e-4 + ts * 0.05);
            }
        }
        // its own shadow on the ground
        vec3 rel = d * t * uRL;
        vec3 A = uWhaleA - uEye - rel, B = uWhaleB - uEye - rel;
        float wsh = 0.0;
        if (dot(A + B, uSunDir) > 0.0) {
            vec3 a2v = A - uSunDir * dot(A, uSunDir), b2v = B - uSunDir * dot(B, uSunDir);
            vec3 ab = b2v - a2v;
            float hq = clamp(-dot(a2v, ab) / max(dot(ab, ab), 1.0), 0.0, 1.0);
            float dd = length(a2v + ab * hq);
            float w = uWhaleW * (0.5 + 0.7 * sin(3.14159 * clamp(0.1 + hq * 0.85, 0.0, 1.0)));
            wsh = smoothstep(w * 1.25, w * 0.75, dd) * 0.85 * exp(-max(dot(A + B, uSunDir) * 0.5, 0.0) / (uWhaleW * 14.0));
        }
        sh = min(mix(1.0, sh, nearK * smoothstep(0.02, 0.006, foot)), mix(0.22, 1.0, castS));
        vec3 light = mix(uShadowC, vec3(0.2, 0.26, 0.5), 0.5) * 0.34 + mix(uSunC, vec3(1.0, 0.95, 0.88), 0.4) * 1.12 * lit * sh * (1.0 - wsh);
        col = alb * light;
        if (uSong.x > 0.0 || uSong.w > 0.0) {
            vec2 s = songAt(songM(rel));
            col = songNight(col, uSong.x * 0.9);
            float ls = max(uWhaleR.w * 0.28 / uRL, foot * 6.0), lw, l0 = level(ls, lw);
            float th = mix(abs(vnoise3(n / l0) - 0.5), abs(vnoise3(n / (l0 * 2.0)) - 0.5), lw);
            col += mix(uSongC, uSongC2, smoothstep(0.3, 0.7, vnoise3(n / (l0 * 5.0)))) * (smoothstep(0.05, 0.0, th) * (s.x * 0.7 + s.y) + 0.05 * s.x + 0.12 * s.y);
        }
        // the far ground fades a little toward the black (no air: only a touch, for depth)
        col *= mix(1.0, 0.75, smoothstep(0.05, 0.6, t));
        vec4 clip = uVP * vec4(rel, 1.0);
        depth = clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
    }
    // the Earth over the Moon's horizon (the finale)
    float ce = 0.0;
    vec3 ec = vec3(0.0);
    if (uEarthK > 0.0 && cov < 1.0) {
        vec3 e1, e2;
        basisL(uEarthDir, e1, e2);
        float sr = sin(uEarthR);
        vec2 q = vec2(dot(d, e1), dot(d, e2)) / sr;
        float qr = length(q);
        float fw = uPix / sr * 1.5;
        if (qr < 1.0 + fw && dot(d, uEarthDir) > 0.0) {
            float z = sqrt(max(1.0 - qr * qr, 0.0));
            vec3 N = normalize(e1 * q.x + e2 * q.y - uEarthDir * z);
            float ndl = dot(N, uSunDir);
            vec3 Nr = vec3(N.x * cos(uTime * 0.01) - N.z * sin(uTime * 0.01), N.y, N.x * sin(uTime * 0.01) + N.z * cos(uTime * 0.01));
            float cont = fbm3(Nr * 2.2 + 11.0);
            vec3 sc = mix(vec3(0.05, 0.16, 0.42), mix(vec3(0.22, 0.42, 0.16), vec3(0.55, 0.48, 0.3), smoothstep(0.55, 0.7, fbm3(Nr * 5.0))), smoothstep(0.5, 0.53, cont));
            float cl = smoothstep(0.5, 0.68, fbm3(Nr * 4.2 + 7.0 + vec3(uTime * 0.004, 0.0, 0.0)));
            sc = mix(sc, vec3(0.95), cl * 0.85);
            float l = smoothstep(-0.08, 0.2, ndl);
            ec = sc * (0.03 + 1.2 * l);
            ec += vec3(1.0, 0.75, 0.4) * step(0.8, vnoise3(Nr * 40.0)) * smoothstep(0.5, 0.53, cont) * (1.0 - l) * 0.25;
            ec += vec3(0.35, 0.6, 1.0) * pow(1.0 - z, 3.0) * (0.15 + 0.85 * smoothstep(-0.2, 0.3, ndl));
            ce = smoothstep(1.0 + fw, 1.0 - fw, qr) * uEarthK;
        }
    }
    float a = cov * uMoonK;
    {
        // behind the planet (the sea, the land, the horizon from up high): hidden, its edge antialiased on the limb
        const float RP = 6.371e6;
        vec3 oc = vec3(uEye.x, uEye.y + RP, uEye.z);
        float c0 = dot(uEye.xz, uEye.xz) + uEye.y * (uEye.y + 2.0 * RP);
        float bp = dot(oc, d);
        float gapP = (bp * bp - c0) / max(-bp, 1.0);   // > 0: the ray reaches the planet (the miss distance, meters)
        float ahead = step(bp, 0.0);
        float hidden = ahead * smoothstep(-1.0, 1.0, gapP / max(-bp * uPix * 2.0, 1e-3));
        a *= 1.0 - hidden;
        ce *= 1.0 - hidden;
    }
    if (uDay > 0.0 && cov > 0.0) {
        // by day: pale and bright, washed into the sky, its shaded side lost in the sky's light
        float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
        col = mix(col, vec3(1.0, 0.98, 0.96) * (0.55 + 0.9 * lum), uDay);
        a *= mix(1.0, 0.25 + 0.55 * smoothstep(0.05, 0.35, lum), uDay);
    }
    if (a <= 0.001 && ce <= 0.001) discard;
    // the Moon over the Earth (it is nearer), the Earth over the sky
    vec3 outc = (col * a + ec * ce * (1.0 - a)) / max(a + ce * (1.0 - a), 1e-4);
    gl_FragDepth = a > 0.001 ? depth : 1.0;
    frag = vec4(outc, a + ce * (1.0 - a));
}
#endif
)";

// ---------------------------------------------------------------- the creature
// One mesh for its whole life, generated once (a grid per part: the body, the tail fin, the dorsal fin, the
// pectoral and pelvic fins); the vertex shader places every vertex against the morph uM (0 a koi .. 1 a whale), the
// swimming wave (lateral for the koi, vertical for the whale: its plane turns with the tail's, uTailR), the fins'
// beat and the spine's bend (an arc, around the planet in orbit). Normals from the deformed neighbors.
inline const char* WHALE_GLSL = R"(
uniform float uM, uTailR, uSwimPh, uSwimA, uBend, uFinPh, uFinA, uL, uCurv, uCurvV, uFinTurn;
uniform vec3 uRel;
uniform mat3 uRot;
const float X0 = 0.5, BL = 0.8;
float profileP(float u, float um, float rp) {
    if (u < um) { float t = 1.0 - u / um; return sqrt(max(1.0 - t * t, 0.0)); }
    float t = (u - um) / (1.0 - um);
    return rp + (1.0 - rp) * pow(cos(t * 1.5707963), 1.35);
}
// the cross-section's half sizes at u (0 the snout .. 1 the tail's root): upper, lower, width
vec3 section(float u) {
    vec3 koi = vec3(0.106 * profileP(u, 0.34, 0.2), 0.1 * profileP(u, 0.3, 0.2), 0.078 * profileP(u, 0.27, 0.2));
    vec3 wh = vec3(0.066 * profileP(u, 0.42, 0.1), 0.102 * profileP(u, 0.28, 0.075), 0.09 * profileP(u, 0.31, 0.085));
    // (the whale's tail stock slims sooner, its brow flatter over the throat)
    wh *= 1.0 - 0.2 * smoothstep(0.5, 0.9, u) * vec3(1.0, 1.1, 1.0);
    return mix(koi, wh, uM);
}
vec3 waveDir() { float a = uTailR * 1.5707963; return vec3(0.0, sin(a), cos(a)); }
vec3 finSide() { float a = uTailR * 1.5707963; return vec3(0.0, cos(a), -sin(a)); }
// The swimming wave, travelling from the head to the tail, growing toward the tail: the koi's whole rear half
// sweeping (carangiform, about a wavelength along it), the whale's flexing mostly at its tail stock, its head steady.
float waveAt(float x) {
    float q = clamp(0.5 - x, 0.0, 1.3);
    // (the koi's head turns a little against its tail; past its tail the fins' veils only follow)
    float qe = min(q, 0.85);
    float env = mix(0.1 - 0.25 * qe + 1.75 * qe * qe, 0.015 + 2.1 * q * q * q, uM);
    return uSwimA * env * sin(uSwimPh - q * mix(6.0, 3.6, uM));
}
vec3 deform(vec3 p) {
    p += waveDir() * waveAt(p.x);
    // bending into its turns (sideways) and its climbs and dives
    float xc = p.x - 0.08;
    p.z += 0.5 * uCurv * xc * xc;
    p.y += 0.5 * uCurvV * xc * xc;
    float k = uBend;
    if (abs(k) > 1e-3) {
        float a = k * p.x;
        vec2 S = vec2(sin(a), cos(a) - 1.0) / k;
        vec2 N = vec2(sin(a), cos(a));
        p = vec3(S.x + N.x * p.y, S.y + N.y * p.y, p.z);
    }
    return p;
}
vec3 bodyPoint(float u, float th) {
    vec3 s = section(u);
    float c = cos(th), sn = sin(th);
    float hh = mix(s.y, s.x, smoothstep(-0.3, 0.3, c));
    return vec3(X0 - u * BL, c * hh, sn * s.z);
}
// A fin's own flow behind the stroke that moves it: soft tissue, the tips last and widest.
float veil(float s, float t, float lag) { return uSwimA * s * s * sin(uSwimPh - lag - s * 2.4 + t * 1.1); }
vec3 caudalPoint(float s, float t) {
    float xr = X0 - BL + 0.004;
    // the koi's long flowing tail, forked into two soft lobes; the whale's flukes, swept back with a notch
    float at = abs(t);
    float lobe = 1.0 - 0.52 * sq(1.0 - at) * smoothstep(0.15, 1.0, s) - 0.16 * smoothstep(0.75, 1.0, at) * s;
    vec2 k = vec2(-0.31 * s * lobe, t * (0.02 + 0.15 * pow(s, 0.8)));
    vec2 w = vec2(-s * (0.034 + 0.1 * pow(at, 1.6)) + 0.02 * s * exp(-sq(t / 0.13)) - 0.006 * s * sin(at * 21.0) * at, t * 0.205 * (0.035 + 0.965 * pow(s, 0.5)));
    vec2 f = mix(k, w, uM);
    vec3 p = vec3(xr + f.x, 0.0, 0.0) + finSide() * f.y;
    p += waveDir() * (veil(s, t, 4.4) * 1.15 * (1.0 - uM) - 0.5 * uSwimA * at * at * sin(uSwimPh - 4.9) * uM);
    return p;
}
vec3 dorsalPoint(float s, float t) {
    float uk = mix(0.3, 0.66, s), uw = mix(0.63, 0.72, s);
    float hk = 0.092 * (1.0 - 0.6 * s) * smoothstep(0.0, 0.14, s) * (1.0 - 0.45 * smoothstep(0.85, 1.0, s));
    float hw = 0.03 * pow(max(sin(3.14159 * s), 0.0), 0.6) * (1.0 - 0.35 * s);
    float u = mix(uk, uw, uM), h = mix(hk, hw, uM);
    vec3 sec = section(u);
    float sweep = mix(0.045 * t * (1.0 + s), 0.075 * t * t, uM);
    return vec3(X0 - u * BL - sweep, sec.x * 0.94 + t * h, 0.55 * uSwimA * t * t * sin(uSwimPh - 1.2 - s * 4.5) * (1.0 - uM));
}
vec3 pectoralPoint(float s, float t, float side) {
    float u = mix(0.2, 0.3, uM);
    vec3 sec = section(u);
    vec3 root = vec3(X0 - u * BL, -0.45 * sec.y, side * 0.72 * sec.z);
    vec3 dir = normalize(mix(vec3(-0.6, -0.4, 0.75 * side), vec3(-0.45, -0.78, 0.42 * side), uM));
    float flap = uFinA * sin(uFinPh + s * 0.9) * side + uFinTurn * (0.4 + 0.6 * s);
    float ca = cos(flap), sa = sin(flap);
    dir = vec3(dir.x, dir.y * ca - dir.z * sa, dir.y * sa + dir.z * ca);
    vec3 ch = normalize(vec3(-1.0, 0.0, 0.0) + dir * dir.x);
    // the koi's a soft round fan, its rays opening from a narrow root; the whale's a long leaf, swept back to its tip
    float tt = 2.0 * t;
    float ln = mix(0.17 * s * (1.0 - 0.3 * tt * tt * s - 0.12 * tt * s), 0.31 * s, uM);
    float ck = 0.024 + 0.115 * pow(s, 0.8) * (1.0 - 0.25 * s);
    float cw = 0.074 * smoothstep(-0.25, 0.3, s) * pow(max(1.0 - s, 0.0), 0.55) + 0.002;
    float c = mix(ck, cw, uM);
    float bumps = t < 0.0 ? 0.0045 * sin(s * 40.0) * uM * (-tt) * (1.0 - s) : 0.0;
    vec3 p = root + dir * ln + ch * (t * c - bumps + uM * 0.12 * s * s);
    vec3 up = normalize(cross(dir, ch)) * side;
    p += up * (0.12 * c * (0.25 - t * t) + (0.026 * (1.0 - uM) + 0.03 * uM) * s * s * sin(uFinPh - 1.1 - s * 1.7 + t * (1.0 - uM)));
    p.y -= uM * 0.05 * s * s;
    return p;
}
vec3 pelvicPoint(float s, float t, float side) {
    vec3 sec = section(0.52);
    vec3 root = vec3(X0 - 0.52 * BL, -0.8 * sec.y, side * 0.3 * sec.z);
    vec3 dir = normalize(vec3(-0.7, -0.55, 0.45 * side));
    float flap = 0.6 * uFinA * sin(uFinPh + 1.3 + s) * side;
    dir = vec3(dir.x, dir.y * cos(flap) - dir.z * sin(flap), dir.y * sin(flap) + dir.z * cos(flap));
    vec3 ch = normalize(vec3(-1.0, 0.0, 0.0) + dir * dir.x);
    float k = 1.0 - smoothstep(0.0, 0.5, uM);
    return root + (dir * (s * 0.06) + ch * (t * 0.028 * sqrt(max(sin(3.14159 * (0.1 + 0.9 * s)), 0.0)))) * k;
}
vec3 partPoint(float part, float a, float b, float side) {
    if (part < 0.5) return bodyPoint(a, b);
    if (part < 1.5) return caudalPoint(a, b);
    if (part < 2.5) return dorsalPoint(a, b);
    if (part < 3.5) return pectoralPoint(a, b, side);
    return pelvicPoint(a, b, side);
}
)";
inline const char* WHALE_VS = R"(#version 330 core
layout(location = 0) in vec4 aP; // part, a, b, side
uniform mat4 uVP;
out vec3 vW;
out vec3 vN;
out vec4 vP;
void main() {
    float part = aP.x, a = aP.y, b = aP.z, side = aP.w;
    float ea = part < 0.5 ? 0.0025 : 0.01, eb = part < 0.5 ? 0.012 : 0.02;
    float a2 = a + ea > 1.0 ? a - ea : a + ea;
    float b2 = part > 0.5 && b + eb > 1.0 ? b - eb : b + eb;
    vec3 p0 = deform(partPoint(part, a, b, side));
    vec3 pa = deform(partPoint(part, a2, b, side));
    vec3 pb = deform(partPoint(part, a, b2, side));
    vec3 n = cross(pa - p0, pb - p0) * sign(a2 - a) * sign(b2 - b);
    if (part > 2.5) n *= side;
    vN = uRot * normalize(n + vec3(1e-9));
    vec3 w = uRot * (p0 * uL);
    vW = uEye + uRel + w;
    vP = aP;
    gl_Position = uVP * vec4(uRel + w, 1.0);
}
)";
inline const char* WHALE_FS = R"(#version 330 core
in vec3 vW;
in vec3 vN;
in vec4 vP;
out vec4 frag;
uniform vec3 uKoiC, uKoiPatch, uKoiPatch2, uBackC, uBellyC, uFinC, uGlowC, uEyeC;
uniform float uLift, uPatch2, uSeed, uGlowK, uSing, uSingPh, uSink, uFoam, uGloss, uDark, uBlink, uPixM;
// a line of light running from the snout (0) through the tail's end (1.35), a long soft trail behind it
float run(float x) { float d = uSingPh - x; return d > 0.0 ? exp(-d * 4.5) : exp(-sq(d / 0.07)); }
void main() {
    float part = vP.x, a = vP.y, b = vP.z;
    vec3 n = normalize(vN);
    vec3 v = normalize(uEye - vW);
    bool fin = part > 0.5;
    if (fin && dot(n, v) < 0.0) n = -n;
    float ndl = dot(n, uKeyDir);
    vec3 alb;
    float glow = 0.0, gloss = uGloss, ao = 1.0, alpha = 1.0, xr = 0.0, wet = 0.0;
    vec3 thru = vec3(0.0);
    float mw = smoothstep(0.15, 0.85, uM);
    if (!fin) {
        float u = a, th = b;
        vec3 sec = section(u);
        float c = cos(th);
        xr = u;
        // the koi's markings: large clouds of red over the back, soft at their front edge, crisp behind; a few ink ones
        vec3 P = vec3(u * 3.0, c * 0.5, sin(th) * 0.4) * 1.75 + uSeed * 7.0;
        float nz = fbm3(P) + 0.15 * c - 0.1 - 0.16 * smoothstep(0.82, 1.0, u) + 0.1 * smoothstep(0.14, 0.02, u);
        float wn = max(0.012, fwidth(nz) * 0.75);
        float red = smoothstep(0.5 - wn, 0.5 + wn, nz);
        float ni = fbm3(P * 1.6 + 13.0) + 0.1 * c;
        float wi = max(0.012, fwidth(ni) * 0.75);
        float ink = smoothstep(0.66 - wi, 0.66 + wi, ni) * uPatch2;
        vec3 koi = mix(uKoiC, vec3(1.0, 0.93, 0.88) * uKoiC, smoothstep(0.1, 0.5, nz));
        vec3 redC = mix(uKoiPatch * 1.12, uKoiPatch * vec3(0.72, 0.5, 0.6), smoothstep(0.56, 0.74, nz) * 0.55);
        koi = mix(koi, redC, red);
        koi = mix(koi, uKoiPatch2, ink);
        // its scales: a net of fine soft arcs, each scale a little lighter at its free edge
        vec2 sq2 = vec2(u * 46.0, th * 6.6845);
        sq2.y += step(1.0, mod(floor(sq2.x), 2.0)) * 0.5;
        vec2 sf = fract(sq2) - vec2(0.12, 0.5);
        float fs = max(fwidth(sq2.x), fwidth(sq2.y));
        float sr = length(sf * vec2(1.15, 1.0));
        float sk = smoothstep(0.1, 0.2, u) * (1.0 - smoothstep(0.88, 0.98, u)) * (1.0 - smoothstep(0.16, 0.42, fs)) * smoothstep(-0.75, 0.0, c);
        koi *= 1.0 - 0.2 * sk * smoothstep(0.4 - fs, 0.52 + fs, sr);
        koi *= 1.0 + 0.13 * sk * smoothstep(0.2, 0.4, sr) * smoothstep(0.52, 0.42, sr);
        // its gill's edge
        float gu = u - 0.185 - 0.035 * c * c;
        koi *= 1.0 - 0.3 * smoothstep(0.02, 0.0, gu) * smoothstep(-0.006 - fwidth(gu), 0.0, gu) * smoothstep(-0.8, -0.3, c) * smoothstep(0.92, 0.6, c);
        // the whale: a dark back that keeps the koi's old markings as warmer clouds in it, a pale belly, a soft
        // border between them, the throat's long pleats
        float bl = c + 0.16 * sin(u * 9.0 + 0.6) + 0.22 * smoothstep(0.35, 0.8, u) + 0.05 * (nz - 0.5);
        float cs = smoothstep(-0.34 - fwidth(bl), -0.2 + fwidth(bl), bl);
        vec3 back = mix(uBackC * 0.92, uBackC * 1.3 + uMidC * 0.05, smoothstep(0.15, 0.95, c) * 0.55);
        back = mix(back, uBackC * 1.15 + uKoiPatch * 0.03, red * 0.7);
        vec3 wh = mix(uBellyC, back, cs);
        float pq = th * 13.0 / 3.14159;
        float fp = fwidth(pq);
        float pk = smoothstep(-0.12, -0.3, bl) * smoothstep(0.58, 0.44, u) * smoothstep(0.02, 0.07, u) * (1.0 - smoothstep(0.25, 0.6, fp));
        float pl = abs(fract(pq) - 0.5) * 2.0;
        wh *= 1.0 - 0.3 * smoothstep(0.62 - fp, 0.9, pl) * pk;
        // (barnacle-pale freckles on the brow and the jaw)
        vec2 bq = vec2(u * 70.0, th * 11.0);
        float bd = length(fract(bq) - 0.5 - (hash2(floor(bq)) - 0.5) * 0.4);
        float fbq = max(fwidth(bq.x), fwidth(bq.y));
        wh = mix(wh, uBellyC, step(0.86, hash(floor(bq) + 2.0)) * smoothstep(0.24 + fbq, 0.14, bd) * smoothstep(0.24, 0.05, u) * (1.0 - smoothstep(0.3, 0.6, fbq)) * 0.7);
        alb = mix(koi, wh, mw);
        // its lights: points along the old markings' edges, like a constellation; they glow at night, in space, in the drop
        float edge = 1.0 - smoothstep(0.0, max(0.05, wn * 2.0), abs(nz - 0.5));
        vec2 dq = vec2(u * 34.0, th * 5.5);
        vec2 dc = fract(dq) - 0.5 - (hash2(floor(dq) + 4.0) - 0.5) * 0.45;
        float fd = max(fwidth(dq.x), fwidth(dq.y));
        float dots = smoothstep(0.17 + fd, 0.03, length(dc)) * (1.0 - smoothstep(0.25, 0.6, fd)) * step(0.5, hash(floor(dq)));
        glow = dots * (edge + 0.25 * red) * smoothstep(-0.3, 0.2, c) * mw * (0.25 + 0.75 * uDark);
        glow += (0.05 * red + 0.16 * edge * uSing) * uDark * mix(0.5, 1.0, mw);
        ao = mix(0.8, 1.0, smoothstep(-0.9, 0.2, c));
        // the eye: a gold ring round a deep pupil, two catches of light, a lid that blinks; the whale's in its fold
        float ue = mix(0.085, 0.135, uM);
        float off = mix(0.42, -0.2, uM);
        float s1 = th < 3.14159 ? 1.0 : -1.0;
        float dth = th < 3.14159 ? th - (1.5707963 - off) : (4.712389 + off) - th;   // down positive
        float rE = mix(0.0165, 0.0125, uM);
        vec2 eo = vec2((ue - u) * BL, -dth * mix(sec.z, sec.x, 0.3) * 1.05) / rE;   // toward the snout, up
        float er = length(eo), fe = fwidth(er);
        float fold = smoothstep(1.75 + fe, 1.1, length(eo * vec2(0.8, 1.0)));
        alb = mix(alb, alb * mix(vec3(0.8, 0.72, 0.75), vec3(0.55, 0.55, 0.65), mw), fold * 0.8);
        float lid = mix(1.25, -1.2, uBlink) + 0.12 * eo.x;
        float eyeM = smoothstep(1.0 + fe, 1.0 - fe, er) * smoothstep(lid + fe, lid - fe, eo.y - 0.1 * mw);
        vec3 iris = mix(uEyeC * 0.75, uEyeC * 1.25, smoothstep(0.7, -0.7, eo.y));
        vec3 ec = mix(iris, vec3(0.012, 0.012, 0.03), smoothstep(0.7 + fe, 0.7 - fe, er));
        ec = mix(ec, vec3(0.02, 0.02, 0.05), smoothstep(0.86 - fe, 0.98, er));
        alb = mix(alb, ec, eyeM);
        wet = eyeM * (smoothstep(0.32 + fe, 0.32 - fe, length(eo - vec2(0.28, 0.34))) + 0.5 * smoothstep(0.16 + fe, 0.16 - fe, length(eo - vec2(-0.3, -0.32))));
        ndl = mix(ndl, 0.6, eyeM);
        glow *= 1.0 - eyeM;
        // the whale's long mouth, rising to a smile under the eye; the koi's small one
        float mc = c - mix(-0.32 - 1.2 * u, -0.5 + 1.1 * u - 0.25 * smoothstep(0.09, 0.14, u), uM);
        float mline = smoothstep(0.022 + fwidth(mc) * 1.2, 0.0, abs(mc)) * (1.0 - smoothstep(mix(0.03, 0.125, uM), mix(0.04, 0.15, uM), u));
        alb = mix(alb, alb * vec3(0.4, 0.36, 0.5), mline * 0.8 * (1.0 - eyeM));
    } else {
        float s = a, t = b;
        xr = part < 1.5 ? 1.0 + s * 0.35 : part < 2.5 ? 0.35 + 0.35 * s : 0.25 + 0.4 * s;
        float along = part > 1.5 && part < 2.5 ? t : s;   // from the fin's root to its edge
        // the koi's fins: veils of light, their fine rays fanning out, thin to nothing at their edge; the whale's
        // firm, dark over, pale under, their edges knuckled
        float rq = part < 1.5 ? t * 13.0 : part < 2.5 ? s * 17.0 + t * 2.0 : t * 9.0;
        float fr = fwidth(rq);
        float ray = smoothstep(0.5, 0.15, abs(fract(rq) - 0.5) + fr * 0.5) * (1.0 - smoothstep(0.3, 0.7, fr));
        vec3 kf = mix(uFinC, uKoiPatch * 1.1, smoothstep(0.42, 0.0, along + 0.1 * sin(rq * 0.9)) * (part < 2.5 ? 0.85 : 0.5));
        kf = mix(kf, vec3(1.0), 0.2 * along);
        kf *= 0.86 + 0.2 * ray;
        float under = part > 2.5 ? 0.85 : 0.25;
        vec3 wf = mix(uBackC * 1.05, uBellyC, under * smoothstep(0.0, 0.35, along));
        wf = mix(wf, uBellyC, 0.35 * smoothstep(0.86, 1.0, along));
        alb = mix(kf, wf, mw);
        float edge = part > 1.5 && part < 2.5 ? 1.0 - smoothstep(0.86, 1.0, t) : 1.0 - smoothstep(0.9, 1.0, s) * smoothstep(1.02, 0.9, s + 0.12);
        alpha = mix(mix(0.95, 0.16, smoothstep(0.02, 0.9, along)) + 0.3 * ray * smoothstep(0.1, 0.5, along), 1.0, mw);
        alpha = clamp(alpha + 0.35 * pow(1.0 - abs(dot(n, v)), 2.0), 0.0, 1.0);
        // the light through them
        float bk = 0.35 + 0.65 * max(dot(-n, uSunDir) * sign(dot(-n, v)) * -1.0, 0.0);
        thru = mix(uFinC, uKoiPatch, 0.25) * (uSunC * 0.35 + uSunGlow * 0.55) * bk * (0.5 + 0.5 * ray) * (1.0 - 0.85 * mw);
        thru += alb * uSunGlow * pow(max(dot(-v, uSunDir), 0.0), 3.0) * 0.5;
        glow = smoothstep(0.55, 1.0, along) * mw * 0.35 * uDark + uSing * 0.25 * along;
        ao = 0.97;
        gloss *= 0.4;
    }
    // soft painted light: a cool shade, a turning warm edge, the light, a last touch where it falls full; the sky
    // from above, the water's or the ground's light from under
    float t1 = smoothstep(-0.32, 0.3, ndl), t2 = smoothstep(0.35, 0.95, ndl);
    vec3 amb = uShadowC * mix(0.55, 0.85, ao) + mix(uZenithC, uMidC, 0.5) * 0.22 * (0.5 + 0.5 * n.y) + mix(uShallowC, uHazeC, 1.0 - uFoam) * 0.2 * max(-n.y, 0.0);
    vec3 col = alb * (mix(amb, uSunC * 0.82, t1) + uSunC * 0.24 * t2);
    col += alb * uSunGlow * exp(-sq((ndl + 0.02) / 0.2)) * 0.16;
    col += thru * (1.0 - 0.6 * t2);
    // a wet gloss, long and soft along the back
    float rs = dot(reflect(-v, n), uKeyDir);
    float fsp = fwidth(rs);
    float spec = smoothstep(0.9 - fsp, 0.97 + fsp, rs) * 0.8 + smoothstep(0.55, 1.0, rs) * 0.12;
    col += (uSunC * 0.6 + 0.35) * spec * gloss;
    col += vec3(1.0) * wet * 1.1;
    // the low light along its silhouette
    float fres = 1.0 - max(dot(n, v), 0.0);
    float rim = smoothstep(0.52, 0.95, fres) * (fin ? 0.4 : 1.0);
    float rs2 = smoothstep(-0.25, 0.55, dot(n, uSunDir));
    col += (uRimC * 0.55 + uSunGlow * 0.35) * rim * (0.2 + 0.8 * rs2) * mix(0.75, 1.0, uDark);
    // its own light: the points, the line running along it on the beats, from within
    float r1 = run(xr) * uSing;
    col += uGlowC * (glow * uGlowK * 1.2 + rim * uGlowK * 0.12);
    col += mix(uGlowC, vec3(1.0), 0.25) * r1 * (0.3 + 0.55 * rim + 0.65 * glow + (fin ? 0.25 : 0.0));
    // the deep, at game over
    col = mix(col, col * 0.25 + uDeepC * 0.3, uSink);
    // under the water: absorbed, under the surface; foam where it breaks the surface
    float hs = seaH(vW);
    float fh = max(fwidth(hs), 1e-6);
    col *= 1.0 + uLift;
    if (hs < fh && uFoam > 0.001) col = mix(col, underWater(col, vW - vec3(0.0, max(hs, 0.0) + fh, 0.0), length(vW - uEye) * uPixM), smoothstep(fh, -fh, hs) * 0.72 * smoothstep(0.0, 0.2, uFoam));
    float fn = vnoise(vec2(vW.x + vW.z, hs * 3.0) / (0.03 * uL) + uTime);
    float wl = uFoam * smoothstep(0.008 * uL * (0.4 + fn) + fh, 0.0, abs(hs)) * smoothstep(0.35, 0.8, fn) * smoothstep(0.3, 0.9, uM) * 0.6;
    col = mix(col, vec3(1.0) * mix(uSunC, vec3(1.0), 0.4), wl * 0.8);
    alpha = max(alpha, wl);
    gSongK = 0.12;
    col = atmos(col, vW);
    if (lensUnder(gl_FragCoord.xy)) {
        vec3 dv = vW - uEye;
        float ds = length(dv) / uWhaleR.w;
        col = mix(medium(dv / max(ds * uWhaleR.w, 1e-6)), col * mix(vec3(1.0), uMedA * 2.0 + 0.35, 0.6), exp(-max(ds - 0.6, 0.0) * 0.55));
    }
    frag = vec4(col * alpha, alpha);
}
)";

// ---------------------------------------------------------------- props: the lighthouse, stone lanterns
// Meshes turned on the CPU (meters), toon-lit, a material per vertex: 0 stone, 1 white paint, 2 red paint, 3 the
// lamp's glass (glowing), 4 a dark roof, 5 rock, 6 a lantern's paper window (glowing).
inline const char* PROP_VS = R"(#version 330 core
layout(location = 0) in vec4 aA; // position (model), material
layout(location = 1) in vec4 aB; // normal, height fraction
uniform mat4 uVP;
uniform vec3 uRel;      // model origin - eye
uniform float uScale;
out vec3 vW;
out vec3 vN;
flat out float vMat;
out float vH;
void main() {
    vec3 w = aA.xyz * uScale;
    vW = uEye + uRel + w;
    vN = aB.xyz;
    vMat = aA.w;
    vH = aB.w;
    gl_Position = uVP * vec4(uRel + w, 1.0);
}
)";
inline const char* PROP_FS = R"(#version 330 core
in vec3 vW;
in vec3 vN;
flat in float vMat;
in float vH;
out vec4 frag;
uniform vec3 uMat[7];
uniform float uLamp;
uniform vec3 uLampC;
void main() {
    if (lensUnder(gl_FragCoord.xy)) discard;
    vec3 n = normalize(vN);
    vec3 v = normalize(uEye - vW);
    int m = int(vMat + 0.5);
    vec3 alb = uMat[m];
    if (m == 5) alb *= 0.85 + 0.3 * vnoise(vW.xz * 0.4 + vW.y * 0.3);
    float ndl = dot(n, uSunDir);
    vec3 col = alb * toonLight(ndl, mix(0.8, 1.0, vH));
    float rim = smoothstep(0.6, 0.78, 1.0 - max(dot(n, v), 0.0));
    col += uRimC * rim * smoothstep(-0.3, 0.3, ndl + 0.2) * 0.35 * alb * 2.0;
    float hs = seaH(vW);
    if (hs < 0.0) col = underWater(col, vW, length(vW - uEye) * 0.0012);
    if (m == 3 || m == 6) col = alb * 0.4 + uLampC * uLamp * (m == 3 ? 2.2 : 1.6);
    frag = vec4(atmos(col, vW), 0.0);
}
)";

// ---------------------------------------------------------------- toon trees and bushes
// One billboard per puff of foliage (a sphere with a scalloped leafy edge, its depth written as a sphere's), or a
// trunk (a cylinder impostor). Toon light: a cool shade, the leaf color, a sunlit band, painterly strokes, a warm rim.
inline const char* PUFF_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 i0; // position (meters), radius
layout(location = 2) in vec4 i1; // lit color, seed
layout(location = 3) in vec4 i2; // shade color, kind (0 a puff, 1 a trunk)
layout(location = 4) in vec4 i3; // trunk height, -, -, -
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
uniform float uMinPx, uWindPhase, uWind;
out vec2 vLocal;
out vec3 vCtr;
flat out float vRad;
flat out vec4 vI1;
flat out vec4 vI2;
flat out vec3 vI3;
flat out float vFade;
void main() {
    vI3 = i3.yzw;
    vec3 c = i0.xyz;
    float r = i0.w;
    float dist = length(c - uEye);
    float px = r / max(uMinPx * dist / 0.8, 1e-20);
    vI1 = i1;
    vI2 = i2;
    // (one that stands between the eye and the creature thins away: never a wall of leaves)
    vFade = i2.w > 0.5 ? smoothstep(i3.x * 0.8, i3.x * 1.6, dist) : smoothstep(min(3.5 * r, 0.9), min(7.5 * r, 2.2), dist);
    if (px < 0.25 || vFade < 0.02) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    if (i2.w > 0.5) {
        vec3 side = normalize(vec3(uCamR.x, 0.0, uCamR.z));
        vec3 w = c + side * aPos.x * r + vec3(0.0, 1.0, 0.0) * (aPos.y * 0.5 + 0.5) * i3.x;
        vLocal = aPos;
        vCtr = c;
        vRad = r;
        gl_Position = uVP * vec4(w - uEye, 1.0);
        return;
    }
    c += (uCamR * sin(uWindPhase * 1.3 + i1.w * 40.0)) * r * 0.03 * uWind;
    float s = max(r, uMinPx * dist * 0.6) * 1.15;
    vec3 w = c + (uCamR * aPos.x + uCamU * aPos.y) * s;
    vLocal = aPos * 1.15;
    vCtr = c;
    vRad = s / 1.15;
    gl_Position = uVP * vec4(w - uEye, 1.0);
}
)";
inline const char* PUFF_FS = R"(#version 330 core
in vec2 vLocal;
in vec3 vCtr;
flat in float vRad;
flat in vec4 vI1;
flat in vec4 vI2;
flat in vec3 vI3;
flat in float vFade;
out vec4 frag;
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
void main() {
    if (lensUnder(gl_FragCoord.xy)) discard;
    vec2 l = vLocal;
    float seed = vI1.w;
    if (vI2.w > 0.5) {
        // a trunk: a cylinder seen from the side
        float x = l.x;
        vec3 side = normalize(vec3(uCamR.x, 0.0, uCamR.z));
        vec3 fw = normalize(cross(side, vec3(0.0, 1.0, 0.0)));
        vec3 n = normalize(side * x - fw * sqrt(max(1.0 - x * x, 0.0)));
        vec3 col = vI2.rgb * toonLight(dot(n, uSunDir), 0.85);
        float cover = smoothstep(1.0, 0.85, abs(x)) * vFade;
        gl_FragDepth = gl_FragCoord.z; // (written on every path: left out, a trunk stood before everything)
        frag = vec4(atmos(col, vCtr) * cover, cover);
        return;
    }
    float rr = length(l);
    float th = atan(l.y, l.x);
    vec2 lq = l * 4.2 + seed * 31.0;
    float edge = 0.95 + 0.05 * sin(th * 5.0 + seed * 40.0) + 0.18 * abs(vnoise(lq) * 2.0 - 1.0) + 0.1 * (vnoise(lq * 3.1) - 0.5);
    float aa = max(fwidth(rr), 1e-4);
    float cover = clamp(0.5 - (rr - edge) / aa, 0.0, 1.0);
    if (cover <= 0.35 || vFade < 0.05) discard; // (a fainter edge would write its depth over what is behind it: a pale line round the crowns)
    cover *= vFade;
    float rn = min(rr / edge, 1.0);
    float z = sqrt(max(1.0 - rn * rn, 0.0));
    vec3 fwd = normalize(uEye - vCtr);
    vec3 nS = normalize(uCamR * l.x / edge + uCamU * l.y / edge + fwd * z);
    vec4 clip = uVP * vec4(vCtr + nS * vRad - uEye, 1.0);
    gl_FragDepth = clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
    vec3 n = normalize(nS * 0.55 + vI3 * 0.75 + vec3(0.0, 0.3, 0.0));
    float ndl = dot(n, uSunDir);
    vec2 sp = l * 2.8 + seed * 13.0;
    vec2 ci = floor(sp);
    vec2 f = fract(sp) - 0.5 - (hash2(ci) - 0.5) * 0.5;
    float ang = hash(ci + 5.0) * 0.8 + 0.2;
    f = vec2(cos(ang) * f.x + sin(ang) * f.y, -sin(ang) * f.x + cos(ang) * f.y);
    float stroke = smoothstep(0.3, 0.22, length(f * vec2(1.0, 2.3)));
    vec2 sp2 = l * 6.5 + seed * 5.0;
    vec2 c2 = floor(sp2);
    float leaf = smoothstep(0.42, 0.25, length((fract(sp2) - 0.5 - (hash2(c2) - 0.5) * 0.4) * vec2(1.0, 1.6)));
    float k = ndl + (stroke - 0.35) * 0.2 + (leaf - 0.35) * 0.14;
    float b1 = smoothstep(-0.32, 0.18, k), b2 = smoothstep(0.3, 0.8, k);
    vec3 col = mix(mix(vI2.rgb, uMidC * 0.35, 0.18), vI1.rgb * (uSunC * 0.35 + 0.6), b1);
    col = mix(col, vI1.rgb * (uSunC * 0.6 + 0.65) + uSunGlow * 0.06, b2);
    // the low light through the leaves of its edge
    float bk = pow(max(dot(-fwd, uSunDir), 0.0), 2.0);
    col += (vI1.rgb * 0.8 + 0.1) * uSunGlow * (0.25 + leaf * 0.5) * smoothstep(0.55, 1.0, rn) * (0.25 + bk) * (0.4 + 0.6 * smoothstep(-0.4, 0.5, dot(vI3, uSunDir) + nS.y * 0.4));
    frag = vec4(atmos(col, vCtr) * cover, cover);
}
)";

// ---------------------------------------------------------------- glows: spray, glints, grass, birds, balloons...
// World billboards (meters), premultiplied: 0 an orb of light (additive), 2 a glint, 3 a grass tuft, 4 a reed, 5 a
// seabird, 6 a satellite, 7 a hot-air balloon, 11 a floating paper lantern, 12 the lighthouse's beam (along i3), 13 a
// drop of spray, 14 a breath of dust.
inline const char* GLOW_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 i0; // world position, size (meters, radius)
layout(location = 2) in vec4 i1; // rgb, alpha
layout(location = 3) in vec4 i2; // mode, seed, spin, -
layout(location = 4) in vec4 i3; // the beam's direction (a blade's light, a bird's bank), param
uniform mat4 uVP;
uniform vec3 uEye, uCamR, uCamU;
uniform float uMinPx;
out vec2 vLocal;
flat out vec4 vB;
flat out vec4 vC;
flat out vec4 vD;
out float vDim;
void main() {
    float d = length(i0.xyz - uEye);
    vLocal = aPos;
    vB = i1;
    vC = i2;
    vD = i3;
    int mode = int(i2.x + 0.5);
    float px = i0.w / max(uMinPx * d / 0.8, 1e-20);
    if (mode == 12) {
        vec3 ax = normalize(i3.xyz);
        vec3 toE = normalize(uEye - i0.xyz);
        vec3 sd = normalize(cross(ax, toE));
        vDim = 1.0;
        float t = aPos.y * 0.5 + 0.5;
        vec3 w = i0.xyz + ax * t * i3.w + sd * aPos.x * i0.w * (0.15 + t);
        gl_Position = uVP * vec4(w - uEye, 1.0);
        return;
    }
    if (mode == 5 || mode == 6 || mode == 7 || mode == 11) {
        vDim = smoothstep(0.6, 2.0, px);
        vec3 w = i0.xyz + (uCamR * aPos.x + uCamU * aPos.y) * max(i0.w, uMinPx * d * 1.6) * (mode == 11 ? 2.2 : 1.0);
        if (mode == 11) vLocal = aPos * 2.2;
        gl_Position = uVP * vec4(w - uEye, 1.0);
        return;
    }
    if (mode == 3 || mode == 4) {
        vDim = smoothstep(1.5, 5.0, px);
        vec3 side = normalize(vec3(uCamR.x, 0.0, uCamR.z));
        vec3 w = i0.xyz + side * aPos.x * i0.w * 1.2 + vec3(0.0, 1.0, 0.0) * (aPos.y + 1.0) * i0.w;
        gl_Position = uVP * vec4(w - uEye, 1.0);
        return;
    }
    float minS = uMinPx * d * (mode == 13 ? 1.6 : 2.2);
    float s = max(i0.w, minS);
    vDim = min(1.0, sq(i0.w / max(minS, 1e-20)) + 0.35);
    vec3 w = i0.xyz + (uCamR * aPos.x + uCamU * aPos.y) * s;
    gl_Position = uVP * vec4(w - uEye, 1.0);
}
)";
inline const char* GLOW_FS = R"(#version 330 core
in vec2 vLocal;
flat in vec4 vB;
flat in vec4 vC;
flat in vec4 vD;
in float vDim;
out vec4 frag;
uniform vec3 uLens;
uniform float uTimeL, uLite;
void main() {
    if (vC.x != 0.0 && gl_FragCoord.y < uLens.x + uLens.y * (sin(gl_FragCoord.x * uLens.z + uTimeL * 2.1) + 0.6 * sin(gl_FragCoord.x * uLens.z * 2.3 - uTimeL * 1.7))) discard;
    int mode = int(vC.x + 0.5);
    float r = length(vLocal);
    if (mode == 12) {
        // the lighthouse's beam: a soft cone of light
        float t = vLocal.y * 0.5 + 0.5;
        float v = exp(-sq(vLocal.x * 1.8)) * (1.0 - t) * smoothstep(0.0, 0.04, t);
        frag = vec4(vB.rgb * v * vB.a, 0.0);
        return;
    }
    if (mode == 11) {
        // a floating paper lantern: a round ribbed globe lit from within, on its little raft, its halo
        vec2 q = vLocal - vec2(0.0, 0.05);
        float aw = fwidth(q.x) + 0.01;
        float R = length(q / vec2(0.5, 0.42));
        float globe = smoothstep(1.0 + aw * 2.0, 1.0 - aw, R);
        float rib = 0.5 + 0.5 * cos(q.y / 0.42 * 14.0 + 1.5 * q.x * q.x);
        vec3 paper = mix(vB.rgb * vec3(1.0, 0.62, 0.42), vB.rgb * 1.25 + 0.18, exp(-dot(q - vec2(0.0, -0.1), q - vec2(0.0, -0.1)) * 5.5)) * (0.9 + 0.12 * rib);
        paper *= mix(1.0, 0.68, smoothstep(0.7, 1.0, R));
        float cap = smoothstep(aw, 0.0, max(abs(q.x) - 0.17, abs(abs(q.y) - 0.42) - 0.035));
        float raft = smoothstep(aw, 0.0, length(max(abs(vLocal - vec2(0.0, -0.5)) - vec2(0.34, 0.02), 0.0)) - 0.03);
        vec3 col = mix(paper, vec3(0.13, 0.06, 0.05), max(cap, raft) * (1.0 - globe * 0.3));
        float a = max(globe, max(cap, raft)) * vB.a * vDim;
        vec3 halo = vB.rgb * (exp(-dot(q, q) * 2.2) * 0.2) * vB.a * smoothstep(2.1, 1.2, length(q));
        frag = vec4(col * a + halo * (1.0 - a), a);
        return;
    }
    if (mode == 5) {
        // a seabird: two long wings gliding and beating, darker tips, banking into its turns
        float fl = mix(sin(vC.z), 0.25, vC.w);
        float ca = cos(vD.w), sa = sin(vD.w);
        vec2 q = vec2(ca * vLocal.x - sa * vLocal.y, sa * vLocal.x + ca * vLocal.y);
        float x = abs(q.x);
        float wingY = fl * 0.35 * x + 0.25 * x - 0.32 * x * x;
        float wing = smoothstep(0.13, 0.04, abs(q.y - wingY)) * step(x, 0.98) * (1.0 - smoothstep(0.75, 0.98, x) * 0.5);
        float body = smoothstep(0.18, 0.08, length(q * vec2(1.0, 1.8)));
        vec3 c = mix(vB.rgb, vB.rgb * 0.35, smoothstep(0.7, 0.9, x));
        float a = max(wing, body) * vB.a * vDim;
        frag = vec4(c * a, a);
        return;
    }
    if (mode == 6) {
        vec2 q = vLocal;
        float body = step(abs(q.x), 0.16) * step(abs(q.y), 0.2);
        float panel = step(abs(q.x), 0.92) * step(0.24, abs(q.x)) * step(abs(q.y), 0.13);
        float strut = step(abs(q.y), 0.025) * step(abs(q.x), 0.9);
        vec3 pc = mix(vec3(0.15, 0.3, 0.85), vec3(0.4, 0.7, 1.0), step(0.5, fract(q.x * 6.0)));
        vec3 col = body > 0.5 ? vec3(1.0, 0.8, 0.3) : panel > 0.5 ? pc : vec3(0.85);
        float a = max(max(body, panel), strut) * vB.a * vDim;
        col += vec3(1.0) * exp(-dot(q, q) * 30.0) * (0.5 + 0.5 * sin(vC.z * 3.0));
        frag = vec4(col * a, a);
        return;
    }
    if (mode == 7) {
        vec2 q = vLocal - vec2(0.0, 0.15);
        float env = length(q * vec2(1.0, 0.92 + 0.25 * step(q.y, 0.0) * (-q.y)));
        float in_ = smoothstep(0.66, 0.62, env + max(-q.y - 0.35, 0.0) * 0.9);
        float stripe = step(0.5, fract((q.x / max(sqrt(max(0.42 - q.y * q.y, 0.02)), 0.1)) * 2.5 + 0.25));
        vec3 col = mix(vB.rgb, vec3(1.0, 0.97, 0.9), stripe * 0.85);
        col *= 0.75 + 0.35 * smoothstep(0.4, -0.4, q.x - q.y * 0.3);
        float basket = step(abs(vLocal.x), 0.1) * step(abs(vLocal.y + 0.83), 0.07);
        float rope = step(abs(abs(vLocal.x) - 0.12 + (vLocal.y + 0.7) * 0.25), 0.012) * step(-0.78, vLocal.y) * step(vLocal.y, -0.5);
        col = basket > 0.5 ? vec3(0.55, 0.32, 0.15) : rope > 0.5 ? vec3(0.4) : col;
        // the burner's glow, at dusk
        col += vec3(1.0, 0.6, 0.25) * exp(-sq(vLocal.x / 0.08) - sq((vLocal.y + 0.62) / 0.08)) * vC.z;
        float a = max(max(in_, basket), rope) * vB.a * vDim;
        frag = vec4(col * a, a);
        return;
    }
    if (mode == 3 || mode == 4) {
        // slender blades curving in the wind (vC.z), dark at their foot, the light in their tips; a reed's long leaves
        // and its brown heads
        float y = vLocal.y * 0.5 + 0.5;
        float cov = 0.0, tip = 0.0, sd = 0.0;
        float px = fwidth(vLocal.x);
        for (int i = 0; i < (uLite > 0.5 ? 5 : 8); i++) {
            float fi = float(i);
            float h1 = hash1(vC.y * 31.0 + fi), h2 = hash1(vC.y * 17.0 + fi * 3.1), h3 = hash1(vC.y * 7.0 + fi * 1.7);
            float h = 0.45 + 0.53 * h1;
            float t = y / h;
            if (t >= 1.0) continue;
            float x = (h2 - 0.5) * 0.7 + ((h2 - 0.5) * 0.9 + (h3 - 0.5) * 0.5 + vC.z) * t * t * (mode == 4 ? 0.8 : 1.0);
            float w = (mode == 4 ? 0.036 : 0.05) * pow(1.0 - t, 0.7) + px * 0.35;
            float inside = smoothstep(w + px * 0.5, w - px * 0.5, abs(vLocal.x - x));
            if (inside > cov) { cov = inside; tip = t; sd = h3; }
        }
        vec3 c = vB.rgb * mix(0.38, 1.0, smoothstep(0.0, 0.8, tip)) * (0.8 + 0.4 * sd) + vD.rgb * smoothstep(0.35, 1.0, tip) * 0.5;
        float a = cov * vB.a * vDim * smoothstep(0.0, 0.06, y);
        if (mode == 4) {
            for (int i = 0; i < 2; i++) {
                float hx = (hash1(vC.y * 23.0 + float(i)) - 0.5) * 0.6, hh = 0.68 + 0.2 * hash1(vC.y * 29.0 + float(i));
                vec2 hc = vec2(hx + vC.z * 0.6, hh);
                float st = smoothstep(0.014 + px, 0.014, abs(vLocal.x - hx - vC.z * 0.6 * sq(y / hh))) * step(y, hh);
                float head = smoothstep(1.0, 1.0 - px / 0.03, length((vec2(vLocal.x, y) - hc) / vec2(0.032, 0.09)));
                c = mix(c, vec3(0.3, 0.17, 0.1) * min(0.3 + 2.2 * vB.g, 1.0) + vD.rgb * 0.3 * smoothstep(-0.02, 0.03, vLocal.x - hc.x), max(head, st * 0.8));
                a = max(a, max(head, st) * vB.a * vDim);
            }
        }
        frag = vec4(c * a, a);
        return;
    }
    if (mode == 14) {
        // a breath of moon dust
        float al = exp(-r * r * 4.0) * smoothstep(1.0, 0.7, r) * vB.a * vDim * 0.5;
        frag = vec4(vB.rgb * al, al);
        return;
    }
    if (mode == 13) {
        // a drop of spray: a soft white bead, a brighter edge
        float in_ = smoothstep(1.0, 0.8, r);
        vec3 c = vB.rgb * (0.8 + 0.3 * smoothstep(0.4, 0.95, r) + 0.2 * smoothstep(0.0, -0.6, vLocal.y));
        float al = in_ * vB.a * vDim * 0.9;
        frag = vec4(c * al, al);
        return;
    }
    float v = mode == 2 ? exp(-r * r * 22.0) + 0.25 * exp(-r * r * 5.0) : exp(-r * r * 14.0) * 1.2 + 0.4 * exp(-r * r * 3.0);
    v *= smoothstep(1.0, 0.8, r);
    frag = vec4(vB.rgb * v * vB.a * vDim, 0.0);
}
)";

// ---------------------------------------------------------------- the aurora trailing from the fins
// Ribbons built on the CPU every frame (a strip per fin tip): curtains of light, green at their foot to violet at
// their top, rays running along them, fading toward their end.
inline const char* RIBBON_VS = R"(#version 330 core
layout(location = 0) in vec4 aA; // position - eye, u along
layout(location = 1) in vec4 aB; // v across, alpha, seed, -
uniform mat4 uVP;
out vec2 vUV;
out vec2 vS;
void main() {
    vUV = vec2(aA.w, aB.x);
    vS = aB.yz;
    gl_Position = uVP * vec4(aA.xyz, 1.0);
}
)";
inline const char* RIBBON_FS = R"(#version 330 core
in vec2 vUV;
in vec2 vS;
out vec4 frag;
uniform vec3 uAuroraC, uAurora2C;
uniform float uTime;
void main() {
    float u = vUV.x, v = vUV.y;
    if (vS.y > 50.0) {
        // the wake of a fin's tip: a soft thread, its heart bright, paling and turning to the second hue with its age
        float x = v * 2.0 - 1.0;
        float body = exp(-x * x * 26.0) * 0.9 + exp(-x * x * 4.0) * 0.2 * (1.0 - x * x);
        vec3 c = mix(mix(uAuroraC, vec3(1.0), 0.35 * exp(-u * 5.0)), uAurora2C, smoothstep(0.25, 0.95, u));
        frag = vec4(c * body * vS.x * smoothstep(0.0, 0.03, u) * pow(1.0 - u, 1.4), 0.0);
        return;
    }
    float rays = 0.6 + 0.4 * vnoise(vec2(u * 46.0 + vS.y * 9.0, uTime * 0.6));
    float body = smoothstep(0.0, 0.16, v) * exp(-v * 2.4) * 1.5 * (1.0 - v);
    vec3 c = mix(uAuroraC, uAurora2C, smoothstep(0.1, 0.8, v));
    float a = body * rays * vS.x * smoothstep(0.0, 0.1, u) * pow(1.0 - u, 1.3);
    frag = vec4(c * a, 0.0);
}
)";

// ---------------------------------------------------------------- clouds
inline const char* CLOUD_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 i0; // world position, radius
layout(location = 2) in vec4 i1; // seed, alpha, -, -
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
out vec2 vLocal;
out vec3 vW;
flat out vec4 vI;
void main() {
    vLocal = aPos;
    vI = i1;
    vec3 w = i0.xyz + (uCamR * aPos.x + uCamU * aPos.y) * i0.w;
    vW = w;
    gl_Position = uVP * vec4(w - uEye, 1.0);
}
)";
inline const char* CLOUD_FS = R"(#version 330 core
in vec2 vLocal;
in vec3 vW;
flat in vec4 vI;
out vec4 frag;
uniform vec3 uCloudLit, uCloudShade, uCamR, uCamU;
uniform float uOpen, uSpray;
// A puff's billows: rounded lobes over lobes, in its outline and its relief.
float bill(vec2 p) { return 0.25 + 1.1 * abs(vnoise(p) * 2.0 - 1.0); }
float lobes(vec2 q, float s) {
    vec2 o = vec2(s * 37.0, s * 11.0);
    return (vnoise(q * 1.9 + o) - 0.5) * 0.3 + (bill(q * 2.9 + o * 1.7) - 0.55) * 0.13 + (bill(q * 6.3 + o * 2.3) - 0.55) * 0.05;
}
void main() {
    if (lensUnder(gl_FragCoord.xy)) discard;
    vec2 q = vLocal;
    float s = vI.x;
    float r = length(q);
    float lb = lobes(q, s);
    float edge = 0.8 + lb;
    float dr = edge - r;
    float aa = max(fwidth(r) * 1.5, 1e-4);
    // (its outline: a painted edge, crisp over the light heads, melting toward the feet)
    float feet = smoothstep(0.1, -0.6, q.y);
    float cover = smoothstep(0.0, aa + 0.05 + 0.4 * feet, dr) * smoothstep(1.0, 0.94, r);
    if (uSpray < 0.0) {
        // (cloud, dust, light thrown up: soft volumes melting into one another)
        float n2 = vnoise(q * 3.4 + s * 41.0) * 0.6 + vnoise(q * 8.0 + s * 17.0) * 0.4;
        cover = mix(cover, smoothstep(0.0, 0.75, 1.0 - r + (n2 - 0.5) * 0.5) * smoothstep(1.0, 0.75, r), -uSpray);
    }
    if (uSpray > 0.0) {
        // (water thrown up: torn, streaked with its fall, thin at its edge)
        float n1 = vnoise(vec2(q.x * 7.0, q.y * 1.8) + s * 53.0) * 0.55 + vnoise(vec2(q.x * 17.0, q.y * 5.0) + s * 31.0) * 0.45;
        cover = mix(cover, smoothstep(r * 1.25 - 0.42, r * 1.25 + 0.12, n1) * smoothstep(1.0, 0.7, r), uSpray);
    }
    if (cover < 0.01) discard;
    vec3 fwd = normalize(uEye - vW);
    float rn = min(r / max(edge, 0.3), 1.0);
    float e = 0.05;
    // (small on the screen: its broad form only)
    float fine = smoothstep(0.06, 0.015, fwidth(q.x));
    vec2 so = vec2(s * 37.0, s * 11.0);
    float rl = vnoise(q * 3.2 + so) + 0.35 * vnoise(q * 7.0 + so * 1.7) * fine;
    vec2 gr = vec2(vnoise((q + vec2(e, 0.0)) * 3.2 + so) + 0.35 * vnoise((q + vec2(e, 0.0)) * 7.0 + so * 1.7) * fine - rl,
                   vnoise((q + vec2(0.0, e)) * 3.2 + so) + 0.35 * vnoise((q + vec2(0.0, e)) * 7.0 + so * 1.7) * fine - rl) / e;
    vec3 n0 = uCamR * q.x + uCamU * q.y + fwd * sqrt(max(1.0 - rn * rn, 0.0));
    vec3 nrm = normalize(normalize(n0) + (uCamR * gr.x + uCamU * gr.y) * 0.22 * (0.4 + 0.6 * fine));
    float above = smoothstep(0.02, 0.25, fwd.y);
    nrm = normalize(mix(nrm, normalize(vec3(0.0, 1.0, 0.0) + nrm * 0.6), above));
    // one light over the whole cloud: by the puff's height in it, the relief drawn in it softly
    float H = vI.w + q.y * 0.28;
    float back = pow(max(dot(-fwd, uSunDir), 0.0), 3.0);
    float k = dot(nrm, uSunDir) * mix(0.42, 0.2, back) + nrm.y * 0.16 + (H - 0.38) * 0.95 + 0.26 * (1.0 - fine) + 0.34 * above;
    vec3 shade = mix(uCloudShade, uMidC, 0.3) + uHorizonC * 0.12;
    vec3 col = mix(shade * mix(1.05, 0.88, fine), mix(shade, uCloudLit, 0.5), smoothstep(-0.35, 0.12, k));
    col = mix(col, uCloudLit * 0.98, smoothstep(0.08, 0.5, k));
    col += uSunGlow * exp(-sq((k - 0.08) / 0.16)) * 0.13;
    // the light through its thin edges when the sun is behind it
    col += (uSunGlow * 0.8 + uSunC * 0.25) * back * smoothstep(0.24, 0.02, dr) * (1.0 - 0.7 * feet) * 0.9;
    col += uWGlowC * whaleLight(vW - uEye) * 0.5 * smoothstep(-0.2, 0.4, k);
    col = atmos(col, vW);
    // dissolving into the sea of clouds (vI.z): its shade lifted toward the sea's sunlit tops, never darker
    col = max(col, mix(col, atmos(uCloudLit * 0.9, vW), vI.z));
    float a = cover * vI.y;
    if (uSong.w > 0.0) a *= 1.0 - 0.75 * songAt(songMd(normalize(vW - uEye))).x * uOpen;   // (the song opens them)
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- the sea of clouds (a shell, seen from above)
// The cloud layer as a relief: billows on the planet's sphere (their height from soft rounded noises at every scale a
// pixel resolves), found along the ray in a few steps, lit softly from the sun's side, blue in the valleys.
inline const char* SEA_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan;
uniform mat4 uVP;
uniform float uCloudY, uDrift, uFade, uPix;
uniform vec3 uCloudLit, uCloudShade;
const float R = 6.371e6;
uniform float uPuff, uCover;
uniform float uHead;   // the billows' size now (meters): it grows with the height, so they always read as clouds
// 0 .. 1 the layer's fullness; n: the planet's normal, foot: a pixel's size; oct: octaves
vec3 gWarp = vec3(0.0); // (the drift, the great swirls: worked out once a pixel)
float dens(vec3 n, float foot, int oct) {
    n += gWarp;
    float v = 0.0, w = 0.0;
    float sc = 921600.0;      // from the great swirls down to the heads
    float lo = oct <= 3 ? -0.7 : oct == 4 ? -1.7 : -3.4;
    for (int i = 0; i < 12; i++) {
        float lg = log2(sc / uHead);
        // (its spectrum: the heads and their clumps, a wide swell under them, a fraying of small ones)
        float amp = lg > 0.0 ? exp(-sq(lg / 2.1)) : exp(-sq(lg / 2.4)) * 0.8;
        amp = max(amp - 0.05, 0.0) * smoothstep(sc * 0.7, sc * 0.2, foot) * smoothstep(lo, lo + 0.9, lg);
        if (lg < lo) break;
        if (amp > 0.0) {
            float nz = vnoise3(n * (R / sc) + float(i) * 3.3);
            nz = mix(nz, 0.1 + 1.15 * sqrt(sq(nz * 2.0 - 1.0) + 0.045), uPuff * smoothstep(3.0, 1.0, lg));   // (round heads, creases between)
            v += (nz - 0.5) * amp;
            w += sq(amp);
        }
        sc *= 0.4;
        if (sc < 250.0) break;
    }
    return 0.5 + v / sqrt(max(w, 1e-4)) * 0.27;
}
float shell(vec3 d, vec3 oc, float top, float b) {
    float h = uEye.y - top, Rc = R + top;
    float c0 = dot(uEye.xz, uEye.xz) + h * (h + 2.0 * Rc);
    float disc = b * b - c0;
    if (c0 < 0.0 || disc <= 0.0 || b > 0.0) return -1.0;
    return c0 / (-b + sqrt(disc));
}
void main() {
    if (lensUnder(gl_FragCoord.xy)) discard;
    vec3 d = normalize(uLook + uCamR * (vUv.x * 2.0 - 1.0) * uTan.x + uCamU * (vUv.y * 2.0 - 1.0) * uTan.y);
    vec3 oc = vec3(uEye.x, uEye.y + R, uEye.z);
    float b = dot(d, oc);
    // the relief's height: a kilometre near, nothing once a pixel is as large
    float t1 = shell(d, oc, uCloudY, b);
    if (t1 < 0.0) discard;
    float foot = t1 * uPix;
    {
        vec3 n = normalize(oc + d * t1);
        gWarp = vec3(uDrift, 0.0, uDrift * 0.3) / R + vec3(0.0, 0.0, 0.02 * sin(n.y * 9.0 + n.x * 4.0))
              + (vec3(vnoise3(n * 3.0 + 1.0), vnoise3(n * 3.0 + 7.0), vnoise3(n * 3.0 + 13.0)) - 0.5) * 0.06;
    }
    float NS = uLite > 0.5 ? 5.0 : 11.0;
    float H = min(uHead * 1.1, (uAlt - uCloudY) * 0.7) * smoothstep(uHead * 0.12, uHead * 0.03, foot);
    float t = t1, v;
    vec3 p = uEye + d * t1;
    if (H > 1.0) {
        float t0 = shell(d, oc, uCloudY + H, b);
        if (t0 < 0.0) t0 = 0.0;
        t0 = max(t0, t1 - H * 14.0);
        // (down through the layer until it is under the billows' height)
        float lo = t0;
        t = t1;
        float pv = 1.0, ph = 0.0;
        for (int i = 1; i <= 11; i++) {
            float s = float(i) / NS;
            if (s > 1.001) break;
            float ti = mix(t0, t1, s);
            vec3 pi = uEye + d * ti;
            float hh = 1.0 - s;
            float g = smoothstep(uCover, uCover + 0.42, dens(normalize(oc + d * ti), foot * 1.5, 3)) - hh;
            if (g > 0.0) { t = mix(lo, ti, clamp(ph / max(ph + g, 1e-4), 0.0, 1.0)); break; }
            ph = -g;
            lo = ti;
        }
        p = uEye + d * t;
    }
    vec3 n = normalize(oc + d * t);
    v = dens(n, foot, uLite > 0.5 ? 4 : 6);
    float cover = smoothstep(uCover, uCover + 0.09, v);
    if (cover < 0.01) discard;
    float e = max(foot * 2.0, uHead * 0.32);
    vec3 sT = normalize(uSunDir - n * dot(uSunDir, n) + 1e-5);
    float vs = dens(normalize(n + sT * (e / R)), foot, uLite > 0.5 ? 3 : 4), v2 = uLite > 0.5 ? mix(v, vs, 2.0) : dens(normalize(n + sT * (e * 3.5 / R)), foot * 2.0, 3);
    float lit = smoothstep(-0.1, 0.12, dot(n, uSunDir));
    // the light: the slopes turned to the sun, the heads over the valleys
    float k = 0.44 + (v - vs) * 3.4 + (v - v2) * 1.5 + (v - uCover - 0.2) * 0.8;
    vec3 shade = mix(uCloudShade, uMidC, 0.35) * mix(0.85, 1.0, smoothstep(uCover, uCover + 0.2, v));
    vec3 col = mix(shade, mix(shade, uCloudLit, 0.55), smoothstep(0.05, 0.42, k));
    col = mix(col, uCloudLit * 0.98, smoothstep(0.38, 0.85, k));
    col += uSunGlow * exp(-sq((k - 0.42) / 0.2)) * 0.12;
    vec3 vd = -d;
    col += uSunGlow * pow(max(dot(-vd, uSunDir), 0.0), 4.0) * smoothstep(0.35, 0.8, k) * 0.35;
    col += uWGlowC * whaleLight(p - uEye) * 0.35;
    col *= mix(0.12, 1.0, lit);
    col = atmos(col, p);
    if (uSong.w > 0.0) {
        // light in its valleys
        vec2 s = songAt(songM(p - uEye));
        float lw, l0 = level(uHead * 2.0, lw);   // (its colors at scales fixed in the world)
        col += mix(uSongC, uSongC2, smoothstep(0.3, 0.7, mix(vnoise3(n * (R / l0)), vnoise3(n * (R / (2.0 * l0))), lw))) * smoothstep(0.62, 0.1, k) * (s.x * 0.6 + s.y * 0.8);
    }
    float a = cover * uFade * smoothstep(0.0, 0.01, -dot(d, normalize(oc)));
    // (its depth pulled a little toward the eye: the planet's under it, at a nearly equal depth far out)
    vec4 clip = uVP * vec4((p - uEye) * 0.995, 1.0);
    gl_FragDepth = clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- the swell (THE LEAP)
// The surface it dives under and bursts out of, as a real relief round it: long slow waves, and the great ones thrown out
// where it breaks out, where it falls back and on the bars. Water at the water's stages (the same water, drawn by the same
// function), a sea of cloud in the sky, of light in orbit, of dust over the Moon. A grid in body lengths, in its path's
// axes, melting into the scene at its edge.
inline const char* SWELL_GLSL = R"(
uniform vec3 uStO, uStA, uStU, uStS;   // the surface under the path's point (from the eye), the axes (a length each)
uniform vec2 uStEye;                   // the eye's place on it
uniform float uRun, uSwT, uSwA;        // how far the pattern has gone by, its clock, its height
uniform vec4 uWv[5];                   // the waves thrown: where, their age, their height
float swell(vec2 q) {
    vec2 p = q + vec2(uRun, 0.0);
    float h = 0.0;
    float x = dot(p, vec2(0.35, 1.0)) * 1.15 + uSwT * 0.75 + 0.8 * sin(p.x * 0.5);
    h += pow(0.5 + 0.5 * sin(x), 1.6) * 0.55;
    h += pow(0.5 + 0.5 * sin(dot(p, vec2(-0.6, 0.85)) * 2.1 + uSwT * 1.05 + 0.5 * sin(p.y * 0.9)), 1.5) * 0.26;
    h += (0.5 + 0.5 * sin(dot(p, vec2(0.9, 0.5)) * 4.3 + uSwT * 1.5)) * 0.1;
    h = (h - 0.4) * uSwA;
    for (int i = 0; i < 5; i++) {
        if (uWv[i].w <= 0.0) continue;
        float r = length(q - uWv[i].xy), f = r - 0.12 - 1.15 * uWv[i].z;
        float k = uWv[i].w * exp(-uWv[i].z * 0.3) / (1.0 + 0.14 * r);
        h += k * (exp(-sq(f / 0.42)) - 0.4 * exp(-sq((f + 0.85) / 0.5)));
    }
    // (calm under the lens: never a wall in the eye)
    float e = length(q - uStEye);
    return h * smoothstep(0.25, 1.15, e);
}
)";
inline const char* SWELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aQ;
uniform mat4 uVP;
out vec3 vW;
out vec2 vQ;
out float vH;
out vec2 vG;
void main() {
    float h = swell(aQ);
    const float e = 0.05;
    vG = vec2(swell(aQ + vec2(e, 0.0)) - h, swell(aQ + vec2(0.0, e)) - h) / e;
    vec3 r = uStO + uStA * aQ.x + uStU * h + uStS * aQ.y;
    vW = uEye + r;
    vQ = aQ;
    vH = h;
    gl_Position = uVP * vec4(r, 1.0);
}
)";
inline const char* SWELL_FS = R"(#version 330 core
in vec3 vW;
in vec2 vQ;
in float vH;
in vec2 vG;
out vec4 frag;
uniform vec4 uMat;      // how much of water, cloud, light, dust
uniform float uSwK, uPixM, uEdge;
uniform vec3 uCloudLit, uCloudShade;
void main() {
    if (lensUnder(gl_FragCoord.xy)) discard;
    vec3 rel = vW - uEye;
    float dist = length(rel);
    vec3 v = rel / dist;
    if (dot(v, normalize(uStU) - normalize(uStA) * vG.x - normalize(uStS) * vG.y) > 0.0) discard;   // (its underside: the medium's)
    float L = uWhaleR.w, foot = dist * uPixM;
    float edge = 1.0 - smoothstep(uEdge * 0.55, uEdge, length(vQ - uStEye));
    vec2 p = vQ + vec2(uRun, 0.0);
    float g = length(vG);
    vec3 col = vec3(0.0);
    float a = 1.0;
    float cr = smoothstep(0.02, 0.2, vH);                       // toward the crests
    if (uMat.x > 0.0) {
        float dep, calm;
        float e = waterE(vW.xz, dep, calm);
        if (e < 0.0) discard;
        vec3 light = mix(vec3(0.95), uSunC, 0.4);
        // the light through the wave where it stands thin against it
        vec3 body = mix(uDeepC, uShallowC, clamp(0.3 + 1.7 * vH, 0.0, 1.0)) * light;
        body += (uShallowC * 0.8 + uSunGlow * 0.12) * cr * smoothstep(0.05, 0.6, dot(vG, normalize(vQ - uStEye + 1e-4))) * 0.9;
        body += uWGlowC * whaleLight(rel) * 0.3;
        gSlope = -(normalize(uStA).xz * vG.x + normalize(uStS).xz * vG.y) * -1.0;
        vec3 w = waterSurface(body, vW, v, foot);
        // its foam: lace on the crests, torn behind them
        float n1 = uLite > 0.5 ? abs(vnoise(p * 4.6) + vnoise(p * 7.9 + 3.0) - 1.0) * 1.3 : caustics(p * 3.1 + vG * 0.5, uSwT * 0.7), n2 = vnoise(p * 2.3 + 5.0);
        float lace = smoothstep(0.26, 0.05, n1) * smoothstep(0.35, 0.7, n2 + cr * 0.45 - 0.15);
        float cap = smoothstep(0.11, 0.26, vH + 0.09 * (n2 - 0.5)) * smoothstep(0.75, 0.25, n1);
        w = mix(w, vec3(0.97, 0.99, 1.0) * (uSunC * 0.6 + uMidC * 0.4 + 0.12), clamp(lace * 0.4 * cr + cap * 0.6, 0.0, 0.7));
        w /= 1.0 + max(w - 0.45, 0.0) * 1.1;   // (no white glare under the lens)
        col += w * uMat.x;
        a = mix(a, 1.0, uMat.x);
    }
    if (uMat.x < 1.0) {
        // the seas of the sky: billows
        vec2 q1 = p * 1.6, q2 = p * 4.1 + 7.0;
        float b0 = vnoise(q1), b1 = abs(vnoise(q2) * 2.0 - 1.0), b2 = abs(vnoise(p * 9.0 + 3.0) * 2.0 - 1.0) * smoothstep(0.2, 0.03, foot / L);
        const float e = 0.12;
        vec2 gb = vec2(abs(vnoise(q2 + vec2(e, 0.0)) * 2.0 - 1.0) - b1, abs(vnoise(q2 + vec2(0.0, e)) * 2.0 - 1.0) - b1) / e * 0.35
                + vec2(vnoise(q1 + vec2(e, 0.0)) - b0, vnoise(q1 + vec2(0.0, e)) - b0) / e * 0.7;
        vec2 gg = vG + gb;
        vec3 n = normalize(normalize(uStU) - normalize(uStA) * gg.x - normalize(uStS) * gg.y);
        float full = b0 * 0.6 + b1 * 0.3 + b2 * 0.12;
        float k = 0.42 + dot(n, uSunDir) * 0.5 + vH * 1.4 + (full - 0.45) * 0.9;
        vec3 sh = mix(uCloudShade, uMidC, 0.35);
        vec3 cl = mix(sh * 0.9, mix(sh, uCloudLit, 0.55), smoothstep(0.1, 0.5, k));
        cl = mix(cl, uCloudLit * 0.98, smoothstep(0.45, 0.95, k));
        cl += uSunGlow * exp(-sq((k - 0.5) / 0.2)) * 0.12 + uWGlowC * whaleLight(rel) * 0.4;
        vec3 li = mix(uMedB * 1.2, uMedA * 1.5, smoothstep(0.15, 0.8, k)) + uSongC * smoothstep(0.55, 1.1, k) * 0.4 + uSongC2 * smoothstep(0.5, 0.1, k) * 0.1 + uSongC * cr * 0.18 + uWGlowC * whaleLight(rel) * 0.5;
        vec3 du = vec3(0.6, 0.585, 0.57) * (0.1 + 1.05 * smoothstep(0.15, 0.95, k)) * mix(vec3(1.0), uSunC, 0.4) + uShadowC * 0.12;
        col += cl * uMat.y + li * uMat.z + du * uMat.w;
        // (torn at its edge, never a disc)
        edge = smoothstep(0.0, 0.35, edge + (full - 0.5) * 1.1 * (1.0 - edge) - 0.18 * (1.0 - edge));
        a = mix(edge, edge * 0.96, 1.0);
    } else a = edge;
    col = atmos(col, vW);
    a *= uSwK;
    if (a < 0.01) discard;
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- composite: the world upscaled, the bloom, stars
// The sky (reduced resolution) into the multisampled target, with its depth (so the pads still hide the koi).
inline const char* UPSAMPLE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSky, uDepth;
void main() {
    frag = texture(uSky, vUv);
    gl_FragDepth = texture(uDepth, vUv).r;
}
)";
// The world is drawn mirrored (it swims left to right, on the left of the well): uv.x flipped here.
inline const char* COMP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWorld, uBloomT;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan, uRes;
uniform float uBloomK, uTwinkle, uTime, uSat;
uniform vec4 uSong;
uniform vec3 uSongC, uWDir;
uniform float uLite;
uniform float uSoft, uSoftG;  // (THE LEAP: the contrast eased behind them as it passes, round the scene's own lightness)
uniform vec4 uCalm;   // the HUD's ground kept to one side: x: how much, y: dark (0) or light (1); zw: the view's half size (board units)
uniform vec4 uColL, uColR;
vec3 rayDir(vec2 uv) { return normalize(uLook + uCamR * (uv.x * 2.0 - 1.0) * uTan.x + uCamU * (uv.y * 2.0 - 1.0) * uTan.y); }
void main() {
    vec2 uv = vec2(1.0 - vUv.x, vUv.y);
    vec4 w = texture(uWorld, uv);
    if (any(isnan(w)) || any(isinf(w))) w = vec4(0.0);
    vec3 c = w.rgb + texture(uBloomT, uv).rgb * uBloomK;
    float vis = w.a;
    if (vis > 0.002) {
        vec3 d = rayDir(uv);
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
            if (rr < (L == 0 ? 0.1 : L == 1 ? 0.13 : 0.16)) {
                vec2 o = (g + 0.25 + 0.5 * starHash2(g + 3.1)) * cell;
                vec2 dd = Ji * (sp - o);
                float b = pow(starHash(g + 7.7), L == 0 ? 2.0 : 2.6);
                float rad = (L == 0 ? 0.55 : 0.7) + 0.75 * b * float(L) * 0.6 + 0.1;
                float tw = 1.0 + uTwinkle * sin(uTime * (1.2 + 3.0 * starHash(g + 1.3)) + rr * 80.0);
                vec3 tint = mix(vec3(0.7, 0.85, 1.0), vec3(1.0, 0.88, 0.7), starHash(g + 9.1));
                st += tint * exp(-dot(dd, dd) / (rad * rad)) * b * max(tw, 0.0) * (L == 0 ? 0.7 : 1.5) * fade;
            }
        }
        // the song draws the stars together: great figures, line after line behind each wave
        if (uSong.w > 0.0) {
            float t = uSong.y - (0.1 + 0.95 * acos(clamp(dot(d, uWDir), -1.0, 1.0))) * 1.25;
            if (t > 0.0) {
                const float C = 74.0;
                vec2 q = sp / (C * max(uRes.y / 1080.0, 0.5)), g = floor(q);
                float best = 1e9, dot_ = 1e9;
                int hi = uLite > 0.5 ? 0 : 1;
                for (int y = -1; y <= hi; y++)
                    for (int x = -1; x <= hi; x++) {
                        vec2 a = g + vec2(x, y);
                        vec2 pa = a + 0.2 + 0.6 * starHash2(a + 91.0);
                        dot_ = min(dot_, length(Ji * ((pa - q) * C * max(uRes.y / 1080.0, 0.5))));
                        for (int e = 0; e < 3; e++) {
                            vec2 b = a + (e == 0 ? vec2(1.0, 0.0) : e == 1 ? vec2(0.0, 1.0) : vec2(1.0, 1.0));
                            float hh = starHash(a * 1.7 + float(e) * 13.0 + 5.0);
                            if (hh > (e == 2 ? 0.13 : 0.4)) continue;
                            // (each line drawn from its first star, a wave or two after the front)
                            float gr = clamp((t - hh * 2.2 * uSong.z) / 0.8, 0.0, 1.0);
                            if (gr <= 0.0) continue;
                            vec2 pb = b + 0.2 + 0.6 * starHash2(b + 91.0), ab = (pb - pa) * gr;
                            float k = clamp(dot(q - pa, ab) / max(dot(ab, ab), 1e-6), 0.0, 1.0);
                            best = min(best, length(Ji * ((q - pa - ab * k) * C * max(uRes.y / 1080.0, 0.5))));
                        }
                    }
                float px1 = max(uRes.y / 1080.0, 0.6);
                float wv = exp(-fract(t / uSong.z) * 4.0);
                st += uSongC * uSong.w * (exp(-best * best / (0.9 * px1 * px1)) * (0.45 + 0.7 * wv) + exp(-best / (5.0 * px1)) * 0.08);
                st += (uSongC * 0.4 + 0.6) * uSong.w * smoothstep(0.0, 0.5, t) * exp(-dot_ * dot_ / (4.5 * px1 * px1)) * (0.9 + 0.8 * wv);
            }
        }
        c += st * vis;
    }
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = max(mix(vec3(l), c, uSat), 0.0);
    if (uCalm.x > 0.0) {
        // behind the HUD's columns and corners the scene stays on one side of the lettering's ink: its lightest parts
        // eased down (or its darkest up), over a wide soft reach: no edge, no box
        vec2 q = (vUv * 2.0 - 1.0) * uCalm.zw;
        float m = 0.0;
        for (int i = 0; i < 2; i++) {
            vec4 r = i == 0 ? uColL : uColR;
            vec2 k = max(abs(q - (r.xy + r.zw) * 0.5) - (r.zw - r.xy) * 0.5, 0.0);
            m = max(m, exp(-dot(k, k) * 0.075));
        }
        vec2 k1 = max(abs(q - vec2(-uCalm.z + 3.2, uCalm.w - 1.0)) - vec2(2.8, 0.5), 0.0), k2 = max(abs(q - vec2(-uCalm.z + 3.2, -uCalm.w + 1.4)) - vec2(2.8, 0.8), 0.0);
        m = max(m, exp(-dot(k1, k1) * 0.2));
        m = max(m, exp(-dot(k2, k2) * 0.2));
        float g = pow(max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-5), 0.4545);
        // (the lettering keeps its side up to 0.56, down to 0.44)
        float lo = g < 0.44 ? g : 0.44 + 0.095 * (1.0 - exp(-(g - 0.44) / 0.095)), hi = g > 0.56 ? g : 0.56 - 0.095 * (1.0 - exp(-(0.56 - g) / 0.095));
        float gt = mix(min(g, lo), max(g, hi), uCalm.y);
        float to = mix(g, gt, m * uCalm.x);
        to = mix(to, uSoftG + (to - uSoftG) * 0.45, m * uSoft);
        c = c * pow(to / g, 2.2);
        
    }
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
        for (int x = -1; x <= 1; x++) {
            vec3 t = texture(uSrc, vUv + vec2(x, y) * uTexel).rgb;
            c += any(isnan(t)) || any(isinf(t)) ? vec3(0.0) : t; // (a stray NaN would spread into a dark square)
        }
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

// ---------------------------------------------------------------- motes over the board, the gauge
inline const char* SPRITE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, size (radius, board units), mode
layout(location = 2) in vec4 aB; // rgb, alpha
layout(location = 3) in vec4 aC; // param, param2, -, -
uniform mat4 uVP;
out vec2 vLocal;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
void main() {
    vLocal = aPos;
    vA = aA; vB = aB; vC = aC;
    gl_Position = uVP * vec4(aA.xy + aPos * aA.z, 0.0, 1.0);
}
)";
inline const char* SPRITE_FS = R"(#version 330 core
in vec2 vLocal;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
out vec4 frag;
uniform float uPxPerUnit;
void main() {
    int mode = int(vA.w + 0.5);
    float r = length(vLocal);
    vec3 c = vB.rgb;
    if (mode == 1) {
        // the gauge: a faint ring, the charge a bright arc from the top, clockwise
        float px = 1.0 / max(vA.z * uPxPerUnit, 1e-3);
        float ring = exp(-sq((r - 0.8) / max(px * 1.2, 0.012)));
        float ang = atan(vLocal.x, vLocal.y);
        if (ang < 0.0) ang += 6.2831853;
        float on = step(ang, vC.x * 6.2831853);
        float arc = exp(-sq((r - 0.8) / max(px * 2.5, 0.03))) * on;
        float halo = exp(-sq((r - 0.8) / 0.12)) * on * 0.35 * (0.6 + 0.4 * vC.y);
        float v = ring * 0.35 + arc + halo;
        frag = vec4(c * v * vB.a, 0.0);
        return;
    }
    if (mode == 3) {
        // a bubble: a thin bright ring, a glint
        float px = 1.0 / max(vA.z * uPxPerUnit, 1e-3);
        float ring = exp(-sq((r - 0.75) / max(px * 1.5, 0.06)));
        float gl = exp(-dot(vLocal - vec2(-0.3, 0.3), vLocal - vec2(-0.3, 0.3)) * 40.0);
        frag = vec4(c * (ring * 0.8 + gl + 0.12 * smoothstep(0.8, 0.0, r)) * vB.a, 0.0);
        return;
    }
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
    float a = uWellA * (1.0 - smoothstep(-0.02, 0.06, dw)) + uWellA * 0.28 * exp(-max(dw, 0.0) * 1.4) * step(0.0, dw);
    for (int i = 0; i < 2; i++) {
        vec4 r = i == 0 ? uColL : uColR;
        vec2 q = (w - (r.xy + r.zw) * 0.5) / ((r.zw - r.xy) * 0.5 + vec2(1.2, 1.0));
        a = max(a, uColA * exp(-pow(abs(q.x), 3.0) * 1.4 - pow(abs(q.y), 4.0) * 1.2));
    }
    float rail = clamp(1.2 - abs(dw) * uPx * 0.8, 0.0, 1.0) * 0.8;
    rail *= smoothstep(10.3, 8.0, w.y) * 0.5 + 0.5;
    vec3 c = uVeil * a + uRail * rail * uRailA;
    frag = vec4(c, a);
}
)";

// ---------------------------------------------------------------- pieces: koi-scale enamel
// Each piece one shape (its cells merge): a glossy enamel, deeper toward its middle, covered in fine overlapping
// scales that catch the light row by row, a bright inner rim, a wet glint at the top. The ghost is the rim alone; a
// cleared cell melts into bubbles of light.
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, mask
layout(location = 2) in vec4 aB; // tint rgb, alpha
layout(location = 3) in vec4 aC; // mode (0 piece, 1 ghost), erase 0..1, shine, drain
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

void main() {
    int mode = int(vC.x + 0.5);
    float aa = max(length(fwidth(vLocal)) * 0.7071, 1e-4);
    int mk = int(vA.w + 0.5);
    {
        bool hx = vLocal.x < 0.0 ? has(mk, 0) : has(mk, 1);
        bool vy = vLocal.y < 0.0 ? has(mk, 2) : has(mk, 3);
        if ((hx && abs(vLocal.x - 0.0005) > 0.5005) || (vy && abs(vLocal.y - 0.0005) > 0.5005)) discard;
    }
    float sd = shapeSdf(vLocal, mk, 0.05);
    float inside = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, sd);
    float e = -sd;
    vec3 tint = vB.rgb;
    float rimW = max(aa * 1.6, 0.035);
    float rim = smoothstep(rimW + aa, rimW - aa, e) * inside;
    vec3 hi = mix(tint, vec3(1.0), 0.6);
    if (mode == 1) {
        float a = (rim * 0.85 + inside * 0.07) * vB.a;
        vec3 c = mix(hi, uBridgeInk, uBridge);
        frag = vec4(c * a, a);
        return;
    }
    // enamel, one clear color: a rounded edge in the light (from the top left), a soft gloss under its top edge, a
    // skin of wide koi scales, each a little paler at its free edge
    const float g = 0.05, d1 = 0.012;
    vec2 gr = vec2(shapeSdf(vLocal + vec2(d1, 0.0), mk, g) - shapeSdf(vLocal - vec2(d1, 0.0), mk, g),
                   shapeSdf(vLocal + vec2(0.0, d1), mk, g) - shapeSdf(vLocal - vec2(0.0, d1), mk, g)) / (2.0 * d1);
    float l = dot(gr, vec2(-0.42, 0.9));
    float bev = smoothstep(0.17, 0.03, e);
    vec3 col = tint * (0.86 + 0.1 * clamp(vLocal.y + 0.5, 0.0, 1.0));
    vec2 q = vWorld * 2.0;
    q.x += step(1.0, mod(floor(q.y), 2.0)) * 0.5;
    vec2 f = fract(q) - vec2(0.5, 1.0);
    float sc = length(f * vec2(1.0, 0.8));
    float w = fwidth(q.x) + 0.02;
    float in_ = smoothstep(0.05, 0.16, e) * (1.0 - 0.6 * smoothstep(0.05, 0.11, fwidth(q.x)));
    float body = smoothstep(0.56 + w, 0.56 - w, sc);
    col *= 1.0 - 0.13 * in_ * (1.0 - body * smoothstep(0.1, 0.56, sc));
    col = mix(col, hi, 0.3 * in_ * smoothstep(0.045 + w, 0.0, abs(sc - 0.53)));
    col *= 1.0 + bev * l * (l > 0.0 ? 0.35 : 0.42);
    col = mix(col, hi * 1.05, 0.5 * smoothstep(0.35, 0.9, l) * smoothstep(0.035, 0.0, abs(e - 0.085)));
    // a slow shimmer, like light under water
    float sheen = pow(max(0.0, 0.5 + 0.5 * sin((vWorld.x * 0.9 - vWorld.y * 0.6) * 1.1 - uTime * 0.5)), 10.0);
    col += tint * sheen * 0.12 * in_;
    rimW = max(aa * 1.3, 0.022);
    rim = smoothstep(rimW + aa, rimW - aa, e) * inside;
    col = mix(col, mix(tint, vec3(1.0), 0.45 + 0.25 * l), rim);
    float drain = vC.w;
    col = mix(col, vec3(dot(col, vec3(0.3, 0.5, 0.2))) * 0.35, drain);
    float keep = 1.0;
    float erase = vC.y;
    if (erase > 0.0) {
        // melting into bubbles: holes open, round, growing
        vec2 bq = vWorld * 6.0;
        vec2 bi = floor(bq);
        float bd = length(fract(bq) - 0.5 - (hash2(bi) - 0.5) * 0.4);
        float br = erase * 1.2 * (0.6 + 0.6 * hash(bi + 3.0));
        keep = smoothstep(br - 0.05, br + 0.05, bd) * (1.0 - smoothstep(0.6, 1.0, erase));
        col = mix(col, hi * 1.4, smoothstep(0.0, 0.5, erase));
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
    c *= 1.0 - 0.22 * dot(q, q) * 2.0;
    c = c / (1.0 + max(c - 0.75, 0.0) * 0.7);
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    c += (hash(gl_FragCoord.xy + 0.5) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

} // namespace skywhale_shaders
