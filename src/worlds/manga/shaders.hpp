#pragma once
// MANGA: the pen's strokes, their colors in one picture, their ink and tones in another, and the page made of both.
namespace manga_shaders {

inline const char* VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;   // pixels
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aP;
layout(location = 3) in vec4 aA;     // its color
layout(location = 4) in vec4 aB;     // tone, ink, the panel's slot + 1, kind
layout(location = 5) in vec2 aNext;  // (a monster) where its next pose has it
uniform vec2 uRes;
uniform float uMix;
out vec2 vUv;
out vec4 vP;
out vec4 vA;
out vec2 vB;
flat out vec2 vK;
void main() {
    vUv = aUv;
    vP = aP;
    vA = aA;
    vB = aB.xy;
    vK = floor(aB.zw * 255.0 + 0.5);
    vec2 p = uMix > 0.0 ? mix(aPos, aNext, uMix) : aPos;
    gl_Position = vec4(p.x / uRes.x * 2.0 - 1.0, 1.0 - p.y / uRes.y * 2.0, 0.0, 1.0);
}
)";

inline const char* FS = R"(#version 330 core
in vec2 vUv;
in vec4 vP;
in vec4 vA;
in vec2 vB;
flat in vec2 vK;
layout(location = 0) out vec4 frag;  // the colors
layout(location = 1) out vec4 frag1; // the ink (r), the tones (g), how far its panel has come (b)
uniform int uPass;       // 0 the page's two pictures, 2 the colors straight
uniform vec2 uRes;
uniform float uUnit;
uniform float uTime;
uniform float uFine;     // 0: the clouds' grain left out
uniform vec3 uClip[52];
uniform float uStage[13];
uniform vec3 uWave;      // the spread's color running out from its panel: its center, its radius (pixels)
uniform vec3 uSky[8];    // the day's, the evening's, top to horizon
uniform vec3 uCloud[3];  // lit, middle, shade
uniform sampler2D uFont;
uniform vec4 uBridge;    // the way in and out: the ink the blocks go to, how far
uniform vec3 uFrom[7];      // the seven colors a change leaves (the drop's hit, its end)
uniform vec3 uLine, uSheet; // the blocks' ink, what their light goes to

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
#ifdef LATTICE // (its hashes baked: one fetch instead of four sines, up to 80 a pixel for a cloud's puff)
    vec4 h = corners(i);
    return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
#endif
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) { return noise(p) * 0.5 + noise(p * 2.03 + 7.1) * 0.27 + noise(p * 4.1 + 3.7) * 0.15 + noise(p * 8.3) * 0.08; }
vec3 four(int o, float y) {
    return y < 0.4 ? mix(uSky[o], uSky[o + 1], y / 0.4) : y < 0.75 ? mix(uSky[o + 1], uSky[o + 2], (y - 0.4) / 0.35) : mix(uSky[o + 2], uSky[o + 3], (y - 0.75) / 0.25);
}

// A block, as a cel: its color in two flat values cut by one hard slant, a light let in along its top and left, a thin one
// back in the shade, its corners rounded, one line of ink; where two pieces touch each draws half of that line. vUv in
// cells from the piece's top left; P = its neighbors' bits (its own, 256 * another's or the well's; sides, then corners:
// left right top foot), its type (and how far it has gone to its new color: printed over the old one in growing dots, from its
// upper left), its size in cells.
vec4 block(vec3 base) {
    float type = floor(vP.y), turn = fract(vP.y) / 0.98;
    if (turn > 0.0) {
        vec2 g = mat2(0.7071, 0.7071, -0.7071, 0.7071) * vUv * 5.0, o = fract(g) - 0.5;
        float r = clamp(turn * 1.8 - 0.8 * dot(vUv / vP.zw, vec2(0.5)), 0.0, 1.0) * 0.78, soft = length(vec2(dFdx(g.x), dFdy(g.x)));
        base = mix(uFrom[int(type)], base, smoothstep(soft, -soft, length(o) - r + soft) * step(0.001, r));
    }
    int bits = int(vP.x + 0.5), m = bits % 256, t = bits / 256;
    vec2 q = vUv, size = vP.zw, f = fract(q);
    float aa = 0.5 * length(vec2(dFdx(vUv.x), dFdy(vUv.y))), w = max(0.062, 1.7 * aa), h = 0.5 * w;
    vec4 e = vec4(f.x, 1.0 - f.x, f.y, 1.0 - f.y);
    bvec4 own = bvec4((m & 1) != 0, (m & 2) != 0, (m & 4) != 0, (m & 8) != 0);
    e += vec4((t & 1) != 0 ? h : 0.0, (t & 2) != 0 ? h : 0.0, (t & 4) != 0 ? h : 0.0, (t & 8) != 0 ? h : 0.0) + 9.0 * vec4(own);
    // how far inside the piece's outline
    const float R = 0.20;
    vec2 n = vec2(min(e.x, e.y), min(e.z, e.w));
    float d = n.x < R && n.y < R ? R - length(R - n) : min(n.x, n.y);
    if (own.x && own.z && (m & 16) == 0) d = min(d, length(f) + ((t & 16) != 0 ? h : 0.0));
    if (own.y && own.z && (m & 32) == 0) d = min(d, length(f - vec2(1, 0)) + ((t & 32) != 0 ? h : 0.0));
    if (own.x && own.w && (m & 64) == 0) d = min(d, length(f - vec2(0, 1)) + ((t & 64) != 0 ? h : 0.0));
    if (own.y && own.w && (m & 128) == 0) d = min(d, length(f - vec2(1, 1)) + ((t & 128) != 0 ? h : 0.0));
    // (a rounded corner leaves the paper, or ink against another piece)
    float a = ((e.x < e.y ? t & 1 : t & 2) | (e.z < e.w ? t & 4 : t & 8)) != 0 ? 1.0 : smoothstep(-aa, aa, d);
    float s = (q.x * 0.55 + q.y) - (size.x * 0.55 + size.y) * 0.56 + 0.10 * sin(q.x * 2.4 + type * 17.0);
    float shade = smoothstep(-aa, aa, s), inside = smoothstep(-aa, aa, d - 0.12);
    vec3 c = mix(mix(base, uSheet, 0.16), mix(base * vec3(0.84, 0.66, 0.78), base, 0.12), shade * 0.75);
    c = mix(c, mix(base, uSheet, 0.52), smoothstep(aa, -aa, abs(min(e.x, e.z) - 0.17) - 0.045) * smoothstep(-aa, aa, -s - 0.25) * inside);
    c = mix(c, mix(base * 0.8, vec3(0.6, 0.65, 1.0), 0.30), smoothstep(aa, -aa, abs(min(e.y, e.w) - 0.125) - 0.022) * shade * 0.8);
    float line = smoothstep(aa, -aa, d - w);
    c = mix(c, uLine, line);
    return vec4(mix(c, uBridge.rgb * (1.0 - 0.3 * line), uBridge.a), a);
}

void main() {
    vec2 pix = vec2(gl_FragCoord.x, uRes.y - gl_FragCoord.y);
    float a = vA.a, tone = vB.x, ink = vB.y, stage = 1.0;
    vec3 c = vA.rgb;
    int clip = int(vK.x) - 1, kind = int(vK.y);
    if (clip >= 0) {
        float d = 1e6;
        for (int i = 0; i < 4; i++) d = min(d, dot(uClip[clip * 4 + i].xy, pix) + uClip[clip * 4 + i].z);
        if (d <= 0.0) discard;
        a *= clamp(d, 0.0, 1.0);
        stage = uStage[clip];
        if (clip == 0 && uWave.z > 0.0) stage = mix(stage, 1.0, smoothstep(0.0, uUnit * 5.0, uWave.z - length(pix - uWave.xy)));
    }
    if (kind == 1) {
        // a cloud's puff: P = radius (pixels), its height in the heap, seed, haze; lit from the upper right
        float R = vP.x, h = vP.y;
#ifdef LATTICE // (a light machine: the empty corners of its square, where the noise cannot bring it)
        if (dot(vUv, vUv) > 1.33) discard;
#endif
        vec2 q = vUv * (R / uUnit) * 1.1 + vP.z * 13.7;
        float n = fbm(q * 1.3 + vec2(0.0, uTime * 0.02)), n2 = uFine > 0.5 ? fbm(q * 3.0 + 4.2) : noise(q * 3.6 + 4.2);
        float l = length(vUv) + (n - 0.5) * 0.40 + (n2 - 0.5) * 0.18;
        vec2 nn = vUv + (vec2(noise(q * 1.5 + 1.7), noise(q * 1.5 + 9.1)) - 0.5) * 0.7;
        float d = dot(nn, vec2(0.40, -0.30)) - nn.y * 0.42 + (h - 0.62) * 0.75 + (n2 - 0.5) * 0.30;
        float lit = smoothstep(0.12, 0.30, d), low = smoothstep(-0.26, 0.0, d);
        c = mix(mix(uCloud[2], uCloud[1], low), uCloud[0], lit);
        c = mix(c, uSky[3], vP.w * 0.7);
        tone = (0.46 * (1.0 - low) + 0.13 * (1.0 - lit)) * (1.0 - 0.8 * vP.w);
        ink = smoothstep(0.86 - 3.6 / R, 0.86 - 2.2 / R, l) * smoothstep(-0.08, 0.30, d) * smoothstep(0.38, 0.52, n) * (1.0 - 0.75 * vP.w);
        a *= 1.0 - smoothstep(0.86 - 1.5 / R, 0.86, l);
    } else if (kind == 2) {
        // a sky: v 0 its top .. 1 its horizon; P = evening, its tone at the top
        float y = clamp(vUv.y, 0.0, 1.0);
        c = mix(four(0, y), four(4, y), vP.x);
        float w = fbm(vec2(vUv.x * 0.28 - uTime * 0.01 + vUv.y * 1.6, vUv.y * 14.0 - vUv.x * 0.4));
        float ci = smoothstep(0.54, 0.80, w) * smoothstep(0.85, 0.4, y);
        c = mix(c, uCloud[0], ci * 0.55);
        tone = vP.y * pow(1.0 - y, 1.5) * (1.0 - 0.9 * ci);
    } else if (kind == 3) {
        // water: v 0 far .. 1 near, u in units; A far, P.xyz near
        float v = clamp(vUv.y, 0.0, 1.0);
        c = mix(c, vP.xyz, v);
        vec2 q = vec2(vUv.x * mix(2.2, 0.7, v), pow(v, 0.55) * 24.0);
        float r = noise(vec2(q.x * 1.2 + uTime * 0.22, q.y * 1.6 - uTime * 0.25));
        float g = smoothstep(0.66, 0.74, r), dk = smoothstep(0.30, 0.22, r);
        c = mix(c, uCloud[0], g * 0.75);
        ink = dk * vP.w * smoothstep(0.02, 0.1, v);
        tone = 0.16 * (1.0 - g) * (1.0 - v * 0.5);
    } else if (kind == 4) {
        // a slope of grass: A lit, P.xyz shade, P.w the gust's place; uv in units
        float n = fbm(vUv * vec2(0.45, 1.2)), wv = sin(vUv.x * 0.55 + vUv.y * 0.35 - vP.w + 2.2 * n) * 0.5 + 0.5;
        float k = smoothstep(0.25, 0.75, 0.55 * n + 0.45 * wv);
        c = mix(vP.xyz, c, k);
        tone = 0.34 * (1.0 - k) * smoothstep(0.0, 1.2, vUv.y);
    } else if (kind == 5) {
        // a letter: P = pixels a field's unit, its weight
        float d = (texture(uFont, vUv).r - 0.5019) * vP.x + vP.y;
        a *= clamp(d + 0.5, 0.0, 1.0);
    } else if (kind == 6) tone = vUv.x;
    else if (kind == 7) {
        vec4 k = block(c);
        c = k.rgb;
        a *= k.a;
    }
    if (clip >= 0 && clip < 11) { // (the drawings stay back, in the evening's haze: the monsters over them have the black)
        ink *= 0.66;
        tone *= 0.72;
        c = mix(c, uSky[2], 0.20);
    }
    frag = uPass == 0 && vB.y > 0.5 ? vec4(0.0) : vec4(c * a, a); // (the pen leaves no color)
    frag1 = vec4(ink, tone, stage, 1.0) * a;
}
)";

// The page: its paper, the pencil, the ink over it, the tones, the washes, each laid down as its panel comes on.
inline const char* PAGE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWash, uInkT;
uniform vec2 uRes;
uniform float uUnit, uDuo, uNight;
uniform vec3 uPaper, uInk, uTone, uPencil;
uniform vec3 uRent;      // the page cut across by a quad: at what height, how far its halves have slid, the gap (pixels)
uniform vec4 uSolid[5];  // (what is not: the game's panels)
uniform vec3 uDuoA, uDuoB, uRed, uLamp, uBlack, uLit; // (uLit: a page of night, what the light falls on before it is colored)

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
#ifdef LATTICE
    vec4 h = corners(i);
    return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
#endif
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float dots(vec2 pix, float d, float cell) {
    vec2 f = fract(mat2(0.7071, 0.7071, -0.7071, 0.7071) * pix / cell) - 0.5;
    float k = d <= 0.5 ? clamp((sqrt(d / 3.14159) - length(f)) * cell + 0.5, 0.0, 1.0)
                       : 1.0 - clamp((sqrt((1.0 - d) / 3.14159) - length(fract(f) - 0.5)) * cell + 0.5, 0.0, 1.0);
    return mix(d, k, 0.55);
}
// a layer coming on between a and b of the panel's progress, through the paper's unevenness
float lay(float st, float a, float b, float n) { return smoothstep(n, n + 0.10, (st - a) / (b - a) * 1.12); }

void main() {
    vec2 pix = vUv * uRes, u = vec2(pix.x, uRes.y - pix.y) / uUnit, at = vUv;
    float whole = 1.0;
    if (uRent.y != 0.0) {
        vec2 p = vec2(pix.x, uRes.y - pix.y), q = p - vec2(p.y < uRent.x ? uRent.y : -uRent.y, 0.0);
        bool here = false, there = false;
        for (int i = 0; i < 5; i++) {
            here = here || (all(greaterThan(p, uSolid[i].xy)) && all(lessThan(p, uSolid[i].zw)));
            there = there || (all(greaterThan(q, uSolid[i].xy)) && all(lessThan(q, uSolid[i].zw)));
        }
        if (!here) {
            if (!there) { at.x = q.x / uRes.x; u.x += (q.x - p.x) / uUnit; }
            whole = abs(p.y - uRent.x) < uRent.z ? 0.0 : 1.0;
        }
    }
    vec4 w = texture(uWash, at + vec2(1.1, -0.8) * uUnit / 45.0 / uRes) * whole, m = texture(uInkT, at) * whole;
    float st = m.b / max(m.a, 0.01);
    float n = noise(u * 0.55) * 0.6 + noise(u * 1.7 + 3.0) * 0.28 + noise(u * 6.0) * 0.12;
    float grain = noise(pix * 0.9) - 0.5, mottle = noise(u * 0.8 + 9.0) - 0.5;
    vec3 c = uPaper * (1.0 + 0.012 * grain + 0.012 * mottle);
    float kc = lay(st, 0.60, 1.0, n), kt = lay(st, 0.34, 0.62, n), ki = lay(st, 0.10, 0.44, n), kp = lay(st, -0.02, 0.16, n);
    // the washes: laid by hand, a little uneven, darker where they dried last
    vec3 col = w.rgb / max(w.a, 0.01);
    float l = dot(col, vec3(0.3, 0.59, 0.11));
    // (printed in two inks, the strong color and the lamps keep theirs)
    vec3 hue = col / max(max(col.r, max(col.g, col.b)), 0.01);
    float sat = 1.0 - min(hue.r, min(hue.g, hue.b));
    float own = max(smoothstep(0.42, 0.22, distance(hue, uRed / max(uRed.r, max(uRed.g, uRed.b)))), smoothstep(0.34, 0.18, distance(hue, uLamp / max(uLamp.r, max(uLamp.g, uLamp.b))))) * smoothstep(0.35, 0.5, sat);
    col = mix(col, l < 0.55 ? mix(uDuoA, uDuoB, l / 0.55) : mix(uDuoB, uPaper, (l - 0.55) / 0.45), uDuo * (1.0 - own));
    col *= 1.0 + 0.045 * mottle + 0.030 * grain - 0.10 * kc * (1.0 - kc) * 4.0;
    float t = m.g / max(m.a, 0.01), solid = smoothstep(0.93, 0.98, t);
    c = mix(c, uLit, uNight * kt * m.a * (1.0 - clamp(t * 1.5, 0.0, 1.0)) * step(0.01, w.a));
    c = mix(c, col, clamp(w.a, 0.0, 1.0) * kc * 0.97);
    // the tones: strong on the bare paper, lighter once it is colored
    c = mix(c, uTone, dots(pix, clamp(t, 0.0, 0.92), uUnit * 0.098) * (1.0 - solid) * kt * mix(0.82, 0.42, kc) * m.a);
    c = mix(c, uBlack, solid * ki * m.a);
    c = mix(c, uPencil, max(m.r, solid * 0.35) * (1.0 - ki) * kp * 0.85);
    c = mix(c, uInk, m.r * ki);
    frag = vec4(c, 1.0);
}
)";
} // namespace manga_shaders
