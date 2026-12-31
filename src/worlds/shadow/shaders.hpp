#pragma once
// SHADOW's shaders: the wall (the lit circle, the cast shadows: the playfield), the model (ray marched: the little
// well, its gel blocks, the table, the projector, the spent blocks), the beam's haze and dust, the final pass, text.
namespace shadow_shaders {

// Shared by the wall and the model: the board's cells (a 10 x 22 texture: type + 1 (+ 8 x how far it has changed for the
// drop's color, of 31: from there on a type's fraction, 0 .. 0.9), the merge mask of the piece's
// neighbours, the lock flash), each game row's height on screen (rows falling after a clear) and, per display slot,
// the game row drawn there. Board space: the well's cells are x in [-5, 5], y in [-10, 10]; the model is built at
// the same scale (one unit per cell), so the shadow is the model, cell for cell.
inline const char* COMMON_GLSL = R"(
uniform sampler2D uCells;
uniform float uRowY[22];
uniform float uSlot[24];
uniform vec4 uPiece[4];   // the falling piece: x, y (board), merge mask, on
uniform float uPieceType;

float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float hash13(vec3 p3) { p3 = fract(p3 * 0.1031); p3 += dot(p3, p3.zyx + 31.32); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}
float vnoise3(vec3 p) {
    vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    float a = mix(mix(hash13(i), hash13(i + vec3(1, 0, 0)), f.x), mix(hash13(i + vec3(0, 1, 0)), hash13(i + vec3(1, 1, 0)), f.x), f.y);
    float b = mix(mix(hash13(i + vec3(0, 0, 1)), hash13(i + vec3(1, 0, 1)), f.x), mix(hash13(i + vec3(0, 1, 1)), hash13(i + vec3(1, 1, 1)), f.x), f.y);
    return mix(a, b, f.z);
}

// A cell's shape from its merge mask: two bars, one reaching toward its piece's neighbours left and right, one up
// and down (to their centers), so that a piece is one seamless block and its inner corners stay square.
const float HALF = 0.465, REACH = 1.0;
float sdBox2(vec2 p, vec2 b) { vec2 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0); }
float sdRBox2(vec2 p, vec2 b, float r) { return sdBox2(p, b - r) - r; }
float cellShape(vec2 p, vec2 c, float mask, float r) {
    int m = int(mask + 0.5);
    float px = (m & 1) != 0 ? REACH : HALF, nx = (m & 2) != 0 ? REACH : HALF;
    float py = (m & 4) != 0 ? REACH : HALF, ny = (m & 8) != 0 ? REACH : HALF;
    float a = sdRBox2(p - c - vec2(px - nx, 0.0) * 0.5, vec2((px + nx) * 0.5, HALF), r);
    float b = sdRBox2(p - c - vec2(0.0, py - ny) * 0.5, vec2(HALF, (py + ny) * 0.5), r);
    float d = min(a, b);
    // a 2 x 2 square of the same piece (the O): its middle filled too
    if (m >= 16) {
        for (int k = 0; k < 4; k++) {
            if ((m & (16 << k)) == 0) continue;
            vec2 s = vec2((k & 1) == 0 ? 1.0 : -1.0, (k & 2) == 0 ? 1.0 : -1.0);
            d = min(d, sdRBox2(p - c - s * 0.5, vec2(0.5), r));
        }
    }
    return d;
}
vec4 cellAt(int x, int row) { return texelFetch(uCells, ivec2(x, row), 0); }

// The nearest board block (the stack and the falling piece) to p, in the board plane: distance, type, flash.
// Only the cell under p and its neighbours toward p are looked at (others are farther than ~0.4).
float boardShown = 1.0; // (how much of it is drawn: fainter over the well's top)
float boardSDF2(vec2 p, float r, out float type, out float flash) {
    type = -1.0; flash = 0.0; boardShown = 1.0;
    float d = 1e3;
    float ob = sdBox2(p - vec2(0.0, 1.0), vec2(5.1, 11.6));
    if (ob < 0.6) {
        int cx = clamp(int(floor(p.x + 5.0)), 0, 9);
        float fx = p.x + 4.5 - float(cx);
        int nx = cx + (fx > 0.0 ? 1 : -1);
        int s = clamp(int(floor(12.0 - p.y)), 0, 23);
        int r0 = int(uSlot[s]);
        if (r0 >= 0) {
            int r1 = p.y > uRowY[r0] ? r0 - 1 : r0 + 1;
            for (int k = 0; k < 4; k++) {
                int x = (k & 1) == 0 ? cx : nx;
                int row = (k & 2) == 0 ? r0 : r1;
                if (x < 0 || x > 9 || row < 0 || row > 21) continue;
                vec4 c = cellAt(x, row);
                float raw = floor(c.r * 255.0 + 0.5), turn = floor(raw / 8.0);
                float t = raw - 8.0 * turn - 1.0;
                if (t < 0.0) continue;
                t += turn * (0.9 / 31.0);
                float e = cellShape(p, vec2(float(x) - 4.5, uRowY[row]), c.g * 255.0, r);
                if (e < d) { d = e; type = t; flash = c.b; boardShown = c.a; }
            }
            d = min(d, max(ob, 0.0) + 0.42);
        } else d = max(ob, 0.0) + 0.42;
    } else d = ob;
    for (int i = 0; i < 4; i++) {
        if (uPiece[i].w < 0.5) continue;
        float e = cellShape(p, uPiece[i].xy, uPiece[i].z, r);
        if (e < d) { d = e; type = uPieceType; flash = 0.0; boardShown = 1.0; }
    }
    return d;
}
)";

// ---------------------------------------------------------------------------------------------------------------
// The wall. Its matter and the glass's waves are worked out once for a size of the screen, then only read. Its colors are
// given as light: what a hex color takes to come out of the final pass as itself (inkOfLight in shadow.cpp).

// One texture for the whole screen: the relief of the plaster, of the paper and of the screen under the lamp's raking
// light (r, g, b: 0.5 where flat).
inline const char* MATTER_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec2 uViewC, uViewH, uFrom;
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}
vec2 turn(vec2 p, float a) { float c = cos(a), s = sin(a); return vec2(c * p.x - s * p.y, s * p.x + c * p.y); }
vec3 relief(vec2 p) {
    // plaster: broad trowel strokes, their ridges, a grain
    vec2 w = p + 1.6 * vec2(vnoise(p * 0.31), vnoise(p * 0.27 + 9.0));
    float a = vnoise(turn(w, 0.5) * vec2(0.35, 0.8)) * 0.16 + vnoise(turn(w, -0.7) * vec2(0.45, 1.1) + 5.0) * 0.12 + vnoise(w * 0.3 + 2.0) * 0.4
            + vnoise(p * 2.6) * 0.035 + vnoise(p * 7.0) * 0.016 + vnoise(p * 17.0) * 0.007;
    // paper: large soft waves of the sheet, fibres
    float b = vnoise(p * 0.33 + 3.0) * 0.55 + vnoise(turn(p, 0.3) * vec2(3.0, 22.0)) * 0.007 + vnoise(turn(p, -1.1) * vec2(3.0, 24.0)) * 0.006;
    // the screen: cloth hung in long soft folds, its weave
    float c = vnoise(vec2(p.x * 0.75 + 0.5 * vnoise(p * 0.2), p.y * 0.055)) * 0.42 + vnoise(p * vec2(2.0, 17.0)) * 0.006 + vnoise(p * vec2(17.0, 2.0)) * 0.006;
    return vec3(a, b, c);
}
void main() {
    vec2 p = uViewC + (vUv * 2.0 - 1.0) * uViewH;
    vec2 d = normalize(p - uFrom) * 0.045;
    vec3 g = (relief(p - d) - relief(p + d)) / 0.09;
    frag = vec4(clamp(0.5 + g * vec3(1.0, 1.3, 1.1), 0.0, 1.0), 1.0);
}
)";

// The light behind a sheet of wavy glass, a tile of 8 x 8 cells that repeats: the rays of a fine grid, bent by the waves,
// gathered where they land (a third of its value: the light with no glass).
inline const char* CAUSTIC_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
const float TAU8 = 0.785398; // (2 pi / 8: every wave closes over the tile)
vec2 bend(vec2 p) {
    vec2 d = vec2(0.0);
    d += vec2(3.0, 2.0) * 0.032 * cos(TAU8 * dot(p, vec2(3.0, 2.0)) + 0.3);
    d += vec2(-2.0, 4.0) * 0.026 * cos(TAU8 * dot(p, vec2(-2.0, 4.0)) + 2.1);
    d += vec2(5.0, -1.0) * 0.018 * cos(TAU8 * dot(p, vec2(5.0, -1.0)) + 4.0);
    d += vec2(1.0, -6.0) * 0.014 * cos(TAU8 * dot(p, vec2(1.0, -6.0)) + 1.2);
    d += vec2(6.0, 5.0) * 0.008 * cos(TAU8 * dot(p, vec2(6.0, 5.0)) + 5.1);
    d += vec2(-7.0, 5.0) * 0.006 * cos(TAU8 * dot(p, vec2(-7.0, 5.0)) + 0.9);
    return d;
}
void main() {
    const float H = 0.05, SIG = 0.046;
    vec2 p = vUv * 8.0, g = floor(p / H) * H;
    float sum = 0.0;
    for (int j = -13; j <= 13; j++)
        for (int i = -13; i <= 13; i++) {
            vec2 s = g + vec2(float(i), float(j)) * H;
            vec2 e = s + bend(s) - p;
            sum += exp(-dot(e, e) / (2.0 * SIG * SIG));
        }
    frag = vec4(vec3(sum * H * H / (6.2832 * SIG * SIG) / 3.0), 1.0);
}
)";

// The wall (the board, its shadows, the previews) and, in a drop, the giant shadows round it.
inline const char* WALL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec2 uViewC, uViewH;
uniform vec3 uLamp;                // the lamp's light against its usual one
uniform vec3 uWhite, uNear, uFar;  // the lit wall; the dark round the circle, near it and far
uniform vec3 uKind;                // the wall's matter
uniform vec4 uCircle1;             // center, radii
uniform float uBare, uBlur;
uniform vec3 uGel[7], uDropGel[7]; // the light through each piece's glass; in the song's drop
uniform float uLoose;              // how far the falling piece, HOLD and NEXT have changed for it
uniform vec4 uGhost[4];            // x, y, mask, on
uniform float uGhostA;
uniform vec4 uPrev[16];            // the previews' cells: x, y, size, type
uniform int uPrevN;
uniform vec4 uClr[40];             // cleared cells shrinking: x, y, scale, type
uniform int uClrN;
uniform float uStorm;              // the drop (storm.hpp): its look, 0 .. 1
uniform vec3 uWide;                // the lamp's light, opened wide
uniform sampler2D uCast, uMatter;
uniform sampler2D uFolds;          // the light behind wavy glass (CAUSTIC_FS)
uniform float uFoldLod;            // its level on this screen, for a cell of the board
uniform sampler2D uSpill;          // the pieces' light, spread on the wall round them (its color x its share, its share; square roots)
uniform vec4 uWarp, uWarpS;        // the setup's misaligned projector: keystone (xy), turn; shift (xy), stretch (zw)

// The light a glass block lets through, d from its edge (negative inside): deep at the edge, a thin bright line inside it
// where the glass gathers the light, a clear heart, and the waves of the glass in bright folds. s: its cells' size
vec3 glassLight(vec3 g, float d, float fold, float s) {
    float e = -d / s;
    float peak = max(g.r, max(g.g, g.b));
    float body = mix(0.72, 1.05, smoothstep(0.03, 0.23, e)) * (1.0 + 0.05 * (fold - 1.0) * smoothstep(0.02, 0.22, e));
    float line = smoothstep(0.05, 0.085, e) * smoothstep(0.17, 0.10, e) * 0.12;
    float hot = max(body + line - 0.95, 0.0);
    vec3 c = g * (body + line) + (vec3(peak) * 0.55 + g * 0.45 - g) * min(hot, 1.0) * 0.3;
    return mix(c, g * g * 0.30 / max(peak, 1e-3), smoothstep(0.075, 0.035, e));
}
// the light of the wavy glass at a point of the wall (1: as if there were no glass), each type its own part of it
// (s: how much the pattern is shrunk on the screen; its level given: read in branches, there are no derivatives)
float folds(vec2 p, float type, float s) { return textureLod(uFolds, p * 0.165 + vec2(0.37, 0.61) * type, max(0.0, uFoldLod - log2(s))).r * 3.0; }

// A type's glass (its fraction: how far it has changed), e from the block's edge: the drop's color runs in from the edges.
vec3 gelAt(float type, float e) {
    int i = int(type);
    float k = min(fract(type) / 0.9, 1.0);
    if (k <= 0.0) return uGel[i];
    if (k >= 0.99) return uDropGel[i];
    float front = -0.12 + 0.74 * k;
    return mix(uDropGel[i], uGel[i], smoothstep(front - 0.05, front + 0.05, e)) * (1.0 + 0.5 * exp(-pow((e - front) * 18.0, 2.0)));
}

void main() {
    vec2 p = uViewC + (vUv * 2.0 - 1.0) * uViewH;
    // what the projector throws at p: in the setup, askew until it is aligned (pw: the wall's own point)
    vec2 pw = p;
    if (uWarpS.z != 1.0 || uWarpS.w != 1.0 || uWarp.z != 0.0) {
        vec2 r = p - uCircle1.xy - uWarpS.xy;
        float c = cos(uWarp.z), s = sin(uWarp.z);
        r = vec2(c * r.x + s * r.y, -s * r.x + c * r.y) / uWarpS.zw;
        r /= max(0.3, 1.0 + dot(uWarp.xy, r));
        p = uCircle1.xy + r;
    }
    vec4 mt = texture(uMatter, vUv);
    float rake = dot(mt.rgb, uKind) * 2.0 - 1.0;
    float lum = dot(uLamp, vec3(0.3, 0.5, 0.2));

    // ---- The dark round the circle: a hue of its own, the lit wall's light coming back on it.
    vec2 q = (p - uCircle1.xy) / uCircle1.zw;
    float r = length(q);
    float back = exp(-3.4 * max(r - 1.0, 0.0));
    vec3 dark = mix(uFar, uNear, back) * (1.0 + 0.6 * rake) * (0.25 + 0.75 * lum);

    // ---- The circle: white, a little brighter toward the lamp, its edge split in fine colors.
    float sp = 0.004 + 0.05 * uBlur, k = 0.004 * (1.0 + 1.5 * uBlur);
    vec3 er = vec3(1.0 + k, 1.0, 1.0 - k);
    vec3 c1 = smoothstep(er + sp, er - 0.014 - sp, vec3(r));
    float pour = (1.0 - 0.10 * r * r) * (1.0 + 0.05 * dot(q, vec2(-0.8, -0.6)));
    vec3 white = uWhite * pour * (1.0 + 0.16 * rake);

    // ---- What stands in the light. pen: the penumbra's half width.
    float pen = 0.032 + 0.022 * clamp((p.y + 10.0) / 20.0, 0.0, 1.0) + uBlur;
    float type, flash;
    float d = boardSDF2(p, 0.07, type, flash);
    vec3 board = white;
    float inWell = step(abs(p.x), 5.36) * smoothstep(10.36, 10.28, p.y) * step(-10.4, p.y) * (1.0 - uBare);
    // the pieces' own light on the wall round them
    vec4 spl = texture(uSpill, vec2(p.x + 8.0, p.y + 13.0) / vec2(16.0, 26.0));
    spl *= spl;
    vec3 tint = spl.rgb / max(spl.a, 1e-3);
    float veil = textureLod(uFolds, p * 0.13 + 0.3, 3.3).r * 3.0; // (the folds, out of focus)
    board *= mix(vec3(1.0), (tint + 1e-4) / max(tint.r + 1e-4, max(tint.g, tint.b) + 1e-4), min(spl.a * 0.35 * (0.95 + 0.05 * veil), 0.75) * step(abs(p.x), 5.05));
    // the ghost: its landing place, a clear outline in its color, faintly filled
    if (uGhostA > 0.001 && uGhost[0].w + uGhost[1].w + uGhost[2].w + uGhost[3].w > 0.5) {
        float gd = 1e3;
        for (int i = 0; i < 4; i++) {
            if (uGhost[i].w < 0.5) continue;
            gd = min(gd, cellShape(p, uGhost[i].xy, uGhost[i].z, 0.07));
        }
        float line = smoothstep(0.08, 0.045, abs(gd + 0.06));
        vec3 g = mix(uGel[int(uPieceType)], uDropGel[int(uPieceType)], uLoose);
        vec3 h = g / max(g.r, max(g.g, g.b));
        board *= mix(vec3(1.0), h, 0.16 * smoothstep(0.03, -0.03, gd));
        board = mix(board, g * mix(0.7, 0.55, step(0.5, h.g * h.r)), line);
    }
    // the frame's posts and base, the table's edge: solid shadow
    float solid = smoothstep(-10.8 + pen * 2.0, -10.8 - pen * 2.0, p.y);
    if (uBare < 0.5) {
        float fr = min(sdBox2(vec2(abs(p.x) - 5.36, p.y), vec2(0.31, 10.3)), sdBox2(p - vec2(0.0, -10.42), vec2(5.67, 0.38)));
        solid = max(solid, smoothstep(pen, -pen, fr));
    }
    // the blocks: a soft dark at their foot, then their light
    if (type >= 0.0 && d < 0.3) {
        vec3 g = gelAt(type, -d);
        type = floor(type);
        board *= mix(vec3(1.0), g / max(g.r, max(g.g, g.b)), 0.3 * boardShown * smoothstep(0.3, 0.0, d));
        board = mix(board, glassLight(g, d, folds(p, type, 1.0), 1.0) * mix(1.0, pour, 0.4) * (1.0 + 0.35 * flash), boardShown * smoothstep(pen, -pen, d));
    }
    // the cleared blocks, shrinking away
    for (int i = 0; i < uClrN; i++) {
        float s = uClr[i].z;
        float e = sdRBox2(p - uClr[i].xy, vec2(HALF * s), 0.07 * s);
        if (e < pen) board = mix(board, glassLight(gelAt(uClr[i].w, -e), e, 1.0, max(s, 0.05)), smoothstep(pen, -pen, e) * smoothstep(0.0, 0.25, s));
    }
    // HOLD and NEXT: the same glass, smaller (the cells joined into one shape)
    for (int i = 0; i < uPrevN; i++) {
        float s = uPrev[i].z;
        vec2 c = uPrev[i].xy;
        if (sdBox2(p - c, vec2(0.5 * s)) > 0.35 * s) continue;
        float pt = mod(uPrev[i].w, 8.0);
        float e = 1e3;
        for (int j = 0; j < uPrevN; j++) {
            if (abs(uPrev[j].z - s) > 1e-3 || mod(uPrev[j].w, 8.0) != pt || length(uPrev[j].xy - c) > 4.0 * s) continue;
            e = min(e, cellShape(uPrev[j].xy + (p - uPrev[j].xy) / s, uPrev[j].xy, floor(uPrev[j].w / 8.0), 0.07) * s);
        }
        vec3 g = gelAt(pt + 0.9 * uLoose, -e / s);
        board *= mix(vec3(1.0), g / max(g.r, max(g.g, g.b)), 0.3 * smoothstep(0.3 * s, 0.0, e));
        if (e < pen) board = mix(board, glassLight(g, e, folds(p / s, pt, s), s), smoothstep(pen, -pen, e));
        break;
    }

    // ---- The drop: the lamp opened wide, its second color over the whole wall, the glass's giant shadows on it.
    vec3 ground = dark;
    if (uStorm > 0.0005) {
        vec4 T = texture(uCast, vUv);
        float mx = max(T.r, max(T.g, T.b)), mn = min(T.r, min(T.g, T.b));
        float net = folds(pw * 0.4, 2.0, 2.5);
        vec2 e = (pw - uCircle1.xy) / vec2(24.0, 19.0);
        vec3 wide = uWide * (1.0 - 0.72 * smoothstep(0.35, 1.1, length(e))) * (1.0 + 0.4 * rake);
        // (each glass its own pure color, deeper where two of its faces cross, threads of light in it, its edges bright)
        vec3 pure = mix(T.rgb / max(mx, 1e-3), (T.rgb - mn) / max(mx - mn, 1e-3), 0.6);
        float in1 = smoothstep(0.0, 0.6, mx - mn);
        pure *= sqrt(pure);
        vec3 glass = pure * (0.2 + 1.0 * mx * mx) * (1.0 + 0.15 * (net - 1.0));
        glass += mix(pure, vec3(1.0), 0.18) * (1.0 - T.a) * 0.9;
        ground = mix(dark, mix(wide, glass, in1), uStorm);
        // (under the HUD, in the lit circle: hardly there)
        board *= mix(vec3(1.0), mix(vec3(1.0), pure, 0.16 * in1), uStorm * (1.0 - inWell));
    }
    vec3 shade = mix(uFar, uNear, 0.35) * (0.8 + 0.4 * rake) * (0.25 + 0.75 * lum) * 0.55;
    // (the lamp still cold: the circle is as dark as the wall round it)
    board = board * uLamp + dark * smoothstep(0.12, 0.0, lum);
    vec3 col = mix(ground, mix(board, shade, solid), c1);
    // under the table's edge: the dark, in a drop the wall lit by the lamp opened wide
    frag = vec4(mix(col, mix(shade, ground, uStorm), smoothstep(-10.8 + pen * 2.0, -10.8 - pen * 2.0, p.y)), 1.0);
}
)";

// ---------------------------------------------------------------------------------------------------------------
// The model, ray marched in its own corner: board space (one unit per cell), the table top at y = -10.8.
inline const char* MODEL_FS = R"(#version 330 core
// (0, never set: loops starting from it can't be unrolled by the compiler, their body (the scene's distance, the
// shading) compiled once: unrolled, the program took 4.3 s to build on an Intel iGPU, longer on the web)
uniform int uZero;
in vec2 vUv;
out vec4 frag;
uniform vec3 uEye, uFwd, uRight, uUp;
uniform vec2 uTan;                 // tan(half fov) x aspect, tan(half fov)
uniform vec3 uLensPos, uLensDir;   // the projector
uniform vec3 uLensS, uLensU;       // its frame's side and up
uniform vec3 uLight1, uLight2, uL2Pos;
uniform float uDrop, uBare, uTime;
uniform vec3 uGelC[7];             // the glass blocks' colors (linear)
uniform vec3 uGelD[7];             // in the song's drop
vec3 gelOf(float type) {
    int i = int(clamp(type, 0.0, 6.9));
    return mix(uGelC[i], uGelD[i], min(fract(max(type, 0.0)) / 0.9, 1.0)); // (how far it has changed: the fraction)
}
uniform vec3 uWood, uTable, uBody, uRoom;
uniform float uTableKind;          // 0 wood, 1 drafting board, 2 velvet
uniform vec4 uFly[24];             // blocks in flight: position, type
uniform vec4 uFlyR[24];            // their rotation: axis (xyz), angle
uniform float uFlyS[24];            // their size
uniform int uFlyN;
uniform vec4 uPile[7];             // the spent blocks' stacks: x, z, count, type
uniform vec4 uBasket;              // the box of the oldest ones: x, z, count
uniform int uPileD[9];             // which of these came in the drop's colors: a bit each (the seven stacks; the box, 24 and 24)
uniform vec3 uFill;                // the setup's dim room light, before the lamp (cool, from above)

const float TABLE_Y = -10.8, PILE_S = 0.44, TABLE_R = 9.4;
const vec2 TABLE_C = vec2(-0.6, 2.2);
const vec2 TRAY_C = vec2(3.95, 5.2), TRAY_H = vec2(3.25, 1.6);
const float BOX_W = 1.0, BOX_H = 1.5;
int gMat; float gType; float gFlash;

float sdBox(vec3 p, vec3 b) { vec3 d = abs(p) - b; return length(max(d, 0.0)) + min(max(d.x, max(d.y, d.z)), 0.0); }
float sdRBox(vec3 p, vec3 b, float r) { return sdBox(p, b - r) - r; }
float sdCyl(vec3 p, float h, float r) { vec2 d = abs(vec2(length(p.xz), p.y)) - vec2(r, h); return min(max(d.x, d.y), 0.0) + length(max(d, 0.0)); }
vec3 rotAxis(vec3 p, vec3 a, float ang) { float c = cos(ang), s = sin(ang); return p * c + cross(a, p) * s + a * dot(a, p) * (1.0 - c); }

// The projector's frame: forward along uLensDir.
vec3 projLocal(vec3 p) {
    vec3 q = p - uLensPos;
    return vec3(dot(q, uLensS), dot(q, uLensU), dot(q, uLensDir));
}

float mapProjector(vec3 p, out int mat) {
    mat = 3;
    // (far from it: the distance to a ball round it and to its post is enough)
    float far = min(length(p - uLensPos + uLensDir * 2.6) - 4.6, length(p.xz - uLensPos.xz + uLensDir.xz * 2.6) - 0.6);
    if (far > 4.0) return far;
    vec3 q = projLocal(p);
    // the barrel: a cylinder behind the lens with cooling fins, a deeper hood around the lens
    vec3 qb = vec3(q.x, q.z + 2.6, q.y);
    float body = sdCyl(qb, 2.0, 1.45) - 0.08;
    float ring = (abs(fract((q.z + 2.6) * 1.6) - 0.5) - 0.33) / 1.6;
    float carve = max(max(ring, 1.33 - length(q.xy)), max(-q.z - 4.2, q.z + 1.4));
    body = max(body, -carve);
    float hood = max(sdCyl(vec3(q.x, q.z + 0.15, q.y), 0.45, 1.25) - 0.04, -(length(q.xy) - 1.02));
    float lens = sdCyl(vec3(q.x, q.z + 0.35, q.y), 0.08, 1.02);
    float back = length(vec3(q.xy, (q.z + 4.6) * 1.6)) - 1.2;
    float d = min(body, back);
    if (hood < d) { d = hood; mat = 4; }
    if (lens < d) { d = lens; mat = 5; }
    // the cradle under the barrel and its stand down to the table
    vec3 bc = uLensPos - uLensDir * 2.6;
    float cradle = sdRBox(p - bc + vec3(0.0, 1.55, 0.0), vec3(0.55, 0.3, 0.55), 0.12);
    float top = bc.y - 1.6, bottom = TABLE_Y - 30.0;
    float post = sdCyl(vec3(p.x - bc.x, p.y - 0.5 * (top + bottom), p.z - bc.z), 0.5 * (top - bottom), 0.24);
    float collar = sdCyl(vec3(p.x - bc.x, p.y - (top - 3.0), p.z - bc.z), 0.25, 0.38) - 0.05;
    float stand = min(min(cradle, post), collar);
    if (stand < d) { d = stand; mat = 3; }
    return d;
}

// A stack of n cubes of side S on an N x N footprint, filled layer by layer (row by row): three boxes, grooved.
float stackSDF(vec3 q, float n, float N, float S) {
    float per = N * N;
    float L = floor(n / per), r = n - L * per, fr = floor(r / N), rr = r - fr * N;
    float H = 0.5 * N * S;
    float e = 1e3;
    if (L > 0.0) e = sdBox(q - vec3(0.0, L * S * 0.5, 0.0), vec3(H, L * S * 0.5, H));
    if (fr > 0.0) e = min(e, sdBox(q - vec3(0.0, (L + 0.5) * S, -H + fr * S * 0.5), vec3(H, 0.5 * S, fr * S * 0.5)));
    if (rr > 0.0) e = min(e, sdBox(q - vec3(-H + rr * S * 0.5, (L + 0.5) * S, -H + (fr + 0.5) * S), vec3(rr * S * 0.5, 0.5 * S, 0.5 * S)));
    vec3 fg = abs(fract((q + vec3(H, 0.0, H)) / S) - 0.5);
    float plane = (0.5 - max(fg.x, max(fg.y, fg.z))) * S;
    return max(e, 0.03 - plane);
}

// The spent blocks: low stacks sorted by color in a tray at the table's front right, out of the beam, and the
// overflow in a wooden box behind the model (on the side away from the lamp).
float mapPiles(vec3 p) {
    float d = 1e3;
    float tray = sdRBox(p - vec3(TRAY_C.x, TABLE_Y + 0.06, TRAY_C.y), vec3(TRAY_H.x, 0.06, TRAY_H.y), 0.04);
    if (tray < d) { d = tray; gMat = 1; }
    if (sdBox(p - vec3(TRAY_C.x, TABLE_Y + 0.6, TRAY_C.y), vec3(TRAY_H.x, 0.6, TRAY_H.y)) < 0.3) {
        for (int i = 0; i < 7; i++) {
            float n = uPile[i].z;
            if (n < 0.5) continue;
            float e = stackSDF(p - vec3(uPile[i].x, TABLE_Y + 0.12, uPile[i].y), n, 3.0, PILE_S);
            if (e < d) { d = e; gMat = 6; gType = uPile[i].w; }
        }
    }
    // the box: thin walls and a floor, filling with the oldest blocks of every color
    vec3 q = p - vec3(uBasket.x, TABLE_Y, uBasket.y);
    float outer = sdRBox(q - vec3(0.0, BOX_H * 0.5, 0.0), vec3(BOX_W, BOX_H * 0.5, BOX_W), 0.05);
    if (outer < d + 0.1) {
        float box = max(outer, -sdBox(q - vec3(0.0, BOX_H * 0.5 + 0.12, 0.0), vec3(BOX_W - 0.12, BOX_H * 0.5, BOX_W - 0.12)));
        if (box < d) { d = box; gMat = 1; }
        if (uBasket.z > 0.5) {
            vec3 qi = q - vec3(0.0, 0.12, 0.0);
            float e = stackSDF(qi, uBasket.z, 4.0, PILE_S);
            if (e < d) {
                d = e; gMat = 6;
                vec3 cell = floor((qi + vec3(2.0 * PILE_S, 0.0, 2.0 * PILE_S)) / PILE_S);
                gType = floor(hash13(cell + 7.0) * 6.999);
            }
        }
    }
    return d;
}
)" R"(
// Everything but the glass blocks.
float mapSolid(vec3 p) {
    gMat = 0; gType = -1.0; gFlash = 0.0;
    // the table: a round top on a pedestal
    vec3 tq = p - vec3(TABLE_C.x, TABLE_Y - 0.7, TABLE_C.y);
    float d = sdCyl(tq, 0.7, TABLE_R - 0.2) - 0.2;
    d = min(d, sdCyl(tq + vec3(0.0, 9.0, 0.0), 8.5, 1.1));
    float dd;
    // the model's frame (wood): two posts, the base
    if (uBare < 0.5) {
        dd = min(sdRBox(vec3(abs(p.x) - 5.36, p.y, p.z), vec3(0.31, 10.3, 0.62), 0.1),
                 sdRBox(p - vec3(0.0, -10.42, 0.0), vec3(5.67, 0.38, 0.9), 0.12));
        if (dd < d) { d = dd; gMat = 1; }
    }
    if (p.y < TABLE_Y + 3.0) {
        int m = gMat; float t = gType;
        dd = mapPiles(p);
        if (dd < d) d = dd; else { gMat = m; gType = t; }
    }
    int pm;
    dd = mapProjector(p, pm);
    if (dd < d) { d = dd; gMat = pm; }
    return d;
}

// The glass blocks: the board's (one seamless block per piece) and those lifted out, flying to the table.
float gGType, gGFlash;
float glassMap(vec3 p) {
    gGType = -1.0; gGFlash = 0.0;
    float d = 1e3;
    float wb = sdBox(p - vec3(0.0, 0.5, 0.0), vec3(5.2, 11.2, 0.6));
    if (wb < 0.5) {
        float type, flash;
        float e2 = boardSDF2(p.xy, 0.09, type, flash);
        if (type >= 0.0) {
            // (inset a little more than the shadow: the gaps between two pieces read on the small model too)
            vec2 w = vec2(e2 + 0.135, abs(p.z) - 0.465 + 0.09);
            d = min(max(w.x, w.y), 0.0) + length(max(w, 0.0)) - 0.09;
            gGType = type; gGFlash = flash;

        } else d = max(e2, abs(p.z) - 0.5);
    } else d = wb;
    for (int i = 0; i < uFlyN; i++) {
        vec3 q = rotAxis(p - uFly[i].xyz, uFlyR[i].xyz, uFlyR[i].w);
        float e = sdRBox(q, vec3(0.42 * uFlyS[i]), 0.08 * uFlyS[i]);
        if (e < d) { d = e; gGType = uFly[i].w; gGFlash = 0.0; }
    }
    return d;
}

float map(vec3 p) {
    float d = mapSolid(p);
    float g = glassMap(p);
    if (g < d) { gMat = 2; gType = gGType; gFlash = gGFlash; return g; }
    return d;
}

vec3 normalSolid(vec3 p) {
    // (the same four taps in a loop the compiler can't unroll (uZero): the scene's distance compiled once, not four times)
    vec3 n = vec3(0.0);
    for (int i = uZero; i < 4; i++) {
        vec3 e = 2.0 * vec3(float(((i + 3) >> 1) & 1), float((i >> 1) & 1), float(i & 1)) - 1.0;
        n += e * mapSolid(p + e * 0.0025);
    }
    return normalize(n);
}
vec3 normalGlass(vec3 p) {
    // (the same four taps in a loop the compiler can't unroll (uZero): the scene's distance compiled once, not four times)
    vec3 n = vec3(0.0);
    for (int i = uZero; i < 4; i++) {
        vec3 e = 2.0 * vec3(float(((i + 3) >> 1) & 1), float((i >> 1) & 1), float(i & 1)) - 1.0;
        n += e * glassMap(p + e * 0.0025);
    }
    return normalize(n);
}
vec3 gelTint(float type) {
    vec3 g = gelOf(type);
    return g / max(max(g.r, g.g), max(g.b, 1e-3));
}
// The lamp's light reaching ro: soft shadows of the solids; through the glass it comes out colored (the light
// that paints the colored shadows on the wall, and spills on the model's floor and the table).
vec3 lampLight(vec3 ro, vec3 rd, float tmax) {
    float res = 1.0, t = 0.04;
    vec3 tr = vec3(1.0);
    bool through = false;
    for (int i = 0; i < 80 && t < tmax; i++) {
        vec3 p = ro + rd * t;
        float h = mapSolid(p);
        res = min(res, 14.0 * h / t);
        if (res < 0.002) break;
        float g = glassMap(p);
        float s = clamp(min(h, max(abs(g), 0.04)), 0.03, 0.8);
        if (g < 0.0) { tr *= pow(mix(vec3(1.0), gelTint(gGType), 0.92), vec3(s * 1.1)); through = true; }
        t += s;
    }
    return clamp(res, 0.0, 1.0) * tr * (through ? 2.0 : 1.0);
}
float ambientOcc(vec3 p, vec3 n) {
    float o = 0.0, s = 1.0;
    for (int i = uZero + 1; i <= 5; i++) { // (uZero: not unrolled, see normalSolid)
        float h = 0.06 + 0.16 * float(i);
        o += (h - mapSolid(p + n * h)) * s;
        s *= 0.7;
    }
    return clamp(1.0 - 1.6 * o, 0.0, 1.0);
}

vec3 lampAt(vec3 p, vec3 n, out vec3 L) {
    vec3 Lv = uLensPos - p;
    float dist = length(Lv);
    L = Lv / dist;
    float cone = smoothstep(0.76, 0.9, dot(-L, uLensDir));
    if (cone <= 0.0) return vec3(0.0);
    return uLight1 * cone * lampLight(p + n * 0.03, L, dist - 2.0) * 2.1 / (1.0 + dist * dist * 0.0009);
}

float lum1() { return dot(uLight1, vec3(0.3, 0.5, 0.2)); }
// An opaque surface: the table, the wood, the lamp, the spent blocks.
vec3 shadeSolid(vec3 p, vec3 n, vec3 rd, int mat, float type) {
    vec3 v = -rd;
    vec3 L = vec3(0.0, 1.0, 0.0);
    vec3 lit = vec3(0.0);
    if (mat == 6 || (mat != 5 && dot(n, uLensPos - p) > 0.0)) lit = lampAt(p, n, L); // (its back to the lamp: no light to march)
    float ao = ambientOcc(p, n);
    vec3 bounce = uLight1 * 0.07 * (0.35 + 0.65 * max(-n.z, 0.0)) + uRoom + uFill * (0.3 + 0.7 * max(n.y, 0.0));
    vec3 L2 = normalize(uL2Pos - p);
    vec3 lit2 = uLight2 * uDrop * 0.9;
    float diff = max(dot(n, L), 0.0), diff2 = max(dot(n, L2), 0.0);
    vec3 h = normalize(L + v), h2 = normalize(L2 + v);
    vec3 col;
    if (mat == 6) {
        // the spent blocks: small glass cubes packed together, glowing in the light
        int st = int(type + 0.5), N = 3; // (its place in its stack, just under its surface)
        vec2 at = uPile[st].xy;
        if (abs(p.x - uBasket.x) < BOX_W && abs(p.z - uBasket.y) < BOX_W) { st = 7; N = 4; at = uBasket.xy; }
        ivec3 cube = clamp(ivec3(floor((p - n * 0.12 - vec3(at.x, TABLE_Y + 0.12, at.y)) / PILE_S + vec3(0.5 * float(N), 0.0, 0.5 * float(N)))), ivec3(0), ivec3(N - 1, 2, N - 1));
        int slot = (cube.y * N + cube.z) * N + cube.x;
        vec3 g = gelOf(type + (((uPileD[st + slot / 24] >> (slot % 24)) & 1) == 1 ? 0.9 : 0.0));
        float edge = 1.0 - max(abs(n.x), max(abs(n.y), abs(n.z)));
        col = g * lit * (0.25 * diff + 0.45) + g * lit2 * (0.3 + 0.7 * diff2) * 0.6 + g * bounce * 1.4 * ao;
        col += lit * (pow(max(dot(n, h), 0.0), 90.0) * 1.4 + edge * edge * 2.2 * g);
        col *= mix(0.55, 1.0, ao);
    } else if (mat == 1 || mat == 0) {
        vec3 base = mat == 1 ? uWood : uTable;
        float along = mat == 1 ? (abs(p.x) > 5.0 ? p.y : p.x) : p.x;
        float across = mat == 1 ? (abs(p.x) > 5.0 ? p.x + p.z * 0.5 : p.y + p.z * 0.5) : p.z;
        float grain = sin((across * 9.0 + vnoise(vec2(along * 0.35, across * 3.0)) * 5.0) * 3.0);
        float woodK = mat == 1 ? 1.0 : (uTableKind < 0.5 ? 1.0 : 0.25);
        base *= 1.0 + woodK * (0.13 * grain + 0.18 * (vnoise(vec2(along * 0.8, across * 6.0)) - 0.5));
        if (mat == 0 && uTableKind > 1.5) base *= 0.9 + 0.2 * vnoise(p.xz * 18.0);
        col = base * (lit * diff + bounce * ao + lit2 * diff2 * 0.5) * mix(0.35, 1.0, ao);
        float gloss = mat == 1 ? 0.35 : (uTableKind > 1.5 ? 0.0 : 0.18);
        col += gloss * (lit * pow(max(dot(n, h), 0.0), 40.0) + lit2 * pow(max(dot(n, h2), 0.0), 40.0) * 0.5);
        if (mat == 0) col *= mix(0.6, 1.0, smoothstep(0.0, 0.4, ao));
        // the polished table: the glass and its light mirrored in it (the front of the well, a plane)
        if (mat == 0 && n.y > 0.9) {
            vec3 rl = reflect(rd, n);
            float s = (0.465 - p.z) / rl.z;
            if (s > 0.0 && uBare < 0.5) {
                vec2 q = p.xy + rl.xy * s;
                float ty, fl, d = boardSDF2(q, 0.09, ty, fl);
                float fade = exp(-s * 0.16);
                if (ty >= 0.0) col += gelTint(ty) * lum1() * fade * 0.10 * smoothstep(0.0 + s * 0.02, -0.10 - s * 0.03, d);
            }
        }
    } else if (mat == 5) {
        vec3 q = projLocal(p);
        float r = length(q.xy) / 1.02;
        col = uLight1 * 3.0 * (1.0 - 0.5 * r * r) + uLight1 * 0.5;
    } else {
        vec3 base = mat == 4 ? vec3(0.62, 0.44, 0.2) : uBody;
        float spec = mat == 4 ? 1.0 : 0.5;
        col = base * (lit * diff * 0.5 + bounce * ao * 1.5 + lit2 * diff2 * 0.5) * mix(0.4, 1.0, ao);
        vec3 rl = reflect(rd, n);
        float sky = smoothstep(-0.2, 0.8, rl.y) * 0.06 + smoothstep(0.6, 1.0, dot(rl, normalize(vec3(0.2, 0.3, -1.0)))) * 0.5;
        col += spec * (uLight1 * sky * (mat == 4 ? base : vec3(0.6)) + lit2 * pow(max(dot(n, h2), 0.0), 50.0) * 0.6);
        col += uLight1 * 0.2 * spec * pow(max(dot(rl, normalize(vec3(-0.3, 0.6, 0.7))), 0.0), 30.0);
    }
    return col;
}

// A glass surface: what it reflects (the dark room, the lamp in a sharp highlight), its edges catching the light,
// and the lamp's light scattered inside it, glowing in its color.
vec3 shadeGlass(vec3 p, vec3 n, vec3 rd, float type, float flash, float F) {
    vec3 v = -rd;
    vec3 L = vec3(0.0, 1.0, 0.0);
    vec3 lit = lampAt(p, n, L);
    vec3 g = gelOf(type);
    vec3 L2 = normalize(uL2Pos - p);
    vec3 lit2 = uLight2 * uDrop * 0.9;
    float edge = 1.0 - max(abs(n.x), max(abs(n.y), abs(n.z)));
    vec3 h = normalize(L + v), h2 = normalize(L2 + v);
    vec3 col = g * lit * (0.08 + 0.2 * max(dot(-n, L), 0.0)) + g * lit2 * 0.1 + g * uRoom * 1.5;
    // (cut like a jewel: a small hard highlight, its edges bright in its own color, a window of light sliding over it)
    float hl = max(dot(n, h), 0.0);
    vec3 rj = reflect(rd, n);
    col += lit * (pow(hl, 400.0) * 7.0 + pow(hl, 40.0) * 0.8 * g + edge * edge * 1.6 * g);
    col += uLight1 * smoothstep(0.93, 0.985, dot(rj, normalize(vec3(-0.35, 0.75, 0.55)))) * 0.9;
    col += lit2 * pow(max(dot(n, h2), 0.0), 80.0) * 1.2;
    vec3 rl = reflect(rd, n);
    col += F * (uRoom * 3.0 + uLight1 * 0.12 * smoothstep(0.2, 1.0, dot(rl, normalize(vec3(-0.2, 0.25, -1.0)))));
    col += g * flash * lit * 0.4;
    // (the room light: a faint rim on the edges, hardly any color)
    col += uFill * (edge * edge * 0.8 + F * 0.5 + 0.03 * g);
    return col;
}

void main() {
    vec3 rd = normalize(uFwd + uRight * (vUv.x * 2.0 - 1.0) * uTan.x + uUp * (vUv.y * 2.0 - 1.0) * uTan.y);
    vec3 ro = uEye;
    vec3 acc = vec3(0.0), tr = vec3(1.0);
    bool opaque = false;
    float travelled = 0.0;
#ifdef REFALL_XBOX // (its compiler, given a loop it can't unroll here, mixed up neighbouring pixels: patches of glass on the wood)
    for (int layer = 0; layer < 4; layer++) {
#else
    for (int layer = uZero; layer < 4; layer++) {
#endif
        bool glass = layer < 3;
        float t = 0.0;
        bool hit = false;
        for (int i = 0; i < 160; i++) {
            vec3 q = ro + rd * t;
            float h = glass ? map(q) : mapSolid(q);
            if (h < 0.0015 * (t + travelled)) { hit = true; break; }
            t += h;
            if (t > 160.0) break;
        }
        if (!hit) break;
        vec3 p = ro + rd * t;
        travelled += t;
        if (glass) map(p); else mapSolid(p);
        int mat = gMat; float type = gType, flash = gFlash;
        if (mat == 2) {
            // through the glass: a Fresnel reflection, the tint deepening with the thickness crossed, the view
            // behind shifted by the refraction
            vec3 n = normalGlass(p);
            float F = 0.04 + 0.96 * pow(1.0 - max(dot(n, -rd), 0.0), 5.0);
            acc += tr * shadeGlass(p, n, rd, type, flash, F);
            tr *= 1.0 - F;
            vec3 ri = refract(rd, n, 1.0 / 1.45);
            float s = 0.02;
            for (int k = 0; k < 48; k++) {
                float gd = glassMap(p + ri * s);
                if (gd > 0.0) break;
                float ds = max(-gd, 0.04);
                tr *= pow(mix(vec3(1.0), gelTint(gGType), 0.85), vec3(ds * 0.55));
                // (the lamp's light crossing the glass, scattered toward the eye: it glows in its color)
                acc += tr * gelTint(gGType) * lum1() * 0.10 * ds;
                s += ds;
            }
            ro = p + ri * s + rd * 0.03;
            travelled += s;
            continue;
        }
        vec3 n = normalSolid(p);
        vec3 col = shadeSolid(p, n, rd, mat, type);
        col *= exp(-max(travelled - 60.0, 0.0) * 0.02);
        acc += tr * col;
        opaque = true;
        break;
    }
    float alpha = opaque ? 1.0 : 1.0 - dot(tr, vec3(0.3333));
    frag = vec4(acc, alpha);
}
)";

// ---------------------------------------------------------------------------------------------------------------
// The beam's haze and its dust (additive; never over the well or the HUD's columns), the lens's glow.
inline const char* HAZE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec2 uViewC, uViewH;
uniform vec2 uLens;
uniform vec4 uCircle1;
uniform vec3 uLight1;
uniform float uTime, uSwirl, uSwirlAmp;
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}
void main() {
    vec2 p = uViewC + (vUv * 2.0 - 1.0) * uViewH;
    vec2 ax = uCircle1.xy - uLens;
    float len = length(ax);
    ax /= len;
    vec2 q = p - uLens;
    float along = dot(q, ax);
    float across = abs(q.x * ax.y - q.y * ax.x);
    float w = 0.15 + along / len * uCircle1.w * 0.92;
    float beam = smoothstep(w, w * 0.6, across) * smoothstep(-0.2, 1.2, along);
    // (the haze lives near the lamp: thinning out long before the well, and never over it)
    float keep = smoothstep(-6.4, -10.5, p.x);
    float dens = exp(-along / 8.0) * 0.9 + 0.1;
    float swirlN = vnoise(p * 0.32 + vec2(uTime * 0.05, -uTime * 0.03) + uSwirl * 0.05) * 0.7 + vnoise(p * 0.9 - uTime * 0.04) * 0.3;
    vec3 col = uLight1 * beam * keep * dens * (0.5 + 0.9 * swirlN) * 0.066;
    // dust motes drifting in the beam, swirled by the beat
    vec2 sp = p + uSwirlAmp * vec2(sin(p.y * 0.55 + uSwirl), cos(p.x * 0.5 + uSwirl * 0.8)) * 0.8;
    float dust = 0.0;
    for (int l = 0; l < 2; l++) {
        float cs = l == 0 ? 0.9 : 0.55;
        vec2 g = sp / cs + float(l) * 17.3 + vec2(uTime * 0.05, uTime * 0.03 * (l == 0 ? 1.0 : -1.0));
        vec2 id = floor(g);
        float h1 = hash12(id), h2 = hash12(id + 5.7), h3 = hash12(id + 13.1);
        if (h3 > 0.4) {
            vec2 c = id + 0.5 + 0.32 * vec2(sin(uTime * (0.3 + h1) + h2 * 6.28), cos(uTime * (0.25 + h2 * 0.8) + h1 * 6.28));
            float d = length(g - c) * cs;
            float tw = 0.5 + 0.5 * sin(uTime * (1.0 + 2.0 * h1) + h3 * 20.0);
            dust += smoothstep(0.045, 0.0, d) * (0.4 + 0.6 * tw) * (l == 0 ? 1.0 : 0.6);
        }
    }
    col += uLight1 * dust * beam * keep * (0.4 + dens) * 0.55;
    // the lens's glow
    float r = length(p - uLens);
    col += uLight1 * (exp(-r * r / 0.5) * 0.8 + 0.06 / (1.0 + r * r * 0.6)) * 0.6 * keep;
    frag = vec4(col, 0.0);
}
)";

// The model's glow in the air round it: its picture drawn small (uStep: 0, the bright part kept), then blurred.
inline const char* GLOW_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uStep;
uniform vec4 uMap; // where the texture lies in this picture: offset, scale
uniform vec4 uLens; // the lamp's lens in this picture, its size there
uniform vec3 uLight1;
void main() {
    vec2 uv = vUv * uMap.zw + uMap.xy;
    vec3 c = vec3(0.0);
    if (uStep.x + uStep.y == 0.0) {
        vec2 px = fwidth(uv) * 0.25;
        for (int i = 0; i < 4; i++) {
            vec2 u = uv + px * vec2((i & 1) == 0 ? -1.0 : 1.0, (i & 2) == 0 ? -1.0 : 1.0);
            vec3 t = min(texture(uTex, u).rgb, 3.0);
            float m = max(t.r, max(t.g, t.b)), lo = min(t.r, min(t.g, t.b));
            vec2 in1 = step(vec2(0.0), u) * step(u, vec2(1.0));
            c += t * smoothstep(0.2, 0.9, m) * (0.2 + 0.8 * (m - lo) / max(m, 1e-3)) * in1.x * in1.y;
        }
        c *= 0.25;
        vec2 q = (vUv - uLens.xy) / uLens.zw;
        float r2 = dot(q, q);
        c += uLight1 * (1.5 * exp(-r2 * 1.6) + 0.045 / (1.0 + r2 * 0.35));
    } else {
        for (int i = -5; i <= 5; i++) c += texture(uTex, uv + uStep * float(i)).rgb * exp(-float(i * i) * 0.11);
        c *= 0.1873;
    }
    frag = vec4(c, 0.0);
}
)";

inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uScene;
uniform float uMul, uTime, uExposure;
void main() {
    vec3 c = texture(uScene, vUv).rgb * uExposure;
    c = 1.0 - exp(-c * 1.6);
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.35 * dot(q, q);
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    float g = fract(sin(dot(gl_FragCoord.xy + fract(uTime) * 61.0, vec2(12.9898, 78.233))) * 43758.5453);
    c += (g - 0.5) / 255.0;
    frag = vec4(c * uMul, 1.0);
}
)";

inline const char* COMPOSE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
void main() { frag = texture(uTex, vUv); }
)";

inline const char* RECT_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform vec4 uRect; // x0, y0, x1, y1 (NDC)
out vec2 vUv;
void main() {
    vUv = aPos * 0.5 + 0.5;
    gl_Position = vec4(mix(uRect.xy, uRect.zw, vUv), 0.0, 1.0);
}
)";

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

} // namespace shadow_shaders
