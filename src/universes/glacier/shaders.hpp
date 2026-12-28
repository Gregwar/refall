#pragma once
// GLACIER's shaders (see glacier.cpp): the cave worked out once (BAKE_FS), the light the waves gather (CAUSTIC_FS), the
// picture of each frame (WORLD_FS), its tone (TONE_FS), the well and its panes, the blocks of ice, a few drops.

namespace glacier_shaders {

inline const char* COMMON = R"(
float sat(float x) { return clamp(x, 0.0, 1.0); }
float sq(float x) { return x * x; }
float hash(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec3 hash3(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.xxy + p.yxx) * p.zyx); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float lum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
float rbox(vec2 p, vec2 h, float r) { vec2 q = abs(p) - h + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }
)";

// ------------------------------------------------------------------------------------------------ the cave, once
// A few great hollows melted into one another, their walls polished into broad shallow bowls that meet along soft
// ridges; one opening. For each pixel: where the ice is, its slope, how much light has come to it through the ice
// (0..1: each color dies at its own pace along that way), how much falls on it from the opening.
inline const char* BAKE_FS = R"(#version 330 core
in vec2 vUv;
layout(location = 0) out vec4 gPlace; // where (x, y, z), the light through the ice
layout(location = 1) out vec4 gLight; // the slope (x, y, z), the light from the opening (down to -1: the sky)
layout(location = 2) out vec4 gMatter; // the scallops' relief (0.5: flat), the white in the ice, the ridges' edge, the layers (0.5: none)
uniform vec2 uViewC, uViewH;
uniform vec3 uEye;
uniform float uPx;
uniform int uSamples;
uniform vec4 uOpenAt; // the opening, its radius
//COMMON
// the bowls: 1 at the middle of one, 0 on the ridges
float bowls(vec3 p) {
    vec3 i = floor(p), f = p - i;
    float d = 8.0;
    for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) for (int z = -1; z <= 1; z++) {
        vec3 g = vec3(x, y, z), o = g + 0.12 + 0.76 * hash3(i + g) - f;
        d = min(d, dot(o, o));
    }
    return 1.0 - d;
}
float ball(vec3 p, vec3 c, vec3 r) { vec3 q = (p - c) / r; return (1.0 - length(q)) * min(r.x, min(r.y, r.z)); }
float tube(vec3 p, vec3 a, vec3 b, float ra, float rb) {
    vec3 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.4);
    return mix(ra, rb, h) - length(pa - ba * h);
}
float smax(float a, float b, float k) { float h = max(k - abs(a - b), 0.0) / k; return max(a, b) + h * h * k * 0.25; }
float gBowl = 1.0;
// how far the ice is, from inside the cave
float cave(vec3 p) {
    // a low wide hall, open to the day far off on the right
    float d = ball(p, vec3(-6.0, -2.0, 6.0), vec3(34.0, 21.0, 34.0));
    d = smax(d, ball(p, vec3(4.0, -4.0, -30.0), vec3(40.0, 22.0, 30.0)), 1.5);
    d = smax(d, tube(p, vec3(uOpenAt.x * 0.6, uOpenAt.y - 9.0, -40.0), uOpenAt.xyz, 15.0, uOpenAt.w), 2.0);
    if (d > 6.0) return d * 0.8;
    gBowl = bowls(p * vec3(0.050, 0.080, 0.046) + 0.35);
    d += 2.9 * gBowl - 1.3;
    // on the left a pillar the melt has left standing, flared at its head and its foot
    vec2 q = p.xz - vec2(-31.0 - 0.10 * p.y, -25.0);
    float w = 3.6 + 0.030 * sq(p.y + 3.0);
    d = -smax(-d, w - length(q * vec2(1.0, 0.8)), 5.0);
    return d * 0.62;
}
// The scallops: shallow bowls the wind and the melt have cut side by side, drawn out along the vault; x: how far from a
// bowl's middle, y: to its ridge, zw..: the slope of the bowl there.
vec3 scallop(vec3 p, out float edge) {
    vec3 k = vec3(0.150, 0.330, 0.150), q = p * k * (1.0 - 0.45 * smoothstep(-30.0, -72.0, p.z)) + 0.35 * vec3(vnoise(p.yz * 0.13), vnoise(p.xz * 0.11), vnoise(p.xy * 0.12)), i = floor(q), f = q - i;
    float d1 = 8.0, d2 = 8.0; vec3 to = vec3(0.0);
    for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) for (int z = -1; z <= 1; z++) {
        vec3 g = vec3(x, y, z), o = g + 0.10 + 0.80 * hash3(i + g + 17.0) - f;
        float d = dot(o, o);
        if (d < d1) { d2 = d1; d1 = d; to = o; } else if (d < d2) d2 = d;
    }
    edge = sqrt(d2) - sqrt(d1);
    return -to * k;
}
float fbm(vec2 p) { return 0.55 * vnoise(p) + 0.29 * vnoise(p * 2.1 + 3.7) + 0.16 * vnoise(p * 4.3 + 9.1); }
// The old breaks in the ice, great sheets of white: seen where they reach the surface (a healed line) and in its depth.
float breaks(vec3 p, vec3 rr, float px) {
    float w = 0.0;
    for (int i = 0; i < 7; i++) {
        vec3 h = hash3(vec3(float(i) * 3.1 + 2.0, 7.0, 1.0)) - 0.5;
        vec3 n = normalize(vec3(h.x * 1.6, h.y * 1.1, h.z * 0.6) + 1e-3);
        float at = (float(i) - 3.0) * 13.0 + h.x * 9.0;
        float s = dot(p, n) - at + 2.6 * (vnoise(p.yz * 0.09 + float(i) * 5.0) - 0.5) + 0.5 * (vnoise(p.xy * 0.45 + float(i)) - 0.5);
        vec2 on = vec2(dot(p, vec3(n.y, -n.x, 0.3)), dot(p, vec3(0.2, n.z, -n.y)));
        float there = smoothstep(0.44, 0.56, vnoise(on * 0.050 + float(i) * 9.0));
        w = max(w, there * smoothstep(px * 2.2 + 0.035, px * 0.5, abs(s)) * 0.85);
        float t = -s / dot(rr, n);
        if (t > 0.0 && t < 7.0) {
            vec2 u = on + t * 0.4;
            float veil = smoothstep(0.34, 0.70, fbm(u * vec2(0.13, 0.40))) * (0.30 + 0.70 * smoothstep(0.25, 0.75, vnoise(u * vec2(0.35, 2.6))));
            w = max(w, there * veil * exp(-t * 0.30) * 0.95 * smoothstep(0.0, 0.5, t));
        }
    }
    return w;
}
// Bubbles held in the ice in strings, at two depths.
float bubbles(vec3 p, vec3 rr, float px) {
    float w = 0.0;
    for (int i = 0; i < 2; i++) {
        vec3 q = p + rr * (0.7 + 1.5 * float(i));
        vec2 u = vec2(q.x + 0.6 * q.z, q.y) * vec2(2.4, 2.4), c = floor(u), f = u - c - 0.5;
        float h = hash(c + 31.0 * float(i)), r = 0.07 + 0.16 * h * h;
        float some = step(0.72, h) * smoothstep(-6.0, -16.0, p.z) * smoothstep(0.60, 0.78, vnoise(q.xy * 0.22 + 40.0 + float(i) * 7.0));
        float d = length((f - (hash3(vec3(c, float(i))).xy - 0.5) * 0.5) * vec2(1.0, 1.0));
        w += some * smoothstep(r + px * 2.0, r - px, d) * (0.35 + 0.65 * smoothstep(r * 0.2, r, d)) * (0.9 - 0.4 * float(i));
    }
    return w;
}
bool outside(vec3 p) { return length(p - uEye) > 150.0 || p.z < uOpenAt.z; }
void main() {
    vec4 A = vec4(0.0), B = vec4(0.0), C = vec4(0.0);
    float sky = 0.0;
    for (int s = 0; s < 4; s++) {
        if (s >= uSamples) break;
        vec2 o = s == 0 ? vec2(0.125, 0.375) : s == 1 ? vec2(0.375, -0.125) : s == 2 ? vec2(-0.125, -0.375) : vec2(-0.375, 0.125);
        vec2 at = uViewC + (vUv * 2.0 - 1.0) * uViewH + o * uPx;
        vec3 rd = normalize(vec3(at, 0.0) - uEye), p = uEye + rd * 14.0;
        float t = 14.0;
        bool out_ = false;
        for (int i = 0; i < 220; i++) {
            p = uEye + rd * t;
            if (outside(p)) { out_ = true; break; }
            float d = cave(p);
            if (d < 0.004 + 0.0002 * t) break;
            t += d;
        }
        if (out_) { sky += 1.0; continue; }
        vec2 e = vec2(1.0, -1.0) * 0.04;
        vec3 n = normalize(e.xyy * cave(p + e.xyy) + e.yyx * cave(p + e.yyx) + e.yxy * cave(p + e.yxy) + e.xxx * cave(p + e.xxx));
        // through the ice: a few places behind the surface, how far each is from the day
        vec3 rr = normalize(refract(rd, n, 1.0 / 1.31));
        float a = 0.0, wsum = 0.0;
        for (int i = 0; i < 5; i++) {
            float u = 0.4 + 2.2 * float(i);
            vec3 q = p + rr * u;
            float w = exp(-0.13 * u);
            float way = max(length((q - uOpenAt.xyz) * vec3(1.0, 1.0, 0.8)) - uOpenAt.w, 0.0);
            // (the glacier over the vault, thinner here than there)
            float roof = max(34.0 - q.y - 13.0 * exp(-dot((q.xy - vec2(-34.0, 12.0)) * 0.05, (q.xy - vec2(-34.0, 12.0)) * 0.05)) - 16.0 * vnoise(q.xz * 0.035 + 7.3) - 9.0 * vnoise(q.xz * 0.09), 0.0);
            // (a thin place far behind the pillar: a second, fainter glow)
            vec3 g = (q - vec3(-52.0, 9.0, -58.0)) * vec3(1.0, 1.25, 0.8);
            a += w * (0.95 * exp(-0.040 * way) + 0.26 * exp(-0.085 * roof) + 0.62 * exp(-0.065 * max(length(g) - 9.0, 0.0)));
            wsum += w;
        }
        a /= wsum;
        // the light falling on it from the opening, straight, soft at the edges of its shadow
        vec3 L = uOpenAt.xyz - p;
        float dist = length(L); L /= dist;
        float vis = 1.0, h = 0.6;
        for (int i = 0; i < 40; i++) {
            vec3 q = p + n * 0.3 + L * h;
            if (h > dist || outside(q)) break;
            float d = cave(q);
            vis = min(vis, 0.5 + 3.0 * d / h);
            if (vis <= 0.0) break;
            h += clamp(d, 0.3, 6.0);
        }
        float open_ = max(vis, 0.0) * (0.35 + 0.65 * max(dot(n, L), 0.0)) / (1.0 + sq(dist / 38.0));
        // the folds keep a little shade
        float ao = clamp(cave(p + n * 3.0) / 1.9, 0.0, 1.0);
        cave(p);
        float ridge = 1.0 - sat(gBowl);
        // (the ridges between the bowls are thin: the light comes through them)
        a *= (0.45 + 0.55 * ao) * (0.66 + 2.7 * ridge * ridge);
        // ---- Its matter: large forms first, the fine ones where there is light to see them.
        float far = length(p - uEye), px = uPx * far / uEye.z;
        float calm = smoothstep(0.30, 0.62, vnoise(p.xy * 0.045 + p.z * 0.03 + 5.0)); // (some of the walls left smooth)
        float edge;
        vec3 sl = scallop(p, edge);
        sl -= n * dot(sl, n);
        float amp = 0.35 + 0.65 * calm;
        vec3 n2 = normalize(n + sl * 2.7 * amp);
        float rel = dot(n2 - n, normalize(L + vec3(0.0, 0.5, 0.35)));
        // (a ridge catches the light on the side it turns to the day, here and there, never as a net)
        float ridge2 = smoothstep(0.055 + px * 0.2, 0.0, edge) * amp * smoothstep(0.0, 0.35, rel) * smoothstep(0.35, 0.65, vnoise(p.xy * 0.16 + p.z * 0.1));
        // the glacier's layers, tilted, some paler, a few dark: they run on across it all
        vec3 q = p + rr * 0.8;
        float y = dot(q, normalize(vec3(0.16, 1.0, -0.10))) * 0.42 + 1.1 * vnoise(q.xz * 0.05) + 0.25 * vnoise(q.xz * 0.21), yi = floor(y), yf = y - yi;
        float lay = (hash(vec2(yi, 4.0)) - 0.5) * smoothstep(0.0, 0.10, yf) * smoothstep(1.0, 0.75, yf);
        lay -= step(0.80, hash(vec2(yi, 9.0))) * smoothstep(0.10 + px, 0.03, abs(yf - 0.5)) * 0.7;
        float seen = smoothstep(0.05, 0.30, a), face = smoothstep(0.40, 0.75, -dot(rd, n2));
        float white = breaks(p, rr, px) * (0.35 + 0.65 * seen) + bubbles(p, rr, px * 1.5) * seen * face * 0.6;
        n = n2;
        A += vec4(p, a);
        B += vec4(n, open_ * (0.6 + 0.4 * ao));
        C += vec4(sat(0.5 + rel * 0.5), sat(white), sat(ridge2), sat(0.5 + lay * 0.55));
    }
    float all = float(uSamples);
    if (sky > all - 0.5) { gPlace = vec4(uEye + normalize(vec3(uViewC + (vUv * 2.0 - 1.0) * uViewH, 0.0) - uEye) * 150.0, 1.0); gLight = vec4(0.0, 0.0, 1.0, -1.0); gMatter = vec4(0.5, 0.0, 0.0, 0.5); return; }
    float n = all - sky;
    gPlace = A / n;
    gLight = B / n;
    gMatter = C / n;
    gLight.w = mix(gLight.w, -1.0, sky / all); // (part of the pixel is sky)
}
)";

// ------------------------------------------------------------------------------------------------ the waves' light
// What the waves gather of the sun a few fathoms down: bright threads where the surface bends it together, a tile.
inline const char* CAUSTIC_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform float uTime;
void main() {
    // the curvature of a dozen waves; the light spread by it: 1 / the area a patch of it lands on
    vec2 K[12] = vec2[12](vec2(1, 0), vec2(1, 2), vec2(-2, 1), vec2(2, 2), vec2(-1, 3), vec2(3, -1), vec2(3, 2), vec2(-2, -3), vec2(4, 1), vec2(-3, 4), vec2(5, -2), vec2(1, 5));
    float xx = 0.0, yy = 0.0, xy = 0.0;
    vec2 g = vec2(0.0);
    for (int i = 0; i < 12; i++) {
        float k = length(K[i]), ph = 6.2831853 * dot(K[i], vUv + g * 0.012) + uTime * 0.85 * sqrt(k) * (i % 2 == 0 ? 1.0 : -1.0) + float(i) * 2.4;
        float a = 0.30 / pow(k, 0.9), s = sin(ph) * a;
        vec2 u = K[i] / k;
        xx += s * u.x * u.x * k; yy += s * u.y * u.y * k; xy += s * u.x * u.y * k;
        g += cos(ph) * a * u;
    }
    float det = (1.0 - xx) * (1.0 - yy) - xy * xy;
    float c = 0.30 / (0.12 + abs(det));
    frag = vec4(min(c, 2.4), g * 0.5 + 0.5, 1.0);
}
)";

// ------------------------------------------------------------------------------------------------ the picture
inline const char* WORLD_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uPlace, uLightT, uMatterT, uCaustic;
uniform vec2 uViewC, uViewH;
uniform vec3 uEye;
uniform vec4 uOpenAt;
uniform float uTime, uPx, uLevel, uWave, uTilt;
uniform vec4 uLook;    // the ice's light, the wave of light running in it (how far, how much), how wet
uniform vec4 uUnder;   // under water: how much the sun's shafts have opened, their sway, the rings' light, the calm
uniform vec3 uGlow, uDie, uSky, uSkyHi, uSun, uWater, uSea, uSea2, uGlow2; // (the flood's water, its two hues; the aurora's second light)
uniform float uHue;    // where the two hues are, drifting
vec3 gSea = vec3(0.0); // the water's hue here
uniform vec3 uSunDir;  // from the eye to the lamp beyond the opening
uniform vec3 uLamp;
uniform vec4 uMouth;   // where the opening gives on the cave, its radius
uniform float uBeam, uSoft; // the chorus's beams; how clear the ice is (its relief fainter)
uniform float uWhite; // how much of the sun's own color is left in the water
uniform float uVar, uSlow, uReveal, uLowQ;
uniform vec4 uRip[6];  // rings on the water: where (x, z), age, strength
uniform vec4 uBub[10]; // bubbles by the glass: where, size
uniform vec4 uColL, uColR;
//COMMON
vec2 uvOf(vec2 s) { return (s - uViewC) / uViewH * 0.5 + 0.5; }
// the day in the opening
vec3 day(vec3 d, vec2 s) {
    vec2 o = uEye.xy + (uOpenAt.xy - uEye.xy) * uEye.z / (uEye.z - uOpenAt.z);
    vec2 q = (s - o) * 0.12;
    vec3 c = mix(uSky, uSkyHi, sat(0.5 + q.y * 0.6));
    if (uVar == 2.0) { // the aurora, a few curtains
        float x = q.x + 0.35 * sin(q.y * 1.7 + uTime * 0.21);
        float cur = exp(-sq((x + 0.25 * sin(uTime * 0.13)) / 0.30)) + 0.7 * exp(-sq((x - 0.8) / 0.22)) + 0.7 * exp(-sq((x + 0.9) / 0.25));
        c += (uGlow * 1.8 * cur * smoothstep(-1.2, 0.3, q.y) + uGlow2 * cur * smoothstep(0.1, 1.2, q.y)) * 0.9;
    }
    if (uVar == 1.0) c += uSun * (1.6 * smoothstep(0.30, 0.285, length(q - vec2(-0.16, 0.14)) * 2.0)) + uGlow * 0.9 * exp(-length(q - vec2(-0.16, 0.14)) * 2.6); // the moon
    return c * 1.7;
}
// the color of light that crossed that much ice
vec3 inIce(float a) { return uGlow * pow(vec3(max(a, 1e-3)), uDie); }
float ring(vec2 p, out vec2 slope) {
    float h = 0.0; slope = vec2(0.0);
    for (int i = 0; i < 6; i++) {
        vec4 r = uRip[i];
        if (r.w <= 0.0) continue;
        vec2 d = p - r.xy; float l = length(d), f = l - 5.0 * r.z;
        float e = exp(-sq(f / (0.7 + 0.5 * r.z))) * exp(-r.z * 0.9) * r.w;
        slope += d / max(l, 0.1) * e * sin(f * 3.2);
        h += e;
    }
    return h;
}
vec2 waves(vec2 p) {
    return vec2(0.50 * cos(p.x * 0.55 + p.y * 0.18 + uTime * 0.9) + 0.35 * cos(p.x * 1.05 - p.y * 0.7 - uTime * 1.3) + 0.22 * cos(p.x * 2.3 + p.y * 1.5 + uTime * 2.1),
                0.55 * cos(p.y * 0.42 - p.x * 0.12 - uTime * 0.8) + 0.4 * cos(p.y * 1.2 + p.x * 0.5 + uTime * 1.5) + 0.22 * cos(p.y * 2.7 - p.x * 0.8 - uTime * 2.4));
}
vec2 gAt = vec2(0.0, -99.0); // the place on the screen (none in a reflection)
float isSky(vec4 N) { return sat(-N.w * 1.02); }
// the ice, in the air
vec3 iceAir(vec4 P, vec4 N, vec4 M, vec3 rd) {
    N.w = max(N.w, 0.0);
    vec3 n = normalize(N.xyz + 1e-5);
    float far = length(P.xyz - uOpenAt.xyz);
    // a slow wave of light running through it from the opening
    float run = exp(-sq((far - uLook.y) / 13.0)) * uLook.z;
    float a = P.w * uReveal;
    // each scallop deeper on one side, thinner on the other; its ridge the thinnest; the layers
    float rel = (M.x * 2.0 - 1.0) * (1.0 - 0.55 * uSoft);
    a = mix(a, sqrt(max(a, 0.0)) * 0.62, 0.35 * uSoft); // (clearer ice: the light goes farther in it)
    a *= (1.0 + 2.1 * rel) * (1.0 + 0.55 * M.z) * (0.45 + 1.1 * M.w);
    vec3 c = inIce(a) * uLook.x * (1.0 + 0.9 * run);
    // the white in it: old breaks, bubbles, lit by what light there is
    vec3 milk = mix(uGlow * pow(vec3(0.80), uDie), uSkyHi, 0.25);
    c = mix(c, milk * uLook.x * uReveal * (0.10 + 1.25 * pow(max(P.w, 0.0), 0.75) + 0.9 * N.w), M.y * 0.75);
    vec3 L = normalize(uOpenAt.xyz - P.xyz), h = reflect(rd, n);
    vec3 cold = uGlow * pow(vec3(0.62), uDie); // (what falls on the ice comes back in its blue)
    c += mix(cold, uSky, 0.25 * smoothstep(0.35, 0.8, N.w)) * N.w * 0.75 * uLook.x * uReveal;
    // polished: the opening shines along the ridges and in the bowls
    float F = 0.04 + 0.6 * pow(1.0 - max(-dot(rd, n), 0.0), 4.0);
    float sp = max(dot(h, L), 0.0);
    c += mix(cold, uSkyHi, smoothstep(0.3, 0.7, N.w)) * (pow(sp, 60.0) * 0.75 + pow(sp, 14.0) * 0.26 + pow(sp, 4.0) * 0.07 + 0.30 * M.z * pow(sp, 3.0)) * (0.075 + 1.3 * N.w) * uReveal * (1.0 + 1.6 * uLook.w);
    c += inIce(a * 0.8 + 0.05) * F * 0.8;
    // wet by the lake: darker, and mirrored light running down
    float wetBy = exp(-max(P.y - uLevel, 0.0) * 0.55);
    c *= 1.0 - 0.25 * wetBy;
    c += mix(cold, uSkyHi, 0.3) * wetBy * pow(sat(0.5 + 0.5 * h.x), 6.0) * (0.10 + 0.5 * N.w) * uReveal;
    // wet: water still running down it, catching the light
    if (uLook.w > 0.01 && gAt.y > -20.0) {
        // a few threads of it, each its own pace, a bright bead leading each
        float x = gAt.x * 0.62 + 0.10 * sin(gAt.y * 0.9 + gAt.x * 0.4) + n.x * 0.12, i = floor(x), h = hash(vec2(i, 3.0));
        float fall = fract(h * 7.0 - uTime * (0.10 + 0.14 * h)), y = (gAt.y + 12.0) / 26.0 - fall;
        float thread = smoothstep(0.055, 0.015, abs(fract(x) - 0.5)) * smoothstep(0.0, 0.01, y) * exp(-y * 11.0) * step(0.45, h);
        float bead = exp(-sq((fract(x) - 0.5) / 0.05) - sq(y / 0.010)) * step(0.45, h);
        c += mix(cold, uSkyHi, 0.55) * (thread * 0.30 + bead * 0.8) * uLook.w * (0.35 + 0.8 * sat(a * 2.0 + N.w)) * smoothstep(-10.0, -4.0, gAt.y);
    }
    return c;
}
// the water full of light, toward the sun above all
vec3 fogSea(vec3 rd) { float s = max(dot(rd, uSunDir), 0.0); return gSea * (0.20 + 0.24 * uUnder.w * (0.30 + 0.70 * s) + (0.05 + 1.5 * s * s * s * s) * uUnder.x) + uSun * gSea * 1.2 * pow(s, 14.0) * uUnder.x; }
// ---- The light that comes in by the opening: one lamp beyond it, its beams fanning out into the cave, cut by the
// opening's edge and by the pillar; what the waves outside gather of it is their pattern.
vec3 mouthAxis() { return normalize(uMouth.xyz - uLamp); }
void mouthPlane(vec3 m, out vec3 e1, out vec3 e2) { e1 = normalize(cross(m, vec3(0.0, 1.0, 0.0))); e2 = cross(e1, m); }
float throughMouth(vec2 u) { return 1.0 - smoothstep(uMouth.w * 0.72, uMouth.w * 1.08, length(u)); }
// what the pillar leaves of it at p
float pastPillar(vec3 p) {
    vec2 a = vec2(-31.0 - 0.10 * p.y, -25.0), d = uLamp.xz - p.xz;
    float h = clamp(dot(a - p.xz, d) / dot(d, d), 0.0, 1.0);
    return p.x > a.x ? 1.0 : smoothstep(2.5, 7.0, length(p.xz + d * h - a) - 0.030 * sq(p.y + 3.0));
}
vec3 pattern(vec2 u, vec2 across, float lod) { // (its colors parted a little across a beam)
    vec2 at = (u + vec2(uUnder.y * 0.55, 0.0)) / 30.0, e = across * 0.0045;
    return vec3(textureLod(uCaustic, at + e, lod).r, textureLod(uCaustic, at, lod).r, textureLod(uCaustic, at - e, lod).r);
}
// The beams along a sight, from t0 to t1. The sight and the lamp share a plane, which cuts the opening along a line from
// one point, whatever the sight: taking the light at the same places of that line for every sight in the plane draws
// true beams.
vec3 beams(vec3 rd, float t0, float t1, float die, float lod, out float fan) {
    vec3 m = mouthAxis(), e1, e2; mouthPlane(m, e1, e2);
    float l0 = dot(uMouth.xyz - uLamp, m);
    vec3 E = uEye - uLamp;
    float k = dot(E, m), j = dot(rd, m);
    vec3 g3 = l0 * (rd * k - E * j) / k, u3 = l0 * E / k;
    vec2 g = vec2(dot(g3, e1), dot(g3, e2)), from = vec2(dot(u3, e1), dot(u3, e2));
    float gl = max(length(g), 1e-5);
    vec2 dir = g / gl;
    fan = atan(dir.x, -dir.y);
    int steps = uLowQ > 0.5 ? 9 : 16;
    float reach = uMouth.w + length(from);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 16; i++) {
        if (i >= steps) break;
        float rho = reach * (float(i) + 0.5) / float(steps), s = rho / gl, b = 1.0 - s * j;
        if (b <= 0.02) break;
        float t = s * k / b;
        float w = smoothstep(t0 * 0.85, t0 * 1.2 + 0.5, t) * (1.0 - smoothstep(t1 * 0.80, t1 * 1.02, t));
        if (w <= 0.0) continue;
        vec2 u = from + dir * rho;
        vec3 p = uEye + rd * t;
        float d = length(p - uLamp);
        w *= k / (b * b * gl) * throughMouth(u) * exp(-d * die) / (1.0 + sq(d / 95.0)) * smoothstep(30.0, 95.0, d);
        if (w <= 1e-4) continue;
        // (drawn out along the line: each beam keeps its strength on its way)
        vec3 c = pattern(from + dir * (24.0 + rho * 0.22), vec2(-dir.y, dir.x), lod);
        sum += smoothstep(0.22, 0.95, c) * c * w * pastPillar(p);
    }
    return sum * reach / float(steps) * 0.36;
}
vec3 iceWater(vec4 P, vec4 N, vec4 M) {
    vec3 n = normalize(N.xyz + 1e-5);
    float deep = max(uLevel - P.y, 0.0);
    float am = P.w * 0.92 * (1.0 + 2.2 * (M.x * 2.0 - 1.0)) * (1.0 + 0.4 * M.z) * (0.55 + 0.9 * M.w);
    vec3 c = inIce(mix(am, 0.85, M.y * 0.35 * sat(P.w * 3.0)) * uReveal) * uLook.x * mix(vec3(1.0), uWater * 2.2, 0.55);
    float k = uUnder.x;
    // in the flood the ice takes the water's own hues
    vec3 hue = gSea / max(gSea.x, max(gSea.y, gSea.z));
    c = mix(c, hue * pow(vec3(max(am, 1e-3)), vec3(1.25, 1.0, 1.0) * 1.1) * 1.35 * uLook.x * uReveal, uUnder.w);
    if (k > 0.001) {
        // where the light lands: threads of it gliding over the ice
        vec3 v = P.xyz - uLamp, m = mouthAxis(), e1, e2; mouthPlane(m, e1, e2);
        float a = max(dot(v, m), 1.0), d = length(v);
        vec2 q = vec2(dot(v, e1), dot(v, e2));
        float seen = throughMouth(q * dot(uMouth.xyz - uLamp, m) / a) * sat(max(N.w, 0.0) * (1.0 + sq(length(P.xyz - uOpenAt.xyz) / 38.0)) * 2.5) * pastPillar(P.xyz + n);
        vec3 g = pattern(q * 0.9, vec2(0.7), 0.4);
        float f = sat(-dot(n, v) / d * 1.1 + 0.15);
        c += uSun * mix(gSea * 1.6, vec3(0.6), 0.35) * g * g * 2.6 * f * seen * exp(-d * 0.012) / (1.0 + sq(d / 60.0)) * k;
        c += gSea * 0.30 * k * exp(-deep * 0.05);
    }
    return c;
}
void main() {
    vec2 s = uViewC + (vUv * 2.0 - 1.0) * uViewH;
    gSea = mix(uSea, uSea2, smoothstep(-0.65, 0.65, sin(s.x * 0.095 + s.y * 0.10 + 0.8 * sin(s.y * 0.13 + uHue * 0.6) + uHue)));
    // the water's edge on the glass of the picture: its swell, the rise's own slope
    float wl = uLevel + uWave * (0.13 * sin(s.x * 0.33 + uTime * 1.0) + 0.05 * sin(s.x * 0.9 - uTime * 1.5) + 0.012 * sin(s.x * 2.6 + uTime * 2.4)) +
               uTilt * (sin(s.x * 0.16 + 0.8) + 0.45 * sin(s.x * 0.43 + uTime * 5.0) + 0.16 * sin(s.x * 1.3 - uTime * 9.0));
    float e = s.y - wl;
    bool under = e < 0.0;
    // the meniscus: the water climbs the glass a little, bending what is behind it
    float men = under ? exp(e / (0.35 + 0.8 * uTilt)) : exp(-e / 0.10);
    vec2 bend = vec2(0.0, (under ? 1.1 + 2.2 * uTilt : -0.35) * men * men);
    vec3 bubC = vec3(0.0); float bubA = 0.0;
    for (int i = 0; i < 10; i++) {
        vec4 b = uBub[i];
        if (b.z <= 0.0) continue;
        vec2 d = (s - b.xy) / b.z; float l = length(d);
        if (l < 1.0) {
            bend -= d * b.z * 1.5 * smoothstep(0.4, 1.0, l);
            float rim = smoothstep(0.62, 0.95, l) * smoothstep(1.0, 0.93, l);
            bubC += mix(gSea, uSkyHi, 0.6) * (rim * (0.35 + 0.5 * sat(d.y)) + 0.9 * exp(-dot(d - vec2(-0.35, 0.42), d - vec2(-0.35, 0.42)) * 40.0)) * b.w;
        }
    }
    vec2 sb = s + bend;
    if (under) sb += 0.05 * vec2(sin(s.y * 1.3 + uTime * 1.6), cos(s.x * 1.1 - uTime * 1.3)) * uUnder.w; // the water's slow lens
    vec2 uv = uvOf(sb);
    vec4 P = texture(uPlace, uv), N = texture(uLightT, uv), Mt = texture(uMatterT, uv);
    vec3 rd = normalize(vec3(sb, 0.0) - uEye);
    float tz = uEye.z / -rd.z;               // (to the glass)
    float t = length(P.xyz - uEye);
    vec3 c;
    if (!under) {
)"
R"(        float tw = rd.y < -1e-4 ? (uLevel - uEye.y) / rd.y : 1e9;
        float sk = isSky(N);
        if (sk >= 1.0 && tw > 140.0) c = day(rd, sb) * uReveal;
        else if (tw < t) {
            // the lake: the cave mirrored in it, its own floor dim through it
            vec3 q = uEye + rd * tw;
            vec2 sl; float rg = ring(q.xz, sl);
            float calmFar = 1.0 / (1.0 + max(-q.z, 0.0) * 0.03);
            vec2 w = (waves(q.xz) * 0.035 * uWave + sl * 0.14) * calmFar;
            float sx = s.x + w.x * 14.0, sy = s.y - abs(w.y) * 10.0 - w.y * 8.0;
            float y = 2.0 * uEye.y - sy;
            vec4 Q = vec4(0.0);
            for (int i = 0; i < 5; i++) {
                Q = textureLod(uPlace, clamp(uvOf(vec2(sx, y)), 0.0, 1.0), 0.0);
                float yp = uEye.y + (2.0 * uLevel - Q.y - uEye.y) * uEye.z / (uEye.z - Q.z);
                y += (yp - sy) * 0.9;
            }
            vec2 uq = clamp(uvOf(vec2(sx, y)), 0.0, 1.0);
            Q = texture(uPlace, uq);
            vec4 M = texture(uLightT, uq);
            vec3 r = normalize(vec3(rd.x, -rd.y, rd.z));
            vec3 refl = vec3(0.80, 0.93, 1.0) * (isSky(M) >= 1.0 ? day(r, vec2(sx, y)) * uReveal : mix(iceAir(Q, M, texture(uMatterT, uq), r), day(r, vec2(sx, y)) * uReveal, isSky(M)));
            float F = 0.12 + 0.88 * pow(1.0 - abs(rd.y), 4.0);
            vec3 body = iceWater(P, N, Mt) * exp(-(t - tw) * vec3(0.10, 0.05, 0.035)) + uWater * 0.05 * uLook.x;
            c = mix(body, refl, F * 0.85) + uSkyHi * rg * 0.05;
        } else { gAt = s; c = iceAir(P, N, Mt, rd); if (sk > 0.0) c = mix(c, day(rd, sb) * uReveal, sk); }
        // the day's breath in the air near the opening
        vec2 o = uEye.xy + (uOpenAt.xy - uEye.xy) * uEye.z / (uEye.z - uOpenAt.z);
        c += mix(uSky, uGlow, 0.4) * exp(-length((s - o) * vec2(1.0, 0.85)) * 0.16) * 0.22 * uReveal * uLook.x;
        // in a chorus its light reaches into the cave, a few broad beams
        if (uBeam > 0.004) {
            float fan;
            float b = lum(beams(rd, 6.0, min(min(t, tw), 140.0), 0.004, 2.8, fan));
            c += mix(inIce(0.80), uSkyHi, 0.10) * b / (1.0 + 0.6 * b) * uBeam * 0.20 * uReveal;
        }
    } else {
        float tu = rd.y > 1e-4 ? (uLevel - uEye.y) / rd.y : 1e9;
        bool top = uLevel > uEye.y && tu < t;
        float tEnd = min(top ? tu : t, 140.0);
        if (top) {
            // the surface from below: a mirror of the deep, broken by the waves into windows on the day
            vec3 q = uEye + rd * tu;
            vec2 w = waves(q.xz * 0.8) * 0.20 + (texture(uCaustic, q.xz / 21.0).gb - 0.5) * 0.9;
            vec2 sl; float rg = ring(q.xz, sl); w += sl * 0.3;
            vec3 n = normalize(vec3(w.x, -1.0, w.y));
            vec3 o2 = refract(rd, n, 1.33);
            float g = textureLod(uCaustic, q.xz / 21.0, 0.0).r;
            float win = dot(o2, o2) > 0.5 ? 1.0 - pow(1.0 - max(dot(o2, -n), 0.0), 4.0) : 0.0;
            vec3 r = reflect(rd, n);
            float ph = max(dot(rd, uSunDir), 0.0); ph *= ph;
            vec3 mirror = gSea * (0.42 + 1.0 * ph * uUnder.x) + inIce(0.30) * 0.35 * uReveal * uLook.x;
            float sunny = pow(max(dot(normalize(dot(o2, o2) > 0.5 ? o2 : rd), uSunDir), 0.0), 6.0);
            c = mix(mirror, mix(gSea * 1.8, uSkyHi, 0.55) * (0.6 + 1.3 * sunny * uUnder.x) * uReveal, win * (0.6 + 0.4 * uUnder.x));
            c += uSun * mix(gSea * 2.0, vec3(1.0), 0.45) * (g * g * 0.35 + smoothstep(0.55, 1.1, g) * 0.9) * uUnder.x * (0.15 + 1.5 * ph * ph);
        } else if (N.w < -0.5) c = mix(gSea * 1.5, uSkyHi, 0.10 + 1.15 * uWhite) * (0.95 + 0.25 * uUnder.x) * uReveal;
        else c = iceWater(P, N, Mt);
        // the water between: clear and dark at rest, full of light in the flood
        float th = max(tEnd - tz, 0.0);
        float k = uUnder.x;
        vec3 ext = mix(vec3(0.060, 0.028, 0.020), vec3(0.036, 0.013, 0.008), sat(uUnder.w * 1.4));
        c = c * exp(-th * ext) + fogSea(rd) * mix(0.35, 1.0, sat(uUnder.w * 1.4)) * (1.0 - exp(-th * 0.012));
        // the shafts, in by the opening
        if (k > 0.001) {
            float fan;
            vec3 sh = beams(rd, tz, tEnd, 0.007, 1.0, fan);
            // (the aurora's come in two lights, one curtain after another)
            vec3 sc = mix(uSun, uGlow2 * 2.6, uVar == 2.0 ? smoothstep(0.42, 0.60, vnoise(vec2(fan * 5.0 + uHue * 0.35, 2.0))) : 0.0);
            sh = sh / (1.0 + 1.2 * sh);
            // (gold by the opening, paler as the water takes it)
            sc = mix(sc, vec3(lum(sc)), uVar == 2.0 ? 0.0 : 0.65 * smoothstep(20.0, -8.0, s.x));
            c += sc * mix(gSea * 2.0, vec3(0.9), uWhite) * sh * 1.3 * k;
            // the day itself, at the opening, seen through the water
            vec2 o = uEye.xy + (uOpenAt.xy - uEye.xy) * uEye.z / (uEye.z - uOpenAt.z);
            c += mix(gSea * 1.5, uSkyHi, 0.25) * exp(-length((s - o) * vec2(1.0, 0.9)) * 0.16) * 0.38 * max(k, 0.8 * uUnder.w) * uReveal;
        }
    }
    // the meniscus itself: a dark thread, a bright one
    float lineW = uPx * 1.4;
    c = mix(c, c * 0.45, (under ? exp(e / 0.09) : exp(-e / 0.03)) * 0.7);
    c += mix(gSea, uSkyHi, 0.65) * exp(-sq((e + 0.01) / (lineW * (1.0 + uTilt)))) * (0.42 + 0.35 * uTilt) * max(smoothstep(6.0, 9.0, s.x - uViewC.x + uViewH.x), sat(uTilt * 2.0)) * (0.35 + 0.65 * uLook.x);
    c += bubC * uReveal;
    // behind the HUD's columns: a little less of it
    float m = 0.0;
    for (int i = 0; i < 2; i++) {
        vec4 r = i == 0 ? vec4(uColL.x, uColL.y - 1.8, 4.0, uColL.w) : vec4(-4.0, uColR.y - 1.8, uColR.zw);
        m = max(m, 1.0 - smoothstep(-2.0, 2.5, rbox(s - (r.xy + r.zw) * 0.5, (r.zw - r.xy) * 0.5, 0.5)));
    }
    // (and the corners' lines)
    vec2 k = vec2(s.x - uViewC.x + uViewH.x, uViewC.y + uViewH.y - s.y);
    m = max(m, 0.9 * (1.0 - smoothstep(3.0, 11.0, k.x)) * max(1.0 - smoothstep(1.2, 5.0, k.y), smoothstep(5.5, 2.5, 2.0 * uViewH.y - k.y)));
    float l = lum(c);
    vec3 own = mix(uGlow * pow(vec3(0.42), uDie), gSea, uUnder.w);
    c = mix(c, own * (l / max(lum(own), 1e-3)), (0.55 + 0.4 * smoothstep(0.3, 1.0, l)) * m); // (in the ice's own blue)
    c *= mix(1.0, 0.15 * (1.0 - exp(-l * 0.75 / 0.15)) / max(l, 1e-3), m);
    // slow motion: the ice asleep
    c = mix(c, vec3(0.30, 0.55, 1.0) * lum(c) * 0.75, uSlow * 0.7);
    frag = vec4(c, 1.0);
}
)";

inline const char* TONE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec3 uBridgeC;
uniform float uBridge, uDim;
//COMMON
void main() {
    vec3 c = texture(uTex, vUv).rgb;
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.5 * dot(q, q);
    float l = max(lum(c), 1e-4), k = l < 0.5 ? l : 0.5 + (1.0 - exp(-(l - 0.5) * 2.0)) * 0.5;
    c *= k / l;
    float over = max(max(c.r, c.g), c.b); // (a color too bright for the screen pales toward white)
    if (over > 1.0) c = mix(vec3(k), c, (1.0 - k) / max(over - k, 1e-4));
    c = mix(c, uBridgeC, uBridge) * uDim;
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    c += (hash(gl_FragCoord.xy) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

// ------------------------------------------------------------------------------------------------ the well
inline const char* CASE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec2 uViewC, uViewH;
uniform float uPx, uA, uPanes;
uniform vec3 uWell, uRim, uGrid;
uniform vec4 uBoxH, uBoxN;
//COMMON
void main() {
    vec2 p = uViewC + (vUv * 2.0 - 1.0) * uViewH;
    vec4 o = vec4(0.0);
    float d = rbox(p, vec2(5.0, 10.0), 0.02);
    if (d < 0.3) {
        float in_ = 1.0 - smoothstep(-uPx, 0.0, d);
        vec2 g = abs(fract(p + 0.5) - 0.5);
        float line = 1.0 - smoothstep(uPx * 0.3, uPx * 1.2, min(g.x, g.y));
        vec3 c = mix(uWell, uGrid, line * 0.16);
        o = vec4(c, 1.0) * 0.90 * in_;
        // a hairline of clear ice round it
        float r = 1.0 - smoothstep(uPx * 0.7, uPx * 1.7, abs(d - 0.05));
        o = mix(o, vec4(uRim, 1.0), r * (0.55 + 0.35 * smoothstep(-10.0, 10.0, p.y)));
    }
    for (int i = 0; i < 2; i++) {
        vec4 b = i == 0 ? uBoxH : uBoxN;
        float e = rbox(p - b.xy, b.zw, 0.12);
        float a = (1.0 - smoothstep(-uPx, uPx, e)) * 0.42 * uPanes;
        o = o * (1.0 - a) + vec4(uWell, 1.0) * a;
    }
    frag = o * uA;
}
)";

// ------------------------------------------------------------------------------------------------ the blocks
// Blocks of coloured ice, sawn clean: one shape a piece, a bright cut along the edges turned up, a dark one along
// those turned down, a broad facet of light through it, a hairline gap between two pieces.
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, its cell in the ice (x + 32 y)
layout(location = 2) in vec4 aB; // colour, alpha
layout(location = 3) in vec4 aC; // mode (0 block, 1 ghost, 2 melting), its progress, flash, frost
layout(location = 4) in vec4 aD; // its piece's neighbours (bits: left, right, below, above, then the corners)
uniform mat4 uVP;
out vec2 vL;
out float vY;
flat out vec4 vA, vB, vC, vD;
void main() {
    vL = aPos * 0.5;
    vA = aA; vB = aB; vC = aC; vD = aD;
    float big = aC.x > 2.5 ? 2.1 : 1.0; // (3: the light a lit block gives round it)
    vL *= big;
    vY = aA.y + aPos.y * aA.z * big;
    gl_Position = uVP * vec4(aA.xy + aPos * aA.z * big, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(#version 330 core
in vec2 vL;
in float vY;
flat in vec4 vA, vB, vC, vD;
out vec4 frag;
uniform float uBridge, uLit;
uniform vec3 uBridgeInk, uLitC;
//COMMON
bool bit(int m, int b) { return (m / b) % 2 == 1; }
void main() {
    int mode = int(vC.x + 0.5), m = int(vD.x + 0.5);
    vec2 p = vL;
    if (mode == 3) {
        // the light of a drop's wave coming out of a block into the dark of the well (its own height's, so that the glow
        // falls with the wave)
        vec2 o = max(abs(p) - 0.42, 0.0);
        float g = waveAt(vA.y) * exp(-dot(o, o) * 14.0) * (1.0 - smoothstep(0.8, 1.05, max(abs(p.x), abs(p.y)))) * vB.a * (1.0 - uBridge);
        frag = vec4(vB.rgb * g * 0.16, 0.0);
        return;
    }
    float aa = max(fwidth(p.x), fwidth(p.y));
    float gap = 0.028;
    // a melting one sinks into a film at its foot
    float melt = mode == 2 ? vC.y : 0.0;
    float hgt = 1.0 - smoothstep(0.0, 1.0, melt);
    if (mode == 2) { if (p.y + 0.5 > hgt) discard; p.y = (p.y + 0.5) / max(hgt, 0.02) - 0.5; }
    // how far each open side is, the corners between two joined sides too
    float l = bit(m, 1) ? 9.0 : p.x + 0.5, r = bit(m, 2) ? 9.0 : 0.5 - p.x, b = bit(m, 4) ? 9.0 : p.y + 0.5, t = bit(m, 8) ? 9.0 : 0.5 - p.y;
    float d = min(min(l, r), min(b, t));
    vec2 nb = d == l ? vec2(-1, 0) : d == r ? vec2(1, 0) : d == b ? vec2(0, -1) : vec2(0, 1);
    for (int i = 0; i < 4; i++) {
        vec2 c = vec2(i % 2 == 0 ? -1.0 : 1.0, i < 2 ? -1.0 : 1.0);
        bool sx = bit(m, c.x < 0.0 ? 1 : 2), sy = bit(m, c.y < 0.0 ? 4 : 8), sc = bit(m, i == 0 ? 16 : i == 1 ? 32 : i == 2 ? 64 : 128);
        if (sx && sy && !sc) {
            vec2 q = (0.5 - p * c); // from that corner
            float e = max(q.x, q.y);
            if (e < d) { d = e; nb = q.x > q.y ? vec2(c.x, 0.0) : vec2(0.0, c.y); }
        }
    }
    d -= gap;
    float in_ = smoothstep(-aa * 0.5, aa * 0.5, d);
    if (in_ <= 0.0) discard;
    vec3 tint = vB.rgb;
    if (mode == 1) {
        float o = 1.0 - smoothstep(0.050 - aa * 0.5, 0.050 + aa * 0.5, d);
        vec3 g = mix(tint, vec3(1.0), 0.25);
        float a = max(o * 0.85, 0.10) * in_ * vB.a;
        frag = vec4(mix(g, uBridgeInk, uBridge) * a, a);
        return;
    }
    float w = 0.105;
    float bev = 1.0 - smoothstep(w - aa * 0.6, w + aa * 0.6, d);
    // the body; a broad facet of light crossing the whole block
    vec3 c = tint * 0.93;
    float u = fract((p.x - p.y) * 1.0 + 0.62);
    float fac = smoothstep(0.24, 0.24 + aa * 1.4, u) * (1.0 - smoothstep(0.60, 0.60 + aa * 1.4, u));
    c = mix(c, mix(tint, vec3(1.0), 0.30), fac * 0.34);
    float thin = 1.0 - smoothstep(0.012, 0.012 + aa, abs(u - 0.68));
    c = mix(c, vec3(1.0), thin * 0.14);
    // the sawn edges
    float up = dot(nb, normalize(vec2(-0.35, 1.0)));
    vec3 hi = mix(tint, vec3(1.0), 0.62), lo = tint * 0.50;
    vec3 ed = up > 0.0 ? mix(tint, hi, up) : mix(tint, lo, -up);
    ed = mix(ed, mix(tint, vec3(1.0), 0.25), 0.15);
    c = mix(c, ed, bev);
    c += uLitC * uLit * (0.5 + 0.5 * up) * (0.05 + 0.10 * bev);
    c = mix(c, vec3(1.0), vC.z * 0.30);
    c = mix(c, vec3(0.80, 0.88, 0.95) * (0.55 + 0.45 * lum(c)), vC.w * 0.85);
    if (uWaves > 0.5) {
        // a drop's wave: the light goes through the ice from inside. The heart of the block fills with its own color, its
        // sawn edges carry the light, and the flaws in the ice (fine cracks, running on from one cube of a piece to the next)
        // catch it, as the circuits of a die would
        float w = waveAt(vY);
        vec3 pure = tint / max(max(tint.r, tint.g), tint.b);
        pure = clamp(mix(vec3(lum(pure)), pure, 1.35), 0.0, 1.0);
        // the flaws: where the shards of an old fracture meet, in the piece's own place (vA.w: its cell), finer and broader
        vec2 at = (vec2(mod(vA.w, 32.0), floor(vA.w / 32.0)) + p) * vec2(0.62, 0.8), base = floor(at);
        float n1 = 9.0, n2 = 9.0;
        for (int i = 0; i < 9; i++) {
            vec2 g = base + vec2(i % 3 - 1, i / 3 - 1);
            vec2 o = g + 0.08 + 0.84 * vec2(hash(g + 3.7), hash(g + 41.3)) - at;
            float q = length(o);
            if (q < n1) { n2 = n1; n1 = q; } else n2 = min(n2, q);
        }
        float edge = n2 - n1;
        float cracks = (1.0 - smoothstep(0.012, 0.045 + aa, edge)) * smoothstep(0.03, 0.15, d);
        float veil = exp(-edge * 7.0) * smoothstep(0.03, 0.2, d); // the light they spread in the ice beside them
        float heart = smoothstep(0.0, 0.42, d);
        c = mix(c, pure * (0.8 + 0.12 * heart), w * 0.6);
        c = mix(c, mix(pure, vec3(1.0), 0.12), w * (0.14 * heart + 0.24 * veil));
        c = mix(c, mix(pure, vec3(1.0), 0.45), w * max(0.6 * cracks, 0.25 * bev * max(up, 0.0)));
    }
    if (mode == 2) c = mix(c, mix(tint, vec3(1.0), 0.6), melt * 0.7);
    c = mix(c, uBridgeInk, uBridge);
    float a = in_ * vB.a * (1.0 - smoothstep(0.75, 1.0, melt));
    frag = vec4(c * a, a);
}
)";

// a drop of water falling from the vault, a speck in the light
inline const char* SPECK_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half width, half height
layout(location = 2) in vec4 aB; // colour, alpha
uniform mat4 uVP;
out vec2 vL;
flat out vec4 vB;
void main() { vL = aPos; vB = aB; gl_Position = uVP * vec4(aA.xy + aPos * aA.zw, 0.0, 1.0); }
)";
inline const char* SPECK_FS = R"(#version 330 core
in vec2 vL;
flat in vec4 vB;
out vec4 frag;
void main() {
    float a = exp(-dot(vL, vL) * 4.0) * (1.0 - smoothstep(0.75, 1.0, length(vL))) * vB.a;
    frag = vec4(vB.rgb * a, a * 0.6);
}
)";

inline const char* SHAPE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aCol;
uniform vec2 uRes;
out vec4 vCol;
void main() { vCol = aCol; gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0); }
)";
inline const char* SHAPE_FS = R"(#version 330 core
in vec4 vCol;
out vec4 frag;
void main() { frag = vec4(vCol.rgb * vCol.a, vCol.a); }
)";

} // namespace glacier_shaders
