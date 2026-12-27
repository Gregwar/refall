#pragma once
// ORBITAL STATION: its drops' shaders (drops.hpp), COMMON_GLSL before each. They draw over
// the sky, with its camera, what belongs to the planet: they hold from any place the camera passes through.

namespace orbital_drop_shaders {

// What they share: a ray of the sky's camera.
inline const char* RAY_GLSL = R"(
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan;
uniform float uK;
vec3 rayDir(vec2 uv) { return normalize(uLook + uCamR * (uv.x * 2.0 - 1.0) * uTan.x + uCamU * (uv.y * 2.0 - 1.0) * uTan.y); }
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
)";

// ---------------------------------------------------------------- ICE RINGS: the ring's sheet, far off
inline const char* SHEET_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uE, uN, uSun, uSunC, uIceC, uAmb;  // the eye from the planet's center (planet radii), the ring's plane
uniform float uCome;  // the sunlight coming over the ice, from afar to us (0 .. 1)
uniform float uOut;   // how far out it reaches (planet radii): it spreads from the planet as we come
// how thick the ring is at r planet radii: ringlets of every width, two clear gaps
float dens(float r, float w) {
    if (r < 1.12 || r > 2.75) return 0.0;
    float v = 0.0, a = 0.5, f = 9.0;
    for (int i = 0; i < 7; i++) {
        v += a * mix(vnoise(vec2(r * f, float(i) * 7.3)), 0.5, smoothstep(0.15, 0.6, w * f));
        f *= 2.35; a *= 0.68;
    }
    v = smoothstep(0.42, 1.05, v) * 1.25 + 0.05;
    v *= smoothstep(1.12, 1.22, r) * (1.0 - smoothstep(2.6, 2.75, r));
    v *= 1.0 - smoothstep(uOut - 0.25, uOut, r);
    v *= smoothstep(0.012, 0.022, abs(r - 2.02)) * smoothstep(0.004, 0.01, abs(r - 2.33));
    return v;
}
void main() {
    vec3 d = rayDir(vUv);
    float h = dot(uE, uN), dn = dot(d, uN);
    frag = vec4(0.0);
    float t = -h / (abs(dn) < 1e-6 ? 1e-6 : dn);
    if (t <= 0.0) return;
    float b = dot(uE, d), disc = b * b - dot(uE, uE) + 1.0;
    if (disc > 0.0 && b < 0.0 && -b - sqrt(disc) < t) return;
    vec3 p = uE + d * t;
    float r = length(p);
    float w = fwidth(r);
    float k = dens(r, w);
    if (k <= 0.0) return;
    // grazing, one looks through more of it
    float tau = k * 1.1 / max(abs(dn), 0.05);
    float a = 1.0 - exp(-tau);
    // the sun: on its lit face the ice sends it back, on the other it glows through where it is thin
    float lit = sign(h) == sign(dot(uSun, uN)) ? 1.0 : 0.0;
    float mu = max(abs(dot(uSun, uN)), 0.15);
    float fw = pow(max(dot(d, uSun), 0.0), 8.0);
    float L = mix(0.32 * exp(-k * 1.2) + 0.1, 0.62, lit) + fw * 1.4;
    // the planet's shadow across it
    float bs = dot(p, uSun);
    float sh = bs < 0.0 ? smoothstep(0.97, 1.03, length(p - uSun * bs)) : 1.0;
    vec3 tone = mix(uIceC, uIceC * vec3(1.06, 0.95, 0.86), vnoise(vec2(r * 14.0, 3.0)) * 0.8);
    float o = 0.6 * exp(-t / 0.35);
    float f = smoothstep(o, o + 0.4, uCome), come = mix(0.50, 1.12, f) + 5.0 * f * (1.0 - f); // (a crest of light, passing)
    vec3 c = tone * (uSunC * L * sh * (0.75 + 0.45 * k) * come + uAmb);
    a *= (0.06 + 0.94 * smoothstep(0.12, 1.1, t)) * uK;
    frag = vec4(c * a, a);
}
)";
// its boulders, near: a rough ball each, drifting past the eye
inline const char* ICE_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 iP;    // its place in the field (0..1), its size
layout(location = 2) in vec4 iQ;    // its axis' seeds, its turn
uniform mat4 uVP;
uniform vec3 uR, uN, uF;            // the field's axes: across, up from the ring's plane, ahead
uniform vec3 uBox, uShift;          // its half width, thickness and depth; how far it has gone by
uniform float uAway;                // how far ahead the whole field still is
uniform float uUnit, uTime, uK, uKick;
out vec3 vP, vL;
flat out vec4 vS;
out float vFade, vFar;
uniform float uGap;
out vec3 vNn;
vec3 rough(vec3 n) {
    float lump = 0.62 + 0.75 * vnoise3A(n * 1.6 + iQ.xyz * 40.0) + 0.24 * (vnoise3A(n * 4.1 + iQ.yzx * 40.0) - 0.5);
    return n * lump * vec3(1.0, 0.65 + 0.35 * iQ.y, 0.75 + 0.5 * iQ.z);
}
vec3 turn(vec3 v, vec3 ax, float a) { return v * cos(a) + cross(ax, v) * sin(a) + ax * dot(ax, v) * (1.0 - cos(a)); }
void main() {
    vec3 q = fract(iP.xyz + uShift);
    vec3 c = vec3((q.x * 2.0 - 1.0) * uBox.x, 0.0, q.z * uBox.z + uAway);
    // thickest at the plane
    float y = q.y * 2.0 - 1.0;
    c.y = sign(y) * y * y * uBox.y + uKick;
    float s = iP.w;
    vFar = clamp(1.0 - c.z / 40.0, 0.0, 1.0);
    // the near ones pass wide of the well and of the scores
    float gap = (0.46 * c.z + 0.3) * uGap * (1.0 - smoothstep(13.0, 30.0, c.z)) + s * 1.3;
    c.x += (c.x < 0.0 ? -1.0 : 1.0) * gap;
    vFade = smoothstep(0.0, 1.5, c.z) * (1.0 - smoothstep(uBox.z * 0.7, uBox.z, c.z)) * uK;
    vec3 n = aPos, t1 = normalize(cross(n, abs(n.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0))), t2 = cross(n, t1);
    vec3 l = rough(n), l1 = rough(normalize(n + t1 * 0.12)), l2 = rough(normalize(n + t2 * 0.12));
    vec3 ln = normalize(cross(l1 - l, l2 - l));
    if (dot(ln, n) < 0.0) ln = -ln;
    l *= s * smoothstep(0.0, 0.3, vFade);
    vec3 ax = normalize(iQ.xyz - 0.5);
    float an = iQ.w * TAU + uTime * (0.25 + 0.9 * iQ.x) / (0.4 + s);
    l = turn(l, ax, an);
    ln = turn(ln, ax, an);
    vNn = uR * ln.x + uN * ln.y + uF * ln.z;
    vec3 w = (uR * (c.x + l.x) + uN * (c.y + l.y) + uF * (c.z + l.z)) * uUnit;
    vP = w;
    vL = n;
    vS = iQ;
    gl_Position = uVP * vec4(w, 1.0);
}
)";
inline const char* ICE_FS = R"(#version 330 core
in vec3 vP, vL, vNn;
flat in vec4 vS;
in float vFade, vFar;
out vec4 frag;
uniform float uCome;
uniform vec3 uSun, uSunC, uIceC, uFillC, uFillDir;
void main() {
    vec3 V = normalize(-vP), N = normalize(vNn);
    vec3 q = vL + vS.xyz * 30.0;
    // broken ice: fractured faces, pits, frost
    vec3 b1 = vec3(vnoise3(q * 5.0), vnoise3(q * 5.0 + 9.1), vnoise3(q * 5.0 + 17.3)) - 0.5;
    vec3 b2 = vec3(vnoise3(q * 14.0), vnoise3(q * 14.0 + 9.1), vnoise3(q * 14.0 + 17.3)) - 0.5;
    vec3 b3 = vec3(vnoise3(q * 41.0), vnoise3(q * 41.0 + 9.1), vnoise3(q * 41.0 + 17.3)) - 0.5;
    N = normalize(N + b1 * 0.9 + b2 * 0.75 + b3 * 0.45);
    float pit = smoothstep(0.62, 0.35, vnoise3(q * 3.1 + 4.0) * 0.7 + (b2.x + 0.5) * 0.3);
    float dirt = smoothstep(0.5, 0.75, vnoise3(q * 2.3 + 11.0));
    vec3 alb = uIceC * mix(0.42, 0.9, pit) * mix(vec3(1.0), vec3(0.70, 0.68, 0.70), dirt * (0.3 + 0.6 * vS.x));
    float nl = dot(N, uSun);
    vec3 c = alb * uSunC * max(nl, 0.0);
    c += uIceC * uIceC * vec3(0.35, 0.65, 1.0) * uSunC * (0.05 + 0.10 * clamp(0.6 + nl, 0.0, 1.0)); // (light within)
    // light through the ice at its edges, a glint off a facet
    float edge = pow(1.0 - max(dot(normalize(vNn), V), 0.0), 2.5);
    c += uIceC * uSunC * edge * (0.12 + 0.9 * pow(max(dot(-V, uSun), 0.0), 3.0));
    c += uSunC * pow(max(dot(N, normalize(uSun + V)), 0.0), 90.0) * 2.0 * step(0.0, nl);
    c += alb * uFillC * (0.35 + 0.65 * max(dot(N, uFillDir), 0.0));
    float f = smoothstep(0.6 * vFar, 0.6 * vFar + 0.4, uCome);
    c *= mix(0.50, 1.12, f) + 3.0 * f * (1.0 - f);
    frag = vec4(min(c, vec3(8.0)), 1.0);
}
)";

// ---------------------------------------------------------------- EYE OF THE STORM: a hurricane on the planet
inline const char* STORM_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uO, uX, uY, uZ;      // the eye from the planet's center (in the storm's units), the storm's axes (uY: up)
uniform float uRs, uPix;          // the planet's radius (the same units), a pixel (radians)
uniform vec3 uSun, uSunC, uAmb, uCloudC, uDeepC, uSea, uSeaHi, uBoltC, uAir;
uniform float uSpin;
uniform vec4 uBolt[4];            // a flash: its place (x, z), its strength, its reach
const float TOP = 0.62;
float nz(vec3 p) { return vnoise3W(p); }
// a point -> over the storm's ground: across, up, along
vec3 loc(vec3 P) { float l = length(P); return vec3(P.x / l * uRs, l - uRs, P.z / l * uRs); }
// the cloud tops' height: the eye clear, its wall flaring outward, arms winding down from it, thinning out at its rim
float height(vec2 p, float fine) {
    float r = length(p);
    if (r > 5.4) return 0.0;
    float w = smoothstep(0.84, 1.5, r + 0.10 * (nz(vec3(rot(uSpin * 1.1) * p * 5.0, 9.0)) - 0.5) * (1.0 - smoothstep(1.0, 1.6, r)));
    if (w <= 0.0) return 0.0;
    float lr = log(max(r, 0.05));
    vec2 q = rot(uSpin / (0.55 + 0.1575 * r * r + 0.25 * r)) * p / max(r, 1e-4); // (faster within)
    q = rot(-lr * 2.1) * q;
    float arms = nz(vec3(q * 2.3, lr * 1.3 + 3.0)) * 0.6 + nz(vec3(q * 6.5, lr * 3.4)) * 0.4;
    float wall = exp(-sq((r - 1.32) / 0.42));
    float rim = smoothstep(2.6, 5.2, r + (arms - 0.5) * 1.4);
    float body = smoothstep(0.30 + 0.34 * rim, 0.78 + 0.2 * rim, arms) * (1.0 - wall) + wall * (0.82 + 0.22 * arms);
    float h = w * TOP * mix(0.16 * (1.0 - rim) + 0.62 * body, 1.0, wall * 0.6);
    h *= (1.0 - 0.35 * smoothstep(1.4, 4.5, r)) * (1.0 - rim);
    if (fine > 0.0) {
        vec2 s = rot(uSpin / (0.55 + 0.1575 * r * r + 0.25 * r)) * p;
        float b1 = abs(nz(vec3(s * 7.0, 1.0)) * 2.0 - 1.0), b2 = abs(nz(vec3(s * 16.0, 4.0)) * 2.0 - 1.0), b3 = abs(nz(vec3(s * 37.0, 7.0)) * 2.0 - 1.0);
        float d = nz(vec3(q * 12.0, lr * 10.0)) * 0.26 + b1 * 0.20 + nz(vec3(s * 9.0, 6.0)) * 0.16 + b2 * 0.18 + b3 * 0.09 + nz(vec3(s * 80.0, 2.0)) * 0.04 + 0.19;
        h += (d - 0.55) * (0.10 + 0.10 * wall) * w * (1.0 - rim) * fine * smoothstep(0.0, 0.05, h);
    }
    return max(h, 0.0);
}
void main() {
    frag = vec4(0.0);
    vec3 dw = rayDir(vUv);
    vec3 d = vec3(dot(dw, uX), dot(dw, uY), dot(dw, uZ));
    // through the shell the clouds stand in
    float b = dot(uO, d), oo = dot(uO, uO);
    float D1 = b * b - oo + sq(uRs + TOP * 1.12);
    if (D1 <= 0.0 || b >= 0.0) return;
    float t0 = max(-b - sqrt(D1), 0.0), t1 = -b + sqrt(D1);
    float D0 = b * b - oo + uRs * uRs;
    bool ground = D0 > 0.0;
    if (ground) t1 = -b - sqrt(D0);
    vec3 A = uO + d * t0, B = uO + d * t1;
    if (max(A.y, B.y) < 0.0) return;
    vec2 a2 = loc(A).xz, b2 = loc(B).xz, ab = b2 - a2;
    float near = length(a2 + ab * clamp(-dot(a2, ab) / max(dot(ab, ab), 1e-6), 0.0, 1.0));
    if (near > 5.4) return;                       // (it passes wide of the storm)
    float st = (t1 - t0) / 40.0, t = t0;
    float fine = 1.0 - smoothstep(0.02, 0.08, t0 * uPix);
    vec3 p = loc(A);
    bool hit = false;
    for (int i = 0; i < 41; i++) {
        p = loc(uO + d * t);
        float hp = height(p.xz, fine);
        if (hp > 0.012 && p.y < hp) { hit = true; break; }
        t += st;
    }
    if (hit) {
        float a = max(t - st, t0), e = t;
        for (int i = 0; i < 5; i++) { float m = 0.5 * (a + e); p = loc(uO + d * m); if (p.y < height(p.xz, fine)) e = m; else a = m; }
        t = e;
        p = loc(uO + d * t);
    } else {
        if (!ground) return;
        p = loc(B);
    }
    float r = length(p.xz);
    // the flashes within the clouds, a broad glow
    float fl = 0.0;
    for (int i = 0; i < 4; i++) {
        float dd = length(p.xz - uBolt[i].xy) / uBolt[i].w;
        fl += uBolt[i].z * (exp(-dd * dd) + 0.2 * exp(-dd * 1.6));
    }
    // the clouds' shadow: toward the sun, a few steps
    float occ = 0.0;
    for (int i = 1; i <= 6; i++) {
        float s = 0.045 * float(i * i) * 0.45 + 0.03;
        vec3 q = p + uSun * s;
        occ = max(occ, (height(q.xz, i < 4 ? fine : 0.0) - q.y) / (0.05 + 0.10 * s));
    }
    float lit = 1.0 - clamp(occ, 0.0, 1.0);
    vec3 c;
    float al;
    if (hit) {
        const float e = 0.018;
        float hx = height(p.xz + vec2(e, 0.0), fine) - height(p.xz - vec2(e, 0.0), fine);
        float hz = height(p.xz + vec2(0.0, e), fine) - height(p.xz - vec2(0.0, e), fine);
        vec3 N = normalize(vec3(-hx, 2.0 * e, -hz));
        float tall = clamp(p.y / TOP, 0.0, 1.0), nl = max(dot(N, uSun), 0.0);
        float out1 = smoothstep(2.2, 4.4, r);         // (its low outer arms as pale as its crown)
        c = mix(uDeepC, uCloudC, max(0.08 + 0.92 * smoothstep(0.1, 0.95, tall), out1 * 0.85))
            * (uSunC * (nl * 0.92 + 0.12) * mix(0.20, 1.0, lit) + uAmb * (0.25 + 0.75 * max(tall, out1)) * (0.6 + 0.4 * N.y));
        c += uBoltC * fl * (0.25 + 1.1 * (1.0 - tall) + 0.35 * N.y) * (0.35 + 1.3 * sq(nz(vec3(p.xz * 5.0, uSpin * 2.0))));
        al = smoothstep(0.02, 0.10, p.y);
    } else {
        // the sea far down in the eye, its swell turning with the storm
        vec2 s = rot(uSpin * 0.9) * p.xz;
        float lr = log(max(r, 0.03));
        vec2 q = rot(-lr * 1.6) * (s / max(r, 1e-3));
        float sw = nz(vec3(q * 14.0, lr * 16.0)) * 0.6 + nz(vec3(s * 60.0, 0.0)) * 0.4;
        c = mix(uSea, uSeaHi, smoothstep(0.35, 0.8, sw) * 0.5) * (0.35 + 0.65 * lit);
        float low = smoothstep(0.55, 0.78, nz(vec3(q * 5.0, lr * 4.0)) * 0.7 + nz(vec3(s * 14.0, 3.0)) * 0.3) * smoothstep(0.12, 0.5, r);
        c = mix(c, uCloudC * (uSunC * 0.45 * lit + uAmb), low * 0.4);
        c += uBoltC * fl * 0.10;
        al = 1.0 - smoothstep(1.3, 2.2, r);
    }
    // the air over it, toward the limb
    float mu = max(-d.y * (uRs / length(uO)) + 0.0, 0.0);
    float rm = pow(1.0 - clamp(dot(normalize(uO + d * t), -d), 0.0, 1.0), 3.0);
    c = c * (1.0 - 0.45 * rm) + uAir * 0.5 * rm * rm;
    al *= uK;
    frag = vec4(max(c, 0.0) * al, al);
}
)";

// ---------------------------------------------------------------- RING OF DAWN: the air round the planet, lit from behind it
inline const char* DAWN_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uNad, uNx, uNy;      // toward the planet's center, two axes across
uniform float uRim, uSunA, uSun;  // the rim's angle, where the sun stands round it, how far out from behind it is
uniform float uBreath;
uniform vec3 uGold, uRed, uBlue;
void main() {
    vec3 d = rayDir(vUv);
    float x = acos(clamp(dot(d, uNad), -1.0, 1.0)) / uRim - 1.0;
    vec2 e = normalize(vec2(dot(d, uNx), dot(d, uNy)) + 1e-6);
    float da = acos(clamp(dot(e, vec2(cos(uSunA), sin(uSunA))), -1.0, 1.0));
    float near = exp(-sq(da / 0.55)), mid = exp(-sq(da / 1.5));
    float bank = vnoise(e * 9.0 + 3.0) * 0.6 + vnoise(e * 31.0) * 0.4;   // banks of cloud and clear air along the rim
    float I = (0.42 + 0.75 * mid + 1.5 * near * (0.55 + 0.45 * uSun)) * uBreath;
    vec3 col = mix(uBlue, uRed, clamp(mid * 1.2, 0.0, 1.0));
    vec3 hot = mix(uRed, uGold, clamp(near * 1.2 + 0.3 * mid, 0.0, 1.0));
    vec3 c;
    if (x > 0.0) {
        c = hot * exp(-x / 0.0075) * 1.2 * (0.65 + 0.6 * bank) + col * (exp(-x / 0.03) * 0.55 + exp(-x / 0.10) * 0.12);
        // a soft glow past the rim where the sun stands behind it
        c += mix(uRed, uGold, 0.5) * near * exp(-x / 0.30) * 0.16;
    } else {
        // over the night: the air's far side, a little light creeping in over the ground
        c = hot * exp(x / 0.010) * 0.8 + col * (exp(x / 0.045) * 0.30 + exp(x / 0.16) * 0.08);
    }
    frag = vec4(c * I * uK, 0.0);
}
)";
} // namespace orbital_drop_shaders
