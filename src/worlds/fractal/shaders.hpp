#pragma once
// FRACTAL's shaders, in display (sRGB) colors: the infinite Julia flower behind everything (one fullscreen pass, with
// the well's calm panel and its soft shadow), the flat blocks.

namespace fractal_shaders {

// Shared helpers (prepended after the #version line).
inline const char* PAINT_GLSL = R"(
float AA = 0.01;
float cov(float d) { return 1.0 - smoothstep(-AA, AA, d); }
float dBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
)";

// ---------------------------------------------------------------- the paper flower
// The filled Julia set of z -> z^2 + uC, seen through w = uFix + uMul * (p - uCenter), its bands cut out of sheets of paper laid one over the other. A pixel's orbit ends on a sheet: in
// a petal, the first time it comes within uR of the attracting cycle (each sheet holds the smaller ones, which lie on it,
// the last one a flower's heart: three soft rosettes); outside, by its escape count (the farther sheets over the nearer: one
// looks down into the flower). The orbit's derivative gives the distances on screen, in pixels, to the sheet's own edge and
// to the one over it, and which way they face: hence the shadows (a light from the upper left), the edge that catches the
// light, the white line of the cut, all smooth at any depth; what is finer than some pixels melts into the contour's color.
// The night (uNight, the drop): the same sheets in their deep tones, lit from behind through their cuts, spreading from the
// well; the light runs slowly from sheet to sheet, toward the contour.
inline const char* PAPER_FS = R"(
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;          // center, half extents (board units)
uniform float uH;            // the frame's height, pixels
uniform vec3 uBand[6], uNBand[6];     // the outer sheets' six tones, by day, by night
uniform vec3 uPetal[3], uNPetal[3];   // the petals'
uniform vec3 uHeart[3], uGlow[3];     // the rosettes' (outer .. inner), the night's lights
uniform vec3 uWash, uNWash, uLine, uShade, uWellFill, uWellLine;
uniform vec2 uCenter, uC, uFix, uMul; // where uFix sits on screen, the parameter, the view's center in the
                                      // plane, board units -> the plane (scale and turn)
uniform vec2 uSink;          // the attracting cycle's point by the critical one
uniform float uColOff, uR, uTurn, uHeartK, uNight, uT;
uniform int uMax, uLooks;     // the most iterations; the looks a pixel where the paper is finer than one
const vec2 JIT[4] = vec2[4](vec2(-0.125, -0.375), vec2(0.375, -0.125), vec2(0.125, 0.375), vec2(-0.375, 0.125));
uniform float uDesat, uGrain;
uniform vec4 uWell, uPrev[4];
uniform vec4 uCalm[2];       // the HUD's columns: center, half extents (nothing small behind the letters)
uniform vec2 uRef[113];
const int REFN = 112;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 cmul(vec2 a, vec2 b) { return vec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x); }
vec2 conj(vec2 a) { return vec2(a.x, -a.y); }
float night;
vec3 dusk;   // the night by channel: the red goes last, a sunset on the way
vec3 band(float t) {
    float i = floor(t), f = smoothstep(0.0, 1.0, t - i);
    int a = int(mod(i, 6.0)), b = int(mod(i + 1.0, 6.0));
    return mix(mix(uBand[a], uBand[b], f), mix(uNBand[a], uNBand[b], f), dusk);
}
vec3 petal(float t) {
    float i = floor(t), f = t - i;
    int a = int(mod(i, 3.0)), b = int(mod(i + 1.0, 3.0));
    return mix(mix(uPetal[a], uPetal[b], f), mix(uNPetal[a], uNPetal[b], f), dusk);
}
vec3 glow(float t) {
    float i = floor(t);
    return mix(uGlow[int(mod(i, 3.0))], uGlow[int(mod(i + 1.0, 3.0))], smoothstep(0.0, 1.0, t - i));
}
// The paper at p (board units); rough: finer things there than a pixel's one look tells.
vec3 paper(vec2 p, out bool rough) {
    float px = 2.0 * uView.w / uH, S = uH / 720.0, pix = length(uMul) * px;   // a pixel in board units, in the plane
    night = smoothstep(0.0, 1.0, uNight * 2.2 - length(p * vec2(1.0, 0.8)) / 21.0);
    dusk = pow(vec3(night), vec3(1.7, 1.0, 0.85));
    // Deep in the zoom the point is uFix plus a tiny offset: iterated as is, each step's rounding (relative to the point)
    // grows into the offset and the picture turns to pixels. So the offset is iterated against uFix's exact orbit
    // (perturbation: (r + d)^2 + c - (r^2 + c) = (2r + d) d, its error relative to d itself) until it is large enough;
    // along with it, its derivative (by the point in the plane, as dz * 2^lz: it outgrows a float near the contour).
    vec2 d = cmul(uMul, p - uCenter), dz = vec2(1.0, 0.0);
    float lz = 0.0;
    int i0 = 0;
    while (i0 < REFN && dot(d, d) < 1e-4) {
        dz = 2.0 * cmul(uRef[i0] + d, dz);
        d = cmul(2.0 * uRef[i0] + d, d);
        i0++;
    }
    vec2 z = uRef[i0] + d;
    int kind = 0;                     // 0 the contour, 1 a petal, 2 outside
    float n = 0.0, g = 0.0;           // the sheet
    float size = 0.0, dist = 0.0;     // a sheet's size, the signed distance to the petal's edge (pixels)
    float over = 1e9, os = 0.0;       // the distance to the sheet over this one, that one's size
    vec2 N = vec2(0.0, 1.0), oN = N, E = N;   // the ways the own edge and the one over face
    float most = 10.0 - 2.0 * log2(pix);      // (log2 of |dz|^2: past it, some 32 of the orbit's world a pixel: the contour)
    float lim = exp2(clamp(most - 2.0 * lz, -100.0, 100.0));
    for (int i = i0; i < uMax; i++) {
        vec2 e = z - uSink;
        float r2 = dot(e, e);
        if (r2 < uR * uR * 8.0) {
            float a = exp2(log2(length(dz)) + lz) * pix;
            dist = (sqrt(r2) - uR) / a;
            vec2 v = cmul(conj(uMul), cmul(conj(dz), e)) * 1e-6;
            v = v / max(length(v), 1e-30);
            if (dist < 0.0) { kind = 1; E = e; n = float(i); size = uR / a; N = v; break; }
            if (dist < over) { over = dist; oN = v; os = uR / a; }
        }
        if (r2 > 1e4) {
            float a = exp2(log2(length(dz)) + lz) * pix, m = dot(z, z), lm = 0.5 * log(m);
            kind = 2; n = float(i); g = log2(lm / log(100.0)); size = sqrt(m) * lm * log(2.0) / a;
            vec2 v = cmul(conj(uMul), cmul(conj(dz), z) * 1e-6);
            N = -v / max(length(v), 1e-30);
            break;
        }
        dz = 2.0 * cmul(z, dz);
        float dm = dot(dz, dz);
        if (dm > 1e20 || dm < 1e-20) {
            float s = dm > 1e20 ? -32.0 : 32.0;
            dz *= exp2(s);
            lz -= s;
            lim = exp2(clamp(most - 2.0 * lz, -100.0, 100.0));
            dm = dot(dz, dz);
        }
        if (dm > lim && dot(z, z) < 4.0) break;
        z = cmul(z, z) + uC;
    }
    rough = kind == 0;
    vec3 wash = mix(uWash, uNWash, dusk), col = wash;
    // behind the HUD's columns, the paper out of the way: hardly a cut, its tones close, nothing small; it comes back
    // over a good width
    float calm = max(1.0 - smoothstep(0.0, 5.5, dBox(p - uCalm[0].xy, uCalm[0].zw, 2.5)),
                     1.0 - smoothstep(0.0, 5.5, dBox(p - uCalm[1].xy, uCalm[1].zw, 2.5))) * uWell.w;
    const vec2 L = vec2(-0.6, 0.8);
    if (kind > 0) {
        // up, own: pixels to the sheet over this one, to this one's own edge; w its width; k its count
        float k = n + uColOff, up, own, w, fine;
        vec3 c;
        if (kind == 1) {
            c = mix(petal(k * 0.5), (petal(0.0) + petal(1.0) + petal(2.0)) / 3.0, 0.7 * calm);
            up = over; own = -dist; w = size * 0.5; fine = size * 0.4;
            // the heart: rosettes of five petals, each turned half a petal over the one under it, the first two in the
            // petal's own tones
            float r = size + dist, th = atan(E.y, E.x);
            for (int j = 0; j < 5; j++) {
                float fj = float(j), q = th * 2.5 + fj * 1.5708 + uTurn * (1.0 - 0.4 * fj);
                float R0 = uHeartK * size * (0.84 - 0.165 * fj - (j == 4 ? 0.02 : 0.0)), am = 0.22 - 0.02 * fj;
                float cq = cos(q), rt = sqrt(cq * cq + 0.035), ed = R0 * (1.0 - am + am * rt * 0.983);
                float sl = R0 * am * 2.5 * cq * sin(q) / rt / max(r, 0.5 * R0), dd = (r - ed) / sqrt(1.0 + sl * sl);
                if (dd > 0.0) {
                    if (dd < up) { up = dd; oN = N; }
                    break;
                }
                own = -dd; up = 1e9; w = size * 0.17;
                k += 1.0;
                vec3 day = j == 0 ? mix(uPetal[0], uPetal[2], 0.35) : j == 1 ? mix(uPetal[2], uHeart[0], 0.4) : uHeart[j - 2];
                c = mix(mix(day, uNPetal[2] * (0.9 + 0.3 * fj), dusk), c, 0.62 * calm);
            }
        } else {
            float t = n + 1.0 - g, b = floor(t), f = t - b;
            k = b + uColOff;
            c = mix(band(k * 0.5), band((t - 0.5 + uColOff) * 0.5), 0.8 * calm);
            up = f * size; own = (1.0 - f) * size; w = size; fine = size * 0.72;
            oN = N;
        }
        float sw = min(w * 0.30, 20.0 * S), e = dot(N, L), rel = 1.0 - 0.72 * calm;   // (rel: the relief)
        c = mix(c, c * uShade, 0.62 * rel * (1.0 - night) * exp(-up / (sw * mix(1.25, 0.35, dot(oN, L) * 0.5 + 0.5) + 0.5)));
        c = mix(c, c * uShade, 0.20 * rel * exp(-up / (w * 0.6 + 1.0)));
        c *= 1.0 + 0.10 * rel * e * exp(-own / (sw * 0.8 + 0.5));
        c = mix(c, mix(uLine, c * 1.6, night), 0.25 * rel * max(e, 0.0) * exp(-own / (sw * 0.35 + 0.5)));
        // the night's light, through the cut from behind, a slow wave from sheet to sheet
        float wave = 0.66 + 0.34 * sin(k * 1.0472 - uT);
        vec3 lu = glow(k * 0.25 - uT * 0.04), ld = glow((k + 1.0) * 0.25 - uT * 0.04);
        c += night * rel * lu * wave * (0.62 * exp(-up / (sw * 0.55 + 0.6)) + 0.20 * exp(-up / (sw * 2.2 + 1.0)));
        // the cut's line
        float lw = 0.75 * S * (1.0 + 0.25 * night);
        vec3 lit = mix(up < own ? lu : ld, vec3(1.0), 0.35) * mix(0.8, 1.0, wave);
        c = mix(c, mix(uLine, lit, night), (0.95 - 0.72 * calm) * (1.0 - smoothstep(lw - 0.6, lw + 0.6, min(own, up))));
        // the contour itself, a sheet at the bottom: what is nearer to it than some pixels is cut away, cleanly (`fine` is
        // that distance, or nearly), the sheets over it casting their shadow
        c = mix(c, wash, 0.30 * calm);
        float cut = mix(2.6, kind == 1 ? 9.0 : 24.0, calm) * S, ed = fine - cut, aa = min(1.0 + 0.25 * cut, 2.5) + 5.0 * calm * S;
        vec3 floor_ = mix(wash, wash * uShade, 0.30 * rel * (1.0 - night) * exp(min(ed, 0.0) / (0.22 * cut + 0.5)));
        rough = fine < 9.0 * S;
        c = mix(c, mix(uLine, lit, night), 0.9 * (1.0 - 0.8 * calm) * exp(-max(ed, 0.0) / (0.7 * S)) * smoothstep(3.0, 6.0, cut / S));
        col = mix(floor_, c, kind == 1 ? smoothstep(-aa * 0.5, aa * 0.5 + 3.0 * calm * cut, ed) : smoothstep(-aa * 0.5, aa * 0.5, ed));
    }
    // a petal's edge on the bare contour: its shadow there, and the half of its line that falls outside it
    rough = rough || (over < 1.5 && os > 1.5);
    if (kind != 1 && over < 40.0 * S && os > 7.0 * S) {
        float big = smoothstep(7.0 * S, 16.0 * S, os) * max(1.0 - 1.3 * calm, 0.0);
        col = mix(col, col * uShade, 0.30 * big * (1.0 - night) * exp(-over / (5.0 * S)));
        col = mix(col, mix(uLine, mix(glow(n * 0.25 - uT * 0.04 + uColOff * 0.25), vec3(1.0), 0.35), night), 0.9 * big * (1.0 - smoothstep(0.2, 1.2, over)));
    }
    return col;
}
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float px = 2.0 * uView.w / uH, dw = dBox(p, uWell.xy, uWell.z);
    vec3 col = uWellFill;
    if (uWell.w < 0.5 || dw > -0.2) {   // (nothing to draw under the well)
        bool rough;
        col = paper(p + JIT[0] * px, rough);
        if (rough && uLooks > 1) {
            for (int i = 1; i < uLooks; i++) col += paper(p + JIT[i] * px, rough);
            col /= float(uLooks);
        }
    }
    col *= 1.0 + uGrain * (hash(floor(gl_FragCoord.xy)) - 0.5);
    AA = px * 0.75;
    if (uWell.w > 0.5) {
        // the previews: a soft halo behind each, so the small pieces read over the flower (no edge, no panel)
        for (int i = 0; i < 4; i++) {
            float dp = dBox(p - uPrev[i].xy, vec2(uPrev[i].z * 1.35, uPrev[i].z * 0.8), uPrev[i].z * 0.8);
            col = mix(col, uWellFill, 0.66 * uPrev[i].w * (1.0 - smoothstep(-1.0, 1.7, dp)));
        }
        float ds = dBox(p - vec2(0.18, -0.3), uWell.xy, uWell.z);
        col = mix(col, col * uShade, 0.45 * (1.0 - smoothstep(-0.3, 1.1, ds)));
        col = mix(col, uWellLine, cov(dw));
        col = mix(col, uWellFill, cov(dw + 0.07));
    }
    // slow motion: dusk (the colors drained toward lilac)
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(col, vec3(l) * vec3(0.88, 0.86, 1.02), uDesat);
    frag = vec4(col, 1.0);
}
)";

// ---------------------------------------------------------------- blocks
inline const char* CELL_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iA; // x, y, half, rotation
layout(location = 2) in vec4 iB; // the same-piece neighbours' mask, alpha, mode (0 block, 1 ghost), scale
layout(location = 3) in vec4 iC; // color, k (< 0 a cleared cell's brightening, > 0 the game over's greying)
uniform mat4 uVP;
out vec2 vU;
flat out vec4 vB, vC;
void main() {
    // the cell spans -0.5..0.5, the quad a margin past it (the antialiased edge), but only to the cell's side toward
    // a neighbour of the same piece: the two quads meet there, each pixel drawn once (no seam, even translucent)
    int m = int(iB.x + 0.5);
    vec2 l = aCorner * vec2(aCorner.x < 0.0 ? ((m & 1) != 0 ? 0.5 : 0.58) : ((m & 2) != 0 ? 0.5 : 0.58),
                            aCorner.y > 0.0 ? ((m & 4) != 0 ? 0.5 : 0.58) : ((m & 8) != 0 ? 0.5 : 0.58));
    float c = cos(iA.w), s = sin(iA.w);
    vec2 w = vec2(c * l.x - s * l.y, s * l.x + c * l.y) * iA.z * 2.0 * iB.w;
    vU = l;
    vB = iB; vC = iC;
    gl_Position = uVP * vec4(iA.xy + w, 0.0, 1.0);
}
)";
inline const char* CELL_FS = R"(
in vec2 vU;
flat in vec4 vB, vC;
out vec4 frag;
uniform vec3 uShine;
uniform float uGap;        // the hairline between pieces (board units, the same at any scale)
uniform float uLine;       // the ghost's line (board units)
uniform vec4 uInk;         // the outline inside the shape's edge while the well turns, and its strength
void main() {
    vec2 u = vU;
    AA = max(fwidth(u.x), 1e-4) * 0.6;
    float sc = max(vB.w, 0.3);
    vec3 col = vC.rgb;
    // one flat square of the piece's color, a hairline gap around it, corners barely rounded; the cells of a piece
    // one shape: a side shared with a cell of the same piece runs on past the cell's edge (into the neighbour, which
    // does the same), a corner fills only where the diagonal cell is in the piece too (an inner corner stays clean,
    // square), so only the shape's outer corners are rounded
    int m = int(vB.x + 0.5);
    float h = 0.5 - uGap * 0.5 / sc, E = 0.7;
    vec2 lo = vec2((m & 1) != 0 ? -E : -h, (m & 8) != 0 ? -E : -h);
    vec2 hi = vec2((m & 2) != 0 ? E : h, (m & 4) != 0 ? E : h);
    // a row (run on left and right), a column (up and down), and the corners filled (the cell's quarter, square)
    float d = min(dBox(u - vec2(lo.x + hi.x, 0.0) * 0.5, vec2(hi.x - lo.x, 2.0 * h) * 0.5, 0.035),
                  dBox(u - vec2(0.0, lo.y + hi.y) * 0.5, vec2(2.0 * h, hi.y - lo.y) * 0.5, 0.035));
    if ((m & 21) == 21) d = min(d, dBox(u - vec2(-0.5, 0.5), vec2(0.5), 0.0));
    if ((m & 38) == 38) d = min(d, dBox(u - vec2(0.5, 0.5), vec2(0.5), 0.0));
    if ((m & 73) == 73) d = min(d, dBox(u - vec2(-0.5, -0.5), vec2(0.5), 0.0));
    if ((m & 138) == 138) d = min(d, dBox(u - vec2(0.5, -0.5), vec2(0.5), 0.0));
    float a = cov(d);
    vec3 c = mix(col, uInk.rgb, uInk.a * smoothstep(-0.055 / sc - AA, -0.055 / sc + AA, d));
    if (abs(vB.z - 1.0) < 0.5) {
        // the ghost: a faint wash of the piece's color inside a thin line of it (one line around the piece's shape)
        float W = uLine / sc;
        a = max(a * 0.16, cov(abs(d + W * 0.5) - W * 0.5) * 0.7);
    } else if (vC.w < 0.0) c = mix(c, uShine, -vC.w);   // a cleared cell's brightening
    else {
        float l = dot(c, vec3(0.299, 0.587, 0.114));     // the game over's greying
        c = mix(c, vec3(l) * 0.8 + 0.1, vC.w);
    }
    float al = a * vB.y;
    frag = vec4(c * al, al);
}
)";

inline const char* SOLID_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uColor;
void main() { frag = uColor; }
)";

} // namespace fractal_shaders
