#pragma once
// The shaders of ABYSS's creatures, in 3D (see creatures.cpp). Grids of (u, v) bent into bodies by the vertex shaders, along
// curves worked out on the CPU (uCurves: two rows a curve: position and radius, normal and a value of its own).

namespace abyss_creatures {

inline const char* COMMON = R"(
uniform mat4 uVP;
uniform vec3 uEye, uG1, uG2, uWater, uSnow;
uniform float uT, uBeat, uPulse, uSeed;   // uBeat: the body's own beats, by which it swims and its light runs
uniform float uEnv;            // how much of it is there
uniform float uLife;           // the lights of the sea (out in slow motion, at a game over...)
uniform float uDim, uFront;    // a body lit only as far as uFront along it (0 .. 1), uDim of its light beyond
uniform float uAmb;            // the song's level, 0 calm .. 1 a peak
uniform float uPixel;          // a pixel's size at a unit's distance
uniform highp sampler2D uCurves;
const float PI = 3.14159265;
float hash11(float p) { p = fract(p * 0.1031); p *= p + 33.33; p *= p + p; return fract(p); }
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash22(vec2 p) { return vec2(hash12(p), hash12(p + 37.7)); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = p * 2.03 + vec2(1.7, 9.2); a *= 0.5; }
    return s;
}
// the distances to the nearest cell's point and to the next one
vec2 cells(vec2 p) {
    vec2 id = floor(p), f = fract(p);
    float a = 9.0, b = 9.0;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            vec2 o = vec2(float(i), float(j));
            float d = length(o + 0.15 + 0.7 * hash22(id + o) - f);
            if (d < a) { b = a; a = d; } else if (d < b) b = d;
        }
    return vec2(a, b);
}
vec4 node(int i, int row) { return texelFetch(uCurves, ivec2(clamp(i, 0, 127), row), 0); }
vec4 curveAt(float t, int c) { float x = clamp(t, 0.0, 1.0) * 127.0; int i = int(x); return mix(node(i, c * 2), node(i + 1, c * 2), x - float(i)); }
vec4 normAt(float t, int c) { float x = clamp(t, 0.0, 1.0) * 127.0; int i = int(x); return mix(node(i, c * 2 + 1), node(i + 1, c * 2 + 1), x - float(i)); }
vec3 tangentAt(float t, int c) { return normalize(curveAt(t + 0.008, c).xyz - curveAt(t - 0.008, c).xyz + vec3(1e-5, 0.0, 0.0)); }
// what the water leaves of a color at its distance (0 close .. 1 lost)
float murk(vec3 p) { return 1.0 - exp(-max(length(p - uEye) - uEye.z, 0.0) * 0.030); }
float lightAt(float y) { return uLife * mix(uDim, 1.0, smoothstep(0.0, 0.4, uFront - y)); }
// the light that runs along a body on each beat, a strong one, then a lighter one
float wave(float y, float speed, float k) { return exp(-pow((fract(uBeat) * speed - y - 0.05) * k, 2.0)) * (mod(floor(uBeat), 2.0) < 0.5 ? 1.0 : 0.5); }
)";

// lighting, for the fragment shaders
inline const char* LIT = R"(
// A wet body in the living light: one glow from above on the left, the other from below on the right, the water's
// own faint light all round, a sheen, a rim.
vec3 body(vec3 base, vec3 N, vec3 V, float wet) {
    float a = max(dot(N, normalize(vec3(-0.45, 0.7, 0.6))) * 0.75 + 0.25, 0.0);
    float b = max(dot(N, normalize(vec3(0.55, -0.6, 0.5))) * 0.75 + 0.25, 0.0);
    float f = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 c = base * (uG1 * a * 0.9 + uG2 * b * 0.55 + uWater * 0.8);
    vec3 H = normalize(normalize(vec3(-0.45, 0.7, 0.6)) + V);
    float s = pow(max(dot(N, H), 0.0), 60.0) + 0.25 * pow(max(dot(N, H), 0.0), 12.0);
    return c + wet * (mix(uG1, uSnow, 0.4) * s * 0.55 + uG1 * f * 0.35);
}
// a height's slope on the screen bends the normal
vec3 bump(vec3 N, vec3 P, float h, float k) {
    vec3 dx = dFdx(P), dy = dFdy(P);
    vec3 r1 = cross(dy, N), r2 = cross(N, dx);
    float det = dot(dx, r1);
    vec3 g = sign(det) * (dFdx(h) * r1 + dFdy(h) * r2);
    return normalize(abs(det) * N - k * g);
}
)";

// a tube along curve uFirst + instance: x round (0 .. 1 of a turn from the curve's normal), y along
inline const char* TUBE_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uFirst;
uniform vec2 uFlat;      // the section's size along the normal, across it
out vec3 vP, vN;
out vec2 vUv;
flat out int vI;
out float vR;
flat out float vE;       // the curve's own value
void main() {
    int c = uFirst + gl_InstanceID;
    vec4 q = curveAt(aUv.y, c);
    vec3 t = tangentAt(aUv.y, c), n = normalize(normAt(aUv.y, c).xyz);
    vec3 b = cross(t, n);
    float a = aUv.x * 2.0 * PI;
    vP = q.xyz + (n * cos(a) * uFlat.x + b * sin(a) * uFlat.y) * q.w;
    vN = normalize(n * cos(a) / uFlat.x + b * sin(a) / uFlat.y);
    vUv = aUv; vI = gl_InstanceID; vR = q.w; vE = normAt(0.5, c).w;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";

// ---------------------------------------------------------------- the octopus (LIT ARMS)

// the web between two arms: x from one arm to the next, y from the mouth out
inline const char* WEB_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uFirst;
out vec3 vP, vN;
out vec2 vUv;
flat out int vI;
vec3 at(vec2 p, int k) {
    float hang = sin(PI * p.x);
    float t = p.y * 0.74 * (1.0 - 0.3 * hang);              // (its edge hangs between the arms)
    int i = uFirst + k, j = uFirst + (k + 1) % 8;
    vec4 a = curveAt(t, i), b = curveAt(t, j);
    vec3 na = normAt(t, i).xyz, nb = normAt(t, j).xyz;
    vec3 q = mix(a.xyz - na * a.w * 0.2, b.xyz - nb * b.w * 0.2, p.x);
    q.xy *= 1.0 + 0.13 * hang * p.y;
    // it billows behind the arms, a ripple running out through it
    q -= normalize(mix(na, nb, p.x)) * hang * (3.2 * p.y + 0.7 * p.y * sin(p.y * 11.0 - uT * 2.4 + float(k) * 1.7));
    return q;
}
void main() {
    int k = gl_InstanceID;
    vP = at(aUv, k);
    vec3 dx = at(aUv + vec2(0.02, 0.0), k) - at(aUv - vec2(0.02, 0.0), k), dy = at(aUv + vec2(0.0, 0.02), k) - at(aUv - vec2(0.0, 0.02), k);
    vN = normalize(cross(dx, dy));
    vUv = aUv; vI = k;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* WEB_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    if (dot(N, V) < 0.0) N = -N;
    float x = vUv.x, y = vUv.y, side = min(x, 1.0 - x);
    vec2 q = vec2((x + float(vI)) * 9.0, y * 10.0);
    // muscle fibers fanning out, and hoops across them
    float w = fbm(q * vec2(0.6, 0.5) + 3.0);
    float fib = pow(abs(sin((x * 26.0 + w * 3.0) * PI)), 0.6);
    float hoop = pow(0.5 + 0.5 * sin((y * 46.0 + w * 5.0) * 2.0), 2.0);
    // vessels, branching toward the edge
    vec2 c1 = cells(q * vec2(0.7, 0.55) + w * 1.3), c2 = cells(q * 1.7 + w);
    float ves = smoothstep(0.09, 0.0, c1.y - c1.x) * 0.8 + smoothstep(0.07, 0.0, c2.y - c2.x) * 0.35;
    N = bump(N, vP, fib * 0.05 + hoop * 0.04 - ves * 0.05, 1.0);
    // color cells in the skin, opening as the light goes by
    float run = wave(y, 1.5, 5.0);
    vec2 sp = cells(q * 4.2);
    float spots = smoothstep(0.2 + 0.24 * run, 0.05 + 0.2 * run, sp.x);
    float fres = pow(1.0 - abs(dot(N, V)), 2.5);
    vec3 skin = mix(vec3(0.34, 0.2, 0.3), vec3(0.5, 0.34, 0.42), w);
    vec3 col = body(skin * (0.42 + 0.3 * fib) * (1.0 - 0.45 * spots), N, V, 0.35);
    float thin = smoothstep(0.02, 0.4, side);
    float glow = wave(y, 1.5, 3.0);
    col += mix(uG2, uG1, 0.25 + 0.5 * w) * (0.03 + (0.10 + 0.20 * glow) * thin * y) * (0.35 + fib * 0.9);  // light through the thin skin
    col += uG2 * ves * (0.16 + 0.9 * run) + uG1 * spots * (0.05 + 0.6 * run);
    col += mix(uG1, uSnow, 0.3) * smoothstep(0.955, 0.985, y) * (0.5 + 0.8 * run); // the rim of the web
    col += uG1 * fres * 0.22;
    col *= mix(0.25, 0.95, smoothstep(0.1, 0.9, y)) * (0.55 + 0.45 * thin);
    float a = mix(0.95, 0.62, thin * y) * smoothstep(1.0, 0.994, y);
    a *= uEnv;
    col *= 0.72 * lightAt(0.74 * vUv.y) * exp(-murk(vP) * 2.2);
    frag = vec4(col * a, a);
}
)";
inline const char* ARM_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
in float vR;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    float a = (vUv.x - 0.5) * 2.0;                 // -1 .. 1, 0 at the back
    float under = smoothstep(0.62, 0.8, abs(a));   // the side of the suckers: paler
    vec2 q = vec2(vUv.x * 14.0, vUv.y * 60.0);
    float w = fbm(q * 0.5 + float(vI) * 7.0);
    vec2 c = cells(q * vec2(0.9, 1.0) + w);
    float wart = smoothstep(0.35, 0.0, c.x);
    float ring = 0.5 + 0.5 * sin(vUv.y * 330.0 + w * 5.0);
    N = bump(N, vP, (wart * 0.07 * (1.0 - under) + ring * 0.025) * min(vR, 1.0), 1.0);
    float run = wave(vUv.y, 1.5, 5.0);
    float spots = smoothstep(0.26 + 0.2 * run, 0.1 + 0.2 * run, cells(q * 2.1).x) * (1.0 - under);
    vec3 skin = mix(vec3(0.36, 0.15, 0.26), vec3(0.8, 0.52, 0.64), under) * (0.45 + 0.8 * w);
    vec3 col = body(skin * (1.0 - 0.4 * spots) * 1.15, N, V, 0.9);
    col += uG2 * spots * run * 0.5 + uG1 * under * (0.03 + 0.3 * run);
    col *= lightAt(vUv.y) * exp(-murk(vP) * 2.2);
    frag = vec4(col * uEnv, uEnv);
}
)";
// the suckers, one after the other along each arm: x round, y from the rim's outside to the bottom of the cup
inline const char* SUCKER_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uPer, uFirst;
out vec3 vP, vN;
out vec2 vUv;
flat out float vS;
void main() {
    int arm = uFirst + gl_InstanceID / uPer, i = gl_InstanceID % uPer;
    float s = float(i) + 0.8;
    float t = 0.985 * (1.0 - pow(1.0 - s / (float(uPer) + 1.0), 1.25));
    vec4 q = curveAt(t, arm);
    vec3 n = normalize(normAt(t, arm).xyz), tg = tangentAt(t, arm), b = cross(tg, n);
    float R = q.w * 0.60;
    // the profile: up the outside, over the rim, down into the cup
    float y = aUv.y;
    float r = y < 0.35 ? mix(0.62, 1.0, sqrt(y / 0.35)) : mix(1.0, 0.0, pow((y - 0.35) / 0.65, 0.8));
    float h = y < 0.35 ? mix(0.0, 0.5, y / 0.35) : 0.5 + 0.12 * sin(min((y - 0.35) / 0.2, 1.0) * PI) - 0.42 * smoothstep(0.42, 0.8, y);
    float a = aUv.x * 2.0 * PI;
    vec3 rad = tg * cos(a) + b * sin(a);
    vP = q.xyz + n * (q.w * 0.84 + h * R) + rad * r * R;
    float slope = y < 0.3 ? 0.1 : y < 0.42 ? 0.9 : 0.55;
    vN = normalize(mix(rad * (y < 0.36 ? 1.0 : -1.0), n, slope));
    vUv = aUv; vS = t;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* SUCKER_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in float vS;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    float y = vUv.y;
    float ridge = 0.5 + 0.5 * cos(vUv.x * 2.0 * PI * 18.0);
    float run = wave(vS, 1.5, 4.0);
    vec3 col = body(vec3(0.95, 0.72, 0.8) * (0.75 + 0.25 * ridge), N, V, 0.7);
    // the light sits in the cup, round its bottom
    float cup = smoothstep(0.5, 0.72, y), core = smoothstep(0.78, 0.95, y);
    col *= 1.0 - 0.7 * cup;
    float on = 0.9 + 1.5 * run + 0.25 * sin(uT * 1.7 + vS * 90.0);
    col += uG1 * cup * (0.5 + 0.5 * ridge) * 1.1 * on + mix(uG1, uSnow, 0.4) * core * 2.4 * on;
    col += uG1 * smoothstep(0.3, 0.4, y) * smoothstep(0.52, 0.42, y) * (0.15 + 0.5 * run);
    col *= lightAt(vS) * exp(-murk(vP) * 2.0);
    frag = vec4(col * uEnv, uEnv);
}
)";
// the cirri: soft fingers in pairs between the suckers
inline const char* CIRRUS_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uPer, uFirst;
out vec3 vP;
out vec2 vUv;
flat out float vS;
void main() {
    int side = gl_InstanceID % 2, j = gl_InstanceID / 2, arm = uFirst + j / uPer, i = j % uPer;
    float s = float(i) + 1.3;
    float t = 0.985 * (1.0 - pow(1.0 - s / (float(uPer) + 1.0), 1.25));
    vec4 q = curveAt(t, arm);
    vec3 n = normalize(normAt(t, arm).xyz), tg = tangentAt(t, arm), b = cross(tg, n) * (side == 0 ? 1.0 : -1.0);
    float l = aUv.y, len = q.w * 1.7 + 0.5;
    float wav = sin(uT * 2.1 + s * 0.7 + l * 2.5 + float(arm)) * 0.35;
    vec3 d = normalize(b + n * 0.35);
    vec3 p = q.xyz + n * q.w * 0.55 + b * q.w * 0.7 + (d * l + n * 0.5 * l * l + tg * wav * l * l) * len;
    vec3 sd = normalize(cross(d, uEye - p));
    p += sd * (aUv.x - 0.5) * q.w * 0.2 * (1.0 - 0.75 * l);
    vP = p; vUv = aUv; vS = t;
    gl_Position = uVP * vec4(p, 1.0);
}
)";
inline const char* CIRRUS_FS = R"(
in vec3 vP;
in vec2 vUv;
flat in float vS;
out vec4 frag;
void main() {
    float x = vUv.x * 2.0 - 1.0;
    float run = wave(vS, 1.5, 5.0);
    vec3 col = (uG1 * 0.25 + uG2 * 0.2 + uWater * 0.3) * (0.5 + 0.5 * sqrt(max(1.0 - x * x, 0.0)));
    col += mix(uG1, uSnow, 0.4) * smoothstep(0.8, 1.0, vUv.y) * (0.6 + 2.0 * run);
    col *= lightAt(vS) * exp(-murk(vP) * 2.2);
    frag = vec4(col * uEnv, uEnv);
}
)";

// ---------------------------------------------------------------- the medusa (UNDER THE BELL, and small ones passing)

// The bell: x round it, y from its top to its margin; its margin on the CPU too (marginAt in creatures.cpp).
inline const char* BELL_GLSL = R"(
uniform vec4 uBell;      // its height, its radius, its lean (about z, about x)
uniform vec4 uAt;        // where it is, its size
// a pulse of the bell: 0 open .. 1 shut, a strong one then a lighter one
float shut(float b) {
    float f = fract(b);
    return smoothstep(0.0, 0.2, f) * (1.0 - smoothstep(0.24, 1.0, f)) * (mod(floor(b), 2.0) < 0.5 ? 1.0 : 0.6);
}
vec3 bellAt(float phi, float m, float inner) {
    float c = shut(max(uBeat - 0.16 * m, 0.0));
    float lap = pow(abs(sin(phi * 8.0)), 0.7);
    float a = m * (1.5 + 0.35 * c * m * m) + 0.05 * lap * smoothstep(0.82, 1.0, m);
    float r = uBell.y * sin(a) * (1.0 - 0.17 * c * m * m) * (1.0 + 0.03 * lap * smoothstep(0.8, 1.0, m));
    float y = uBell.x * cos(a) * (1.0 + 0.12 * c) - 0.7 * lap * smoothstep(0.84, 1.0, m);
    r *= 1.0 - inner * 0.05 * (1.0 - m * m); y -= inner * 1.4 * (1.0 - m * m * m);
    r += 0.35 * sin(phi * 3.0 + uT * 0.7) * m * m;
    vec3 p = vec3(r * sin(phi), y, r * cos(phi));
    float cz = cos(uBell.z), sz = sin(uBell.z), cx = cos(uBell.w), sx = sin(uBell.w);
    p = vec3(p.x * cz - p.y * sz, p.x * sz + p.y * cz, p.z);
    p = vec3(p.x, p.y * cx - p.z * sx, p.y * sx + p.z * cx);
    return p * uAt.w + uAt.xyz;
}
)";
inline const char* BELL_VS = R"(
layout(location = 0) in vec2 aUv;
uniform float uInner;
out vec3 vP, vN;
out vec2 vUv;
void main() {
    float phi = aUv.x * 2.0 * PI, m = 0.02 + 0.98 * aUv.y;
    vP = bellAt(phi, m, uInner);
    vec3 dx = bellAt(phi + 0.01, m, uInner) - bellAt(phi - 0.01, m, uInner), dy = bellAt(phi, m + 0.006, uInner) - bellAt(phi, m - 0.006, uInner);
    vN = normalize(cross(dy, dx) + vec3(0.0, 1e-5, 0.0));
    vUv = vec2(phi, m);
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* BELL_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
uniform float uInner, uFine;   // uFine: its fine grain, less of it far off
out vec4 frag;
// the way the light goes round the margin, from behind the board to us
float rimWay(float phi) { return 0.75 * abs(atan(sin(phi - PI), cos(phi - PI))) / PI; }
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    if (dot(N, V) < 0.0) N = -N;
    float phi = vUv.x, m = vUv.y;
    float w = fbm(vec2(phi * 5.0, m * 9.0) + 3.0);
    float s16 = phi * 16.0 / (2.0 * PI), f16 = abs(fract(s16) - 0.5);       // 0 in the middle of a sector
    // the light goes out from the top to the margin on each beat
    float run = wave(m, 1.7, 4.0);
    float fres = pow(1.0 - abs(dot(N, V)), 2.0);
    vec3 col;
    float a;
    if (uInner > 0.5) {
        // underneath: the rings of swimming muscle, the canals branching to the margin, the frilled gonads
        float ring = 0.5 + 0.5 * uFine * sin(m * 170.0 + 2.0 * w);
        float rows = smoothstep(0.42, 0.36, f16);
        vec2 c = cells(vec2(phi * 13.0 + (w - 0.5) * 1.5, m * 8.0));
        float net = smoothstep(0.11, 0.0, c.y - c.x) * smoothstep(0.35, 0.6, m);
        float canal = smoothstep(0.05, 0.0, abs(f16 - 0.47));
        N = bump(N, vP, ring * 0.10 * smoothstep(0.3, 0.6, m) + net * 0.12, 1.0);
        col = body(mix(vec3(0.42, 0.34, 0.44), vec3(0.62, 0.5, 0.56), w) * (0.5 + 0.35 * ring * rows), N, V, 0.5);
        col *= 0.55 + 0.75 * m;
        col += uG2 * canal * (0.18 + 0.7 * run) + uG2 * net * (0.10 + 0.55 * run);
        // four gonads, each a folded band bent like a horseshoe
        float s4 = (fract(phi * 4.0 / (2.0 * PI)) - 0.5) * 2.0;
        float fold = 0.035 * sin(phi * 90.0 + 4.0 * w) ;
        float shoe = abs(length(vec2(s4 * 0.75, (m - 0.36) * 3.6)) - 0.52 + fold);
        float gon = smoothstep(0.17, 0.05, shoe) * smoothstep(-0.12, 0.05, m - 0.3 + 0.1 * abs(s4));
        col += mix(uG2, uG1, 0.3) * gon * (0.6 + 0.4 * sin(phi * 90.0)) * (0.55 + 1.2 * run);
        a = 0.86;
        a = mix(a, 0.7, smoothstep(0.7, 1.0, m));
    } else {
        // the clear jelly outside: its skin's grain of stinging cells, sixteen darker chevrons, a bright edge
        float v = f16 - 0.33 * smoothstep(0.35, 0.95, m);
        float chev = smoothstep(0.05, 0.0, abs(v)) * smoothstep(0.3, 0.45, m) + smoothstep(0.11, 0.03, f16) * smoothstep(0.42, 0.3, m);
        vec2 c = cells(vec2(phi * 40.0, m * 60.0));
        float wart = smoothstep(0.3, 0.05, c.x) * uFine;
        N = bump(N, vP, wart * 0.05, 1.0);
        col = uG1 * (0.05 + 0.75 * fres) + body(vec3(0.16), N, V, 1.0) * 0.5;
        col += uG2 * chev * (0.22 + 0.8 * run) + uG1 * wart * (0.03 + 0.25 * run);
        a = 0.10 + 0.5 * fres + 0.35 * chev;
    }
    // the margin: a bright cord, its sense organs alight in the clefts
    float edge = smoothstep(0.965, 0.99, m);
    col += mix(uG1, uSnow, 0.35) * edge * (0.45 + 1.3 * run);
    float cleft = smoothstep(0.10, 0.02, abs(fract(phi * 8.0 / PI + 0.5) - 0.5)) * smoothstep(0.93, 0.96, m);
    col += mix(uG1, uSnow, 0.6) * cleft * (0.8 + 2.0 * run);
    a = max(a, edge * 0.8) * uEnv;
    col *= lightAt(rimWay(phi) + 0.35 * (1.0 - m)) * exp(-murk(vP) * 1.3);
    frag = vec4(col * a, a);
}
)";
// her tentacles: beaded cords
inline const char* TENTACLE_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
in float vR;
flat in float vE;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    float y = vUv.y;
    // rings of stinging cells, close and fine, a brighter knot now and then
    float ring = 0.5 + 0.5 * cos(y * 260.0 * 2.0 * PI), knot = pow(0.5 + 0.5 * cos(y * 26.0 * 2.0 * PI + float(vI)), 14.0);
    float run = exp(-pow((mod(uBeat, 2.0) * 0.75 - 0.35 - y) * 5.0, 2.0)) + 0.6 * exp(-pow((mod(uBeat + 1.0, 2.0) * 0.75 - 0.35 - y) * 5.0, 2.0));
    float mid = max(dot(N, V), 0.0);
    vec3 c = mix(uG1, uG2, step(0.5, hash11(float(vI) + 2.0)));
    vec3 col = body(mix(vec3(0.3, 0.24, 0.34), vec3(0.6, 0.5, 0.6), ring), N, V, 0.7) * 0.8;
    col += c * mid * mid * (0.10 + 0.55 * run) * (0.6 + 0.4 * ring) + mix(c, uSnow, 0.4) * knot * mid * (0.25 + 1.6 * run);
    col *= lightAt(vE + 0.5 * vUv.y) * exp(-murk(vP) * 1.7);
    float a = smoothstep(1.0, 0.8, y) * uEnv;
    frag = vec4(col * a, a);
}
)";
// her mouth's arms: ribbons ruffled along both edges
inline const char* FRILL_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uFirst;
out vec3 vP, vN;
out vec2 vUv;
flat out int vI;
vec3 at(vec2 p, int c) {
    float x = p.x * 2.0 - 1.0, y = p.y;
    vec4 q = curveAt(y, c);
    vec3 t = tangentAt(y, c), n = normalize(normAt(y, c).xyz), b = cross(t, n);
    float s = float(c) * 2.1, e = x * x;
    float ruf = sin(y * 74.0 + s + x * 1.4 - uT * 1.6) + 0.5 * sin(y * 131.0 + s * 2.0 + x * 3.0);
    float wide = q.w * (1.0 + 0.22 * sin(y * 40.0 + s));
    return q.xyz + b * x * wide + n * (ruf * e * wide * 0.42 + (1.0 - e) * wide * 0.35) + t * e * sin(y * 74.0 + 1.5 + s) * wide * 0.22;
}
void main() {
    int c = uFirst + gl_InstanceID;
    vP = at(aUv, c);
    vec3 dx = at(aUv + vec2(0.02, 0.0), c) - at(aUv - vec2(0.02, 0.0), c), dy = at(aUv + vec2(0.0, 0.0012), c) - at(aUv - vec2(0.0, 0.0012), c);
    vN = normalize(cross(dx, dy) + vec3(0.0, 0.0, 1e-6));
    vUv = aUv; vI = gl_InstanceID;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* FRILL_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    if (dot(N, V) < 0.0) N = -N;
    float x = abs(vUv.x * 2.0 - 1.0), y = vUv.y;
    float run = exp(-pow((mod(uBeat, 2.0) * 0.75 - 0.3 - y) * 4.5, 2.0));
    float w = fbm(vec2(vUv.x * 9.0, y * 70.0));
    float vein = pow(0.5 + 0.5 * sin((y * 210.0 + x * 9.0 * (vUv.x < 0.5 ? 1.0 : -1.0)) + w * 5.0), 8.0) * smoothstep(0.05, 0.4, x);
    float fres = pow(1.0 - abs(dot(N, V)), 1.6);
    vec3 col = body(vec3(0.75, 0.6, 0.72) * (0.55 + 0.5 * w), N, V, 0.5) * 0.8;
    col += uG1 * fres * 0.35 + uG2 * vein * (0.12 + 0.5 * run);
    col += mix(uG1, uSnow, 0.35) * smoothstep(0.86, 0.99, x) * (0.3 + 1.3 * run);
    col += uG2 * smoothstep(0.3, 0.0, x) * (0.12 + 0.4 * run);
    float a = mix(0.92, 0.72, x) * smoothstep(1.0, 0.85, y) * uEnv;
    col *= lightAt(0.35 + 0.5 * vUv.y) * exp(-murk(vP) * 1.6);
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- the oarfish

// along the body smoothly (the nodes are far apart on it)
inline const char* SPLINE_GLSL = R"(
vec4 spline(float t, int row) {
    float x = clamp(t, 0.0, 1.0) * 127.0;
    int i = int(x);
    float f = x - float(i);
    vec4 a = node(i - 1, row), b = node(i, row), c = node(i + 1, row), d = node(i + 2, row);
    return b + 0.5 * f * (c - a + f * (2.0 * a - 5.0 * b + 4.0 * c - d + f * (3.0 * (b - c) + d - a)));
}
// the body at t: its middle (w: half its height), its tangent, its back's way, its flank's way
void frame(float t, int c, out vec4 q, out vec3 tg, out vec3 up, out vec3 side) {
    q = spline(t, c * 2);
    tg = normalize(spline(t - 0.004, c * 2).xyz - spline(t + 0.004, c * 2).xyz + vec3(1e-5, 0.0, 0.0)); // toward the head
    up = spline(t, c * 2 + 1).xyz;
    up = normalize(up - tg * dot(up, tg));
    side = cross(tg, up);
}
)";
inline const char* OAR_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uFirst;
uniform float uLen;
out vec3 vP, vN;
out vec2 vUv, vB;        // vB: along in units from the snout, up the flank -1 .. 1
flat out int vI;
void main() {
    int c = uFirst + gl_InstanceID;
    float t = pow(aUv.y, 1.25);
    vec4 q; vec3 tg, up, side;
    frame(t, c, q, tg, up, side);
    float a = aUv.x * 2.0 * PI, L = t * uLen;
    // its section: a blade, fuller at the head; the forehead steep, the jaw set lower
    float thick = mix(0.30, 0.17, smoothstep(0.0, 6.0, L));
    float cs = cos(a), sn = sin(a);
    float low = cs < 0.0 ? mix(0.8, 1.0, smoothstep(0.0, 3.0, L)) : 1.0;
    vP = q.xyz + (up * cs * low + side * sn * thick * sqrt(abs(sn) * 0.4 + 0.6)) * q.w;
    vN = normalize(up * cs * thick + side * sn + tg * 0.4 * (1.0 - smoothstep(0.0, 1.5, L)));
    vUv = vec2(aUv.x, t); vB = vec2(L, cs); vI = gl_InstanceID;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* OAR_FS = R"(
in vec3 vP, vN;
in vec2 vUv, vB;
flat in int vI;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    float L = vB.x, h = vB.y;
    float t = vUv.y;
    // silver skin: long low ridges, small tubercles, oblique dark bars and dashes
    float w = fbm(vec2(L * 0.5, h * 3.0) + float(vI) * 9.0);
    float ridge = 0.5 + 0.5 * cos(h * 17.0);
    vec2 c = cells(vec2(L * 5.0, h * 7.0));
    float tub = smoothstep(0.34, 0.08, c.x);
    float bars = smoothstep(0.5, 0.86, sin(L * 1.1 + h * 1.1 + 2.5 * w) * 0.5 + 0.5) * smoothstep(-0.95, -0.2, h) * smoothstep(2.5, 5.0, L);
    float dash = smoothstep(0.2, 0.1, abs(c.x - 0.1)) * step(0.72, hash12(floor(vec2(L * 1.2, h * 4.0)) + 3.0)) * smoothstep(3.0, 6.0, L);
    N = bump(N, vP, ridge * 0.10 + tub * 0.05 + w * 0.12, 1.0);
    float nv = max(dot(N, V), 0.0);
    // it mirrors the sea's lights, its sheen turning from one to the other
    vec3 R = reflect(-V, N);
    float env = 0.5 + 0.5 * sin(R.y * 5.0 + R.x * 3.5 + w * 3.0);
    vec3 sheen = mix(uG1, uG2, smoothstep(0.35, 0.85, env + 0.25 * sin(L * 0.35)));
    vec3 col = body(vec3(0.58, 0.62, 0.66) * (0.6 + 0.5 * w), N, V, 1.1);
    col += sheen * (0.12 + 0.42 * pow(env, 3.0)) * (0.35 + 0.65 * nv);
    col += mix(uSnow, uG1, 0.5) * tub * 0.05;
    col *= mix(1.3, 0.5, smoothstep(-0.3, 1.0, h)) * (0.4 + 0.6 * nv);   // a dark back, a silver belly
    col *= 1.0 - 0.72 * max(bars, dash * 0.8);
    // the light runs from its head to its tail on each beat; a row of lamps along the flank
    float run = exp(-pow((fract(uBeat) * 1.35 - t - 0.04) * 7.0, 2.0)), bar = exp(-pow((fract(uBeat * 0.25) * 4.0 * 0.6 - t) * 4.0, 2.0));
    float lx = fract(L * 0.9) - 0.5;
    float lamp = exp(-(lx * lx * 40.0 + (h + 0.12) * (h + 0.12) * 260.0)) * smoothstep(3.2, 4.2, L);
    float lamp2 = exp(-(pow(fract(L * 1.8) - 0.5, 2.0) * 18.0 + (h + 0.72) * (h + 0.72) * 420.0)) * smoothstep(3.2, 4.2, L);
    col += mix(uG1, uSnow, 0.45) * lamp * (0.7 + 3.5 * run + 1.5 * bar) + uG2 * lamp2 * (0.5 + 2.0 * run);
    col += uG1 * run * 0.16;
    // the head: the gill cover's edge, the mouth, the great eye
    float head = 1.0 - smoothstep(3.0, 3.3, L + 0.5 * h * h);
    col = mix(col, col * 0.8 + sheen * 0.10, head);
    float gill = exp(-pow((L + 0.55 * h * h - 3.1) * 9.0, 2.0));
    col *= 1.0 - 0.75 * gill;
    col += uG1 * 0.18 * exp(-pow((L + 0.55 * h * h - 2.95) * 10.0, 2.0)) * nv;
    float mouth = exp(-pow((h + 0.30 + 0.45 * (L - 0.2)) * 12.0, 2.0)) * (1.0 - smoothstep(0.75, 0.95, L));
    col *= 1.0 - 0.85 * mouth;
    vec2 e = vec2(L - 1.35, (h - 0.22) * 1.25);
    float d = length(e);
    float px = fwidth(d) + 1e-4;
    vec3 iris = mix(uSnow, uG1, 0.5) * (0.35 + 0.5 * pow(0.5 + 0.5 * sin(atan(e.y, e.x) * 24.0 + 9.0 * d), 2.0)) * smoothstep(0.17, 0.4, d);
    iris = mix(vec3(0.004), iris + uG1 * 0.06, smoothstep(0.19 - px, 0.19 + px, d));
    iris += uSnow * exp(-dot(e - vec2(-0.09, 0.1), e - vec2(-0.09, 0.1)) * 300.0) * 1.3;
    col = mix(col, iris, 1.0 - smoothstep(0.43 - px, 0.43 + px, d));
    col *= 1.0 - 0.6 * exp(-pow((d - 0.46) * 14.0, 2.0));
    col *= lightAt(0.0) * exp(-murk(vP) * 2.4);
    frag = vec4(col * uEnv, uEnv);
}
)";
// the fin all along its back, rippling (it swims with it)
inline const char* DORSAL_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uFirst;
uniform float uLen, uUp;
out vec3 vP, vN;
out vec2 vUv, vB;
flat out int vI;
vec3 at(vec2 p, int c) {
    float t = 0.022 + 0.972 * p.y, L = t * uLen;
    vec4 q; vec3 tg, up, side;
    frame(t, c, q, tg, up, side);
    float high = (0.75 + 0.55 * uUp) * (0.55 + 0.45 * q.w) * smoothstep(0.0, 0.02, p.y) * smoothstep(1.0, 0.93, p.y);
    float y = p.x;
    float wav = sin(L * 1.25 + uT * 7.5) * 0.42 + sin(L * 0.47 + uT * 3.1) * 0.25;
    return q.xyz + up * (q.w * 0.93 + high * y) + side * wav * y * high - tg * y * y * high * 0.55;
}
void main() {
    int c = uFirst + gl_InstanceID;
    vP = at(aUv, c);
    vec3 dx = at(aUv + vec2(0.05, 0.0), c) - at(aUv, c), dy = at(aUv + vec2(0.0, 0.001), c) - at(aUv - vec2(0.0, 0.001), c);
    vN = normalize(cross(dx, dy) + vec3(0.0, 0.0, 1e-6));
    vUv = aUv; vB = vec2((0.022 + 0.972 * aUv.y) * uLen, aUv.x); vI = gl_InstanceID;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* DORSAL_FS = R"(
in vec3 vP, vN;
in vec2 vUv, vB;
flat in int vI;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    if (dot(N, V) < 0.0) N = -N;
    float L = vB.x, y = vB.y, t = vUv.y;
    float f = abs(fract(L * 3.2) - 0.5), w = fwidth(L * 3.2);
    float ray = 1.0 - smoothstep(0.07 * (1.2 - 0.7 * y), 0.07 * (1.2 - 0.7 * y) + max(w, 0.05), f);
    float run = exp(-pow((fract(uBeat) * 1.35 - t - 0.04) * 7.0, 2.0));
    float notch = 0.06 * cos((fract(L * 3.2) - 0.5) * 2.0 * PI);
    float fres = pow(1.0 - abs(dot(N, V)), 2.0);
    vec3 col = uG2 * (0.10 + 0.22 * y + 0.30 * fres) + body(vec3(0.2), N, V, 0.8) * 0.5;
    col += mix(uG2, uSnow, 0.15) * ray * (0.30 + 0.35 * y) + uG2 * run * (0.35 + 0.5 * ray);
    col += mix(uG2, uSnow, 0.4) * smoothstep(0.85, 0.96, y + notch) * (0.25 + 1.0 * run);
    float a = (0.42 + 0.5 * ray) * (1.0 - smoothstep(0.94, 0.97, y + notch)) * uEnv;
    col *= lightAt(0.0) * exp(-murk(vP) * 2.4);
    frag = vec4(col * a, a);
}
)";
// the crest's long rays and the two oars, each ending in a leaf of skin
inline const char* PLUME_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
in float vR;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    float y = vUv.y, leaf = smoothstep(0.78, 0.86, y);
    vec3 col = body(vec3(0.5, 0.3, 0.35), N, V, 0.8) + uG2 * (0.30 + 0.25 * max(dot(N, V), 0.0));
    float vein = pow(0.5 + 0.5 * sin(y * 420.0 + abs(vUv.x - 0.5) * 30.0), 3.0);
    col += mix(uG2, uSnow, 0.4) * leaf * (0.25 + 0.4 * vein + 1.4 * uPulse);
    col *= lightAt(0.0) * exp(-murk(vP) * 2.2);
    frag = vec4(col * uEnv, uEnv);
}
)";

// ---------------------------------------------------------------- the glass squid

// A squid's body lies along its curve, from the tip of its tail (0) to the root of its arms (1); the curve's w: its
// length, its own value: how far its mantle is shut (0 .. 1).
inline const char* SQUID_GLSL = R"(
uniform int uStep, uFirst;   // curves per squid; the first one's
float mantle(float t, float c) {
    float r = 0.15 * pow(clamp(t / 0.42, 0.0, 1.0), 0.70) * (1.0 - 0.20 * smoothstep(0.42, 0.68, t));
    r *= 1.0 - 0.30 * c * smoothstep(0.0, 0.3, t);
    return r;
}
void axes(float t, int c, out vec4 q, out vec3 tg, out vec3 n, out vec3 b, out float shutK) {
    q = curveAt(t, c); tg = tangentAt(t, c);
    vec4 m = normAt(t, c);
    n = normalize(m.xyz); b = cross(tg, n); shutK = m.w;
}
)";
// uPart 0: the mantle, open at its end; 1: the head; 2: what is inside
inline const char* SQUID_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uPart;
out vec3 vP, vN;
out vec2 vUv;
flat out int vI;
flat out float vL;
void main() {
    int c = uFirst + gl_InstanceID * uStep;
    vec4 q; vec3 tg, n, b; float k;
    float y = aUv.y, t, r, dr = 0.0;
    float a = aUv.x * 2.0 * PI;
    float off = 0.0;
    float kk = normAt(0.5, c).w;
    if (uPart == 0) {
        t = 0.70 * y;
        r = mantle(t, kk) + 0.010 * smoothstep(0.655, 0.70, t);
        dr = (mantle(t + 0.01, kk) - mantle(max(t - 0.01, 0.0), kk)) / 0.02;
        r *= 1.0 + 0.05 * smoothstep(0.62, 0.7, t) * (cos(a * 2.0) + 0.6 * cos(a));   // the collar's lobes
    } else if (uPart == 1) {
        t = 0.60 + 0.42 * y;
        r = 0.052 + 0.034 * exp(-pow((t - 0.83) / 0.075, 2.0)) - 0.012 * smoothstep(0.93, 1.02, t);
        dr = -0.4 * (t - 0.83);
    } else {
        // the long liver, a spindle; the stomach under it; the ink sac
        t = 0.10 + 0.56 * y;
        float liver = 0.034 * smoothstep(0.38, 0.48, t) * smoothstep(0.66, 0.56, t);
        float gut = 0.045 * exp(-pow((t - 0.30) / 0.05, 2.0)) + 0.026 * exp(-pow((t - 0.20) / 0.04, 2.0));
        r = max(max(liver, gut), 0.0035) * (1.0 - 0.15 * kk);
        off = -0.02;
    }
    axes(t, c, q, tg, n, b, k);
    float L = q.w;
    vec3 rad = n * cos(a) + b * sin(a);
    vP = q.xyz + (rad * r + n * off) * L;
    vN = normalize(rad - tg * dr);
    vUv = vec2(aUv.x, t); vI = gl_InstanceID; vL = L;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* SQUID_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
flat in float vL;
uniform int uPart;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    if (dot(N, V) < 0.0) N = -N;
    float t = vUv.y, id = float(vI);
    float w = fbm(vec2(vUv.x * 12.0, t * 16.0) + id * 5.0);
    float f = 1.0 - abs(dot(N, V));
    // the color cells open all at once from the head up on each beat, and draw shut again
    float open = exp(-pow(max(fract(uBeat) * 1.9 - (1.0 - t) * 0.5, 0.0) * 1.5, 2.0)) * smoothstep(-0.08, 0.02, fract(uBeat) * 1.9 - (1.0 - t) * 0.5);
    open *= 0.75;
    vec2 g = vec2(vUv.x * 26.0, t * 34.0);
    vec2 c1 = cells(g), c2 = cells(g * 2.3 + 4.0);
    float px = fwidth(g.y) * 0.8;
    float s1 = smoothstep(0.13 + 0.33 * open + px, 0.10 + 0.27 * open - px, c1.x), s2 = smoothstep(0.12 + 0.2 * open + px, 0.08 + 0.18 * open - px, c2.x) * 0.6;
    vec3 col;
    float a;
    if (uPart == 2) {
        // silver, reflecting everything (what a glass squid cannot make clear it mirrors)
        vec3 R = reflect(-V, N);
        float env = pow(0.5 + 0.5 * sin(R.y * 6.0 + R.x * 4.0 + w * 2.0), 2.0);
        col = body(vec3(0.7, 0.62, 0.55), N, V, 1.0) + mix(uG2, uG1, env) * (0.25 + 0.8 * env);
        float in2 = smoothstep(0.36, 0.40, t);
        col = mix(col * vec3(1.0, 0.7, 0.7) * 0.8, col, in2);
        col *= lightAt(0.0) * exp(-murk(vP) * 2.2);
        frag = vec4(col * uEnv, uEnv);
        return;
    }
    // clear muscle: only its edges, its hoops, and the light caught in it
    float hoop = 0.5 + 0.5 * sin(t * 420.0 + w * 3.0);
    N = bump(N, vP, hoop * 0.015 * vL * 0.1 + s1 * 0.012 * vL * 0.1, 1.0);
    float rim = pow(f, 2.2);
    col = uG1 * (0.07 + 1.25 * rim) + body(vec3(0.24), N, V, 1.0) * 0.9 + uG1 * hoop * 0.05;
    a = 0.14 + 0.5 * rim;
    vec3 ink = mix(uG2, uG1, step(0.72, hash12(floor(g) + id)) * 0.7);
    float spots = max(s1, s2);
    col += ink * spots * (0.5 + 0.95 * open) * (0.35 + 0.65 * dot(N, V));
    a = max(a, spots * (0.45 + 0.35 * open));
    float lip = uPart == 0 ? smoothstep(0.68, 0.695, t) : 0.0;
    col += mix(uG1, uSnow, 0.3) * lip * 0.7; a = max(a, lip * 0.7);
    // the pen down its back
    if (uPart == 0) { float pen = smoothstep(0.012, 0.004, min(vUv.x, 1.0 - vUv.x)); col += uSnow * pen * 0.22; a = max(a, pen * 0.4); }
    a *= uEnv;
    col *= lightAt(0.0) * exp(-murk(vP) * 1.8);
    frag = vec4(col * a, a);
}
)";
// the two fins, at the tail: broad leaves beating
inline const char* FIN_VS = R"(
layout(location = 0) in vec2 aUv;
out vec3 vP, vN;
out vec2 vUv;
flat out int vI;
vec3 at(vec2 p, int c, float sd) {
    float t = 0.005 + 0.32 * p.y;
    vec4 q; vec3 tg, n, b; float k;
    axes(t, c, q, tg, n, b, k);
    float span = 0.27 * pow(max(sin(PI * pow(clamp(p.y, 0.0, 1.0), 0.72)), 0.0), 0.8);
    float x = p.x, ang = 0.55 * sin(uT * 5.0 - p.y * 3.0 + float(c)) * x * (1.0 - 0.6 * k) + 0.5 * k * x;
    float r = mantle(t, k) * 0.9;
    return q.xyz + (b * sd * (r + span * x * cos(ang)) + n * (0.02 + span * x * sin(ang)) - tg * 0.05 * x * x) * q.w;
}
void main() {
    int c = uFirst + (gl_InstanceID / 2) * uStep;
    float sd = gl_InstanceID % 2 == 0 ? 1.0 : -1.0;
    vP = at(aUv, c, sd);
    vec3 dx = at(aUv + vec2(0.03, 0.0), c, sd) - at(aUv - vec2(0.03, 0.0), c, sd), dy = at(aUv + vec2(0.0, 0.02), c, sd) - at(aUv - vec2(0.0, 0.02), c, sd);
    vN = normalize(cross(dx, dy) + vec3(0.0, 0.0, 1e-6));
    vUv = aUv; vI = gl_InstanceID / 2;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* FIN_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    if (dot(N, V) < 0.0) N = -N;
    float x = vUv.x, y = vUv.y;
    float w = fbm(vec2(x * 4.0, y * 9.0) + float(vI));
    float ray = pow(0.5 + 0.5 * sin(y * 150.0 + w * 2.0), 3.0);
    float edge = smoothstep(0.86, 0.985, x);
    float f = pow(1.0 - abs(dot(N, V)), 2.0);
    vec3 col = uG1 * (0.10 + 0.22 * ray + 0.4 * f + 0.8 * edge) + body(vec3(0.12), N, V, 1.0) * 0.4;
    float sp = smoothstep(0.12 + 0.25 * uPulse, 0.06 + 0.2 * uPulse, cells(vec2(x * 6.0, y * 14.0)).x);
    col += uG2 * sp * (0.2 + 0.5 * uPulse);
    float a = clamp(0.18 + 0.2 * ray + 0.5 * edge + 0.4 * sp, 0.0, 1.0) * uEnv;
    col *= lightAt(0.0) * exp(-murk(vP) * 1.8);
    frag = vec4(col * a, a);
}
)";
// the great eyes
inline const char* EYE_VS = R"(
layout(location = 0) in vec2 aUv;
out vec3 vP, vN;
out vec2 vUv;
flat out int vI;
void main() {
    int c = uFirst + (gl_InstanceID / 2) * uStep;
    float sd = gl_InstanceID % 2 == 0 ? 1.0 : -1.0;
    vec4 q; vec3 tg, n, b; float k;
    axes(0.83, c, q, tg, n, b, k);
    // looking out sideways and a little forward, to us
    vec3 us = uEye - q.xyz;
    us = normalize(us - tg * dot(us, tg));
    vec3 bs = b * sd;
    vec3 look = normalize(bs * 0.75 + us * 0.8 + tg * 0.1), u = normalize(cross(look, tg)), v = cross(u, look);
    float a = aUv.x * 2.0 * PI, e = aUv.y * PI;
    vec3 d = look * cos(e) + (u * cos(a) + v * sin(a)) * sin(e);
    vP = q.xyz + (bs * 0.062 + us * 0.012 + d * 0.044) * q.w;
    vN = d; vUv = aUv; vI = gl_InstanceID / 2;
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* EYE_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    float e = vUv.y * PI, a = vUv.x * 2.0 * PI;
    float px = fwidth(e) + 1e-4;
    vec3 iris = mix(uG1, uG2, 0.5 + 0.5 * sin(e * 60.0)) * (0.35 + 0.6 * pow(0.5 + 0.5 * sin(a * 40.0), 2.0));
    vec3 col = mix(vec3(0.0), iris, smoothstep(0.50 - px, 0.50 + px, e));
    vec3 ball = body(vec3(0.55, 0.5, 0.5), N, V, 1.0) * 0.8 + uG1 * 0.08;
    col = mix(col, ball, smoothstep(0.92 - px, 0.92 + px, e));
    // the lamps under it: a bright crescent
    float lamp = smoothstep(0.05, 0.02, abs(e - 1.10)) * smoothstep(0.1, 0.6, -sin(a));
    col += mix(uG1, uSnow, 0.4) * lamp * (0.8 + 2.4 * uPulse);
    vec3 H = normalize(normalize(vec3(-0.45, 0.7, 0.6)) + V);
    col += uSnow * pow(max(dot(N, H), 0.0), 160.0) * 1.6;
    col *= lightAt(0.0) * exp(-murk(vP) * 1.8);
    frag = vec4(col * uEnv, uEnv);
}
)";
inline const char* SQUIDARM_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in int vI;
in float vR;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    float y = vUv.y, x = vUv.x;
    float in2 = smoothstep(0.17, 0.06, min(x, 1.0 - x));    // the side of the suckers
    float s = sin(y * 230.0) * 0.5 + 0.5;
    float f = pow(1.0 - max(dot(N, V), 0.0), 2.0);
    float run = exp(-pow((fract(uBeat) * 1.6 - y) * 4.0, 2.0));
    float sp = smoothstep(0.16 + 0.2 * run, 0.08 + 0.18 * run, cells(vec2(x * 7.0, y * 34.0) + float(vI)).x) * (1.0 - in2);
    vec3 col = body(mix(vec3(0.34, 0.2, 0.28), vec3(0.8, 0.65, 0.7), in2 * s), N, V, 0.9);
    col += uG1 * (0.12 + 0.6 * f) + uG2 * sp * (0.35 + 1.4 * run) + mix(uG1, uSnow, 0.3) * in2 * s * (0.1 + 0.7 * run);
    col += mix(uG1, uSnow, 0.4) * smoothstep(0.985, 0.998, y) * 1.5;
    float a = 0.94 * uEnv;
    col *= lightAt(0.0) * exp(-murk(vP) * 1.9);
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- the whale, passing far off

// uPart 0: its body; 1: its flukes; 2, 3: its long flippers. Its curve runs from the snout to the tail, w: its length
inline const char* WHALE_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uPart, uFirst;
out vec3 vP, vN;
out vec2 vUv, vB;
float girth(float t) { return 0.092 * pow(smoothstep(0.0, 0.30, t + 0.012), 0.55) * (1.0 - 0.9 * pow(clamp((t - 0.30) / 0.70, 0.0, 1.0), 1.15)); }
vec3 at(vec2 p) {
    float t = uPart == 0 ? p.y : uPart == 1 ? 0.985 : 0.29 + 0.055 * p.y;
    vec4 q = curveAt(t, uFirst);
    vec3 tg = -tangentAt(t, uFirst), up = normalize(normAt(t, uFirst).xyz), side = cross(tg, up);  // tg: toward the head
    if (uPart == 0) {
        float a = p.x * 2.0 * PI, r = girth(t), c = cos(a);
        float throat = 0.24 * smoothstep(0.02, 0.2, t) * smoothstep(0.5, 0.26, t);
        float fin = 0.030 * exp(-pow((t - 0.70) / 0.022, 2.0)) * pow(max(c, 0.0), 40.0);
        return q.xyz + (up * (c * r * (c < 0.0 ? 1.0 + throat : 0.92) + fin) + side * sin(a) * r * 0.95) * q.w;
    }
    if (uPart == 1) {
        float x = p.x * 2.0 - 1.0, e = abs(x);
        float chord = 0.062 * pow(max(1.0 - e, 0.0), 0.75) + 0.004;
        float bend = 0.05 * sin(uT * 0.9 - 3.6) * e;
        return q.xyz + (side * x * 0.135 - tg * (0.075 * e * sqrt(e) + chord * (p.y - 0.25)) + up * (bend + 0.012 * e * e)) * q.w;
    }
    float s = uPart == 2 ? 1.0 : -1.0, l = p.x;
    float wide = 0.030 * (1.0 - 0.75 * l) * (1.0 + 0.10 * sin(l * 40.0) * smoothstep(0.5, 0.0, p.y));
    vec3 d = normalize(side * s * (0.75 - 0.2 * sin(uT * 0.45)) - up * 0.75 - tg * (0.35 + 0.6 * l));
    return q.xyz + (side * s * girth(0.3) * 0.8 - up * girth(0.3) * 0.6 + d * l * 0.23 - tg * (p.y - 0.5) * wide * 1.6) * q.w;
}
void main() {
    vP = at(aUv);
    vec2 e = vec2(0.006, 0.006);
    vec3 dx = at(aUv + vec2(e.x, 0.0)) - at(aUv - vec2(e.x, 0.0)), dy = at(aUv + vec2(0.0, e.y)) - at(aUv - vec2(0.0, e.y));
    vN = normalize(cross(dy, dx) + vec3(0.0, 0.0, 1e-6));
    vUv = aUv; vB = vec2(aUv.y, cos(aUv.x * 2.0 * PI));
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* WHALE_FS = R"(
in vec3 vP, vN;
in vec2 vUv, vB;
uniform int uPart;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    if (dot(N, V) < 0.0) N = -N;
    float t = vB.x, h = vB.y;
    float w = fbm(vec2(vUv.x * 9.0, vUv.y * 22.0));
    vec3 col, glow = vec3(0.0);
    if (uPart == 0) {
        // the pleats of the throat, the pale scars and patches of the skin, the jaw's line, the eye
        float belly = smoothstep(-0.12, -0.35, h) * smoothstep(0.52, 0.40, t) * smoothstep(0.015, 0.05, t);
        float pleat = 0.5 + 0.5 * cos(vUv.x * 2.0 * PI * 26.0);
        N = bump(N, vP, (pleat * belly * 0.16 + w * 0.10), 1.0);
        float pale = smoothstep(0.52, 0.70, fbm(vec2(vUv.x * 5.0, t * 9.0) + 7.0));
        vec3 skin = mix(vec3(0.24, 0.27, 0.32), vec3(0.62, 0.64, 0.66), max(belly * 0.6 * pleat, 0.45 * pale));
        col = body(skin * (0.7 + 0.5 * w), N, V, 0.35);
        float jaw = exp(-pow((h + 0.10 + 1.6 * (t - 0.10)) * 22.0, 2.0)) * smoothstep(0.165, 0.14, t);
        col *= 1.0 - 0.75 * jaw;
        vec2 e = vec2((t - 0.162) * 60.0, (h + 0.20) * 5.5);
        col = mix(col, vec3(0.0), smoothstep(0.30, 0.22, length(e)));
        glow += uSnow * 0.7 * exp(-dot(e - vec2(-0.06, 0.08), e - vec2(-0.06, 0.08)) * 260.0);
        // its lamps: a row along the flank, smaller ones scattered under it, a slow light going from head to tail
        float run = exp(-pow((fract(uBeat * 0.25) * 1.5 - 0.2 - t) * 6.0, 2.0));
        float lx = fract(t * 34.0) - 0.5, on = smoothstep(0.17, 0.21, t) * smoothstep(0.95, 0.88, t);
        float lamp = exp(-(lx * lx * 34.0 + (h - 0.02) * (h - 0.02) * 420.0)) * on;
        vec2 g = vec2(t * 60.0, h * 7.0), id = floor(g), o = hash22(id + 3.0) * 0.6 + 0.2;
        float dots = exp(-dot(fract(g) - o, fract(g) - o) * 90.0) * step(0.70, hash12(id + 9.0)) * smoothstep(0.1, -0.1, h) * smoothstep(-0.9, -0.6, h) * on;
        glow += mix(uG1, uSnow, 0.35) * lamp * (1.1 + 1.6 * run) + uG1 * dots * (0.8 + 1.4 * run);
    } else {
        float x = uPart == 1 ? abs(vUv.x * 2.0 - 1.0) : vUv.x, lead = smoothstep(0.75, 0.98, uPart == 1 ? vUv.y : vUv.y);
        N = bump(N, vP, w * 0.10, 1.0);
        col = body(mix(vec3(0.24, 0.27, 0.32), vec3(0.6), 0.5 * smoothstep(0.55, 0.7, w)) * (0.7 + 0.4 * w), N, V, 0.35);
        col += uG1 * lead * 0.10 * (1.0 - x);
    }
    col = (col * 0.75 + glow) * lightAt(0.0);
    col *= exp(-murk(vP) * 1.9);
    frag = vec4(col * uEnv, uEnv);
}
)";

// ---------------------------------------------------------------- the seabed

inline const char* GROUND_GLSL = R"(
uniform vec4 uShape;       // its level, the slope's side (-1, 1; 0: a trough, both sides up), how high it climbs, its relief
uniform vec4 uCol[8];      // the colonies: x, z, kind (1 plumes, 2 anemones, 3 glass sponges, 4 plumes on a chimney), a hash
float ground(vec2 q) {
    float side = uShape.y == 0.0 ? abs(q.x) : q.x * uShape.y;
    float n = fbm(q * vec2(0.085, 0.07) + uSeed * 7.0);
    float up = smoothstep(7.0, 40.0, side - 0.12 * q.y);
    float h = uShape.x + uShape.z * up + uShape.w * (n - 0.45) * (0.5 + up);
    // ledges on the slope, stones
    float s = h * 0.55 + n * 1.6, f = fract(s);
    h += up * uShape.w * 0.30 * (f * f * (1.0 - smoothstep(0.85, 1.0, f)));
    h += 0.5 * vnoise(q * 0.55 + 4.0) + 0.16 * vnoise(q * 1.9);
    for (int i = 0; i < 8; i++)
        if (uCol[i].z > 3.5) {
            vec2 d = (q - uCol[i].xy) * vec2(1.0, 0.8);
            float r = length(d) * (1.0 + 0.35 * vnoise(q * 1.7 + float(i)));
            h += (3.6 + 2.2 * uCol[i].w) * exp(-r * r * 0.75) + 1.2 * exp(-r * r * 0.12);
        }
    return h;
}
vec3 colonyCol(float k, float h) { return k > 3.5 || k < 1.5 ? mix(uG2, uG1, 0.3 * h) : k < 2.5 ? mix(uG1, uG2, 0.35 * h) : mix(uG1, uSnow, 0.3); }
// each breathes its light at its own slow pace
float breath(float h) { return 0.62 + 0.38 * sin(uT * (0.35 + 0.3 * h) + h * 40.0); }
)";
inline const char* GROUND_VS = R"(
layout(location = 0) in vec2 aUv;
uniform vec2 uWide;       // half the width seen at the board, its height over its width
out vec3 vP, vN;
void main() {
    float z = uEye.z - 26.0 - (uEye.z + 52.0) * pow(aUv.y, 1.6);
    float hw = uWide.x * (uEye.z - z) / uEye.z * 1.1;
    vec2 q = vec2((aUv.x * 2.0 - 1.0) * hw, z);
    vP = vec3(q.x, ground(q), q.y);
    float e = 0.22;
    vN = normalize(vec3(ground(q - vec2(e, 0.0)) - ground(q + vec2(e, 0.0)), 2.0 * e, ground(q - vec2(0.0, e)) - ground(q + vec2(0.0, e))));
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* GROUND_FS = R"(
in vec3 vP, vN;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    vec2 q = vP.xz;
    float far = max(uEye.z - vP.z, 1.0);
    float fine = exp(-max(4.0 - vP.z, 0.0) * 0.05);
    float d1 = fbm(q * 0.9 + vP.y * 0.4), d2 = fbm(q * 2.7 + vP.y * 1.1 + 5.0);
    N = bump(N, vP, d1 * 0.7 * fine + d2 * 0.22 * fine, 1.0);
    vec3 rock = mix(vec3(0.17, 0.16, 0.18), vec3(0.52, 0.50, 0.50), smoothstep(0.3, 0.75, d2 * 0.5 + 0.5 * d1) * smoothstep(0.35, 0.9, N.y));
    vec3 L = vec3(0.0);
    for (int i = 0; i < 8; i++) {
        if (uCol[i].z < 0.5) continue;
        vec3 dl = vec3(uCol[i].x - vP.x, 1.5, uCol[i].y - vP.z);
        if (uCol[i].z > 3.5) dl.y = max(uShape.x + 5.0 - vP.y, 1.2);
        float r2 = dot(dl, dl);
        L += colonyCol(uCol[i].z, uCol[i].w) * breath(uCol[i].w) * (max(dot(N, normalize(dl)), 0.0) + 0.10) * 13.0 / (5.0 + r2);
    }
    vec3 col = rock * L * lightAt(0.0);
    // what the water's own faint light leaves on it
    col += rock * (uG1 * 0.09 + uWater * 1.5) * max(N.y * 0.8 + 0.2, 0.0) * (0.35 + 0.65 * uAmb);
    float m = murk(vP);
    float a = exp(-m * 3.2) * uEnv;
    frag = vec4(col * a, a);
}
)";
// one animal of a colony: x round it, y from its foot to its end
inline const char* LIFE_VS = R"(
layout(location = 0) in vec2 aUv;
uniform int uPer;
out vec3 vP, vN;
out vec2 vUv;
flat out vec4 vK;        // kind, a hash, its light, size
void main() {
    int m = gl_InstanceID % uPer, c = gl_InstanceID / uPer;
    float kind = uCol[c].z, ch = uCol[c].w, h = hash12(vec2(float(m) * 7.7, float(c) * 3.1) + uSeed);
    vK = vec4(kind, h, 0.0, 0.0);
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    vP = vec3(0.0); vN = vec3(0.0, 0.0, 1.0); vUv = aUv;
    int want = kind < 0.5 ? 0 : kind < 1.5 || kind > 3.5 ? uPer : kind < 2.5 ? 3 : 4;
    if (m >= want) return;
    vec2 off = (hash22(vec2(float(m) * 3.3, float(c) * 5.0) + uSeed) - 0.5) * (kind < 1.5 ? vec2(3.4, 3.0) : kind > 3.5 ? vec2(1.9, 1.6) : vec2(4.4, 4.0));
    vec2 q = uCol[c].xy + off;
    vec3 base = vec3(q.x, ground(q) - 0.15, q.y);
    float size = (kind < 1.5 || kind > 3.5 ? 1.9 : kind < 2.5 ? 1.7 : 2.5) * (0.6 + 0.7 * h);
    vec3 dir = normalize(vec3(off.x * 0.22, 1.0, 0.25 + off.y * 0.1));
    float y = aUv.y, a = aUv.x * 2.0 * PI;
    vec3 side = normalize(cross(dir, vec3(0.0, 0.0, 1.0))), fw = cross(side, dir);
    float sway = 0.13 * sin(uT * 0.8 + h * 30.0 + y * 2.0) + 0.06 * sin(uT * 0.31 + float(c));
    float r, ax, dr = 0.0;
    if (kind < 1.5 || kind > 3.5) {
        // a tube worm: its parchment tube, its plume
        ax = y;
        float pl = smoothstep(0.56, 0.62, y);
        r = mix(0.055 + 0.012 * sin(y * 90.0), 0.155 * sin(PI * clamp((y - 0.55) / 0.45, 0.0, 1.0) * 0.93 + 0.12), pl);
    } else if (kind < 2.5) {
        // an anemone: its column, then its crown of tentacles curling over
        float t = clamp((y - 0.25) / 0.75, 0.0, 1.0);
        ax = 0.5 * min(y / 0.25, 1.0) + 0.42 * sin(t * 2.3 + 0.25 * sin(uT * 0.7 + aUv.x * 60.0 + h * 9.0));
        r = 0.20 + 0.06 * smoothstep(0.15, 0.25, y) + 0.95 * t * (1.0 - 0.18 * t);
        dr = t;
    } else {
        // a glass sponge: a tall basket flaring at its mouth
        ax = y;
        r = 0.07 + 0.17 * smoothstep(0.0, 0.55, y) + 0.10 * smoothstep(0.75, 1.0, y) + 0.012 * sin(a * 6.0);
    }
    vec3 rad = side * cos(a) + fw * sin(a);
    vP = base + (dir * ax + vec3(1.0, 0.0, 0.0) * ax * ax * sway + rad * r) * size;
    vN = normalize(mix(rad, dir, dr * 0.7));
    vK = vec4(kind > 3.5 ? 1.0 : kind, h, breath(ch) * (0.55 + 0.9 * uAmb), size);
    gl_Position = uVP * vec4(vP, 1.0);
}
)";
inline const char* LIFE_FS = R"(
in vec3 vP, vN;
in vec2 vUv;
flat in vec4 vK;
out vec4 frag;
void main() {
    vec3 V = normalize(uEye - vP), N = normalize(vN);
    if (dot(N, V) < 0.0) N = -N;
    float x = vUv.x, y = vUv.y, on = vK.z;
    vec3 c = colonyCol(vK.x, vK.y), col;
    float f = pow(1.0 - abs(dot(N, V)), 2.0);
    if (vK.x < 1.5) {
        float pl = smoothstep(0.56, 0.60, y);
        vec3 tube = body(vec3(0.75, 0.72, 0.66) * (0.6 + 0.4 * smoothstep(0.2, 0.6, 0.5 + 0.5 * sin(y * 90.0))), N, V, 0.4) * 0.8;
        // the plume: rows of fine filaments on either side of a pale rib
        float side = abs(fract(x * 2.0) - 0.5) * 2.0;
        float fil = pow(0.5 + 0.5 * sin(y * 260.0 + side * 9.0), 1.5);
        vec3 plume = c * (0.30 + 0.75 * fil) * (0.45 + 0.55 * max(dot(N, V), 0.0)) * (0.8 + 0.8 * on) + mix(c, uSnow, 0.5) * (smoothstep(0.14, 0.0, side) * 0.5 + f * 0.3);
        col = mix(tube, plume, pl);
        col *= mix(0.45 + 0.9 * y, 1.0, pl);
    } else if (vK.x < 2.5) {
        float t = clamp((y - 0.25) / 0.75, 0.0, 1.0), k = 22.0;
        float d = abs(fract(x * k) - 0.5) * 2.0;                   // 0 in the middle of a tentacle
        float wide = mix(1.05, 0.26, pow(t, 0.55)) + 0.14 * smoothstep(0.93, 0.98, t);
        if (t > 0.02 && d > wide) discard;
        float roundN = sqrt(max(1.0 - pow(d / max(wide, 0.05), 2.0), 0.0));
        col = body(mix(vec3(0.5, 0.32, 0.4), vec3(0.8, 0.62, 0.7), t), N, V, 0.6) * (0.4 + 0.6 * roundN);
        col += c * (0.10 + 0.35 * t * roundN) * (0.8 + 0.9 * on) + mix(c, uSnow, 0.45) * smoothstep(0.90, 0.97, t) * (0.9 + 1.5 * on);
        col += c * pow(0.5 + 0.5 * sin(t * 80.0), 4.0) * 0.12 * roundN;
    } else {
        // its lattice of glass: two ways of crossing ribs, hoops, and the light inside
        float g = 11.0;
        vec2 u = vec2(x * g, y * 15.0);
        vec2 w = fwidth(u) + 0.02;
        float r1 = abs(fract(u.x) - 0.5), r2 = abs(fract(u.y) - 0.5);
        float di = abs(fract(u.x + u.y) - 0.5), dj = abs(fract(u.x - u.y) - 0.5);
        float rib = max(1.0 - smoothstep(0.06, 0.06 + w.x, r1), 1.0 - smoothstep(0.07, 0.07 + w.y, r2));
        rib = max(rib, 0.8 * max(1.0 - smoothstep(0.05, 0.05 + w.x + w.y, di), 1.0 - smoothstep(0.05, 0.05 + w.x + w.y, dj)));
        rib = max(rib, max(smoothstep(0.965, 0.98, y), smoothstep(0.10, 0.0, y)));
        if (rib < 0.35 && w.x < 0.45) discard;
        col = body(vec3(0.75), N, V, 1.0) * 0.6 + c * (0.18 + 0.4 * f) * (0.8 + 0.8 * on);
        col += mix(c, uSnow, 0.4) * smoothstep(0.96, 0.99, y) * (0.6 + 0.9 * on);
    }
    col *= lightAt(0.0) * exp(-murk(vP) * 2.4);
    frag = vec4(col * uEnv, uEnv);
}
)";
// the marine snow, slow and fine, from close by to very far
inline const char* SNOW_VS = R"(
layout(location = 0) in vec2 aUv;
uniform vec2 uWide;
uniform float uSink;      // how far it has sunk
out vec2 vL;
flat out vec3 vC;
void main() {
    float i = float(gl_InstanceID), h = hash11(i * 1.31);
    float z = 14.0 - 92.0 * h, k = (uEye.z - z) / uEye.z * 1.08;
    float hw = uWide.x * k, hh = uWide.y * k;
    float near = smoothstep(-2.0, 12.0, z);                     // the nearest: large, soft, all but unseen
    vec3 p;
    p.x = (hash11(i * 2.77) * 2.0 - 1.0) * hw + 0.8 * sin(uT * 0.11 + i) + 0.3 * sin(uT * 0.29 + i * 2.3);
    p.y = uEye.y - hh + mod(hash11(i * 3.91) * 2.0 * hh - uSink * (0.7 + 0.6 * hash11(i * 4.7)), 2.0 * hh);
    p.z = z;
    float s = mix(0.026 + 0.026 * hash11(i * 5.1), 0.18, near);
    // (never less than a pixel's worth: farther ones fade instead)
    float px = (uEye.z - z) * uPixel, fade = min(s / px, 1.0);
    s = max(s, px);
    vL = aUv * 2.0 - 1.0;
    p.xy += vL * s * 1.8;
    vC = mix(uSnow, uG1, 0.35) * (0.16 + 0.30 * hash11(i * 9.3)) * fade * fade * mix(1.0, 0.03, smoothstep(0.0, 0.45, near)) * exp(-murk(p) * 0.9) * (0.75 + 0.25 * sin(uT * 0.5 + i));
    gl_Position = uVP * vec4(p, 1.0);
}
)";
inline const char* SNOW_FS = R"(
in vec2 vL;
flat in vec3 vC;
out vec4 frag;
void main() { frag = vec4(vC * exp(-dot(vL, vL) * 3.2) * uEnv * uLife * (0.55 + 0.45 * uAmb), 0.0); }
)";

// ---------------------------------------------------------------- laid over the sea

inline const char* COMPOSITE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uLayer;
uniform vec4 uView, uWell, uColL, uColR;
uniform float uWellK, uColK;   // what is left behind the well, behind the columns
float box(vec2 p, vec4 b) { vec2 d = abs(p - (b.xy + b.zw) * 0.5) - (b.zw - b.xy) * 0.5; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec4 c = texture(uLayer, vUv);
    // quiet behind the columns, a dark hint of it behind the well's glass
    float cols = 1.0 - smoothstep(-1.2, 1.4, min(box(p, uColL - vec4(0.0, 1.8, 0.0, 0.0)), box(p, uColR)));
    c.rgb *= mix(1.0, uColK, cols);
    c.rgb = min(c.rgb, vec3(mix(4.0, 0.22, cols)));
    vec2 corner = p - vec2(uView.x - uView.z, uView.y - uView.w), top = p - vec2(uView.x - uView.z, uView.y + uView.w);
    c.rgb *= 1.0 - 0.55 * exp(-dot(corner * vec2(0.13, 0.42), corner * vec2(0.13, 0.42)));
    c.rgb *= 1.0 - 0.5 * exp(-dot(top * vec2(0.13, 0.5), top * vec2(0.13, 0.5)));
    float well = 1.0 - smoothstep(-0.03, 0.03, box(p, uWell));
    c = mix(c, vec4(min(c.rgb * uWellK, vec3(0.016)), c.a * 0.4), well);
    frag = c;
}
)";

} // namespace abyss_creatures
