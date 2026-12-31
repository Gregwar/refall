#include "droptint.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "layout.hpp"
#include "ugl.hpp"

namespace {

// Each vertex reads its whole piece in the picture (nine places a cell): how light it is as a whole, and its color.
const char* VS = R"(#version 330 core
layout(location = 0) in vec4 aPos;   // board space; how much of the tint there is; just laid, + twice its type
layout(location = 1) in vec4 aOpen;  // how far each open side is (cells)
layout(location = 2) in vec4 aColor; // the tint (linear); half a cell's side here, + 1: its hue alone
layout(location = 3) in vec4 aCellA; // the piece's cells: their middles
layout(location = 4) in vec4 aCellB;
uniform mat3 uPlane;
uniform sampler2D uPic;
uniform sampler2D uOwn; // each type's color as its world draws it
uniform float uGlow; // 1: the light parts tell how light a piece is: a dark block drawn in bright lines is its lines
out vec4 vOpen;
out vec3 vColor;
out vec2 vMore;
flat out vec4 vRef;  // the piece's own color (linear), its light
flat out float vMode;
flat out float vFull; // how colorful it is by itself: a white block is not, whatever flies over it
float full(vec3 c) { float t = max(c.r, max(c.g, c.b)); return (t - min(c.r, min(c.g, c.b))) / max(t, 1e-3); }
flat out ivec2 vCell; // (its place in uOwn: the well's own color there)
vec3 at(vec2 p) {
    vec3 q = uPlane * vec3(p, 1.0);
    vec3 c = textureLod(uPic, q.xy / q.z * 0.5 + 0.5, 0.0).rgb;
    return c * c;
}
void main() {
    vOpen = aOpen; vColor = aColor.rgb; vMore = vec2(aPos.z, mod(aPos.w, 2.0)); vMode = floor(aColor.a);
    vCell = aColor.a > 1.99 ? ivec2(aCellA.zw + 0.5) : ivec2(clamp(floor(aCellA.x + 5.0), 0.0, 9.0), 1.0 + clamp(floor(10.0 - aCellA.y), 0.0, 19.0));
    float cell_ = 0.48 * fract(aColor.a); // (how far from a cell's middle it is read)
    if (vMode > 1.5) { // (a cleared row's: its type's)
        vec3 own = texelFetch(uOwn, ivec2(int(aCellA.x + 0.5), 0), 0).rgb;
        own *= own;
        vRef = vec4(own, dot(own, vec3(0.2126, 0.7152, 0.0722)));
        vFull = full(own);
        vec3 q2 = uPlane * vec3(aPos.xy, 1.0);
        gl_Position = vec4(q2.xy, 0.0, q2.z);
        return;
    }
    vec3 sum = vec3(0.0);
    float light = 0.0, all = 0.0;
    vec2 cell[4] = vec2[4](aCellA.xy, aCellA.zw, aCellB.xy, aCellB.zw);
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 9; k++) {
            vec3 c = at(cell[i] + cell_ * vec2(float(k % 3 - 1), float(k / 3 - 1)));
            float y = dot(c, vec3(0.2126, 0.7152, 0.0722)) + 0.002;
            sum += c; light += mix(y, y * y, uGlow); all += mix(1.0, y, uGlow);
        }
    vRef = vec4(sum / 36.0, light / all);
    vec4 mine = texelFetch(uOwn, ivec2(int(aPos.w * 0.5), 0), 0);
    vFull = min(full(vRef.rgb), mine.a > 0.5 ? full(mine.rgb * mine.rgb) : 1.0);
    vec3 q = uPlane * vec3(aPos.xy, 1.0);
    gl_Position = vec4(q.xy, 0.0, q.z);
}
)";
const char* FS = R"(#version 330 core
in vec4 vOpen;
in vec3 vColor;
in vec2 vMore;
flat in vec4 vRef;
flat in float vMode;
flat in float vFull;
flat in ivec2 vCell;
out vec4 frag;
uniform sampler2D uPic, uOwn;
uniform float uSeam, uLine, uSoft, uCalm, uShine, uHalo, uPaper, uClean;
uniform float uAlpha;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
void main() {
    vec3 s = texelFetch(uPic, ivec2(gl_FragCoord.xy), 0).rgb, c = s * s; // (a square for the screen's curve, both ways)
    float y = dot(c, LUMA), cover = vMore.x * uAlpha;
    vec3 k;
    if (vMode > 2.5) { // (the light round a block that shines: its own color's)
        vec2 o = max(uHalo - min(vOpen.xy, vOpen.zw), 0.0);
        float f = max(1.0 - length(o) / uHalo, 0.0);
        k = vRef.rgb / max(max(vRef.r, max(vRef.g, vRef.b)), 0.02);
        cover *= 0.30 * f * f;
    } else if (uShine > 0.5) {
        vec2 o = min(vOpen.xy, vOpen.zw);
        float d = min(o.x, o.y), px = max(fwidth(d), 1e-4), heart = smoothstep(0.0, 0.5, d); // (stronger inside than at its limits)
        k = max(mix(vec3(y), c, 1.3), 0.0) * (1.35 + 0.65 * heart);
        k = mix(k, vec3(1.0), 0.10 * heart * smoothstep(0.0, 0.3, y));
        float most = max(k.r, max(k.g, max(k.b, 1e-3)));
        k *= (most > 0.6 ? 0.6 + 0.4 * (1.0 - exp(-(most - 0.6) / 0.4)) : most) / most; // (never a flat white)
        cover *= clamp(d / px + 0.5, 0.0, 1.0);
        k = mix(k, vec3(1.0), 0.35 * vMore.y);
    } else if (vMode > 0.5 && vMode < 1.5) {
        // its hue alone (the ghost, a HOLD that waits): what has the piece's own color, at the light it has
        float hi = max(c.r, max(c.g, c.b)), lo = min(c.r, min(c.g, c.b)), top = max(vRef.r, max(vRef.g, vRef.b)), foot = min(vRef.r, min(vRef.g, vRef.b));
        vec3 one = (c - lo) / max(hi - lo, 1e-3), own = (vRef.rgb - foot) / max(top - foot, 1e-3);
        float sat = (hi - lo) / max(hi, 1e-3);
        cover *= smoothstep(0.06, 0.25, sat) * (1.0 - smoothstep(0.35, 0.8, length(one - own)));
        vec3 t = vColor / max(dot(vColor, LUMA), 1e-3) * y;
        float over = max(max(t.r, max(t.g, t.b)), 1.0);
        k = mix(vec3(y), t / over, min(1.0, sat * 1.4));
    } else {
        // as much darker or lighter than its piece as it was
        if (vMode > 1.5) { // (what is left of a cleared block: not the well showing where it was)
            vec4 g = texelFetch(uOwn, vCell, 0);
            if (g.a < 0.5) g = texelFetch(uOwn, ivec2(7, 0), 0);
            vec3 off = abs(s - g.rgb);
            cover *= smoothstep(0.04, 0.16, max(off.r, max(off.g, off.b)));
            vec3 h = c - y, w = vRef.rgb - vRef.a; // (its color, or a flash: a shade of the well is none)
            float n = length(w);
            if (n > 0.03) cover *= max(smoothstep(0.5, 0.8, dot(h, w) / max(length(h) * n, 1e-5)) * smoothstep(0.08, 0.3, length(h) / n), smoothstep(0.35, 0.6, y));
        }
        float ref = vRef.a + 0.012, r = (y + 0.012) / ref;
        if (uCalm > 0.5) r = mix(r, 0.94 + 0.08 * clamp(r - 0.5, 0.0, 1.5), smoothstep(0.12, 0.5, r));
        // (its lights: the same color as bright as it goes, white for a glint alone)
        float most = 1.0 / max(vColor.r, max(vColor.g, max(vColor.b, 1e-3)));
        k = vColor * min(r, most);
        if (uClean > 0.5 && r < 1.0) { // (in flats, a yellow's shade goes to orange, less far down: darker as it is, it would be an olive)
            float yellow = clamp(1.6 * (min(vColor.r, vColor.g) - vColor.b) / max(vColor.r, 1e-3), 0.0, 1.0) * step(vColor.g, 1.05 * vColor.r);
            float up = pow(r, 1.0 - 0.6 * yellow);
            k = vColor * up * vec3(1.0, pow(up, 0.45 * yellow), pow(up, 0.6 * yellow));
        }
        float glint = uCalm > 0.5 ? 0.0 : (y - vRef.a) / max(1.0 - vRef.a, 0.05);
        // (a glint has lost its block's color: a white block, or a colored one in full sun, is no glint and takes all of the tint)
        float hi = max(c.r, max(c.g, c.b));
        if (uPaper < 0.5) glint *= uSoft > 0.5 ? smoothstep(0.15, 0.4, vFull) : smoothstep(0.1, 0.35, vFull - (hi - min(c.r, min(c.g, c.b))) / max(hi, 1e-3));
        k = uSoft > 0.5 ? mix(vColor * min(r, 1.0), vec3(1.0), 0.8 * clamp(glint, 0.0, 1.0)) : mix(k, vec3(1.0), 0.9 * smoothstep(0.45, 1.0, glint));
        vec2 o = min(vOpen.xy, vOpen.zw);
        float d = min(o.x, o.y), px = max(fwidth(d), 1e-4);
        cover *= clamp(d / px + 0.5, 0.0, 1.0);
        // (a dark line at its limits: on the block, never on the well showing between cells drawn apart)
        vec4 g = texelFetch(uOwn, vCell, 0);
        if (g.a < 0.5) g = texelFetch(uOwn, ivec2(7, 0), 0);
        vec3 off = abs(s - g.rgb);
        k *= 1.0 - uSeam * smoothstep(0.08, 0.22, max(off.r, max(off.g, off.b))) * clamp((uLine - d) / px + 0.5, 0.0, 1.0);
        k = mix(k, vec3(1.0), 0.35 * vMore.y);
    }
    if (cover < 0.004) discard;
    frag = vec4(sqrt(clamp(k, 0.0, 1.0)), min(cover, 1.0));
}
)";

// The well once more, under the blocks: what has a piece's own color there, as much of it as there is, gets the tint's.
const char* KEY_VS = R"(#version 330 core
layout(location = 0) in vec4 aPos;
uniform mat3 uPlane;
out vec2 vP;
flat out float vShown; // (HOLD, NEXT: the sides their pieces show)
void main() {
    vP = aPos.xy; vShown = aPos.z;
    vec3 q = uPlane * vec3(aPos.xy, 1.0);
    gl_Position = vec4(q.xy, 0.0, q.z);
}
)";
const char* KEY_FS = R"(#version 330 core
in vec2 vP;
flat in float vShown;
out vec4 frag;
uniform sampler2D uPic, uOwn, uRamp;
uniform float uAlpha, uIn, uStep[7], uFlat[7]; // (uFlat: POSTER, a type's color)
uniform int uWay;
uniform vec2 uSlide[4]; // the rows cleared: how high, how much there is of them outside
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
float along(vec2 p) {
    if (uWay == 1 || uWay == 6) return smoothstep(-10.0, 0.5, p.y);
    if (uWay == 2) return smoothstep(-5.5, 5.5, p.x);
    if (uWay == 3) return smoothstep(-14.0, 3.0, p.y + 0.8 * p.x);
    if (uWay == 4) return smoothstep(0.5, 8.5, length(vec2(p.x, (p.y + 6.0) * 0.8)));
    return 0.0;
}
void main() {
    vec3 s = texelFetch(uPic, ivec2(gl_FragCoord.xy), 0).rgb, c = s * s, h = c - dot(c, LUMA);
    float size = length(h), best = 0.0;
    if (size < 0.012) discard;
    // the well's own color, where a piece has nearly the same: left as it is
    vec4 g = texelFetch(uOwn, ivec2(clamp(floor(vP.x + 5.0), 0.0, 9.0), 1.0 + clamp(floor(10.0 - vP.y), 0.0, 19.0)), 0);
    if (g.a < 0.5) g = texelFetch(uOwn, ivec2(7, 0), 0);
    vec3 gc = g.rgb * g.rgb, gh = gc - dot(gc, LUMA);
    float gn = length(gh), ground = g.a * smoothstep(0.004, 0.02, gn) * smoothstep(0.80, 0.93, dot(h, gh) / max(size * gn, 1e-5)) * (1.0 - smoothstep(1.8, 3.0, size / max(gn, 1e-4)));
    vec3 k = c;
    for (int i = 0; i < 7; i++) {
        vec4 o = texelFetch(uOwn, ivec2(i, 0), 0);
        vec3 own = o.rgb * o.rgb, w = own - dot(own, LUMA);
        float n = length(w), like = dot(h, w) / max(size * n, 1e-5) * step(0.5, o.a) * step(0.03, n);
        if (like <= best) continue;
        best = like;
        float a = min(size / n, 1.6); // (how much of it there is)
        vec3 t = texture(uRamp, vec2((uWay == 5 ? uFlat[i] : along(vP)) * 32.0 / 33.0 + 0.5 / 33.0, uStep[i])).rgb;
        k = max(c + a * (t * t - own), 0.0);
        // (what is of the tint's hue already, a block its world throws out in it, stays)
        vec3 th = t * t - dot(t * t, LUMA);
        k = mix(k, c, smoothstep(0.88, 0.96, dot(h, th) / max(size * length(th), 1e-5)));
        k = mix(c, k, smoothstep(0.8, 0.93, like) * (abs(vP.x) > 5.0 && vShown < 0.5 ? smoothstep(0.35, 0.6, a) : smoothstep(0.05, 0.2, a))); // (outside, a pale scenery is no block)
    }
    k = mix(k, c, ground);
    float out_ = 1.0;
    if (abs(vP.x) > 5.0 && vShown < 0.5) { // (a row sliding out: beside where it was)
        out_ = 0.0;
        for (int i = 0; i < 4; i++) out_ = max(out_, uSlide[i].y * smoothstep(1.7, 1.1, abs(vP.y - uSlide[i].x)));
        out_ *= smoothstep(17.0, 13.0, abs(vP.x));
    }
    float deep = max(min(5.0 - abs(vP.x), min(vP.y + 10.0, 10.0 - vP.y)), 0.0);
    frag = vec4(sqrt(clamp(k, 0.0, 1.0)), out_ * uAlpha * clamp((uIn * 5.6 - deep) / 0.6, 0.0, 1.0));
}
)";
// A type's own color, where a block of it is whole in the picture (the first row's seven pixels); then the well's, a pixel a cell, where
// it is empty (elsewhere what it was before: a block hides it).
const char* OWN_VS = R"(#version 330 core
layout(location = 0) in vec4 aPos;   // the pixel it goes to
layout(location = 3) in vec4 aCellA; // where it is read
uniform mat3 uPlane;
uniform sampler2D uPic;
flat out vec4 vC;
void main() {
    vec3 sum = vec3(0.0);
    for (int k = 0; k < 9; k++) {
        vec3 q = uPlane * vec3(aCellA.xy + aCellA.z * vec2(float(k % 3 - 1), float(k / 3 - 1)), 1.0);
        vec3 c = textureLod(uPic, q.xy / q.z * 0.5 + 0.5, 0.0).rgb;
        sum += c * c;
    }
    vC = vec4(sqrt(sum / 9.0), 1.0);
    gl_Position = vec4(aPos.xy, 0.0, 1.0);
}
)";
const char* OWN_FS = "#version 330 core\nflat in vec4 vC;\nout vec4 frag;\nvoid main() { frag = vC; }\n";
constexpr int OWN_W = Game::W, OWN_H = 1 + Game::H - Game::HIDDEN;
constexpr float GONE_S = 0.8f; // how long a cleared row's blocks may be seen going

constexpr int MAX_VERTS = (Game::H * Game::W * 2 + 8 + 16 + Game::W * 4) * 6;
constexpr float COME = 0.34f, GO = 0.33f; // seconds: from the frame to the middle; back, all at once
constexpr float DEEP = 5.f, SOFT = 0.6f;  // cells: from the frame to the middle; its front
constexpr float DOWN = 0.155f, UPWARD = 0.085f, EVEN = 0.11f; // the darkest piece, the lightest (OKLab lightness)
constexpr float SEAM = 0.045f, SPILL = 0.08f; // the line at a piece's limits; how far a glow is followed (cells)
constexpr float HALO = 0.7f;              // how far a block that shines lights what is round it (cells)
constexpr float FLASH = 0.16f;            // a piece just laid

struct Known { const char* world; DropTint::Look look; };
// Its own colors, a world's ("WORLD") or one of its variants' ("WORLD:VARIANT", looked for first).
const Known LOOKS[] = {
#include "droptint.inc"
};

// ---- OKLab: the steps are of lightness as the eye has it, a color as full on its way as at both ends.
vec3 okOf(const vec3& srgb) {
    const vec3 c = ugl::toLinear(srgb);
    const float l = std::cbrt(0.4122215f * c.x + 0.5363325f * c.y + 0.0514460f * c.z), m = std::cbrt(0.2119035f * c.x + 0.6806995f * c.y + 0.1073970f * c.z),
                s = std::cbrt(0.0883025f * c.x + 0.2817188f * c.y + 0.6299787f * c.z);
    return {0.2104543f * l + 0.7936178f * m - 0.0040720f * s, 1.9779985f * l - 2.4285922f * m + 0.4505937f * s, 0.0259040f * l + 0.7827718f * m - 0.8086758f * s};
}
vec3 linOf(const vec3& k) {
    float l = k.x + 0.3963378f * k.y + 0.2158038f * k.z, m = k.x - 0.1055613f * k.y - 0.0638542f * k.z, s = k.x - 0.0894842f * k.y - 1.2914855f * k.z;
    l *= l * l; m *= m * m; s *= s * s;
    return {4.0767417f * l - 3.3077116f * m + 0.2309699f * s, -1.2684380f * l + 2.6097574f * m - 0.3413194f * s, -0.0041961f * l - 0.7034186f * m + 1.7076147f * s};
}
// The screen's nearest: the same hue, the same lightness, less full.
vec3 shown(const vec3& k) {
    const auto out = [](const vec3& c) { return std::min({c.x, c.y, c.z}) < -0.001f || std::max({c.x, c.y, c.z}) > 1.001f; };
    vec3 c = linOf(k);
    if (out(c)) {
        float a = 0.f, b = 1.f;
        for (int i = 0; i < 9; i++) {
            const float m = 0.5f * (a + b);
            (out(linOf({k.x, k.y * m, k.z * m})) ? b : a) = m;
        }
        c = linOf({k.x, k.y * a, k.z * a});
    }
    return {saturate(c.x), saturate(c.y), saturate(c.z)};
}
float fullness(const vec3& k) { return std::hypot(k.y, k.z); }

// A type's step, -1 .. 1, where the piece touches nothing: I O T S Z J L
constexpr float TYPE[7] = {0.5f, 1.f, -0.5f, 0.75f, -1.f, -0.75f, 0.f};
float typeStep(int type) { return TYPE[std::clamp(type, 0, 6)]; }

} // namespace

DropTint::Look DropTint::look(const char* world, const char* variant, const vec3& ring, bool lightWell) {
    const size_t n = std::strlen(world);
    const auto slides = [&](Look l) {
        for (const char* w : {"BRICKS", "RECYCLE", "ORIGAMI", "LANTERNS"}) l.slides = l.slides || std::strcmp(w, world) == 0;
        for (const char* w : {"BIOME", "ARCHITECT", "VECTOR", "BRUTALIST"}) l.sides = l.sides || std::strcmp(w, world) == 0;
        for (const char* w : {"RISOGRAPH", "SUMI", "BAUHAUS"}) l.paper = l.paper || std::strcmp(w, world) == 0;
        return l;
    };
    const Known* all = nullptr;
    for (const Known& k : LOOKS) {
        if (std::strncmp(k.world, world, n) != 0) continue;
        if (k.world[n] == ':' && std::strcmp(k.world + n + 1, variant) == 0) return slides(k.look);
        if (k.world[n] == 0) all = &k;
    }
    if (all) return slides(all->look);
    // the hue of its rings, as full as the screen has it
    vec3 k = okOf(ring);
    const float c = std::max(fullness(k), 1e-3f), L = std::clamp(k.x, lightWell ? 0.55f : 0.62f, lightWell ? 0.68f : 0.74f);
    k = {L, k.y / c * 0.2f, k.z / c * 0.2f};
    Look l;
    l.a = ugl::toSrgb(shown(k));
    return slides(l);
}

DropTint::~DropTint() {
    if (tex_) glDeleteTextures(1, &tex_);
    if (own_) glDeleteTextures(1, &own_);
    if (rampTex_) glDeleteTextures(1, &rampTex_);
    if (ownFbo_) glDeleteFramebuffers(1, &ownFbo_);
}

void DropTint::init() {
    prog_ = ugl::program(VS, FS, "drop tint");
    if (!prog_) return;
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, MAX_VERTS * sizeof(Vert), nullptr, GL_DYNAMIC_DRAW);
    for (GLuint i = 0; i < 5; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(Vert), (const void*)(sizeof(float) * 4 * i));
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    verts_.reserve(MAX_VERTS);
    own2_.reserve(MAX_VERTS);
    sides_.reserve(16 * 6);
    keyProg_ = ugl::program(KEY_VS, KEY_FS, "drop tint, what is left");
    ownProg_ = ugl::program(OWN_VS, OWN_FS, "drop tint, own colors");
    const auto small = [](GLuint& t, int w, int h, GLint filter) {
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        for (const GLenum p : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, p, filter);
        for (const GLenum p : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, p, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    };
    small(own_, OWN_W, OWN_H, GL_NEAREST);
    small(rampTex_, ALONG, STEPS, GL_LINEAR);
    glGenFramebuffers(1, &ownFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, ownFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, own_, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    setLook(look_);
    // drawn once with the states of play, transparent: no driver builds it later
    room(1, 1);
    verts_.assign(3, Vert{});
    verts_[1].x = verts_[2].x = verts_[2].y = 1.f;
    const float m[9] = {1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f};
    glBindTexture(GL_TEXTURE_2D, tex_);
    readOwn(64, 64, m, Game());
    keyed(64, 64, m, Game(), 0.f);
    paint(64, 64, m, 0.f);
    verts_.clear();
    ownNew_ = true;
}

// The copy's texture, at the picture's size (made at the start and as the window changes, where the picture is not at hand).
void DropTint::room(int w, int h) {
    if (!prog_ || (tex_ && tw_ == w && th_ == h)) return;
    if (!tex_) glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    tw_ = w;
    th_ = h;
}

// =====================================================================================================
// The colors
// =====================================================================================================

float DropTint::tones(vec3 (&c)[2][7]) const {
    for (int i = 0; i < 7; i++) { c[0][i] = colorAt(typeStep(i), -5.f, -5.f); c[1][i] = colorAt(typeStep(i), 5.f, -5.f); }
    return shows() ? smoothstepf(0.f, 1.f, amp_) * play_ * in_ : 0.f;
}

void DropTint::setLook(const Look& l) {
    asked_ = l;
    resolve();
}

// The color this drop has drawn, and the ramp of it if it is not the one there.
void DropTint::resolve() {
    Look l = asked_;
    const bool stops = l.way == SCALE || (l.way == POSTER && l.others); // (`other`: more colors at once, not one a drop)
    if (l.others && !stops && pick_ % (l.others + 1)) l.a = asked_.other[pick_ % (l.others + 1) - 1];
    const auto same = [](const vec3& a, const vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    if (made_ && l.on == look_.on && l.way == look_.way && l.drawn == look_.drawn && l.others == look_.others && l.slides == look_.slides && l.sides == look_.sides && l.paper == look_.paper && l.seam == look_.seam && same(l.a, look_.a) && same(l.b, look_.b)) return;
    made_ = true;
    look_ = l;
    for (int j = 0; j < ALONG; j++) {
        float t = (float)j / (ALONG - 1);
        vec3 a = okOf(l.a), b = l.way == TINT ? a : okOf(l.b);
        if (stops) {
            const int i = std::min((int)(t * l.others), l.others - 1);
            t = t * l.others - i;
            a = okOf(i ? l.other[i - 1] : l.a);
            b = okOf(l.other[i]);
        }
        vec3 k = lerp(a, b, t);
        const float c = lerpf(fullness(a), fullness(b), t) / std::max(fullness(k), 1e-3f);
        for (int i = 0; i < STEPS; i++) {
            const float s = 2.f * i / (STEPS - 1) - 1.f, hue = std::atan2(k.z, k.y) * 180.f / PI, h = hue < 0.f ? hue + 360.f : hue;
            const bool warm = h > 25.f && h < 112.f; // (a dark orange is a brown: less far down, and all its color)
            const bool soft = l.drawn == Look::SOFT, flat = l.way == POSTER;
            const bool cream = l.drawn == Look::PLAIN && k.x > 0.9f && fullness(k) > 0.035f && fullness(k) < 0.09f && h > 80.f && h < 112.f; // (a yellow nearly white: so are its steps)
            // (a color no lighter than it can hold: a yellow stays one, its lightest step is no cream)
            const float mid = soft || cream || fullness(k) < 0.05f ? k.x : std::min(k.x, 0.83f);
            const float bright = l.drawn == Look::BRIGHT && s < 0.f ? smoothstepf(268.f, 292.f, h) * (1.f - smoothstepf(325.f, 345.f, h)) : 0.f;
            const float L = std::clamp(mid + (1.f - 0.5f * bright) * (l.way == SCALE || (flat && l.drawn == Look::GOLD) ? 0.6f : 1.f) * (flat ? (s < 0.f ? 0.05f : 0.f) : soft ? EVEN : s < 0.f ? cream ? 0.65f * DOWN : warm ? 0.8f * DOWN : DOWN : UPWARD) * s, 0.12f, soft ? 0.93f : 0.995f);
            // (darker, a color keeps its share, and turns as paints do, or a yellow goes olive: the warm ones toward orange, the
            // greens toward teal, the light blues toward blue, the pinks toward violet)
            // (a white: its darker steps take more of its tint, or they are greys)
            const float f = c * (cream ? s < 0.f ? 1.f - 0.5f * s : 1.f - 0.3f * s : fullness(k) < 0.05f && k.x > 0.85f && s < 0.f ? 1.f - 1.6f * s : s < 0.f && (soft || !warm) ? 0.5f + 0.5f * L / std::max(k.x, 0.1f) : 1.f);
            const float full = lerpf(f, c, bright);
            const float turn = cream ? 88.f - h : (l.drawn == Look::GOLD && h > 60.f && h < 125.f) || (l.drawn == Look::GLOW && h > 70.f && h < 112.f) ? (h > 104.f ? -12.f : 70.f - h) : h > 50.f && h < 118.f ? 45.f - h : h < 200.f && h >= 118.f ? 22.f : h >= 200.f && h < 255.f ? 22.f : h > 320.f ? -16.f : 0.f;
            // (lighter, the reds and oranges go to gold, the greens to a yellow green: luminous, not pale)
            const float rise = soft || (flat && h < 62.f) ? 0.f : h > 20.f && h < 85.f ? std::min(88.f - h, 34.f) : h > 125.f && h < 175.f ? -16.f : 0.f;
            const float by = (s < 0.f ? std::clamp(turn, -34.f, 34.f) * -s : rise * s) * PI / 180.f, cs = std::cos(by), sn = std::sin(by);
            ramp_[i][j] = shown({L, (k.y * cs - k.z * sn) * full, (k.y * sn + k.z * cs) * full});
        }
    }
    ownNew_ = true; // (another world, maybe: its own colors to be read anew)
    if (!rampTex_) return;
    unsigned char px[STEPS][ALONG][4];
    for (int i = 0; i < STEPS; i++)
        for (int j = 0; j < ALONG; j++) {
            const vec3& c = ramp_[i][j];
            const float v[4] = {std::sqrt(c.x), std::sqrt(c.y), std::sqrt(c.z), 1.f};
            for (int k = 0; k < 4; k++) px[i][j][k] = (unsigned char)std::lround(255.f * v[k]);
        }
    glBindTexture(GL_TEXTURE_2D, rampTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, ALONG, STEPS, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glBindTexture(GL_TEXTURE_2D, 0);
}

// POSTER: which of its colors a step takes, 0 .. 1 along the ramp.
float DropTint::posterAt(float step) const {
    if (!look_.others) return saturate(0.5f + 6.f * (step + 0.25f));
    return 0.5f * (saturate(0.5f + 6.f * (step + 0.3f)) + saturate(0.5f + 6.f * (step - 0.3f)));
}

vec3 DropTint::colorAt(float step, float x, float y) const {
    float t = 0.f;
    switch (look_.way) {
    case TINT: break;
    case POSTER: t = posterAt(step); break;
    case SCALE:
    case UP: t = smoothstepf(-10.f, 0.5f, y); break;
    case ACROSS: t = smoothstepf(-5.5f, 5.5f, x); break;
    case RISING: t = smoothstepf(-14.f, 3.f, y + 0.8f * x); break;
    case HEART: t = smoothstepf(0.5f, 8.5f, std::hypot(x, (y + 6.f) * 0.8f)); break;
    }
    const float u = (saturate(0.5f + 0.5f * step)) * (STEPS - 1), v = t * (ALONG - 1);
    const int i = std::min((int)u, STEPS - 2), j = std::min((int)v, ALONG - 2);
    return lerp(lerp(ramp_[i][j], ramp_[i][j + 1], v - j), lerp(ramp_[i + 1][j], ramp_[i + 1][j + 1], v - j), u - i);
}

// =====================================================================================================
// The course
// =====================================================================================================

void DropTint::step(float dt, bool playing, const Game& game) {
    if (!prog_) return;
    if (!enabled_) { s_.on = leaving_ = false; amp_ = in_ = 0.f; goneN_ = 0; return; }
    play_ = std::clamp(play_ + (playing ? dt / 0.3f : -dt / 0.15f), 0.f, 1.f);
    lay(game, dt);
    for (int i = 0; i < goneN_; i++) gone_[i].age += dt;
    while (goneN_ && gone_[0].age > GONE_S) { goneN_--; std::copy(gone_ + 1, gone_ + 1 + goneN_, gone_); }
    // where the song jumps it leaves as it is, then comes in where it should be
    const dropglow::State& now = want_;
    if (now.on && !drawn_) { // (one drop's color, drawn as it is announced: never the last one's again)
        draw_ ^= draw_ << 13; draw_ ^= draw_ >> 17; draw_ ^= draw_ << 5;
        draw_ += (uint32_t)(now.beatSec * 1e5f);
        const int n = asked_.way == SCALE || asked_.way == POSTER ? 1 : asked_.others + 1;
        if (n > 1) pick_ = (pick_ % n + 1 + (int)(draw_ % (uint32_t)(n - 1))) % n;
        resolve();
    }
    drawn_ = now.on;
    const bool in = now.on && now.tau >= 0.f && now.left * now.beatSec > GO;
    const bool jumped = in && s_.on && (now.tau < s_.tau - 0.05f || now.tau > s_.tau + dt + 0.25f);
    if (in && !jumped && !leaving_) {
        if (!s_.on) in_ = now.tau > 0.5f ? 1.f : 0.f; // (a drop met on its way: all of it fades in)
        s_ = now;
        amp_ = std::min(1.f, amp_ + dt / (in_ >= 1.f ? 0.3f : 0.03f));
        const float u = saturate(now.tau / COME);
        in_ = std::max(in_, 1.f - (1.f - u) * (1.f - u));
    } else if (s_.on) {
        leaving_ = true;
        amp_ -= dt / GO;
        if (amp_ <= 0.f) { s_.on = leaving_ = false; amp_ = in_ = 0.f; }
    }
}

void DropTint::onEvent(const GameEvent& ev) {
    if (!prog_ || ev.type != GameEvent::Clear) return;
    for (const auto& c : ev.cells) {
        if (c.x < 0 || c.x >= Game::W || c.y < 0 || c.y >= Game::H) continue;
        if (goneN_ == Game::W * 4) { goneN_--; std::copy(gone_ + 1, gone_ + 1 + goneN_, gone_); }
        const vec3 p = layout::cellPos((float)c.x, (float)c.y);
        gone_[goneN_++] = {p.x, p.y, stepAt_[c.y][c.x], 0.f, std::clamp(c.type, 0, 6)};
    }
}

// The pieces laid since: each its step.
void DropTint::lay(const Game& game, float dt) {
    for (Laid& l : laid_) l.age += dt;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = game.cell(x, y);
            if (c.type < 0 || !c.piece) continue;
            Laid& l = laid_[(uint32_t)c.piece % LAID];
            if (l.piece == c.piece) continue;
            // (what it touches)
            float near[16];
            int n = 0;
            for (int v = std::max(0, y - 1); v < std::min(Game::H, y + 5); v++)
                for (int u = std::max(0, x - 4); u < std::min(Game::W, x + 5); u++) {
                    if (game.cell(u, v).piece != c.piece || game.cell(u, v).type < 0) continue;
                    const int D[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                    for (const auto& d : D) {
                        const int p = u + d[0], q = v + d[1];
                        if (p < 0 || p >= Game::W || q < 0 || q >= Game::H || game.cell(p, q).type < 0 || game.cell(p, q).piece == c.piece) continue;
                        const int32_t other = game.cell(p, q).piece;
                        const Laid& o = laid_[(uint32_t)other % LAID];
                        if (n < 16) near[n++] = other && o.piece == other ? o.step : other ? 9.f : typeStep(game.cell(p, q).type);
                    }
                }
            const float own = typeStep(c.type);
            float best = own, most = -1.f;
            for (int i = 0; i < 5; i++) {
                const float s = -1.f + 0.5f * i;
                float apart = 2.f;
                for (int k = 0; k < n; k++) apart = std::min(apart, std::fabs(near[k] - s));
                const float good = std::min(apart, 0.75f) - 0.12f * std::fabs(s - own);
                if (good > most) { most = good; best = s; }
            }
            l = {c.piece, own, best, c.flash > 0.9f ? 0.f : 1e3f};
        }
}

float DropTint::stepOf(const Game& game, int x, int y) const {
    const Cell& c = game.cell(x, y);
    const Laid& l = laid_[(uint32_t)c.piece % LAID];
    if (!c.piece || l.piece != c.piece) return typeStep(c.type);
    return lerpf(l.from, l.step, smoothstepf(0.f, 0.3f, l.age));
}

// =====================================================================================================
// The picture
// =====================================================================================================

// One cell, half a side `half`; joined: the sides (1 left, 2 below, 4 right, 8 above) its piece goes on; near: those any block lies against.
void DropTint::quad(float x, float y, float half, int joined, int near, float step, const float (&cells)[8], float shown, float light, float mode) {
    if (verts_.size() + 6 > MAX_VERTS || shown < 0.004f) return;
    if (look_.drawn == Look::SHINE && mode > 0.5f) return; // (a ghost, a cleared row: as they are)
    const float S = 2.f * half, FAR = 9.f, top = near & 8 || mode > 0.5f ? 0.f : lid_ * S, out = mode > 0.5f ? 0.f : spill_ * S;
    const float l = near & 1 ? 0.f : out, b = near & 2 ? 0.f : out, e = near & 4 ? 0.f : out, t = near & 8 ? 0.f : std::max(top, out);
    const auto here = [&](float px, float py) {
        const float deep = std::max(std::min({5.f - std::fabs(px), py + 10.f, 10.f - py}), 0.f);
        return saturate((in_ * (DEEP + SOFT) - deep) / SOFT) * shown;
    };
    Vert v[4];
    for (int i = 0; i < 4; i++) { // left below, right below, right above, left above
        const bool r = i == 1 || i == 2, u = i > 1;
        const float px = x + (r ? half + e : -half - l), py = y + (u ? half + t : -half - b), W = S + l + e, H = S + b + t;
        const vec3 c = colorAt(step, px, py);
        v[i] = {px, py, here(px, py), light,
                {joined & 1 ? FAR : r ? W : 0.f, joined & 2 ? FAR : u ? H : 0.f, joined & 4 ? FAR : r ? 0.f : W, joined & 8 ? FAR : u ? 0.f : H},
                {c.x, c.y, c.z}, mode + half, {}};
        std::copy(cells, cells + 8, v[i].cells);
    }
    for (int i : {0, 1, 2, 0, 2, 3}) verts_.push_back(v[i]);
}

// The light round a block, on the well alone.
void DropTint::halo(float x, float y, int type, int near, float shown) {
    if (near == 15 || verts_.size() + 6 > MAX_VERTS || shown < 0.004f) return;
    const float R = 0.5f + HALO;
    Vert v[4];
    for (int i = 0; i < 4; i++) {
        const float px = std::clamp(x + (i == 1 || i == 2 ? R : -R), -5.f, 5.f), py = std::clamp(y + (i > 1 ? R : -R), -10.f, 10.f);
        const float deep = std::max(std::min({5.f - std::fabs(px), py + 10.f, 10.f - py}), 0.f);
        v[i] = {px, py, saturate((in_ * (DEEP + SOFT) - deep) / SOFT) * shown, 0.f, {px - x + R, py - y + R, x + R - px, y + R - py}, {}, 3.5f, {(float)type}};
    }
    for (int i : {0, 1, 2, 0, 2, 3}) verts_.push_back(v[i]);
}

void DropTint::draw(int w, int h, const Game& game, const std::function<vec2(const vec3&)>& project, GLuint picture, const DropWaves::Fit& fit, float alpha) {
    if (!shows() || alpha <= 0.f) return;
    float m[9];
    if (!dropglow::plane(w, h, project, m)) return;
    lid_ = fit.lid;
    spill_ = look_.drawn == Look::GLOW ? SPILL : 0.f;
    const auto offset = [&](int y) { return fit.rows ? std::round(game.rowOffset(y)) : game.rowOffset(y); };
    verts_.clear();
    sides_.clear();
    const auto joined = [](const int (&c)[4][2], int i) {
        int j = 0;
        for (const auto& q : c) {
            const int dx = q[0] - c[i][0], dy = q[1] - c[i][1];
            j |= (dx == -1 && dy == 0 ? 1 : 0) | (dx == 0 && dy == 1 ? 2 : 0) | (dx == 1 && dy == 0 ? 4 : 0) | (dx == 0 && dy == -1 ? 8 : 0);
        }
        return j;
    };
    // a cleared row's blocks as they go
    for (int i = 0; i < goneN_; i++) {
        const Gone& o = gone_[i];
        const float type[8] = {(float)o.type, 0.f, std::floor(o.x + 5.f), 1.f + std::floor(10.f - o.y)};
        quad(o.x, o.y, 0.5f, 15, 15, o.step, type, 1.f, 0.f, 2.f);
    }
    if (look_.drawn == Look::SHINE) // (under all the blocks)
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) {
                const auto full = [&](int u, int v) { return u < 0 || u >= Game::W || v >= Game::H || (v >= 0 && game.cell(u, v).type >= 0); };
                const vec3 p = layout::cellPos((float)x, y - offset(y));
                if (game.cell(x, y).type >= 0) halo(p.x, p.y, game.cell(x, y).type, (full(x - 1, y) ? 1 : 0) | (full(x, y + 1) ? 2 : 0) | (full(x + 1, y) ? 4 : 0) | (full(x, y - 1) ? 8 : 0), layout::shown(p.y));
            }
    // the falling piece, and its ghost under all the rest
    int c[4][2];
    float at[4][2], cells[8];
    int type = -1;
    if (game.hasPiece()) {
        const Piece& p = game.piece();
        type = p.type;
        game.pieceCells(p, c);
        for (int i = 0; i < 4; i++) {
            const vec3 q = layout::cellPos(c[i][0] + (fit.rows ? 0.f : game.pieceVisualX() - p.x), c[i][1] + (fit.floors ? 0.f : game.pieceVisualY() - p.y));
            at[i][0] = cells[i * 2] = q.x;
            at[i][1] = cells[i * 2 + 1] = q.y;
        }
        const int down = game.ghostY() - p.y;
        if (down > 0)
            for (int i = 0; i < 4; i++) {
                const vec3 q = layout::cellPos((float)c[i][0], (float)(c[i][1] + down));
                quad(q.x, q.y, 0.5f, 15, 15, typeStep(type), cells, 1.f, 0.f, 1.f);
            }
    }
    for (int y = 0; y < Game::H; y++) // (those over the top too, as faint as they are drawn)
        for (int x = 0; x < Game::W; x++) {
            const Cell& cell = game.cell(x, y);
            if (cell.type < 0) continue;
            const auto level = [&](int u, int v) { return u >= 0 && u < Game::W && v >= 0 && v < Game::H && game.cell(u, v).type >= 0 && std::fabs(offset(v) - offset(y)) < 0.02f; };
            const auto own = [&](int dx, int dy) { return level(x + dx, y + dy) && game.samePiece(x, y, x + dx, y + dy); };
            // (the piece read as a whole: its other cells near)
            float all[8];
            int n = 0;
            const vec3 p = layout::cellPos((float)x, y - offset(y));
            for (int v = y - 3; v <= y + 3 && n < 4; v++)
                for (int u = x - 3; u <= x + 3 && n < 4; u++)
                    if (cell.piece && level(u, v) && game.cell(u, v).piece == cell.piece) {
                        const vec3 q = layout::cellPos((float)u, v - offset(v));
                        all[n * 2] = q.x;
                        all[n++ * 2 + 1] = q.y;
                    }
            if (!n) { all[0] = p.x; all[1] = p.y; n = 1; }
            for (int i = n; i < 4; i++) { all[i * 2] = all[(i % n) * 2]; all[i * 2 + 1] = all[(i % n) * 2 + 1]; }
            stepAt_[y][x] = stepOf(game, x, y);
            const float laid = (1.f - cell.flash) * Game::LOCK_FX_SECONDS;
            quad(p.x, p.y, 0.5f, (own(-1, 0) ? 1 : 0) | (own(0, 1) ? 2 : 0) | (own(1, 0) ? 4 : 0) | (own(0, -1) ? 8 : 0),
                 (level(x - 1, y) ? 1 : 0) | (level(x, y + 1) ? 2 : 0) | (level(x + 1, y) ? 4 : 0) | (level(x, y - 1) ? 8 : 0), stepOf(game, x, y),
                 all, layout::shown(p.y), 2.f * std::clamp((int)cell.type, 0, 6) + (cell.flash > 0.f ? saturate(1.f - laid / FLASH) : 0.f), 0.f);
        }
    if (type >= 0)
        for (int i = 0; i < 4; i++) {
            const int j = joined(c, i);
            if (c[i][1] + game.pieceVisualY() - game.piece().y >= -0.5f) quad(at[i][0], at[i][1], 0.5f, j, j, typeStep(type), cells, 1.f, 2.f * std::clamp(type, 0, 6), 0.f);
        }
    const auto preview = [&](int t, vec3 mid, float sc, bool waits) {
        if (t < 0) return;
        game.pieceCells(Piece{t, 0, 0, 0}, c);
        int x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (const auto& q : c) {
            x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]);
            y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]);
        }
        if (fit.big) { // (its cells on the well's squares)
            sc = 1.f;
            mid.x = std::floor(mid.x - (x0 + x1) * 0.5f) + 0.5f + (x0 + x1) * 0.5f;
            mid.y = std::floor(mid.y + (y0 + y1) * 0.5f) + 0.5f - (y0 + y1) * 0.5f;
        }
        for (int i = 0; i < 4; i++) {
            cells[i * 2] = mid.x + (c[i][0] - (x0 + x1) * 0.5f) * sc;
            cells[i * 2 + 1] = mid.y - (c[i][1] - (y0 + y1) * 0.5f) * sc;
        }
        for (int i = 0; i < 4 && look_.sides; i++) {
            const float R = 0.5f * sc + 0.25f;
            for (const vec2& p : {vec2{-R, -R}, vec2{R, -R}, vec2{R, R}, vec2{-R, -R}, vec2{R, R}, vec2{-R, R}}) {
                Vert q{};
                q.x = cells[i * 2] + p.x; q.y = cells[i * 2 + 1] + p.y; q.amount = 1.f;
                sides_.push_back(q);
            }
        }
        for (int i = 0; i < 4; i++) {
            const int j = joined(c, i);
            quad(cells[i * 2], cells[i * 2 + 1], 0.5f * sc, j, j, typeStep(t), cells, 1.f, 2.f * std::clamp(t, 0, 6), waits ? 1.f : 0.f);
        }
    };
    preview(game.holdType(), layout::HOLD_CENTER, layout::previewScale(0), game.holdUsed());
    for (int i = 0; i < 3; i++) preview(game.next(i), layout::nextCenter(i), layout::previewScale(i), false);
    if (verts_.empty()) return;

    glActiveTexture(GL_TEXTURE0);
    if (picture) glBindTexture(GL_TEXTURE_2D, picture);
    else {
        room(w, h);
        glBindTexture(GL_TEXTURE_2D, tex_);
        // the cells to draw, no more
        vec2 lo{1e6f, 1e6f}, hi{-1e6f, -1e6f};
        for (const Vert& v : verts_) {
            const float q = m[2] * v.x + m[5] * v.y + m[8];
            const vec2 p{(m[0] * v.x + m[3] * v.y + m[6]) / q, (m[1] * v.x + m[4] * v.y + m[7]) / q};
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
        }
        const int x0 = std::clamp((int)((lo.x * 0.5f + 0.5f) * w) - 1, 0, w), x1 = std::clamp((int)((hi.x * 0.5f + 0.5f) * w) + 2, x0, w);
        const int y0 = std::clamp((int)((lo.y * 0.5f + 0.5f) * h) - 1, 0, h), y1 = std::clamp((int)((hi.y * 0.5f + 0.5f) * h) + 2, y0, h);
        if (x1 > x0 && y1 > y0) glCopyTexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, x0, y0, x1 - x0, y1 - y0);
    }
    readOwn(w, h, m, game);
    if (look_.drawn != Look::SHINE) keyed(w, h, m, game, alpha);
    paint(w, h, m, alpha);
}

// Each type's own color, from the picture bound: a block of the stack, not one just laid, else a piece of NEXT or HOLD, the falling
// one; a type that is nowhere keeps the one it had. The eighth: the well's, in its highest empty row.
void DropTint::readOwn(int w, int h, const float* m, const Game& game) {
    float at[8][3];
    bool has[8] = {};
    const auto put = [&](int type, float x, float y, float half) {
        if (type < 0 || type > 7 || has[type]) return;
        has[type] = true;
        at[type][0] = x; at[type][1] = y; at[type][2] = 0.5f * half;
    };
    for (int y = Game::H - 1; y >= Game::HIDDEN; y--)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = game.cell(x, y);
            if (c.type < 0 || c.flash > 0.7f || game.rowOffset(y) != 0.f) continue;
            const vec3 p = layout::cellPos((float)x, (float)y);
            put(c.type, p.x, p.y, 0.5f);
        }
    int c[4][2];
    const auto preview = [&](int t, const vec3& mid, float sc) {
        if (t < 0) return;
        game.pieceCells(Piece{t, 0, 0, 0}, c);
        int x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (const auto& q : c) { x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]); y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); }
        put(t, mid.x + (c[0][0] - (x0 + x1) * 0.5f) * sc, mid.y - (c[0][1] - (y0 + y1) * 0.5f) * sc, 0.5f * sc);
    };
    for (int i = 0; i < 3; i++) preview(game.next(i), layout::nextCenter(i), layout::previewScale(i));
    if (!game.holdUsed()) preview(game.holdType(), layout::HOLD_CENTER, layout::previewScale(0));
    if (game.hasPiece()) {
        game.pieceCells(game.piece(), c);
        const vec3 p = layout::cellPos(c[0][0] + game.pieceVisualX() - game.piece().x, c[0][1] + game.pieceVisualY() - game.piece().y);
        put(game.piece().type, p.x, p.y, 0.5f);
    }
    for (int y = Game::HIDDEN + 1; y < Game::H && !has[7]; y++)
        for (int x = 0; x < Game::W && !has[7]; x++) {
            bool free = game.cell(x, y).type < 0;
            if (game.hasPiece()) for (const auto& q : c) free = free && (std::abs(q[0] - x) > 1 || std::abs(q[1] - y) > 1);
            const vec3 p = layout::cellPos((float)x, (float)y);
            if (free) put(7, p.x, p.y, 0.5f);
        }
    std::vector<Vert>& v = own2_;
    v.clear();
    const auto pixel = [&](int i, int j, const float (&where)[3]) {
        const float x0 = 2.f * i / OWN_W - 1.f, x1 = x0 + 2.f / OWN_W, y0 = 2.f * j / OWN_H - 1.f, y1 = y0 + 2.f / OWN_H;
        for (const vec2& p : {vec2{x0, y0}, vec2{x1, y0}, vec2{x1, y1}, vec2{x0, y0}, vec2{x1, y1}, vec2{x0, y1}}) {
            Vert q{};
            q.x = p.x; q.y = p.y;
            std::copy(where, where + 3, q.cells);
            v.push_back(q);
        }
    };
    for (int i = 0; i < 8; i++) {
        if (!has[i]) continue;
        pixel(i, 0, at[i]);
    }
    // (not while something flies there: a cleared row, a piece just laid)
    bool calm = goneN_ == 0;
    for (int y = 0; y < Game::H && calm; y++)
        for (int x = 0; x < Game::W; x++) calm = calm && game.cell(x, y).flash < 0.85f;
    if (calm || ownNew_)
        for (int y = Game::HIDDEN; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) {
                bool free = game.cell(x, y).type < 0;
                if (free && game.hasPiece()) { // (nor the piece, the way it came, its ghost)
                    game.pieceCells(game.piece(), c);
                    const int down = game.ghostY() - game.piece().y;
                    for (const auto& q : c) free = free && !(std::abs(q[0] - x) <= 1 && (y <= q[1] + 1 || std::abs(q[1] + down - y) <= 1));
                }
                if (!free) continue;
                const vec3 p = layout::cellPos((float)x, (float)y);
                const float where[3] = {p.x, p.y, 0.25f};
                pixel(x, 1 + y - Game::HIDDEN, where);
            }
    glBindFramebuffer(GL_FRAMEBUFFER, ownFbo_);
    glViewport(0, 0, OWN_W, OWN_H);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    if (ownNew_) { const float none[4] = {}; glClearBufferfv(GL_COLOR, 0, none); ownNew_ = false; }
    glUseProgram(ownProg_);
    glUniformMatrix3fv(ugl::U(ownProg_, "uPlane"), 1, GL_FALSE, m);
    ugl::set1i(ownProg_, "uPic", 0);
    send(v);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); // (the picture's)
    glViewport(0, 0, w, h);
}

// The well, under the blocks: what has one of those colors.
void DropTint::keyed(int w, int h, const float* m, const Game& game, float alpha) {
    std::vector<Vert>& v = own2_;
    v.clear();
    float slide[8] = {};
    int rows = 0;
    if (look_.slides)
        for (int i = 0; i < goneN_; i++) {
            bool seen = false;
            for (int k = 0; k < rows; k++) seen = seen || slide[k * 2] == gone_[i].y;
            if (seen || rows == 4) continue;
            slide[rows * 2] = gone_[i].y;
            slide[rows++ * 2 + 1] = 1.f - smoothstepf(GONE_S - 0.2f, GONE_S, gone_[i].age);
        }
    const auto box = [&](float x0, float y0, float x1, float y1) {
        for (const vec2& p : {vec2{x0, y0}, vec2{x1, y0}, vec2{x1, y1}, vec2{x0, y0}, vec2{x1, y1}, vec2{x0, y1}}) {
            Vert q{};
            q.x = p.x; q.y = p.y;
            v.push_back(q);
        }
    };
    if (rows) box(-17.f, -10.f, 17.f, 10.f);
    else // (never under the blocks at rest, which cover all of their cells: on a light machine this is what costs)
        for (int y = Game::HIDDEN; y < Game::H; y++) {
            const bool still = game.rowOffset(y) == 0.f;
            for (int x = 0, from = 0; x <= Game::W; x++) {
                if (x < Game::W && !(still && game.cell(x, y).type >= 0)) continue;
                const vec3 a = layout::cellPos((float)from, (float)y), b = layout::cellPos((float)(x - 1), (float)y);
                if (x > from) box(a.x - 0.5f, a.y - 0.5f, b.x + 0.5f, a.y + 0.5f);
                from = x + 1;
            }
        }
    v.insert(v.end(), sides_.begin(), sides_.end());
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glUseProgram(keyProg_);
    glUniformMatrix3fv(ugl::U(keyProg_, "uPlane"), 1, GL_FALSE, m);
    ugl::set1i(keyProg_, "uPic", 0);
    ugl::set1i(keyProg_, "uOwn", 1);
    ugl::set1i(keyProg_, "uRamp", 2);
    ugl::set1i(keyProg_, "uWay", (int)look_.way);
    ugl::set1f(keyProg_, "uIn", in_);
    ugl::set1f(keyProg_, "uAlpha", alpha * smoothstepf(0.f, 1.f, amp_) * play_);
    float step[7], flat[7];
    for (int i = 0; i < 7; i++) flat[i] = posterAt(typeStep(i));
    glUniform1fv(ugl::U(keyProg_, "uFlat"), 7, flat);
    for (int i = 0; i < 7; i++) step[i] = ((0.5f + 0.5f * typeStep(i)) * (STEPS - 1) + 0.5f) / STEPS;
    glUniform1fv(ugl::U(keyProg_, "uStep"), 7, step);
    glUniform2fv(ugl::U(keyProg_, "uSlide"), 4, slide);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, own_);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, rampTex_);
    glActiveTexture(GL_TEXTURE0);
    send(v);
}

void DropTint::send(const std::vector<Vert>& v) {
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, MAX_VERTS * sizeof(Vert), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(v.size() * sizeof(Vert)), v.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v.size());
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// verts_, read from the texture bound
void DropTint::paint(int w, int h, const float* m, float alpha) {
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the frame's own alpha as it is)
    glUseProgram(prog_);
    glUniformMatrix3fv(ugl::U(prog_, "uPlane"), 1, GL_FALSE, m);
    ugl::set1i(prog_, "uPic", 0);
    ugl::set1f(prog_, "uSeam", look_.seam);
    ugl::set1f(prog_, "uLine", SEAM);
    ugl::set1f(prog_, "uSoft", look_.drawn == Look::SOFT ? 1.f : 0.f);
    ugl::set1f(prog_, "uCalm", look_.drawn == Look::CALM ? 1.f : 0.f);
    ugl::set1f(prog_, "uShine", look_.drawn == Look::SHINE ? 1.f : 0.f);
    ugl::set1f(prog_, "uHalo", HALO);
    ugl::set1f(prog_, "uClean", look_.way == POSTER ? 1.f : 0.f);
    ugl::set1f(prog_, "uPaper", look_.paper ? 1.f : 0.f);
    ugl::set1f(prog_, "uGlow", look_.drawn == Look::GLOW || look_.drawn == Look::SOFT ? 1.f : 0.f);
    ugl::set1f(prog_, "uAlpha", alpha * smoothstepf(0.f, 1.f, amp_) * play_);
    ugl::set1i(prog_, "uOwn", 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, own_);
    glActiveTexture(GL_TEXTURE0);
    send(verts_);
    for (const GLenum u : {GL_TEXTURE2, GL_TEXTURE1, GL_TEXTURE0}) {
        glActiveTexture(u);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glDisable(GL_BLEND);
}
