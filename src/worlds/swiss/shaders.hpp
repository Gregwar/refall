#pragma once
// SWISS POSTER shaders: flat, crisp shapes (rectangles, rounded plates, discs) for the board, and the country behind it.

namespace swiss_shaders {

// Instanced shapes in pixels (top-left origin), clipped to a rectangle. Kinds: 0 rectangle, 1 rounded rectangle
// (p1: corner radius, pixels), 2 disc (p1: radius, pixels), 3 bird (p1: wing beat -1 down .. 1 up).
inline const char* SHAPE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;   // -1..1
layout(location = 1) in vec4 aRect;     // x0, y0, x1, y1 (pixels)
layout(location = 2) in vec4 aCol;      // sRGB, straight alpha
layout(location = 3) in vec4 aKind;     // kind, p1, p2, p3
layout(location = 4) in vec4 aClip;     // x0, y0, x1, y1 (pixels)
uniform vec2 uRes;
out vec2 vPix;
flat out vec4 vRect, vCol, vKind, vClip;
void main() {
    vec2 lo = aRect.xy - 1.0, hi = aRect.zw + 1.0;
    vec2 p = mix(lo, hi, aCorner * 0.5 + 0.5);
    vPix = p;
    vRect = aRect; vCol = aCol; vKind = aKind; vClip = aClip;
    gl_Position = vec4(p.x / uRes.x * 2.0 - 1.0, 1.0 - p.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
inline const char* SHAPE_FS = R"(#version 330 core
in vec2 vPix;
flat in vec4 vRect, vCol, vKind, vClip;
out vec4 frag;
float span(float p, float a, float b) { return clamp(min(p - a, b - p) + 0.5, 0.0, 1.0); }
void main() {
    float cov;
    vec2 c = 0.5 * (vRect.xy + vRect.zw), hs = 0.5 * (vRect.zw - vRect.xy);
    if (vKind.x < 0.5) {
        cov = span(vPix.x, vRect.x, vRect.z) * span(vPix.y, vRect.y, vRect.w);
    } else if (vKind.x < 1.5) {
        float r = min(vKind.y, min(hs.x, hs.y));
        vec2 q = abs(vPix - c) - (hs - r);
        float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
        cov = clamp(0.5 - d, 0.0, 1.0);
    } else if (vKind.x < 2.5) {
        cov = clamp(vKind.y - length(vPix - c) + 0.5, 0.0, 1.0);
    } else {
        // a bird: two wings from a small body, the inner wing raised by the beat, the outer one trailing
        vec2 l = (vPix - c) / hs.x;
        l.y = -l.y;
        float ax = abs(l.x);
        float f = vKind.y;
        float yw = 0.5 * f * min(ax / 0.45, 1.0) * 0.45 + (0.15 * f - 0.28) * max(ax - 0.45, 0.0)
                 - 0.06 * smoothstep(0.0, 0.2, ax);
        float th = mix(0.15, 0.035, smoothstep(0.0, 1.0, ax));
        float d = (abs(l.y - yw) - th) * hs.x;
        d = max(d, (ax - 1.0) * hs.x);
        cov = clamp(0.5 - d, 0.0, 1.0);
    }
    cov *= span(vPix.x, vClip.x, vClip.z) * span(vPix.y, vClip.y, vClip.w);
    float a = vCol.a * cov;
    frag = vec4(vCol.rgb * a, a);
}
)";

// ---- The country (landscape.hpp): every surface in the few flat tones of what it is made of, cut along crisp edges.
// Vertex: a place, a normal, (material, u, v, a peak's snow line), (its form's middle, its class). INST: drawn many
// times (its place and scale; forward and its height's scale; paint, paint, phase (or how much of the drop's paint), kind). DEPTH: the light's view.
inline const char* WORLD_VS = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNor;
layout(location = 2) in vec4 aMat;
layout(location = 3) in vec4 aForm;
#ifdef INST
layout(location = 4) in vec4 iAt;
layout(location = 5) in vec4 iFwd;
layout(location = 6) in vec4 iPaint;
#endif
uniform mat4 uVP;
uniform float uSink[5];         // the setting up: how far each class is still down; the ground, how flat
uniform float uTime, uWind;
#ifndef DEPTH
uniform float uMirror;          // 1: seen in the lake
uniform vec3 uEye;
uniform mat4 uLightVP, uTrainVP;
uniform vec4 uHaze;             // where it starts, its reach, its most, its height
out vec3 vPos, vNor, vLit, vLitT;
out vec2 vUv;
out float vHaze, vSnow;
flat out int vMat;
flat out vec3 vPaint;
#endif
void main() {
    vec3 p = aPos, n = aNor;
    vec3 form = aForm.xyz;
#ifdef INST
    vec3 f = normalize(iFwd.xyz), s = normalize(cross(f, vec3(0.0, 1.0, 0.0))), u = cross(s, f);
    if (iPaint.w < 0.5) p.x += uWind * sin(uTime * 1.1 + iPaint.z) * max(p.y, 0.0) * max(p.y, 0.0) * 0.012; // (a fir's top sways)
    p *= iAt.w * vec3(1.0, iFwd.w, 1.0);
    p = iAt.xyz + f * p.x + u * p.y + s * p.z;
    n = normalize(f * n.x + u * n.y / max(iFwd.w, 0.05) + s * n.z);
    form = iAt.xyz;
#endif
    vec3 stood = p; // (once set up)
    int c = int(aForm.w + 0.5);
    if (c == 1) p.y *= 1.0 - uSink[1];
    else p.y -= uSink[c];
#ifdef DEPTH
    gl_Position = uVP * vec4(p, 1.0);
#else
    vPos = p;
    vNor = n;
    vUv = aMat.yz;
    vSnow = aMat.w;
    vMat = int(aMat.x + 0.5);
    vPaint = vec3(0.0);
#ifdef INST
    vPaint = iPaint.xyz;
    if (vMat == 7 && iPaint.y < uHaze.w) vMat = 8; // (a larch among the firs)
#endif
    vec3 q = stood + n * (vMat == 0 ? 0.45 : 0.09); // (the ground's own slopes are cut by their tones)
    vec4 l = uLightVP * vec4(q, 1.0);
    vLit = l.xyz / l.w * 0.5 + 0.5;
    l = uTrainVP * vec4(stood + n * 0.05, 1.0);
    vLitT = l.xyz / l.w * 0.5 + 0.5;
    float d = distance(form, uEye);
    vHaze = uHaze.z * (1.0 - exp(-max(d - uHaze.x, 0.0) / uHaze.y));
    if (uMirror > 0.5) p.y = -max(p.y, 0.3); // (the shallows just under it)
    gl_Position = uVP * vec4(p, 1.0);
#endif
}
)";
inline const char* DEPTH_FS = R"(#version 330 core
out vec4 frag;
void main() { frag = vec4(1.0); }
)";
inline const char* WORLD_FS = R"(#version 330 core
in vec3 vPos, vNor, vLit, vLitT;
in vec2 vUv;
in float vHaze, vSnow;
flat in int vMat;
flat in vec3 vPaint;
out vec4 frag;
uniform vec3 uTone[66];         // lit, between, in shade: of each material (swiss::Mat)
uniform vec3 uPaint[8], uPaintDrop[8]; // the seven pieces', the line's own red; in the song's drop
uniform vec3 uCliff[3], uRock[3], uSnowC[3], uAlp[3], uShore, uHazeC, uL, uEye, uTunnel;
uniform vec4 uLand;             // the snow line, how jagged, the green's top, the fields
uniform sampler2DShadow uShadow, uShadowT;
uniform float uTrainShade, uCool, uTime;

// 1 past the edge, its cut a pixel wide
float cut(float v, float w) { return clamp(v / w + 0.5, 0.0, 1.0); }
float tri(float x) { return abs(fract(x) * 2.0 - 1.0); }
void main() {
    vec3 n = normalize(vNor);
    float d = dot(n, uL), wd = max(fwidth(d), 1e-4), py = vPos.y, wy = max(fwidth(py), 1e-4);
    vec2 wu = max(fwidth(vUv), vec2(1e-4));
    float along = fwidth(length(vPos.xz));
    // the shadows cast, their edges cut clean
    float lit = smoothstep(0.3, 0.7, texture(uShadow, vLit));
    if (uTrainShade > 0.5 && all(greaterThan(vLitT, vec3(0.0))) && all(lessThan(vLitT, vec3(1.0)))) lit = min(lit, smoothstep(0.3, 0.7, texture(uShadowT, vLitT)));
    vec3 col;
    vec3 t0 = uTone[vMat * 3], t1 = uTone[vMat * 3 + 1], t2 = uTone[vMat * 3 + 2];
    float haze = vHaze;
    if (vMat == 0) {
        // meadows, in broad swathes; rock where they fall away; a pale shore
        float swath = sin(vPos.x * 0.085 + 1.9 * sin(vPos.z * 0.045 + 0.6)) + 0.55 * sin(vPos.z * 0.14 + vPos.x * 0.05);
        float ws = max(fwidth(swath), 1e-4);
        float e = d + 0.075 * cut(swath - 0.35, ws) - 0.06 * cut(-swath - 0.75, ws);
        float we = wd;
        col = mix(t2, t1, cut(e - 0.42, we));
        col = mix(col, t0, cut(e - 0.665, we));
        float wn = max(fwidth(n.y), 1e-4);
        vec3 rock = mix(uCliff[2], uCliff[1], cut(d - 0.3, wd));
        rock = mix(rock, uCliff[0], cut(d - 0.62, wd));
        col = mix(rock, col, cut(n.y - 0.49, wn));
        col = mix(col, mix(t2, uShore, 0.5 + 0.5 * step(0.4, d)), cut(0.62 - py, wy));
        col = mix(mix(t2, col, 0.15), col, lit);
    } else if (vMat == 1) {
        // a flank: one tone; the snow, the rock, the green, each with its jagged edge
        float u = vUv.x, wv = max(max(fwidth(u) * 0.8, wy), 1e-4);
        float teeth = 0.66 * tri(u * 0.085) + 0.3 * tri(u * 0.21 + 0.3) + 0.12 * tri(u * 0.53 + 0.1);
        float up = cut(d - 0.62, wd), mid = cut(d - 0.24, wd);
        up *= lit; mid *= mix(0.0, 1.0, lit);
        vec3 snow = mix(mix(uSnowC[2], uSnowC[1], mid), uSnowC[0], up);
        vec3 rock = mix(mix(uRock[2], uRock[1], mid), uRock[0], up);
        vec3 alp = mix(mix(uAlp[2], uAlp[1], mid), uAlp[0], up);
        col = mix(alp, rock, cut(py - uLand.z - 9.0 * (teeth - 0.5), wv));
        float line = uLand.x + vSnow + uLand.y * (0.55 - teeth) * 2.0;
        // rock showing through, thin wedges down from the ridges
        float w = tri(u * 0.075 + 0.13) - 0.84 - 0.009 * max(py - line, 0.0);
        col = mix(col, snow, cut(py - line, wv) * (1.0 - cut(w, max(fwidth(w), 1e-4))));
    } else if (vMat == 9) {
        // the bed: ballast, sleepers, two rails; from afar, their mean
        col = mix(t2, t0, lit * cut(d - 0.3, wd));
        float far = smoothstep(0.18, 0.45, wu.y);
        float sl = cut(0.2 - abs(fract(vUv.y / 0.8) - 0.5) * 0.8 * 0.72, wu.y) * cut(0.72 - abs(vUv.x), wu.x);
        col = mix(col, t1, mix(sl, 0.18, far) );
        float rail = cut(0.055 - abs(abs(vUv.x) - 0.42), wu.x);
        col = mix(col, t2 * 0.8, rail * mix(1.0, 0.55, smoothstep(0.06, 0.2, wu.x)));
    } else if (vMat == 10) {
        // inside the hill: a rib every 6 units, the dark in steps ahead
        float rib = cut(0.55 - abs(fract(vUv.x / 6.0) - 0.5) * 6.0, wu.x);
        float dist = distance(vPos, uEye), g = floor(clamp(dist / 9.0, 0.0, 4.0)) / 4.0;
        col = mix(mix(t1, t0, rib), uTunnel, 0.25 + 0.75 * g);
        haze = 0.0;
    } else if (vMat == 11) {
        col = mix(t1, t0, cut(vUv.y - 0.12 - 0.1 * sin(vUv.x * 1.1), wu.y));
        haze = 0.0;
    } else if (vMat == 13) {
        // running water: long pale strokes going down with it
        float a = tri(vUv.x * 2.5 + 0.35 * sin(vUv.y * 0.6)), b = fract(vUv.y * 0.11 - uTime * 0.22 + 0.37 * floor(vUv.x * 5.0));
        col = mix(t1, t0, cut(0.4 - a, max(fwidth(a), 1e-4)) * step(b, 0.55) * step(wu.x, 0.4));
    } else if (vMat == 17) {
        // a row's cells, along its wagon
        int i = int(clamp(floor(vUv.x), 0.0, 9.0));
        float c = i < 5 ? floor(vPaint.x / pow(8.0, float(i)) + 0.001) : floor(vPaint.y / pow(8.0, float(i - 5)) + 0.001);
        int j = int(mod(c, 8.0) + 0.5);
        vec3 p = mix(uPaint[j], uPaintDrop[j], vPaint.z);
        float shade = cut(d - 0.12, wd) * lit;
        col = mix(p * 0.72 + 0.04 * uTone[2 * 3 + 2], p, shade);
    } else if (vMat == 18) {
        col = mix(t2, t1, cut(d + 0.25, wd));
        col = mix(col, t0, cut(d - 0.2, wd));
        haze *= 0.5;
    } else if (vMat == 21) {
        // a field, in stripes
        float a = abs(fract(vUv.y / 1.25) - 0.5) * 1.25 - 0.3125;
        col = mix(t2, mix(t1, t0, mix(cut(a, wu.y), 0.5, smoothstep(0.25, 0.7, wu.y))), lit);
    } else if (vMat == 6 || vMat == 14 || vMat == 19) {
        col = t0;
    } else {
        col = mix(t2, t1, cut(d - 0.12, wd));
        col = mix(col, t0, cut(d - 0.5, wd));
        col = mix(t2, col, lit);
    }
    col = mix(col, uHazeC, haze);
    float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
    col = mix(col, mix(vec3(l), col, 0.62) * vec3(0.9, 0.97, 1.06), uCool);
    frag = vec4(col, 1.0);
}
)";

// The sky: flat bands, paler toward the horizon; the sun and its halos.
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uRight, uUp, uFwd;  // the view's axes, by the half width and height of its field
uniform vec2 uShift;
uniform vec3 uTop, uMid, uLow, uSunC, uSun;
uniform float uSunR, uCool, uDusk;
void main() {
    vec2 q = vUv * 2.0 - 1.0 + uShift;
    vec3 d = normalize(uFwd + uRight * q.x + uUp * q.y);
    float e = asin(clamp(d.y, -1.0, 1.0)) * 57.2958, w = max(fwidth(e), 1e-4);
    // (six bands, wider as they rise)
    float k = 0.0;
    k += clamp((e - 7.0) / w + 0.5, 0.0, 1.0) * 0.2;
    k += clamp((e - 11.5) / w + 0.5, 0.0, 1.0) * 0.2;
    k += clamp((e - 17.0) / w + 0.5, 0.0, 1.0) * 0.2;
    k += clamp((e - 24.0) / w + 0.5, 0.0, 1.0) * 0.2;
    k += clamp((e - 33.0) / w + 0.5, 0.0, 1.0) * 0.2;
    vec3 c = mix(mix(uLow, uMid, min(k * 2.0, 1.0)), uTop, max(k * 2.0 - 1.0, 0.0));
    float a = acos(clamp(dot(d, uSun), -1.0, 1.0)) * 57.2958, wa = max(fwidth(a), 1e-4);
    c = mix(c, uSunC, 0.14 * clamp((uSunR * 4.2 - a) / wa + 0.5, 0.0, 1.0));
    c = mix(c, uSunC, 0.2 * clamp((uSunR * 2.3 - a) / wa + 0.5, 0.0, 1.0));
    c = mix(c, uSunC, clamp((uSunR - a) / wa + 0.5, 0.0, 1.0));
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(c, mix(vec3(l), c, 0.62) * vec3(0.9, 0.97, 1.06), uCool);
    frag = vec4(mix(c, c * vec3(0.4, 0.42, 0.55), uDusk), 1.0);
}
)";

// The lake over what it mirrors, and the light's touches on it (thin lenses, level on the screen).
inline const char* LAKE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 4) in vec4 iAt;       // x, z, phase
uniform mat4 uVP;
uniform vec3 uRightDir;
uniform float uTime, uGlint;
uniform vec4 uSunPath;                  // where the sun is, seen from here: its direction, how strong its path
uniform vec3 uEye;
out vec2 vC;
out float vA;
void main() {
    vC = aCorner;
    vec3 p;
    vA = 1.0;
    if (uGlint > 0.5) {
        float s = sin(uTime * (0.5 + 0.5 * fract(iAt.z * 7.3)) + iAt.z * 40.0);
        float d = distance(vec3(iAt.x, 0.0, iAt.y), uEye);
        vec2 to = normalize(vec2(iAt.x, iAt.y) - uEye.xz);
        float path = uSunPath.z * smoothstep(0.975, 0.997, dot(to, uSunPath.xy));
        float on = step(fract(iAt.z * 13.7), 0.42 + path);
        float len = (0.9 + 1.7 * fract(iAt.z * 3.1)) * (0.55 + 0.45 * s) * on * (1.0 + 0.8 * path);
        p = vec3(iAt.x, 0.03, iAt.y) + uRightDir * aCorner.x * len + vec3(-uRightDir.z, 0.0, uRightDir.x) * aCorner.y * 0.26 * step(0.01, on);
    } else {
        p = vec3(aCorner.x * 124.0, 0.0, 54.0 + aCorner.y * 56.0);
    }
    gl_Position = uVP * vec4(p, 1.0);
}
)";
inline const char* LAKE_FS = R"(#version 330 core
in vec2 vC;
in float vA;
out vec4 frag;
uniform vec3 uLake, uLakeLit;
uniform float uGlint, uClear, uCool;
void main() {
    vec3 c = uGlint > 0.5 ? uLakeLit : uLake;
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(c, mix(vec3(l), c, 0.62) * vec3(0.9, 0.97, 1.06), uCool);
    float a = uClear;
    if (uGlint > 0.5) { // (a lens: pointed at its ends)
        float e = 1.0 - vC.x * vC.x - abs(vC.y);
        a = clamp(e / max(fwidth(e), 1e-4) + 0.5, 0.0, 1.0);
    }
    frag = vec4(c * a, a);
}
)";

} // namespace swiss_shaders
