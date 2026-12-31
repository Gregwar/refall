#pragma once
// ARCHITECT's shaders (see architect.cpp).
//
// The world is an architectural rendering of one building site in real 3D, seen through its own camera (the board's
// own point of view, raised, with a shift lens): every solid is an instance of one of four meshes (a box with rounded
// arrises, a sphere, a cylinder, a cone), shaded per fragment by its material (the pieces' pigmented concrete, foliage,
// bark, painted steel lattice, concrete...), under one sun with a soft shadow map, a sky and ground ambient and
// screen-space ambient occlusion; aerial perspective toward the horizon. WORLD_BG draws the sky (its gradient by the
// hour, the sun, soft clouds, far hills, the sea in some variants, stars at night) and the ground (the meadow, the
// levelled court with the building's plan drawn in chalk on it) with its depth, so the instances meet it.
// The well is drawn after it through the layout's camera: a deep backing, then the pieces as pigmented
// architectural concrete panels (BLOCK_FS), their contact shadows and the ghost's outline.
#include <string>

#include "dropturn.hpp"

namespace architect_shaders {

// ---------------------------------------------------------------- common: noise, the sky and the hour
inline const char* COMMON = R"(
uniform float uSeed, uTime;
uniform vec3 uSunDir, uSunCol, uSkyTop, uSkyHor, uSkyLow, uFogCol, uAmbSky, uAmbGround;
uniform vec3 uEye;
uniform vec2 uInvRes;
uniform float uFogDist, uNight, uSea, uSeaZ;
uniform float uGlowK;   // the wide glow round the sun (1; less in the drop, the sun before the camera)
uniform vec3 uSeaCol;
float h21(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32 + uSeed * 0.01); return fract(p.x * p.y); }
float h31(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}
float n2(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y);
}
float n3(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(h31(i), h31(i + vec3(1, 0, 0)), f.x), mix(h31(i + vec3(0, 1, 0)), h31(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(h31(i + vec3(0, 0, 1)), h31(i + vec3(1, 0, 1)), f.x), mix(h31(i + vec3(0, 1, 1)), h31(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float fbm2(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * n2(p); p = p * 2.03 + vec2(17.1, 3.7); a *= 0.5; }
    return s;
}
// The sky's color along a direction (no sun disc): its gradient by the hour, the glow around the sun.
vec3 skyCol(vec3 rd) {
    float e = rd.y;
    vec3 c = mix(uSkyHor, uSkyTop, smoothstep(0.0, 0.55, e));
    c = mix(c, uSkyLow, smoothstep(0.02, -0.25, e));
    float sd = max(dot(rd, normalize(uSunDir)), 0.0);
    float low = 1.0 - smoothstep(0.0, 0.5, uSunDir.y);
    c += uSunCol * (pow(sd, 6.0) * (0.12 + 0.35 * low) * uGlowK + pow(sd, 64.0) * 0.4) * (1.0 - smoothstep(0.1, -0.35, e));
    return c;
}
vec3 fogged(vec3 c, float dist, vec3 rd) {
    float f = 1.0 - exp(-max(dist - 60.0, 0.0) / uFogDist);
    vec3 fc = mix(uFogCol, skyCol(vec3(rd.x, max(rd.y, 0.02), rd.z)), 0.5);
    return mix(c, fc, f);
}
)";

// ---------------------------------------------------------------- the sun's shadow (one map, soft spiral taps)
inline const char* SHADOW_GLSL = R"(
uniform mat4 uLightVP;
uniform sampler2DShadow uShadow;
uniform float uSoft;
float shadowMapAt(vec3 p, int taps) {
    vec4 l = uLightVP * vec4(p, 1.0);
    vec3 s = l.xyz / l.w * 0.5 + 0.5;
    if (s.x < 0.0 || s.y < 0.0 || s.x > 1.0 || s.y > 1.0 || s.z > 1.0) return 1.0;
    float a = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) * 6.2831;
    float sum = 0.0;
    for (int i = 0; i < 16; i++) {
        if (i >= taps) break;
        float fi = float(i) + 0.5;
        float rr = sqrt(fi / float(taps)) * uSoft;
        float an = a + fi * 2.39996;
        sum += texture(uShadow, vec3(s.xy + vec2(cos(an), sin(an)) * rr, s.z - 0.0007));
    }
    return sum / float(taps);
}
float shadowAt(vec3 p, int taps) {
    return shadowMapAt(p, taps);
}
)";

// ---------------------------------------------------------------- the world's background: sky and ground
inline const char* WORLD_BG_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform mat4 uInvVP, uVP;
uniform sampler2D uAO;
uniform vec3 uGrassA, uGrassB, uDry, uSoil, uHill, uHill2;
uniform float uCourt;          // the levelled court's radius, round the well
uniform vec4 uPlan;            // the building's plan: its inner and outer radius, the first pier's angle, a block's
uniform int uPiers;            // the piers of an arm (two blocks wide, every five)
uniform float uHillK, uCloudK, uStarK, uFlowers;
uniform vec2 uDisc;        // the sun's disc: the cosine of its edge, its strength
vec3 sky(vec3 rd) {
    vec3 c = skyCol(rd);
    // the sun's disc
    float sd = dot(rd, normalize(uSunDir));
    c += uSunCol * smoothstep(uDisc.x, uDisc.x + (1.0 - uDisc.x) * 0.5556, sd) * uDisc.y * (1.0 - uNight * 0.8);
    // soft clouds on a high layer
    if (rd.y > 0.0) {
        vec2 q = rd.xz / (rd.y + 0.08) * 1.4 + vec2(uTime * 0.004, 0.0);
        float cl = fbm2(q * 0.9 + uSeed);
        cl = smoothstep(0.52, 0.8, cl) * uCloudK * smoothstep(0.0, 0.12, rd.y);
        float lit = 0.6 + 0.4 * max(dot(rd, normalize(uSunDir)), 0.0);
        vec3 cc = mix(uSkyHor * 1.05, uSunCol * 0.9 + uSkyHor * 0.4, lit * (1.0 - uSunDir.y * 0.6));
        c = mix(c, cc, cl * 0.75);
        // stars at dusk
        vec2 g = rd.xz / (rd.y + 0.3) * 120.0;
        vec2 gi = floor(g);
        float h = h21(gi);
        vec2 gp = fract(g) - 0.5 - (vec2(h21(gi + 3.1), h21(gi + 7.7)) - 0.5) * 0.6;
        float st = smoothstep(0.08, 0.0, length(gp)) * step(0.985, h) * uStarK * smoothstep(0.08, 0.4, rd.y) * (1.0 - cl);
        c += vec3(0.9, 0.92, 1.0) * st * 1.5;
    }
    // far hills along the horizon (two layers), lower in front where the sea opens
    float az = atan(rd.x, -rd.z);
    float hk = uHillK * (1.0 - uSea * 0.9 * exp(-az * az / 1.4));
    float h1 = (0.018 + 0.05 * fbm2(vec2(az * 3.0, 1.3))) * hk;
    float h2 = (0.008 + 0.03 * fbm2(vec2(az * 6.0 + 5.0, 7.1))) * hk;
    if (rd.y < h1 && rd.y > -0.002) {
        vec3 hc = mix(uHill, skyCol(vec3(rd.x, 0.02, rd.z)), 0.55);
        c = hc;
    }
    if (rd.y < h2 && rd.y > -0.002) c = mix(uHill2, skyCol(vec3(rd.x, 0.02, rd.z)), 0.3);
    return c;
}
void main() {
    vec4 a = uInvVP * vec4(vUv * 2.0 - 1.0, -1.0, 1.0);
    vec4 b = uInvVP * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec3 ro = a.xyz / a.w, rd = normalize(b.xyz / b.w - ro);
    float t = rd.y < -1e-4 ? -ro.y / rd.y : 1e9;
    if (t > 2500.0) {
        frag = vec4(sky(rd), 0.0);
        gl_FragDepth = 1.0;
        return;
    }
    vec3 p = ro + rd * t;
    vec4 cl = uVP * vec4(p, 1.0);
    gl_FragDepth = clamp(cl.z / cl.w * 0.5 + 0.5, 0.0, 1.0);
    vec3 c;
    vec3 N = vec3(0, 1, 0);
    float rough = 1.0;
    if (uSea > 0.5 && p.z < uSeaZ + 30.0 * (n2(vec2(p.x * 0.01, 3.0)) - 0.5)) {
        // the sea: its blue, the sky in it, the sun's glitter
        float fr = 0.02 + 0.98 * pow(1.0 - max(-rd.y, 0.0), 5.0);
        vec3 r = reflect(rd, vec3(0, 1, 0));
        float w = n2(p.xz * vec2(0.08, 0.3) + uTime * 0.2) * n2(p.xz * vec2(0.13, 0.5) - uTime * 0.15);
        c = mix(uSeaCol, skyCol(r), fr * 0.8);
        float sg = pow(max(dot(normalize(r + vec3(0, 0, 0) + vec3((w - 0.25) * 0.08, 0.0, 0.0)), normalize(uSunDir)), 0.0), 300.0);
        c += uSunCol * sg * 3.0 * smoothstep(0.15, 0.4, w);
        frag = vec4(fogged(c, 60.0 + (t - 60.0) * 0.35, rd), 0.0);
        return;
    }
    // the meadow: soft patches of two greens, drier tufts, a fine grain
    float big = fbm2(p.xz * 0.035 + uSeed);
    float mid = fbm2(p.xz * 0.22 + 4.0);
    float fine = n2(p.xz * 3.1) * 0.5 + n2(p.xz * 9.0) * 0.5;
    vec3 grass = mix(uGrassA, uGrassB, smoothstep(0.3, 0.7, big));
    grass = mix(grass, uDry, smoothstep(0.55, 0.8, mid) * 0.55);
    float fineK = 1.0 - smoothstep(30.0, 140.0, t);
    float blades = n2(vec2(p.x * 14.0, p.z * 3.5)) * 0.6 + n2(vec2(p.x * 31.0 + 7.0, p.z * 8.0)) * 0.4;
    grass *= 1.0 + (fine - 0.5) * 0.25 * fineK + (blades - 0.5) * 0.3 * (1.0 - smoothstep(15.0, 60.0, t));
    grass *= 0.88 + 0.24 * smoothstep(0.2, 0.8, fbm2(p.xz * 0.09 + 11.0));
    c = grass;
    // wildflowers in the meadow, near (white, yellow, lilac), in drifts
    if (t < 55.0 && uFlowers > 0.0) {
        vec2 g = p.xz * 2.2;
        vec2 gi = floor(g);
        vec2 gp = fract(g) - 0.5 - (vec2(h21(gi + 1.3), h21(gi + 5.9)) - 0.5) * 0.7;
        float drift = smoothstep(0.45, 0.75, fbm2(p.xz * 0.12 + 3.0));
        float fl = smoothstep(0.1, 0.05, length(gp)) * step(1.0 - 0.35 * drift, h21(gi + 9.1)) * (1.0 - smoothstep(35.0, 55.0, t));
        float hue = h21(gi + 2.2);
        vec3 fc = hue < 0.45 ? vec3(0.95, 0.94, 0.88) : (hue < 0.75 ? vec3(0.98, 0.8, 0.2) : vec3(0.72, 0.55, 0.9));
        c = mix(c, fc * uFlowers, fl * 0.85);
    }
    // the levelled court round the well: fine pale gravel, raked in rings, its edge soft and ragged in the grass
    float cr = length(p.xz), ca = atan(abs(p.x), -p.z);
    float ce = cr - uCourt + (n2(p.xz * 0.35) - 0.5) * 2.2 + (n2(p.xz * 1.7) - 0.5) * 0.9;
    float courtK = smoothstep(0.5, -0.5, ce);
    vec3 soil = uSoil * (0.88 + 0.2 * n2(p.xz * 0.45) + 0.08 * n2(p.xz * 1.6)) * (1.0 + ((n2(p.xz * 5.0) + n2(p.xz * 13.0)) * 0.5 - 0.5) * 0.2 * fineK);
    float rake = abs(fract(cr * 1.6) - 0.5) * 2.0;
    soil *= 1.0 - 0.045 * smoothstep(0.55, 1.0, rake) * (1.0 - smoothstep(40.0, 75.0, t));
    c = mix(c, soil, courtK);
    // the building's plan, set out in chalk: its two arcs, the piers' sides
    {
        float w = 0.05 + t * 0.0004;
        float k = (ca - uPlan.z) / uPlan.w, end = float(uPiers) * 5.0 - 3.0;    // (in blocks along the arm)
        float in1 = smoothstep(-0.6, -0.55, k) * smoothstep(end + 0.6, end + 0.55, k);
        float arcs = max(smoothstep(w, w * 0.4, abs(cr - uPlan.x)), smoothstep(w, w * 0.4, abs(cr - uPlan.y))) * in1;
        float m5 = mod(k + 1.5, 5.0) - 1.5, dl = min(abs(m5), abs(m5 - 2.0)) * uPlan.w * cr;
        float ticks = smoothstep(w, w * 0.4, dl) * step(-0.5, k) * step(k, end + 0.5) *
                      smoothstep(0.1, 0.0, max(uPlan.x - 0.9 - cr, cr - uPlan.y - 0.9));
        float chalk = max(arcs, ticks) * (0.55 + 0.45 * n2(p.xz * 6.0));
        c = mix(c, vec3(0.93, 0.92, 0.88), chalk * 0.75);
    }
    // the light: sun with the shadows, sky, occlusion, lamps
    float sh = shadowAt(p + vec3(0, 0.02, 0), 12);
    float ao = texture(uAO, gl_FragCoord.xy * uInvRes).r;
    vec3 L = normalize(uSunDir);
    vec3 lit = c * (uSunCol * max(L.y, 0.0) * sh * mix(1.0, ao, 0.4) + uAmbSky * ao * 0.9);
    frag = vec4(fogged(lit, t, rd), 0.0);
}
)";

// ---------------------------------------------------------------- the instances
// a = center, seed; b = size, material; c = color (linear), parameter; d = rotation (quaternion);
// e = glow (an emissive's), -, -, -.
inline const char* INST_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 iA;
layout(location = 3) in vec4 iB;
layout(location = 4) in vec4 iC;
layout(location = 5) in vec4 iD;
layout(location = 6) in vec4 iE;
uniform mat4 uVP;
uniform mat4 uView;
uniform int uMesh;     // 0 box, 1 sphere, 2 cylinder, 3 cone
uniform float uWind;
out vec3 vWorld, vObj, vViewPos, vNrmO;
out float vLump;
flat out vec3 vSize, vCol;
flat out vec4 vQuat, vE;
flat out float vSeed, vMat, vParam;
vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
float hh(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float nn(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hh(i), hh(i + vec3(1, 0, 0)), f.x), mix(hh(i + vec3(0, 1, 0)), hh(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hh(i + vec3(0, 0, 1)), hh(i + vec3(1, 0, 1)), f.x), mix(hh(i + vec3(0, 1, 1)), hh(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
void main() {
    vec3 pos = aPos;
    vec3 nrm = aNrm;
    vLump = 0.5;
    if (uMesh == 1 && iB.w > 4.5 && iB.w < 5.5) {
        // foliage: a lumpy clump of leaves (its outline broken by noise), swaying a little
        vec3 d = normalize(aPos);
        float k = nn(d * 2.6 + iA.w * 17.0) * 0.55 + nn(d * 6.0 + iA.w * 5.0) * 0.3 + nn(d * 13.0 + iA.w * 3.0) * 0.15;
        pos = d * 0.5 * (0.62 + 0.55 * k);
        vLump = k;
    }
    vec3 obj = pos * iB.xyz;
    vec3 w = iA.xyz + qrot(iD, obj);
    if (uMesh == 1 && iB.w > 4.5 && iB.w < 5.5) {
        float sw = sin(uWind * 0.7 + iA.w * 9.0) * 0.04;
        w.x += sw * max(obj.y + iB.y * 0.5, 0.0) * 0.3;
    }
    vWorld = w;
    vObj = obj;
    vNrmO = nrm;
    vViewPos = (uView * vec4(w, 1.0)).xyz;
    vSize = iB.xyz;
    vMat = iB.w;
    vCol = iC.rgb;
    vParam = iC.a;
    vQuat = iD;
    vE = iE;
    vSeed = iA.w;
    gl_Position = uVP * vec4(w, 1.0);
}
)";

// shared by the main pass, the prepass and the shadow: the normal, the cut-outs (lattices, fronds)
inline const char* INST_COMMON = R"(
uniform int uMesh;
vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
vec3 roundedNormal(vec3 p, vec3 face, vec3 size, float r) {
    vec3 h = size * 0.5;
    vec3 q = clamp(p, -h + r, h - r);
    vec3 d = p - q;
    float l = length(d);
    return l > 1e-5 ? d / l : face;
}
vec3 boxFace(vec3 p, vec3 size) {
    vec3 q = abs(p) / max(size * 0.5, vec3(1e-4));
    if (q.x > q.y && q.x > q.z) return vec3(sign(p.x), 0, 0);
    if (q.y > q.z) return vec3(0, sign(p.y), 0);
    return vec3(0, 0, sign(p.z));
}
// A face's 2D coordinates (meters) and its extent.
vec2 faceUV(vec3 p, vec3 f, vec3 s, out vec2 ext) {
    if (abs(f.x) > 0.5) { ext = s.zy; return p.zy; }
    if (abs(f.y) > 0.5) { ext = s.xz; return p.xz; }
    ext = s.xy; return p.xy;
}
// The lattice of a crane's mast or jib: chords along the edges, diagonals between them (the rest cut away).
bool latticeCut(vec3 p, vec3 size) {
    vec3 f = boxFace(p, size);
    vec2 ext;
    vec2 uv = faceUV(p, f, size, ext);
    // the long axis
    bool alongU = ext.x > ext.y;
    float L = alongU ? uv.x : uv.y, W = alongU ? uv.y : uv.x, ew = alongU ? ext.y : ext.x;
    float t = 0.065 * ew + 0.03;
    float hw = ew * 0.5;
    if (abs(W) > hw - t) return false;             // the chords
    float bay = ew;
    float u = fract(L / bay);
    float x = (W / ew + 0.5);                       // 0..1 across
    float dd = abs(fract(L / bay + 0.0) - x);
    float dg = min(dd, 1.0 - dd) * bay;
    if (dg < t * 0.8) return false;                 // the diagonals
    if (abs(u - 0.0) * bay < t * 0.7 || abs(u - 1.0) * bay < t * 0.7) return false; // the struts
    return true;
}
// A palm frond's leaflets: a comb along its length, tapered at the tip.
bool frondCut(vec3 p, vec3 size) {
    float u = p.x / size.x + 0.5;                   // along the frond
    float v = abs(p.z) / (size.z * 0.5);            // across
    float w = mix(1.0, 0.15, u) * smoothstep(0.0, 0.12, u);
    if (v > w) return true;
    if (v < 0.08) return false;                     // the rib
    float leaf = fract(u * 26.0 + v * 1.4);
    return leaf > 0.55;
}
bool cutAway(vec3 p, vec3 size, float mat) {
    if (mat > 6.5 && mat < 7.5 && uMesh == 0) return latticeCut(p, size);
    if (mat > 14.5 && mat < 15.5) return frondCut(p, size);
    return false;
}
vec3 objNormal(vec3 p, vec3 nrmO, vec3 size, float mat) {
    if (uMesh == 0) {
        float r = mat > 6.5 && mat < 7.5 ? 0.0 : mat > 19.5 ? 0.055 * size.x : min(0.03, min(min(size.x, size.y), size.z) * 0.3);
        vec3 f = boxFace(p, size);
        return r > 0.0 ? roundedNormal(p, f, size, r) : f;
    }
    return normalize(nrmO / max(size, vec3(1e-4)));
}
)";

inline const char* SHADOW_FS = R"(#version 330 core
#define DEPTH_ALONE
in vec3 vWorld, vObj, vViewPos, vNrmO;
flat in vec3 vSize, vCol;
flat in vec4 vQuat, vE;
flat in float vSeed, vMat, vParam;
void main() {
#ifndef WHOLE
    if (cutAway(vObj, vSize, vMat)) discard;
#endif
}
)";

// the solids' depth alone (the world's own, before they are shaded: each pixel then shaded once, by what shows)
inline const char* DEPTH_FS = R"(#version 330 core
#define DEPTH_ALONE
in vec3 vWorld, vObj, vViewPos, vNrmO;
flat in vec3 vSize, vCol;
flat in vec4 vQuat, vE;
flat in float vSeed, vMat, vParam;
void main() {
#ifndef WHOLE
    if (cutAway(vObj, vSize, vMat)) discard;
#endif
}
)";

inline const char* PRE_FS = R"(#version 330 core
in vec3 vWorld, vObj, vViewPos, vNrmO;
flat in vec3 vSize, vCol;
flat in vec4 vQuat, vE;
flat in float vSeed, vMat, vParam;
layout(location = 0) out vec4 oPos;
layout(location = 1) out vec4 oNrm;
uniform mat4 uView;
void main() {
#ifndef WHOLE
    if (cutAway(vObj, vSize, vMat)) discard;
#endif
    vec3 N = normalize(qrot(vQuat, objNormal(vObj, vNrmO, vSize, vMat)));
    oPos = vec4(vViewPos, 1.0);
    // w: the depth of field's mask (the trees' foliage, bark, fronds and cacti; a little the cranes' lattice and cables)
    float m = vMat;
    float dof = (abs(m - 5.0) < 0.5 || abs(m - 6.0) < 0.5 || abs(m - 15.0) < 0.5 || abs(m - 19.0) < 0.5) ? 1.0
              : (abs(m - 7.0) < 0.5 || abs(m - 14.0) < 0.5) ? 0.4 : 0.0;
    oNrm = vec4(normalize(mat3(uView) * N), dof);
}
)";

// The ground in the prepass (one ray per pixel).
inline const char* PRE_GROUND_FS = R"(#version 330 core
in vec2 vUv;
layout(location = 0) out vec4 oPos;
layout(location = 1) out vec4 oNrm;
uniform mat4 uInvVP, uView, uVP;
void main() {
    vec4 a = uInvVP * vec4(vUv * 2.0 - 1.0, -1.0, 1.0);
    vec4 b = uInvVP * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec3 ro = a.xyz / a.w, rd = normalize(b.xyz / b.w - ro);
    if (rd.y > -1e-4) discard;
    float t = -ro.y / rd.y;
    if (t > 2500.0) discard;
    vec3 p = ro + rd * t;
    vec3 n = vec3(0.0, 1.0, 0.0);
    vec4 c = uVP * vec4(p, 1.0);
    gl_FragDepth = clamp(c.z / c.w * 0.5 + 0.5, 0.0, 1.0);
    oPos = vec4((uView * vec4(p, 1.0)).xyz, 1.0);
    oNrm = vec4(normalize(mat3(uView) * n), 0.0);
}
)";

// Materials: 5 foliage, 6 bark, 7 painted steel lattice, 8 painted steel, 11 dark metal, 14 cable, 15 palm frond,
// 17 concrete, 19 cactus, 20 the blocks: the pieces' pigmented concrete.
inline const char* INST_FS = R"(#version 330 core
in vec3 vWorld, vObj, vViewPos, vNrmO;
flat in vec3 vSize, vCol;
flat in vec4 vQuat, vE;
flat in float vSeed, vMat, vParam;
out vec4 frag;
in float vLump;
uniform sampler2D uAO;
uniform vec3 uFill;   // the drop: a soft light from behind the camera, on what the sun has its back to
void main() {
    if (cutAway(vObj, vSize, vMat)) discard;
    vec3 nO = objNormal(vObj, vNrmO, vSize, vMat);
    vec3 N = normalize(qrot(vQuat, nO));
    vec3 V = normalize(uEye - vWorld);
    vec3 face = uMesh == 0 ? boxFace(vObj, vSize) : nO;
    vec3 fW = normalize(qrot(vQuat, face));
    vec2 ext;
    vec2 uv = faceUV(vObj, face, vSize, ext);
    vec3 alb = vCol;
    float rough = 0.85, spec = 0.3, refl = 0.0;
    vec3 emit = vec3(0.0);
    int m = int(vMat + 0.5);
    float s1 = fract(vSeed * 7.13);
    if (m == 20) {
        // a block of the well: concrete in its piece's pigment, cast in a board formwork (three boards' imprint and
        // grain), a cloudy mottle, rare blowholes, the four tie holes; its arrises a little darker
        vec2 p = uv / vSize.x;
        float fs = dot(face, vec3(1.7, 3.1, 5.3)), s2 = fract(vSeed * 3.71);
        float lum = dot(alb, vec3(0.3, 0.55, 0.15));
        alb = mix(alb, vec3(lum), 0.1);
        alb *= 0.86 + 0.2 * fbm2(p * 2.2 + vec2(s1, s2) * 20.0 + fs) + 0.08 * (n2(p * 11.0 + s2 * 11.0) - 0.5);
        float near = 1.0 - smoothstep(45.0, 85.0, length(uEye - vWorld));
        float yb = (p.y + 0.5) * 3.0, bi = floor(yb), bf = fract(yb);
        alb *= 0.97 + 0.06 * h21(vec2(bi + fs, s1 * 17.0));
        alb *= 1.0 - 0.1 * smoothstep(0.05, 0.0, min(bf, 1.0 - bf)) * step(0.2, abs(p.y + 0.5)) * step(abs(p.y), 0.4) * near;
        vec2 g = p * 9.0 + s1 * 31.0 + fs, gi = floor(g);
        alb *= 1.0 - 0.3 * near * smoothstep(0.14, 0.05, length(fract(g) - 0.5 - (vec2(h21(gi + 1.7), h21(gi + 4.3)) - 0.5) * 0.6)) * step(0.88, h21(gi));
        alb *= 1.0 - 0.42 * near * smoothstep(0.045, 0.02, length(abs(p) - 0.27));
        alb *= 1.0 - 0.3 * smoothstep(0.44, 0.5, max(abs(p.x), abs(p.y)));
        alb = mix(alb, vec3(lum) * 0.5, vE.y);
        rough = 0.8;
        spec = 0.25;
    } else if (m == 5) {
        // foliage: leaf clusters (a noisy normal), translucent in the light
        float k = n3(vWorld * 2.6 + s1 * 10.0);
        float k2 = n3(vWorld * 7.0);
        N = normalize(N + (vec3(k, k2, n3(vWorld * 2.6 + 7.0)) - 0.5) * 1.1);
        alb *= (0.62 + 0.3 * k * k2 + 0.1 * vParam) * mix(0.55, 1.15, smoothstep(0.25, 0.75, vLump));
        rough = 0.9;
        spec = 0.05;
    } else if (m == 6) {
        alb *= 0.85 + 0.25 * n2(vec2(vObj.y * 6.0, atan(vObj.x, vObj.z) * 3.0 + s1 * 10.0));
    } else if (m == 7 || m == 8) {
        rough = 0.55;
        spec = 0.5;
    } else if (m == 11) {
        rough = 0.5;
        spec = 0.4;
    } else if (m == 12) {
        emit = vCol * vE.x;
    } else if (m == 14) {
        rough = 0.6;
    } else if (m == 19) {
        // a cactus: vertical ribs
        float an = atan(vObj.x, vObj.z) * 7.0;
        N = normalize(N + qrot(vQuat, vec3(cos(an), 0.0, -sin(an))) * 0.0 + fW * 0.0);
        alb *= 0.8 + 0.25 * (0.5 + 0.5 * cos(an * 2.0));
        rough = 0.7;
        spec = 0.2;
    } else if (m == 17) {
        // concrete: an even pour, a faint cloud
        alb *= 0.88 + 0.12 * n3(vWorld * 0.9) + 0.06 * n3(vWorld * 5.0);
        rough = 0.9;
    }
    // ---- light: the sun (wrapped a little), the sky, the ground's bounce
    vec3 L = normalize(uSunDir);
    float sh = shadowAt(vWorld + N * 0.04, 12);
    float ao = texture(uAO, gl_FragCoord.xy * uInvRes).r;
    float ndl = dot(N, L);
    float wrap = m == 5 ? max((ndl + 0.45) / 1.45, 0.0) : max(ndl, 0.0);
    vec3 amb = mix(uAmbGround, uAmbSky, N.y * 0.5 + 0.5);
    vec3 col = alb * (uSunCol * wrap * sh * mix(1.0, ao, 0.3) + amb * ao);
    col += alb * uFill * (0.25 + 0.75 * max(N.z, 0.0)) * ao;
    if (m == 5) col += alb * uSunCol * 0.35 * pow(max(dot(-V, L), 0.0), 3.0) * sh;   // light through the leaves
    vec3 H = normalize(L + V);
    float nh = max(dot(N, H), 0.0);
    float a2 = pow(rough, 4.0);
    float dd = nh * nh * (a2 - 1.0) + 1.0;
    float D = a2 / (3.14159 * dd * dd);
    float F = 0.04 + 0.96 * pow(1.0 - max(dot(H, V), 0.0), 5.0);
    col += uSunCol * D * F * 0.25 * max(ndl, 0.0) * sh * spec;
    col += emit;
    frag = vec4(fogged(col, length(uEye - vWorld), -V), 0.0);
}
)";

// ---------------------------------------------------------------- ambient occlusion (PLANKS', in meters)
inline const char* SSAO_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uPos, uNrm;
uniform mat4 uProj;
uniform float uRadius, uStrength;
float hash2(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 45758.5453); }
void main() {
    vec4 P = texture(uPos, vUv);
    if (P.w < 0.5) { frag = vec4(1.0); return; }
    vec3 n = normalize(texture(uNrm, vUv).xyz);
    vec3 p = P.xyz;
    float rad = uRadius * (1.0 + max(-p.z - 40.0, 0.0) * 0.02);
    float a0 = hash2(gl_FragCoord.xy) * 6.2831;
    vec3 t = normalize(abs(n.y) < 0.9 ? cross(n, vec3(0, 1, 0)) : cross(n, vec3(1, 0, 0)));
    vec3 bt = cross(n, t);
    float occ = 0.0;
    const int S = 12;
    for (int i = 0; i < S; i++) {
        float fi = float(i) + 0.5;
        float an = a0 + fi * 2.39996;
        float r = sqrt(fi / float(S));
        float h = sqrt(max(1.0 - r * r, 0.0));
        float sc = mix(0.15, 1.0, fract(fi * 0.618 + hash2(gl_FragCoord.xy + fi)));
        vec3 dir = (t * cos(an) * r + bt * sin(an) * r + n * h) * rad * sc;
        vec3 s = p + dir + n * 0.02;
        vec4 c = uProj * vec4(s, 1.0);
        vec2 uv = c.xy / c.w * 0.5 + 0.5;
        if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0) continue;
        vec4 q = texture(uPos, uv);
        if (q.w < 0.5) continue;
        float dz = q.z - s.z;
        float range = smoothstep(0.0, 1.0, rad / max(abs(p.z - q.z), 1e-3));
        occ += (dz > 0.03 ? 1.0 : 0.0) * range;
    }
    frag = vec4(clamp(1.0 - occ / float(S) * uStrength, 0.0, 1.0));
}
)";

inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uAO, uPos;
uniform vec2 uDir;
void main() {
    float z0 = texture(uPos, vUv).z;
    float sum = 0.0, wsum = 0.0;
    for (int i = -4; i <= 4; i++) {
        vec2 uv = vUv + uDir * float(i);
        float z = texture(uPos, uv).z;
        float w = exp(-float(i * i) / 10.0) * exp(-abs(z - z0) * 2.0);
        sum += texture(uAO, uv).r * w;
        wsum += w;
    }
    frag = vec4(sum / max(wsum, 1e-4));
}
)";

// ---------------------------------------------------------------- glows (lamps, beacons, sparks): additive sprites
inline const char* GLOW_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iPos;   // xyz, size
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
    float core = smoothstep(0.22, 0.0, r);
    float halo = exp(-r * r * 7.0) * (1.0 - smoothstep(0.7, 1.0, r));
    float a = core * (1.0 - vCol.a) + halo * (0.35 + vCol.a);
    frag = vec4(vCol.rgb * a, 0.0);
}
)";

// ---------------------------------------------------------------- the well: the pieces as concrete panels
// Instance as above: a = center, seed; b = size, (unused); c = color; d = rotation; e = dim, lift, -, -.
inline const char* BLOCK_FS = R"(#version 330 core
in vec3 vWorld, vObj, vViewPos, vNrmO;
flat in vec3 vSize, vCol;
flat in vec4 vQuat, vE;
flat in float vSeed, vMat, vParam;
out vec4 frag;
uniform vec3 uKeyDir, uKeyCol, uAmbTop, uAmbBot, uEyeB, uRimCol;
uniform float uDull;
float hb(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float nb(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hb(i), hb(i + vec2(1, 0)), f.x), mix(hb(i + vec2(0, 1)), hb(i + vec2(1, 1)), f.x), f.y);
}
float fb(vec2 p) { return nb(p) * 0.55 + nb(p * 2.1 + 3.0) * 0.3 + nb(p * 4.3 + 7.0) * 0.15; }
)" DROP_TURN_GLSL R"(void main() {
    vec3 h = vSize * 0.5;
    float r = 0.075 * vSize.x;
    vec3 q = clamp(vObj, -h + r, h - r);
    vec3 d = vObj - q;
    float l = length(d);
    vec3 nO = l > 1e-5 ? d / l : vec3(0, 0, 1);
    vec2 p = vObj.xy / vSize.x;                // -0.5..0.5 on the front face
    float s1 = fract(vSeed * 7.13), s2 = fract(vSeed * 3.71);
    // the panel: pigmented concrete cast in a board formwork: the boards' faint imprint (three boards, each its
    // own tone, a fine grain), a cloudy mottle of the pour, rare small blowholes, and the four tie holes of the
    // formwork (small dimples with a pale lip): the architect's concrete, in the piece's pigment
    vec3 pig = turned(vCol, vE.z, clamp(length(p) * 1.35, 0.0, 1.0) + 0.12 * (nb(p * 6.0 + s1 * 9.0) - 0.5), 0.2); // (the drop: its pigment, from its middle out)
    float lum = dot(pig, vec3(0.3, 0.55, 0.15));
    vec3 alb = mix(pig, vec3(lum), 0.1);
    float mott = fb(p * 2.2 + vec2(s1, s2) * 20.0);
    float cloud = fb(p * 5.5 + vec2(s2, s1) * 11.0);
    alb *= 0.86 + 0.2 * mott + 0.08 * (cloud - 0.5);
    vec3 bump = vec3(0.0);
    if (nO.z > 0.5) {
        float yb = (p.y + 0.5) * 3.0;
        float bi = floor(yb), bf = fract(yb);
        alb *= 0.97 + 0.06 * hb(vec2(bi, s1 * 17.0));
        float grain = nb(vec2(p.x * 3.0 + bi * 7.0, p.y * 60.0 + s2 * 9.0));
        alb *= 0.97 + 0.06 * grain;
        float seam = smoothstep(0.035, 0.0, min(bf, 1.0 - bf)) * step(0.5, bi) * step(bi, 1.5) + smoothstep(0.035, 0.0, bf) * step(1.5, bi);
        alb *= 1.0 - 0.08 * seam;
        bump.y += (smoothstep(0.0, 0.05, bf) - smoothstep(0.95, 1.0, bf)) * 0.0;
        // blowholes: a few small dark pits, irregular
        vec2 g = p * 9.0 + s1 * 31.0;
        vec2 gi = floor(g);
        vec2 gp = fract(g) - 0.5 - (vec2(hb(gi + 1.7), hb(gi + 4.3)) - 0.5) * 0.6;
        float bh = smoothstep(0.09, 0.04, length(gp)) * step(0.86, hb(gi));
        alb *= 1.0 - 0.3 * bh;
        // the tie holes
        for (int i = 0; i < 4; i++) {
            vec2 c = vec2(i % 2 == 0 ? -0.27 : 0.27, i < 2 ? -0.27 : 0.27);
            float dd = length(p - c);
            alb *= 1.0 - 0.32 * smoothstep(0.03, 0.018, dd);
            float lip = smoothstep(0.055, 0.035, dd) * smoothstep(0.02, 0.035, dd);
            bump.xy += (p - c) / max(dd, 1e-3) * lip * 0.25;
        }
        bump.xy += (vec2(nb(p * 7.0 + s1 * 3.0), nb(p * 7.0 + 5.0)) - 0.5) * 0.08;
    }
    vec3 nn = normalize(nO + bump);
    vec3 N = normalize(qrot(vQuat, nn));
    vec3 V = normalize(uEyeB - vWorld);
    vec3 L = normalize(uKeyDir);
    float ndl = max(dot(N, L), 0.0);
    vec3 amb = mix(uAmbBot, uAmbTop, N.y * 0.5 + 0.5);
    // a soft occlusion toward the panel's lower edge and the chamfers
    float edge = smoothstep(0.5, 0.36, max(abs(p.x), abs(p.y)));
    float occ = mix(0.8, 1.0, edge) * (0.92 + 0.08 * smoothstep(-0.5, 0.2, p.y));
    vec3 col = alb * (uKeyCol * ndl + amb) * occ;
    // a satin sheen, low
    vec3 H = normalize(L + V);
    col += uKeyCol * pow(max(dot(N, H), 0.0), 40.0) * 0.06;
    // a crisp darker rim of its own color on the silhouette
    float rim = smoothstep(0.43, 0.5, max(abs(p.x), abs(p.y)));
    col = mix(col, pig * uRimCol, rim * 0.55);
    col = mix(col, vec3(dot(col, vec3(0.3, 0.55, 0.15))) * 0.5, uDull * vE.x);
    col *= 1.0 + 0.4 * vE.y;
    frag = vec4(col, 1.0);
}
)";

// ---------------------------------------------------------------- flat: the backing, shadows, the ghost (soft quads)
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

// ---------------------------------------------------------------- the panes: the well's and the HUD's two
// Dark smoked glass: the world behind seen blurred (a copy at a quarter of the resolution blurred in two passes)
// under a near-black tint; a crisp fine rim with drafting brackets at the corners; the well's a faint drawing grid
// (every cell, stronger every five, small crosses where the lines meet).
inline const char* PANE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aRect; // the pane (board space)
layout(location = 2) in float aGrid;
uniform mat4 uVP;
uniform float uZ;
out vec2 vB;
flat out vec4 vRect;
flat out float vGrid;
void main() {
    vB = aPos;
    vRect = aRect;
    vGrid = aGrid;
    gl_Position = uVP * vec4(aPos, uZ, 1.0);
}
)";
inline const char* PANE_FS = R"(#version 330 core
in vec2 vB;
flat in vec4 vRect;
flat in float vGrid;
out vec4 frag;
uniform sampler2D uFrost;
uniform vec2 uRes;
uniform vec3 uTint, uLine;
uniform float uGlass;
float lineK(float d, float px, float w) { return 1.0 - smoothstep(w * 0.5, w * 0.5 + px, d); }
void main() {
    // the tint, the world showing through faintly (its light kept under a ceiling: no glare through the glass)
    vec3 fr = texture(uFrost, gl_FragCoord.xy / uRes).rgb;
    vec3 c = uTint + fr / (1.0 + fr) * uGlass;
    float px = max(fwidth(vB.x), 1e-4);
    if (vGrid > 0.5) {
        vec2 f = abs(fract(vB + 0.5) - 0.5);
        vec2 f5 = abs(fract(vB / 5.0 + 0.5) - 0.5) * 5.0;
        float g = lineK(min(f.x, f.y), px, px * 0.6);
        float g5 = lineK(min(f5.x, f5.y), px, px);
        float cr = max(lineK(f.y, px, px) * step(f.x, 0.13), lineK(f.x, px, px) * step(f.y, 0.13));
        c += uLine * (0.012 * g + 0.014 * g5 + 0.04 * cr);
    }
    vec2 ctr = (vRect.xy + vRect.zw) * 0.5, hs = (vRect.zw - vRect.xy) * 0.5;
    vec2 q = hs - abs(vB - ctr); // distance to each edge, inside
    float e = min(q.x, q.y);
    float rim = lineK(abs(e - px * 2.0), px, px);
    float corner = step(max(q.x, q.y), 0.6) * lineK(abs(e - px * 2.0), px, px * 2.2);
    c = mix(c, uLine * 0.5, 0.25 * rim + 0.45 * corner);
    frag = vec4(c, 1.0);
}
)";
// The frost's blur, a 9-tap gaussian along one direction.
inline const char* FROST_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uStep;
void main() {
    const float W[5] = float[5](0.2486, 0.2046, 0.1140, 0.0430, 0.0110);
    vec3 c = texture(uTex, vUv).rgb * W[0];
    for (int i = 1; i < 5; i++) c += (texture(uTex, vUv + uStep * float(i)).rgb + texture(uTex, vUv - uStep * float(i)).rgb) * W[i];
    frag = vec4(c / (W[0] + 2.0 * (W[1] + W[2] + W[3] + W[4])), 1.0);
}
)";

// ---------------------------------------------------------------- depth of field: the trees, a little the cranes
// The world at half resolution blurred in two passes, only what the prepass's mask marks (1 the trees, 0.4 the
// cranes) gathered: their colour weighted by it (premultiplied), so no sky or ground bleeds into them; laid over the
// sharp world by the blurred mask, softly.
inline const char* DOF_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex, uMask;
uniform vec2 uStep;
uniform int uFirst;
void main() {
    const float W[5] = float[5](0.2486, 0.2046, 0.1140, 0.0430, 0.0110);
    vec4 s = vec4(0.0);
    float ws = 0.0;
    for (int i = -4; i <= 4; i++) {
        vec2 uv = vUv + uStep * float(i);
        vec4 t = texture(uTex, uv);
        if (uFirst == 1) {
            float m = texture(uMask, uv).a;
            t = vec4(t.rgb * m, m);
        }
        s += t * W[abs(i)];
        ws += W[abs(i)];
    }
    frag = s / ws;
}
)";
inline const char* DOF_COMP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform float uK;
void main() {
    vec4 t = texture(uTex, vUv);
    frag = vec4(t.rgb / max(t.a, 1e-3), smoothstep(0.05, 0.7, t.a) * 0.7 * uK);
}
)";

// ---------------------------------------------------------------- the frame
inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uDim, uFade, uBridge, uExposure, uSlow;
uniform vec3 uBridgeCol, uBridgeInk, uSlowTint;
float uPieceK = 0.0;
vec3 tonemap(vec3 c) {
    c *= mix(uExposure, 1.0, uPieceK);
    // a soft filmic shoulder (ACES fit), the toe kept
    vec3 x = max(c, 0.0);
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}
void main() {
    vec4 s = texture(uScene, vUv);
    uPieceK = s.a;
    vec3 c = tonemap(s.rgb);
    float g = dot(c, vec3(0.3, 0.55, 0.15));
    c = mix(c, mix(vec3(g), c * uSlowTint, 0.7), uSlow * (1.0 - s.a));
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.18 * smoothstep(0.45, 0.95, length(q * vec2(1.0, 0.85))) * (1.0 - s.a);
    c = mix(c, uBridgeCol, uBridge * (1.0 - s.a));
    c = mix(c, uBridgeInk, uBridge * s.a);
    c *= (1.0 - 0.5 * uDim) * uFade;
    frag = vec4(pow(c, vec3(1.0 / 2.2)), 1.0);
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
inline std::string with(const char* fs, const char* a, const char* b = "", const char* c = "", const char* d = "") {
    std::string s(fs);
    const size_t nl = s.find('\n');
    return s.substr(0, nl + 1) + a + b + c + d + s.substr(nl + 1);
}

} // namespace architect_shaders
