#pragma once
#include "dropturn.hpp"
// FLUO's shaders (see fluo.cpp).
//
// The paint is liquid: everything wet on the wall (a splash's body, its rays, whips, droplets, the runs) is drawn as
// tapered strokes into one field, each adding exp(-distance / K), so that whatever comes near joins as a liquid does
// (a smooth union, its fillets K wide) and the colors blend where they meet. FIELD_GLSL reads it back: the distance to
// the paint's edge, the coat's thickness, its color. Paint that has stopped moving is stamped once into a persistent
// pair of buffers (the color and its coverage; the thickness and the time it was laid), over what is there.

namespace fluo_shaders {

inline const char* COMMON_GLSL = R"(
const float K = 0.075; // how far apart two shapes of wet paint join (board units)
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash22(vec2 p) { return vec2(hash12(p + 7.13), hash12(p.yx + 91.7)); }
float vnoise(vec2 p) {
#ifdef LATTICE // (a light machine: the corners baked, one fetch; folded back far out, where the lattice does not close on itself)
    p = 127.0 - abs(mod(p + 127.0, 508.0) - 254.0);
#endif
    vec2 i = floor(p), f = fract(p);
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
#ifdef LATTICE
    vec4 k = corners(i);
    return mix(mix(k.x, k.y, f.x), mix(k.z, k.w, f.x), f.y);
#else
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
#endif
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 5; i++) { s += a * vnoise(p); p = mat2(1.6, 1.2, -1.2, 1.6) * p + vec2(17.1, 9.7); a *= 0.5; }
    return s / 0.96875;
}
)";

// Reading the paint: the persistent coat, the wet field over it.
inline const char* FIELD_GLSL = R"(
uniform sampler2D uPaint, uCoat, uField;
uniform int uWetOn;
uniform float uPx;    // board units per pixel
uniform float uKeep;  // 1: the coat as it is, 0: as if there were none
uniform float uClock; // the wall's time (the paint's age)
float fieldDist(vec2 uv) { return -K * log(max(texture(uField, uv).a, 1e-5)); }
// the thickness from the distance inside the edge: a round, swollen border, then an almost level coat
float thickOf(float in_) {
    float a = clamp(in_ / 0.30, 0.0, 1.0);
    float b = clamp(in_ / 0.55, 0.0, 1.0);
    return 0.11 * sqrt(a * (2.0 - a)) + 0.05 * b * b * (3.0 - 2.0 * b);
}
// two fluorescent paints meeting: the hues blend, and stay clean
vec3 blendPaint(vec3 a, vec3 b, float t) {
    vec3 c = mix(a, b, t);
    float top = max(c.r, max(c.g, c.b)), low = min(c.r, min(c.g, c.b));
    float k = 4.0 * t * (1.0 - t);
    c -= low * 0.95 * k;
    return c * mix(1.0, mix(max(a.r, max(a.g, a.b)), max(b.r, max(b.g, b.b)), t) / max(top - low * 0.95 * k, 1e-3), k);
}
float coatAt(vec2 uv) {
    float h = texture(uCoat, uv).r * uKeep;
    if (uWetOn != 0) {
        float d = fieldDist(uv);
        h = mix(h, h * 0.45 + thickOf(-d), 1.0 - smoothstep(-uPx, uPx, d));
    }
    return h;
}
// the paint at a pixel: its color, coverage, and the time it was laid
void paintAt(vec2 uv, vec2 p, float birth, out vec3 col, out float cov, out float born) {
    vec4 o = texture(uPaint, uv) * uKeep;
    cov = o.a;
    col = o.a > 1e-3 ? o.rgb / o.a : vec3(0.0);
    born = texture(uCoat, uv).g;
    if (uWetOn == 0) return;
    vec4 f = texture(uField, uv);
    if (f.a < 0.2) return;
    float d = -K * log(f.a);
    float c = 1.0 - smoothstep(-0.8 * uPx, 0.8 * uPx, d);
    if (c <= 0.0) return;
    vec3 n = f.rgb / f.a;
    float top = max(n.r, max(n.g, n.b)), low = 0.95 * max(min(n.r, min(n.g, n.b)) - 0.18, 0.0); // (two hues blended: clean, not grey)
    n = (n - low) * top / max(top - low, 1e-3);
    // over paint still wet, the borders of the new one mix with it
    float wetUnder = cov * (1.0 - smoothstep(6.0, 20.0, uClock - born));
    float in_ = -d + 0.30 * (vnoise(p * 2.2) - 0.5) + 0.16 * (vnoise(p * 6.0) - 0.5);
    n = blendPaint(col, n, mix(1.0, 0.45 + 0.55 * smoothstep(0.0, 0.20, in_), wetUnder));
    col = mix(n, col, (1.0 - c) * wetUnder); // (over a stain, its border shows nothing of the old color)
    if (cov > 0.5) born = mix(born, birth, smoothstep(0.0, 1.0, c));
    else if (c > 0.02) born = birth;
    cov = c + cov * (1.0 - c);
}
)";

// ---------------------------------------------------------------- the wall (made once per size and per variant)
// rg: the slope of its relief (board units, x 0.5 + 0.5), b: its tone, a: how deep (joints, pits, cracks: 1 open wall).
inline const char* WALL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView; // center xy, half extents xy (board units)
uniform vec2 uRes;
uniform int uKind;  // 0 painted brick, 1 cast concrete, 2 split slate, 3 trowelled plaster
float sdBox2(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
float tone, deep;
float wallHeight(vec2 p) {
    float fine = 0.010 * (vnoise(p * 9.0) - 0.5) + 0.006 * (vnoise(p * 21.0) - 0.5);
    tone = 0.5; deep = 1.0;
    if (uKind == 0) {
        // old bricks under coats of black paint: soft arrises, thick joints, a few bricks standing out
        vec2 q = p + 0.05 * vec2(vnoise(p * 1.7) - 0.5, vnoise(p * 1.7 + 40.0) - 0.5);
        vec2 sz = vec2(3.1, 1.12);
        float row = floor(q.y / sz.y);
        q.x += (mod(row, 2.0)) * sz.x * 0.5 + (hash12(vec2(row, 3.0)) - 0.5) * 0.12;
        vec2 id = vec2(floor(q.x / sz.x), row), f = (fract(q / sz) - 0.5) * sz;
        float r = hash12(id), r2 = hash12(id + 17.0);
        float d = sdBox2(f, sz * 0.5 - vec2(0.15)) - 0.07 + 0.05 * (vnoise(p * 3.1) - 0.5);
        float body = 1.0 - smoothstep(-0.10, 0.07, d);
        float h = body * (0.085 + 0.05 * (r - 0.5) + 0.022 * dot(f, vec2(r - 0.5, r2 - 0.5) * 2.0));
        h += 0.055 * (fbm(p * 1.9) - 0.5) + 1.7 * fine;
        tone = 0.5 + 0.30 * (r2 - 0.5) + 0.5 * (fbm(p * 0.45) - 0.5);
        deep = mix(0.45, 1.0, body);
        return h;
    }
    if (uKind == 1) {
        // cast concrete: the panels of its formwork, a hole at each tie, air bubbles, the bloom of the cement
        vec2 sz = vec2(8.6, 5.4);
        vec2 q = p + vec2(0.0, 1.2);
        vec2 id = floor(q / sz + 0.5), f = q - id * sz;
        vec2 e = sz * 0.5 - abs(f);
        float joint = min(e.x, e.y) + 0.02 * (vnoise(p * 2.0) - 0.5);
        float open_ = smoothstep(0.015, 0.075, joint);
        float h = 0.05 * open_ + 0.03 * (hash12(id) - 0.5);
        vec2 t = abs(f) - (sz * 0.5 - vec2(1.25, 1.15));
        float hole = length(t);
        h -= 0.16 * (1.0 - smoothstep(0.17, 0.24, hole));
        float pits = 0.0;
        for (int k = 0; k < 2; k++) {
            float s = k == 0 ? 1.5 : 3.7;
            vec2 g = floor(p * s), o = hash22(g + float(k) * 31.0);
            float rr = 0.05 + 0.17 * pow(hash12(g + 5.0), 5.0);
            float on = step(0.45, hash12(g + 9.0 + float(k)));
            pits = max(pits, on * (1.0 - smoothstep(rr * 0.6, rr, length(fract(p * s) - 0.2 - 0.6 * o))));
        }
        h -= 0.045 * pits;
        h += 0.05 * (fbm(p * 0.8) - 0.5) + fine;
        float bloom = fbm(p * vec2(0.42, 0.2) + 3.0), run = fbm(p * vec2(1.4, 0.12) + 20.0);
        tone = 0.5 + 0.95 * (bloom - 0.5) + 0.35 * (run - 0.5) + 0.22 * (hash12(id + 2.0) - 0.5);
        deep = mix(0.35, 1.0, open_) * (1.0 - 0.75 * (1.0 - smoothstep(0.15, 0.22, hole))) * (1.0 - 0.5 * pits);
        return h;
    }
    if (uKind == 2) {
        // slabs of split slate: each cleft its own way, in shallow steps with sharp lips, finely grained
        vec2 sz = vec2(6.4, 3.7);
        vec2 q = p + vec2(0.0, 0.7);
        float row = floor(q.y / sz.y);
        q.x += (hash12(vec2(row, 7.0)) * 0.6 + mod(row, 2.0) * 0.45) * sz.x;
        vec2 id = vec2(floor(q.x / sz.x), row), f = (fract(q / sz) - 0.5) * sz;
        vec2 e = sz * 0.5 - abs(f) + 0.05 * (vnoise(p * 2.3) - 0.5);
        float joint = min(e.x, e.y);
        float r = hash12(id), a = (r - 0.5) * 1.3 + 0.35;
        vec2 u = mat2(cos(a), sin(a), -sin(a), cos(a)) * p + 40.0 * hash22(id);
        float lay = 5.0 * (0.62 * vnoise(u * vec2(0.22, 0.42)) + 0.26 * abs(2.0 * vnoise(u * vec2(0.6, 1.1)) - 1.0) + 0.12 * vnoise(u * vec2(2.4, 4.4)));
        float st = floor(lay), fr = lay - st;
        float lip = smoothstep(0.0, 0.07, fr);
        float body = smoothstep(0.03, 0.12, joint);
        float h = 0.075 * (st - 2.0 + lip) + 0.03 * fr;
        h += 0.040 * (fbm(u * vec2(0.9, 5.2)) - 0.5) + 0.018 * (vnoise(u * vec2(3.0, 17.0)) - 0.5) + 0.9 * fine;
        h = h * body + 0.10 * body;
        tone = 0.5 + 0.55 * (hash12(id + 5.0) - 0.5) + 0.25 * (hash12(vec2(st, r * 9.0)) - 0.5) + 0.5 * (fbm(u * vec2(0.4, 1.8)) - 0.5);
        deep = mix(0.35, 1.0, body) * mix(0.8, 1.0, lip);
        return h;
    }
    // plaster laid with a trowel: overlapping sweeps, each ridged along its arc
    float h = 0.0, wsum = 0.0, tn = 0.0;
    vec2 g = p / 3.4;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            vec2 c = floor(g) + vec2(i, j), o = hash22(c);
            vec2 d = g - c - o;
            float a = 6.2831 * hash12(c + 3.0);
            vec2 cen = (c + o) * 3.4 + 4.6 * vec2(cos(a), sin(a)); // the arc's center
            float rad = length(p - cen);
            float w = max(1.0 - dot(d, d), 0.0) * (0.55 + 0.45 * hash12(c + 12.0));
            w *= w; w *= w; w *= w;
            float rib = vnoise(vec2(rad * 1.9, hash12(c) * 90.0 + atan(p.y - cen.y, p.x - cen.x) * 1.5)) * 0.50 + vnoise(vec2(rad * 6.5, hash12(c) * 50.0 + atan(p.y - cen.y, p.x - cen.x) * 2.5)) * 0.33 + vnoise(vec2(rad * 17.0, hash12(c) * 70.0)) * 0.17;
            h += w * (1.25 * (rib - 0.5) + 0.8 * (hash12(c + 21.0) - 0.5));
            tn += w * hash12(c + 8.0);
            wsum += w;
        }
    h = 0.16 * h / max(wsum, 1e-9) + 0.06 * (fbm(p * 1.1) - 0.5) + 1.2 * fine;
    // here and there the coat has chipped away
    float chip = fbm(p * 0.8 + 60.0) + 0.25 * (vnoise(p * 4.0) - 0.5), off = smoothstep(0.70, 0.725, chip);
    h -= 0.07 * off;
    tone = 0.5 + 0.55 * (tn / max(wsum, 1e-9) - 0.5) + 0.5 * (fbm(p * 0.3 + 8.0) - 0.5) + 0.25 * off;
    deep = 1.0 - 0.25 * off;
    return h;
}
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float e = uView.w / uRes.y; // half a pixel
    float hx = wallHeight(p + vec2(e, 0.0)) - wallHeight(p - vec2(e, 0.0));
    float hy = wallHeight(p + vec2(0.0, e)) - wallHeight(p - vec2(0.0, e));
    wallHeight(p);
    vec2 g = clamp(vec2(hx, hy) / (2.0 * e), -1.0, 1.0);
    tone += 0.10 * (hash12(vUv * uRes) - 0.5);
    frag = vec4(g * 0.5 + 0.5, clamp(tone, 0.0, 1.0), deep);
}
)";

// ---------------------------------------------------------------- the wet field
//   a0: a xy, b xy (a stroke's ends), a1: its radius at a and at b, how rough its border is, its color's seed, a2: color (linear), how many came after,
//   a3: how much less deep it counts (many strokes at one place: the field must stay within its range)
inline const char* FIELD_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 aA0;
layout(location = 2) in vec4 aA1;
layout(location = 3) in vec4 aA2;
layout(location = 4) in vec4 aA3;
uniform mat4 uVP;
out vec2 vP;
flat out vec4 vA0, vA1, vA2, vA3;
void main() {
    vA0 = aA0; vA1 = aA1; vA2 = aA2; vA3 = aA3;
    float r = max(aA1.x, aA1.y) * (1.0 + 0.6 * aA1.z) + 0.28;
    vP = mix(min(aA0.xy, aA0.zw) - r, max(aA0.xy, aA0.zw) + r, aCorner * 0.5 + 0.5);
    gl_Position = uVP * vec4(vP, 0.0, 1.0);
}
)";
inline const char* FIELD_FS = R"(#version 330 core
in vec2 vP;
flat in vec4 vA0, vA1, vA2, vA3;
out vec4 frag;
void main() {
    vec2 p = vP;
    float R = max(vA1.x, vA1.y);
    // the border wanders (the same way for every stroke here: they stay joined)
    float amp = vA1.z * min(R, 0.9);
    if (amp > 0.004) {
        p += amp * 1.1 * (vec2(vnoise(p * 0.9), vnoise(p * 0.9 + 31.0)) - 0.5);
        p += amp * 0.6 * (vec2(vnoise(p * 2.7 + 9.0), vnoise(p * 2.7 + 57.0)) - 0.5);
    }
    vec2 a = vA0.xy, ba = vA0.zw - vA0.xy;
    float l2 = dot(ba, ba), h = l2 > 1e-7 ? clamp(dot(p - a, ba) / l2, 0.0, 1.0) : 0.0;
    float d = length(p - a - ba * h) - mix(vA1.x, vA1.y, h);
    float w = exp(-max(d, (vA3.x - 7.0) * K) / K) - 0.025;
    if (w <= 0.0) discard;
    // deep in the paint, each color holds its own ground: two poured together make veins, not a haze
    float own = 2.0 * vnoise(p * vec2(1.25, 0.95) + 1.5 * vnoise(p * 0.7) + vA1.w) - 1.0 + 0.5 * (vnoise(p * 3.3 + vA1.w) - 0.5);
    w *= exp((2.0 * own - 0.7 * vA2.a) * smoothstep(0.05, 0.4, -d)); // (the newest poured on top)
    frag = vec4(vA2.rgb * w, w);
}
)";

// ---------------------------------------------------------------- paint that has stopped, laid for good
inline const char* STAMP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//FIELD
uniform int uOut;     // 0: the color and coverage, 1: the thickness and the time it was laid
uniform float uBirth;
uniform vec4 uView;
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec3 col; float cov, born;
    paintAt(vUv, p, uBirth, col, cov, born);
    frag = uOut == 0 ? vec4(col * cov, cov) : vec4(coatAt(vUv), born, 0.0, 0.0);
}
)";

// ---------------------------------------------------------------- the light the paint throws on the wall
// GLOW_FS: the paint's color, fresh, at a small size; BLUR_FS: blurred (two passes).
inline const char* GLOW_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//FIELD
uniform vec2 uStep;
uniform float uFlare; // the hidden painting lit too (the light's drop)
uniform sampler2D uHidden;
uniform vec2 uLack;
uniform float uUpright;
uniform vec2 uLife; // the paint's life: fades from x to y seconds
void main() {
    vec3 s = vec3(0.0);
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) {
            vec2 uv = vUv + (vec2(i, j) - 1.0) * uStep * 0.333;
            vec4 o = texture(uPaint, uv);
            float born = texture(uCoat, uv).g;
            float f = 1.0 - smoothstep(uLife.x, uLife.y, uClock - born);
            if (uFlare > 0.0) f = max(f, uFlare * (1.0 - smoothstep(48.0, 90.0, uClock - born)));
            vec3 c = o.rgb * f;
            if (uFlare > 0.0) c += texture(uHidden, uv).rgb * uFlare * (1.0 - o.a * f) * ((uUpright > 0.5 ? uv.y : uv.x) < 0.5 ? uLack.x : uLack.y);
            if (uWetOn != 0) {
                vec4 f = texture(uField, uv);
                float k = smoothstep(0.7, 1.4, f.a);
                c = mix(c, f.rgb / max(f.a, 1e-3), k);
            }
            s += c;
        }
    frag = vec4(s / 9.0, 1.0);
}
)";
inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uDir;
void main() {
    vec3 s = texture(uTex, vUv).rgb;
    float n = 1.0;
    for (int i = 1; i <= 7; i++) {
        float x = float(i) / 7.0, w = exp(-3.0 * x * x);
        s += w * (texture(uTex, vUv + uDir * float(i)).rgb + texture(uTex, vUv - uDir * float(i)).rgb);
        n += 2.0 * w;
    }
    frag = vec4(s / n, 1.0);
}
)";

// ---------------------------------------------------------------- the wall and its paint
inline const char* COMPOSITE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//FIELD
uniform sampler2D uWall, uWall2, uGlowTex, uHidden, uHiddenCoat, uFlood;
uniform vec2 uLack;            // how bare each side of the wall is (upright: its foot, its top)
uniform float uUpright;
uniform float uWallLod;        // its relief as thick paint leaves it
uniform float uWallMix;        // a change of variant: from uWall2 to uWall
uniform vec2 uTexel;
uniform vec3 uLamp;            // the moving light (board units: x, y, height above the wall)
uniform vec4 uView;
uniform vec3 uWallA, uWallB;   // the wall's two tones (linear)
uniform vec3 uUvTint;          // the wall under the black light (linear)
uniform float uLight;          // the room's light (calm .. chorus)
uniform float uDark;           // the black light (0 room light .. 1 the lights off)
uniform float uFlare;          // the light's drop: how much it holds the scene (0 .. 1)
uniform vec4 uWaves;           // its waves of light: how far each of the last three has gone, the first one's
uniform vec3 uWaveHow;         // how strong each is
uniform vec2 uWaveFrom;
uniform float uStay;           // the hidden splashes after the drop: stains, sinking
uniform float uShiver;         // the paint trembling before a drop, swaying in it
uniform float uTime;
uniform vec4 uLife;            // the paint is fresh until x, sunk into the wall by y; its stain fades from z to w (s)
uniform float uSlow;
uniform vec4 uWell;            // center xy, half extents xy
uniform float uPanel;
uniform vec4 uColL, uColR;     // the HUD columns (x0 y0 x1 y1)
uniform float uColHold;        // how much the paint is held back in them
uniform vec4 uText[32];        // the HUD's lines (x0 y0 x1 y1): the paint is held back under them
uniform int uTextN;
uniform float uBridge;
uniform vec3 uBridgeColor;
uniform float uDim, uFade;
float sdBox(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
float inRect(vec2 p, vec4 r, float soft) {
    vec2 c = (r.xy + r.zw) * 0.5, h = abs(r.zw - r.xy) * 0.5;
    return 1.0 - smoothstep(-soft, soft, sdBox(p - c, h));
}
float fbm2(vec2 p) { return 0.68 * vnoise(p) + 0.32 * vnoise(p * 2.3 + 5.0); }
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec4 w = texture(uWall, vUv);
    if (uWallMix < 1.0) w = mix(texture(uWall2, vUv), w, uWallMix);
    float well = inRect(p, vec4(uWell.xy - uWell.zw, uWell.xy + uWell.zw), 0.35) * uPanel;
    float cols = max(inRect(p, uColL, 1.6), inRect(p, uColR, 1.6)) * uPanel;
    // calmer behind the well
    vec2 slope = (w.rg - 0.5) * 2.0 * (1.0 - 0.72 * well);
    float deep = mix(w.a, 1.0, 0.6 * well), tone = mix(w.b, 0.5, 0.5 * well);
    vec3 Nw = normalize(vec3(-slope * 1.5, 1.0));
    vec3 alb = mix(uWallB, uWallA, tone) * deep;

    // the lamp, raking over the wall; the black light's tubes, above it
    vec3 toL = uLamp - vec3(p, 0.0);
    vec3 L = normalize(toL);
    float fall = 1.0 / (1.0 + dot(toL.xy, toL.xy) / 260.0);
    vec3 U = normalize(vec3(-0.25, 0.75, 0.75));
    float vign = 1.0 - 0.4 * smoothstep(0.45, 1.25, length((vUv - 0.5) * vec2(1.7, 1.7)));
    float top = 0.75 + 0.45 * smoothstep(-uView.w, uView.w * 1.1, p.y);
    float lamp = max(dot(Nw, L), 0.0) * fall;
    vec3 lit = alb * (0.35 * top + 1.9 * lamp) * uLight * vign;
    float uvd = 0.35 + 0.95 * max(dot(Nw, U), 0.0);
    vec3 uvWall = (alb * 0.25 + uUvTint * (0.45 + 0.9 * tone) * deep) * uvd * vign * top;
    float panel = 1.0 - 0.42 * well;
    // the drop: the wall all but dark first, then waves of black light leaving the foot of the well, each front bright, what
    // it has passed staying lit
    float lightOn = 1.0, front = 0.0;
    if (uFlare > 0.0) {
        float d = length((p - uWaveFrom) * vec2(1.0, 0.86)) + 1.6 * (vnoise(p * 0.22 + 3.0) - 0.5);
        float base = 1.0 - smoothstep(uWaves.w - 6.5, uWaves.w + 0.8, d);
        for (int i = 0; i < 3; i++) {
            float x = uWaves[i] - d;
            front += uWaveHow[i] * smoothstep(-1.5, 5.0, x) * exp(-max(x - 5.0, 0.0) / 7.0);
        }
        front = min(front, 1.6);
        lightOn = mix(1.0, 0.10 + 0.88 * base + 0.50 * front, uFlare);
        uvWall *= mix(1.0, 0.20 + 0.24 * base + 0.72 * front, uFlare);
    }

    // the paint
    vec3 c; float cov, born;
    paintAt(vUv, p, uClock, c, cov, born);
    float near = (1.0 - smoothstep(-0.2, 1.3, sdBox(p - (uWell.xy - vec2(0.0, 2.0)), uWell.zw + vec2(0.0, 2.0)))) * uPanel;
    float txt = 0.0;
    for (int i = 0; i < uTextN; i++) txt = max(txt, inRect(p, uText[i], 0.9));
    float sub = (1.0 - 0.97 * near) * (1.0 - uColHold * cols) * (1.0 - 0.9 * txt);
    float fresh = 1.0 - smoothstep(uLife.x, uLife.y, uClock - born);

    // the wall takes the paint's light, and its shadow
    vec3 glow = texture(uGlowTex, vUv).rgb;
    vec3 col = mix(lit, uvWall, uDark) * panel;
    float rel = 0.55 + 0.6 * tone;
    col += glow * (alb * 2.2 + 0.012) * rel * deep * (0.55 + 0.75 * uDark) * (0.7 + 0.6 * dot(Nw, vec3(0.0, 0.5, 0.86))) * (1.0 - 0.85 * near) * (1.0 - 0.5 * cols) * mix(1.0, 2.9 * max(lightOn - 0.1, 0.0), uFlare);
    if (uFlare > 0.0) {
        vec3 fl = texture(uFlood, vUv).rgb;
        fl = max(fl - 0.75 * min(fl.r, min(fl.g, fl.b)), 0.0);
        float most = max(fl.r, max(fl.g, fl.b));
        fl *= smoothstep(0.0, 0.05, most) / (0.10 + most); // (far from the paint too, and never burnt near it)
        float lit_ = max(lightOn - 0.1, 0.0) * uFlare * uDark;
        vec3 brick = (alb * 5.0 + 0.055) * (0.45 + 1.1 * tone) * deep * (0.10 + 1.35 * pow(max(dot(Nw, U), 0.0), 1.5));
        col += fl * brick * lit_ * (0.45 + 0.75 * front) * vign * (1.0 - 0.88 * near) * (1.0 - 0.55 * cols);
    }
    vec2 sh = normalize(mix(L.xy, U.xy, uDark) + 1e-4) * 0.13 / (2.0 * uView.zw);
    float shade = smoothstep(0.02, 0.14, texture(uCoat, vUv + sh).r) * (1.0 - smoothstep(uLife.x, uLife.y, uClock - texture(uCoat, vUv + sh).g));
    if (uWetOn != 0) shade = max(shade, 1.0 - smoothstep(-0.10, 0.02, fieldDist(vUv + sh)));
    col *= 1.0 - 0.55 * shade * sub;

    // the painting hidden in the wall, giving its light under the waves: the wall's own matter shining
    if (uStay > 0.0) {
        vec4 hd = texture(uHidden, vUv);
        if (hd.a > 0.002) {
            vec2 t2 = uTexel * 1.5;
            vec2 gh = vec2(texture(uHiddenCoat, vUv + vec2(t2.x, 0.0)).r - texture(uHiddenCoat, vUv - vec2(t2.x, 0.0)).r,
                           texture(uHiddenCoat, vUv + vec2(0.0, t2.y)).r - texture(uHiddenCoat, vUv - vec2(0.0, t2.y)).r) / (3.0 * uPx);
            vec3 hc = hd.rgb / hd.a;
            float bare = (uUpright > 0.5 ? p.y - uView.y : p.x) < 0.0 ? uLack.x : uLack.y;
            float du = max(dot(normalize(vec3(-0.6 * clamp(gh, -1.5, 1.5) - slope * 1.1, 1.0)), U), 0.0);
            float vh = fbm(p * vec2(1.1, 0.7) + 2.0 * vec2(vnoise(p * 0.5), vnoise(p * 0.5 + 20.0)));
            vec3 li = hc * (0.30 + 0.85 * du) * (0.70 + 0.62 * vh) * (0.45 + 0.55 * deep) * (0.80 + 0.35 * tone);
            float seen = max(lightOn - 0.09, 0.0) * 1.15 * uFlare * uDark * sub * vign * bare;
            // the drop over, a deep stain is left of it, sinking slowly
            vec3 hs = hc / max(max(hc.r, max(hc.g, hc.b)), 1e-3);
            hs.g *= mix(1.0, 0.72, smoothstep(0.3, 0.9, min(hs.r, hs.g)));
            vec3 left = hs * (0.034 + 0.050 * tone) * deep * mix((0.5 + 1.6 * lamp) * uLight, uvd * 1.3 * min(lightOn, 1.0), uDark) * vign;
            col = mix(col, left, 0.72 * uStay * hd.a * (0.35 + 0.65 * sub) * bare);
            col = mix(col, col * (1.0 - min(seen, 0.9)) + li * seen, hd.a);
        }
    }

    if (cov > 0.002) {
        // the relief: the coat's own, the wall's showing through where it is thin
        vec2 ex = vec2(uTexel.x, 0.0), ey = vec2(0.0, uTexel.y);
        float hx = coatAt(vUv + ex) - coatAt(vUv - ex);
        float hy = coatAt(vUv + ey) - coatAt(vUv - ey);
        float h = coatAt(vUv);
        vec2 g = clamp(vec2(hx, hy) / (2.0 * uPx), -2.2, 2.2);
        // the coat lies unevenly, in long swells; it has filled the wall's fine grain
        float full = smoothstep(0.05, 0.13, h);
        vec2 q0 = p * 1.15 + 0.7 * vec2(vnoise(p * 0.8), vnoise(p * 0.8 + 11.0));
        float e0 = 0.05, m0 = fbm2(q0);
        g += full * 0.20 * vec2(fbm2(q0 + vec2(e0, 0.0)) - m0, fbm2(q0 + vec2(0.0, e0)) - m0) / e0;
        vec2 under = (textureLod(uWall, vUv, uWallLod).rg - 0.5) * 2.0;
        // trembling, swaying: slow ripples run in the wet coat
        if (uShiver > 0.001) {
            vec2 q = p * 1.5 + vec2(0.0, uTime * 0.9);
            float e = 0.06, n0 = vnoise(q);
            g += uShiver * fresh * vec2(vnoise(q + vec2(e, 0.0)) - n0, vnoise(q + vec2(0.0, e)) - n0) / e * smoothstep(0.03, 0.12, h);
        }
        vec3 N = normalize(vec3(-g - mix(slope * 1.2, under * 0.75, smoothstep(0.02, 0.10, h)), 1.0));
        // the colors run in it: a little lighter and deeper, along the pour
        float vein = fbm(p * vec2(1.3, 0.8) + 2.0 * vec2(vnoise(p * 0.5), vnoise(p * 0.5 + 20.0)));
        float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
        vec3 base = c * (0.80 + 0.42 * vein);
        // fluorescent: it gives its color back wherever light falls on it, the more the thicker
        float body = mix(0.78, 1.0, smoothstep(0.0, 0.13, h));
        float dl = max(dot(N, L), 0.0), du = max(dot(N, U), 0.0);
        vec3 room = base * body * (0.56 + 0.52 * dl * (0.55 + 0.6 * fall)) * uLight;
        vec3 uv = base * body * (0.26 + 0.98 * du) * 1.12 * lightOn;
        // the gloss: the lamp's glint, the long tubes reflected in the wet coat
        vec3 V = vec3(0.0, 0.0, 1.0), H = normalize(L + V);
        float nh = max(dot(N, H), 0.0);
        vec3 R = reflect(-V, N);
        float tube = smoothstep(0.10, 0.0, abs(R.y - 0.62)) * smoothstep(0.75, 0.2, abs(R.x + 0.05));
        float tube2 = smoothstep(0.05, 0.0, abs(R.y - 0.80)) * smoothstep(0.5, 0.1, abs(R.x + 0.05));
        float spec = 0.55 * pow(nh, 90.0) * fall + 0.05 * pow(nh, 10.0);
        float gl = tube + 0.6 * tube2;
        vec3 wet = mix(room, uv, uDark) + mix(vec3(0.95, 0.97, 1.0) * (spec + 0.30 * gl) * uLight,
                                             mix(vec3(0.80, 0.78, 1.0), uUvTint / max(max(uUvTint.r, max(uUvTint.g, uUvTint.b)), 1e-3), 0.35) * (0.35 * spec + 0.42 * gl) * min(lightOn, 1.0), uDark);
        wet = mix(wet, vec3(lum) * 0.5 + 0.25 * vec3(spec), 0.8 * uSlow);
        // dry, it has sunk into the wall: a deep stain, the wall's own relief and light on it
        vec3 st = c / max(max(c.r, max(c.g, c.b)), 1e-3);
        st.g *= mix(1.0, 0.72, smoothstep(0.3, 0.9, min(st.r, st.g))); // (a yellow sinks to amber)
        float old = 1.0 - smoothstep(uLife.z, uLife.w, uClock - born);
        vec3 stain = mix(col, st * (0.030 + 0.045 * tone) * deep * mix((0.5 + 1.6 * lamp) * uLight, uvd * 1.3, uDark) * vign, 0.72 * old);
        stain = mix(stain, col, 0.6 * uSlow);
        if (uFlare > 0.0) {
            float late = 1.0 - smoothstep(48.0, 90.0, uClock - born);
            vec3 li = c * (0.34 + 0.80 * max(dot(normalize(vec3(-0.55 * g - under * 0.9, 1.0)), U), 0.0)) * (0.72 + 0.5 * vein) * (0.55 + 0.45 * deep);
            stain = mix(stain, li * max(lightOn - 0.09, 0.0) * 1.1 * vign, uFlare * uDark * late);
        }
        // it goes from the thin parts and the drops first, by the wall's grain, the heavy ones last: it never greys
        float hold = 0.55 * smoothstep(0.03, 0.17, h) + 0.28 * vnoise(p * 2.4 + 6.0) + 0.17 * vnoise(p * 8.0) + 0.35 * (deep - 0.8) - 0.10 * dot(slope, vec2(0.4, 0.9));
        float k = smoothstep(0.0, 0.11, fresh * 1.35 - (1.0 - hold) * 0.95 * (1.0 - fresh) - 0.12) * sub;
        vec3 paint = mix(mix(col, stain, 0.35 + 0.65 * sub), wet * vign, k);
        col = mix(col, paint, cov);
    }

    // a soft shoulder for the brightest paint, by the brightest channel: it keeps its hue
    float m = max(col.r, max(col.g, col.b));
    if (m > 0.75) col *= (0.75 + 0.25 * (1.0 - exp(-(m - 0.75) / 0.25))) / m;
    col = mix(col, uBridgeColor, uBridge);
    col *= (1.0 - 0.55 * uDim) * uFade;
    vec3 s = pow(max(col, 0.0), vec3(1.0 / 2.2));
    s += (hash12(gl_FragCoord.xy) - 0.5) / 255.0; // (no bands in the dark)
    frag = vec4(s, 1.0);
}
)";

// ---------------------------------------------------------------- the play: pieces, ghost, specks
// Instanced quads in board space.
//   a0: center xy, quad half extents xy
//   a1: color (linear), alpha
//   a2: kind (0 cell, 1 ghost cell, 3 dot, 4 line), mask (cell: same-piece neighbors),
//       rotation, glow
//   a3: kind's parameters (cell: scale, flash; ring: radius, width, fill, ready; dot: radius; line: half length, half
//       width)
inline const char* PLAY_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 aA0;
layout(location = 2) in vec4 aA1;
layout(location = 3) in vec4 aA2;
layout(location = 4) in vec4 aA3;
uniform mat4 uVP;
out vec2 vL;
flat out vec4 vA1, vA2, vA3;
void main() {
    vA1 = aA1; vA2 = aA2; vA3 = aA3;
    vec2 l = aCorner * aA0.zw;
    vL = l;
    float c = cos(aA2.z), s = sin(aA2.z);
    vec2 w = aA0.xy + vec2(c * l.x - s * l.y, s * l.x + c * l.y);
    gl_Position = uVP * vec4(w, 0.0, 1.0);
}
)";
inline const char* PLAY_FS = R"(#version 330 core
in vec2 vL;
flat in vec4 vA1, vA2, vA3;
out vec4 frag;
uniform float uPx;
uniform float uMul;     // dim and fade
uniform float uBridge;  // 0 .. 1: the cells drawn plainly in the bridge's ink
uniform vec3 uBridgeInk;
// A cell whose sides toward its own piece's neighbors run to the cell's edge (the piece reads as one shape) and
// whose free corners are rounded. mask bits: L R D U (y up), LD RD LU RU.
// ext: how far a side toward a neighbor runs past the cell's edge (a little for the coverage, far for the shading,
// so the seam between two cells of a piece neither shows a hairline nor a rim).
float cellSdf(vec2 p, int m, float s, float ext) {
    float gap = 0.075 * s, h = 0.5 * s, rr = 0.17 * s;
    float l = (m & 1) != 0 ? h + ext : h - gap;
    float r = (m & 2) != 0 ? h + ext : h - gap;
    float dn = (m & 4) != 0 ? h + ext : h - gap;
    float up = (m & 8) != 0 ? h + ext : h - gap;
    vec2 c = vec2((r - l) * 0.5, (up - dn) * 0.5), b = vec2((r + l) * 0.5, (up + dn) * 0.5);
    vec2 q = p - c;
    bool sx = p.x > 0.0, sy = p.y > 0.0;
    bool freeX = sx ? (m & 2) == 0 : (m & 1) == 0;
    bool freeY = sy ? (m & 8) == 0 : (m & 4) == 0;
    float rad = (freeX && freeY) ? rr : 0.0;
    vec2 d = abs(q) - b + rad;
    float sd = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - rad;
    // a concave corner of the piece (two neighbors, no diagonal: the inside of an L, the joints of a T): the
    // quadrant beyond it is carved out (its two sides run on into the neighbors' edges, with a small fillet), so the
    // shape's edge, its rim and its shading go on around the corner instead of stopping at a flat patch
    const ivec4 SX = ivec4(1, 2, 1, 2), SY = ivec4(4, 4, 8, 8), DG = ivec4(16, 32, 64, 128);
    const vec4 QX = vec4(-1.0, 1.0, -1.0, 1.0), QY = vec4(-1.0, -1.0, 1.0, 1.0);
    float fr = 0.06 * s, c0 = h - gap;
    for (int i = 0; i < 4; i++) {
        if ((m & SX[i]) == 0 || (m & SY[i]) == 0 || (m & DG[i]) != 0) continue;
        vec2 pq = vec2(p.x * QX[i], p.y * QY[i]);
        vec2 dq = vec2(c0 + fr) - pq;
        float sq = length(max(dq, 0.0)) + min(max(dq.x, dq.y), 0.0) - fr;
        sd = max(sd, -sq);
    }
    return sd;
}
)" DROP_TURN_GLSL R"(void main() {
    int kind = int(vA2.x + 0.5);
    vec3 col = vA1.rgb;
    float alpha = vA1.a;
    vec2 p = vL;
    float aa = uPx * 0.9;
    vec3 outc;
    float a;
    if (kind == 0 || kind == 1) {
        float s = vA3.x;
        int m = int(vA2.y + 0.5);
        float d = cellSdf(p, m, s, 0.06 * s + 2.0 * aa);
        float ds = cellSdf(p, m, s, 10.0);
        if (kind == 1) { // the ghost: a thin outline of the piece's shape and a faint tint
            float line = 1.0 - smoothstep(0.025 * s - aa, 0.025 * s + aa, abs(ds + 0.04 * s)) * 1.0;
            line *= 1.0 - smoothstep(-aa, aa, d);
            float fill = (1.0 - smoothstep(-aa, aa, d)) * 0.07;
            a = (line * 0.75 + fill) * alpha;
            outc = col;
        } else {
            // each cell draws only its own square toward its neighbors (they draw theirs: no doubled seams)
            float hs = 0.5 * s + aa; // (overlapping by a pixel: no seam)
            if (((m & 1) != 0 && p.x < -hs) || ((m & 2) != 0 && p.x > hs) || ((m & 4) != 0 && p.y < -hs) ||
                ((m & 8) != 0 && p.y > hs)) discard;
            float inside = 1.0 - smoothstep(-aa, aa, d);
            if (inside <= 0.0) discard;
            // the coat: flat fluo color, its edges a touch hotter, the top edges catching the light (a glossy
            // wet rim), the bottom ones a little deeper
            // (the drop: fresh paint running down over it)
            col = turned(col, vA3.z, clamp(0.5 - p.y / s + 0.16 * sin(p.x / s * 9.0 + vA3.w), 0.0, 1.0), 0.4);
            vec2 gr = vec2(dFdx(ds), dFdy(ds));
            vec2 n = length(gr) > 1e-6 ? normalize(gr) : vec2(0.0);
            float rim = smoothstep(-0.13 * s, 0.0, ds);
            outc = col * (1.0 + 0.22 * rim);
            outc = mix(outc, vec3(1.0), rim * max(n.y, 0.0) * 0.32);
            outc *= 1.0 - rim * max(-n.y, 0.0) * 0.25;
            // compartments: each cell a little bag of paint, puffed (its top slopes catching the light, its lower
            // ones deeper), the bags welded together along pinched seams where the piece's cells meet
            vec2 qq = 0.5 * s - abs(p);
            float e = min(qq.x, qq.y);
            bool shared = qq.x < qq.y ? (p.x < 0.0 ? (m & 1) != 0 : (m & 2) != 0) : (p.y < 0.0 ? (m & 4) != 0 : (m & 8) != 0);
            // a pillow: h = (1 - u^4)(1 - v^4) over the cell, lit by its smooth slopes (no facets)
            vec2 uv = clamp(p / (0.5 * s), -1.0, 1.0);
            vec2 u4 = 1.0 - uv * uv * uv * uv;
            vec2 grad = vec2(-4.0 * uv.x * uv.x * uv.x * u4.y, -4.0 * uv.y * uv.y * uv.y * u4.x);
            float lit = clamp(dot(-grad, vec2(-0.33, 0.94)) * 0.35, -1.0, 1.0);
            float crease = shared ? 1.0 - smoothstep(0.0, 0.07 * s, e) : 0.0;
            outc *= (0.95 + 0.3 * lit) * (1.0 - 0.5 * crease * crease);
            outc = mix(outc, vec3(1.0), 0.3 * smoothstep(0.3, 1.0, lit) * (1.0 - rim));
            // the weld: a fine line of the bag's plastic along the seam
            outc = mix(outc, col * 0.45, shared ? (1.0 - smoothstep(0.004 * s, 0.004 * s + aa, e)) * 0.7 : 0.0);
            outc *= 1.0 + 1.2 * vA3.y; // just set down: it brightens
            a = inside * alpha;
        }
    } else if (kind == 3) { // a speck of paint
        float d = length(p) - vA3.x;
        a = (1.0 - smoothstep(-aa, aa, d)) * alpha;
        outc = col;
    } else { // a line
        vec2 q = abs(p) - vec2(vA3.x, vA3.y);
        float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
        a = (1.0 - smoothstep(-aa, aa, d)) * alpha;
        outc = col;
    }
    outc = mix(outc, uBridgeInk, uBridge);
    outc *= uMul;
    vec3 srgb = pow(max(outc, 0.0), vec3(1.0 / 2.2));
    frag = vec4(srgb * a, a);
}
)";

inline const char* PANEL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform vec2 uRes;
void main() { gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0); }
)";
inline const char* PANEL_FS = R"(#version 330 core
out vec4 frag;
uniform vec4 uColor; // premultiplied
void main() { frag = uColor; }
)";

} // namespace fluo_shaders
