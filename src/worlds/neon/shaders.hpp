#pragma once
// NEON's shaders (see neon.cpp).
//
// SKY_FS paints the night (a near-black gradient, faint stars and dust, the colored mist of a peak); BUILD_FS the skyline, one watercolor wash per building (instanced quads); VEIL_FS the well (a dark
// veil over the city behind the board, two faint posts and a floor line); PIECE_FS the pieces, one luminous wash per
// piece (its cells merged into one rounded shape, instanced per cell); WISP_FS the pigment lifting off a cleared row;
// STROKE_FS and
// THREAD_FS the drop's strokes (strokes.hpp); DOWN_FS / BLUR_FS the glow and FINAL_FS the frame. Every color of the world comes from one spectrum: the variant's
// five stops interpolated in OKLab across the screen, its hue turned by a phase (the song's sections).
#include <string>

namespace neon_shaders {

inline const char* COMMON = R"(
uniform vec3 uLab[5];   // the variant's spectrum, five stops in OKLab
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
    const mat2 R = mat2(0.8, 0.6, -0.6, 0.8);
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = R * p * 2.03 + 0.37; a *= 0.5; }
    return s / 0.9375;
}
float fbm3(vec2 p) {
    const mat2 R = mat2(0.8, 0.6, -0.6, 0.8);
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 3; i++) { s += a * vnoise(p); p = R * p * 2.03 + 0.37; a *= 0.5; }
    return s / 0.875;
}
vec3 fromLab(vec3 L) {
    float l = L.x + 0.3963377774 * L.y + 0.2158037573 * L.z;
    float m = L.x - 0.1055613458 * L.y - 0.0638541728 * L.z;
    float s = L.x - 0.0894841775 * L.y - 1.2914855480 * L.z;
    l = l * l * l; m = m * m * m; s = s * s * s;
    return vec3(4.0767416621 * l - 3.3077085540 * m + 0.2309624716 * s,
                -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
                -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s);
}
// The spectrum at u (0 left .. 1 right) in the phase phi (the song's sections): the phase slides the spectrum
// sideways (its end colors held) and turns its hue a little; linear RGB.
vec3 spectrum(float u, float phi) {
    u = clamp(u - phi * 0.5, 0.0, 1.0) * 4.0;
    phi *= 0.45;
    int i = int(min(floor(u), 3.0));
    float f = u - float(i);
    vec3 a = uLab[i], b = uLab[i + 1];
    vec3 lab = mix(a, b, f);
    float C = mix(length(a.yz), length(b.yz), f);
    float h = atan(lab.z, lab.y) + phi;
    lab.yz = vec2(cos(h), sin(h)) * C;
    vec3 c = fromLab(lab);
    // back into the gamut without going grey: lower the chroma's excess, keep the hue
    float mn = min(min(c.r, c.g), c.b);
    if (mn < 0.0) { float L = dot(c, vec3(0.2126, 0.7152, 0.0722)); c = mix(vec3(max(L, 0.0)), c, max(L, 0.0) / max(L - mn, 1e-4)); }
    return max(c, 0.0);
}
float fillA(float d, float aa) { return 1.0 - smoothstep(-aa, aa, d); }
float sdBox(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
)";

// ---------------------------------------------------------------- the night (full screen)
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;          // center, half extents (board units)
uniform vec3 uSkyTop, uSkyLow;
uniform float uTime, uTwinkle, uMist, uPhi, uSeed, uSkyline;
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float u = (w.x / uView.z) * 0.5 + 0.5;
    float t = smoothstep(uView.y - uView.w, uView.y + uView.w, w.y);
    vec3 c = mix(uSkyLow, uSkyTop, pow(t, 0.8));
    // the city's faint glow low in the sky, in the spectrum, and a soft dusty haze
    float low = exp(-max(w.y - uSkyline, 0.0) / 6.0);
    c += spectrum(u, uPhi) * 0.0035 * low;
    float dust = fbm(w * vec2(0.09, 0.16) + vec2(uSeed, 0.0) + vec2(uTime * 0.004, 0.0));
    c *= 0.86 + 0.32 * dust;
    // stars: faint, sparse, a few a little brighter; twinkling slowly from a chorus on
    vec2 g = w * 2.2;
    vec2 id = floor(g), f = fract(g) - 0.5;
    float h = hash12(id + uSeed);
    if (h > 0.86) {
        vec2 o = (vec2(hash12(id + 7.1), hash12(id + 3.3)) - 0.5) * 0.7;
        float r = length(f - o);
        float b = (h - 0.86) / 0.14;
        float tw = 1.0 + uTwinkle * 0.45 * sin(uTime * (0.5 + 0.7 * hash12(id + 1.7)) + h * 40.0);
        float s = exp(-r * r / 0.0035) * (0.012 + 0.07 * b * b * b) * tw;
        // fewer stars low down where the city's glow is
        s *= smoothstep(uSkyline - 2.0, uSkyline + 6.0, w.y);
        c += vec3(0.85, 0.88, 1.0) * s;
    }
    // a peak: colored mist rising slowly behind the skyline
    if (uMist > 0.001) {
        float m = fbm(vec2(w.x * 0.11, w.y * 0.22 - uTime * 0.05) + uSeed * 3.0);
        m = smoothstep(0.35, 0.85, m);
        float band = smoothstep(uSkyline + 9.0, uSkyline - 1.0, w.y);
        c += spectrum(u, uPhi) * 0.02 * uMist * m * band;
    }
    // a fine grain under a step of value
    c *= 1.0 + (hash12(floor(gl_FragCoord.xy) + fract(uSeed) * 91.0) - 0.5) * 0.06;
    frag = vec4(c, 0.0);
}
)";

// ---------------------------------------------------------------- the skyline (instanced quads)
// a: center x, base y, half width, height. b: roof kind, seed, paint (0..1), alpha.
// c: phase A, phase B, A->B blend, tint (0 a dark ghost .. 1 painted in color). d: layer (0 back, 1 front), windows,
// the paint left in it (1 all, 0 drawn off by the drop's strokes), -.
inline const char* BUILD_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA;
layout(location = 2) in vec4 aB;
layout(location = 3) in vec4 aC;
layout(location = 4) in vec4 aD;
uniform mat4 uVP;
out vec2 vW;
flat out vec4 vA, vB, vC, vD;
void main() {
    vec2 lo = vec2(aA.x - aA.z - 1.0, aA.y - 0.2);
    vec2 hi = vec2(aA.x + aA.z + 1.0, aA.y + aA.w + 3.2);
    vec2 wp = mix(lo, hi, aPos * 0.5 + 0.5);
    vW = wp;
    vA = aA; vB = aB; vC = aC; vD = aD;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";

inline const char* BUILD_FS = R"(#version 330 core
in vec2 vW;
flat in vec4 vA, vB, vC, vD;
out vec4 frag;
uniform vec4 uView;
uniform vec3 uGhost;
uniform float uBeat, uWinStatic, uWinVar, uWinGlow, uWash, uRich, uPhi, uKick, uAA;
// the building's outline (negative inside), in local units from its foot
float shape(vec2 p, float hw, float h, int kind, float seed) {
    float d = sdBox(p - vec2(0.0, h * 0.5), vec2(hw, h * 0.5));
    if (kind == 1) {
        // a setback: the upper floors narrower
        float h1 = h * 0.68;
        d = min(sdBox(p - vec2(0.0, h1 * 0.5), vec2(hw, h1 * 0.5)),
                sdBox(p - vec2(hw * 0.12, h * 0.5), vec2(hw * 0.62, h * 0.5)));
    } else if (kind == 2) {
        // a spire on a slender block
        float h1 = h * 0.86;
        d = sdBox(p - vec2(0.0, h1 * 0.5), vec2(hw, h1 * 0.5));
        d = min(d, sdBox(p - vec2(0.0, h1 + 0.25), vec2(hw * 0.55, 0.25)));
        d = min(d, sdBox(p - vec2(0.0, h1 + 1.0), vec2(0.045, 1.0)));
    } else if (kind == 3) {
        // a dome
        float h1 = h - hw * 0.75;
        d = min(sdBox(p - vec2(0.0, h1 * 0.5), vec2(hw, h1 * 0.5)), length(p - vec2(0.0, h1)) - hw * 0.8);
    } else if (kind == 4) {
        // a slanted roof
        float top = h - hw * 0.7 * (0.5 + 0.5 * p.x / hw) * (seed > 0.5 ? 1.0 : -1.0) - hw * 0.35 * (seed > 0.5 ? -1.0 : 1.0);
        d = max(abs(p.x) - hw, max(-p.y, p.y - top));
    } else if (kind == 5) {
        // stepped twins: a tall middle, lower shoulders
        d = min(sdBox(p - vec2(0.0, h * 0.5), vec2(hw * 0.45, h * 0.5)),
                sdBox(p - vec2(0.0, h * 0.36), vec2(hw, h * 0.36)));
    }
    return d;
}
void main() {
    float hw = vA.z, h = vA.w;
    vec2 p = vW - vA.xy;
    int kind = int(vB.x + 0.5);
    float seed = vB.y;
    float paint = vB.z;
    float front = vD.x;
    vec2 nw = vW * 0.9 + seed * 37.0;
    // a ragged, bleeding edge
    float d = shape(p, hw, h, kind, fract(seed * 7.3));
    float topY = vA.y + h;
    // toward its top the wash grows wetter and more ragged, then dissolves into the night
    float wet = smoothstep(topY - 3.5, topY + 0.5, vW.y);
    d += (fbm3(nw * 0.9) - 0.5) * (0.22 + 0.5 * wet) + (vnoise(nw * 5.0) - 0.5) * (0.05 + 0.08 * wet);
    float cov = smoothstep(uAA + 0.12 * wet, -uAA - 0.12 * wet, d);
    // wet bleed beyond the edge: a soft feather of the wash
    float feather = exp(-max(d, 0.0) / 0.22) * (1.0 - cov) * 0.35;
    // the top fades into the night
    float fade = mix(0.0, 1.0, smoothstep(topY + 0.3, topY - 3.2 - 0.25 * h, vW.y + (fbm3(nw * 0.6 + 7.0) - 0.5) * 1.6));
    // painted in from the foot up, a wet front with a darker tide
    float front_y = vA.y - 0.5 + (h + 4.0) * paint;
    float pn = (fbm3(nw * 1.3 + 4.0) - 0.5) * 0.9;
    float reveal = smoothstep(front_y + 0.25, front_y - 0.35, vW.y + pn);
    float tide = exp(-abs(vW.y + pn - front_y + 0.1) / 0.18) * (1.0 - step(0.999, paint));
    float a = (cov + feather) * fade * reveal * vB.w;
    if (a <= 0.002) discard;
    // the wash: cloudy, blooms, granulation, a darker dried rim
    float big = fbm(nw * 0.45);
    float dens = 0.7 + 0.6 * (big - 0.5);
    float bl = fbm3(nw * 0.8 + 11.0);
    float bloomIn = smoothstep(0.6, 0.7, bl);
    dens *= 1.0 - 0.3 * bloomIn;
    dens += 0.25 * exp(-abs(bl - 0.62) / 0.02) * (1.0 - bloomIn);
    dens += 0.45 * exp(min(d, 0.0) / 0.12) * cov;
    dens += 0.5 * tide;
    dens *= 0.88 + 0.24 * vnoise(nw * 14.0);
    // the corner where the section and the world are written stays quiet (fainter, no windows)
    bool quiet = vW.x < uView.x - uView.z + 6.2 && vW.y < uView.y - uView.w + 4.2;
    // its color: the spectrum at its place on the screen, of the song's phase it was painted in, dark
    float u = (vW.x / uView.z) * 0.5 + 0.5;
    vec3 sp = mix(spectrum(u + (big - 0.5) * 0.08, vC.x), spectrum(u + (big - 0.5) * 0.08, vC.y), vC.z);
    // dark tones of it: deepened (dark yellows turn to warm browns, not olive)
    sp = sp * sp * 1.25 + sp * 0.05;
    float lvl = mix(0.042, 0.066, front) * (1.0 + 0.45 * uRich);
    // (the drop draws the paint off: what is left sinks in it, a wet line at its surface; above, only its shape)
    float y1 = vA.y - 1.5 + (h + 2.6) * vD.z + (big - 0.5) * 1.5;
    float gone = smoothstep(-0.5, 0.5, vW.y - y1) * step(vD.z, 0.999);
    vec3 col = mix(uGhost * (1.0 - 0.8 * gone) * (0.75 + 0.5 * big), sp * lvl, vC.w * (1.0 - 0.9 * gone));
    col += spectrum(u, vC.y) * mix(0.3, 1.0, vC.w) * 0.05 * exp(-abs(vW.y - y1) / 0.22) * step(vD.z, 0.999);
    if (quiet) a *= 0.7;
    col *= 0.35 + 0.95 * dens;
    // a quad: the spectrum washes over the city, luminous
    if (uWash > 0.001) {
        vec3 dc = spectrum(u + (big - 0.5) * 0.1, uPhi) * (0.2 + 0.16 * front) * (0.6 + 0.5 * dens) * (0.8 + 0.4 * bloomIn);
        col = mix(col, dc, uWash * 0.85);
    }
    // windows: a grid on the body, a few lit; some come and go on the beat grid, eased
    float win = 0.0;
    if (vD.y > 0.5 && d < -0.15 && p.y > 0.35 && !quiet) {
        vec2 pitch = vec2(0.42, 0.6);
        vec2 g = (p - vec2(-hw, 0.35)) / pitch;
        vec2 id = floor(g), f = fract(g);
        vec2 wo = (vec2(hash12(id + 5.0), hash12(id + 9.0)) - 0.5) * 0.04;
        float r = sdBox((f - 0.5) * pitch - wo, vec2(0.055, 0.085)) - 0.02;
        r += (vnoise(vW * 18.0) - 0.5) * 0.03;
        float shapeW = 1.0 - smoothstep(-0.03, 0.03, r);
        float hs = hash12(id + seed * 113.0);
        float on = smoothstep(hs - 0.015, hs + 0.015, uWinStatic);
        float period = hs > 0.66 ? 4.0 : (hs > 0.33 ? 8.0 : 16.0);
        float off = hash12(id + seed * 51.0 + 3.0) * period;
        float tb = uBeat + off;
        float slot = floor(tb / period);
        float k = smoothstep(0.0, 1.2, tb - slot * period);
        float v0 = step(hash12(id + vec2(slot - 1.0, seed * 7.0)), uWinVar);
        float v1 = step(hash12(id + vec2(slot, seed * 7.0)), uWinVar);
        on = max(on, mix(v0, v1, k));
        float kickW = step(0.9, hash12(id + seed * 3.0 + 9.0)) * uKick;
        win = shapeW * clamp(on + kickW * 0.8, 0.0, 1.2) * smoothstep(0.85, 1.0, paint) * smoothstep(topY - 0.4, topY - 1.6, vW.y);
    }
    vec3 wc = mix(vec3(1.0, 0.72, 0.38), sp, 0.22) * uWinGlow * (0.7 + 0.6 * hash12(floor(p * 3.0) + seed));
    col = mix(col, wc, win * 0.85 * a);
    float A = clamp(a + win * 0.3 * a, 0.0, 1.0);
    frag = vec4(col * A, A);
}
)";

// ---------------------------------------------------------------- the well (full screen)
inline const char* VEIL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform vec3 uSkyLow, uLine;
uniform float uAA, uLineA;
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    // a dark veil over the city behind the board (soft-edged)
    float d = sdBox(w, vec2(5.1, 10.1)) - 0.25;
    float veil = 0.82 * (1.0 - smoothstep(-0.2, 0.7, d));
    vec3 c = uSkyLow * 0.6;
    float a = veil;
    // two faint posts fading upward and a floor line
    float post = abs(abs(w.x) - 5.2) - 0.012;
    float pa = (1.0 - smoothstep(-uAA, uAA, post)) * step(-10.2, w.y) * smoothstep(10.2, -6.0, w.y);
    float floorL = abs(w.y + 10.2) - 0.012;
    float fa = (1.0 - smoothstep(-uAA, uAA, floorL)) * step(abs(w.x), 5.212);
    float l = max(pa, fa) * uLineA;
    c = mix(c, uLine, l);
    a = max(a, l);
    frag = vec4(c * a, a);
}
)";

// ---------------------------------------------------------------- the pieces (instanced per cell)
// a: x, y (cell center), half (board units), mask. b: noise origin x, y, seed, phase.
// c: x offset of the color (previews), brightness, alpha, kind (0 wash, 1 ghost, 2 lifting, 3 running).
// d: progress (lift / run), hue jitter, -, -.
inline const char* PIECE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA;
layout(location = 2) in vec4 aB;
layout(location = 3) in vec4 aC;
layout(location = 4) in vec4 aD;
uniform mat4 uVP;
out vec2 vLocal;   // cell units, the cell spans -0.5 .. 0.5
out vec2 vWorld;
flat out vec4 vA, vB, vC, vD;
void main() {
    float down = aC.w > 2.5 ? 3.2 * clamp(aD.x * 1.5, 0.0, 1.0) : 0.0;
    vec2 lo = vec2(-0.56, -0.56 - down), hi = vec2(0.56, 0.56);
    vec2 l = mix(lo, hi, aPos * 0.5 + 0.5);
    vLocal = l;
    vec2 wp = aA.xy + l * 2.0 * aA.z;
    vWorld = wp;
    vA = aA; vB = aB; vC = aC; vD = aD;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";

// One piece's outline: its own cells merge into one shape with round outer corners and filleted inner ones, a gap
// parts it from the others (mask bits: left right down up, down-left down-right up-left up-right). Exact enough
// within the cell (the fillets are shared with the neighbours, so no seam shows inside a piece).
inline const char* SHAPE_GLSL = R"(
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
float unionRound(float a, float b, float r) {
    vec2 u = max(vec2(r - a, r - b), vec2(0.0));
    return max(r, min(a, b)) - length(u);
}
const float GAP = 0.065, RO = 0.24, RI = 0.11;
float shapeSdf(vec2 p, int m) {
    vec2 q = abs(p);
    bool hx = p.x < 0.0 ? has(m, 0) : has(m, 1);
    bool vy = p.y < 0.0 ? has(m, 2) : has(m, 3);
    int db = p.x < 0.0 ? (p.y < 0.0 ? 4 : 6) : (p.y < 0.0 ? 5 : 7);
    bool dg = has(m, db);
    float c = 0.5 - GAP;
    if (!hx && !vy) { vec2 k = q - (c - RO); return length(max(k, 0.0)) + min(max(k.x, k.y), 0.0) - RO; }
    if (hx && !vy) return dg ? unionRound(q.y - c, 0.5 + GAP - q.x, RI) : q.y - c;
    if (!hx && vy) return dg ? unionRound(q.x - c, 0.5 + GAP - q.y, RI) : q.x - c;
    if (dg) return -0.6;
    return unionRound(q.x - c, q.y - c, RI);
}
bool ownCell(vec2 p, int m) {
    if (p.x < -0.5 && has(m, 0)) return false;
    if (p.x > 0.501 && has(m, 1)) return false;
    if (p.y < -0.5 && has(m, 2)) return false;
    if (p.y > 0.501 && has(m, 3)) return false;
    return true;
}
)";

inline const char* PIECE_FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vWorld;
flat in vec4 vA, vB, vC, vD;
out vec4 frag;
uniform float uGlow;
uniform vec3 uDrop[7];       // the pieces' colors in the drop (vD.z the type, vD.w how far)
uniform vec3 uLitL, uLitR;   // the drop's light, from the left, from the right
void main() {
    int m = int(vA.w + 0.5);
    vec2 p = vLocal;
    int kind = int(vC.w + 0.5);
    if (!ownCell(p, m)) discard;
    float aa = max(length(fwidth(p)) * 0.8, 1e-4);
    vec2 nw = vB.xy + vec2(p.x, p.y);   // the piece's own wash, continuous across its cells
    float seed = vB.z;
    float u = (vWorld.x + vC.x + 5.0) / 10.0;
    float d = shapeSdf(p, m);
    // a slightly ragged edge
    d += (fbm3(nw * 2.1 + seed) - 0.5) * 0.05 + (vnoise(nw * 11.0 + seed) - 0.5) * 0.014;
    float run = kind == 3 ? vD.x : 0.0;
    if (kind == 3 && p.y < 0.0) {
        // running down: drips under the cell, thin runs ending in a bead
        for (int i = 0; i < 3; i++) {
            float hx = fract(sin(seed * 12.9 + float(i) * 78.2 + vB.x * 3.1) * 43758.5);
            float xd = -0.34 + 0.68 * hx;
            float len = run * (0.6 + 2.2 * fract(hx * 7.13));
            float w = 0.05 + 0.05 * fract(hx * 3.7);
            float yy = clamp(p.y, -0.42 - len, -0.3);
            float cap = length(vec2(p.x - xd, p.y - yy)) - w;
            float bead = length(vec2(p.x - xd, p.y + 0.42 + len)) - w * 1.6;
            d = min(d, min(cap, bead));
        }
    }
    if (kind == 1) {
        // the ghost: the piece's outline, a thin line of its color
        float l = 1.0 - smoothstep(0.0, aa * 1.5, abs(d + 0.02) - 0.012);
        vec3 gc = mix(spectrum(u, vB.w), uDrop[int(vD.z + 0.5)], vD.w) * 0.55;
        float a = l * 0.55 * vC.z;
        if (a <= 0.002) discard;
        frag = vec4(gc * a, a);
        return;
    }
    float cov = 1.0 - smoothstep(-aa, aa, d);
    if (cov <= 0.002) discard;
    float inside = max(-d, 0.0);
    // the wash: large cloudy blotches, wet-in-wet blooms with darker ragged fringes, granulation, a dried rim
    float big = fbm(nw * 0.5 + seed * 7.1);
    float mid = fbm3(nw * 1.4 + seed * 3.3 + 2.0);
    float dens = 0.5 + 1.1 * (big - 0.5) + 0.45 * (mid - 0.5);
    float bl = fbm3(nw * 0.95 + seed * 5.7 + 11.0);
    float bloomIn = smoothstep(0.58, 0.64, bl);
    float fringe = exp(-abs(bl - 0.59) / 0.012) * (1.0 - bloomIn);
    dens = mix(dens, dens * 0.35 - 0.05, bloomIn);
    dens += 0.35 * fringe;
    float rim = exp(-inside / 0.06);
    dens += 0.75 * rim + 0.2 * exp(-inside / 0.18);
    // pigment pooled toward the bottom of the shape
    dens += 0.08 * clamp(-p.y, -0.5, 0.5);
    float gran = vnoise(nw * 19.0 + seed) * 0.55 + vnoise(nw * 41.0 + seed * 2.0) * 0.45;
    dens += (gran - 0.5) * (0.18 + 0.25 * clamp(dens, 0.0, 1.0));
    dens = clamp(dens, -0.1, 1.5);
    // the color: the spectrum where it is, a little separated in the wash (wet-in-wet), the piece's own nuance
    float ju = u + vD.y + (mid - 0.5) * 0.1 + (big - 0.5) * 0.06;
    vec3 c = spectrum(ju, vB.w);
    float wet = 0.0;
    if (vD.w > 0.0) { // the drop: another pigment let into the wash, spreading from its wettest places, a brighter fringe at its front
        float f = 0.5 + 1.5 * (mid - 0.5) + 0.6 * (big - 0.5) - 0.35 * rim, at = vD.w * 1.35 - 0.15;
        vec3 o = uDrop[int(vD.z + 0.5)];
        o *= mix(vec3(1.0), o / max(max(o.r, o.g), max(o.b, 1e-3)), 0.5 * (big - 0.35));
        c = mix(c, o, vD.w >= 1.0 ? 1.0 : smoothstep(0.10, -0.02, f - at));
        wet = vD.w >= 1.0 ? 0.0 : exp(-pow((f - at) / 0.07, 2.0));
    }
    // the deep blues and violets are far darker than the greens at the same strength: lifted to a light of their own
    // (brighter, then a little paler), so every piece reads on the night
    float Lc = max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-3);
    float lack = clamp(1.0 - Lc / 0.24, 0.0, 1.0);
    c *= 1.0 + 0.7 * lack;
    c += (0.05 + 0.5 * max(max(c.r, c.g), c.b)) * 0.3 * lack;
    // luminous where the pigment is thin, deep and saturated where it pooled (never toward grey)
    float k = clamp(dens / 1.2, 0.0, 1.0);
    float lum = mix(1.45, 0.42 + 0.2 * lack, pow(k, 0.85));
    vec3 deep = c * c * 1.15;   // pooled pigment: deeper and more saturated
    vec3 col = mix(c * lum, deep * lum * 1.6, k * 0.5);
    float L = dot(c, vec3(0.2126, 0.7152, 0.0722));
    col = mix(col, (c * 0.8 + vec3(L) * 0.35) * 1.5, 0.12 * bloomIn * (1.0 - rim));
    col = col * vC.y * (1.0 + 0.8 * wet);
    float a = cov * vC.z;
    if (kind == 2) {
        // lifting: the pigment dissolves, the thinnest first, while it rises away as wisps
        float t = vD.x;
        float g = fbm3(nw * 1.7 + seed * 3.1) * 0.7 + vnoise(nw * 6.0 + seed) * 0.3;
        a *= smoothstep(t * 1.25 - 0.18, t * 1.25 + 0.02, g) * (1.0 - t * t);
        col *= 1.0 + 0.4 * t;
    }
    if (kind == 3) a *= 1.0 - smoothstep(0.35, 1.0, run);
    if (a <= 0.002) discard;
    col *= uGlow;
    if (uLitL.r + uLitL.g + uLitL.b + uLitR.r + uLitR.g + uLitR.b > 0.0) {
        // the drop's light catches on the edges that face it, and thinly through the wash, less across the well
        vec2 g = vec2(shapeSdf(p + vec2(0.02, 0.0), m) - shapeSdf(p - vec2(0.02, 0.0), m), 0.0) / 0.04;
        float e = exp(-inside / 0.09), x = clamp((vWorld.x + vC.x) * 0.1 + 0.5, 0.0, 1.0);
        col += uLitL * (e * max(-g.x, 0.0) * 1.1 + 0.10) * (1.0 - 0.6 * x) + uLitR * (e * max(g.x, 0.0) * 1.1 + 0.10) * (0.4 + 0.6 * x);
    }
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- pigment in the air
// a: x, y, radius, rotation. b: u, phase, alpha, stretch. c: seed, its type, how far it has the drop's color, -.
inline const char* WISP_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA;
layout(location = 2) in vec4 aB;
layout(location = 3) in vec4 aC;
uniform mat4 uVP;
out vec2 vL;
flat out vec4 vA, vB, vC;
void main() {
    vec2 l = aPos * vec2(aA.z * aB.w, aA.z);
    float c = cos(aA.w), s = sin(aA.w);
    vec2 wp = aA.xy + vec2(c * l.x - s * l.y, s * l.x + c * l.y);
    vL = aPos;
    vA = aA; vB = aB; vC = aC;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* WISP_FS = R"(#version 330 core
in vec2 vL;
flat in vec4 vA, vB, vC;
out vec4 frag;
uniform vec3 uDrop[7];
void main() {
    float seed = vC.x;
    float n = fbm3(vL * 1.6 + seed * 17.0);
    float r = length(vL) + (n - 0.5) * 0.55;
    float body = 1.0 - smoothstep(0.25, 0.95, r);
    float edge = exp(-abs(r - 0.7) / 0.06) * 0.35;
    float a = (body * (0.55 + 0.6 * n) + edge * body) * vB.z;
    if (a <= 0.002) discard;
    vec3 c = mix(spectrum(vB.x + (n - 0.5) * 0.08, vB.y), uDrop[int(vC.y + 0.5)], vC.z) * (0.5 + 0.45 * n);
    frag = vec4(c * a, a);
}
)";

// ---------------------------------------------------------------- the drop's strokes (ribbons in space), their threads
// (the two fragment shaders after STROKE_COMMON)
inline const char* STROKE_COMMON = R"(
uniform vec4 uView;          // center, half extents (board units)
uniform float uIn, uGain, uPhi, uSeed;
uniform vec4 uBox[20];       // the lettering's and the previews' boxes (board units), to keep readable
uniform int uBoxes;
// the variant's spectrum gone through back and forth (any u: never a jump at its ends)
vec3 spec(float u) { return spectrum(1.0 - abs(mod(u, 2.0) - 1.0), uPhi); }
// the pieces' own wash, on anything: cloudy blotches (big, mid), wet-in-wet blooms with a darker fringe (bl), grain,
// a rim dried darker `inside` from the edge (in units of the wash)
float washDens(float big, float mid, float bl, float gran, float inside, out float bloomIn) {
    float dens = 0.5 + 1.1 * (big - 0.5) + 0.45 * (mid - 0.5);
    bloomIn = smoothstep(0.58, 0.64, bl);
    dens = mix(dens, dens * 0.35 - 0.05, bloomIn);
    dens += 0.35 * exp(-abs(bl - 0.59) / 0.012) * (1.0 - bloomIn);
    dens += 0.75 * exp(-inside / 0.06) + 0.2 * exp(-inside / 0.18);
    dens += (gran - 0.5) * (0.18 + 0.25 * clamp(dens, 0.0, 1.0));
    return clamp(dens, -0.1, 1.5);
}
vec3 lifted(vec3 c, out float lack) {
    float Lc = max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-3);
    lack = clamp(1.0 - Lc / 0.24, 0.0, 1.0);
    c *= 1.0 + 0.7 * lack;
    return c + (0.05 + 0.5 * max(max(c.r, c.g), c.b)) * 0.3 * lack;
}
vec3 paint(vec3 c, float dens, float bloomIn) {
    float lack;
    c = lifted(c, lack);
    float k = clamp(dens / 1.2, 0.0, 1.0);
    float lum = mix(1.45, 0.42 + 0.2 * lack, pow(k, 0.85));
    vec3 col = mix(c * lum, c * c * 1.15 * lum * 1.6, k * 0.5);
    float L = dot(c, vec3(0.2126, 0.7152, 0.0722));
    return mix(col, (c * 0.8 + vec3(L) * 0.35) * 1.5, 0.12 * bloomIn);
}
// how much of a stroke shows at w: 1 in the open, less round the lettering and the previews, little in the well
float quiet(vec2 w) {
    float d = 99.0;
    for (int i = 0; i < uBoxes; i++) d = min(d, sdBox(w - uBox[i].xy, uBox[i].zw));
    float k = mix(0.11, 1.0, smoothstep(0.05, 2.6, d));
    return k * mix(0.2, 1.0, smoothstep(-0.2, 0.7, sdBox(w, vec2(5.1, 10.1)) - 0.25));
}
// the arrival: a wet front bursting out from behind the well in a tenth of a second
float shown(vec2 w) {
    float n = fbm3(w * 0.45 + uSeed);
    float r = length(w - uView.xy) + (n - 0.5) * 5.0;
    float f = uIn * 30.0;
    return smoothstep(f, f - 2.5, r);
}
)";
inline const char* STROKE_VS = R"(#version 330 core
layout(location = 0) in vec4 aPos;   // board units, z toward the eye; its place along the stroke
layout(location = 1) in vec4 aTex;   // across (-1..1), length so far, seed, width
layout(location = 2) in vec4 aInk;   // color, head (how far it is drawn), dry (0..1), light on it
uniform vec4 uView;
uniform float uDist;
out vec4 vTex;
out vec2 vW;
flat out vec4 vInk;
out float vS;
out float vLight;
out float vZ;
void main() {
    vTex = aTex;
    vInk = vec4(aInk.xyz, 0.0);
    vLight = aInk.w;
    vS = aPos.w;
    float k = uDist - aPos.z;
    vZ = aPos.z;
    vW = uView.xy + (aPos.xy - uView.xy) * uDist / max(k, 0.01);
    gl_Position = vec4((aPos.xy - uView.xy) / uView.zw * uDist, 0.0, k);
}
)";
inline const char* STROKE_FS = R"(
in vec4 vTex;
in vec2 vW;
flat in vec4 vInk;
in float vS, vLight, vZ;
out vec4 frag;
uniform float uTail;         // the paint gone from its start (the one that falls to the street, going home)
void main() {
    float v = vTex.x, l = vTex.y, seed = vTex.z, wd = vTex.w;
    // the bristles: fine lines along the stroke, some of them running dry toward its end
    float br = vnoise(vec2(v * 35.0 + seed * 90.0, l * 0.22)) * 0.6 + vnoise(vec2(v * 82.0 + seed * 50.0, l * 0.5)) * 0.4;
    float edge = (fbm3(vec2(l * 0.5, seed * 40.0 + sign(v) * 9.0)) - 0.5) * 0.5 + (br - 0.5) * 0.12;
    v *= 1.35;                                                   // (the ribbon is cut wider: its shadow)
    float in0 = (1.0 - abs(v) + edge * 0.4 - 0.06);
    float aa = fwidth(v) * 1.2 + 0.006;
    float cov = smoothstep(-aa, aa, in0);
    // its head: the bristles' ragged tips; its tail; dry brush there
    float n = br * 1.6 + fbm3(vec2(v * 3.0 + seed * 20.0, l * 0.4)) * 1.2;
    float head = (vInk.y - vS) * 60.0 - n * 2.5;
    cov *= smoothstep(-0.2, 0.2, head) * smoothstep(0.0, 0.05, vS - uTail - 0.035 * n);
    float dryB = smoothstep(0.62, 1.0, vS) * 0.75 + smoothstep(0.12, 0.0, vS) * 0.5 + vInk.z * 1.25;
    cov *= smoothstep(dryB - 0.12, dryB + 0.1, br * 0.75 + 0.35 * (1.0 - abs(v)) + 0.14);
    // the shadow it throws on the paint under it
    float sh = 0.75 * smoothstep(-0.34, 0.05, in0) * smoothstep(-2.0, 2.0, head) * smoothstep(0.0, 0.08, vS - uTail) * (1.0 - smoothstep(0.3, 0.8, dryB)) * smoothstep(17.0, 12.0, vZ) * shown(vW);
    if (cov + sh <= 0.003) discard;
    vec2 nw = vec2(l * 0.55, v * wd * 0.8) + seed * 77.0;
    float bi;
    float d = washDens(fbm(nw * 0.6), 0.5 * br + 0.5 * fbm3(nw * 1.4 + 2.0), fbm3(nw * 0.8 + 11.0), vnoise(nw * 19.0), in0 * wd * 0.35, bi);
    d += (br - 0.5) * 0.7;
    float u = (vW.x / uView.z) * 0.5 + 0.5;
    vec3 c = paint(spec(vInk.x + (u - 0.5) * 0.35 + v * 0.06), clamp(d, 0.0, 1.5), bi) * vLight;
    c *= exp(min(vZ, 0.0) * 0.022);                              // paler and darker far off in the night
    float a = shown(vW) * cov * 0.96 * smoothstep(17.0, 12.0, vZ);
    c *= uGain * quiet(vW);
    frag = vec4(c * a, a + sh * (1.0 - a));
}
)";
// a thread of paint between a tower and a stroke's path: fine, dark like its tower at the foot, the stroke's color at the
// other end. aPos: x, y, along it (0 the tower .. 1 the stroke), across; aTex: the tower's color, phase, the stroke's
// color, how much color the tower has; aInk: the way to its tips, a random, its length so far.
inline const char* THREAD_VS = R"(#version 330 core
layout(location = 0) in vec4 aPos;
layout(location = 1) in vec4 aTex;
layout(location = 2) in vec4 aInk;
uniform vec4 uView;
out vec4 vP, vT, vI;
void main() {
    vP = aPos; vT = aTex; vI = aInk;
    gl_Position = vec4((aPos.xy - uView.xy) / uView.zw, 0.0, 1.0);
}
)";
inline const char* THREAD_FS = R"(
in vec4 vP, vT, vI;
out vec4 frag;
void main() {
    float hair = vnoise(vec2(vI.y * 90.0, vI.z * 1.3)) * 0.6 + vnoise(vec2(vP.w * 1.5 + vI.y * 40.0, vI.z * 4.0)) * 0.4;
    float a = (1.0 - smoothstep(0.35, 1.0, abs(vP.w))) * smoothstep(0.0, 0.22, vP.z) * vI.x * (0.55 + 0.45 * hair);
    a *= quiet(vP.xy) * 0.85;
    if (a <= 0.003) discard;
    float k = smoothstep(0.25, 0.95, vP.z);
    vec3 c = mix(spectrum(vT.x, vT.y) * mix(0.35, 1.0, vT.w), spec(vT.z), k);
    float lack;
    c = lifted(c, lack) * (0.10 + 0.45 * smoothstep(0.05, 0.9, vP.z)) * (0.75 + 0.5 * hair);
    frag = vec4(c * a, a);
}
)";

// ---------------------------------------------------------------- the glow
inline const char* DOWN_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSrc;
uniform vec2 uTexel;
uniform float uBlockCut;   // how much of the blocks' light is kept out of the glow (the scene's alpha is the stack)
void main() {
    vec4 s0 = texture(uSrc, vUv + uTexel * vec2(-1, -1)), s1 = texture(uSrc, vUv + uTexel * vec2(1, -1)),
         s2 = texture(uSrc, vUv + uTexel * vec2(-1, 1)), s3 = texture(uSrc, vUv + uTexel * vec2(1, 1));
    vec3 c = s0.rgb * (1.0 - uBlockCut * s0.a) + s1.rgb * (1.0 - uBlockCut * s1.a) +
             s2.rgb * (1.0 - uBlockCut * s2.a) + s3.rgb * (1.0 - uBlockCut * s3.a);
    c *= 0.25;
    frag = vec4(max(c - vec3(0.05), 0.0), 1.0);
}
)";
inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSrc;
uniform vec2 uDir;
void main() {
    const float w[5] = float[5](0.2270, 0.1945, 0.1216, 0.0541, 0.0162);
    vec4 c = texture(uSrc, vUv) * w[0];
    for (int i = 1; i < 5; i++) c += (texture(uSrc, vUv + uDir * float(i)) + texture(uSrc, vUv - uDir * float(i))) * w[i];
    frag = c;
}
)";

// ---------------------------------------------------------------- the frame
inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene, uBloom;
uniform float uBloomK, uSlow, uDim, uFade, uBridge;
uniform vec3 uBridgeCol, uBridgeInk;
void main() {
    vec4 s = texture(uScene, vUv);
    vec3 c = s.rgb + texture(uBloom, vUv).rgb * uBloomK;
    // slow motion: deep night, the colors drained
    float g = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(c, mix(vec3(g), c, 0.35) * vec3(0.7, 0.78, 1.0) * 0.8, uSlow);
    // a soft knee: the glowing washes never burn to white
    c = c / (1.0 + 0.3 * max(max(c.r, c.g), c.b));
    // a soft vignette
    vec2 v = vUv - 0.5;
    c *= 1.0 - 0.28 * dot(v, v) * 2.0;
    c = mix(c, mix(uBridgeCol, uBridgeInk, clamp(s.a, 0.0, 1.0)), uBridge);
    c *= (1.0 - uDim * 0.5) * uFade;
    c = pow(max(c, vec3(0.0)), vec3(1.0 / 2.2));
    c += (fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

// ---------------------------------------------------------------- the HUD (pixels)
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

// Builds a fragment shader with the common functions (and the piece outline) inserted after the version line.
inline std::string withCommon(const char* src, bool shape = false) {
    std::string s(src);
    const size_t nl = s.find('\n');
    return s.substr(0, nl + 1) + COMMON + (shape ? SHAPE_GLSL : "") + s.substr(nl + 1);
}

} // namespace neon_shaders
