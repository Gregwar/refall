#pragma once
#include "dropturn.hpp"
// RAIN's shaders: the street painted in linear light (its houses, shops, signs, people),
// the picture (the street's glow, the wet ground that mirrors it, the rings of the drops, the well's dark glass), the rain
// with its depth, lit by what it falls through, the sugar, the flat shapes of the glass and the splashes.

namespace rain_shaders {

// Three palettes, the street's own and the drop's two moods; which one holds at a place: the storm's light comes from the
// well out along the street, house after house.
inline const char* COMMON = R"(#version 330 core
uniform vec3 uPal[21];       // seven colours a palette: sky top, sky low, far town, two walls, windows, mist
uniform vec3 uNeonP[12];
uniform float uMood, uMoodB; // how far the storm's light has come (0..1), how far its second mood
uniform float uTime, uGlow, uLit;
uniform int uStyle;          // 0 neon street, 1 flower market, 2 monsoon
uniform vec4 uView;          // board units: centre, half size
const float H = -7.6;        // the foot of the houses, the ground's far edge
float h11(float p) { p = fract(p * .1031); p *= p + 33.33; p *= p + p; return fract(p); }
float h21(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float vn(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f);
    return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y);
}
float litNow(float h) { return smoothstep(h * .9, h * .9 + .1, uLit); } // a light coming on, going out, in its turn
float front(float k, float x) { return smoothstep(0., 1., k * 1.9 - .9 * clamp(abs(x) / 22., 0., 1.)); }
vec3 pal(int i, float x) { return mix(uPal[i], mix(uPal[i + 7], uPal[i + 14], front(uMoodB, x)), front(uMood, x)); }
vec3 neon(int i, float x) { return mix(uNeonP[i], mix(uNeonP[i + 4], uNeonP[i + 8], front(uMoodB, x)), front(uMood, x)); }
)";

inline const char* STREET_FS = R"(
in vec2 vUv;
out vec4 frag;
uniform vec4 uHouse[16];     // left, right, top, seed
uniform int uHouses;
uniform vec4 uSign[12];      // centre, half size
uniform vec3 uSignK[12];     // its neon, its seed, its word
uniform int uSigns;
uniform vec3 uFlash; uniform vec2 uFlashPos;
uniform float uStorm, uLines;
uniform vec2 uCols;          // the HUD's columns, from the middle: no lettering lit behind them
float bx(vec2 p, vec2 h) { vec2 d = abs(p) - h; return length(max(d, 0.)) + min(max(d.x, d.y), 0.); }
float sg(vec2 p, vec2 a, vec2 b) { vec2 q = p - a, d = b - a; return length(q - d * clamp(dot(q, d) / dot(d, d), 0., 1.)); }
float px;
float S(float d) { return clamp(.5 - d / px, 0., 1.); }
// the characters of the signs (street.cpp draws their strokes): how far p is from character k's, in a square of side 1
uniform sampler2D uGlyphs;
uniform float uWords[6];     // the shops' words, their characters in base 16
float glyph(vec2 p, int k) {
    if (k < 0) return 1.;
    vec2 c = clamp(p, -.6, .6);
    return texture(uGlyphs, vec2((float(k) + c.x / 1.24 + .5) / 16., c.y / 1.24 + .5)).r * .5 + length(p - c);
}
int letter(float word, int i) { return i < 0 || i > 5 ? -1 : int(mod(floor(word / pow(16., float(i)) + .001), 16.)) - 1; }
int letters(float word) { int n = 0; while (n < 6 && letter(word, n) >= 0) n++; return n; }
vec3 tube(vec3 c, float d, float r) {
    float k = 1. - smoothstep(r - px * .6, r + px * .6, d);
    float g = r * r / (d * d + r * r);
    return mix(c, vec3(1.), .30) * k * 2.6 + c * (.8 * g + .30 * sqrt(g) * g);
}
// all that shines on a wall at p, its relief b leaning to each light
vec3 lights(vec2 p, vec2 grad) {
    vec3 s = vec3(0);
    for (int i = 0; i < uSigns; i++) {
        vec2 d = p - uSign[i].xy, q = d - clamp(d, -uSign[i].zw, uSign[i].zw);
        float r2 = dot(q, q);
        float on = litNow(h11(uSignK[i].y + 23.));
        vec3 c = neon(int(uSignK[i].x), uSign[i].x);
        s += c * on * (1. + dot(grad, -q / sqrt(r2 + .05))) * (1.15 / (1. + r2 * .50) + .10 / (1. + r2 * .05));
    }
    return s;
}
vec3 sky(vec2 p) {
    float e = clamp((p.y - H) / 24., 0., 1.);
    vec3 top = pal(0, p.x), low = pal(1, p.x);
    vec3 c = mix(low, top, pow(e, .55));
    vec2 q = vec2(p.x * .055 + uTime * .006, p.y * .13);
    float n = vn(q * 2. + vn(q * 1.7) * 1.3) * .6 + vn(q * 5.1 + 7. - uTime * .004) * .28 + vn(q * 11.) * .12;
    c *= .62 + .80 * smoothstep(.22, .82, n);
    c += low * .30 * smoothstep(.5, .85, n) * exp(-e * 3.);
    c += uFlash * (.25 + .9 * smoothstep(.35, .8, n)) * exp(-dot((p - uFlashPos) * vec2(.075, .11), (p - uFlashPos) * vec2(.075, .11)));
    return c;
}
void main() {
    vec2 p = uView.xy + (vUv * 2. - 1.) * uView.zw;
    px = uView.w * 2. / uLines;
    if (p.y < H - .3) { frag = vec4(0, 0, 0, 1); return; }
    vec3 mist = pal(6, p.x), low = pal(1, p.x), top = pal(0, p.x), warm = pal(5, p.x);
    vec3 col = sky(p);
    // ---- the far town: three rows of roofs, each paler in the rain, a few lamps burning in it, round and soft
    for (int k = 0; k < 3; k++) {
        float fk = float(k), w = 3.6 - .7 * fk, xx = p.x + 300. + fk * 1.7;
        float id = floor(xx / w), f = xx / w - id;
        float hgt = H + 15.5 - 2.6 * fk + (5.5 - fk) * (h11(id + fk * 31.) - .5);
        if (f > .72 && h11(id + 3.) > .5) hgt -= 1.4;
        float m = smoothstep(.10, -.10, p.y - hgt);
        vec3 b = mix(pal(2, p.x), mist, .62 - .26 * fk) * (1.10 - .34 * smoothstep(H + 2., H + 18., p.y));
        vec2 g = vec2(.72, .98), c = floor(vec2(xx, p.y) / g), q = (fract(vec2(xx, p.y) / g) - .5) * g;
        float s = h21(c + fk * 17.);
        float on = step(.86 - .03 * fk, s) * step((c.y + 1.) * g.y, hgt - .3) * step(abs(f * w - w * .5), w * .5 - .1) * step(.05, fract((c.x + .5) * g.x / w)) * step(floor((c.x + .15) * g.x / w), id + .1) * step(id - .1, floor((c.x + .15) * g.x / w)) * step(floor((c.x + .85) * g.x / w), id + .1) * litNow(h21(c + 31.));
        vec3 lc = mix(warm, neon(int(h21(c + 4.) * 3.99), p.x), .55 * step(.6, h21(c + 2.)));
        b += lc * on * (.20 + .5 * h21(c + 9.)) * smoothstep(.30, .16, length(q)) * uGlow * (.5 + .25 * fk);
        col = mix(col, b, m);
    }
    // the air between the far town and the street
    col += (mist * .55 + warm * .05) * exp(-abs(p.y - H - 3.) * .16) * .35;
    // ---- the houses of the street
    for (int i = 0; i < uHouses; i++) {
        vec4 h = uHouse[i];
        if (p.x < h.x || p.x > h.y || p.y > h.z + .5) continue;
        float s = h.w, W = h.y - h.x, u = p.x - h.x, y = p.y - H;
        float sty = h11(s + 4.);
        float roof = h.z;
        // the roof's edge: a cornice, or a low parapet
        float body = max(max(h.x + .03 - p.x, p.x - h.y + .03), p.y - roof);
        float corn = bx(p - vec2(h.x + W * .5, roof - .10), vec2(W * .5 - .02, .14));
        float m = S(min(body, corn));
        if (m <= 0.) continue;
        vec3 wall = mix(pal(3, p.x), pal(4, p.x), h11(s + 1.));
        // its matter: bricks, tiles or plaster, stained by the rain
        float fw = px, br, ed = .5;
        vec2 q = vec2(u, y) * (sty < .4 ? vec2(2.4, 5.2) : vec2(1.55, 1.55));
        if (sty < .7) { if (sty < .4) q.x += .5 * mod(floor(q.y), 2.); vec2 f = abs(fract(q) - .5); ed = (.5 - max(f.x, f.y)); br = h21(floor(q) + s); }
        else br = vn(vec2(u, y) * 2.2 + s);
        float det = clamp(1.3 - fw * 12., 0., 1.);
        float mort = 1. - (1. - smoothstep(.02, .09, ed)) * det * step(sty, .7);
        float g0 = vn(vec2(u, y) * 11. + s), gx = vn(vec2(u + .05, y) * 11. + s) - g0, gy = vn(vec2(u, y + .05) * 11. + s) - g0;
        float runs = vn(vec2(u * 7. + s * 9., y * .30)) * (.4 + .6 * vn(vec2(u * 1.6 + s, y * .15 + 4.)));
        float alb = (.82 + .26 * br) * (.84 + .32 * g0) * mix(.74, 1., mort) * (1. - .55 * runs) * (.78 + .44 * vn(vec2(u, y) * .45 + s * 3.));
        vec2 grad = vec2(gx, gy) * 2.2;
        vec3 L = lights(p, grad);
        vec3 amb = mix(low, top, .55) * (.22 + .50 * smoothstep(0., 16., y)) + mist * .10;
        vec3 em = vec3(0);
        float glass = 0.;                                    // a pane: it mirrors rather than takes the light
        // the shadow of the cornice, of the neighbours
        alb *= 1. - .45 * smoothstep(.75, .0, roof - .24 - p.y) * step(p.y, roof - .24);
        alb *= .72 + .28 * smoothstep(0., .45, min(u, W - u));
        if (p.y > roof - .24) alb *= 1.35;
        float SH = 4.15;                                      // the shop's height
        if (y > SH) {
            // ---- its windows: set back in the wall, a sill, a frame; few are lit
            float nw = floor(W / (1.55 + .5 * h11(s + 2.))), pw = W / nw, fh = 2.35;
            vec2 g = vec2(u / pw, (y - SH) / fh), id = floor(g), f = (fract(g) - .5) * vec2(pw, fh);
            vec2 hw = vec2(min(.44 + .16 * h11(s + 7.), pw * .36), .66);
            f.y -= .02;
            float sw = h21(id + s * 13.);
            if ((id.y + .5) * fh + SH + H + hw.y < roof - .55) {
                float hole = bx(f, hw), sill = bx(f + vec2(0., hw.y + .08), vec2(hw.x + .10, .055));
                float lint = bx(f - vec2(0., hw.y + .10), vec2(hw.x + .07, .07));
                alb *= 1. + .55 * S(min(sill, lint));
                alb *= 1. - .5 * smoothstep(.30, .0, -(f.y + hw.y + .14)) * step(f.y, -hw.y - .13) * step(abs(f.x), hw.x + .06);   // under the sill
                float in0 = S(hole);
                if (in0 > 0.) {
                    vec2 r = f - vec2(.0, -.045);              // the pane, behind the reveal (lit from below, by the street)
                    float pane = S(bx(r, hw - vec2(.055, .06)));
                    float lit = step(.70, sw) * litNow(h21(id + s + 9.));
                    vec3 lamp = mix(warm, neon(int(h21(id + s) * 3.99), p.x) * .6 + warm * .4, step(.93, sw)) * (.45 + .55 * h21(id + s * 3.)) * uGlow;
                    float v = r.y / hw.y * .5 + .5;
                    vec3 in1 = lamp * (.30 + .55 * v * v);
                    float kind = h21(id + s * 5.);
                    if (kind > .5) { // curtains, drawn or half open: folds
                        float open = kind > .75 ? .42 : 0., fold = .5 + .5 * sin(r.x * 34. + sin(r.x * 9. + s) * 2.);
                        float cl = step(hw.x * open, abs(r.x));
                        in1 = mix(in1 * 1.25, lamp * (.50 + .22 * fold * det), cl);
                    } else { in1 += lamp * 1.6 * exp(-dot(r - vec2(0., .34), r - vec2(0., .34)) * 26.);
                        in1 *= 1. - .65 * step(r.y, -hw.y + .25 + .22 * h21(vec2(floor(r.x * 6.), s + id.x))) ; }
                    vec3 rf = mix(low, top, .25 + .6 * v) * (.16 + .24 * vn(vec2(p.x * 1.2 + p.y * .7, p.y * .4) + s)) + L * .035;
                    vec3 pn = in1 * lit + rf * (1. - .5 * lit);
                    float bar = min(abs(r.x), abs(r.y - .16)) - .022;
                    pn *= 1. - .75 * S(bar);
                    vec3 rev = wall * (amb + L * .5) * .45;
                    em = mix(em, mix(rev, pn, pane), in0); alb *= 1. - in0;
                }
            }
            // the floors' ledges; a pipe down the wall
            float led = abs((fract(g.y) - .0) * fh) - .05; alb *= 1. + .35 * S(led); alb *= 1. - .4 * smoothstep(.35, .05, (1. - fract(g.y)) * fh) * (1. - S(led));
            float pip = abs(u - W + .22) - .055; alb = mix(alb, .55 + .8 * smoothstep(-.05, .03, u - W + .22), S(pip) * step(sty, .75));
        } else {
            // ---- the shop
            float ty = h11(s + 8.), on = litNow(h11(s + 41.));
            vec3 sc = neon(int(h11(s + 15.) * 3.99), p.x);
            vec3 lamp = mix(warm, sc, .18 + .22 * step(.6, h11(s + 21.))) * uGlow * 1.45 * mix(.07, 1., on);
            bool shut = uStyle != 1 && ty < .26;
            float x0 = .38, x1 = W - 1.42;
            vec2 c = vec2((x0 + x1) * .5, 1.52), hs = vec2((x1 - x0) * .5, 1.12);
            vec2 r = vec2(u, y) - c;
            alb *= .75;
            float base = S(y - .34); alb *= 1. - .3 * base;
            float fr = S(bx(r, hs + .10)), wn = S(bx(r, hs));
            alb = mix(alb, .35, fr);
            if (shut) {
                // its shutter down: ribs of iron, wet, the street's lights along them
                float a = fract(y * 5.2), rb = mix(.5, a, det);
                vec3 st = mix(wall, vec3(dot(wall, vec3(.33))), .4) * (.55 + .7 * rb) * (amb + L * (.4 + .9 * rb)) + L * .10 * smoothstep(.55, .95, rb) * vn(vec2(u * 2., y * 6.));
                em = mix(em, st, wn); alb *= 1. - wn;
            } else {
                // its window: the room behind, its lamps, shelves, someone; the glass over it all
                float v = (r.y / hs.y) * .5 + .5;
                vec3 in1 = lamp * (.34 + .38 * v);
                float bk = S(bx(r - vec2(0., .02), hs - vec2(.30, .34)));
                in1 *= mix(.62, 1., bk);
                float nsh = 3., sy = (r.y + hs.y) / .62, si = floor(sy), sf = fract(sy);
                float it = floor((u + si * .37) * 4.4), ih = h21(vec2(it, si + s));
                float good = step(.28, ih) * step(si, 2.) * step(abs(fract((u + si * .37) * 4.4) - .5), .20 + .22 * ih) * step(sf, .20 + .5 * h21(vec2(it, si + s + 3.)));
                vec3 gc = mix(neon(int(h21(vec2(it, s)) * 3.99), p.x), vec3(1., .9, .75), .35);
                float shelves = step(.30, h11(s + 17.));
                in1 = mix(in1, in1 * .22 + gc * lamp * .22, good * bk * shelves);
                in1 *= 1. - .7 * shelves * bk * step(sf, .07) * step(si, 2.5);
                float who = min(length((r - vec2(hs.x * (h11(s + 19.) - .5), -.05)) * vec2(1.1, 1.)) - .19, bx(r - vec2(hs.x * (h11(s + 19.) - .5), -.85), vec2(.24, .55)) - .10);
                in1 *= 1. - .82 * S(who) * step(shelves, .5);
                for (int k = 0; k < 3; k++) {
                    vec2 l = r - vec2(hs.x * (float(k) - 1.) * .62, hs.y - .30);
)"
R"(                    in1 += lamp * (1.9 * S(length(l * vec2(1., 1.3)) - .10) + .16 / (1. + dot(l, l) * 14.));
                    in1 *= 1. - .6 * S(max(abs(l.x) - .012, abs(l.y - .22) - .14));
                }
                in1 *= 1. - .8 * S(abs(fract(u / (hs.x * .97) - x0 / (hs.x * .97)) - .5) * -hs.x * .97 + hs.x * .485 - .035);
                in1 += L * .05 * smoothstep(.35, .0, abs(fract(r.x * .33 + r.y * .25 + s) - .5)) + mix(low, top, .3) * .05;
                em = mix(em, in1, wn); alb *= 1. - wn;
            }
            // the door
            vec2 dp = vec2(u - (W - .78), y - 1.30);
            float dr = S(bx(dp, vec2(.44, 1.30))), dg = S(bx(dp - vec2(0., .22), vec2(.29, .88)));
            alb = mix(alb, .32, dr); em = mix(em, lamp * (.20 + .22 * (dp.y * .4 + .5)) * (shut ? .12 : 1.), dg); alb *= 1. - dg;
            // its board, lettered in light
            vec2 bp = vec2(u - W * .5, y - 3.62);
            float bd = S(bx(bp, vec2(W * .5 - .16, .34)));
            if (bd > 0.) {
                float word = uWords[int(h11(s + 27.) * 5.99)], n = float(letters(word)), t = bp.x / .70 + n * .5;
                float gl = glyph(vec2((fract(t) - .5) * 1.27, bp.y / .55), letter(word, int(floor(t)))) * .55;
                vec3 bc = wall * .25 * (amb + L * .5) + tube(sc, gl, .026) * on * (1. - .80 * smoothstep(uCols.x - .3, uCols.x + .3, abs(p.x)) * smoothstep(uCols.y + .1, uCols.y - .5, abs(p.x))) * (shut ? .12 : .75) * uGlow;
                em = mix(em, bc, bd); alb *= 1. - bd;
            }
            // the awning: striped cloth, the shop shining through it from below
            bool aw = uStyle == 1 || (ty > .5 && !shut);
            if (aw) {
                float ay = y - 2.86, k = clamp((.40 - ay) / .72, 0., 1.);           // 0 at the wall .. 1 at its edge
                float ext = W * .5 - .14 + .10 * k, sl = u - W * .5;
                float stripe = sl / (.36 * (1. + .05 * k));
                float sc2 = .10 * abs(cos(stripe * 3.14159 * .5));
                float ds = max(abs(sl) - ext, max(ay - .40, -ay - .46 + sc2 - .06));
                float a = S(ds);
                if (a > 0.) {
                    float w1 = smoothstep(-.12, .12, sin(stripe * 3.14159 * .5 + .7854) * sin(stripe * 3.14159 * .5 + .7854) - .5);
                    vec3 cl = mix(sc * .62, vec3(.72, .66, .58), w1);
                    float hang = step(ay, -.32);
                    float fold = .82 + .36 * vn(vec2(sl * 3.1 + s, k * 1.3));
                    vec3 lit = cl * fold * ((amb * 1.5 + L * .55) * mix(1.15, .72, k) + lamp * mix(.10, .52, k) * (hang > .5 ? 1.35 : 1.));
                    lit += (low * .30 + L * .22) * pow(vn(vec2(sl * 9., ay * 2.5 + s)), 4.) * (1. - hang);   // water on the cloth
                    em = mix(em, lit, a); alb *= 1. - a;
                }
                float sh2 = smoothstep(-1.15, -.50, ay) * step(ay, -.42 - sc2 * -1.); alb *= 1. - .45 * sh2; em *= 1. - .25 * sh2 * step(ay, -.5);
            }
            // the light it throws on its own front
            L += lamp * (shut ? .02 : .42) * exp(-abs(y - 1.6) * .35);
        }
        vec3 c = wall * alb * (amb + L) + L * alb * .10 * runs * mort + em;
        // the lamps over the shops wash the wall above them
        c += wall * alb * warm * .30 * uLit * exp(-max(y - SH, 0.) * .8) * step(SH, y);
        float far = h11(s + 12.);
        c = mix(c, mist * .55, .05 + .16 * far + .14 * smoothstep(4., 18., y));
        col = mix(col, c, m);
    }
    // ---- the signs: a dark box, a frame of neon, characters down it, their glow in the wet air
    for (int i = 0; i < uSigns; i++) {
        vec2 q = p - uSign[i].xy, hs = uSign[i].zw;
        if (abs(q.x) > hs.x + 6. || abs(q.y) > hs.y + 6.) continue;
        float sd = uSignK[i].y, on = litNow(h11(sd + 23.)) * uGlow;
        vec3 c = neon(int(uSignK[i].x), uSign[i].x), c2 = neon(int(mod(uSignK[i].x + 1. + floor(h11(sd + 5.) * 2.99), 4.)), uSign[i].x);
        float d = bx(q, hs);
        float br = min(bx(q - vec2(0., hs.y * .6), vec2(hs.x + .18, .035)), bx(q + vec2(0., hs.y * .6), vec2(hs.x + .18, .035)));
        col = mix(col, vec3(.012), S(br));
        col = mix(col, c * .030 * on + vec3(.010), S(d));
        if (d < .6) {
            col += tube(c, abs(d + .10), .030) * on * .85;
            float w = hs.x * 1.55, n = float(letters(uSignK[i].z)), sz = (hs.y * 2. - .36) / n, t = (hs.y - .18 - q.y) / sz, k = floor(t);
            if (abs(q.x) < hs.x) col += tube(mix(c2, c, step(.55, h11(sd))), glyph(vec2(q.x, (.5 - fract(t)) * sz) / w, letter(uSignK[i].z, int(k))) * w, .034) * on;
        }
        float e = max(d, 0.);
        col += c * on * (.17 * exp(-e * 1.1) + .060 * exp(-e * .33)) * (.8 + .4 * uStorm);
    }
    // ---- what hangs over the street: strings of bulbs (the market), of paper lanterns (the monsoon)
    if (uStyle > 0) {
        for (int k = 0; k < 2; k++) {
            float fk = float(k), span = 7.4 + 1.3 * fk, xx = p.x + 100. + 3.1 * fk, id = floor(xx / span), f = xx / span - id;
            float sw = .10 * sin(uTime * .7 + id * 2. + fk) * (1. + 1.5 * uStorm);
            float yk = H + (uStyle == 1 ? 5.0 + 2.5 * fk : 5.8 + 3.0 * fk) + 1.1 * (h11(id + fk * 7.) - .5);
            float yk1 = yk - (uStyle == 1 ? .85 : 1.1) * 4. * f * (1. - f);
            float line = abs(p.y - yk1) - .018; col = mix(col, vec3(.02), S(line) * .8);
            float n = uStyle == 1 ? 9. : 4., g = f * n, gi = floor(g), gf = (g - gi - .5) * span / n, f0 = (gi + .5) / n;
            float ly = yk - (uStyle == 1 ? .85 : 1.1) * 4. * f0 * (1. - f0), s = h11(id * 9. + gi + fk * 41.);
            float on = litNow(h11(s * 91. + 3.)) * uGlow;
            vec2 q = vec2(gf - sw * (uStyle == 1 ? .2 : .6), p.y - ly);
            if (uStyle == 1) {
                q.y += .13; float r = length(q);
                vec3 c = mix(warm, neon(int(s * 3.99), p.x), .25);
                col += c * on * (2.0 * S(r - .085) + .16 * exp(-r * 3.2) + .05 * exp(-r * .9));
            } else {
                vec2 sz = vec2(.44, .54) * (1. - .15 * fk); q.y += sz.y + .16; q.x += q.y * sw * .4;
                vec2 e = q / sz; float r = length(e), z = sqrt(max(0., 1. - r * r));
                vec3 c = neon(int(s * 3.99), p.x);
                float rib = .80 + .20 * abs(cos(asin(clamp(e.y, -1., 1.)) * 7.));
                vec3 lc = c * (.30 + 1.05 * z * z) * mix(1., rib, clamp(1.4 - px * 14., 0., 1.)) + vec3(1., .75, .45) * .8 * pow(z, 5.);
                float a = S((r - 1.) * sz.x);
                col = mix(col, lc * on + c * .04, a);
                col = mix(col, vec3(.03), S(bx(q - vec2(0., sz.y * .98), vec2(.15, .05))) + S(bx(q + vec2(0., sz.y * .98), vec2(.13, .05))));
                col = mix(col, c * .5 * on, S(bx(q + vec2(0., sz.y * 1.34), vec2(.018, .20))));
                col += c * on * (.14 * exp(-max(r - 1., 0.) * sz.x * 2.4) + .05 * exp(-max(r - 1., 0.) * sz.x * .7)) * (1. - a);
            }
        }
    }
    // ---- the market's flowers before the shops, bunch by bunch in their buckets
    if (uStyle == 1 && p.y < H + 1.9) {
        for (int k = 0; k < 2; k++) {
            float fk = float(k), w = 1.02, xx = p.x + 200. + fk * .5, id = floor(xx / w), f = (xx / w - id - .5) * w;
            float s = h11(id * 3.3 + fk * 17.);
            if (vn(vec2(id * .23 + fk, 3.)) < .50) continue;
            float y0 = H - .04 - .0 * fk, hb = .46 + .10 * s;
            vec2 q = vec2(f, p.y - y0);
            float bk = S(max(abs(q.x) - .20 - .07 * q.y / hb, max(-q.y, q.y - hb)));
            vec3 Lf = warm * .50 * uLit * uGlow + mix(low, top, .5) * .5 + lights(p, vec2(0)) * .3;
            col = mix(col, vec3(.10, .11, .13) * Lf * (.5 + 1.2 * smoothstep(.25, -.1, abs(q.x + .08))), bk);
            vec3 fc = neon(int(s * 3.99), p.x);
            float cl = length((q - vec2(0., hb + .30)) * vec2(1., 1.12)) - .40;
            float lf = S(cl - .03 - .06 * vn(q * 14. + s * 9.));
            col = mix(col, vec3(.05, .13, .06) * Lf * (.5 + vn(q * 12. + s)), lf);
            vec2 g = q * 6.2 + s * 13., gi = floor(g); float best = 9.; vec2 bi = gi, bd = vec2(0);
            for (int a = -1; a < 2; a++) for (int b = -1; b < 2; b++) { vec2 c = gi + vec2(a, b); vec2 o = c + .5 + (vec2(h21(c + 1.), h21(c + 5.)) - .5) * .7 - g; float d2 = length(o); if (d2 < best) { best = d2; bi = c; bd = o; } }
            vec2 ctr = (bi + .5 - s * 13.) / 6.2 - vec2(0., hb + .32);
            if (length(ctr) < .40) {
                float an = atan(bd.y, bd.x), pt = .40 + .08 * cos(an * 5. + h21(bi) * 6.);
                float a = S((best - pt) / 6.2);
                vec3 pc = mix(fc, mix(fc.gbr, vec3(1., .85, .75), .5), .5 * step(.7, h21(bi + 3.)));
                col = mix(col, pc * Lf * (1.35 - 1.3 * best) + vec3(.3, .22, .05) * Lf * step(best, .11), a);
            }
        }
    }
    // ---- those who go by under their umbrellas
    for (int i = 0; i < 7; i++) {
        float fi = float(i), dir = h11(fi * 3.7 + 1.) < .5 ? -1. : 1., sp = .28 + .22 * h11(fi * 1.3 + 2.);
        float x = mod(fi * 8.9 + 4. * h11(fi * 7.9) + dir * sp * uTime, 62.) - 31.;
        vec2 q = p - vec2(x, H - .42 - .10 * h11(fi + 9.));
        if (abs(q.x) > 1.3 || q.y > 3.8 || q.y < -.1) continue;
        q.x *= dir;                                                  // walking to +x
        float ph = uTime * sp * 5.2 + fi * 2., a = sin(ph) * .42, b = -a;
        float lift1 = max(cos(ph), 0.) * .10, lift2 = max(-cos(ph), 0.) * .10;
        vec2 hip = vec2(0., 1.22 + .02 * cos(ph * 2.));
        vec2 f1 = vec2(sin(a) * 1.0, .10 + lift1), f2 = vec2(sin(b) * 1.0, .10 + lift2);
        vec2 k1 = mix(hip, f1, .52) + vec2(.07, 0.), k2 = mix(hip, f2, .52) + vec2(.07, 0.);
        float legs = min(min(sg(q, hip, k1), sg(q, k1, f1)), min(sg(q, hip, k2), sg(q, k2, f2))) - .068;
        legs = min(legs, min(sg(q, f1, f1 + vec2(.13, -.03)), sg(q, f2, f2 + vec2(.13, -.03))) - .055);
        float t = clamp((q.y - .95) / 1.15, 0., 1.);
        float coat = max(abs(q.x - .02 * t) - mix(.27, .17, t), max(.92 - q.y, q.y - 2.08)) - .05;
        float head = length((q - vec2(.05, 2.34)) * vec2(1.08, .95)) - .145;
        float bd = min(min(legs, coat), min(head, sg(q, vec2(.02, 2.1), vec2(.03, 2.2)) - .06));
        bd = min(bd, min(sg(q, vec2(.05, 1.92), vec2(.26, 1.62)), sg(q, vec2(.26, 1.62), vec2(.24, 1.86))) - .062);
        float stick = sg(q, vec2(.25, 1.75), vec2(.17, 3.05)) - .016;
        vec2 o = q - vec2(.19, 2.66); o = vec2(o.x + .07 * o.y, o.y - .07 * o.x);
        float R = .98, ax = clamp(o.x / R, -1., 1.), rib = asin(ax) * 4.;
        float ed = .075 * abs(cos(rib + 1.5708));
        float dome = max(length(o * vec2(1., 1.72)) - R, -(o.y - .075 + ed));
        float tip = sg(q, vec2(.155, 3.2), vec2(.145, 3.36)) - .018;
        vec3 uc = neon(int(mod(fi, 4.)), p.x);
        vec3 Lp = lights(vec2(x, H + 3.), vec2(0)) * .55 + warm * .55 * uLit * uGlow;
        vec3 am = mix(low, top, .5);
        vec3 cb = vec3(.030, .030, .042) * (am + Lp) * 1.4 + (warm * .07 * uGlow * uLit) * smoothstep(-.055, .0, bd);
        col = mix(col, cb, S(min(bd, stick)));
        float hgt = clamp(o.y / .55, 0., 1.);
        vec3 cu = uc * (am * (.35 + .8 * hgt) + Lp * .40) * .95 + uc * warm * .28 * uGlow * uLit * (1. - hgt);
        float seam = abs(fract(rib / 3.14159 + .5) - .5) * 3.14159;                // the ribs' seams, each gore round between them
        cu *= .74 + .34 * smoothstep(0., .9, seam);
        cu += (am * .55 + Lp * .22) * smoothstep(-.13, -.02, length(o * vec2(1., 1.72)) - R) * smoothstep(.10, .35, o.y);
        col = mix(col, cu, S(min(dome, tip)));
    }
    // ---- the air at the foot of the street, full of the rain's spray and of its lights
    col += (mist * .9 + warm * .10 * uLit * uGlow) * .13 * exp(-(p.y - H) * .55);
    col = mix(col, mist, (uStyle == 2 ? .16 : .07) * exp(-abs(p.y - H - 1.) * .12));
)"
R"(    frag = vec4(max(col, 0.), 1.);
}
)";

inline const char* BLUR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uStep;
void main() {
    vec3 c = vec3(0); float W = 0.;
    for (int i = -6; i <= 6; i++) { float w = exp(-float(i * i) / 14.); c += min(textureLod(uTex, vUv + uStep * float(i), 0.).rgb, vec3(4.)) * w; W += w; }
    frag = vec4(c / W, 1.);
}
)";

inline const char* TONE = R"(
uniform float uExpo;
vec3 tone(vec3 c) { c *= uExpo; c = c * (1. + c * .12) / (1. + c * .74); c = pow(clamp(c, 0., 1.), vec3(1. / 2.2)); return mix(c, c * c * (3. - 2. * c), .35); }
)";

inline const char* PICTURE_FS = R"(
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex, uGlowT, uWide;
uniform vec4 uCam;               // focal, horizon, the eye's height, the well shown
uniform float uRainT, uRain, uFlood, uStorm, uUnitPx, uSat;
uniform vec4 uColL, uColR;
uniform vec4 uText[8]; uniform int uTexts;
uniform vec2 uWave;               // a ring on the water from the well's foot: its age, its strength
uniform vec3 uPanel, uBridge; uniform float uBridgeK, uDim;
float inside(vec4 r, vec2 b, float s) { vec2 d = max(r.xy - b, b - r.zw); return 1. - smoothstep(-s, s, max(d.x, d.y)); }
// the rings the drops make: the slope of the water there (one a cell at a time)
vec2 rings(vec2 p, float cell, float t, float dens, out float spark) {
    vec2 s = vec2(0); spark = 0.;
    vec2 g = p / cell, i0 = floor(g) - 1. + step(.5, fract(g));
    for (int k = 0; k < 4; k++) {
        vec2 i = i0 + vec2(k & 1, k >> 1);
        float h = h21(i + 17.3), ph = t * (.8 + .5 * h) + h * 7., c = floor(ph), a = fract(ph);
        if (h21(i * 1.7 + c * 3.1) > dens) continue;
        vec2 o = i + .5 + (vec2(h21(i + c + 1.1), h21(i + c + 5.7)) - .5) * .8, d = (g - o) * cell;
        float r = length(d) + 1e-4, R = a * cell * .55, w = .016 + .022 * a, x = (r - R) / w;
        float am = exp(-x * x) * (1. - a) * (1. - a) * smoothstep(0., .05, a);
        s += d / r * x * am;
        spark += exp(-r * r * 2600.) * smoothstep(.16, 0., a);
    }
    return s;
}
vec3 street(vec2 b) { vec2 u = (b - uView.xy) / uView.zw * .5 + .5; return textureLod(uTex, clamp(u, .001, .999), 0.).rgb; }
vec3 wide(sampler2D t, vec2 b) { vec2 u = (b - uView.xy) / uView.zw * .5 + .5; return textureLod(t, clamp(u, .001, .999), 0.).rgb; }
void main() {
    vec2 b = uView.xy + (vUv * 2. - 1.) * uView.zw;
    float edge = H - .42;                       // the pavement before the shops, then the street
    vec2 bu = vec2(b.x, b.y < H ? 2. * H - b.y : b.y);
    vec3 c, w = wide(uWide, bu), g = wide(uGlowT, bu);
    if (b.y >= H) c = street(b);
    else {
        float dp = H - b.y, Z = uCam.x * uCam.z / (uCam.y - b.y), X = b.x * Z / uCam.x;
        vec2 P = vec2(X, Z);
        float fw = Z * Z / (uCam.x * uCam.z) / uUnitPx;                                   // a pixel's length on the ground
        float pn = vn(P * vec2(.75, .55) + 3.) * .6 + vn(P * vec2(1.9, 1.3) + 11.) * .4;
        float pud = smoothstep(.40, .56, pn + .06 * uRain + .24 * uFlood);
        float gr = mix(vn(P * 46.), .5, clamp(fw * 14., 0., 1.)), gr2 = mix(vn(P * 41. + 9.), .5, clamp(fw * 14., 0., 1.));
        float walk = step(b.y, edge) < .5 ? 1. : 0.;
        float s1, s2;
        vec2 rs = rings(P, .46, uRainT * 1.7, .12 + .80 * uRain, s1) + .8 * rings(P * 1. + 31.7, .27, uRainT * 2.1, .10 + .80 * uRain, s2);
        float nr = clamp(1.25 - fw * 16., 0., 1.);
        vec2 sw = vec2(vn(P * 2.1 + uTime * .22) - .5, vn(P * vec2(1.6, 3.1) - uTime * .17 + 7.) - .5);
        vec2 sl = rs * nr * mix(.55, 1., pud) * .34 + sw * mix(.20, .30, pud) + (vec2(gr, gr2) - .5) * .9 * (1. - pud);
        if (uWave.x < 2.) {
            vec2 o = P - vec2(0., 7.6); float d = length(o) + 1e-3, x = d - .6 - 4.6 * uWave.x;
            sl += o / d * cos(x * 9.) * exp(-x * x * 5.) * exp(-uWave.x * 1.9) * uWave.y * .85;
        }
        // the mirror: true at the houses' foot, reaching up to the signs as it comes to us, long and trembling
        float up = dp + .30 * dp * dp, q = .25 + dp * .34;
        float rough = mix(1.15, .34, pud) * (.25 + dp * .30);
        vec3 r = vec3(0); float W = 0.; float j = h21(gl_FragCoord.xy) - .5;
        for (int i = 0; i < 12; i++) {
            float t = (float(i) + .5 + j * .8) / 6. - 1., k = exp(-t * t * 1.4);
            vec2 m = vec2(b.x + sl.x * q * .55 + sin(float(i) * 2.4 + 1.) * rough * .07, max(H + .02, H + up + sl.y * q * 1.5 + t * rough * 1.5));
            r += street(m) * k; W += k;
        }
        r /= W;
        vec3 rw = wide(uGlowT, vec2(b.x + sl.x * q * .5, H + up)) ;                      // what the rough stone spreads of it
        float F = mix(.55, 1.0, pud) * mix(1., 1.12, uFlood);
        vec3 lit = wide(uWide, vec2(b.x, H + 2.5));
        vec3 alb = vec3(.050, .050, .056) * (.5 + 1. * gr) * (1. - .5 * pud);
        // the signs' light drawn long down the wet stone
        vec3 lg = vec3(0);
        for (int i = 0; i < 6; i++) lg += wide(uGlowT, vec2(b.x + sl.x * (.5 + dp * .16) * (.7 + .2 * float(i)), H + 4.2 + float(i) * 1.55 + sl.y * 1.2));
        lg = max(lg / 6. - .035, 0.) * smoothstep(.2, 2.2, dp);
        c = alb * (lit * 1.6 + pal(1, b.x) * .4) + r * F + rw * mix(.20, .06, pud) + lg * mix(.75, 1.25, pud) * (1. + .5 * uFlood);
        // the pavement: its slabs, the kerb and the gutter full of water
        float kb = smoothstep(.05, .0, abs(b.y - edge)); 
        if (walk > .5) { float jt = smoothstep(.035, .0, abs(fract(b.x * .55 + (H - b.y) * b.x * .02) - .5) * 1.8); c = c * (.82 - .3 * jt) + lit * .035; }
        c = mix(c, c * .35, kb); c += (lit * .10) * smoothstep(.045, .0, abs(b.y - edge + .06));
        c += (r + rw + lit * .3) * (max(rs.y, 0.) * .55 + (s1 + s2) * .9) * nr * (.4 + .6 * uRain);
        // the spray raised by the rain
        c += (pal(6, b.x) * .5 + lit * .5) * (.05 + .20 * uRain) * exp(-dp * 1.1);
        c *= 1. - .22 * smoothstep(1.5, 4.6, dp);
    }
    c += g * .07 + w * .16;
    // the lens; the columns of the HUD calmer
    float v = max(inside(uColL, b, 1.7), inside(uColR, b, 1.7)) * uCam.w;
    c = mix(c, w * .6 + g * .3, v * .50) * (1. - .34 * v);
    for (int i = 0; i < uTexts; i++) c *= 1. - .52 * inside(uText[i], b, .9);
    vec2 q = (vUv - .5) * vec2(1., .85);
    c *= 1. - .42 * smoothstep(.34, .78, length(q));
    float l = dot(c, vec3(.2126, .7152, .0722));
    c = max(mix(vec3(l), c, uSat), 0.);
    c = tone(c);
    c += (h21(gl_FragCoord.xy + fract(uTime)) - .5) / 220.;
    c = mix(c, uBridge, uBridgeK) * (1. - uDim);
    frag = vec4(c, 1.);
}
)";

// The well's glass: dark slate, a faint grid, a breath of the street's light behind it.
inline const char* WELL_FS = R"(
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWide;
uniform float uUnitPx, uAlpha, uRainT, uRain;
uniform vec3 uPanel;
void main() {
    vec2 b = uView.xy + (vUv * 2. - 1.) * uView.zw;
    vec2 d = abs(b) - vec2(5., 10.);
    float o = max(d.x, d.y);
    float a = clamp(.5 - o * uUnitPx, 0., 1.);
    float sh = smoothstep(.9, 0., o) * .30 * (1. - a);                  // its shade on the street
    vec3 w = textureLod(uWide, vUv, 0.).rgb;
    float gy = (b.y + 10.) / 20.;
    vec3 c = uPanel * mix(.75, 1.25, gy) + pow(w, vec3(1. / 2.2)) * .035;
    vec2 g = abs(fract(b) - .5);
    float grid = smoothstep(.5 - 1.3 / uUnitPx, .5 - .2 / uUnitPx, max(g.x, g.y)) * step(max(abs(b.x) - 4.98, abs(b.y) - 9.98), 0.);
    c += vec3(.55, .62, .80) * .050 * grid;
    c += pow(w, vec3(1. / 2.2)) * .05 * exp(-(5. - abs(b.x)) * 2.2);
    a *= .965;
    frag = vec4(c * a, a + sh) * uAlpha;
}
)";

// The rain: a volume of drops between the street and us, each a streak as long as it falls while the shutter is open, lit
// by the lights it falls through.
inline const char* RAIN_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
uniform vec4 uView, uCam;
uniform vec2 uRes, uWind;
uniform float uFall, uAmt, uLen, uVis, uGust, uRainT, uGain;
uniform vec4 uColL, uColR, uWellR;
uniform vec4 uText[8]; uniform int uTexts;
uniform sampler2D uGlowT, uWide;
out vec2 vP; flat out vec3 vI; flat out vec3 vL;
uint hs(uint x) { x ^= x >> 16u; x *= 0x7feb352du; x ^= x >> 15u; x *= 0x846ca68bu; x ^= x >> 16u; return x; }
float inside(vec4 r, vec2 b, float s) { vec2 d = max(r.xy - b, b - r.zw); return 1. - smoothstep(-s, s, max(d.x, d.y)); }
void main() {
    uint id = uint(gl_InstanceID), a = hs(id * 5u + 1u), b2 = hs(id * 7u + 3u);
    vec4 h = vec4(float(a & 4095u), float((a >> 12u) & 4095u), float(hs(a) & 4095u), float((hs(a) >> 12u) & 4095u)) / 4096.;
    vec4 k = vec4(float(b2 & 4095u), float((b2 >> 12u) & 4095u), float(hs(b2) & 4095u), float((hs(b2) >> 12u) & 4095u)) / 4096.;
    gl_Position = vec4(2., 2., 0., 1.); vP = vec2(0); vI = vec3(0); vL = vec3(0);
    float z = 1.7 + 11.8 * pow(h.z, .72), F = uCam.x;
    float X = uView.z * z / F * 1.12, top = uCam.z + (uView.y + uView.w - uCam.y) * z / F + .4;
    float y = mod(h.y * 40. - uFall * (.90 + .20 * k.x), top);
    float x = (h.x * 2. - 1.) * X;
    float sheet = .5 + .5 * sin(x / X * 3.1 + z * .5 - uRainT * .8) * sin(z * .7 + x * .25 + uRainT * .43 + 1.);
    float amt = uAmt * mix(1., .30 + 1.4 * sheet, uGust);
    float on = smoothstep(0., .06, amt - k.w * .999);
    if (on <= 0.) return;
    x += uWind.x * (y - uCam.z);
    vec2 c = vec2(x, y - uCam.z) * F / z + vec2(0., uCam.y);
    float pxU = uRes.y / (2. * uView.w), S = F / z * pxU, unit = uRes.y / 1080.;
    float rad = .0021 * (.6 + .9 * k.y) * S, len = uLen * (.75 + .5 * k.z) * S;
    float soft = smoothstep(3.1, 1.7, z);
    rad += soft * 1.5 * unit;
    float minR = .55 * unit, cover = min(1., rad / minR);
    rad = max(rad, minR);
    vec2 dir = normalize(vec2(uWind.x, 1.));
    vec2 cp = ((c - uView.xy) / uView.zw * .5 + .5) * uRes;
    vec2 q = aCorner * vec2(rad + 1., rad + 1. + len * .5);
    vec2 p = cp + dir * (q.y + len * .5) + vec2(dir.y, -dir.x) * q.x;
    vec2 u = clamp((cp + dir * len * .5) / uRes, .002, .998);
    u.y = max(u.y, (-6.0 - uView.y) / uView.w * .5 + .5);     // (over the ground: the light of the houses' foot)
    vec3 g = textureLod(uGlowT, u, 0.).rgb, w = textureLod(uWide, u, 0.).rgb;
    vL = (g * .7 + w * 1.5) * uGain;
    float al = 1. - .72 * max(inside(uColL, c, .7), inside(uColR, c, .7));
    for (int i = 0; i < uTexts; i++) al *= 1. - .85 * inside(uText[i], c, .6);
    al *= 1. - inside(uWellR, c, .05);
    vI = vec3(rad, len, al * on * cover * uVis * exp(-z * .05) * (.45 + .55 * k.z) * (1. - .62 * soft));
    vP = q;
    gl_Position = vec4(p / uRes * 2. - 1., 0., 1.);
}
)";
inline const char* RAIN_FS = R"(
in vec2 vP; flat in vec3 vI; flat in vec3 vL;
out vec4 frag;
void main() {
    float r = vI.x, L = vI.y, t = vP.y / max(L * .5 + r, 1e-3);
    float d = length(vec2(vP.x, vP.y - clamp(vP.y, -L * .5, L * .5)));
    float a = clamp(r + .5 - d, 0., 1.) * vI.z * mix(.22, 1., .5 - .5 * t);
    if (a <= 0.) discard;
    frag = vec4(tone(vL) * a, 0.);
}
)";

// The rain in the board's plane, that falls on the stack: the same streaks, stepped by the game.
inline const char* STREAK_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 aSeg;    // head, tail (pixels, from the top)
layout(location = 2) in vec4 aK;      // half width, alpha, -, -
uniform vec4 uView;
uniform vec2 uRes;
uniform float uGain;
uniform sampler2D uGlowT, uWide;
out vec2 vP; flat out vec3 vI; flat out vec3 vL;
void main() {
    vec2 a = vec2(aSeg.x, uRes.y - aSeg.y), b = vec2(aSeg.z, uRes.y - aSeg.w), d = b - a;
    float len = length(d); vec2 dir = d / max(len, 1e-3);
    vec2 q = aCorner * vec2(aK.x + 1., aK.x + 1. + len * .5);
    vec2 p = .5 * (a + b) + dir * q.y + vec2(dir.y, -dir.x) * q.x;
    vec2 u = clamp(.5 * (a + b) / uRes, .002, .998);
    u.y = max(u.y, (-6.0 - uView.y) / uView.w * .5 + .5);
    vL = (textureLod(uGlowT, u, 0.).rgb * .5 + textureLod(uWide, u, 0.).rgb * 1.7 + .03) * uGain;
    vI = vec3(aK.x, len, aK.y); vP = q;
    gl_Position = vec4(p / uRes * 2. - 1., 0., 1.);
}
)";

// Instanced shapes in pixels (top-left origin): a rounded box (or its outline), a disc / ellipse, a capsule
// segment whose alpha fades toward its tail (a rain streak).
inline const char* SHAPE_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;   // -1..1
layout(location = 1) in vec4 aGeom;     // box / disc: center, half sizes; segment: head x, y, tail x, y
layout(location = 2) in vec4 aCol;      // sRGB, straight alpha
layout(location = 3) in vec4 aKind;     // kind (0 box, 1 disc, 2 segment), radius / width, outline, tail alpha (disc: soft)
uniform vec2 uRes;
out vec2 vPix;
flat out vec4 vGeom, vCol, vKind;
void main() {
    vec2 p;
    if (aKind.x > 1.5) {
        vec2 a = aGeom.xy, b = aGeom.zw;
        vec2 c = 0.5 * (a + b);
        vec2 d = b - a;
        float L = max(length(d), 0.001);
        vec2 u = d / L, n = vec2(-u.y, u.x);
        float w = aKind.y + 1.5;
        p = c + u * aCorner.x * (0.5 * L + w) + n * aCorner.y * w;
    } else {
        float b = max(aGeom.z, aGeom.w) + 1.5;
        p = aGeom.xy + aCorner * vec2(aGeom.z + 1.5, aGeom.w + 1.5);
    }
    vPix = p;
    vGeom = aGeom; vCol = aCol; vKind = aKind;
    gl_Position = vec4(p.x / uRes.x * 2.0 - 1.0, 1.0 - p.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
inline const char* SHAPE_FS = R"(#version 330 core
in vec2 vPix;
flat in vec4 vGeom, vCol, vKind;
out vec4 frag;
void main() {
    float dist, a = vCol.a;
    if (vKind.x < 0.5) {
        vec2 h = vGeom.zw;
        float r = min(vKind.y, min(h.x, h.y));
        vec2 q = abs(vPix - vGeom.xy) - h + r;
        dist = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
        if (vKind.z > 0.0) dist = abs(dist + vKind.z * 0.5) - vKind.z * 0.5;
    } else if (vKind.x < 1.5) {
        vec2 q = (vPix - vGeom.xy) / vGeom.zw;
        float l = length(q);
        dist = (l - 1.0) * min(vGeom.z, vGeom.w);
        if (vKind.z > 0.0) dist = abs((l - 1.0) / max(length(q / vGeom.zw) / max(l, 1e-3), 1e-5)) - vKind.z * 0.5; // a ring
        a *= mix(1.0, smoothstep(1.0, 0.0, l), vKind.w); // soft: a glow
    } else {
        vec2 pa = vPix - vGeom.xy, ba = vGeom.zw - vGeom.xy;
        float t = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-4), 0.0, 1.0);
        dist = length(pa - ba * t) - vKind.y * 0.5;
        a *= mix(1.0, vKind.w, t);
    }
    float cov = clamp(0.5 - dist, 0.0, 1.0);
    a *= cov;
    frag = vec4(vCol.rgb * a, a);
}
)";

// The sugar. On the board a piece is one block of it, pressed in cubes: its outline round, its cubes marked by a faint
// groove; out of it, a cube turning in the air (marched), then melting on the street into a pool of its color.
inline const char* SUGAR_VS = R"(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 aGeom;   // centre (pixels, from the top), half size
layout(location = 2) in vec4 aCol;    // sRGB, alpha
layout(location = 3) in vec4 aP;      // seed, wet, plain, angle
layout(location = 4) in vec4 aE;      // a cell: the neighbours of its piece (8 bits), the ghost (1), -, -; a cube: -, -, melt, -
layout(location = 5) in vec4 aF;      // kind: 1 a cell, 3 a cube, 4 a pool; a cube's light; -, -
uniform vec2 uRes;
uniform vec4 uView;
uniform sampler2D uWide;
out vec2 vQ; flat out vec4 vGeom, vCol, vP, vE, vF; flat out vec3 vL, vR, vS;
void main() {
    float e = aF.x > 3.5 ? 1.15 : aF.x > 2.5 ? 2.0 : 1. + 1. / aGeom.z;
    vec2 q = aCorner * e; vQ = q;
    vec2 p = aGeom.xy + vec2(q.x, -q.y) * (aF.x > 2.5 && aF.x < 3.5 ? vec2(max(aGeom.z, aGeom.w)) : aGeom.zw);
    vGeom = aGeom; vCol = aCol; vP = aP; vE = aE; vF = aF;
    // the street's light at each side of it
    vec2 u = vec2(aGeom.x / uRes.x, 1. - aGeom.y / uRes.y);
    u.y = max(u.y, (-5.0 - uView.y) / uView.w * .5 + .5);
    if (aF.x < 1.5) { vL = textureLod(uWide, vec2(.5 - 7.5 / uView.z * .5, u.y), 0.).rgb; vR = textureLod(uWide, vec2(.5 + 7.5 / uView.z * .5, u.y), 0.).rgb; }
    else { vL = textureLod(uWide, u - vec2(.05, 0.), 0.).rgb; vR = textureLod(uWide, u + vec2(.05, 0.), 0.).rgb; }
    vS = textureLod(uWide, vec2(u.x, .9), 0.).rgb;
    gl_Position = vec4(p.x / uRes.x * 2. - 1., 1. - p.y / uRes.y * 2., 0., 1.);
}
)";
inline const char* SUGAR_FS = R"(#version 330 core
in vec2 vQ; flat in vec4 vGeom, vCol, vP, vE, vF; flat in vec3 vL, vR, vS;
out vec4 frag;
uniform float uTime, uPlain;      // uPlain: the bridge, the plain tone
uniform vec4 uView; uniform float uUnitPx; uniform vec2 uRes;
float h11(float p) { p = fract(p * .1031); p *= p + 33.33; p *= p + p; return fract(p); }
float h21(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float vn(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f);
    return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y);
}
float vn3(vec3 p) { return mix(vn(p.xy + floor(p.z) * 37.1), vn(p.xy + floor(p.z) * 37.1 + 37.1), smoothstep(0., 1., fract(p.z))); }
// the crystals: each a small facet with its own turn
vec4 crystals(vec2 p) {
    vec2 i = floor(p), f = p - i; float b = 9.; vec2 bi = i;
    for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) {
        vec2 c = vec2(x, y), o = c + .15 + .7 * vec2(h21(i + c + 1.7), h21(i + c + 8.3)) - f;
        float d = dot(o, o); if (d < b) { b = d; bi = i + c; }
    }
    return vec4(vec2(h21(bi + 3.1), h21(bi + 6.9)) * 2. - 1., h21(bi + 12.7), b);
}
vec3 lin(vec3 c) { return pow(c, vec3(2.2)); }
// n: its face, cr: the crystal here, thin: near an edge (the light comes through), wet, up: how high on it
vec3 sugar(vec3 base, vec3 n, vec4 cr, float thin, float wet, float up, float grain) {
    vec3 N = normalize(n + vec3(cr.xy, 0.) * mix(.42, .10, wet) * grain);
    vec3 key = normalize(vec3(-.30, .80, .62));
    float d = max(dot(N, key), 0.), wrap = max(dot(n, key) * .6 + .4, 0.);
    vec3 b2 = base * base;                                    // deeper: the light that went through more of it
    vec3 deep = mix(base, b2 * 1.25, .42 * wet + .10);
    vec3 c = deep * (.30 + .58 * wrap + .30 * d);
    c += mix(base, b2, .35) * thin * (.10 + .30 * up);        // the light in it, at its thin edges
    // the street on its sides
    vec3 l = vL * max(dot(N, normalize(vec3(-1., .05, .35))), 0.) + vR * max(dot(N, normalize(vec3(1., .05, .35))), 0.);
    c += l * (base * .9 + .10) * .75;
    // frost, dry; a skin of water, wet
    float frost = (1. - wet) * grain;
    c = mix(c, c * .84 + (vec3(.10) + base * .10) * (.6 + .8 * d), frost * .85);
    c *= 1. + (cr.z - .5) * .20 * grain * (1. - .5 * wet);
    vec3 hv = normalize(key + vec3(0., 0., 1.));
    float sp = pow(max(dot(N, hv), 0.), mix(26., 90., wet));
    c += vec3(1., .98, .95) * sp * mix(.10, .55, wet);
    c += step(.955, cr.z) * smoothstep(.10, .0, cr.w) * (.22 + .5 * d) * grain * (1. - .6 * wet);   // a facet that glints
    return c;
}
float bit(float m, float k) { return mod(floor(m / k), 2.); }
float rb(vec2 p, vec4 r, float e) { vec2 c = .5 * (r.xy + r.zw), h = .5 * (r.zw - r.xy) - e, d = abs(p - c) - h; return length(max(d, 0.)) + min(max(d.x, d.y), 0.) - e; }
float shape(vec2 p, float m) {
    const float G = .035, E = .17;
    float l = bit(m, 1.) > .5 ? 1.5 : .5 - G, r = bit(m, 2.) > .5 ? 1.5 : .5 - G, d = bit(m, 4.) > .5 ? 1.5 : .5 - G, u = bit(m, 8.) > .5 ? 1.5 : .5 - G;
    float a = min(rb(p, vec4(-l, -.5 + G, r, .5 - G), E), rb(p, vec4(-.5 + G, -d, .5 - G, u), E));
    if (bit(m, 1.) * bit(m, 4.) * bit(m, 16.) > .5) a = min(a, rb(p, vec4(-1.5, -1.5, r, u), E));
    if (bit(m, 2.) * bit(m, 4.) * bit(m, 32.) > .5) a = min(a, rb(p, vec4(-l, -1.5, 1.5, u), E));
    if (bit(m, 1.) * bit(m, 8.) * bit(m, 64.) > .5) a = min(a, rb(p, vec4(-1.5, -d, r, 1.5), E));
    if (bit(m, 2.) * bit(m, 8.) * bit(m, 128.) > .5) a = min(a, rb(p, vec4(-l, -d, 1.5, 1.5), E));
    return a;
}
vec3 B; float RR, ML, SD;
vec3 rotz(vec3 p, float c, float s) { return vec3(c * p.x + s * p.y, -s * p.x + c * p.y, p.z); }
float box3(vec3 p) {
    vec3 d = abs(p) - B + RR;
    float k = length(max(d, 0.)) + min(max(d.x, max(d.y, d.z)), 0.) - RR;
    return k + ML * (.09 * (vn3(p * 2.2 + SD) - .5) + .05 * (vn3(p * 7. + SD) - .5));
}
)" DROP_TURN_GLSL R"(void main() {
    vec3 base = lin(vCol.rgb);
    float s = vP.x, wet = clamp(vP.y, 0., 1.);
    if (vF.x < 2.5) {
        // ---- a cell of a piece
        float size = vGeom.z * 2., px = 1. / size;
        vec2 p = vQ * .5;
        float d = shape(p, vE.x), a = clamp(.5 - d / px, 0., 1.);
        if (vE.y > .5) { // the ghost: its outline
            float l = clamp(.5 - (abs(d + .024) - .020) / px, 0., 1.) * vCol.a;
            frag = vec4(vCol.rgb * (l + .10 * a * vCol.a), l + .10 * a * vCol.a);
            return;
        }
        if (a <= 0.) discard;
        // (the drop: another syrup soaking down through it)
        base = lin(turned(vCol.rgb, vF.z, clamp(.5 - p.y + .5 * (vn(vec2(p.x * 7. + s, p.y * 3.)) - .5), 0., 1.), .25));
        vec2 e = vec2(.012, 0.);
        vec2 g = vec2(shape(p + e, vE.x) - shape(p - e, vE.x), shape(p + e.yx, vE.x) - shape(p - e.yx, vE.x)) / (2. * e.x);
        float bv = smoothstep(-.135, -.0, d);
        // the groove between its cubes
        vec2 q = .5 - abs(p); vec2 on = vec2(p.x < 0. ? bit(vE.x, 1.) : bit(vE.x, 2.), p.y < 0. ? bit(vE.x, 4.) : bit(vE.x, 8.));
        vec2 gv = exp(-q * q / .0011) * on * smoothstep(0., .10, -d);
        vec3 n = normalize(vec3(g * bv * 1.25 + vec2(sign(p.x), sign(p.y)) * gv * .50 + p * .10 , 1.));
        float grain = clamp(size / 26. - .25, 0., 1.);
        vec4 cr = crystals((p + .5) * 11.5 + s * 17.);
        // wet from above: the water comes down through it, a tide line at its edge
        float w = smoothstep(-.10, .16, wet * 1.5 - (.5 - p.y) - .20 * vn(vec2(p.x * 4. + s, p.y * 2.)));
        w = .30 * mix(w, wet, .3) * (1. - vP.z);
        vec3 c = sugar(base, n, cr, bv, w, .5 + p.y, grain);
        c *= 1. - .30 * max(gv.x, gv.y);
        c *= mix(.95, 1.03, p.y + .5);
        if (vP.z < .5) {
            for (int i = 0; i < 3; i++) { // beads of water standing on it
                float fi = float(i);
                vec2 bc = vec2(h11(s + fi * 3.1) - .5, h11(s * 1.7 + fi * 5.7 + 1.) - .5) * .74;
                float br = (.030 + .030 * h11(s + fi * 9.1)) * smoothstep(.15 + .2 * fi, .5 + .2 * fi, wet);
                vec2 o = (p - bc) * vec2(1., .9); float l = length(o);
                if (br > .004 && l < br + px) {
                    float k = clamp(.5 - (l - br) / px, 0., 1.);
                    vec3 bd = c * mix(.62, 1.25, smoothstep(br, -br, o.y)) + base * .35 * smoothstep(0., -br, o.y);
                    bd += vec3(1.) * smoothstep(br * .42, .0, length(o - vec2(-.3, .38) * br)) * .9;
                    c = mix(c, bd, k * .9);
                }
            }
        }
        c = pow(clamp(c, 0., 1.), vec3(1. / 2.2));
        c = mix(c, vCol.rgb, uPlain);
        a *= vCol.a;
        frag = vec4(c * a, a);
        return;
    }
    if (vF.x > 3.5) {
        // ---- a pool of melted sugar on the water: thick in its middle, drawn out in threads at its edge
        vec2 w = vQ + (vec2(vn(vQ * vec2(1.7, 1.1) + s * 9. + uTime * .10), vn(vQ * vec2(2.1, 1.3) - s * 7. - uTime * .08)) - .5) * .55;
        float r = length(w), th = 1. - smoothstep(.15, 1., r);
        float thread = vn(vec2(w.x * 6. + s * 3., w.y * 9. + vn(w * 3. + s) * 4.));
        th *= mix(1., smoothstep(.25, .75, thread), smoothstep(.25, .9, r));
        vec3 L = vL + vR + vS;
        float edge = smoothstep(.62, .80, r) * smoothstep(1.0, .84, r) * smoothstep(.1, -.6, vQ.y);   // its nearer lip catches the light
        float shine = smoothstep(.35, .0, abs(w.y - .30 + .18 * w.x * w.x)) * smoothstep(.8, .3, abs(w.x));
        vec3 c = base * (.16 + .85 * L) * (.7 + .5 * th) + (L * .35 + .05) * (edge * .5 + shine * th * .55);
        c = pow(clamp(c, 0., 1.), vec3(1. / 2.2));
        float a = clamp(th * 1.15 + edge * .25, 0., 1.) * vCol.a * (1. - uPlain);
        frag = vec4(c * a, a);
        return;
    }
    // ---- a cube: seen from where we stand, turned, softening as it melts
    float M = max(vGeom.z, vGeom.w), melt = vE.z;
    B = vec3(vGeom.z, vGeom.w, vGeom.z) / M;
    RR = min(B.x, min(B.y, B.z)) * mix(.24, .98, smoothstep(.0, .7, melt));
    ML = smoothstep(0., .5, melt); SD = s;
    float ca = cos(vP.w), sa = sin(vP.w), yw = (h11(s + 3.) - .5) * .75, cy = cos(yw), sy = sin(yw);
    vec2 bc = vec2((vGeom.x - uRes.x * .5) / uUnitPx, (uRes.y * .5 - vGeom.y) / uUnitPx) + uView.xy;
    vec3 rd = normalize(vec3(bc.x * .030, min((bc.y - 2.5) * .034, 0.), -1.));
    vec3 ro = vec3(vQ * 1., 0.) - rd * 2.6;
    #define ROT(v) rotz(v, ca, sa)
    vec3 o = ROT(ro), r = ROT(rd);
    o = vec3(cy * o.x - sy * o.z, o.y, sy * o.x + cy * o.z); r = vec3(cy * r.x - sy * r.z, r.y, sy * r.x + cy * r.z);
    float t = 0., mn = 9.; bool hit = false;
    for (int i = 0; i < 30; i++) {
        float d = box3(o + r * t); mn = min(mn, d);
        if (d < .004) { hit = true; break; }
        t += d * .92; if (t > 5.) break;
    }
    float a = hit ? 1. : clamp(.7 - mn * M, 0., 1.) * step(mn * M, .7);
    if (a <= 0.) discard;
    vec3 p = o + r * t;
    vec2 e = vec2(.03, 0.);
    vec3 n = normalize(vec3(box3(p + e.xyy) - box3(p - e.xyy), box3(p + e.yxy) - box3(p - e.yxy), box3(p + e.yyx) - box3(p - e.yyx)));
    vec3 an = abs(n);
    vec2 uv = an.z > an.x && an.z > an.y ? p.xy : an.y > an.x ? p.xz : p.zy;
    vec3 nw = vec3(cy * n.x + sy * n.z, n.y, -sy * n.x + cy * n.z); nw = rotz(nw, ca, -sa);
    vec3 dd = B - abs(p); float ed = min(max(dd.x, dd.y), min(max(dd.y, dd.z), max(dd.x, dd.z)));
    float grain = clamp(M / 14. - .2, 0., 1.) * (1. - .85 * smoothstep(.05, .55, melt));
    vec4 cr = crystals(uv * 5.6 + s * 17.);
    vec3 c = sugar(base, nw, cr, smoothstep(.30, .0, ed), clamp(wet * .3 + melt * .25, 0., .55), .5 + .5 * nw.y, grain);
    c += vS * max(nw.y, 0.) * (base + .1) * .5;
    // melting: the frost gone, clear syrup, the light of the street through it, brightest at its thin edges
    float k = smoothstep(.02, .45, melt), fz = 1. - max(dot(nw, -rd), 0.);
    vec3 thr = vL * (.5 - .5 * nw.x) + vR * (.5 + .5 * nw.x) + vS * .5;
    vec3 syr = base * (.13 + .22 * max(nw.y, 0.)) + base * thr * (.55 + 1.5 * fz * fz) + base * base * .25 * (.5 - .5 * nw.y);
    vec3 hs = normalize(normalize(vec3(-.30, .80, .62)) - rd);
    syr += (vec3(.55) + thr * .5) * pow(max(dot(nw, hs), 0.), 60.) + (thr + .06) * pow(fz, 4.) * .45;
    c = mix(c, syr, k * .85);
    c *= vF.y;
    c = pow(clamp(c, 0., 1.), vec3(1. / 2.2));
    c = mix(c, vCol.rgb, uPlain);
    a *= vCol.a * (1. - .30 * k);
    frag = vec4(c * a, a);
}
)";

} // namespace rain_shaders
