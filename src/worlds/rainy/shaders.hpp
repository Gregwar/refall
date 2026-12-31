#pragma once
// RAINY WINDOW's shaders (see rainy.cpp).
//
// SKY_FS and BOKEH_* draw the city out of focus (a night gradient and soft discs of light) at half resolution,
// BLUR_FS blurs it (the city through the mist); WATER_* writes the water on the glass as a height field (one dome
// per drop, max-blended); GLASS_FS composes the pane: the city refracted by the water, misted where the glass is
// fogged, the window frame; CELL_FS the pieces (one soft pale lacquered form each, beads of rain on it),
// the ghost, the pieces melting into water; BROKEN_FS and SHARD_* the drop's shattered side panes, over the city; FINAL_FS grades and encodes the frame.
#include <string>

#include "dropturn.hpp"

namespace rainy_shaders {

inline const char* COMMON = R"(
uniform float uSeed;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7)) + uSeed) * 43758.5453); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
// The HUD's places (board space boxes: the two columns, the corners with the song and the section): 1 inside,
// feathered.
uniform vec4 uHud[4];
float boxMask(vec2 w, vec4 b, float f) {
    vec2 d = max(b.xy - w, w - b.zw);
    return 1.0 - smoothstep(0.0, f, max(d.x, d.y));
}
float hudMask(vec2 w) {
    float m = 0.0;
    for (int i = 0; i < 4; i++) m = max(m, boxMask(w, uHud[i], 1.6));
    return m;
}
)";

// ---------------------------------------------------------------- the night behind the glass
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform vec3 uTop, uBottom, uGlow;
uniform float uGlowA;
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float t = smoothstep(-13.0, 13.0, w.y);
    vec3 c = mix(uBottom, uTop, t);
    // the city's glow low behind the glass, a few huge soft patches of far light
    c += uGlow * uGlowA * exp(-pow((w.y + 8.0) / 6.0, 2.0)) * (0.7 + 0.6 * vnoise(vec2(w.x * 0.08, 3.1)));
    c *= 1.0 - 0.35 * hudMask(w);
    frag = vec4(c, 1.0);
}
)";

inline const char* BOKEH_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, r, intensity
layout(location = 2) in vec4 aB; // rgb, softness
uniform mat4 uVP;
out vec2 vP;
out vec2 vW;
flat out vec4 vA;
flat out vec4 vB;
void main() {
    vec2 wp = aA.xy + aPos * aA.z;
    vP = aPos;
    vW = wp;
    vA = aA; vB = aB;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* BOKEH_FS = R"(#version 330 core
in vec2 vP;
in vec2 vW;
flat in vec4 vA;
flat in vec4 vB;
out vec4 frag;
void main() {
    float d = length(vP);
    float soft = vB.w;
    float disc = 1.0 - smoothstep(1.0 - soft, 1.0, d);
    if (disc <= 0.0) discard;
    // a lens's bokeh: a flat disc, a little brighter at its rim, a faint darker core
    float rim = smoothstep(0.55, 0.97, d) * 0.35;
    float k = (0.72 + rim) * disc * vA.w * (1.0 - 0.72 * hudMask(vW));
    frag = vec4(vB.rgb * k, 1.0);
}
)";

inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uDir; // texel step
void main() {
    vec3 c = texture(uTex, vUv).rgb * 0.227;
    c += (texture(uTex, vUv + uDir * 1.385).rgb + texture(uTex, vUv - uDir * 1.385).rgb) * 0.316;
    c += (texture(uTex, vUv + uDir * 3.231).rgb + texture(uTex, vUv - uDir * 3.231).rgb) * 0.070;
    frag = vec4(c, 1.0);
}
)";

// ---------------------------------------------------------------- the water's height field
inline const char* WATER_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, r, elong
layout(location = 2) in vec4 aB; // height scale
uniform mat4 uVP;
out vec2 vP;
flat out float vH;
void main() {
    // a running drop is longer, its tail up
    float ry = aA.z * (1.0 + aA.w);
    vec2 wp = vec2(aA.x + aPos.x * aA.z, aA.y + aA.w * aA.z * 0.45 + aPos.y * ry);
    vP = aPos;
    vH = aA.z * aB.x;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* WATER_FS = R"(#version 330 core
in vec2 vP;
flat in float vH;
out vec4 frag;
void main() {
    // a teardrop: the upper half narrows
    vec2 p = vP;
    if (p.y > 0.0) p.x /= 1.0 - 0.32 * p.y * p.y; // smooth at the equator (no crease in the slope)
    float d2 = dot(p, p);
    if (d2 >= 1.0) discard;
    frag = vec4(vH * sqrt(1.0 - d2), 0.0, 0.0, 1.0);
}
)";

// ---------------------------------------------------------------- the pane
inline const char* GLASS_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform vec2 uRes;
uniform sampler2D uCity, uBlur, uWater, uMist;
uniform vec3 uMistTint, uFrame, uFrameRim;
uniform float uMistA, uLens, uSpec, uMullions;
uniform float uShade;   // the middle pane, the well: how much darker than the others, 0..1
uniform float uFog;     // the teardown: the whole pane misting over, 0..1
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float pxw = 2.0 * uView.w / uRes.y;           // board units per pixel
    vec2 px = 1.0 / uRes;
    float hud = hudMask(w);
    float h = texture(uWater, vUv).r;
    // the slope over a pixel and a half each side (bilinear taps): a smooth normal, no crawling highlight
    float hx = texture(uWater, vUv + vec2(1.5 * px.x, 0.0)).r - texture(uWater, vUv - vec2(1.5 * px.x, 0.0)).r;
    float hy = texture(uWater, vUv + vec2(0.0, 1.5 * px.y)).r - texture(uWater, vUv - vec2(0.0, 1.5 * px.y)).r;
    vec2 g = vec2(hx, hy) / (3.0 * pxw);
    float gl = length(g);
    if (gl > 3.0) g *= 3.0 / gl;
    gl = min(gl, 3.0);
    float wet = smoothstep(0.0, 0.012, h);

    // the glass: the city, veiled where the pane is misted
    float m = mix(texture(uMist, vUv).r, 1.0, uFog) * uMistA;
    vec4 back = texture(uCity, vUv);
    vec3 city = back.rgb;
    // (no glass where a shard is gone: neither mist nor water)
    float pane = clamp(back.a, 0.0, 1.0);
    m *= pane;
    wet *= pane;
    vec3 blur = texture(uBlur, vUv).rgb;
    vec3 c = mix(city, blur * 0.8 + uMistTint, m);

    // the water: each drop a small lens, the city upside down inside it, sharper than through the mist
    if (wet > 0.0) {
        vec2 off = g * min(1.0, 2.2 / max(gl, 1e-3)) * uLens * (1.0 - 0.5 * hud);
        vec2 uv = vUv + off / (2.0 * uView.zw);
        // toward the rim the lens is steep: the blurred city there, so far lights never crawl as thin slivers
        vec3 seen = mix(texture(uCity, uv).rgb, texture(uBlur, uv).rgb, smoothstep(1.0, 2.2, gl));
        vec3 inside = seen * 1.2 + blur * 0.35 + uMistTint * 0.2;
        // the light gathered in the lower part of the lens, the rim reflecting the dark room, a small highlight
        inside += (blur * 2.4 + uMistTint * 0.6) * smoothstep(0.6, 2.6, g.y) * (1.0 - 0.5 * hud);
        inside *= 1.0 - 0.6 * smoothstep(1.2, 2.9, gl) * smoothstep(-0.5, -2.5, g.y + 0.6 * abs(g.x));
        vec3 n = normalize(vec3(-g, 1.0));
        vec3 hv = normalize(vec3(-0.35, 0.55, 1.0) + vec3(0.0, 0.0, 1.0));
        float spec = pow(max(dot(n, hv), 0.0), 40.0) * uSpec * 0.8 * smoothstep(0.04, 0.12, h) * (1.0 - smoothstep(1.4, 2.6, gl));
        inside += vec3(spec);
        c = mix(c, inside, wet * (1.0 - 0.45 * hud));
    }

    // the well's pane a little darker, so that the pieces stand out from the lights
    c *= 1.0 - uShade * (1.0 - smoothstep(5.0, 5.2, abs(w.x)));

    // the window frame: two thin mullions along the well's sides, the bottom rail, the sill in the room below
    float fr = 0.0;
    vec3 fc = uFrame;
    float mx = abs(abs(w.x) - 5.17) - 0.13;
    if (w.y > -10.05) {
        float a = 1.0 - smoothstep(-pxw, pxw, mx);
        // a faint rim of city light on the mullion's edges
        float rim = (1.0 - smoothstep(0.0, 0.05, abs(mx + 0.025))) * smoothstep(-13.0, 6.0, w.y);
        fc = uFrame + uFrameRim * rim * 0.9;
        fr = a * uMullions;
    }
    float rail = 1.0 - smoothstep(-pxw, pxw, w.y + 10.02);
    if (rail > 0.0) {
        float ry = -10.02 - w.y;
        vec3 rc = uFrame * (1.0 + 0.4 * (1.0 - smoothstep(0.0, 0.06, ry)));
        rc += uFrameRim * 0.6 * (1.0 - smoothstep(0.0, 0.035, ry));
        // the sill below the rail: the dark room, a faint reflection of the city's glow
        float sill = smoothstep(0.32, 0.36, ry);
        vec3 sc = uFrame * 0.7 + blur * 0.18 * (1.0 - smoothstep(0.3, 1.8, ry));
        rc = mix(rc, sc, sill);
        c = mix(c, rc, rail);
    }
    c = mix(c, fc, fr);

    // a soft vignette
    vec2 v = vUv * 2.0 - 1.0;
    c *= 1.0 - 0.22 * dot(v * vec2(0.7, 1.0), v * vec2(0.7, 1.0));
    frag = vec4(c, 0.0);
}
)";

// ---------------------------------------------------------------- the pieces
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, mask
layout(location = 2) in vec4 aB; // color (linear), alpha
layout(location = 3) in vec4 aC; // kind, progress, glint, seed
layout(location = 4) in vec4 aD; // the beads' pattern origin at the tile's center (cell units, fixed to its piece); a piece turning (dropturn.hpp)
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vW;
out vec2 vN;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
flat out float vT;
void main() {
    vT = aD.z;
    vec2 wp = aA.xy + aPos * aA.z;
    vLocal = aPos * 0.5;
    vW = wp;
    vN = aD.xy + aPos * 0.5; // (in cells: a preview's smaller tiles show the same beads)
    vA = aA; vB = aB; vC = aC;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vW;
in vec2 vN;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
flat in float vT;
out vec4 frag;
uniform vec2 uRes;
uniform float uPxCell;    // board units per pixel
uniform sampler2D uBlur;
uniform float uLight;     // 1, less once the game is over
const float GAP = 0.010, CORNER = 0.20; // (cell units) half the gap between two pieces, their corners' radius
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
float lum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
// The piece's outline from inside a cell (p: -0.5 .. 0.5; m: the neighbour mask, bits 0 -x, 1 +x, 2 +y, 3 -y; diagonals
// 4 (-x,+y), 5 (+x,+y), 6 (-x,-y), 7 (+x,-y)): the distance to it, the corners rounded, and the way inward.
vec3 edgeAt(vec2 p, int m) {
    vec4 s = vec4(p.x + 0.5, 0.5 - p.x, 0.5 - p.y, p.y + 0.5); // left, right, up, down
    if (has(m, 0)) s.x = 9.0;
    if (has(m, 1)) s.y = 9.0;
    if (has(m, 2)) s.z = 9.0;
    if (has(m, 3)) s.w = 9.0;
    vec3 r = s.x < s.y ? vec3(s.x, 1.0, 0.0) : vec3(s.y, -1.0, 0.0);
    vec3 v = s.z < s.w ? vec3(s.z, 0.0, -1.0) : vec3(s.w, 0.0, 1.0);
    vec2 q = CORNER - vec2(r.x, v.x);
    if (q.x > 0.0 && q.y > 0.0) { float l = length(q); return vec3(CORNER - l, vec2(r.y, v.z) * q / max(l, 1e-4)); }
    r = r.x < v.x ? r : v;
    // the inner corner of an L: the distance to that point
    vec2 c = vec2(p.x < 0.0 ? -0.5 : 0.5, p.y < 0.0 ? -0.5 : 0.5);
    int bx = p.x < 0.0 ? 0 : 1, by = p.y < 0.0 ? 3 : 2;
    int bd = p.y < 0.0 ? (p.x < 0.0 ? 6 : 7) : (p.x < 0.0 ? 4 : 5);
    if (has(m, bx) && has(m, by) && !has(m, bd)) {
        vec2 to = p - c;
        float l = length(to);
        if (l < r.x) r = vec3(l, to / max(l, 1e-4));
    }
    return r;
}
// The same, all of it smooth (no crease down the middle of an arm nor into the corners): a rounded swelling.
vec3 swellAt(vec2 p, int m, float k) {
    vec4 e = exp(-k * vec4(p.x + 0.5, 0.5 - p.x, 0.5 - p.y, p.y + 0.5));
    e *= vec4(has(m, 0) ? 0.0 : 1.0, has(m, 1) ? 0.0 : 1.0, has(m, 2) ? 0.0 : 1.0, has(m, 3) ? 0.0 : 1.0);
    float sum = dot(e, vec4(1.0)) + 1e-5;
    vec2 g = vec2(e.x - e.y, e.w - e.z);
    for (int i = 0; i < 4; i++) {
        int x = i & 1, y = i >> 1; // x: left, right; y: up, down
        if (!has(m, x) || !has(m, 2 + y) || has(m, 4 + i)) continue;
        vec2 to = p - vec2(x == 0 ? -0.5 : 0.5, y == 0 ? 0.5 : -0.5);
        float l = max(length(to), 1e-4), w = exp(-k * l);
        sum += w;
        g += w * to / l;
    }
    return vec3(-log(sum) / k, g / sum);
}
// The beads of rain resting on a piece: at most one in each quarter of a cell, whole and well inside the piece, theirs for
// good (from the piece's own place in the pattern, vN). xy: from the bead's middle, in its radius; z: 1 on it.
vec3 beadAt(vec2 p, int m) {
    const float AMOUNT = 0.36, RMAX = 0.105;
    vec2 sub = step(0.0, p);
    vec2 key = floor((vN - vLocal) * 10.0 + 0.5) + sub * vec2(3.0, 5.0); // (the places are whole tenths of a cell)
    float h = hash(key + 0.37);
    if (h > AMOUNT) return vec3(0.0);
    vec2 j = vec2(hash(key + 11.3), hash(key + 23.9)) - 0.5;
    vec2 c = (sub - 0.5) * 0.5 + j * 0.26;
    float r = min(mix(0.035, RMAX, pow(h / AMOUNT, 2.0)), min(edgeAt(c, m).x - 0.13, 0.25 - max(abs(j.x), abs(j.y)) * 0.26));
    if (r < 0.028) return vec3(0.0);
    vec2 q = (p - c) / r;
    q.y *= q.y > 0.0 ? 0.88 : 1.0;
    float aa = uPxCell / (2.0 * vA.z) / r;
    return vec3(q, 1.0 - smoothstep(1.0 - aa, 1.0 + aa, length(q)));
}
// The piece: a coat of pale lacquer, lit from above, a slow sheen of the sky aslant on it, its edge without a line: it
// rounds off softly into the hue's own deeper tone, never grey nor black.
vec3 pieceAt(vec2 p, int m, vec3 e, vec3 tint) {
    vec3 s = swellAt(p, m, 14.0);
    float v = 1.0 - clamp(s.x / 0.38, 0.0, 1.0);
    vec3 n = normalize(vec3(-s.yz * v * v * 1.5, 1.0));
    vec3 c = mix(tint * tint * 0.55 + tint * 0.12, tint * 0.98, smoothstep(-0.8, 0.8, n.y - 0.35 * n.x));
    float ry = vW.y * 0.30 + vW.x * 0.13 + n.y * 0.8;
    c *= 1.0 + 0.12 * smoothstep(0.35, 0.75, sin(ry * 2.4 + 0.9));
    // the lights behind only lift it, all in its own hue
    c *= 1.0 + 0.16 * min(lum(texture(uBlur, gl_FragCoord.xy / uRes).rgb), 0.8);
    // a bead: its faint shade, bright at its foot, a point of light at its head
    vec3 b = beadAt(p, m);
    c *= 1.0 - 0.18 * beadAt(p + vec2(-0.012, 0.030), m).z * (1.0 - b.z);
    if (b.z > 0.0) {
        vec3 bn = normalize(vec3(b.xy, max(sqrt(max(1.0 - dot(b.xy, b.xy), 0.0)), 0.35)));
        vec3 bc = tint * (0.52 + 0.62 * smoothstep(0.6, -0.9, b.y)) + mix(tint, vec3(1.0), 0.6) * 0.16 * smoothstep(-0.35, -0.9, b.y);
        bc += vec3(0.95, 0.98, 1.0) * 0.75 * smoothstep(0.90, 0.985, dot(bn, normalize(vec3(-0.45, 0.65, 0.8))));
        c = mix(c, bc, b.z);
    }
    // the edge, and a breath of light on the shoulder turned to the sky
    float x = clamp(e.x / 0.13, 0.0, 1.0);
    c = mix(tint * tint * 0.50 + tint * 0.10, c, 0.25 + 0.75 * sqrt(x * (2.0 - x)));
    float head = max(dot(-e.yz, normalize(vec2(-0.35, 0.9))), 0.0);
    return c + mix(tint, vec3(1.0), 0.6) * 0.20 * head * exp(-pow((e.x - 0.115) / 0.050, 2.0));
}
)" DROP_TURN_GLSL R"(void main() {
    int kind = int(vC.x + 0.5);
    int m = int(vA.w + 0.5);
    float aa = uPxCell / max(vA.z * 2.0, 1e-3);
    vec2 p = vLocal;
    // (the drop: washed down by the rain, another lacquer under it)
    vec3 own = turned(vB.rgb, vT, clamp(0.5 - p.y + 0.35 * (vnoise(vec2(vW.x * 5.0, vW.y * 0.8)) - 0.5), 0.0, 1.0), 0.25);
    vec3 tint = mix(own, vec3(0.95), 0.10);
    vec3 e = edgeAt(p, m);
    e.x -= GAP;
    if (kind == 1) {
        // the ghost: the outline in the piece's hue, the lights behind held down inside it
        float d = e.x - 0.035, w = max(0.024, 0.75 * aa);
        float line = 1.0 - smoothstep(w - aa, w + aa, abs(d));
        float a = max(line * 0.85, smoothstep(-aa, aa, d) * 0.34);
        frag = vec4(mix(tint * 0.10, mix(tint, vec3(1.0), 0.42) * 0.95, line) * a, a) * vB.w;
        return;
    }
    if (e.x < -GAP) discard;
    // (the hairline between two pieces: a faint shade in their own tones, no sliver of a bright light)
    float inside = smoothstep(-aa, aa, e.x), alpha = vB.w, melt = 0.0;
    float edge = mix(0.62 * smoothstep(-GAP, -GAP + aa, e.x), 1.0, inside);
    if (kind == 3) {
        // melting: it runs down in drips, clearing to water, gone in a third of a second
        float k = vC.y;
        float sp = 0.85 + 0.3 * vnoise(vec2(vW.x * 4.0, vC.w * 7.0));
        float top = 0.52 - k * 1.35 * sp;
        float cut = smoothstep(top + aa, top - aa, p.y);
        if (cut <= 0.0) discard;
        alpha *= cut * (1.0 - 0.7 * smoothstep(0.3, 0.85, k));
        // the meniscus: a bright line along the falling surface of the water
        melt = 0.6 * k * exp(-pow((top - p.y) / 0.035, 2.0));
    }
    vec3 c = pieceAt(p, m, e, tint) * (1.0 + vC.z + melt) * uLight;
    frag = vec4((c * inside + tint * 0.16 * (edge - inside)) * alpha, alpha * edge);
}
)";

// ---------------------------------------------------------------- the drop: the side panes shattered
inline const char* BREAK_COMMON = R"(
out vec4 frag;
uniform vec4 uView;
uniform vec2 uRes;
uniform sampler2D uCity;
uniform float uAge;        // seconds since the drop's first beat
uniform float uOut;        // its end: 0, rising to 1 in a second
uniform float uDry;        // the board's water and lights gone, 0..1
uniform float uT;          // the world's time (s)
uniform vec3 uA[4], uB[4]; // the city's lights, the drop's
uniform vec3 uTop, uLow;
float px() { return 2.0 * uView.w / uRes.y; }
float inWell(vec2 w) { return 1.0 - smoothstep(5.0, 5.2, abs(w.x)); }
// what the world keeps of its light behind the pieces and behind the HUD
// (a wide feather there: no dark box in an even sky)
float calm(vec2 w, float well, float hud) {
    float m = 0.0;
    for (int i = 0; i < 4; i++) { float b = boxMask(w, uHud[i], 4.5); m = max(m, b * b); }
    return mix(1.0, well, inWell(w)) * (1.0 - hud * m);
}
vec3 lampAt(float h) { int i = int(h * 7.99); return i < 4 ? uB[i] : uA[i - 4]; }
vec3 haze(float y) { return mix(uB[0], uB[1], 0.4) * 0.10 * exp(-pow((y + 8.0) / 6.0, 2.0)); } // (the city's glow, SKY_FS)
vec3 deep(vec3 c) { float m = max(c.r, max(c.g, c.b)); return pow(c / m, vec3(1.7)) * m; }

)";
// What is behind the side panes once broken: the city, clear and brighter where a shard is gone (no glass there, so
// no water nor mist: alpha 0); the middle pane holds, its lights turned down, so that the pieces stand alone on it.
inline const char* BROKEN_FS = R"(
in vec2 vUv;
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec3 city = texture(uCity, vUv).rgb;
    float front = smoothstep(0.0, 1.5, 4.0 + uAge * 230.0 - length(w - vec2(0.0, -1.0)));
    float open = front * (1.0 - smoothstep(0.0, 0.9, uOut));
    float well = inWell(w);
    vec3 lights = max(city - uLow * 1.6 - haze(w.y), 0.0);     // (the lights without the haze around them)
    vec3 night = max(mix(vec3(dot(lights, vec3(0.33))), lights, 1.4), 0.0);
    vec3 c = mix(city, (night * 2.4 + deep(uA[1]) * 0.05 * exp(-(w.y + 10.0) / 7.0) + uTop * 0.4) * calm(w, 1.0, 0.7), open);
    vec3 plain = mix(uLow, uTop, smoothstep(-13.0, 13.0, w.y));
    c = mix(c, mix(city, plain * 0.85 + max(city - plain, 0.0) * 0.04, uDry), well);
    frag = vec4(c, mix(1.0 - open, 1.0, well));
}
)";
// the shards: polygons moved on the CPU (stepShards), each its own piece of the city, its faces catching the lamps
inline const char* SHARD_VS = R"(#version 330 core
layout(location = 0) in vec4 aA; // where it is drawn, where it was in the pane
layout(location = 1) in vec4 aB; // the distance to its cut edge, its seed, broken 0..1, light
layout(location = 2) in vec4 aC; // its normal's x, y, its center in the pane
uniform mat4 uVP;
out vec2 vW;
out vec2 vQ;
out float vD;
flat out vec4 vB;
flat out vec4 vC;
void main() {
    vW = aA.xy; vQ = aA.zw; vD = aB.x; vB = aB; vC = aC;
    gl_Position = uVP * vec4(aA.xy, 0.0, 1.0);
}
)";
inline const char* SHARD_FS = R"(
in vec2 vW;
in vec2 vQ;
in float vD;
flat in vec4 vB;
flat in vec4 vC;
void main() {
    if (abs(vW.x) < 5.2) discard; // (never over the board)
    float open = vB.z, seed = vB.y, light = vB.w;
    float h1 = hash(vec2(seed, 3.0)), h2 = hash(vec2(seed, 11.0)), h3 = hash(vec2(seed, 23.0));
    vec2 n = vC.xy, q = vQ - vC.zw;
    // tilted, it shows another part of the city, larger
    vec2 sw = vQ + open * (n * 9.0 + (vec2(h1, h2) * 2.0 - 1.0) * 4.0 - q * 0.5);
    sw.y = mix(sw.y, -5.0 + 0.6 * (sw.y + 5.0), open);
    vec2 suv = (sw - uView.xy) / uView.zw * 0.5 + 0.5;
    suv = abs(suv); suv = 1.0 - abs(1.0 - suv);
    vec3 seen = texture(uCity, suv).rgb;
    // (its lights kept, the brown haze around them out)
    vec3 clear = max(seen - uLow - 0.6 * haze(sw.y), 0.0);
    clear = max(mix(vec3(dot(clear, vec3(0.33))), clear, 1.35), 0.0) * 2.0;
    vec3 c = mix(seen, clear, open);
    // the lamps sweeping across its face as it turns
    vec3 lamp = deep(lampAt(h3)), other = deep(lampAt(fract(h3 * 7.3)));
    float reach = 0.6 + 0.10 * length(vC.zw);
    vec2 dir = normalize(vec2(h1 - 0.5, h2 - 0.5) + 0.01);
    float face = dot(q, dir) / reach;
    float sweep = dot(n, dir) * 5.0 + 0.35 * sin(uT * 0.8 + h1 * 6.283);
    c += open * mix(lamp, other, smoothstep(-0.8, 0.8, face)) * (0.05 + 0.60 * exp(-pow((face - sweep) / 0.75, 2.0))) * (0.55 + 0.9 * light) * mix(0.25, 1.0, step(0.25, h2));
    c += open * vec3(0.88, 0.94, 1.0) * (0.10 + 0.55 * light) * exp(-pow((face - sweep * 1.3 + 0.35) / 0.13, 2.0));
    // the cut edge: a thin band where the light splits, a bright line on it
    float e = vD - open * 0.012, bev = 0.035 + 0.0035 * length(vC.zw);
    c += open * (uB[0] * exp(-pow((e - bev * 0.5) / (bev * 0.45), 2.0)) + uB[1] * exp(-pow((e - bev * 1.5) / (bev * 0.5), 2.0))) * (0.05 + 0.6 * light);
    c += open * vec3(0.85, 0.95, 1.0) * (0.10 + 0.55 * h1 * h1 + 0.9 * light) * exp(-max(e, 0.0) / (0.5 * px() + 0.010));
    c *= mix(1.0, calm(vW, 1.0, 0.84), open);
    frag = vec4(c, mix(1.0, smoothstep(0.0, 2.0 * px(), e), open));
}
)";

// ---------------------------------------------------------------- the frame
inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uSlow, uDim, uFade, uBridge, uSwell;
uniform vec3 uBridgeCol, uBridgeInk; // linear
void main() {
    vec4 s = texture(uScene, vUv);
    vec3 c = s.rgb * (1.0 + 0.25 * uSwell);
    // slow motion: the deep blue of a later hour, the city's colors drained
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(c, vec3(l) * vec3(0.55, 0.75, 1.25) * 1.05, uSlow * (1.0 - clamp(s.a, 0.0, 1.0) * 0.6));
    // a soft shoulder for the brightest lights
    c = mix(c, 0.8 + 0.2 * (1.0 - exp(-(c - 0.8) / 0.2)), step(vec3(0.8), c));
    c = mix(c, mix(uBridgeCol, uBridgeInk, clamp(s.a, 0.0, 1.0)), uBridge);
    c *= (1.0 - uDim * 0.5) * uFade;
    c = pow(max(c, vec3(0.0)), vec3(1.0 / 2.2));
    c += (fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

// ---------------------------------------------------------------- the HUD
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

inline std::string breakShader(const char* body) { return std::string("#version 330 core\n") + COMMON + BREAK_COMMON + body; }

// A fragment shader with the common functions inserted after its version line.
inline std::string withCommon(const char* fs) {
    std::string s(fs);
    const size_t nl = s.find('\n');
    return s.substr(0, nl + 1) + COMMON + s.substr(nl + 1);
}

} // namespace rainy_shaders
