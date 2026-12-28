#pragma once
// The drop told by the blocks themselves: waves of light run down the well, the way the pieces fall, through the falling
// piece, the stack, HOLD and NEXT, each block lit in its own color. They speak with the glow round the well (dropglow): it
// alone announces the drop; on the hit, as it closes over the top, its light pours down as the first wave, a quick one, on the
// floor a beat later. Then one lands on each of the glow's beats (every second one of the song, every one in a very slow song),
// calm, the next on its way as it lands; over the drop's last bars they are slower and fainter as the glow goes, the last one
// gone with it.
// Here is the course, one for all, told from the song's clock alone (a pause holds it, slow motion stretches it, a universe
// coming in finds it as it is): where the waves are and how strong. How its blocks shine is each universe's (Music::waves):
// their shader takes GLSL (waveAt: how much of a wave there is at a height, a quick rise, a long tail behind) and send()s
// them. Always the block's own color, deeper, richer or lit from within: never a white band across them.
#include <algorithm>
#include <cmath>
#include <string>

#include "dropglow.hpp"
#include "mathutil.hpp"

class DropWaves {
public:
    // In a shader: how much of a wave (0 .. 1) at a height (board units).
    static constexpr const char* GLSL = R"(
uniform vec2 uWaveAt[6];     // the waves of a drop: their height (board units), how strong
uniform float uWaves;      // how many there are
float waveAt(float y) {
    float m = 0.0;
    for (int i = 0; i < 6; i++) {
        if (float(i) + 0.5 > uWaves) break;
        float d = (y - uWaveAt[i].x) / (y > uWaveAt[i].x ? 4.0 : 1.0);
        m = max(m, uWaveAt[i].y * exp(-d * d));
    }
    return m;
}
)";
    static std::string with(const char* fs) { // a fragment shader with it, after its version line
        std::string s(fs);
        return s.insert(s.find('\n') + 1, GLSL);
    }
    void send(GLuint prog) const { // (the program in use)
        glUniform1f(glGetUniformLocation(prog, "uWaves"), (float)n_);
        if (n_) glUniform2fv(glGetUniformLocation(prog, "uWaveAt"), n_, &w_[0].x);
    }

    bool any() const { return n_ > 0; }

    // One frame (the host's): where the song is round a drop, whether the game is being played.
    void step(const dropglow::State& now, bool playing, float dt) {
        const bool want = playing && now.on;
        // where the song jumps, or the game ends, they fade out where they are, then in where they should be
        const bool jumped = want && s_.on && (now.tau < s_.tau - 0.05f || now.tau > s_.tau + dt + 0.25f);
        if (want && !jumped && !leaving_) {
            s_ = now;
            amp_ = std::min(1.f, amp_ + dt / 0.3f);
        } else if (s_.on) {
            leaving_ = true;
            amp_ = s_.left <= 0.1f ? 0.f : amp_ - dt / 0.25f;
            s_.tau += dt;
            s_.beat += dt / s_.beatSec;
            s_.left -= dt / s_.beatSec;
            if (amp_ <= 0.f) { s_.on = leaving_ = false; amp_ = 0.f; }
        }
        n_ = 0;
        if (!s_.on || amp_ <= 0.f || s_.beat < 0.f) return; // (none before the hit)
        const float every = every_(s_), way = std::clamp(TRAVEL / s_.beatSec, 2.f, 3.f);
        const float all = std::round(s_.beat + s_.left), out = std::max(s_.out, every);
        // each by the beat it reaches the floor on, from the hit
        if (s_.beat < 4.f) wave(1.f, POURED, 1.f); // (the light poured from the top, as it closes there)
        for (float at = std::max(4.f, std::floor(s_.beat / every - 1.f) * every); at < std::min(std::max(all, 4.f) + 0.5f * every, s_.beat + 6.f); at += every) {
            const bool last = at > all - 0.5f * every;
            const float land = last ? all : at, gone = saturate((land - all + out) / out);
            wave(land, std::min(way + 1.5f * gone, land - 1.f), lerpf(1.f, 0.4f, gone), last);
        }
    }

    // The light poured from the glow as it closes on the hit: how far down it is, how strong; the glow is wider there.
    vec2 pour() const {
        const float u = s_.beat;
        if (!s_.on || u < 0.f || u > 1.5f) return {0.f, 0.f};
        return {10.5f - (10.5f - FLOOR) * u, smoothstepf(0.f, 0.08f, u) * (1.f - smoothstepf(0.8f, 1.5f, u)) * amp_};
    }

private:
    static float every_(const dropglow::State& s) { return s.beatSec < 0.75f ? 2.f : 1.f; } // (as the glow beats)
    static constexpr float TRAVEL = 1.1f; // how long one takes down the well, in seconds (two beats at least)
    static constexpr float TOP = 13.f, FLOOR = -9.5f, POURED = (TOP - FLOOR) / (10.5f - FLOOR); // (from the well's top on the hit)
    // One on its way, steadily, past the floor and out; `last`: gone as it gets there.
    void wave(float at, float way, float k, bool last = false) {
        const float u = 1.f + (s_.beat - at) / std::max(way, 0.5f), y = TOP - (TOP - FLOOR) * u;
        if (u <= 0.f || y < FLOOR - 7.f || n_ >= 6) return;
        k *= smoothstepf(0.f, 0.12f, u) * smoothstepf(FLOOR - 7.f, FLOOR - 1.f, y);
        if (last) k *= 1.f - smoothstepf(0.75f, 1.f, u);
        w_[n_++] = {y, k * amp_};
    }
    dropglow::State s_;
    float amp_ = 0.f;
    bool leaving_ = false;
    vec2 w_[6];
    int n_ = 0;
};
