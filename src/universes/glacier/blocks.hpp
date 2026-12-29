#pragma once
// GLACIER's blocks: clear ice, cracked. Each piece is one block of coloured ice with a break right through it and another
// that runs into it, white where they catch the day; it lights one side of them, the other stays deep. A tile of the ice
// is worked out once at the start (ICE_FS, tileable, 8 x 8 cells), then each piece is cut out of it: its cells share the
// distance to its outline (smooth inside, for the light that travels in it) and a place of their own in it, that turns and
// falls with it. The day comes from above on the right, as in the cave: the ice glows where it leaves, below on the left.

namespace glacier_blocks {

// The tile, repeating every 8 cells.
inline const char* ICE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//COMMON
#define PER 8.0
float phash(vec2 i, float n) { return hash(mod(i, n) + n * 1.7); }
vec2 phash2(vec2 i, float n) { i = mod(i, n); return vec2(hash(i + n * 1.7), hash(i + 57.3 + n)); }
float pnoise(vec2 p, float f) { // f cells to a unit
    p *= f; float n = PER * f;
    vec2 i = floor(p), u = p - i;
    u = u * u * u * (u * (u * 6.0 - 15.0) + 10.0);
    return mix(mix(phash(i, n), phash(i + vec2(1, 0), n), u.x), mix(phash(i + vec2(0, 1), n), phash(i + vec2(1, 1), n), u.x), u.y);
}
float pfbm(vec2 p, float f) { return 0.5 * pnoise(p, f) + 0.27 * pnoise(p + 1.7, f * 2.0) + 0.15 * pnoise(p + 3.1, f * 4.0) + 0.08 * pnoise(p + 5.3, f * 8.0); }
// the nearest points: xy to the nearest, z how far its border is, w its number
vec4 cells(vec2 p, float f) {
    p *= f; float n = PER * f;
    vec2 i = floor(p), best = vec2(0), bi = vec2(0); float d1 = 9.0;
    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
        vec2 g = i + vec2(x, y), r = g + 0.15 + 0.7 * phash2(g, n) - p;
        float d = dot(r, r);
        if (d < d1) { d1 = d; best = r; bi = g; }
    }
    float e = 9.0;
    for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) {
        vec2 g = bi + vec2(x, y), r = g + 0.15 + 0.7 * phash2(g, n) - p;
        if (dot(r - best, r - best) > 1e-5) e = min(e, dot(0.5 * (r + best), normalize(r - best)));
    }
    return vec4(best / f, e / f, phash(bi, n));
}
vec4 ice(vec2 p) {
    // the ripples of a break; its fine splinters; bubbles; the ice's own unevenness
    float r = pfbm(p, 1.0);
    vec2 w = p + 0.35 * vec2(pnoise(p, 2.0), pnoise(p + 4.0, 2.0));
    vec4 v = cells(w, 1.0);
    float hair = 1.0 - smoothstep(0.0, 0.03, v.z);
    vec4 b = cells(p, 2.0);
    float rad = b.w > 0.55 ? 0.03 + 0.05 * fract(b.w * 17.0) : 0.0, l = length(b.xy);
    float bub = rad > 0.0 ? (1.0 - smoothstep(rad - 0.006, rad + 0.006, l)) * (0.35 + 0.65 * smoothstep(rad * 0.55, rad, l)) : 0.0;
    return vec4(r, hair * smoothstep(0.45, 0.7, pnoise(p + 2.0, 1.0)), bub, pfbm(p + 2.7, 0.5));
}
void main() { frag = ice(vUv * PER); }
)";

inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, seed
layout(location = 2) in vec4 aB; // colour, alpha
layout(location = 3) in vec4 aC; // mode (0 block, 1 ghost, 2 melting), its progress, flash, frost
layout(location = 4) in vec4 aD; // its piece's neighbours (bits: left, right, below, above, then the corners), its place in the piece, its turn
uniform mat4 uVP;
out vec2 vL, vQ;
flat out vec4 vA, vB, vC, vD;
void main() {
    vL = aPos * 0.5;
    vA = aA; vB = aB; vC = aC; vD = aD;
    vec2 q = aD.yz + vL;
    int r = int(aD.w + 0.5);
    vQ = r == 1 ? vec2(-q.y, q.x) : r == 2 ? -q : r == 3 ? vec2(q.y, -q.x) : q; // (as it lay before it turned)
    gl_Position = uVP * vec4(aA.xy + aPos * aA.z, 0.0, 1.0);
}
)";

inline const char* CELL_FS = R"(#version 330 core
in vec2 vL, vQ;
flat in vec4 vA, vB, vC, vD;
out vec4 frag;
uniform float uBridge, uLit;
uniform vec3 uBridgeInk, uLitC;
uniform sampler2D uIce;
//COMMON
const vec2 DAY = vec2(0.48, 0.877); // where the day comes from
const vec3 COLD = vec3(0.93, 0.985, 1.0);
vec4 sat4(vec4 x) { return clamp(x, 0.0, 1.0); }
int M;
bool has(int b) { return (M / b) % 2 == 1; }
// (as it lies now, from how it lay before it turned)
vec2 turn(vec2 v) { int r = int(vD.w + 0.5); return r == 1 ? vec2(v.y, -v.x) : r == 2 ? -v : r == 3 ? vec2(-v.y, v.x) : v; }
vec4 tile(vec2 at) { return texture(uIce, (at + vA.w) / 8.0); }
// how far the outline is, its convex corners rounded
float outline(vec2 p, float round_) {
    vec4 s = vec4(p.x, -p.x, p.y, -p.y) + 0.5 + 9.0 * vec4(has(1), has(2), has(4), has(8));
    float d = min(min(s.x, s.y), min(s.z, s.w));
    for (int i = 0; i < 4; i++) {
        vec2 c = vec2(i % 2 == 0 ? -1.0 : 1.0, i < 2 ? -1.0 : 1.0), q = 0.5 - p * c;
        bool sx = has(c.x < 0.0 ? 1 : 2), sy = has(c.y < 0.0 ? 4 : 8);
        if (sx && sy && !has(16 << i)) d = min(d, length(max(q, 0.0)));
        if (!sx && !sy && max(q.x, q.y) < round_) d = min(d, round_ - length(round_ - q));
    }
    return d;
}
// the same, smooth all through (k: how much), and the way out of the block
float inside(vec2 p, float k, out vec2 way) {
    vec4 s = vec4(p.x, -p.x, p.y, -p.y) + 0.5 + 9.0 * vec4(has(1), has(2), has(4), has(8));
    vec4 w = exp(-s / k);
    float sum = w.x + w.y + w.z + w.w;
    way = vec2(w.y - w.x, w.w - w.z);
    for (int i = 0; i < 4; i++) {
        vec2 c = vec2(i % 2 == 0 ? -1.0 : 1.0, i < 2 ? -1.0 : 1.0), q = max(0.5 - p * c, 1e-4);
        if (has(c.x < 0.0 ? 1 : 2) && has(c.y < 0.0 ? 4 : 8) && !has(16 << i)) {
            float l = length(q), e = exp(-l / k);
            sum += e; way += e * c * q / l;
        }
    }
    way /= sum;
    return -k * log(sum);
}
vec3 deepen(vec3 c, float g) { return pow(c, vec3(g)); }
#define ROUND 0.07
#define SOFT 0.05
vec3 matter(vec2 p, vec2 q, float d, float s, vec2 n, vec3 tint, float aa) {
    vec4 t = tile(q);
    vec3 deep = deepen(tint, 2.1) * 0.70, mid = tint * 0.96, pale = mix(tint, COLD, 0.72);
    float day = dot(n, DAY);
    // the body: dark under the edge the day comes in by, lit where it goes out
    float out_ = exp(-s / 0.20) * sat(-day), in2 = exp(-s / 0.13) * sat(day);
    vec3 c = mix(deep, mid, 0.42 + 0.35 * t.a);
    c = mix(c, mix(tint * 1.12, pale, 0.25), out_);
    c = mix(c, deep, in2 * 0.55);
    // the breaks: one right through, another that runs into it
    vec3 h = hash3(vec3(vA.w * 3.7, 3.1, 8.7));
    float a0 = 0.55 + 1.1 * (h.x - 0.5) + (h.y > 0.5 ? 1.5708 : 0.0), side = h.z > 0.5 ? 1.0 : -1.0;
    vec2 u0 = vec2(cos(a0), sin(a0)), at = (h.xz - 0.5) * vec2(0.7, 0.4);
    float x0 = side * (dot(q - at, u0) + 0.30 * (t.r - 0.5) + 0.05 * (t.a - 0.5)), y0 = dot(q - at, vec2(-u0.y, u0.x));
    float a1 = a0 + 1.25, x1 = dot(q - at, vec2(cos(a1), sin(a1))) * side - 0.35 + 0.34 * (t.a - 0.5) + 0.1 * (t.r - 0.5);
    float silk = (0.40 + 0.9 * smoothstep(0.38, 0.62, t.r)) * (0.86 + 0.28 * vnoise(vec2(y0 * 26.0, x0 * 3.0) + vA.w * 9.0));
    float on = smoothstep(-aa, aa, x0) * (1.0 - smoothstep(0.0, 0.50, x0));
    float past = smoothstep(-aa, aa, -x0);
    // (what lies past a break gets less of the day)
    c = mix(c, deep, past * (0.20 + 0.17 * smoothstep(-aa, aa, -x1)) * exp(-abs(x0) / 1.1));
    c = mix(c, tint * 1.12, (1.0 - past) * 0.22);
    c = mix(c, pale, on * on * silk * 0.68);
    float on1 = smoothstep(-aa, aa, x1) * (1.0 - smoothstep(0.0, 0.34, x1)) * past;
    c = mix(c, pale, on1 * on1 * silk * 0.42);
    c = mix(c, COLD, (1.0 - smoothstep(0.004, 0.004 + aa * 1.3, abs(x1))) * 0.6 * past);
    c = mix(c, COLD, (1.0 - smoothstep(0.010, 0.010 + aa * 1.3, abs(x0))) * (0.55 + 0.4 * smoothstep(0.4, 0.6, t.a)));
    // the near edges
    float lip = 1.0 - smoothstep(0.035, 0.035 + aa * 1.3, d);
    c = mix(c, mix(mix(tint, COLD, 0.28), COLD, smoothstep(-0.2, 0.9, day)), lip * 0.92);
    return c;
}
void main() {
    int mode = int(vC.x + 0.5);
    M = int(vD.x + 0.5);
    vec2 p = vL;
    float aa = max(fwidth(p.x), fwidth(p.y));
    // a melting one sinks into a film at its foot
    float melt = mode == 2 ? vC.y : 0.0, hgt = 1.0 - smoothstep(0.0, 1.0, melt);
    if (mode == 2) { if (p.y + 0.5 > hgt) discard; p.y = (p.y + 0.5) / max(hgt, 0.02) - 0.5; }
    float d = outline(p, ROUND) - 0.028;
    float in_ = smoothstep(-aa * 0.5, aa * 0.5, d);
    if (in_ <= 0.0) discard;
    vec3 tint = vB.rgb;
    if (mode == 1) {
        float o = 1.0 - smoothstep(0.050 - aa * 0.5, 0.050 + aa * 0.5, d);
        float a = max(o * 0.85, 0.10) * in_ * vB.a;
        frag = vec4(mix(mix(tint, vec3(1.0), 0.25), uBridgeInk, uBridge) * a, a);
        return;
    }
    vec2 n;
    float s = inside(p, SOFT, n);
    vec3 c = matter(p, vQ, d, s, n, tint, aa);
    c += uLitC * uLit * (0.5 + 0.5 * dot(n, DAY)) * (0.05 + 0.10 * exp(-d / 0.08));
    c = mix(c, vec3(1.0), vC.z * 0.30);
    c = mix(c, vec3(0.80, 0.88, 0.95) * (0.55 + 0.45 * lum(c)), vC.w * 0.85);
    if (mode == 2) c = mix(c, mix(tint, vec3(1.0), 0.6), melt * 0.7);
    c = mix(c, uBridgeInk, uBridge);
    float a = in_ * vB.a * (1.0 - smoothstep(0.75, 1.0, melt));
    frag = vec4(c * a, a);
}
)";

} // namespace glacier_blocks
