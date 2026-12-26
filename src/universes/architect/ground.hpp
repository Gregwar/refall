#pragma once
// ARCHITECT's drop: the land breaks into square columns of turf, clay and rock that heave on every beat, from the well
// outward; a new figure on each bar (rings, diagonal stairs, a town of blocks, a chessboard changing sides). The trees and
// the surveyor's stakes ride on them, what is built keeps its ground, and the land lies flat again a second after it.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "universe.hpp"
#include "universes/architect/site.hpp"

namespace arch_ground {

namespace as = arch_site;

inline float hash(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return (x & 0xFFFFFF) / 16777216.f;
}
inline float outBack(float t, float c1) {
    t = saturate(t);
    const float u = t - 1.f;
    return 1.f + (c1 + 1.f) * u * u * u + c1 * u * u;
}

// ---------------------------------------------------------------- the columns' earth (material EARTH)
// Their top the ground's own (the meadow, the site's soil, the lawn), their sides the cut earth: turf, dark topsoil,
// clay, then rock, in beds that run on from one column to the next.
inline const char* EARTH_GLSL = R"(
uniform vec3 uGrassA, uGrassB, uDry, uSoil, uLawn;
uniform vec4 uSite;
uniform float uLevel, uLawnK;
vec3 landCol(vec3 p) {
    float big = fbm2(p.xz * 0.035 + uSeed), mid = fbm2(p.xz * 0.22 + 4.0);
    float fine = n2(p.xz * 3.1) * 0.5 + n2(p.xz * 9.0) * 0.5;
    vec3 c = mix(uGrassA, uGrassB, smoothstep(0.3, 0.7, big));
    c = mix(c, uDry, smoothstep(0.55, 0.8, mid) * 0.55);
    c *= 1.0 + (fine - 0.5) * 0.25;
    c *= 0.88 + 0.24 * smoothstep(0.2, 0.8, fbm2(p.xz * 0.09 + 11.0));
    vec2 h = abs(p.xz - (uSite.xy + uSite.zw) * 0.5) - (uSite.zw - uSite.xy) * 0.5;
    float sd = length(max(h, 0.0)) + min(max(h.x, h.y), 0.0) + (n2(p.xz * 0.35) - 0.5) * 2.5;
    float siteR = mix(-30.0, 4.0, uLevel * 1.15);
    float soilK = smoothstep(siteR + 1.5, siteR - 1.5, sd) * step(0.001, uLevel) * smoothstep(1.5, -1.0, sd);
    vec3 soil = uSoil * (0.9 + 0.2 * n2(p.xz * 0.8)) * (1.0 + (fine - 0.5) * 0.12);
    vec3 lawn = uLawn * (0.94 + 0.12 * step(0.5, fract(p.x * 0.25)));
    return mix(c, mix(soil, lawn, smoothstep(0.3, 1.0, uLawnK)), soilK);
}
vec3 earthCol(vec3 p, vec3 o, vec3 size, vec3 f) {
    float down = size.y * 0.5 - o.y;                 // under the turf
    if (f.y > 0.5) return landCol(p);
    float along = abs(f.x) > 0.5 ? p.z : p.x;
    float wob = (n2(vec2(along * 0.9, 3.0)) - 0.5) * 0.35 + (n2(vec2(along * 3.7, 9.0)) - 0.5) * 0.12;
    float d = down + wob;
    float grain = 0.8 + 0.4 * n2(vec2(along * 4.0, p.y * 9.0)) * n2(vec2(along * 11.0, p.y * 14.0)) + 0.12 * n2(vec2(along, p.y) * 23.0);
    vec3 top = uSoil * vec3(0.30, 0.25, 0.22), clay = uSoil * vec3(0.86, 0.60, 0.42), rock = mix(uSoil, vec3(0.42, 0.41, 0.40), 0.75);
    vec3 c = mix(top, clay, smoothstep(0.55, 0.75, d));
    float bed = fract(d * 0.62 + 0.15 * n2(vec2(along * 0.3, 1.0)));
    c = mix(c, clay * 0.66, smoothstep(0.4, 0.46, bed) * smoothstep(0.7, 0.64, bed) * step(1.2, d));
    c = mix(c, rock * (0.75 + 0.4 * n2(vec2(along * 1.3, d * 2.2))), smoothstep(3.0, 3.3, d));
    c = mix(landCol(p) * 0.75, c, smoothstep(0.10, 0.22, down + wob * 0.35));
    // the stones showing in the cut
    vec2 g = vec2(along, p.y) * 1.7, gi = floor(g), gf = fract(g) - 0.5 - (vec2(h21(gi), h21(gi + 4.0)) - 0.5) * 0.5;
    c = mix(c, vec3(0.46, 0.43, 0.39), smoothstep(0.2, 0.15, length(gf * vec2(1.0, 1.5))) * step(0.82, h21(gi + 9.0)) * step(0.7, d));
    return c * grain;
}
)";

class Land {
public:
    // The drop's clock: on (in the drop), k (0 .. 1: in within a tenth of a second, out over one).
    bool on = false;
    float k = 0.f;
    std::vector<as::Part> out; // the columns standing this frame

    bool live() const { return k > 0.f; }
    void update(float dt, const MusicState& m, bool want) {
        beat = false;
        out.clear();
        if (want && !on) {
            on = true;
            b0_ = m.hasSong ? std::floor(m.beat + 0.5) : 0.0;
            free_ = 0.0;
            n = -1;
            if (k <= 0.f) land_.clear();
        }
        if (!want) on = false;
        free_ += dt * clampf(m.bpm, 50.f, 220.f) / 60.f;
        const int nn = (int)std::floor(std::max(0.0, m.hasSong ? m.beat - b0_ : free_) + 1e-4);
        if (nn != n && on) { n = nn; beat = true; }
        if (n < 0) n = 0;
        bar = n / 4;
        q = n % 4;
        k = on ? std::min(1.f, k + dt / 0.09f) : std::max(0.f, k - dt / 1.0f);
    }

    static constexpr float CELL = 4.f;
    static constexpr int GX = 64, GZ = 36;        // cells: x from -128, z from -110 to 34
    static constexpr float X0 = -128.f, Z0 = -110.f;
    void hold(float x0, float z0, float x1, float z1) { // nothing moves under what is built
        for (int j = std::max(0, (int)std::floor((z0 - Z0) / CELL)); j <= std::min(GZ - 1, (int)std::floor((z1 - Z0) / CELL)); j++)
            for (int i = std::max(0, (int)std::floor((x0 - X0) / CELL)); i <= std::min(GX - 1, (int)std::floor((x1 - X0) / CELL)); i++)
                held_[j * GX + i] = 1;
    }
    void holdNone() { held_.assign(GX * GZ, 0); }
    void ground(uint32_t seed, float dt, const vec3& eye) {
        if (!live()) return;
        if (land_.empty()) land_.assign(GX * GZ, Cell{});
        for (int j = 0; j < GZ; j++)
            for (int i = 0; i < GX; i++) {
                Cell& c = land_[j * GX + i];
                const float x = X0 + (i + 0.5f) * CELL, z = Z0 + (j + 0.5f) * CELL;
                if (std::fabs(x) > (eye.z - z) * 0.78f + 8.f) continue;
                if (beat) {
                    c.from = c.h;
                    c.to = relief(i, j, x, z, seed);
                    // the first beat all at once, the others from the well outward
                    c.wait = n == 0 ? 0.f : std::min(0.16f, std::sqrt(x * x + (z - 4.f) * (z - 4.f)) * 0.0022f);
                    c.t = 0.f;
                }
                c.t += dt;
                if (on) c.h = lerpf(c.from, held_[j * GX + i] ? 0.f : c.to, outBack((c.t - c.wait) / 0.2f, 1.6f));
                else {
                    if (k > 0.98f) c.from = c.h;
                    c.h = std::min(c.h, c.from * smoothstepf(0.f, 0.95f, k));
                }
                if (held_[j * GX + i]) c.h = std::min(c.h, 0.f);
                if (c.h < 0.02f) continue;
                as::Part p;
                p.c = vec3(x, c.h * 0.5f, z);
                p.s = vec3(CELL - 0.06f, c.h, CELL - 0.06f);
                p.mat = as::EARTH;
                out.push_back(p);
            }
    }
    // how high the ground stands under a thing
    float lift(float x, float z) const {
        if (!live() || land_.empty()) return 0.f;
        const int i = (int)std::floor((x - X0) / CELL), j = (int)std::floor((z - Z0) / CELL);
        if (i < 0 || j < 0 || i >= GX || j >= GZ) return 0.f;
        return std::max(0.f, land_[j * GX + i].h);
    }

private:
    int n = 0, bar = 0, q = 0; // the beat since its first, the bar, the beat in the bar
    bool beat = false;         // a beat falls on this frame
    double b0_ = 0.0, free_ = 0.0;

    // the relief a beat asks for: a figure per bar, moved on by each beat
    struct Cell { float h = 0.f, from = 0.f, to = 0.f, t = 9.f, wait = 0.f; };
    std::vector<Cell> land_;
    std::vector<char> held_;
    float relief(int i, int j, float x, float z, uint32_t seed) const {
        const float r = std::sqrt((x + 1.f) * (x + 1.f) + (z + 2.f) * (z + 2.f));
        const float rnd = hash(seed + (uint32_t)(i * 131 + j * 977) + (uint32_t)n * 7919u);
        const float far = saturate((4.f - z) / 90.f);
        // low in front of the villa, higher toward the sides and the horizon
        const float amp = z > 6.f ? lerpf(3.4f, 1.6f, saturate((z - 6.f) / 20.f)) : lerpf(5.5f, 21.f, far);
        float f;
        switch (bar % 4) {
        case 0: f = 0.62f * (0.5f + 0.5f * std::cos(r * 0.22f - q * 1.571f)) + 0.38f * rnd; break;       // rings
        case 1: f = std::fmod((float)((i + j + n) % 6) / 5.f, 1.01f) * 0.8f + 0.2f * rnd; break;         // stairs, diagonal
        case 2: f = rnd * rnd * 1.15f; break;                                                            // a town of blocks
        default: f = ((i / 2 + j / 2 + n) & 1) ? 0.75f + 0.25f * rnd : 0.12f * rnd; break;               // a chessboard, changing sides
        }
        return amp * f;
    }
};

} // namespace arch_ground
