#pragma once
// ISLANDS' shaders above the water, and those of the well (see islands.cpp; under the water: under_shaders.hpp).
//
// The world is drawn relative to the eye (the camera at the origin, so every float stays small) and bent by the sea's
// curvature (each vertex dropped by curv * d^2 / 2, d its horizontal distance; the curvature grows with the altitude, so
// the horizon curves only from high up). Lit in linear light by one sun (or the moon) and the sky, a thin haze over the
// distances, then a filmic curve.
// Passes: once for each hour, the clouds all round, into a panorama; the seabed (the height of the ground under the water
// and its distance) for the sea to see through; the main pass (the sky, the islands, what stands on them, their trees'
// shadows, then the sea as one fullscreen pass: the curved surface hit per pixel, its ripples, the sand seen through the
// water by its depth, the sky in it, the sun's path, the foam on the shores, the boats' wakes), the cascades, the lights.
// The detail comes from small repeating textures (textures.cpp), mipmapped: calm far away, no shimmer.
#include <string>

#include "dropturn.hpp"

namespace islands_shaders {

// The film's curve, each surface through it as it is drawn (edges smoothed after it: no hard bright ones)
inline const char* FILM = R"(
vec3 film(vec3 x) {
    x = max(x, 0.0);
    x = clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
    return max(mix(vec3(dot(x, vec3(0.2126, 0.7152, 0.0722))), x, 0.98), 0.0);
}
)";

// ---------------------------------------------------------------- common: the hour's colours, the sky, the haze
inline const char* COMMON = R"(
uniform vec3 uSunDir;
uniform vec3 uEye;          // the camera's position (world)
uniform float uCurv, uTime, uDip, uHaze;
// the variant's colours, linear, those of the light with its strength
#define P_SUN 0
#define P_AMB 1
#define P_BOUNCE 2
#define P_SKY_TOP 3
#define P_SKY_HOR 4
#define P_GLOW 5
#define P_FOG 6
#define P_CLOUD_LIT 7
#define P_CLOUD_SHADE 8
#define P_SAND 9
#define P_SAND_WET 10
#define P_GRASS 11
#define P_JUNGLE 12
#define P_CROWN 13
#define P_ROCK 14
#define P_CLIFF 15
#define P_DEEP 16
#define P_REEF 17
#define P_FOAM 18
uniform vec3 uPal[19];
uniform sampler2D uNoiseT, uWaveT, uCrownT, uCausT, uCloudT;
// The sky along a direction (no disc, no cloud): its gradient, the sun's glow (the horizon dips as the camera climbs).
vec3 skyCol(vec3 rd) {
    float e = max(rd.y + uDip, 0.0);
    vec3 c = mix(uPal[P_SKY_HOR], uPal[P_SKY_TOP], 1.0 - exp(-e * 4.2));
    float sd = max(dot(rd, uSunDir), 0.0);
    return c + uPal[P_GLOW] * (pow(sd, 6.0) * 0.35 + pow(sd, 40.0) * 0.5) * (0.35 + 0.65 * exp(-e * 3.0));
}
// The haze: thinner with the height, warmer toward the sun
float hazeK(float dist, vec3 rd) {
    float b = 1.0 / 700.0, dy = rd.y, base = uHaze * exp(-max(uEye.y, 0.0) * b);
    float f = abs(dy) > 1e-4 ? base * (1.0 - exp(-dist * dy * b)) / (dy * b) : base * dist;
    return 1.0 - exp(-max(f, 0.0));
}
vec3 hazeCol(vec3 rd) {
    float sd = max(dot(rd, uSunDir), 0.0);
    return uPal[P_FOG] + uPal[P_GLOW] * pow(sd, 6.0) * 0.4;
}
vec3 hazed(vec3 c, float dist, vec3 rd) { return mix(c, hazeCol(rd), hazeK(dist, rd)); }
// the shade of the clouds passing over, broad and soft
float cloudShade(vec2 p) { return mix(0.66, 1.0, smoothstep(0.34, 0.56, texture(uNoiseT, (p + uTime * vec2(5.0, 2.2)) / 5600.0).r)); }
)";

// ---------------------------------------------------------------- the clouds, all round, once for each hour
// (rgb: the light in them, the sky's, both times what they cover; a: what they cover. Across: the bearing; up: the square
// root of the elevation, finer near the horizon.)
inline const char* CLOUDS_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uSunDir;
uniform float uCover;
uniform int uSteps;
float h31(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float n3(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(h31(i), h31(i + vec3(1, 0, 0)), f.x), mix(h31(i + vec3(0, 1, 0)), h31(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(h31(i + vec3(0, 0, 1)), h31(i + vec3(1, 0, 1)), f.x), mix(h31(i + vec3(0, 1, 1)), h31(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
const float BASE = 900.0, TOP = 2500.0;
float cloud(vec3 p) {
    float h = (p.y - BASE) / (TOP - BASE);
    if (h < 0.0 || h > 1.0) return 0.0;
    vec3 q = vec3(p.xz / 3400.0, 7.3);
    float c = n3(q) * 0.6 + n3(q * 2.3 + 4.0) * 0.4;
    float top = clamp((c - (1.0 - uCover)) * 3.4, 0.0, 1.0);
    if (top <= 0.0) return 0.0;
    vec3 r = p / 620.0;
    float puff = 0.52 * (1.0 - abs(2.0 * n3(r) - 1.0)) + 0.28 * (1.0 - abs(2.0 * n3(r * 2.2 + 3.1) - 1.0)) + 0.2 * n3(r * 5.1 + 1.7);
    float d = top * (0.55 + 0.75 * puff) - h * 1.05 - 0.16 - 0.5 * (1.0 - puff);
    return clamp(d * 3.2, 0.0, 1.0) * smoothstep(0.0, 0.05, h);
}
void main() {
    float az = (vUv.x - 0.5) * 6.2831853, sn = vUv.y * vUv.y * 0.9;
    float cs = sqrt(max(1.0 - sn * sn, 0.0));
    vec3 rd = vec3(cos(az) * cs, sn, sin(az) * cs);
    // (the slab over the round earth: a sphere's)
    const float E = 900000.0;
    float b = E * rd.y;
    float t0 = -b + sqrt(b * b + 2.0 * E * BASE + BASE * BASE), t1 = min(-b + sqrt(b * b + 2.0 * E * TOP + TOP * TOP), t0 + 14000.0);
    float n = float(uSteps), dt = (t1 - t0) / n, T = 1.0, sun = 0.0, amb = 0.0, dist = 0.0;
    for (int i = 0; i < uSteps; i++) {
        float t = t0 + (float(i) + 0.5) * dt;
        vec3 p = rd * t;
        p.y = length(vec3(p.x, p.y + E, p.z)) - E;
        float d = cloud(p);
        if (d <= 0.0) continue;
        float l = 0.0;
        for (int k = 1; k <= 5; k++) l += cloud(p + uSunDir * 62.0 * float(k * k) * 0.5);
        float a = 1.0 - exp(-d * dt * 0.0062), h = clamp((p.y - BASE) / (TOP - BASE), 0.0, 1.0);
        // (the light through: a sharp part, and one scattered deeper in)
        float lit = 0.75 * exp(-l * 0.85) + 0.3 * exp(-l * 0.2);
        sun += T * a * lit;
        amb += T * a * (0.42 + 0.58 * sqrt(h * 2.2));
        dist += T * a * t;
        T *= 1.0 - a;
        if (T < 0.02) break;
    }
    float A = 1.0 - T;
    // (far ones thin away into the haze)
    float far = A > 0.0 ? exp(-max(dist / A - 9000.0, 0.0) / 24000.0) : 1.0;
    frag = vec4(sun, amb, 0.0, A) * far * smoothstep(0.0, 0.03, sn);
}
)";

// ---------------------------------------------------------------- the sky (fullscreen, behind everything)
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform mat4 uInvVP;
uniform float uStars, uDisc, uDiscR;
void main() {
    vec4 w = uInvVP * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec3 rd = normalize(w.xyz / w.w);
    vec3 c = skyCol(rd);
    float e = rd.y + uDip;
    // stars at night
    if (uStars > 0.01 && e > 0.0) {
        vec3 sp = rd * 150.0;
        vec3 si = floor(sp);
        float hs = fract(sin(dot(si, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
        vec3 fp = fract(sp) - 0.5;
        float sr = length(fp), sw = max(fwidth(sr), 0.02);
        c += vec3(0.55, 0.6, 0.72) * (1.0 - smoothstep(0.03, 0.05 + 2.0 * sw, sr)) * step(0.975, hs) * (0.3 + fract(hs * 91.7)) * uStars * smoothstep(0.04, 0.3, e);
    }
    // the sun's disc, or the moon's
    float r = acos(clamp(dot(rd, uSunDir), -1.0, 1.0));
    c += uPal[P_GLOW] * uDisc * (1.0 - smoothstep(uDiscR * 0.9, uDiscR * 1.1, r)) * smoothstep(-0.004, 0.012, e);
    // the clouds
    if (e > 0.0) {
        vec4 cl = textureLod(uCloudT, vec2(atan(rd.z, rd.x) / 6.2831853 + 0.5, sqrt(min(e / 0.9, 1.0))), 0.0);
        float sd = max(dot(rd, uSunDir), 0.0);
        vec3 lit = uPal[P_CLOUD_LIT] * cl.r + uPal[P_CLOUD_SHADE] * cl.g + uPal[P_GLOW] * cl.r * (1.0 - cl.a) * pow(sd, 8.0) * 1.2;
        float hz = exp(-e * 11.0) * 0.8;
        c = c * (1.0 - cl.a) + mix(lit, hazeCol(rd) * cl.a, hz);
    }
    frag = vec4(film(mix(c, hazeCol(rd), exp(-max(e, 0.0) * 34.0) * 0.6)), 0.0);
}
)";

// ---------------------------------------------------------------- the terrain (one grid per island)
inline const char* TERRAIN_VS = R"(#version 330 core
layout(location = 0) in float aH;
layout(location = 1) in vec4 aNrm;   // its slope (x, z), occlusion, sun: bytes
layout(location = 2) in vec4 aMat;   // sand, vegetation, rock, reef
uniform mat4 uVP;
uniform vec3 uOff;      // the island's center, relative to the eye
uniform vec3 uGrid;     // its half extent, the grid's step, its vertices a side
uniform float uCurv;
out vec3 vRel, vLocal, vNrm;
out vec4 vMat;
out vec2 vLight;
void main() {
    int n = int(uGrid.z + 0.5);
    vec3 pos = vec3(float(gl_VertexID % n) * uGrid.y - uGrid.x, aH, float(gl_VertexID / n) * uGrid.y - uGrid.x);
    vec3 rel = pos + uOff;
    rel.y -= 0.5 * uCurv * dot(rel.xz, rel.xz);
    vLocal = pos;
    vRel = rel;
    vec2 s = aNrm.xy * 255.0;
    s = (s - 256.0 * step(127.5, s)) / 127.0;
    vNrm = vec3(s.x, sqrt(max(1.0 - dot(s, s), 0.0)), s.y);
    vMat = aMat;
    vLight = aNrm.zw;
    gl_Position = uVP * vec4(rel, 1.0);
}
)";
// The seabed: its height over the sea, its reef, whether it is land, its distance.
inline const char* SEABED_FS = R"(#version 330 core
in vec3 vRel, vLocal, vNrm;
in vec4 vMat;
in vec2 vLight;
layout(location = 0) out vec4 frag;
void main() {
    float dist = length(vRel);
    frag = vec4(vLocal.y, vMat.w, max(vNrm.y, 0.0), vLocal.y > 0.15 ? -dist : dist);
}
)";
inline const char* TERRAIN_FS = R"(#version 330 core
in vec3 vRel, vLocal, vNrm;
in vec4 vMat;
in vec2 vLight;
layout(location = 0) out vec4 frag;
uniform float uSeed, uDry;
void main() {
    float dist = length(vRel), y = vLocal.y;
    vec3 rd = vRel / max(dist, 1e-3), N = normalize(vNrm);
    vec2 lp = vLocal.xz + uSeed * 37.0;
    vec4 nA = texture(uNoiseT, lp / 260.0), nB = texture(uNoiseT, lp / 46.0);
    float broad = nA.r, mid = nA.b * 0.5 + nB.r * 0.5;
    // the sand, darker where it is wet
    float wash = 0.55 + 0.35 * sin(uTime * 0.5 + (nA.g + nB.r) * 7.0);
    vec3 sand = mix(uPal[P_SAND_WET], uPal[P_SAND], smoothstep(wash - 0.3, wash + 0.4, y)) * (0.9 + 0.16 * nB.b + 0.06 * (nB.a - 0.5));
    // the forest: its crowns side by side, seen from above, of two sizes, lighter heads and dark gaps, clearings of grass
    vec4 k1 = texture(uCrownT, lp / 84.0), k2 = texture(uCrownT, lp.yx / 47.0 + 0.37), fine = texture(uNoiseT, lp / 11.0);
    vec4 k = mix(k1, k2, smoothstep(0.46, 0.54, nA.g));
    float gap = smoothstep(0.05, 0.75, k.b);
    vec3 wood = mix(uPal[P_JUNGLE], uPal[P_CROWN], smoothstep(0.1, 1.0, k.a * 0.6 + broad * 0.5)) * (0.3 + 0.95 * gap) * (0.72 + 0.56 * fine.b);
    vec3 grass = uPal[P_GRASS] * (0.7 + 0.3 * mid + 0.3 * fine.b);
    float open = smoothstep(0.60, 0.80, nA.b * 0.6 + broad * 0.4 + 0.14 * uDry + 0.12 * smoothstep(9.0, 2.0, y));
    vec3 green = mix(wood, grass, open);
    vec3 Nv = normalize(N + (vec3(k.x, 0.5, k.y) - 0.5) * (2.6 * (1.0 - open)) + (vec3(fine.r, 0.5, fine.g) - 0.5) * 0.7);
    // the rock: its beds along the height, cracks and stains down its faces (from two sides, as it turns)
    float side = smoothstep(0.35, 0.65, abs(N.x) / (abs(N.x) + abs(N.z) + 1e-3));
    vec2 pa = vec2(vLocal.x, y * 0.7), pb = vec2(vLocal.z, y * 0.7);
    vec4 r1 = mix(texture(uNoiseT, pa / 58.0), texture(uNoiseT, pb / 58.0), side);
    vec4 r2 = mix(texture(uNoiseT, pa * vec2(1.0, 0.2) / 21.0), texture(uNoiseT, pb * vec2(1.0, 0.2) / 21.0), side);
    float bed = texture(uNoiseT, vec2(uSeed * 0.1 + broad * 0.05, (y + r1.r * 5.0) / 72.0)).b;
    vec4 r3 = mix(texture(uNoiseT, pa / 8.0), texture(uNoiseT, pb / 8.0), side);
    float steep = 1.0 - N.y;
    vec3 rock = mix(uPal[P_ROCK], uPal[P_CLIFF], smoothstep(0.3, 0.62, bed + (r1.g - 0.5) * 0.5));
    rock *= 0.42 + 0.36 * r2.b + 0.34 * r1.b + 0.44 * r3.b;
    rock = mix(rock, green, smoothstep(0.62, 0.8, N.y + (r1.g - 0.5) * 0.4) * 0.85);
    vec3 Nr = normalize(N + vec3(r1.g - 0.5, (r1.b - 0.5) * 0.7, r2.r - 0.5) * 1.1 + (r3.rgb - 0.5) * 0.9);
    // which is where: borders broken by the noise
    float br = (mid - 0.5) * 0.7;
    float veg = smoothstep(0.42, 0.58, vMat.y + br) * (1.0 - smoothstep(0.62, 0.86, vMat.x + br * 0.6));
    float rk = max(smoothstep(0.34, 0.56, vMat.z + br * 0.7), smoothstep(0.5, 0.62, steep) * smoothstep(1.0, 2.5, y));
    vec3 col = mix(mix(sand, green, veg), rock, rk);
    N = normalize(mix(mix(N, Nv, veg), Nr, rk));
    // the light
    float leaf = veg * (1.0 - rk);
    float ndl = clamp((dot(N, uSunDir) + 0.25 * leaf) / (1.0 + 0.25 * leaf), 0.0, 1.0);
    float sun = vLight.y * vLight.y * (3.0 - 2.0 * vLight.y) * cloudShade(vRel.xz + uEye.xz);
    float ao = vLight.x * mix(1.0, 0.55 + 0.45 * k.b, leaf * (1.0 - open));
    vec3 lit = col * (uPal[P_SUN] * (ndl * sun) + uPal[P_AMB] * ((0.55 + 0.45 * N.y) * ao) + uPal[P_BOUNCE] * ((0.5 - 0.4 * N.y) * ao));
    // (leaves against the sun let it through)
    lit += col * uPal[P_SUN] * (pow(max(dot(rd, uSunDir), 0.0), 3.0) * 0.35 * leaf * sun);
    frag = vec4(film(hazed(lit, dist, rd)), 0.0);
}
)";

// ---------------------------------------------------------------- the trees' shadows on the ground: soft patches
inline const char* SHADE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iPos;   // the foot (relative to the eye), how wide
layout(location = 2) in vec4 iP;     // the ground's slope (x, z), how long, how dark
uniform mat4 uVP;
uniform vec3 uSunDir;
uniform float uCurv;
out vec2 vQ;
flat out float vA;
void main() {
    vQ = aCorner;
    vA = iP.w;
    vec2 d = normalize(-uSunDir.xz + 1e-4), s = vec2(-d.y, d.x);
    vec2 o = d * (iP.z * 0.5 + aCorner.x * (iP.z * 0.5 + iPos.w)) + s * aCorner.y * iPos.w;
    vec3 r = iPos.xyz + vec3(o.x, dot(o, iP.xy) + 0.12, o.y);
    r.y -= 0.5 * uCurv * dot(r.xz, r.xz);
    gl_Position = uVP * vec4(r, 1.0);
    gl_Position.z -= 0.0004 * gl_Position.w;
}
)";
inline const char* SHADE_FS = R"(#version 330 core
in vec2 vQ;
flat in float vA;
out vec4 frag;
uniform vec3 uTone;         // what is left of the light there
void main() {
    float r = dot(vQ, vQ);
    float a = (1.0 - smoothstep(0.1, 1.0, r)) * vA;
    frag = vec4(mix(vec3(1.0), uTone, a), 1.0);
}
)";

// ---------------------------------------------------------------- the objects (instanced meshes)
// Instance: a = position, seed; b = scale, material; c = color, param; d = rotation (quaternion).
inline const char* OBJ_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec2 aAux;
layout(location = 3) in vec4 iA;
layout(location = 4) in vec4 iB;
layout(location = 5) in vec4 iC;
layout(location = 6) in vec4 iD;
uniform mat4 uVP;
uniform vec3 uEye;
uniform float uCurv, uTime, uWind;
out vec3 vRel, vObj, vNrm;
out vec2 vAux;
flat out vec3 vCol, vSize;
flat out float vMat, vParam, vSeed;
vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
void main() {
    vec3 pos = aPos;
    vec3 nrm = aNrm;
    int mat = int(iB.w + 0.5);
    if (mat == 8 && aAux.x > 0.5) {
        // the palm's fronds sway in the breeze, more toward their tips
        float t = aAux.y;
        float ph = uTime * (1.1 + 0.3 * fract(iA.w * 7.0)) + iA.w * 40.0 + pos.x * 0.3 + pos.z * 0.2;
        pos += vec3(sin(ph), sin(ph * 1.3 + 1.0) * 0.6, cos(ph * 0.9)) * (0.12 + 0.18 * uWind) * t * t;
    }
    if (mat == 16 && aAux.x > 0.5) {
        // a bird's wing beats (or glides: param 0)
        float fl = sin(uTime * 9.0 + iA.w * 30.0) * iC.a;
        pos.y += fl * aAux.y * 0.28;
        nrm = normalize(vec3(0.0, 1.0, -fl * sign(pos.z) * 0.6));
    }
    vec3 obj = pos * iB.xyz;
    vec3 w = iA.xyz + qrot(iD, obj);
    vec3 rel = w - uEye;
    rel.y -= 0.5 * uCurv * dot(rel.xz, rel.xz);
    vRel = rel;
    vObj = obj;
    vNrm = qrot(iD, normalize(nrm / max(iB.xyz, vec3(1e-4))));
    vAux = aAux;
    vCol = iC.rgb;
    vSize = iB.xyz;
    vMat = iB.w;
    vParam = iC.a;
    vSeed = iA.w;
    gl_Position = uVP * vec4(rel, 1.0);
}
)";
// (UNDER: a hull seen from below the water, lit as what is there: under_shaders.hpp)
inline const char* OBJ_FS = R"(#version 330 core
in vec3 vRel, vObj, vNrm;
in vec2 vAux;
flat in vec3 vCol, vSize;
flat in float vMat, vParam, vSeed;
layout(location = 0) out vec4 frag;
uniform vec3 uWater, uWaterGlow, uRoomNight;
uniform vec3 uSailPal[7];   // the fleet's sail colors (the pieces')
uniform float uLights;      // the lights at night (windows, the pool, the lighthouse)
float band(float x, float w) {  // a band of stripes: 1 where fract(x) is in [0.5, 1), over a pixel w
    float d = abs(fract(x - 0.25) - 0.5) - 0.25;
    return clamp(0.5 - d / max(w, 1e-6), 0.0, 1.0);
}
float past(float e, float x, float w) { return smoothstep(e - w, e + w, x); }
void main() {
    vec3 world = vRel + uEye;
    int mat = int(vMat + 0.5);
    vec3 fw = fwidth(vObj);
    float fwang = fwidth(atan(vObj.z, vObj.x));
    fwang = fwang > 3.0 ? 0.0 : fwang;  // (not across the angle's wrap)
    vec4 grain = texture(uNoiseT, (vObj.xz + vObj.yy * vec2(0.7, 0.3)) / 9.0 + vSeed * 7.0);
    float dist = length(vRel);
    vec3 V = -vRel / max(dist, 1e-3), N = normalize(vNrm);
    if (dot(N, vRel) > 0.0) N = -N;
    vec3 alb = vCol, emit = vec3(0.0);
    float spec = 0.0, shin = 30.0, trans = 0.0, ao = 1.0;
    if (mat == 0) alb *= 0.93 + 0.1 * grain.g;           // render
    else if (mat == 1) {        // glass: the sky in it, the room's light at night
        float fr = pow(1.0 - max(dot(N, V), 0.0), 4.0);
        alb = vec3(0.03, 0.05, 0.07);
        emit = skyCol(reflect(-V, N)) * (0.16 + 0.6 * fr) + uRoomNight * uLights * step(0.5, vParam) * (vParam > 1.5 ? 4.0 : 1.0) * (0.7 + 0.5 * grain.r);
        spec = 0.8;
        shin = 120.0;
    } else if (mat == 2) {      // deck: its planks
        vec2 e = vSize.x > vSize.z ? vec2(vObj.x, vObj.z) : vec2(vObj.z, vObj.x);
        alb *= (0.8 + 0.2 * band(e.y / 0.32, (vSize.x > vSize.z ? fw.z : fw.x) / 0.32) * step(0.5, N.y)) * (0.85 + 0.3 * grain.b);
    } else if (mat == 3) alb *= 0.8 + 0.4 * grain.b;     // weathered wood
    else if (mat == 4) alb *= (0.72 + 0.28 * band(vObj.y * 1.6, fw.y * 1.6)) * (0.75 + 0.5 * grain.b); // thatch
    else if (mat == 5) {        // the pool
        alb = uWater;
        emit = uWaterGlow * uLights + skyCol(reflect(-V, N)) * 0.12;
    } else if (mat == 7) {      // foliage (param: 0 jungle, 1 olive, 2 cypress, 3 hedge)
        float f = fract(vSeed * 5.71), hy = vObj.y / max(vSize.y, 0.1) + 0.5;
        vec3 base = vParam < 0.5 ? mix(uPal[P_JUNGLE], uPal[P_CROWN], 0.15 + 0.7 * f) : vParam > 2.5 ? uPal[P_CROWN] : vCol;
        vec2 lq = abs(N.y) > 0.6 ? vObj.xz : vec2(vObj.x * N.z - vObj.z * N.x, vObj.y);
        vec4 tuft = texture(uNoiseT, lq / 9.0 + vSeed * 3.0), leaf = texture(uNoiseT, lq / 3.1 + vSeed);
        alb = base * (0.45 + 0.5 * tuft.b + 0.6 * leaf.b);
        N = normalize(N + (vec3(tuft.r, leaf.g, leaf.r) - 0.5) * 1.1);
        ao = 0.3 + 0.95 * smoothstep(0.15, 0.95, hy);
        trans = 0.4;
    } else if (mat == 8) {      // the palm: a trunk, fronds yellower toward their tips
        if (vAux.x < 0.5) alb = vec3(0.3, 0.23, 0.15) * (0.75 + 0.4 * grain.b);
        else if (vAux.x < 1.5) {
            alb = mix(uPal[P_JUNGLE] * 1.25, uPal[P_CROWN] * 1.35, smoothstep(0.2, 1.0, vAux.y) * 0.8 + 0.2 * fract(vSeed * 5.3));
            ao = 0.45 + 0.55 * smoothstep(0.0, 0.5, vAux.y);
            trans = 0.55;
        } else alb = vec3(0.2, 0.14, 0.06);
    } else if (mat == 9) {      // sail: cloth, the light through it (the fleet's: bands of the cleared row's colors)
        if (vParam > 0.5) {
            float code = vParam - 1.0;
            float n = code < 8.0 ? 1.0 : code < 64.0 ? 2.0 : code < 512.0 ? 3.0 : 4.0;
            float bnd = min(floor(vAux.y * n * 1.02), n - 1.0);
            float d = mod(floor(code / pow(8.0, n - 1.0 - bnd)), 8.0);
            int ti = int(d + 0.5) - 1;
            vec3 c = uSailPal[0];
            for (int k = 0; k < 7; k++) if (k == ti) c = uSailPal[k];
            alb = c;
        }
        trans = 0.6;
    } else if (mat == 10) {     // a hull: its paint, a stripe along the sheer, the deck
        if (vAux.x > 0.5) alb = vec3(0.45, 0.3, 0.17) * (0.85 + 0.3 * grain.b);
        else {
            float y = vObj.y / max(vSize.y, 1e-3), wy = fw.y / max(vSize.y, 1e-3);
            vec3 stripe = vParam > 2.5 ? vec3(0.5, 0.06, 0.06) : vParam > 1.5 ? vec3(0.03, 0.25, 0.33) : vec3(0.03, 0.06, 0.16);
            alb = mix(alb, stripe, past(-0.165, y, wy) * (1.0 - past(-0.065, y, wy)) * step(0.5, vParam));
            spec = 0.5;
            shin = 60.0;
        }
    } else if (mat == 11)       // canvas: an umbrella's stripes
        alb = mix(vCol, vec3(0.93, 0.9, 0.84), band(atan(vObj.z, vObj.x) / 6.2831853 * 8.0, fwang * 8.0 / 6.2831853));
    else if (mat == 12) alb = mix(uPal[P_ROCK], uPal[P_CLIFF], grain.r) * (0.65 + 0.6 * grain.b); // a boulder
    else if (mat == 13) emit = vCol * 4.0;               // a lamp
    else if (mat == 14) spec = 0.6;                      // metal
    else if (mat == 15) {       // the lighthouse: white with red bands
        float y = vObj.y / vSize.y + 0.5;
        alb = mix(vec3(0.9), vec3(0.62, 0.07, 0.05), band(y * 3.0 + 0.25, fw.y / vSize.y * 3.0) * step(0.15, y));
    } else if (mat == 16) {     // a seabird: white, a grey back, dark tips
        alb = vParam < 0.5 && vCol.r < 0.3 ? vCol : mix(vec3(0.9), vec3(0.5, 0.53, 0.57), step(0.5, vAux.x) * step(0.4, vAux.y));
        alb = mix(alb, vec3(0.05), step(0.5, vAux.x) * step(0.9, vAux.y));
        trans = 0.3;
    } else if (mat == 17)       // roof tiles: rows
        alb *= (0.76 + 0.24 * band(vObj.y * 5.0 / max(vSize.y, 0.1), fw.y * 5.0 / max(vSize.y, 0.1))) * (0.8 + 0.4 * grain.b);
    float nd = dot(N, uSunDir), cs = cloudShade(world.xz);
    float diff = clamp(nd, 0.0, 1.0) + trans * clamp(0.35 - nd, 0.0, 1.0) * 0.5;
    ao *= 0.72 + 0.28 * smoothstep(0.0, 1.8, world.y);
    vec3 col = alb * (uPal[P_SUN] * (diff * cs) + uPal[P_AMB] * ((0.6 + 0.4 * N.y) * ao) + uPal[P_BOUNCE] * ((0.5 - 0.5 * N.y) * ao));
    col += uPal[P_SUN] * (pow(max(dot(N, normalize(uSunDir + V)), 0.0), shin) * spec * cs * 0.5);
    col += alb * uPal[P_SUN] * (pow(max(dot(-V, uSunDir), 0.0), 4.0) * trans * 0.5);
    frag = vec4(film(hazed(col, dist, -V) + emit), 0.0);
}
)";

// ---------------------------------------------------------------- the sea (fullscreen: the curved surface per pixel)
inline const char* WATER_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform mat4 uInvVP, uVP;
uniform sampler2D uSeabed;
uniform vec2 uInvRes;
uniform vec3 uSigma;         // what the water takes of the light, a meter
uniform float uWave;         // the ripples' height
uniform vec4 uBoats[24];     // x z, heading, speed
uniform vec4 uBoatsB[24];    // length, beam, kind, -
uniform int uNumBoats;
void main() {
    vec4 w = uInvVP * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec3 rd = normalize(w.xyz / w.w);
    float alt = uEye.y;
    float dy = rd.y;
    if (dy >= -1e-5) discard;
    // the curved sea: alt + t dy + curv/2 (t h)^2 = 0, the near root
    float h2 = 1.0 - dy * dy;
    float a = 0.5 * uCurv * h2;
    float disc = dy * dy - 4.0 * a * alt;
    if (disc < 0.0) discard;
    float t = 2.0 * alt / (-dy + sqrt(disc));
    vec3 P = rd * t;
    vec4 clip = uVP * vec4(P, 1.0);
    gl_FragDepth = clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
    vec2 wp = P.xz + uEye.xz;
    float foot = t * 0.9 * uInvRes.y / max(-dy, 0.04);   // a pixel's footprint on the sea (stretched at grazing angles)
    // the depth under the surface: the floor's height under the sea (the seabed pass), filtered (bilinear over the valid
    // texels: a texel of ground well in front of this water, another island's, is no floor of it; no terrain there is the
    // deep)
    vec2 hp = gl_FragCoord.xy - 0.5;
    ivec2 h0 = ivec2(floor(hp));
    vec2 hf = hp - vec2(h0);
    ivec2 hm = textureSize(uSeabed, 0) - 1;
    vec4 y4, r4, v4;
    float cover = 0.0;
    for (int i = 0; i < 4; i++) {
        vec4 s = texelFetch(uSeabed, clamp(h0 + ivec2(i % 2, i / 2), ivec2(0), hm), 0);
        y4[i] = s.a == 0.0 ? -60.0 : s.r;
        r4[i] = s.g;
        v4[i] = s.a != 0.0 && abs(s.a) < t * 0.96 - 2.0 ? 0.0 : 1.0;
        cover += v4[i];
    }
    vec4 bw = vec4((1.0 - hf.x) * (1.0 - hf.y), hf.x * (1.0 - hf.y), (1.0 - hf.x) * hf.y, hf.x * hf.y) * v4;
    float bsum = max(bw.x + bw.y + bw.z + bw.w, 1e-4);
    float depth = cover > 0.0 ? clamp(-dot(y4, bw) / bsum, 0.0, 60.0) : 60.0, reef = dot(r4, bw) / bsum;
    // the ripples, of three sizes, each its own way; what is finer than a pixel is gone from them
    vec2 q1 = mat2(0.94, 0.34, -0.34, 0.94) * wp, q2 = mat2(0.77, -0.64, 0.64, 0.77) * wp, q3 = mat2(0.5, 0.87, -0.87, 0.5) * wp;
    vec4 w1 = texture(uWaveT, q1 / 170.0 + uTime * vec2(0.011, 0.004)), w2 = texture(uWaveT, q2 / 47.0 + uTime * vec2(-0.021, 0.012)), w3 = texture(uWaveT, q3 / 12.0 + uTime * vec2(0.045, 0.02));
    vec2 g = (w1.xy - 0.5) * 0.20 + (w2.xy - 0.5) * 0.24 + (w3.xy - 0.5) * 0.22 * (1.0 - smoothstep(60.0, 420.0, t));
    float calm = smoothstep(0.0, 5.0, depth);
    g *= uWave * (0.35 + 0.65 * calm);
    vec3 N = normalize(vec3(-g.x, 1.0, -g.y));
    float cs = cloudShade(wp);
    // through it: the sand, the reef's patches, the light's net on them, dimmed on the way down and back
    float rr = max(0.66, sqrt(1.0 - h2 * 0.565));
    vec3 T = exp(-uSigma * depth * (1.0 + 1.0 / rr));
    vec4 bn = texture(uNoiseT, wp / 95.0), bf = texture(uNoiseT, wp / 23.0);
    vec4 ca = texture(uCausT, wp / 13.0 + uTime * vec2(0.021, 0.013)), cb = texture(uCausT, wp.yx / 17.0 - uTime * vec2(0.017, 0.022));
    float net = min(ca.r, cb.g) * 2.4 * (1.0 - smoothstep(120.0, 500.0, t)) * smoothstep(0.1, 0.9, depth);
    vec3 bed = mix(uPal[P_SAND] * (0.86 + 0.2 * bn.g), uPal[P_REEF] * (0.55 + 0.8 * bf.b), smoothstep(0.42, 0.62, reef * 0.75 + (bn.b - 0.5) * 0.7 + 0.1 * smoothstep(2.0, 6.0, depth)));
    float sunIn = uPal[P_SUN].g * max(uSunDir.y, 0.12) * cs;
    vec3 light = uPal[P_SUN] * max(uSunDir.y, 0.15) * cs * (0.85 + net) + uPal[P_AMB];
    vec3 deep = uPal[P_DEEP] * mix(0.82, 1.0, cs) * (0.94 + 0.12 * w1.b);
    vec3 thru = bed * light * T + deep * (1.0 - T);
    // the sky in it, more at a grazing angle (rippled: never a whole mirror)
    vec3 R = reflect(rd, N);
    R.y = abs(R.y) + 0.02;
    float F = 0.02 + 0.98 * pow(1.0 - max(dot(N, -rd), 0.0), 5.0);
    F = min(F, mix(0.75, 0.42, smoothstep(100.0, 4000.0, t)));
    vec3 col = mix(thru, skyCol(normalize(R)), F);
    // the sun's path
    float rough = clamp(foot / 2.5, 0.0, 1.0);
    vec3 H = normalize(uSunDir - rd), Hn = normalize(vec3(H.x * 0.8, H.y, H.z * 0.8));
    float nh = max(dot(N, H), 0.0), n0 = max(Hn.y, 0.0);
    col += uPal[P_SUN] * cs * (pow(nh, mix(900.0, 160.0, rough)) * mix(1.6, 0.5, rough) + pow(n0, 90.0) * 0.12) * (0.25 + 0.75 * F);
    // foam: the shore's wash coming and going, the surf on the reefs just under the surface
    float lace = mix(w2.a, texture(uWaveT, wp / 9.0 + uTime * vec2(0.008, 0.005)).a, 0.6), fl = 1.0 - smoothstep(900.0 + alt * 4.0, 6000.0 + alt * 8.0, t);
    float wash = 0.22 + 0.16 * sin(uTime * 0.5 + (texture(uNoiseT, wp / 260.0).g + bf.r) * 7.0);
    float edge = 1.0 - smoothstep(wash * 0.5, wash * 1.7 + min(foot * 0.05, 0.6), depth);
    float roll = fract(depth * 0.62 + uTime * 0.075 + bn.r * 1.7);
    float line = smoothstep(0.72, 0.9, roll) * (1.0 - smoothstep(0.93, 1.0, roll)) * (1.0 - smoothstep(0.7, 1.9, depth)) * smoothstep(0.15, 0.4, depth);
    float surf = smoothstep(0.35, 0.8, reef) * (1.0 - smoothstep(0.5, 1.6, depth)) * 0.8;
    float foam = max(max(edge * (0.55 + 0.6 * lace), line * smoothstep(0.2, 0.65, lace + 0.25 * bn.b)), surf * smoothstep(0.25, 0.7, lace)) * fl;
    // the boats' wakes: a white trail thinning behind the stern, the two arms of the V
    float aw0 = foot * 0.7;
    for (int i = 0; i < 24; i++) {
        if (i >= uNumBoats) break;
        vec2 d = wp - uBoats[i].xy;
        float L = uBoatsB[i].x, sp = uBoats[i].w;
        bool sailing = uBoatsB[i].z < 1.5;  // (sailboats leave a lighter, shorter wake than motorboats)
        float wl = sailing ? 6.0 + sp * 1.5 + L * 1.4 : 12.0 + sp * 5.0;
        if (dot(d, d) > (wl + L) * (wl + L)) continue;
        vec2 fw = vec2(cos(uBoats[i].z), sin(uBoats[i].z)), sd = vec2(-fw.y, fw.x);
        float along = -dot(d, fw) - L * 0.35, across = dot(d, sd), B = uBoatsB[i].y, sk = clamp(sp / 9.0, 0.0, 1.0);
        if (along < -L) continue;
        float al = max(along, 0.0), fade = 1.0 - smoothstep(0.0, wl * 0.9, al);
        float tw = B * 0.42 + al * 0.05;
        float trail = (1.0 - smoothstep(tw * 0.4, tw + aw0, abs(across))) * smoothstep(-L * 0.6, 0.0, along) * fade * (0.35 + 0.65 * lace);
        float arm = abs(abs(across) - al * 0.34 - B * 0.4), aw = 0.3 + al * 0.03;
        float vv = (1.0 - smoothstep(aw * 0.3, aw + aw0, arm)) * smoothstep(-1.0, 2.0, along) * fade * (0.3 + 0.7 * lace) * min(1.0, 1.2 * aw / max(aw0, 1e-3));
        foam = max(foam, max(trail * (sailing ? 0.5 : 0.9), vv * (sailing ? 0.25 : 0.5)) * (0.35 + 0.65 * sk));
    }
    vec3 white = uPal[P_FOAM] * (uPal[P_SUN] * (max(uSunDir.y, 0.2) * 0.8 * cs) + uPal[P_AMB]);
    col = mix(col, white, clamp(foam, 0.0, 0.94));
    frag = vec4(film(hazed(col, t, rd)), 0.0);
}
)";

// ---------------------------------------------------------------- the cascades, and the spray at their feet
inline const char* FALL_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;   // relative to the eye
layout(location = 1) in vec3 aAux;   // across (-1..1), down (meters), seed
uniform mat4 uVP;
uniform float uCurv;
out vec3 vAux, vRel;
void main() {
    vec3 rel = aPos;
    rel.y -= 0.5 * uCurv * dot(rel.xz, rel.xz);
    vAux = aAux;
    vRel = rel;
    gl_Position = uVP * vec4(rel, 1.0);
}
)";
// White water in streaks, thin at its sides.
inline const char* FALL_FS = R"(#version 330 core
in vec3 vAux, vRel;
out vec4 frag;
uniform float uRush;        // the falling water's clock
void main() {
    vec2 q = vec2(vAux.x * 0.11 + vAux.z * 5.0, (vAux.y * 0.4 - uRush * 6.0) / 90.0);
    float s = texture(uNoiseT, q).b * 0.55 + texture(uNoiseT, q * vec2(2.7, 1.9)).b * 0.45;
    float a = (1.0 - smoothstep(0.25, 1.0, abs(vAux.x) + (s - 0.5) * 0.7)) * smoothstep(0.22, 0.55, s + 0.25);
    vec3 c = uPal[P_FOAM] * (uPal[P_SUN] * 0.42 + uPal[P_AMB] * 0.9) * (0.72 + 0.4 * s);
    float d = length(vRel);
    frag = vec4(film(hazed(c, d, vRel / d)), 1.0) * (a * 0.92);
}
)";
inline const char* FOAM_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iPos;    // relative to the eye, radius
layout(location = 2) in vec4 iP;      // how dense, seed, -, -
uniform mat4 uVP;
uniform vec3 uRight, uUp;
uniform float uCurv;
out vec2 vQ;
out vec3 vRel;
flat out vec2 vP;
void main() {
    vQ = aCorner;
    vP = iP.xy;
    vec3 c = iPos.xyz;
    c.y -= 0.5 * uCurv * dot(c.xz, c.xz);
    vRel = c + (uRight * aCorner.x + uUp * aCorner.y) * iPos.w;
    gl_Position = uVP * vec4(vRel, 1.0);
}
)";
// Spray: a soft white puff.
inline const char* FOAM_FS = R"(#version 330 core
in vec2 vQ;
in vec3 vRel;
flat in vec2 vP;
out vec4 frag;
void main() {
    float r = length(vQ), n = texture(uNoiseT, vQ * 0.09 + vP.y * 3.0).g;
    float a = (1.0 - smoothstep(0.0, 1.0, r + (n - 0.5) * 0.9)) * vP.x * (1.0 - smoothstep(0.85, 1.0, r));
    vec3 c = uPal[P_FOAM] * (uPal[P_SUN] * (0.3 + 0.12 * vQ.y) + uPal[P_AMB]);
    float d = length(vRel);
    frag = vec4(film(hazed(c, d, vRel / d)), 1.0) * a;
}
)";

// ---------------------------------------------------------------- glows: additive sprites (lights at night, the beam)
inline const char* GLOW_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iPos;   // xyz (relative), size
layout(location = 2) in vec4 iCol;   // rgb, softness
uniform mat4 uVP;
uniform vec3 uRight, uUp;
out vec2 vQ;
out vec4 vCol;
void main() {
    vQ = aCorner;
    vCol = iCol;
    vec3 w = iPos.xyz + (uRight * aCorner.x + uUp * aCorner.y) * iPos.w;
    gl_Position = uVP * vec4(w, 1.0);
}
)";
inline const char* GLOW_FS = R"(#version 330 core
in vec2 vQ;
in vec4 vCol;
out vec4 frag;
void main() {
    float r = length(vQ);
    float core = (1.0 - smoothstep(0.0, 0.3, r)) * (1.0 - vCol.a);
    float halo = exp(-r * r * 6.0) * (1.0 - smoothstep(0.75, 1.0, r)) * (0.3 + vCol.a);
    frag = vec4(clamp(vCol.rgb * (core + halo), 0.0, 1.0), 0.0);
}
)";

// ---------------------------------------------------------------- the well: flat quads (panes, the sand of a hard drop)
inline const char* FLAT_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aCol;
layout(location = 2) in vec4 aQ;     // local coords (-1..1), softness x, y
uniform mat4 uVP;
out vec4 vCol;
out vec4 vQ;
void main() {
    vCol = aCol;
    vQ = aQ;
    gl_Position = uVP * vec4(aPos, 1.0);
}
)";
inline const char* FLAT_FS = R"(#version 330 core
in vec4 vCol;
in vec4 vQ;
out vec4 frag;
void main() {
    vec2 q = abs(vQ.xy);
    float a = 1.0;
    if (vQ.z > 0.0) a *= smoothstep(1.0, 1.0 - vQ.z, q.x);
    if (vQ.w > 0.0) a *= smoothstep(1.0, 1.0 - vQ.w, q.y);
    frag = vec4(vCol.rgb, vCol.a * a);
}
)";

// ---------------------------------------------------------------- the pieces: painted shells
// One quad a cell, the cells of a piece one shell: its relief, its growth lines follow the piece's own outline, so none
// runs between two cells. Instance: a = center xyz, size; b = color, its joined neighbours' mask; c = dull, alpha,
// kind (0 a piece, 1 the ghost, 2 its shadow), the cell's place in its piece and the piece's number (loc_).
inline const char* PIECE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iA;
layout(location = 2) in vec4 iB;
layout(location = 3) in vec4 iC;
uniform mat4 uVP;
out vec2 vP, vW;
flat out vec3 vCol;
flat out int vMask;
flat out vec4 vE;
void main() {
    vP = aCorner * 0.5;
    vW = vec2(mod(iC.w, 8.0), -floor(mod(iC.w / 8.0, 8.0))) + vP;
    vCol = iB.rgb;
    vMask = int(iB.a + 0.5);
    vE = vec4(iC.xyz, floor(iC.w / 64.0));
    gl_Position = uVP * vec4(iA.xy + aCorner * 0.5 * iA.w, iA.z, 1.0);
}
)";
inline const char* PIECE_FS = R"(#version 330 core
in vec2 vP, vW;
flat in vec3 vCol;
flat in int vMask;
flat in vec4 vE;
out vec4 frag;
uniform sampler2D uNoiseT;
bool on(int b) { return (vMask & b) != 0; }
// how far inside the piece's outline a point of the cell is (rounded at its corners, the inner ones too), and which way
// the outline lies
float inside(vec2 p, out vec2 g) {
    const float G = 0.03, RO = 0.17;
    bool L = on(1), R = on(2), U = on(4), D = on(8);
    float hx = p.x < 0.0 ? (L ? 9.0 : 0.5 - G) : (R ? 9.0 : 0.5 - G), hy = p.y < 0.0 ? (D ? 9.0 : 0.5 - G) : (U ? 9.0 : 0.5 - G);
    vec2 s = vec2(p.x < 0.0 ? -1.0 : 1.0, p.y < 0.0 ? -1.0 : 1.0), a = abs(p);
    vec2 q = a - vec2(hx, hy) + RO;
    float d = RO - (length(max(q, 0.0)) + min(max(q.x, q.y), 0.0));
    g = q.x > 0.0 && q.y > 0.0 ? s * normalize(q) : q.x > q.y ? vec2(s.x, 0.0) : vec2(0.0, s.y);
    // (an inner corner: two sides joined, not the cell across)
    int c = p.x < 0.0 ? (p.y < 0.0 ? 64 : 16) : (p.y < 0.0 ? 128 : 32);
    if (hx > 1.0 && hy > 1.0 && !on(c)) {
        vec2 o = max(vec2(0.5) - a, 1e-4);
        float r = length(o) - G;
        if (r < d) { d = r; g = s * normalize(o); }
    }
    return d;
}
)" DROP_TURN_GLSL R"(void main() {
    vec2 g;
    float d = inside(vP, g);
    float px = max(fwidth(vP.x), 1e-4);
    float cov = smoothstep(-0.7 * px, 0.7 * px, d);
    if (vE.z > 1.5) { // its shadow on the well
        frag = vec4(vCol, vE.y * smoothstep(-0.02, 0.16, d));
        return;
    }
    if (vE.z > 0.5) { // the ghost: its outline, a light fill
        float line = smoothstep(-0.7 * px, 0.7 * px, d) * (1.0 - smoothstep(0.075 - 0.7 * px, 0.075 + 0.7 * px, d));
        frag = vec4(mix(vCol, mix(vCol, vec3(1.0), 0.25), line), cov * mix(0.2, 0.96, line) * vE.y);
        return;
    }
    // the shell: swelling from its rim, its growth lines wandering along the outline, finer toward the rim
    float n = texture(uNoiseT, vW / 7.0 + vE.w * 0.37).r, n2 = texture(uNoiseT, vW / 2.6 + vE.w * 0.71).g;
    float x = clamp(d / 0.5, 0.0, 1.0);
    float u = pow(x, 0.72) * 3.4 + (n - 0.5) * 0.9;
    float rib = 0.5 - 0.5 * cos(u * 6.2831853);
    float slope = 0.85 * pow(1.0 - x, 1.7) + 0.2 * sin(u * 6.2831853) * smoothstep(0.03, 0.16, d) * (1.0 - smoothstep(0.5, 0.95, x));
    vec3 N = normalize(vec3(g * slope + (vec2(n, n2) - 0.5) * 0.3, 1.0));
    const vec3 L = vec3(-0.42, 0.72, 0.55), V = vec3(0.0, 0.0, 1.0);
    float df = dot(N, L);
    // its colour: paler growth bands, deeper at the rim, a breath of nacre where it turns
    vec3 own = turned(vCol, vE.x, clamp(x + 0.3 * (n - 0.5), 0.0, 1.0), 0.3); // (the drop: from its rim in, along its growth lines)
    vec3 c = own * (0.8 + 0.2 * rib);
    c = mix(c, mix(own, vec3(1.0), 0.5), 0.3 * smoothstep(0.55, 1.0, rib) * (0.4 + 0.6 * n2));
    c *= mix(0.62, 1.0, smoothstep(0.0, 0.14, d));
    float sheen = pow(1.0 - N.z, 1.4);
    c = mix(c, c * (0.7 + 0.6 * cos(6.2831853 * (vec3(0.0, 0.33, 0.67) + u * 0.35 + n))), 0.22 * sheen + 0.06);
    c = c * (0.42 + 0.92 * max(df, 0.0));
    float sp = max(dot(N, normalize(L + V)), 0.0);
    c += (0.16 * pow(sp, 22.0) + 0.3 * pow(sp, 160.0)) * mix(vec3(1.0), own, 0.3);
    // over: dulled
    float gr = dot(c, vec3(0.3, 0.55, 0.15));
    c = mix(c, vec3(gr * 0.55 + 0.03), max(vE.x, 0.0));
    frag = vec4(clamp(c, 0.0, 1.0), cov * vE.y);
}
)";

// ---------------------------------------------------------------- the frame
// The slow motion's clear light tint, the bridge,
// the dimming.
inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uDim, uFade, uBridge, uSlow;
uniform vec3 uBridgeCol, uBridgeInk, uSlowTint;
void main() {
    vec4 s = texture(uScene, vUv);
    float pk = clamp(s.a, 0.0, 1.0);
    vec3 c = clamp(s.rgb, 0.0, 1.0);
    float g = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(c, mix(vec3(g), c, 0.72) * uSlowTint + 0.012, uSlow * (1.0 - pk));
    c = mix(c, uBridgeCol, uBridge * (1.0 - pk));
    c = mix(c, uBridgeInk, uBridge * pk);
    c *= (1.0 - 0.5 * uDim) * uFade;
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
    frag = vec4(pow(c, vec3(1.0 / 2.2)) + n / 255.0, 1.0);
}
)";
// ---------------------------------------------------------------- HUD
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

// A shader with the given blocks inserted after its version line.
inline std::string with(const char* fs, const char* a, const char* b = "", const char* c = "") {
    std::string s(fs);
    const size_t nl = s.find('\n');
    return s.substr(0, nl + 1) + a + b + c + s.substr(nl + 1);
}

} // namespace islands_shaders
