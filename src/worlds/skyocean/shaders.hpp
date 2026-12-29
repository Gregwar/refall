#pragma once
// CELESTIAL OCEAN's shaders. Strings under 16 KB each (MSVC's limit).
namespace skyocean_shaders {

// Value noise, its hash baked (ugl::Lattice).
inline const char* HASH_GLSL = R"(
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
)";
inline const char* NOISE_GLSL = R"(
float sq(float x) { return x * x; }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 c = corners(i);
    return mix(mix(c.x, c.y, f.x), mix(c.z, c.w, f.x), f.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = mat2(0.8, -0.6, 0.6, 0.8) * p * 2.03 + 1.7; a *= 0.5; }
    return s / 0.9375;
}
)";

// ---- The scene. SCENE_HEAD: what the sky and the sea share.
inline const char* SCENE_HEAD = R"(#version 330 core
out vec4 frag;
uniform vec4 uView;    // the view's center and half size, board units
uniform vec3 uA[7];    // the place's colors (Place::colors)
uniform vec4 uWorld;   // the lit world: its center, its radius, how much air it has
uniform vec3 uSunward; // from it to its sun
uniform float uHorizon, uFocal, uEyeY; // the horizon's height on the board, the view's depth, the eye over the water
uniform float uTime, uPx, uColumn;     // uPx: a pixel's size; uColumn: the HUD columns' centers (+-)
uniform float uIn;     // the scene's setup: 0 not there yet .. 1
uniform float uSlowed; // slow motion
// ---- The drops' (skyocean.hpp, OceanScene), 0 out of them.
uniform float uMirror; // the water a still mirror
uniform float uArch;   // the Milky Way's arch over the well
uniform float uRelief; // how much of the world's ground shows
uniform vec3 uTurn;    // the stars' turn, and where it has brought them
vec3 mixg(vec3 a, vec3 b, float t) { vec3 c = mix(sqrt(a), sqrt(b), clamp(t, 0.0, 1.0)); return c * c; }
float ease(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }
void put(vec3 c) { // a fine grain: no band in the long gradients
    float g = hash(gl_FragCoord.xy + fract(uTime) * 61.0) + hash(gl_FragCoord.yx + 17.0 + fract(uTime) * 37.0) - 1.0;
    frag = vec4(max(c + sqrt(max(c, 0.0004)) * g * 0.011, 0.0), 1.0);
}
)";
// Space, in the board's units, its foot (the horizon) at -6.7 wherever that is on the board: its depth and gas, the stars,
// the world.
inline const char* SPACE_GLSL = R"(// one distance of stars: `s` to a cell, one cell in `rare` lit; round
float stars(vec2 q, float s, float rare, float size, float k) {
    vec2 g = q * s, i = floor(g), f = fract(g) - 0.5;
    float h = hash(i + k);
    if (h < rare) return 0.0;
    float m = (h - rare) / (1.0 - rare);
    vec2 o = f - (vec2(hash(i + k + 11.0), hash(i + k + 23.0)) - 0.5) * 0.5;
    float d = length(o) / s, w = max(size * (0.45 + 0.9 * m * m), uPx * 0.62);
    float tw = 0.82 + 0.18 * sin(uTime * (0.5 + 1.6 * m) + h * 80.0);
    return exp(-d * d / (w * w)) * (0.35 + 0.95 * m * m) * tw * min(1.0, size * (0.45 + 0.9 * m * m) / (uPx * 0.62) + 0.35);
}
vec2 calm_ = vec2(0.0); // (on stirred water: from the sky's point there to the world's, which is stirred less)
vec3 space(vec2 p, float quiet, float sharp) {
    float ct = cos(uTurn.x), st = sin(uTurn.x);
    vec2 q = mat2(ct, -st, st, ct) * p + uTurn.yz;
    vec3 col = mixg(uA[0], uA[1], ease(-10.0, 4.5, p.y));
    float gas = fbm(q * 0.075 + 4.0), dust = fbm(q * 0.16 + 11.0);
    col += uA[2] * smoothstep(0.42, 0.80, gas) * (0.30 + 0.70 * smoothstep(0.35, 0.65, dust)) * 0.34 * (1.0 - 0.6 * uArch);
    float more = 0.0;
    if (uArch > 0.0) {
        // the Milky Way: an arch from one end of the horizon to the other, clear of the columns; its mirror closes the ring
        vec2 a = (p + vec2(0.0, 6.7)) / vec2(uColumn + 7.2, 14.2);
        float grain = fbm(q * 0.42 + 2.0), e = length(a) - 1.0 + (dust - 0.5) * 0.16;
        float band = exp(-e * e * 60.0), core = exp(-e * e * 420.0), lane = smoothstep(0.42, 0.62, fbm(q * 0.5 + 31.0)) * core;
        more = band * uArch;
        col += (mixg(uA[2], uA[5], 0.45) * band * (0.10 + 0.55 * grain * grain) + mixg(uA[5], uA[6], 0.3) * core * grain * 0.30) * (1.0 - 0.75 * lane) * uArch * (0.35 + 0.65 * quiet);
    }
    float s = stars(q, 0.40, 0.80, 0.078, 1.0) * 1.5 + stars(q, 0.80, 0.74 - 0.10 * uMirror, 0.046, 5.0) + stars(q, 1.6, 0.62 - 0.25 * more, 0.026, 9.0) * (0.7 + 0.8 * more);
    s *= quiet * smoothstep(-6.5 - 0.3 * uMirror, mix(-4.1, -6.3, uMirror), p.y) * uIn;
    vec3 star = mix(uA[6], uA[5], 0.35) * s * (1.25 + 0.6 * uSlowed + 0.5 * uMirror);
    // ---- the world, by its lit edge
    vec2 w = (p + calm_ - uWorld.xy) / uWorld.z;
    float r = length(w), in_ = clamp((1.0 - r) * uWorld.z / uPx * sharp + 0.5, 0.0, 1.0);
    vec3 n = vec3(w, sqrt(max(1.0 - r * r, 0.0)));
    float ground = 0.0, tone = 1.0;
    if (uRelief > 0.0 && r < 1.0) {
        // seen from so near: the seas and hills of a moon, or a giant's belts of cloud
        vec2 g = w * (1.0 + 0.5 * r * r);
        float m = fbm(g * 2.3 + 7.0), f = fbm(g * 9.0 + 3.0);
        tone = uWorld.w > 0.9 ? 0.72 + 0.42 * smoothstep(0.25, 0.75, 0.5 + 0.5 * sin(g.y * 21.0 + g.x * 3.0 + 5.0 * m) + 0.4 * (f - 0.5)) : mix(0.62, 1.05, smoothstep(0.36, 0.60, m)) * (0.88 + 0.24 * f);
        ground = uWorld.w > 0.9 ? (m - 0.5) * 0.10 : (f - 0.5) * 0.34 + (m - 0.5) * 0.12;
        tone = mix(1.0, tone, uRelief);
        ground *= uRelief;
    }
    float to = dot(n, uSunward), lit = smoothstep(0.0, 0.26, to + ground * smoothstep(0.55, 0.0, to));
    float face = max(dot(normalize(w + 1e-4), normalize(uSunward.xy)), 0.0);
    float at = (abs(p.x) - uColumn) / 2.7;
    lit *= 1.0 - 0.78 * uRelief * exp(-at * at) * sharp; // (so near, it stands behind the columns' lettering)
    vec3 body = mixg(uA[1], uA[4], 0.05 * n.z * tone) + mixg(uA[5], uA[6], 0.15 + 0.7 * lit) * lit * 0.96 * tone;
    body = mix(body, uA[5], uWorld.w * 0.25 * mix(face, face * face * face, uRelief) * exp((r - 1.0) * uWorld.z * 0.9));
    col += star * (1.0 - in_);
    col = mix(col, body, in_ * uIn);
    // (its air: a thin light outside it, on the lit side)
    col += mix(uA[4], uA[5], 0.5) * (0.10 + 0.32 * uWorld.w) * face * face * exp(-max(r - 1.0, 0.0) * uWorld.z * 1.1) * (1.0 - in_) * uIn;
    return col;
}
)";
inline const char* SKY_FS = R"(in vec2 vUv;
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw, q = p - vec2(0.0, uHorizon + 6.7);
    // calm behind the columns' lines and the song's title
    float quiet = 1.0 - 0.62 * (1.0 - smoothstep(uColumn + 1.6, uColumn + 3.4, abs(p.x)));
    quiet *= 1.0 - 0.8 * smoothstep(0.9, 0.0, max(p.x - uView.x + uView.z - 8.4, uView.y + uView.w - 2.4 - p.y));
    vec3 col = space(q, quiet, 1.0);
    // the air over the far water
    col = mixg(col, uA[0], 0.55 * exp(-max(q.y + 6.7, 0.0) * 0.9) * (1.0 - 0.8 * uMirror));
    put(col);
}
)";
inline const char* SEA_VS = R"(#version 330 core
layout(location = 0) in vec2 aQ; // -1..1 across, 0 near .. 1 far
uniform vec4 uView;
uniform float uHorizon, uFocal, uEyeY, uClock, uSea, uTravel, uTide, uIn;
centroid out vec3 vW;   // where it is
centroid out vec2 vM;   // the water's own place (what the ripples hold to)
centroid out vec3 vN;
float h1(float n) { return fract(sin(n * 91.7 + 3.1) * 43758.5453); }
float noise1(float x) { float i = floor(x), f = x - i; f = f * f * (3.0 - 2.0 * f); return mix(h1(i), h1(i + 1.0), f); }
const int N = 9;
// a train: its way, its length, its height
vec4 train(int i) {
    if (i == 0) return vec4(0.30, 0.95, 46.0, 0.62);
    if (i == 1) return vec4(-0.34, 0.94, 31.0, 0.40);
    if (i == 2) return vec4(0.72, 0.69, 21.0, 0.27);
    if (i == 3) return vec4(-0.62, 0.78, 14.5, 0.185);
    if (i == 4) return vec4(0.12, 0.99, 10.2, 0.130);
    if (i == 5) return vec4(0.90, 0.43, 7.1, 0.085);
    if (i == 6) return vec4(-0.86, 0.51, 5.0, 0.064);
    if (i == 7) return vec4(0.48, 0.88, 3.4, 0.046);
    return vec4(-0.25, 0.97, 2.3, 0.031);
}
vec3 water(vec2 m) {
    vec3 p = vec3(m.x, 0.0, m.y);
    float d = max(-m.y, 0.1);
    vec2 o = m - vec2(0.0, uTravel); // (the water's own place, as we sail on)
    for (int i = 0; i < N; i++) {
        vec4 t = train(i);
        vec2 way = vec2(t.x, t.y);
        float k = 6.2831853 / t.z, a = t.w * uSea * smoothstep(0.05, 0.16, t.z / d);
        // (its groups: no two waves alike)
        a *= 0.55 + 0.9 * noise1(dot(o, vec2(-way.y, way.x)) * k * 0.13 + dot(o, way) * k * 0.05 - uClock * 0.05 + float(i) * 17.0);
        float f = dot(o, way) * k - sqrt(9.81 * k) * uClock + float(i) * 2.1;
        p.y += a * sin(f);
        p.xz += way * a * 0.92 * cos(f);
    }
    // (a crest near us stays under our eye: it would hide all the rest, and burst as it reached us)
    float over = p.y - 1.4;
    if (over > 0.0) p.y -= (over - over / (1.0 + 1.3 * over)) * (1.0 - smoothstep(16.0, 55.0, d));
    // (a tide: the whole sea higher towards the far)
    p.y += uTide * smoothstep(4.0, 70.0, d) * d * 0.045;
    return p;
}
void main() {
    float d = 1.6 * pow(1100.0 / 1.6, aQ.y);
    vec2 m = vec2(aQ.x * ((uView.z + 3.0) / uFocal * d * 1.12 + 4.0), -d); // (wider than the view: the waves carry its edges about)
    float e = max(0.10, d * 0.010);
    vec3 px = water(m + vec2(e, 0.0)) - water(m - vec2(e, 0.0)), pz = water(m + vec2(0.0, e)) - water(m - vec2(0.0, e));
    vec3 p = water(m);
    vN = normalize(cross(pz, px));
    vM = m - vec2(0.0, uTravel);
    p.y -= (1.0 - uIn) * 7.0;
    vW = p;
    // (the eye looks level: a point's place on the board)
    float z = max(-p.z, 0.05);
    vec2 b = vec2(p.x, p.y - uEyeY) * uFocal + vec2(0.0, uHorizon) * z;
    gl_Position = vec4((b - uView.xy * z) / uView.zw, z * (1.0 - 2.0 * 0.9 / z), z);
}
)";
inline const char* SEA_FS = R"(centroid in vec3 vW;
centroid in vec2 vM;
centroid in vec3 vN;
uniform float uClock, uSea, uDetail, uPath, uWind;
uniform vec4 uRing[4]; // the mirror's rings: how far out, how wide, how strong
float slow_ = 1.0; // (long ripples go slower to the eye)
// the fine waves: sharp crests, each bending the next; their slope, and that of what is too fine to be drawn
vec2 ripples(vec2 m, float foot, out float rough) {
    vec2 g = vec2(0.0);
    float turn = 0.32;
    float k = 1.5, a = 0.155;
    rough = 0.0;
    vec2 p = m;
    int n = uDetail > 0.5 ? 10 : 7;
    for (int i = 0; i < n; i++) {
        vec2 D = vec2(sin(turn), cos(turn));
        float x = dot(p, D) * k - sqrt(9.81 * k) * uClock * 0.62 * slow_ + float(i) * 1.7;
        float w = exp(sin(x) - 1.0), s = w * cos(x), keep = 1.0 - smoothstep(0.30, 1.1, k * foot);
        g += D * s * a * keep;
        rough += a * a * 0.16 * (1.0 - keep * keep);
        p -= D * s * a * 0.88 / k;
        turn = -turn * 1.07 + (i % 3 == 1 ? 0.28 : -0.12); // (from one side of the wind, then the other)
        k *= 1.42;
        a *= 0.90;
    }
    return g;
}
vec3 skyAt(vec3 r) { // what the water mirrors: the sky's depth and its gas
    vec2 p = vec2(r.x, max(r.y, 0.0)) / max(-r.z, 0.12) * uFocal + vec2(0.0, -6.7);
    // (brightest low down: the backs and the tops take it, the faces turned to us the dark overhead)
    vec3 c = mixg(uA[0] * 1.35 + uA[4] * 0.10 + uA[5] * 0.07, uA[1], smoothstep(-0.02, 0.50, r.y));
    float gas = fbm(p * 0.075 + 4.0);
    return c + uA[2] * smoothstep(0.42, 0.80, gas) * 0.22;
}
void main() {
    vec3 eye = vec3(0.0, uEyeY, 0.0), v = eye - vW;
    float dist = length(v);
    v /= dist;
    float foot = dist / uFocal * uPx * 0.62 / max(dot(v, normalize(vN)), 0.045); // (a pixel's length on the water)
    float rough;
    // (the wind is not the same everywhere)
    float wind = (0.55 + 0.55 * uSea) * 0.80 * (0.70 + 0.6 * vnoise(vM * 0.045 + uClock * 0.02)) * uWind;
    // (farther off, longer ripples of the same make: the water keeps its grain up to the horizon, on every slope)
    float lod = max(log2(dist / 16.0), 0.0), l0 = floor(lod), lf = smoothstep(0.25, 0.75, lod - l0), s0 = exp2(l0), r1;
    slow_ = 1.0 / sqrt(s0);
    vec2 g = ripples(vM / s0 + l0 * 19.7, foot / s0, rough);
    if (lf > 0.0) {
        slow_ = 1.0 / sqrt(s0 * 2.0);
        vec2 g1 = ripples(vM / (s0 * 2.0) + (l0 + 1.0) * 19.7, foot / (s0 * 2.0), r1);
        g = mix(g, g1, lf);
        rough = mix(rough, r1, lf);
    }
    g *= wind * (1.0 + 0.45 * smoothstep(14.0, 60.0, dist)); // (steeper to the eye, seen from so low)
    rough = rough * wind * wind + 0.0016;
    vec3 n0 = normalize(vN), n = normalize(n0 - vec3(g.x, 0.0, g.y) * n0.y);
    float c = dot(v, n);
    n = normalize(n + v * max(0.02 - c, 0.0));
    c = max(dot(v, n), 0.02);
    float F = 0.02 + 0.98 * pow(1.0 - c, 5.0) / (1.0 + 18.0 * sqrt(rough));
    vec3 r = reflect(-v, n);
    r.y = abs(r.y) + 0.02 + 0.5 * sqrt(rough);
    vec3 refl = skyAt(normalize(r));
    // ---- the lit world: the way its light goes on the water
    vec2 lp = uWorld.xy + normalize(uSunward.xy) * uWorld.z * 0.96;
    lp.x = clamp(lp.x, -uView.z * 0.92, uView.z * 0.92);
    vec3 L = normalize(vec3(lp.x * 0.86 / uFocal, 0.36, -1.0)); // (lower than it stands: its path comes to our feet)
    vec3 rl = reflect(-v, n);
    // small facets turned to it, and round them the faint sheen that gives every wave its shape; its path is drawn wide
    float sharp = 1.0 / (0.0022 + min(rough, 0.016) * 0.42), spread = mix(0.30, 0.80, uPath), away = abs(rl.x - L.x);
    vec3 rs = normalize(vec3(mix(rl.x, L.x, spread), rl.yz));
    float dim = exp(-away * away * 0.9), on = max(dot(rs, L), 0.0);
    float gl = pow(on, sharp) * min(sharp * 0.0105, 1.9) * (0.10 + 0.90 * dim);
    float wide = pow(on, 2.5) * 0.030 + pow(on, 12.0) * 0.055 + pow(on, 60.0) * 0.20;
    wide *= 0.30 + 0.70 * dim;
    vec3 glit = mixg(uA[5], uA[6], 0.4) * gl + mixg(uA[4], uA[5], 0.40) * wide * (0.35 + 0.65 * F);
    // the side away from it: the stars' own light, in the ripples turned to the open sky
    vec3 D = normalize(vec3(-L.x * 0.9, 0.42, -0.85));
    float dk = max(dot(normalize(vec3(mix(rl.x, D.x, 0.72), rl.yz)), D), 0.0);
    glit += mixg(uA[4], uA[5], 0.28) * (0.30 * pow(dk, 170.0) + 0.012 * pow(dk, 12.0)) * (1.0 - dim) * smoothstep(140.0, 40.0, dist) * (1.0 + 1.6 * uPath);
    // (a crest seen edge on is thinner than a pixel: it must not flash)
    glit *= smoothstep(0.0, 0.10, dot(v, n0));
    // (quieter under the corner's lines and the columns')
    vec2 b = gl_FragCoord.xy * uPx; // (from the view's corner)
    float corner = smoothstep(18.5, 13.5, b.x) * smoothstep(4.0, 2.6, b.y), col_ = smoothstep(uColumn - 6.0, uColumn - 7.4, abs(abs(b.x - uView.z) - uColumn));
    glit *= 1.0 - max(0.94 * corner, 0.74 * col_ * smoothstep(3.6, 4.6, b.y));
    // ---- the water itself
    vec3 body = mixg(uA[3], uA[1], 0.72) + uA[4] * 0.016;
    vec3 col = mix(body, refl, F) * (1.0 - 0.30 * corner) + glit * (1.0 - uMirror);
    if (uMirror > 0.0) {
        // the sky itself in it, every star and the world, stirred by the beats' rings running out from under the well. The
        // world keeps its shape: as far under the horizon as it stands over it, never moved by more than a third of a cell
        for (int i = 0; i < 4; i++) {
            vec2 a = vW.xz - vec2(0.0, -26.0);
            float l = length(a), t = (l - uRing[i].x) / uRing[i].y;
            g += a / max(l, 0.1) * uRing[i].z * exp(-t * t * 1.5) / (1.0 + l * 0.03) * sin(t * 5.0);
        }
        vec3 k = reflect(-v, normalize(n0 - vec3(g.x, 0.0, g.y) * n0.y));
        vec2 q = vec2(k.x, abs(k.y)) / max(-k.z, 0.12) * uFocal + vec2(0.0, -6.7), p = uView.xy - uView.zw + b;
        float under = max(uHorizon - p.y, 0.0);
        vec2 stir = g * vec2(2.4, 3.6) * smoothstep(0.0, 2.5, under);
        stir *= 0.33 / (0.33 + length(stir));
        calm_ = vec2(p.x + stir.x, abs(under + stir.y) - 6.7) - q;
        float quiet = 1.0 - 0.62 * (1.0 - smoothstep(uColumn + 1.6, uColumn + 3.4, abs(p.x)));
        vec3 sky = space(q, quiet * (1.0 - corner), 0.35) * mix(vec3(0.86), uA[4] + 0.55, 0.12);
        sky /= 1.0 + 9.0 * corner * max(max(sky.r, max(sky.g, sky.b)) - 0.06, 0.0); // (nothing bright under the corner's lines)
        col = mix(col, sky, uMirror);
    }
    col /= 1.0 + max(max(col.r, max(col.g, col.b)) - 0.95, 0.0) * 0.6; // (rolled off here: brighter than white, an edge would not be smoothed)
    // the air: far water goes into the sky's foot
    col = mixg(col, uA[0], (1.0 - exp(-max(dist - 14.0, 0.0) * 0.0062)) * (1.0 - 0.94 * uMirror));
    put(col);
}
)";

// ---- The game over it. The veil behind the well, a hairline round it.
inline const char* VEIL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform vec3 uVeil, uRail;
uniform vec2 uA;  // the well's, the rail's
uniform float uPx;
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw, q = abs(w) - vec2(5.0, 10.0);
    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
    float a = uA.x * (1.0 - smoothstep(-0.02, 0.06, d));
    float rail = clamp(1.2 - abs(d - 0.08) * uPx * 0.8, 0.0, 1.0) * uA.y * (0.55 + 0.45 * smoothstep(9.0, -9.0, w.y));
    frag = vec4(uVeil * a * (1.0 - rail) + uRail * rail, max(a, rail));
}
)";
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, mask
layout(location = 2) in vec4 aB; // tint rgb, alpha
layout(location = 3) in vec4 aC; // mode (0 piece, 1 ghost), erase, seed, drain
layout(location = 4) in vec4 aD; // the cell inside its piece, type
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vWorld;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
flat out vec4 vD;
void main() {
    float ext = aA.z * 1.06;
    vec2 wp = aA.xy + aPos * ext;
    vLocal = aPos * ext / (2.0 * aA.z);
    vWorld = wp;
    vA = aA; vB = aB; vC = aC; vD = aD;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
// The pieces: the shape of a piece (its cells merged), its ghost, its clearing and its bridge form.
inline const char* CELL_FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vWorld;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
flat in vec4 vD;
out vec4 frag;
uniform float uTime, uBridge;
uniform vec3 uBridgeInk;
struct Block {
    vec2 p;      // inside the piece, cell units (continuous over its cells)
    vec2 w;      // on the board
    vec2 n;      // outward from the nearest edge
    float e;     // inward from the outline, cell units
    vec3 tint;
    float seed, erase, aa;
};
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
// signed distance (cell units) to the outline of the piece the cell belongs to, and the way out of it (mask bits:
// left right down up, down-left down-right up-left up-right)
float shapeSdf(vec2 p, int m, float g, float r, out vec2 n) {
    const float rc = 0.08;
    vec2 q = abs(p), s = sign(p);
    bool hx = p.x < 0.0 ? has(m, 0) : has(m, 1);
    bool vy = p.y < 0.0 ? has(m, 2) : has(m, 3);
    int db = p.x < 0.0 ? (p.y < 0.0 ? 4 : 6) : (p.y < 0.0 ? 5 : 7);
    float c = 0.5 - g;
    n = vec2(0.0);
    if (!hx && !vy) {
        vec2 k = q - (c - r);
        n = s * (k.x > 0.0 && k.y > 0.0 ? normalize(k) : k.x > k.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
        return length(max(k, 0.0)) + min(max(k.x, k.y), 0.0) - r;
    }
    if (hx && !vy) { n = vec2(0.0, s.y); return q.y - c; }
    if (!hx && vy) { n = vec2(s.x, 0.0); return q.x - c; }
    if (has(m, db)) return -1.0;
    vec2 k = max(vec2(c + rc) - q, 0.0);
    n = s * normalize(k + 1e-4);
    return rc - length(k);
}
const float ROUND = 0.13;
vec3 material(Block b, out float cover) {
    // satin too, its edge plain and sharp
    float s = sin((b.p.y * 1.15 + b.p.x * 0.55) * 1.5 + b.seed * 3.0 + 0.35 * sin(uTime * 0.25 + b.seed * 6.0));
    vec3 c = b.tint * (0.96 + 0.07 * s);
    c = mix(c, mix(b.tint, vec3(1.0), 0.40), pow(max(s, 0.0), 5.0) * 0.34);
    float l = dot(b.n, normalize(vec2(-0.35, 0.9))), k = 1.0 - clamp(b.e / 0.11, 0.0, 1.0);
    c *= 1.0 + 0.28 * l * k * k;
    // a cleared cell closes on its middle line, its color its own
    float y = abs(fract(b.w.y) - 0.5), open = 0.5 * (1.0 - smoothstep(0.0, 0.8, b.erase));
    cover = b.erase > 0.0 ? smoothstep(open + 0.02, open, y) * step(b.erase, 0.8) : 1.0;
    return mix(c, mix(b.tint, vec3(1.0), 0.45), smoothstep(0.0, 0.5, b.erase));
}
void main() {
    int mode = int(vC.x + 0.5);
    float aa = max(length(fwidth(vLocal)) * 0.7071, 1e-4);
    int mk = int(vA.w + 0.5);
    bool hx = vLocal.x < 0.0 ? has(mk, 0) : has(mk, 1);
    bool vy = vLocal.y < 0.0 ? has(mk, 2) : has(mk, 3);
    if ((hx && abs(vLocal.x - 0.0005) > 0.5005) || (vy && abs(vLocal.y - 0.0005) > 0.5005)) discard;
    vec2 n;
    float sd = shapeSdf(vLocal, mk, 0.035, ROUND, n);
    float inside = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, sd);
    float e = -sd;
    if (mode == 1) {
        float rw = max(aa * 1.5, 0.04);
        float rim = smoothstep(rw + aa, rw - aa, e) * inside;
        float a = (rim * 0.9 + inside * 0.10) * vB.a;
        frag = vec4(mix(mix(vB.rgb, vec3(1.0), 0.45), uBridgeInk, uBridge) * a, a);
        return;
    }
    Block b;
    b.p = vD.xy + vLocal; b.w = vWorld; b.n = n; b.e = e; b.tint = vB.rgb; b.seed = vC.z; b.erase = vC.y; b.aa = aa;
    float cover = 1.0;
    vec3 col = material(b, cover);
    col = mix(col, vec3(dot(col, vec3(0.3, 0.5, 0.2))) * 0.35, vC.w);
    col = mix(col, uBridgeInk, uBridge);
    float a = inside * vB.a * cover;
    frag = vec4(col * a, a);
}
)";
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
inline const char* POST_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uFade, uDim;
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    c *= (1.0 - uDim * 0.5) * uFade;
    // a soft roll-off of the brightest lights
    c = c / (1.0 + max(c - 0.8, 0.0) * 0.6);
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    // dither the deep gradients
    c += (hash(gl_FragCoord.xy + 0.5) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";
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

} // namespace skyocean_shaders
