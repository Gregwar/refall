#pragma once
// ARCHITECT's drop, a day going by: the low sun rises on the hit, crosses the sky before the camera and sets, and every
// shadow of the site turns over the ground like a sundial's. A long drop goes on with the moon, then the sun again; the
// last one sets as the section ends. Made ready before the hit, and undone after it, by a DropMove.
#include <algorithm>
#include <cmath>

#include "dropmove.hpp"
#include "universe.hpp"

namespace arch_day {

struct Day {
    DropMove move;
    float s = 0.f;  // how far into the drop's light (0 the hour of the site .. 1 the drop's)
    float at = 0.f; // where the day is: 0 .. 1 the sun from its rise to its set, 1 .. 2 the moon, 2 .. 3 the sun again...

    void update(bool drop, const MusicState& m, bool playing, float dt) {
        if (dt <= 0.f) return;
        const bool was = move.on;
        if (move.move(drop, m, playing, dt)) at = v_ = rate_ = 0.f, beat_ = m.beat; // (it waits for the hit, about to rise)
        s = move.s;
        const float bpm = std::clamp(m.bpm, 40.f, 220.f), step = dt * bpm / 240.f; // (in bars)
        float bars = step;
        if (m.hasSong) { // (the song's own: slow motion stretches them; a jump in it does not throw the sun)
            const double d = (m.beat - beat_) / 4.0;
            if (d >= 0.0 && d < 2.0 * step + 0.05) bars = (float)d;
        }
        beat_ = m.beat;
        if (move.on && !was) plan(m.dropFor * bpm / 240.f);
        if (!move.on && was) stop_ = std::ceil(at - 0.02f); // (what is in the sky sets, and nothing rises after it)
        if (move.on || ((move.how == DropMove::BACK || move.how == DropMove::THERE) && at < stop_)) {
            v_ += std::clamp(rate_ - v_, -std::max(rate_, v_) * bars, std::max(rate_, v_) * bars); // (from rest within a bar)
            at += v_ * bars;
            if (!move.on) at = std::min(at, stop_);
        }
    }

private:
    static constexpr float CROSSING = 3.f; // about how many bars the sun takes from one side to the other
    float rate_ = 0.f, v_ = 0.f, stop_ = 1.f;
    double beat_ = 0.0;

    // How fast, for the sun to set as the drop ends, `bars` from now (below 0: not known): never much faster than a
    // crossing in CROSSING bars (in a shorter drop, it sets after it), nor so slow that it seems to stand (the moon sets
    // last then).
    void plan(float bars) {
        rate_ = 1.f / CROSSING;
        if (bars <= 0.f) return;
        const float run = std::max(0.1f, bars - (v_ > 0.f ? 0.f : 0.5f)), last = std::floor(at + run / CROSSING * 1.12f);
        float to = 2.f * std::floor((last - 1.f) * 0.5f) + 1.f; // the last sunset within reach
        if ((to - at) * 1.8f < last - at) to = last;
        if (to < at + 0.3f) to = std::floor(at + 0.3f) + 1.f; // (none: what is in the sky, or the next)
        rate_ = std::min((to - at) / run, 1.12f / CROSSING);
    }
};

} // namespace arch_day
