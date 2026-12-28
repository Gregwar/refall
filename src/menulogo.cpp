// The game's logo (menulook.hpp): a banded blue planet, flat, and four pieces of the game going slowly round it and turning a
// little on themselves, two short pointed lines of its colour behind each. Everything stands apart: a gap round what is in
// front of something else, through which the menu's ground shows, and darker lines between the blocks of a piece. Modelled in
// 3D and seen straight on from a little above; all of it a function of the time alone.
// Two passes in textures of their own, about twice as fine as the screen: what is seen at each point (its colour; which thing,
// which face of which block, how far), then the gaps and the lines, by the distance to the things around; then on the screen.
#include <algorithm>
#include <cmath>

#include "menulook.hpp"

namespace {
// (units, at scale 1; the shaders have these too)
constexpr float GLOBE = 158.f, WAY = 272.f, REACH = 345.f; // the planet; the pieces' way round it; all of it
constexpr float CELL = 37.f;                               // a block of a piece
constexpr float TILT = -0.28f, LEAN = 0.34f;               // turned in the picture; how much of the way's top is seen (radians)
constexpr float SPEED = 0.24f, SPIN = 0.30f;               // radians a second: round the planet; round themselves
constexpr float TRAIL = 1.1f;                              // how far behind a piece its lines go (radians)
constexpr int TEX_W = 1792, TEX_H = 1216, MOST = 1600000;  // the textures; the most points worked out in a frame

const char* SCENE_FS = R"(#version 330 core
layout(location = 0) out vec4 oColor;
layout(location = 1) out vec4 oWhat;   // which thing (0 none, 1 the planet, 2.. the pieces, 6.. their lines), which part of it, how near, how much of it is seen
uniform vec4 uAt;                      // a point's place: units from the middle, xy + p * zw (y down)
uniform vec4 uView;                    // cos, sin of the tilt, cos, sin of the lean
uniform vec3 uPiece[16];               // each piece: its place, its axes (along, up, away)
uniform vec4 uGo[4];                   // each piece: its place on the way (an angle), its lines' length, a block's size, (free)
uniform vec2 uCome;                    // the planet: its radius, how much of it
const float TAU = 6.2831853, WAY = 272.0;
vec3 P, V;
float near_, seen;
vec4 color;
int thing, part;
vec3 toneOf(int i) { return i == 0 ? vec3(1.0, 0.72, 0.05) : i == 1 ? vec3(1.0, 0.30, 0.60) : i == 2 ? vec3(0.02, 0.76, 0.52) : vec3(0.68, 0.38, 1.0); }
// the blocks of T, L, O and S, from the piece's middle
vec2 blockOf(int i, int j) {
    if (i == 3) return vec2(j == 0 ? -1.0 : j == 3 ? 1.0 : 0.0, j < 2 ? -0.5 : 0.5);
    if (i == 2) return vec2(j == 1 || j == 3 ? 0.5 : -0.5, j < 2 ? -0.5 : 0.5);
    return j < 3 ? vec2(float(j) - 1.0, -0.4) : vec2(i == 0 ? 0.0 : 1.0, 0.6);
}
void block(vec3 c, mat3 m, float h, int i, int j) {
    vec3 r = (P - c) * m, d = V * m;
    d += vec3(lessThan(abs(d), vec3(1e-5))) * 1e-5;
    vec3 a = (-h - r) / d, b = (h - r) / d, lo = min(a, b), hi = max(a, b);
    float n = max(lo.x, max(lo.y, lo.z)), f = min(hi.x, min(hi.y, hi.z));
    if (n >= f || f <= near_) return;
    int face = f == hi.y ? 0 : f == hi.z ? 1 : 2;
    near_ = f;
    color = vec4(toneOf(i), 1.0);
    thing = 2 + i;
    part = j * 3 + face;
    seen = abs(face == 0 ? d.y : face == 1 ? d.z : d.x);
}
void main() {
    vec2 q = uAt.xy + gl_FragCoord.xy * uAt.zw;
    float x = q.x * uView.x + q.y * uView.y, y = q.y * uView.x - q.x * uView.y;
    V = vec3(0.0, uView.z, uView.w); // (toward us, in the way's frame)
    P = vec3(x, y * uView.w, -y * uView.z);
    near_ = -1e4; color = vec4(0.0); thing = 0; part = 0; seen = 1.0;
    float R = uCome.x, qq = dot(q, q);
    if (qq < R * R) {
        near_ = sqrt(R * R - qq);
        float l = 0.13 - (P.z + V.z * near_) / R; // (its bands go round its own upright)
        bool band = abs(l + 0.30) < 0.13 || abs(l - 0.12) < 0.075 || abs(l - 0.55) < 0.12;
        color = vec4(band ? vec3(0.47, 0.62, 1.0) : vec3(0.18, 0.30, 1.0), uCome.y);
        thing = 1;
    }
    for (int i = 0; i < 4; i++) {
        float s = uGo[i].z;
        vec3 at = uPiece[i * 4], to = at - P;
        if (s <= 0.0 || length(to - V * dot(to, V)) > s * 2.7) continue;
        mat3 m = mat3(uPiece[i * 4 + 1], uPiece[i * 4 + 2], uPiece[i * 4 + 3]);
        for (int j = 0; j < 4; j++) {
            vec2 b = blockOf(i, j) * s;
            block(at + m[0] * b.x + m[1] * b.y, m, 0.5 * s, i, j);
        }
    }
    // the pieces' lines, in the way's plane, always under the pieces: pointed, fading over what is behind
    float t = -P.z / V.z;
    vec2 e = P.xy + V.xy * t;
    float r = length(e) - WAY;
    if (t > near_ && thing < 2 && abs(r) < 32.0) {
        float an = atan(e.y, e.x);
        for (int i = 0; i < 4; i++) {
            float d = fract((uGo[i].x - an) / TAU) * TAU, k = 1.0 - d / max(uGo[i].y, 1e-3);
            if (k <= 0.0 || abs(abs(r) - 17.0) > 12.5 * pow(k, 0.75)) continue;
            float a = smoothstep(0.0, 0.72, k), all = a + (1.0 - a) * color.a;
            color = vec4((a * toneOf(i) + (1.0 - a) * color.a * color.rgb) / max(all, 1e-3), all);
            if (thing == 0) { thing = 6 + i; near_ = t; }
        }
    }
    oColor = color;
    oWhat = vec4(float(thing), float(part), near_ * 0.01, seen);
}
)";

const char* APART_FS = R"(#version 330 core
out vec4 o;
uniform sampler2D uColor, uWhat;
uniform ivec2 uLast;                   // the last point worked out
uniform float uK;                      // points to a unit
const float GAP = 10.0, LINE = 6.0;    // the gap round what is in front; the lines between a piece's blocks
vec4 at(ivec2 p, float turn, float d) { return texelFetch(uWhat, clamp(p + ivec2(round(vec2(cos(turn), sin(turn)) * (d * uK))), ivec2(0), uLast), 0); }
// is a thing B in front of A (a piece is, of all lines)
bool inFront(int B, int A, float zb, float za) { return B != A && B > 0 && B < 6 && (zb > za || (A > 5 && B > 1)); }
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 c = texelFetch(uColor, p, 0), a = texelFetch(uWhat, p, 0);
    int A = int(a.x + 0.5), F = int(a.y + 0.5);
    if (A == 0) { o = vec4(0.0); return; }
    // round it, as far as the gap goes: what is nearer than that shows there too (things and faces are larger than it). Most of
    // it is far from any edge, and done
    bool same = true, line = false, globe = false;
    for (int i = 0; i < 32; i++) {
        vec4 q = at(p, float(i) * 0.19634954, GAP);
        int B = int(q.x + 0.5);
        if (inFront(B, A, q.z, a.z)) {
            if (B > 1) { o = vec4(0.0); return; }
            globe = true;
        }
        same = same && B == A && int(q.y + 0.5) == F;
    }
    if (!same) {
        for (int i = 0; i < 12; i++) { // (a corner's point, closer; the planet's gap, thinner)
            vec4 q = at(p, float(i) * 0.5235988 + 0.1, 0.55 * GAP);
            int B = int(q.x + 0.5);
            if (B > 1 && inFront(B, A, q.z, a.z)) { o = vec4(0.0); return; }
        }
        for (int i = 0; i < 24 && globe; i++) {
            vec4 q = at(p, float(i) * 0.2617994, 0.6 * GAP);
            if (int(q.x + 0.5) == 1 && q.z > a.z) { o = vec4(0.0); return; }
        }
        if (A > 1 && A < 6)
            for (int i = 0; i < 48 && !line; i++) {
                float d = 0.125 * LINE * float(1 + i / 12);
                vec4 q = at(p, float(i) * 0.5235988 + 0.13 * float(i / 12), d);
                // (thinner as a face is seen from its side)
                line = int(q.x + 0.5) == A && int(q.y + 0.5) != F && d <= 0.5 * LINE * smoothstep(0.02, 0.34, min(a.w, q.w));
            }
    }
    if (line) c.rgb *= vec3(0.50, 0.40, 0.55);
    o = vec4(c.rgb * c.a, c.a);
}
)";

const char* SHOW_FS = R"(#version 330 core
in vec2 vUv;
out vec4 o;
uniform sampler2D uTex;
uniform vec2 uPart; // (of the texture)
void main() { o = texture(uTex, vUv * uPart); }
)";
} // namespace

void MenuLook::makeLogo() {
    if (logoP_[0]) return;
    p.beginCustom();
    logoP_[0] = ugl::program(ugl::FULLSCREEN_VS, SCENE_FS, "menu logo");
    logoP_[1] = ugl::program(ugl::FULLSCREEN_VS, APART_FS, "menu logo's gaps");
    logoP_[2] = ugl::program(ugl::FULLSCREEN_VS, SHOW_FS, "menu logo shown");
    glGenTextures(3, logoTex_);
    glGenFramebuffers(2, logoFbo_);
    glActiveTexture(GL_TEXTURE0);
    for (int i = 0; i < 3; i++) { // the colours, what is there, both put together
        glBindTexture(GL_TEXTURE_2D, logoTex_[i]);
        if (i == 1) glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, TEX_W, TEX_H, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, TEX_W, TEX_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        for (GLenum e : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, e, i == 2 ? GL_LINEAR : GL_NEAREST);
        for (GLenum e : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, e, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glBindFramebuffer(GL_FRAMEBUFFER, logoFbo_[0]);
    for (int i = 0; i < 2; i++) glFramebufferTexture2D(GL_FRAMEBUFFER, both[i], GL_TEXTURE_2D, logoTex_[i], 0);
    glDrawBuffers(2, both);
    glBindFramebuffer(GL_FRAMEBUFFER, logoFbo_[1]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, logoTex_[2], 0);
    p.endCustom();
}

// At (cx, cy) pixels: `opening`, the seconds since it began to come up (the planet, then the pieces with their lines).
void MenuLook::logo(float cx, float cy, float s, float opening) {
    const float k = s * U; // (pixels to a unit)
    const int W = (int)std::round(VW * U), H = (int)std::round(VH * U);
    // the box round it, on the screen
    const int x0 = std::max(0, (int)std::floor(cx - REACH * k)), x1 = std::min(W, (int)std::ceil(cx + REACH * k));
    const int y0 = std::max(0, (int)std::floor(cy - 0.68f * REACH * k)), y1 = std::min(H, (int)std::ceil(cy + 0.68f * REACH * k));
    if (x1 - x0 < 2 || y1 - y0 < 2) return;
    makeLogo();
    const float bw = (float)(x1 - x0), bh = (float)(y1 - y0);
    const float fine = std::min({gfx::light() ? 1.5f : 2.f, std::sqrt((float)(gfx::light() ? MOST / 2 : MOST) / (bw * bh)), (float)TEX_W / bw, (float)TEX_H / bh});
    const int rw = std::clamp((int)std::round(bw * fine), 1, TEX_W), rh = std::clamp((int)std::round(bh * fine), 1, TEX_H);

    const float come = ss(0.5f, 1.7f, opening);
    vec3 piece[16];
    float go[16] = {};
    for (int i = 0; i < 4; i++) { // T, L, O, S: T, S, L, O one after the other on the way
        static const float TURN[4] = {0.f, 2.f, 3.f, 1.f};
        const float o = TURN[i], grow = ss(1.5f + 0.3f * o, 2.7f + 0.3f * o, opening);
        const float a = v.t * SPEED + o * TAU / 4.f + 0.9f;
        // it turns slowly on itself, and nods a little
        const float turn = a + v.t * SPIN + (float)i * 1.3f, nod = 0.22f * std::sin(v.t * 0.45f + (float)i * 2.1f), cn = std::cos(nod), sn = std::sin(nod);
        const vec3 out(std::cos(turn), std::sin(turn), 0.f), z(0.f, 0.f, 1.f);
        piece[i * 4] = vec3(std::cos(a) * WAY, std::sin(a) * WAY, 0.f);
        piece[i * 4 + 1] = vec3(std::sin(turn), -std::cos(turn), 0.f);
        piece[i * 4 + 2] = z * cn + out * sn;
        piece[i * 4 + 3] = out * cn - z * sn;
        go[i * 4] = std::fmod(a, TAU);
        go[i * 4 + 1] = TRAIL * ss(1.7f + 0.3f * o, 3.6f + 0.3f * o, opening) * (grow > 0.f ? 1.f : 0.f);
        go[i * 4 + 2] = CELL * grow;
    }

    p.beginCustom();
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, rw, rh);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, logoFbo_[0]);
    glUseProgram(logoP_[0]);
    ugl::set4f(logoP_[0], "uAt", ((float)x0 - cx) / k, ((float)y1 - cy) / k, bw / ((float)rw * k), -bh / ((float)rh * k));
    ugl::set4f(logoP_[0], "uView", std::cos(TILT), std::sin(TILT), std::cos(LEAN), std::sin(LEAN));
    glUniform3fv(ugl::U(logoP_[0], "uPiece"), 16, &piece[0].x);
    glUniform4fv(ugl::U(logoP_[0], "uGo"), 4, go);
    ugl::set2f(logoP_[0], "uCome", GLOBE * lerpf(0.92f, 1.f, come), come);
    ugl::drawFullscreen();

    glBindFramebuffer(GL_FRAMEBUFFER, logoFbo_[1]);
    glUseProgram(logoP_[1]);
    ugl::set1i(logoP_[1], "uColor", 0);
    ugl::set1i(logoP_[1], "uWhat", 1);
    glUniform2i(ugl::U(logoP_[1], "uLast"), rw - 1, rh - 1);
    ugl::set1f(logoP_[1], "uK", k * (float)rw / bw);
    glBindTexture(GL_TEXTURE_2D, logoTex_[0]);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, logoTex_[1]);
    ugl::drawFullscreen();
    glBindTexture(GL_TEXTURE_2D, 0);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(x0, H - y1, x1 - x0, y1 - y0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, logoTex_[2]);
    glUseProgram(logoP_[2]);
    ugl::set1i(logoP_[2], "uTex", 0);
    ugl::set2f(logoP_[2], "uPart", (float)rw / (float)TEX_W, (float)rh / (float)TEX_H);
    ugl::drawFullscreen();
    p.endCustom();
}
