#pragma once
// RUINS' shaders. The world is drawn as an inked drawing of a 3D scene: ancient ruins in a jungle, rasterized at
// the full resolution with no multisampling (its flat colours need none, its edges are inked). Every surface is
// one flat cel colour in three tones by the sun (the shade, the half light, the sun), the cast shadows of the sun's shadow map hard-edged, and the moss in crisp flat
// patches. The fine lines are drawn on the surfaces in ink (the courses' joints, the drums' joints and flutes, the
// blocks' edges, the bark's strokes, the flagstones' joints), the clouds are flat with an inked rim, and the
// composite inks the outlines where the depth jumps and the creases where the surface turns (normals rebuilt from
// the depth); behind the well's pane and the HUD's two the world keeps its flat colours but loses its ink, so that
// no black line competes with the pieces' outlines. A light flat haze lies toward the horizon. The parts of the
// temple re-form out of golden dust; the far jungle's walls and the lianas are flat cards, the undergrowth, the
// canopy and the crowns flat clumps of blobs. Then the well's frosted pane and the HUD's, the pieces as flat glyph
// blocks with an ink outline, dust, chips, birds, lettering.

namespace ruins_shaders {

inline const char* COMMON_GLSL = R"(
uniform float uLite; // the light version (a modest GPU): fewer noise octaves and shadow taps, no creases
float sq(float x) { return x * x; }
float sat(float x) { return clamp(x, 0.0, 1.0); }
float hash(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec2 hash2(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973)); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.xx + p3.yz) * p3.zy); }
float hash1(float n) { return hash(vec2(n, n * 0.371 + 17.13)); }
#ifndef LATTICE
vec4 corners(vec2 i) { return vec4(hash(i), hash(i + vec2(1, 0)), hash(i + vec2(0, 1)), hash(i + vec2(1, 1))); }
#endif
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    vec4 k = corners(i);
    return mix(mix(k.x, k.y, u.x), mix(k.z, k.w, u.x), u.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    int n = uLite > 0.5 ? 2 : 4;
    for (int i = 0; i < n; i++) { s += a * vnoise(p); p = mat2(0.8, -0.6, 0.6, 0.8) * p * 2.03 + 1.7; a *= 0.5; }
    return s / (n == 2 ? 0.75 : 0.9375);
}
float fbm2(vec2 p) { return (vnoise(p) * 0.66 + vnoise(p * 2.07 + 3.1) * 0.34); }
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }
)";

// ------------------------------------------------------------------------------------------------ the world
// Shared by the world's programs (after COMMON_GLSL): the camera, the light, the restoration, the canopy's light,
// the sky.
inline const char* SCENE_GLSL = R"(
uniform vec3 uEye, uFwd, uRight, uUp;
uniform float uTanH, uAspect, uTime, uPx;
uniform int uKind;
uniform vec3 uSunDir, uSunCol, uSkyZ, uSkyH, uAmb, uFog;
uniform vec3 uStone, uStone2, uMoss, uMoss2, uLeaf, uLeafLit, uBark, uGround;
uniform float uGap, uSway, uWorldA;
uniform float uHaze; // the flat haze's strength (the variant's, thicker in the calm parts)
uniform float uLineK; // the world's pixels per screen pixel (1, or its share of the resolution): the lines' widths
                      // are the screen's, the same whatever the world's resolution
uniform vec3 uBridgeCol;
// the restoration: the jungle's cover, the temple's repair, the share of blocks still missing, the wear, the prime
uniform float uJungle, uWear, uPrime;
uniform vec4 uFocus;   // the repair being watched (its point, its glow)
uniform float uFocusR;
// The drawing: a colour border antialiased over about a pixel (a threshold of x at e)
float pStep(float e, float x) { float w = max(fwidth(x) * 0.75, 1e-4); return smoothstep(e - w, e + w, x); }
const vec3 INK = vec3(0.035, 0.03, 0.03);
// a flat colour in three tones by the sun: the shade, the half light, the sun (lit: the shadow map and the canopy's
// light, already thresholded)
vec3 inkTone(vec3 alb, vec3 n, float lit) {
    float d = dot(n, uSunDir);
    float k1 = pStep(-0.05, d) * lit, k2 = pStep(0.42, d) * lit;
    vec3 sh = alb * (uAmb * 1.45 + uSunCol * 0.12), mid = alb * (uAmb * 1.15 + uSunCol * 0.7), hi = alb * (uAmb * 1.1 + uSunCol * 1.0);
    return mix(mix(sh, mid, k1), hi, k2);
}
// the light flat haze toward the horizon's colour
vec3 inkHaze(vec3 c, float t) { return mix(c, mix(uSkyH, uSkyZ, 0.25), min(0.55 * uHaze * (1.0 - exp(-t * 0.006 * uHaze)), 0.9)); }
// a line of ink along x = 0 (x in the surface's units, w its screen derivative), about lw pixels wide
float inkLine(float x, float w, float lw) { lw = max(lw * uLineK, 0.5); return 1.0 - smoothstep(w * lw * 0.5, w * (lw * 0.5 + 1.0), abs(x)); }
// Behind the well's pane and the HUD's two the world keeps its flat colours but loses its ink (no black lines
// competing with the pieces' outlines): 1 inside the panes (uv: the screen's), with a soft edge of a few pixels
uniform vec4 uView;            // the board's view (its centre, its half size), the panes' space
uniform vec4 uPaneL, uPaneR;   // the HUD's panes (x0, y0, x1, y1; the well's is x -5..5, y -10..10)
uniform float uPaneK, uPaneEdge;
uniform vec2 uWorldRes;        // the world's buffers' size (gl_FragCoord to the screen's uv)
float paneRect(vec2 w, vec4 r) { vec2 c = (r.xy + r.zw) * 0.5, h = (r.zw - r.xy) * 0.5; return max(abs(w.x - c.x) - h.x, abs(w.y - c.y) - h.y); }
float paneMask(vec2 uv) {
    vec2 w = uView.xy + (uv * 2.0 - 1.0) * uView.zw;
    float d = min(paneRect(w, vec4(-5.0, -10.0, 5.0, 10.0)), min(paneRect(w, uPaneL), paneRect(w, uPaneR)));
    return uPaneK * (1.0 - smoothstep(-uPaneEdge, uPaneEdge, d));
}

const vec3 TC = vec3(0.0, 0.0, -52.0);   // the temple
const float CAN_Y = 31.0;                // the canopy
const vec3 BRZ[12] = vec3[12](vec3(-4.8, 21.0, -48.0), vec3(4.8, 21.0, -48.0), vec3(-5.6, 0.0, -24.5), vec3(5.6, 0.0, -24.5),
                              vec3(-5.0, 4.0, -33.4), vec3(5.0, 4.0, -33.4), vec3(-7.0, 4.0, -40.0), vec3(7.0, 4.0, -40.0),
                              vec3(-6.0, 2.7, -42.0), vec3(6.0, 2.7, -42.0), vec3(-12.5, 0.0, -38.5), vec3(12.5, 0.0, -38.5));

// ---- the canopy: leaf masses over everything but the clearing around the temple; its light at any point
float clearing(vec2 q) {
    vec2 c = (q - vec2(0.0, -50.0)) / (uKind == 2 ? vec2(46.0, 40.0) : vec2(33.0, 28.0));
    return smoothstep(0.82, 1.15, length(c) * (1.0 + 0.9 * uJungle));
}
float canopy(vec2 q, float detail) {
    vec2 s = q + uSway * vec2(sin(uTime * 0.37 + q.y * 0.05), cos(uTime * 0.29 + q.x * 0.05)) * 0.7;
    float n = fbm(s * 0.045) * 0.68 + mix(0.16, vnoise(s * 0.42), detail) * 0.32;
    float th = 0.43 - uGap + 0.1 * uJungle;
    return smoothstep(th - 0.05, th + 0.05, n) * clearing(q);
}
float sunThrough(vec3 p) {
    if (p.y > CAN_Y) return 1.0;
    // (a low sun comes in under the canopy's edge: its light is cut by the leaves nearer by)
    float tc = min((CAN_Y - p.y) / max(uSunDir.y, 0.08), 40.0);
    vec2 q = p.xz + uSunDir.xz * tc;
    return 1.0 - 0.94 * canopy(q, 0.6);
}

// ---- the sky: a flat gradient, flat clouds with an inked rim, a crisp pale sun, the far hills one flat silhouette
// (inkK: the clouds' rim inked, 0 behind the panes)
vec3 sky(vec3 rd, float inkK) {
    float y = rd.y;
    vec3 c = mix(uSkyH, uSkyZ, pow(smoothstep(0.0, 0.5, y), 0.7));
    float mu = sat(dot(rd, uSunDir));
    c = mix(c, mix(uSkyH, vec3(1.0, 0.97, 0.88), 0.7) * 1.15, pStep(0.9975, mu) * 0.85);
    if (y > 0.0) {
        vec2 cq = rd.xz / (y + 0.12) * 2.2 + vec2(uTime * 0.003, 0.0);
        float f = fbm(cq) * smoothstep(0.02, 0.25, y);
        c = mix(c, mix(uSkyH, vec3(1.0), 0.6) * 1.08, pStep(0.66, f) * 0.9);
        c = mix(c, mix(uSkyH, vec3(1.0), 0.85) * 1.12, pStep(0.74, f) * 0.7);
        c = mix(c, INK, 0.85 * inkLine(f - 0.66, fwidth(f), 1.6) * smoothstep(0.03, 0.12, y) * inkK);
    }
    float az = atan(rd.x, -rd.z);
    float h = 0.03 + 0.05 * fbm(vec2(az * 3.0, 1.0));
    return mix(c, mix(uSkyH * 0.92, uLeaf * 2.0, 0.3), 1.0 - pStep(h, y));
}
vec3 rayDir(vec2 uv) {
    vec2 ndc = uv * 2.0 - 1.0;
    return normalize(uFwd + uRight * (ndc.x * uTanH * uAspect) + uUp * (ndc.y * uTanH));
}
// the sun's shadow map (a few taps; the drawing thresholds it to a hard edge)
uniform sampler2DShadow uShadow;
uniform mat4 uLightVP;
uniform float uSoft;
float shadowAt(vec3 wp, vec3 n) {
    // (pushed off the surface along its normal by about two texels, more where the sun grazes it: no acne at the
    // terminator once the shadow is thresholded)
    float off = uSoft * 60.0 * (1.0 + 1.5 * (1.0 - abs(dot(n, uSunDir))));
    vec4 l = uLightVP * vec4(wp + n * off, 1.0);
    vec3 s = l.xyz * 0.5 + 0.5;
    if (s.x <= 0.0 || s.x >= 1.0 || s.y <= 0.0 || s.y >= 1.0 || s.z >= 1.0) return 1.0;
    const vec2 P[12] = vec2[12](vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696, 0.457), vec2(-0.203, 0.621),
                                vec2(0.962, -0.195), vec2(0.473, -0.480), vec2(0.519, 0.767), vec2(0.185, -0.893),
                                vec2(0.507, 0.064), vec2(0.896, 0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));
    float r = 0.0;
    int st = 3; // (4 taps spread over the 12: the shadow is thresholded, a wider kernel only rounds its edge)
    for (int i = 0; i < 12; i += st) r += texture(uShadow, vec3(s.xy + P[i] * uSoft, s.z - 0.0004));
    return r / (12.0 / float(st));
}
// a part re-forming out of golden dust (its dissolve: 1 gone .. 0 there)
float dissolveN(vec3 p) { return vnoise(p.xy * 2.3 + p.z * 0.7) * 0.6 + vnoise(p.zy * 5.1 - p.x * 1.3) * 0.4; }
// MAYA's collapsed corner. Its facing stones carry their index in their pattern (16 + 2 i: the terrace's face,
// 17 + 2 i: a cut face), their dissolve in uCornerTex (gone while the crater holds them, re-forming from dust as it
// shrinks past them). Its bowl of rubble (pattern 3) is only seen inside the pyramid.
uniform sampler2D uCornerTex;
void cornerStone(float pat, inout float dis, inout float glow) {
    if (pat < 15.5) return;
    int i = (int(pat + 0.5) - 16) / 2;
    float c = texelFetch(uCornerTex, ivec2(i % 256, i / 256), 0).r;
    if (c > dis) { dis = c; glow = c * (1.0 - c) * 4.0; }
}
float pyramidDepth(vec3 w) {
    vec3 q = w - TC;
    float k = clamp(floor(q.y / 3.0), 0.0, 6.0), yl = q.y - 3.0 * k, s = 22.0 - 2.6 * k;
    float f = yl < 2.1 ? s - yl / 3.0 : (yl < 2.82 ? s - 0.7 : s - 0.62 + 0.222 * (yl - 2.82));
    return min(f - max(abs(q.x), abs(q.z)), q.y);
}
bool outsidePyramid(vec3 w) { return pyramidDepth(w) < 0.03; }
)";

// ---- the meshes: the instance's model (rest -> now), its rest placement (pattern space), its params
inline const char* MESH_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 aAttr;  // material, ao, pattern, seed
layout(location = 3) in vec4 iM0;
layout(location = 4) in vec4 iM1;
layout(location = 5) in vec4 iM2;
layout(location = 6) in vec4 iC;     // rest center, seed
layout(location = 7) in vec4 iS;     // rest scale, dissolve
layout(location = 8) in vec4 iP;     // glow, material override, -, -
uniform mat4 uVP;
invariant gl_Position; // (its depth may be laid first)
out vec3 vW, vP, vNP, vObj;
flat out vec4 vAttr, vS, vInfo;
flat out vec3 vD0, vD1, vD2;
void main() {
    vec4 p4 = vec4(aPos, 1.0);
    vW = vec3(dot(iM0, p4), dot(iM1, p4), dot(iM2, p4));
    vP = iC.xyz + iS.xyz * aPos;
    vNP = aNrm / iS.xyz;
    vObj = aPos;
    vAttr = vec4(iP.y >= 0.0 ? iP.y : aAttr.x, aAttr.y, aAttr.z, aAttr.w + iC.w);
    vS = iS;
    vInfo = iP;
    mat3 L = transpose(mat3(iM0.xyz, iM1.xyz, iM2.xyz));
    vD0 = L[0] / iS.x;
    vD1 = L[1] / iS.y;
    vD2 = L[2] / iS.z;
    gl_Position = uVP * vec4(vW, 1.0);
}
)";
inline const char* SHADOW_FS = R"(#version 330 core
in vec3 vW, vP, vNP, vObj;
flat in vec4 vAttr, vS, vInfo;
out vec4 frag;
void main() {
    float dis = vS.w, glow = 0.0;
    cornerStone(vAttr.z, dis, glow);
    if (dis > 0.0 && dissolveN(vP) < dis * 1.1 - 0.05) discard;
    if (vAttr.z > 2.9 && vAttr.z < 3.1 && outsidePyramid(vW)) discard;
    frag = vec4(1.0);
}
)";

inline const char* MESH_FS = R"(#version 330 core
in vec3 vW, vP, vNP, vObj;
flat in vec4 vAttr, vS, vInfo;
flat in vec3 vD0, vD1, vD2;
out vec4 frag;

// ---- masonry: a cell of the courses (its center, its tone, the distance to its joints)
vec4 masonryCell(vec2 uv, float ch, float bl) {
    float row = floor(uv.y / ch);
    float off = hash1(row) * 0.7 + row * 0.5;
    float u = uv.x / bl + off;
    float c = floor(u);
    vec2 f = vec2(fract(u) * bl, fract(uv.y / ch) * ch);
    float e = min(min(f.x, bl - f.x), min(f.y, ch - f.y));
    return vec4((c + 0.5 - off) * bl, (row + 0.5) * ch, hash(vec2(c, row)), e);
}

void main() {
    // re-forming out of golden dust
    float edge = 0.0, dis = vS.w, glw = vInfo.x;
    cornerStone(vAttr.z, dis, glw);
    if (dis > 0.0) {
        float n = dissolveN(vP), th = dis * 1.1 - 0.05;
        if (n < th) discard;
        edge = (1.0 - smoothstep(0.0, 0.07, n - th)) * glw;
    }
    if (vAttr.z > 2.9 && vAttr.z < 3.1 && outsidePyramid(vW)) discard;
    mat3 Dl = mat3(vD0, vD1, vD2);
    vec3 p = vP, wp = vW;
    vec3 n = normalize(vNP);
    if (!gl_FrontFacing && dot(Dl * n, uEye - wp) < 0.0) n = -n;
    // (the pattern: 0 coursed, 1 a block, 2 a drum, 3 rubble, 4 plain stone (a corner stone's cut face))
    float id = floor(vAttr.x + 0.5), flag = vAttr.z > 15.5 ? (mod(floor(vAttr.z + 0.5), 2.0) > 0.5 ? 4.0 : 0.0) : floor(vAttr.z + 0.5), seed = vAttr.w;
    float t = length(wp - uEye);
    vec3 an = abs(n);
    // the face's own plane (pattern space): the courses and the joints are drawn in it
    vec2 uv = an.y > 0.75 ? p.xz : (an.x > an.z ? vec2(p.z * sign(n.x), p.y) : vec2(-p.x * sign(n.z), p.y));
    float fw = max(length(fwidth(uv)), 1e-4);
    vec3 nW0 = normalize(Dl * n);
    vec3 alb;
    vec3 L = uSunDir;
    float through = sunThrough(wp);
    float sh = dot(nW0, L) > -0.2 && through > 0.02 ? shadowAt(wp, nW0) : 0.0;
    // the flat colour (one per stone, per trunk, per stretch of ground; the moss in crisp patches) and the ink on it
    float mk = fbm(p.xz * 0.16 + p.y * vec2(0.21, -0.17)) + 0.22 * max(nW0.y, 0.0);
    float ln = 0.0;                                   // the ink drawn on the surface
    float near = 1.0 - smoothstep(25.0, 70.0, t);     // (the fine lines fade with the distance)
    if (id == 1.0 || id == 3.0) {
        alb = mix(uStone2, uStone, 0.62) * (0.94 + 0.12 * hash1(seed * 13.7 + 0.3));
        float mossK = pStep(0.92 - 0.2 * uWear - 0.12 * uJungle, mk);
        alb = mix(alb, mix(uMoss, uMoss2, 0.3), mossK * 0.85);
        if (flag < 0.5) {
            // the courses' joints
            float ch = uKind == 2 ? 0.9 : 0.62, bl = uKind == 2 ? 1.8 : 1.25;
            vec4 m = masonryCell(uv, ch, bl);
            ln = max(ln, inkLine(m.w, fw, 1.2) * near * (1.0 - smoothstep(0.04, 0.12, fw / ch)));
        } else if (flag > 1.5 && flag < 2.5) {
            // a drum: its joints top and bottom, its flutes
            float e = (0.5 - abs(vObj.y)) * vS.y;
            if (an.y < 0.7) {
                ln = max(ln, inkLine(e, fwidth(e), 1.4));
                float fa = atan(vObj.z, vObj.x) / 6.2832 * 20.0;
                float fx = fract(fa) - 0.5, fwa = fwidth(fa);
                ln = max(ln, inkLine(fx, fwa, 0.8) * 0.6 * near * (1.0 - smoothstep(0.06, 0.2, fwa)));
            }
        } else if (flag > 0.5 && flag < 1.5) {
            vec3 hs = vS.xyz, q = vObj * hs, d = hs - abs(q);
            float e = an.x > an.y && an.x > an.z ? min(d.y, d.z) : (an.y > an.z ? min(d.x, d.z) : min(d.x, d.y));
            ln = max(ln, inkLine(e, fwidth(e), 1.4) * near);
        }
    } else if (id == 2.0) {
        alb = mix(uBark, vec3(0.42, 0.2, 0.11), 0.45) * 1.35;
        // the bark's strokes: broken vertical lines
        float ang = atan(n.z, n.x) * 2.5;
        float sx = fract(ang + 0.6 * vnoise(vec2(p.y * 0.35, seed))) - 0.5;
        float brk = pStep(0.45, vnoise(vec2(floor(ang + 0.5) * 3.1, p.y * 0.5 + seed)));
        ln = max(ln, inkLine(sx, fwidth(ang), 1.0) * brk * near);
    } else if (id == 4.0) alb = vec3(0.16, 0.1, 0.05);
    else {
        float paved = (1.0 - pStep(5.6, abs(p.x))) * step(-36.0, p.z);
        vec3 fl = mix(uGround, uMoss2, pStep(0.52, fbm(p.xz * 0.12 + 7.0)));
        alb = mix(fl, mix(uStone2, uStone, 0.5), paved);
        float mossK = paved * pStep(0.9 - 0.2 * uWear, mk);
        alb = mix(alb, uMoss, mossK * 0.7);
        // the flagstones' joints: moss in them, a thin line
        vec4 m = masonryCell(p.xz + vec2(0.0, 0.3), 1.1, 1.6);
        float jt = paved * (1.0 - smoothstep(0.04, 0.09, m.w));
        alb = mix(alb, uMoss2, jt * 0.8);
        ln = max(ln, inkLine(m.w, fw, 0.8) * paved * near * 0.7);
    }
    vec3 col = inkTone(alb, nW0, pStep(0.5, sh * through));
    if (uFocus.w > 0.01 && (id == 1.0 || id == 3.0)) {
        float fd = length(wp - uFocus.xyz) / uFocusR;
        col += vec3(1.0, 0.72, 0.38) * uFocus.w * 0.45 * pStep(0.6, exp(-fd * fd));
    }
    if (id == 1.0 || id == 3.0) col += coreLight(alb, nW0, wp);
    col = mix(col, INK, ln * 0.9 * (1.0 - paneMask(gl_FragCoord.xy / uWorldRes)));
    col += vec3(1.6, 1.05, 0.5) * edge;
    frag = vec4(max(inkHaze(col, t), 0.0), 1.0);
}
)";

// ---- the sky (full resolution, behind everything)
inline const char* SKY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
void main() {
    frag = vec4(sky(rayDir(vUv), 1.0 - paneMask(vUv)), 1.0);
}
)";

// ---- the foliage: cards (the far jungle's walls, the lianas), their outlines computed where they are, at the full
// resolution (cut at half their coverage), each one flat colour
inline const char* FOL_VS = R"(#version 330 core
layout(location = 0) in vec4 aPos; // xyz, layer
uniform mat4 uVP;
out vec3 vW;
flat out float vLayer;
void main() {
    vW = aPos.xyz;
    vLayer = aPos.w;
    gl_Position = uVP * vec4(aPos.xyz, 1.0);
}
)";
inline const char* FOL_FS = R"(#version 330 core
in vec3 vW;
flat in float vLayer;
out vec4 frag;
// a crown line along u: soft rounded crowns (jungle) or umbrella pines and cypresses (Mediterranean); returns the
// coverage of (u, v). The jungle's walls stop under a smooth line (crownLine(), as ruins.cpp puts its crowns
// of leafy blobs over it); the pines' umbrellas are blobs too (ruins.cpp finds them the same way), their trunks
// stay here.
float crownLine(float u, float base, float seed) {
    return base - 1.0 + 3.0 * sin(u * 0.045 + seed * 1.7) + 0.8 * sin(u * 0.13 + seed);
}
float crowns(vec2 uv, float base, float amp, float seed, float fw, int pine, bool blobs) {
    float u = uv.x;
    if (blobs && pine == 0) return 1.0 - smoothstep(-fw, fw, uv.y - crownLine(u, base, seed) - 0.3 * (vnoise(uv * 1.3 + seed) - 0.5));
    float top = base + amp * 0.55 * fbm2(vec2(u * 0.06 + seed, seed));
    float cu = u * 0.11 + seed;
    float ci = floor(cu), cf = fract(cu) - 0.5;
    float ch = hash1(ci + seed * 7.0);
    if (pine == 0) {
        top += amp * (0.25 + 0.5 * ch) * sqrt(max(0.0, 0.25 - cf * cf)) * 2.0;
        top += amp * 0.12 * (vnoise(uv * vec2(0.9, 0.9) + seed) - 0.5) + 0.35 * (vnoise(uv * 3.1 + seed) - 0.5);
        top += 0.12 * (vnoise(uv * 9.0 + seed) - 0.5);
        return 1.0 - smoothstep(-fw, fw, uv.y - top);
    }
    // the maquis low, a pine's umbrella or a cypress over it
    float low = base * 0.45 + amp * 0.25 * fbm2(vec2(u * 0.2, seed)) + 0.3 * (vnoise(uv * 2.7) - 0.5) + 0.1 * (vnoise(uv * 9.0) - 0.5);
    float cov = 1.0 - smoothstep(-fw, fw, uv.y - low);
    float H = base + amp * (0.6 + 0.5 * ch);
    if (ch > 0.45) {
        float w = 0.42 + 0.1 * hash1(ci + 3.0);
        H -= amp * 0.35;
        float e = 1.0 - sq(cf / w);
        float topC = H + 1.6 * sqrt(max(e, 0.0)) + 0.9 * (fbm2(uv * 0.5 + seed) - 0.5) + 0.15 * (vnoise(uv * 8.0) - 0.5);
        float botC = H - 2.2 * sqrt(max(e, 0.0)) * (0.5 + 0.6 * vnoise(uv * 0.9)) + 0.6 * (vnoise(uv * 2.0) - 0.5) + 0.3;
        float crown = blobs ? 0.0 : (1.0 - smoothstep(-fw, fw, uv.y - topC)) * smoothstep(-fw, fw, uv.y - botC) * step(0.0, e);
        float trunk = (1.0 - smoothstep(0.035, 0.035 + fw / 9.0, abs(cf - 0.06 * sin(uv.y * 0.3 + ci)))) * step(uv.y, H);
        cov = max(cov, max(crown, trunk));
    } else if (ch < 0.12) {
        float w = 0.07 * (1.0 - sat(uv.y / (H + 3.0)));
        float cyp = (1.0 - smoothstep(w * 9.0 - fw, w * 9.0 + fw, abs(cf) * 9.0 + 0.2 * (vnoise(uv * 3.0) - 0.5))) * step(uv.y, H + 3.0);
        cov = max(cov, cyp);
    }
    return cov;
}
float lianas(vec2 uv, float seed, float fw) {
    float u = uv.x * 0.7 + seed;
    float i = floor(u), f = fract(u) - 0.5;
    float h = hash1(i * 1.7 + seed);
    if (h < 0.6 - 0.35 * uJungle) return 0.0;
    float bottom = 4.0 + 16.0 * hash1(i + 9.0);
    float x = f + 0.12 * sin(uv.y * 0.18 + i * 3.0 + uSway * sin(uTime * 0.5 + i) * 0.6);
    float leafy = smoothstep(0.55, 0.75, vnoise(vec2(i * 3.0, uv.y * 1.6)));
    float w = (0.035 + 0.11 * leafy) * 0.7;
    float a = 1.0 - smoothstep(w - fw * 0.7, w + fw * 0.7, abs(x) * 1.43);
    return a * smoothstep(bottom - 0.3, bottom + 0.3, uv.y);
}
void main() {
    int L = int(vLayer + 0.5);
    vec3 p = vW;
    vec3 rd = normalize(p - uEye);
    int pine = uKind == 2 ? 1 : 0;
    float a = 0.0, kind = 1.0, seed = 0.0;
    vec2 uv = p.xy;
    float J = uJungle;
    if (L < 4) {
        uv = L < 2 ? vec2(p.z, p.y) : vec2(p.x, p.y);
        float fw = fwidth(uv.y) * 1.2 + 0.02;
        float base = (L == 3 ? 36.0 : 24.0) + (pine == 1 ? -10.0 : 0.0);
        a = crowns(uv, base, pine == 1 ? 8.0 : 10.0, float(L) * 13.7, fw, pine, true);
        kind = 1.0; seed = float(L);
    } else {
        if (pine == 1) discard;
        int i = L - 13;
        if (abs(p.x) < 11.0 * (1.0 - J) || abs(p.x) > 40.0 || p.y > CAN_Y) discard;
        float fw = fwidth(uv.y) * 1.2 + 0.005;
        a = lianas(uv, float(i) * 4.7, fw);
        kind = 3.0; seed = float(i);
    }
    if (a < 0.5) discard; // (no multisampling: the card's outline cut at half its coverage)
    // one flat green per wall (the far ones paler), the lianas darker; lit where the sun gets through
    float shade = mix(1.0, shadowAt(p, -rd), 0.75);
    vec3 base = kind == 3.0 ? mix(uBark * 0.6, uLeaf, 0.6) : uLeaf * (0.8 + 0.06 * float(L));
    vec3 c = inkHaze(base * (uAmb * 1.3 + uSunCol * 0.45 * pStep(0.5, sunThrough(p + vec3(0.0, 0.5, 0.0)) * shade)), length(p - uEye));
    frag = vec4(max(c, 0.0), pStep(0.5, a));
}
)";

// ---- the bushes: the undergrowth along the court (the hedges of the maquis, the jungle's shrubs and ferns), the
// canopy hanging overhead (seen from below, the sun through its leaves) and the crowns over the walls (the jungle's
// trees, the umbrella pines) as
// clumps of lumpy blobs, instanced: each a shell of leaves (alpha to coverage, its holes showing its inside and its
// dark core), lit by the sun through the canopy, darker toward its heart and its foot, swaying. The jungle grows
// them taller and closes the court's middle; as it recedes they sink back from the middle out.
inline const char* BUSH_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;   // a unit icosphere
layout(location = 1) in vec4 iA;     // the blob's x, its centre's height (in half heights), its z, its half width
layout(location = 2) in vec4 iB;     // its half height, seed, row, shell (0 the leaves, 1 the core)
layout(location = 3) in vec4 iC;     // the clump's |x| (where the clearing reaches it), the clearing's jitter; the
                                     // canopy's: how much it hangs (0 its mass .. 1 a hanging clump)
uniform mat4 uVP;
invariant gl_Position; // (its depth may be laid first)
uniform float uLit;  // (0 drawing the shadow map)
out vec3 vW, vN;
out float vSh;      // the sun's light there (the shadow map, the canopy), per vertex: the clumps are soft
flat out vec4 vB;   // seed, row, shell, growth
float hash3s(vec3 p) { p = fract(p * 0.1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
float vnoise3(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec2 e = vec2(1.0, 0.0);
    return mix(mix(mix(hash3s(i), hash3s(i + e.xyy), f.x), mix(hash3s(i + e.yxy), hash3s(i + e.xxy), f.x), f.y),
               mix(mix(hash3s(i + e.yyx), hash3s(i + e.xyx), f.x), mix(hash3s(i + e.yxx), hash3s(i + e.xxx), f.x), f.y), f.z);
}
// how tall the jungle lets a clump grow (0: sunk into the ground)
float bushGrow(float ax, float jit, int row) {
    float J = uJungle;
    if (row >= 11) return 1.0;   // (the far jungle's crowns)
    if (row >= 9) return 1.0 - iC.z * 0.4 * (1.0 - sat(J * 2.5));   // (the canopy: its hanging clumps draw up)
    if (row <= 4) {
        float jg = row == 0 ? 0.0 : J;   // (the nearest row stays low: the camera stands by it)
        float open = 10.2 * (1.0 - jg) + jit;
        return smoothstep(open - 0.4, open + 1.8, ax) * (1.0 + 2.0 * jg) * (1.0 - 0.5 * uPrime * (1.0 - smoothstep(12.0, 15.0, ax)));
    }
    if (row <= 6) return (0.3 + 1.75 * J) * (1.0 - uPrime);   // (along the court's sides)
    if (row == 8) return sat((33.0 * smoothstep(0.0, 1.0, J) - 5.5) / 6.5);   // (the thicket across the court, tall)
    // the jungle's mass before the temple, only while it is thick
    return smoothstep(0.12, 0.4, J) * 1.5 * smoothstep(-0.5, 1.5, ax - (10.0 * (1.0 - J) - 6.0 * J + jit));
}
void main() {
    int row = int(iB.z + 0.5);
    float g = bushGrow(iC.x, iC.y, row);
    float seed = iB.y;
    vB = vec4(seed, iB.z, iB.w, g);
    vSh = 0.0;
    if (g < 0.02) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); return; }
    bool can = row == 9 || row == 10;
    float lump = 1.0 + (can ? 0.8 : 0.55) * (vnoise3(aPos * 1.9 + seed * 13.0) - 0.5) + (can ? 0.4 : 0.25) * (vnoise3(aPos * 4.3 - seed * 7.0) - 0.5);
    vec3 loc = aPos * lump * (iB.w > 0.5 ? (can ? 0.6 : 0.72) : 1.0);
    float hx = iA.w * sqrt(min(g, 1.0)) * (1.0 + 0.22 * max(g - 1.0, 0.0)), hy = iB.x * g;
    vec3 sc = vec3(hx, hy, hx * 0.9);
    // (the canopy's blobs hang at a height, all of it lifting a little as the jungle recedes, its hanging clumps
    // shortening from below; the far crowns stand at theirs)
    vec3 w = vec3(iA.x, can ? iA.y + iB.x * (1.0 - g) - 8.0 * uJungle : (row >= 11 ? iA.y : iA.y * hy), iA.z) + loc * sc;
    // the wind: the tops sway, the feet hold (the canopy: its lower leaves, its hanging clumps most)
    float up = can ? sat(0.5 - loc.y) * (0.5 + 1.6 * iC.z) : sat(w.y / 3.0) * sat(loc.y + 0.6);
    float ph = uTime * 1.25 + iA.x * 0.37 + iA.z * 0.29 + seed;
    w.x += uSway * 0.09 * up * (sin(ph) + 0.35 * sin(ph * 2.3 + 1.0));
    w.z += uSway * 0.05 * up * cos(ph * 0.8 + 2.0);
    vW = w;
    vN = loc / sc;
    // (the far crowns are the canopy's own top: in the sun, the pines fully)
    if (uLit > 0.5) {
        float st = sunThrough(w + vec3(0.0, 0.5, 0.0));
        vSh = shadowAt(w, normalize(vN)) * (row >= 11 ? mix(st, 1.0, uKind == 2 ? 1.0 : 0.5) : st);
    }
    gl_Position = uVP * vec4(w, 1.0);
}
)";
inline const char* BUSH_SHADOW_FS = R"(#version 330 core
out vec4 frag;
void main() { frag = vec4(1.0); }
)";
inline const char* BUSH_DEPTH_FS = R"(#version 330 core
flat in vec4 vB;
out vec4 frag;
void main() {
    if (!gl_FrontFacing && vB.z <= 0.5) discard;
    frag = vec4(1.0);
}
)";
inline const char* BUSH_FS = R"(#version 330 core
in vec3 vW, vN;
in float vSh;
flat in vec4 vB;
out vec4 frag;
void main() {
    float seed = vB.x, shell = vB.z;
    vec3 N = normalize(vN);
    vec3 Nf = gl_FrontFacing ? N : -N;
    bool core = shell > 0.5, inside = !gl_FrontFacing || core;
    bool can = vB.y > 8.5 && vB.y < 10.5;
    // a flat clump: its shell's front only (the core shows through nothing), its own green, three tones by the sun
    if (inside && !core) discard;
    vec3 alb = uLeaf * (1.25 + 0.4 * hash1(seed * 3.1)) * (can ? 0.8 : 1.0);
    vec3 c = inkTone(alb * 0.9, Nf, pStep(0.5, vSh));
    frag = vec4(max(inkHaze(c, length(vW - uEye)), 0.0), 1.0);
}
)";

// ---- the composite (full resolution): the world inked (its outlines where the depth jumps, the nearer side inked
// and thicker near the eye; its creases where the surface turns, from normals rebuilt from the depth), the braziers'
// flames, the bridge
inline const char* COMP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uColor, uDepth;
uniform vec2 uNF;
float distAt(vec2 uv) {
    float d = texture(uDepth, uv).r;
    if (d >= 0.99999) return 1e5;
    float z = d * 2.0 - 1.0;
    float ze = 2.0 * uNF.x * uNF.y / (uNF.y + uNF.x - z * (uNF.y - uNF.x));
    return ze / dot(rayDir(uv), uFwd);
}
// a point of the world (relative to the eye) and the surface's normal there, from the depth
vec3 posAt(vec2 uv) { return rayDir(uv) * min(distAt(uv), 1e4); }
vec3 normalAt(vec2 uv, vec2 px) {
    vec3 P = posAt(uv);
    return normalize(cross(posAt(uv + vec2(px.x, 0.0)) - P, posAt(uv + vec2(0.0, px.y)) - P));
}
void main() {
    vec2 uv = vUv;
    vec3 col = texture(uColor, uv).rgb;
    float t = distAt(uv);
    vec2 px = 1.0 / vec2(textureSize(uDepth, 0));
    float r = max(mix(3.2, 1.4, smoothstep(6.0, 70.0, t)) * uLineK, 1.0);
    // (the light version: the creases left out)
    bool creases = uLite < 0.5 && t < 70.0;
    vec3 Nc = creases ? normalAt(uv, px) : vec3(0.0);
    float sil = 0.0, cre = 0.0;
    const vec2 D[8] = vec2[8](vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1), vec2(0.7, 0.7), vec2(-0.7, 0.7), vec2(0.7, -0.7), vec2(-0.7, -0.7));
    for (int k = 0; k < 8; k++) {
        vec2 q = uv + D[k] * px * r;
        float tn = distAt(q);
        sil = max(sil, smoothstep(0.025, 0.07, (tn - t) / max(t, 0.5)));
        if (creases && k < 4 && tn < 1e4)
            cre = max(cre, smoothstep(0.75, 0.45, dot(normalAt(q, px), Nc)) * smoothstep(0.02, 0.0, abs(tn - t) / max(t, 0.5) - 0.02));
    }
    col = mix(col, INK, max(sil, cre * 0.8 * (1.0 - smoothstep(20.0, 70.0, t))) * (1.0 - paneMask(uv)));
    if (uDk > 0.0) { vec4 h = heart(rayDir(uv), t); col = mix(col, h.rgb, h.a); }
    // the braziers' flames
    vec3 rd = rayDir(uv);
    if (uPrime > 0.01) {
        for (int i = 0; i < 4; i++) {
            vec3 fp = BRZ[uKind * 4 + i] + vec3(0.0, 1.55 + 0.35 * uPrime - 1.4 * (1.0 - uPrime), 0.0);
            float tc = dot(fp - uEye, rd);
            if (tc < 0.0 || tc > t + 0.5) continue;
            float dd = length(uEye + rd * tc - fp);
            float fl = 0.85 + 0.15 * sin(uTime * 9.0 + float(i) * 2.0) * sin(uTime * 5.3 + float(i));
            float pxw = max(tc * uPx, 0.02);
            col += vec3(3.0, 1.4, 0.4) * uPrime * fl * (exp(-sq(dd / max(0.32, pxw))) + 0.08 * exp(-dd * 0.9));
        }
    }
    col = mix(uBridgeCol, col, uWorldA);
    frag = vec4(max(col, 0.0), 1.0);
}
)";

// ------------------------------------------------------------------------------------------------ sprites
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
uniform float uPxPerUnit;
float sdSeg(vec2 p, vec2 a, vec2 b) { vec2 pa = p - a, ba = b - a; float h = sat(dot(pa, ba) / dot(ba, ba)); return length(pa - ba * h); }
void main() {
    int mode = int(vA.w + 0.5);
    vec2 q = vLocal;
    float r = length(q);
    vec3 c = vB.rgb;
    float px = 1.0 / max(vA.z * uPxPerUnit, 1e-3);
    if (mode == 2) {
        // a stone chip: an irregular angular fragment, lit from the top left
        vec2 p = rot(vC.x) * q;
        float k = vC.y;
        float d = max(max(dot(p, normalize(vec2(1.0, 0.3 + k))), dot(p, normalize(vec2(-0.8, 1.0)))),
                      max(dot(p, normalize(vec2(-0.5 - k, -1.0))), dot(p, normalize(vec2(0.9, -0.7))))) - 0.55;
        float a = 1.0 - smoothstep(-px * 1.5, px * 1.5, d);
        float lit = 0.75 + 0.35 * sat(dot(normalize(p + vec2(0.001)), vec2(-0.6, 0.8)) * (1.0 - sat(-d / 0.3)));
        frag = vec4(c * lit * a * vB.a, a * vB.a);
        return;
    }
    if (mode == 3) {
        // a bird: body and two beating wings, a dark silhouette against the light
        float ph = vC.x;
        float wy = sin(ph) * 0.5;
        float d = length(q * vec2(1.0, 2.2)) - 0.16;
        for (int s = -1; s <= 1; s += 2) {
            vec2 tip = vec2(float(s) * 0.92, wy + 0.08);
            vec2 mid = vec2(float(s) * 0.45, 0.12 + wy * 0.35 + 0.06);
            d = min(d, min(sdSeg(q, vec2(0.0, 0.03), mid) - 0.09, sdSeg(q, mid, tip) - 0.035));
        }
        float a = 1.0 - smoothstep(-px * 1.2, px * 1.2, d);
        frag = vec4(c * a * vB.a, a * vB.a);
        return;
    }
    if (mode == 4) {
        // a butterfly seen from the front: two pairs of wings folding and opening
        float open = 0.25 + 0.75 * abs(cos(vC.x));
        vec2 p = vec2(abs(q.x) / max(open, 0.08), q.y);
        float up = length((p - vec2(0.45, 0.22)) * vec2(1.0, 1.25)) - 0.36;
        float lo = length((p - vec2(0.32, -0.3)) * vec2(1.2, 1.0)) - 0.24;
        float d = min(min(up, lo), length(q * vec2(5.0, 1.0)) - 0.3);
        float a = 1.0 - smoothstep(-px * 1.5 / max(open, 0.3), px * 1.5 / max(open, 0.3), d);
        vec3 col = mix(c, c * 0.35, smoothstep(-0.12, 0.0, max(up, lo) + 0.06));
        frag = vec4(col * a * vB.a, a * vB.a);
        return;
    }
    // a puff of dust
    float v = exp(-r * r * 4.0) * smoothstep(1.0, 0.6, r) * (0.7 + 0.3 * vnoise(q * 3.0 + vC.x * 9.0));
    frag = vec4(c * v * vB.a, v * vB.a);
}
)";

// ------------------------------------------------------------------------------------------------ the backing
// The well's pane and the HUD's two, fitted round its columns: frosted glass (the world seen through blurred, a copy
// of the scene at a quarter of the resolution blurred in two passes), tinted by the pane's colour, square corners
// with a crisp edge.
inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uStep; // one texel along the pass's direction
void main() {
    // a 9-tap gaussian (sigma about 1.6 texels)
    const float W[5] = float[5](0.2486, 0.2046, 0.1140, 0.0430, 0.0110);
    vec3 c = texture(uTex, vUv).rgb * W[0];
    for (int i = 1; i < 5; i++) c += (texture(uTex, vUv + uStep * float(i)).rgb + texture(uTex, vUv - uStep * float(i)).rgb) * W[i];
    frag = vec4(c / (W[0] + 2.0 * (W[1] + W[2] + W[3] + W[4])), 1.0);
}
)";
inline const char* VEIL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform vec3 uVeil;
uniform float uWellA, uColA, uPx;
uniform vec4 uColL, uColR;
uniform vec4 uColS;   // the score's column, on a pane of its own while the drop's world goes by behind it
uniform float uColSA;
uniform sampler2D uFrost; // the scene blurred
float rect(vec2 w, vec4 r) { vec2 c = (r.xy + r.zw) * 0.5, h = (r.zw - r.xy) * 0.5; return max(abs(w.x - c.x) - h.x, abs(w.y - c.y) - h.y); }
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float px = 1.0 / uPx;
    float inW = 1.0 - smoothstep(-px, px, rect(w, vec4(-5.0, -10.0, 5.0, 10.0)));
    float inC = max(1.0 - smoothstep(-px, px, rect(w, uColL)), 1.0 - smoothstep(-px, px, rect(w, uColR)));
    // inside a pane: the blurred world under the pane's tint, replacing the sharp one (opaque); the HUD's panes fade
    // out with the bridge (uColA 0)
    float k = max(inW, inC * uColA / max(uWellA, 1e-3));
    k = max(k, (1.0 - smoothstep(-px, px, rect(w, uColS))) * uColSA);
    vec3 c = mix(texture(uFrost, vUv).rgb, uVeil, uWellA);
    frag = vec4(c * k, k);
}
)";

// ------------------------------------------------------------------------------------------------ pieces
// Each cell one stone block drawn in ink: a square of one flat colour, a bold ink outline, its type's glyph and a
// square frame drawn in a deep tone of its colour. The ghost is its outline and its glyph in a pale tint. A cleared
// block cracks (inked cracks) and falls away in fragments, one after the other.
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, seed
layout(location = 2) in vec4 aB; // tint rgb, alpha
layout(location = 3) in vec4 aC; // mode (0 drum, 1 ghost), erase 0..1, dull, -
uniform mat4 uVP;
out vec2 vLocal;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
const float EXT = 1.2;
void main() {
    vec2 wp = aA.xy + aPos * aA.z * EXT;
    vLocal = aPos * 0.5 * EXT;
    vA = aA; vB = aB; vC = aC;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(#version 330 core
in vec2 vLocal;
flat in vec4 vA;
flat in vec4 vB;
flat in vec4 vC;
out vec4 frag;
uniform float uBridge;
uniform vec3 uBridgeInk;
float sdBoxR(vec2 p, vec2 b, float r) { vec2 q = abs(p) - b + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }
// cracks: the distance to the borders of a few fragments, and the fragment's id
vec3 voro(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    float d1 = 9.0, d2 = 9.0;
    vec2 best = vec2(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(float(x), float(y));
            vec2 o = hash2(i + g) * 0.8 + 0.1;
            float d = length(g + o - f);
            if (d < d1) { d2 = d1; d1 = d; best = i + g; }
            else if (d < d2) d2 = d;
        }
    return vec3(d2 - d1, best);
}

// ---- the glyphs
float sdBox(vec2 p, vec2 b) { vec2 q = abs(p) - b; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0); }
float sdSeg(vec2 p, vec2 a, vec2 b) { vec2 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0); return length(pa - ba * h); }
// a glyph per type: the distance to its strokes' center lines
float glyph(vec2 p, int t) {
    float d = 9.0;
    if (t == 0) { // three bars (the Maya numeral's)
        for (int i = -1; i <= 1; i++) d = min(d, sdSeg(p, vec2(-0.19, float(i) * 0.12), vec2(0.19, float(i) * 0.12)));
    } else if (t == 1) { // sun disc: a ring and its dot
        d = min(abs(length(p) - 0.18), max(length(p) - 0.035, 0.0));
    } else if (t == 2) { // the Kan cross
        d = min(sdSeg(p, vec2(0.0, -0.2), vec2(0.0, 0.2)), sdSeg(p, vec2(-0.2, 0.0), vec2(0.2, 0.0)));
        d = min(d, max(abs(p.x) + abs(p.y) - 0.06, 0.0));
    } else if (t == 3) { // spiral
        float r = length(p), a = atan(p.y, p.x) / 6.2832;
        float k = 0.075;
        float f = r / k - a;
        d = abs(fract(f) - 0.5) * k;
        d = max(d, r - 0.215);
        d = min(d, max(r - 0.03, 0.0));
    } else if (t == 4) { // the serpent: two waves of water
        for (int i = -1; i <= 1; i += 2) {
            float yc = float(i) * 0.08;
            float x = clamp(p.x, -0.2, 0.2);
            float dw = abs(p.y - yc - sin(x * 23.5) * 0.045) / sqrt(1.0 + pow(cos(x * 23.5) * 1.06, 2.0));
            vec2 e = vec2(x, yc + sin(x * 23.5) * 0.045);
            d = min(d, abs(p.x) <= 0.2 ? dw : length(p - e));
        }
    } else if (t == 5) { // a stepped pyramid
        const vec2 P[13] = vec2[](vec2(-0.23, -0.17), vec2(-0.23, -0.06), vec2(-0.13, -0.06), vec2(-0.13, 0.05),
            vec2(-0.05, 0.05), vec2(-0.05, 0.17), vec2(0.05, 0.17), vec2(0.05, 0.05), vec2(0.13, 0.05),
            vec2(0.13, -0.06), vec2(0.23, -0.06), vec2(0.23, -0.17), vec2(-0.23, -0.17));
        for (int i = 0; i < 12; i++) d = min(d, sdSeg(p, P[i], P[i + 1]));
    } else { // the eye
        float v = max(length(p - vec2(0.0, -0.16)) - 0.3, length(p - vec2(0.0, 0.16)) - 0.3);
        d = min(abs(v), max(length(p) - 0.045, 0.0));
    }
    return d;
}
void main() {
    int mode = int(vC.x + 0.5), ty = int(vC.w + 0.5);
    float erase = vC.y;
    float aa = max(length(fwidth(vLocal)) * 0.7071, 1e-4);
    vec2 q = vLocal;
    vec2 sd = vA.xy * vec2(0.173, 0.291) + vA.w;
    vec3 t = vB.rgb;
    const vec3 INKC = vec3(0.035, 0.03, 0.03);
    float db = sdBoxR(q, vec2(0.47), 0.05);
    float ins = 1.0 - smoothstep(-aa, aa, db);
    if (mode == 1) {
        // the ghost: its outline and its glyph, pale
        float ring = 1.0 - smoothstep(0.03 - aa, 0.03 + aa, abs(db + 0.04));
        float gl = 1.0 - smoothstep(0.018 - aa, 0.018 + aa, glyph(q, ty));
        float a = (ring * 0.85 + gl * 0.35 + ins * 0.08) * vB.a;
        vec3 c = mix(mix(t, vec3(1.0), 0.3), uBridgeInk, uBridge);
        frag = vec4(c * a, a);
        return;
    }
    // crumbling: inked cracks open, then the fragments fall away one after the other
    float keep = 1.0, crk = 0.0;
    if (erase > 0.0) {
        vec3 v = voro(q * 3.2 + sd * 5.0);
        float delay = hash(v.yz + sd) * 0.5;
        float k = sat((erase - delay) / 0.5);
        crk = 1.0 - smoothstep(0.02, 0.02 + aa * 2.0, v.x - 0.02 * erase);
        keep = smoothstep(k * 0.42, k * 0.42 + aa, v.x) * step(k, 0.98);
    }
    // one flat fill; the glyph and its frame in a deep tone of it (drawn, not cut); the bold outline, the cracks
    vec3 c = t;
    float gd = min(glyph(q, ty) - 0.03, abs(sdBox(q, vec2(0.31))) - 0.011);
    c = mix(c, mix(INKC, t * 0.25, 0.25), 1.0 - smoothstep(-aa, aa, gd));
    c = mix(INKC, c, 1.0 - smoothstep(-0.055 - aa, -0.055 + aa, db));
    c = mix(c, INKC, crk * 0.9);
    c = mix(c, vec3(dot(c, vec3(0.3, 0.5, 0.2))) * 0.5, vC.z); // (dulled: the game over)
    c = mix(c, uBridgeInk, uBridge);
    float a = ins * vB.a * keep;
    frag = vec4(c * a, a);
}
)";

// ------------------------------------------------------------------------------------------------ lettering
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

// ------------------------------------------------------------------------------------------------ post
inline const char* POST_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uFade, uDim;
void main() {
    vec3 c = texture(uScene, vUv).rgb;
    c *= (1.0 - uDim * 0.5) * uFade;
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.32 * dot(q, q) * 2.0;
    c = c / (1.0 + max(c - 0.7, 0.0) * 0.85);
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    c += (hash(gl_FragCoord.xy + 0.5) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

} // namespace ruins_shaders
