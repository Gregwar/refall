#pragma once
// RISOGRAPH's shaders (see risograph.cpp).
//
// The frame is a print. Two buffers of ink coverage, one channel per drum: r = ink A (the key), g = ink B, b = ink C
// (the third ink of the peaks). The picture's forms go into the first (FORMS_FS), each drum's through its own screen of
// round dots and a little out of register; the pieces, the well's marks and the menus' panels into the second (MARK_FS,
// PANEL_FS; a = the structure: the stack, solid, for the bridge). COMPOSITE_FS prints both on the paper with the drums'
// grain, the inks multiplied over white paper (overprints darken) or laid like light over black paper.

namespace risograph_shaders {

// Shared helpers, inserted after each fragment shader's #version line.
inline const char* COMMON_GLSL = R"(
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}
)";

// ---------------------------------------------------------------- the picture's forms
// A few flat shapes, each laid by one drum: solid at one end, going down to dots toward the other; the shapes of a drum
// share its screen (a lattice of round dots at the drum's own angle). Near the well and the HUD's columns the dots shrink
// to nothing: the play area is bare paper. In the drop the screens open up: the dots twice as big, a swell running out
// through them.
inline const char* FORMS_FS = R"(#version 330 core
#define NSHAPES 8
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;            // center xy, half extents xy (board units)
uniform vec4 uShapeA[NSHAPES]; // center xy, size xy
uniform vec4 uShapeB[NSHAPES]; // rotation, type (0 disc, 1 block, 2 half disc), drum, density
uniform vec4 uShapeC[NSHAPES]; // gradient: angle, density kept at its far end (0..1), how far its ink is laid (0..1), half length
uniform int uCount;
uniform float uPx;             // board units per pixel
uniform vec4 uWell, uColL, uColR; // kept bare: center xy, half extents xy
uniform float uReach;          // how far from them the ink is at full density
uniform vec2 uOff[3];          // the drums' registration (board units)
uniform vec3 uScreen[3];       // each drum's screen: angle (as cos, sin), dots per board unit
uniform vec4 uFocus;           // what the screens open up from: right xy, left xy
uniform vec4 uOpen;            // the drop: how far the screens are open 0..1, the swell's phase, its depth, the bass
float roundd(vec2 p, vec4 b, float r) { vec2 e = abs(p - b.xy) - b.zw + r; return length(max(e, 0.0)) + min(max(e.x, e.y), 0.0) - r; }
float boxd(vec2 p, vec4 b) { vec2 e = abs(p - b.xy) - b.zw; return length(max(e, 0.0)) + min(max(e.x, e.y), 0.0); }

float shapeDist(int type, vec2 q, vec2 sz) {
    if (type == 1) { vec2 e = abs(q) - sz; return length(max(e, 0.0)) + min(max(e.x, e.y), 0.0); } // a block
    if (type == 2) return max(length(q) - sz.x, -q.y); // a half disc
    return length(q) - sz.x; // a disc
}

void main() {
    vec2 p0 = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec3 ink = vec3(0.0);
    float spots[3];
    float soft[3];
    for (int k = 0; k < 3; k++) {
        vec2 p = p0 - uOff[k];
        vec2 l = p - (p.x > uView.x ? uFocus.xy : uFocus.zw);
        vec2 c = uScreen[k].xy;
        l = vec2(c.x * l.x + c.y * l.y, c.x * l.y - c.y * l.x) * uScreen[k].z;
        vec2 f = fract(l) - 0.5;
        spots[k] = length(f);
        soft[k] = uPx * uScreen[k].z;
    }
    float open = uOpen.x;
    for (int i = 0; i < uCount; i++) {
        float dens = uShapeB[i].w;
        int k = int(uShapeB[i].z + 0.5);
        if (dens <= 0.003 || uShapeC[i].z <= 0.003) continue;
        vec2 p = p0 - uOff[k];
        float bare = min(boxd(p, uWell), min(roundd(p, uColL, 2.0), roundd(p, uColR, 2.0)));
        if (bare <= 0.0) continue;
        vec2 q = p - uShapeA[i].xy;
        float c = cos(uShapeB[i].x), s = sin(uShapeB[i].x);
        q = vec2(c * q.x + s * q.y, -s * q.x + c * q.y);
        float d = shapeDist(int(uShapeB[i].y + 0.5), q, uShapeA[i].zw);
        float inside = clamp(0.5 - d / uPx, 0.0, 1.0);
        if (inside <= 0.0) continue;
        // the ink along the shape: solid at one end, the dots smaller and smaller toward the other
        vec2 gd = vec2(cos(uShapeC[i].x), sin(uShapeC[i].x));
        float t = clamp(0.36 + 0.64 * dot(p - uShapeA[i].xy, gd) / uShapeC[i].w, 0.0, 1.0);
        float de = dens * mix(1.0, uShapeC[i].y, t);
        de *= clamp(uShapeC[i].z * 1.7 - 0.7 * t, 0.0, 1.0);
        // the drop: a swell of bigger dots runs out from the shape's heart
        de *= 1.0 + open * uOpen.z * sin(d * 0.75 - uOpen.y);
        de *= 1.0 + 0.22 * uOpen.w;
        de *= smoothstep(0.0, uReach, bare);
        de = clamp(de, 0.0, 1.0);
        if (de < 0.004) continue;
        // round dots growing until they merge
        float r = 0.7071 * pow(de, 0.56);
        float cov = clamp((r - spots[k]) / soft[k] + 0.5, 0.0, 1.0);
        if (de > 0.985) cov = 1.0;
        ink[k] = max(ink[k], inside * cov);
    }
    frag = vec4(ink, 0.0);
}
)";

// ---------------------------------------------------------------- instanced marks: cells, rules, rings
inline const char* MARK_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 a0;  // center xy, half extents xy
layout(location = 2) in vec4 a1;  // rotation, kind, p, q
layout(location = 3) in vec4 a2;
layout(location = 4) in vec4 a3;
uniform mat4 uVP;
out vec2 vLocal;
out vec2 vWorld;
flat out vec4 v1;
flat out vec4 v2;
flat out vec4 v3;
flat out vec2 vHalf;
void main() {
    vec2 l = aPos * a0.zw;
    float c = cos(a1.x), s = sin(a1.x);
    vec2 w = a0.xy + vec2(c * l.x - s * l.y, s * l.x + c * l.y);
    vLocal = l;
    vWorld = w;
    vHalf = a0.zw;
    v1 = a1; v2 = a2; v3 = a3;
    gl_Position = uVP * vec4(w, 0.0, 1.0);
}
)";

// Kinds:
//   0 a piece's cell. v1.z: 8-bit mask of the same piece's neighbors (L R D U, LD RD LU RU; y up), v1.w: alpha.
//     v2: density of ink A, of ink B, lines (0 none, 1 on A, 2 on B; 3: printed in C instead of A; 4: so, and hatched), keyline (0 none, 1 A, 2 B).
//     v3: torn edges 0..1, ink starvation 0..1, ghost (0 / 1), seed. The cell's shape is its square inset at the piece's outline, so a piece is one clean shape and two pieces
//     always keep a hairline of paper between them.
//   1 a rule (a filled rectangle). v2: coverage of A, B, C, structure; v3.xy: its half extents.
//   2 a ring. v2: coverage of A, B, C, structure; v3.xy: radius, width.
inline const char* MARK_FS = R"(#version 330 core
in vec2 vLocal;
in vec2 vWorld;
flat in vec4 v1;
flat in vec4 v2;
flat in vec4 v3;
flat in vec2 vHalf;
out vec4 frag;
uniform float uPx;
const float IN = 0.055;   // inset at a piece's outline
const float KEY = 0.075;  // keyline width
// The pieces' screens, drawn for small cells: 4 or 9 round dots a cell, or broad lines; both tile from cell to cell.
float screen(vec2 p, float d, int drum, bool lines) {
    if (d <= 0.004) return 0.0;
    if (d >= 0.996) return 1.0;
    if (lines) {
        float u = drum == 0 ? (p.x + p.y) * 2.0 : p.x - p.y;
        return clamp((0.5 * d - abs(fract(u) - 0.5)) / (uPx * (drum == 0 ? 2.83 : 1.41)) + 0.5, 0.0, 1.0);
    }
    vec2 c = fract(p * 2.0) - 0.5;
    float r = sqrt(d / 3.14159);
    if (drum == 1) { c = fract(p * 3.0) - 0.5; return clamp((r - length(c)) / (uPx * 3.0) + 0.5, 0.0, 1.0); }
    return clamp((r - length(c)) / (uPx * 2.0) + 0.5, 0.0, 1.0);
}
bool has(int m, int b) { return ((m >> b) & 1) != 0; }
// Signed distance to the cell's part of its piece (negative inside), joined sides running on past the cell.
float cellDist(vec2 p, int m) {
    bool L = has(m, 0), R = has(m, 1), D = has(m, 2), U = has(m, 3);
    vec2 lo = vec2(L ? -0.8 : -0.5 + IN, D ? -0.8 : -0.5 + IN);
    vec2 hi = vec2(R ? 0.8 : 0.5 - IN, U ? 0.8 : 0.5 - IN);
    vec2 c = (lo + hi) * 0.5, h = (hi - lo) * 0.5;
    float r = 0.035;
    vec2 q = abs(p - c) - h + r;
    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
    // concave corners: the diagonal is not the piece, keep its corner of paper
    const float E = 0.5 - IN;
    if (L && D && !has(m, 4)) d = max(d, min(-E - p.x, -E - p.y));
    if (R && D && !has(m, 5)) d = max(d, min(p.x - E, -E - p.y));
    if (L && U && !has(m, 6)) d = max(d, min(-E - p.x, p.y - E));
    if (R && U && !has(m, 7)) d = max(d, min(p.x - E, p.y - E));
    return d;
}
// Joined sides end at the cell's edge (the neighbor draws its own part): > 0 outside.
float joinClip(vec2 p, int m) {
    float e = -9.0;
    if (has(m, 0)) e = max(e, -p.x - 0.505);
    if (has(m, 1)) e = max(e, p.x - 0.505);
    if (has(m, 2)) e = max(e, -p.y - 0.505);
    if (has(m, 3)) e = max(e, p.y - 0.505);
    return e;
}
void main() {
    int kind = int(v1.y + 0.5);
    float px = uPx;
    if (kind == 1) {
        vec2 e = abs(vLocal) - v3.xy;
        float d = max(e.x, e.y);
        float cov = clamp(0.5 - d / px, 0.0, 1.0);
        frag = v2 * cov;
        return;
    }
    if (kind == 2) {
        float r = length(vLocal);
        float ring = clamp(0.5 - (abs(r - v3.x) - v3.y * 0.5) / px, 0.0, 1.0);
        frag = v2 * ring;
        return;
    }
    // ---- a piece's cell
    int m = int(v1.z + 0.5);
    float alpha = v1.w;
    float tear = v3.x, starve = v3.y, seed = v3.w;
    bool ghost = v3.z > 0.5;
    // the cell's size (previews are smaller): the quad is the cell plus a margin of 0.15 on each side (half 0.65)
    float sc = vHalf.x / 0.65;
    float pxc = px / sc;
    vec4 o = vec4(0.0);
    float lineMode = v2.z, keyMode = v2.w;
    for (int k = 0; k < 2; k++) {
        float dens = k == 0 ? v2.x : v2.y;
        bool key = keyMode > 0.5 && int(keyMode + 0.5) == k + 1;
        if (ghost) { key = (k == 0) == (v2.x >= 0.5); dens = key ? 0.14 : 0.0; }
        if (dens <= 0.0 && !key) continue;
        vec2 p = vLocal / sc; // cell units
        float d = cellDist(p, m);
        // torn edges: a strip ripped off raggedly at its top and bottom
        if (tear > 0.0) {
            float x = (p.x + seed) * 7.0;
            float r1 = vnoise(vec2(x, 1.0)) * 0.65 + vnoise(vec2(x * 2.9, 5.0)) * 0.35;
            float r2 = vnoise(vec2(x, 9.0)) * 0.65 + vnoise(vec2(x * 3.1, 13.0)) * 0.35;
            float cut = max(p.y - (0.5 - tear * (0.04 + 0.26 * r1)), -p.y - (0.5 - tear * (0.04 + 0.26 * r2)));
            d = max(d, cut);
        }
        // AA on the outline only: the joined edges are cut hard, so two cells of a piece meet without a seam
        float inside = clamp(0.5 - d / pxc, 0.0, 1.0) * step(joinClip(p, m), 0.0);
        if (inside <= 0.0) continue;
        bool lines = (k == 0 && ((lineMode > 0.5 && lineMode < 1.5) || lineMode > 3.5)) || (k == 1 && lineMode > 1.5 && lineMode < 2.5);
        // a strip being torn off fades by its dots shrinking
        float shrink = tear > 0.0 ? alpha : 1.0;
        float cov = screen(p, dens * shrink, k, lines);
        if (key) {
            float kw = ghost ? 0.05 : KEY;
            cov = max(cov, clamp(0.5 - (-d - kw) / pxc, 0.0, 1.0) * shrink);
        }
        o[k] = inside * cov;
    }
    if (lineMode > 2.5) o.brg = o.rgb; // a recipe in the third ink
    if (!ghost) { // the patterned ink prints alone where it prints, the solid one round it
        if (v2.x > 0.99 && v2.y < 0.99) o.r *= 1.0 - o.g;
        else if (v2.y > 0.99 && v2.x < 0.99 && keyMode < 0.5) o.g *= 1.0 - o.r;
    }
    if (tear > 0.0) alpha = 1.0;
    // the structure: the piece's whole shape, solid
    {
        vec2 p = vLocal / sc;
        o.a = ghost ? 0.0 : clamp(0.5 - cellDist(p, m) / pxc, 0.0, 1.0) * step(joinClip(p, m), 0.0);
    }
    // ink starvation (game over): the drum runs dry in vertical streaks
    if (starve > 0.0) {
        float streak = vnoise(vec2(vWorld.x * 3.1, 0.5)) * 0.7 + vnoise(vec2(vWorld.x * 11.0, vWorld.y * 0.15)) * 0.3;
        float keep = smoothstep(starve - 0.08, starve + 0.08, streak * 0.9 + 0.05);
        o *= keep;
    }
    frag = o * alpha;
}
)";

// ---------------------------------------------------------------- panels
// A plain rectangle in pixels (refall-scene's menu panels): erases the ink under it (alpha) or adds ink.
inline const char* PANEL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform vec2 uRes;
void main() { gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0); }
)";
inline const char* PANEL_FS = R"(#version 330 core
out vec4 frag;
uniform vec4 uColor;
void main() { frag = uColor; }
)";

// ---------------------------------------------------------------- the print
inline const char* COMPOSITE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uInk;              // the pieces, the well's marks (drums A, B, C, the structure)
uniform sampler2D uForms;            // the picture's forms (drums A, B, C)
uniform vec3 uPaper, uInkA, uInkB, uInkC; // linear
uniform float uDark;                 // black paper: the inks laid like light
uniform vec4 uView;                  // board space of the frame (center, half extents)
uniform float uBridge;
uniform vec3 uBridgeColor, uBridgeInk;
uniform float uDim, uFade;
uniform vec2 uPress;                 // the setup / teardown: the print's front (from the top, 0..1.2), the forms' ink
                                     // running dry (0..1)
void main() {
    vec2 uv = vUv;
    vec2 bp = uView.xy + (uv * 2.0 - 1.0) * uView.zw; // board units
    vec4 ink = texture(uInk, uv);
    // the grain, fixed in the paper: on the pieces only a breath of it (a soft mottle, a fine tooth, the odd speck)
    vec2 g = bp * 34.0;
    float mott = vnoise(bp * 1.3) * 0.5 + vnoise(bp * 3.7 + 7.0) * 0.5;
    float tooth = vnoise(g) * 0.6 + vnoise(g * 2.3 + 3.1) * 0.4;
    ink.r *= 1.0 - 0.45 * (0.10 * mott + 0.16 * smoothstep(0.45, 0.95, tooth) + 0.35 * step(0.93, vnoise(g * 0.71 + 11.0)));
    ink.g *= 1.0 - 0.45 * (0.10 * (1.0 - mott) + 0.16 * smoothstep(0.45, 0.95, vnoise(g + 17.0)) + 0.35 * step(0.93, vnoise(g * 0.67 + 29.0)));
    ink.b *= 1.0 - (0.08 * mott + 0.14 * smoothstep(0.45, 0.95, vnoise(g + 41.0)));
    // on the forms, a drum's: uneven like a roller's, the paper's tooth pricking through
    vec3 forms = texture(uForms, uv).rgb;
    float tone = 1.0 - 0.03 * mott - 0.04 * vnoise(vec2(bp.x * 0.9, bp.y * 7.0) + 5.0);
    float ga = tone - 0.5 * smoothstep(0.62, 0.92, vnoise(bp * 26.0) * 0.55 + vnoise(bp * 47.0 + 9.0) * 0.45);
    float gb = tone - 0.5 * smoothstep(0.62, 0.92, vnoise(bp * 26.0 + 31.0) * 0.55 + vnoise(bp * 47.0 + 57.0) * 0.45);
    forms *= vec3(ga, gb, 0.5 * (ga + gb));
    // the press: the drum lays the forms from the top down (a ragged front), and runs dry in streaks
    float rag = vnoise(vec2(bp.x * 1.7, 3.0)) * 0.6 + vnoise(vec2(bp.x * 9.0, 5.0)) * 0.4;
    float streak = vnoise(vec2(bp.x * 2.3, bp.y * 0.12) + 21.0) * 0.7 + vnoise(vec2(bp.x * 11.0, 1.0)) * 0.3;
    forms *= 1.0 - smoothstep(uPress.x - 0.12, uPress.x, 1.0 - uv.y + 0.05 * rag);
    forms *= 1.0 - smoothstep(streak * 0.6, streak * 0.6 + 0.4, uPress.y);
    vec3 d = 1.0 - (1.0 - ink.rgb) * (1.0 - forms);
    // the paper: a stock of its own tone, with a tooth, a slow cloudy formation and fibers (short hairs, a few
    // darker, a few lighter), all fixed in the sheet
    float form = vnoise(bp * 0.35 + 3.0) * 0.6 + vnoise(bp * 1.1 + 9.0) * 0.4;
    float toothP = vnoise(bp * 46.0) * 0.5 + vnoise(bp * 97.0 + 5.0) * 0.5;
    float fibers = 0.0;
    for (int i = 0; i < 3; i++) {
        float an = 0.7 + float(i) * 2.1;
        vec2 r = mat2(cos(an), sin(an), -sin(an), cos(an)) * bp;
        float n = vnoise(vec2(r.x * 1.6, r.y * 26.0) + float(i) * 13.0);
        float sel = vnoise(r * 0.9 + float(i) * 7.0);
        fibers += smoothstep(0.86, 0.95, n) * smoothstep(0.55, 0.8, sel) * (i == 1 ? -0.6 : 1.0);
    }
    float tex = 0.03 * (form - 0.5) + 0.018 * (toothP - 0.5) - 0.015 * fibers;
    vec3 col = uPaper * (1.0 + tex * mix(1.0, 4.0, uDark));
    // white paper: the inks multiply (overprints darken); black paper: the inks lie like light
    vec3 w = col * (1.0 - d.r * (1.0 - uInkA)) * (1.0 - d.g * (1.0 - uInkB)) * (1.0 - d.b * (1.0 - uInkC));
    vec3 k = 1.0 - (1.0 - col) * (1.0 - d.r * uInkA) * (1.0 - d.g * uInkB) * (1.0 - d.b * uInkC);
    col = mix(w, k, uDark);
    // the bridge: the world gone, the stack plain
    vec3 plain = mix(uBridgeColor, uBridgeInk, ink.a);
    col = mix(col, plain, uBridge);
    col *= 1.0 - uDim * 0.5;
    col *= uFade;
    frag = vec4(pow(max(col, 0.0), vec3(1.0 / 2.2)), 1.0);
}
)";

} // namespace risograph_shaders
