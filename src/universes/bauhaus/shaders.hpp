#pragma once
// BAUHAUS shaders: flat, crisp shapes and the pieces' cells for the game, the poster's paper
// cut-outs (thick cards ray-cast in their box, lit by one light, with analytic soft shadows on what lies under them and,
// lifted, on one another), and the print: the slow motion's photogram, the paper, the strip the game is played on.

namespace bauhaus_shaders {

// Instanced shapes in pixels (top-left origin), each clipped to a rectangle.
inline const char* SHAPE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;   // -1..1
layout(location = 1) in vec4 aGeom;     // center x, y, half sizes x, y (pixels)
layout(location = 2) in vec4 aCol;      // sRGB, straight alpha
layout(location = 3) in vec4 aKind;     // kind (0 box, 1 disc, 2 triangle), rotation, p1, p2
layout(location = 4) in vec4 aExtra;    // p3
layout(location = 5) in vec4 aClip;     // x0, y0, x1, y1 (pixels)
uniform vec2 uRes;
out vec2 vPix;
flat out vec4 vGeom, vCol, vKind, vExtra, vClip;
void main() {
    float b = length(aGeom.zw) + 1.5;
    vec2 p = aGeom.xy + aCorner * b;
    vPix = p;
    vGeom = aGeom; vCol = aCol; vKind = aKind; vExtra = aExtra; vClip = aClip;
    gl_Position = vec4(p.x / uRes.x * 2.0 - 1.0, 1.0 - p.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
inline const char* SHAPE_FS = R"(#version 330 core
in vec2 vPix;
flat in vec4 vGeom, vCol, vKind, vExtra, vClip;
out vec4 frag;
float span(float p, float a, float b) { return clamp(min(p - a, b - p) + 0.5, 0.0, 1.0); }
float sdBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
float sdTri(vec2 p, vec2 p0, vec2 p1, vec2 p2) {
    vec2 e0 = p1 - p0, e1 = p2 - p1, e2 = p0 - p2;
    vec2 v0 = p - p0, v1 = p - p1, v2 = p - p2;
    vec2 pq0 = v0 - e0 * clamp(dot(v0, e0) / dot(e0, e0), 0.0, 1.0);
    vec2 pq1 = v1 - e1 * clamp(dot(v1, e1) / dot(e1, e1), 0.0, 1.0);
    vec2 pq2 = v2 - e2 * clamp(dot(v2, e2) / dot(e2, e2), 0.0, 1.0);
    float s = sign(e0.x * e2.y - e0.y * e2.x);
    vec2 d = min(min(vec2(dot(pq0, pq0), s * (v0.x * e0.y - v0.y * e0.x)),
                     vec2(dot(pq1, pq1), s * (v1.x * e1.y - v1.y * e1.x))),
                 vec2(dot(pq2, pq2), s * (v2.x * e2.y - v2.y * e2.x)));
    return -sqrt(d.x) * sign(d.y);
}
// A cell of a piece cut out of paper: its outline (the sides it does not share, inset by the gutter; the inner corners),
// a thin edge lit on the upper left, shaded on the lower right, the paper's tooth. p1 the mask, p2 the gutter, p3 the
// edge's width, then the paper's strength.
vec4 cell(vec2 q) {
    vec2 h = vGeom.zw;
    if (abs(q.x) > h.x || abs(q.y) > h.y) return vec4(0.0);
    int m = int(vKind.z + 0.5);
    float g = vKind.w, B = 1e4;
    float l = (m & 1) != 0 ? B : q.x + h.x - g, r = (m & 2) != 0 ? B : h.x - g - q.x;
    float b = (m & 4) != 0 ? B : h.y - g - q.y, t = (m & 8) != 0 ? B : q.y + h.y - g;
    float cl = q.x + h.x - g, cr = h.x - g - q.x, cb = h.y - g - q.y, ct = q.y + h.y - g;
    float lit = min(l, t), dim = min(r, b);
    if ((m & 5) == 5 && (m & 16) == 0) { float c = max(cl, cb); if (cl > cb) lit = min(lit, c); else dim = min(dim, c); }
    if ((m & 6) == 6 && (m & 32) == 0) dim = min(dim, max(cr, cb));
    if ((m & 9) == 9 && (m & 64) == 0) lit = min(lit, max(cl, ct));
    if ((m & 10) == 10 && (m & 128) == 0) { float c = max(cr, ct); if (ct > cr) lit = min(lit, c); else dim = min(dim, c); }
    float cov = clamp(min(lit, dim) + 0.5, 0.0, 1.0);
    vec3 c = vCol.rgb;
    float w = vExtra.x;
    if (w > 0.0) {
        c *= 1.0 + vExtra.y * (fract(sin(dot(floor(q), vec2(12.9898, 78.233))) * 43758.5453) - 0.5) * 0.045;
        float a = clamp(w + 0.5 - lit, 0.0, 1.0), e = clamp(w + 0.5 - dim, 0.0, 1.0);
        c = mix(c, c * 0.72, e * 0.85);
        c = mix(c, mix(c, vec3(1.0), 0.42), a);
    }
    return vec4(c, cov);
}
void main() {
    vec2 d = vPix - vGeom.xy;
    if (vKind.x > 2.5) {
        vec4 c = cell(d);
        float a = vCol.a * c.a * span(vPix.x, vClip.x, vClip.z) * span(vPix.y, vClip.y, vClip.w);
        if (a < 0.002) discard;
        frag = vec4(c.rgb * a, a);
        return;
    }
    float cr = cos(vKind.y), sr = sin(vKind.y);
    vec2 q = vec2(cr * d.x + sr * d.y, -sr * d.x + cr * d.y); // into the shape's frame (y down)
    vec2 h = vGeom.zw;
    float dist;
    if (vKind.x < 0.5) {
        dist = sdBox(q, h, min(vKind.z, min(h.x, h.y)));
    } else if (vKind.x < 1.5) {
        // a disc of radius h.x, hollowed to a ring by p1, cut to a sector centered on angle p2 (from the top,
        // clockwise) of half span p3 (pi or more: whole)
        float r = length(q);
        dist = max(r - h.x, vKind.z - r);
        if (vExtra.x < 3.14) {
            float a = atan(q.x, -q.y) - vKind.w;
            a = mod(a + 3.14159265, 6.2831853) - 3.14159265;
            dist = max(dist, (abs(a) - vExtra.x) * max(r, 1.0));
        }
    } else {
        // p1 0: isosceles, its apex up; 1: right-angled at the bottom left
        if (vKind.z < 0.5) dist = sdTri(q, vec2(0.0, -h.y), vec2(h.x, h.y), vec2(-h.x, h.y));
        else dist = sdTri(q, vec2(-h.x, -h.y), vec2(-h.x, h.y), vec2(h.x, h.y));
    }
    float cov = clamp(0.5 - dist, 0.0, 1.0);
    cov *= span(vPix.x, vClip.x, vClip.z) * span(vPix.y, vClip.y, vClip.w);
    float a = vCol.a * cov;
    frag = vec4(vCol.rgb * a, a);
}
)";

// The paper: a tile made once (makePulp in bauhaus.cpp): the slopes of its relief (r, g), its tone (b).
inline const char* PAPER = R"(
uniform sampler2D uPulp;
vec3 pulp(vec2 u) { return texture(uPulp, u / 22.76).rgb * 2.0 - 1.0; }
float paperOf(vec3 t) { return (t.g - t.r) * 0.085 + t.b * 0.04; } // lit from the upper left
)";

// The print: in slow motion the poster becomes a photogram (its forms, known by the alpha, left pale on a dark ground,
// their shadows a grey halo); the sheet's paper; then, over it all, the sheet the game is played on: a strip of paper
// laid across the poster from edge to edge (the well and the HUD's columns), its two cut edges, its shadow on what
// passes under it.
inline const char* COMP_FS = R"(
in vec2 vUv;
out vec4 frag;
uniform sampler2D uPoster;
uniform vec2 uRes;
uniform vec3 uGround;       // the strip's paper as shown
uniform float uSheetL;      // the sheet's lightness now
uniform float uSlow;
uniform float uGrain;
uniform vec4 uStrip;        // half width (board units), 1 across the height or 0 across the width, its opacity, its lift
uniform vec4 uNotch;        // the strip's corners cut out for a corner line that runs on over it: the top left's right end and foot,
                            // the bottom left's right end and top
uniform vec2 uViewC;
uniform float uUnitPx;
float away(vec2 q) { return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0); }
void main() {
    vec4 t = texture(uPoster, vUv);
    vec3 c = t.rgb;
    vec2 p = vec2(vUv.x * uRes.x - uRes.x * 0.5, vUv.y * uRes.y - uRes.y * 0.5) / uUnitPx + uViewC;
    float px = 1.0 / uUnitPx;
    if (uSlow > 0.001) {
        float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
        float g = t.a * (0.45 + 0.5 * (1.0 - lum)) + (1.0 - t.a) * 0.3 * clamp(1.0 - lum / max(uSheetL, 0.05), 0.0, 1.0);
        c = mix(c, mix(vec3(0.075, 0.075, 0.08), vec3(0.9, 0.89, 0.86), g), uSlow);
    }
    c *= 1.0 + uGrain * (1.0 - t.a) * paperOf(pulp(p));
    float a = uStrip.y > 0.5 ? p.x : p.y, side = uStrip.y > 0.5 ? sign(a) : -sign(a);
    float d = abs(a) - uStrip.x;
    if (uStrip.y > 0.5) d = max(d, -min(away(vec2(p.x - uNotch.x, uNotch.y - p.y)), away(vec2(p.x - uNotch.z, p.y - uNotch.w))));
    // its shadow: a contact line all along, a soft one cast to the right (under it when it lies across)
    float far = side > 0.0 ? 0.34 + 0.9 * uStrip.w : 0.1 + 0.3 * uStrip.w;
    float sh = 0.34 * exp(-max(d, 0.0) / 0.06) * (side > 0.0 ? 1.0 : 0.6);
    float q = max(d, 0.0) / far;
    sh = 1.0 - (1.0 - sh) * (1.0 - (side > 0.0 ? 0.4 : 0.22) * exp(-q * q));
    c *= 1.0 - sh * uStrip.z;
    vec3 s = uGround * (1.0 + uGrain * 0.55 * paperOf(pulp(p.yx + 7.3)));
    float e = clamp(1.6 + d / px, 0.0, 1.0); // its cut edge, a pixel and a half
    s = mix(s, side > 0.0 ? s * 0.86 : mix(s, vec3(1.0), 0.35), e * 0.8);
    c = mix(c, s, clamp(0.5 - d / px, 0.0, 1.0) * uStrip.z);
    frag = vec4(c, 1.0);
}
)";

// ---- The paper cut-outs. A card is one of the flat shapes (in board units, its frame y down like the shapes') cut
// out of paper of some thickness, placed in space by a center and a rotation. Shared: its outline's distance and the
// light (a far sun over the sheet, or the drop's spotlight).
inline const char* CARD_COMMON = R"(#version 330 core
uniform vec3 uC;            // the card's center (board units)
uniform mat3 uR;            // its rotation (local -> world)
uniform vec3 uHalf;         // half sizes x, y, half thickness
uniform vec4 uKind;         // kind, p1, p2, p3 (as the shapes', in board units)
uniform vec3 uLight;        // the light's position
uniform vec3 uSpotDir;      // the spotlight's axis
uniform vec4 uLit;          // ambient, diffuse, normalization (a flat card in the sun: 1), spot amount
float sdBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
float sdTri(vec2 p, vec2 p0, vec2 p1, vec2 p2) {
    vec2 e0 = p1 - p0, e1 = p2 - p1, e2 = p0 - p2;
    vec2 v0 = p - p0, v1 = p - p1, v2 = p - p2;
    vec2 pq0 = v0 - e0 * clamp(dot(v0, e0) / dot(e0, e0), 0.0, 1.0);
    vec2 pq1 = v1 - e1 * clamp(dot(v1, e1) / dot(e1, e1), 0.0, 1.0);
    vec2 pq2 = v2 - e2 * clamp(dot(v2, e2) / dot(e2, e2), 0.0, 1.0);
    float s = sign(e0.x * e2.y - e0.y * e2.x);
    vec2 d = min(min(vec2(dot(pq0, pq0), s * (v0.x * e0.y - v0.y * e0.x)),
                     vec2(dot(pq1, pq1), s * (v1.x * e1.y - v1.y * e1.x))),
                 vec2(dot(pq2, pq2), s * (v2.x * e2.y - v2.y * e2.x)));
    return -sqrt(d.x) * sign(d.y);
}
// the outline's signed distance at a local point (x right, y up)
float outlineOf(vec2 pl, vec2 h, vec4 kd) {
    vec2 q = vec2(pl.x, -pl.y);
    if (kd.x < 0.5) return sdBox(q, h, min(kd.y, min(h.x, h.y)));
    if (kd.x < 1.5) {
        float r = length(q);
        float dist = kd.y > 0.0 ? max(r - h.x, kd.y - r) : r - h.x;
        if (kd.w < 3.14) {
            float a = atan(q.x, -q.y) - kd.z;
            a = mod(a + 3.14159265, 6.2831853) - 3.14159265;
            dist = max(dist, (abs(a) - kd.w) * max(r, 0.02));
        }
        return dist;
    }
    if (kd.y < 0.5) return sdTri(q, vec2(0.0, -h.y), vec2(h.x, h.y), vec2(-h.x, h.y));
    return sdTri(q, vec2(-h.x, -h.y), vec2(-h.x, h.y), vec2(h.x, h.y));
}
float outline(vec2 pl) { return outlineOf(pl, uHalf.xy, uKind); }
// the light a surface gets (1: a flat card in the sun)
float lightAt(vec3 P, vec3 N) {
    vec3 l = normalize(uLight - P);
    float cone = mix(1.0, smoothstep(0.55, 0.92, dot(-l, uSpotDir)), uLit.w);
    float v = (uLit.x + uLit.y * max(dot(N, l), 0.0) * cone) / uLit.z;
    return v < 1.0 ? v : 1.0 + (v - 1.0) * 0.3; // the highlights held back
}
// the shadow the lifted cards throw on a point (one light: the darkest, not the sum), `self` left out
const int OCC = 16;
uniform int uOn;
uniform vec4 uOC[OCC];      // center, half thickness
uniform mat3 uOR[OCC];
uniform vec4 uOH[OCC];      // half sizes, bounding radius, opacity
uniform vec4 uOK[OCC];
uniform vec4 uOT[OCC];      // what is left of the light behind it; 1: a transparent paper, the tints multiplying
uniform float uLr;          // the light's radius (the penumbra)
vec3 shadowAt(vec3 P, int self) {
    vec3 left = vec3(1.0);
    for (int i = 0; i < OCC; i++) {
        if (i >= uOn) break;
        if (i == self) continue;
        vec3 C = uOC[i].xyz, z = uOR[i][2], D = uLight - P;
        float den = dot(D, z);
        if (abs(den) < 1e-4) continue;
        float t = dot(C - P, z) / den;
        if (t < 0.002 || t > 0.95) continue;
        vec3 H = P + D * t - C;
        float gap = t * length(D), w = uLr * gap / max(length(D) - gap, 0.5) + 0.02;
        if (dot(H, H) > (uOH[i].z + w) * (uOH[i].z + w)) continue;
        float s = 1.0 - smoothstep(-w, w, outlineOf(vec2(dot(H, uOR[i][0]), dot(H, uOR[i][1])), uOH[i].xy, uOK[i]));
        vec3 T = mix(vec3(1.0), uOT[i].rgb, s * uOH[i].w);
        left = uOT[i].w > 0.5 ? left * T : min(left, T);
    }
    return left;
}
)";

// A card: its box rasterized, the ray from the eye cast into it (its front or back face, or its cut edge, marched on
// the outline's distance), the depth written where it is hit. The front is the color with a faint paper texture, the
// back plain paper, the cut edge the paper's core; on the faces a thin bevel along the outline catches the light on
// the light's side and falls into shade on the other (the cut's thickness seen from above).
inline const char* CARD_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos; // -1..1
uniform mat4 uVP;
uniform vec3 uC;
uniform mat3 uR;
uniform vec3 uHalf;
uniform float uPad;
out vec3 vWorld;
void main() {
    vec3 l = aPos * vec3(uHalf.xy + uPad, uHalf.z + 0.002);
    vWorld = uC + uR * l;
    gl_Position = uVP * vec4(vWorld, 1.0);
}
)";
inline const char* CARD_FS = R"(
in vec3 vWorld;
out vec4 frag;
uniform mat4 uVP;
uniform vec3 uEye;
uniform float uPad;
uniform vec4 uCol;          // sRGB, alpha
uniform vec3 uBack;         // its back
uniform vec3 uEdge;         // its cut edge
uniform float uSeed;
uniform float uTex;         // the paper texture's strength
uniform int uSelf;
uniform float uCross;       // how much of the lifted cards' shadows it takes
vec2 grad(vec2 p) {
    vec2 e = vec2(0.003, 0.0);
    return normalize(vec2(outline(p + e.xy) - outline(p - e.xy), outline(p + e.yx) - outline(p - e.yx)) + 1e-7);
}
void main() {
    mat3 Rt = transpose(uR);
    vec3 ro = Rt * (uEye - uC);
    vec3 rd = normalize(Rt * (vWorld - uEye));
    if (abs(rd.z) < 1e-4) rd.z = 1e-4;
    vec3 b = vec3(uHalf.xy + uPad, uHalf.z);
    // the faces' planes: the one facing the eye, the other
    float zs = ro.z > 0.0 ? 1.0 : -1.0;
    float tF = (zs * b.z - ro.z) / rd.z, tB = (-zs * b.z - ro.z) / rd.z;
    vec2 pF = (ro + rd * tF).xy, pB = (ro + rd * tB).xy;
    float dF = outline(pF), dB = outline(pB);
    float pw = clamp(length(fwidth(pF)) * 0.7071, 1e-4, 0.5); // a pixel, in board units on the face
    // the slab's box
    vec3 inv = 1.0 / vec3(abs(rd.x) < 1e-6 ? 1e-6 : rd.x, abs(rd.y) < 1e-6 ? 1e-6 : rd.y, rd.z);
    vec3 t0 = (-b - ro) * inv, t1 = (b - ro) * inv;
    vec3 tmn = min(t0, t1), tmx = max(t0, t1);
    float tn = max(max(tmn.x, tmn.y), tmn.z), tf = min(min(tmx.x, tmx.y), tmx.z);
    if (tf < max(tn, 0.0)) discard;
    float cov = clamp(0.5 - min(dF, dB) / pw, 0.0, 1.0);
    if (cov < 0.004) discard;
    // march into the slab
    float s = tn, d = 1.0;
    vec3 p = ro + rd * s;
    for (int i = 0; i < 28; i++) {
        p = ro + rd * s;
        d = outline(p.xy);
        if (d < 2e-4 || s > tf) break;
        s += max(d / max(length(rd.xy), 1e-3), 2e-4);
    }
    bool wall = false, frontFace = zs > 0.0;
    vec3 n = vec3(0.0, 0.0, zs);
    if (d < 2e-4 && s <= tf + 1e-4) {
        if (abs(abs(p.z) - b.z) > 1e-3) {
            wall = true; // the cut edge
            n = vec3(grad(p.xy), 0.0);
        } else if (sign(p.z) != zs) { frontFace = !frontFace; n = -n; }
    } else {
        // the fringe beyond the outline: the nearer face
        p = dF <= dB ? vec3(pF, zs * b.z) : vec3(pB, -zs * b.z);
        if (dF > dB) { frontFace = !frontFace; n = -n; }
    }
    vec3 c = wall ? uEdge : frontFace ? uCol.rgb : uBack;
    vec3 P = uC + uR * p;
    if (!wall) {
        // the paper: its pulp's relief and fibers, fixed to the card
        c *= 1.0 + uTex * 1.25 * paperOf(pulp(p.xy + uSeed * vec2(3.7, 5.3)));
        // the bevel along the outline: the cut's thickness, lit on the light's side
        float bev = 1.0 - smoothstep(0.0, 2.4 * pw, -outline(p.xy));
        if (bev > 0.001) {
            vec2 g = grad(p.xy);
            vec3 lw = Rt * (uLight - P);
            float side = dot(g, normalize(lw.xy + 1e-5));
            c = mix(c, mix(c, uEdge, 0.55) * (1.0 + 0.3 * max(side, 0.0)), bev * max(side, 0.0));
            c *= 1.0 - 0.3 * bev * max(-side, 0.0);
        }
    }
    vec3 N = normalize(uR * n);
    c *= lightAt(P, N);
    if (uCross > 0.001) c *= mix(vec3(1.0), shadowAt(P + N * 0.03, uSelf), uCross);
    vec4 cp = uVP * vec4(P, 1.0);
    gl_FragDepth = clamp(cp.z / cp.w * 0.5 + 0.5, 0.0, 1.0);
    float a = uCol.a * cov;
    frag = vec4(c * a, a);
}
)";

// A card's shadow: a quad on the plane just under it (uZq) covering where its shadow falls; per pixel the ray toward
// the light is cut by the card's plane and the outline's distance there blurred by the penumbra (wider the farther
// the card is above), plus a faint contact shade straight under it. It multiplies what is already drawn (the sheet,
// the cards under it).
inline const char* SHADOW_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner; // -1..1
uniform mat4 uVP;
uniform vec4 uRect;   // x0, y0, x1, y1 on the plane
uniform float uZq;
out vec3 vWorld;
void main() {
    vWorld = vec3(mix(uRect.xy, uRect.zw, aCorner * 0.5 + 0.5), uZq);
    gl_Position = uVP * vec4(vWorld, 1.0);
}
)";
inline const char* SHADOW_FS = R"(
in vec3 vWorld;
out vec4 frag;
uniform vec3 uShade;        // the paper in full shadow (a multiplier)
uniform vec2 uStrength;     // the cast shadow's, the contact shade's
void main() {
    mat3 Rt = transpose(uR);
    vec3 P = vWorld;
    vec3 Pl = Rt * (P - uC), Ll = Rt * (uLight - uC);
    float sh = 0.0;
    float den = Ll.z - Pl.z;
    if (abs(den) > 1e-5) {
        float t = -Pl.z / den;
        if (t > 0.0 && t < 1.0) {
            vec3 H = Pl + (Ll - Pl) * t;
            float L = length(Ll - Pl);
            float gap = t * L;
            float w = uLr * gap / max(L - gap, 0.5) + 0.02 + uHalf.z * 0.5;
            sh = 1.0 - smoothstep(-w, w, outline(H.xy));
            sh *= 1.0 - 0.6 * smoothstep(3.0, 14.0, gap); // a high card's shadow pales
        }
    }
    float ao = 0.0;
    vec3 up = Rt * vec3(0.0, 0.0, 1.0);
    if (abs(up.z) > 0.05) {
        float t = -Pl.z / up.z;
        if (t > 0.0) {
            vec3 H = Pl + up * t;
            float w = 0.05 + t * 0.7;
            ao = (1.0 - smoothstep(-w, w, outline(H.xy))) * exp(-t * 2.0);
        }
    }
    float dark = 1.0 - (1.0 - uStrength.x * sh) * (1.0 - uStrength.y * ao);
    frag = vec4(mix(vec3(1.0), uShade, dark), 1.0);
}
)";

// The sheet under the drop's spotlight: a multiplier of the light it gets (a pool under the spot, dimmer around).
inline const char* SHEET_FS = R"(
in vec2 vUv;
out vec4 frag;
uniform vec2 uRes;
uniform vec2 uViewC;
uniform float uUnitPx;
uniform float uCross;
uniform vec4 uLines[2];     // the corner lines' place: the shadows fainter behind the letters
void main() {
    vec2 p = vec2(vUv.x * uRes.x, (1.0 - vUv.y) * uRes.y);
    vec3 P = vec3(uViewC.x + (p.x - uRes.x * 0.5) / uUnitPx, uViewC.y - (p.y - uRes.y * 0.5) / uUnitPx, 0.0);
    vec3 m = vec3(lightAt(P, vec3(0.0, 0.0, 1.0)));
    float calm = 0.0;
    for (int i = 0; i < 2; i++)
        calm = max(calm, 1.0 - smoothstep(0.0, 2.2, length(max(max(uLines[i].xy - P.xy, P.xy - uLines[i].zw), 0.0))));
    m *= mix(vec3(1.0), shadowAt(P, -1), uCross * (1.0 - 0.8 * calm));
    frag = vec4(m, 1.0);
}
)";

} // namespace bauhaus_shaders
