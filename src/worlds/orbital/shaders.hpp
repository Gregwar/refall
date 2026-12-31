#pragma once
// ORBITAL STATION's shaders (see orbital.cpp).
//
// SKY_FS ray-traces the planet below (terrain, oceans and their glint, clouds and their shadows, the terminator, the
// cities' lights, an aurora), its atmosphere (the limb seen edge-on in three layers: a hot thin line, white-orange
// toward the sun, red at the terminator; blue by day; a thin green airglow above), the sun, the moon and space. BG_FS lays it under the station at full resolution
// with the stars (measured in screen pixels through the sky projection's Jacobian, as GIANT TREE does). PART_FS lights
// every solid of the station (instanced boxes and parametric cylinders, spheres, tori and bands: white hull panels,
// gold foil, solar cells, radiators, lattice trusses, the forest ring's land), with the sun's shadow map, the
// planet's light from below and its reflection. GLOW_FS draws the lights (lamps, thrusters, sparks); then the bloom,
// COMP_FS's lens flare and grade, the veil behind the well, the pieces (the station's modules, gunmetal and circuits
// of light), the lettering.
// World positions are meters in the station's frame (y away from the planet), drawn relative to the eye.

namespace orbital_shaders {

inline const char* COMMON_GLSL = R"(
const float PI = 3.14159265;
const float TAU = 6.2831853;
float sq(float x) { return x * x; }
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 hash2(vec2 p) { return vec2(hash(p), hash(p + 19.19)); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = mat2(0.8, -0.6, 0.6, 0.8) * p * 2.03 + 1.7; a *= 0.5; }
    return s / 0.9375;
}
float hash3(vec3 p) { p = fract(p * 0.1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
float vnoise3A(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = mix(hash3(i), hash3(i + vec3(1, 0, 0)), f.x), b = mix(hash3(i + vec3(0, 1, 0)), hash3(i + vec3(1, 1, 0)), f.x);
    float c = mix(hash3(i + vec3(0, 0, 1)), hash3(i + vec3(1, 0, 1)), f.x), d = mix(hash3(i + vec3(0, 1, 1)), hash3(i + vec3(1, 1, 1)), f.x);
    return mix(mix(a, b, f.y), mix(c, d, f.y), f.z);
}
#ifdef NOISE3_TEX
// (the planet's: its lattice's hashes baked, NOISE3_BAKE_FS, the cells -N/2..N/2-1 as they are, the rest repeating
// them; one fetch, the hardware's trilinear filter at the smoothed fraction, for the eight hashes and their mix.
// vnoise3W takes the repeated cells too: for grain, whose pattern doesn't show; vnoise3 works out the cells past the
// lattice: for the shapes, the coasts' and the clouds')
uniform highp sampler3D uNoise3;
float vnoise3W(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return textureLod(uNoise3, (i + f + 0.5) * (1.0 / NOISE3_N), 0.0).r;
}
float vnoise3(vec3 p) {
    if (any(greaterThan(abs(floor(p) + 0.5), vec3(NOISE3_N * 0.5 - 1.0)))) return vnoise3A(p);
    return vnoise3W(p);
}
#else
float vnoise3(vec3 p) { return vnoise3A(p); }
float vnoise3W(vec3 p) { return vnoise3A(p); }
#endif
float fbm3(vec3 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise3(p); p = p * 2.07 + vec3(1.7, 9.2, 3.1); a *= 0.5; }
    return s / 0.9375;
}
)";

// the planet's noise lattice (NOISE3_TEX), a slice z of it: hash3 of each cell, -N/2..N/2-1 on each axis
inline const char* NOISE3_BAKE_FS = R"(#version 330 core
out vec4 frag;
uniform float uZ;
void main() {
    vec3 i = vec3(floor(gl_FragCoord.xy), uZ);
    i -= NOISE3_N * step(NOISE3_N * 0.5, i);
    frag = vec4(hash3(i), 0.0, 0.0, 1.0);
}
)";

// ---------------------------------------------------------------- the planet, its atmosphere, space (reduced res)
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan;
uniform float uPix;            // radians per pixel of this target
uniform vec3 uEyeP;            // the camera relative to the planet's center (meters)
uniform float uAlt, uR;
uniform vec3 uSunDir, uSunC, uSunGlow;
uniform vec3 uLitDir;          // the light on the planet (at dawn a little farther round than the sun seen: the lit
                               // crescent along the limb on the sun's side, the night across the rest)
uniform float uSunSize, uSunVis;
uniform vec3 uSpaceC, uMilkyC;
uniform float uMilky;
uniform mat3 uPlanetRot, uCloudRot;
uniform float uType;           // 0 an earth, 1 a desert world
uniform vec3 uOcean, uShallow, uLand, uLand2, uDesert, uIce, uCloudC, uCityC, uAtmoDay, uAtmoTwi, uAirglow;
uniform float uClouds, uCity, uAurora, uGlow, uNightLift, uHaze, uWrap;
uniform vec3 uAurora1, uAurora2;
uniform vec3 uMoonDir;
uniform float uMoonSize;
uniform float uTime, uBridge, uDyson;
uniform vec3 uBridgeCol;
vec3 rayDir(vec2 uv) { return normalize(uLook + uCamR * (uv.x * 2.0 - 1.0) * uTan.x + uCamU * (uv.y * 2.0 - 1.0) * uTan.y); }

// a fractal whose octaves fade out as they shrink under a few pixels (wl: the first octave's wavelength, meters)
float fbmD(vec3 p, float foot, float wl, int oct) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 12; i++) {
        if (i >= oct) break;
        float k = smoothstep(1.2 * foot, 3.0 * foot, wl);
        if (k <= 0.0) break;
        // (an octave whose cells span more than some 100 pixels worked out exactly: the lattice's filtered fetch
        // weighs in 1/256ths of a cell, steps that showed as stairs along the coasts close up)
        s += a * ((wl > 100.0 * foot ? vnoise3A(p) : vnoise3(p)) - 0.5) * k;
        p = p * 2.03 + vec3(1.7, 9.2, 3.1);
        a *= i < 3 ? 0.5 : 0.58;
        wl *= 0.4926;
    }
    return s;
}
// (the same, for grain: vnoise3W)
float fbmDW(vec3 p, float foot, float wl, int oct) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 12; i++) {
        if (i >= oct) break;
        float k = smoothstep(1.2 * foot, 3.0 * foot, wl);
        if (k <= 0.0) break;
        s += a * (vnoise3W(p) - 0.5) * k;
        p = p * 2.03 + vec3(1.7, 9.2, 3.1);
        a *= i < 3 ? 0.5 : 0.58;
        wl *= 0.4926;
    }
    return s;
}
float ridges(vec3 p, float foot, float wl) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 5; i++) {
        float k = smoothstep(2.0 * foot, 5.0 * foot, wl);
        if (k <= 0.0) break;
        float n = 1.0 - abs(vnoise3(p) * 2.0 - 1.0);
        s += a * n * n * k;
        p = p * 2.1 + vec3(3.1, 1.7, 5.3);
        a *= 0.55;
        wl *= 0.476;
    }
    return s;
}
// the land's height (0.5 the shore) at a surface direction, its detail by the pixel's footprint
float terrain(vec3 s, float foot) {
    return 0.5 + fbmD(s * 2.8 + 3.1, foot, 1.4e7, 12) * 1.25 - 0.01;
}
// craters: a bowl, a bright rim, one per cell where there is one (two scales)
float craters(vec3 s, float foot) {
    float v = 0.0;
    float freq = 60.0;
    for (int i = 0; i < 3; i++) {
        float wl = 4.0e7 / freq;
        float k = smoothstep(3.0 * foot, 9.0 * foot, wl);
        if (k <= 0.0) break;
        vec3 p = s * freq + float(i) * 17.0;
        vec3 c = floor(p);
        vec3 o = vec3(hash3(c), hash3(c + 3.1), hash3(c + 7.7)) * 0.5 + 0.25;
        float r = length(fract(p) - o);
        float R = 0.08 + 0.17 * hash3(c + 1.3);
        float on = step(0.45, hash3(c + 5.9));
        float bowl = smoothstep(R, R * 0.6, r);
        float rim = exp(-sq((r - R) / (R * 0.18)));
        v += (rim * 0.5 - bowl * 0.35) * on * k;
        freq *= 2.7;
    }
    return v;
}
float clouds(vec3 c, float foot, bool detail) {
    vec3 q = c * 2.4;
    vec3 w = vec3(fbm3(q + 1.7), fbm3(q + 9.2), fbm3(q + 5.3));
    float v = fbm3(c * 3.6 + w * 1.8);
    // bands: the tropics clearer, the storm belts fuller
    float lat = abs(c.y);
    v += 0.07 * sin(lat * 9.0) - 0.02;
    if (detail) v += fbmD(c * 14.0 + w * 3.0, foot, 2.8e6, 10) * 0.6;
    return v;
}
void main() {
    vec3 d = rayDir(vUv);
    vec3 E = uEyeP;
    float b = dot(E, d);
    float c0 = uAlt * (uAlt + 2.0 * uR);
    float disc = b * b - c0;
    vec3 col;
    float stars = 0.0;
    float sd = dot(d, uSunDir);
    bool hit = disc > 0.0 && b < 0.0;
    float tHit = hit ? c0 / (-b + sqrt(disc)) : 1e30;
    if (hit) {
        vec3 p = E + d * tHit;
        vec3 n = normalize(p);
        float foot = tHit * uPix;
        vec3 s = uPlanetRot * n;
        // (the terminator drawn a little past its true place, uWrap: more of the dawn's crescent lit)
        float ndl = dot(n, uLitDir) + uWrap;
        float day = smoothstep(-0.06, 0.16, ndl);
        float tw = exp(-sq((ndl - 0.02) / 0.11));
        float night = 1.0 - smoothstep(-0.12, 0.04, ndl);
        float h = terrain(s, foot);
        float cw = max(foot / 2.0e6, 0.004);
        float water, ice;
        vec3 alb;
        if (uType < 0.5) {
            water = 1.0 - smoothstep(0.5 - cw, 0.5 + cw, h);
            float lat = abs(s.y);
            float moist = fbm3(s * 2.6 + 11.0) + 0.12 * (1.0 - smoothstep(0.1, 0.25, abs(lat - 0.4))) - 0.1 * smoothstep(0.15, 0.3, abs(lat - 0.28)) * 0.0;
            moist += fbmD(s * 30.0, foot, 1.3e6, 8) * 0.7;
            float rg = ridges(s * 22.0 + 4.0, foot, 1.8e6) * smoothstep(0.5, 0.56, h);
            float dry = smoothstep(0.47, 0.37, moist) * smoothstep(0.08, 0.2, lat) * smoothstep(0.62, 0.45, lat);
            vec3 forest = uLand, grass = mix(uLand, uLand2, 0.45) * vec3(1.05, 1.08, 0.85), savanna = uLand2;
            vec3 land = mix(savanna, grass, smoothstep(0.42, 0.52, moist));
            land = mix(land, forest, smoothstep(0.55, 0.66, moist));
            land = mix(land, uDesert * (0.9 + 0.2 * fbmDW(s * 200.0, foot, 2.e5, 6)), dry);
            land = mix(land, vec3(0.32, 0.3, 0.24), smoothstep(0.62, 0.74, lat) * (1.0 - smoothstep(0.78, 0.84, lat)));
            land = mix(land, vec3(0.36, 0.32, 0.28), smoothstep(0.3, 0.7, rg) * 0.7 * smoothstep(0.5, 0.62, fbm3(s * 3.0 + 20.0)));
            land *= 0.72 + 0.56 * (fbmDW(s * 400.0 + 2.0, foot, 1.e5, 8) + 0.5);
            ice = smoothstep(0.82, 0.87, lat + 0.06 * fbm3(s * 8.0)) + smoothstep(0.66, 0.85, rg) * 0.85 * (1.0 - dry) * smoothstep(0.58, 0.68, fbm3(s * 3.0 + 20.0));
            vec3 sea = mix(uShallow, uOcean, smoothstep(0.5, 0.44, h));
            alb = mix(land, sea, water);
            alb = mix(alb, uIce, clamp(ice, 0.0, 1.0));
        } else {
            // a desert world: rust plains, dark basaltic maria, pale highlands, canyons, polar caps
            water = 0.0;
            float m = smoothstep(0.47, 0.41, h);
            alb = mix(uLand, uLand2, smoothstep(0.45, 0.62, fbm3(s * 7.0 + 4.0)));
            alb = mix(alb, uOcean, m * 0.8);
            alb = mix(alb, uDesert, smoothstep(0.6, 0.72, h));
            float canyon = smoothstep(0.03, 0.0, abs(fbm3(s * 6.0 + 2.0) - 0.5)) * smoothstep(0.3, 0.7, fbm3(s * 3.0));
            alb *= 1.0 - 0.45 * canyon;
            alb *= 0.75 + 0.5 * (fbmDW(s * 40.0 + 2.0, foot, 1.0e6, 7) + 0.5);
            alb *= 1.0 + craters(s, foot);
            ice = smoothstep(0.86, 0.9, abs(s.y) + 0.05 * fbm3(s * 9.0));
            alb = mix(alb, uIce, ice);
        }
        // the clouds and their shadows
        vec3 sc = uCloudRot * n;
        float cv = clouds(sc, foot, true);
        float ce = max(0.018, foot / 2.0e5);
        float cl = smoothstep(0.53 - ce, 0.53 + ce * 1.5, cv) * uClouds;
        float cthick = smoothstep(0.53, 0.8, cv);
        // their shadows on the ground: cast along the light, longer as it grazes; their own relief: brighter where
        // they rise toward the light, shaded on their far side
        float graze = 0.006 / clamp(ndl * 3.0 + 0.15, 0.25, 1.0);
        float cvS = clouds(uCloudRot * normalize(n - uLitDir * graze), foot, false);
        float clS = smoothstep(0.5, 0.6, cvS) * uClouds;
        float relief = clamp((cv - cvS) * 6.0, -1.0, 1.0);
        vec3 lightC = uSunC * (pow(max(ndl, 0.0), 0.75) * 1.05 + 0.03 * day); // (a grazing light keeps some strength)
        lightC = mix(lightC, lightC * vec3(1.15, 0.75, 0.55), tw * 0.6);
        col = alb * lightC * (1.0 - 0.55 * clS);
        // the sea's glint: a hot point under the sun and a broad sheen around it, strongest at grazing angles (the
        // dawn's sun just over the limb lays a long road of light on the sea toward it)
        vec3 rf = reflect(d, n);
        float rs = max(dot(rf, uSunDir), 0.0);
        float fres = 0.3 + 0.7 * pow(1.0 - max(dot(n, -d), 0.0), 4.0);
        float gl = pow(rs, 240.0) * 3.0 + pow(rs, 40.0) * 0.45 + pow(rs, 8.0) * 0.08;
        col += uSunGlow * gl * fres * water * (1.0 - cl) * smoothstep(-0.04, 0.08, ndl);
        // the cities by night, under the clouds: populated regions (coasts, belts) with dark land between, each
        // a scatter of cities (bright cores, a soft glow round the big ones) and towns, points of light drawn at
        // least a pixel wide (their light kept: a point under a pixel shrinks in brightness, not in size)
        if (uCity > 0.0) {
            float coast = uType < 0.5 ? exp(-abs(h - 0.5) * 30.0) : 0.3;
            float belt = fbm3(s * 5.0 + 4.0);
            float pop = clamp(smoothstep(0.44, 0.6, belt) + coast * 0.9 * smoothstep(0.32, 0.5, belt), 0.0, 1.0) * (1.0 - water) * (1.0 - ice);
            pop *= smoothstep(0.28, 0.5, fbm3(s * 18.0 + 2.0));
            float city = 0.0;
            if (pop > 0.001) {
                float clump = smoothstep(0.3, 0.75, vnoise3(s * 160.0 + 2.3)) * 1.4;
                for (int L = 0; L < 3; L++) {
                    // cells on the sphere's surface: one light per cell where there is one, set on the surface
                    float N = L == 0 ? 350.0 : L == 1 ? 1100.0 : 3300.0;
                    float dens = L == 0 ? 0.6 : L == 1 ? 0.55 : 0.5;
                    vec3 q = s * N, cc = floor(q), f = q - cc;
                    float hh = hash3(cc + 3.7);
                    if (hh < 1.0 - dens) continue;
                    vec3 o = vec3(hash3(cc), hash3(cc + 1.9), hash3(cc + 5.3)) * 0.5 + 0.25;
                    o -= s * dot(o - f, s);
                    vec3 dv = f - o;
                    float d2 = dot(dv, dv);
                    float fc = foot / uR * N;                     // the pixel's footprint in cells
                    float rad = L == 0 ? 0.05 : L == 1 ? 0.07 : 0.1;
                    float r = max(rad, fc * 0.7);
                    float bri = (0.35 + 0.65 * pow(hash3(cc + 8.1), 3.0)) * (L == 0 ? 5.0 : L == 1 ? 2.0 : 1.0);
                    // the towns gather round the cities (dark country between the clusters)
                    if (L > 0) bri *= clump;
                    city += exp(-d2 / (r * r)) * sq(rad / r) * bri;
                    // the big ones' glow (their suburbs)
                    if (L == 0) city += (exp(-d2 / 0.012) * 0.25 + exp(-d2 / 0.05) * 0.06) * bri;
                }
                // the unresolved rest (the finest towns, roads) as a faint glow
                city += 0.04 * smoothstep(0.4, 0.8, vnoise3W(s * 3000.0));
            }
            col += uCityC * mix(vec3(1.0), vec3(1.3, 1.15, 1.0), clamp(city - 1.0, 0.0, 1.0)) * city * pop * night * uCity * (1.0 - 0.65 * cl) * 2.0;
        }
        // the clouds over it all, lit by the sun, pink at the terminator, faintly by the moon at night
        if (cl > 0.0) { // (no cloud here: its light, its texture aren't worked out)
            vec3 cloudLit = uCloudC * (max(ndl, 0.0) * 1.2 + 0.04 * day) + uCloudC * vec3(1.0, 0.5, 0.35) * tw * smoothstep(-0.1, 0.0, ndl) * 0.35 + vec3(0.55, 0.62, 0.8) * uNightLift * 0.09 * night;
            cloudLit *= (0.66 + 0.34 * cthick) * (0.8 + 0.4 * (fbmDW(sc * 80.0 + 5.0, foot, 5.e5, 8) + 0.5));
            // grazing light: the faces turned to it flare, the far sides fall into shade (strongest near the terminator)
            float grz = 1.0 - smoothstep(0.05, 0.5, ndl);
            cloudLit *= 1.0 + relief * grz * day * 0.9;
            col = mix(col, cloudLit, cl * (0.75 + 0.2 * cthick));
        }
        col += (alb * 0.4 + vec3(0.25, 0.3, 0.45)) * uNightLift * 0.03 * night * (1.0 - cl);
        // the air over the surface: blue on the day side, thicker toward the limb
        float mu = max(dot(n, -d), 0.0);
        float rim = pow(1.0 - mu, 3.0);
        vec3 airC = mix(uAtmoTwi, uAtmoDay, smoothstep(-0.02, 0.35, ndl)) * smoothstep(-0.12, 0.08, ndl);
        col = col * (1.0 - 0.35 * rim * day * uHaze) + airC * (0.06 + 0.6 * rim * rim) * uHaze;
        // toward the sun the air lights up over the ground (forward scattering): a warm haze over the lit crescent,
)"
R"(        // hottest under the sun, brightest at the limb
        float fwd = pow(max(sd, 0.0), 6.0);
        col += mix(uAtmoTwi, uSunGlow, 0.6) * fwd * (0.01 + 0.35 * rim) * smoothstep(-0.15, 0.1, ndl) * uHaze * uSunVis;
    } else {
        // space: a deep sky, the Milky Way across it
        col = uSpaceC;
        vec3 mn = normalize(vec3(0.35, 0.55, 0.76));
        float bd = dot(d, mn);
        float band = exp(-sq(bd / 0.22));
        float dust = smoothstep(0.35, 0.7, fbm3(d * 7.0 + 3.0));
        float lane = 1.0 - 0.7 * smoothstep(0.55, 0.75, fbm3(d * 12.0 + 8.0)) * exp(-sq(bd / 0.06));
        col += uMilkyC * band * (0.25 + 0.75 * dust) * lane * uMilky;
        stars = 1.0;
        // the limb: the air seen edge-on over the planet's rim
        float tca = -b;
        if (tca > 0.0) {
            vec3 pt = E + d * tca;
            float hm = length(pt) - uR;
            vec3 nt = normalize(pt);
            float ndl = dot(nt, mix(uLitDir, uSunDir, 0.6)); // (the band lit by the sun seen, as much as the ground's light)
            float dayT = smoothstep(-0.25, 0.25, ndl);
            float twT = exp(-sq((ndl + 0.02) / 0.16));
            // three layers seen edge-on: a thin hot line along the ground, the lower air, the high haze
            float hp = max(hm, 0.0);
            float k0 = exp(-hp / 3500.0), k1 = exp(-hp / 9000.0), k2 = exp(-hp / 32000.0);
            vec3 airC = mix(uAtmoTwi * 1.2, uAtmoDay, smoothstep(-0.05, 0.3, ndl));
            float lit = dayT + twT * 0.8;
            // near the sun the line goes white-orange (its light straight through the air), red toward the terminator
            float near = pow(max(sd, 0.0), 5.0);
            vec3 lineC = mix(mix(uAtmoTwi, airC, 0.5) * 1.3, mix(uSunGlow, vec3(1.0), 0.45) * 2.2, near);
            vec3 limb = lineC * k0 * (lit + near * 0.6) * 1.1;
            limb += airC * (k1 * 1.1 + k2 * 0.4) * lit;
            // forward scattering toward the sun, across the terminator
            limb += uSunGlow * (k2 * 1.2 + k1 * 1.5) * (twT + 0.3 * dayT) * pow(max(sd, 0.0), 16.0);
            // the airglow: a thin green line high over the limb, all round (fainter by day)
            limb += uAirglow * exp(-sq((hm - 95000.0) / 6000.0)) * (1.2 - 0.95 * dayT);
            col += limb * (1.0 + 0.3 * uGlow);
            stars *= 1.0 - clamp(k2 * lit * 2.0, 0.0, 1.0);
        }
    }
    // the aurora: curtains of light over the night side, around the pole's oval
    if (uAurora > 0.0) {
        float Ro = uR + 320000.0;
        float c1 = dot(E, E) - Ro * Ro;
        float dd = b * b - c1;
        if (dd > 0.0) {
            float tq = sqrt(dd);
            float t0 = max(-b - tq, 0.0), t1 = min(-b + tq, tHit);
            if (t1 > t0) {
                vec3 acc = vec3(0.0);
                const int N = 14;
                float dt = (t1 - t0) / float(N);
                for (int i = 0; i < N; i++) {
                    float t = t0 + (float(i) + 0.5) * dt;
                    vec3 P = E + d * t;
                    float r = length(P);
                    float h = r - uR;
                    if (h < 90000.0) continue;
                    vec3 s = uPlanetRot * (P / r);
                    float colat = acos(clamp(s.y, -1.0, 1.0));
                    float lon = atan(s.z, s.x);
                    float wave = 0.05 * sin(lon * 4.0 + uTime * 0.05) + 0.025 * sin(lon * 11.0 - uTime * 0.09);
                    float oval = exp(-sq((colat - 0.42 - wave) / 0.022)) + 0.5 * exp(-sq((colat - 0.47 - wave * 1.3) / 0.012));
)"
R"(                    float rays = pow(vnoise(vec2(lon * 160.0, uTime * 0.2)), 2.0) * 0.8 + 0.2 * vnoise(vec2(lon * 40.0, uTime * 0.1));
                    float prof = smoothstep(90000.0, 110000.0, h) * exp(-(h - 110000.0) / 70000.0);
                    float nightP = 1.0 - smoothstep(-0.1, 0.1, dot(P / r, uLitDir));
                    vec3 ac = mix(uAurora1, uAurora2, smoothstep(120000.0, 260000.0, h));
                    acc += ac * oval * rays * prof * nightP;
                }
                col += acc * dt / 1000000.0 * uAurora;
            }
        }
    }
    // the sun: a white disc, a soft glow (behind the planet, only its glow over the limb)
    {
        float ang = acos(clamp(sd, -1.0, 1.0));
        float dsk = smoothstep(uSunSize * 1.05, uSunSize * 0.95, ang) * (hit ? 0.0 : 1.0);
        float glow = exp(-ang / max(uSunSize * 2.5, 1e-3)) * 0.55 + pow(max(sd, 0.0), 60.0) * 0.07 + pow(max(sd, 0.0), 600.0) * 0.5;
        col += uSunGlow * glow * uSunVis * (hit ? 0.25 : 1.0) * (1.0 + 0.4 * uGlow);
        col = mix(col, uSunC * 6.0, dsk * uSunVis);
        stars *= 1.0 - clamp(glow * 3.0 * uSunVis + dsk, 0.0, 1.0);
        if (uDyson > 0.0 && !hit && sd > 0.9) {
            vec3 bx = normalize(cross(uSunDir, vec3(0.0, 1.0, 0.0)));
            vec3 by = cross(bx, uSunDir);
            vec2 q = vec2(dot(d, bx), dot(d, by)) / uSunSize;
            float acc = 0.0;
            for (int k = 0; k < 4; k++) {
                float tilt = 0.25 + 0.2 * float(k);
                vec2 e = vec2(q.x, q.y / tilt);
                float rr = length(e), R = 3.0 + 2.6 * float(k);
                float a = atan(e.y, e.x) + uTime * (0.02 + 0.01 * float(k)) * (k % 2 == 0 ? 1.0 : -1.0);
                float n = 60.0 + 30.0 * float(k);
                float cell = floor(a / TAU * n);
                float ca = (cell + 0.5) / n * TAU;
                float on = step(0.35, hash(vec2(cell, float(k))));
                vec2 pc = vec2(cos(ca), sin(ca)) * R;
                float dd = length(e - pc);
                acc += exp(-dd * dd / 0.02) * on * (0.6 + 0.4 * sin(uTime * 2.0 + cell));
                acc += exp(-sq((rr - R) / 0.08)) * 0.08;
            }
            col += vec3(1.0, 0.9, 0.72) * acc * uDyson * uSunVis * 1.5;
        }
    }
    // the moon
    if (uMoonSize > 0.0 && !hit) {
        float m = dot(d, uMoonDir);
        float ang = acos(clamp(m, -1.0, 1.0));
        if (ang < uMoonSize * 1.1) {
            vec3 bx = normalize(cross(uMoonDir, vec3(0.0, 1.0, 0.0)));
            vec3 by = cross(bx, uMoonDir);
            vec2 q = vec2(dot(d, bx), dot(d, by)) / sin(uMoonSize);
            float r2 = dot(q, q);
            if (r2 < 1.0) {
                vec3 mn = normalize(bx * q.x + by * q.y - uMoonDir * sqrt(1.0 - r2));
                float mar = smoothstep(0.45, 0.65, fbm3(mn * 2.5 + 5.0));
                vec3 alb = mix(vec3(0.85, 0.85, 0.88), vec3(0.5, 0.5, 0.56), mar);
                float ml = smoothstep(-0.05, 0.1, dot(mn, uSunDir)) * 0.9 + 0.04;
                col = mix(col, alb * ml * 1.3, smoothstep(1.0, 0.96, r2));
                stars = 0.0;
            }
            col += vec3(0.6, 0.65, 0.8) * exp(-ang / (uMoonSize * 1.5)) * 0.05;
        }
    }
    col = mix(col, uBridgeCol, uBridge);
    frag = vec4(col, clamp(stars, 0.0, 1.0) * (1.0 - uBridge));
}
)";

// ---------------------------------------------------------------- the background under the station, with the stars
inline const char* BG_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSky;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan, uRes;
uniform float uTwinkle, uTime, uStars;
uniform vec3 uEyeP;
uniform float uAlt, uR;
uniform mat4 uVP;
uniform vec3 uSLook, uSCamR, uSCamU;  // the station's camera (the sky's own but in a drop)
// the stars' draw, without a sine (an integrated GPU's sine of such large angles repeats: the stars line up in a grid)
float starHash(vec2 p) { vec3 q = fract(p.xyx * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
vec3 rayDir(vec2 uv) { return normalize(uLook + uCamR * (uv.x * 2.0 - 1.0) * uTan.x + uCamU * (uv.y * 2.0 - 1.0) * uTan.y); }
void main() {
    vec4 w = texelFetch(uSky, ivec2(gl_FragCoord.xy), 0);
    {
        // the planet's rim antialiased: the sky drawn one sample a pixel, the ground on one side of it, the air's bright
        // line edge-on on the other, in a staircase; here the rim's place is known (a sphere): a pixel it crosses mixes
        // its own color with its neighbor's across it, by how much of it each side covers
        vec3 d = rayDir(vUv);
        float b = dot(uEyeP, d);
        float hm = length(uEyeP - d * b) - uR;        // the ray's closest pass over the ground (meters, < 0: it hits)
        vec2 g = vec2(dFdx(hm), dFdy(hm));
        float gl = length(g);
        float x = hm / max(gl, 1e-6);                 // the pixel's center from the rim, pixels (> 0: outside)
        if (b < 0.0 && abs(x) < 1.0 && gl > 0.0) {
            vec2 n = g / gl;
            vec4 o = texelFetch(uSky, ivec2(gl_FragCoord.xy + (x > 0.0 ? -n : n)), 0);
            float sky = clamp(0.5 + x, 0.0, 1.0);    // the share of the pixel outside the rim
            w = x > 0.0 ? mix(o, w, sky) : mix(w, o, sky);
        }
    }
    {
        // the planet's depth: what passes behind it is hidden
        vec3 d = rayDir(vUv);
        float b = dot(uEyeP, d);
        float c0 = uAlt * (uAlt + 2.0 * uR);
        float disc = b * b - c0;
        float depth = 1.0;
        if (disc > 0.0 && b < 0.0) {
            float t = c0 / (-b + sqrt(disc));
            vec3 ds = normalize(uSLook + uSCamR * (vUv.x * 2.0 - 1.0) * uTan.x + uSCamU * (vUv.y * 2.0 - 1.0) * uTan.y);
            vec4 cp = uVP * vec4(ds * t, 1.0);
            depth = clamp(cp.z / cp.w * 0.5 + 0.5, 0.0, 1.0);
        }
        gl_FragDepth = depth;
    }
    vec3 c = w.rgb;
    float vis = w.a * uStars;
    if (vis > 0.002) {
        vec3 d = rayDir(vUv);
        // stars fixed on the sky: each pixel looks at its own cell, the star kept off the cell's edges, its glow
        // measured in screen pixels through the projection's Jacobian; a layer whose cells shrink under a few
        // pixels fades out (or the grid aliases into streaks)
        vec3 ad = abs(d);
        vec2 face = ad.x > ad.y && ad.x > ad.z ? d.yz / ad.x + vec2(7.0 * sign(d.x), 0.0)
                  : ad.y > ad.z ? d.xz / ad.y + vec2(0.0, 7.0 * sign(d.y)) : d.xy / ad.z + vec2(3.5 * sign(d.z), 3.5);
        vec2 sp = face * 300.0 * max(uRes.y / 1080.0, 0.5);
        mat2 J = mat2(dFdx(sp), dFdy(sp));
        float det = J[0][0] * J[1][1] - J[1][0] * J[0][1];
        mat2 Ji = abs(det) > 1e-8 ? inverse(J) : mat2(0.0);
        float px = sqrt(abs(det)) + 1e-4;
        vec3 st = vec3(0.0);
        for (int L = 0; L < 3; L++) {
            float cell = L == 0 ? 1.0 : L == 1 ? 3.1 : 9.7;
            float fade = smoothstep(4.0, 7.0, cell / px);
            if (fade <= 0.0) continue;
            vec2 g = floor(sp / cell);
            float rr = starHash(g + float(L) * 31.0);
            if (rr < (L == 0 ? 0.06 : L == 1 ? 0.08 : 0.1)) {
                vec2 o = (g + 0.25 + 0.5 * vec2(starHash(g + 3.1), starHash(g + 22.29))) * cell;
                vec2 dd = Ji * (sp - o);
                float b = pow(starHash(g + 7.7), 2.2);
                float rad = (L == 0 ? 0.6 : 1.0) + 0.5 * b;
                float tw = 1.0 + uTwinkle * sin(uTime * (1.2 + 3.0 * starHash(g + 1.3)) + rr * 80.0);
                vec3 tint = mix(vec3(0.7, 0.85, 1.0), vec3(1.0, 0.88, 0.7), starHash(g + 9.1));
                st += tint * exp(-dot(dd, dd) / (rad * rad)) * b * max(tw, 0.0) * (L == 0 ? 0.6 : 1.3) * fade;
            }
        }
        c += st * vis;
    }
    frag = vec4(c, 1.0);
}
)";

// ---------------------------------------------------------------- the station's solids
// One instance: center + shape, axis X + material, axis Y + p0, axis Z + p1, color + seed, (p2, p3, glow, -).
// Shapes: 0 box (its own mesh), 1 cylinder (p0: the top's radius scale, p1 < 0: open), 2 sphere, 3 torus arc (X/Z:
// the ring, Y: the tube radius, p0/p1: the arc's start and length), 5 band arc (an open cylinder of radius |X|, half
// width |Y|, p0/p1 the arc, p2 its rim walls' height).
inline const char* PART_HEAD = R"(
#ifdef FIRST
invariant gl_Position;
#endif
layout(location = 1) in vec4 iA;
layout(location = 2) in vec4 iX;
layout(location = 3) in vec4 iY;
layout(location = 4) in vec4 iZ;
layout(location = 5) in vec4 iC;
layout(location = 6) in vec4 iE;
uniform mat4 uVP;
uniform vec3 uEye;
out vec3 vP, vN;
out vec2 vUV;
out vec3 vLoc;
flat out vec4 vMat;   // material, p0, p1, p2
flat out vec4 vCol;
flat out vec4 vExt;   // glow, size u, size v, face/region
)";

inline const char* BOX_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 7) in vec3 aNrm;
void main() {
    vec3 X = iX.xyz, Y = iY.xyz, Z = iZ.xyz;
    vec3 hs = vec3(length(X), length(Y), length(Z));
    vec3 ux = X / max(hs.x, 1e-9), uy = Y / max(hs.y, 1e-9), uz = Z / max(hs.z, 1e-9);
    vec3 P = iA.xyz + X * aPos.x + Y * aPos.y + Z * aPos.z;
    vP = P;
    vN = ux * aNrm.x + uy * aNrm.y + uz * aNrm.z;
    vLoc = aPos * hs;
    float face;
    vec2 sz;
    if (abs(aNrm.x) > 0.5) { vUV = vec2(aPos.z * hs.z, aPos.y * hs.y); sz = hs.zy; face = 0.0; }
    else if (abs(aNrm.y) > 0.5) { vUV = vec2(aPos.x * hs.x, aPos.z * hs.z); sz = hs.xz; face = 1.0 + (aNrm.y > 0.0 ? 0.0 : 0.5); }
    else { vUV = vec2(aPos.x * hs.x, aPos.y * hs.y); sz = hs.xy; face = 2.0; }
    vMat = vec4(iX.w, iY.w, iZ.w, iE.y);
    vCol = iC;
    vExt = vec4(iE.z, sz, face);
    gl_Position = uVP * vec4(P - uEye, 1.0);
}
)";

inline const char* PARAM_VS = R"(#version 330 core
layout(location = 0) in vec3 aPar;   // u around (0..1), t along the region (0..1), region (0 cap, 1 side, 2 cap)
void main() {
    int shape = int(iA.w + 0.5);
    vec3 X = iX.xyz, Y = iY.xyz, Z = iZ.xyz;
    float lx = length(X), ly = length(Y), lz = length(Z);
    vec3 ux = X / max(lx, 1e-9), uy = Y / max(ly, 1e-9), uz = Z / max(lz, 1e-9);
    float u = aPar.x, t = aPar.y;
    int reg = int(aPar.z + 0.5);
    vec3 pl = vec3(0.0), nl = vec3(0.0, 1.0, 0.0);
    vec3 P, N;
    vec2 uv = vec2(0.0);
    vec2 sz = vec2(1.0);
    float region = float(reg);
    if (shape == 1) {
        float a = u * TAU;
        vec2 cs = vec2(cos(a), sin(a));
        float top = iY.w;
        bool open = iZ.w < 0.0;
        if (reg == 1) {
            float y = t * 2.0 - 1.0;
            float r = mix(1.0, top, t);
            pl = vec3(cs.x * r, y, cs.y * r);
            nl = normalize(vec3(cs.x / lx, -(top - 1.0) * 0.5 / ly, cs.y / lz));
            P = iA.xyz + ux * pl.x * lx + uy * pl.y * ly + uz * pl.z * lz;
            N = normalize(ux * nl.x + uy * nl.y + uz * nl.z);
            float rm = 0.5 * (lx + lz) * mix(1.0, top, 0.5);
            uv = vec2(u * TAU * rm, y * ly);
            sz = vec2(PI * rm, ly);
        } else {
            float y = reg == 0 ? -1.0 : 1.0;
            float r = (reg == 0 ? 1.0 : top) * (open ? 1.0 : t);
            pl = vec3(cs.x * r, y, cs.y * r);
            P = iA.xyz + ux * pl.x * lx + uy * pl.y * ly + uz * pl.z * lz;
            N = uy * y;
            uv = vec2(cs.x * r * lx, cs.y * r * lz);
            sz = vec2(lx, lz);
        }
    } else if (shape == 2) {
        float a = u * TAU;
        float lat = (reg == 1 ? t * 2.0 - 1.0 : (reg == 0 ? -1.0 : 1.0)) * PI * 0.5;
        pl = vec3(cos(lat) * cos(a), sin(lat), cos(lat) * sin(a));
        P = iA.xyz + ux * pl.x * lx + uy * pl.y * ly + uz * pl.z * lz;
        N = normalize(ux * pl.x / lx + uy * pl.y / ly + uz * pl.z / lz);
        uv = vec2(u * TAU * lx, lat * ly);
        sz = vec2(PI * lx, PI * 0.5 * ly);
    } else if (shape == 3) {
        float R = lx, r = ly;
        float a0 = iY.w, al = iZ.w;
        if (reg == 1) {
            float a = a0 + u * al, bb = t * TAU;
            vec3 e = ux * cos(a) + uz * sin(a);
            N = e * cos(bb) + uy * sin(bb);
            P = iA.xyz + e * R + N * r;
            uv = vec2(u * al * R, (t - 0.5) * TAU * r);
            sz = vec2(al * R * 0.5, PI * r);
        } else {
            float a = reg == 0 ? a0 : a0 + al;
            vec3 e = ux * cos(a) + uz * sin(a);
            vec3 tg = -ux * sin(a) + uz * cos(a);
            float bb = u * TAU;
            P = iA.xyz + e * R + (e * cos(bb) + uy * sin(bb)) * r * t;
            N = tg * (reg == 0 ? -1.0 : 1.0);
            uv = vec2(cos(bb), sin(bb)) * r * t;
            sz = vec2(r);
        }
    } else {
        // band: an open cylinder arc, its rim walls at the caps
        float R = lx, hw = ly;
        float a0 = iY.w, al = iZ.w;
        float a = a0 + u * al;
        vec3 e = ux * cos(a) + uz * sin(a);
        pl = vec3(a, R, 0.0); // (the ring's own angle and radius: its land one pattern round it, across the arcs)
        if (reg == 1) {
            float y = t * 2.0 - 1.0;
            P = iA.xyz + e * R + uy * (y * hw);
            N = e;
            uv = vec2(u * al * R, y * hw);
            sz = vec2(al * R * 0.5, hw);
        } else {
            float y = reg == 0 ? -1.0 : 1.0;
            float wh = iE.x;
            P = iA.xyz + e * (R - wh * t) + uy * (y * hw);
            N = uy * y;
            uv = vec2(u * al * R, t * wh);
            sz = vec2(al * R * 0.5, wh);
        }
    }
    vP = P;
    vN = N;
    vUV = uv;
    vLoc = pl;
    vMat = vec4(iX.w, iY.w, iZ.w, iE.y);
    vCol = iC;
    vExt = vec4(iE.z, sz, region + 4.0 + float(shape) * 10.0);
    gl_Position = uVP * vec4(P - uEye, 1.0);
}
)";

// The truss lattice (shared by the lit pass and the shadow pass): coverage of the members at a face point.
inline const char* LATTICE_GLSL = R"(
float lattice(vec2 uv, vec2 sz, float px) {
    sz = max(sz, vec2(1e-4));
    // bays as long as the face is wide, along its long side; members are a frame, the bays' struts, a diagonal each
    bool longX = sz.x >= sz.y;
    vec2 q = longX ? uv : uv.yx;
    vec2 s = longX ? sz : sz.yx;
    float w = s.y * 0.11;
    float bay = s.y * 2.0;
    float n = max(1.0, floor(s.x * 2.0 / bay + 0.5));
    bay = s.x * 2.0 / n;
    float fx = (q.x + s.x) / bay;
    float cx = fract(fx);
    float frame = s.y - abs(q.y);
    float strut = min(cx, 1.0 - cx) * bay;
    float dir = mod(floor(fx), 2.0) < 1.0 ? 1.0 : -1.0;
    float yy = (q.y / s.y) * 0.5 + 0.5;
    float diag = abs((cx - (dir > 0.0 ? yy : 1.0 - yy))) * bay / sqrt(1.0 + sq(bay / (2.0 * s.y)));
    float m = min(frame, min(strut, diag));
    float aa = max(px, 1e-6);
    float cov = 1.0 - smoothstep(w - aa, w + aa, m);
    // too fine to resolve: a mean coverage
    float far = smoothstep(0.25, 1.0, aa / w);
    return mix(cov, 0.55, far);
}
)";

inline const char* PART_FS = R"(#version 330 core
in vec3 vP, vN;
in vec2 vUV;
in vec3 vLoc;
flat in vec4 vMat;
flat in vec4 vCol;
flat in vec4 vExt;
out vec4 frag;
uniform vec3 uEye;
uniform vec3 uKeyDir, uKeyC, uEarthC, uAmbC, uEnvUp, uEnvDown;
uniform float uDipS;           // sin of the horizon's dip: below it, the planet
uniform vec3 uPlanetC;         // the planet's center
uniform float uPlanetR;
uniform sampler2DShadow uShadow;
uniform mat4 uShadowVP;
uniform vec3 uShadowO;
uniform float uShadowTexel, uShadowBias;
uniform float uTime, uLights, uBridge, uNight;
uniform vec2 uNear;            // what comes nearer than this dissolves (a drop flying through the works; 0: none)
uniform vec3 uBridgeCol;
uniform vec3 uWindowC, uLandA, uLandB, uLake, uRock, uTownC, uCloudC;
uniform float uRingDay;
uniform vec3 uStripC;    // the strips of light along the rings
// the ring's land round its angle: its noise at q blended, near the wrap, with the noise one turn back (q.x - the turn's
// length times the noise's scale k), so the end meets the start
float gWrapC = 0.0, gWrapW = 0.0;
float fbmW(vec2 p, float k) { float a = fbm(p); return gWrapW > 0.0 ? mix(a, fbm(p - vec2(gWrapC * k, 0.0)), gWrapW) : a; }
float vnoiseW(vec2 p, float k) { float a = vnoise(p); return gWrapW > 0.0 ? mix(a, vnoise(p - vec2(gWrapC * k, 0.0)), gWrapW) : a; }
float shadowAt(vec3 P, vec3 N) {
    vec4 s = uShadowVP * vec4(P - uShadowO + N * uShadowBias * 2.0, 1.0);
    vec3 q = s.xyz / s.w * 0.5 + 0.5;
    if (q.x < 0.0 || q.y < 0.0 || q.x > 1.0 || q.y > 1.0 || q.z > 1.0) return 1.0;
    float r = 0.0;
    vec2 o[5] = vec2[5](vec2(0.0), vec2(1.2, 0.4), vec2(-0.4, 1.2), vec2(-1.2, -0.4), vec2(0.4, -1.2));
    for (int i = 0; i < 5; i++) r += texture(uShadow, vec3(q.xy + o[i] * uShadowTexel, q.z - uShadowBias * 0.0));
    return r / 5.0;
}
vec3 env(vec3 R, vec3 P) {
    // what a shiny surface mirrors: the planet where it fills the sky, deep space elsewhere
    vec3 toE = uPlanetC - P;
    float dE = length(toE);
    float cosA = sqrt(max(0.0, 1.0 - sq(uPlanetR / dE)));
    float e = smoothstep(cosA - 0.03, cosA + 0.03, dot(R, toE / dE));
    return mix(uEnvUp, uEnvDown, e);
}
void main() {
    int mat = int(vMat.x + 0.5);
    float seed = vCol.a;
    vec3 N = normalize(vN);
    vec3 V = normalize(uEye - vP);
    bool inner = dot(N, V) < 0.0;
    if (inner) N = -N;
    vec2 uv = vUV;
    vec2 sz = vExt.yz;
    float px = max(length(fwidth(uv)), 1e-6);
    vec3 alb = vCol.rgb;
    vec3 emit = vec3(0.0);
    float spec = 0.15, gloss = 40.0, refl = 0.0;
    float alpha = 1.0;
    vec3 bump = vec3(0.0);
    if (mat == 0) {
        // white hull: insulation blankets in quilted panels, seams, a few darker straps
        vec2 g = uv / vec2(1.25, 0.9);
        vec2 cell = floor(g);
        vec2 f = fract(g);
        float seam = 1.0 - smoothstep(0.0, 0.03 + px / 1.0, min(min(f.x, 1.0 - f.x) * 1.25, min(f.y, 1.0 - f.y) * 0.9));
        float det = 1.0 - smoothstep(0.02, 0.15, px);
        alb *= 0.92 + 0.08 * hash(cell + seed * 13.0);
        alb *= 1.0 - 0.22 * seam * det;
        float strap = smoothstep(0.08, 0.0, abs(fract(uv.y / 3.7 + seed) - 0.5) - 0.44) * det;
        alb = mix(alb, alb * 0.72, strap * 0.6);
        bump = vec3(vnoise(uv * 3.0) - 0.5, vnoise(uv * 3.0 + 7.0) - 0.5, 0.0) * 0.12 * det;
        spec = 0.12;
        gloss = 30.0;
    } else if (mat == 1) {
        // gold foil: crinkled, bright, a broad warm sheen
        float det = 1.0 - smoothstep(0.03, 0.2, px);
        vec2 q = uv * 2.5;
        float n1 = vnoise(q), n2 = vnoise(q * 2.3 + 4.0);
        bump = vec3(n1 - 0.5, n2 - 0.5, 0.0) * 0.9 * det;
        alb *= 0.75 + 0.35 * n2;
        spec = 0.9;
        gloss = 22.0;
        refl = 0.35;
    } else if (mat == 2) {
        // solar cells: deep blue squares, silver lines, a bronze frame every few meters; a sun glint
        vec2 g = uv / 0.55;
        vec2 f = abs(fract(g) - 0.5);
        float line = 1.0 - smoothstep(0.43, 0.47 + px / 0.55, max(f.x, f.y));
        float det = 1.0 - smoothstep(0.05, 0.25, px);
        vec2 gb = uv / vec2(4.2, 3.0);
        vec2 fb = abs(fract(gb) - 0.5);
        float frame = smoothstep(0.47 - px / 3.0, 0.49, max(fb.x * 1.0, fb.y));
        vec3 cellC = alb * (0.85 + 0.25 * hash(floor(gb) + seed));
        alb = mix(cellC, vec3(0.75, 0.78, 0.82), (1.0 - line) * 0.55 * det + (1.0 - det) * 0.1);
        alb = mix(alb, vec3(0.75, 0.52, 0.22), frame * det);
        spec = 1.4;
        gloss = 120.0;
        refl = 0.45;
    } else if (mat == 3) {
        // radiator: white with fine ribs
        float rib = smoothstep(0.3, 0.5, abs(fract(uv.x / 0.22) - 0.5)) * (1.0 - smoothstep(0.02, 0.1, px));
        alb *= 1.0 - 0.12 * rib;
        bump.x = (fract(uv.x / 0.22) - 0.5) * 0.25 * (1.0 - smoothstep(0.02, 0.1, px));
        spec = 0.3;
        gloss = 50.0;
        refl = 0.1;
    } else if (mat == 4) {
        // lattice truss
        alpha = lattice(uv, sz, px);
        alb *= 0.9 + 0.1 * hash(floor(uv * 0.5) + seed);
        spec = 0.5;
        gloss = 40.0;
        refl = 0.12;
    } else if (mat == 5) {
        // dark metal
        spec = 0.6;
        gloss = 50.0;
        refl = 0.15;
    } else if (mat == 6) {
        // a light
        emit = alb * vExt.x;
        alb *= 0.15;
    } else if (mat == 7) {
        // a habitat's hull: rows of windows, lit from inside
        vec2 g = uv / vec2(1.6, 1.0);
        vec2 cell = floor(g);
        vec2 f = abs(fract(g) - 0.5);
        float row = smoothstep(0.24, 0.18, abs(abs(uv.y) / max(sz.y, 1e-3) - 0.32));
        float win = (1.0 - smoothstep(0.28, 0.34 + px, f.x)) * (1.0 - smoothstep(0.3, 0.36 + px, f.y)) * row;
        float lit = step(0.25, hash(cell + seed * 7.0));
        float far = smoothstep(0.15, 0.5, px);
        win = mix(win, row * 0.35, far);
        vec2 gp = uv / vec2(2.4, 1.6);
        vec2 fp = fract(gp);
        float seam = 1.0 - smoothstep(0.0, 0.04 + px / 2.0, min(min(fp.x, 1.0 - fp.x), min(fp.y, 1.0 - fp.y)));
        alb *= 1.0 - 0.18 * seam * (1.0 - far);
        alb = mix(alb, vec3(0.05, 0.06, 0.08), win);
        emit = uWindowC * win * mix(lit, 0.75, far) * (0.35 + 0.65 * uLights) * vExt.x;
        // on the wheel: a strip of light along each face of the tube
        if (floor((vExt.w - 4.0) / 10.0 + 0.01) == 3.0) {
            float r = sz.y / PI;
            float sd = abs(abs(uv.y) - 0.5 * PI * r);
            float strip = 1.0 - smoothstep(0.18, 0.18 + px * 1.5, sd);
            emit += uStripC * strip;
        }
        spec = 0.2;
        gloss = 40.0;
    } else if (mat == 8) {
        // the ring's land (inside), its hull (outside), its rim walls
        float reg = mod(vExt.w - 4.0, 10.0);
        if (reg > 0.5 && reg < 1.5 && inner) {
            float hw = sz.y;
            float across = uv.y / hw;
            // along the ring by its own angle (not the arc's): one land round the whole ring, no seams between its arcs;
            // the noise's last stretch blended into its start where the angle wraps
            float ang = mod(vLoc.x, TAU), Rr = vLoc.y;
            vec2 q = vec2(ang * Rr / hw, across);
            gWrapC = TAU * Rr / hw;
            gWrapW = smoothstep(TAU - 0.6, TAU, ang);
            float rs = fract(hw * 0.0137) * 10.0; // (each ring its own land)
            float foot = px / hw;
            float k1 = 1.0 - smoothstep(0.01, 0.04, foot);
            float n = fbmW(q * 0.7 + rs, 0.7) * 0.7 + fbmW(q * 2.9, 2.9) * 0.3;
            // a river winding along the ring (whole numbers of bends round it), lakes, meadows and forests, rocks and
            // snow up the walls
            float f1 = max(1.0, floor(0.9 * Rr / hw + 0.5)), f2 = max(1.0, floor(0.31 * Rr / hw + 0.5));
            float riv = abs(across - 0.3 * sin(ang * f1 + 1.3 * sin(ang * f2)) - 0.05);
            float river = 1.0 - smoothstep(0.018, 0.03 + foot * 1.5, riv);
            float lake = smoothstep(0.71, 0.74, fbmW(q * 0.7 + 7.0, 0.7)) * (1.0 - smoothstep(0.5, 0.75, abs(across)));
            float meadow = smoothstep(0.3, 0.72, n);
            vec3 land = mix(uLandA, uLandB, meadow);
            land *= 0.9 + 0.2 * fbmW(q * 9.0, 9.0) * k1;
            float rock = smoothstep(0.86, 0.95, abs(across) + 0.04 * fbmW(q * 3.0, 3.0));
            land = mix(land, uRock, rock);
            land = mix(land, vec3(0.92, 0.95, 1.0), smoothstep(0.93, 0.98, abs(across) + 0.04 * fbmW(q * 5.0, 5.0)));
            float wat = max(river * (1.0 - rock), lake);
            alb = mix(land, uLake, wat);
            spec = mix(0.05, 1.2, wat);
            gloss = mix(10.0, 90.0, wat);
            refl = 0.25 * wat;
            // its own daylight (mirrored in), and towns lighting up as it fills
            emit = alb * vExt.x * uRingDay;
            float town = smoothstep(0.7, 0.82, vnoiseW(q * 4.0 + 3.0, 4.0)) * (1.0 - wat) * (1.0 - rock);
            float dots = smoothstep(0.6, 0.9, vnoiseW(q * 40.0, 40.0)) * k1 + (1.0 - k1) * 0.08;
            emit += uTownC * town * dots * vMat.w * (0.3 + 0.7 * uLights) * 1.6;
            // a few clouds drifting inside
            float cl = smoothstep(0.66, 0.8, fbmW(q * vec2(0.5, 0.9) + vec2(uTime * 0.003, 0.0) + 3.0, 0.5)) * (1.0 - smoothstep(0.5, 0.8, abs(across)));
            alb = mix(alb, uCloudC, cl * 0.75);
            emit = mix(emit, uCloudC * vExt.x * uRingDay, cl * 0.75);
        } else if (reg > 0.5 && reg < 1.5) {
            // outside: a dark hull in long bands, its seams catching the light, rows of windows
            float y = uv.y / sz.y;
            float bandF = abs(fract(y * 1.5 + 0.5) - 0.5);
            float seam = 1.0 - smoothstep(0.0, 0.03 + px / sz.y * 2.0, 0.5 - bandF);
            float panel = abs(fract(uv.x / (sz.y * 0.6)) - 0.5);
            float pseam = 1.0 - smoothstep(0.0, 0.01 + px / sz.y, 0.5 - panel);
            alb = vec3(0.07, 0.075, 0.09) * (0.85 + 0.3 * hash(floor(vec2(uv.x / (sz.y * 0.6), y * 1.5)) + seed));
            alb = mix(alb, vec3(0.4), max(seam, pseam * 0.5) * 0.5);
            spec = 0.8;
            gloss = 60.0;
            refl = 0.2;
            float rows = exp(-sq((abs(y) - 0.18) / 0.012)) + exp(-sq((abs(y) - 0.55) / 0.01));
            float dotsL = smoothstep(0.3, 0.0, abs(fract(uv.x / (sz.y * 0.025)) - 0.5) - 0.2);
            float far = smoothstep(0.1, 0.4, px / (sz.y * 0.025));
            emit = uWindowC * rows * mix(dotsL, 0.5, far) * 0.6 * (0.35 + 0.65 * uLights);
            // a band of light along the hull
            float band2 = 1.0 - smoothstep(0.035, 0.035 + px / sz.y * 1.5, abs(abs(y) - 0.36));
            emit += uStripC * band2 * 0.6;
        } else {
            // the rim walls: glass and steel
            alb = vec3(0.08, 0.1, 0.13);
            spec = 1.0;
            gloss = 90.0;
            refl = 0.45;
            float rib = 1.0 - smoothstep(0.0, 0.02 + px / max(sz.y, 1.0), abs(fract(uv.x / (sz.y * 1.5)) - 0.5) - 0.46);
            alb = mix(alb, vec3(0.6), rib * 0.6);
        }
    } else if (mat == 9) {
        // a heat shield: dark brown, scorched
        alb *= 0.7 + 0.3 * vnoise(uv * 4.0);
        spec = 0.05;
    } else if (mat == 10) {
        // glass: dark, mirroring, a warm room behind it
        spec = 2.0;
        gloss = 160.0;
        refl = 0.6;
        emit = uWindowC * 0.35 * (0.4 + 0.6 * uLights) * vExt.x;
        alb *= 0.2;
    } else if (mat == 11) {
        // polished metal, a mirror
        spec = 2.0;
        gloss = 200.0;
        refl = 0.85;
        alb *= 0.35;
    } else if (mat == 12) {
        // the Moon: seas and craters; its works: a grid of glowing seams, the great pit of its hollowing
        vec3 q = normalize(vLoc);
        float mar = smoothstep(0.42, 0.62, fbm3(q * 2.3 + 5.0));
        float cr = 0.0;
        for (int i = 0; i < 3; i++) {
            vec3 pp = q * (5.0 + 8.0 * float(i)) + float(i) * 7.0;
            vec3 cc = floor(pp);
            vec3 o = vec3(hash3(cc), hash3(cc + 3.1), hash3(cc + 7.7)) * 0.5 + 0.25;
            float r = length(fract(pp) - o);
            float Rc = 0.12 + 0.16 * hash3(cc + 1.3);
            cr += (exp(-sq((r - Rc) / (Rc * 0.22))) * 0.35 - smoothstep(Rc, Rc * 0.6, r) * 0.28) * step(0.45, hash3(cc + 5.9));
        }
        alb = mix(vec3(0.8, 0.8, 0.82), vec3(0.4, 0.4, 0.45), mar) * (1.0 + cr) * (0.85 + 0.3 * fbm3(q * 40.0));
        spec = 0.03;
        gloss = 8.0;
        float work = vExt.x;
        float lon = atan(q.z, q.x), lat = asin(clamp(q.y, -1.0, 1.0));
)"
R"(        vec2 g = vec2(lon * 18.0 / TAU, lat * 12.0 / PI);
        vec2 gw = fwidth(g) + 1e-4;
        vec2 gd = abs(fract(g) - 0.5);
        float seam = max(smoothstep(0.5 - gw.x * 1.5 - 0.008, 0.5, gd.x), smoothstep(0.5 - gw.y * 1.5 - 0.008, 0.5, gd.y));
        float pit = dot(q, normalize(vec3(0.56, 0.37, 0.74)));
        float hole = smoothstep(0.8, 0.84, pit);
        float rimP = exp(-sq((pit - 0.8) / 0.012));
        alb *= 1.0 - 0.85 * hole * work;
        emit = (uWindowC * seam * 0.9 + vec3(1.0, 0.55, 0.22) * (hole * (0.6 + 0.4 * fbm3(q * 60.0)) * 1.6 + rimP * 0.8)) * work;
    }
    // light: the key (the sun, or the moon), its shadow, the planet's glow from below, a faint fill
    vec3 T = normalize(cross(N, abs(N.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    vec3 B = cross(N, T);
    vec3 Nb = normalize(N + T * bump.x + B * bump.y);
    float ndl = dot(Nb, uKeyDir);
    float sh = ndl > 0.0 ? shadowAt(vP, N) : 0.0;
    {
        // the planet's shadow
        vec3 o = vP - uPlanetC;
        float bb = dot(o, uKeyDir);
        if (bb < 0.0) sh *= smoothstep(uPlanetR * 0.985, uPlanetR * 1.015, sqrt(max(dot(o, o) - bb * bb, 0.0)));
    }
    vec3 H = normalize(uKeyDir + V);
    float fres = 0.04 + 0.96 * pow(1.0 - max(dot(Nb, V), 0.0), 5.0);
    vec3 c = alb * uKeyC * max(ndl, 0.0) * sh;
    c += uKeyC * spec * pow(max(dot(Nb, H), 0.0), gloss) * (gloss + 8.0) / 64.0 * sh * step(0.0, ndl);
    // a rim of light on the edges turned from a light behind them
    c += uKeyC * pow(1.0 - max(dot(N, V), 0.0), 4.0) * max(dot(-V, uKeyDir), 0.0) * 0.5 * max(max(alb.r, alb.g), alb.b);
    vec3 fromE = vP - uPlanetC;
    float dPl = length(fromE);
    float down = 0.5 - 0.5 * dot(Nb, fromE / dPl);
    c += alb * (uEarthC * down * down * min(1.0, sq(uPlanetR * 1.07 / dPl)) + uAmbC);
    vec3 Rf = reflect(-V, Nb);
    c += env(Rf, vP) * refl * mix(0.5, 1.0, fres);
    c += emit;
    c = mix(c, uBridgeCol, uBridge);
    if (any(isnan(c)) || any(isinf(c))) c = vec3(0.0);
#ifndef SOLID // (what is no lattice, and not close enough to thin out)
    if (uNear.y > 0.0) {
        float nk = smoothstep(uNear.x, uNear.y, length(vP - uEye));
        if (nk < 1.0) alpha = clamp(alpha * nk + (hash(gl_FragCoord.xy) - 0.5) * 0.24 * step(0.02, nk), 0.0, 1.0);
        if (alpha <= 0.0) discard;
    }
#endif
    frag = vec4(min(c, vec3(64.0)), alpha);
}
)";

// (a light machine: what PART_FS covers of a pixel alone, for the depth of the lattices laid before they are lit)
inline const char* COVER_FS = R"(#version 330 core
in vec3 vP, vN;
in vec2 vUV;
in vec3 vLoc;
flat in vec4 vMat;
flat in vec4 vCol;
flat in vec4 vExt;
out vec4 frag;
uniform vec3 uEye;
uniform vec2 uNear;
void main() {
    float alpha = int(vMat.x + 0.5) == 4 ? lattice(vUV, vExt.yz, max(length(fwidth(vUV)), 1e-6)) : 1.0;
    if (uNear.y > 0.0) {
        float nk = smoothstep(uNear.x, uNear.y, length(vP - uEye));
        if (nk < 1.0) alpha = clamp(alpha * nk + (hash(gl_FragCoord.xy) - 0.5) * 0.24 * step(0.02, nk), 0.0, 1.0);
    }
    frag = vec4(vec3(0.0), alpha);
}
)";
inline const char* SHADOW_FS = R"(#version 330 core
in vec3 vP, vN;
in vec2 vUV;
in vec3 vLoc;
flat in vec4 vMat;
flat in vec4 vCol;
flat in vec4 vExt;
out vec4 frag;
void main() {
    int mat = int(vMat.x + 0.5);
#ifndef SOLID
    if (mat == 4) {
        float px = max(length(fwidth(vUV)), 1e-6);
        if (lattice(vUV, vExt.yz, px) < 0.5) discard;
    }
    if (mat == 6) discard;
#endif
    frag = vec4(1.0);
}
)";

// ---------------------------------------------------------------- lights: lamps, thrusters, sparks
inline const char* GLOW_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 i0;   // position, radius (meters)
layout(location = 2) in vec4 i1;   // rgb, intensity
layout(location = 3) in vec4 i2;   // direction (thrusters: the plume's), mode
uniform mat4 uVP;
uniform vec3 uEye, uCamR, uCamU;
uniform float uMinPx;              // the size of a pixel at one meter
uniform vec2 uNear;                // (as the solids')
out vec2 vLocal;
flat out vec4 vB;
flat out float vMode;
out float vDim;
void main() {
    float d = max(length(i0.xyz - uEye), 1e-3);
    vLocal = aPos;
    vB = i1;
    int mode = int(i2.w + 0.5);
    vMode = float(mode);
    float minS = uMinPx * d * 2.4;
    float s = max(i0.w, minS);
    vDim = min(1.0, sq(i0.w / minS) + 0.3);
    if (uNear.y > 0.0) vDim *= smoothstep(uNear.x, uNear.y, d);
    vec3 w;
    if (mode == 2) {
        // a plume along its direction, seen across
        vec3 ax = normalize(i2.xyz);
        vec3 toE = normalize(uEye - i0.xyz);
        vec3 side = cross(ax, toE);
        float sl = length(side);
        side = sl > 1e-3 ? side / sl : uCamR;
        float len = s * 3.5;
        w = i0.xyz + ax * (aPos.y + 1.0) * 0.5 * len + side * aPos.x * s * 0.6 - ax * s * 0.3;
    } else {
        w = i0.xyz + (uCamR * aPos.x + uCamU * aPos.y) * s;
    }
    gl_Position = uVP * vec4(w - uEye, 1.0);
}
)";
inline const char* GLOW_FS = R"(#version 330 core
in vec2 vLocal;
flat in vec4 vB;
flat in float vMode;
in float vDim;
out vec4 frag;
void main() {
    int mode = int(vMode + 0.5);
    float r = length(vLocal);
    float v;
    if (mode == 2) {
        float along = vLocal.y * 0.5 + 0.5;
        float wdt = mix(0.35, 1.0, along);
        float core = exp(-sq(vLocal.x / (0.18 * wdt))) * exp(-along * 3.0);
        float halo = exp(-sq(vLocal.x / (0.6 * wdt))) * exp(-along * 1.6) * 0.35;
        v = (core + halo) * smoothstep(1.0, 0.7, along) * smoothstep(-0.05, 0.05, along);
    } else if (mode == 3) {
        // a glint: a small four-pointed star
        float rays = exp(-abs(vLocal.x) * 30.0) * exp(-abs(vLocal.y) * 2.5) + exp(-abs(vLocal.y) * 30.0) * exp(-abs(vLocal.x) * 2.5);
        v = exp(-r * r * 40.0) + 0.5 * rays + 0.1 * exp(-r * r * 5.0);
    } else {
        v = exp(-r * r * 22.0) + 0.22 * exp(-r * r * 4.0);
    }
    v *= smoothstep(1.0, 0.85, r) * (mode == 2 ? 1.0 : 1.0);
    vec3 gc = vB.rgb * vB.a * v * vDim;
    if (any(isnan(gc)) || any(isinf(gc))) gc = vec3(0.0);
    frag = vec4(min(gc, vec3(64.0)), 0.0);
}
)";

// ---------------------------------------------------------------- bloom, composite
inline const char* BRIGHT_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSrc;
uniform vec2 uTexel;
uniform float uThreshold;
void main() {
    vec3 c = vec3(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) c += texture(uSrc, vUv + vec2(x, y) * uTexel).rgb;
    c /= 9.0;
    if (any(isnan(c)) || any(isinf(c))) c = vec3(0.0);
    c = min(c, vec3(64.0));
    float l = max(c.r, max(c.g, c.b));
    frag = vec4(c * max(l - uThreshold, 0.0) / max(l, 1e-3), 1.0);
}
)";
inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSrc;
uniform vec2 uDir;
void main() {
    const float w[5] = float[5](0.227, 0.194, 0.121, 0.054, 0.016);
    vec3 c = texture(uSrc, vUv).rgb * w[0];
    for (int i = 1; i < 5; i++) {
        c += texture(uSrc, vUv + uDir * float(i) * 1.5).rgb * w[i];
        c += texture(uSrc, vUv - uDir * float(i) * 1.5).rgb * w[i];
    }
    frag = vec4(c, 1.0);
}
)";
// The composite: the station's frame, its bloom, the lens flare, a light grade (the world only: the veil, the pieces
// and the lettering come after). The flare is the sun seen through a camera's glass: a hot core, a starburst of
// rays, a faint halo ring, a few ghosts (the lens' reflections, along the line from the sun through the screen's
// center, each its own tint) and an anamorphic streak across; it fades out as the station passes in front of the
// sun (the core's brightness measured in the frame itself, five taps).
inline const char* COMP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene, uBloomT, uBloom2;
uniform float uBloomK, uSat;
uniform vec2 uSunUv;
uniform float uFlare, uAspect;
uniform vec3 uFlareC;
float lum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
vec3 flare(vec2 uv) {
    // how much of the sun's disc shows (the sky draws it at some 6x the sun's light)
    vec2 tx = vec2(1.0 / uAspect, 1.0) * 0.004;
    float seen = 0.0;
    seen += smoothstep(0.6, 2.5, lum(texture(uScene, uSunUv).rgb));
    seen += smoothstep(0.6, 2.5, lum(texture(uScene, uSunUv + vec2(tx.x, 0.0)).rgb));
    seen += smoothstep(0.6, 2.5, lum(texture(uScene, uSunUv - vec2(tx.x, 0.0)).rgb));
    seen += smoothstep(0.6, 2.5, lum(texture(uScene, uSunUv + vec2(0.0, tx.y)).rgb));
    seen += smoothstep(0.6, 2.5, lum(texture(uScene, uSunUv - vec2(0.0, tx.y)).rgb));
    float k = uFlare * seen / 5.0;
    if (k <= 0.001) return vec3(0.0);
    vec2 asp = vec2(uAspect, 1.0);
    vec2 p = (uv - uSunUv) * asp;
    float r = length(p);
    float a = atan(p.y, p.x);
    vec3 c = vec3(0.0);
    // the core and its glow
    c += uFlareC * (exp(-r * 70.0) * 2.2 + exp(-r * 16.0) * 0.35 + 0.012 / (0.012 + r * r * 6.0) * 0.25);
    // the starburst: two sets of rays (6 long, 9 shorter, a slow turn), thinning out with the distance
    float rays = pow(max(cos(a * 3.0 + 0.4), 0.0), 120.0) * exp(-r * 8.0) * 0.8
               + pow(max(cos(a * 4.5 + 1.9), 0.0), 160.0) * exp(-r * 11.0) * 0.55
               + pow(abs(cos(a * 17.0 + 0.7) * cos(a * 11.0 + 2.1)), 30.0) * exp(-r * 16.0) * 0.35;
    c += uFlareC * vec3(1.0, 0.92, 0.8) * rays * smoothstep(0.004, 0.03, r);
    // a halo ring, its rim faintly split into colors
    vec3 rr = vec3(0.205, 0.2, 0.195);
    c += vec3(exp(-sq((r - rr.r) / 0.03)), exp(-sq((r - rr.g) / 0.03)), exp(-sq((r - rr.b) / 0.03))) * vec3(1.0, 0.8, 0.6) * 0.035;
    // the anamorphic streak across
    c += uFlareC * vec3(0.9, 0.85, 1.0) * exp(-abs(p.y) * 260.0) * exp(-abs(p.x) * 4.0) * 0.3;
    // the ghosts, along the line from the sun through the screen's center (t: 0 the sun, 1 the center)
    vec2 axis = (vec2(0.5) - uSunUv);
    for (int i = 0; i < 6; i++) {
        float t = i == 0 ? 0.42 : i == 1 ? 0.78 : i == 2 ? 1.22 : i == 3 ? 1.55 : i == 4 ? 1.9 : 2.35;
        float R = i == 0 ? 0.05 : i == 1 ? 0.025 : i == 2 ? 0.075 : i == 3 ? 0.035 : i == 4 ? 0.12 : 0.05;
        vec3 tint = i == 0 ? vec3(1.0, 0.6, 0.3) : i == 1 ? vec3(0.5, 0.8, 1.0) : i == 2 ? vec3(0.9, 0.7, 0.4)
                  : i == 3 ? vec3(0.4, 1.0, 0.7) : i == 4 ? vec3(0.8, 0.5, 0.9) : vec3(1.0, 0.75, 0.5);
        vec2 g = (uv - (uSunUv + axis * t)) * asp;
        float dg = length(g);
        float disc = smoothstep(R, R * 0.7, dg) * (0.35 + 0.65 * smoothstep(R * 0.3, R, dg));
        c += tint * disc * 0.045;
    }
    return c * k;
}
void main() {
    vec3 c = texture(uScene, vUv).rgb + texture(uBloomT, vUv).rgb * uBloomK + texture(uBloom2, vUv).rgb * uBloomK * 0.6;
    c += flare(vUv);
    float l = lum(c);
    c = max(mix(vec3(l), c, uSat), 0.0);
    // the grade: warm highlights, the darks pressed down to a deep black (a toe), a mild vignette
    c *= mix(vec3(1.0), vec3(1.06, 1.0, 0.9), smoothstep(0.15, 1.2, l));
    c = c * c / (c + 0.004);
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.35 * dot(q * vec2(1.0, 0.8), q * vec2(1.0, 0.8));
    frag = vec4(c, 1.0);
}
)";

// ---------------------------------------------------------------- motes over the board
inline const char* SPRITE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, size (radius, board units), mode
layout(location = 2) in vec4 aB; // rgb, alpha
layout(location = 3) in vec4 aC; // param, param2, -, -
uniform mat4 uVP;
out vec2 vLocal;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
void main() {
    vLocal = aPos;
    vA = aA; vB = aB; vC = aC;
    gl_Position = uVP * vec4(aA.xy + aPos * aA.z, 0.0, 1.0);
}
)";
inline const char* SPRITE_FS = R"(#version 330 core
in vec2 vLocal;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
out vec4 frag;
void main() {
    int mode = int(vA.w + 0.5);
    float r = length(vLocal);
    vec3 c = vB.rgb;
    float v = exp(-r * r * 14.0) + 0.3 * exp(-r * r * 3.5);
    v *= smoothstep(1.0, 0.8, r);
    frag = vec4(c * v * vB.a, 0.0);
}
)";

// ---------------------------------------------------------------- the veil: the well and the HUD's columns
inline const char* VEIL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform vec3 uVeil, uRail;
uniform float uWellA, uColA, uRailA, uPx;
uniform vec4 uColL, uColR;
float box(vec2 p, vec2 c, vec2 h) { vec2 q = abs(p - c) - h; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0); }
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float dw = box(w, vec2(0.0), vec2(5.0, 10.0));
    float a = uWellA * (1.0 - smoothstep(-0.15, 0.9, dw));
    for (int i = 0; i < 2; i++) {
        vec4 r = i == 0 ? uColL : uColR;
        float dc = box(w, (r.xy + r.zw) * 0.5, (r.zw - r.xy) * 0.5);
        a = max(a, uColA * (1.0 - smoothstep(-1.5, 2.6, dc)));
    }
    float rail = clamp(1.0 - abs(dw) * uPx * 0.9, 0.0, 1.0) * 0.55 + exp(-abs(dw) * 3.0) * 0.12;
    rail *= smoothstep(10.3, 8.0, w.y) * 0.5 + 0.5;
    vec3 c = uVeil * a + uRail * rail * uRailA;
    frag = vec4(c, a);
}
)";

// ---------------------------------------------------------------- pieces: the station's modules
// Each piece one module (its cells merge, the mask tells a cell which of its 8 neighbours are of its piece), flat
// and spare, a HUD's drawing of it: a flat gunmetal frame round the piece's outline (a hairline lighter along its
// outer edge), a flat navy inset inside it (the frame's one flat shadow along its top left wall), and through the
// inset one circuit per piece, thin flat cyan lines. The circuit is drawn cell by cell from the mask alone, so it
// follows the piece's shape and goes on across its cells: a bus of one or two traces (symmetric about the cell's
// middle, so the traces meet across the cells' edges) runs straight through a cell with two opposite neighbours,
// bends round a 45° chamfer in a cell with two adjacent ones, and runs into a hub (a ringed pad, a square chip) in
// an end cell or a junction, the hub's core a marker touched by the piece's color. Its style follows the piece's
// type (they stay told apart): I a chip in every cell, O an octagonal core across its four cells and small cyan
// plates at its corners, T a double bus into a chip, S and Z a line between two pads, J a pad in every cell, L a
// double bus. A cleared line splits the piece (the cut cells lose their neighbour: their bus ends in a pad). The
// ghost is a line along the frame and a trace of its circuit; a cleared cell flashes cyan and shrinks; game over
// drains the color.
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, mask
layout(location = 2) in vec4 aB; // tint rgb, alpha
layout(location = 3) in vec4 aC; // mode (0 piece, 1 ghost, 2 the light round a lit one), erase 0..1, glow, drain
layout(location = 4) in vec4 aD; // the piece's seed, its type, how far it is lit (the drop)
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vWorld;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
flat out vec4 vD;
void main() {
    float ext = aA.z + (aC.x > 1.5 ? 0.45 : 0.06);
    vec2 wp = aA.xy + aPos * ext;
    vLocal = aPos * ext / (2.0 * aA.z);
    vWorld = wp;
    vA = aA; vB = aB; vC = aC; vD = aD;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vWorld;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
flat in vec4 vD;
out vec4 frag;
uniform float uTime;
uniform float uBridge;
uniform vec3 uBridgeInk;
// mask bits: 0 left, 1 right, 2 down, 3 up; 4..7 the diagonals (-x-y, +x-y, -x+y, +x+y)
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
float shapeSdf(vec2 p, int m, float g) {
    const float r = 0.14, rc = 0.05;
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
float segD(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a, ba = b - a;
    return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0));
}
// the cell turned so that its side s faces +x
vec2 toSide(vec2 p, int s) {
    if (s == 1) return p;
    if (s == 3) return vec2(p.y, -p.x);
    if (s == 0) return -p;
    return vec2(-p.y, p.x);
}
float octSdf(vec2 p, float r) {
    p = abs(p);
    return max(max(p.x, p.y), (p.x + p.y) * 0.70711) - r;
}
float boxSdf(vec2 p, vec2 b, float r) {
    vec2 k = abs(p) - b + r;
    return length(max(k, 0.0)) + min(max(k.x, k.y), 0.0) - r;
}
// A cell's part of the circuit: the distance to the nearest trace, to the hub (< 0 inside), the hub's kind (0 none,
// 1 a pad, 2 a chip, 4 the O's core) and its size, and the traces' half width.
struct Circuit { float line, pad; int hub; float hubR, width; };
Circuit circuit(vec2 p, int mk, int type) {
    Circuit C;
    C.line = 9.0; C.pad = 9.0; C.hub = 0; C.hubR = 0.12; C.width = 0.02;
    bool cs[4] = bool[4](has(mk, 0), has(mk, 1), has(mk, 2), has(mk, 3));
    int deg = int(cs[0]) + int(cs[1]) + int(cs[2]) + int(cs[3]);
    // the bus: n traces, s apart
    float n = 1.0, s = 0.1, ch = 0.12;
    bool every = false; // a hub in every cell
    if (type == 0) { every = true; C.hub = 2; C.hubR = 0.11; }
    else if (type == 2) { n = 2.0; s = 0.1; C.hub = 2; C.width = 0.016; }
    else if (type == 3 || type == 4) { C.hub = 1; }
    else if (type == 5) { every = true; C.hub = 1; C.hubR = 0.1; }
    else if (type == 6) { n = 2.0; s = 0.12; C.hub = 1; C.width = 0.016; }
    if (type == 1) {
        // O: an octagonal core at the middle of its four cells (the corner where this cell meets the three others)
        C.hub = 4;
        for (int q = 0; q < 4; q++) {
            vec2 k = vec2(q == 1 || q == 3 ? 0.5 : -0.5, q >= 2 ? 0.5 : -0.5);
            bool hx = k.x < 0.0 ? cs[0] : cs[1], vy = k.y < 0.0 ? cs[2] : cs[3];
            if (hx && vy && has(mk, 4 + q)) C.pad = min(C.pad, octSdf(p - k, 0.34));
        }
        if (C.pad > 8.0) { C.hub = 1; C.pad = length(p) - C.hubR; } // a lone cell (a cleared line cut it)
        return C;
    }
    float lanes[2];
    for (int k = 0; k < 2; k++) lanes[k] = (float(k) - (n - 1.0) * 0.5) * s;
    bool straight = deg == 2 && ((cs[0] && cs[1]) || (cs[2] && cs[3]));
    if (deg == 2 && !every && !straight) {
        // a corner: the bus bends round a 45° chamfer (mirrored to the right and up sides)
        vec2 q = vec2(cs[0] ? -p.x : p.x, cs[2] ? -p.y : p.y);
        for (int k = 0; k < 2; k++) {
            if (float(k) >= n) break;
            float o = lanes[k];
            vec2 a = vec2(0.6, o), b = vec2(o + ch, o), c = vec2(o, o + ch), d = vec2(o, 0.6);
            C.line = min(C.line, min(segD(q, a, b), min(segD(q, b, c), segD(q, c, d))));
        }
        return C;
    }
    if (straight && !every) {
        vec2 q = cs[0] ? p : vec2(p.y, -p.x);
        for (int k = 0; k < 2; k++) {
            if (float(k) >= n) break;
            C.line = min(C.line, abs(q.y - lanes[k]));
        }
        return C;
    }
    // a hub: an end cell, a junction (or every cell, for I and J): each connected side's traces run into it
    if (C.hub == 2 && deg < 3 && !every) C.hub = 1; // T's end cells: a pad
    C.pad = C.hub == 2 ? boxSdf(p, vec2(C.hubR), 0.025) : length(p) - C.hubR;
    for (int sd = 0; sd < 4; sd++) {
        if (!cs[sd]) continue;
        vec2 q = toSide(p, sd);
        for (int k = 0; k < 2; k++) {
            if (float(k) >= n) break;
            C.line = min(C.line, segD(q, vec2(0.6, lanes[k]), vec2(C.hubR * 0.5, lanes[k])));
        }
    }
    C.line = max(C.line, -C.pad); // (the traces stop at the hub's edge)
    return C;
}
// ---- The other looks (REFALL_ORBITAL_BLOCK 1..3), lit as the station is: its key light seen from the camera, the
// planet's light filling from below.
uniform int uLook;
uniform vec3 uKeyDir, uKeyC, uFill, uHull, uGold, uWin, uSolar;
float fillA(float d, float aa) { return 1.0 - smoothstep(-aa * 0.5, aa * 0.5, d); }
vec3 shade(vec3 alb, vec3 n, float spec, float shin) {
    float d = max(dot(n, uKeyDir), 0.0);
    vec3 h = normalize(uKeyDir + vec3(0.0, 0.0, 1.0));
    float s = pow(max(dot(n, h), 0.0), shin) * spec;
    return alb * (uKeyC * d + uFill * (0.8 - 0.6 * n.y)) + uKeyC * s;
}
// the piece's surface: a rounded bevel of width w (height k) along its outline, its normal from the outline's distance
vec3 bevelN(vec2 p, int mk, float g, float e, float w, float k) {
    const float h = 0.004;
    vec2 gr = vec2(shapeSdf(p + vec2(h, 0.0), mk, g) - shapeSdf(p - vec2(h, 0.0), mk, g),
                   shapeSdf(p + vec2(0.0, h), mk, g) - shapeSdf(p - vec2(0.0, h), mk, g)) / (2.0 * h);
    float t = clamp(e / w, 0.0, 1.0);
    return normalize(vec3(gr * (2.0 * k * (1.0 - t) / w), 1.0));
}
// the distance to the nearest side this cell shares with its piece (where two cells' panels meet)
float seamD(vec2 p, int mk) {
    float s = 9.0;
    for (int sd = 0; sd < 4; sd++)
        if (has(mk, sd)) s = min(s, 0.5 - toSide(p, sd).x);
    return s;
}
int degOf(int mk) { return int(has(mk, 0)) + int(has(mk, 1)) + int(has(mk, 2)) + int(has(mk, 3)); }
bool straightOf(int mk) { return degOf(mk) == 2 && ((has(mk, 0) && has(mk, 1)) || (has(mk, 2) && has(mk, 3))); }
// the O's four cells: the distance to the corner they share (9 if this cell has none: a cleared line cut it)
float oCorner(vec2 p, int mk, out vec2 k) {
    float d = 9.0;
    k = vec2(0.0);
    for (int q = 0; q < 4; q++) {
        vec2 c = vec2(q == 1 || q == 3 ? 0.5 : -0.5, q >= 2 ? 0.5 : -0.5);
        bool hx = c.x < 0.0 ? has(mk, 0) : has(mk, 1), vy = c.y < 0.0 ? has(mk, 2) : has(mk, 3);
        if (hx && vy && has(mk, 4 + q) && length(p - c) < d) { d = length(p - c); k = c; }
    }
    return d;
}

// 1. HULL MODULES: the station's own white panelled hull, the piece's livery painted round its outline, a lit porthole
// at each module's end, gold foil, hatches and radiator grilles in between, the O a docking port.
vec3 lookHull(vec2 p, int mk, int type, float e, float g, float aa, vec3 tn, float seed, float lift) {
    vec3 n = bevelN(p, mk, g, e, 0.1, 0.12);
    float hv = hash(vec2(seed * 57.0 + float(type), float(mk)));
    vec3 alb = uHull * (0.74 + 0.08 * hv);
    // the panels' seams (a groove where two cells meet, its shadow below the light)
    float sm = seamD(p, mk);
    alb *= 1.0 - 0.45 * fillA(sm - 0.008, aa) - 0.12 * fillA(sm - 0.03, aa);
    // the livery: a band of the piece's paint along its outline, a thin pinstripe inside it
    float band = fillA(abs(e - 0.17) - 0.06, aa);
    float pin = fillA(abs(e - 0.265) - 0.009, aa);
    vec3 paint = tn * 0.72;
    alb = mix(alb, paint, max(band, pin * 0.8));
    vec3 emit = vec3(0.0);
    float spec = 0.12, shin = 20.0;
    int deg = degOf(mk);
    vec2 k;
    float od = type == 1 ? oCorner(p, mk, k) : 9.0;
    if (od < 8.0) {
        // the O: a docking port at its middle, a ring of dark metal, a hatch with its bolts
        float ring = fillA(abs(od - 0.29) - 0.05, aa);
        float hatch = fillA(od - 0.24, aa);
        vec2 r = p - k;
        alb = mix(alb, uHull * 0.55, hatch);
        alb *= 1.0 - 0.5 * fillA(abs(od - 0.17) - 0.006, aa) * hatch;
        float bolts = fillA(length(vec2(abs(abs(r.x) - abs(r.y)) * 0.7071, abs(od - 0.29))) - 0.022, aa);
        alb = mix(alb, vec3(0.16, 0.17, 0.19), ring);
        alb = mix(alb, vec3(0.7), bolts * ring);
        n = normalize(n + vec3(normalize(r + 1e-5) * (od - 0.29) * 4.0, 0.0) * ring);
        spec = mix(spec, 0.6, ring);
    } else if (deg <= 1 || type == 1) {
        // a module's end: a porthole lit warm from inside, its thick dark frame
        float r = length(p);
        float glass = fillA(r - 0.11, aa);
        float frame = fillA(r - 0.165, aa) * (1.0 - glass);
        alb = mix(alb, vec3(0.13, 0.135, 0.15), frame);
        n = normalize(n + vec3(p / max(r, 1e-4) * (0.14 - r) * 6.0, 0.0) * frame);
        spec = mix(spec, 0.5, frame);
        vec3 win = uWin * (1.1 + 0.5 * (1.0 - smoothstep(0.0, 0.11, length(p + vec2(0.0, 0.05)))));
        float hl = fillA(length(p - vec2(-0.04, 0.045)) - 0.025, aa);
        emit = mix(emit, win * 0.9 + vec3(hl * 0.8), glass);
        alb *= 1.0 - glass;
    } else if (straightOf(mk) && hv < 0.55) {
        // gold foil (multi-layer insulation), crinkled, catching the light
        vec2 q = has(mk, 0) ? p : p.yx;
        float foil = fillA(abs(q.y) - 0.17, aa);
        vec2 np = p * 9.0 + seed * 31.0 + float(mk) * 3.7;
        vec2 gn = vec2(vnoise(np + vec2(0.3, 0.0)) - vnoise(np - vec2(0.3, 0.0)), vnoise(np + vec2(0.0, 0.3)) - vnoise(np - vec2(0.0, 0.3)));
        alb = mix(alb, uGold * (0.55 + 0.3 * vnoise(np * 0.7)), foil);
        n = normalize(mix(n, normalize(vec3(gn * 1.6, 1.0)), foil));
        spec = mix(spec, 1.1, foil); shin = mix(shin, 14.0, foil);
    } else if (straightOf(mk)) {
        // two small windows along the module
        vec2 q = has(mk, 0) ? p : p.yx;
        vec2 c = vec2(abs(q.x) - 0.2, q.y);
        float r = length(c);
        float glass = fillA(r - 0.065, aa);
        float frame = fillA(r - 0.1, aa) * (1.0 - glass);
        alb = mix(alb, vec3(0.13, 0.135, 0.15), frame);
        emit = mix(emit, uWin * 1.2, glass);
        alb *= 1.0 - glass;
    } else if (hv < 0.5) {
        // a hatch: a recessed square, its outline in shadow, four bolts
        float d = boxSdf(p, vec2(0.15), 0.04);
        alb *= 1.0 - 0.55 * fillA(abs(d) - 0.01, aa) - 0.12 * fillA(d, aa);
        vec2 b = abs(p) - 0.1;
        alb = mix(alb, vec3(0.62), fillA(length(b) - 0.02, aa));
    } else {
        // a radiator grille: dark slots across
        vec2 q = has(mk, 2) || has(mk, 3) ? p : p.yx;
        float slots = fillA(abs(fract(q.y * 12.5 + 0.5) - 0.5) / 12.5 - 0.016, aa) * fillA(boxSdf(p, vec2(0.15), 0.02), aa);
        alb *= 1.0 - 0.6 * slots;
    }
    vec3 c = shade(alb, n, spec, shin);
    // a soft rim of the key light along the lit edges
    c += uKeyC * 0.12 * smoothstep(0.3, 0.9, dot(n.xy, uKeyDir.xy) / max(length(uKeyDir.xy), 1e-3)) * (1.0 - n.z) * 4.0;
    return c * lift + emit;
}

// 2. SOLAR ARRAYS: photovoltaic panels, blue-violet wafers on a pale backsheet, silver busbars, a glint sweeping the
// board with the sun; the piece's own anodised frame round it, silver hinges where its panels meet.
vec3 lookSolar(vec2 p, int mk, int type, float e, float g, float aa, vec3 tn, float seed, float lift) {
    const float FR = 0.11;
    vec3 n = bevelN(p, mk, g, e, FR, 0.06);
    float frame = 1.0 - smoothstep(FR - aa * 0.5, FR + aa * 0.5, e);
    float sm = seamD(p, mk);
    float hinge = fillA(sm - 0.018, aa) * (1.0 - frame);
    // the wafers: 2 x 2 to a cell, their corners cut (the backsheet shows through), two busbars each
    vec2 w = fract(p * 2.0 + 0.5) - 0.5;
    vec2 aw = abs(w);
    float aw2 = aa * 2.0;
    float wafer = fillA(max(aw.x, aw.y) - 0.44, aw2) * fillA(aw.x + aw.y - 0.76, aw2);
    float bus = fillA(abs(aw.x - 0.2) - 0.016, aw2) * wafer;
)"
R"(    vec3 pv = mix(mix(uSolar, vec3(0.12, 0.17, 0.7), 0.65), tn * 0.55, 0.3) * (1.0 - 0.25 * smoothstep(-0.5, 0.5, w.y));
    vec3 back = vec3(0.34, 0.37, 0.48);
    vec3 alb = mix(back, pv, wafer);
    alb = mix(alb, vec3(0.62, 0.65, 0.72), bus * 0.6);
    // the glass: the sky's reflection, a little brighter toward the light, and a glint sweeping the board
    float gx = dot(vWorld, vec2(0.83, -0.56)) * 0.16 - uTime * 0.09;
    float sweep = exp(-sq((fract(gx) - 0.5) * 9.0));
    float sheen = clamp(0.5 + 0.9 * dot(p, uKeyDir.xy), 0.0, 1.0);
    vec3 refl = (vec3(0.03, 0.05, 0.14) * (0.5 + sheen) + uKeyC * vec3(0.75, 0.8, 1.0) * 0.3 * sweep * (0.4 + 0.6 * wafer)) * (1.0 - frame);
    vec3 c = shade(alb, vec3(0.0, 0.0, 1.0), 0.0, 1.0) + refl;
    // the hinges between panels: brushed silver
    c = mix(c, shade(vec3(0.7, 0.72, 0.76), vec3(0.0, 0.0, 1.0), 0.3, 20.0), hinge);
    // the frame: the piece's colour, anodised, bevelled
    vec3 fc = shade(tn * 0.8 + 0.06, n, 0.55, 26.0);
    c = mix(c, fc, frame);

    // its inner lip in shadow
    c *= 1.0 - 0.35 * fillA(abs(e - FR - 0.012) - 0.01, aa);
    return c * lift;
}

// 3. ENERGY CORES: reactor cells docked into a steel cage, the piece's colour burning in each cell's glass, a slow
// pulse (its own phase), conduits of the same light running to the cells it joins.
vec3 lookCore(vec2 p, int mk, int type, float e, float g, float aa, vec3 tn, float seed, float lift) {
    vec3 n = bevelN(p, mk, g, e, 0.09, 0.06);
    const vec2 WB = vec2(0.3);
    float cb = boxSdf(p, WB, 0.14);
    float win = fillA(cb, aa);
    // the cage: steel, the window's own bevelled lip, four bolts
    vec3 metal = vec3(0.32, 0.335, 0.37);
    vec3 nl = n;
    if (cb > 0.0 && cb < 0.06) {
        const float h = 0.004;
        vec2 gr = vec2(boxSdf(p + vec2(h, 0.0), WB, 0.14) - boxSdf(p - vec2(h, 0.0), WB, 0.14),
                       boxSdf(p + vec2(0.0, h), WB, 0.14) - boxSdf(p - vec2(0.0, h), WB, 0.14)) / (2.0 * h);
        nl = normalize(n + vec3(-gr * 0.9 * (1.0 - cb / 0.06), 0.0));
    }
    vec2 bq = abs(p) - 0.41;
    float bolt = fillA(length(bq) - 0.025, aa);
    vec3 cage = shade(metal, nl, 0.5, 30.0);
    cage = mix(cage, shade(vec3(0.6, 0.62, 0.66), normalize(vec3(-bq * 12.0, 1.0)), 0.8, 30.0), bolt);
    // the energy: a slow pulse, the core white hot, swirls of plasma round it
    float pulse = 0.85 + 0.15 * sin(uTime * 1.7 + seed * TAU);
    float r = length(p);
    float sw = vnoise(vec2(atan(p.y, p.x) * 1.6 + uTime * 0.6 + seed * 9.0, r * 7.0 - uTime * 0.8));
    float glow = exp(-r * r * 9.0) * (0.75 + 0.5 * sw);
    vec3 core = tn * (0.4 + 1.3 * glow * pulse) + vec3(1.0) * pow(exp(-r * r * 30.0), 2.0) * 1.1 * pulse;
    // the glass: a streak of the key light across it
    float streak = fillA(abs(dot(p, normalize(vec2(1.0, 1.0))) + 0.12) - 0.035, aa) * 0.22;
    core += uKeyC * streak * (0.3 + 0.7 * uKeyDir.z);
    // the conduits: a thin beam from the core to each side it shares with its piece
    float beam = 9.0;
    for (int sd = 0; sd < 4; sd++)
        if (has(mk, sd)) { vec2 q = toSide(p, sd); beam = min(beam, q.x > 0.0 ? abs(q.y) : 9.0); }
    float bl = (1.0 - win) * fillA(beam - 0.022, aa);
    vec3 c = mix(cage, core, win);
    c = mix(c, tn * 1.3 * pulse, bl);
    c += (1.0 - win) * tn * 0.15 * exp(-max(cb, 0.0) * 22.0) * pulse;
    // the cage's lip in front of the glass
    c = mix(c, shade(vec3(0.5, 0.52, 0.56), nl, 0.7, 30.0), fillA(abs(cb + 0.008) - 0.012, aa));
    return c * lift;
}
void main() {
    int mode = int(vC.x + 0.5);
    float aa = max(length(fwidth(vLocal)) * 0.7071, 1e-4);
    int mk = int(vA.w + 0.5);
    if (mode == 2) {
        // the light round it: over each of its free sides (the mask: those that are not), and round its corners
        vec2 o = max(abs(vLocal) - 0.47, 0.0);
        bool hx = vLocal.x < 0.0 ? has(mk, 0) : has(mk, 1), vy = vLocal.y < 0.0 ? has(mk, 2) : has(mk, 3);
        if ((abs(vLocal.x) > 0.5 && hx) || (abs(vLocal.y) > 0.5 && vy)) discard;
        float f = max(1.0 - length(o) / 0.45, 0.0);
        frag = vec4(vB.rgb / max(max(vB.r, max(vB.g, vB.b)), 1e-3) * 0.16 * f * f * vB.a * vD.z * (1.0 - uBridge), 0.0);
        return;
    }
    {
        bool hx = vLocal.x < 0.0 ? has(mk, 0) : has(mk, 1);
        bool vy = vLocal.y < 0.0 ? has(mk, 2) : has(mk, 3);
        if ((hx && abs(vLocal.x - 0.0005) > 0.5005) || (vy && abs(vLocal.y - 0.0005) > 0.5005)) discard;
    }
    int type = int(vD.y + 0.5);
    float erase = vC.y;
    float g = 0.035 + erase * 0.25;
    vec2 p = vLocal;
    float sd = shapeSdf(p, mk, g);
    float inside = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, sd);
    float e = -sd;
    // the palette: gunmetal and navy; the piece's own neon (its color normalized: the same strength for every hue)
    // lights its circuit, its hub's marker and the frame's outer hairline
    vec3 tint = vB.rgb;
    vec3 tn = tint / max(max(tint.r, max(tint.g, tint.b)), 1e-3);
    vec3 METAL = vec3(0.1, 0.118, 0.145), EDGE = vec3(0.19, 0.215, 0.255), NAVY = vec3(0.008, 0.013, 0.03);
    vec3 SHADE = vec3(0.003, 0.005, 0.012);
    vec3 inkC = tn * 0.95;
    vec3 markC = mix(tn, vec3(1.0), 0.35);
    if (uLook == 4) {
        // (the brighter take: a lighter steel frame, the inset lit with the piece's own colour, the neon hotter)
        METAL = vec3(0.26, 0.285, 0.33); EDGE = vec3(0.55, 0.6, 0.66);
        NAVY = tn * 0.05 + vec3(0.03, 0.04, 0.075); SHADE = tn * 0.02 + vec3(0.01, 0.014, 0.03);
        inkC = mix(tn, vec3(1.0), 0.12) * 1.35; markC = mix(tn, vec3(1.0), 0.5) * 1.5;
    }
    const float FRAME = 0.15; // the frame's width (cell units); inside it the inset
    Circuit C = circuit(p, mk, type);
    float inset = smoothstep(FRAME - aa * 0.5, FRAME + aa * 0.5, e);
    C.width = max(C.width, aa * 0.8); // (the previews, small: a trace near a pixel wide)
    float line = 1.0 - smoothstep(C.width - aa * 0.5, C.width + aa * 0.5, C.line);
    // a hub's outline (ring) and its marker (the core)
    float rw = max(0.018, aa * 0.8);
    float ring = 1.0 - smoothstep(rw - aa * 0.5, rw + aa * 0.5, abs(C.pad + rw));
    float core = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, C.pad + (C.hub == 4 ? 0.17 : C.hubR * 0.55));
    if (mode == 1) {
        // the ghost: a crisp line along the frame, a faint fill and a faint trace of its circuit
        float rim = (1.0 - smoothstep(0.014 - aa * 0.5, 0.014 + aa * 0.5, abs(e - 0.04))) * inside;
        float circ = max(line, ring) * inset * 0.35;
        float a = (rim * 0.85 + inside * 0.05 + circ) * vB.a;
        vec3 c = mix(mix(inkC, vec3(0.75, 0.9, 1.0), 0.4), uBridgeInk, uBridge);
        frag = vec4(c * a, a);
        return;
    }
    vec3 col;
    float lift = 1.0 + 0.15 * vC.z;
    if (uLook == 1) col = lookHull(p, mk, type, e, g, aa, tn, vD.x, lift);
    else if (uLook == 2) col = lookSolar(p, mk, type, e, g, aa, tn, vD.x, lift);
    else if (uLook == 3) col = lookCore(p, mk, type, e, g, aa, tn, vD.x, lift);
    else {
    // the frame: one flat gunmetal, a hairline lighter along its outer edge
    col = mix(METAL, mix(EDGE, tn * 0.75, 0.7), 1.0 - smoothstep(0.022 - aa * 0.5, 0.022 + aa * 0.5, e));
    // the O's corners: small flat plates of the circuit's tone where the outline turns
    bool corner = (p.x < 0.0 ? !has(mk, 0) : !has(mk, 1)) && (p.y < 0.0 ? !has(mk, 2) : !has(mk, 3));
    if (type == 1 && corner) {
        vec2 q = abs(p);
        col = mix(col, inkC, smoothstep(0.72 - aa * 0.5, 0.72 + aa * 0.5, q.x + q.y) * smoothstep(0.045 - aa * 0.5, 0.045 + aa * 0.5, e));
    }
    // the inset: flat navy, the frame's one flat shadow along its top left wall
    float eL = -shapeSdf(p + vec2(-0.035, 0.035), mk, g);
    vec3 deep = mix(NAVY, SHADE, 1.0 - smoothstep(FRAME - aa * 0.5, FRAME + aa * 0.5, eL));
    // the circuit: flat traces, the hub's outline in the circuit's tone round its marker (the piece's touch)
    float hubIn = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, C.pad);
    deep = mix(deep, SHADE, hubIn);
    deep = mix(deep, inkC * lift, max(line, ring));
    deep = mix(deep, markC * lift, core);
    col = mix(col, deep, inset);
    }
    // the drop: it is lit from within, in its own colors, stronger inside than at its limits, never a flat white
    if (vD.z > 0.0) {
        float y = dot(col, vec3(0.2126, 0.7152, 0.0722)), heart = smoothstep(0.0, 0.5, e);
        vec3 k = max(mix(vec3(y), col, 1.35), 0.0) * (1.35 + 0.65 * heart);
        k = mix(k, vec3(1.0), 0.10 * heart * smoothstep(0.0, 0.3, y));
        float most = max(k.r, max(k.g, max(k.b, 1e-3)));
        k *= (most > 0.6 ? 0.6 + 0.4 * (1.0 - exp(-(most - 0.6) / 0.4)) : most) / most;
        col = mix(col, k, vD.z);
    }
    // game over drains the color; a cleared cell flashes to the circuit's tone as it shrinks
    col = mix(col, vec3(dot(col, vec3(0.3, 0.5, 0.2))) * 0.3, vC.w);
    if (erase > 0.0) col = mix(col, mix(inkC, vec3(0.75, 0.9, 1.0), 0.4) * 1.3, smoothstep(0.0, 0.5, erase));
    col = mix(col, uBridgeInk, uBridge);
    float a = inside * vB.a * (1.0 - smoothstep(0.6, 1.0, erase));
    frag = vec4(col * a, a);
}
)";

// ---------------------------------------------------------------- lettering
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
// The HUD's lettering (text::Lettering, the host letters it over the post): the letters as they were drawn in the
// linear scene, over their halo of the veil (uP0: its color, sRGB, and amount) and in a glow of their ink (uP1.x),
// the field as baked then (64 px, 8 px of reach): the letter and its halo mixed in linear light, the glow added to
// the light under it (uP1.y: about the world's, linear).
inline const char* LETTER_GLSL = R"(
vec4 letter(Letter L) {
    float d = 0.5 + L.dist / L.em * 4.0157;
    float w = max(fwidth(d), 1e-3) * 0.75;
    float fill = smoothstep(0.47 - w, 0.47 + w, d);
    float halo = smoothstep(0.2, 0.45, d) * uP0.a;
    float a = max(fill, halo);
    vec3 ink = pow(L.ink.rgb, vec3(2.2));
    vec3 c = ink * fill + pow(uP0.rgb, vec3(2.2)) * (a - fill);
    vec3 under = c + uP1.y * (1.0 - a);
    vec3 glow = ink * (smoothstep(0.15, 0.47, d) * uP1.x * (1.0 - fill) * 0.35);
    vec3 col = pow(c / max(a, 1e-4), vec3(1.0 / 2.2)) * a + pow(under + glow, vec3(1.0 / 2.2)) - pow(under, vec3(1.0 / 2.2));
    return vec4(col, a) * L.ink.a;
}
)";

// ---------------------------------------------------------------- post
inline const char* POST_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uFade, uDim;
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    c *= (1.0 - uDim * 0.5) * uFade;
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.2 * dot(q, q) * 2.0;
    // a soft shoulder for the brightest lights
    c = c / (1.0 + max(c - 0.8, 0.0) * 0.8);
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    c += (hash(gl_FragCoord.xy + 0.5) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

} // namespace orbital_shaders
