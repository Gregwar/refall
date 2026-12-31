#pragma once
// BLUEPRINT's shaders: the paper, the pen lines, the drafted pieces, the lettering.

namespace blueprint_shaders {

// ---------------------------------------------------------------- paper
// The sheets, each its own matter: emulsion brushed on rag paper; linen film, once folded; a screen and its faint grid;
// the even, streaked blue of an ammonia print. The well's ground is calmer and a little deeper: the parts stand out.
inline const char* PAPER_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uPaper, uPaper2;
uniform vec4 uView;   // center x y, half extent x y (board units)
uniform vec3 uWell;
uniform float uWellA, uSeed, uBridge;
uniform vec3 uBridgeCol;
uniform float uStyle, uDeep, uPx; // which sheet, 0..3; how far in the drop's darker one
uniform vec3 uLineC;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7)) + uSeed) * 43758.5453); }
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
vec3 sheet(vec2 w, float m, float well, vec2 e) {
    vec3 c;
    float calm = 1.0 - well * 0.7;
    if (uStyle < 0.5) {
        float brush = fbm(vec2(w.x * 0.10 + 3.0, w.y * 1.7) + fbm(w * 0.35) * 0.6);
        float fibre = fbm(w * 5.5) - 0.5;
        float pool = fbm(w * 0.16 + 11.0);
        c = mix(uPaper2, uPaper, 0.25 + 0.6 * smoothstep(0.2, 0.8, pool * 0.8 + brush * 0.2));
        c *= 1.0 + (brush - 0.5) * 0.10 * calm + fibre * 0.17 * calm;
    } else if (uStyle < 1.5) {
        vec2 t = w * 7.0;
        float weave = (sin(t.x * 6.2832) * 0.5 + sin(t.y * 6.2832) * 0.5) * min(1.0, uPx / 34.0);
        c = mix(uPaper2, uPaper, 0.35 + 0.65 * m);
        c *= 1.0 + (weave * 0.022 + (fbm(w * 2.6) - 0.5) * 0.12) * calm;
        // its folds: a crease catches the light on one side
        float fx = abs(abs(w.x) - uView.z * 0.5) , fy = abs(w.y - uView.y);
        float sx = (abs(w.x) - uView.z * 0.5) * sign(w.x), sy = w.y - uView.y;
        c *= 1.0 + calm * (exp(-fx * 5.0) * (sx > 0.0 ? 0.09 : -0.10) + exp(-fy * 5.0) * (sy > 0.0 ? 0.09 : -0.10));
    } else if (uStyle < 2.5) {
        c = mix(uPaper2, uPaper, 0.5 + 0.5 * m) * (1.0 + 0.32 * exp(-dot(e, e) * 0.9));
        vec2 g = abs(fract(w + 0.5) - 0.5), G = abs(fract(w / 5.0 + 0.5) - 0.5) * 5.0;
        float dot_ = clamp(1.1 - length(g) * uPx, 0.0, 1.0);
        float big = clamp(0.9 - min(G.x, G.y) * uPx, 0.0, 1.0);
        c += uLineC * (dot_ * 0.075 + big * 0.022) * (1.0 - well * 0.6);
    } else {
        float roll = vnoise(vec2(w.x * 1.6, w.y * 0.02 + 5.0)) * 0.6 + vnoise(vec2(w.x * 6.0, w.y * 0.05)) * 0.4;
        c = mix(uPaper2, uPaper, 0.25 + 0.75 * fbm(w * 0.12 + 2.0));
        c *= 1.0 + ((roll - 0.5) * 0.13 + (fbm(w * 7.0) - 0.5) * 0.07) * calm;
    }
    c *= 1.0 - (0.16 + 0.22 * uDeep) * dot(e * vec2(0.8, 1.0), e * vec2(0.8, 1.0)) * 0.5;
    return c * (1.0 + (hash(floor(gl_FragCoord.xy)) - 0.5) * 0.03);
}
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw; // board units
    float m = fbm(w * 0.09) * 0.65 + fbm(w * 0.33 + 4.1) * 0.35;
    // the well's ground stays calm
    vec2 q = abs(w) - vec2(5.6, 10.6);
    float well = 1.0 - smoothstep(0.0, 1.5, max(q.x, q.y));
    m = mix(m, 0.5, well * 0.85);
    vec3 c = sheet(w, m, well, (vUv - 0.5) * 2.0);
    q = abs(w - vec2(0.0, 0.125)) - vec2(5.0, 10.125);
    c = mix(c, uWell * (1.0 + (m - 0.5) * 0.1), clamp(0.5 - max(q.x, q.y) * uPx, 0.0, 1.0) * uWellA);
    c = mix(c, uBridgeCol, uBridge);
    frag = vec4(c, 1.0);
}
)";
// Under the well, over the drop's machine: the sheet's ground, solid enough for the pieces, and a calmer one behind
// the HUD's columns.
inline const char* PANEL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform vec3 uGround, uWellC;
uniform vec4 uBlock;       // the title block
uniform float uWell, uCols, uPx;
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec2 q = abs(w) - vec2(5.15, 10.25);
    float in_ = clamp(0.5 - max(q.x, q.y) * uPx, 0.0, 1.0);
    // (the machine sinks into the dark towards the well, all along the columns)
    float a = uCols * (1.0 - smoothstep(10.4, 14.0, abs(w.x))) * (1.0 - smoothstep(11.5, 15.0, abs(w.y)));
    // (and under the corners' lettering)
    vec2 lo = vec2(w.x + uView.z, w.y + uView.w), hi = vec2(w.x + uView.z, uView.w - w.y);
    a = max(a, uCols * 0.9 * (1.0 - smoothstep(0.4, 1.0, length(lo / vec2(11.0, 4.6)))));
    a = max(a, uCols * 0.75 * (1.0 - smoothstep(0.4, 1.0, length(hi / vec2(10.0, 3.6)))));
    if (w.x > uBlock.x && w.x < uBlock.z && w.y > uBlock.y && w.y < uBlock.w) a = max(a, uCols * 1.1);
    float b = in_ * uWell;
    frag = vec4(uGround * a * (1.0 - b) + uWellC * b, 1.0 - (1.0 - a) * (1.0 - b));
}
)";

// ---------------------------------------------------------------- pen lines
// One instance per segment: endpoints in board units, a color, a width in pixels and a pattern (solid, hidden line
// dashes, center line dash-dot, dots) continued along the polyline (dist0: the distance from the stroke's start);
// pattern 4 is a solid segment with butt ends instead of round ones (the ghost's dashes, laid out on the CPU).
inline const char* LINE_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x0 y0 x1 y1
layout(location = 2) in vec4 aB; // rgb, alpha
layout(location = 3) in vec4 aC; // width px, pattern, dist0, dash scale
uniform mat4 uVP;
uniform float uPxPerUnit;
out vec2 vSeg;   // along, across (board units)
flat out float vLen;
flat out vec4 vB;
flat out vec4 vC;
void main() {
    vec2 p0 = aA.xy, p1 = aA.zw;
    vec2 d = p1 - p0;
    float L = length(d);
    vec2 t = L > 1e-6 ? d / L : vec2(1.0, 0.0);
    vec2 n = vec2(-t.y, t.x);
    float hw = (aC.x * 0.5 + 1.0) / uPxPerUnit;
    float along = (aPos.x * 0.5 + 0.5) * (L + 2.0 * hw) - hw;
    vec2 wp = p0 + t * along + n * aPos.y * hw;
    vSeg = vec2(along, aPos.y * hw);
    vLen = L;
    vB = aB;
    vC = aC;
    gl_Position = uVP * vec4(wp, 0.0, 1.0);
}
)";
inline const char* LINE_FS = R"(#version 330 core
in vec2 vSeg;
flat in float vLen;
flat in vec4 vB;
flat in vec4 vC;
out vec4 frag;
uniform float uPxPerUnit;
void main() {
    int pat = int(vC.y + 0.5);
    float dx = max(max(-vSeg.x, vSeg.x - vLen), 0.0);
    float hw = vC.x * 0.5;
    float a;
    if (pat == 4) {
        // butt ends: a solid segment cut square at its endpoints (the ghost's dashes)
        a = clamp(hw + 0.5 - abs(vSeg.y) * uPxPerUnit, 0.0, 1.0) * clamp(0.5 - max(-vSeg.x, vSeg.x - vLen) * uPxPerUnit, 0.0, 1.0);
    } else {
        float d = length(vec2(dx, vSeg.y)) * uPxPerUnit;
        // thin lines keep their darkness (coverage spread over a pixel instead of fading out)
        a = clamp(hw + 0.5 - d, 0.0, 1.0);
        if (hw < 0.5) a = clamp(1.0 - d, 0.0, 1.0) * (hw * 2.0);
    }
    if (pat > 0 && pat < 4) {
        float s = max(vC.w, 1e-3);
        float u = (vC.z + clamp(vSeg.x, 0.0, vLen)) / s;
        float px = uPxPerUnit * s; // pixels per pattern unit
        float on;
        if (pat == 1) {
            // hidden line: dash 0.6, gap 0.4
            float f = fract(u);
            on = clamp((0.6 - f) * px, 0.0, 1.0) * clamp(f * px + 0.5, 0.0, 1.0);
        } else if (pat == 2) {
            // center line: long dash, gap, short dash, gap (over 2 units)
            float f = fract(u * 0.5) * 2.0;
            float long_ = clamp((1.3 - f) * px, 0.0, 1.0) * clamp(f * px + 0.5, 0.0, 1.0);
            float short_ = clamp((f - 1.5) * px + 0.5, 0.0, 1.0) * clamp((1.7 - f) * px, 0.0, 1.0);
            on = max(long_, short_);
        } else {
            // dotted: short dots
            float f = fract(u);
            on = clamp((0.25 - f) * px, 0.0, 1.0) * clamp(f * px + 0.5, 0.0, 1.0);
        }
        a *= on;
    }
    a *= vB.a;
    frag = vec4(vB.rgb * a, a);
}
)";

// Composites a premultiplied layer (the pen lines, gathered with MAX blending so that joints and crossings of
// the same ink never darken) over the scene.
inline const char* LAYER_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uLayer;
void main() { frag = texture(uLayer, vUv); }
)";

// ---------------------------------------------------------------- pieces
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aA; // x, y, half, mask
layout(location = 2) in vec4 aB; // tint rgb, alpha
layout(location = 3) in vec4 aC; // kind, type (its hatch style; + 0.9 x how far it has changed for the drop's color), hatch alpha, erase 0..1
layout(location = 4) in vec4 aD; // line rgb, hatch front (board y: hatching drawn below it)
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vWorld;
flat out vec4 vA;
flat out vec4 vB;
flat out vec4 vC;
flat out vec4 vD;
void main() {
    float ext = aA.z + 0.06;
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
uniform float uLineW, uHatchW, uSpacing, uPxPerUnit;
uniform vec3 uPaper;
uniform float uBridge;
uniform vec3 uBridgeInk;
uniform vec3 uDrop[7]; // the drop's colors

bool has(int m, int b) { return ((m >> b) & 1) != 0; }
// Signed distance (cell units) to the outline of the part the cell belongs to: its neighbors of the same piece
// (mask bits: left right down up, down-left down-right up-left up-right) extend it, the others leave a gap.
float shapeSdf(vec2 p, int m) {
    const float g = 0.035, r = 0.02, rc = 0.02;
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
float hashv(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 15731.7); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hashv(i), hashv(i + vec2(1, 0)), f.x), mix(hashv(i + vec2(0, 1)), hashv(i + vec2(1, 1)), f.x), f.y);
}
// A line of a family of parallel lines (coordinate u in board units, spacing sp): coverage, anti-aliased.
float lines(float u, float sp, float wpx) {
    float d = abs(fract(u / sp + 0.5) - 0.5) * sp * uPxPerUnit; // pixels to the nearest line
    return clamp(wpx * 0.5 + 0.5 - d, 0.0, 1.0);
}
// The section hatching of each piece type (I O T S Z J L), in board space so a part's cells continue each other.
float hatch(int style, vec2 w) {
    float sp = uSpacing, wp = uHatchW;
    const float k = 0.70710678;
    if (style == 0) return lines((w.x + w.y) * k, sp, wp);                         // 45 degrees
    if (style == 1) return max(lines((w.x + w.y) * k, sp * 1.35, wp), lines((w.x - w.y) * k, sp * 1.35, wp)); // cross
    if (style == 2) {                                                                // dots
        vec2 g = w / (sp * 1.1);
        vec2 o = vec2(mod(floor(g.y), 2.0) * 0.5, 0.0);
        vec2 f = fract(g + o) - 0.5;
        float d = length(f) * sp * 1.1 * uPxPerUnit;
        return clamp(wp * 1.25 + 0.5 - d, 0.0, 1.0);
    }
    if (style == 3) return lines(w.y, sp, wp);                                      // horizontal
    if (style == 4) return lines((w.x - w.y) * k, sp, wp);                          // 135 degrees
    if (style == 5) return lines(w.x, sp, wp);                                      // vertical
    // steel: pairs of 45 degree lines
    float u = (w.x + w.y) * k;
    return max(lines(u, sp * 2.0, wp), lines(u + sp * 0.45, sp * 2.0, wp));
}

void main() {
    float pxL = length(fwidth(vLocal)) * 0.7071; // cell units per pixel
    float aa = max(pxL, 1e-4);
    float drop = min(fract(vC.y) / 0.9, 1.0);
    vec3 tint = vB.rgb;
    if (drop > 0.0) { // another ink laid over it in strokes at 45 degrees, wider and wider
        float u = abs(fract((vWorld.x + vWorld.y) * 1.6) - 0.5) * 2.0, w = max(fwidth(vWorld.x) * 3.2, 1e-4);
        tint = mix(tint, uDrop[int(vC.y)], drop >= 1.0 ? 1.0 : smoothstep(1.0 - w, 1.0 + w, 1.0 + drop * (1.0 + 2.0 * w) - w - u));
    }
    tint = mix(tint, uBridgeInk, uBridge);
    vec3 lineC = mix(vD.rgb, uBridgeInk, uBridge);
    int mk = int(vA.w + 0.5);
    // each cell paints only its own square toward its neighbors of the same part (no overlap: no seams)
    {
        bool hx = vLocal.x < 0.0 ? has(mk, 0) : has(mk, 1);
        bool vy = vLocal.y < 0.0 ? has(mk, 2) : has(mk, 3);
        if ((hx && abs(vLocal.x - 0.0005) > 0.5005) || (vy && abs(vLocal.y - 0.0005) > 0.5005)) discard;
    }
    float sd = shapeSdf(vLocal, mk);
    // a drafted part: laid in solid colour, its section hatching cut darker into it, a pale crisp outline
    float inside = 1.0 - smoothstep(-aa, aa * 0.5, sd);
    float lw = uLineW * aa;
    float edge = 1.0 - smoothstep(lw * 0.5, lw * 0.5 + aa, abs(sd + lw * 0.5 + aa * 0.5));
    float h = hatch(int(vC.y), vWorld) * (1.0 - smoothstep(-lw * 2.0, -lw, sd));
    // the hatching is drawn up from the impact: only below the front
    float front = vD.w;
    h *= smoothstep(front + 0.04, front - 0.04, vWorld.y);
    float ha = h * vC.z;
    float erase = vC.w;
    float keep = 1.0;
    if (erase > 0.0) {
        // rubbed out: the eraser's strokes take the lines away in streaks, then the rest lifts
        float n = vnoise(vec2(vWorld.x * 2.2, vWorld.y * 11.0)) * 0.7 + vnoise(vWorld * 23.0) * 0.3;
        keep = smoothstep(erase * 1.5 - 0.25, erase * 1.5 - 0.05, n) * (1.0 - smoothstep(0.6, 1.0, erase));
    }
    float side = clamp(0.5 - sd * 1.1, 0.0, 1.0);
    vec3 fill = mix(tint * (0.86 + 0.14 * side), mix(uPaper, uBridgeInk, 0.25), uBridge);
    // (a little deeper than the tint, its colour kept)
    fill = mix(max(mix(vec3(dot(fill, vec3(0.299, 0.587, 0.114))), fill, 1.18), 0.0) * mix(0.78, 0.97, drop), fill, uBridge);
    vec3 body = mix(fill, fill * mix(0.62, 0.52, uBridge), ha * 0.62);
    float a = inside * vB.a * keep;
    frag = vec4(mix(body, lineC, edge) * a, a);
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
inline const char* TEXT_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;   // pixels, top-left origin
layout(location = 1) in vec2 aUv;
uniform vec2 uRes;
out vec2 vUv;
void main() {
    vUv = aUv;
    gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
// Lettering with a thin halo of paper, so it stays clean where it crosses a line.
inline const char* TEXT_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uFont;
uniform vec3 uInk, uHalo;
uniform float uAlpha, uHaloA;
void main() {
    float d = texture(uFont, vUv).r;
    float w = max(fwidth(d), 1e-3) * 0.75;
    float fill = smoothstep(0.45 - w, 0.45 + w, d);
    float halo = smoothstep(0.28 - w, 0.28 + w, d) * uHaloA;
    // the ink over its halo (premultiplied), so thin strokes keep their color
    float a = max(fill, halo);
    vec3 c = uInk * fill + uHalo * (a - fill);
    frag = vec4(c, a) * uAlpha;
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
    frag = vec4(pow(max(c, 0.0), vec3(1.0 / 2.2)), 1.0);
}
)";

} // namespace blueprint_shaders
