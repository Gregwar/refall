#pragma once
// SUMI's drops (stage.cpp): their shaders. Everything is laid over the painted sheet with one blending, premultiplied
// (dst * (1 - a) + src): ink of a density, and where a thing hides what is behind it, bare paper under its ink.
// NOISE_GLSL (shaders.hpp) then STAGE_GLSL are inserted after the #version line of every fragment shader here.

namespace sumi_shaders {

inline const char* STAGE_VS = R"(#version 330 core
out vec2 vUV;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

inline const char* STAGE_GLSL = R"(
uniform sampler2D uPaper;
uniform vec4 uView;      // center xy, half extents zw (world)
uniform vec3 uPaperCol, uAccent;
uniform float uPx;       // world units per pixel
uniform float uOnDark;   // shown as light ink on lacquer (0 .. 1): the pale washes laid thicker
uniform vec4 uQuiet;     // the HUD's columns: |x| from, |x| to, y from, y to
uniform float uShow;     // all of it (a change of universe, the setup, the teardown)
float sat(float x) { return clamp(x, 0.0, 1.0); }
// 0 on the board (up to its frame's strokes), 1 beside it
float beside(vec2 p) {
    vec2 d = abs(p - vec2(0.0, -0.1)) - vec2(5.28, 10.25);
    return smoothstep(0.0, 0.1, max(d.x, d.y));
}
// 1 behind the HUD's columns: the ink is thinner there, the letters read
float column(vec2 p) {
    float x = abs(p.x);
    // (and in the left corners, the title and the section)
    vec2 c = vec2(p.x - uView.x + uView.z, uView.w - abs(p.y - uView.y));
    float corner = smoothstep(11.0, 8.6, c.x) * smoothstep(3.4, 2.4, c.y);
    corner = max(corner, smoothstep(1.1, 0.7, length(p - vec2(6.12, -9.45)))); // (and round the seal)
    return max(corner, smoothstep(uQuiet.x - 0.6, uQuiet.x + 0.6, x) * smoothstep(uQuiet.y + 1.0, uQuiet.y - 0.8, x)
         * smoothstep(uQuiet.z - 1.2, uQuiet.z + 0.6, p.y) * smoothstep(uQuiet.w + 1.0, uQuiet.w - 0.4, p.y));
}
// Ink of density `dens` at p, over paper laid bare by `cover`.
vec4 lay(vec2 p, float cover, float dens, vec3 ink, float thin) {
    float show = beside(p) * uShow;
    dens = sat(dens);
    dens = mix(dens, pow(dens, 0.72), uOnDark);
    dens *= 1.0 - thin * column(p);
    float relief = texture(uPaper, (p - uView.xy) / uView.zw * 0.5 + 0.5).r * 2.0;
    float c = sat(cover) * show, d = dens * show;
    vec3 sheet = uPaperCol * relief;
    return vec4(sheet * c * (1.0 - d) + ink * mix(1.0, relief, 0.5) * d, 1.0 - (1.0 - c) * (1.0 - d));
}
)";

// ---------------------------------------------------------------- brush strokes: one instanced strip along a cubic
inline const char* STROKE_VS = R"(#version 330 core
layout(location = 0) in vec2 aStrip; // along 0 .. 1, side -1 / 1
layout(location = 1) in vec4 iP01;   // the cubic's four points (world)
layout(location = 2) in vec4 iP23;
layout(location = 3) in vec4 iA;     // half width, kind, seed, density
layout(location = 4) in vec4 iB;     // where the piece starts and ends along the whole stroke, dryness, ink (0 main .. 1 second, 2 accent)
layout(location = 5) in vec4 iC;     // painted so far, taper, bare paper under it, the whole stroke's length
layout(location = 6) in vec4 iD;     // half width at the end, -, -, -
uniform mat4 uVP;
uniform float uPxV;
out vec2 vUV;
out vec2 vWorld;
out float vW;
flat out vec4 vA, vB, vC;
void main() {
    float t = aStrip.x, s = 1.0 - t;
    vec2 a = iP01.xy, b = iP01.zw, c = iP23.xy, d = iP23.zw;
    vec2 p = a * (s * s * s) + b * (3.0 * s * s * t) + c * (3.0 * s * t * t) + d * (t * t * t);
    vec2 g = (b - a) * (s * s) + (c - b) * (2.0 * s * t) + (d - c) * (t * t) + (d - a) * 1e-3;
    vec2 n = normalize(vec2(-g.y, g.x) + vec2(0.0, 1e-6));
    vW = max(mix(iA.x, iD.x, t), 1e-3);
    float reach = 1.12 + uPxV / vW;
    vWorld = p + n * aStrip.y * vW * reach;
    vUV = vec2(mix(iB.x, iB.y, t), aStrip.y * reach);
    vA = iA; vB = iB; vC = iC;
    gl_Position = uVP * vec4(vWorld, 0.0, 1.0);
}
)";

inline const char* STROKE_FS = R"(#version 330 core
in vec2 vUV;
in vec2 vWorld;
in float vW;
flat in vec4 vA, vB, vC;
out vec4 fragColor;
void main() {
    float u = vUV.x, v = vUV.y, W = vW, seed = vA.z, dry = vB.z;
    int kind = int(vA.y + 0.5);
    float L = vC.w / max(vA.x, 1e-3); // the stroke's length in half widths
    float aa = uPx / max(W, 1e-3);
    float hair = vnoise(vec2(u * L * 0.35 + seed, v * 6.0 + seed));
    float hair2 = vnoise(vec2(u * L * 0.8 + seed, v * 19.0 + seed * 1.7));
    float rough = (vnoise(vec2(u * L * 1.3, seed + 9.0)) - 0.5) * 0.16;
    float w = 1.0, dens = 1.0, cover = 0.0, thin = 0.78;
    if (kind == 0) {        // a line: pressed at its start, thinning to its end
        w = mix(0.7, 1.0, smoothstep(0.0, 0.1, u)) * (1.0 - vC.y * smoothstep(0.25, 1.0, u)) * (0.85 + 0.3 * vnoise(vec2(u * L * 0.12, seed)));
        dens = 0.92 + 0.12 * (hair - 0.5);
    } else if (kind == 1) { // a leaf: one press of the brush, swelling then drawn out to a point
        float k = pow(max(u, 0.0), 0.66);
        w = pow(max(sin(3.14159 * min(k, 1.0)), 0.0), 0.85);
        rough *= 0.5;
        dens = 0.98 - 0.30 * smoothstep(0.35, 1.0, u) + 0.22 * (hair - 0.5) - 0.12 * smoothstep(0.1, 0.0, abs(v + 0.1 * (hair - 0.5)));
    } else if (kind == 2) { // a bamboo's joint: a wide flat brush loaded on its edges, dry in the middle
        w = 0.90 + 0.10 * pow(abs(2.0 * u - 1.0), 8.0);
        rough *= 0.35;
        float e = smoothstep(0.25, 1.0, abs(v + 0.12));
        dens = 0.42 + 0.46 * e + 0.45 * (hair - 0.5) + 0.25 * smoothstep(0.10, 0.0, min(u, 1.0 - u) * L * 0.12);
        cover = 1.0;
    } else if (kind == 3) { // a wash: no edge, mottled
        float ends = smoothstep(0.0, 0.25, u) * smoothstep(1.0, 0.75, u);
        w = 1.0;
        dens = ends * (1.0 - smoothstep(0.0, 1.0, abs(v))) * (0.6 + 0.8 * fbm3(vWorld * 0.5 + seed));
        rough = 0.0; dry = 0.0; aa = 1.0; thin = 0.3;
    } else if (kind == 5) { // a disc
        float r = length(vec2((u - 0.5) * vC.w / W, v)) + rough * 0.3;
        float e = 1.0 - smoothstep(1.0 - max(aa * 1.5, 0.04), 1.0, r);
        dens = (0.72 + 0.28 * smoothstep(0.75, 0.98, r) + 0.25 * (fbm3(vWorld * 0.9 + seed) - 0.5)) * e;
        fragColor = lay(vWorld, vC.z * e, dens * vA.w, vB.w > 1.5 ? uAccent : mix(SUMI, INDIGO, vB.w), 0.7);
        return;
    } else if (kind == 4) { // a feather: bare paper in a line of ink, drawn out to a point
        w = pow(max(1.0 - u, 0.0), 0.62) * (0.85 + 0.25 * sin(u * 9.0 + seed));
        float in_ = 1.0 - smoothstep(1.0 - aa / max(w, 0.05), 1.0 + aa * 0.3, abs(v) / max(w, 1e-3) + rough * 0.4);
        float line = (0.045 + 0.05 * hair) / max(W, 0.05);     // as wide on a big one as on a small one
        float rim = smoothstep(w - line - aa, w - line * 0.4, abs(v)) * smoothstep(0.02, 0.22, u);
        rim = max(rim, smoothstep(0.93, 0.98, u));
        float inner = 0.35 * smoothstep(0.10, 0.02, abs(v - 0.25 * w)) * smoothstep(0.1, 0.35, u) * smoothstep(0.8, 0.5, u); // one light stroke inside
        fragColor = lay(vWorld, vC.z * in_, in_ * max(rim * 0.92, inner * 0.6) * vA.w, SUMI, 0.6);
        return;
    }
    float side = abs(v) / max(w, 1e-3) + rough;
    float edge = 1.0 - smoothstep(1.0 - max(aa / max(w, 0.05), 0.07), 1.0 + max(aa, 0.0) * 0.5, side);
    if (kind == 3) edge = 1.0;
    // the bristles part as the brush dries: along the way, and on its edges
    float gaps = dry * (0.25 + 0.75 * smoothstep(0.25, 1.0, u)) + 0.35 * dry * smoothstep(0.6, 1.0, side);
    float ink = smoothstep(gaps - 0.08, gaps + 0.08, 0.6 * hair + 0.4 * hair2 + 0.02);
    if (kind != 3) dens *= mix(1.0, ink, sat(dry * 2.0));
    float lead = smoothstep(vC.x, vC.x - 0.03, u + (hair - 0.5) * 0.05);
    if (vC.x >= 1.0) lead = 1.0;
    float tone = vB.w;
    vec3 col = tone > 1.5 ? uAccent : mix(SUMI, INDIGO, tone);
    fragColor = lay(vWorld, cover * vC.z * edge * lead, dens * edge * lead * vA.w, col, thin);
}
)";

// ---------------------------------------------------------------- suminagashi: ink let down on water, drop after drop
// Each drop opens the older ones round it (an incompressible sheet: a point at d from its center came from
// sqrt(d2 - r2)); going back through the drops from the last one, a pixel finds the one it lies in and which of its rings.
// The jacobian goes along, so every ring's edge is as sharp as the screen wherever it was drawn out.
inline const char* FLOAT_FS = R"(#version 330 core
in vec2 vUV;
out vec4 fragColor;
uniform int uCount;
uniform vec4 uDrop[20]; // center, radius squared, seed
uniform vec4 uRing[20]; // a ring's share of the radius squared, its ink's strength, the accent's ring (-1 none), -
uniform vec4 uFlow;     // the current: how far it has combed the ink, its clock, -, -
void main() {
    vec2 p0 = uView.xy + (vUV * 2.0 - 1.0) * uView.zw;
    // the slow current, larger folds first, finer ones riding on them (stage.cpp's carried())
    vec2 p = p0;
    float f0 = 0.135, a = 3.1 * uFlow.x, t = uFlow.y;
    for (int i = 0; i < 4; i++) {
        float q = float(i);
        p += a * vec2(sin(p.y * f0 + t * 0.10 + q * 1.9), cos(p.x * f0 * 1.13 - t * 0.09 + q * 2.7));
        f0 *= 1.75;
        a *= 0.52;
    }
    p += 0.35 * (vec2(vnoise(p * 0.7), vnoise(p * 0.7 + 31.0)) - 0.5);
    mat2 J = mat2(dFdx(p), dFdy(p));
    float dens = 0.0, red = 0.0;
    for (int i = uCount - 1; i >= 0; i--) {
        vec2 v = p - uDrop[i].xy;
        float r2 = uDrop[i].z, d2 = max(dot(v, v), 1e-5);
        if (d2 >= r2) { // pushed out by this drop
            float k = r2 / d2, s = sqrt(max(1.0 - k, 0.0));
            float g = min(k / (d2 * max(s, 0.03)), 40.0);
            mat2 M = mat2(s + v.x * v.x * g, v.x * v.y * g, v.x * v.y * g, s + v.y * v.y * g);
            J = M * J;
            p = uDrop[i].xy + v * s;
            continue;
        }
        // in this drop: its rings, the first let down outermost
        float seed = uDrop[i].w, a0 = uRing[i].x;
        float wob = (vnoise(v * 0.8 + seed) - 0.5) * 0.35;
        float k = (r2 - d2) / a0;
        vec2 grad = -2.0 * (v * J) / a0; // the ring count's change over a pixel, both ways
        float px = max(length(grad), 1e-4);
        float n = floor(k), f = k - n;
        float h = hash12(vec2(n, seed)), h2 = hash12(vec2(n, seed + 7.0));
        float wide = mix(0.10, 0.74, h * h) + wob * 0.3;          // a hairline or a broad band
        float fade = mix(0.30, 1.0, smoothstep(0.15, 0.6, h2));   // black, or thinned with water
        // ink against clear water: a sharp shore outside, soaking off inward
        float soak = mix(0.03, 0.20, hash12(vec2(n, seed + 3.0)));
        float line = smoothstep(0.0, max(px, 0.10 * wide), f) * (1.0 - smoothstep(wide - max(px, 0.02), wide + max(px, soak), f));
        fade *= mix(0.45, 1.0, smoothstep(0.0, 1.5, k));                // the first let down: the thinnest
        float body = line * fade * (1.0 - 0.18 * smoothstep(0.0, wide, f));
        body = mix(body, wide * fade * 0.7, smoothstep(0.35, 1.2, px)); // rings finer than the pixel: their mean
        body += 0.10 * h2 * (1.0 - f) * smoothstep(0.0, px, f);         // the water between, faintly tinted
        dens = body * uRing[i].y;
        red = step(abs(n - uRing[i].z), 0.1);
        break;
    }
    dens *= 0.85 + 0.3 * vnoise(p0 * 0.6);
    fragColor = lay(p0, 0.0, dens, red > 0.5 ? uAccent : SUMI, 0.72);
}
)";

// ---------------------------------------------------------------- the scroll: crags travelling past in the mist
inline const char* CRAG_FS = R"(#version 330 core
in vec2 vUV;
out vec4 fragColor;
uniform vec4 uTravel; // the far crags' way, the near ones', how much is painted (0 .. 1), what is left of it
uniform vec3 uGround; // the foot of the far ones, of the near ones, their size
// One plane of crags: ink density at p (x), how much of the plane stands there, hiding what is behind it (y).
vec2 crags(vec2 p, float foot, float cell, float tall, float seed) {
    float x = p.x / cell, id0 = floor(x);
    float dens = 0.0, solid = 0.0;
    if (p.y > foot + tall * 1.25) return vec2(0.0);
    // (broken lines, not curves: the rock is cut)
    float ya = p.y * 0.85 + 0.12 * p.x, yb = p.y * 2.7 - 0.5 * p.x;
    float j1 = mix(hash12(vec2(floor(ya), seed)), hash12(vec2(floor(ya) + 1.0, seed)), fract(ya)) - 0.5;
    float j2 = mix(hash12(vec2(floor(yb), seed + 2.0)), hash12(vec2(floor(yb) + 1.0, seed + 2.0)), fract(yb)) - 0.5;
    for (int i = -1; i <= 1; i++) {
        float id = id0 + float(i);
        float h0 = hash12(vec2(id, seed)), h1 = hash12(vec2(id, seed + 1.0)), h2 = hash12(vec2(id, seed + 2.0));
        if (h2 < 0.36) continue; // a gap: the mist, the water
        for (int k = 0; k < 3; k++) { // a great pillar and its two shoulders
            float hk = hash12(vec2(id, seed + 5.0 + float(k)));
            float H = tall * (k == 0 ? 0.62 + 0.55 * h0 : 0.28 + 0.36 * hk);
            float cx = (id + 0.5 + 0.35 * (h1 - 0.5) + (k == 0 ? 0.0 : (k == 1 ? -0.23 : 0.21) * (0.7 + 0.6 * hk))) * cell;
            float y = (p.y - foot) / H;
            if (y > 1.0) continue;
            // steep walls standing on their own mist, a rounded, stepped head
            float up = max(1.0 - y, 0.0);
            float w = cell * (k == 0 ? 0.20 : 0.15) * (0.36 + 0.64 * pow(up, 0.62)) * sqrt(min(up / 0.09, 1.0));
            w *= 1.0 + 0.62 * j1 + 0.20 * j2;
            float lean = (hk - 0.5) * 1.4 * y;
            float dx = p.x - cx - lean - 0.16 * j2;
            float d = w - abs(dx); // > 0 inside
            float in_ = smoothstep(-uPx, uPx, d);
            if (in_ <= 0.0) continue;
            float s = dx / max(w, 0.05);                       // -1 .. 1 across it
            // the wall's cracks: long hatches falling from the head, darker on the shaded side
            float u = dx * 1.9 + 0.35 * j1 + 0.12 * j2 + id * 7.0 + 0.6 * vnoise(vec2(dx * 1.7, id)), brk = vnoise(vec2(u * 0.8, p.y * 0.55 + seed));
            float hatch = smoothstep(0.34 * brk, 0.05, abs(fract(u) - 0.5)) * smoothstep(0.30, 0.55, brk);
            float fine = smoothstep(0.62, 0.80, vnoise(vec2(dx * 13.0 + id * 3.0, p.y * 0.9)));
            float shade = 0.12 + 0.34 * smoothstep(-0.3, 1.0, s) + hatch * (0.62 + 0.50 * s) + 0.30 * fine * (0.6 + 0.4 * s);
            float line = exp(-d * 15.0) * (0.55 + 0.75 * vnoise(vec2(p.y * 1.3, id + float(k) * 9.0)));
            // brushwood on the head and the ledges: small dabs of the brush's tip
            float top = smoothstep(0.80, 1.0, y) + exp(-abs(d) * 6.0) * smoothstep(0.50, 0.68, vnoise(vec2(p.y * 0.8 + id, 3.0)));
            vec2 g = p * vec2(3.3, 4.1) + vec2(id * 5.0, 0.0), gi = floor(g);
            float dab = smoothstep(0.36, 0.18, length((g - gi - 0.5 + 0.7 * (vec2(hash12(gi), hash12(gi + 9.0)) - 0.5)) * vec2(0.8, 1.2))) * step(0.52, hash12(gi + 4.0)) * top;
            float mist = smoothstep(0.02, 0.62, y + 0.35 * (vnoise(vec2(p.x * 0.22 + seed, p.y * 0.5)) - 0.5));
            float q = (shade * 0.62 + line * 0.8 + dab * 0.75) * mist * in_;
            float cover = in_ * smoothstep(0.0, 0.35, mist);
            dens = mix(dens, q, cover);
            solid = max(solid, cover);
        }
    }
    return vec2(dens, solid);
}
void main() {
    vec2 p = uView.xy + (vUV * 2.0 - 1.0) * uView.zw;
    if (beside(p) <= 0.0) { fragColor = vec4(0.0); return; }
    // painted a little ahead of the eye: at the right edge the ink is still coming
    float wet = smoothstep(1.0, 0.72, vUV.x + 0.12 * (vnoise(p * 0.5) - 0.5));
    float soak = vnoise(p * 0.55 + 7.0) * 0.6 + 0.4 * abs(p.x) / uView.z;
    float painted = smoothstep(soak - 0.15, soak + 0.15, uTravel.z * 1.3 - 0.15) * uTravel.w * mix(0.25, 1.0, wet);
    vec2 a = crags(vec2(p.x + uTravel.x, p.y), uGround.x, 10.5 * uGround.z, 15.0 * uGround.z, 3.0);
    vec2 b = crags(vec2(p.x + uTravel.y, p.y), uGround.y, 15.0 * uGround.z, 12.5 * uGround.z, 19.0);
    float mist = 0.65 + 0.35 * smoothstep(0.7, 0.4, fbm3(vec2(p.x * 0.10 + uTravel.x * 0.05, p.y * 0.4)));
    vec4 c = lay(p, 0.0, a.x * 0.46 * mist * painted, mix(SUMI, INDIGO, 0.6), 0.75);
    vec4 d = lay(p, b.y * painted, b.x * 1.05 * painted, SUMI, 0.75);
    fragColor = d + c * (1.0 - d.a);
}
)";

// ---------------------------------------------------------------- the carp: a strip bent along each one's spine
inline const char* KOI_VS = R"(#version 330 core
layout(location = 0) in vec4 aPos; // world xy; along the body (0 the nose, 1 the tail's root), across, in body lengths
layout(location = 2) in float aPale; // how much of its ink is left there: it dives behind the HUD's columns
layout(location = 1) in vec4 aFish; // 0 the shadow, 1 white and accent, 2 black, 3 white and ink; seed; the fins' beat; painted so far (over 2: leaving, 2 + what is left)
uniform mat4 uVP;
out vec2 vB;
out vec2 vWorld;
out float vPale;
flat out vec4 vF;
void main() {
    vB = aPos.zw;
    vWorld = aPos.xy;
    vF = aFish;
    vPale = aPale;
    gl_Position = uVP * vec4(aPos.xy, 0.0, 1.0);
}
)";

inline const char* KOI_FS = R"(#version 330 core
in vec2 vB;
in vec2 vWorld;
in float vPale;
flat in vec4 vF;
out vec4 fragColor;
uniform float uLen; // a body's length (world)
vec4 acc = vec4(0.0);
void over(vec3 c, float d) { d = sat(d); acc = vec4(acc.rgb * (1.0 - d) + c * d, acc.a * (1.0 - d) + d); }
float halfWidth(float x) {
    if (x <= 0.0 || x >= 1.06) return 0.0;
    float t = min(x, 1.0);
    return 0.262 * sqrt(t) * pow(1.0 - t, 1.02) + 0.021 * smoothstep(0.0, 0.35, t);
}
// A fin: a fan of rays from its root. Returns the wash's density; q from the root, axis its middle, spread to each side.
float fan(vec2 q, float axis, float spread, float R, float fork, float rays, float seed, float px) {
    float r = length(q), t = (atan(q.y, q.x) - axis) / spread;
    float edge = R * (1.0 - fork * exp(-t * t * 9.0) + 0.05 * sin(t * rays * 3.1 + seed)) * (1.0 - 0.22 * t * t * (1.0 - fork));
    float in_ = smoothstep(edge, edge - 0.012 - 0.10 * R, r) * smoothstep(1.0, 0.90, abs(t));
    float k = r / R;
    float hair = vnoise(vec2(t * rays * 1.7 + seed, k * 2.0));
    float w = 0.22 + 0.5 * smoothstep(px * 3.0, px * 0.5, r * spread / rays);
    float ray = smoothstep(w, w * 0.3, abs(fract(t * rays * 0.5 + 0.5) - 0.5) * 2.0);
    float d = 0.15 + 0.42 * ray * smoothstep(0.25, 0.55, hair + 0.35 * (1.0 - k)) * (1.0 - 0.55 * k) + 0.40 * exp(-k * 5.0)
            + 0.22 * smoothstep(0.75, 0.98, abs(t));
    return in_ * d;
}
void main() {
    float kind = vF.x, seed = vF.y, x = vB.x, y = vB.y, ay = abs(y), px = uPx / uLen;
    float painted = vF.w > 1.9 ? vF.w - 2.0 : smoothstep(vF.w, vF.w - 0.12, x * 0.72 + 0.1 * vnoise(vB * 9.0)); // from the head to the tail
    float hw = halfWidth(x);
    float n = vnoise(vec2(x * 26.0 + seed, y * 40.0));
    float sd = ay - hw + (vnoise(vec2(x * 14.0, sign(y) * 3.0 + seed)) - 0.5) * 0.006; // < 0 on the body
    if (kind < 0.5) { // its shadow on the bed, before it is painted and under it after
        float tail = smoothstep(0.92, 1.0, x) * smoothstep(1.30, 1.05, x) * smoothstep(0.16, 0.0, ay - (x - 0.95) * 0.25);
        float b = max(smoothstep(0.05, -0.05, sd) * smoothstep(-0.05, 0.1, x) * smoothstep(1.08, 0.95, x), 0.7 * tail);
        fragColor = lay(vWorld, 0.0, b * 0.20 * vF.w * vPale, INDIGO, 0.0);
        return;
    }
    bool black = kind > 1.5 && kind < 2.5, spotted = kind > 2.5;
    float beat = vF.z;
    vec2 m = vec2(x, ay); // both sides alike
    float side = y < 0.0 ? -1.0 : 1.0;
    float px2 = max(px, 0.0022);
    // the fins under the body: the tail's two lobes, the pectorals, the pelvics
    vec3 finInk = SUMI;
    float tl = fan(vec2(x - 0.90, y), 0.0, 0.46, 0.40, 0.42, 17.0, seed, px);
    float pc = fan(m - vec2(0.215, 0.070), 0.92 - 0.24 * beat * side, 0.50, 0.225, 0.0, 11.0, seed + side, px);
    float pv = fan(m - vec2(0.52, 0.068), 0.62 + 0.14 * beat * side, 0.36, 0.125, 0.0, 7.0, seed + 5.0 + side, px);
    over(finInk, max(max(tl, pc), pv) * (black ? 1.25 : 0.85));
    // the body: bare paper, then its washes
    float body = smoothstep(px2, -px2, sd) * step(0.0, x);
    float relief = texture(uPaper, (vWorld - uView.xy) / uView.zw * 0.5 + 0.5).r * 2.0;
    over(uPaperCol * relief, body);
    float round_ = sat(ay / max(hw, 1e-3));
    float hair = vnoise(vec2(x * 7.0 + seed, y * 95.0)), wet = fbm3(vec2(x * 9.0 + seed, y * 13.0));
    // the scales: rows of arcs, turned to the tail
    float N = 27.0;
    float sc = 0.0;
    for (int k = 0; k < 2; k++) {
        vec2 g = vec2(x * N * 0.5 + float(k) * 0.5, y * N + float(k) * 0.5);
        vec2 c = vec2(fract(g.x) * 2.0 - 0.45, fract(g.y) - 0.5);
        float rr = length(vec2(c.x, c.y * 1.55));
        sc = max(sc, smoothstep(0.13 + px * N, 0.03, abs(rr - 0.80)) * step(0.0, c.x) * smoothstep(0.52, 0.40, abs(c.y)));
    }
    float flank = smoothstep(0.25, 0.33, x - 0.4 * ay) * smoothstep(0.99, 0.86, x);
    if (black) {
        float back = 0.80 - 0.42 * smoothstep(0.35, 0.95, round_) + 0.30 * (wet - 0.5) + 0.20 * (hair - 0.5);
        back *= 1.0 - 0.38 * smoothstep(0.035, 0.0, abs(ay - 0.050)) * smoothstep(0.24, 0.05, x); // the brow, lighter
        back = mix(back, back * 0.72 + 0.42 * sc, flank);
        back -= 0.55 * smoothstep(0.62, 0.80, hair) * smoothstep(0.35, 0.8, x); // the brush drying toward the tail
        over(SUMI, body * back);
    } else {
        over(mix(SUMI, INDIGO, 0.5), body * 0.20 * smoothstep(0.45, 1.0, round_));
        // the accent in saddles, soaked into the paper: a darker shore
        float w = (wet - 0.5) * 0.065 + (n - 0.5) * 0.012;
        float s0 = length((vB - vec2(0.135, 0.004)) * vec2(1.0, 1.15)) - 0.052;
        float s1 = length((vB - vec2(0.375, 0.030)) * vec2(0.72, 1.0)) - 0.088;
        float s2 = length((vB - vec2(0.610, -0.022)) * vec2(0.62, 1.0)) - 0.066;
        float s3 = length((vB - vec2(0.845, 0.004)) * vec2(0.55, 1.0)) - 0.034;
        float s = min(min(s0, s1), min(s2, s3)) + w;
        if (spotted) { // (its marks: broader, of ink)
            s0 = length((vB - vec2(0.150, -0.045)) * vec2(0.8, 1.0)) - 0.050;
            s1 = length((vB - vec2(0.330, -0.030)) * vec2(0.80, 1.0)) - 0.066;
            s2 = length((vB - vec2(0.545, 0.034)) * vec2(0.55, 1.0)) - 0.060;
            s3 = length((vB - vec2(0.790, -0.010)) * vec2(0.50, 1.0)) - 0.034;
            s = min(min(s0, s1), min(s2, s3)) + w * 1.3;
        }
        float spot = smoothstep(0.004, -0.004, s);
        over(spotted ? SUMI : uAccent, body * spot * (0.74 + 0.26 * smoothstep(-0.022, 0.0, s) + 0.24 * (wet - 0.5)));
        over(mix(SUMI, spotted ? uPaperCol : uAccent, (spotted ? 0.8 : 0.35) * spot), body * flank * sc * (0.18 + 0.40 * smoothstep(0.35, 0.7, vnoise(vB * 11.0 + seed))));
    }
    // its outline: one line, pressed and let go
    float lw = 0.0034 + 0.0050 * vnoise(vec2(x * 6.0 + seed, side));
    float ol = smoothstep(lw + px2, lw * 0.4, abs(sd + 0.002)) * smoothstep(-0.004, 0.01, x) * smoothstep(1.0, 0.93, x);
    over(SUMI, ol * (0.62 + 0.38 * smoothstep(0.3, 0.55, vnoise(vec2(x * 17.0, side + seed)))));
    // the gill's arc, the eyes, the nostrils, the barbels
    float gill = smoothstep(0.0036 + px2, 0.001, abs(x - 0.236 + 3.2 * ay * ay)) * smoothstep(0.018, 0.045, ay) * body;
    over(black ? uPaperCol : SUMI, gill * (black ? 0.55 : 0.7));
    vec2 e = m - vec2(0.098, 0.061);
    float er = length(e * vec2(0.85, 1.0));
    over(uPaperCol * relief, smoothstep(0.0175 + px2, 0.0165, er) * (black ? 0.85 : 0.5));
    over(SUMI, smoothstep(0.0105 + px2, 0.0095, er));
    over(SUMI, 0.8 * smoothstep(0.0045 + px2, 0.003, length(m - vec2(0.034, 0.017))));
    float bx = 0.020 - x; // forward of the mouth's corners, bowed outward
    float by = ay - 0.032 - 1.25 * bx + 11.0 * bx * bx + 0.004 * beat * bx / 0.05;
    over(SUMI, 0.9 * smoothstep(0.0034 * (1.0 - bx / 0.075) + px2, 0.0006, abs(by) * 0.62) * step(0.0, bx) * smoothstep(0.062, 0.050, bx));
    // the dorsal fin, folded to one side as it swims
    float dx = (x - 0.33) / 0.36;
    if (dx > 0.0 && dx < 1.0) {
        float lean = 0.75 * beat, h = 0.052 * pow(dx, 0.35) * pow(1.0 - dx, 0.7) * 1.6;
        float o = y - lean * h * 0.5;
        float f = smoothstep(px2, -px2, abs(o) - max(h * abs(lean) * 0.5, 0.0055 * (1.0 - 0.6 * dx)));
        float ray = smoothstep(0.55, 0.2, abs(fract(dx * 15.0 - o * 9.0) - 0.5) * 2.0);
        over(SUMI, f * (0.38 + 0.45 * ray) * (0.75 + 0.5 * (hair - 0.5)));
        over(SUMI, 0.85 * smoothstep(0.0048 * (1.0 - 0.7 * dx) + px2, 0.001, abs(y)));
    }
    float show = beside(vWorld) * uShow * painted * vPale;
    fragColor = acc * show;
}
)";

} // namespace sumi_shaders
