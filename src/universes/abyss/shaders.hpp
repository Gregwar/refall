#pragma once
// ABYSS's shaders (see abyss.cpp). Everything is drawn in linear HDR: the water is near black, the living lights go
// above 1 and bloom; the post tone-maps, vignettes and dithers (dark gradients band without it).

namespace abyss_shaders {

// Shared helpers, inserted after each fragment shader's #version line.
inline const char* COMMON_GLSL = R"(
float hash11(float p) { p = fract(p * 0.1031); p *= p + 33.33; p *= p + p; return fract(p); }
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), u.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = p * 2.03 + vec2(1.7, 9.2); a *= 0.5; }
    return s;
}
float fbm3(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 3; i++) { s += a * vnoise(p); p = p * 2.07 + vec2(5.1, 1.3); a *= 0.5; }
    return s / 0.875;
}
float sdBox(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
float sdRound(vec2 p, vec2 b, float r) { vec2 d = abs(p) - b + r; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - r; }
float sdSeg(vec2 p, vec2 a, vec2 b) { vec2 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6), 0.0, 1.0); return length(pa - ba * h); }
)";

// ---------------------------------------------------------------- the water: depth, light, distant life, seabed

inline const char* WORLD_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;          // center xy, half extents (board units)
uniform float uPx, uTime;
uniform vec3 uDeep, uWater, uSurf, uGlow;
uniform float uFrom;         // where the light falls from (board x)
uniform float uRays;         // light from the far surface (calm)
uniform float uLevel;        // the song, 0 calm .. 1 a peak: the water takes a little of the living light
uniform float uFlash;
uniform float uQuad;         // seconds since a quad (the plankton bloom)
uniform vec3 uQuadCol;
uniform float uSlow;         // the abyss goes dark
uniform vec4 uLure;          // anglerfish lure: x, y, intensity, facing
uniform vec3 uLureCol;
uniform float uOver;
uniform float uSurface;      // the setup's descent: 1 just under the surface .. 0 in the deep
uniform float uClose;        // the teardown: the water closing to black
uniform float uBridge;
uniform vec3 uBridgeCol;
uniform vec4 uWell, uColL, uColR;

void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float top = uView.y + uView.w, bot = uView.y - uView.w;
    float t = clamp((p.y - bot) / (2.0 * uView.w), 0.0, 1.0); // 0 bottom .. 1 top

    // The water column: black below, a soft light of the far surface falling into it from one side, wider and fainter
    // with the depth, a slow murk drifting through it.
    float murk = fbm(p * 0.06 + vec2(uTime * 0.010, -uTime * 0.004));
    float x = (p.x - uFrom - (top - p.y) * 0.16 * sign(-uFrom + 0.01)) / (7.5 + 12.0 * (1.0 - t));
    float fall = exp(-x * x) * pow(t, 1.5);
    vec3 col = uDeep * (0.5 + 0.4 * t) + uWater * (0.05 * t * t + 0.78 * fall) * (0.55 + 0.85 * murk);
    col += uGlow * 0.030 * uLevel * fall * (0.5 + murk);
    // God rays far above (the calm), slanting and swaying, dying with depth.
    if (uRays > 0.001) {
        float rx = p.x + (top - p.y) * 0.22 * sign(-uFrom + 0.01);
        float r = pow(vnoise(vec2(rx * 0.32 + uTime * 0.025, 0.5)), 3.0)
                + 0.6 * pow(vnoise(vec2(rx * 0.85 - uTime * 0.04, 3.7)), 4.0);
        col += uSurf * r * exp(-(top - p.y) * 0.15) * (0.25 + 0.9 * exp(-x * x * 0.5)) * uRays * 0.11;
    }
    // The quad: the plankton blooms all through the water at once, in living patches, then dims.
    if (uQuad < 3.0) {
        float n = fbm3(p * vec2(0.12, 0.3) + vec2(0.0, -uTime * 0.4));
        float env = smoothstep(0.0, 0.15, uQuad) * (1.0 - smoothstep(0.3, 2.6, uQuad));
        col += uQuadCol * env * 0.12 * (0.3 + 1.4 * n * n);
    }
    col += uGlow * uFlash * 0.04 * (0.5 + t);

    // The abyss goes dark (slow motion) and the lights go out (game over).
    col *= 1.0 - 0.94 * uSlow;
    col *= 1.0 - 0.55 * uOver;
    // The descent: the surface's light overhead, fading as the scene sinks; the teardown closes the water.
    col += (uSurf * 0.35 + uWater * 0.6) * uSurface * uSurface * exp(-(top - p.y) * 0.12) * (0.7 + 0.5 * murk);
    col *= 1.0 - 0.85 * uClose;

    // The anglerfish (slow motion): its lure lights the water, its body only a silhouette in that halo.
    if (uLure.z > 0.001) {
        vec2 L = uLure.xy;
        float face = uLure.w;
        float d = length(p - L);
        vec3 halo = uLureCol * (exp(-d * 0.35) * 0.16 + exp(-d * 1.4) * 0.35 + exp(-d * d * 30.0) * 5.0);
        float flick = 0.85 + 0.15 * sin(uTime * 2.3) * sin(uTime * 3.7);
        vec2 q = p - L;
        q.x *= face;                               // the fish faces +x in q
        vec2 bc = vec2(-3.1, -1.5);                // body center behind and below the lure
        vec2 bq = q - bc;
        float body = length(bq / vec2(2.7, 2.1)) - 1.0;
        float tail = sdSeg(q, bc + vec2(-1.8, 0.1), bc + vec2(-4.4, 0.5)) - mix(0.9, 0.2, clamp((-(q.x - bc.x) - 1.8) / 2.6, 0.0, 1.0));
        float fish = min(body * 2.0, tail);
        // the open mouth: a dark gape at the front, teeth caught by the lure
        vec2 mq = q - (bc + vec2(1.9, -0.25));
        float mouth = length(mq / vec2(1.05, 0.8)) - 1.0;
        float ang = atan(mq.y, mq.x);
        float teethRow = abs(length(mq / vec2(1.05, 0.8)) - 1.0);
        float teeth = (1.0 - smoothstep(0.0, 0.12, teethRow)) * smoothstep(0.35, 0.0, abs(fract(ang * 3.2) - 0.5) - 0.12)
                      * step(-1.6, ang) * step(ang, 1.6) * (1.0 - step(0.0, -mq.x - 0.4));
        // the illicium: a thin rod arching from the head to the lure
        vec2 h0 = bc + vec2(1.2, 1.9), h1 = vec2(-0.9, 1.4);
        float rod = min(sdSeg(q, h0, h1), sdSeg(q, h1, vec2(0.0)));
        float lit = exp(-d * 0.55);
        float fishMask = 1.0 - smoothstep(-0.05, 0.05, fish);
        vec3 bodyCol = uDeep * 0.2 + uLureCol * (0.05 * lit + 0.35 * lit * lit * smoothstep(-0.35, 0.0, fish));
        vec3 c = col + halo * flick * uLure.z;
        c = mix(c, bodyCol, fishMask * uLure.z);
        c += vec3(1.0, 0.95, 0.85) * teeth * lit * 0.35 * uLure.z * (1.0 - step(0.0, mouth - 0.15));
        c = mix(c, uDeep * 0.1, (1.0 - smoothstep(0.02, 0.05, rod)) * uLure.z * 0.8);
        col = c;
    }

    // Quiet behind the HUD columns and the corner where the universe's name is written.
    float cl = sdBox(p - (uColL.xy + uColL.zw) * 0.5, (uColL.zw - uColL.xy) * 0.5);
    float cr = sdBox(p - (uColR.xy + uColR.zw) * 0.5, (uColR.zw - uColR.xy) * 0.5);
    float cm = 1.0 - smoothstep(-2.0, 4.0, min(cl, cr));
    col *= 1.0 - 0.35 * cm;

    // The well: a faint glass column, darker inside so the jelly reads; its walls catch a little light.
    vec2 wc = (uWell.xy + uWell.zw) * 0.5, wh = (uWell.zw - uWell.xy) * 0.5;
    float sw = sdBox(p - wc, wh);
    float inside = (1.0 - smoothstep(-uPx, uPx, sw)) * (1.0 - 0.75 * smoothstep(10.0, 13.0, p.y));
    vec3 glass = col * 0.3 + uDeep * 0.4;
    glass += uWater * 0.05 * (0.6 + 0.4 * sin((p.x - wc.x) * 0.9 + uTime * 0.2)) * smoothstep(bot, top, p.y);
    col = mix(col, glass, inside);

    // The bridge (a change of universe): the water closes over everything.
    if (uBridge > 0.0) col = mix(col, uBridgeCol, smoothstep(0.0, 0.85, uBridge));
    frag = vec4(col, 1.0);
}
)";

// ---------------------------------------------------------------- sprites: snow, jellies, sparks, threads

// a0: a.xy, b.xy (board). a1: rgb, alpha. a2: kind, size, p0, p1.
inline const char* SPRITE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 a0;
layout(location = 2) in vec4 a1;
layout(location = 3) in vec4 a2;
uniform mat4 uVP;
out vec2 vP;      // board units
out vec2 vL;      // local (dots: size units)
flat out vec4 v0, v1, v2;
void main() {
    int kind = int(a2.x + 0.5);
    float s = a2.y;
    vec2 p;
    vec2 l = aCorner;
    if (kind == 3) {
        vec2 a = a0.xy, b = a0.zw;
        vec2 d = b - a;
        float len = length(d);
        vec2 t = len > 1e-5 ? d / len : vec2(1.0, 0.0);
        vec2 n = vec2(-t.y, t.x);
        float ext = s * 0.5 + s * 6.0 + 0.04;
        p = mix(a - t * ext, b + t * ext, aCorner.x * 0.5 + 0.5) + n * aCorner.y * ext;
    } else {
        float ext = kind == 4 ? 6.0 : 4.0;
        l = aCorner * ext;
        p = a0.xy + l * s;
    }
    vP = p;
    vL = l;
    v0 = a0; v1 = a1; v2 = a2;
    gl_Position = uVP * vec4(p, 0.0, 1.0);
}
)";
inline const char* SPRITE_FS = R"(#version 330 core
in vec2 vP;
in vec2 vL;
flat in vec4 v0, v1, v2;
out vec4 frag;
uniform float uPx, uTime;
void main() {
    int kind = int(v2.x + 0.5);
    vec3 c = v1.rgb;
    float alpha = v1.a;
    if (kind == 0) {
        // a soft dot of light (marine snow, plankton): a gaussian core and a faint halo
        float d = length(vL);
        float v = exp(-d * d * 1.6) + exp(-d * 1.4) * 0.12;
        frag = vec4(c * v * alpha, 0.0);
        return;
    }
    if (kind == 4) {
        // a photophore: a crisp hot core in a wide soft halo
        float d = length(vL);
        float v = (1.0 - smoothstep(0.55, 1.0, d)) * 1.6 + exp(-d * 0.8) * 0.3;
        vec3 hot = mix(c, vec3(length(c) * 0.7), 0.4);
        frag = vec4((hot * (1.0 - smoothstep(0.0, 0.8, d)) * 1.2 + c * v) * alpha, 0.0);
        return;
    }
    if (kind == 3) {
        // a line from a to b
        vec2 a = v0.xy, b = v0.zw;
        float d = sdSeg(vP, a, b);
        float w = v2.y * 0.5;
        float core = 1.0 - smoothstep(w, w + uPx, d);
        frag = vec4(c * core * alpha, 0.0);
        return;
    }
    discard;
}
)";

// ---------------------------------------------------------------- tiles: jelly blocks, ghost, previews

// a0: center xy, half size xy (board). a1: rgb, alpha. a2: kind, age, type, neighbor mask. a3: scale, light, e2, e3.
inline const char* TILE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 a0;
layout(location = 2) in vec4 a1;
layout(location = 3) in vec4 a2;
layout(location = 4) in vec4 a3;
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vWorld;
flat out vec4 v0, v1, v2, v3;
void main() {
    vec2 p = a0.xy + aCorner * a0.zw;
    vLocal = aCorner * a0.zw;
    vWorld = p;
    v0 = a0; v1 = a1; v2 = a2; v3 = a3;
    gl_Position = uVP * vec4(p, 0.0, 1.0);
}
)";
inline const char* TILE_FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vWorld;
flat in vec4 v0, v1, v2, v3;
out vec4 frag;
uniform float uPx, uTime, uSlow, uBridge, uWave;
uniform vec3 uBridgeInk, uGlow, uDeep;
uniform vec4 uLit;   // the light of the drop's giant on the pieces: where from (y: 1 above, 0 both sides), how much, the beat

// Each piece carries its own pattern inside the jelly, so pieces read apart by pattern as well as by hue.
float motif(int type, vec2 q) {
    if (type == 0) {                       // I: three filaments
        float f = fract(q.y * 3.0 + 0.5) - 0.5;
        return exp(-f * f / 0.006) * 0.55;
    }
    if (type == 1) {                       // O: a ring
        float d = length(q) - 0.2;
        return exp(-d * d / 0.0011);
    }
    if (type == 2) {                       // T: radial canals, like a medusa's
        float a = atan(q.y, q.x);
        float r = length(q);
        return pow(abs(cos(a * 2.0)), 24.0) * smoothstep(0.34, 0.06, r) * 0.9 + exp(-r * r / 0.004) * 0.6;
    }
    if (type == 3) {                       // S: four photophores
        vec2 g = abs(q) - vec2(0.19);
        return exp(-dot(g, g) / 0.0018) * 1.1;
    }
    if (type == 4) {                       // Z: a cellular net
        vec2 g = q * 3.2 + 7.0;
        vec2 id = floor(g), f = fract(g);
        float d1 = 9.0, d2 = 9.0;
        for (int j = -1; j <= 1; j++)
            for (int i = -1; i <= 1; i++) {
                vec2 o = vec2(float(i), float(j));
                vec2 pt = o + 0.5 + 0.35 * sin(vec2(hash12(id + o), hash12(id + o + 3.3)) * 6.283 + uTime * 0.4);
                float d = length(f - pt);
                if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
            }
        return exp(-pow(d2 - d1, 2.0) / 0.006) * 0.6;
    }
    if (type == 5) {                       // J: a bright nucleus
        float r = length(q);
        return exp(-r * r / 0.005) * 1.3 + exp(-pow(r - 0.13, 2.0) / 0.0008) * 0.35;
    }
    // L: chevron ridges
    float f = fract((abs(q.x) * 1.0 + q.y) * 2.6) - 0.5;
    return exp(-f * f / 0.008) * 0.5;
}

float caustic(vec2 p, float t) {
    float n1 = vnoise(p + vec2(t * 0.30, -t * 0.21));
    float n2 = vnoise(p * 1.3 - vec2(t * 0.22, t * 0.17) + 4.0);
    return 1.0 - smoothstep(0.0, 0.07, abs(n1 - n2));
}

void main() {
    int kind = int(v2.x + 0.5);
    vec3 pc = v1.rgb;
    float alpha = v1.a;
    float age = v2.y;
    vec2 p = vLocal;
    float px = uPx;
    if (kind == 0 || kind == 3) {
        // A translucent gelatinous block lit from within.
        float s = v3.x;
        float light = v3.y;
        float fl = age >= 0.0 ? exp(-age * 5.0) * 0.45 : 0.0;    // lock: the jelly quivers (no flare, no glow)
        float jig = age >= 0.0 ? sin(age * 17.0) * exp(-age * 5.0) : 0.0;  // the jelly settling
        float wob = 0.010 * s * (1.0 + 1.5 * fl + (kind == 3 ? 0.6 : 0.0));
        p += wob * vec2(sin(uTime * 2.3 + vWorld.y * 2.1 + vWorld.x), cos(uTime * 1.9 + vWorld.x * 2.4 - vWorld.y));
        p.y *= 1.0 + 0.07 * jig;
        p.x *= 1.0 - 0.05 * jig;
        int mask = int(v2.w + 0.5);
        float L = (mask & 1) != 0 ? 0.64 : 0.455, R = (mask & 2) != 0 ? 0.64 : 0.455;
        float U = (mask & 4) != 0 ? 0.64 : 0.455, D = (mask & 8) != 0 ? 0.64 : 0.455;
        vec2 lo = vec2(-L, -D) * s, hi = vec2(R, U) * s;
        float sd = sdRound(p - (lo + hi) * 0.5, (hi - lo) * 0.5, 0.17 * s);
        float cov = 1.0 - smoothstep(-px * 0.8, px * 0.8, sd);
        if (cov <= 0.0) discard;
        float din = max(-sd, 0.0) / s;
        vec2 q = vLocal / s;
        // the light: slow breathing in slow motion, the beat, the quad bloom
        light *= 1.0 + uSlow * 0.4 * sin(uTime * 0.8 + vWorld.y * 0.25 + vWorld.x * 0.1);
        light += uWave * 0.6;
        // a crisp membrane, the body full of its light, its own pattern in it
        float w = 1.2 * px / s;
        float rim = 1.0 - smoothstep(0.045, 0.045 + w, din);
        float under = (1.0 - smoothstep(0.045, 0.16, din)) * (1.0 - rim);        // (darker just inside it)
        float core = exp(-dot(q, q) / 0.16);
        float vein = caustic(vWorld * 1.6 + v2.z * 3.0, uTime);
        float mot = motif(int(v2.z + 0.5), q);
        // what goes on round the well lights the jelly from its side, a little more on the beat
        float litK = uLit.z * mix(exp(-(5.0 - abs(vWorld.x)) * 0.25), smoothstep(-13.0, 9.0, vWorld.y), uLit.y);
        vec2 from = normalize(vec2(sign(vWorld.x) * (1.0 - 0.7 * uLit.y), uLit.y) + 1e-4);
        light *= 1.0 + uLit.z * 0.10;
        vec3 col = pc * (0.34 + 0.26 * core) * light * (1.0 - 0.45 * under);
        col += pc * vein * 0.07 * light;
        col += mix(pc, vec3(1.0), 0.16) * rim * (0.78 * light + 0.12);
        col += mix(pc, vec3(1.0), 0.30) * min(mot, 1.0) * 0.50 * light;
        col += mix(pc, uGlow, 0.35) * litK * (0.7 + 0.5 * uLit.w) * smoothstep(-0.1, 0.5, dot(q, from)) * (0.16 + 0.45 * rim);
        float a = 0.93;
        // the bridge: a plain block in the bridge's ink
        float b = smoothstep(0.2, 0.85, uBridge);
        col = mix(col, uBridgeInk * (0.75 + 0.35 * rim), b);
        a = mix(a, 1.0, b);
        a *= cov * alpha;
        frag = vec4(col * cov * alpha, a);
        return;
    }
    if (kind == 1) {
        // The ghost: a thin membrane, empty.
        float sd = sdRound(p, vec2(0.44), 0.16);
        float line = 1.0 - smoothstep(0.018, 0.018 + px * 1.2, abs(sd + 0.018));
        float fill = (1.0 - smoothstep(-px, px, sd)) * 0.07;
        vec3 col = pc * (line * 0.62 + fill);
        float a = (line * 0.6 + fill) * alpha * (1.0 - uBridge);
        frag = vec4(col * alpha * (1.0 - uBridge), a);
        return;
    }
    if (kind == 2) {
        // A cleared cell bursting: a flash, then the jelly breaks into points of light (v3.x: progress 0..1).
        float k = v3.x;
        float sd = sdRound(p, vec2(0.455), 0.17);
        float cov = 1.0 - smoothstep(-px, px, sd);
        float n = vnoise(vWorld * 7.0 + v2.z) * 0.8 + vnoise(vWorld * 17.0) * 0.2;
        float keep = smoothstep(k * 1.15 - 0.05, k * 1.15, n);
        float edge = exp(-pow((n - k * 1.15) / 0.05, 2.0));
        vec3 hot = mix(pc, vec3(1.0), 0.25);   // the jelly's own light, not a white flare spilling around
        vec3 col = hot * (0.9 * (1.0 - k) * keep + edge * 1.3 * (1.0 - k));
        float a = cov * keep * (1.0 - k) * alpha;
        frag = vec4(col * cov * alpha * (1.0 - uBridge), a * (1.0 - uBridge));
        return;
    }
    if (kind == 5) {
        // A bubble of water (v3.x: radius, v3.y: seed, v2.y: age): a thin bright skin, the light caught on its
        // upper side, a faint glint below, almost clear inside; it wobbles as it rises.
        float R = v3.x;
        float ang = atan(p.y, p.x);
        float wob = 1.0 + 0.035 * sin(ang * 2.0 + age * 6.0 + v3.y) + 0.02 * sin(ang * 3.0 - age * 4.3 + v3.y * 2.0);
        float r = length(p) / (R * wob);
        float aa = px / R * 1.2;
        float disc = 1.0 - smoothstep(1.0 - aa, 1.0, r);
        if (disc <= 0.0) discard;
        float skin = exp(-pow((1.0 - r) / (0.09 + aa), 2.0));
        float fres = pow(clamp(r, 0.0, 1.0), 4.0);
        vec2 q = p / R;
        float spec = exp(-dot(q - vec2(-0.38, 0.42), q - vec2(-0.38, 0.42)) / 0.012);
        float arc = exp(-pow((r - 0.8) / 0.05, 2.0)) * smoothstep(0.2, 0.8, dot(normalize(q + 1e-4), vec2(-0.55, 0.83)));
        float glint = exp(-pow((r - 0.82) / 0.06, 2.0)) * smoothstep(0.5, 0.95, dot(normalize(q + 1e-4), vec2(0.5, -0.86)));
        // an air bubble: empty, only its rim in the jelly's color and a small glint of light
        vec3 rimC = mix(pc, vec3(1.0), 0.3);
        vec3 col = rimC * (skin * 0.8 + fres * 0.25) + vec3(0.9, 1.0, 1.0) * (spec * 0.7 + arc * 0.2);
        float a = clamp(0.25 * fres + 0.6 * skin + spec * 0.6 + arc * 0.2, 0.0, 1.0) * disc;
        col *= disc * alpha * (1.0 - uBridge);
        frag = vec4(col, a * alpha * (1.0 - uBridge));
        return;
    }
    discard;
}
)";

// ---------------------------------------------------------------- HUD panels (refall-scene's menu)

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

// ---------------------------------------------------------------- bloom and the post

inline const char* DOWN_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uTexel;
uniform float uThreshold;   // > 0 on the first step only
uniform vec4 uView, uWell, uColL, uColR; // (as in the world)
float inBox(vec2 p, vec4 b) { return 1.0 - smoothstep(-0.2, 0.2, sdBox(p - (b.xy + b.zw) * 0.5, (b.zw - b.xy) * 0.5)); }
void main() {
    vec3 c = texture(uTex, vUv + vec2(-uTexel.x, -uTexel.y)).rgb + texture(uTex, vUv + vec2(uTexel.x, -uTexel.y)).rgb
           + texture(uTex, vUv + vec2(-uTexel.x, uTexel.y)).rgb + texture(uTex, vUv + vec2(uTexel.x, uTexel.y)).rgb;
    c *= 0.25;
    if (uThreshold > 0.0) {
        float m = max(c.r, max(c.g, c.b));
        float k = clamp((m - uThreshold * 0.5) / uThreshold, 0.0, 1.0);   // a soft knee
        c *= k * k * max(m - uThreshold * 0.5, 0.0) / max(m, 1e-4);
        // (the living lights only: not the blocks, nor the previews)
        vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
        c *= 1.0 - max(inBox(p, uWell), max(inBox(p, uColL), inBox(p, uColR)));
    }
    frag = vec4(c, 1.0);
}
)";
inline const char* UP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uTexel;
void main() {
    vec3 c = texture(uTex, vUv).rgb * 4.0;
    c += texture(uTex, vUv + vec2(uTexel.x, 0)).rgb * 2.0 + texture(uTex, vUv - vec2(uTexel.x, 0)).rgb * 2.0;
    c += texture(uTex, vUv + vec2(0, uTexel.y)).rgb * 2.0 + texture(uTex, vUv - vec2(0, uTexel.y)).rgb * 2.0;
    c += texture(uTex, vUv + uTexel).rgb + texture(uTex, vUv - uTexel).rgb;
    c += texture(uTex, vUv + vec2(uTexel.x, -uTexel.y)).rgb + texture(uTex, vUv + vec2(-uTexel.x, uTexel.y)).rgb;
    frag = vec4(c / 16.0, 1.0);
}
)";

inline const char* POST_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene, uBloom;
uniform vec2 uRes;
uniform float uTime, uFade, uDim, uBridge, uBloomAmt, uSlow, uOver;
uniform vec4 uView, uWell, uColL, uColR; // (as in the world)
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    // the living lights' bloom, not over the board nor the columns: blocks and letters stay crisp
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float on = smoothstep(0.0, 0.5, sdBox(p - (uWell.xy + uWell.zw) * 0.5, (uWell.zw - uWell.xy) * 0.5));
    on *= 0.25 + 0.75 * smoothstep(-1.0, 1.0, min(sdBox(p - (uColL.xy + uColL.zw) * 0.5, (uColL.zw - uColL.xy) * 0.5), sdBox(p - (uColR.xy + uColR.zw) * 0.5, (uColR.zw - uColR.xy) * 0.5)));
    c += texture(uBloom, vUv).rgb * uBloomAmt * on;
    vec3 raw = c;
    // tone: a soft shoulder per channel, hot cores roll toward white
    vec3 over = max(c - 1.0, 0.0);
    c += (over.r + over.g + over.b) * 0.12;
    const float K = 0.55;
    c = mix(c, K + (1.0 - K) * (1.0 - exp(-(c - K) / (1.0 - K))), step(K, c));
    // the deep closes in at the edges (darker still in slow motion and once the game is over)
    vec2 q = vUv - 0.5;
    q.x *= uRes.x / uRes.y * 0.75;
    float vig = 1.0 - (0.55 + 0.3 * uSlow + 0.2 * uOver) * smoothstep(0.15, 0.85, length(q));
    c *= mix(vig, 1.0, uBridge);
    c = mix(c, raw, uBridge);
    c *= 1.0 - uDim * 0.55;
    c *= uFade;
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    // dither only (the dark gradients would band); no grain: the water stays clean
    float g = hash12(gl_FragCoord.xy + fract(uTime * 7.13) * 431.0) - 0.5;
    c += g * (1.5 / 255.0);
    frag = vec4(c, 1.0);
}
)";

} // namespace abyss_shaders
