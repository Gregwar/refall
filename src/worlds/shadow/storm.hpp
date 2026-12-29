#pragma once
// SHADOW's drop: glass pieces tumbling in the air between the lamp and the wall. The lamp opens wide, its light turned to
// the variant's second color, and the pieces' giant see-through shadows rush out over the walls on both sides, a lunge on
// every beat, a longer one on each bar; they shrink back to the lamp a second after the drop. All of it stands outside the
// well (its posts are the seam): the board, lit by the lamp itself, never changes, and the shadows are washed out in the
// lit circle, under the HUD's columns.
#include <algorithm>
#include <cmath>
#include <vector>

#include "mathutil.hpp"
#include "ugl.hpp"
#include "universe.hpp"

namespace shadow_storm {

// The casters' shadows: what each face of the glass lets through, multiplied together.
inline const char* CAST_VS = R"(#version 330 core
layout(location = 0) in vec4 aA; // on the wall, on the face (-1..1)
layout(location = 1) in vec4 aB; // what it lets through, its rims (which sides)
uniform vec4 uView;
out vec2 vF;
flat out vec4 vB;
void main() { vF = aA.zw; vB = aB; gl_Position = vec4((aA.xy - uView.xy) / uView.zw, 0.0, 1.0); }
)";
inline const char* CAST_FS = R"(#version 330 core
in vec2 vF;
flat in vec4 vB;
out vec4 frag;
void main() {
    int m = int(vB.w + 0.5);
    float e = 1.0;
    if ((m & 1) != 0) e = min(e, 1.0 - vF.x);
    if ((m & 2) != 0) e = min(e, 1.0 + vF.x);
    if ((m & 4) != 0) e = min(e, 1.0 - vF.y);
    if ((m & 8) != 0) e = min(e, 1.0 + vF.y);
    // (glass: its edges bend the light away, a bright seam inside them)
    float rim = smoothstep(0.17, 0.07, e);
    // (its edges gather the light: their brightness apart, 1 - alpha)
    float line = smoothstep(0.16, 0.04, e);
    frag = vec4(vB.rgb * mix(1.0, 0.8, rim), 1.0 - 0.6 * line);
}
)";

inline float backOut(float t) { t = saturate(t) - 1.f; return 1.f + 2.4f * t * t * t + 1.4f * t * t; }
inline float cubicOut(float t) { t = 1.f - saturate(t); return 1.f - t * t * t; }

class Storm {
public:
    float env = 0.f; // the drop's look: 0 .. 1 in a fifth of a second, back over its last second
    vec3 col;        // the lamp's light on the wall opened wide, and on the model

    void init() {
        prog_ = ugl::program(CAST_VS, CAST_FS, "shadow drop casters");
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        for (int i = 0; i < 2; i++) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 8, (void*)(sizeof(float) * 4 * i));
        }
        glBindVertexArray(0);
    }
    void resize(int w, int h, vec2 viewC, vec2 viewH) {
        vc_ = viewC; vh_ = viewH;
        const int cw = std::max(8, w / 2), ch = std::max(8, h / 2);
        castMs_.destroy(); castT_.destroy();
        castMs_.create(cw, ch, 4, GL_RGBA8);
        castT_.create(cw, ch, GL_RGBA8);
    }
    void destroy() {
        castMs_.destroy(); castT_.destroy();
        glDeleteProgram(prog_);
        glDeleteVertexArrays(1, &vao_);
        glDeleteBuffers(1, &vbo_);
    }
    void hit() { fresh_ = true; on_ = true; }
    void end() { on_ = false; }

    void step(const MusicState& music, float dt, uint64_t seed) {
        if (fresh_) {
            fresh_ = false;
            age_ = 0.f; out_ = 0.f; beat_ = 0.f;
            beat0_ = std::round(music.beat);
            rng_ = Rng(seed ^ 0xD20Full);
            throwGlass();
        }
        if (!on_) out_ = std::min(1.f, out_ + dt / 0.95f);
        age_ += dt;
        if (music.hasSong) beat_ = std::max(beat_, (float)(music.beat - beat0_));
        else beat_ += dt * 2.f;
        const float back = 1.f - out_;
        env = out_ >= 1.f ? 0.f : saturate(age_ / 0.22f) * smoothstepf(0.f, 0.75f, back);
        gather_ = smoothstepf(0.f, 1.f, back); // (the pieces come home a little before the light)
        const float b = std::max(0.f, beat_), bi = std::floor(b), bf = b - bi;
        beatS_ = bi + backOut(bf / 0.42f);
        beatPlain_ = bi + cubicOut(bf / 0.8f);
        bar_ = std::floor(b / 4.f);
        barS_ = cubicOut((b - bar_ * 4.f) / 1.2f);
    }

    // Before the wall: the lamp's light opened wide (l1 its own, l2 the variant's second color), the shadows (gel: what
    // each piece's glass lets through).
    void cast(const vec3& l1, const vec3& l2, const vec3* gel) {
        if (env <= 0.f) return;
        col = lerp(l1, l2 * (std::max(0.02f, ugl::luma(l1)) / std::max(0.01f, ugl::luma(l2))), 0.8f) * 0.17f;
        cv_.clear();
        castGlass(gel);
        castMs_.bind();
        glClearColor(1, 1, 1, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        if (!cv_.empty()) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_DST_COLOR, GL_ZERO);
            glUseProgram(prog_);
            ugl::set4f(prog_, "uView", vc_.x, vc_.y, vh_.x, vh_.y);
            glBindVertexArray(vao_);
            glBindBuffer(GL_ARRAY_BUFFER, vbo_);
            glBufferData(GL_ARRAY_BUFFER, cv_.size() * sizeof(float), cv_.data(), GL_STREAM_DRAW);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(cv_.size() / 8));
            glBindVertexArray(0);
            glDisable(GL_BLEND);
        }
        castMs_.resolve(castT_);
    }
    void wallUniforms(GLuint p) const {
        ugl::set1f(p, "uStorm", env);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, castT_.tex);
        ugl::set1i(p, "uCast", 1);
        glActiveTexture(GL_TEXTURE0);
    }

private:
    bool on_ = false, fresh_ = false;
    float age_ = 0.f, out_ = 1.f, gather_ = 0.f;
    float beat_ = 0.f, bar_ = 0.f, beatS_ = 0.f, beatPlain_ = 0.f, barS_ = 0.f; // the beat, the bar; their eased steps
    double beat0_ = 0.0;
    vec2 vc_, vh_{1, 1};
    Rng rng_{7};
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0;
    ugl::MsTarget castMs_;
    ugl::Target castT_;
    std::vector<float> cv_;

    struct Glass { float ang, off, z, spin, roll; vec3 axis; int type; };
    std::vector<Glass> glass_;
    void throwGlass() {
        glass_.clear();
        const int N = 24;
        for (int i = 0; i < N; i++) {
            Glass g;
            // (more to the sides than above: the screen is wide)
            const float t = (i * 0.618034f + 0.13f) - std::floor(i * 0.618034f + 0.13f);
            const float side = i % 2 ? 0.f : PI;
            g.ang = side + (t - 0.5f) * 2.1f;
            g.off = rng_.range(3.0f, 4.6f);
            g.z = (float)i / N;
            g.axis = normalize(vec3(rng_.range(-1.f, 1.f), rng_.range(-1.f, 1.f), rng_.range(-0.6f, 0.6f)));
            g.spin = rng_.range(0.5f, 0.9f) * (rng_.chance(0.5f) ? 1.f : -1.f);
            g.roll = rng_.uniform() * TAU;
            g.type = i % 7;
            glass_.push_back(g);
        }
    }
    static vec3 turn(const vec3& p, const vec3& a, float ang) {
        const float c = std::cos(ang), s = std::sin(ang);
        return p * c + cross(a, p) * s + a * (dot(a, p) * (1.f - c));
    }
    float glassZ(const Glass& g) const { // how near the lamp, 0..1: a step on each beat, a longer one on the bar
        const float z = g.z + (beatPlain_ + bar_ + barS_) / 11.f + age_ * 0.02f;
        return z - std::floor(z);
    }
    void castGlass(const vec3* gel) {
        static const int S[7][4][2] = {{{-3, 0}, {-1, 0}, {1, 0}, {3, 0}}, {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}}, {{-2, -1}, {0, -1}, {2, -1}, {0, 1}},
                                       {{-2, -1}, {0, -1}, {0, 1}, {2, 1}}, {{-2, 1}, {0, 1}, {0, -1}, {2, -1}}, {{-2, 1}, {-2, -1}, {0, -1}, {2, -1}},
                                       {{2, 1}, {-2, -1}, {0, -1}, {2, -1}}}; // (in half cells)
        const float burst = cubicOut(age_ / 0.16f);
        for (const Glass& g : glass_) {
            const float z = glassZ(g);
            const float mag = 0.55f + 5.2f * z * z * (0.45f + 0.55f * z) + 0.6f * z; // the shadow's size
            const float grow = burst * gather_;
            const float reach = (g.off + 0.8f) * (0.9f + 0.95f * mag) * grow;
            const float an = g.ang + 0.10f * std::sin(age_ * 0.7f + g.roll) + 0.12f * (bar_ + barS_);
            const vec2 c{std::cos(an) * reach, 0.3f + std::sin(an) * reach * 0.8f};
            const float size = (0.35f + 0.62f * mag) * (0.2f + 0.8f * grow);
            if (std::fabs(c.x) - 3.f * size > vh_.x || std::fabs(c.x) + 2.f * size < 5.3f) continue;
            // (coming in and leaving: clear glass)
            const float a = smoothstepf(0.02f, 0.16f, z) * smoothstepf(1.f, 0.86f, z) * saturate(grow * 1.6f);
            const vec3 G = gel[g.type];
            const float mx = std::max(G.x, std::max(G.y, G.z));
            vec3 t{std::sqrt(std::max(0.02f, G.x / mx)), std::sqrt(std::max(0.02f, G.y / mx)), std::sqrt(std::max(0.02f, G.z / mx))};
            t = t * 0.94f;
            t = lerp(vec3(1.f), t, a);
            const float ang = g.roll + g.spin * (0.9f * beatS_ + 0.5f * age_);
            face(S[g.type], g.axis, ang, c, size, t, a);
        }
    }
    void face(const int (*s)[2], const vec3& axis, float ang, vec2 c, float size, const vec3& t, float a) {
        auto put = [&](vec3 p, vec3& o) { o = turn(p, axis, ang); };
        const vec3 D[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        auto has = [&](int x, int y) { for (int j = 0; j < 4; j++) if (s[j][0] == x && s[j][1] == y) return true; return false; };
        for (int i = 0; i < 4; i++) {
            const vec3 o(s[i][0] * 0.5f, s[i][1] * 0.5f, 0.f);
            for (int d = 0; d < 6; d++) {
                const vec3 n = D[d];
                if (d < 4 && has(s[i][0] + (int)n.x * 2, s[i][1] + (int)n.y * 2)) continue;
                const vec3 u = d < 2 ? vec3(0, 1, 0) : vec3(1, 0, 0), v = d < 4 ? vec3(0, 0, 1) : vec3(0, 1, 0);
                int m = 0;
                auto open = [&](const vec3& w) { return std::fabs(w.z) > 0.5f || !has(s[i][0] + (int)w.x * 2, s[i][1] + (int)w.y * 2); };
                if (open(u)) m |= 1;
                if (open(u * -1.f)) m |= 2;
                if (open(v)) m |= 4;
                if (open(v * -1.f)) m |= 8;
                float q[4][4];
                const float K[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
                for (int k = 0; k < 4; k++) {
                    vec3 w;
                    put(o + n * 0.5f + u * (0.5f * K[k][0]) + v * (0.5f * K[k][1]), w);
                    const float f = size / (1.f - std::min(0.5f, 0.11f * w.z)); // (nearer the lamp: larger)
                    q[k][0] = c.x + w.x * f; q[k][1] = c.y + w.y * f; q[k][2] = K[k][0]; q[k][3] = K[k][1];
                }
                if (a < 0.5f) m = 0;
                for (int k : {0, 1, 2, 0, 2, 3})
                    for (float f : {q[k][0], q[k][1], q[k][2], q[k][3], t.x, t.y, t.z, (float)m}) cv_.push_back(f);
            }
        }
    }
};

} // namespace shadow_storm
