#pragma once
// LIGHTSOURCE's sky: a sea of clouds at night, lit by the blocks alone. The clouds are marched through at 540 lines at
// most, their billows and torn edges read from a small tiling 3D noise made once on the GPU (its mipmaps soften the
// far ones); few steps, shifted on each frame, blended into the last frames' picture where the drift and the eye have
// moved it.
#include <cmath>

#include "layout.hpp"
#include "mathutil.hpp"
#include "ugl.hpp"

namespace lightsource_clouds {

// One slice of the noise (64 x 64 x 64, tiling). r: billows (a smooth noise swollen by round cells), g: finer cells,
// for the edges, b: a smooth noise, wide.
inline const char* NOISE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform float uZ;
vec3 h33(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33);
    return fract((p.xxy + p.yxx) * p.zyx);
}
float cells(vec3 p, float n) { // 1 at a cell's heart, 0 far from all
    p *= n; vec3 i = floor(p), f = p - i; float d = 1.0;
    for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) for (int z = -1; z <= 1; z++) {
        vec3 o = vec3(x, y, z), q = o + h33(mod(i + o, n) + n * 1.7) - f;
        d = min(d, dot(q, q));
    }
    return 1.0 - sqrt(d);
}
float grad(vec3 p, float n) {
    p *= n; vec3 i = floor(p), f = p - i, u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    float r[8];
    for (int k = 0; k < 8; k++) {
        vec3 o = vec3(k & 1, (k >> 1) & 1, k >> 2);
        r[k] = dot(h33(mod(i + o, n) + n * 3.1) * 2.0 - 1.0, f - o);
    }
    return mix(mix(mix(r[0], r[1], u.x), mix(r[2], r[3], u.x), u.y), mix(mix(r[4], r[5], u.x), mix(r[6], r[7], u.x), u.y), u.z);
}
void main() {
    vec3 p = vec3(vUv, uZ);
    float s = 0.5 + 0.62 * (grad(p, 4.0) + 0.5 * grad(p, 8.0) + 0.25 * grad(p, 16.0));
    float w = 0.62 * cells(p, 4.0) + 0.26 * cells(p, 8.0) + 0.12 * cells(p, 16.0);
    float e = 0.62 * cells(p, 6.0) + 0.27 * cells(p, 12.0) + 0.11 * cells(p, 22.0);
    frag = vec4(clamp((w - 0.18) * 1.55 * (0.70 + 0.6 * s), 0.0, 1.0), clamp(e, 0.0, 1.0), clamp(0.5 + 1.1 * (grad(p, 3.0) + 0.4 * grad(p, 7.0)), 0.0, 1.0), 1.0);
}
)";

inline const char* CLOUDS_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag; // the light; how far it comes from, on average (0: the empty sky)
uniform vec4 uView;
uniform vec3 uEye, uEye0;      // the eye, and the last frame's
uniform vec3 uHue[3];          // the stack's two sides, the falling piece: their light
uniform vec3 uNear;            // the falling piece
uniform vec2 uLamp;            // the blocks' middle
uniform float uReach, uFront, uOpen, uTime, uSwell, uSwing, uGlide, uGlide0, uBass, uRise, uWave, uShift, uBlend;
uniform int uSteps;
uniform bool uLow;
uniform sampler3D uNoise;
uniform sampler2D uLast;
float far01(float r) { return smoothstep(26.0, 190.0, r); }
// the sea's height: low round the well, in banks beyond, in tiers toward the horizon; it heaves, slowly
float top(vec2 x, float r) {
    vec2 g = vec2(x.x, x.y - uGlide);
    float a = textureLod(uNoise, vec3(g.x * 0.0017, 0.31, g.y * 0.0017), 1.0).b, b = textureLod(uNoise, vec3(g.x * 0.0006 + 0.4, 0.77, g.y * 0.0006), 1.0).b;
    float t = mix(-9.5, -15.0 + 34.0 * smoothstep(0.36, 0.78, a) - uRise * 15.0, far01(r)) - uRise * 1.5;
    t += smoothstep(170.0, 900.0, r) * (2.0 + 104.0 * smoothstep(0.44, 0.78, b));
    return t + (1.6 + 2.6 * uBass) * (1.0 + 0.004 * r) * sin(2.6 * log(1.0 + r / 30.0) - uSwell * 0.5);
}
float cloud(vec3 p, bool fine, float lod) {
    float r = length(p.xz), t = top(p.xz, r), deep = (t - p.y) / (19.0 + 0.040 * r);
    if (deep <= 0.0) return 0.0;
    vec3 g = vec3(p.x + uTime * 0.6, p.y, p.z - uGlide);
    float c = min(deep, 1.0), n = textureLod(uNoise, g * 0.0105, lod).r;
    float d = clamp((n - 1.0 + 1.30 * c) * 2.8, 0.0, 1.0);
    if (fine && d > 0.0 && d < 0.9) {
        float e = textureLod(uNoise, (g + vec3(uTime * 0.5, uTime * -0.35, 0.0)) * 0.034, lod + 0.4).g;
        d = clamp(d - (1.0 - d) * e * 0.95 / (1.0 + 0.0022 * r), 0.0, 1.0);
    }
    return d;
}
// How much of the blocks' light comes this far: close by in the calm; in a drop it travels to the horizon, and rolls
// away in long swells, one a bar.
float reach(float d) {
    float a = 1.0 / (1.0 + pow(d / uReach, 2.4));
    float b = (1.0 - smoothstep(uFront * 0.25, uFront, d)) / (1.0 + d / 1500.0) * 0.78 * (1.0 + (0.34 + 0.2 * uBass) * sin(2.9 * log(1.0 + d / 45.0) - uSwell));
    float w = log((d + 12.0) / (uWave + 12.0)) / 0.38; // (a drop right after a drop: one more wave runs out)
    b *= 1.0 + 0.8 * exp(-w * w) * step(1.0, uWave) * (1.0 - smoothstep(500.0, 1500.0, uWave));
    return a + max(b - a, 0.0) * uOpen * smoothstep(5.0, 95.0, d);
}
vec3 hueAt(vec3 P) { float s = P.x / (6.0 + 0.24 * max(-P.z, 0.0)); return mix(uHue[0], uHue[1], smoothstep(-1.0, 1.0, s)); }
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec3 o = vec3(p, 0.0), d = normalize(o - uEye);
    // where the ray may meet clouds
    float t = 0.0, tmax = 1500.0;
    float j = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + uShift);
    vec3 c = vec3(0.0); float tr = 1.0, far = 0.0, wf = 0.0;
    float g = pow(1.0 + tmax / 14.0, 1.0 / float(uSteps));
    // the steps lengthen with the distance
    float t0 = 14.0 * (pow(g, j) - 1.0), len;
    t = t0;
    for (int i = 0; i < uSteps; i++) {
        len = (t + 14.0) * (g - 1.0);
        vec3 q = o + d * t;
        float r = length(q.xz);
        if (d.y > 0.0 && q.y > 40.0 + 0.22 * r) break;
        float lod = clamp(log2(1.0 + t * 0.006), 0.0, 3.0), a = cloud(q, true, lod);
        float R = reach(r);
        vec3 H = hueAt(q);
        if (a > 0.004) {
            // the light: from the depth behind the well, through what stands between
            float zf = min(q.z, 0.0);
            vec3 L = vec3(uLamp.x - zf * uSwing, uLamp.y + 7.0 + 0.10 * r, zf * 0.60) - q; L = normalize(L);
            float k = 1.0 + 0.007 * r, od = cloud(q + L * 2.4 * k, !uLow, lod + 0.3) * 4.0 + cloud(q + L * 8.5 * k, false, lod + 1.0) * 6.0;
            if (!uLow) od += cloud(q + L * 21.0 * k, false, lod + 1.5) * 11.0;
            od *= 0.36;
            // it goes in and comes out again: a part scattered many times goes deeper
            float in1 = exp(-od), in2 = exp(-od * 0.22);
            float rimd = exp(-a * 5.0); // (thin: an edge)
            float glow = 0.035 + in1 * (0.42 + 0.80 * (1.0 - rimd)) + 0.20 * in2 * in2;
            // the last banks stand against the light beyond them: a silver line on their crests
            float crest = rimd * exp(-6.0 * cloud(q + vec3(0.0, 5.0 * k, 0.0), false, lod + 1.0)) * (0.25 + 1.7 * uOpen * smoothstep(110.0, 700.0, r));
            vec3 deepC = H * H * 1.5, C = mix(deepC * 0.45, H * 1.15, clamp(glow * 0.95, 0.0, 1.0)) * glow + (H * 0.55 + dot(H, vec3(0.3, 0.5, 0.2)) * 0.55) * crest;
            vec3 nd = uNear - q; float n2 = dot(nd, nd);
            vec3 S = C * R + uHue[2] * (0.55 * in2 / (1.0 + n2 / 70.0));
            float al = 1.0 - exp(-a * len * 0.34 / (1.0 + 0.0016 * r));
            c += tr * al * S; far += tr * al * t; wf += tr * al; tr *= 1.0 - al;
            if (tr < 0.015) break;
        }
        // a thin mist lies between the banks
        float m = 1.0 - exp(-len * 0.0012 * exp(-max(q.y + 9.0, 0.0) / (7.0 + 0.03 * r)));
        c += tr * m * H * R * 0.8; far += tr * m * t * 0.3; wf += tr * m * 0.3; tr *= 1.0 - m;
        t += len;
        if (t > tmax) break;
    }
    // the light gone beyond the last banks, over the horizon
    float el = max(d.y, 0.0);
    c += tr * hueAt(d * 900.0) * uOpen * smoothstep(500.0, 1600.0, uFront) * (0.85 * exp(-el * 17.0) + 0.16 * exp(-el * 5.0)) * (1.0 + 0.35 * sin(uSwell - 9.0));
    frag = vec4(c, wf > 0.003 ? far / wf : 0.0);
    // the last frames' picture, where it was
    if (uBlend < 1.0) {
        float T = frag.a > 0.0 ? frag.a : 1200.0;
        vec3 P = o + d * T; P.z -= uGlide - uGlide0;
        vec2 s = uEye0.xy + (P.xy - uEye0.xy) * uEye0.z / (uEye0.z - P.z);
        vec2 uv = (s - uView.xy) / uView.zw * 0.5 + 0.5;
        vec2 out2 = max(abs(uv - 0.5) - 0.5, 0.0);
        frag = mix(textureLod(uLast, clamp(uv, 0.0, 1.0), 0.0), frag, min(1.0, uBlend + 12.0 * max(out2.x, out2.y)));
    }
}
)";

struct View {
    int w = 1, h = 1;      // the screen
    vec4 view;
    vec3 eye, hue[3], near;
    vec2 lamp;
    float reach = 28.f, front = 0.f, open = 0.f, time = 0.f, swell = 0.f, swing = 0.f, glide = 0.f, bass = 0.f, rise = 0.f, wave = 0.f, dt = 0.f;
    float keep = 0.11f; // how long the last frames' picture lasts (s)
};

class Clouds {
public:
    ~Clouds() {
        for (ugl::Target& t : t_) t.destroy();
        if (prog_) glDeleteProgram(prog_);
        if (noise_) glDeleteTextures(1, &noise_);
    }
    bool made() const { return prog_ != 0; }
    GLuint tex() const { return t_[at_].tex; }
    template <class C> void init(C compile) {
        prog_ = compile(ugl::FULLSCREEN_VS, CLOUDS_FS, "lightsource clouds");
        const GLuint np = compile(ugl::FULLSCREEN_VS, NOISE_FS, "lightsource cloud noise");
        constexpr int N = 64;
        glGenTextures(1, &noise_);
        glBindTexture(GL_TEXTURE_3D, noise_);
        glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, N, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        for (GLenum w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R}) glTexParameteri(GL_TEXTURE_3D, w, GL_REPEAT);
        GLuint fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, N, N);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glUseProgram(np);
        for (int z = 0; z < N; z++) {
            glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, noise_, 0, z);
            ugl::set1f(np, "uZ", (z + 0.5f) / N);
            ugl::drawFullscreen();
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo);
        glDeleteProgram(np);
        glGenerateMipmap(GL_TEXTURE_3D);
        glBindTexture(GL_TEXTURE_3D, 0);
    }
    void draw(const View& v) {
        const bool low = gfx::effectsLow();
        const float ls = std::min(low ? 0.5f : 1.f, (low ? 300.f : 540.f) / v.h);
        const int w = std::max(1, (int)std::lround(v.w * ls)), h = std::max(1, (int)std::lround(v.h * ls));
        bool fresh = false;
        if (t_[0].w != w || t_[0].h != h) {
            for (ugl::Target& t : t_) { t.destroy(); t.create(w, h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT); }
            fresh = true;
        }
        if (first_) { fresh = true; first_ = false; }
        if (v.dt <= 0.f && !fresh) return; // (paused: the picture stays)
        const int to = 1 - at_;
        t_[to].bind();
        const GLuint p = prog_;
        glUseProgram(p);
        ugl::set4f(p, "uView", v.view.x, v.view.y, v.view.z, v.view.w);
        ugl::set3f(p, "uEye", v.eye);
        ugl::set3f(p, "uEye0", eye0_);
        const float hue[9] = {v.hue[0].x, v.hue[0].y, v.hue[0].z, v.hue[1].x, v.hue[1].y, v.hue[1].z, v.hue[2].x, v.hue[2].y, v.hue[2].z};
        glUniform3fv(ugl::U(p, "uHue"), 3, hue);
        ugl::set3f(p, "uNear", v.near);
        ugl::set2f(p, "uLamp", v.lamp.x, v.lamp.y);
        ugl::set1f(p, "uReach", v.reach);
        ugl::set1f(p, "uFront", v.front);
        ugl::set1f(p, "uOpen", v.open);
        ugl::set1f(p, "uTime", v.time);
        ugl::set1f(p, "uSwell", v.swell);
        ugl::set1f(p, "uSwing", v.swing);
        ugl::set1f(p, "uGlide", v.glide);
        ugl::set1f(p, "uGlide0", glide0_);
        ugl::set1f(p, "uBass", v.bass);
        ugl::set1f(p, "uRise", v.rise);
        ugl::set1f(p, "uWave", v.wave);
        shift_ = std::fmod(shift_ + 0.61803399f, 1.f);
        ugl::set1f(p, "uShift", shift_);
        ugl::set1f(p, "uBlend", fresh ? 1.f : clampf(1.f - std::exp(-v.dt / v.keep), 0.08f, 0.6f));
        ugl::set1i(p, "uSteps", low ? 28 : 56);
        ugl::set1i(p, "uLow", low);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, t_[at_].tex);
        ugl::set1i(p, "uLast", 1);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_3D, noise_);
        ugl::set1i(p, "uNoise", 0);
        glDisable(GL_BLEND);
        ugl::drawFullscreen();
        glBindTexture(GL_TEXTURE_3D, 0);
        at_ = to;
        eye0_ = v.eye;
        glide0_ = v.glide;
    }

private:
    ugl::Target t_[2];
    GLuint prog_ = 0, noise_ = 0;
    int at_ = 0;
    bool first_ = true;
    vec3 eye0_{0.f, 0.f, 34.f};
    float glide0_ = 0.f, shift_ = 0.f;
};

} // namespace lightsource_clouds
