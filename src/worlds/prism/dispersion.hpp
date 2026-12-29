#pragma once
// PRISM's drop: dispersion. Over the seconds before it the silk turns white where it is; the hit parts it into seven sheets of
// pure color, as a prism does, struck wide open again every two beats, a pulse of light running out along them; at its end
// they close and the silk's own colors come back. Each sheet is the silk's own net (silk.hpp) in one color: all seven alike they
// make white, their angles apart the spectrum (the variant's). Drawn into one buffer of at most 720 lines, with its halo
// (mipmaps), and laid over the room: nothing in the well, nor over the HUD. The blocks show it through their glass, in their
// own color (shaders.hpp, uThrough).
#include <algorithm>
#include <cmath>
#include <vector>

#include "ugl.hpp"

namespace prism_drop {

inline const char* SHEETS_VS = R"(#version 330 core
layout(location = 0) in vec2 aUv;    // along (0 at the stack .. 1), across
uniform vec4 uView;
uniform vec4 uClear;                 // the HUD's columns, as the silk's
uniform vec4 uAt;                    // the clock, how far it goes free, its foot, half its height there
uniform vec4 uWay;                   // the way up, how far the colors part, how deep the folds, a sheet's width
uniform vec4 uRun;                   // the pulse running out along it: where, how strong; how much light on the right, on the left
uniform vec3 uPal[7];
centroid out vec3 vC;
void main() {
    float side = (gl_InstanceID & 1) == 0 ? 1.0 : -1.0, i = (float(gl_InstanceID / 2) - 3.0) / 3.0, part = uWay.y;
    float seed = side > 0.0 ? 0.13 : 0.40;
    float s = aUv.x, v = aUv.y, t = uAt.x * 0.30 + seed * 20.0;
    float f = 0.0, ft = 0.0;
    for (int k = 0; k < 6; k++) {
        float q = float(k), w = 5.2 + 5.3 * q, A = uWay.z / w * (1.0 - 0.13 * q) * (0.45 + 0.55 * s);
        float ph = w * v + s * (2.6 - 0.9 * q) * (k == 1 ? -1.7 : 1.7) + t * (0.55 + 0.21 * q) * (k == 2 ? -1.0 : 1.0) + q * 2.1 + seed * 7.0;
        ph += i * part * (0.9 + 0.35 * q) * s * 1.6; // (each color its own bend: apart, they fold apart)
        f += A * sin(ph);
        ft += A * w * cos(ph);
    }
    float r = 27.0 * pow(s, 1.15);
    float free = smoothstep(uAt.y, uAt.y + 9.0, r);
    float wide = mix(1.05, uWay.w, part);
    float a = mix(uClear.w + (v - 0.5 + f) * wide * 0.30 + i * part * 0.05,
                  uWay.x + 0.10 * side * sin(t * 0.7) - i * part * 0.70 + wide * (v - 0.5 + f) + s * s * 0.55 * sin(t * 0.31 + 1.0) + 0.35 * s, free);
    vec2 p = vec2(5.0 * side, uAt.z + (v - 0.5) * 2.0 * uAt.w) + vec2(cos(a) * side, sin(a)) * r;
    float across = smoothstep(0.0, 0.16, v) * (1.0 - smoothstep(0.84, 1.0, v));
    float along = smoothstep(0.0, 0.05, s) * (0.30 + 0.70 * exp(-s * 1.5)) * (1.0 - smoothstep(0.62, 1.0, s));
    float I = across * along * 0.85 * pow(1.0 / (abs(1.0 + ft) + 0.085), 1.28);
    float run = (s - uRun.x) / 0.07;
    I *= 1.0 + uRun.y * exp(-run * run);
    float away = max(abs(p.x) - 5.0 - uClear.x, 0.0), line = (side > 0.0 ? uClear.z : uClear.y) + 0.55 * away * away;
    I *= 1.0 - smoothstep(line - 1.1 - 2.6 * away, line + 0.3, p.y);
    I *= mix(clamp(I, 0.0, 1.2), 1.0, smoothstep(0.0, 0.35, part)) * mix(1.0, mix(0.6, 1.0, free), part);
    vC = uPal[gl_InstanceID / 2] * (I * (side > 0.0 ? uRun.z : uRun.w));
    gl_Position = vec4((p - uView.xy) / uView.zw, 0.0, 1.0);
}
)";
inline const char* SHEETS_FS = R"(#version 330 core
centroid in vec3 vC;
out vec4 frag;
void main() { frag = vec4(max(vC, 0.0), 1.0); }
)";

inline const char* LAY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec4 uView, uVeil;
uniform vec3 uK;      // how much, its halo, what is too faint to show
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    if (abs(p.x) < uVeil.z && p.y > uVeil.y) { frag = vec4(0.0); return; }
    vec3 c = textureLod(uTex, vUv, 0.0).rgb + (textureLod(uTex, vUv, 2.5).rgb * 0.30 + textureLod(uTex, vUv, 4.2).rgb * 0.30 + textureLod(uTex, vUv, 5.6).rgb * 0.22) * uK.y;
    float m = max(c.r, max(c.g, c.b));
    if (m > 1e-4) {
        float warm = clamp((c.r - c.b) / m, 0.0, 1.0) * step(c.b, c.g);
        c.g *= mix(1.0, mix(0.25, 1.0, smoothstep(0.05, 0.75, m)), warm);
        c *= pow(max(c / m, vec3(1e-3)), vec3(0.8 * (1.0 - smoothstep(0.0, 0.5, m)))) * m / (m + uK.z);
    }
    c /= 1.0 + 0.22 * max(c.r, max(c.g, c.b));
    // (less behind the section's name)
    vec2 k = vec2(uView.x - uView.z, uView.y);
    float t = (1.0 - smoothstep(6.0, 9.5, p.x - k.x)) * smoothstep(uView.w - 2.6, uView.w - 1.2, abs(p.y - k.y) + (p.y < k.y ? 1.0 : 0.2));
    c *= mix(1.0, 0.25, t);
    c *= 0.30 + 0.70 * smoothstep(0.0, 1.5, max(abs(p.x) - uVeil.z, uVeil.y - p.y));
    frag = vec4(c * uK.x, 0.0);
}
)";

struct View { vec2 c, h; vec4 veil, clear; float free, way, foot, tall, side[2]; vec3 white; }; // (way: how far up it goes, once free)

class Dispersion {
public:
    float k = 0.f;   // the drop's light, 0..1
    float pre = 0.f; // made ready, before it, and all through it: 0..1
    bool shows() const { return k > 0.002f || pre > 0.002f; }
    GLuint texture() const { return target_.tex; }

    void init() {
        prog_ = ugl::program(SHEETS_VS, SHEETS_FS, "prism dispersion");
        lay_ = ugl::program(ugl::FULLSCREEN_VS, LAY_FS, "prism light over");
        const int nu = 80, nv = 200;
        std::vector<float> v;
        std::vector<unsigned> ix;
        for (int j = 0; j <= nv; j++) for (int i = 0; i <= nu; i++) { v.push_back((float)i / nu); v.push_back((float)j / nv); }
        for (int j = 0; j < nv; j++)
            for (int i = 0; i < nu; i++) {
                const unsigned a = j * (nu + 1) + i, b = a + nu + 1;
                for (unsigned q : {a, a + 1, b + 1, a, b + 1, b}) ix.push_back(q);
            }
        count_ = (int)ix.size();
        glGenVertexArrays(1, &vao_); glGenBuffers(1, &grid_); glGenBuffers(1, &index_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, grid_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * sizeof(unsigned), ix.data(), GL_STATIC_DRAW);
        glBindVertexArray(0);
    }
    void resize(int w, int h) {
        target_.destroy();
        ms_.destroy();
        const int most = gfx::effectsLow() ? 480 : gfx::light() ? 600 : 720;
        const int lines = std::max(1, std::min(h, most * (h > w ? 16 : 9) / 9)), wide = std::max(1, (int)std::lround((double)w * lines / h));
        target_.create(wide, lines, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
        glBindTexture(GL_TEXTURE_2D, target_.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenerateMipmap(GL_TEXTURE_2D);
        ms_.create(wide, lines, gfx::effectsLow() ? 2 : 4);
        warm_ = false;
    }
    void destroy() {
        for (GLuint* p : {&prog_, &lay_}) { if (*p) glDeleteProgram(*p); *p = 0; }
        if (vao_) { glDeleteVertexArrays(1, &vao_); glDeleteBuffers(1, &grid_); glDeleteBuffers(1, &index_); vao_ = 0; }
        target_.destroy(); ms_.destroy();
    }

    void update(bool on, double beat, float secPerBeat, float dt, float toDrop) {
        const bool soon = !on && toDrop >= 0.f && toDrop < SOON;
        if (k < 0.004f && (on || soon)) beat0_ = std::round(beat + (on ? 0.0 : toDrop / secPerBeat));
        const float want = on ? 1.f : soon ? smoothstepf(SOON, 0.15f, toDrop) : 0.f;
        pre += (want - pre) * (1.f - std::exp(-dt * (want > pre ? 9.f : 2.2f)));
        if (on) k = std::min(1.f, k + dt / 0.09f);
        else k *= std::exp(-dt * 2.0f);
        if (!on && k < 0.0015f) k = 0.f;
        if (!on && want <= 0.f && pre < 0.0015f) pre = 0.f;
        on_ += ((on ? 1.f : 0.f) - on_) * (1.f - std::exp(-dt * (on ? 9.f : 2.0f)));
        beat_ = (float)(beat - beat0_);
        spb_ = secPerBeat;
        // the clock, quicker in the drop and in a rush after each beat
        const float e = beat_ - std::floor(beat_);
        clock_ += dt * (0.7f + on_ * (0.9f + 2.6f * std::exp(-e * 4.f)));
    }

    // Into its own buffer (once at the start too: nothing drawn for the first time in a drop).
    void make(const View& v, const vec3 (&play)[7]) {
        using namespace ugl;
        if (!shows() && warm_) return;
        warm_ = true;
        // seven sheets that make white together
        vec3 pal[7], sum(0.f);
        for (auto& c : play) sum = sum + c;
        const float whole = std::max(sum.x, std::max(sum.y, sum.z));
        auto even = [&](float w, float c) { return std::clamp(w * whole / std::max(c, 1e-3f), 0.6f, 1.7f) * 1.7f / whole; };
        const vec3 bal(even(v.white.x, sum.x), even(v.white.y, sum.y), even(v.white.z, sum.z));
        for (int i = 0; i < 7; i++) pal[i] = lerp(v.white * (1.f / 7.f), play[i] * bal, saturate(on_ * 1.2f));
        const float half = (beat_ * 0.5f - std::floor(beat_ / 2.f)) * 2.f * spb_; // seconds since the last pair of beats began
        const float open = on_ * (0.55f + 0.45f * std::exp(-half * 1.3f) * smoothstepf(0.f, 0.16f, half));
        const float light = 0.55f * pre * (1.f - 0.2f * on_) + 0.33f * on_;
        ms_.bind();
        glClearColor(0.f, 0.f, 0.f, 0.f);
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(prog_);
        set4f(prog_, "uView", v.c.x, v.c.y, v.h.x, v.h.y);
        set4f(prog_, "uClear", v.clear.x, v.clear.y, v.clear.z, v.clear.w);
        set4f(prog_, "uAt", clock_, v.free, v.foot, v.tall);
        set4f(prog_, "uWay", v.way + 0.10f * on_ * std::sin(beat_ * PI / 8.f), open, 0.95f, 0.46f);
        set4f(prog_, "uRun", half * 0.95f, 1.6f * on_, light * (0.35f + 0.65f * v.side[0]), light * (0.35f + 0.65f * v.side[1]));
        glUniform3fv(U(prog_, "uPal"), 7, &pal[0].x);
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_ONE, GL_ONE);
        glBindVertexArray(vao_);
        glDrawElementsInstanced(GL_TRIANGLES, count_, GL_UNSIGNED_INT, nullptr, 14);
        glDisable(GL_BLEND);
        ms_.resolve(target_);
        glBindTexture(GL_TEXTURE_2D, target_.tex);
        glGenerateMipmap(GL_TEXTURE_2D);
    }

    // Laid over the room drawn in `scene`.
    void draw(const ugl::Target& scene, const View& v, float mul) {
        using namespace ugl;
        if (!shows()) return;
        scene.bind();
        glUseProgram(lay_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, target_.tex);
        set1i(lay_, "uTex", 0);
        set4f(lay_, "uView", v.c.x, v.c.y, v.h.x, v.h.y);
        set4f(lay_, "uVeil", v.veil.x, v.veil.y, v.veil.z, v.veil.w);
        set3f(lay_, "uK", vec3(1.6f * mul, 0.7f, 0.22f));
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_ONE, GL_ONE);
        drawFullscreen();
        glDisable(GL_BLEND);
    }

private:
    static constexpr float SOON = 2.8f; // how long before a drop the silk starts turning white (seconds of the song)
    int count_ = 0;
    GLuint prog_ = 0, lay_ = 0, vao_ = 0, grid_ = 0, index_ = 0;
    ugl::Target target_;
    ugl::MsTarget ms_;
    bool warm_ = false;
    float on_ = 0.f, beat_ = 0.f, spb_ = 0.46f, clock_ = 0.f;
    double beat0_ = 0.0;
};

} // namespace prism_drop
