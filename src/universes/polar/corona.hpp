#pragma once
// POLAR NIGHT's drop: the aurora bursts straight overhead, crowns of rays rushing out from one point behind the board,
// a new one on every beat, a taller one on the bars, the snow giving them back. It rebuilds the world behind the well
// at the full resolution from the usual one (skyT_), so nothing is ever drawn over the board.
#include <algorithm>
#include <cmath>
#include <string>

#include "ugl.hpp"
#include "universe.hpp"
#include "universes/polar/shaders.hpp"

namespace polar_corona {

// The usual world (uSky: linear HDR, its alpha 0 the sky, 0.5 the ranges, 1 the snowfield), and the drop's from it.
inline const char* WORLD_GLSL = R"(
uniform float uTanH, uAspect, uPitch, uSeed, uTime;
uniform float uOn, uIn, uHit, uB;   // how far in (0..1), 1 until the drop leaves, seconds and beats since its first beat
uniform float uFreeze;              // slow motion
uniform vec3 uSnow, uAurA, uAurB, uAurC;
// where a direction of the world falls on the screen (half heights from the middle)
vec2 screenOf(vec3 d) {
    float cp = cos(uPitch), sp = sin(uPitch);
    float z = max(dot(d, vec3(0.0, sp, -cp)), 1e-3);
    return vec2(d.x, dot(d, vec3(0.0, cp, sp))) / (z * uTanH);
}
vec3 aurRamp(float h) { return h < 0.45 ? mix(uAurA, uAurB, h / 0.45) : mix(uAurB, uAurC, min((h - 0.45) / 0.55, 1.0)); }
vec3 hush(vec3 c) { return mix(c, vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))) * vec3(0.85, 0.95, 1.12), uFreeze * 0.55); }
)";

inline const char* CORONA_FS = R"(in vec2 vUv;
out vec4 frag;
uniform sampler2D uSky, uNoise;
const vec2 C = vec2(0.0, 0.22);    // where the rays meet, behind the board
// The crowns, seen from right below: each beat opens one, a folded loop of curtain whose rays all point back to the
// meeting point; it rushes out a step on every beat. q: from there; soft: a blurred reflection.
vec3 crowns(vec2 q, float soft) {
    float r = length(q);
    vec2 dir = q / max(r, 1e-3);
    float open = 1.0 - pow(1.0 - clamp(uHit / 0.16, 0.0, 1.0), 3.0);
    r /= mix(0.12, 1.0, open) * mix(0.35, 1.0, max(uIn, uOn));
    vec3 acc = vec3(0.0);
    float b0 = floor(uB);
    for (int i = 0; i < 6; i++) {
        float born = b0 - float(i);
        float age = uB - born;
        float s = fract(born * 0.618 + uSeed);
        bool bar = mod(born + 400.0, 4.0) < 0.5;
        float go = float(i) + (1.0 - exp(-fract(uB) * 7.0)) * 0.72 + fract(uB) * 0.28;
        float R = 0.10 + 0.30 * go + 0.022 * go * go;
        // the folds: they turn slowly, each crown its own
        float fold = textureLod(uNoise, dir * 0.13 + s * 5.0 + uTime * 0.004, 0.0).r - 0.5;
        float fold2 = textureLod(uNoise, dir * 0.31 + s * 9.0 - uTime * 0.006, 0.0).b - 0.5;
        R *= 1.0 + 1.45 * fold + 0.34 * fold2;
        float d = R - r;                                            // inside the loop: up along the rays
        float len = (bar ? 0.75 : 0.36) * (0.45 + 0.25 * go);
        float e = (0.012 + 0.03 * soft) * (1.0 + go * 0.5);
        float inside = smoothstep(-e, e, d);
        vec2 u = dir * (1.0 + 0.10 * fold2);
        float r1 = textureLod(uNoise, u * 0.42 + s * 3.0 + uTime * 0.003, soft * 2.0).r;
        float r2 = textureLod(uNoise, u * 1.35 + s * 7.0 - uTime * 0.005, soft * 3.0).b;
        float rays = 0.10 + 1.6 * smoothstep(0.36, 0.80, r1 * 0.55 + r2 * 0.55);
        float h = max(d, 0.0) / len;
        float prof = exp(-h * mix(2.6, 1.5, clamp(r1 * 1.6 - 0.4, 0.0, 1.0)));
        float w = smoothstep(0.0, 0.35, go) * (1.0 - smoothstep(4.6, 6.0, go)) * (bar ? 1.35 : 0.8);
        vec3 c = aurRamp(clamp(h * 0.75, 0.0, 1.0)) * rays * prof;
        c += mix(uAurA, vec3(1.0), 0.25) * exp(-abs(d) / (e * 1.8)) * (0.35 + 0.8 * rays) * 0.55;   // its bright lower edge
        acc += c * inside * w;
    }
    // the meeting point itself: a soft heart of rays
    acc += mix(uAurC, uAurB, 0.4) * exp(-r * 2.6) * 0.35;
    return acc * 0.39;
}
void main() {
    vec4 base = texture(uSky, vUv);
    vec3 col = base.rgb;
    vec2 p = (vUv * 2.0 - 1.0) * vec2(uAspect, 1.0);
    vec3 rd = worldDir(vUv, uTanH, uAspect, uPitch);
    float sky = 1.0 - smoothstep(0.08, 0.4, base.a), snow = smoothstep(0.7, 0.95, base.a);
    float k = smoothstep(0.0, 1.0, uOn);
    if (sky > 0.0) {
        vec3 c = crowns(p - C, 0.0) * (0.55 + 0.45 * smoothstep(0.0, 0.22, rd.y));
        c *= mix(0.35, 1.0, smoothstep(0.32, 0.52, abs(p.x)));   // (behind the board: its ice stays dark)
        col += sky * k * c;
    }
    if (sky < 1.0) {
        // the snow gives the sky back, the crowns running down it toward us
        vec2 m = screenOf(vec3(rd.x, abs(rd.y) * 2.2 + 0.06, rd.z));
        vec3 c = crowns(m - C, 1.0);
        float g = textureLod(uNoise, rd.xz / max(abs(rd.y), 0.01) * vec2(0.05, 0.12), clamp(-log2(max(abs(rd.y), 0.004)) - 1.0, 0.0, 6.0)).r;
        vec3 lit = uSnow * c * (0.45 + 0.7 * g) * mix(0.35, 0.8, snow);
        col += (1.0 - sky) * k * lit;
    }
    frag = vec4(mix(base.rgb, hush(col), k), 1.0);
}
)";

} // namespace polar_corona

class PolarCorona {
public:
    struct View {
        int w, h, skyH;
        float tanH, aspect, pitch, seed, slow;
        GLuint sky, noise;
        vec3 snow, aurA, aurB, aurC;
    };
    void init() {
        prog_ = ugl::program(ugl::FULLSCREEN_VS,
                             (std::string("#version 330 core\n") + polar_shaders::COMMON_GLSL + polar_corona::WORLD_GLSL + polar_corona::CORONA_FS).c_str(), "polar corona");
    }
    void destroy() {
        if (prog_) glDeleteProgram(prog_);
        out_.destroy();
    }
    void hit(float strength) {
        in_ = fresh_ = true;
        hitT_ = strength < 0.9f ? 1.f : 0.f; // (a universe coming in during the drop: already there)
        if (hitT_ > 0.f) on_ = 1.f;
    }
    void leave() { in_ = false; }
    float amount() const { return on_ * on_ * (3.f - 2.f * on_); }

    // dt: real seconds (the scene is not paused); wdt: the world's (slow motion).
    void step(const MusicState& music, float dt, float wdt) {
        if (!in_ && on_ <= 0.f) return;
        if (fresh_) b0_ = std::floor(music.beat + 0.5); // the drop's first beat: the beat the song is on
        fresh_ = false;
        hitT_ += dt;
        on_ = in_ ? std::min(1.f, on_ + dt / 0.09f) : std::max(0.f, on_ - dt);
        time_ += wdt;
        b_ = std::max(0.f, (float)(music.beat - b0_));
    }

    // The world with the drop in it: a texture of the full resolution, with its mipmaps.
    GLuint draw(const View& v) {
        using namespace ugl;
        if (out_.w != v.w || out_.h != v.h) {
            out_.create(v.w, v.h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
            glBindTexture(GL_TEXTURE_2D, out_.tex);
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        }
        glDisable(GL_BLEND);
        out_.bind();
        glUseProgram(prog_);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, v.noise);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, v.sky);
        set1i(prog_, "uSky", 0);
        set1i(prog_, "uNoise", 1);
        set1f(prog_, "uTanH", v.tanH);
        set1f(prog_, "uAspect", v.aspect);
        set1f(prog_, "uPitch", v.pitch);
        set1f(prog_, "uSeed", v.seed);
        set1f(prog_, "uTime", time_);
        set1f(prog_, "uOn", on_);
        set1f(prog_, "uIn", in_ ? 1.f : 0.f);
        set1f(prog_, "uHit", hitT_);
        set1f(prog_, "uB", b_);
        set1f(prog_, "uFreeze", v.slow * v.slow * (3.f - 2.f * v.slow));
        set3f(prog_, "uSnow", v.snow);
        set3f(prog_, "uAurA", v.aurA);
        set3f(prog_, "uAurB", v.aurB);
        set3f(prog_, "uAurC", v.aurC);
        drawFullscreen();
        glBindTexture(GL_TEXTURE_2D, out_.tex);
        glGenerateMipmap(GL_TEXTURE_2D);
        return out_.tex;
    }
    // How much sharper than the usual world the texture is, in mip levels.
    static float lod(const View& v) { return std::log2((float)v.h / std::max(1, v.skyH)); }

private:
    GLuint prog_ = 0;
    ugl::Target out_;
    bool in_ = false, fresh_ = false;
    float on_ = 0.f, hitT_ = 0.f, b_ = 0.f, time_ = 0.f; // how far in (0: none), seconds and beats since the first beat
    double b0_ = 0.0;
};
