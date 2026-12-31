#pragma once
// VECTOR's shaders: a color tube. The beams carry their color, linear RGB energy, so every line may have its own; the
// phosphor keeps it a little while (persistence) and the composite exposes it through the glass.

namespace vector_shaders {

// One beam segment per instance, a color at each end. layer 0: the world (behind the well and the HUD columns), 1: the
// board. A negative width: the beam dwells at both ends (it slows down to turn there,
// as on a real tube: brighter corners).
inline const char* LINE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iA;        // xyz, width (px)
layout(location = 2) in vec4 iB;        // xyz, layer
layout(location = 3) in vec4 iCA;       // color x intensity at A, white-hot part
layout(location = 4) in vec4 iCB;       // the same at B
uniform mat4 uVP;
uniform vec2 uRes;
uniform float uDist;                    // the camera's distance to the board
out vec2 vP;
flat out vec2 vA, vB;
flat out float vW, vLayer, vDwell;
flat out vec4 vCA, vCB;
void main() {
    float layer = iB.w;
    vec4 ca = uVP * vec4(iA.xyz, 1.0), cb = uVP * vec4(iB.xyz, 1.0);
    const float NEAR_W = 0.6;
    if (ca.w < NEAR_W && cb.w < NEAR_W) { gl_Position = vec4(3.0, 3.0, 3.0, 1.0); return; }
    if (ca.w < NEAR_W) ca = mix(ca, cb, (NEAR_W - ca.w) / (cb.w - ca.w));
    if (cb.w < NEAR_W) cb = mix(cb, ca, (NEAR_W - cb.w) / (ca.w - cb.w));
    vec2 sa = (ca.xy / ca.w * 0.5 + 0.5) * uRes, sb = (cb.xy / cb.w * 0.5 + 0.5) * uRes;
    vec2 d = sb - sa;
    float len = length(d);
    vec2 dir = len > 1e-3 ? d / len : vec2(1.0, 0.0);
    vec2 nrm = vec2(-dir.y, dir.x);
    float w = abs(iA.w), k = 1.0;
    if (layer < 0.5) {
        // depth: near lines a little wider, far ones finer; under a pixel, dimmer rather than finer
        w *= clamp(1.35 * uDist / min(ca.w, cb.w), 0.5, 1.7);
        k = min(1.0, w / 0.75);
        w = max(w, 0.75);
    }
    float R = w * 4.5 + 1.5;
    vec2 p = mix(sa, sb, aCorner.x) + dir * (aCorner.x * 2.0 - 1.0) * R + nrm * aCorner.y * R;
    float z = clamp(mix(ca.z / ca.w, cb.z / cb.w, aCorner.x), -1.0, 1.0);
    gl_Position = vec4(p / uRes * 2.0 - 1.0, z, 1.0);
    vP = p; vA = sa; vB = sb; vW = w; vCA = iCA * k; vCB = iCB * k; vLayer = layer; vDwell = iA.w < 0.0 ? 1.0 : 0.0;
}
)";

inline const char* LINE_FS = R"(#version 330 core
in vec2 vP;
flat in vec2 vA, vB;
flat in float vW, vLayer, vDwell;
flat in vec4 vCA, vCB;
uniform vec2 uQuad[4];     // the well, in pixels (bottom-left origin), counter-clockwise
uniform vec4 uRects[2];    // the HUD's columns: x0, y0, x1, y1 (pixels, bottom-left origin)
uniform float uQuadDim, uQuadPad, uRectDim;
out vec4 frag;
float edge(vec2 a, vec2 b, vec2 p) { vec2 e = normalize(b - a); return (p.x - a.x) * e.y - (p.y - a.y) * e.x; }
void main() {
    vec2 ab = vB - vA;
    float l2 = dot(ab, ab);
    float t = l2 > 1e-4 ? clamp(dot(vP - vA, ab) / l2, 0.0, 1.0) : 0.0;
    float d = length(vP - (vA + ab * t));
    float g = exp(-0.5 * d * d / (vW * vW));
    float halo = 0.09 * max(0.0, exp(-d / (vW * 1.9)) - 0.09);
    float k = g + halo;
    if (vDwell > 0.5) {
        float e = min(length(vP - vA), length(vP - vB)) / (vW * 1.9);
        k *= 1.0 + 1.3 * exp(-0.5 * e * e);
    }
    vec4 c = mix(vCA, vCB, t);
    vec3 col = c.rgb * k + vec3(1.0, 0.97, 0.93) * c.a * (g * g + 0.4 * halo);
    if (vLayer < 0.5) {
        vec2 p = gl_FragCoord.xy;
        float m = 1e9;
        for (int i = 0; i < 4; i++) m = min(m, -edge(uQuad[i], uQuad[(i + 1) % 4], p));
        float q = 1.0 - (1.0 - uQuadDim) * smoothstep(-uQuadPad, 0.0, m);
        for (int i = 0; i < 2; i++) {
            vec4 r = uRects[i];
            float mr = min(min(p.x - r.x, r.z - p.x), min(p.y - r.y, r.w - p.y));
            float pd = (r.z - r.x) * 0.34; // (softly: no cut in a wing passing behind)
            q *= 1.0 - (1.0 - uRectDim) * smoothstep(-pd, pd, mr);
        }
        col *= q;
    }
    frag = vec4(col, 0.0); // (alpha: where the pieces are)
}
)";

// The pieces: one instance per cell, the contour of the whole piece worked out from the cell's neighbours (one clean
// silhouette, no seam inside), a beam running along it, the inside lit and scanned by a fine raster of its own.
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iP;        // center, size (1: a cell of the well)
layout(location = 2) in vec4 iD;        // neighbours of the same piece (bits), type (+ 0.9 x how far it has changed for the drop's color), intensity, hot (< -0.5: the ghost)
layout(location = 3) in vec2 iS;        // the cell's own stretch
uniform mat4 uVP;
uniform vec2 uRes;
out vec2 vL;
flat out vec4 vD;
flat out float vPx;
void main() {
    vec2 q = vec2(aCorner.x - 0.5, aCorner.y * 0.5);
    vL = q;
    vec4 c = uVP * vec4(iP.xyz + vec3(q * iS * iP.w, 0.0), 1.0);
    vec4 e = uVP * vec4(iP.xyz + vec3(iP.w, 0.0, 0.0), 1.0), o = uVP * vec4(iP.xyz, 1.0);
    vPx = max(1.0, (e.x / e.w - o.x / o.w) * 0.5 * uRes.x); // pixels per cell
    vD = iD;
    gl_Position = c;
}
)";

inline const char* CELL_FS = R"(#version 330 core
in vec2 vL;
flat in vec4 vD;
flat in float vPx;
uniform vec3 uCol[7], uDrop[7]; // (the drop's)
uniform float uLine;       // the contour's half width, pixels at a cell of the well
out vec4 frag;
const float G = 0.055;     // half the gap between two pieces
const float RC = 0.10;     // the outer corners' radius
bool bit(int m, int b) { return ((m >> b) & 1) == 1; }
// the distance from the piece's edge, in cells (> 0 inside)
float inside(vec2 p, int m) {
    // neighbours: 0 right, 1 left, 2 up, 3 down, 4 up right, 5 up left, 6 down right, 7 down left
    bool sx = bit(m, p.x > 0.0 ? 0 : 1), sy = bit(m, p.y > 0.0 ? 2 : 3);
    int di = p.y > 0.0 ? (p.x > 0.0 ? 4 : 5) : (p.x > 0.0 ? 6 : 7);
    vec2 r = 0.5 - G - abs(p);
    if (!sx && !sy) {
        vec2 q = RC - r;
        return RC - (length(max(q, 0.0)) + min(max(q.x, q.y), 0.0));
    }
    if (sx && !sy) return r.y;
    if (sy && !sx) return r.x;
    if (bit(m, di)) return 1.0;
    // the joint of an L: rounded the other way
    vec2 q = r;
    return max(max(q.x, q.y), 0.0) > 0.0 ? length(max(q, 0.0)) : max(q.x, q.y);
}
float ln(float x, float px, float w) { // a raster of lines, one per unit of x, w its half width in pixels
    float d = abs(fract(x) - 0.5) * px;
    return exp(-0.5 * d * d / (w * w));
}
void main() {
    int m = int(vD.x + 0.5), type = int(vD.y);
    float in_ = vD.z, hot = vD.w;
    float d = inside(vL, m);
    vec3 c = uCol[type];
    float drop = min(fract(vD.y) / 0.9, 1.0), line = 0.0;
    if (drop > 0.0) { // the beam draws the piece again in the drop's color, from its contour inwards
        float front = drop * 0.62 - 0.08;
        c = drop >= 1.0 ? uDrop[type] : mix(uDrop[type], c, smoothstep(front - 0.03, front + 0.03, d));
        line = drop >= 1.0 ? 0.0 : exp(-pow((d - front) * 22.0, 2.0)) * step(0.0, d);
    }
    float px = vPx, w = uLine * clamp(px / 26.0, 0.7, 3.0);
    if (hot < -0.5) {
        // the ghost: the contour alone, in one line, fainter than a piece's
        float e = (d - 0.03) * px / (w * 0.85);
        frag = vec4(c * in_ * (0.75 * exp(-0.5 * e * e) + 0.05 * step(0.0, d)), 0.0);
        return;
    }
    float e = (d - 0.02) * px / w;
    float k = exp(-0.5 * e * e);
    // the inside: lit, a fine raster over it, brighter by the edge
    vec2 q = vL + 0.5;
    float s = 4.0, r;
    if (type == 0) r = ln(q.y * s, px / s, w * 0.55);
    else if (type == 1) r = max(ln(q.y * 3.0, px / 3.0, w * 0.5), ln(q.x * 3.0, px / 3.0, w * 0.5));
    else if (type == 2) r = ln((q.x + q.y) * 3.0, px / 3.0 * 0.707, w * 0.55);
    else if (type == 3) r = ln(q.x * s, px / s, w * 0.55);
    else if (type == 4) r = ln((q.x - q.y) * 3.0, px / 3.0 * 0.707, w * 0.55);
    else if (type == 5) r = max(ln((q.x + q.y) * 2.0, px / 2.0 * 0.707, w * 0.5), ln((q.x - q.y) * 2.0, px / 2.0 * 0.707, w * 0.5));
    else r = 0.0;
    float in2 = smoothstep(0.0, 2.0, d * px - w);
    float body = in2 * (0.30 + 0.30 * r * smoothstep(0.06, 0.12, d) + 0.16 * exp(-d * 9.0));
    if (drop > 0.0) body = mix(body, in2 * (0.92 + 0.30 * r * smoothstep(0.06, 0.12, d) + 0.10 * exp(-d * 9.0)), drop); // (lit through)
    vec3 col = c * in_ * (1.05 * k + body);
    col += c * in_ * line;
    col += vec3(1.0, 0.97, 0.93) * in_ * (0.16 * k * k + hot * (k + 0.35 * in2));
    frag = vec4(col, step(-0.05, d)); // (its outline whole, up to the gap)
}
)";

inline const char* DECAY_FS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uPrev;
uniform float uDecay;
out vec4 frag;
void main() { frag = vec4(max(texture(uPrev, vUv).rgb * uDecay - 0.0015, 0.0), 0.0); }
)";

// The glow: the picture halved, and halved again, then added back up.
inline const char* DOWN_FS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uTexel;
uniform float uPieces; // how much of the pieces' light glows (their place is in the alpha)
out vec4 frag;
vec3 at(vec2 d) { vec4 s = texture(uTex, vUv + uTexel * d); return s.rgb * mix(1.0, uPieces, s.a); }
void main() { frag = vec4((at(vec2(-1.0, -1.0)) + at(vec2(1.0, -1.0)) + at(vec2(-1.0, 1.0)) + at(vec2(1.0, 1.0))) * 0.25, 0.0); }
)";

inline const char* UP_FS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uTexel;
out vec4 frag;
void main() {
    vec4 s = texture(uTex, vUv) * 4.0;
    s += texture(uTex, vUv + vec2(uTexel.x, 0.0)) * 2.0 + texture(uTex, vUv - vec2(uTexel.x, 0.0)) * 2.0;
    s += texture(uTex, vUv + vec2(0.0, uTexel.y)) * 2.0 + texture(uTex, vUv - vec2(0.0, uTexel.y)) * 2.0;
    s += texture(uTex, vUv + uTexel) + texture(uTex, vUv - uTexel);
    s += texture(uTex, vUv + vec2(uTexel.x, -uTexel.y)) + texture(uTex, vUv + vec2(-uTexel.x, uTexel.y));
    frag = s / 16.0;
}
)";


// Flat panels in pixels (refall-scene's menu).
inline const char* PANEL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform vec2 uRes;
void main() { gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0); }
)";
inline const char* PANEL_FS = R"(#version 330 core
uniform vec4 uColor;
out vec4 frag;
void main() { frag = uColor; }
)";

// The glass: the picture and its glow exposed, the curved face, faint scan lines, the tube switching on and off, the
// bridge of a change of world.
inline const char* COMPOSITE_FS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uAccum, uBloom;
uniform vec2 uRes;
uniform float uGain, uBloomAmt, uCurv, uScan, uTime, uDegauss, uFade;
uniform vec3 uInk;             // the last line / dot's color
uniform vec2 uCollapse;
uniform float uDot, uBridge;
uniform vec3 uBridgeColor, uBridgeInk;
out vec4 frag;
void main() {
    vec2 c = vUv - 0.5;
    float aspect = uRes.x / uRes.y;
    vec2 ca = c * vec2(aspect, 1.0);
    float r2 = dot(ca, ca) / (aspect * aspect * 0.25 + 0.25);
    c *= (1.0 + uCurv * r2) / (1.0 + uCurv * 0.5);
    if (uDegauss > 0.0)
        c += uDegauss * vec2(0.008 * sin(c.y * 23.0 + uTime * 31.0), 0.005 * sin(c.x * 17.0 - uTime * 27.0));
    vec2 q = abs(c) * 2.0;
    vec2 dq = max(q - vec2(1.0 - 0.03 / aspect, 0.97), 0.0) / vec2(0.03 / aspect, 0.03);
    float glass = 1.0 - smoothstep(0.75, 1.0, length(dq));
    if (q.x > 1.0 || q.y > 1.0) glass = 0.0;
    vec2 cc = c / max(uCollapse, vec2(1e-3));
    vec2 uv = cc + 0.5;
    float inside = step(abs(cc.x), 0.5) * step(abs(cc.y), 0.5);
    vec4 a4 = texture(uAccum, uv);
    vec3 e = a4.rgb * inside;
    vec3 b = texture(uBloom, uv).rgb * inside * (1.0 - 0.8 * a4.a); // the pieces keep their own color, not their neighbours' glow
    float squeeze = 1.0 / max(0.04, sqrt(uCollapse.x * uCollapse.y));
    vec3 lin = (e + uBloomAmt * b) * uGain * min(sqrt(squeeze), 2.5);
    if (uDot > 0.0) {
        float hy = uCollapse.y * 0.5, hx = uCollapse.x * 0.5 * aspect;
        float dy = max(abs(c.y) - hy, 0.0) * uRes.y, dx = max(abs(c.x * aspect) - hx, 0.0) * uRes.y;
        float r = sqrt(dx * dx + dy * dy);
        lin += (uInk * 1.2 + vec3(0.7)) * (exp(-0.5 * r * r / 3.0) + 0.3 * exp(-r / 14.0)) * uDot * (1.0 - smoothstep(0.02, 0.2, uCollapse.y)); // (once it is thin: never the whole screen)
    }
    float mx = max(lin.r, max(lin.g, lin.b));
    lin *= mx / (mx + 0.03);                      // toe: the faint halos sink back into black, their hue kept
    lin += max(mx - 1.1, 0.0) * 0.16;             // too much light burns toward white
    vec3 col = 1.0 - exp(-lin);
    float scan = 0.5 + 0.5 * cos(gl_FragCoord.y * 3.14159265 * 2.0 / 3.0);
    col *= 1.0 - uScan * scan * (1.0 - uBridge);
    col *= 1.0 - 0.25 * r2 * (1.0 - uBridge);
    col *= mix(glass, 1.0, uBridge);
    if (uBridge > 0.0) {
        float k = clamp(mx * 1.1, 0.0, 1.0);
        col = mix(col, mix(uBridgeColor, uBridgeInk, k), uBridge);
    }
    col *= uFade;
    frag = vec4(pow(max(col, 0.0), vec3(1.0 / 2.2)), 1.0);
}
)";

} // namespace vector_shaders
