#pragma once
// MEGACITY's drop, HOLLOW WORLD: in a tenth of a second the land curls up from its sides into a tunnel, the city all
// round us, its towers pointing at the middle; it rolls a notch on every beat, more on the bars, one bar this way, the
// next the other, and unrolls in a second after the drop. At any stage, at its scale: round the lone hut fields, huts
// and trees come all round; from space, where the ball can't curl, the picture turns to its inside by patches. The city's
// growth goes on meanwhile. The shaders' part: TUBE_GLSL and TUBE_SKY (shaders.hpp). Included by megacity.cpp only.
#include <algorithm>
#include <cmath>
#include <vector>

#include "universes/megacity/megacity.hpp"

struct MegaCityDrop {
    struct In { // what the frame gives it
        float dt; bool on; double beat;
        vec3 eye, look;
        float camD, tanH, alt, cityR, nightK;
        vec3 fog;
        float world; // (the bridge)
    };
    std::vector<float> inst; // the hut's company, 20 floats each (as the plan's buildings)
    bool active() const { return amt_ > 0.f; }
    void forget() { amt_ = 0.f; on_ = false; } // (another city)

    void frame(const In& in, std::vector<float>& ginst) {
        glows_ = &ginst;
        inst.clear();
        if (in.on && !on_) {
            b0_ = std::floor(in.beat + 0.5);
            high = in.cityR > 1.2e5f;
            ball = in.cityR > 2.5e6f;
            tbField = 0.f;
        }
        on_ = in.on;
        amt_ = on_ ? std::min(1.f, amt_ + in.dt / 0.13f) : std::max(0.f, amt_ - in.dt);
        if (amt_ <= 0.f) return;
        b = std::max((float)(in.beat - b0_), 0.f);
        tube(in);
    }
    void uniforms(GLuint p) const {
        using namespace ugl;
        set4f(p, "uTb", tbK, tbRoll, tbH, amt_ > 0.f ? tbIn : 0.f);
        if (amt_ <= 0.f) return;
        set3f(p, "uTbA", tbA); set3f(p, "uTbU", tbU); set3f(p, "uTbR", tbR);
        set4f(p, "uTbQ", tbQ[0], tbQ[1], tbQ[2], tbQ[3]);
        set3f(p, "uTbFog", tbFog);
        set1f(p, "uTbCut", tbCut);
        set1f(p, "uTbTall", tbTall);
        set1f(p, "uTbWrap", tbWrap);
        set3f(p, "uTbLand", vec3(tbLand, tbSheen, tbField));
    }

private:
    static constexpr float R = mcity::R_EARTH;
    std::vector<float>* glows_ = nullptr;
    float amt_ = 0.f; // 0..1: in at once, out in a second
    bool on_ = false;
    double b0_ = 0.0;
    float b = 0.f;                   // beats since the hit
    bool high = false, ball = false; // from high up; the planet a ball (as it was at the hit)

    static float h1(float x, float y) { return mcity::hashLot(x, y); }
    static float outBack(float x, float c = 1.3f) { x = saturate(x) - 1.f; return 1.f + (c + 1.f) * x * x * x + c * x * x; }
    // The beats counted as steps, one a beat and a longer one on each bar, there and back a bar after the other.
    static float ticks(float b) {
        const int k = (int)std::floor(b);
        float sum = 0.f;
        for (int i = 0; i <= k; i++) {
            const float w = (i % 4 == 0 ? 2.4f : 1.f) * ((i / 4) % 2 ? -1.f : 1.f);
            sum += w * (i < k ? 1.f : outBack((b - k) / 0.55f));
        }
        return sum;
    }
    // A point `a` ahead and `s` aside of c on the sphere (n: up at c), raised by y; up there in *nn.
    static vec3 around(const vec3& c, const vec3& n, const vec3& e1, const vec3& e2, float a, float s, float y, vec3* nn = nullptr) {
        const float d = std::sqrt(a * a + s * s);
        const vec3 dir = d > 1e-6f ? (e1 * a + e2 * s) * (1.f / d) : e1;
        const float th = d / R, s2 = std::sin(th * 0.5f);
        const vec3 up = n * std::cos(th) + dir * std::sin(th);
        if (nn) *nn = up;
        return c + dir * (R * std::sin(th)) - n * (2.f * R * s2 * s2) + up * y;
    }
    static vec3 up(const vec3& p) { return normalize(p + vec3(0.f, R, 0.f)); }
    static vec3 flat(const vec3& v, const vec3& n) { return normalize(v - n * dot(v, n)); }
    void solid(const vec3& p, const vec3& ax, float hw, float hd, float h, float roof, float taper, int kind, float seed, float y0,
               float scale, float era, float twist = 0.f) {
        const float q[20] = {p.x, p.y, p.z, 0.f, ax.x, ax.y, ax.z, hw, hd, h, roof, taper, (float)kind, seed, 0.5f, y0, 1e30f, twist, scale, era};
        inst.insert(inst.end(), q, q + 20);
    }
    void glow(const vec3& p, float size, const vec3& c, float a, int mode, float seed = 0.f, float param = 0.f, const vec3& dir = vec3(0.f),
              float len = 0.f, float wide = 0.f) {
        if (a <= 0.004f) return;
        const float q[16] = {p.x, p.y, p.z, size, c.x, c.y, c.z, a, (float)mode, seed, param, wide, dir.x, dir.y, dir.z, len};
        glows_->insert(glows_->end(), q, q + 16);
    }

    float tbK = 1.f, tbRoll = 0.f, tbH = 1.f, tbIn = 0.f, tbCut = 1.f, tbTall = 1.f, tbWrap = 0.f, tbLand = 0.f, tbSheen = 1.f, tbField = 11.f, tbQ[4] = {0, 0, 1, 0};
    vec3 tbA{0, 0, -1}, tbU{0, 1, 0}, tbR{1, 0, 0}, tbFog{0.f};
    void tube(const In& in) {
        // from high up the ball can't curl: the picture turns inside out by patches instead
        const float k = on_ ? 1.f - (1.f - amt_) * (1.f - amt_) : smoothstepf(0.f, 1.f, amt_);
        const float s = in.tanH * in.camD;
        // (the continent's city wraps two thirds of the way round, the planet's all of it)
        const float rc = ball ? R : high ? std::min(0.5f * in.cityR, R) : std::max(1.7f * s * (1.f - 0.5f * smoothstepf(100.f, 400.f, in.cityR) * (1.f - smoothstepf(1500.f, 4000.f, in.cityR))), 20.f);
        tbWrap = ball ? 1.5f * R : 0.f;
        const float pulse = 1.f + 0.05f * std::exp(-3.5f * (b - std::floor(b))) * (on_ ? 1.f : 0.f);
        tbTall = 1.f + 1.6f * smoothstepf(1000.f, 6000.f, in.cityR);
        tbIn = high ? 1.f : k;
        tbCut = high ? k * 1.02f : 1.f;
        tbK = (high ? 1.f : std::max(k, 1e-3f)) * pulse / rc;
        tbH = high ? std::min(in.alt, 0.45f * rc) : lerpf(in.alt, std::min(in.alt, 0.6f * rc), k);
        // it unrolls straight: the roll back to nothing before the land lies down
        const float back = on_ ? 1.f : smoothstepf(0.45f, 1.f, amt_);
        tbRoll = 0.24f * ticks(b) * back;
        const vec3 n = up(in.eye);
        const vec3 fh = flat(in.look, n);
        const float pitch = std::asin(clampf(dot(in.look, n), -1.f, 1.f)); // (< 0: looking down)
        const float tilt = std::min(0.f, pitch + 0.06f) * (high ? 1.f : k);
        tbA = fh * std::cos(tilt) + n * std::sin(tilt);
        tbU = n * std::cos(tilt) - fh * std::sin(tilt);
        tbR = normalize(cross(tbA, tbU));
        const float hl = std::hypot(in.eye.x, in.eye.z), th = std::atan2(hl, R + in.eye.y), q = hl > 1e-3f ? th * R / hl : 1.f;
        const float fl = std::hypot(fh.x, fh.z);
        tbQ[0] = in.eye.x * q; tbQ[1] = in.eye.z * q; tbQ[2] = fh.x / fl; tbQ[3] = fh.z / fl;
        tbFog = in.fog * (ball ? 0.55f : 1.f); // (space around it was black)
        tbLand = (1.f - smoothstepf(3000.f, 6000.f, in.cityR)) * k;
        if (tbField <= 0.f) tbField = std::max(11.f, 0.35f * rc); // (as the hit found the land)
        tbSheen = high ? 0.3f : 1.f;
        // the lone hut has company there: huts, houses and trees all round the tunnel
        const float e = k * (1.f - smoothstepf(40.f, 160.f, in.cityR));
        if (e <= 0.f) return;
        const vec3 foot = in.eye - n * in.alt, rh = normalize(cross(fh, n));
        const vec3 tint = lerp(vec3(1.f), vec3(0.55f, 0.6f, 0.85f), in.nightK * 0.8f);
        for (int i = 0; i < 230; i++) {
            const float a = (0.9f + 7.f * std::pow(h1((float)i, 21.f), 1.3f)) * rc, sd = (h1((float)i, 22.f) - 0.5f) * 2.f * PI * rc * 0.98f;
            if (a < 1.7f * rc && std::fabs(sd) < 0.9f * rc) continue; // (the hut's own meadow)
            vec3 nn;
            const vec3 p = around(foot, n, fh, rh, a, sd, 0.f, &nn);
            if (std::fabs(p.x - mcity::riverX(p.z)) < mcity::riverHalfW(p.z) + 4.f) continue;
            const float g = std::max(outBack(e * 1.4f - 0.4f * h1((float)i, 23.f)), 0.f), sz = lerpf(0.9f, 1.35f, h1((float)i, 24.f));
            if (g <= 0.02f) continue;
            if (i % 3 == 0) {
                const float yaw = TAU * h1((float)i, 25.f);
                const vec3 ax = flat(vec3(std::cos(yaw), 0.f, std::sin(yaw)), nn);
                const bool hut = h1((float)i, 26.f) < 0.5f;
                solid(p, ax, (hut ? 2.f : 3.f) * sz * g, (hut ? 1.55f : 3.4f) * sz * g, (hut ? 2.2f : 4.f) * sz * g, (hut ? 1.7f : 2.6f) * sz * g, 0.f, hut ? 0 : 1,
                      h1((float)i, 27.f), 0.f, sz, 10.f);
            } else glow(p, 3.f * sz * g, tint, in.world, 2, h1((float)i, 28.f), 0.6f);
        }
    }
};
