#pragma once
// CORAL REEF's shaders. The world (meters, with depth): the seabed (sand with ripples and, under the macro lens, its
// grains, rock outcrops that crust over as the reef matures), the corals, the fish and the manta, the water and its
// rippling surface seen from below, the bubbles, the drop's eggs and the coral seeds; every world shader writes its
// distance from the eye to alpha. Its light is LIGHT_GLSL's, from a tile of caustics drawn each frame. Then, at a reduced
// resolution, the shafts of that light in the water's depth and the lens' blur; at the full one the composite and the
// film's response, the veil behind the well, the pieces, the lettering, the post.

namespace coralreef_shaders {

// Shared noise (prepended after the #version line).
inline const char* COMMON_GLSL = R"(
float sq(float x) { return x * x; }
float sat(float x) { return clamp(x, 0.0, 1.0); }
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 hash2(vec2 p) { return vec2(hash(p), hash(p + 19.19)); }
// (its lattice in a texture, uNoiseTex: ugl::bakeNoise)
uniform sampler2D uNoiseTex;
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return textureLod(uNoiseTex, (i + f + 0.5) / 256.0, 0.0).r;
}
// (the same between the lattice's own values, where it is a relief seen so close that the filter's steps would show)
float vnoiseFine(vec2 p) {
    ivec2 i = ivec2(floor(p));
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(texelFetch(uNoiseTex, i & 255, 0).r, texelFetch(uNoiseTex, (i + ivec2(1, 0)) & 255, 0).r, f.x),
               mix(texelFetch(uNoiseTex, (i + ivec2(0, 1)) & 255, 0).r, texelFetch(uNoiseTex, (i + ivec2(1, 1)) & 255, 0).r, f.x), f.y);
}
#ifdef LOW
const int OCTAVES = 2;
const float FBM_SUM = 0.75;
#else
const int OCTAVES = 4;
const float FBM_SUM = 0.9375;
#endif
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < OCTAVES; i++) { s += a * vnoise(p); p = mat2(0.8, -0.6, 0.6, 0.8) * p * 2.03 + 1.7; a *= 0.5; }
    return s / FBM_SUM;
}
// Random numbers in a tile (uRandTex): a lattice's value at (x, y, z) and its neighbours' at x + 1, z + 1, x + 1 and z + 1,
// so that a noise in space takes two reads.
uniform sampler2D uRandTex;
vec4 lattice4(ivec3 i) { return texelFetch(uRandTex, (i.xy + i.z * ivec2(37, 17)) & 255, 0); }
float vnoise3(vec3 p) {
    ivec3 i = ivec3(floor(p));
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec4 q = mix(lattice4(i), lattice4(i + ivec3(0, 1, 0)), f.y);
    vec2 r = mix(q.xz, q.yw, f.x);
    return mix(r.x, r.y, f.z);
}
)";

// The world's place and water (shared by the world's shaders, both stages): the seabed's height (as reef::groundH), how
// deep it lies.
inline const char* REEF_GLSL = R"(
uniform vec3 uEye, uSunDir, uSunC, uShadeC, uWaterC, uDeepC, uHazeC;
uniform float uFogD, uTime, uCaustK, uCaustPhase, uBridge, uGlowK;
uniform sampler2D uCaustTex;  // the caustics' tile
uniform vec3 uBridgeCol;
uniform vec4 uMounds[16];
uniform float uMoundSeed[16];
uniform int uMoundN;
// The light is the shallows' (SURF0: the reef's own depth below the surface); the surface's plane itself rises as
// the camera pulls back (uSurfY), so that the camera, high above the reef late in the growth, stays in the water.
const float SURF0 = 7.5;
uniform float uSurfY;
#define SURF_Y uSurfY
float moundH(vec2 p, vec4 m, float seed) {
    vec2 d = p - m.xy;
    float dd = length(d) / m.z;
    if (dd > 1.6) return 0.0;
    float a = atan(d.y, d.x);
    float edge = 1.0 + 0.18 * sin(3.0 * a + seed * 6.0) + 0.1 * sin(5.0 * a + seed * 11.0);
    float q = dd / edge;
    float prof = 1.0 - smoothstep(0.15, 1.0, q);
    float lumps = 1.0 + 0.16 * sin(d.x * 2.3 / m.z + seed * 3.0) * sin(d.y * 1.9 / m.z + seed * 5.0)
                + 0.09 * sin(d.x * 5.3 / m.z + seed * 7.0) * sin(d.y * 4.7 / m.z + seed * 2.0) * smoothstep(1.0, 0.4, q);
    return m.w * prof * lumps;
}
float moundSum(vec2 p) {
    float s = 0.0;
    for (int i = 0; i < 16; i++) { if (i >= uMoundN) break; s += moundH(p, uMounds[i], uMoundSeed[i]); }
    return s;
}
float groundBase(vec2 p) {
    float h = max(-0.045 * max(0.0, -p.y - 4.0), -3.5);
    h += 0.22 * sin(0.23 * p.x + 0.11 * p.y + 0.5) * sin(0.19 * p.y - 0.08 * p.x + 1.3) +
         0.1 * sin(0.53 * p.x + 0.9) * sin(0.41 * p.y + 0.2);
    return h;
}
// ---- The tower (the growth's later stages, as reef::towerH in coralreef.hpp): the reef stacks up into a pinnacle,
// its summit the reef where it all began (a plateau of TOP_R around TOWER_C), its flanks plunging steeply in
// terraces and ledges, buttresses all round, down to the deep floor at -uTowerH (which sinks as the reef grows).
uniform float uTowerH;
const vec2 TOWER_C = vec2(3.0, -6.0);
const float TOP_R = 46.0, TOWER_SLOPE = 2.6;
float towerProfile(vec2 p, float floorY) {
    vec2 d = p - TOWER_C;
    float r = length(d), a = atan(d.y, d.x);
    float e = 1.0 + 0.2 * sin(3.0 * a + 0.7) + 0.11 * sin(5.0 * a + 2.0) + 0.06 * sin(11.0 * a + 0.3) + 0.03 * sin(23.0 * a);
    float t = r / e - TOP_R;
    float top = -1.6 + 0.4 * sin(0.21 * p.x + 0.4) * sin(0.17 * p.y + 1.1);
    if (t <= 0.0) return top;
    float z = t * t / (t + 7.0) * TOWER_SLOPE;   // (its edge rounded off)
    z = z + 5.6 * sin(z * 6.2831 / 38.0 + a * 0.6) * smoothstep(0.0, 16.0, z);
    z += 4.0 * sin(a * 7.0 + z * 0.05) * smoothstep(0.0, 20.0, z);
    float h = top - max(z, 0.0);
    // the floor at the tower's foot: a smooth bend
    float k = 12.0;
    return floorY + log(exp((h - floorY) * 1.0 / k) + 1.0) * k;
}
float bigH(vec2 p) { return towerProfile(p, -max(uTowerH, 2.0)); }
// The whole seabed (meters): the reef's own ground near it, the big terrain beyond.
float groundH(vec2 p, out float rockAmt) {
    float r = length(p);
    float wN = 1.0 - smoothstep(34.0, 46.0, length(p - TOWER_C));
    rockAmt = 0.0;
    float near = 0.0;
    if (wN > 0.0) { rockAmt = r < 80.0 ? moundSum(p) : 0.0; near = max(groundBase(p), -1.6) + rockAmt; }
    float big = wN < 1.0 ? bigH(p) : 0.0;
    return mix(big, near, wN);
}
// ---- How deep the eye is: the water seen from far down is a deep, darkening blue.
vec3 depthTint(float depth) { return exp(-max(depth, 0.0) * vec3(0.0045, 0.0024, 0.0013)); }
)";
// The light (the fragment shaders). The sun comes through the rippling surface and is broken into caustics; that light, and
// no other, falls on everything, shadowed by the reef (a shadow map round what the camera frames), the water filling the
// shade from above and the sand from below. The water takes each color at its own pace with the distance (red first): the
// far reef and the floor melt into the blue.
inline const char* LIGHT_GLSL = R"(
uniform sampler2DShadow uShadowTex;
uniform mat4 uShadowVP;       // (relative to the eye)
uniform float uShadowOn, uShadowTx, uShadowBias;
uniform vec3 uCausS;          // the caustics' two scales (cells a meter) and the mix between them: always about as fine on screen
uniform vec2 uCausO;          // what they are drawn from (the place framed)
uniform float uWarm;          // 1: the haze a warm glow (GOLDEN HOUR)
uniform vec3 uExt;            // how fast the water takes each color
uniform vec3 uBounceC;        // the light the sand sends back up
uniform vec4 uWave;           // the drop: a wave of fluorescence running out from the place framed (its phase, how strong, its length, the light)
uniform vec3 uWaveO;

// a relief from a height (meters): the normal tilted by its slope on the screen
vec3 bump(vec3 n, vec3 p, float h) {
    vec3 px = dFdx(p), py = dFdy(p);
    vec3 r1 = cross(py, n), r2 = cross(n, px);
    float det = dot(px, r1);
    vec3 g = sign(det) * (dFdx(h) * r1 + dFdy(h) * r2);
    vec3 r = abs(det) * n - g;
    float l = dot(r, r);
    return l > 0.0 && l < 1e30 ? r * inversesqrt(l) : n;
}
// the noise in space and its slope
vec4 noise3g(vec3 p) {
    ivec3 i = ivec3(floor(p));
    vec3 f = fract(p), u = f * f * (3.0 - 2.0 * f), du = 6.0 * f * (1.0 - f);
    vec4 l = lattice4(i), m = lattice4(i + ivec3(0, 1, 0));
    float a = l.x, b = l.y, c = m.x, d = m.y, e = l.z, g = l.w, h = m.z, k = m.w;
    float k1 = b - a, k2 = c - a, k3 = e - a, k4 = a - b - c + d, k5 = a - c - e + h, k6 = a - b - e + g, k7 = -a + b + c - d + e - g - h + k;
    return vec4(a + k1 * u.x + k2 * u.y + k3 * u.z + k4 * u.x * u.y + k5 * u.y * u.z + k6 * u.z * u.x + k7 * u.x * u.y * u.z,
                du * vec3(k1 + k4 * u.y + k6 * u.z + k7 * u.y * u.z, k2 + k5 * u.z + k4 * u.x + k7 * u.z * u.x, k3 + k6 * u.x + k5 * u.y + k7 * u.x * u.y));
}
// the same where it shows (k: its weight), else its mean (a light machine; anywhere else worked out all the same)
#ifdef GATED
#define FINE(k, n) ((k) > 0.0 ? (n) : vec4(0.5, 0.0, 0.0, 0.0))
#else
#define FINE(k, n) (n)
#endif
// the noise on a surface of any slope, from three sides (the lattice's texture)
float tri(vec3 p, vec3 w) { return vnoise(p.zy) * w.x + vnoise(p.xz + 17.0) * w.y + vnoise(p.xy + 41.0) * w.z; }
vec3 triW(vec3 n) { vec3 w = pow(abs(n), vec3(4.0)); return w / (w.x + w.y + w.z); }

float shadow(vec3 wp, vec3 n) {
    if (uShadowOn < 0.01) return 1.0;
    vec4 q = uShadowVP * vec4(wp - uEye + n * uShadowBias, 1.0);
    vec3 s = q.xyz * 0.5 + 0.5;
    float edge = max(max(abs(q.x), abs(q.y)), abs(q.z));
    if (edge > 0.98) return 1.0;
#ifdef LOW
    float lit = texture(uShadowTex, s);
#else
    vec4 o = vec4(0.7, 1.5, -0.7, -1.5) * uShadowTx;   // (four reads round it, turned a little)
    float lit = 0.25 * (texture(uShadowTex, vec3(s.xy + o.xy, s.z)) + texture(uShadowTex, vec3(s.xy + o.wx, s.z)) +
                        texture(uShadowTex, vec3(s.xy + o.zw, s.z)) + texture(uShadowTex, vec3(s.xy + o.yz, s.z)));
#endif
    return mix(1.0, lit, uShadowOn * (1.0 - smoothstep(0.8, 0.98, edge)));
}
// The sunlight broken by the surface: 1 on average, dim between the bright threads; a wider sheet of it dims and lifts
// them, so the tile never shows.
vec2 causQ(vec3 wp) { return wp.xz - uCausO + uSunDir.xz / max(uSunDir.y, 0.3) * (SURF0 - wp.y); }
// (never quite its sharpest level, a fold's edge has no antialiasing in the tile itself; its texels rounded where they show)
const float CAUS_N = 768.0;
float causTile(vec2 q, float lod) {
    float n = CAUS_N * exp2(-floor(lod + 0.5));
    vec2 t = q * n + 0.5, i = floor(t), f = t - i;
    q = mix((i + f * f * f * (f * (f * 6.0 - 15.0) + 10.0) - 0.5) / n, q, clamp(lod - 1.0, 0.0, 1.0));
    return textureLod(uCaustTex, q, lod).r;
}
uniform float uCausFine;   // (the floor alone, seen that close)
vec3 caus(vec3 wp) {
    vec2 q = causQ(wp);
#ifdef LOW
    float c = min(mix(texture(uCaustTex, q * uCausS.x).r, texture(uCaustTex, q * uCausS.y).r, uCausS.z), 4.0);
#else
    vec2 r = mat2(0.788, -0.616, 0.616, 0.788) * q * uCausS.x * 0.6 + 0.37;
    float a, b, c = texture(uCaustTex, r).r;
    if (uCausFine > 0.5) {
        float lod = log2(max(max(length(dFdx(q)), length(dFdy(q))) * 500.0, 1e-9));
        a = causTile(q * uCausS.x, max(lod + log2(uCausS.x), 0.6));
        b = causTile(q * uCausS.y, max(lod + log2(uCausS.y), 0.6));
    } else {
        a = texture(uCaustTex, q * uCausS.x).r;
        b = texture(uCaustTex, q * uCausS.y).r;
    }
    c = min(mix(a, b, uCausS.z), 5.0) * (0.55 + 0.45 * min(c, 3.0));
#endif
    c = mix(1.0, c * 1.05 + 0.02, uCaustK * 0.72);
    // (the threads a little warmer than the light between them)
    return max(c, 0.0) * mix(vec3(0.94, 1.0, 1.05), vec3(1.05, 1.0, 0.93), smoothstep(0.6, 2.0, c));
}

// The water along a direction: the open blue below and around, brighter toward the surface, the sun's glow spread in it.
vec3 waterColor(vec3 v) {
    vec3 c = mix(uDeepC, uWaterC, smoothstep(-0.55, 0.32, v.y));
    float s = max(dot(v, uSunDir), 0.0), side = smoothstep(-0.5, 0.9, dot(v, uSunDir));
    float k = smoothstep(-0.05, 0.85, v.y) * mix(0.12, 0.8, side * side);
    c = mix(c, uHazeC, k);
    float warm = uWarm * smoothstep(0.0, 0.4, k + 0.3 * side * side);
    c = c * mix(vec3(1.0), vec3(1.7, 1.12, 0.3), warm);
    c.r += 0.05 * warm;
    c += uSunC * uHazeC * (0.35 * pow(s, 5.0) + 0.5 * pow(s, 24.0));
    float eyeD = SURF0 - uEye.y;
    return c * mix(depthTint(eyeD * 0.8), depthTint(eyeD * 0.3), smoothstep(-0.1, 0.7, v.y));
}
// What the water leaves of a color from its place to the eye, and what it adds
vec3 waterFog(vec3 col, vec3 wp) {
    col = clamp(col, 0.0, 30.0);
    vec3 d = wp - uEye;
    float L = length(d);
    vec3 v = d / max(L, 1e-6);
    col *= depthTint((SURF0 - wp.y) * 0.8);
    float tau = L / uFogD;
    // (a clear water up close, closing in faster further off)
    tau = tau * tau / (tau + 0.35);
    vec3 T = exp(-tau * uExt);
    col = col * T + waterColor(v) * (1.0 - exp(-tau * vec3(1.0, 1.05, 1.1)));
    return mix(col, uBridgeCol, uBridge);
}
// The light on a surface: the broken sun (wrapped round what is soft), the water's own light from above, the sand's from below
vec3 lightOn(vec3 n, vec3 wp, float ao, float soft, float sh) {
    float ndl = dot(n, uSunDir);
    float k = clamp((ndl + soft) / (1.0 + soft), 0.0, 1.0);
    vec3 sun = uSunC * caus(wp) * (k * sh);
    vec3 amb = uShadeC * (0.32 + 0.68 * smoothstep(-0.7, 1.0, n.y)) * ao;
    vec3 back = uBounceC * (max(-n.y * 0.6 + 0.35, 0.0) * ao);
    return sun * mix(0.6, 1.0, ao) + amb + back;
}
vec3 softLight(vec3 n, float ao, vec3 wp) { return lightOn(n, wp, ao, 0.25, shadow(wp, n)); }
// the fluorescence's wave at a place: a swell running outward, two in the view
float waveK(vec3 wp) {
    float r = length((wp - uWaveO) * vec3(1.0, 0.7, 1.0)) / uWave.z;
    float w = 0.5 + 0.5 * cos((r - uWave.x) * 6.2831);
    return mix(1.0, 0.65 + 0.8 * w * w, uWave.y);
}
// what the drop's wave does to the light on the floor: the threads of light glow in the reef's colors as it goes by,
// less and less away from the reef
uniform vec3 uWaveA, uWaveB;
vec3 waveLight(vec3 wp) {
    if (uWave.w < 0.004) return vec3(0.0);
    vec3 d = (wp - uWaveO) / uWave.z;
    float r = length(d), w = 0.5 + 0.5 * cos((r - uWave.x) * 6.2831);
    float c = max(caus(wp).g - 0.35, 0.0);
    return mix(uWaveA, uWaveB, smoothstep(0.3, 2.0, r)) * (w * w * w * (0.25 + 1.1 * c) * exp(-r * 0.5) * uWave.w);
}
)";

// ---------------------------------------------------------------- the caustics' tile, as light makes them: a sheet of
// sunlight, a fine grid, bent by a rippling surface (waves that repeat over the tile), falls on the floor; where it is
// pressed together it is brighter, the threads where it folds over itself. 1 on average.
inline const char* CAUSTIC_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;   // over the tile and a margin round it (0 .. 1)
uniform float uPhase;
out vec2 vFrom, vTo;
const vec2 K[16] = vec2[16](vec2(-2, 1), vec2(-2, -1), vec2(-3, 1), vec2(1, 3), vec2(-1, 4), vec2(-3, -3), vec2(3, 4), vec2(2, 5),
                            vec2(3, -5), vec2(4, -5), vec2(-7, 0), vec2(-6, 3), vec2(5, 5), vec2(1, 8), vec2(2, 8), vec2(-9, 2));
void main() {
    vec2 g = vec2(0.0);
    for (int i = 0; i < 16; i++) {
        float k = length(K[i]);
        g += K[i] / (k * k) * cos(6.2831853 * dot(K[i], aPos) + float(i) * 2.4 + sqrt(k) * uPhase * (i % 3 == 0 ? -0.55 : 0.6));
    }
    vFrom = aPos;
    vTo = aPos + 0.052 * g;
    gl_Position = vec4(vTo * 2.0 - 1.0, 0.0, 1.0);
}
)";
inline const char* CAUSTIC_FS = R"(#version 330 core
in vec2 vFrom, vTo;
out vec4 frag;
void main() {
    vec2 a = dFdx(vFrom), b = dFdy(vFrom), c = dFdx(vTo), d = dFdy(vTo);
    float from = abs(a.x * b.y - a.y * b.x), to = abs(c.x * d.y - c.y * d.x);
    frag = vec4(min(from / max(to, 1e-9), 6.0));
}
)";

// ---------------------------------------------------------------- the water and its surface
// (behind everything: drawn last of the opaque world, only where nothing stands)
inline const char* WATER_VS = R"(#version 330 core
out vec2 vUv;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 1.0, 1.0);
}
)";
// From below the surface is a mirror of the blue, but where a wave leans enough for the sky to come in (and all of it
// overhead): the ripples open bright windows, the sun dancing in them.
inline const char* WATER_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan;
uniform vec3 uSurfC;
uniform vec3 uSeaS;   // the waves' scale, their two octaves' mix
vec2 slope(vec2 p, float px) {
    vec2 g = vec2(0.0);
    float a = 0.17, f = 1.0;
    float t = uTime;
    for (int i = 0; i < 4; i++) {
        float keep = 1.0 - smoothstep(0.15, 0.7, px * f);
        if (keep > 0.0) {
            vec2 q = p * f + vec2(0.31, 0.17) * t * sqrt(f) * (i % 2 == 0 ? 1.0 : -0.8) + float(i) * 13.7;
            float e = 0.25, h = vnoise(q);
            g += vec2(vnoise(q + vec2(e, 0.0)) - h, vnoise(q + vec2(0.0, e)) - h) / e * a * keep;
        }
        p = mat2(0.8, -0.6, 0.6, 0.8) * p;
        f *= 2.1; a *= 0.72;
    }
    return g;
}
void main() {
    vec3 d = normalize(uLook + uCamR * (vUv.x * 2.0 - 1.0) * uTan.x + uCamU * (vUv.y * 2.0 - 1.0) * uTan.y);
    vec3 c = waterColor(d);
    float dist = 1.0e5;
    if (d.y > 0.002) {
        float t = max(0.0, (SURF_Y - uEye.y) / d.y);
        vec2 p = (uEye + d * t).xz - uCausO;
        float px = length(fwidth(p));
        vec2 g = mix(slope(p * uSeaS.x, px * uSeaS.x), slope(p * uSeaS.y, px * uSeaS.y), uSeaS.z);
        vec3 n = normalize(vec3(-g.x, 1.0, -g.y));
        float ci = max(dot(d, n), 0.0);
        float k = 1.0 - 1.777 * (1.0 - ci * ci);         // > 0: the sky comes in (Snell's window)
        vec3 r = reflect(d, n);
        vec3 mir = waterColor(normalize(vec3(r.x, clamp(r.y, -0.22, -0.04), r.z))) * 1.15 + uHazeC * 0.05;
        // (seen through the window: the sky, and the sun broken in it)
        vec3 rf = normalize(1.333 * d + (sqrt(max(k, 0.0)) - 1.333 * ci) * n);
        vec3 sunA = normalize(vec3(uSunDir.x * 1.33, max(uSunDir.y, 0.2), uSunDir.z * 1.33));
        vec3 sky = uSurfC * (0.55 + 0.5 * rf.y) + uSunC * (2.5 * pow(max(dot(rf, sunA), 0.0), 40.0) + 0.5 * pow(max(dot(rf, sunA), 0.0), 6.0));
        float win = smoothstep(-0.16, 0.22, k);
        // the crests' bright threads, seen from under
        float th = smoothstep(0.1, 0.32, length(g)) * 0.25;
        vec3 s = mix(mir + uSurfC * th * 0.45, sky, win);
        float tau = t / uFogD;
        tau = tau * tau / (tau + 0.35);
        c = mix(c, s, exp(-tau * 0.9) * smoothstep(0.002, 0.05, d.y));
        dist = t;
    }
    frag = vec4(mix(c, uBridgeCol, uBridge), dist);
}
)";

// ---------------------------------------------------------------- the seabed
inline const char* GROUND_VS = R"(#version 330 core
layout(location = 0) in vec2 aRA;   // ring 0..1 (log-spaced radius), angle
uniform mat4 uVP;
uniform vec4 uGrid;                 // center xz, inner radius, outer radius
out vec3 vWorld;
out vec3 vN;
out float vRock;
out float vR;
void main() {
    float r = uGrid.z * pow(uGrid.w / uGrid.z, aRA.x);
    vec2 xz = uGrid.xy + vec2(cos(aRA.y), sin(aRA.y)) * r;
    float rk, dummy;
    float h = groundH(xz, rk);
    float e = max(r * 0.015, 0.0004);
    float hx = groundH(xz + vec2(e, 0.0), dummy) - h;
    float hz = groundH(xz + vec2(0.0, e), dummy) - h;
    vN = normalize(vec3(-hx, e, -hz));
    vWorld = vec3(xz.x, h, xz.y);
    vRock = rk;
    vR = length(xz);
    // the planet's curve, far away
    vec2 dc = xz - uEye.xz;
    vec3 wp = vWorld - vec3(0.0, dot(dc, dc) / (2.0 * 6.371e6), 0.0);
    gl_Position = uVP * vec4(wp - uEye, 1.0);
}
)";
inline const char* GROUND_FS = R"(#version 330 core
in vec3 vWorld;
in vec3 vN;
in float vRock;
in float vR;
out vec4 frag;
uniform vec3 uSandC, uSand2C, uRockC, uRock2C, uCrustC, uCrust2C;
uniform float uCover;
uniform vec4 uMark;
uniform vec3 uMarkC;
// the sand's ripples (a height in meters): crests that fork and wander, their lee side steep
float ripples(vec2 p) {
    vec2 q = p * 0.5;
    float warp = 0.55 * vnoiseFine(q) + 0.28 * vnoiseFine(mat2(0.8, -0.6, 0.6, 0.8) * q * 2.03 + 1.7) + 0.52 * vnoiseFine(p * 1.9);
    float r = 0.5 + 0.5 * sin(dot(p, vec2(0.85, 0.53)) * 11.0 + warp * 9.0);
    return r * r * (0.55 + 0.7 * vnoiseFine(p * 0.7 + 3.0));
}
// the grains under the macro lens: rounded, each its own tone (pale quartz, amber, coral pink, a few dark) and its own
// lean to the light; x its dome's height, the normal's tilt in tilt
vec3 grains(vec2 p, out vec2 tilt, out float h, out float ao) {
    vec2 gi = floor(p), gf = fract(p), best = vec2(0.0), rel = vec2(0.0);
    float d1 = 8.0, d2 = 8.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(x, y);
            vec4 h4 = lattice4(ivec3(ivec2(gi + g), 0));
            vec2 rr = g + 0.15 + 0.7 * h4.xz - gf;
            // (not balls: each drawn out its own way)
            float an = h4.w * 6.28;
            vec2 e = vec2(cos(an) * rr.x + sin(an) * rr.y, cos(an) * rr.y - sin(an) * rr.x) * vec2(1.25, 0.85);
            float dd = dot(e, e) * mix(0.75, 1.5, h4.y);
            if (dd < d1) { d2 = d1; d1 = dd; best = gi + g; rel = rr; } else if (dd < d2) d2 = dd;
        }
    float gap = sqrt(d2) - sqrt(d1);
    h = sqrt(max(1.0 - d1 * 1.6, 0.0));
    ao = smoothstep(0.0, 0.22, gap);
    vec4 r1 = lattice4(ivec3(ivec2(best), 3)), r2 = lattice4(ivec3(ivec2(best), 5));
    tilt = -rel * 1.3 + (r1.xz - 0.5) * 0.7;
    float t = r2.x;
    vec3 c = mix(uSandC, uSand2C, r1.y) * (0.75 + 0.5 * r2.z);
    c = mix(c, vec3(0.85, 0.42, 0.3) * uSandC * 1.2, step(0.9, t) * 0.7);
    c = mix(c, uSandC * vec3(0.22, 0.2, 0.22), step(0.965, t) * 0.8);
    return c;
}
void main() {
    vec3 wp = vWorld;
    vec3 n = normalize(vN);
    vec2 p = wp.xz;
    float px = max(length(fwidth(p)), 1e-6);
    float lodF = 1.0 - smoothstep(0.02, 0.14, px);
    float far = smoothstep(33.0, 45.0, length(p - TOWER_C));
    vec3 alb = vec3(0.0), nn = n;
    float rock = 0.0, ao = 1.0, spark = 0.0;
    if (far < 1.0) {
        float fb = fbm(p * 0.9);
        rock = smoothstep(0.32, 0.55, smoothstep(0.08, 0.42, vRock) + (fb - 0.5) * 0.5);
        vec3 sand = vec3(0.0), ns = n;
        if (rock < 1.0) {
            float broad = fbm(p * 0.22 + 3.0), drift = fbm(p * 1.7 - 4.0);
            sand = mix(uSandC, uSand2C, smoothstep(0.3, 0.75, broad));
            // (rubble and dark weed gathered in the hollows: the floor is not one tone)
            float weed = smoothstep(0.52, 0.72, fbm(p * 0.43 + 11.0)) * smoothstep(0.35, 0.65, vnoise(p * 5.0));
            sand *= mix(vec3(1.0), vec3(0.62, 0.66, 0.6), weed * 0.75);
            sand *= 0.86 + 0.28 * drift;
            // (the macro lens: the grains take over from the ripples)
            float lodG = 1.0 - smoothstep(0.00025, 0.0011, px);
            if (lodF > 0.0 && lodG < 1.0) {
                float h0 = ripples(p);
                ns = bump(n, wp - uEye, h0 * 0.03 * lodF);
                ao = mix(1.0, 0.72 + 0.28 * smoothstep(0.0, 0.5, h0), lodF);
                float fine = 1.0 - smoothstep(0.002, 0.012, px);
                sand *= 1.0 + 0.22 * (vnoise(p * 90.0) - 0.5) * fine;
            }
            // grains of two sizes, the coarse ones in drifts
            if (lodG > 0.0) {
                vec2 t1, t2; float h1, h2, a1, a2;
                vec2 gp = p - uMounds[0].xy;
                vec3 c1 = grains(mat2(0.77, -0.64, 0.64, 0.77) * gp * 1500.0, t1, h1, a1);
                vec3 c2 = grains(mat2(0.2, 0.98, -0.98, 0.2) * gp * 620.0, t2, h2, a2);
                float on = smoothstep(0.5, 0.56, vnoise(gp * 190.0) * 0.7 + 0.3 * vnoise(gp * 700.0)) * step(0.25, h2);
                vec3 gc = mix(c1, c2, on);
                vec2 tl = mix(t1, t2, on);
                float ga = mix(a1, a2, on);
                sand = mix(sand, gc * 1.05, lodG);
                ns = normalize(mix(ns, normalize(n + vec3(tl.x, 0.0, tl.y) * 0.85), lodG));
                ao = mix(ao, mix(0.35, 1.0, ga), lodG);
                spark = lodG * ga;
            }
        }
        vec3 rockC = vec3(0.0), nr = n;
        if (rock > 0.0) {
            float r1 = fbm(p * 1.1 + 9.0), r2 = vnoise(p * 4.3), r3 = vnoise(p * 11.0);
            rockC = mix(uRockC, uRock2C, smoothstep(0.35, 0.7, r1)) * (0.75 + 0.4 * r2);
            float cov = fbm(p * 0.55 + 21.0);
            float crust = smoothstep(1.0 - uCover * 0.55, 1.1 - uCover * 0.55, cov + 0.2 * max(n.y, 0.0) + 0.25 * (vnoise(p * 3.1) - 0.5));
            float turf = smoothstep(0.55, 0.7, fbm(p * 1.3 + 4.0)) * smoothstep(0.0, 0.6, uCover);
            rockC = mix(rockC, uCrustC * (0.6 + 0.5 * r2), crust * 0.75);
            rockC = mix(rockC, uCrust2C * (0.55 + 0.5 * r3), turf * (1.0 - crust * 0.6) * 0.8);
            nr = bump(n, wp - uEye, (r1 * 0.35 + r2 * 0.07 + r3 * 0.02 * lodF) * 0.6);
            ao = mix(ao, 0.55 + 0.45 * smoothstep(0.25, 0.6, r2 * 0.6 + r3 * 0.4), rock);
        }
        alb = mix(sand, rockC, rock);
        nn = normalize(mix(ns, nr, rock));
    }
    if (far > 0.0) {
        // the tower's own rock: reef limestone, crusted pink and green, broken into ledges (its life is the corals on it)
        vec3 w = triW(n), q = vec3(wp.x, wp.y * 1.6, wp.z);
        float r1 = tri(q * 0.045 + 9.0, w), r2 = tri(q * 0.13, w), r3 = tri(q * 0.4, w), r4 = tri(q * 1.2, w), r5 = tri(q * 3.7 + 3.0, w);
        float k3 = 1.0 - smoothstep(0.8, 3.0, px), k4 = 1.0 - smoothstep(0.25, 1.0, px), k5 = 1.0 - smoothstep(0.08, 0.32, px);
        vec3 rk = mix(uRockC, uRock2C, smoothstep(0.35, 0.7, r1)) * (0.8 + 0.6 * r2);
        float crust = smoothstep(0.5, 0.58, r2 * 0.45 + 0.3 * r3 + 0.25 * mix(0.5, r4, k4) + 0.12 * max(n.y, 0.0));
        rk = mix(rk, uCrustC * (0.5 + 0.6 * r3), crust * 0.7);
        rk = mix(rk, uCrust2C * (0.45 + 0.6 * r3), smoothstep(0.52, 0.66, tri(q * 0.07 + 4.0, w)) * (1.0 - crust) * 0.75);
        rk *= mix(1.0, 0.65 + 0.7 * r4, k4) * mix(1.0, 0.7 + 0.6 * r5, k5);
        float floorK = smoothstep(-uTowerH + 14.0, -uTowerH + 3.0, wp.y) * step(10.0, uTowerH);
        rk = mix(rk, uSandC * 0.8, floorK);
        alb = mix(alb, rk, far);
        vec3 nb = bump(n, wp - uEye, (r2 * 5.0 + (r3 - 0.5) * 1.9 * k3 + (r4 - 0.5) * 0.7 * k4 + (r5 - 0.5) * 0.22 * k5) * (1.0 - floorK));
        nn = normalize(mix(nn, nb, far));
        ao = mix(ao, 0.45 + 0.55 * smoothstep(0.3, 0.6, r2 * 0.5 + r3 * 0.5), far);
    }
    if (uMark.w > 0.0) {
        float dm = length(p - uMark.xy) / uMark.z;
        alb += uMarkC * uMark.w * exp(-dm * dm) * 0.35;
    }
    ao *= 1.0 - 0.45 * smoothstep(0.02, 0.25, vRock) * (1.0 - rock);
    float sh = shadow(wp, n);
    vec3 L = lightOn(nn, wp, ao, 0.05, sh);
    vec3 col = alb * L;
    // (round the tower the water's light comes from all sides: its flanks are never black)
    col += alb * (uShadeC * 0.55 + uSunC * 0.1) * (far * ao);
    col += alb * waveLight(wp) * mix(0.4, 1.0, ao);
    // (a wet grain here and there turned just so to the sun)
    if (spark > 0.0) {
        vec3 hv = normalize(normalize(uEye - wp) + uSunDir);
        col += uSunC * pow(max(dot(nn, hv), 0.0), 60.0) * 0.5 * spark * sh;
    }
    frag = vec4(waterFog(col, wp), length(wp - uEye));
}
)";

// ---------------------------------------------------------------- corals
inline const char* CORAL_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 aAttr;  // along, param, part, phase
layout(location = 3) in vec4 iA;     // base xyz, size
layout(location = 4) in vec4 iB;     // yaw, grow, seed, kind
layout(location = 5) in vec4 iC;     // color A, sway
layout(location = 6) in vec4 iD;     // color B, glow
uniform mat4 uVP;
uniform vec2 uSurge;   // the water's surge (direction * amount)
uniform float uPulse;  // the drop: the corals breathe with the beat, polyps opening
out vec3 vWorld;
out vec3 vN;
out vec3 vLocal;
out vec4 vAttr;
flat out vec4 vB;
flat out vec4 vC;
flat out vec4 vD;
void main() {
    float g = iB.y;
    float c = cos(iB.x), s = sin(iB.x);
    vec3 p = aPos;
    // growing: from a bud at the foot, the tips last
    float grow = g * (0.25 + 0.75 * smoothstep(0.0, 1.0, g));
    vec3 lp = p * grow * (1.0 + uPulse * 0.04 * aAttr.x);
    vec3 wp = iA.xyz + vec3(c * lp.x + s * lp.z, lp.y, -s * lp.x + c * lp.z) * iA.w;
    vec3 n = vec3(c * aNrm.x + s * aNrm.z, aNrm.y, -s * aNrm.x + c * aNrm.z);
    // the surge sways what is soft (fans, tentacles, whips), more toward the tips
    float sway = iC.w * aAttr.x * aAttr.x * iA.w * grow;
    float ph = aAttr.w * 6.2831 + iB.z * 6.2831;
    float wave = sin(uTime * 0.9 + wp.x * 0.25 + wp.z * 0.2) * 0.75 + 0.25 * sin(uTime * 2.1 + ph);
    wp.xz += uSurge * wave * sway;
    wp.y -= abs(wave) * sway * 0.08;
    vWorld = wp;
    vN = n;
    vLocal = aPos;
    vAttr = aAttr;
    vB = iB; vC = iC; vD = iD;
    gl_Position = uVP * vec4(wp - uEye, 1.0);
}
)";
inline const char* CORAL_FS = R"(#version 330 core
in vec3 vWorld;
in vec3 vN;
in vec3 vLocal;
in vec4 vAttr;
flat in vec4 vB;
flat in vec4 vC;
flat in vec4 vD;
out vec4 frag;
uniform vec3 uRockC, uRock2C, uCrustC, uCrust2C;
uniform float uCover, uPulse;
uniform sampler2D uBrainTex;   // a brain coral's ridges (1) and valleys (0)
void main() {
    int kind = int(vB.w + 0.5);
    vec3 n = normalize(vN);
    if (!gl_FrontFacing) n = -n;
    vec3 A = vC.rgb, B = vD.rgb, alb = A;
    float along = vAttr.x, part = vAttr.z, seed = vB.z * 37.0;
    vec3 G = vec3(0.0);   // the slope of its relief (its own size's units)
    float ao = 1.0, glow = 0.0, thin = 0.0, h = 0.0, wet = 0.15;   // thin: how much light comes through; h: the relief (its own size's units)
    vec3 pdx = dFdx(vLocal), pdy = dFdy(vLocal);
    float px = 1.2 * min(length(pdx), length(pdy)) + 0.25 * max(length(pdx), length(pdy));                             // its own units a pixel: the patterns melt into their mean as they shrink
    if (kind == 0) {
        // brain coral: long ridges winding side by side round narrow valleys, the living green down in them
        vec3 dq = normalize(vLocal - vec3(0.0, 0.1, 0.0));
        vec2 q = normalize(dq.xz + 1e-5) * acos(clamp(dq.y, -1.0, 1.0));   // (laid out from its top: hardly stretched)
        float k = 1.0 - smoothstep(0.012, 0.04, px);
        float w = texture(uBrainTex, q * 0.42 + seed * 0.37).r, ridge = smoothstep(0.12, 0.8, w);
        float teeth = 0.5 + 0.5 * sin(dot(vLocal, vec3(1.0, 0.7, 1.3)) * 190.0);
        vec3 valley = mix(A, B, 0.85) * 0.62, crest = mix(mix(A, B, 0.35), vec3(0.95, 0.75, 0.5), 0.28);
        alb = mix(valley, crest, ridge) * (0.85 + 0.3 * vnoise3(vLocal * 5.0 + seed));
        alb *= 1.0 - 0.12 * teeth * (1.0 - smoothstep(0.003, 0.01, px)) * ridge;
        h = ridge * 0.03 * k;
        ao = mix(0.42, 1.0, ridge) * mix(0.45, 1.0, smoothstep(0.0, 0.4, along));
        glow = ridge * 0.6;
        thin = 0.15 * ridge;
    } else if (kind == 1) {
        // staghorn: the color deepening down the branches, pale translucent tips, corallites like small cups
        float k = 1.0 - smoothstep(0.004, 0.02, px);
        vec4 N = FINE(k, noise3g(vLocal * 62.0 + seed));
        float dots = N.x;
        alb = mix(A * 0.8, B, smoothstep(0.35, 0.95, along));
        alb = mix(alb, mix(B, vec3(1.0, 0.97, 0.9), 0.6), smoothstep(0.86, 1.0, along));
        alb *= 1.0 + 0.4 * (dots - 0.5) * k;
        G = N.yzw * (62.0 * 0.007 * k);
        ao = mix(0.35, 1.0, smoothstep(0.0, 0.6, along));
        glow = smoothstep(0.6, 1.0, along);
        thin = 0.15 + 0.75 * smoothstep(0.6, 1.0, along);
    } else if (kind == 2) {
        // table coral: a plate of small upright branchlets, growing in rings, its rim pale and thin
        float k = 1.0 - smoothstep(0.008, 0.03, px);
        vec4 N = FINE(k, noise3g(vLocal * vec3(34.0, 10.0, 34.0) + seed));
        float dots = N.x, rad = sin(vAttr.y * 6.2831 * 46.0 + vnoise3(vLocal * 6.0) * 3.0);
        alb = mix(A * 0.85, B, smoothstep(0.5, 1.0, along));
        alb = mix(alb, mix(B, vec3(1.0), 0.5), smoothstep(0.93, 1.0, along));
        alb *= 1.0 + k * (0.7 * (dots - 0.5) + 0.07 * rad);
        // (seen close, the branchlets' own cups; the plate's older heart mottled, a few of its rings paler)
        float kf = 1.0 - smoothstep(0.0025, 0.008, px), fine = kf > 0.0 ? vnoise3(vLocal * 110.0) : 0.5;
        alb *= 1.0 + 0.7 * kf * (fine - 0.5);
        alb *= 0.72 + 0.4 * vnoise3(vLocal * 5.0 + seed) + 0.12 * sin(along * 26.0 + 3.0 * vnoise3(vLocal * 3.0));
        G = N.yzw * vec3(34.0, 10.0, 34.0) * (0.016 * k);
        ao = mix(0.65, 1.0, smoothstep(0.3, 0.6, mix(0.5, dots, k)));
        if (part > 0.5) { alb = A * 0.55; ao = 0.55; }
        glow = smoothstep(0.7, 1.0, along) * (1.0 - part);
        thin = 0.35 * smoothstep(0.4, 1.0, along);
    } else if (kind == 3) {
        if (part < 0.5) {
            float r = along, a = vAttr.y;
            vec2 q = vec2(a * r * 24.0, r * 18.0) + seed;
            vec2 ci = floor(q), cf = fract(q);
            float d1 = 8.0, d2 = 8.0;
            for (int y = -1; y <= 1; y++)
                for (int x = -1; x <= 1; x++) {
                    vec2 gg = vec2(x, y);
                    vec2 rr = gg + 0.15 + 0.7 * hash2(ci + gg) - cf;
                    float d = dot(rr, rr);
                    if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
                }
            float edge = sqrt(d2) - sqrt(d1);
            float wv = 0.16 + 0.1 * (1.0 - r) + smoothstep(0.02, 0.08, px) * 0.3;
            float main = abs(fract(a * 2.2 + 0.5) - 0.5) / 2.2 * r * 8.5;
            float on = max(smoothstep(wv, wv * 0.4, edge), smoothstep(0.09, 0.04, main) * step(r, 0.92));
            on = max(on, smoothstep(0.955, 0.975, r));
#ifndef SOLID
            if (on < 0.5) discard;
#endif
            alb = mix(A * 0.8, B, smoothstep(0.2, 1.0, r)) * (0.7 + 0.5 * smoothstep(wv, 0.0, edge));
            ao = mix(0.75, 1.0, r);
            glow = 0.5;
            thin = 0.95;
        } else alb = A * 0.6;
    } else if (kind == 4) {
        // tube sponges: ribbed, pitted, soft walls the light comes through near the lip, dark inside
        float k = 1.0 - smoothstep(0.006, 0.03, px);
        vec4 N = FINE(k, noise3g(vLocal * 40.0 + seed)), M = noise3g(vLocal * vec3(17.0, 5.0, 17.0) + seed);
        float pits = N.x, rib = M.x;
        alb = mix(A * 0.8, mix(A, B, 0.55), smoothstep(0.5, 1.0, along)) * (0.75 + 0.5 * rib);
        alb *= 1.0 - 0.35 * smoothstep(0.55, 0.75, pits) * k;
        G = M.yzw * vec3(17.0, 5.0, 17.0) * 0.028 - N.yzw * (40.0 * 0.01 * k * smoothstep(0.4, 0.6, pits));
        ao = mix(0.35, 1.0, smoothstep(0.0, 0.5, along)) * mix(0.75, 1.0, smoothstep(0.3, 0.6, rib));
        thin = 0.6 * smoothstep(0.45, 1.0, along);
        glow = smoothstep(0.8, 1.0, along) * 0.5 * (1.0 - part);
        if (part > 0.5) { alb = A * 0.35; ao = 0.3; thin = 0.25; glow = 0.0; }
    } else if (kind == 5) {
        // the polyp, the anemone: a column striped with light, a crown of glassy tentacles, a jewel at each tip
        wet = 0.55;
        if (part < 0.5) {
            float st = 0.5 + 0.5 * sin(atan(vLocal.z, vLocal.x) * 24.0 + 1.5 * vnoise3(vLocal * 14.0));
            float disc = smoothstep(0.1, 0.125, vLocal.y), rr = length(vLocal.xz);
            alb = mix(A * 0.55, mix(A, vec3(1.0, 0.92, 0.8), 0.45), st * 0.6) * (0.7 + 0.5 * vnoise3(vLocal * 30.0));
            alb = mix(alb, mix(B, vec3(1.0, 0.95, 0.7), 0.4 * st), disc);
            alb = mix(alb, A * 0.25, disc * smoothstep(0.045, 0.02, rr));   // its mouth
            ao = mix(0.6, 0.85, disc);
            thin = 0.35;
            glow = 0.3 * disc;
        } else {
            float tip = smoothstep(0.7, 0.95, along);
            // (rings and flecks under the skin)
            float ring = smoothstep(0.55, 0.8, vnoise3(vec3(along * 15.0, vAttr.w * 40.0, vAttr.y * 3.0)));
            alb = mix(B * 0.55, B, smoothstep(0.0, 0.7, along));
            alb = mix(alb, mix(B, vec3(1.0, 0.98, 0.85), 0.65), ring * 0.55 * (1.0 - tip));
            alb = mix(alb, mix(A, vec3(1.0), 0.18) * 1.15, tip);
            ao = mix(0.3, 1.0, smoothstep(0.0, 0.7, along));
            glow = 0.15 + 0.85 * tip;
            thin = 0.55 + 0.45 * tip;
        }
    } else if (kind == 7) {
        // a stone of reef rock: pitted limestone, crusting over (pink coralline, green turf) on its top
        vec3 lp = vLocal * 3.0 + seed;
        float k3 = 1.0 - smoothstep(0.01, 0.05, px), k4 = 1.0 - smoothstep(0.004, 0.018, px);
        vec4 n1 = noise3g(lp * 1.9), n2 = noise3g(lp * 5.0), n3 = FINE(k3, noise3g(lp * 13.0)), n4 = FINE(k4, noise3g(lp * 34.0));
        float r0 = vnoise3(lp * 0.8 + 3.0), r1 = n1.x, r2 = n2.x, r3 = n3.x, r4 = n4.x;
        alb = mix(uRockC, uRock2C, smoothstep(0.3, 0.75, r1)) * (0.6 + 0.55 * r2 + 0.3 * (r3 - 0.5) * k3);
        float pit = smoothstep(0.62, 0.74, r3 * 0.6 + r2 * 0.4) * k3;
        float top = smoothstep(0.0, 0.8, n.y);
        float cov = max(uCover, 0.22);
        float crust = smoothstep(1.0 - cov * 0.7, 1.12 - cov * 0.7, r0 * 0.8 + 0.35 * top);
        float turf = smoothstep(0.5, 0.75, r1 * 0.7 + 0.35 * top + 0.25 * (r3 - 0.5));
        alb = mix(alb, uCrustC * (0.55 + 0.55 * r2), crust * 0.75);
        alb = mix(alb, uCrust2C * (0.35 + 0.65 * r4), turf * (1.0 - 0.6 * crust) * 0.55);
        alb *= 1.0 - 0.45 * pit;
        alb *= 1.0 + 0.35 * (r4 - 0.5) * k4;
        G = 3.0 * (n1.yzw * (1.9 * 0.07) + n2.yzw * (5.0 * 0.036) + n3.yzw * (13.0 * 0.014 * k3 * (1.0 - 2.0 * pit)) + n4.yzw * (34.0 * 0.0045 * k4));
        ao = mix(0.4, 1.0, smoothstep(0.0, 0.5, along)) * (1.0 - 0.5 * pit) * mix(0.75, 1.0, smoothstep(0.3, 0.6, r2));
    } else {
        // sea whips: rods bristling with polyps, paler toward their tips
        float k = 1.0 - smoothstep(0.004, 0.02, px);
        vec4 N = FINE(k, noise3g(vLocal * 80.0 + seed));
        float dots = N.x;
        alb = mix(A * 0.75, B, smoothstep(0.1, 1.0, along)) * (1.0 + 0.5 * (dots - 0.5) * k);
        G = N.yzw * (80.0 * 0.006 * k);
        ao = mix(0.5, 1.0, along);
        glow = along;
        thin = 0.6;
    }
    if (h != 0.0) n = bump(n, vLocal, h);
    {
        float c = cos(vB.x), si = sin(vB.x);
        G = vec3(c * G.x + si * G.z, G.y, -si * G.x + c * G.z);
        n = normalize(n - (G - n * dot(G, n)));
    }
    float sh = shadow(vWorld, normalize(vN));
    vec3 v = normalize(vWorld - uEye);
    vec3 col = alb * lightOn(n, vWorld, ao, 0.25 + 0.35 * thin, sh);
    // the sun behind it: what is thin lights up from within, more so against the light
    if (thin > 0.0) {
        float back = max(-dot(n, uSunDir), 0.0) * 0.5 + 0.7 * pow(max(dot(v, uSunDir), 0.0), 2.0) + 0.12;
        vec3 thr = alb * alb * 1.6 + alb * 0.25;
        col += thr * uSunC * caus(vWorld) * (thin * back * mix(0.3, 1.0, sh)) * ao;
    }
    // a wet skin: the water's light along its edges, the sun on its curves
    float fr = pow(1.0 - max(dot(n, -v), 0.0), 3.5);
    col += uHazeC * fr * (0.1 + 0.25 * wet) * ao;
    vec3 hv = normalize(uSunDir - v);
    col += uSunC * pow(max(dot(n, hv), 0.0), 45.0) * wet * 0.35 * sh;
    // its fluorescence: at night, and the drop's waves of it
    float w = waveK(vWorld);
    vec3 fc = mix(B, B * B * 1.3, 0.35);
    col += fc * (glow * uGlowK * w * vD.w) * mix(0.5, 1.0, ao);
    col += mix(alb, fc, 0.5) * ((glow * 0.8 + 0.04) * uWave.w * w * vD.w) * mix(0.3, 1.0, ao);
    frag = vec4(waterFog(col, vWorld), length(vWorld - uEye));
}
)";

// ---------------------------------------------------------------- the shadow map
inline const char* SHADOW_FS = R"(#version 330 core
flat in vec4 vB;
in vec3 vLocal;
in vec4 vAttr;
void main() {
    // (a sea fan lets half the light through)
    if (int(vB.w + 0.5) == 3 && vAttr.z < 0.5 && fract(vAttr.x * 9.0) > 0.45) discard;
}
)";

// ---------------------------------------------------------------- fish and the manta
inline const char* FISH_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 aAttr;
layout(location = 3) in vec4 iA;    // position, size
layout(location = 4) in vec4 iB;    // direction, swim phase
layout(location = 5) in vec4 iC;    // species, swim amount, bank, alpha
uniform mat4 uVP;
out vec3 vWorld;
out vec3 vN;
out vec3 vLocal;
out vec4 vAttr;
flat out vec4 vC;
void main() {
    vec3 fwd = normalize(iB.xyz);
    vec3 side = normalize(cross(fwd, vec3(0.0, 1.0, 0.0)) + vec3(1e-4, 0.0, 0.0));
    vec3 up = cross(side, fwd);
    float b = iC.z;
    vec3 up2 = up * cos(b) + side * sin(b), side2 = side * cos(b) - up * sin(b);
    vec3 p = aPos, n = aNrm;
    int sp = int(iC.x + 0.5);
    if (sp == 7) {
        // the manta: x the span, z the body (head +z); its wings beat slowly, a wave running out to the tips
        float ax = abs(p.x);
        float k = pow(ax, 1.5);
        float ph = iB.w - ax * 1.4;
        p.y += 0.24 * k * sin(ph) * (aAttr.z > 0.5 ? 0.0 : 1.0);
        float dy = 0.36 * pow(ax, 0.5) * sin(ph) * sign(p.x) - 0.24 * k * cos(ph) * 1.4 * sign(p.x);
        n = normalize(n + vec3(-dy, 0.0, 0.0) * (aAttr.z > 0.5 ? 0.0 : 1.0));
        if (aAttr.z > 0.5) p.x += 0.05 * sin(iB.w * 0.5 + p.z * 3.0) * (-p.z - 0.42);
        // local: x -> -side, y -> up, z -> forward (a right-handed frame: the faces keep their sides)
        vec3 wp = iA.xyz + (-side2 * p.x + up2 * p.y + fwd * p.z) * iA.w;
        vWorld = wp;
        vN = -side2 * n.x + up2 * n.y + fwd * n.z;
    } else {
        // a fish: x along the body (nose +x); it swims with a wave down its body, stronger at the tail
        float tailK = smoothstep(0.35, -0.75, p.x);
        float wave = sin(p.x * 7.0 - iB.w) * iC.y * tailK;
        p.z += wave * 0.16;
        n.x -= cos(p.x * 7.0 - iB.w) * iC.y * tailK * 0.5 * sign(n.z + 1e-4);
        vec3 wp = iA.xyz + (fwd * p.x + up2 * p.y + side2 * p.z) * iA.w;
        vWorld = wp;
        vN = fwd * n.x + up2 * n.y + side2 * n.z;
    }
    vLocal = aPos;
    vAttr = aAttr;
    vC = iC;
    gl_Position = uVP * vec4(vWorld - uEye, 1.0);
}
)";
inline const char* FISH_FS = R"(#version 330 core
in vec3 vWorld;
in vec3 vN;
in vec3 vLocal;
in vec4 vAttr;
flat in vec4 vC;
out vec4 frag;
uniform float uFishGlow;
uniform vec3 uRimC;
vec3 C(float r, float g, float b) { return pow(vec3(r, g, b), vec3(2.2)); }
float band(float x, float a, float b, float w) { return smoothstep(a - w, a + w, x) * (1.0 - smoothstep(b - w, b + w, x)); }
void main() {
    int sp = int(vC.x + 0.5);
    vec3 n = normalize(vN);
    if (!gl_FrontFacing) n = -n;
    float part = vAttr.z;
    float x = vLocal.x, y = vLocal.y, ny = vAttr.y;
    vec3 alb;
    float belly = smoothstep(0.0, -0.8, ny) * (part < 0.5 ? 1.0 : 0.0);
    if (sp == 7) {
        // the manta: ink above with pale shoulder marks, white below
        bool top = gl_FrontFacing;
        alb = top ? C(0.12, 0.15, 0.22) : C(0.93, 0.95, 0.97);
        if (top) {
            float sh = exp(-sq((abs(x) - 0.3) / 0.13) - sq((vLocal.z - 0.12) / 0.12));
            alb = mix(alb, C(0.75, 0.8, 0.85), sh * 0.7);
        }
        if (part > 0.5) alb = C(0.1, 0.12, 0.16);
    } else if (sp == 0) { // chromis: blue-green, iridescent
        alb = mix(C(0.1, 0.75, 0.75), C(0.2, 0.45, 1.0), smoothstep(-0.5, 0.8, ny));
        alb = mix(alb, C(0.65, 0.95, 0.9), belly * 0.6);
        if (part > 0.5) alb = C(0.15, 0.6, 0.85);
    } else if (sp == 1) { // anthias: orange pink, lilac fins
        alb = mix(C(1.0, 0.45, 0.35), C(1.0, 0.62, 0.3), smoothstep(-0.6, 0.6, ny));
        alb = mix(alb, C(1.0, 0.85, 0.7), belly * 0.5);
        if (part > 0.5) alb = C(0.85, 0.45, 0.85);
    } else if (sp == 2) { // yellow tang
        alb = C(1.0, 0.86, 0.1);
        alb = mix(alb, C(1.0, 0.95, 0.6), belly * 0.3);
        if (part > 0.5) alb = C(1.0, 0.8, 0.05);
    } else if (sp == 3) { // blue tang: royal blue, a dark scribble, a yellow tail
        alb = C(0.1, 0.35, 1.0);
        float scrib = band(ny, 0.05, 0.75, 0.06) * band(x, -0.38, 0.28, 0.05) * smoothstep(0.1, 0.0, abs(ny - 0.45 - 0.35 * x) - 0.22);
        alb = mix(alb, C(0.04, 0.05, 0.15), scrib);
        alb = mix(alb, C(1.0, 0.85, 0.1), smoothstep(-0.36, -0.44, x) * (part < 0.5 ? 1.0 : 0.0));
        if (part > 0.5) alb = part < 1.5 ? C(1.0, 0.85, 0.1) : C(0.05, 0.08, 0.25);
    } else if (sp == 4) { // moorish idol: white and yellow under two black bands, a long white streamer
        alb = mix(C(1.0, 0.97, 0.88), C(1.0, 0.86, 0.25), smoothstep(-0.1, -0.35, x));
        float b1 = band(x, 0.05, 0.25, 0.015), b2 = band(x, -0.33, -0.2, 0.015);
        alb = mix(alb, C(0.06, 0.06, 0.08), max(b1, b2));
        if (part > 0.5) alb = part < 1.5 ? C(0.06, 0.06, 0.08) : C(1.0, 0.98, 0.92);
    } else if (sp == 5) { // parrotfish: teal with pink scale edges, a pink face
        float sc = smoothstep(0.35, 0.45, abs(fract(x * 14.0 + abs(ny) * 3.0) - 0.5));
        alb = mix(C(0.1, 0.8, 0.65), C(1.0, 0.5, 0.65), sc * 0.45);
        alb = mix(alb, C(1.0, 0.55, 0.7), smoothstep(0.3, 0.42, x) * 0.7);
        if (part > 0.5) alb = C(0.2, 0.55, 0.95);
    } else { // clownfish: orange, three white bands edged in black
        alb = C(1.0, 0.42, 0.05);
        float b1 = band(x, 0.12, 0.22, 0.01), b2 = band(x, -0.12, 0.0, 0.01), b3 = band(x, -0.46, -0.4, 0.01);
        float wb = max(max(b1, b2), b3);
        float edge = max(max(band(x, 0.1, 0.24, 0.01), band(x, -0.14, 0.02, 0.01)), band(x, -0.48, -0.38, 0.01)) - wb;
        alb = mix(alb, C(0.05, 0.03, 0.03), sat(edge) * (part < 0.5 ? 1.0 : 0.0));
        alb = mix(alb, C(1.0, 1.0, 1.0), wb * (part < 0.5 ? 1.0 : 0.0));
        if (part > 0.5) alb = mix(C(1.0, 0.45, 0.05), C(0.05, 0.03, 0.03), smoothstep(0.75, 0.95, abs(ny)));
    }
    // the tail's fork
    if (part > 0.5 && part < 1.5 && vAttr.w > 0.0) {
        float u = -vAttr.x;
        if (u > 1.0 - vAttr.w * 0.5 * (1.0 - abs(ny))) discard;
    }
    // an eye on each side
    if (sp != 7 && part < 0.5) {
        float ex = x - 0.36, ey = y - 0.045;
        float e = length(vec2(ex, ey * 1.1));
        alb = mix(alb, C(1.0, 1.0, 0.95), smoothstep(0.042, 0.032, e));
        alb = mix(alb, C(0.02, 0.02, 0.04), smoothstep(0.03, 0.022, e));
    }
    float ao = part > 0.5 ? 0.85 : 1.0;
    vec3 col = alb * softLight(n, ao, vWorld);
    col += uRimC * pow(1.0 - max(dot(n, normalize(uEye - vWorld)), 0.0), 3.0) * 0.44;   // (the water's light along its back)
    col += alb * uFishGlow * 0.25;
    col = waterFog(col, vWorld);
    frag = vec4(col, length(vWorld - uEye));
}
)";

// ---------------------------------------------------------------- bubbles, coral seeds, specks (billboards)
inline const char* GLOW_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA;   // position, size
layout(location = 2) in vec4 aB;   // color, alpha
layout(location = 3) in vec4 aC;   // mode, seed
uniform mat4 uVP;
uniform vec3 uCamR, uCamU;
uniform float uMinPx;
out vec2 vLocal;
out vec3 vWorld;
flat out vec4 vB;
flat out vec4 vC;
void main() {
    float dist = length(aA.xyz - uEye);
    float size = max(aA.w, dist * uMinPx);
    vec3 wp = aA.xyz + (uCamR * aPos.x + uCamU * aPos.y) * size;
    if (aC.x > 3.5) {   // a far fish: a small body along its way (seen end on, short)
        vec2 d = aC.zw, u = d / max(length(d), 1e-4);
        float len = max(length(d), 0.35);
        vec2 q = u * aPos.x * len + vec2(-u.y, u.x) * aPos.y * 0.36;
        wp = aA.xyz + (uCamR * q.x + uCamU * q.y) * size;
    }
    vLocal = aPos;
    vWorld = aA.xyz;
    vB = vec4(aB.rgb, aB.a * min(1.0, aA.w / max(size, 1e-5)));
    vC = aC;
    gl_Position = uVP * vec4(wp - uEye, 1.0);
}
)";
inline const char* GLOW_FS = R"(#version 330 core
in vec2 vLocal;
in vec3 vWorld;
flat in vec4 vB;
flat in vec4 vC;
out vec4 frag;
void main() {
    float r = length(vLocal);
    if (r > 1.0) discard;
    int mode = int(vC.x + 0.5);
    float L = length(vWorld - uEye);
    float fogK = exp(-L / uFogD);
    vec3 c;
    float a;
    if (mode == 0) {
        // a bubble: a clear ball, its rim bright, a highlight up toward the sun
        float rim = smoothstep(0.62, 0.93, r) * smoothstep(1.0, 0.93, r);
        float hi = smoothstep(0.32, 0.12, length(vLocal - vec2(-0.32, 0.38)));
        float body = 0.12 * smoothstep(1.0, 0.0, r);
        a = (rim * 0.85 + hi + body) * vB.a;
        c = mix(vB.rgb, vec3(1.0), 0.35 + 0.65 * hi);
    } else if (mode == 1) {
        // a coral seed: a soft glowing bead
        float core = exp(-r * r * 12.0), halo = exp(-r * r * 3.5) * 0.45;
        a = min(1.0, core * 1.2 + halo) * vB.a;
        c = mix(vB.rgb * 1.8, vec3(1.6), core * 0.6);
    } else if (mode == 3) {
        // a coral egg bundle: a bright grain in a faint glow (it keeps glowing through the water a while)
        float core = exp(-r * r * 26.0), halo = exp(-r * r * 5.0) * 0.28;
        a = min(1.0, core + halo) * vB.a;
        c = mix(vB.rgb * 1.9, vec3(3.0, 2.6, 2.3), core);
        fogK = max(fogK, 0.4 * exp(-L / (uFogD * 3.0)));
    } else if (mode == 4) {
        vec2 p = vLocal;
        float body = abs(p.y) - 0.95 * sqrt(max(1.0 - sq((p.x - 0.15) / 0.85), 0.0)) * smoothstep(-1.0, 0.2, p.x);
        float tail = max(abs(p.y) - 0.8 * smoothstep(-0.45, -1.0, p.x), p.x + 0.45);
        a = max(smoothstep(0.15, -0.15, body), smoothstep(0.15, -0.15, tail) * 0.8) * vB.a;
        c = vB.rgb * (0.75 + 0.5 * smoothstep(-0.6, 0.6, p.y));
    } else {
        // a speck drifting in the water
        a = exp(-r * r * 6.0) * vB.a;
        c = vB.rgb;
    }
    c = mix(waterColor(normalize(vWorld - uEye)), c, fogK);
    a *= 0.35 + 0.65 * fogK;
    c = mix(c, uBridgeCol, uBridge);
    frag = vec4(c * a, a);
}
)";

// ---------------------------------------------------------------- the shafts: the caustics' light seen in the water's depth
// (at half the resolution: marched along each view ray up to what it meets, in the reef's shadow too)
inline const char* SHAFT_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWorld;
uniform vec3 uLook, uCamR, uCamU;
uniform vec2 uTan;
uniform vec4 uShaft;   // how far (meters), the beams' scale, the steps, how far on to twice that scale
void main() {
    vec3 d = normalize(uLook + uCamR * (vUv.x * 2.0 - 1.0) * uTan.x + uCamU * (vUv.y * 2.0 - 1.0) * uTan.y);
    float far = min(texture(uWorld, vUv).a, uShaft.x);
    if (d.y > 0.0) far = min(far, (SURF_Y - uEye.y) / d.y);
    // (its start in the step ordered over 4 x 4 pixels, averaged by the composite)
    ivec2 b = ivec2(gl_FragCoord.xy) & 3;
    int x = b.x ^ b.y, o = ((x & 1) << 3) | ((b.y & 1) << 2) | (x & 2) | ((b.y & 2) >> 1);
    float j = (float(o) + 0.5) / 16.0;
    float n = uShaft.z, sum = 0.0, wsum = 0.0, dt = 1.0 / n;
    for (int i = 0; i < 20; i++) {
        if (float(i) >= n) break;
        float u = (float(i) + j) * dt, t = far * u * u;
        vec3 p = uEye + d * t;
        vec2 q = causQ(p) * uShaft.y;
        // (two scales, one fading into the other as the view widens)
        float c = mix(textureLod(uCaustTex, q, 3.5).r, textureLod(uCaustTex, q * 2.0, 3.5).r, uShaft.w);
        c = smoothstep(0.75, 2.2, c) * 1.5;
        vec4 s = uShadowVP * vec4(p - uEye, 1.0);
        if (uShadowOn > 0.5 && max(abs(s.x), max(abs(s.y), abs(s.z))) < 0.97) c *= texture(uShadowTex, s.xyz * 0.5 + 0.5);
        float w = 2.0 * u * dt * exp(-1.4 * t / uShaft.x) * exp(-max(uSunDir.y, 0.0) * 0.0);
        sum += c * w;
    }
    // (brighter toward the sun, and for a longer way through the water)
    float s = dot(d, uSunDir);
    frag = vec4(sum * far / uShaft.x * (0.45 + 1.6 * pow(max(s * 0.5 + 0.5, 0.0), 6.0)), 0.0, 0.0, 1.0);
}
)";

// (the shafts' ordered steps averaged out, 4 x 4 pixels)
inline const char* SOFT_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
void main() {
    vec2 p = 1.0 / vec2(textureSize(uTex, 0)), c = vUv - 0.5 * p;
    frag = 0.25 * (texture(uTex, c + p) + texture(uTex, c - p) + texture(uTex, c + vec2(p.x, -p.y)) + texture(uTex, c + vec2(-p.x, p.y)));
}
)";

// ---------------------------------------------------------------- the lens: the world out of focus, at half the resolution
// rgb the blurred world, a how far out of focus (0 .. 1)
inline const char* LENS_GLSL = R"(
uniform float uFocus;
uniform vec3 uLens;      // the blur's radius beyond the focus and short of it (pixels of this buffer), how deep the focus is
float cocOf(float d) {
    float k = uFocus / max(d, 1e-6);
    float f = max(1.0 - k - uLens.z, 0.0) * uLens.x, b = max(k - 1.0 - uLens.z, 0.0) * uLens.y * 2.0;
    return min(max(f, b), max(uLens.x, uLens.y));
}
)";

// (the world halved first: its blur reads four times less; the distance is the pixel's own, not a mean across an edge)
inline const char* HALF_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWorld;
void main() {
    vec2 p = 0.5 / vec2(textureSize(uWorld, 0));
    vec4 a = texture(uWorld, vUv - p), b = texture(uWorld, vUv + p), c = texture(uWorld, vUv + vec2(p.x, -p.y)), d = texture(uWorld, vUv + vec2(-p.x, p.y));
    frag = vec4(min((a.rgb + b.rgb + c.rgb + d.rgb) * 0.25, vec3(4.0)), min(min(a.a, b.a), min(c.a, d.a)));
}
)";
inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWorld;
uniform vec4 uWellUv;
uniform float uWell;     // the blur behind the well (pixels)
uniform float uTaps;
uniform vec4 uCalm[2];   // behind the HUD's columns: a calmer water (uv)
float calm(vec2 uv) {
    float k = 0.0;
    for (int i = 0; i < 2; i++) {
        vec2 q = max(max(uCalm[i].xy - uv, uv - uCalm[i].zw), 0.0);
        k = max(k, 1.0 - smoothstep(0.0, 0.09, length(q)));
    }
    return k;
}
void main() {
    vec2 px = 1.0 / vec2(textureSize(uWorld, 0));
    vec4 w = texture(uWorld, vUv);
    float c0 = cocOf(w.a);
    vec2 dw = max(max(uWellUv.xy - vUv, vUv - uWellUv.zw), 0.0);
    float well = max((1.0 - smoothstep(0.0, 0.01, length(dw))) * uWell, calm(vUv) * uWell * 0.6);
    float R = max(max(uLens.x, uLens.y), well);
    if (R < 0.3) { frag = vec4(w.rgb, 0.0); return; }
    vec3 acc = w.rgb;
    float sum = 1.0, near = 0.0;
    float j = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2831;
    for (int i = 0; i < 40; i++) {
        if (float(i) >= uTaps) break;
        float a = float(i) * 2.39996 + j, r = sqrt((float(i) + 0.5) / uTaps) * R;
        vec4 s = texture(uWorld, vUv + vec2(cos(a), sin(a)) * r * px);
        float cs = cocOf(s.a);
        // (what is behind spreads no further than the blur here; what is out of focus spreads over the rest)
        float ci = s.a > w.a ? min(cs, max(c0, 0.0)) : cs;
        float k = max(smoothstep(r - 1.0, r + 1.0, ci), smoothstep(r - 1.0, r + 1.0, well));
        acc += s.rgb * k;
        sum += k;
        if (s.a < w.a) near += k * step(1.0, cs);
    }
    frag = vec4(acc / sum, clamp(max(max(smoothstep(0.4, 1.6, c0), near / uTaps * 1.6), calm(vUv) * 0.85 * step(0.1, uWell)), 0.0, 1.0));
}
)";

// ---------------------------------------------------------------- composite: the lens, the shafts, the film
inline const char* COMP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWorld, uBlurT, uShaftT;
uniform vec3 uRayC, uLift, uGain;
uniform float uRays, uSat, uExpo, uContrast, uBridge;
uniform vec4 uWellUv;
uniform float uWell;
void main() {
    vec4 w = texture(uWorld, vUv);
    vec4 b = texture(uBlurT, vUv);   // (low effects: the world at half the resolution, behind the well only)
#ifdef LOW
    b.a = 0.0;
#endif
    vec2 dw = max(max(uWellUv.xy - vUv, vUv - uWellUv.zw), 0.0);
    float well = (1.0 - smoothstep(0.0, 0.008, length(dw))) * step(0.1, uWell);
    vec3 c = mix(w.rgb, b.rgb, max(b.a, well));
    vec2 hp = 1.0 / vec2(textureSize(uShaftT, 0));
    float s = texture(uShaftT, vUv + 0.5 * hp).r;
    c += uRayC * s * uRays;
    // the lens falls off toward its corners, the floor's near edge in the shade
    vec2 q = (vUv - vec2(0.5, 0.56)) * vec2(1.0, 0.95);
    c *= 1.0 - 0.75 * smoothstep(0.1, 0.62, dot(q, q) * 1.5) * (1.0 - uBridge);
    // (the floor's near edge in the shade, where the section and the universe's name are read)
    c *= mix(0.55, 1.0, smoothstep(0.0, 0.3, vUv.y + 0.25 * smoothstep(0.1, 0.4, vUv.x))) * (1.0 - uBridge) + uBridge;
    // the film: contrast round a middle tone, its shadows and lights each their own tint, the lights rolled off
    c *= uExpo;
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = max(mix(vec3(l), c, uSat), 0.0);
    vec3 g = pow(c / 0.18, vec3(uContrast)) * 0.18;
    g = g * mix(uLift, uGain, smoothstep(0.02, 0.5, l));
    g = (g * (1.0 + g * 0.18)) / (1.0 + g * 0.72);
    c = mix(g, c, uBridge);
    frag = vec4(c, 1.0);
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
    float dw = box(w, vec2(0.0), vec2(5.0, 10.0)) - 0.12;
    // a clean pane, a soft shadow round it
    float a = max(uWellA * (1.0 - smoothstep(-0.03, 0.03, dw)), 0.4 * exp(-max(dw, 0.0) * 1.7));
    for (int i = 0; i < 2; i++) {
        vec4 r = i == 0 ? uColL : uColR;
        float dc = box(w, (r.xy + r.zw) * 0.5, (r.zw - r.xy) * 0.5);
        a = max(a, uColA * (1.0 - smoothstep(-1.5, 2.6, dc)));
    }
    // the well's own glass: a little lighter toward its top, where the light comes from
    vec3 veil = uVeil * (1.0 + 0.12 * smoothstep(-10.0, 10.0, w.y) * step(dw, 0.0));
    float rail = clamp(1.0 - abs(dw) * uPx * 0.9, 0.0, 1.0) * 0.55 + exp(-abs(dw) * 3.0) * 0.1;
    rail *= smoothstep(10.4, 8.0, w.y) * 0.5 + 0.5;
    vec3 c = veil * a + uRail * rail * uRailA;
    frag = vec4(c, a);
}
)";

// ---------------------------------------------------------------- pieces: one coral a piece
// A piece is one body of living coral: its edges crisp and rounded, its blocks welded, one clear color, its coral in real
// relief running on across its blocks, a species a piece type, each in two forms (half the pieces):
//   0 (I) staghorn, its gaps closed on its own dark, 1 (O) star corals, 2 (T) porous coral, or cups, 3 (S) a plate, its
//   lip bright, 4 (Z) tubes, or knobs, 5 (J) a pitted sponge, 6 (L) a brain coral.
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, code: the sides it shares with its colony (1 up, 2 down, 4 left, 8 right)
                                 // + 16 x its type + 128 x its place in its colony (column + 8 x row)
                                 // + 8192 x its diagonal neighbours in its colony (1 up-left, 2 up-right, 4 down-left, 8 down-right)
layout(location = 2) in vec4 aB; // tint rgb, alpha
layout(location = 3) in vec4 aC; // mode (0 block, 1 ghost), erase 0..1, the colony's seed, the block's seed
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vWorld;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
void main() {
    float ext = aA.z * 1.36;
    vec2 wp = aA.xy + aPos * ext;
    vLocal = aPos * ext / (2.0 * aA.z);
    vWorld = wp;
    vA = aA; vB = aB; vC = aC;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vWorld;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
out vec4 frag;
uniform float uTime, uBridge, uShimmer, uPass, uHaloA, uGlow;
uniform vec2 uHaloOff;
uniform vec3 uBridgeInk, uLightC, uHaloC;
int gNb;       // the sides it shares with its colony
int gDiag;     // the colony's blocks at its corners (1 up-left, 2 up-right, 4 down-left, 8 down-right)
float gAA;     // a pixel, in cell units
float gLod;    // 1: the fine detail drawn .. 0: too small on screen for it
vec2 gOff;     // the block's own offset into its species' texture
vec2 gCol;     // its place in its colony (cells): the colony's own textures run on across its blocks
vec2 gColOff;  // the colony's offset into them
bool gAlt;     // the colony's species in its second form (half the colonies)
bool gShard;   // a chunk of a burst block (mode 2): a broken piece, its outline its own jagged shape
const float FREE = 0.47, RC = 0.22;
// two free sides meet in a round corner
float corner(float a, float b) { vec2 d = vec2(a, b) + RC; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - RC; }
// a free side (n: outward, t: along it), bending away where the piece goes on beside it (a, b: at its + and - ends)
float side(float n, float t, bool a, bool b) {
    float f = n - FREE;
    t = a && t > 0.0 ? t : b && t < 0.0 ? -t : -1.0;
    vec2 e = vec2(RC - (1.0 - FREE - t), RC - f);
    return e.x > 0.0 ? RC - length(vec2(e.x, max(e.y, 0.0))) : f;
}
// the distance to the piece's outline (cell units, < 0 inside), the same from each of its blocks
float pieceOutline(vec2 q) {
    bool u = (gNb & 1) != 0, d = (gNb & 2) != 0, l = (gNb & 4) != 0, r = (gNb & 8) != 0;
    bool ul = (gDiag & 1) != 0, ur = (gDiag & 2) != 0, dl = (gDiag & 4) != 0, dr = (gDiag & 8) != 0;
    float fu = u ? -4.0 : side(q.y, q.x, r && ur, l && ul), fd = d ? -4.0 : side(-q.y, q.x, r && dr, l && dl);
    float fr = r ? -4.0 : side(q.x, q.y, u && ur, d && dr), fl = l ? -4.0 : side(-q.x, q.y, u && ul, d && dl);
    float sd = max(max(corner(fu, fr), corner(fu, fl)), max(corner(fd, fr), corner(fd, fl)));
    for (int k = 0; k < 4; k++) { // the inner corners
        vec2 s = vec2(k == 1 || k == 3 ? 1.0 : -1.0, k < 2 ? 1.0 : -1.0);
        if (!(s.x > 0.0 ? r : l) || !(s.y > 0.0 ? u : d) || (gDiag & (1 << k)) != 0) continue;
        vec2 e = vec2(RC + FREE) - s * q;
        sd = max(sd, RC - (length(max(e, 0.0)) + min(max(e.x, e.y), 0.0)));
    }
    return sd;
}
vec2 rnd2(vec2 i) { return texelFetch(uRandTex, ivec2(floor(i)) & 255, 0).xz; }
#define hash2(p) rnd2(p)
#define hash(p) rnd2(p).x
float sdBox(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
float smax(float a, float b, float k) { float h = clamp(0.5 + 0.5 * (a - b) / k, 0.0, 1.0); return mix(b, a, h) + k * h * (1.0 - h); }
vec2 rot(vec2 v, float a) { float c = cos(a), s = sin(a); return vec2(c * v.x - s * v.y, s * v.x + c * v.y); }
// the nearest of jittered points: x its distance, y the second nearest's, zw the vector to it; id its lattice cell
vec4 voro(vec2 p, float jit, out vec2 id) {
    vec2 i = floor(p), f = fract(p);
    float d1 = 8.0, d2 = 8.0;
    vec2 r1 = vec2(0.0);
    id = i;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(x, y);
            vec2 r = g + 0.5 + jit * (hash2(i + g) - 0.5) - f;
            float d = dot(r, r);
            if (d < d1) { d2 = d1; d1 = d; r1 = r; id = i + g; }
            else if (d < d2) d2 = d;
        }
    return vec4(sqrt(d1), sqrt(d2), r1);
}
// the chunk's outline: the signed distance (cell units, < 0 inside) to a rounded square, its sides shared with its
// colony reaching past the cell (under its neighbour), its free sides inside it, wobbling (a wobble of the colony's,
// running on along a free side from one of its blocks to the next)
float outline(vec2 q, float joint, float free, float r, float wob, float freq) {
    if (gShard) {
        // a broken piece: a lopsided polygon (4 to 7 sides, each its own angle and reach), its edges chipped
        float hs = fract(vC.w * 173.13);
        int n = 4 + int(hs * 3.99);
        float a0 = hs * 37.0, sd = -8.0;
        for (int k = 0; k < 7; k++) {
            if (k >= n) break;
            float hk = fract(sin(float(k) * 12.9898 + vC.w * 78.233) * 43758.5453);
            float a = a0 + (float(k) + 0.7 * (hk - 0.5)) * 6.2832 / float(n);
            float reach = 0.22 + 0.26 * fract(hk * 7.13);
            sd = max(sd, dot(q, vec2(cos(a), sin(a))) - reach);
        }
        vec2 p = q * 6.0 + gOff;
        return sd + 0.05 * (vnoise(p) - 0.5) + 0.03 * (vnoise(p * 2.7) - 0.5);
    }
    return pieceOutline(q) + 0.035 * (vnoise((q + gCol) * 4.0 + gColOff) - 0.5) * smoothstep(1.5, 3.0, 0.1 / gAA);
    float eR = (gNb & 8) != 0 ? joint : free, eL = (gNb & 4) != 0 ? joint : free;
    float eU = (gNb & 1) != 0 ? joint : free, eD = (gNb & 2) != 0 ? joint : free;
    vec2 c = vec2(eR - eL, eU - eD) * 0.5, b = vec2(eR + eL, eU + eD) * 0.5;
    vec2 d = abs(q - c) - b + r;
    float sd = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - r;
    // an inner corner (two sides shared, the block across the corner not of the colony): the outline turns in round
    // it, along its two neighbours' free sides, instead of the corner of this block reaching out into the empty cell
    for (int k = 0; k < 4; k++) {
        vec2 s = vec2(k == 1 || k == 3 ? 1.0 : -1.0, k < 2 ? 1.0 : -1.0);
        int sx = s.x > 0.0 ? 8 : 4, sy = s.y > 0.0 ? 1 : 2;
        if ((gNb & sx) == 0 || (gNb & sy) == 0 || (gDiag & (1 << k)) != 0) continue;
        vec2 e = vec2(r) - (s * q - vec2(free));
        float sq_ = length(max(e, 0.0)) + min(max(e.x, e.y), 0.0);
        sd = max(sd, r - sq_);
    }
    vec2 p = (q + gCol) * freq + gColOff;
    return sd + wob * (vnoise(p) - 0.5) + wob * 0.5 * (vnoise(p * 2.4 + 3.7) - 0.5);
}

// ---- the species: each the relief at q (cell units): x its height (cell units), y its lightness (0 shaded tissue
// .. 1 the bright tips, rims, ridges), z its openness (0 deep in a pit .. 1 out in the light), w its cover (0 a gap)
// one branch: > 0 inside (its radius from its axis), tapering from a to b
float seg(vec2 p, vec2 a, vec2 b, float ra, float rb) {
    vec2 pa = p - a, ba = b - a;
    float t = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return mix(ra, rb, t) - length(pa - ba * t);
}
// an antler: a trunk, a side branch from its middle, a fork at its tip, the joints filleted
float antler(vec2 p, vec2 a, float ang, float len, float r, float side) {
    vec2 dir = vec2(cos(ang), sin(ang));
    vec2 b = a + dir * len, m = a + dir * len * 0.4;
    float f = seg(p, a, b, r, r * 0.95);
    f = smax(f, seg(p, m, m + rot(dir, side * 1.05) * len * 0.5, r * 0.9, r * 0.85), 0.03);
    f = smax(f, seg(p, b, b + rot(dir, 0.6) * len * 0.42, r * 0.9, r * 0.85), 0.03);
    f = smax(f, seg(p, b, b + rot(dir, -0.65) * len * 0.36, r * 0.88, r * 0.82), 0.03);
    return f;
}
vec4 staghorn(vec2 q, float d) {
    // the colony's antlers, laid out cell by cell in its own coordinates: a block draws the ones rooted in it and in
    // the block under it (so that those growing up across the seam run on unbroken)
    float front = -1.0, back = -1.0;
    vec2 along = (gNb & 12) != 0 ? vec2(1.0, 0.0) : vec2(0.0, 1.0);
    for (int j = 0; j < 3; j++) {
        const int k = 0;
        vec2 o = along * float(j - 1), cc = gCol + o;
        if (length(max(abs(q - o) - 0.5, 0.0)) > 0.42) continue;
        for (int i = 0; i < 2; i++) {
            float fi = float(i);
            vec2 sd = gColOff + cc * 7.13 + fi * 3.71;
            vec2 r = hash2(sd), r2 = hash2(sd.yx + 1.9), r3 = hash2(sd * 1.3 + 4.2);
            // in front: antlers rising, leaning apart
            vec2 a = o + vec2(-0.22 + 0.44 * fi + (r.x - 0.5) * 0.2, -0.58 + r.y * 0.9);
            front = max(front, antler(q, a, 1.571 + (r2.x - 0.5) * 1.0 - (fi - 0.5) * 0.9, 0.44 + 0.16 * r2.y, 0.155, r3.y > 0.5 ? 1.0 : -1.0));
            // behind them, in their shade: more, leaning further
            if (k == 0) {
                float ang = 1.571 + (r3.x - 0.5) * 2.4;
                vec2 b = o * float(1 - k) + vec2(r3.y - 0.5, r.x - 0.5) * 0.4 - vec2(cos(ang), sin(ang)) * 0.24;
                back = max(back, antler(q, b, ang, 0.5, 0.14, r2.y > 0.5 ? 1.0 : -1.0));
            }
        }
    }
    vec2 c = q + gCol + gColOff;
    float lump = gLod * (0.016 * (vnoise(c * 12.0) - 0.5) + 0.005 * (vnoise(c * 34.0) - 0.5));
    front += lump; back += lump;
    // (round branches: a parabolic profile across, so a branch is lit on its upper side, shaded on its lower)
    float hF = max(front, 0.0) * max(0.31 - front, 0.0) / 0.155 * 1.3 + 0.08, hB = max(back, 0.0) * max(0.28 - back, 0.0) / 0.14 * 1.3;
    float inF = smoothstep(-gAA, gAA, front), inB = smoothstep(-gAA, gAA, back);
    float h = mix(mix(-0.04, hB, inB), hF, inF);
    // the back's in the front's shade where they cross; the gaps the reef's dark depth
    float shade = 1.0 - smoothstep(-0.08, 0.0, front) * 0.6;
    float light = mix(mix(0.0, 0.72, inB), 1.0, inF);
    float open = mix(mix(0.05, shade * 0.85, inB), 1.0, inF);
    // the branches reach a little past the chunk; the gaps between them half open on the dark within it
    float cover = max(max(inF, inB) * (1.0 - smoothstep(0.0, 0.08, d)), (1.0 - smoothstep(-gAA, gAA, d)) * 0.14);
    return vec4(h, max(light, 0.12), max(open, 0.22), 1.0);
    return vec4(h, light, open, cover);
}
vec4 star(vec2 q) {
    // one great corallite in the block, a pincushion: its septa short spikes radiating from its heart out to the
    // block's edges (jittered cells in its polar coordinates, periodic round it: drawn out along the radius,
    // crowding toward the heart); in its second form more of them, finer, a deeper gold
    vec2 c0 = (hash2(gOff + 1.7) - 0.5) * 0.2;
    vec2 v = q - c0;
    float r = length(v), ang = atan(v.y, v.x);
    float N = gAlt ? 30.0 : 22.0;
    vec2 p = vec2((ang / 6.2832 + 0.5) * N, r * (gAlt ? 9.0 : 7.0) + gOff.y);
    p.x += vnoise(vec2(r * 6.0, gOff.x)) * 1.5;
    vec2 i = floor(p), f = fract(p);
    float d1 = 8.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(x, y);
            vec2 o = hash2(vec2(mod(i.x + g.x, N), i.y + g.y) + gOff.x);
            vec2 rr = g + 0.5 + 0.7 * (o - 0.5) - f;
            rr.y *= 0.45;
            d1 = min(d1, dot(rr, rr));
        }
    // (fading out toward the heart, where they crowd closer than a few pixels)
    float fade = smoothstep(1.5, 3.5, r * 6.2832 / N / gAA) * gLod;
    float spike = smoothstep(0.55, 0.05, sqrt(d1)) * fade;
    float fuzz = vnoise(q * 26.0 + gOff) - 0.5;
    float heart = smoothstep(0.7, 0.0, r);
    float h = 0.025 * spike + 0.06 * heart + 0.006 * fuzz * gLod;
    // (bright toward its heart, the deep between its outer spikes darker, warmer)
    float light = mix(0.35, 1.05, max(spike, 1.0 - fade)) * mix(0.5, 1.15, heart) + 0.2 * fuzz * gLod;
    float open = mix(0.4, 1.0, max(spike, 1.0 - fade * 0.8));
    return vec4(h, light, open, 1.0);
}
vec4 porous(vec2 q) {
    vec2 id, id2;
    vec4 v = voro(q * 4.8 + gOff, 0.8, id);
    float rad = 0.32 + 0.12 * hash(id + 3.1);
    float pit = smoothstep(rad, rad * 0.55, v.x);
    float lip = smoothstep(rad * 1.6, rad * 1.02, v.x) * (1.0 - pit);
    // and small pits between
    vec4 w = voro(q * 9.0 + gOff.yx, 0.9, id2);
    float pit2 = smoothstep(0.2, 0.1, w.x) * step(0.55, hash(id2)) * (1.0 - lip) * gLod;
    float lumps = vnoise(q * 9.0 + gOff) - 0.5;
    float h = 0.016 * lip - 0.06 * pit - 0.02 * pit2 + 0.025 * lumps * gLod;
    return vec4(h, 0.7 + 0.3 * lip - 0.3 * max(pit, pit2) + 0.3 * lumps, mix(1.0, 0.16, max(pit, pit2 * 0.7)), 1.0);
}
// the porous coral's second form: cup corals, raised rings round deep cups, here and there on a lumpy crust
vec4 cups(vec2 q) {
    vec2 id;
    vec4 v = voro(q * 3.5 + gOff, 0.8, id);
)"
R"(    float ro = 0.3 + 0.08 * hash(id + 2.3), ri = ro * 0.5;
    float has = step(0.2, hash(id + 6.6));
    float ring = exp(-sq((v.x - (ro + ri) * 0.5) / ((ro - ri) * 0.55))) * has;
    float cup = smoothstep(ri, ri * 0.4, v.x) * has;
    float lumps = vnoise(q * 9.0 + gOff) - 0.5;
    float h = 0.028 * ring - 0.05 * cup + 0.022 * lumps * gLod;
    return vec4(h, 0.5 + 0.5 * ring - 0.3 * cup + 0.3 * lumps, mix(1.0, 0.12, cup) * mix(0.7, 1.0, max(ring, 1.0 - has)), 1.0);
}
// the tube coral's second form: knobs, packed round bumps
vec4 knobs(vec2 q) {
    vec2 id;
    vec4 v = voro(q * 4.0 + gOff, 0.7, id);
    float r = 0.4 + 0.12 * hash(id + 1.1);
    float k = sqrt(max(1.0 - sq(v.x / r), 0.0));
    float lumps = vnoise(q * 14.0 + gOff) - 0.5;
    return vec4(0.065 * k + 0.008 * lumps * gLod, mix(0.3, 1.0, k * k), mix(0.15, 1.0, smoothstep(0.0, 0.6, k)), 1.0);
}
vec4 plate(vec2 q, float d) {
    // one plate over the whole colony: its swell, its cups, in the colony's own coordinates
    vec2 id;
    vec2 c = q + gCol + gColOff;
    float sw = fbm(c * 1.2) + 0.5 * fbm(c * 4.5) - 0.25;
    // its raised lip along the free edge
    float lip = smoothstep(0.0, -0.025, d) * smoothstep(-0.15, -0.05, d);
    vec4 v = voro(c * 2.6, 0.8, id);
    float has = step(hash(id + 7.7), 0.4);
    float rad = 0.14 + 0.18 * hash(id + 1.3);
    float cup = smoothstep(rad, rad * 0.5, v.x) * has;
    float rim = smoothstep(rad * 1.8, rad, v.x) * (1.0 - cup) * has;
    // a spongy crust: fine pores, grains
    vec2 id2;
    vec4 w = voro(c * 10.0, 0.9, id2);
    float pore = smoothstep(0.24, 0.08, w.x) * step(0.45, hash(id2)) * gLod;
    float grain = vnoise(c * 24.0) - 0.5;
    float h = 0.022 * sw + 0.06 * lip + 0.012 * rim - 0.05 * cup - 0.012 * pore + 0.014 * grain * gLod;
    return vec4(h, 0.42 + 0.9 * lip + 0.3 * rim - 0.3 * cup + 0.5 * (sw - 0.5) - 0.3 * pore + 0.4 * grain * gLod,
                mix(1.0, 0.12, cup) * mix(0.75, 1.0, lip) * (1.0 - 0.6 * pore), 1.0);
}
vec4 tubes(vec2 q) {
)"
R"(    vec2 id;
    vec4 v = voro(q * 3.9 + gOff, 0.55, id);
    // each tube: a wall from its hole out to its rim, rounded on top, the dark gaps between the tubes
    float ro = 0.42 + 0.1 * hash(id + 2.3), ri = ro * (0.14 + 0.12 * hash(id + 5.1));
    float wall = smoothstep(ro + 0.03, ro - 0.05, v.x) * smoothstep(ri - 0.03, ri + 0.05, v.x);
    float x = clamp((v.x - ri) / (ro - ri), 0.0, 1.0);
    float top = smoothstep(0.0, 0.4, x) * smoothstep(1.0, 0.7, x);
    float hole = smoothstep(ri, ri * 0.4, v.x);
    float h = 0.03 * wall * (0.6 + 0.4 * sqrt(top)) - 0.05 * hole;
    return vec4(h, mix(0.3, 1.0, wall * (0.6 + 0.4 * sqrt(top))), mix(0.35, 1.0, wall) * (1.0 - 0.85 * hole), 1.0);
}
vec4 sponge(vec2 q) {
    vec2 id, id2;
    vec2 w = vec2(vnoise(q * 3.1 + gOff), vnoise(q * 3.1 + gOff.yx + 5.2)) - 0.5;
    vec4 v = voro(q * 3.4 + w * 0.7 + gOff, 0.8, id);
    float rad = 0.24 + 0.2 * hash(id + 4.4);
    float hole = smoothstep(rad, rad * 0.5, v.x) * step(0.1, hash(id + 9.1));
    vec4 p = voro(q * 11.0 + gOff, 0.9, id2);
    float pore = smoothstep(0.22, 0.06, p.x) * step(0.4, hash(id2)) * gLod;
    float sw = fbm(q * 2.2 + gOff);
    float h = 0.03 * sw - 0.07 * hole - 0.01 * pore;
    return vec4(h, 0.75 + 0.35 * (sw - 0.5) - 0.35 * hole - 0.25 * pore, mix(1.0 - 0.5 * pore, 0.16, hole), 1.0);
}
vec4 brain(vec2 q) {
    // the grooves: oriented waves (a Gabor noise) laid round a few jittered kernels, their direction a slow field,
    // so they run on in long parallel meanders, turning, forking and closing where two kernels meet
    vec2 p = q * 2.2 + gOff;
    vec2 pw = p + (vec2(vnoise(p * 0.9 + 2.0), vnoise(p * 0.9 + 7.0)) - 0.5) * 0.7;
    vec2 i = floor(p), f = fract(p);
    float g = 0.0, wsum = 0.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 c = vec2(x, y);
            vec2 h = hash2(i + c);
            vec2 r = f - c - h;
            float w = exp(-dot(r, r) * 1.6);
            float a = vnoise((i + c + h) * 0.35) * 7.0;
            // (in the block's own frame: neighbouring kernels of a like direction lay the same grooves)
            g += w * cos(dot(pw, vec2(cos(a), sin(a))) * 6.2832 * 4.0);
            wsum += w * w;
        }
    g /= sqrt(wsum) + 1e-4;
    // (sharpened: where two kernels interfere the grooves close into a labyrinth rather than blur)
    g = g / (abs(g) + 0.4) * 1.4;
    float fade = gLod;
    // rounded ridges, narrow grooves
    float ridge = mix(0.75, sqrt(clamp((g + 0.95) / 1.5, 0.0, 1.0)), fade);
    float h = 0.03 * ridge;
    return vec4(h, 0.45 + 0.6 * ridge, mix(0.35, 1.0, ridge), 1.0);
}

// the block's whole surface: its species' relief over the chunk's rounded swell
vec4 surface(int sp, vec2 q, out float d) {
    bool flat_ = sp == 3;
    float joint = 0.535, free = flat_ ? 0.43 : 0.465;
    float wob = flat_ ? 0.26 : 0.04, wf = flat_ ? 1.8 : 5.0;
    float rc = sp == 1 ? 0.3 : 0.24;
    d = outline(q, joint + wob * 0.6, free, rc, wob, wf);
    // the swell: a rounded cushion, its shoulders falling off to its free edges (its shared sides far out: a soft
    // valley between two blocks of a colony; none on the plate)
    float R = flat_ ? 0.06 : 0.2;
    float dd = outline(q, flat_ ? 1.4 : 0.535, free, rc + 0.04, wob, wf);
    float t = clamp(-dd / R, 0.0, 1.0);
    float dome = sqrt(1.0 - sq(1.0 - t));
    // and the whole block bulging a little, a pillow
    float bulge = flat_ ? 0.0 : sqrt(clamp(-dd / 0.45, 0.0, 1.0)) * 0.09;
    vec4 s;
    vec2 q0 = q;
    if (sp == 2 || sp > 3) q = (q + gCol) * 0.86;   // (its forms a little larger, and the same coral over the whole piece)
    if (sp == 0) s = staghorn(q, d);
    else if (sp == 1) s = star(q);
    else if (sp == 2) s = gAlt ? cups(q) : porous(q);
    else if (sp == 3) s = plate(q, dd);
    else if (sp == 4) s = gAlt ? knobs(q) : tubes(q);
    else if (sp == 5) s = sponge(q);
    else s = brain(q);
    q = q0;
    s.x = s.x * mix(0.3, 1.0, gLod) * mix(0.4, 1.0, t) + (dome * R + bulge) * (sp == 0 ? 0.4 : 1.0);
    // a fine sugary grain over it all
    vec2 gq = flat_ ? q + gCol + gColOff : q + gOff.yx;
    s.x += gLod * (0.006 * (vnoise(gq * 26.0) - 0.5) + 0.004 * (vnoise(gq * 55.0) - 0.5));
    // its rim rolling away into the shade, all round
    s.z *= mix(0.22, 1.0, pow(clamp(-dd / (flat_ ? 0.1 : 0.36), 0.0, 1.0), 0.7));
        s.w = 1.0 - smoothstep(-gAA, gAA, d);
    return s;
}

void main() {
    int mode = int(vC.x + 0.5);
    float erase = vC.y;
    int code = int(vA.w + 0.5);
    gNb = code & 15;
    int sp = (code >> 4) & 7;
    int place = (code >> 7) & 63;
    gDiag = code >> 13;
    gCol = vec2(float(place & 7), float(place >> 3));
    gAA = max(length(fwidth(vLocal)) * 0.7071, 1e-4);
    gLod = 1.0 - smoothstep(0.045, 0.1, gAA);
    gOff = hash2(vec2(vC.w * 91.7, vC.w * 13.3)) * 40.0 + 3.0;
    gColOff = hash2(vec2(vC.z * 57.3, vC.z * 21.1)) * 40.0 + 7.0;
    gAlt = fract(vC.z * 7.31) > 0.5;
    gShard = mode == 2;
    gAlt = sp == 2;                       // (one form a species: T's are cup corals)
    if (sp != 1) gOff = gColOff;
    if (!gShard && uPass > 0.5 && max(abs(vLocal.x), abs(vLocal.y)) > 0.5 + (mode == 1 ? 0.0 : gAA)) discard;
    float shrink = 1.0 - 0.7 * smoothstep(0.0, 1.0, erase);
    vec3 t = vB.rgb;
    if (uPass < 0.5) {
        // the contact shadow (or the night's glow) under a block
        if (mode != 0) discard;
        vec2 q = (vLocal - uHaloOff) / shrink;
        float d = sdBox(q, vec2(0.47 - 0.13)) - 0.13;
        if (((gNb & 8) != 0 && q.x > 0.5) || ((gNb & 4) != 0 && q.x < -0.5) || ((gNb & 1) != 0 && q.y > 0.5) || ((gNb & 2) != 0 && q.y < -0.5)) discard;
        d = pieceOutline(q);
        float a = (1.0 - smoothstep(-0.06, 0.2, d)) * uHaloA * vB.a * (1.0 - smoothstep(0.3, 1.0, erase)) * (1.0 - uBridge);
        // (lighter under the staghorn, open between its branches)
        vec3 c = uHaloC;
        frag = vec4(c * a, a);
        return;
    }
    vec2 q = vLocal / shrink;
    vec3 L = normalize(vec3(-0.22, 0.6, 0.77));
    vec3 lightC = mix(vec3(1.0), uLightC, 0.25);
    if (mode == 1) {
        // the ghost: a fine crust along the piece's outline
        float sd = pieceOutline(q);
        float wl = 0.05 + 0.02 * (vnoise((q + gCol) * 16.0 + gColOff) - 0.5);
        float ln = smoothstep(gAA, -gAA, abs(sd + 0.05) - wl), al = max(ln * 0.85, smoothstep(gAA, -gAA, sd) * 0.1) * vB.a;
        if (al <= 0.003) discard;
        frag = vec4(mix(mix(t, vec3(1.0), 0.2) * (0.85 + 0.3 * vnoise((q + gCol) * 40.0)), uBridgeInk, uBridge) * al, al);
        return;
        // the ghost: a thin crust of coral along each of its cells' outlines (two cells share theirs)
        float rd = abs(sdBox(q, vec2(0.5 - 0.12)) - 0.12);
        float g1 = vnoise(q * 24.0 + gOff), g2 = vnoise(q * 9.0 + gOff.yx);
        float w = 0.072 + 0.035 * (g1 - 0.5) + 0.035 * (g2 - 0.5);
        float ring = 1.0 - smoothstep(w - gAA, w + gAA, rd);
        if (ring <= 0.003) discard;
        // its grains lit from above
        float e = max(gAA, 0.004);
        float hh = 0.6 * sqrt(clamp(1.0 - rd / w, 0.0, 1.0)) + 0.25 * vnoise(q * 40.0 + gOff);
        float hx = 0.6 * sqrt(clamp(1.0 - abs(sdBox(q + vec2(e, 0.0), vec2(0.38)) - 0.12) / w, 0.0, 1.0)) + 0.25 * vnoise((q + vec2(e, 0.0)) * 40.0 + gOff);
        float hy = 0.6 * sqrt(clamp(1.0 - abs(sdBox(q + vec2(0.0, e), vec2(0.38)) - 0.12) / w, 0.0, 1.0)) + 0.25 * vnoise((q + vec2(0.0, e)) * 40.0 + gOff);
        vec3 n = normalize(vec3(-(hx - hh) / e * 0.012, -(hy - hh) / e * 0.012, 1.0));
        vec3 alb = mix(t, vec3(0.72, 0.46, 0.3), 0.5) * (0.7 + 0.6 * vnoise(q * 64.0 + gOff));
        vec3 c = alb * (0.45 + 0.75 * clamp((dot(n, L) + 0.3) / 1.3, 0.0, 1.0)) * lightC;
        c += t * uGlow * 0.25;
        c = mix(c, uBridgeInk, uBridge);
        float a = ring * vB.a;
        frag = vec4(c * a, a);
        return;
    }
    // the relief, three samples a pixel apart: its normal
    float d, dx_, dy_;
    float e = max(gAA * 0.85, 0.002);
    vec4 s = surface(sp, q, d);
    if (s.w <= 0.002) discard;
    vec4 sx = surface(sp, q + vec2(e, 0.0), dx_);
    vec4 sy = surface(sp, q + vec2(0.0, e), dy_);
    vec3 n = normalize(vec3(-(sx.x - s.x) / e, -(sy.x - s.x) / e, 1.0));
    // its tone: the species' color, a little of its own (each block, each colony, broad patches over it), lighter
    // on the tips and rims, a fine speckle
    // (the plate's, one over its colony, in the colony's coordinates)
    bool plate_ = sp == 3;
    vec2 tq = plate_ ? q + gCol : q, to = plate_ ? gColOff : gOff;
    float cs = plate_ ? 0.5 : hash(gOff), ks = vC.z;
    vec3 alb = t * (0.9 + 0.2 * cs) * mix(vec3(1.0), vec3(1.1, 0.92, 0.85), (ks - 0.5) * 0.5);
    alb *= mix(vec3(1.0), vec3(1.08, 0.94, 0.9), vnoise(tq * 2.2 + to.yx) - 0.3);
    // (the second forms in their own tones: brown cup corals, orange knobs, a peach brain, a teal sponge)
    alb *= mix(0.5, 1.12, s.y);
    alb *= 1.0 + gLod * (0.3 * (vnoise(tq * 30.0 + to) - 0.5) + 0.25 * (vnoise(tq * 64.0 + to) - 0.5));
    // lit from above: the key light wrapped softly, the shade warmed by the light scattered in the tissue, the
    // pits and grooves occluded
    float nl = dot(n, L);
    float wrap = clamp((nl + 0.25) / 1.25, 0.0, 1.0);
    // (and the block's underside in the shade of its own swell)
    // (lifted: the blocks read clear against the dark well, the pits still shaded)
    float ao = mix(0.32, 1.0, s.z) * (plate_ ? 1.0 : mix(0.82, 1.0, smoothstep(-0.55, 0.15, q.y)));
    alb = mix(vec3(dot(alb, vec3(0.3, 0.55, 0.15))), alb, 0.92);
    alb = mix(alb, vec3(1.0), 0.08);
    vec3 c = alb * (0.3 + 1.35 * pow(wrap, 1.4)) * lightC * ao;
    c += alb * alb * 0.6 * (1.0 - wrap) * ao * 0.5;
    c += alb * 0.22 * pow(clamp(nl, 0.0, 1.0), 8.0) * s.z;
    c *= 1.18;
    // a faint ripple of light drifting over the stack
    float w = sin(vWorld.x * 1.3 + vWorld.y * 0.7 + uTime * 0.8) + sin(vWorld.x * 0.6 - vWorld.y * 1.1 - uTime * 0.6);
    c *= 1.0 + uShimmer * 0.04 * smoothstep(1.2, 2.0, w);
    // at night the polyps glow
    c += t * uGlow * (0.08 + 0.3 * s.y * s.z);
    c = mix(c, mix(t, vec3(1.0), 0.6), smoothstep(0.0, 0.5, erase) * 0.6);
    c = mix(c, uBridgeInk, uBridge);
    float a = s.w * vB.a * (1.0 - smoothstep(0.45, 1.0, erase));
    frag = vec4(c * a, a);
}
)";

// ---------------------------------------------------------------- board sprites: tiny bubbles
inline const char* SPRITE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, size
layout(location = 2) in vec4 aB; // rgb, alpha
uniform mat4 uVP;
out vec2 vLocal;
flat out vec4 vA;
flat out vec4 vB;
void main() {
    vLocal = aPos;
    vA = aA; vB = aB;
    gl_Position = uVP * vec4(aA.xy + aPos * aA.z, 0.0, 1.0);
}
)";
inline const char* SPRITE_FS = R"(#version 330 core
in vec2 vLocal;
flat in vec4 vA;
flat in vec4 vB;
out vec4 frag;
void main() {
    float r = length(vLocal);
    vec3 c = vB.rgb;
    // a tiny bubble
    float rim = smoothstep(0.55, 0.85, r) * smoothstep(1.0, 0.85, r);
    float hi = smoothstep(0.3, 0.1, length(vLocal - vec2(-0.3, 0.35)));
    float a = (rim * 0.8 + hi) * vB.a;
    frag = vec4(c * a, a);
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
// linear scene, over their halo of the veil (uP0: its color, sRGB, and amount): the field as baked then (64 px, 8 px
// of reach); the fill's coverage and the halo's shaped as linear blending shaped them (light over dark, dark over
// light).
inline const char* LETTER_GLSL = R"(
vec4 letter(Letter L) {
    float d = 0.5 + L.dist / L.em * 4.0157;
    float w = max(fwidth(d), 1e-3) * 0.75;
    float fill = pow(smoothstep(0.47 - w, 0.47 + w, d), 1.0 / 2.2);
    float halo = 1.0 - pow(1.0 - smoothstep(0.15, 0.45, d) * uP0.a, 1.0 / 2.2);
    float a = max(fill, halo);
    return vec4(L.ink.rgb * fill + uP0.rgb * (a - fill), a) * L.ink.a;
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
    c *= 1.0 - 0.25 * dot(q, q) * 2.0;
    c = c / (1.0 + max(c - 0.8, 0.0) * 0.8);
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    c += (hash(gl_FragCoord.xy + 0.5) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

} // namespace coralreef_shaders
