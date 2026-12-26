#pragma once
// The shaders of HEAT's drop, the lava tube (see tube.hpp).
namespace heat_tube_shaders {

// ---------------------------------------------------------------- shared by both (after their #version line)
inline const char* COMMON = R"(
uniform vec4 uView;     // center, half extents (board units)
uniform vec4 uClock;    // seconds since the hit, beats since it, beats a second, how much of the scene is there (0 .. 1)
uniform float uSeed;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7)) + uSeed) * 43758.5453); }
vec2 hash2(vec2 p) { return vec2(hash(p), hash(p + 57.3)); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = p * 2.03 + vec2(1.7, 9.2); a *= 0.5; }
    return s / 0.9375;
}
// a clock that lunges on each beat and slows before the next
float lunge(float b) { float f = 1.0 - fract(b); return floor(b) + 1.0 - f * f * f; }
// the hit and the bars shake the scene (never the board)
vec2 shake() {
    float t = uClock.x, b = mod(uClock.y, 4.0) / uClock.z;
    float a = 0.35 * exp(-t * 7.0) + 0.12 * exp(-b * 9.0);
    return a * vec2(sin(t * 47.0), cos(t * 39.0)) * uClock.w;
}
// rock facets: x how far from the nearest crack, y the facet's own value
vec2 facets(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    float d1 = 8.0, d2 = 8.0, id = 0.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(x, y);
            float d = length(g + hash2(i + g) - f);
            if (d < d1) { d2 = d1; d1 = d; id = hash(i + g + 5.1); } else if (d < d2) d2 = d;
        }
    return vec2(d2 - d1, id);
}
)";

// ---------------------------------------------------------------- the scene laid over the cave
inline const char* LAY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform vec4 uBox[4];
uniform vec4 uQuiet[2];
uniform float uWell, uPx;
//COMMON
float outside(vec2 p, vec2 c, vec2 h) { vec2 q = abs(p - c) - h; return smoothstep(-uPx, uPx, max(q.x, q.y)); }
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec4 s = texture(uScene, vUv);
    float m = mix(1.0, outside(w, vec2(0.0), vec2(5.12, 10.12)), uWell);
    for (int i = 0; i < 4; i++) m *= mix(1.0, outside(w, uBox[i].xy, uBox[i].zw + 0.03), uWell);
    // it breaks out of the well's sides in a tenth of a second, and goes as it cools
    vec2 q = max(abs(w) - vec2(5.0, 10.0), 0.0);
    float edge = length(q) + 1.2 * (fbm(w * 0.6) - 0.5);
    m *= 1.0 - smoothstep(-1.5, 0.0, edge - uClock.x * 260.0);
    m *= smoothstep(0.0, 0.7, uClock.w);
    // the HUD's columns stay dark behind the letters
    float quiet = 0.0;
    for (int i = 0; i < 2; i++) {
        vec2 k = max(uQuiet[i].xy - w, w - uQuiet[i].zw);
        quiet = max(quiet, 1.0 - smoothstep(-0.6, 1.2, max(k.x, k.y)));
    }
    float a = max(s.a, 1e-3), t = s.r / a, l = abs(t);
    const float cap = 0.16;
    l = mix(l, l < cap ? l : cap + (l - cap) * 0.22, quiet);
    // the lens: colder corners, as over the cave
    vec2 c = vUv * 2.0 - 1.0;
    l *= 1.0 - 0.28 * dot(c * vec2(0.8, 1.0), c * vec2(0.8, 1.0));
    frag = vec4(sign(t) * l * a, 0.0, s.b * (1.0 - 0.75 * quiet), s.a) * m;
}
)";

// ---------------------------------------------------------------- the tube
inline const char* TUBE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
//COMMON
// an arch's opening along the direction u (irregular, broken in straight runs)
float opening(vec2 u, float id) {
    return 1.0 + 0.36 * (vnoise(u * 1.7 + id * 7.31) - 0.5) + 0.2 * (vnoise(u * 5.0 + id * 3.17) - 0.5)
         + 0.07 * (vnoise(u * 15.0 + id * 1.7) - 0.5);
}
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw + shake();
    float b = uClock.y;
    // each bar the camera banks, one way then the other
    float bar = floor(b / 4.0), k = 1.0 - exp(-(b - 4.0 * bar) * 1.6);
    float side = mod(bar, 2.0) < 0.5 ? 1.0 : -1.0;
    float roll = 0.34 * (bar < 0.5 ? k : mix(-side, side, k)) * uClock.w;
    vec2 p = mat2(cos(roll), sin(roll), -sin(roll), cos(roll)) * w;
    vec2 q = p / vec2(1.5, 1.0);
    float r = max(length(q), 0.5);
    vec2 u = q / r;
    // the way travelled, in arches: a rush at the hit, then a lunge on each beat
    float go = 1.6 * mix(b, lunge(b), 0.8) + 5.0 * (1.0 - exp(-uClock.x * 8.0)) + 3.0;
    float first = floor(go), fr = go - first;
    const float gap = 0.36, F = 9.6;
    float d = 0.5, z = 9.0;
    float glow = 0.0;
    for (int i = 0; i < 12; i++) {
        z = 0.42 + (float(i) + 1.0 - fr) * gap;
        float id = first + float(i);
        float hole = opening(u, id), rz = r * z / F; // where the ray cuts the arch's plane
        if (rz > hole) {
            float in_ = (rz - hole);                 // how far into the rock from its lip
            vec2 m = u * rz * 5.0;
            vec2 fc = facets(m * vec2(1.3, 1.0) + id * 11.7);
            float far = 1.0 - exp(-z * 0.42);
            // lit from behind by the lava below: the lip hot, the face dark, a broken grain catching some
            float grain = 0.55 * vnoise(m * vec2(0.9, 0.9) + id * 11.7) + 0.45 * fc.y;
            float lip = exp(-in_ * 20.0), wash = exp(-in_ * 3.2);
            d = 0.012 + 0.03 * grain + 0.2 * wash * (0.25 + 1.2 * grain) + 0.6 * lip * (0.7 + 0.6 * vnoise(m * 1.7));
            // every fourth arch is cracked through, its fissures alight
            if (mod(id, 4.0) < 0.5) d = d * 0.75 + 0.42 * smoothstep(0.13, 0.0, fc.x) * exp(-in_ * 1.1);
            // the deeper, the nearer the lava: the far arches stand in its glow, the near ones black against it
            d = mix(d, 0.44 + 0.1 * grain, 0.75 * far * far);
            break;
        }
    }
    // embers rushing past, streaked along the way
    float e = 0.0;
    float ang = atan(u.y, u.x) * 11.0;
    for (int l = 0; l < 2; l++) {
        float fl = float(l);
        float dz = log(r) * 1.6 - go * (0.42 + 0.2 * fl);
        vec2 c = vec2(ang * (1.0 + fl) + 40.0, dz * 1.3 + 90.0 * fl), i = floor(c), f = fract(c) - 0.5;
        if (hash(i) < 0.3) {
            f.x += 0.5 * (hash(i + 3.3) - 0.5);
            e += exp(-f.x * f.x * 900.0 * r / 12.0 / (1.0 + fl)) * smoothstep(0.4, 0.0, abs(f.y)) * smoothstep(4.0, 12.0, r);
        }
    }
    d = max(d, 0.85 * min(e, 1.0));
    frag = vec4(d * (0.35 + 0.65 * uClock.w), 0.0, 0.0, 1.0);
}
)";

} // namespace heat_tube_shaders
