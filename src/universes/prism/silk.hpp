#pragma once
// PRISM's light, the SILK: a veil of light that flows out of the stack on both sides, its folds bright, its colors across it.
//
// Each sheet is a net of rays that leave one side of the stack through a glass whose surface waves. Where the net is drawn
// together it is bright, and it folds over itself; its brightness is worked out from the net's own spread at each point, so
// the folds are smooth. It goes level and gathered under the HUD's column, then up and wide beside it, never over the HUD.
// One sheet a side, a second one in a chorus. Drawn additively into a multisampled buffer of at most 720 lines (an upright window's: 1280) with
// mipmaps (its halo); the room's shader lays it on the black (shaders.hpp).
#include <algorithm>
#include <cmath>
#include <vector>

#include "ugl.hpp"

namespace prism_silk {

inline const char* SILK_VS = R"(#version 330 core
layout(location = 0) in vec2 aUv;    // along (0 at the stack .. 1), across
layout(location = 1) in vec4 aAt;    // where it leaves: x, y, its half height there; its side (+-1)
layout(location = 2) in vec4 aOut;   // the way out (an angle), how wide, its strength, a shift of its colors
layout(location = 3) in vec2 aWave;  // its own seed, how deep its folds
uniform vec4 uView;                  // center, half extents
uniform vec3 uTime;                  // the clock, how much it is drawn together (a drop), how far from the stack it goes free
uniform vec4 uClear;                 // the HUD's columns: how wide (from the well), their feet (left, right); the way under them
uniform vec3 uPal[14];               // its colors across it, from the foot up: the right side's, the left's
centroid out vec3 vC;
vec3 pal(float x) {
    float t = clamp(x, 0.0, 1.0) * 6.0;
    int i = int(min(floor(t), 5.0)), o = aAt.w > 0.0 ? 0 : 7;
    return mix(uPal[o + i], uPal[o + i + 1], t - float(i));
}
void main() {
    float s = aUv.x, v = aUv.y, t = uTime.x * 0.30 + aWave.x * 20.0;
    // the waves across it: f moves a ray, ft is how much its neighbours spread
    float f = 0.0, ft = 0.0;
    for (int k = 0; k < 6; k++) {
        float q = float(k), w = 5.2 + 5.3 * q, A = aWave.y / w * (1.0 - 0.13 * q) * (0.45 + 0.55 * s);
        float ph = w * v + s * (2.6 - 0.9 * q) * (k == 1 ? -1.7 : 1.7) + t * (0.55 + 0.21 * q) * (k == 2 ? -1.0 : 1.0) + q * 2.1 + aWave.x * 7.0;
        f += A * sin(ph);
        ft += A * w * cos(ph);
    }
    float r = 27.0 * pow(s, 1.15);
    // level and gathered first, under the HUD's column, then free: up and wide
    float free = smoothstep(uTime.z, uTime.z + 9.0, r);
    float a = mix(uClear.w + (v - 0.5 + f) * aOut.y * 0.30, aOut.x + aOut.y * (v - 0.5 + f) + s * s * 0.55 * sin(t * 0.31 + 1.0) + 0.35 * s, free);
    vec2 p = vec2(aAt.x, aAt.y + (v - 0.5) * 2.0 * aAt.z) + vec2(cos(a) * aAt.w, sin(a)) * r;
    float across = smoothstep(0.0, 0.16, v) * (1.0 - smoothstep(0.84, 1.0, v));
    float along = smoothstep(0.0, 0.05, s) * (0.30 + 0.70 * exp(-s * 1.9)) * (1.0 - smoothstep(0.55, 1.0, s));
    float I = across * along * 0.85 * pow(1.0 / (abs(1.0 + ft) + 0.085), 1.28);
    // nothing of it over the HUD: a line it stays under, that leaves the column in a curve, as soft across where it climbs
    float away = max(abs(p.x) - 5.0 - uClear.x, 0.0), line = (aAt.w > 0.0 ? uClear.z : uClear.y) + 0.55 * away * away;
    I *= 1.0 - smoothstep(line - 1.1 - 2.6 * away, line + 0.3, p.y);
    vC = pal(v * 0.94 + 0.03 + 0.10 * sin(t * 0.4 + s * 2.0) + aOut.w) * (I * aOut.z);
    p = mix(p, vec2(0.0, 0.4) + (p - vec2(0.0, 0.4)) * vec2(0.46, 0.55), uTime.y);
    gl_Position = vec4((p - uView.xy) / uView.zw, 0.0, 1.0);
}
)";
inline const char* SILK_FS = R"(#version 330 core
centroid in vec3 vC;
out vec4 frag;
void main() { frag = vec4(max(vC, 0.0), 1.0); }
)";

struct State {
    vec2 c, h;                   // the view: center, half extents
    float t = 0.f;               // its clock
    float mid = 0.f, peak = 0.f; // a verse, a chorus
    float flare = 0.f;           // a cleared row's breath
    float gather = 0.f;          // drawn together, before a drop
    float open = 1.f;            // how much of it there is
    float side[2] = {1.f, 1.f};  // how much of it the blocks give, on the right, on the left
    double beat = 0.0;
    float foot = -9.f, tall = 1.f; // where it leaves the stack, half its height there
    vec4 clear;                  // (uClear)
    float free = 4.6f, way = 1.f; // how far it stays level, then up (1), or down (an upright window: the room is under the well)
};

class Silk {
public:
    void init() {
        prog_ = ugl::program(SILK_VS, SILK_FS, "prism silk");
        glGenVertexArrays(1, &vao_);
        for (GLuint* b : {&grid_, &index_, &inst_}) glGenBuffers(1, b);
        glBindVertexArray(vao_);
        // the net: along, across (the folds are across)
        const int nu = 110, nv = 260;
        std::vector<float> v;
        std::vector<unsigned> ix;
        for (int j = 0; j <= nv; j++)
            for (int i = 0; i <= nu; i++) { v.push_back((float)i / nu); v.push_back((float)j / nv); }
        for (int j = 0; j < nv; j++)
            for (int i = 0; i < nu; i++) {
                const unsigned a = j * (nu + 1) + i, b = a + nu + 1;
                for (unsigned k : {a, a + 1, b + 1, a, b + 1, b}) ix.push_back(k);
            }
        indices_ = (int)ix.size();
        glBindBuffer(GL_ARRAY_BUFFER, grid_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * sizeof(unsigned), ix.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, inst_);
        for (int i = 0; i < 3; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, i == 2 ? 2 : 4, GL_FLOAT, GL_FALSE, sizeof(Sheet), (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
        glBindVertexArray(0);
    }
    void resize(int w, int h) {
        target_.destroy();
        ms_.destroy();
        const int lines = std::max(1, std::min(h, (gfx::effectsLow() ? 480 : 720) * (h > w ? 16 : 9) / 9)), wide = std::max(1, (int)std::lround((double)w * lines / h));
        target_.create(wide, lines, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
        glBindTexture(GL_TEXTURE_2D, target_.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenerateMipmap(GL_TEXTURE_2D);
        ms_.create(wide, lines, gfx::effectsLow() ? 2 : 4); // (the folds' edges, smooth)
    }
    void destroy() {
        target_.destroy();
        ms_.destroy();
        if (prog_) glDeleteProgram(prog_);
        if (vao_) glDeleteVertexArrays(1, &vao_);
        for (GLuint b : {grid_, index_, inst_}) if (b) glDeleteBuffers(1, &b);
        prog_ = vao_ = grid_ = index_ = inst_ = 0;
    }
    GLuint texture() const { return target_.tex; }

    void draw(const State& s, const vec3 (&play)[14]) {
        ms_.bind();
        glClearColor(0.f, 0.f, 0.f, 0.f);
        glClear(GL_COLOR_BUFFER_BIT);
        // (drawn together before a drop, it stays till the hit: the diamond takes it)
        const float on = s.open * (1.f - 0.55f * smoothstepf(0.4f, 1.f, s.gather));
        if (on > 0.001f) {
            // every two beats a swell runs through it, softly
            const float beat = (float)(s.beat - std::floor(s.beat / 2.0) * 2.0);
            const float swell = s.mid * (0.5f + 0.5f * s.peak) * std::exp(-beat * 1.6f) * smoothstepf(0.f, 0.2f, beat);
            Sheet v[4];
            int n = 0;
            for (int i = 0; i < 4; i++) {
                const float side = i & 1 ? -1.f : 1.f, from = s.side[i & 1], k = (i < 2 ? 1.f : 0.7f * s.peak) * from;
                if (k < 0.01f && (warm_ || i >= 2)) continue; // (drawn once at the start, unseen: the driver builds it then, not at the first piece)
                const float way = s.way * (i < 2 ? 0.42f : 0.72f) + 0.14f * std::sin(s.t * 0.12f + i * 1.9f);
                const float wide = (i < 2 ? 1.05f : 0.75f) + 0.25f * s.peak + 0.12f * std::sin(s.t * 0.17f + i);
                v[n++] = {{side * 5.f, s.foot, s.tall, side},
                          {way, wide * (0.40f + 0.60f * from), k * on * (0.30f + 0.04f * s.mid + 0.07f * s.peak) * (1.f + 0.30f * swell + 0.6f * s.flare), i < 2 ? 0.f : 0.06f},
                          {0.13f + 0.27f * i, 0.80f + 0.16f * s.mid + 0.16f * s.peak + 0.16f * swell}};
            }
            glEnable(GL_BLEND);
            glBlendEquation(GL_FUNC_ADD);
            glBlendFunc(GL_ONE, GL_ONE);
            glUseProgram(prog_);
            ugl::set4f(prog_, "uView", s.c.x, s.c.y, s.h.x, s.h.y);
            ugl::set3f(prog_, "uTime", vec3(s.t, s.gather, s.free));
            ugl::set4f(prog_, "uClear", s.clear.x, s.clear.y, s.clear.z, s.clear.w);
            glUniform3fv(ugl::U(prog_, "uPal"), 14, &play[0].x);
            glBindVertexArray(vao_);
            glBindBuffer(GL_ARRAY_BUFFER, inst_);
            glBufferData(GL_ARRAY_BUFFER, sizeof(Sheet) * n, v, GL_STREAM_DRAW);
            if (n) glDrawElementsInstanced(GL_TRIANGLES, indices_, GL_UNSIGNED_INT, nullptr, n);
            warm_ = true;
            glDisable(GL_BLEND);
        }
        ms_.resolve(target_);
        glBindTexture(GL_TEXTURE_2D, target_.tex);
        glGenerateMipmap(GL_TEXTURE_2D);
    }

private:
    struct Sheet { float at[4], out[4], wave[2]; };
    GLuint prog_ = 0, vao_ = 0, grid_ = 0, index_ = 0, inst_ = 0;
    int indices_ = 0;
    bool warm_ = false;
    ugl::Target target_;
    ugl::MsTarget ms_;
};

} // namespace prism_silk
