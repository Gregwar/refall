// What the menu draws with OpenGL (menulook.hpp): the levels' little planets, the stars and the galaxy; and its
// colours.
#include <algorithm>
#include <cmath>

#include "menulook.hpp"
#include "layout.hpp"
#include "text.hpp"
#include "universes/registry.hpp"

namespace {
// eight colours that go together on the ground and cream, each with a planet's two of that hue
constexpr uint32_t PALETTE[9][3] = {{0xff5c5c, 0xe8584a, 0xf5a45c}, {0xff9142, 0xf0803a, 0x9a4c34}, {0xffcb47, 0xeba83a, 0x9c5a34}, {0x7ed957, 0x4fb562, 0x2a7f9e},
                                    {0x2fd6a6, 0x25b89c, 0x86d36a}, {0x45c4ff, 0x3798ee, 0x7ccf86}, {0xa27bff, 0x8a68ee, 0xd07ae0}, {0xff7ac2, 0xe562ac, 0x7f4fc8}, {0xfff3dc, 0xcf9f6c, 0xf1dcb4}};

// A planet's face, worked out once (the noise in it is dear): two smooth fields all round it, of which BODY_FS cuts the
// coasts, the bands, the cracks at the picture's own fineness, crisp at any size, as it turns. Longitude across, latitude up.
const char* FACE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 o;
uniform float uSeed;
float h3(vec3 p) { p = fract(p * vec3(0.1031, 0.1130, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float n3(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(h3(i), h3(i + vec3(1, 0, 0)), f.x), mix(h3(i + vec3(0, 1, 0)), h3(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(h3(i + vec3(0, 0, 1)), h3(i + vec3(1, 0, 1)), f.x), mix(h3(i + vec3(0, 1, 1)), h3(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float fb(vec3 p) { return n3(p) * 0.54 + n3(p * 2.03 + 7.1) * 0.28 + n3(p * 4.1 + 3.7) * 0.18; }
void main() {
    vec2 a = (vUv - 0.5) * vec2(6.2831853, 3.14159265);
    vec3 q = vec3(cos(a.y) * sin(a.x), sin(a.y), cos(a.y) * cos(a.x));
    float sd = uSeed, lat = q.y;
    vec3 at3 = q + sd * 0.37;
    vec2 f = vec2(0.0);
    int face = int(mod(sd + 0.5, 8.0));
    #define H(k) fract(sin(sd * 12.9898 + (k) * 78.233) * 43758.5453)
    if (face == 0) { // the bands, their edges carried along
        float y = lat + 0.055 * (fb(vec3(q.x * 2.2, lat * 7.0, q.z * 2.2) + sd) - 0.5);
        f.x = n3(vec3(y * 5.2 + sd, sd * 1.7, 0.5)) - 0.5;
    } else if (face == 1) { // the lands; the clouds
        f = vec2(fb(at3 * 1.55) - 0.515, fb(vec3(q.x * 1.3, lat * 4.6, q.z * 1.3) - sd) - 0.635);
    } else if (face == 2) { // the plains
        f.x = fb(at3 * 1.35) - 0.52;
    } else if (face == 3) { // the plains; the canyon's way
        f = vec2(fb(vec3(at3.x * 1.2, at3.y * 2.3, at3.z * 1.2)) - 0.5, n3(q * 6.0 + sd) - 0.5);
    } else if (face == 4) { // the clouds
        f.x = n3(vec3(q.x * 1.5, lat * 15.0, q.z * 1.5) + sd) - 0.775;
    } else if (face == 5) { // the deeps; the clouds, wound round their storms
        float cloud = fb(vec3(q.x * 1.5, lat * 5.0, q.z * 1.5) + sd) - 0.66;
        for (int i = 0; i < 3; i++) {
            float a = sd + float(i) * 2.1, y = i == 1 ? -0.42 : 0.38 - 0.16 * float(i), s = sqrt(1.0 - y * y);
            vec3 m = vec3(s * sin(a), y, s * cos(a)), u = normalize(vec3(m.z, 0.0, -m.x)), v = q - m;
            float r = length(v) / (0.42 + 0.12 * H(float(i) + 30.0)), w = atan(dot(v, cross(m, u)), dot(v, u));
            if (r < 1.0) cloud = max(cloud, (sin(w + r * 8.5 + 2.4 * n3(q * 4.5 + sd)) * 0.5 + 0.34 - 1.0 * r * r - 1.1 * abs(fb(q * 5.0 + sd) - 0.5) + 0.35 * smoothstep(0.26, 0.0, r) - 0.55 * n3(q * 9.0)) * 0.35);
        }
        f = vec2(0.47 - fb(at3 * 1.2), cloud);
    } else if (face == 6) { // the cracks; the crust
        f = vec2(n3(at3 * 1.9) * 0.72 + n3(at3 * 4.3 + 5.0) * 0.28 - 0.5, fb(at3 * 1.3 + 4.0) - 0.52);
    } else { // two sets of bands
        f = vec2(n3(vec3(lat * 11.0 + sd, 0.5, sd)), n3(vec3(lat * 4.0, sd, 0.5))) - 0.5;
    }
    o = vec4(clamp(f + 0.5, 0.0, 1.0), 0.0, 1.0);
}
)";

const char* BODY_VS = R"(#version 330 core
layout(location = 0) in vec2 aP;
layout(location = 1) in vec4 iA; // x, y, r, kind
layout(location = 2) in vec4 iB; // seed, lit, ringed, turn
layout(location = 3) in vec4 iC; // alpha, c1
layout(location = 4) in vec3 iD; // c2
layout(location = 5) in vec2 iE; // its tilt when ringed, the next one to beat
uniform vec2 uRes;
out vec2 vL;
flat out vec4 vA, vB, vC;
flat out vec3 vD;
flat out vec2 vE;
void main() {
    float m = iA.w < 0.5 ? iA.z + 1.5 : iA.w < 1.5 ? iA.z + 2.0 : iA.z * max(mix(1.16, 1.72, iB.z), 1.0 + 0.60 * iE.y) + 3.0;
    vL = aP * m;
    vA = iA; vB = iB; vC = iC; vD = iD; vE = iE;
    vec2 p = iA.xy + vL;
    gl_Position = vec4(p.x / uRes.x * 2.0 - 1.0, 1.0 - p.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
const char* BODY_FS = R"(#version 330 core
in vec2 vL;
flat in vec4 vA, vB, vC;
flat in vec3 vD;
flat in vec2 vE;
uniform float uPale;           // on the menu's light ground (1)
uniform sampler2DArray uFaces; // FACE_FS's, a level to a layer
// a colour as a cool dark grey, lighter or darker than `mid`'s as it is
vec3 grey(vec3 c, vec3 mid) { return clamp(0.40 + 0.55 * dot(c - mid, vec3(0.30, 0.59, 0.11)), 0.22, 0.62) * vec3(0.955, 0.935, 1.08); }
out vec4 o;
void main() {
    float R = vA.z, d = length(vL), alpha = vC.x;
    vec3 c1 = vC.yzw, c2 = vD;
    if (vA.w < 0.5) { // a star
        float a = clamp(R + 0.6 - d, 0.0, 1.0) * alpha;
        o = vec4(c1 * a, a);
    } else if (vA.w < 1.5) { // a ball, a soft light on it from the top left
        vec2 l = vL / R;
        float cv = clamp(R - d + 0.5, 0.0, 1.0), z = sqrt(max(0.0, 1.0 - dot(l, l)));
        float ln = dot(vec3(l.x, -l.y, z), vec3(-0.50, 0.62, 0.60));
        vec3 c = c1 * mix(vec3(0.40, 0.31, 0.72), vec3(1.0), smoothstep(-0.30, 0.80, ln));
        c = mix(c, vec3(1.0, 0.953, 0.863), 0.20 * smoothstep(0.72, 1.0, ln));
        o = vec4(c * cv * alpha, cv * alpha);
    } else { // a little planet: its face, its ring, how far its level has gone
        vec2 l = vL / R;
        float sd = vB.x, lit = vB.y, next = vE.y, px = 1.0 / R;
        #define H(k) fract(sin(sd * 12.9898 + (k) * 78.233) * 43758.5453)
        #define EDGE(x) smoothstep(-0.7, 0.7, (x) / max(fwidth(x), 1e-5))
        const vec3 WARM = vec3(1.0, 0.953, 0.863), NIGHT = vec3(0.130, 0.098, 0.335);
        float tilt = vB.z > 0.5 ? vE.x : (H(1.0) < 0.5 ? -1.0 : 1.0) * (0.14 + 0.36 * H(2.0)), ct = cos(tilt), st = sin(tilt);
        vec2 e = vec2(l.x * ct + l.y * st, l.y * ct - l.x * st); // (its own upright)
        float z = sqrt(max(0.0, 1.0 - dot(l, l))), cover = clamp(R - d + 0.5, 0.0, 1.0);
        float cr = cos(vB.w), sr = sin(vB.w);
        // from the picture to the ground under it: seen from a little above, turned about its axis (all it wears bends with it)
        #define GROUND(v, o) { vec3 g_ = vec3((v).x, (v).y * 0.940 + (v).z * 0.341, (v).z * 0.940 - (v).y * 0.341); o = vec3(g_.x * cr + g_.z * sr, g_.y, g_.z * cr - g_.x * sr); }
        vec3 q, sun, sunUp = vec3(-0.60 * ct - 0.60 * st, 0.60 * ct - 0.60 * st, 0.529);
        GROUND(vec3(e.x, -e.y, z), q)
        GROUND(sunUp, sun)
        float lat = q.y, day = 0.0;
        vec3 deep = mix(c1, vec3(0.20, 0.10, 0.46), 0.50), pale = mix(c1, WARM, 0.52), c = c1;
        int face = int(mod(sd + 0.5, 8.0));
        bool plain = sd < 0.0;      // (nothing on it: a sphere)
        if (!plain && d < R + 2.0) { // (nothing of it outside)
            vec2 f = textureLod(uFaces, vec3(atan(q.x, q.z) / 6.2831853 + 0.5, asin(clamp(lat, -1.0, 1.0)) / 3.14159265 + 0.5, mod(floor((sd + 0.5) / 8.0), float(textureSize(uFaces, 0).z))), 0.0).rg - 0.5;
            if (face == 0) { // a gas giant: bands of all widths, their edges carried along, a storm drawn out in one
                c = mix(c, c2, EDGE(f.x - 0.06));
                c = mix(c, pale, EDGE(f.x - 0.20));
                c = mix(c, deep, EDGE(-0.16 - f.x));
                vec3 w = (q - normalize(vec3(sin(sd), -0.36, cos(sd)))) * vec3(1.0, 2.7, 1.0);
                float eye = length(w);
                c = mix(c, pale, EDGE(0.46 - eye));
                c = mix(c, deep, EDGE(0.36 - eye));
                c = mix(c, c2, EDGE(0.20 - eye));
            } else if (face == 1) { // seas and lands, their coasts cut by the limb, a little ice at the poles, clouds drawn out by the winds
                c = mix(c1, deep, 0.38);
                c = mix(c, c1, EDGE(f.x + 0.045));
                c = mix(c, c2, EDGE(f.x));
                c = mix(c, mix(c2, WARM, 0.34), EDGE(f.x - 0.10));
                c = mix(c, WARM, EDGE(abs(lat) - 0.915));
                c = mix(c, WARM, 0.88 * EDGE(f.y));
            } else if (face == 2) { // bare rock: dark plains, a few craters, their walls lit on one side and dark on the other
                c = mix(c, deep, 0.62 * EDGE(f.x));
                float r = 1.0, near = 9.0;
                vec3 v = vec3(9.0);
                for (int i = 0; i < 11; i++) { // (the nearest one)
                    float a = float(i) * 2.399 + sd, y = 0.80 - 0.16 * float(i), u = 0.10 + 0.22 * H(float(i) + 10.0) * H(float(i) + 20.0), s = sqrt(1.0 - y * y);
                    vec3 to = q - vec3(s * sin(a), y, s * cos(a));
                    float far = dot(to, to) / (u * u);
                    if (far < near) { near = far; v = to; r = u; }
                }
                float t = length(v), side = dot(v, sun) / r, fine = max(0.7 * length(fwidth(q)), 1e-5); // (its edges as fine as the ground is seen: `t` jumps from one to the next)
                #define CUT(x) smoothstep(-0.7, 0.7, (x) / fine)
                c = mix(c, pale, CUT(r * 1.17 - t) * smoothstep(0.1, -0.5, side));
                c = mix(c, mix(deep, vec3(0.20, 0.10, 0.46), 0.25), CUT(r - t));
                c = mix(c, mix(c1, deep, 0.42), CUT(r * 0.90 - length(v + sun * r * 0.26)) * CUT(r - t));
            } else if (face == 3) { // a desert: great worn plains, a long canyon, a small white pole
                c = mix(c, c2, EDGE(f.x - 0.05));
                c = mix(c, deep, 0.55 * EDGE(-0.07 - f.x));
                float a = atan(q.x, q.z), y = lat + 0.06 + 0.10 * sin(a * 2.0 + sd) + 0.05 * f.y;
                c = mix(c, deep, EDGE(0.030 * smoothstep(1.25, 0.2, abs(mod(a + sd, 6.2831853) - 3.14159265)) - abs(y)));
                c = mix(c, WARM, EDGE(lat - 0.935));
            } else if (face == 4) { // an ice giant: hardly banded, thin high clouds
                c = mix(c, pale, 0.40 * EDGE(0.20 - abs(lat - 0.30)));
                c = mix(c, deep, 0.42 * EDGE(-0.42 - lat));
                c = mix(c, deep, 0.55 * EDGE(lat - 0.80));
                c = mix(c, WARM, 0.80 * EDGE(f.x) * step(abs(lat - 0.05), 0.55));
            } else if (face == 5) { // all sea, its clouds wound round their storms
                c = mix(c1, deep, 0.45 * EDGE(f.x));
                c = mix(c, WARM, 0.92 * EDGE(f.y));
            } else if (face == 6) { // a dark crust, cracked over its fire
                float crack = abs(f.x);
                c = mix(c1, vec3(0.16, 0.08, 0.34), 0.62);
                c = mix(c, vec3(0.16, 0.08, 0.34), 0.35 * EDGE(f.y));
                c = mix(c, mix(c1, c2, 0.25), EDGE(0.034 - crack));
                c = mix(c, mix(c2, WARM, 0.45), EDGE(0.013 - crack));
                day = 0.8 * EDGE(0.034 - crack); // (it shines by itself)
            } else { // fine even bands, a darker pole
                c = mix(c, c2, 0.75 * EDGE(f.x - 0.05));
                c = mix(c, pale, 0.70 * EDGE(f.y - 0.12));
                c = mix(c, deep, 0.55 * EDGE(-0.20 - f.x));
                c = mix(c, deep, 0.60 * EDGE(lat - 0.86));
            }
        }
        // one sun for all: the day, its air, the night with its crescent of shade
        vec3 m = vec3(l.x, -l.y, z), L = normalize(vec3(-0.60, 0.60, 0.529));
        float ln = dot(m, L), light = smoothstep(-0.12, 0.40, ln);
        vec3 air = mix(c1, vec3(0.80, 0.92, 1.0), 0.55);
        vec3 bone = grey(c, c1);
        c = mix(c, WARM, 0.10 * smoothstep(0.75, 1.0, ln));
        c = mix(c, air, 0.60 * pow(1.0 - z, 2.4) * light * (plain || face == 2 || face == 6 ? 0.25 : 1.0));
        c *= mix(plain ? vec3(0.33, 0.29, 0.56) : vec3(0.22, 0.17, 0.46), vec3(1.0), max(light, day));
        if (plain) c *= mix(vec3(1.0), vec3(0.66, 0.63, 0.84), uPale * pow(1.0 - z, 1.6)); // (its edge, on the light ground)
        // not beaten yet: the same world in grey, a gold edge to the one to beat; its colours then come across it
        float w = max(0.075, 2.0 * px), shown = smoothstep(0.30, -0.30, dot(l, vec2(0.92, 0.39)) - (lit * 3.2 - 1.6));
        vec3 bare = mix(bone, vec3(0.93, 0.93, 1.0), 0.30 * pow(1.0 - z, 2.4) * light) * mix(vec3(0.24, 0.20, 0.42), vec3(1.0), light);
        bare = mix(bare, vec3(0.80, 0.79, 0.90), 0.48 * uPale);
        bare = mix(bare, mix(c1, vec3(1.0, 0.86, 0.48), 0.88), next * smoothstep(1.0 - w - px, 1.0 - w + px, length(l)));
        c = mix(bare, c, shown);
        vec4 back = vec4(0.0), front = vec4(0.0);
        if (vB.z > 0.5) {
            float qy = 0.20 + 0.16 * H(3.0), ro = 1.50 + 0.12 * H(4.0), ri = max(1.20, ro - 0.20 - 0.16 * H(5.0));
            vec2 k = vec2(e.x, e.y / qy);
            float r = length(k), w = max(fwidth(r), 1e-5);
            float a = smoothstep(-0.6, 0.6, (r - ri) / w) * smoothstep(-0.6, 0.6, (ro - r) / w);
            float mid = mix(ri, ro, 0.62);
            vec3 rc = mix(mix(c2, WARM, 0.30), mix(c1, WARM, 0.72), smoothstep(-0.6, 0.6, (r - mid) / w));
            // the planet's shadow over its far side
            vec2 al = normalize(vec2(0.62, -0.78));
            float sh = smoothstep(1.08, 0.92, abs(dot(k, vec2(al.y, -al.x)))) * smoothstep(0.0, 0.3, dot(k, al));
            vec3 shade = mix(vec3(1.0), vec3(0.34, 0.26, 0.62), sh);
            float f = step(0.0, e.y);
            vec4 full = vec4(mix(grey(rc, mix(c1, WARM, 0.55)), rc, shown) * shade, 1.0) * a;
            front = full * f;
            back = full * (1.0 - f);
            // its shadow on the planet
            float rs = length(vec2(e.x, (e.y - 0.13) / qy));
            c *= mix(vec3(1.0), vec3(0.50, 0.39, 0.76), shown * smoothstep(-0.12, 0.12, rs - ri) * smoothstep(-0.12, 0.12, ro - rs) * step(0.0, e.y - 0.13));
        }
        o = back;
        o = mix(o, vec4(c, 1.0), cover);
        o = o * (1.0 - front.a) + front;
        float off = max(d - R, 0.0) / R;
        // (its air; the light round the next one to beat)
        float side = smoothstep(-1.0, 0.85, dot(l / max(length(l), 1e-3), vec2(-0.707, -0.707)));
        o.rgb += (1.0 - uPale) * air * 0.34 * lit * side * exp(-off / 0.045) * (1.0 - o.a);
        float halo = next * 0.80 * exp(-off / 0.18) * smoothstep(0.58, 0.25, off) * (1.0 - o.a);
        o += vec4(vec3(1.0, 0.80, 0.46), uPale) * vec4(vec3(mix(1.0, 0.95, uPale)), 1.0) * halo;
        o *= alpha;
    }
}
)";

// The galaxy: a spiral that is itself again once turned and grown (log r goes with the angle), so that the camera can go
// along the arm with the cursor and the picture never changes: the level chosen always at the same place, as large, the
// way ahead winding into the heart, the way done going out past the edge. Three sheets one over the other, each with its
// soft shadow on the one below, the lowest sliding slower.
const char* GALAXY_FS = R"(#version 330 core
out vec4 o;
uniform vec2 uC, uFar;           // the heart, pixels from the top left; where the arms go fainter
uniform float uH, uR, uSquash;   // the frame's height, the chosen level's distance to the heart, how much the disc leans away
uniform float uPale;             // 0 on the dark ground, 1 on the light one
uniform float uTight, uAt, uSlide, uHeart, uShow, uLoud; // how fast it winds in, the chosen level's angle, the lowest sheet's turn, the heart's radius, the show, the music
void main() {
    vec2 p = vec2(gl_FragCoord.x, uH - gl_FragCoord.y) - uC;
    p.y /= uSquash;
    float r = length(p) / uR, l = log(max(r, 1e-4));
    float a = atan(p.y, p.x) - uAt - l / uTight; // 0 on the way's arm, pi on the other
    float g = uShow, f = max(fwidth(l) * 2.4 / uTight, 1e-4);
    vec2 q = p + vec2(-0.030, -0.046) * length(p); // (toward the light)
    float ls = log(max(length(q) / uR, 1e-4)), as = atan(q.y, q.x) - uAt - ls / uTight, back = uSlide;
    float w3 = cos(a * 2.0 + back), w1 = cos(a * 2.0), s1 = cos(as * 2.0);
    vec4 c = vec4(0.0); // (over the ground, whose stars show between the arms)
    #define OVER(col, a) c = mix(c, vec4(col, 1.0), a)
    vec3 SH = mix(vec3(0.006, 0.004, 0.020), vec3(0.70, 0.68, 0.87), uPale), A1 = mix(vec3(0.046, 0.035, 0.122), vec3(0.885, 0.875, 0.965), uPale);
    vec3 A2 = mix(vec3(0.078, 0.058, 0.200), vec3(0.835, 0.815, 0.950), uPale), A3 = mix(vec3(0.030, 0.023, 0.078), vec3(0.925, 0.920, 0.975), uPale);
    float far = 1.0 - 0.80 * smoothstep(uFar.x, uFar.y, r * uR); // (fainter past the way, where words may stand)
    float t3 = smoothstep(-f, f, w3 - mix(1.05, 0.10, g));
    OVER(A3, t3 * far);
    float t1 = smoothstep(-f, f, w1 - mix(1.05, 0.02, g)), t2 = smoothstep(-f, f, w1 - mix(1.05, 0.66, g));
    OVER(SH, 0.50 * g * far * smoothstep(-0.55, 0.45, s1 - 0.02) * (1.0 - t1));
    OVER(A1 * (1.0 + 0.14 * (w1 - 0.35)), t1 * far);
    OVER(SH, 0.34 * g * far * smoothstep(-0.42, 0.30, s1 - 0.66) * t1 * (1.0 - t2));
    OVER(A2 * (1.0 + 0.07 * (w1 - 0.8) / 0.2), t2 * far);
    // the heart: three balls one in the other, a gentle light round them
    vec2 e = p / uHeart;
    float h = length(e) * 0.150, px = fwidth(h), k = g * (1.0 + 0.05 * uLoud), lit = clamp(dot(e, vec2(-0.55, -0.70)), -1.0, 1.0);
    OVER(vec3(1.0, 0.80, 0.70), 0.7 * uPale * g * exp(-max(h - 0.10, 0.0) / 0.105));
    c.rgb += vec3(1.0, 0.50, 0.42) * (1.0 - uPale) * g * (0.20 + 0.06 * uLoud) * exp(-max(h - 0.10, 0.0) / 0.105);
    OVER(vec3(0.400, 0.275, 0.750) * (1.0 + 0.16 * lit), smoothstep(px, -px, h - 0.150 * k));
    OVER(vec3(1.0, 0.569, 0.290) * (1.0 + 0.14 * lit), smoothstep(px, -px, h - 0.098 * k));
    OVER(mix(vec3(1.0, 0.878, 0.541), vec3(1.0, 0.96, 0.82), smoothstep(0.052, 0.0, h)), smoothstep(px, -px, h - 0.052 * k));
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))); // (no steps in the shades)
    o = vec4(max(c.rgb + (n - 0.5) / 255.0, 0.0), c.a);
}
)";

} // namespace

MenuLook::~MenuLook() {
    for (GLuint q : {bodyP_, faceP_, logoP_, galaxyP_, nebulaP_}) if (q) glDeleteProgram(q);
    for (GLuint q : {quad_, inst_}) if (q) glDeleteBuffers(1, &q);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    for (GLuint q : {nebulaTex_, facesTex_}) if (q) glDeleteTextures(1, &q);
    if (facesFbo_) glDeleteFramebuffers(1, &facesFbo_);
}

void MenuLook::make() {
    if (bodyP_) return;
    p.beginCustom();
    bodyP_ = ugl::program(BODY_VS, BODY_FS, "menu planets");
    faceP_ = ugl::program(ugl::FULLSCREEN_VS, FACE_FS, "menu planets' faces");
    galaxyP_ = ugl::program(ugl::FULLSCREEN_VS, GALAXY_FS, "menu galaxy");
    const float Q[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    glGenBuffers(1, &quad_);
    glGenBuffers(1, &inst_);
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, quad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(Q), Q, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, (void*)0);
    glBindBuffer(GL_ARRAY_BUFFER, inst_);
    static const GLint SIZE[5] = {4, 4, 4, 3, 2};
    size_t at = 0;
    for (GLuint i = 0; i < 5; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, SIZE[i], GL_FLOAT, GL_FALSE, sizeof(Body), (void*)(sizeof(float) * at));
        glVertexAttribDivisor(1 + i, 1);
        at += (size_t)SIZE[i];
    }
    p.endCustom();
}

// ---- discs

void MenuLook::body(const Body& b) {
    const float r = b.r * 2.1f;
    if (b.alpha <= 0.f || b.r <= 0.f || b.x + r < 0 || b.y + r < 0 || b.x - r > across() || b.y - r > VH * U) return;
    bodies_.push_back(b);
}

void MenuLook::flush() {
    if (bodies_.empty()) return;
    make();
    p.beginCustom();
    glUseProgram(bodyP_);
    ugl::set2f(bodyP_, "uRes", std::round(across()), std::round(VH * U));
    ugl::set1f(bodyP_, "uPale", pale_ ? menuLight : 0.f);
    ugl::set1i(bodyP_, "uFaces", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, facesTex_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, inst_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(bodies_.size() * sizeof(Body)), bodies_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)bodies_.size());
    bodies_.clear();
    p.endCustom();
}

MenuLook::PlanetBody MenuLook::PlanetBody::of(int i) {
    PlanetBody b;
    b.ringed = (i * 7 + 3) % 9 < 2;
    b.mooned = !b.ringed && (i * 5 + 2) % 7 == 0;
    b.tilt = (i * 13 % 8 < 4 ? -1.f : 1.f) * (0.16f + 0.05f * (float)(i * 11 % 9));
    b.size = b.ringed ? 0.90f : b.mooned ? 0.94f : 1.f;
    return b;
}

int MenuLook::faceSeed(int i) {
    // (a face that goes with it: bands with a ring, seas, rocks and ice with a moon; two alike never side by side)
    static const int FACES[8] = {1, 0, 6, 3, 5, 2, 4, 7};
    return i * 8 + (PlanetBody::of(i).ringed ? (i % 4 < 2 ? 7 : 0) : FACES[(i * 3 + i / 8) % 8]);
}

// The levels' faces, a layer to each: `i`'s now, if it isn't there yet.
void MenuLook::face(int i) {
    if (facesTex_ && faces_[(size_t)i % faces_.size()] == i) return;
    make();
    p.beginCustom();
    glActiveTexture(GL_TEXTURE0);
    if (!facesTex_ || (std::max(n(), facesFor_) > (int)faces_.size() && faces_.size() < 256)) { // (256: what every GPU can hold)
        faces_.assign((size_t)std::clamp(std::max({n(), facesFor_, i + 1}), 64, 256), -1);
        if (!facesTex_) glGenTextures(1, &facesTex_);
        if (!facesFbo_) glGenFramebuffers(1, &facesFbo_);
        glBindTexture(GL_TEXTURE_2D_ARRAY, facesTex_);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGB10_A2, FACE_W, FACE_W / 2, (GLsizei)faces_.size(), 0, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, nullptr);
        for (GLenum e : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D_ARRAY, e, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    const int at = i % (int)faces_.size();
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, facesFbo_);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, facesTex_, 0, at);
    glViewport(0, 0, FACE_W, FACE_W / 2);
    glDisable(GL_BLEND);
    glUseProgram(faceP_);
    ugl::set1f(faceP_, "uSeed", (float)faceSeed(i));
    ugl::drawFullscreen();
    faces_[(size_t)at] = i;
    p.endCustom();
}

// A level's planet: its face, its ring and its moon go by its number, so that it never changes.
void MenuLook::planet(int i, Col own, float x, float y, float r, float lit, float alpha, float next) {
    const bool bare = plain(own); // (a white one: nothing on it nor round it)
    const PlanetBody b = bare ? PlanetBody{} : PlanetBody::of(i);
    r *= b.size;
    if (!bare) face(i);
    const Col base = worldOf(own, 0), pair = worldOf(own, 1), mc = mixc(hex(0xa9a6c2), hex(0xd9d3ea), lit);
    const float turn = v.t * 0.10f * (i % 2 ? 1.f : -1.f) + (float)i * 1.7f, th = v.t * 0.25f + (float)i * 2.f;
    const Body moon{x + PlanetBody::MOON_WAY * r * std::cos(th), y - 0.30f * r * std::cos(th) + 0.36f * r * std::sin(th), PlanetBody::MOON * r, BALL, 0, 1, 0, 0, alpha,
                    {mc.r, mc.g, mc.b}, {mc.r, mc.g, mc.b}, 0, 0};
    if (b.mooned && std::sin(th) < 0.f) body(moon); // (gone behind)
    body({x, y, r, PLANET, bare ? -1.f : (float)faceSeed(i), lit, b.ringed ? 1.f : 0.f, turn, alpha, {base.r, base.g, base.b}, {pair.r, pair.g, pair.b}, b.tilt, next});
    if (b.mooned && std::sin(th) >= 0.f) body(moon);
}

void MenuLook::levelPlanet(int w, int h, int level, const std::string& universe, float x, float y, float r, float lit, float alpha, float next, float later, bool last) {
    U = h > w ? Menu::uprightUnit((float)w, layout::areaH((float)h)) : std::min((float)w / 1920.f, (float)h / 1080.f);
    LEFT = 0.f;
    VW = (float)w / U;
    VH = (float)h / U;
    v.t = m.time_ + later;
    pale_ = false; // (over the debrief's black)
    planet(level, palette(universeCol(universeName(universe))), x, y, r, lit, alpha, next);
    if (last) flush();
}

void MenuLook::levelFaces(int levels) {
    facesFor_ = levels;
    for (int i = 0; i < std::min(levels, 256); i++) face(i);
}

void MenuLook::shadow(float x, float y, float r, float a) { p.circle(x, y, r * 0.72f, tone(0x04030c, std::min(1.f, a)), r * 0.75f); }

// ---- the stars: many small and far, a few near that go by faster

void MenuLook::stars() {
    if (stars_.empty()) {
        uint32_t s = 95028u;
        auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (float)(s >> 8) / 16777216.f; };
        for (int i = 0; i < 40; i++) { const float x = rnd(), y = rnd(); stars_.push_back({x, y}); }
    }
    const float dx = cam_.now.x / VW - 0.5f - 0.10f * drift_, dy = cam_.now.y / VH - 0.4f + 0.03f * drift_, on = there(Menu::CAMPAIGN), home = there(Menu::TITLE);
    const float page = std::max({there(Menu::VOYAGES), there(Menu::FREE), there(Menu::WORLDS), there(Menu::SLOTS), there(Menu::OPTIONS)});
    for (size_t i = 0; i < stars_.size(); i++) {
        const bool near = i % 4 == 0;
        const float d = near ? 0.16f : 0.045f;
        const auto wrap = [](float x) { return x - 1.2f * std::floor(x / 1.2f) - 0.1f; };
        const float x = wrap(stars_[i].x * 1.2f + dx * d * 1.2f) * (across() / U) - LEFT / U, y = wrap(stars_[i].y * 1.2f + dy * d * 1.2f) * VH;
        // (none under the words of the title and of the voyage, faint among the rows of the others)
        const bool words = on > 0.5f ? v.portrait ? y > TOP + 1090 || y < TOP + 180 : (x < 720 && y > 270 && y < 720) || (x < 1600 && y > 945)
                                     : v.portrait ? y > TOP + 0.24f * (BOT - TOP) + 270 : std::fabs(x - rest(Menu::TITLE).x) < 340 && y > 520;
        const float a = page > 0.5f ? 1.f - 0.75f * ss(0.5f, 1.f, page) * (y > 90 && (v.portrait || (x > 100 && x < 1500)) ? 1.f : 0.f) : words ? 1.f - ss(0.5f, 1.f, on > 0.5f ? on : home) : 1.f;
        const Col c = near ? tone(0xfff3dc) : tone(0x8d80e0);
        body({LEFT + x * U, y * U, (near ? 3.4f : 1.7f) * U, STAR, 0, 1, 0, 0, a, {c.r, c.g, c.b}, {c.r, c.g, c.b}, 0, 0});
    }
    flush();
}

// ---- the galaxy: `farFrom` .. `farTo` (pixels from its heart) where it goes fainter, `slide` the lowest sheet's turn

void MenuLook::galaxy(const Arm& a, float farFrom, float farTo, float slide, float show) {
    make();
    p.beginCustom();
    glUseProgram(galaxyP_);
    ugl::set2f(galaxyP_, "uC", LEFT + a.c.x * U, a.c.y * U);
    ugl::set1f(galaxyP_, "uH", std::round(VH * U));
    ugl::set1f(galaxyP_, "uR", a.r * U);
    ugl::set1f(galaxyP_, "uSquash", a.squash);
    ugl::set1f(galaxyP_, "uTight", a.tight);
    ugl::set1f(galaxyP_, "uAt", a.at);
    ugl::set1f(galaxyP_, "uHeart", a.heart * U);
    ugl::set2f(galaxyP_, "uFar", farFrom * U, farTo * U);
    ugl::set1f(galaxyP_, "uSlide", slide);
    ugl::set1f(galaxyP_, "uShow", show);
    ugl::set1f(galaxyP_, "uPale", menuLight);
    ugl::set1f(galaxyP_, "uLoud", loud);
    ugl::drawFullscreen();
    p.endCustom();
}

// ---- colours

Col MenuLook::universeCol(const std::string& name) {
    static const std::unordered_map<std::string, uint32_t> C = {
        {"PRISM", 0x8f7bff}, {"WATERCOLOR", 0xffb45e}, {"TOPOGRAPHY", 0x2f7fe0}, {"ORIGAMI", 0x3cc7a0}, {"SMOKE", 0xd8bf94}, {"NOTEPAD", 0x7ec8ff},
        {"LIGHTSOURCE", 0xff8a3c}, {"FRACTAL", 0xf0d770}, {"GARDEN", 0x4fd06a}, {"BRICKS", 0xff6a5a}, {"WHITE ROOM", 0x3fd6e6}, {"RISOGRAPH", 0xff7fb8},
        {"CITY", 0x3d6dff}, {"MANGA", 0xe8ecf5}, {"PINK VIBE", 0xff4fa3}, {"MIRROR", 0xb06bff}, {"ORBITAL STATION", 0xe8803c}, {"LIBRARY", 0x5ad0c0},
        {"NEON", 0xff3b2f}, {"POLAR NIGHT", 0x4df0a8}, {"ISLANDS", 0x2cc3f0}, {"SUMI", 0xe2573f}, {"FLUO", 0x9dff3a}, {"BRUTALIST", 0xd0905e},
        {"MEGACITY", 0xff2fa0}, {"PIXEL", 0x6fb8ff}, {"RUINS", 0x86bf6c}, {"RAINY WINDOW", 0x6a86e8}, {"LIMBO", 0xd5d8de}, {"GLACIER", 0x2fe0c0},
        {"DIORAMA", 0x5a74ff}, {"BIOME", 0x38c070}, {"ABYSS", 0x8a3cff}, {"DOCKS", 0xff5c6e}, {"HEAT", 0xff6a1a}, {"LASER SHOW", 0x23e07a},
        {"TILES", 0xe0a05a}, {"PLANKS", 0xf0c27a}, {"TERRARIUM", 0x8fcc5a}, {"GLOWING FOREST", 0xff9a2e}, {"GIANT TREE", 0x6ad81c}, {"RAIN", 0xff5fae},
        {"MARBLES", 0x3f8cff}, {"SONAR", 0xffa53a}, {"CELESTIAL OCEAN", 0xd24bff}, {"RECYCLE", 0x58d0a0}, {"BAUHAUS", 0xf2382a}, {"LOST PANDA", 0x4a5cff},
        {"CORAL REEF", 0xff7d66}, {"ARCHITECT", 0xb8d04a}, {"CRYSTAL CAVE", 0xff8030}, {"LANTERNS", 0xffc24a}, {"KINTSUGI", 0xe8b84a}, {"BLUEPRINT", 0x9db4ff},
        {"TIDE POOL", 0x9a6bff}, {"SWISS POSTER", 0xffcf3f}, {"MYCELIUM", 0x2a9be0}, {"VECTOR", 0x35c9ff}, {"SHADOW", 0xe6cfa0}, {"SKY WHALE", 0xff6f52},
        {"VANILLA", 0xffffff}};
    const std::string base = name.substr(0, name.find(':'));
    auto it = C.find(base);
    if (it != C.end()) return hex(it->second);
    uint32_t h = 2166136261u; // (another universe: a hue of its own from its name)
    for (char c : base) h = (h ^ (unsigned char)c) * 16777619u;
    return hex(PALETTE[h % 8u][0]);
}

std::string MenuLook::universeName(const std::string& spec) {
    int variant = 0;
    const int idx = spec.empty() ? -1 : universes::parse(spec, &variant);
    return idx >= 0 ? text::upper(universes::entry(idx).name) : spec.empty() ? "SURPRISE" : text::upper(spec);
}

Col MenuLook::palette(Col c) {
    if (plain(c)) return c;
    auto hue = [](Col q, float& h, float& s) {
        const float mx = std::max({q.r, q.g, q.b}), mn = std::min({q.r, q.g, q.b}), d = mx - mn;
        s = mx > 0.f ? d / mx : 0.f;
        h = d < 1e-4f ? 0.f : mx == q.r ? std::fmod((q.g - q.b) / d + 6.f, 6.f) : mx == q.g ? (q.b - q.r) / d + 2.f : (q.r - q.g) / d + 4.f;
    };
    float ch, cs, best = 1e9f;
    hue(c, ch, cs);
    if (cs < 0.14f) return hex(PALETTE[8][0]); // (the pale ones: cream)
    int at = 0;
    for (int i = 0; i < 8; i++) {
        float ph, ps;
        hue(hex(PALETTE[i][0]), ph, ps);
        if (const float d = std::fabs(std::remainder(ph - ch, 6.f)); d < best) { best = d; at = i; }
    }
    return hex(PALETTE[at][0]);
}

// A planet's own two colours, for one of them: deeper, a sea's and a land's, a ground's and a band's.
Col MenuLook::worldOf(Col c, int which) {
    for (const auto& q : PALETTE) {
        const Col a = hex(q[0]);
        if (std::fabs(a.r - c.r) + std::fabs(a.g - c.g) + std::fabs(a.b - c.b) < 0.02f) return hex(q[1 + which]);
    }
    return which ? lighten(c, 0.4f) : c;
}
