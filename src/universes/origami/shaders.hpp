#pragma once
// ORIGAMI's shaders (see origami.cpp): one paper for everything, a finishing pass.
#include <string>

namespace origami_shaders {

inline const char* PAPER_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec3 aCol;
layout(location = 3) in vec4 aEdge; // the distances to the creases (3) and to the paper's cut edge
layout(location = 4) in vec3 aMisc; // open to the sky, sheets thick, material
layout(location = 5) in vec2 aUv;   // on the paper
uniform mat4 uVP;
out vec3 vPos;
out vec3 vNrm;
out vec4 vEdge;
out vec2 vAo;
out vec2 vUv;
out vec3 vCol;
flat out float vMat;
void main() {
    vPos = aPos;
    vNrm = aNrm;
    vEdge = aEdge;
    vAo = aMisc.xy;
    vUv = aUv;
    vCol = aCol;
    vMat = aMisc.z;
    gl_Position = uVP * vec4(aPos, 1.0);
}
)";
inline const char* PAPER_FS = R"(#version 330 core
in vec3 vPos;
in vec3 vNrm;
in vec4 vEdge;
in vec2 vAo;
in vec2 vUv;
in vec3 vCol;
flat in float vMat; // the material: 0 the world, 0.25 the sky, the cranes (no air before them),
                    // 1 the pieces, 2 the well, 3 a plain line
out vec4 frag;
uniform mat4 uLightVP;
uniform vec3 uSun, uSunCol, uSky, uGround, uLampPos, uLampCol, uSheet, uHaze;
uniform vec4 uWell;    // the well's window in pixels
uniform vec4 uHazeAt;  // from this depth, to that one, how much; how quiet behind the HUD's columns
uniform vec4 uLeft, uRight; // the HUD's columns, in pixels
uniform float uQuiet;
uniform vec3 uGlow, uGlowDir, uSunGlow; // the drop's own light on the pieces: the dragon's, the sun's
uniform float uPx, uSoft, uDark, uFoil, uEyeZ;
uniform sampler2DShadow uShadow;
uniform sampler2D uFibre;
const vec2 TAPS[12] = vec2[12](vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696, 0.457), vec2(-0.203, 0.621),
    vec2(0.962, -0.195), vec2(0.473, -0.480), vec2(0.519, 0.767), vec2(0.185, -0.893), vec2(0.507, 0.064), vec2(0.896, 0.412),
    vec2(-0.322, -0.933), vec2(-0.792, -0.598));
float box(vec2 p, vec4 r, float soft) {
    vec2 d = max(r.xy - p, p - r.zw);
    return 1.0 - smoothstep(-0.6 * soft, soft, max(d.x, d.y));
}
float lit(vec3 p) {
    vec4 q = uLightVP * vec4(p, 1.0);
    vec3 s = q.xyz * 0.5 + 0.5;
    if (s.x < 0.0 || s.y < 0.0 || s.x > 1.0 || s.y > 1.0 || s.z > 1.0) return 1.0;
    float a = fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453) * 6.2832;
    mat2 r = mat2(cos(a), sin(a), -sin(a), cos(a)) * uSoft;
    float v = 0.0;
    for (int i = 0; i < 12; i++) v += texture(uShadow, vec3(s.xy + r * TAPS[i], s.z));
    return v / 12.0;
}
void main() {
    if (vMat < 0.5 && gl_FragCoord.x > uWell.x && gl_FragCoord.x < uWell.z && gl_FragCoord.y > uWell.y && gl_FragCoord.y < uWell.w)
        discard; // the well: nothing of the world ever crosses it
    if (vMat > 2.5) { frag = vec4(vCol, 0.0); return; }
    vec4 f = texture(uFibre, vUv * 0.16); // r: fibres, g: the pulp's clouds, ba: its relief
    vec3 n = normalize(vNrm);
    n = normalize(n + vec3((f.ba - 0.5) * 0.22, 0.0));
    float d = dot(n, uSun);
    vec3 face = d >= 0.0 ? n : -n;
    float s = lit(vPos + face * 0.07);
    vec3 col = vCol * (1.0 + (f.r - 0.35) * 0.16 + (f.g - 0.5) * 0.10);
    float px = uPx * max(0.2, (uEyeZ - vPos.z) / uEyeZ);
    float sky = vAo.x;
    vec3 amb = mix(uGround, uSky, 0.5 + 0.5 * n.y * 0.7 + 0.15 * n.z) * sky;
    vec3 c = col * (amb + uSunCol * max(d, 0.0) * s);
    // thin paper: the light of the other side comes through, fewer sheets, more of it
    float thin = exp(-0.75 * (vAo.y - 1.0)) * (0.78 + 0.5 * (f.g - 0.5) - 0.55 * f.r);
    c += col * sqrt(col) * uSunCol * vec3(1.0, 0.88, 0.72) * max(-d, 0.0) * s * 0.55 * thin;
    vec3 tl = uLampPos - vPos;
    float r2 = dot(tl, tl);
    float back = max(dot(-n, tl) / sqrt(r2), 0.0);
    c += sqrt(col) * uLampCol * thin * (0.25 + 0.75 * back) / (1.0 + r2 * 0.0006) * step(vMat, 0.5);
    c += col * uGlow * (0.35 + 1.1 * max(dot(n, uGlowDir), 0.0));
    c += col * uSunGlow * (0.35 + 1.1 * max(dot(n, vec3(-0.75, 0.25, 0.61)), 0.0));
    // foil: a glint
    float sheen = pow(max(dot(n, normalize(uSun + vec3(0.0, 0.0, 1.0))), 0.0), 26.0);
    c += uFoil * (col + 0.05) * sheen * (0.35 + 0.65 * s) * 0.9;
    // the creases, pressed: a fine worn line; the cut edge, the paper's white core
    float e = min(vEdge.x, min(vEdge.y, vEdge.z));
    float line = 1.0 - smoothstep(0.35 * px, 1.5 * px, e);
    c *= 1.0 + line * mix(-0.10, 0.22, uDark);
    float cut = 1.0 - smoothstep(0.7 * px + 0.012, 1.7 * px + 0.012, vEdge.w);
    c = mix(c, (uSheet * 0.5 + col * 0.5 + 0.12) * (amb + uSunCol * (0.35 + 0.5 * max(d, 0.0) * s)), cut * 0.75);
    // the air between the far folds
    float h = clamp((uHazeAt.x - vPos.z) / (uHazeAt.x - uHazeAt.y), 0.0, 1.0) * uHazeAt.z * step(vMat, 0.1);
    // (and a calmer light behind the HUD's columns)
    c = mix(c, uHaze, h);
    if (vMat < 0.1) {
        float q = max(box(gl_FragCoord.xy, uLeft, 2.0 / uPx), box(gl_FragCoord.xy, uRight, 2.0 / uPx)) * uHazeAt.w;
        c = mix(c, uHaze * uQuiet, q);
    }
    frag = vec4(max(c, 0.0), vMat > 0.5 && vMat < 1.5 ? 1.0 : 0.0);
}
)";
inline const char* DEPTH_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uLightVP;
void main() { gl_Position = uLightVP * vec4(aPos, 1.0); }
)";
inline const char* DEPTH_FS = R"(#version 330 core
out vec4 frag;
void main() { frag = vec4(1.0); }
)";
inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uSlow, uDim, uFade, uBridge, uOver;
uniform vec3 uBridgeCol, uBridgeInk, uSheet; // linear
uniform vec4 uBox[24], uWell; // the HUD's lines, the well (pixels)
uniform int uBoxes;
uniform vec2 uRes;
uniform float uDark, uHold; // (uHold: 0 as the set opens out of the black before a song)
uniform vec3 uTone; // the air's color (sRGB)
// The ground of the lettering: its lightness bent to one side (dark behind pale letters, light behind deep ones), its folds
// kept.
vec3 ground(vec3 c, float a) {
    vec2 p = vUv * uRes;
    if (p.x > uWell.x && p.x < uWell.z && p.y > uWell.y && p.y < uWell.w) return c;
    float reach = uRes.y * 0.10, q = 0.0;
    for (int i = 0; i < uBoxes; i++) {
        vec2 d = max(max(uBox[i].xy - p, p - uBox[i].zw), vec2(0.0)) / reach;
        q = 1.0 - (1.0 - q) * (1.0 - exp(-4.2 * dot(d, d))); // (the lines' veils run together, no edge to them)
    }
    q *= (1.0 - a) * uHold;
    if (q < 0.01) return c;
    vec3 v = uDark > 0.5 ? c : 1.0 - c;
    float l = dot(v, vec3(0.2126, 0.7152, 0.0722)) + 1e-4, r = l / mix(0.41, 0.37, uDark);
    float k = mix(1.0, 1.0 / sqrt(sqrt(1.0 + r * r * r * r)), q);
    v *= k;
    // what is bent takes the air's own color, a mist over the folds
    return mix(uDark > 0.5 ? v : 1.0 - v, uTone, mix(0.32, 0.65, uDark) * smoothstep(0.0, 0.5, 1.0 - k));
}
void main() {
    vec4 s = texture(uScene, vUv);
    vec3 c = s.rgb;
    vec2 v = vUv * 2.0 - 1.0;
    c *= 1.0 - 0.16 * dot(v * vec2(0.8, 0.9), v * vec2(0.8, 0.9)) * (1.0 - s.a);
    // slow motion: the blue hour
    vec3 dusk = c * vec3(0.42, 0.55, 0.95) * 0.85;
    c = mix(c, dusk, uSlow);
    float g = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(c, vec3(g) * 0.92, uOver * 0.5);
    c = mix(c, mix(uBridgeCol, uBridgeInk, clamp(s.a, 0.0, 1.0)), uBridge);
    c = mix(c, uSheet, uDim * 0.6);
    c *= (1.0 - uDim * 0.15) * uFade;
    // the highlights rolled off, the rest as it is
    c = mix(c, 0.7 + 0.3 * (1.0 - exp(-(c - 0.7) / 0.3)), step(vec3(0.7), c));
    c = ground(pow(max(c, vec3(0.0)), vec3(1.0 / 2.2)), s.a);
    c += (fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    frag = vec4(c, 1.0);
}
)";

} // namespace origami_shaders
