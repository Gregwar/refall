#pragma once
// RECYCLE's shaders (see recycle.cpp).
//
// Everything is real geometry seen from straight above through a long lens: rounded cubes (CUBE_VS, one instanced mesh,
// the sides welded to the neighbors of the same piece left square) on a table with the well sunk in it (TABLE_FS, worked
// out per pixel), under one raking light. The shadows: the cubes drawn along the light's rays onto the plane z = 0
// (SHADOW_VS), their height kept, so a point's blocker is at its own projection, and the penumbra widens with the height
// between the two. A small map of the heights and glows seen from above (SPREAD_FS) gives the shade in the gaps and the
// light the lit cubes throw around them. Colors are linear; the post pass encodes them.

#include <string>

namespace recycle_shaders {

// ---------------------------------------------------------------- the light, shared by the table and the cubes
const std::string LIGHT_GLSL = R"(
uniform vec3 uL;            // toward the light
uniform vec3 uKey, uAmb;    // its color, the shade's
uniform float uSoft;        // the light's size (a penumbra's width per unit of height)
uniform vec4 uView;         // center, half extents (board units, on z = 0)
uniform float uEye;         // the eye's height
uniform float uTop, uFloor; // the table's height, the well's floor
uniform float uWell;        // 1: the well is there
uniform vec4 uMapView;      // the shadow map's center, half extents
uniform sampler2D uShadow;  // the highest blocker's height, by projection along the light
uniform sampler2D uSpread;  // rgb: glow, a: height, seen from above (with mips)
uniform int uTaps, uSeek, uRing; // samples of a shadow, of what casts it, of the shade in the gaps
uniform float uGlowAmt;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash(i), b = hash(i + vec2(1, 0)), c = hash(i + vec2(0, 1)), d = hash(i + vec2(1, 1));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = mat2(1.6, 1.2, -1.2, 1.6) * p + 17.1; a *= 0.5; }
    return s;
}
float wellSd(vec2 p) { vec2 q = abs(p) - (vec2(5.05, 10.05) - 0.12); return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.12; }
float shadowZ(vec2 s) { return textureLod(uShadow, (s - uMapView.xy) / uMapView.zw * 0.5 + 0.5, 0.0).r * -40.0 + 36.0; }
// 1 lit .. 0 in the shade
float lightAt(vec3 P) {
    vec2 k = uL.xy / uL.z;
    vec2 s = P.xy - k * P.z;
    float a0 = 6.2832 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    // the blockers around, to tell how far above they are
    float sum = 0.0, n = 0.0;
    for (int i = 0; i < uSeek; i++) {
        float r = sqrt((float(i) + 0.5) / float(uSeek)) * uSoft * 2.6, a = a0 + float(i) * 2.39996;
        float d = shadowZ(s + vec2(cos(a), sin(a)) * r) - P.z;
        if (d > 0.05) { sum += d; n += 1.0; }
    }
    float lit = 1.0;
    if (n > 0.0) {
        float w = clamp(sum / n * uSoft, 0.035, 1.3), occ = 0.0;
        for (int i = 0; i < uTaps; i++) {
            float r = sqrt((float(i) + 0.5) / float(uTaps)) * w, a = a0 + float(i) * 2.39996;
            occ += smoothstep(0.02, 0.07, shadowZ(s + vec2(cos(a), sin(a)) * r) - P.z);
        }
        // (what is high above shades less: the room's light comes in under it)
        lit = 1.0 - occ / float(uTaps) * mix(1.0, 0.42, smoothstep(1.3, 4.0, sum / n));
        if (P.z < uTop - 0.02) lit = mix(1.0, lit, 1.0 - 0.28 * uWell); // (in the well, too)
    }
    // the well's own rim, over what is sunk in it
    float d = uTop - P.z;
    if (d > 0.02 && uWell > 0.0) {
        // (soft and light: the pale floor sends the room's light back under it)
        float w = 0.08 + d * uSoft * 1.8;
        lit *= 1.0 - 0.42 * uWell * smoothstep(-w, w, wellSd(P.xy + k * d));
    }
    return lit;
}
vec2 spreadUv(vec3 P) { return (P.xy - uView.xy) * uEye / (uEye - P.z) / uView.zw * 0.5 + 0.5; }
// the shade in the gaps and at the foot of things: what stands higher around
float openAt(vec3 P) {
    vec2 uv = spreadUv(P), k = 0.5 / uView.zw;
    float o = 0.0, a0 = 6.2832 * fract(52.9829189 * fract(dot(gl_FragCoord.yx, vec2(0.06711056, 0.00583715))));
    for (int i = 0; i < uRing; i++) {
        float a = a0 + float(i) * 2.39996, r = 0.14 + 0.95 * (float(i) + 0.5) / float(uRing);
        float d = textureLod(uSpread, uv + vec2(cos(a), sin(a)) * r * k, 0.0).a - P.z;
        o += clamp(d / r, 0.0, 1.0) * exp(-max(d - 1.2, 0.0) * 0.8) * (1.25 - r);
    }
    return 1.0 - 0.95 * o / float(uRing);
}
vec3 glowAt(vec3 P) {
    if (uGlowAmt <= 0.0) return vec3(0.0);
    vec2 uv = spreadUv(P);
    return (textureLod(uSpread, uv, 3.0).rgb * 0.45 + textureLod(uSpread, uv, 4.0).rgb * 0.8 + textureLod(uSpread, uv, 5.0).rgb * 1.0) * uGlowAmt;
}
// thin wandering veins of stone, 0 .. 1: w pixels wide, coming and going
float veins(vec2 p, float w) {
    vec2 q = p + vec2(vnoise(p * 0.9), vnoise(p * 0.9 + 9.3));
    float a = 0.72 * vnoise(q * 0.8 + 5.0) + 0.24 * vnoise(q * 2.1 + 31.0) + 0.04 * vnoise(q * 9.0) - 0.49;
    float wide = 0.3 + 1.4 * vnoise(p * 2.3 + 8.0);
    return (1.0 - smoothstep(0.0, w * wide, abs(a) / max(fwidth(a), 1e-5))) * smoothstep(0.40, 0.62, vnoise(p * 0.7 + 3.0));
}
// what a polished surface mirrors: a soft window on the light's side, a pale room
vec3 mirrored(vec3 R) {
    vec3 t = normalize(vec3(-uL.y, uL.x, 0.0)), b = cross(uL, t);
    float d = dot(R, uL);
    vec2 q = vec2(dot(R, t), dot(R, b)) / max(d, 0.05);
    float win = d > 0.0 ? smoothstep(0.62, 0.42, abs(q.x)) * smoothstep(0.55, 0.36, abs(q.y)) : 0.0;
    return uKey * (win * 5.0) + uAmb * (0.5 + 0.5 * R.z);
}
)";

// ---------------------------------------------------------------- the table
// Its matter alone, at the screen's size: drawn once, and while its palette changes.
const std::string MATTER_FS = std::string() + R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec2 uRes;
uniform vec3 uTable, uVein;
uniform float uStone, uChips;
)" + LIGHT_GLSL + R"(vec2 hash2(vec2 p) { return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453); }
// terrazzo: chips of stone, flat facets cut at the surface (a cell's own polygon, shrunk)
vec3 chips(vec2 p, vec3 c, float scale, float px, float amt, float many) {
    vec2 g = p * scale, i = floor(g), f = g - i;
    float d1 = 9.0; vec2 c1 = vec2(0.0), o1 = vec2(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 n = vec2(x, y), o = n + 0.15 + 0.7 * hash2(i + n) - f;
            float d = dot(o, o);
            if (d < d1) { d1 = d; c1 = i + n; o1 = o; }
        }
    float e = 9.0;
    for (int y = -2; y <= 2; y++)
        for (int x = -2; x <= 2; x++) {
            vec2 n = vec2(x, y), o = n + 0.15 + 0.7 * hash2(i + n) - f;
            if (dot(o - o1, o - o1) > 1e-5) e = min(e, dot(0.5 * (o1 + o), normalize(o - o1)));
        }
    vec2 h = hash2(c1 + 41.7);
    if (h.x > many) return c;
    float cut = 0.10 + 0.22 * h.y, w = px * scale;
    float m = smoothstep(cut - w, cut + w, e);
    float k = fract(h.y * 7.13 + h.x * 13.7);
    vec3 stone = k < 0.26 ? vec3(0.50, 0.17, 0.09) : k < 0.46 ? vec3(0.20, 0.27, 0.20) : k < 0.62 ? vec3(0.10, 0.10, 0.11) : k < 0.8 ? vec3(0.62, 0.42, 0.18) : vec3(0.93, 0.90, 0.84);
    stone *= 0.88 + 0.24 * vnoise(p * 9.0 + h * 40.0);
    return mix(c, stone, m * amt);
}
void main() {
    vec2 q = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float px = 2.0 * uView.w / uRes.y;
    vec2 pt = uView.xy + (q - uView.xy) * (uEye - uTop) / uEye;
    vec3 c = uTable;
    float quiet = max(1.0 - smoothstep(10.2, 14.5, abs(pt.x)), smoothstep(8.4, 9.6, abs(pt.y)) * smoothstep(-9.0, -13.0, pt.x)); // behind the well's sides and the HUD
    if (uChips > 0.0) {
        c *= 1.0 + 0.05 * (fbm(pt * 0.4) - 0.5) + 0.05 * (vnoise(pt * 14.0) - 0.5);
        c = chips(pt, c, 0.95, px, 0.42 * uChips * mix(1.0, 0.2, quiet), 0.22);
        c = chips(pt + 13.1, c, 2.6, px, 0.40 * uChips * mix(1.0, 0.3, quiet), 0.22);
    }
    if (uStone > 0.0) {
        c *= 1.0 + uStone * 0.9 * (fbm(pt * 0.22 + 4.0) - 0.45);
        c = mix(c, uVein, uStone * veins(pt * 0.16 + 2.7, uRes.y / 420.0) * 0.55 * (1.0 - quiet));
    }
    frag = vec4(c, 1.0);
}
)";
const std::string TABLE_FS = std::string() + R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec2 uRes;
uniform sampler2D uMatter; // the table (MATTER_FS)
uniform vec3 uTray;
uniform float uLamp, uGloss, uGrain;
uniform float uBridge;
uniform vec3 uBridgeCol;
)" + LIGHT_GLSL + R"(
void main() {
    vec2 q = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float px = 2.0 * uView.w / uRes.y;
    vec2 pt = uView.xy + (q - uView.xy) * (uEye - uTop) / uEye;
    float sd = wellSd(pt);
    bool in_ = sd < 0.0 && uWell > 0.5;
    vec3 P = vec3(pt, uTop), N = vec3(0.0, 0.0, 1.0), c;
    float shine = uGloss;
    vec2 gr = vec2(wellSd(pt + vec2(0.01, 0.0)) - sd, wellSd(pt + vec2(0.0, 0.01)) - sd) * 100.0;
    if (in_) {
        // the well: its floor, its walls seen a little on the way down
        vec2 pf = uView.xy + (q - uView.xy) * (uEye - uFloor) / uEye;
        float sf = wellSd(pf);
        c = uTray;
        if (sf < 0.0) P = vec3(pf, uFloor);
        else { P = vec3(pf - gr * sf, mix(uTop, uFloor, 0.5)); N = normalize(vec3(-gr, 0.25)); }
        shine *= 0.5;
    } else {
        c = texelFetch(uMatter, ivec2(gl_FragCoord.xy), 0).rgb;
        // the rim, rounded over into the well
        float e = 1.0 - smoothstep(0.0, 0.13, sd);
        N = normalize(vec3(-gr * e * e * 1.1 * uWell, 1.0));
    }
    // a broad, still pool of light from its side
    c *= 1.0 + uLamp * (0.42 - length((pt - vec2(-9.0, 9.0)) / vec2(44.0, 34.0)));
    float lit = lightAt(P), open = openAt(P);
    if (in_) { // (the shadows on the well's floor kept faint: the gaps and the pieces are what is read there; the slits between
               // two pieces stay dark, they part them)
        float wide = 1.0 - smoothstep(0.6, 0.9, textureLod(uSpread, spreadUv(P), 0.0).a - P.z); // (the map is too coarse to see a slit)
        lit = mix(lit, mix(1.0, lit, 0.3), wide);
        open = mix(open, mix(1.0, open, 0.45), wide) * (1.0 - 0.2 * exp(sd / 0.28));
    }
    float dif = clamp(dot(N, uL), 0.0, 1.0) / uL.z;
    vec3 col = c * (uKey * dif * lit + uAmb * open * open * (0.7 + 0.3 * N.z) + glowAt(P));
    if (shine > 0.0) {
        vec3 V = normalize(vec3(uView.xy, uEye) - P);
        float fr = 0.04 + 0.96 * pow(1.0 - max(dot(N, V), 0.0), 5.0);
        vec3 R = reflect(-V, N);
        col += (uKey * 1.4 * smoothstep(-0.1, 0.5, dot(R.xy, normalize(uL.xy))) + uAmb) * fr * shine * open * mix(0.4, 1.0, lit);
    }
    col *= 1.0 + uGrain * (hash(floor(vUv * uRes)) - 0.5);
    frag = vec4(mix(col, uBridgeCol, uBridge), 1.0);
}
)";

// ---------------------------------------------------------------- the cubes
// aPos: a point of a cube's box, aN: its face. Instances: a: center, side; b: the color up, its glow; c: the color
// under, how far it is shown; d: yaw, turn over, the turn's axis, mask of the welded sides; e: seed, squash, piece.
const std::string CUBE_GLSL = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aA;
layout(location = 2) in vec4 aB;
layout(location = 3) in vec4 aC;
layout(location = 4) in vec4 aD;
layout(location = 5) in vec4 aE;
uniform float uR;   // the edges' radius (cube units)
const float SIDE = 0.965; // a free side stands a little in from its cell's edge
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
void cubeAt(out vec3 local, out vec3 world, out mat3 rot) {
    int m = int(aD.w + 0.5);
    vec3 weld = vec3(has(m, aPos.x < 0.0 ? 0 : 1), has(m, aPos.y < 0.0 ? 2 : 3), 0.0);
    vec3 core = clamp(aPos, -0.5 + uR, 0.5 - uR);
    core = mix(core, aPos, weld);
    vec3 q = aPos - core;
    float l = length(q);
    vec3 p = l > 1e-5 ? core + q / l * uR : core;
    local = p;
    p *= mix(vec3(SIDE), vec3(1.0), weld);
    p *= vec3(1.0 + aE.y, 1.0 + aE.y, 1.0 - 2.0 * aE.y);
    float cy = cos(aD.x), sy = sin(aD.x), ct = cos(aD.y), st = sin(aD.y);
    vec3 k = vec3(cos(aD.z), sin(aD.z), 0.0);
    mat3 K = mat3(0.0, k.z, -k.y, -k.z, 0.0, k.x, k.y, -k.x, 0.0);
    mat3 T = mat3(1.0) + st * K + (1.0 - ct) * K * K;
    rot = T * mat3(cy, sy, 0.0, -sy, cy, 0.0, 0.0, 0.0, 1.0);
    world = aA.xyz + rot * p * aA.w;
}
)";
const std::string EYE_GLSL = R"(
uniform vec4 uView;
uniform float uEye;
vec4 seen(vec3 P) {
    float w = uEye - P.z, zn = 12.0, zf = uEye + 4.0;
    return vec4((P.xy - uView.xy) * uEye / uView.zw, (zf + zn) / (zf - zn) * w - 2.0 * zf * zn / (zf - zn), w);
}
)";
const std::string CUBE_VS = std::string() + R"(#version 330 core
)" + CUBE_GLSL + EYE_GLSL + R"(
out vec3 vLocal;
out vec3 vWorld;
flat out vec3 vRx, vRy, vRz;
flat out vec4 vA, vB, vC, vD, vE;
void main() {
    mat3 rot;
    cubeAt(vLocal, vWorld, rot);
    vRx = rot[0]; vRy = rot[1]; vRz = rot[2];
    vA = aA; vB = aB; vC = aC; vD = aD; vE = aE;
    gl_Position = seen(vWorld);
}
)";
const std::string SHADOW_VS = std::string() + R"(#version 330 core
)" + CUBE_GLSL + R"(
uniform vec3 uL;
uniform vec4 uMapView;
void main() {
    vec3 l, w; mat3 rot;
    cubeAt(l, w, rot);
    vec2 s = w.xy - uL.xy / uL.z * w.z;
    gl_Position = vec4((s - uMapView.xy) / uMapView.zw, (36.0 - w.z) / 40.0 * 2.0 - 1.0, 1.0);
}
)";
const std::string SHADOW_FS = std::string() + R"(#version 330 core
void main() {}
)";
const std::string SPREAD_FS = std::string() + R"(#version 330 core
in vec3 vLocal;
in vec3 vWorld;
flat in vec3 vRx, vRy, vRz;
flat in vec4 vA, vB, vC, vD, vE;
out vec4 frag;
void main() { frag = vec4(mix(vC.rgb, vB.rgb, smoothstep(-0.2, 0.2, vRz.z)) * vB.a, vWorld.z); }
)";

const std::string CUBE_FS = std::string() + R"(#version 330 core
in vec3 vLocal;
in vec3 vWorld;
flat in vec3 vRx, vRy, vRz;
flat in vec4 vA, vB, vC, vD, vE;
out vec4 frag;
uniform float uR;
uniform float uGloss, uStone, uWood, uWoodPiece, uSheer;
uniform vec3 uVein;
uniform float uBridge;
uniform vec3 uBridgeInk;
)" + LIGHT_GLSL + R"(
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
void main() {
    int m = int(vD.w + 0.5);
    vec3 p = vLocal;
    vec2 weld = vec2(has(m, p.x < 0.0 ? 0 : 1) ? 1.0 : 0.0, has(m, p.y < 0.0 ? 2 : 3) ? 1.0 : 0.0);
    vec3 q = p - clamp(p, -0.5 + uR, 0.5 - uR);
    q.xy *= 1.0 - weld;
    vec3 n = dot(q, q) > 1e-10 ? normalize(q) : vec3(0.0, 0.0, 1.0);
    // a face a hair domed (it holds the light), a fine groove where two cubes of a piece meet
    if (abs(n.z) > 0.5) n.xy += p.xy * (1.0 - weld) * 0.10;
    vec2 g = 0.5 - abs(p.xy);
    vec2 gv = weld * (1.0 - smoothstep(0.0, 0.045, g));
    n.xy += sign(p.xy) * gv * 0.38 * step(0.3, abs(n.z));
    // an inner corner of the piece, rounded in
    int db = p.x < 0.0 ? (p.y < 0.0 ? 4 : 6) : (p.y < 0.0 ? 5 : 7);
    if (weld.x * weld.y > 0.5 && !has(m, db)) {
        float d = length(g);
        n.xy += sign(p.xy) * (1.0 - smoothstep(0.0, uR * 1.3, d)) * 0.8;
        gv = vec2(0.0);
    }
    n = normalize(n);
    vec3 N = normalize(mat3(vRx, vRy, vRz) * n);
    // its color: turned over, the other one is under it
    vec3 under = mix(vB.rgb, vC.rgb, vC.a);
    float up = smoothstep(-0.06, 0.06, p.z);
    vec3 c = mix(under, vB.rgb, up);
    float piece = vE.z, seed = vE.x;
    float wood = mix(uWood, uWoodPiece, piece), vein = 0.0;
    if (wood > 0.0) {
        // oak: the rings' long lines along the cube, its pores, its own cut
        vec2 w = p.xy + vec2(seed * 0.71, seed * 0.37);
        float bend = vnoise(vec2(w.x * 2.2, w.y * 0.55) + seed) * 1.6 + 0.35 * vnoise(w * vec2(9.0, 0.9));
        float ring = 0.5 + 0.5 * sin((p.x * 2.0 + bend) * 9.0 + seed);
        float pore = vnoise(vec2(w.x * 62.0, w.y * 5.0));
        c *= 1.0 + wood * (0.26 * (ring * ring - 0.45) - 0.20 * smoothstep(0.62, 0.95, pore));
        c = mix(c, c * vec3(1.08, 0.97, 0.84), wood * ring * 0.6);
        c *= 1.0 + wood * 0.22 * (hash(vec2(seed, 7.7)) - 0.5);
    }
    if (uStone > 0.0) {
        vec2 w = p.xy * 0.42 + vec2(seed * 1.37, seed * 0.73) + p.z * 0.2;
        if (piece < 0.5) {
            // here and there a vein right across a cube, forking or not
            float a = 6.2832 * hash(vec2(seed, 3.1)), x = dot(p.xy, vec2(cos(a), sin(a))) - 0.5 * (hash(vec2(seed, 5.7)) - 0.5);
            float y = dot(p.xy, vec2(-sin(a), cos(a))), bend = 0.16 * (vnoise(vec2(y * 3.0, seed)) - 0.5) + 0.05 * vnoise(vec2(y * 11.0, seed + 5.0));
            float l = min(abs(x + bend), abs(x + bend + 0.35 * max(y - 0.05, 0.0)) * 1.8);
            vein = (1.0 - smoothstep(0.004, 0.014 + 0.012 * vnoise(vec2(y * 6.0, seed)), l)) * step(0.70, hash(vec2(seed, 9.4)));
        }
        c *= 1.0 + uStone * 0.7 * (fbm(w * 1.4) - 0.45) * mix(1.0, 0.35, piece);
        c = mix(c, uVein, uStone * vein * 0.7);
    }
    float lit = lightAt(vWorld + N * 0.02), open = openAt(vWorld);
    float nl = clamp((dot(N, uL) + 0.12) / 1.12, 0.0, 1.0) / ((uL.z + 0.12) / 1.12);
    vec3 col = c * (uKey * nl * mix(lit, 1.0, 0.12 * piece) + uAmb * mix(open * open, 1.0, 0.35 * piece) * (0.72 + 0.28 * N.z) + glowAt(vWorld) * 0.6);
    // a little light going through (glaze, stone): its edges are never dead
    col += c * c * uSheer * (0.10 + 0.25 * (1.0 - abs(n.z)));
    // lit from inside
    col += mix(c, sqrt(max(c, 0.0)), 0.25) * vB.a * (0.55 + 0.75 * n.z * n.z);
    col *= 1.0 - 0.22 * max(gv.x, gv.y);
    float gloss = uGloss * mix(1.0, 0.75, wood);
    if (gloss > 0.0) {
        vec3 V = normalize(vec3(uView.xy, uEye) - vWorld);
        float fr = min(0.045 + 0.955 * pow(1.0 - max(dot(N, V), 0.0), 5.0), 0.30);
        col += mirrored(reflect(-V, N)) * fr * gloss * mix(0.35, 1.0, lit) * open;
        // the broad sheen of the sky on the domed face
        vec2 t = normalize(uL.xy);
        float s = dot(p.xy, t) + 0.18 * dot(p.xy, vec2(-t.y, t.x));
        col += uKey * gloss * (0.10 * smoothstep(-0.30, 0.60, s)) * smoothstep(0.93, 0.99, n.z) * mix(0.3, 1.0, lit);
    }
    frag = vec4(mix(col, uBridgeInk, uBridge), 1.0);
}
)";

// ---------------------------------------------------------------- flat marks on the layout's plane (the ghost, a piece's
// place while its cubes come): a: center, half size; b: rgb, alpha; c: kind, mask.
const std::string FLAT_VS = std::string() + R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aA;
layout(location = 2) in vec4 aB;
layout(location = 3) in vec4 aC;
uniform mat4 uVP;
out vec2 vLocal;
flat out vec4 vB, vC;
void main() {
    vLocal = aPos.xy;
    vB = aB; vC = aC;
    gl_Position = uVP * vec4(aA.xy + aPos.xy * 2.0 * aA.w, 0.0, 1.0);
}
)";
const std::string FLAT_FS = std::string() + R"(#version 330 core
in vec2 vLocal;
flat in vec4 vB, vC;
out vec4 frag;
uniform float uLineW;
uniform float uBridge;
uniform vec3 uBridgeInk;
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
float shapeSdf(vec2 p, int m) {
    const float g = 0.045, r = 0.12, rc = 0.05;
    vec2 q = abs(p);
    bool hx = p.x < 0.0 ? has(m, 0) : has(m, 1);
    bool vy = p.y < 0.0 ? has(m, 2) : has(m, 3);
    int db = p.x < 0.0 ? (p.y < 0.0 ? 4 : 6) : (p.y < 0.0 ? 5 : 7);
    float c = 0.5 - g;
    if (!hx && !vy) { vec2 k = q - (c - r); return length(max(k, 0.0)) + min(max(k.x, k.y), 0.0) - r; }
    if (hx && !vy) return q.y - c;
    if (!hx && vy) return q.x - c;
    if (has(m, db)) return -1.0;
    return rc - length(max(vec2(c + rc) - q, 0.0));
}
void main() {
    float aa = max(length(fwidth(vLocal)) * 0.7071, 1e-4);
    float sd = shapeSdf(vLocal, int(vC.y + 0.5));
    float lw = uLineW * aa;
    float band = 1.0 - smoothstep(lw * 0.5, lw * 0.5 + aa, abs(sd + lw * 0.8));
    float a = max(band, vC.x * (1.0 - smoothstep(-aa, aa, sd))) * vB.a;
    frag = vec4(mix(vB.rgb, uBridgeInk, uBridge) * a, a);
}
)";

// ---------------------------------------------------------------- HUD
const std::string SHAPE_VS = std::string() + R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aCol;
uniform vec2 uRes;
out vec4 vCol;
void main() {
    vCol = aCol;
    gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
const std::string SHAPE_FS = std::string() + R"(#version 330 core
in vec4 vCol;
out vec4 frag;
void main() { frag = vec4(vCol.rgb * vCol.a, vCol.a); }
)";

// ---------------------------------------------------------------- post
const std::string POST_FS = std::string() + R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uFade, uDim;
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    // the brightest rolled off, not clipped
    vec3 h = max(c - 0.8, 0.0);
    c = min(c, 0.8) + 0.2 * h / (h + 0.2) ;
    c *= (1.0 - uDim * 0.5) * uFade;
    frag = vec4(pow(max(c, 0.0), vec3(1.0 / 2.2)) + (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0, 1.0);
}
)";

} // namespace recycle_shaders
