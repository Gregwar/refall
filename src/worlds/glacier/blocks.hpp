#pragma once
// GLACIER's blocks: the glacier's own ice, white with the finest air, its colour deep in its crevasses and glowing by its
// edges, where it is clear. Each piece is one block, its outline a little worn, with a crevasse right through it and another
// that runs into it. A tile of the ice is worked out once at the start (ICE_FS, tileable, 8 x 8 cells), then each piece is
// cut out of it: its cells share the distance to its outline (smooth inside) and a place of their own in it, that turns and
// falls with it. The day comes from above on the right, as in the cave.

namespace glacier_blocks {

// The tile, repeating every 8 cells: how the day falls on its broad hollows, two slow unevennesses, the grain of the air.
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
    vec2 w = p + 0.25 * vec2(pfbm(p, 1.0) - 0.5, pfbm(p + 4.0, 1.0) - 0.5) * 2.0;
    vec4 v = cells(w, 1.25);
    // broad shallow hollows; the grain of the air
    return vec4(0.5 + 0.35 * dot(-v.xy, vec2(0.48, 0.877)) + 0.5 * (pfbm(p + 2.0, 1.5) - 0.5), pfbm(p + 3.3, 1.0), pfbm(p, 1.0), pnoise(p, 13.0) * 0.6 + pnoise(p, 26.0) * 0.4);
}
void main() { frag = clamp(ice(vUv * PER), 0.0, 1.0); }
)";

inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, seed
layout(location = 2) in vec4 aB; // colour, alpha
layout(location = 3) in vec4 aC; // mode (0 block, 1 ghost, 2 melting), its progress, flash, frost (< 0: its ice changing, - its type + 1 .. 2)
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
uniform vec3 uFrom[7]; // the seven ices before the change under way (the drop's hit, its end)
//COMMON
const vec2 DAY = vec2(0.48, 0.877); // where the day comes from
const vec3 COLD = vec3(0.93, 0.985, 1.0);
int M;
bool has(int b) { return (M / b) % 2 == 1; }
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

vec3 rnd(float k) { return hash3(vec3(vA.w * 3.7 + k * 1.31, 3.1 + k, 8.7)); } // (the piece's own)
// the breaks: one right through, another that runs into it
struct Breaks { float x0, x1, past; }; // (how far each is, on which side; past the first)
Breaks breaks(vec2 q, float a, float b, float aa) { // (a, b: what bends them)
    Breaks k; vec3 h = rnd(0.0);
    float a0 = 0.55 + 1.1 * (h.x - 0.5) + (h.y > 0.5 ? 1.5708 : 0.0), side = h.z > 0.5 ? 1.0 : -1.0;
    vec2 u0 = vec2(cos(a0), sin(a0)), r = q - (h.xz - 0.5) * vec2(0.7, 0.4);
    k.x0 = side * (dot(r, u0) + 0.34 * (b - 0.5) + 0.06 * (a - 0.5));
    k.x1 = dot(r, vec2(cos(a0 + 1.25), sin(a0 + 1.25))) * side - 0.35 + 0.34 * (a - 0.5) + 0.1 * (b - 0.5);
    k.past = smoothstep(-aa, aa, -k.x0);
    return k;
}
vec3 lipped(vec3 c, float d, float day, float w, vec3 tint, float aa) { // the bright edge
    return mix(c, mix(mix(tint, COLD, 0.42), COLD, smoothstep(-0.1, 0.9, day)), (1.0 - smoothstep(w, w + 0.002 + aa * 1.4, d)) * 0.9);
}
float edge(vec2 p, vec2 q) { // (a little worn)
    return outline(p, 0.15) - 0.028 - 0.03 * smoothstep(0.45, 0.8, vnoise(q * 2.7 + vA.w * 5.0));
}
vec3 matter(vec2 p, vec2 q, float d, float s, vec2 n, vec3 tint, float aa) {
    vec4 t = tile(q);
    float day = dot(n, DAY);
    Breaks k = breaks(q, t.g, t.b, aa);
    vec3 deep = deepen(tint, 1.7) * 0.62, snow = vec3(0.93, 0.975, 1.0);
    // the face: white, a breath of colour, more in the hollows
    vec3 c = mix(tint, snow, sat(0.49 + 0.80 * (t.r - 0.5) + 0.12 * (t.a - 0.5)));
    // the colour by the edges, where the ice is clear
    c = mix(c, tint * 1.03, exp(-s / 0.15) * (0.50 + 0.42 * sat(-day)));
    c = mix(c, deep, exp(-s / 0.07) * sat(-day) * 0.45);
    // the crevasses: a white lip, the colour going down
    float un = 0.55 + 0.9 * smoothstep(0.35, 0.65, t.g);
    float a = -k.x0 / (0.20 * un), b = -k.x1 / (0.11 * un);
    float in0 = smoothstep(-aa * 6.0, aa * 2.0, a) * (1.0 - smoothstep(0.35, 1.0, a)), in1 = smoothstep(-aa * 8.0, aa * 3.0, b) * (1.0 - smoothstep(0.35, 1.0, b)) * k.past;
    c = mix(c, tint, sat(exp(-max(a - 0.6, 0.0) * 0.9) * step(0.0, a)) * 0.55);
    c = mix(c, mix(mix(deep, tint, 0.45), tint * 1.05, sat(a * 1.4)), in0 * 0.95);
    c = mix(c, mix(mix(deep, tint, 0.55), tint * 1.05, sat(b)), in1 * 0.85);
    c = mix(c, vec3(1.0), smoothstep(-aa, aa, k.x0) * exp(-max(k.x0, 0.0) / 0.035) * 0.8);
    c = mix(c, vec3(1.0), smoothstep(-aa, aa, k.x1) * exp(-max(k.x1, 0.0) / 0.025) * k.past * 0.6);
    // wet
    float gl = (1.0 - smoothstep(0.016, 0.016 + aa * 1.3, abs(d - 0.085))) * smoothstep(0.93, 0.995, n.y) * smoothstep(0.42, 0.50, t.g);
    return mix(lipped(c, d, day, 0.018, tint, aa), vec3(1.0), gl * 0.9);
}
void main() {
    int mode = int(vC.x + 0.5);
    M = int(vD.x + 0.5);
    vec2 p = vL;
    float aa = max(fwidth(p.x), fwidth(p.y));
    // a melting one sinks into a film at its foot
    float melt = mode == 2 ? vC.y : 0.0, hgt = 1.0 - smoothstep(0.0, 1.0, melt);
    if (mode == 2) { if (p.y + 0.5 > hgt) discard; p.y = (p.y + 0.5) / max(hgt, 0.02) - 0.5; }
    float d = edge(p, vQ);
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
    float s = inside(p, 0.08, n);
    // the drop's hit: new ice, of another colour, grows in from the piece's faces, a front of frost ahead of it (faster past 0.4: an O's heart is a cell deep)
    float line = 0.0;
    if (vC.w < 0.0) {
        vec4 t = tile(vQ);
        float reach = min(s, 0.35 + 0.12 * s) + 0.22 * (t.g - 0.5) + 0.10 * (t.a - 0.5), front = -0.08 + 0.72 * fract(-vC.w) / 0.98;
        tint = mix(uFrom[int(-vC.w) - 1], tint, 1.0 - smoothstep(front - 0.05, front, reach));
        line = exp(-pow((reach - front + 0.02) / 0.05, 2.0));
    }
    vec3 c = matter(p, vQ, d, s, n, tint, aa);
    c = mix(c, vec3(1.0), line * 0.75);
    c += uLitC * uLit * (0.5 + 0.5 * dot(n, DAY)) * (0.05 + 0.10 * exp(-d / 0.08));
    c = mix(c, vec3(1.0), vC.z * 0.30);
    c = mix(c, vec3(0.80, 0.88, 0.95) * (0.55 + 0.45 * lum(c)), max(vC.w, 0.0) * 0.85);
    if (mode == 2) c = mix(c, mix(tint, vec3(1.0), 0.6), melt * 0.7);
    c = mix(c, uBridgeInk, uBridge);
    float a = in_ * vB.a * (1.0 - smoothstep(0.75, 1.0, melt));
    frag = vec4(c * a, a);
}
)";

} // namespace glacier_blocks
