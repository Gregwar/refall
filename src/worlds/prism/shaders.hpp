#pragma once
// PRISM's shaders (see prism.cpp): the black room with the silk laid in it, the glass, the way out. The silk's own are in
// silk.hpp, the drop's in dispersion.hpp.
namespace prism_shaders {

// ---------------------------------------------------------------- the room: black, the silk, the well's hairlines
inline const char* AIR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;            // center, half extents (board units)
uniform float uPx, uTime, uDust;
uniform vec4 uWell;            // the well's sides, bottom, top
uniform vec4 uHair;            // the well's hairline, its strength
uniform vec4 uBridge;
uniform vec4 uLeft;            // the light a clear leaves in the well: its rows (bottom, top), how much
uniform vec3 uLeftC;
uniform sampler2D uSilk;       // the veil (silk.hpp)
uniform vec3 uSilkK;           // (its strength, its halo, what is too faint to show)
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec3 j = textureLod(uSilk, vUv, 0.0).rgb + (textureLod(uSilk, vUv, 2.5).rgb * 0.30 + textureLod(uSilk, vUv, 4.2).rgb * 0.30 + textureLod(uSilk, vUv, 5.6).rgb * 0.22) * uSilkK.y;
    // a little light goes to black at once, and a fading warm one through red: never brown, never grey
    float m = max(j.r, max(j.g, j.b));
    if (m > 1e-4) {
        float warm = clamp((j.r - j.b) / m, 0.0, 1.0) * step(j.b, j.g);
        j.g *= mix(1.0, mix(0.25, 1.0, smoothstep(0.05, 0.75, m)), warm);
        j *= pow(max(j / m, vec3(1e-3)), vec3(0.8 * (1.0 - smoothstep(0.0, 0.5, m)))) * uSilkK.x * m / (m + uSilkK.z);
    }
    // nothing of it in the well, a soft shade round it
    float out_ = max(abs(p.x) - uWell.y, uWell.z - p.y);
    j *= out_ < 0.0 ? 0.0 : 0.30 + 0.70 * smoothstep(0.0, 1.5, out_);
    vec3 col = j;
    // the finest dust, only seen where the light goes
    float lum = max(col.r, max(col.g, col.b));
    if (uDust > 0.0 && lum > 0.01) {
        for (int k = 0; k < 2; k++) {
            vec2 g = p / 0.42 + vec2(uTime * (0.05 + 0.03 * float(k)), uTime * (0.035 - 0.05 * float(k))) + float(k) * 13.7, c = floor(g);
            vec2 o = vec2(hash12(c + 1.7), hash12(c + 9.2));
            float m = length(g - c - 0.15 - 0.7 * o) * 0.42;
            float tw = 0.5 + 0.5 * sin(uTime * (0.6 + o.y) + o.x * 40.0);
            col += col / (0.25 + lum) * (exp(-m * m / (uPx * uPx * 0.55)) * step(0.62, o.y) * tw * uDust * min(lum * 2.2, 0.55));
        }
    }
    // the light four rows leave a moment in the well
    if (uLeft.z > 0.0 && abs(p.x) < uWell.y) {
        float d = max(uLeft.x - p.y, p.y - uLeft.y);
        col += uLeftC * (uLeft.z * (0.11 * exp(-max(d, 0.0) / 0.9) * step(uWell.z, p.y)));
    }
    // the well: a hairline down each side, one under it
    float side = 1.0 - smoothstep(uPx * 0.35, uPx * 0.95, abs(abs(p.x) - uWell.y));
    side *= smoothstep(uWell.z - uPx, uWell.z, p.y) * (1.0 - smoothstep(uWell.w - 9.0, uWell.w, p.y) * 0.85) * step(p.y, uWell.w);
    float base = (1.0 - smoothstep(uPx * 0.35, uPx * 0.95, abs(p.y - uWell.z))) * step(abs(p.x), uWell.y);
    col += uHair.rgb * (max(side, base) * uHair.a);
    frag = vec4(mix(col, uBridge.rgb, uBridge.a), 1.0);
}
)";

// ---------------------------------------------------------------- the glass (a cell each, its piece one form)
//   a0: center, size, alpha    a1: color, kind (0 glass, 1 ghost)    a2: the cell in its piece, the piece's half size
//   a3: the neighbours of its piece (sides, corners), a lock's glint (a cleared cell: 1, one of four rows),
//       how far a cleared cell has gone (0..1), its type + 1 + 0.9 x how far it has changed for the drop's color (else 0)
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 aA0;
layout(location = 2) in vec4 aA1;
layout(location = 3) in vec4 aA2;
layout(location = 4) in vec4 aA3;
uniform vec4 uView;
uniform float uPx;
out vec2 vQ;
out vec2 vP;
flat out vec4 vA0, vA1, vA2, vA3;
void main() {
    vA0 = aA0; vA1 = aA1; vA2 = aA2; vA3 = aA3;
    vQ = aCorner * 0.5;
    vP = aA0.xy + vQ * aA0.z;
    if (aA3.z > 0.0) {
        // a cube of a cleared row turns a quarter on its upright axis
        float f = 1.5708 * smoothstep(0.0, 0.80, aA3.z), g = sin(f);
        vP = aA0.xy + vec2(vQ.x * cos(f) + 0.16 * g, vQ.y * (1.0 + 0.30 * g * vQ.x) * mix(1.0, 1.12, aA3.y * smoothstep(0.7, 0.85, aA3.z)));
        // (its last sliver, never thinner than a hair)
        vP.x += sign(vQ.x) * uPx * mix(0.8, 1.6, aA3.y) * g;
    }
    gl_Position = vec4((vP - uView.xy) / uView.zw, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(#version 330 core
in vec2 vQ;
in vec2 vP;
flat in vec4 vA0, vA1, vA2, vA3;
out vec4 frag;
uniform float uPx;
uniform vec4 uPlain;           // the bridge's ink, how much
uniform vec2 uInner;           // the light that lives in the glass: how much, its clock
uniform sampler2D uLight;      // the drop's light, seen through the glass: how much, a pixel of the screen
uniform vec3 uThrough;
uniform vec3 uDrop[7];         // the drop's glasses
bool has(int m, int b) { return (m & b) != 0; }
void near(inout float d, inout vec2 n, float e, vec2 m) { if (e < d) { d = e; n = m; } }
float outline(vec2 q, int m, float g, float cut, out vec2 n) {
    float d = 9.0, h = 0.5 - g; n = vec2(0.0);
    if (!has(m, 1)) near(d, n, h - q.x, vec2(1, 0));
    if (!has(m, 2)) near(d, n, h + q.x, vec2(-1, 0));
    if (!has(m, 4)) near(d, n, h - q.y, vec2(0, 1));
    if (!has(m, 8)) near(d, n, h + q.y, vec2(0, -1));
    for (int i = 0; i < 4; i++) {
        vec2 s = vec2((i & 1) == 0 ? 1.0 : -1.0, i < 2 ? 1.0 : -1.0);
        bool a = has(m, s.x > 0.0 ? 1 : 2), b = has(m, s.y > 0.0 ? 4 : 8);
        vec2 r = q * s;
        if (!a && !b) near(d, n, (2.0 * h - cut - r.x - r.y) * 0.7071, s * 0.7071);
        else if (a && b && !has(m, 16 << i)) { vec2 v = max(vec2(h) - r, 0.0); near(d, n, max(v.x, v.y), v.x > v.y ? vec2(s.x, 0.0) : vec2(0.0, s.y)); }
    }
    return d;
}
void main() {
    float px = uPx / vA0.z;
    int m = vA3.z > 0.10 ? 0 : int(vA3.x + 0.5); // (a cleared piece comes apart into its cubes)
    vec2 n; float d = outline(vQ, m, 0.03, 0.07, n);
    float cov = smoothstep(-px * 0.5, px * 0.5, d) * vA0.w;
    if (cov <= 0.0) discard;
    vec3 tint = vA1.rgb, split = vec3(0.0);
    float drop = min(fract(vA3.w) / 0.9, 1.0);
    if (drop > 0.0) { // the drop's color: a beam goes through the piece from its upper corner, parted into its colors
        vec3 to = uDrop[int(vA3.w) - 1];
        if (drop < 0.99) {
            float s = dot(vA2.xy + vQ, vec2(0.8, -0.6)) / max(dot(vA2.zw, vec2(0.8, 0.6)), 0.5), at = drop * 2.5 - 1.25;
            to = mix(to, tint, smoothstep(at - 0.06, at + 0.06, s));
            split = exp(-pow((s - at + vec3(0.13, 0.0, -0.13)) * 9.0, vec3(2.0)));
        }
        tint = to;
    }
    if (vA1.w > 0.5) { // the ghost: a hairline
        float line = 1.0 - smoothstep(px * 1.0, px * 1.9, d);
        vec3 c = mix(tint, uPlain.rgb, uPlain.a) * (0.42 * line);
        frag = vec4(c * cov, 0.0);
        return;
    }
    // the light that lives in it, wandering slowly through the stack
    float lit = min(uInner.x * (0.45 + 0.35 * sin(vP.x * 0.55 + vP.y * 0.38 + uInner.y * 0.5) + 0.20 * sin(vP.x * -0.31 + vP.y * 0.83 - uInner.y * 0.37)), 1.2);
    vec2 w = vA2.xy + vQ;
    float u = dot(w, vec2(0.55, -0.83)) / max(dot(vA2.zw, vec2(0.55, 0.83)), 0.5);
    vec3 pale = mix(tint, vec3(1.0), 0.42);
    // clear glass: a deep body, its color gathered along its edges and low in it
    float in_ = exp(-d / 0.16);
    float body = 0.27 + 0.36 * smoothstep(-0.9, 1.0, u) + 0.24 * in_ + 0.20 * drop; // (in the drop, more light in it)
    vec3 c = mix(pow(tint, vec3(1.45)), tint, min(body * 1.3, 1.0)) * (body + lit * (0.34 + 0.20 * in_));
    // a fine bevel: four flat facets
    float bw = 0.095;
    float bev = smoothstep(bw + px * 0.5, bw - px * 0.5, d);
    float f = dot(n, vec2(-0.55, 0.83));
    c = mix(c, tint * (0.56 + 0.40 * f + 0.45 * lit) + pale * 0.30 * max(f, 0.0), bev);
    // its edge, crisp, without a halo
    c = mix(c, mix(tint, pale, 0.35 + 0.35 * max(f, 0.0)) * (0.92 + 0.35 * lit), 1.0 - smoothstep(px * 1.1, px * 2.0, d));
    c += pale * 0.16 * (1.0 - smoothstep(px * 0.5, px * 1.4, abs(d - bw))) * (0.5 + 0.5 * f);
    // its far edges, seen through it
    c += pale * 0.075 * (1.0 - smoothstep(px * 0.6, px * 1.7, abs(d - 0.235)));
    if (uThrough.x > 0.0) {
        // the drop's light (bent by the bevel, in the glass's own color)
        vec3 l = textureLod(uLight, gl_FragCoord.xy * uThrough.yz - n * bev * 0.03 * vec2(0.5625, 1.0), 1.0).rgb;
        float s = max(l.r, max(l.g, l.b));
        c += mix(tint, pale, 0.35 * s / (s + 0.6)) * (uThrough.x * s / (s + 0.7));
    }
    if (vA3.z <= 0.0) c += pale * vA3.y;
    c += split * 0.55;
    c = mix(c, uPlain.rgb * (0.55 + 0.45 * bev), uPlain.a);
    float a = 1.0;
    if (vA3.z > 0.0) {
        // cleared, the cube turning: its face catches the light, its colors part along its sides, a bright sliver at the end
        float k = vA3.z, f = 1.5708 * smoothstep(0.0, 0.80, k), g = sin(f);
        // (vA3.y: four rows at once, their slivers join into threads of light)
        float sweep = vQ.x - mix(-0.85, 0.75, k * 1.7) + vQ.y * 0.35;
        float cut = (k - 0.13) / 0.08;
        c = mix(c, tint * 0.55, 0.55 * g) + mix(tint, vec3(1.0), 0.65) * (0.55 * exp(-cut * cut) + 0.95 * exp(-sweep * sweep * 26.0) * (1.0 - 0.4 * g));
        c += vec3(1.0, 0.10, 0.05) * smoothstep(0.22, 0.5, vQ.x) * g + vec3(0.05, 0.25, 1.0) * smoothstep(-0.22, -0.5, vQ.x) * g;
        c = mix(c, mix(tint, vec3(1.0), 0.72) * mix(1.15, 1.5, vA3.y), smoothstep(0.62, 0.78, k));
        a = 1.0 - smoothstep(0.80, 1.0, k);
    }
    frag = vec4(c * cov * a, cov * a);
}
)";

// ---------------------------------------------------------------- the way out: a shoulder, sRGB, dim and fade
inline const char* OUT_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uMul;
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    float m = max(c.r, max(c.g, c.b)), K = 0.6;
    if (m > K) { float q = K + (1.0 - K) * (1.0 - exp(-(m - K) / (1.0 - K))); c *= q / m; c = mix(c, vec3(q), 0.25 * smoothstep(1.4, 4.0, m)); }
    c = pow(max(c * uMul, 0.0), vec3(1.0 / 2.2));
    // two steps of noise, so that the long falloffs do not band
    float n = hash12(gl_FragCoord.xy) + hash12(gl_FragCoord.xy + 71.7) - 1.0;
    frag = vec4(c + n * 1.1 / 255.0, 1.0);
}
)";

// (the HUD's plates)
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

} // namespace prism_shaders
