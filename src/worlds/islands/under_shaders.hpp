#pragma once
// ISLANDS' shaders under the water (see under.cpp): the reef's ground, what grows and swims there, the surface seen from
// below, the shafts of light, the bubbles, and the waterline across the picture as the camera goes through.
//
// Drawn relative to the eye, like the world above. What is far takes the water's colour, which depends on where one looks
// (deep below, light toward the surface and the sun); the sun comes down through the ripples: its net on the ground, its
// shafts in the water between.

namespace islands_shaders {

inline const char* UNDER = R"(
uniform vec3 uEye;           // the camera's position (world, y under 0)
uniform vec3 uSunDir;        // toward the sun, bent as it is under the surface
uniform float uTime;
uniform vec3 uExt;           // what the water takes of the light, a meter
uniform float uFog;          // and how fast its own colour comes over things
uniform vec2 uInvRes;
#define U_DOWN 0
#define U_MID 1
#define U_UP 2
#define U_SUN 3
#define U_AMB 4
#define U_GLOW 5
#define U_SAND 6
#define U_ROCK 7
#define U_CRUST_A 8
#define U_CRUST_B 9
uniform vec3 uUnder[10];
uniform sampler2D uNoiseT, uWaveT, uCrownT, uCausT, uShaftT;
vec3 waterCol(vec3 rd) {
    vec3 c = mix(uUnder[U_MID], uUnder[U_DOWN], smoothstep(0.08, -0.6, rd.y));
    c = mix(c, uUnder[U_UP], smoothstep(-0.02, 0.62, rd.y));
    return c + uUnder[U_GLOW] * pow(max(dot(rd, uSunDir), 0.0), 5.0);
}
vec3 under(vec3 c, float dist, vec3 rd) {
    float s = texture(uShaftT, gl_FragCoord.xy * uInvRes).r;
    return c * exp(-dist * uExt) + (waterCol(rd) + uUnder[U_GLOW] * s * 0.8) * (1.0 - exp(-dist * uFog));
}
// the sun's net at a point (world): the light bent by the ripples above it, softer deeper
float net(vec3 p) {
    vec2 q = p.xz - uSunDir.xz / uSunDir.y * p.y;
    float a = texture(uCausT, q / 7.5 + uTime * vec2(0.022, 0.014)).r, b = texture(uCausT, q.yx / 9.3 - uTime * vec2(0.017, 0.024)).g;
    return min(a, b) * 3.4 * smoothstep(0.0, -1.2, p.y) * mix(1.0, 0.45, smoothstep(-6.0, -24.0, p.y));
}
// the sun down there, dimmed by the water over it; the light from all round
vec3 sunAt(vec3 p) { return uUnder[U_SUN] * exp(p.y * uExt * 0.55); }
vec3 ambAt(vec3 p, vec3 n) {
    return (uUnder[U_AMB] * (0.7 + 0.3 * n.y) + uUnder[U_SAND] * uUnder[U_SUN] * (0.17 - 0.15 * n.y)) * exp(p.y * 0.018); // (and what the sand sends back)
}
)";

// ---------------------------------------------------------------- the ground
inline const char* REEF_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNrm;   // bytes, about 0.5
layout(location = 2) in vec4 aMat;   // reef, rock, occlusion, -
uniform mat4 uVP;
uniform vec3 uOff;
out vec3 vRel, vNrm, vMat;
void main() {
    vRel = aPos + uOff;
    vNrm = aNrm.xyz * 2.0 - 1.0;
    vMat = aMat.xyz;
    gl_Position = uVP * vec4(vRel, 1.0);
}
)";
inline const char* REEF_FS = R"(#version 330 core
in vec3 vRel, vNrm, vMat;
out vec4 frag;
uniform vec2 uTile;          // the eye's place in the textures' repeat (far from the origin, still exact)
void main() {
    float dist = length(vRel);
    vec3 rd = vRel / max(dist, 1e-3), p = vRel + uEye, N = normalize(vNrm);
    vec3 q = vec3(vRel.x + uTile.x, p.y, vRel.z + uTile.y);
    vec4 nA = texture(uNoiseT, q.xz / 32.0), nB = texture(uNoiseT, q.xz / 8.0);
    // the sand: long ripples
    float wv = q.x * 0.9 + q.z * 0.35 + (nA.r - 0.5) * 5.0;
    float fine = 1.0 - smoothstep(10.0, 38.0, dist);
    vec3 sand = uUnder[U_SAND] * (0.86 + 0.2 * nA.g + 0.06 * (nB.a - 0.5));
    vec3 Ns = normalize(N + vec3(0.9, 0.0, 0.35) * (cos(wv * 5.0) * 0.13 * fine * smoothstep(0.3, 0.6, nA.b)));
    // the reef: crusts of coral over the rock, from three sides, their lumps in relief
    vec3 w = pow(abs(N), vec3(3.0));
    w /= w.x + w.y + w.z;
    vec4 c1 = texture(uCrownT, q.xz / 5.6) * w.y + texture(uCrownT, q.zy / 5.6) * w.x + texture(uCrownT, q.xy / 5.6) * w.z;
    vec4 n1 = texture(uNoiseT, q.zy / 14.0) * w.x + texture(uNoiseT, q.xy / 14.0) * w.z + texture(uNoiseT, q.xz / 14.0) * w.y;
    vec4 f1 = texture(uNoiseT, (q.xz + q.yy * vec2(0.6, 0.8)) / 3.1);
    vec3 crust = mix(uUnder[U_CRUST_A], uUnder[U_CRUST_B], smoothstep(0.34, 0.66, nA.b * 0.45 + n1.b * 0.3 + c1.a * 0.25));
    crust = mix(crust, uUnder[U_SAND] * 0.6, smoothstep(0.6, 0.85, n1.g) * 0.5);
    vec3 rock = mix(uUnder[U_ROCK] * (0.55 + 0.8 * n1.b), crust * (0.42 + 0.6 * c1.b) * (0.6 + 0.8 * f1.b), smoothstep(0.25, 0.6, vMat.x + (n1.r - 0.5) * 0.6));
    vec3 Nr = normalize(N + (vec3(c1.x, n1.r, c1.y) - 0.5) * 1.35 + (f1.rgb - 0.5) * 0.7);
    float k = smoothstep(0.3, 0.55, max(vMat.x, vMat.y) + (nB.r - 0.5) * 0.5);
    vec3 col = mix(sand, rock, k);
    N = normalize(mix(Ns, Nr, k));
    float ao = vMat.z * mix(1.0, 0.6 + 0.4 * c1.b, k), nd = clamp(dot(N, uSunDir), 0.0, 1.0);
    vec3 lit = col * (sunAt(p) * nd * (0.62 + net(p)) * mix(0.55, 1.0, vMat.z) + ambAt(p, N) * ao);
    frag = vec4(film(under(lit, dist, rd)), 0.0);
}
)";

// ---------------------------------------------------------------- what grows there, what swims there
// Instance: a = position, seed; b = scale, kind; c = color, param; d = rotation. aAux: x the part, y how far along it.
inline const char* LIFE_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec2 aAux;
layout(location = 3) in vec4 iA;
layout(location = 4) in vec4 iB;
layout(location = 5) in vec4 iC;
layout(location = 6) in vec4 iD;
uniform mat4 uVP;
uniform vec3 uEye;
uniform float uTime;
out vec3 vRel, vNrm, vObj;
out vec2 vAux;
flat out vec4 vCol;
flat out vec2 vKind;
vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
void main() {
    vec3 pos = aPos, nrm = aNrm;
    int kind = int(iB.w + 0.5);
    float ph = iA.w * 40.0;
    if (kind == 5) { // whips lean in the swell
        float t = pos.y * pos.y;
        pos.xz += t * vec2(sin(uTime * 0.9 + ph), cos(uTime * 0.7 + ph)) * 0.16;
    } else if (kind == 3) pos.z += pos.y * sin(uTime * 0.8 + ph) * 0.05;
    else if (kind == 7) { // a fish: its tail beats, less toward the head
        float back = 0.5 - pos.x, a = sin(uTime * (7.0 + 2.0 * fract(ph)) + ph * 3.0 - back * 4.0) * back * back * 0.16;
        pos.z += a;
        nrm.x += a * 1.5 * sign(nrm.z);
    } else if (kind == 8 && aAux.x > 0.5) { // a turtle's flippers
        float a = sin(uTime * 1.5 + ph + aAux.x * 0.35) * (aAux.x > 1.5 ? 0.18 : 0.62);
        pos.y += a * aAux.y * aAux.y * 0.55;
        pos.x -= abs(a) * aAux.y * 0.12;
    } else if (kind == 9) { // a ray's wings, a slow wave out to their tips
        float r = abs(pos.z) * 2.0, a = sin(uTime * 1.25 + ph - r * 1.3 + pos.x * 1.2);
        pos.y += a * r * r * 0.135;
        nrm = normalize(nrm + vec3(0.0, 0.0, -a * r * 0.5 * sign(pos.z)));
    }
    vec3 obj = pos * iB.xyz, w = iA.xyz + qrot(iD, obj);
    if (kind == 10) w.y = min(w.y, 0.0); // a hull: what is over the surface is not seen from here
    vRel = w - uEye;
    vObj = pos;
    vNrm = qrot(iD, normalize(nrm / max(iB.xyz, vec3(1e-4))));
    vAux = aAux;
    vCol = iC;
    vKind = vec2(iB.w, iA.w);
    gl_Position = uVP * vec4(vRel, 1.0);
}
)";
inline const char* LIFE_FS = R"(#version 330 core
in vec3 vRel, vNrm, vObj;
in vec2 vAux;
flat in vec4 vCol;
flat in vec2 vKind;
out vec4 frag;
void main() {
    int kind = int(vKind.x + 0.5);
    float dist = length(vRel);
    vec3 rd = vRel / max(dist, 1e-3), p = vRel + uEye, N = normalize(vNrm), alb = vCol.rgb;
    if (dot(N, rd) > 0.0) N = -N;
    vec2 uv = kind == 1 || kind == 9 ? vObj.xz : vec2(atan(vObj.z, vObj.x) / 6.2831853, vObj.y);
    vec4 n = texture(uNoiseT, uv * 0.6 + vKind.y * 3.0), k = texture(uCrownT, uv * 0.8 + vKind.y);
    float ao = 1.0, spec = 0.0, trans = 0.0;
    if (kind == 0) {            // a head of coral: winding grooves
        float g = sin((n.r + n.g * 0.6) * 85.0);
        alb *= 0.62 + 0.38 * smoothstep(-0.5, 0.6, g);
        ao = 0.45 + 0.55 * smoothstep(0.0, 0.45, vObj.y);
    } else if (kind == 1) {     // a table: its rim pale, its top granular, dark beneath
        alb = mix(alb * (0.5 + 0.35 * k.b + 0.45 * n.b), vec3(0.72, 0.66, 0.56), smoothstep(0.8, 1.0, vAux.y) * 0.55);
        ao = N.y > 0.0 ? 1.0 : 0.35;
    } else if (kind == 2) {     // branches, their tips pale
        alb = mix(alb * 0.6, mix(alb, vec3(0.85, 0.8, 0.75), 0.6), smoothstep(0.35, 1.0, vAux.y));
        ao = 0.4 + 0.6 * smoothstep(0.0, 0.6, vObj.y);
    } else if (kind == 3) { alb *= 0.8 + 0.4 * n.b; trans = 0.6; }  // a fan
    else if (kind == 4) {       // tubes: a dark mouth
        alb *= (0.7 + 0.5 * n.b) * (vAux.x > 0.5 ? 0.12 : 1.0);
        ao = 0.5 + 0.5 * smoothstep(0.0, 0.5, vObj.y);
    } else if (kind == 5) { alb *= 0.6 + 0.5 * vAux.y; trans = 0.4; }
    else if (kind == 6) {       // a boulder, crusted
        alb = mix(uUnder[U_ROCK] * (0.6 + 0.7 * n.b), mix(uUnder[U_CRUST_A], uUnder[U_CRUST_B], k.a), smoothstep(0.42, 0.62, n.r));
        N = normalize(N + (vec3(k.x, n.g, k.y) - 0.5) * 0.7);
        ao = 0.45 + 0.55 * smoothstep(-0.35, 0.25, vObj.y);
    } else if (kind == 7) {     // a fish (param: 0 fusilier, 1 plain, 2 barred, 3 two-toned)
        float x = vAux.y, y = vObj.y;
        if (vCol.a < 0.5) alb = mix(alb, vec3(0.8, 0.6, 0.08), smoothstep(0.03, 0.05, y) * (1.0 - smoothstep(0.085, 0.1, y)) + step(1.5, vAux.x) * 0.8);
        else if (vCol.a > 1.5 && vCol.a < 2.5) alb = mix(alb, vec3(0.03), smoothstep(0.15, 0.4, sin(x * 30.0)) * step(0.22, x) * 0.85);
        else if (vCol.a > 2.5) alb = mix(alb, vec3(0.8, 0.52, 0.06), smoothstep(0.42, 0.36, x));
        alb *= mix(1.25, 0.8, smoothstep(-0.1, 0.12, y));  // pale below
        alb = mix(alb, vec3(0.01), (1.0 - smoothstep(0.012, 0.02, length(vObj.xy - vec2(0.36, 0.03)))) * step(vAux.x, 0.5));
        spec = 0.5;
    } else if (kind == 8) {     // a turtle: its shell's plates, pale seams
        if (vAux.x < 0.5) {
            // (five along its spine, a row on each side, a rim)
            vec2 q = vec2(vObj.x * 6.2, abs(vObj.z) * 4.4);
            float row = step(0.42, q.y), a = abs(fract(q.x + 0.5 * row) - 0.5), seam = min(min(0.5 - a, abs(q.y - 0.42)), abs(length(vObj.xz * vec2(1.0, 1.2)) - 0.36) * 3.0);
            alb = mix(vec3(0.44, 0.34, 0.17), mix(vec3(0.3, 0.17, 0.06), vec3(0.16, 0.1, 0.045), n.b), smoothstep(0.01, 0.05, seam));
            if (vObj.y < -0.004) alb = vec3(0.62, 0.56, 0.38);
        } else alb = mix(vec3(0.58, 0.52, 0.34), vec3(0.17, 0.16, 0.09), smoothstep(0.2, 0.5, texture(uCrownT, vObj.xz * 1.1).b));
        spec = 0.15;
    } else if (kind == 9) {     // a ray: dark above, pale beneath
        alb = vNrm.y > 0.0 ? mix(vec3(0.035, 0.045, 0.065), vec3(0.5), smoothstep(0.62, 0.75, n.g) * 0.12) : vec3(0.62, 0.64, 0.66);
        spec = 0.12;
    } else if (kind == 10) alb *= mix(0.55, 1.0, step(-0.3, p.y)); // a hull
    float nd = dot(N, uSunDir), wide = clamp(nd, 0.0, 1.0) + trans * clamp(-nd, 0.0, 1.0) * 0.7;
    vec3 col = alb * (sunAt(p) * wide * (0.62 + net(p)) + ambAt(p, N) * ao);
    col += sunAt(p) * (pow(max(dot(N, normalize(uSunDir - rd)), 0.0), 24.0) * spec * (0.3 + net(p)) * 0.5);
    frag = vec4(film(under(col, dist, rd)), 0.0);
}
)";

// ---------------------------------------------------------------- the water all round, the surface from below
inline const char* BLUE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform mat4 uInvVP;
uniform vec4 uHulls[3];      // x z, heading, speed (0: none)
void main() {
    vec4 w = uInvVP * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec3 rd = normalize(w.xyz / w.w), c = vec3(0.0);
    float t = 1e4;
    if (rd.y > 0.012) {
        // (at a grazing angle it mirrors the depths; steeper, the ripples open it onto the sky)
        t = -uEye.y / rd.y;
        vec2 q = uEye.xz + rd.xz * t;
        vec2 a = texture(uWaveT, q / 34.0 + uTime * vec2(0.02, 0.008)).xy, b = texture(uWaveT, q.yx / 11.0 - uTime * vec2(0.03, 0.018)).xy;
        vec2 g = (a - 0.5) * 0.85 + (b - 0.5) * 0.7;
        vec3 N = normalize(vec3(g.x, -1.0, g.y));
        float ci = clamp(dot(rd, -N), 0.0, 1.0);
        float open = smoothstep(1.12, 0.86, 1.77 * (1.0 - ci * ci) * 0.8);
        vec3 R = reflect(rd, N);
        vec3 sky = uUnder[U_UP] * 1.9 + uUnder[U_GLOW] * (1.2 + 5.0 * pow(max(dot(normalize(rd + vec3(g.x, 0.0, g.y) * 0.4), uSunDir), 0.0), 24.0));
        c = mix(waterCol(vec3(R.x, -abs(R.y), R.z)) * 1.08, sky, open);
        // the hulls' wakes from beneath: white water
        float lace = texture(uWaveT, q / 6.0).a * 0.5 + texture(uNoiseT, q / 3.0).b;
        for (int i = 0; i < 3; i++) {
            if (uHulls[i].w <= 0.0) continue;
            vec2 d = q - uHulls[i].xy, f = vec2(cos(uHulls[i].z), sin(uHulls[i].z));
            float al = -dot(d, f), ac = abs(d.x * f.y - d.y * f.x);
            float m = (1.0 - smoothstep(0.3, 1.1 + al * 0.07, ac)) * smoothstep(1.0, 5.0, al) * exp(-al * 0.05);
            c = mix(c, uUnder[U_UP] * 1.7 + 0.05, m * smoothstep(0.15, 1.0, lace) * 0.8);
        }
    }
    frag = vec4(film(under(c, t, rd)), 0.0);
}
)";

// ---------------------------------------------------------------- the shafts of light (at a quarter of the resolution)
inline const char* SHAFT_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform mat4 uInvVP;
uniform vec3 uEye, uSunDir;
uniform float uTime;
uniform int uSteps;
uniform sampler2D uCausT, uNoiseT;
void main() {
    vec4 w = uInvVP * vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
    vec3 rd = normalize(w.xyz / w.w);
    float s = 0.0, n = float(uSteps), far = rd.y > 0.0 ? min(46.0, -uEye.y / rd.y) : 46.0;
    for (int i = 0; i < uSteps; i++) {
        float t = (float(i) + 0.7) / n * far;
        vec3 p = uEye + rd * t;
        vec2 q = p.xz - uSunDir.xz / uSunDir.y * p.y;
        float a = textureLod(uNoiseT, q / 27.0 + uTime * vec2(0.006, 0.003), 1.0).b, b = textureLod(uNoiseT, q / 61.0 - uTime * vec2(0.004, 0.005), 0.0).b;
        s += smoothstep(0.50, 0.78, a * 0.6 + b * 0.45) * exp(p.y * 0.055 - t * 0.022);
    }
    float ph = 0.35 + 1.1 * pow(max(dot(rd, uSunDir), 0.0), 3.0);
    frag = vec4(clamp(s / n * far / 46.0 * ph * 2.0, 0.0, 1.0));
}
)";

// ---------------------------------------------------------------- bubbles
inline const char* BUBBLE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iPos;   // relative to the eye, radius
layout(location = 2) in vec4 iP;     // how much of it, -, -, -
uniform mat4 uVP;
uniform vec3 uRight, uUp;
out vec2 vQ;
flat out float vA;
void main() {
    vQ = aCorner;
    vA = iP.x;
    gl_Position = uVP * vec4(iPos.xyz + (uRight * aCorner.x + uUp * aCorner.y) * iPos.w, 1.0);
}
)";
inline const char* BUBBLE_FS = R"(#version 330 core
in vec2 vQ;
flat in float vA;
out vec4 frag;
void main() {
    float r = length(vQ), w = max(fwidth(r), 1e-3);
    float a = 1.0 - smoothstep(1.0 - 1.5 * w, 1.0, r);
    float rim = smoothstep(0.55, 0.98, r), glint = 1.0 - smoothstep(0.1, 0.26, length(vQ - vec2(-0.35, 0.42)));
    vec3 c = mix(uUnder[U_UP] * 1.1, uUnder[U_UP] * 1.6 + uUnder[U_GLOW] * 0.8, 0.5 + 0.5 * vQ.y);
    float k = max(rim * 0.75, glint * 0.9) + 0.06;
    frag = vec4(film(c * (0.8 + glint)), 1.0) * (a * k * vA);
}
)";

// ---------------------------------------------------------------- the waterline across the picture
inline const char* LINE_GLSL = R"(
uniform vec4 uLine;          // its height on the picture (0 the foot .. 1), its tilt, its waves' height, the picture's aspect
uniform float uLineT;
float lineAt(float x) {
    float u = (x - 0.5) * uLine.w;
    return uLine.x + uLine.y * u + uLine.z * (sin(u * 5.1 + uLineT * 4.3) * 0.6 + sin(u * 11.7 - uLineT * 6.1) * 0.27 + sin(u * 2.3 - uLineT * 2.0) * 0.5);
}
)";
// What is over it is kept from the drawing of what is under (its depth, laid as the nearest).
inline const char* MASK_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
void main() {
    if (vUv.y < lineAt(vUv.x)) discard;
    frag = vec4(0.0);
}
)";
// The water's edge on the glass: a thin bright lip over a darker one, the water swelling under it.
inline const char* EDGE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uLight, uDark;
void main() {
    float d = vUv.y - lineAt(vUv.x);
    float lip = smoothstep(-0.016, -0.004, d) * (1.0 - smoothstep(-0.002, 0.0035, d));
    float low = smoothstep(-0.085, -0.012, d) * (1.0 - smoothstep(-0.012, -0.004, d));
    float over = smoothstep(-0.001, 0.003, d) * (1.0 - smoothstep(0.004, 0.012, d));
    vec4 c = vec4(uLight, 1.0) * lip * 0.75 + vec4(uDark, 1.0) * max(low * 0.4, over * 0.45) * (1.0 - lip);
    frag = c;
}
)";

} // namespace islands_shaders
