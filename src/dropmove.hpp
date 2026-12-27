#pragma once
// A drop made ready ahead of its hit: a move, 0 the usual scene .. 1 the drop's, foreseen by MusicState::toDrop. It eases
// in and out by the song's own clock to be there on the first beat (slow motion stretches it, a pause holds it), stays for
// the section, and comes back; a drop nobody announced sends it off from the hit, on a spring. Whatever calls it back or
// on (a seek, a change of song, two drops close together) takes it over at the place, the speed and the push it has.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "mathutil.hpp"
#include "universe.hpp"

struct DropMove {
    float lead = 2.8f, back = 2.4f, spring = 3.6f; // about how long the way there is (whole pairs of beats), the way back; the spring's rate
    float s = 0.f, v = 0.f;                        // where it is, its speed
    bool on = false;                               // in the drop
    float since = 0.f;                             // seconds since the hit
    float to = -1.f;                               // seconds to the next one, -1 none known
    enum How { AWAY, COMING, SPRING, THERE, BACK };
    How how = AWAY;

    // One frame. `playing`: the song's drops count (not after a game over...). True as a new move starts from the usual
    // scene: the time to draw the drop.
    bool move(bool drop, const MusicState& m, bool playing, float dt) {
        if (dt <= 0.f) return false; // (a frame drawn again, no time passing: a break's, the one drawn as a universe is made)
        const bool known = m.hasSong && m.toDrop >= 0.f && playing;
        to = known ? m.toDrop : -1.f;
        const bool jumped = known && lastTo >= 0.f && std::fabs(lastTo - to - dt * rate) > 0.25f;
        if (known && lastTo >= 0.f && !jumped) rate = approach(rate, std::clamp((lastTo - to) / dt, 0.1f, 2.f), 6.f, dt);
        lastTo = to;
        if (drop && !on) since = 0.f;
        on = drop;
        if (on) since += dt;

        const float pair = 120.f / std::clamp(m.bpm, 40.f, 220.f), way = pair * std::max(1.f, std::round(lead / pair));
        const float stay = way + back + 0.4f; // (another one so close: no point in going back)
        const bool wanted = on || (known && to <= ((how == THERE || how == SPRING) ? stay : way + 0.01f));
        bool started = false;
        if (wanted) {
            if (how == AWAY || how == BACK || (how == COMING && jumped && !on)) {
                started = how == AWAY;
                if (how != COMING) { v /= rate; a /= rate * rate; }
                if (!on && to >= 1.2f) { course(1.f, to + dt * rate); how = COMING; } // (from where it was a frame ago)
                else { v *= rate; how = SPRING; }
            }
        } else if (how != AWAY && how != BACK) {
            if (how == COMING) { v *= rate; a *= rate * rate; }
            course(0.f, std::max(1.3f, back * std::sqrt(std::max(s, 0.f))));
            how = BACK;
        }
        if (how == COMING) {
            if (on) { s = 1.f; v = a = 0.f; how = THERE; } // (the song's clock has brought it there)
            else along(len - to);
        } else if (how == BACK) {
            along(at + dt);
            if (at >= len) { s = v = a = 0.f; how = AWAY; }
        } else if (how == SPRING) {
            const int n = std::max(1, (int)std::ceil(dt / 0.004f));
            for (int i = 0; i < n; i++) {
                a = spring * spring * (1.f - s) - 2.f * spring * v;
                v += a * dt / n;
                s += v * dt / n;
            }
        }
        s = std::clamp(s, 0.f, 1.f);
        return started;
    }

private:
    float a = 0.f;                        // its push (with s and v, by the clock it runs on)
    float p[6] = {}, len = 1.f, at = 0.f; // the eased course: s along it, its length, where on it
    float rate = 1.f, lastTo = -1.f;      // the song's seconds in one of ours; toDrop the frame before
    void course(float end, float T) {
        const float d = end - s, T2 = T * T, T3 = T2 * T;
        p[0] = s; p[1] = v; p[2] = 0.5f * a;
        p[3] = (20.f * d - 12.f * v * T - 3.f * a * T2) / (2.f * T3);
        p[4] = (-30.f * d + 16.f * v * T + 3.f * a * T2) / (2.f * T3 * T);
        p[5] = (12.f * d - 6.f * v * T - a * T2) / (2.f * T3 * T2);
        len = T;
        at = 0.f;
    }
    void along(float t) {
        at = std::clamp(t, 0.f, len);
        const float t1 = at, t2 = t1 * t1, t3 = t2 * t1;
        s = p[0] + p[1] * t1 + p[2] * t2 + p[3] * t3 + p[4] * t2 * t2 + p[5] * t3 * t2;
        v = p[1] + 2.f * p[2] * t1 + 3.f * p[3] * t2 + 4.f * p[4] * t3 + 5.f * p[5] * t2 * t2;
        a = 2.f * p[2] + 6.f * p[3] * t1 + 12.f * p[4] * t2 + 20.f * p[5] * t3;
    }
};

// Which of `count` drops comes next: any but the last one (-1: none yet), from `draw` (seeded by the song: the same drops
// each time it is played again). Test hook: the environment variable `env`=1..count keeps to one.
inline int nextDrop(Rng& draw, int last, int count, const char* env) {
    const char* e = std::getenv(env);
    const int forced = e ? std::atoi(e) : 0;
    if (forced >= 1 && forced <= count) return forced - 1;
    return last < 0 ? draw.irange(0, count - 1) : (last + draw.irange(1, count - 1)) % count;
}
