#pragma once
// RUINS' drop: the temple bursts into its blocks around a heart of gold; they hang there, lit from inside, kicked by every
// beat, the whole cloud turned a notch on the bars, and fly back in a second at its end. The restoration goes on
// underneath, untouched (nothing here writes to it).
#include <algorithm>
#include <cmath>

#include "mathutil.hpp"
#include "universes/ruins/world.hpp"

namespace ruins_burst {

// The drop's time: its envelope (in within 0.12 s, out over a second), its beats counted from its first one.
struct Clock {
    bool on = false;
    float age = 99.f, out = 99.f, k = 0.f, from = 0.f;
    float beat = 0.f;             // beats since the drop's first
    double beat0 = 0.0;
    bool live() const { return k > 0.f; }
    int n() const { return (int)beat; }
    float phase() const { return beat - std::floor(beat); }
    float bar() const { return beat * 0.25f - std::floor(beat * 0.25f); }
    // a kick on the beat, dying off (r: how fast, per beat), stronger on the bar's first
    float kick(float r, float bar) const { return on ? std::exp(-phase() * r) * (n() % 4 == 0 ? 1.f : bar) : 0.f; }
    void step(bool want, double songBeat, float dt) {
        if (want && !on) { age = 0.f; beat0 = std::round(songBeat); from = k; beat = 0.f; }
        if (!want && on) out = 0.f;
        on = want;
        age += dt;
        out += dt;
        if (k > 0.f || on) beat = std::max(beat, (float)(songBeat - beat0));
        if (on) { const float u = 1.f - std::min(1.f, age / 0.12f); k = std::max(from, 1.f - u * u * u); }
        else { const float u = std::min(1.f, out / 1.05f); k = u >= 1.f ? 0.f : std::min(k, 1.f - u * u * (3.f - 2.f * u)); }
    }
};

inline float outBack(float u) { u = std::min(1.f, u) - 1.f; return 1.f + 2.4f * u * u * u + 1.4f * u * u; }

// ---- where a stone hangs (c: its middle now), as a move of its own
struct Burst : ruins::Mover {
    float k = 0.f, kick = 0.f, turn = 0.f, t = 0.f, age = 0.f;
    vec3 core{0, 12, -52};
    ruins::Aff move(const vec3& c, float seed, bool column) const override {
        using ruins::Aff;
        const float h0 = ruins::ghash(c.x * 1.7f + seed, c.y * 2.3f + c.z), h1 = ruins::ghash(c.z * 3.1f, c.x + seed * 1.9f),
                    h2 = ruins::ghash(c.y * 5.3f + 1.f, seed + c.x * 0.7f);
        vec3 to;
        float rot = k;
        if (column) {
            // an avenue's column: its drums come apart up the air, each turning
            to = c + vec3((h0 - 0.5f) * 1.6f * k, k * (0.5f + (c.y - 0.7f) * 0.75f) + kick * 0.5f * (0.4f + h1), (h1 - 0.5f) * 1.6f * k);
            rot *= 0.8f;
        } else {
            const vec3 d = c - core;
            const float l = std::max(1.f, length(d));
            // the shell of the temple opens; the farther stones, a little later
            const float e = k * (0.42f + 0.5f * h0 * h0) + kick * (0.07f + 0.06f * h1);
            const float a = turn * (0.6f + 0.8f * h2);
            vec3 q = d * (1.f + e) + d * (k * 5.f * h1 / l);
            q = vec3(q.x * std::cos(a) + q.z * std::sin(a), q.y, -q.x * std::sin(a) + q.z * std::cos(a));
            to = core + q + vec3(0.f, k * (3.f + 9.f * h2 * h2) + 0.5f * k * std::sin(t * 1.3f + h0 * 6.3f), 0.f);
            if (to.y < 0.6f) to.y = 0.6f + (0.6f - to.y) * 0.3f;
            to.y = lerpf(c.y, to.y, std::min(1.f, k * 4.f));
        }
        const float s = rot * (0.5f + 0.35f * std::sin(t * 0.8f + h1 * 6.3f) + 0.5f * kick);
        return Aff::tr(to) * Aff::rotZ((h0 - 0.5f) * 2.2f * s) * Aff::rotX((h1 - 0.5f) * 2.2f * s) * Aff::rotY((h2 - 0.5f) * 3.f * s) * Aff::tr(c * -1.f);
    }
};

// ---- the shaders' part (after SCENE_GLSL)
inline const char* GLSL = R"(
uniform float uDk;     // the drop's envelope
uniform vec4 uDb;      // the beats since its first; the beat's kick, the bar's; its own angle
uniform vec3 uCore;    // the heart of gold
// its light on the stones: a flat gold where a face looks at it
vec3 coreLight(vec3 alb, vec3 n, vec3 wp) {
    vec3 d = uCore - wp;
    float l = length(d), f = dot(n, d / l) * (1.0 - smoothstep(18.0, 62.0, l)) * (1.0 + 0.35 * uDb.y);
    return (alb * 0.6 + 0.12) * uDk * (vec3(1.5, 0.72, 0.16) * pStep(0.12, f) + vec3(1.7, 1.15, 0.45) * pStep(0.5, f));
}
// the heart itself, seen from the eye: a white hot disc, two flat halos, slow blades of light
vec4 heart(vec3 rd, float t) {
    vec3 d = uCore - uEye;
    float tc = dot(d, rd);
    if (tc < 0.0 || tc > t + 6.0) return vec4(0.0);
    vec3 q3 = rd * tc - d;
    vec2 q = vec2(dot(q3, uRight), dot(q3, uUp));
    float r = length(q) / (0.4 + 0.6 * uDk), a = atan(q.y, q.x);
    float R = 3.4 * (1.0 + 0.12 * uDb.y);
    float bl = R * (1.75 + 0.9 * abs(sin(a * 4.0 + uDb.w)) + 0.5 * abs(sin(a * 7.0 - uDb.w * 1.7)));
    vec4 c = vec4(1.6, 0.62, 0.12, 0.55) * (1.0 - pStep(bl, r));
    c = mix(c, vec4(1.9, 1.1, 0.35, 0.9), 1.0 - pStep(R * 1.45, r));
    c = mix(c, vec4(2.4, 2.1, 1.5, 1.0), 1.0 - pStep(R, r));
    return c * uDk;
}
)";

} // namespace ruins_burst
