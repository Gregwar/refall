#pragma once
// ISLANDS' shaders (see islands.cpp).
//
// The world is drawn relative to the eye (the camera at the origin, so every float stays small) and bent by the
// sea's curvature (each vertex dropped by curv * d^2 / 2, d its horizontal distance; the curvature grows with the
// altitude, so the horizon curves only from high up). All of it a flat vector illustration: each surface one flat
// fill in two tones by the sun (smooth normals, a crisp antialiased terminator), every colour border antialiased over
// about a pixel from its own screen derivative, the land far away one plain silhouette (no haze).
// Passes: the seabed (the terrain's height and distance, full resolution) for the sea's bands; the main pass (sky,
// terrain, objects, then the sea as one fullscreen pass: the curved surface hit per pixel, broad slowly flowing
// strokes, the lagoon band and its line, the white surf and its outer line, the boats' wakes, the shadows of the
// islands in flight), the cascades and their foam, the clouds (flat puffs), additive glows; then the well and its flat
// tiles through the layout's camera, the frame, the HUD.
// Every colour is the variant's palette (uPal).
#include <string>

namespace islands_shaders {

// ---------------------------------------------------------------- common: noise, the sky, the haze, the two tones
inline const char* COMMON = R"(
uniform vec3 uSunDir;
uniform vec3 uEye;          // the camera's position (world)
uniform float uCurv, uTime, uDip;
// the variant's palette, linear
#define P_SEA_A 0
#define P_SEA_B 1
#define P_SEA_C 2
#define P_SEA_CALM 3
#define P_LINE 4
#define P_LAGOON 5
#define P_FOAM 6
#define P_SKY_LOW 7
#define P_SKY_HIGH 8
#define P_CORE 9
#define P_RING0 10
#define P_RING1 11
#define P_RING2 12
#define P_RING3 13
#define P_RING4 14
#define P_HALO 15
#define P_RIM 16
#define P_SAND 17
#define P_GRASS 18
#define P_JUNGLE 19
#define P_SLATE 20
#define P_PEAK 21
#define P_FAR 22
#define P_CLOUD_LIT 23
#define P_CLOUD_SHADE 24
#define P_TREE_A 25
#define P_TREE_B 26
#define P_TREE_HI 27
#define P_ROCK_A 28
#define P_ROCK_B 29
#define P_ROCK_C 30
uniform vec3 uPal[31];
// a colour border antialiased in screen space: a threshold of x at e over about a pixel (its width from x's own
// screen derivative, at least the authored minimum mn). (In uniform control flow only: its derivative is taken there.)
float aaStep(float e, float x, float mn) {
    float w = max(fwidth(x) * 0.75, mn);
    return smoothstep(e - w, e + w, x);
}
// (with the width given: w x's screen derivative, taken beforehand in uniform control flow)
float fStep(float e, float x, float w) { return smoothstep(e - w * 0.75, e + w * 0.75, x); }
// a band of stripes: 1 where fract(x) is in [0.5, 1), antialiased over w
float fStripe(float x, float w) {
    float d = abs(fract(x - 0.25) - 0.5) - 0.25;  // the signed distance to the band [0.5, 1) (periodic)
    return clamp(0.5 - d / max(w, 1e-6), 0.0, 1.0);
}
// the two tones by a smooth normal: a crisp terminator (antialiased over a pixel), a little past the sun's side
// (flatSide: 1 on the lit side, 0 on the other)
float flatSide(vec3 n) { return aaStep(0.0, dot(n, uSunDir) + 0.12, 1e-4); }
const float SHADE = 0.78;   // the side away from the sun
float h21(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float n2(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y);
}
// The sky along a direction: its two tones (the horizon dips as the camera climbs).
vec3 skyCol(vec3 rd) { return mix(uPal[P_SKY_LOW], uPal[P_SKY_HIGH], smoothstep(0.0, 0.42, rd.y + uDip)); }
)";

// ---------------------------------------------------------------- the strokes
// The sea's broad liquid strokes: a gently warped noise in world space (anchored to the sea, its size from the
// altitude) flowing slowly, its iso-bands mapped through three colours, crisp but antialiased (and a calm tint where
// they get finer than a pixel, and far away).
inline const char* STROKES = R"(
uniform float uFlow;        // the strokes' clock (a little faster with the music's energy)
uniform float uPulse;       // a soft swell on the beat (smooth: no flicker)
uniform float uSwirl;       // the strokes' size (world meters per noise unit)
uniform vec2 uSwirlO;       // the field's coordinates under the eye (carried along as it flies, so the strokes stay
                            // anchored to the sea, and a change of size zooms about the eye, never slides)
// the field's coordinates of a point of the sea (k: how much larger the strokes are there, about the eye: 1 near it,
// where they stay anchored to the sea)
vec2 swirlP(vec2 wp, float k) { return uSwirlO + (wp - uEye.xz) / (uSwirl * k); }
vec3 tl(vec3 c) { return pow(c, vec3(2.2)); }
// a step from a to b at x = e, antialiased over w
vec3 tstep(vec3 a, vec3 b, float x, float e, float w) { return mix(a, b, smoothstep(e - w, e + w, x)); }
float fbm2(vec2 p) { return (n2(p) * 0.667 + n2(p * 2.03 + vec2(11.3, 7.9)) * 0.333); }
// the sea's bands in three colours on a path there and back (the first never meets the last), and a calm one
vec3 seaBands(float v, float w, float far, vec3 a, vec3 b, vec3 c3, vec3 calm) {
    float x = abs(fract(v) * 2.0 - 1.0);
    float aa = max(w * 2.0, 1e-4);
    vec3 c = tstep(a, b, x, 0.38, aa);
    c = tstep(c, c3, x, 0.74, aa);
    return mix(c, calm, max(smoothstep(0.08, 0.3, w), far));
}
// the sea's field at a point of the sea (t its distance, alt the eye's height, depth the water's under it: the
// bands bend round the shores, within about bend meters of depth)
float seaField(vec2 wp, float t, float alt, float depth, float bend) {
    float tf = t / (alt * 10.0 + 250.0);
    vec2 p = swirlP(wp, 1.7 * (1.0 + t / (alt * 4.0 + 60.0) + tf * tf));
    float ft = 0.65 * uFlow; // (the sea flows slower than the sky's strokes: a calm swell, not a scroll)
    vec2 q = vec2(fbm2(p + vec2(0.0, 0.05 * ft)), fbm2(p + vec2(5.2, 1.3) - vec2(0.04 * ft, 0.0)));
    return fbm2(p + 1.7 * q + vec2(0.025 * ft, -0.02 * ft)) * 5.5 + 0.45 * exp(-depth / bend) + 0.015 * ft + 0.03 * uPulse;
}
// the land far away: one colour, a flat silhouette over the sea
vec3 farTone(vec3 c, float dist) {
    float k = smoothstep(uEye.y * 5.0 + 500.0, uEye.y * 16.0 + 2600.0, dist);
    return mix(c, uPal[P_FAR], 0.85 * k);
}
)";

// ---------------------------------------------------------------- the sky (fullscreen, behind everything)
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform mat4 uInvVP;
uniform float uStars;
uniform vec3 uRingSun;      // the ringed sun's direction
// A huge ringed sun (wavy rings flowing outward), a halo ring hugging it, over the sky
vec3 ringedSky(vec3 rd, vec3 c) {
    vec3 S = normalize(uRingSun);
    float r = acos(clamp(dot(rd, S), -1.0, 1.0));
    vec3 ax = normalize(cross(S, vec3(0.0, 1.0, 0.0))), ay = cross(ax, S);
    float th = atan(dot(rd, ay), dot(rd, ax));
    const float R = 0.24;
    float u = r / R;
    float aa = fwidth(u) * 1.2;
    // the rings (wavy, drifting out)
    float kr = u * 2.4 - 0.05 * uFlow + 0.1 * u * sin(th * 3.0 + u * 4.0 - 0.15 * uFlow) - 0.04 * uPulse;
    float x = fract(kr), aw = max(fwidth(kr), 1e-4);
    vec3 ring = uPal[P_RING0];
    ring = tstep(ring, uPal[P_RING1], x, 0.22, aw);
    ring = tstep(ring, uPal[P_RING2], x, 0.45, aw);
    ring = tstep(ring, uPal[P_RING3], x, 0.62, aw);
    ring = tstep(ring, uPal[P_RING4], x, 0.84, aw);
    ring = tstep(ring, uPal[P_RING0], x, 0.97, aw);
    vec3 sun = mix(uPal[P_CORE], ring, smoothstep(0.26 - aa, 0.26 + aa, u));
    c = mix(sun, c, smoothstep(1.0 - aa, 1.0 + aa, u));
    // a halo ring hugging it
    c = mix(c, uPal[P_HALO], (smoothstep(1.0, 1.04, u) - smoothstep(1.1, 1.2, u)) * 0.8);
    return c;
}
void main() {
    vec4 w = uInvVP * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec3 rd = normalize(w.xyz / w.w);
    vec3 c = skyCol(rd);
    float e = rd.y + uDip;
    // stars at night
    if (uStars > 0.01 && e > 0.0) {
        vec3 sp = rd * 130.0;
        vec3 si = floor(sp);
        float hs = fract(sin(dot(si, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
        vec3 fp = fract(sp) - 0.5;
        float sr = length(fp), sw = max(fwidth(sr), 0.02);
        c = mix(c, uPal[P_CLOUD_LIT], (1.0 - smoothstep(0.13 - sw, 0.13 + sw, sr)) * step(0.985, hs) * uStars * smoothstep(0.03, 0.2, e));
    }
    frag = vec4(ringedSky(rd, c), 0.0);
}
)";

// ---------------------------------------------------------------- the terrain (one mesh per island)
inline const char* TERRAIN_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 aAttr;
uniform mat4 uVP;
uniform vec3 uOff;      // the island's center, relative to the eye
uniform float uCurv;
uniform int uMode;      // 0 its land, 1 the seabed, 2 the rock hanging under it as it flies (its own grid turned down)
uniform vec4 uFly;      // how far off the sea it is (0 on it .. 1), its rock's size, its radius
float h21v(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float n2v(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h21v(i), h21v(i + vec2(1, 0)), f.x), mix(h21v(i + vec2(0, 1)), h21v(i + vec2(1, 1)), f.x), f.y);
}
out vec3 vRel, vLocal, vNrm;
out vec4 vAttrS;        // the materials, interpolated (their borders smooth curves, not the facets' edges)
void main() {
    vec3 pos = aPos, nrm = aNrm;
    if (uMode == 1 && uFly.x > 0.0) pos.y = min(pos.y, 0.15 - 0.35 * smoothstep(0.0, 0.02, uFly.x)) - 45.0 * smoothstep(0.0, 0.3, uFly.x); // (its shallows sink away)
    if (uMode == 2) {
        float r = length(aPos.xz), R = uFly.z;
        float v = clamp((aPos.y + 0.7) / 2.2, 0.0, 1.0), t = clamp(r / (R * 1.12), 0.0, 1.0);
        float lump = n2v(aPos.xz / R * 3.2 + 7.0) * 0.6 + n2v(aPos.xz / R * 7.0) * 0.4;
        pos.y = -0.7 - v * uFly.y * (0.13 + 0.62 * pow(1.0 - t, 1.25)) * (0.62 + 0.75 * lump);
        vec2 o = r > 1e-3 ? aPos.xz / r : vec2(1.0, 0.0);
        nrm = normalize(vec3(o.x, -0.75 + 0.5 * (n2v(aPos.xz / R * 5.0) - 0.5), o.y));
    }
    vec3 rel = pos + uOff;
    rel.y -= 0.5 * uCurv * dot(rel.xz, rel.xz);
    vLocal = pos;
    vRel = rel;
    vNrm = nrm;
    vAttrS = aAttr;
    gl_Position = uVP * vec4(rel, 1.0);
}
)";

// Big flat shapes by the smooth surface (no facets): the white surf rim, the sand, the greens (a brighter low band,
// the darker jungle above), the slate mountains, and the cliffs in the three broad strata of the rock the islands stand
// on, two tones by the sun, every border antialiased over about a pixel (aaStep); far away one silhouette.
inline const char* TERRAIN_FS = R"(#version 330 core
in vec3 vRel, vLocal, vNrm;
in vec4 vAttrS;
layout(location = 0) out vec4 frag;
uniform int uMode;        // 0 main, 1 the seabed (its height and distance only, for the sea's bands), 2 the hanging rock
uniform vec4 uFly;
uniform float uSeed;
uniform float uCliffH;    // the height of its cliffs
void main() {
    float dist = length(vRel);
    if (uMode == 1) {
        // (red: the height over the sea; alpha: the distance, negative for the land above the water)
        frag = vec4(vLocal.y, 0.0, 0.0, vLocal.y > 0.15 ? -dist : dist);
        return;
    }
    vec3 n = normalize(vNrm);
    float y = vLocal.y;
#ifdef FLYING
    if (uFly.x > 0.0 && uMode == 0 && y < -0.7) discard;
#endif
    if (uMode == 2) {
        // the hanging rock: its broad strata, the two sides of the light
        float d = (-0.7 - y) / uFly.y;
        float wo = 0.05 * sin(atan(vLocal.z, vLocal.x) * 5.0 + uSeed);
        vec3 c = mix(uPal[P_ROCK_A], uPal[P_ROCK_B], aaStep(0.14 + wo, d, 1e-3));
        c = mix(c, uPal[P_ROCK_C], aaStep(0.34 + wo * 1.6, d, 1e-3));
        float lit = aaStep(0.15, dot(n, normalize(vec3(uSunDir.x, 0.1, uSunDir.z))), 1e-4);
#ifdef FLYING
        if (d < 0.002) discard;
#endif
        frag = vec4(farTone(c * mix(SHADE, 1.0, lit), dist), 0.0);
        return;
    }
    float steep = 1.0 - n.y;
    float sandK = vAttrS.x, vegK = vAttrS.y, rockK = vAttrS.z;
    float mSand = aaStep(0.7, y, 1e-3);
    float veg = aaStep(0.5, vegK, 0.01) * (1.0 - aaStep(0.75, sandK, 0.01));
    // (the bands' lines wander a little, as drawn by hand)
    float wob = n2(vLocal.xz * 0.018 + uSeed) - 0.5;
    float mJungle = aaStep(9.0, y + wob * 6.0, 1e-3);
    // the peaks: slate on the steep faces above the forest line (the mountains' darker shapes)
    float slate = aaStep(40.0, y + wob * 20.0, 1e-3) * aaStep(0.3, steep + wob * 0.2, 1e-3);
    float high = aaStep(110.0, y + wob * 30.0, 1e-3);
    // (the rock: the material, or any sheer face over the beach: the interpolated material dips between its
    // vertices at a cliff's foot, sand showing through there)
    float rk = max(aaStep(0.3, rockK, 0.01), aaStep(0.55, steep, 1e-3) * aaStep(1.5, y, 1e-3));
    // the strata, from the cliffs' brow down
    float st = (y + wob * uCliffH * 0.35) / uCliffH;
    vec3 rock = mix(uPal[P_ROCK_C], uPal[P_ROCK_B], aaStep(0.30, st, 1e-3));
    rock = mix(rock, uPal[P_ROCK_A], aaStep(0.66, st, 1e-3));
    rock = mix(rock, uPal[P_SLATE], aaStep(1.5, st, 1e-3));
    vec3 col = mix(uPal[P_RIM], uPal[P_SAND], mSand);
    vec3 green = mix(uPal[P_GRASS], uPal[P_JUNGLE], mJungle);
    green = mix(green, uPal[P_SLATE], slate);
    green = mix(green, uPal[P_PEAK], high);
    col = mix(col, green, veg);
    col = mix(col, rock, rk);
    frag = vec4(farTone(col * mix(SHADE, 1.0, flatSide(n)), dist), 0.0);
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
    int mat = int(iB.w + 0.5);
    if (mat == 7 || mat == 12) {
        // foliage and rocks: a lumpy outline
        vec3 d = normalize(aPos);
        float k = nn(d * 2.4 + iA.w * 17.0) * 0.55 + nn(d * 5.5 + iA.w * 5.0) * 0.3 + nn(d * 11.0 + iA.w * 3.0) * 0.15;
        float amp = mat == 12 ? 0.35 : 0.5;
        pos = d * 0.5 * (1.0 - amp * 0.5 + amp * k);
        nrm = normalize(d + (vec3(nn(d * 6.0 + 1.0), nn(d * 6.0 + 2.0), nn(d * 6.0 + 3.0)) - 0.5) * 0.6);
    }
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

// The albedo (the material's flat colour, its painted bands antialiased: derivatives taken before the branches) as a
// flat fill in two tones by the mesh's smooth normal, the lights at night; the trees one flat green each (a clean
// silhouette), another colour up the mountains; far away the land's silhouette.
inline const char* OBJ_FS = R"(#version 330 core
in vec3 vRel, vObj, vNrm;
in vec2 vAux;
flat in vec3 vCol, vSize;
flat in float vMat, vParam, vSeed;
layout(location = 0) out vec4 frag;
uniform vec3 uWater, uWaterGlow, uRoomNight;
uniform vec3 uSailPal[7];   // the fleet's sail colors (the pieces')
uniform float uLights;      // the lights at night (windows, the pool, the lighthouse)
void main() {
    vec3 world = vRel + uEye;
    int mat = int(vMat + 0.5);
    vec3 fwo = fwidth(vObj);
    float fwaux = fwidth(vAux.y);
    float fwang = fwidth(atan(vObj.z, vObj.x));
    fwang = fwang > 3.0 ? 0.0 : fwang;  // (not across the angle's wrap)
    float dist = length(vRel);
    vec3 V = -vRel / max(dist, 1e-3);
    vec3 alb = vCol;
    float emit = 0.0;
    vec3 emitCol = vec3(0.0);
    if (mat == 1) {             // glass: a flat dark blue pane, the room's light at night
        alb = mix(vec3(0.06, 0.12, 0.2), skyCol(reflect(-V, normalize(vNrm))) * 0.6, 0.5);
        float on = uLights * step(0.5, vParam);
        emitCol = uRoomNight * on * (vParam > 1.5 ? 4.0 : 1.0);
        emit = 1.0;
    } else if (mat == 2) {      // deck: flat planks, every other one a shade darker
        vec2 ext = vSize.x > vSize.z ? vec2(vObj.x, vObj.z) : vec2(vObj.z, vObj.x);
        alb *= 0.9 + 0.1 * fStripe(ext.y / 0.32, (vSize.x > vSize.z ? fwo.z : fwo.x) / 0.32) * step(0.5, normalize(vNrm).y);
    } else if (mat == 4) {      // thatch: flat rings down the slope
        alb *= 0.86 + 0.14 * fStripe(vObj.y * 2.2, fwo.y * 2.2);
    } else if (mat == 5) {      // the pool: flat turquoise, a glow at night
        alb = uWater;
        emitCol = uWaterGlow * uLights;
        emit = 1.0;
    } else if (mat == 7) {      // foliage: one green per tree (param: 0 jungle, 1 olive, 2 cypress, 3 hedge)
        {
        float y = world.y - vObj.y + 0.5 * uCurv * dot(vRel.xz, vRel.xz);
        alb = vParam > 0.5 && vParam < 2.5 ? uPal[vParam < 1.5 ? P_TREE_B : P_TREE_A] * 0.86 : y > 40.0 ? uPal[P_TREE_HI] : fract(vSeed * 5.71) < 0.75 ? uPal[P_TREE_A] : uPal[P_TREE_B];
    }
    } else if (mat == 8) {      // the palm: a flat trunk, fronds green to yellow toward their tips
        if (vAux.x < 0.5) alb = uPal[P_ROCK_B];
        else if (vAux.x < 1.5) alb = mix(uPal[P_JUNGLE], uPal[P_GRASS], fStep(0.55, vAux.y, fwaux) * 0.8 + 0.2 * step(0.5, fract(vSeed * 5.3)));
        else alb = uPal[P_ROCK_C];
    } else if (mat == 9) {      // sail: flat cloth (the fleet's: bands of the cleared row's colors)
        if (vParam > 0.5) {
            float code = vParam - 1.0;
            float n = code < 8.0 ? 1.0 : code < 64.0 ? 2.0 : code < 512.0 ? 3.0 : 4.0;
            float band = min(floor(vAux.y * n * 1.02), n - 1.0);
            float d = mod(floor(code / pow(8.0, n - 1.0 - band)), 8.0);
            int ti = int(d + 0.5) - 1;
            vec3 c = uSailPal[0];
            for (int k = 0; k < 7; k++) if (k == ti) c = uSailPal[k];
            alb = c;
        }
    } else if (mat == 10) {     // a hull: its paint, a stripe along the sheer, the deck
        if (vAux.x > 0.5) alb = vec3(0.62, 0.45, 0.28);
        else {
            float y = vObj.y / max(vSize.y, 1e-3);
            vec3 stripe = vParam > 2.5 ? vec3(0.6, 0.08, 0.08) : vParam > 1.5 ? vec3(0.04, 0.32, 0.4) : vec3(0.04, 0.08, 0.2);
            alb = mix(alb, stripe, fStep(-0.165, y, fwo.y / max(vSize.y, 1e-3)) * (1.0 - fStep(-0.065, y, fwo.y / max(vSize.y, 1e-3))) * step(0.5, vParam));
        }
    } else if (mat == 11) {     // canvas: an umbrella's stripes
        float a = atan(vObj.z, vObj.x);
        alb = mix(vCol, vec3(0.97, 0.95, 0.9), fStripe(a / 6.2831853 * 8.0, fwang * 8.0 / 6.2831853));
    } else if (mat == 12) {     // rock: a boulder
        alb = fract(vSeed * 7.7) < 0.5 ? uPal[P_ROCK_A] : uPal[P_ROCK_B];
    } else if (mat == 13) {     // a lamp
        emitCol = vCol * 4.0;
        emit = 1.0;
    } else if (mat == 15) {     // the lighthouse: white with red bands
        float y = vObj.y / vSize.y + 0.5;
        alb = mix(vec3(0.95), vec3(0.75, 0.1, 0.08), fStripe(y * 3.0 + 0.25, fwo.y / vSize.y * 3.0) * fStep(0.15, y, fwo.y / vSize.y));
    } else if (mat == 16) {     // a seabird: white, a grey back, dark tips
        alb = vParam < 0.5 && vCol.r < 0.3 ? vCol : mix(vec3(0.95), vec3(0.55, 0.58, 0.62), step(0.5, vAux.x) * step(0.4, vAux.y));
        alb = mix(alb, vec3(0.08), step(0.5, vAux.x) * step(0.9, vAux.y));
    } else if (mat == 17) {     // roof tiles: flat rows
        alb *= 0.88 + 0.12 * fStripe(vObj.y * 4.0 / max(vSize.y, 0.1), fwo.y * 4.0 / max(vSize.y, 0.1));
    }
    vec3 n = normalize(vNrm);
    if (dot(n, vRel) > 0.0 && mat != 8 && mat != 9) n = -n;
    float side = flatSide(n);
    // (the trees one flat tone: no lumpy texture)
    frag = vec4(farTone(alb * (mat == 7 ? 0.94 : mix(SHADE, 1.0, side)), dist) + emitCol * emit, 0.0);
}
)";

// ---------------------------------------------------------------- the sea (fullscreen: the curved surface per pixel)
// Broad slowly flowing strokes in close tones, a pale lagoon band round the islands ringed with a fine line, the white
// surf round their shores and, a little further out, a broken line of foam breathing on the music, the boats' wakes;
// lit flat.
inline const char* WATER_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform mat4 uInvVP, uVP;
uniform sampler2D uSeabed;
uniform vec2 uInvRes;
uniform vec4 uBoats[24];     // x z, heading, speed
uniform vec4 uBoatsB[24];    // length, beam, kind, -
uniform int uNumBoats;
uniform vec4 uFlyers[24];    // the islands leaving the sea: x z, radius, how far off it (0..1)
uniform int uNumFlyers;
uniform float uStir;         // the water stirred round them (0..1)
// smoothstep over w on either side of e (the wakes: w the pixel's footprint)
float wstep(float e, float x, float w) { return smoothstep(e - w, e + w, x); }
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
    // a pixel's footprint on the sea (stretched at grazing angles)
    float foot = t * 0.9 * uInvRes.y / max(-dy, 0.04);
    float mid = 1.0 - smoothstep(800.0 + alt * 4.0, 6000.0 + alt * 8.0, t);
    // the depth under the surface: the floor's height under the sea (the seabed pass), filtered (bilinear over the
    // valid texels: a texel of ground well in front of this water, another island's, is no floor of it; no terrain
    // there is the deep)
    vec2 hp = gl_FragCoord.xy - 0.5;
    ivec2 h0 = ivec2(floor(hp));
    vec2 hf = hp - vec2(h0);
    ivec2 hm = textureSize(uSeabed, 0) - 1;
    {
        // (hidden: the ground well in front of the sea all round this pixel's 2 x 2 group, a pixel's margin about it:
        // the whole group left to it, the same for its four pixels, their derivatives untouched)
        ivec2 g0 = (ivec2(gl_FragCoord.xy) / 2) * 2 - 1;
        bool hidden = true;
        for (int k = 0; k < 16; k++) {
            vec4 s = texelFetch(uSeabed, clamp(g0 + ivec2(k % 4, k / 4), ivec2(0), hm), 0);
            hidden = hidden && s.a != 0.0 && abs(s.a) < t * 0.96 - 2.0;
        }
        if (hidden) discard;
    }
    vec4 y4, v4;
    for (int i = 0; i < 4; i++) {
        vec4 s = texelFetch(uSeabed, clamp(h0 + ivec2(i % 2, i / 2), ivec2(0), hm), 0);
        y4[i] = s.a == 0.0 ? -60.0 : s.r;
        v4[i] = s.a != 0.0 && abs(s.a) < t * 0.96 - 2.0 ? 0.0 : 1.0;
    }
    vec4 bw = vec4((1.0 - hf.x) * (1.0 - hf.y), hf.x * (1.0 - hf.y), (1.0 - hf.x) * hf.y, hf.x * hf.y) * v4;
    float bsum = bw.x + bw.y + bw.z + bw.w;
    float depthF = bsum > 1e-4 ? clamp(-dot(y4, bw) / bsum, 0.0, 60.0) : 60.0;
    // (the surf rim's width breathing slowly)
    float foamW = 1.5 + 0.12 * sin(uTime * 0.6 + wp.x * 0.01 + wp.y * 0.008);
    // how much of the pixel is shallower than the shallows (9 m), the lagoon band (3.2 m), the surf rim: four samples
    // a pixel (at +-1/4 pixel, the floor filtered between its texels), each thresholded (smoothly over a little of the
    // depth's slope): the borders antialiased like the edges of geometry, even where the floor drops many meters
    // within a pixel (a shelf's edge seen far away)
    vec3 bands = vec3(0.0);
    ivec2 c0 = ivec2(floor(hp + 0.5));
    float yv[9], vv[9];
    for (int k = 0; k < 9; k++) {
        vec4 s = texelFetch(uSeabed, clamp(c0 + ivec2(k % 3 - 1, k / 3 - 1), ivec2(0), hm), 0);
        yv[k] = s.a == 0.0 ? -60.0 : s.r;
        vv[k] = s.a != 0.0 && abs(s.a) < t * 0.96 - 2.0 ? 0.0 : 1.0;
    }
    vec3 th = vec3(9.0, 3.6, foamW);
    float fwd = fwidth(depthF);
    vec3 wd = min(vec3(fwd * 0.5), th * 0.3);
    for (int q = 0; q < 4; q++) {
        vec2 p = vec2(1.0) + (hp - vec2(c0)) + vec2(q % 2 == 0 ? -0.25 : 0.25, q < 2 ? -0.25 : 0.25);
        ivec2 b = clamp(ivec2(floor(p)), ivec2(0), ivec2(1));
        vec2 f = clamp(p - vec2(b), 0.0, 1.0);
        int i0 = b.y * 3 + b.x;
        vec4 w4 = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y) *
                  vec4(vv[i0], vv[i0 + 1], vv[i0 + 3], vv[i0 + 4]);
        float ws = w4.x + w4.y + w4.z + w4.w;
        float d = ws > 1e-4 ? clamp(-dot(vec4(yv[i0], yv[i0 + 1], yv[i0 + 3], yv[i0 + 4]), w4) / ws, 0.0, 60.0) : 60.0;
        bands += 1.0 - smoothstep(th - wd, th + wd, vec3(d));
    }
    bands *= 0.25;
    // a fine line round the lagoon band, outside it: about 1.6 m wide on the water (from the floor's slope under the
    // pixel: d - 3.2 m of depth over the slope is the distance to the band, in pixels), at least a pixel and a half;
    // none where the floor runs flat at that depth (it would spread into patches), nor across a jump of the floor out
    // in the deep
    float px = (depthF - 3.2) / max(fwd, 1e-4);
    float lw = max(1.6 / max(foot, 1e-4), 1.5);
    float line = (1.0 - smoothstep(lw - 0.75, lw + 0.75, px)) * (1.0 - bands.y) * smoothstep(0.02, 0.06, fwd / max(foot, 1e-4)) *
                 (1.0 - smoothstep(5.0, 7.0, depthF));
    // the strokes (bending round the shores only in the shallows: further out the floor ends with the island's mesh,
    // a seam in the strokes)
    float v = seaField(wp, t, alt, depthF, 3.5);
    float vw = fwidth(v);
    float farS = smoothstep(alt * 6.0 + 300.0, alt * 30.0 + 3500.0, t);
    vec3 col = seaBands(v, vw, farS, uPal[P_SEA_A], uPal[P_SEA_B], uPal[P_SEA_C], uPal[P_SEA_CALM]);
    col = mix(col, mix(col, uPal[P_LAGOON], 0.38), bands.x);
    col = mix(col, uPal[P_LINE], line);
    col = mix(col, uPal[P_LAGOON], bands.y);
    // white: the surf rim round the beaches, the boats' wakes, the falls' feet (their edges over about a pixel)
    float foam = bands.z * mid;
    float aw0 = foot * 0.7;
    for (int i = 0; i < 24; i++) {
        if (i >= uNumBoats) break;
        vec2 d = wp - uBoats[i].xy;
        float L = uBoatsB[i].x;
        float sp = uBoats[i].w;
        bool sailing = uBoatsB[i].z < 1.5;  // (sailboats leave a lighter, shorter wake than motorboats)
        float wl = sailing ? 6.0 + sp * 4.0 + L * 1.5 : 10.0 + sp * 10.0;
        if (dot(d, d) > (wl + L) * (wl + L)) continue;
        vec2 fw = vec2(cos(uBoats[i].z), sin(uBoats[i].z));
        vec2 sd = vec2(-fw.y, fw.x);
        float along = -dot(d, fw) - L * 0.35;  // behind the stern: > 0
        float across = dot(d, sd);
        float B = uBoatsB[i].y;
        float sk = clamp(sp / 12.0, 0.0, 1.0);
        if (along > -L) {
            // a white wedge narrowing behind the stern, the two arms of the V (straight, tapering to a point)
            float al = max(along, 0.0);
            // (each faded out once thinner than a pixel: no broken dashes far away; seen from low down, the camera
            // near the water, the wedge shorter and the arms gone: long thin shapes there crossed the whole view)
            float low = smoothstep(6.0, 45.0, alt);
            float len = min(wl * (sailing ? 0.25 : 0.3), 6.0 + L * 2.0) * (0.4 + 0.6 * sk) * mix(0.35, 1.0, low);
            float tw = B * 0.45 * (1.0 - al / max(len, 1e-3));
            float trail = wstep(abs(across), tw, aw0) * wstep(-L * 0.5, along, aw0) * step(foot * 0.5, B * 0.4);
            float armL = min(wl * 0.25, 5.0 + L * 1.5) * sk;
            float aw = 0.12 + B * 0.12;
            float arm = abs(abs(across) - al * 0.36 - B * 0.4);
            float vv2 = wstep(arm, aw * (1.0 - al / max(armL, 1e-3)), aw0) * wstep(0.0, along, aw0) * step(foot * 0.7, aw) * step(25.0, alt);
            foam = max(foam, max(trail, vv2 * step(0.15, sk)));
        }
    }
    // the shadows of the islands in flight, the foam where the sea is stirred round them
    for (int i = 0; i < 24; i++) {
        if (i >= uNumFlyers) break;
        vec2 d = wp - uFlyers[i].xy;
        float R = uFlyers[i].z, l = length(d);
        if (l > R * 1.75) continue;
        float an = atan(d.y, d.x), wb = 1.0 + 0.07 * sin(an * 3.0 + R) + 0.04 * sin(an * 7.0 + R * 2.0 + uTime * 0.5);
        float e = l / (R * wb), ew = foot * 0.8 / R + 1e-3;
        col *= mix(1.0, 0.76, (1.0 - smoothstep(1.0 - ew, 1.0 + ew, e)) * smoothstep(0.02, 0.35, uFlyers[i].w));
        float w0 = min(0.013 + 0.009 * sin(an * 5.0 + R), 2.4 / R) * uStir;
        float f1 = abs(e - 1.12 - 0.03 * sin(an * 11.0 + uTime * 0.7)) - w0;
        float f2 = abs(e - 1.12 - 0.42 * fract(uTime * 0.16 + R) - 0.02 * sin(an * 9.0 - uTime * 0.5)) - w0 * 0.55 * (1.0 - fract(uTime * 0.16 + R));
        foam = max(foam, (1.0 - smoothstep(-ew, ew, min(f1, f2))) * step(0.004, uStir));
    }
    frag = vec4(mix(col, uPal[P_FOAM], clamp(foam, 0.0, 1.0)), 0.0);
}
)";

// ---------------------------------------------------------------- clouds: flat puffs (instanced sprites)
inline const char* CLOUD_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iPos;   // xyz (relative to the eye), radius
layout(location = 2) in vec4 iP;     // seed, alpha, flat bottom (y, relative), shade
uniform mat4 uVP;
uniform vec3 uRight, uUp;
out vec2 vQ;
out vec3 vRel;
flat out vec4 vP;
flat out float vR;
void main() {
    vQ = aCorner;
    vP = iP;
    vR = iPos.w;
    vec3 w = iPos.xyz + (uRight * aCorner.x + uUp * aCorner.y) * iPos.w;
    vRel = w;
    gl_Position = uVP * vec4(w, 1.0);
}
)";
// Each puff a plain disc, the cluster's bottom cut flat, its lower part a flat shade (one crisp line), faded
// into the distance.
inline const char* CLOUD_FS = R"(#version 330 core
in vec2 vQ;
in vec3 vRel;
flat in vec4 vP;
flat in float vR;
out vec4 frag;
void main() {
    float r = length(vQ);
    float aa = fwidth(r) * 1.2;
    float a = 1.0 - smoothstep(0.96 - aa, 0.96, r);
    float wy = vRel.y + uEye.y;
    float wb = max(vR * 0.02, fwidth(wy) * 0.75);
    a *= smoothstep(vP.z - wb, vP.z + wb, wy);
    if (a < 0.003) discard;
    float lo = vRel.y + uEye.y - (vP.z + vR * 0.3);
    float wl = max(fwidth(lo), 1e-3);
    float top = smoothstep(-wl, wl, lo);
    vec3 fc = mix(uPal[P_CLOUD_SHADE], uPal[P_CLOUD_LIT], top);
    a *= vP.y;
    frag = vec4(fc * a, a);
}
)";

// ---------------------------------------------------------------- the cascades, and the foam at their feet
inline const char* FALL_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;   // relative to the eye
layout(location = 1) in vec3 aAux;   // across (-1..1), down (meters), seed
uniform mat4 uVP;
uniform float uCurv;
out vec3 vAux;
void main() {
    vec3 rel = aPos;
    rel.y -= 0.5 * uCurv * dot(rel.xz, rel.xz);
    vAux = aAux;
    gl_Position = uVP * vec4(rel, 1.0);
}
)";
// White water, long dashes of the lagoon's pale tone running down it.
inline const char* FALL_FS = R"(#version 330 core
in vec3 vAux;
out vec4 frag;
uniform float uRush;        // the falling water's clock
void main() {
    float fl = n2(vec2(vAux.x * 2.4 + vAux.z * 50.0, vAux.y * 0.085 - uRush));
    float w = max(fwidth(fl), 0.02);
    vec3 pale = mix(uPal[P_LAGOON], uPal[P_FOAM], 0.35);
    frag = vec4(mix(pale, uPal[P_FOAM], smoothstep(0.4 - w, 0.4 + w, fl)), 0.0);
}
)";
inline const char* FOAM_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iPos;    // relative to the eye, radius
layout(location = 2) in vec4 iP;      // how far its shade goes to the lagoon's tone, -, -, -
uniform mat4 uVP;
uniform vec3 uRight, uUp;
uniform float uCurv;
out vec2 vQ;
flat out float vTone;
void main() {
    vQ = aCorner;
    vTone = iP.x;
    vec3 c = iPos.xyz;
    c.y -= 0.5 * uCurv * dot(c.xz, c.xz);
    gl_Position = uVP * vec4(c + (uRight * aCorner.x + uUp * aCorner.y) * iPos.w, 1.0);
}
)";
// A plain disc in two tones, the light over its shade by one crisp curve.
inline const char* FOAM_FS = R"(#version 330 core
in vec2 vQ;
flat in float vTone;
out vec4 frag;
void main() {
    float r = length(vQ);
    float aa = fwidth(r) * 1.2;
    float a = 1.0 - smoothstep(0.96 - aa, 0.96, r);
    if (a < 0.003) discard;
    float s = 1.0 - smoothstep(-aa, aa, length(vQ - vec2(0.16, 0.5)) - 0.98);
    vec3 c = mix(mix(uPal[P_FOAM], uPal[P_LAGOON], vTone), uPal[P_FOAM], s);
    frag = vec4(c * a, a);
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
// A crisp disc; the softest ones (the beam, the mist) kept soft.
inline const char* GLOW_FS = R"(#version 330 core
in vec2 vQ;
in vec4 vCol;
out vec4 frag;
void main() {
    float r = length(vQ);
    float a;
    if (vCol.a < 0.95) {
        float w = fwidth(r);
        a = (1.0 - smoothstep(0.32 - w, 0.32 + w, r)) * 0.55;
    } else {
        float halo = exp(-r * r * 6.0) * (1.0 - smoothstep(0.75, 1.0, r));
        a = halo * (0.3 + vCol.a);
    }
    frag = vec4(vCol.rgb * a, 0.0);
}
)";

// ---------------------------------------------------------------- the well: flat quads (panes, the tiles, the ghost)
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
    if (vQ.z < 0.0) {
        // rounded corners (-z, -w: the corner's radius over the half width, the half height)
        vec2 rr = -vQ.zw;
        float d = length(max(q - (1.0 - rr), 0.0) / rr);
        float aa = max(fwidth(d), 1e-4);
        a *= 1.0 - smoothstep(1.0 - aa, 1.0, d);
    }
    frag = vec4(vCol.rgb, vCol.a * a);
}
)";

// ---------------------------------------------------------------- the frame
// The colours as authored (no curve, no grade, no vignette); the slow motion's glassy blue, the bridge, the dimming.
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
    c = mix(c, mix(vec3(g), c * uSlowTint, 0.65), uSlow * (1.0 - pk));
    c = mix(c, uBridgeCol, uBridge * (1.0 - pk));
    c = mix(c, uBridgeInk, uBridge * pk);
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
inline std::string with(const char* fs, const char* a, const char* b = "", const char* c = "") {
    std::string s(fs);
    const size_t nl = s.find('\n');
    return s.substr(0, nl + 1) + a + b + c + s.substr(nl + 1);
}

} // namespace islands_shaders
