#pragma once
// LIMBO's shaders (see limbo.cpp). The silhouettes are drawn as coverage alone, one channel per depth
// (SIL_FS, GROUND_FS, their maximum kept: no seam where two limbs cross); FOG_FS paints the fog's banks at a quarter of
// the resolution, RAYS_FS the light's shafts through the silhouettes; SCENE_FS puts it all together, day and night (the
// drop's negative, which runs outward from the sun: nightAt); PIECE_FS draws the pieces over it.
#include <string>

namespace limbo_shaders {

// ---------------------------------------------------------------- common: the view, the noise, the night's edge
inline const char* COMMON = R"(
uniform vec4 uView;     // center, half extents (board units)
uniform float uTime;
uniform sampler2D uNoise;
uniform vec4 uSun;      // x, y, the disk's radius, the halo's reach
uniform vec4 uNightE;   // the night's edge: how far it has run from the sun, how ragged, how soft; its light
float vnoise(vec2 p) {
    vec2 i = floor(p), f = p - i;
    return textureLod(uNoise, (i + f * f * (3.0 - 2.0 * f) + 0.5) / 256.0, 0.0).r;
}
vec2 worldOf(vec2 uv) { return uView.xy + (uv * 2.0 - 1.0) * uView.zw; }
// How far inside the night a point is (board units): the edge is ragged, like fog drawn along.
float nightIn(vec2 w) {
    vec2 d = w - uSun.xy;
    float l = length(d);
    vec2 u = d / max(l, 1e-3);
    float n = vnoise(w * 0.2 + 3.1) * 0.7 + vnoise(w * 0.55 + 9.7) * 0.35 + vnoise(w * 1.4 + 27.0) * 0.18 + vnoise(u * 3.0 + 20.0) * 0.25 - 0.74;
    return uNightE.x - l + n * uNightE.y;
}
// (the shapes turn within a narrow edge, the fog around them within a wide one: against its grey, the black and the
// white both stay clear)
float turned(float e) { return smoothstep(-0.22, 0.22, e); }
float nightAt(vec2 w) { return turned(nightIn(w)); }
// The light reaching a point through the fog.
float haloAt(vec2 w) {
    vec2 d = (w - uSun.xy) * vec2(0.8, 1.0);
    float r = length(d) / uSun.w;
    return exp(-r * r) * 0.5 + exp(-r * 1.1) * 0.5;
}
)";

// The wind: how far a point that bends by `flex` leans (the same for the points two limbs share).
inline const char* WIND = R"(
uniform vec3 uWind;     // the lean on the beat, the breeze, the gust
vec2 blown(vec2 p, float flex) {
    float g = sin(p.x * 0.31 - uTime * 0.8) * 0.6 + sin(p.x * 0.83 + p.y * 0.6 - uTime * 1.9) * 0.3 + sin(p.x * 2.3 - p.y * 1.7 - uTime * 3.7) * 0.1;
    float x = uWind.x + uWind.y * g + uWind.z * (0.7 + 0.5 * g);
    return p + vec2(x, -0.15 * abs(x)) * flex;
}
)";

// ---------------------------------------------------------------- the silhouettes (instanced), as coverage
inline const char* SIL_VS = R"(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA;
layout(location = 2) in vec4 aB; // r0, r1, kind, extra
layout(location = 3) in vec4 aC; // the flex of each end, layer, alpha
uniform mat4 uVP;
uniform float uPx;
out vec2 vW;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
void main() {
    int kind = int(aB.z + 0.5);
    vec4 A = aA;
    float pad = 1.5 * uPx + (aC.z > 3.5 && aC.z < 4.5 ? 0.12 : 0.0); // (the nearest ones, out of focus)
    vec2 lo, hi;
    if (kind == 0 || kind == 2) {   // a limb, a beam: from (x0,y0) to (x1,y1), half widths r0, r1
        A.xy = blown(aA.xy, aC.x);
        A.zw = blown(aA.zw, aC.y);
        vec2 d = A.zw - A.xy;
        float l = max(length(d), 1e-4), r = max(aB.x, aB.y) * 1.25 + pad;
        vec2 u = d / l, v = vec2(-u.y, u.x);
        vec2 wp = (A.xy + A.zw) * 0.5 + u * aPos.x * (l * 0.5 + (kind == 0 ? r : pad)) + v * aPos.y * r;
        vW = wp;
        vA = A; vB = aB; vC = aC;
        gl_Position = uVP * vec4(wp, 0.0, 1.0);
        return;
    }
    if (kind == 1) {                // an ellipse
        A.xy = blown(aA.xy, aC.x);
        lo = A.xy - max(aB.x, aB.y) - pad;
        hi = A.xy + max(aB.x, aB.y) + pad;
    } else if (kind == 3) {         // a pine: foot, height, lean
        A.w += blown(aA.xy, aC.x).x - aA.x;
        lo = vec2(A.x - aB.x + min(A.w, 0.0), A.y) - pad;
        hi = vec2(A.x + aB.x + max(A.w, 0.0), A.y + A.z) + pad;
    } else if (kind == 5) {         // a blade of grass: foot, height, lean
        A.w += blown(aA.xy, aC.x).x - aA.x;
        lo = vec2(A.x + min(A.w, 0.0) - aB.x, A.y) - pad;
        hi = vec2(A.x + max(A.w, 0.0) + aB.x, A.y + A.z) + pad;
    } else {                        // a bird in flight: place, the wings' beat, its heading
        lo = A.xy - aB.x - pad;
        hi = A.xy + aB.x + pad;
    }
    vec2 wp = mix(lo, hi, aPos * 0.5 + 0.5);
    vW = wp;
    vA = A; vB = aB; vC = aC;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* SIL_FS = R"(
in vec2 vW;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
layout(location = 0) out vec4 frag0; // far, edge, mid, near
layout(location = 1) out vec4 frag1; // the nearest, out of focus; lit glass; the well's posts
uniform float uPx;
float h1(float x) { return fract(sin(x * 91.17 + 3.7) * 43758.5453); }
void main() {
    int kind = int(vB.z + 0.5);
    vec2 p = vW;
    float d, gain = 1.0;
    if (kind == 0) {
        vec2 a = vA.xy, ba = vA.zw - a;
        float h = clamp(dot(p - a, ba) / max(dot(ba, ba), 1e-6), 0.0, 1.0);
        float r = mix(vB.x, vB.y, h);
        // (a twig thinner than a pixel: a pixel wide, fainter)
        gain = min(1.0, r / (0.55 * uPx));
        r = max(r, 0.55 * uPx);
        d = length(p - a - ba * h) - r;
        if (vB.w > 0.0) d += (vnoise(p * vec2(4.0, 1.7)) + vnoise(p * vec2(9.0, 4.0)) * 0.5 - 0.75) * vB.w * r; // the bark
    } else if (kind == 1) {
        float ca = cos(vB.w), sa = sin(vB.w);
        vec2 q = p - vA.xy;
        q = vec2(ca * q.x + sa * q.y, -sa * q.x + ca * q.y);
        d = (length(q / vB.xy) - 1.0) * min(vB.x, vB.y);
    } else if (kind == 2) {
        vec2 a = vA.xy, ba = vA.zw - a;
        float l = max(length(ba), 1e-4);
        vec2 u = ba / l, q = vec2(dot(p - a, u), abs(dot(p - a, vec2(-u.y, u.x))));
        float r = mix(vB.x, vB.y, clamp(q.x / l, 0.0, 1.0));
        gain = min(1.0, max(r, max(vB.x, vB.y) * 0.3) / (0.55 * uPx));
        r = max(r, 0.55 * uPx);
        d = max(q.y - r, max(-q.x, q.x - l));
    } else if (kind == 3) {
        float seed = vB.w, H = vA.z;
        float u = (p.y - vA.y) / H;
        float x = p.x - vA.x - vA.w * u * u;
        float s = x < 0.0 ? 0.0 : 1.0, ax = abs(x);
        float n = floor(7.0 + 5.0 * h1(seed));
        // the boughs, each its own length on each side, hanging a little lower at its end
        float hw = vB.x * pow(max(1.0 - u, 0.0), 0.85);
        float v = u * n + 0.75 * ax / max(vB.x, 1e-3) + s * 0.4 + h1(seed + 2.0);
        float k = floor(v), f = v - k;
        float len = 0.55 + 0.6 * h1(seed + k * 3.1 + s * 17.0);
        float w = hw * len * mix(1.0, 0.36, f) * smoothstep(0.0, 0.12, f + 0.02);
        w += (vnoise(p * 9.0 + seed) - 0.5) * 0.12 * hw;
        w = max(w, 0.05 * hw);
        d = u < 0.07 ? ax - vB.x * 0.07 : ax - w * smoothstep(0.02, 0.13, u);
        d = max(d * 0.75, (u - 1.0) * H);
        d = min(d, max(ax - vB.x * 0.05 * (1.0 - u) - 0.2 * uPx, (u - 1.0) * H));
        if (u < 0.0) d = 1.0;
    } else if (kind == 5) {
        float t = clamp((p.y - vA.y) / vA.z, 0.0, 1.0);
        float r = vB.x * (1.0 - t);
        gain = min(1.0, r / (0.5 * uPx) + 0.1);
        d = (abs(p.x - vA.x - vA.w * t * t) - max(r, 0.5 * uPx)) / sqrt(1.0 + pow(2.0 * t * vA.w / vA.z, 2.0));
        d = max(d, max(vA.y - p.y, p.y - vA.y - vA.z));
    } else {
        // a bird: two bowed wings and a body
        vec2 q = (p - vA.xy) / vB.x;
        q.x *= vA.w;
        float ax = abs(q.x);
        float wing = vA.z * (1.35 * ax - 1.1 * ax * ax) + 0.22 * ax * (1.0 - ax);
        float r = 0.105 * (1.0 - ax) * smoothstep(1.0, 0.85, ax) + 0.012;
        d = max(abs(q.y - wing) - r, ax - 0.95);
        d = min(d, length((q - vec2(0.06, 0.0)) / vec2(0.3, 0.09)) * 0.09 - 0.09);
        d *= vB.x * 0.8;
    }
    float soft = vC.z > 3.5 && vC.z < 4.5 ? 0.075 : 0.0;
    float aa = uPx * 0.6 + soft;
    float c = (1.0 - smoothstep(-aa, aa, d)) * vC.w * gain;
    if (c <= 0.003) discard;
    int l = int(vC.z + 0.5);
    frag0 = vec4(l == 0, l == 1, l == 2, l == 3) * c;
    frag1 = vec4(l == 4, l == 5, l == 6, 0) * c;
}
)";

// ---------------------------------------------------------------- the ground: each depth's ridge
inline const char* GROUND_FS = R"(
in vec2 vUv;
layout(location = 0) out vec4 frag0;
layout(location = 1) out vec4 frag1;
uniform sampler2D uRidge; // one row per depth: the ridge's height
uniform vec2 uRidgeX;     // the x of its first column, its width
uniform float uPx, uSeed;
float h1(float x) { return fract(sin(x * 91.17 + uSeed) * 43758.5453); }
float ridge(float x, int l) {
    int n = textureSize(uRidge, 0).x;
    float u = clamp((x - uRidgeX.x) / uRidgeX.y * float(n) - 0.5, 0.0, float(n) - 1.01), i = floor(u);
    return mix(texelFetch(uRidge, ivec2(int(i), l), 0).r, texelFetch(uRidge, ivec2(int(i) + 1, l), 0).r, u - i);
}
float cover(vec2 w, int l, float soft) {
    float e = 0.04, h = ridge(w.x, l), s = (ridge(w.x + e, l) - h) / e;
    float d = (w.y - h) / sqrt(1.0 + s * s), aa = uPx * 0.7 + soft;
    return 1.0 - smoothstep(-aa, aa, d);
}
void main() {
    vec2 w = worldOf(vUv);
    vec4 g = vec4(cover(w, 0, 0.0), cover(w, 1, 0.0), cover(w, 2, 0.0), cover(w, 3, 0.0));
    // the far hills' woods: rows of small pointed crowns
    float base = ridge(w.x, 0);
    if (w.y > base - 0.1 && w.y < base + 1.3) {
        for (int k = 0; k < 2; k++) {
            float cw = k == 0 ? 0.42 : 0.29, x = w.x / cw + float(k) * 0.37, i = floor(x), f = abs(x - i - 0.5) * 2.0;
            float H = (0.2 + 0.75 * h1(i * 1.7 + float(k) * 31.0)) * (0.25 + vnoise(vec2(w.x * 0.35, 5.0 + float(k) * 3.0)) * 1.1);
            float u = (w.y - base) / max(H, 0.05);
            float edge = (1.0 - u) * (0.72 + 0.28 * fract(u * 4.0 + h1(i)));
            g.x = max(g.x, (1.0 - smoothstep(-2.0 * uPx / cw, 2.0 * uPx / cw, f - edge)) * step(u, 1.0));
        }
    }
    frag0 = g;
    frag1 = vec4(cover(w, 4, 0.05), 0.0, 0.0, 0.0);
}
)";

// ---------------------------------------------------------------- the fog (a quarter of the resolution)
inline const char* FOG_FS = R"(
in vec2 vUv;
out vec4 frag;     // three banks (between far, edge, mid, near), and the sky's veils
uniform vec3 uDrift;
float wisps(vec2 q, float t) {
    vec2 k = vec2(vnoise(q * 0.7 + vec2(0.0, t)), vnoise(q * 0.7 + vec2(41.0, -t)));
    q += (k - 0.5) * vec2(2.6, 1.1);
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(q); q = q * 2.07 + vec2(7.1, 3.3); a *= 0.5; }
    return s / 0.9375;
}
void main() {
    vec2 w = worldOf(vUv);
    float t = uTime * 0.03;
    float a = wisps(vec2((w.x + uDrift.x) * 0.11, w.y * 0.42) + 3.0, t);
    float b = wisps(vec2((w.x + uDrift.y) * 0.13, w.y * 0.5) + 23.0, t);
    float c = wisps(vec2((w.x + uDrift.z) * 0.16, w.y * 0.6) + 57.0, t);
    float d = wisps(vec2((w.x + uDrift.x * 0.6) * 0.075, w.y * 0.2) + 91.0, t * 0.6);
    frag = vec4(smoothstep(0.3, 0.72, vec3(a, b, c)), smoothstep(0.22, 0.78, d));
}
)";

// ---------------------------------------------------------------- the light's shafts (a quarter of the resolution)
inline const char* RAYS_FS = R"(
in vec2 vUv;
out vec4 frag;
uniform sampler2D uM0, uM1; // the coverages, small
uniform int uSteps;
uniform float uTurn;        // the beams' slow turning
uniform float uBand[8];     // the music's bands, bass below, treble above the sun: each moves its own beams
uniform float uAlive;       // how much
void main() {
    vec2 w = worldOf(vUv), d = uSun.xy - w;
    float l = length(d), reach = min(l, 22.0);
    vec2 stp = d / max(l, 1e-3) * reach / float(uSteps);
    float jit = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
    vec2 q = w + stp * jit;
    float acc = 0.0, wgt = 0.0, open = 1.0;
    for (int i = 0; i < uSteps; i++) {
        vec2 uv = (q - uView.xy) / uView.zw * 0.5 + 0.5;
        vec4 m = texture(uM0, uv);
        float f = texture(uM1, uv).r;
        float shut = max(max(m.x * 0.35, m.y * 0.7), max(m.z * 0.9, max(m.w, f)));
        float k = exp(-3.0 * float(i) / float(uSteps));
        open *= 1.0 - shut * 0.22;       // what stands between the point and the light
        vec2 e = q - uSun.xy;
        acc += k * open * (exp(-dot(e, e) / 46.0) + 0.16);
        wgt += k;
        q += stp;
    }
    // beams: the fog lets the light through unevenly
    float a = atan(d.y, d.x);
    vec2 u = vec2(cos(a), sin(a));
    float beams = vnoise(u * 6.0 + vec2(uTurn, 11.0)) * 0.6 + vnoise(u * 17.0 + vec2(31.0, -uTurn * 1.4)) * 0.4;
    beams = smoothstep(0.22, 0.8, beams);
    float at = clamp(abs(a - 1.5708 > 3.14159 ? a - 7.85398 : a - 1.5708) / 3.14159, 0.0, 1.0) * 7.0; // (d points to the sun)
    float i = floor(min(at, 6.0)), f = smoothstep(0.0, 1.0, at - i);
    beams *= 1.0 + uAlive * (mix(uBand[int(i)], uBand[int(i) + 1], f) - 0.45);
    frag = vec4(acc / wgt, beams, 0.0, 1.0);
}
)";

// ---------------------------------------------------------------- the scene
inline const char* SCENE_FS = R"(
in vec2 vUv;
out vec4 frag;
uniform sampler2D uM0, uM1, uFogT, uRays;
uniform vec3 uLo, uHi, uLight, uSil, uLamp;      // the day (linear)
uniform vec3 uNLo, uNHi, uNLight, uNSil;         // the night
uniform vec2 uGlowK;        // the halo's strength, day and night
uniform vec4 uLayerFog;     // far, edge, mid, near
uniform vec4 uBankY;        // each bank's height (3), how thick they are
uniform vec3 uBankK;        // their density
uniform vec4 uMoon;         // the moon crossing the sun: x, y, radius, how much of it shows
uniform vec4 uDisk;         // the sun's disk by day, its softness; the corona; its breath
uniform vec4 uRayK;         // the shafts: day, night; the beams' share; the clouds' strength
uniform float uMoonIn;      // how far it has come
uniform float uDiskLit, uRim, uPx, uClose; // uClose: the fog closing over everything
uniform vec4 uQuiet, uHudL, uHudR, uQuietTL;
uniform float uQuietK;
float box(vec2 w, vec4 r, float soft) {
    vec2 q = max(r.xy - w, w - r.zw);
    return 1.0 - smoothstep(0.0, soft, max(q.x, q.y));
}
void main() {
    vec2 w = worldOf(vUv);
    vec4 m = texture(uM0, vUv), e = texture(uM1, vUv), fg = texture(uFogT, vUv);
    vec2 ray = texture(uRays, vUv).rg;
    float in_ = nightIn(w), n = smoothstep(-uNightE.z, uNightE.z, in_), s = turned(in_);
    float halo = haloAt(w);
    vec3 light = mix(uLight, uNLight, n);

    // the well and the lettering stand on quiet fog
    float well = box(vec2(w.x, max(w.y, uQuiet.y)), uQuiet, 4.5) * smoothstep(uQuiet.y - 0.2, uQuiet.y + 1.2, w.y);
    float quiet = max(max(well, box(w, uQuietTL, 3.0)), max(box(w, uHudL, 3.0), box(w, uHudR, 3.0)));

    float calm = max(1.0 - smoothstep(8.5, 16.0, abs(w.x)), box(w, uQuietTL, 6.0)); // (for the light: no edge to see)

    // the fog itself: deeper overhead, its slow veils, the light in it
    float t = smoothstep(-8.0, 12.5, w.y);
    vec3 base = mix(mix(uLo, uHi, t), mix(uNLo, uNHi, t), n);
    base *= 1.0 + (fg.a - 0.5) * uRayK.w * (1.0 - 0.6 * calm);
    float gk = mix(uGlowK.x, uGlowK.y * (1.0 - 0.5 * calm), n);
    vec3 F = base + light * gk * halo * (0.9 + 0.2 * fg.a);

    // the sun, and the moon that comes over it
    float r = length(w - uSun.xy), R = uSun.z;
    float mr = length(w - uMoon.xy);
    float mc = (1.0 - smoothstep(-uPx, uPx * 1.5, mr - uMoon.z)) * uMoon.w;
    float disk = 1.0 - smoothstep(-uDisk.y, uDisk.y, r - R);
    vec3 col = mix(F, light * uDiskLit, disk * uDisk.x * (1.0 - n));
    col = mix(col, mix(F * mix(0.965, mix(0.8, 0.3, uMoonIn), disk), base * 0.12, n), mc);
    float out_ = max(r - R, 0.0);
    vec2 u = (w - uSun.xy) / max(r, 1e-3);
    float str = vnoise(u * 3.0 + 7.0 + uTime * 0.03) * 0.6 + vnoise(u * 9.0 + 19.0 - uTime * 0.05) * 0.4;
    float corona = exp(-out_ * 7.0 / R) * 0.9 + exp(-out_ * (1.4 + 2.4 * str) / R) * (0.35 + 0.3 * str) * uDisk.w;
    col += light * corona * uDisk.z * smoothstep(-uPx, uPx * 2.0, r - R) * (0.35 + 0.65 * n);

    // the depths, far to near, a bank of fog lying between each two
    vec3 ink = mix(uSil, uNSil * (0.3 + 1.1 * halo) * mix(0.3, 1.0, smoothstep(-11.6, -5.5, w.y)), s);
    vec2 toS = -u;
    vec4 lit = texture(uM0, vUv + toS * (0.05 + 1.2 * uPx) / uView.zw * 0.5);
    vec4 rim = m * clamp(m - lit, 0.0, 1.0) * uRim * (0.12 + halo) * mix(0.6, 1.4, n);
    float seen = 1.0 - quiet * uQuietK;
    vec3 veil = vec3(0.34, 0.32, 0.2) * halo * (1.0 - 0.75 * n);
    vec3 bank = fg.rgb * exp(-max(w.yyy - uBankY.xyz, 0.0) / (uBankY.w * vec3(1.35, 1.0, 0.7))) * uBankK;
    vec3 mist = F * 1.03 + light * 0.03 * (1.0 - n);
    for (int l = 0; l < 4; l++) {
        float f = uLayerFog[l] * (1.0 - 0.5 * disk * (1.0 - n) * uDisk.x); // (black against the sun)
        f = clamp(f + (1.0 - f) * (l < 3 ? veil[l] : 0.03 * halo), 0.0, 1.0);
        vec3 c = mix(ink * mix(1.0, 0.85 + 0.22 * float(l), s), F, f) + light * rim[l] * (1.0 - f) * (1.0 - f);
        col = mix(col, c, m[l] * seen);
        if (l < 3) col = mix(col, mist, clamp(bank[l], 0.0, 0.93));
        // the shafts lie in the air before the far depths, behind the near ones
        if (l == 2) {
            float shaft = ray.x * mix(1.0, ray.y, uRayK.z) * mix(uRayK.x, uRayK.y, n);
            col += light * shaft * (1.0 - mix(0.5, 0.62, n) * calm) * smoothstep(0.0, 1.2, r - R);
        }
    }
    col = mix(col, uLamp, e.g);
    // the light the night pushes before it, at its edge
    col += light * uNightE.w * exp(-pow((in_ + 1.3) / 1.5, 2.0)) * (1.0 - n);
    // the nearest things, out of focus: black by day, a last grey by night
    col = mix(col, mix(uSil * 0.6, uNSil * 0.012, s), e.r);
    // the posts of the well
    col = mix(col, mix(uSil, uNSil, s), e.b);
    col = mix(col, F, uClose);
    frag = vec4(col, 0.0);
}
)";

// ---------------------------------------------------------------- the pieces (instanced cells)
inline const char* CELL_VS = R"(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, mask
layout(location = 2) in vec4 aB; // kind (0 piece, 1 ghost), dissolve, alpha, seed
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vW;
flat out vec4 vA;
flat out vec4 vB;
void main() {
    float ext = aA.z + 0.06;
    vec2 wp = aA.xy + aPos * ext;
    vLocal = aPos * ext / (2.0 * aA.z);
    vW = wp;
    vA = aA; vB = aB;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
// Signed distance (cell units) to the outline of the piece the cell belongs to (mask bits: left right down up,
// down-left down-right up-left up-right): its own cells merge into one shape, a thin gap parts it from the others.
inline const char* PIECE_FS = R"(
in vec2 vLocal;
in vec2 vW;
flat in vec4 vA;
flat in vec4 vB;
out vec4 frag;
uniform vec3 uInk, uNInk;   // the pieces' black, and their white by night (linear)
uniform vec3 uMist, uNMist; // the mist a dissolving piece turns to
uniform float uGhostA;
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
float shapeSdf(vec2 p, int m) {
    const float g = 0.035, r = 0.12, rc = 0.06;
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
bool ownCell(vec2 p, int m) {
    if (p.x < -0.5 && has(m, 0)) return false;
    if (p.x > 0.501 && has(m, 1)) return false;
    if (p.y < -0.5 && has(m, 2)) return false;
    if (p.y > 0.501 && has(m, 3)) return false;
    return true;
}
void main() {
    int m = int(vA.w + 0.5);
    float aa = max(length(fwidth(vLocal)) * 0.7071, 1e-4);
    float sd = shapeSdf(vLocal, m);
    if (!ownCell(vLocal, m)) discard;
    float n = nightAt(vW);
    vec3 ink = mix(uInk, uNInk, n);
    if (vB.x > 0.5) {
        // the ghost: a faint shadow of the piece in the fog, its outline a little firmer
        float inside = 1.0 - smoothstep(-aa, aa, sd);
        float line = 1.0 - smoothstep(0.5 * aa, 1.6 * aa, abs(sd + 0.02));
        float a = (inside * 0.07 + line * 0.5) * mix(uGhostA, 1.0, n) * vB.z;
        frag = vec4(ink * a, a);
        return;
    }
    float a = (1.0 - smoothstep(-aa, aa * 0.5, sd)) * vB.z;
    // a row leaving: its edges erode into the mist
    float k = vB.y;
    if (k > 0.0) {
        float z = vnoise(vW * 3.1 + vB.w) * 0.55 + vnoise(vW * 8.3 + vB.w * 1.7) * 0.3;
        float e = clamp(-sd, 0.0, 0.5) * 1.1 + z * 0.8;
        float thr = k * 1.45 - 0.05;
        a *= smoothstep(thr - 0.05, thr + 0.05, e) * (1.0 - smoothstep(0.75, 1.0, k));
        ink = mix(ink, mix(uMist, uNMist, n), smoothstep(0.0, 0.8, k) * 0.7);
    }
    if (a <= 0.002) discard;
    frag = vec4(ink * a, a);
}
)";

// ---------------------------------------------------------------- soft discs: motes, flakes, the lanterns' halos
inline const char* MOTE_VS = R"(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, radius, alpha
layout(location = 2) in vec4 aB; // day color (linear), softness (over 1: a lantern's halo)
layout(location = 3) in vec4 aC; // night color, flex
uniform mat4 uVP;
out vec2 vQ;
flat out vec4 vCol;
flat out float vSoft;
void main() {
    vec2 c = blown(aA.xy, aC.w);
    vec2 wp = c + aPos * aA.z;
    vQ = aPos;
    vCol = vec4(mix(aB.rgb, aC.rgb, nightAt(c)), aA.w);
    vSoft = aB.w;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* MOTE_FS = R"(#version 330 core
in vec2 vQ;
flat in vec4 vCol;
flat in float vSoft;
out vec4 frag;
void main() {
    float r = length(vQ);
    if (vSoft > 1.0) {
        float g = max(exp(-r * r * 5.0) * 0.3 + exp(-r * 9.0) * 0.9 - 0.0025, 0.0) * smoothstep(1.0, 0.7, r);
        frag = vec4(vCol.rgb * g * vCol.a, 0.0);
        return;
    }
    float a = (1.0 - smoothstep(1.0 - vSoft, 1.0, r)) * vCol.a;
    if (a <= 0.002) discard;
    frag = vec4(vCol.rgb * a, a);
}
)";

// ---------------------------------------------------------------- the frame
inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uSlow, uDim, uFade, uBridge, uVig, uGrain, uTime;
uniform vec3 uBridgeCol, uBridgeInk; // linear
uniform vec3 uCold;                  // the slow motion's cool light
void main() {
    vec4 s = texture(uScene, vUv);
    vec3 c = s.rgb;
    // slow motion: the fog goes still under a cold, moonlit light
    c = mix(c, vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))) * uCold, uSlow);
    vec2 v = (vUv * 2.0 - 1.0) * vec2(0.82, 1.0);
    c *= 1.0 - uVig * smoothstep(0.4, 1.5, dot(v, v));
    // (the stack takes the bridge's ink quickly, halfway: black turning pale over a fog turning dark, it would be lost for long)
    c = mix(mix(c, uBridgeCol, uBridge), mix(c, uBridgeInk, smoothstep(0.4, 0.6, uBridge)), clamp(s.a, 0.0, 1.0));
    c *= (1.0 - uDim * 0.5) * uFade;
    c = pow(max(c, vec3(0.0)), vec3(1.0 / 2.2));
    // a film grain, finer than a pixel's worth of value: it only keeps the fog from banding
    vec2 px = floor(gl_FragCoord.xy);
    c += (fract(sin(dot(px + fract(uTime * 7.31) * 113.0, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) * uGrain;
    frag = vec4(c, 1.0);
}
)";

// ---------------------------------------------------------------- a plain rectangle under the lettering
inline const char* PANEL_VS = R"(#version 330 core
uniform vec4 uRect; // clip space
void main() {
    vec2 q = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    gl_Position = vec4(mix(uRect.xy, uRect.zw, q), 0.0, 1.0);
}
)";
inline const char* PANEL_FS = R"(#version 330 core
uniform vec4 uCol;
out vec4 frag;
void main() { frag = vec4(uCol.rgb * uCol.a, uCol.a); }
)";

inline std::string with(const char* fs, const char* more = "") {
    return std::string("#version 330 core\n") + COMMON + more + fs;
}

} // namespace limbo_shaders
