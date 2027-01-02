#pragma once
#include "dropturn.hpp"
// SAKURA's shaders: a drawing painted once (PAINT), a drawing on the page (SCENE), the sky and the water (SKY), the sheets,
// the blocks, the petals and the words (PAGE).
namespace sakura_shaders {

inline const char* PAINT_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec2 aP;
layout(location = 3) in vec4 aA;
layout(location = 4) in vec4 aB;
uniform vec4 uBox;
out vec2 vUv;
out vec2 vAt;
out vec2 vP;
out vec4 vA;
out vec4 vB;
void main() {
    vUv = aUv;
    vP = aP;
    vA = aA;
    vB = aB;
    vAt = aPos;
    gl_Position = vec4((aPos - uBox.xy) / (uBox.zw - uBox.xy) * 2.0 - 1.0, 0.0, 1.0);
}
)";

// aA: green, earth, blue, strength; aB: ink, rose, red, cover. Kinds, in vP.y: < 0 a fill, 0..: a stroke (its softness in
// pixels), 100..: a blob (its softness, tenths).
inline const char* PAINT_FS = R"(#version 330 core
in vec2 vUv;
in vec2 vAt;
in vec2 vP;
in vec4 vA;
in vec4 vB;
layout(location = 0) out vec4 o0;
layout(location = 1) out vec4 o1;
uniform float uPpu;
uniform vec2 uSeed;
float hash(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fbm(vec2 p) { return 0.5 * noise(p) + 0.27 * noise(p * 2.1 + 7.0) + 0.15 * noise(p * 4.3 + 3.0) + 0.08 * noise(p * 8.9); }
void main() {
    vec2 at = vAt + uSeed;
    float m = vA.a, ink = vB.r;
    vec3 wash = vA.rgb;
    if (vP.y < 0.0) {
        m *= 1.0;
    } else if (vP.y < 99.0) {
        float d = abs(vUv.x);
        if (vP.y < 1.5) m *= clamp(vP.x + 0.5 - d, 0.0, 1.0) * min(1.0, 2.0 * vP.x);
        else m *= 1.0 - smoothstep(vP.x - vP.y, vP.x, d);
    } else {
        float soft = (vP.y - 100.0) * 0.1, r = length(vUv) + 0.42 * (fbm(at * vP.x) - 0.5);
        m *= 1.0 - smoothstep(1.0 - soft, 1.0, r);
        wash *= 1.0 + 0.45 * smoothstep(0.55, 0.85, r) * (1.0 - soft);
    }
    // (the pen's ink a little dry, its grain that of the paper; a wash pools and granulates)
    if (ink > 0.0) m *= 0.80 + 0.28 * smoothstep(0.25, 0.6, noise(vAt * uPpu * 0.55)) - 0.14 * noise(vAt * uPpu * 0.12);
    float pool = fbm(at * 0.55), fine = noise(vAt * uPpu * 0.45);
    wash *= 0.58 + 0.84 * pool + 0.16 * (fine - 0.5);
    m = clamp(m, 0.0, 1.0);
    o0 = vec4(wash * m, vB.a * m);
    o1 = vec4(ink * m, vB.g * m, vB.b * m, vB.a * m);
}
)";

inline const char* SCENE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform vec4 uRect;
uniform vec2 uRes;
out vec2 vUv;
out vec2 vPx;
void main() {
    vUv = aPos;
    vPx = mix(uRect.xy, uRect.zw, aPos);
    gl_Position = vec4(vPx.x / uRes.x * 2.0 - 1.0, 1.0 - vPx.y / uRes.y * 2.0, 0.0, 1.0);
}
)";

// Washes: each takes its own light out of the paper's. uSink: what absorbs, by wash.
inline const char* SCENE_FS = R"(#version 330 core
in vec2 vUv;
in vec2 vPx;
out vec4 o;
uniform sampler2D uWashT;
uniform sampler2D uInkT;
uniform sampler2D uGrain;
uniform vec3 uPaper;
uniform vec3 uInk;
uniform vec3 uTake[3];
uniform vec3 uRose;
uniform vec3 uRed;
uniform vec4 uAmount; // the ink, the washes, how far in the blossoming (-1: not a blossom's drawing), the air before it
uniform vec3 uMirror; // a reflection: how much of it, its ripples' height, their time
uniform float uUnit;
// A drawing read at a fraction of a pixel, along its way (Catmull-Rom in three reads): as it scrolls, its fine strokes stay as
// sharp at each frame, where a plain read blurs them one frame out of two.
vec4 along(sampler2D t, vec2 uv) {
    float w = float(textureSize(t, 0).x), x = uv.x * w, c = floor(x - 0.5) + 0.5, f = x - c;
    float w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w3 = f * f * (-0.5 + 0.5 * f), w2 = f * (0.5 + f * (2.0 - 1.5 * f)), m = 1.0 - w0 - w3;
    return max(vec4(0.0), texture(t, vec2((c - 1.0) / w, uv.y)) * w0 + texture(t, vec2((c + w2 / m) / w, uv.y)) * m + texture(t, vec2((c + 2.0) / w, uv.y)) * w3);
}
void main() {
    vec2 uv = vUv;
    float fade = 1.0;
    if (uMirror.x > 0.0) {
        float y = vPx.y / uUnit, b = sin(y * 9.0 + uMirror.z * 1.3) + sin(y * 15.7 - uMirror.z * 0.9 + 2.0);
        uv.x += b * uMirror.y * (0.3 + 0.7 * vUv.y);
        fade = uMirror.x * (1.0 - smoothstep(0.35, 1.0, vUv.y)) * (0.72 + 0.28 * smoothstep(-1.2, 0.6, b));
    }
    vec4 a = texture(uWashT, uv), b = min(vec4(1.0), along(uInkT, uv));
    float cover = b.a;
    if (uAmount.z >= 0.0) {
        float thr = b.b / max(b.a, 0.004);
        cover *= smoothstep(thr, thr + 0.10, uAmount.z * 1.12);
        b.b = 0.0;
    }
    float inv = 1.0 / max(b.a, 0.004);
    vec3 wash = a.rgb * inv * uAmount.y;
    vec3 c = uPaper * exp(-(uTake[0] * wash.r + uTake[1] * wash.g + uTake[2] * wash.b));
    c = mix(c, uRose, min(1.0, b.g * inv * (uAmount.z >= 0.0 ? 1.0 : uAmount.y)));
    c = mix(c, uRed, min(1.0, b.b * inv * uAmount.y));
    c = mix(c, uInk, min(1.0, b.r * inv) * uAmount.x);
    c = mix(c, uPaper, uAmount.w);
    c *= 0.965 + 0.07 * texture(uGrain, vPx / 256.0).r;
    cover *= fade;
    o = vec4(c * cover, cover);
}
)";

// The sky's wash, paler toward the horizon, and the water's under it, in long streaks; the sun or the moon.
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 o;
uniform sampler2D uGrain;
uniform vec3 uPaper;
uniform vec3 uSky;    // what the sky's wash takes of the light
uniform vec3 uWater;  // and the water's
uniform vec3 uRed;
uniform vec4 uDisc;   // the sun or the moon: where (board units), its radius, how red
uniform vec4 uView;   // the middle of the view and its half extents (board units)
uniform vec4 uMove;   // the horizon, the sky's scroll and the water's (board units), pixels a unit
uniform vec3 uAmount; // the washes, the night, the water's depth below the horizon
void main() {
    vec2 at = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec2 px = vec2(vUv.x, 1.0 - vUv.y) * uView.zw * 2.0 * uMove.w;
    float grain = texture(uGrain, px / 256.0).r, v = at.y - uMove.x, fine = texture(uGrain, px / 512.0 + 0.3).g - 0.5;
    vec3 c;
    if (v > 0.0) {
        vec2 q = vec2(at.x + uMove.y, at.y * 2.0);
        float n = texture(uGrain, q / vec2(150.0, 88.0)).b, m = texture(uGrain, q / vec2(97.0, 41.0) + 0.37).b, t = v / (uView.y + uView.w - uMove.x);
        float d = smoothstep(0.06, 0.95, t) * (0.50 + 0.95 * n) + 0.08;
        d *= 0.86 + 0.24 * smoothstep(0.40, 0.56, m + 0.25 * (n - 0.5) + 0.06 * fine); // (a second wash, its edge dried)
        c = uPaper * exp(-uSky * d * uAmount.x * (1.0 + 0.10 * fine));
        if (uDisc.z > 0.0) {
            float r = length(at - uDisc.xy) + 0.10 * (n - 0.5) + 0.03 * fine, e = smoothstep(uDisc.z, uDisc.z - 0.07, r);
            vec3 k = mix(mix(uPaper * 1.5 + 0.12, vec3(1.0, 0.985, 0.93), 0.75), uRed, uDisc.w);
            c += uAmount.y * (1.0 - uDisc.w) * vec3(0.16, 0.18, 0.20) * exp(-max(0.0, r - uDisc.z) * 0.55) * (1.0 - e);
            c = mix(c, k * (0.93 + 0.12 * m), e);
        }
    } else {
        float w = -v / uAmount.z;
        vec2 q = vec2(at.x + uMove.z, at.y);
        float a = texture(uGrain, vec2(q.x / 150.0, q.y / 9.0)).b, b = texture(uGrain, vec2(q.x / 90.0 + 0.4, q.y / 4.2)).b;
        float d = (0.22 + 0.78 * smoothstep(0.0, 0.9, w)) * (0.35 + 1.15 * a);
        d *= 0.74 + 0.44 * smoothstep(0.38, 0.52, b + 0.06 * fine);
        d += 0.35 * exp(-w * 26.0);
        c = uPaper * exp(-uWater * d * uAmount.x * (1.0 + 0.10 * fine));
        if (uDisc.z > 0.0) { // (on the water, broken up)
            float y = 2.0 * uMove.x - at.y, r = abs(at.x - uDisc.x + 0.5 * sin(at.y * 11.0)) / max(0.3, uDisc.z);
            float e = (1.0 - smoothstep(0.5, 1.0, r)) * smoothstep(0.46, 0.52, b) * (1.0 - smoothstep(0.0, 0.9, w)) * 0.55;
            c = mix(c, mix(uPaper * 1.5, uRed, uDisc.w), e);
        }
    }
    c *= 0.965 + 0.07 * grain;
    o = vec4(c, 1.0);
}
)";

inline const char* PAGE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aP;
layout(location = 3) in vec4 aC;
layout(location = 4) in float aKind;
uniform vec2 uRes;
out vec2 vUv;
out vec2 vPx;
out vec4 vP;
out vec4 vC;
flat out int vKind;
void main() {
    vUv = aUv;
    vPx = aPos;
    vP = aP;
    vC = aC;
    vKind = int(aKind + 0.5);
    gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0);
}
)";

// (the kinds as SakuraWorld::Kind)
inline const char* PAGE_FS = R"(#version 330 core
in vec2 vUv;
in vec2 vPx;
in vec4 vP;
in vec4 vC;
flat in int vKind;
out vec4 o;
uniform sampler2D uGrain;
uniform sampler2D uFont;
uniform vec3 uInk;
uniform vec3 uPaper;
uniform vec4 uBridge; // the stack's plain color in a change of world, how far
)" DROP_TURN_GLSL R"(
// A cell, filling its square: a thick ink outline (two that touch share it), a wide bevel whose inner edge is drawn by hand,
// dark and hatched with the pen on its left and along its foot, a face of grainy wash, hatched too on some.
vec4 block() {
    float S = vP.x, px = 1.0 / S;
    vec2 p = vUv, c = p - 0.5, seed = vec2(vP.y * 0.137, vP.y * 0.291);
    vec4 g = texture(uGrain, p * 0.17 + seed);
    float soft = texture(uGrain, p * 0.05 + seed.yx).b, own = fract(vP.y * 0.381 + 0.13);
    vec2 q = abs(c);
    float a = clamp((0.5 - max(q.x, q.y)) * S + 0.5, 0.0, 1.0);
    vec3 to = turned(vC.rgb, vP.z, 0.25 + 0.55 * length(c) + 0.55 * (soft - 0.35), 0.0);
    // the outline: thick, its inner corners round, its width a little the hand's
    float wob = texture(uGrain, p * 0.021 + seed).b - 0.4;
    vec2 b = q - (0.5 - 0.09);
    float in0 = 0.09 - length(max(b, 0.0)) - min(max(b.x, b.y), 0.0) - max(0.034 + 0.018 * wob, 1.0 * px);
    // the face: its sides bowed in a little, uneven
    bool flank = q.x > q.y;
    float along = flank ? c.y : c.x, k = flank ? (c.x < 0.0 ? 0.0 : 1.0) : (c.y < 0.0 ? 2.0 : 3.0);
    float hand = texture(uGrain, vec2(along * 0.06 + 0.23 * k, 0.37 * k) + seed).b - 0.4;
    float ring = 0.145 + 0.020 * (1.0 - 9.0 * along * along) + 0.040 * hand;
    float inFace = in0 - ring, onRing = clamp(0.5 - inFace * S, 0.0, 1.0);
    float wash = 1.0 + 0.13 * (soft - 0.4) + 0.13 * (g.g - 0.5) + 0.05 * (g.r - 0.5);
    vec3 face = to * wash;
    face = mix(face, vec3(1.0, 0.99, 0.95), 0.08 * smoothstep(0.5, 0.0, length(p - vec2(0.45, 0.40))));
    // the bevel, the light from above
    float deep = smoothstep(0.15, 1.0, in0 / ring); // (it sinks toward the face)
    float lit = flank ? (c.x < 0.0 ? mix(1.0, 0.72, deep) : mix(1.04, 0.80, deep)) : (c.y < 0.0 ? mix(1.05, 0.96, deep) : mix(0.98, 0.72, deep));
    vec3 bevel = to * lit * (1.0 + 0.16 * (soft - 0.4) + 0.14 * (g.g - 0.5));
    if (!flank && c.y < 0.0) bevel = mix(bevel, vec3(1.0, 0.99, 0.95), 0.10);
    // the pen's hatching
    float u = (p.x + p.y) * 12.0 + 1.1 * soft, stroke = clamp(1.15 - abs(fract(u) - 0.5) / 12.0 * 0.7071 * S, 0.0, 1.0);
    stroke *= 0.65 + 0.7 * texture(uGrain, vec2(floor(u) * 0.071, vP.y * 0.13 + p.x * 0.05)).a;
    stroke = clamp(stroke, 0.0, 1.0) * mix(0.55, 1.0, smoothstep(36.0, 90.0, S)); // (small, its strokes run together: lighter)
    bevel *= 1.0 - (flank ? (c.x < 0.0 ? 0.27 : 0.07) : (c.y < 0.0 ? 0.0 : 0.30)) * clamp(stroke, 0.0, 1.0);
    float over = step(own, 0.34) * smoothstep(0.18, 0.55, (1.0 - p.x) * 0.55 + p.y * 0.55 - 0.30 + 0.25 * (soft - 0.4));
    face *= 1.0 - 0.20 * over * clamp(stroke, 0.0, 1.0);
    vec3 col = mix(face, bevel, onRing);
    // the face's edge: a light along its top and its right, a darker line on the other sides; the mitres
    float rim = clamp(1.0 - abs(inFace + 0.012) * S / max(1.0, 0.016 * S), 0.0, 1.0);
    bool light = flank ? c.x > 0.0 : c.y < 0.0;
    col = light ? mix(col, mix(to, vec3(1.0, 0.99, 0.95), 0.65), 0.45 * rim) : col * (1.0 - 0.14 * rim);
    float mitre = clamp(1.0 - abs(q.x - q.y) * 0.7071 * S / max(0.9, 0.010 * S), 0.0, 1.0);
    col *= 1.0 - 0.14 * mitre * onRing;
    col = mix(mix(col * 0.15, uInk, 0.90), col, clamp(in0 * S + 0.5, 0.0, 1.0));
    col = mix(col, uBridge.rgb, uBridge.w);
    if (vP.w > 0.0) { // wiped by a broad brush: its front ragged by the bristles
        float bristle = texture(uGrain, vec2(vPx.x / 900.0, vPx.y / 46.0)).b, front = vP.w * 1.7 - 0.35;
        a *= smoothstep(front - 0.18, front + 0.10, p.x * 0.55 + 0.9 * (bristle - 0.2));
        col = mix(col, uPaper, 0.35 * vP.w);
    }
    return vec4(col, a);
}
void main() {
    vec3 c = vC.rgb;
    float a = vC.a;
    if (vKind == 1) {
        vec2 q = vPx / 256.0;
        c *= 0.975 + 0.05 * texture(uGrain, q).r;
    } else if (vKind == 2) {
        a *= clamp(vP.x + 0.5 - abs(vUv.x), 0.0, 1.0) * min(1.0, 2.0 * vP.x) * (0.80 + 0.28 * texture(uGrain, vPx / 97.0).r);
    } else if (vKind == 3) {
        vec4 b = block();
        c = b.rgb;
        a *= b.a;
    } else if (vKind == 4) { // a petal, notched at its tip, paler toward its foot
        float y = vUv.y, w = 0.62 * sqrt(max(0.0, 1.0 - y * y)) * (0.78 + 0.34 * y), x = abs(vUv.x);
        float d = min(w - x, (0.80 - y) + 0.9 * x), e = max(fwidth(d), 0.001);
        a *= clamp(d / e + 0.5, 0.0, 1.0);
        c = mix(c, vec3(1.0), 0.35 * smoothstep(0.3, -0.9, y));
        c *= 1.0 - 0.22 * (1.0 - smoothstep(0.0, 0.22, d));
    } else if (vKind == 5) {
        float d = length(vUv);
        a *= 1.0 - smoothstep(0.45, 1.0, d);
    } else if (vKind == 6) { // a letter by brush: p: how sharp, how heavy, how far drawn, which sheet of grain
        float d = texture(uFont, vUv).r - 0.5 + vP.y;
        vec4 g = texture(uGrain, vPx / 210.0 + vP.w), h = texture(uGrain, vec2(vPx.x / 620.0, vPx.y / 60.0) + vP.w);
        d += 0.05 * (g.g - 0.5) * step(0.0, vP.z);
        float body = clamp(d * vP.x + 0.5, 0.0, 1.0);
        if (vP.z >= 0.0) body *= 1.0 - smoothstep(vP.z - 0.25, vP.z, 0.8 * (1.0 - vC.a) + 0.9 * h.b) * 0.0;
        if (vP.z >= 0.0) body *= 0.86 + 0.14 * smoothstep(0.25, 0.5, h.b);
        a *= body;
    }
    o = vec4(c * a, a);
}
)";

} // namespace sakura_shaders
