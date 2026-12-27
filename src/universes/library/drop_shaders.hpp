#pragma once
// LIBRARY's drops' shaders (see drops.hpp): the sheets of paper (sails, loose leaves), the sea, the sky over both drops.
#include <string>

namespace library_drops {

// ---------------------------------------------------------------- toon light for these surfaces, and their noise
inline const char* TOON = R"(
uniform vec3 uAmb, uKeyDir, uKeyCol, uLineCol;
float band2(float l) { return smoothstep(0.02, 0.07, l) * 0.62 + smoothstep(0.36, 0.42, l) * 0.38; }
vec3 toonLit(vec3 alb, vec3 N) { return alb * (uAmb * (0.8 + 0.2 * N.y) + uKeyCol * band2(dot(N, uKeyDir))); }
float h12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vn(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h12(i), h12(i + vec2(1, 0)), f.x), mix(h12(i + vec2(0, 1)), h12(i + vec2(1, 1)), f.x), f.y);
}
float fb(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 3; i++) { s += a * vn(p); p = mat2(0.8, 0.6, -0.6, 0.8) * p * 2.03 + 0.37; a *= 0.5; }
    return s / 0.875;
}
)";

// ---------------------------------------------------------------- sheets of paper: a grid bent over its width
// Instance: c (center, its lines of text), x (half width, bend), y (half height, sag), col (paper, seed).
inline const char* SHEET_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 2) in vec4 iC;
layout(location = 3) in vec4 iX;
layout(location = 4) in vec4 iY;
layout(location = 5) in vec4 iCol;
uniform mat4 uVP;
uniform vec3 uOrigin;
out vec3 vN;
out vec2 vUv;
flat out vec4 vCol;
flat out vec3 vK;
void main() {
    vec3 X = iX.xyz, Y = iY.xyz;
    float lx = max(length(X), 1e-5), ly = max(length(Y), 1e-5);
    vec3 N = normalize(cross(X, Y));
    vec2 p = aPos;
    float d = iX.w * (1.0 - p.x * p.x) + iY.w * (1.0 - p.y * p.y);
    vec3 P = iC.xyz + X * p.x + Y * p.y + N * d;
    vec3 tx = X - N * (2.0 * iX.w * p.x), ty = Y - N * (2.0 * iY.w * p.y);
    vN = normalize(cross(tx, ty));
    vUv = p;
    vCol = iCol;
    vK = vec3(iC.w, lx, ly);
    gl_Position = uVP * vec4(P - uOrigin, 1.0);
}
)";
inline const char* SHEET_FS = R"(#version 330 core
in vec3 vN;
in vec2 vUv;
flat in vec4 vCol;
flat in vec3 vK;
uniform float uLineW;
out vec4 frag;
void main() {
    vec3 N = normalize(vN);
    if (!gl_FrontFacing) N = -N;
    vec3 alb = vCol.rgb;
    vec2 q = vUv * vK.yz;
    vec2 pw = fwidth(q) + 1e-6;
    if (vK.x > 0.5) {
        // lines of text, a word or a paragraph's end left out here and there
        float rows = vK.x;
        float v = (vUv.y * 0.5 + 0.5) * rows;
        float r = floor(v);
        float len = 0.55 + 0.25 * h12(vec2(r, vCol.a * 7.0));
        float in_ = step(abs(vUv.x), 0.8) * step(vUv.x, len) * step(0.9, r) * step(r, rows - 2.0);
        float ln = smoothstep(0.32, 0.4, abs(fract(v) - 0.5) + 0.0);
        float word = step(0.18, fract(vUv.x * (3.0 + 2.0 * h12(vec2(r, 3.0))) + h12(vec2(r, vCol.a))));
        float vis = 1.0 - smoothstep(0.25, 0.6, fwidth(v));
        alb = mix(alb, alb * 0.45, (1.0 - ln) * in_ * word * vis * 0.75);
    }
    vec3 c = toonLit(alb, N);
    c += alb * 0.12;
    vec2 e = (vK.yz - abs(q)) / pw;
    float ol = 1.0 - smoothstep(uLineW * 0.6, uLineW * 0.6 + 1.0, min(e.x, e.y));
    ol *= smoothstep(1.5, 5.0, min(vK.y / pw.x, vK.z / pw.y));
    c = mix(c, uLineCol * (0.3 + 0.7 * alb), ol * 0.8);
    frag = vec4(c, 1.0);
}
)";

// ---------------------------------------------------------------- the sea (its height the same as Drop::seaH)
inline const char* SEA_H = R"(
uniform float uPh, uAmp, uSpreadX;
uniform vec4 uBig;   // a great wave: x, height, z, -
float pk(float s) { return exp(s - 1.0) * 1.5 - 0.55; }
float seaH(vec2 p) {
    float h = 1.25 * pk(sin(dot(p, vec2(0.34, 0.09)) - uPh * 3.14159265));
    h += 0.75 * pk(sin(dot(p, vec2(-0.17, 0.45)) - uPh * 1.5707963 + 1.3));
    h += 0.3 * pk(sin(dot(p, vec2(0.8, 0.62)) - uPh * 3.14159265 + 0.7));
    vec2 e = (p - vec2(0.0, -0.8)) / vec2(11.5 + uSpreadX, 5.2);
    float m = smoothstep(0.75, 1.35, length(e));
    h *= mix(0.2, 1.0, m);
    float dx = (p.x - uBig.x) / 3.4, dz = (p.y - uBig.z) / 6.5;
    h += uBig.y * exp(-dx * dx - dz * dz) * mix(0.1, 1.0, m);
    return h * uAmp;
}
)";
inline const char* SEA_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform mat4 uVP;
uniform vec3 uOrigin;
uniform vec4 uGrid;   // half width near, half width far, z near, z far
uniform float uY;
out vec3 vP, vN;
void main() {
    float t = aPos.y * 0.5 + 0.5;
    float z = mix(uGrid.z, uGrid.w, t * t * 0.7 + t * 0.3);
    float x = aPos.x * mix(uGrid.x, uGrid.y, t * t * 0.7 + t * 0.3);
    vec2 p = vec2(x, z);
    float h = seaH(p), e = 0.12;
    vN = normalize(vec3(h - seaH(p + vec2(e, 0.0)), e, h - seaH(p + vec2(0.0, e))));
    vP = vec3(x, uY + h, z);
    gl_Position = uVP * vec4(vP - uOrigin, 1.0);
}
)";
inline const char* SEA_FS = R"(#version 330 core
in vec3 vP, vN;
uniform vec3 uDeep, uLight, uFoam, uSkyB, uEye;
uniform float uY, uReach;   // the water's level; how far it shows (a haze gives it to the sky beyond)
out vec4 frag;
void main() {
    vec3 N = normalize(vN);
    float h = (vP.y - uY) / max(uAmp, 0.05);
    vec2 g = vP.xz;
    // painted in flat bands, the crests lighter (the light through them), brush strokes along the wave
    float n = fb(g * vec2(0.55, 1.5) + vec2(-uPh * 0.35, 0.0));
    float t = h * 0.42 + (n - 0.5) * 0.7 + 0.2;
    vec3 c = mix(uDeep * 0.72, uDeep, smoothstep(0.0, 0.05, t));
    c = mix(c, mix(uDeep, uLight, 0.5), smoothstep(0.36, 0.41, t));
    c = mix(c, uLight, smoothstep(0.72, 0.77, t));
    float l = band2(dot(N, uKeyDir));
    c *= 0.74 + 0.34 * l;
    // the foam: torn caps on the crests, threads down their backs, a ring round the ship
    float dist = length(vP - uEye);
    float th = fb(g * vec2(0.9, 2.4) + vec2(-uPh * 0.5, 3.0));
    float cap = smoothstep(1.02, 1.06, (min(h, 1.05) + 0.14 * max(h - 1.05, 0.0)) * 0.62 + th * 0.85);
    float lace = 1.0 - smoothstep(0.02, 0.05 + dist * 0.0012, abs(th - 0.5));
    lace *= smoothstep(0.35, 0.7, h * 0.5 + 0.25) * 0.85;
    float ring = length((g - vec2(0.0, -0.8)) / vec2(10.7 + uSpreadX, 4.9)) + (th - 0.5) * 0.16;
    float rf = smoothstep(0.93, 0.95, ring) * (1.0 - smoothstep(1.05, 1.07, ring));
    float f = max(max(cap, lace), rf);
    c = mix(c, uFoam * (0.82 + 0.24 * l), f);
    c = mix(c, mix(uLight, uSkyB, 0.3), smoothstep(50.0, 120.0, dist) * 0.6);
    float a = 1.0 - smoothstep(uReach * 0.6, uReach, dist);
    frag = vec4(c * a, a);
}
)";

// ---------------------------------------------------------------- the sky: the room's backdrop, a storm rolling over it
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
uniform vec3 uSkyA, uSkyB, uCloud, uCloudS;   // the storm's
uniform vec3 uRoomA, uRoomB, uTop;             // the room's own backdrop (high, low); the light at the top of the shelves
uniform vec3 uEye, uR, uU, uF;                 // the eye (uR, uU: a screen's half width and height at 1 m)
uniform float uHor, uAsp, uT, uNight, uStorm, uTopK;
// the backdrop, as the room draws it (a wall of sky 19 m behind), carried on overhead
vec3 roomSky(vec3 d) {
    float k = (-19.0 - uEye.z) / min(d.z, -1e-3);
    float y = uEye.y + d.y * k;
    float hy = d.z < -1e-3 ? smoothstep(-14.0, 30.0, y) : 1.0;
    vec3 c = mix(uRoomB, uRoomA, hy * hy) * 0.95;
    vec2 sp = vec2(uEye.x + d.x * k, y) * 1.6;
    float h = h12(floor(sp));
    float st = step(0.95, h) * (1.0 - smoothstep(0.04, 0.14, length(fract(sp) - 0.5)));
    st *= d.z < -1e-3 ? 1.0 - smoothstep(24.0, 40.0, y) : 0.0;
    c += vec3(1.0, 0.95, 0.8) * st * uNight * (0.5 + 1.2 * step(0.99, h));
    return mix(c, uTop, uTopK * smoothstep(0.2, 1.0, normalize(d).y));
}
out vec4 frag;
void main() {
    vec3 room = roomSky(uF + uR * (vUv.x * 2.0 - 1.0) + uU * (vUv.y * 2.0 - 1.0));
    if (uStorm <= 0.0) { frag = vec4(room, 1.0); return; }
    vec2 p = vec2((vUv.x * 2.0 - 1.0) * uAsp, vUv.y * 2.0 - 1.0);
    float y = p.y - uHor;
    vec3 c = mix(uSkyB, uSkyA, smoothstep(0.02, 0.85, y));
    // a streaming storm sky in flat tones: piled clouds, smaller toward the horizon, lit on their tops
    float yy = max(y, 0.0) + 0.16;
    for (int i = 0; i < 2; i++) {
        float fi = float(i);
        vec2 q = vec2(p.x / (0.55 + yy * 0.7) + uT * (0.10 + 0.06 * fi) + fi * 5.0, log(yy) * (1.5 + 0.3 * fi)) * (1.5 + 0.7 * fi);
        vec2 up = vec2(-0.06, 0.16);
        float n0 = fb(q + fi * 9.0) + 0.1 * vn(q * 6.0), n1 = fb(q + up + fi * 9.0) + 0.1 * vn((q + up) * 6.0);
        float th = 0.60 + 0.03 * fi, aa = fwidth(n0) + 0.002;
        float m = smoothstep(th - aa, th + aa, n0);
        vec3 cc = mix(uCloudS, uCloud, smoothstep(0.005, 0.02, n0 - n1 + 0.02));
        cc = mix(cc, mix(uCloudS, uSkyA, 0.35), smoothstep(th + 0.16, th + 0.17, n0) * (1.0 - smoothstep(0.005, 0.02, n0 - n1 + 0.02)));
        c = mix(c, cc, m * smoothstep(0.0, 0.08, y));
    }
    vec2 sp = p * 14.0;
    c += vec3(1.0, 0.95, 0.8) * step(0.93, h12(floor(sp))) * (1.0 - smoothstep(0.05, 0.14, length(fract(sp) - 0.5))) * uNight * smoothstep(0.1, 0.25, y);
    frag = vec4(mix(room, c, uStorm), 1.0);
}
)";

inline std::string withToon(const char* src, const char* more = "") {
    const std::string s(src);
    const size_t nl = s.find('\n');
    return s.substr(0, nl + 1) + TOON + more + s.substr(nl + 1);
}
inline std::string with(const char* src, const char* more) {
    const std::string s(src);
    const size_t nl = s.find('\n');
    return s.substr(0, nl + 1) + more + s.substr(nl + 1);
}

} // namespace library_drops
