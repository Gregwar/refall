#pragma once
// WATERCOLOR's drop, THE WAY IN: the eye goes into the painting, down between its hills and on over its fields or its
// water, and comes out where the painting is met again (LAND_FS lays the washes; here, where the eye is).
#include <algorithm>
#include <cmath>

#include "universe.hpp"

class WayIn {
public:
    static constexpr float LOOP = 20.f;  // the land comes round again every LOOP (LAND_FS)

    bool away() const { return how_ == AWAY; }
    float amount() const { return s_; }              // 0 the painting as it hangs .. 1 the eye in it
    float round() const { return std::floor(c_ / LOOP); } // how many times the land came round
    vec4 eye() const { return {c_ - round() * LOOP, 26.f * s_ * std::sin(side_), 2.1f * s_, 0.035f * s_ * std::sin(side_)}; } // on (in this round), aside, down, banked
    // how the wet sky's blooms spread round the end of the valley as the eye goes on (board units a second)
    vec2 drift(const vec2& p, float horizon) const { return {0.008f * cv_ * p.x, 0.008f * cv_ * (p.y - horizon)}; }

    // Foreseen (MusicState::toDrop), the eye leaves about 2.8 s before the drop and is in the painting on its first beat;
    // else it sets off on it. Its clock is the song's (slow motion slows it). playing: false, it comes back.
    void update(const MusicState& m, float dt, bool playing) {
        if (dt <= 0.f) return;
        playing = playing && m.hasSong;
        const bool on = m.inDrop && playing;
        const float to = playing ? m.toDrop : -1.f, beat = 60.f / std::clamp(m.bpm, 40.f, 220.f);
        const float passed = (float)(m.beat - beatWas_) * beat;
        beatWas_ = m.beat;
        if (m.hasSong && passed >= 0.f && passed < 0.5f) rate_ = approach(rate_, std::clamp(passed / dt, 0.1f, 1.5f), 8.f, dt);
        const float sdt = dt * rate_;
        if (on && !on_) b0_ = std::round(m.beat);
        on_ = on;

        const float way = 2.f * beat * std::max(1.f, std::round(0.5f * WAY / beat)); // whole pairs of beats
        // (another drop so close that it would only come back to leave again: it stays)
        const bool wanted = on || (to >= 0.f && to <= (how_ == THERE ? way + RETURN + 0.5f : way));
        if (wanted && (how_ == AWAY || how_ == BACK)) {
            if (how_ == AWAY) c_ = cv_ = ca_ = side_ = 0.f;
            how_ = COMING;
            t_ = 0.f;
            amount_.set(s_, v_, a_, 1.f, on || to < 0.9f ? 1.1f : to);
        } else if (!wanted && (how_ == COMING || how_ == THERE)) {
            how_ = BACK;
            t_ = 0.f;
            // on to the painting met again, or back out of it, whichever is nearer (rather on than back)
            const float from = std::floor(c_ / LOOP) * LOOP, end = c_ - from < 0.42f * LOOP ? from : from + LOOP;
            const float T = RETURN + 0.8f * std::fabs(end - c_) / (0.5f * LOOP);
            amount_.set(s_, v_, a_, 0.f, T);
            far_.set(c_, cv_, ca_, end, T);
        }
        if (how_ == AWAY) return;
        t_ += sdt;
        if (how_ == COMING || how_ == BACK) {
            amount_.at(t_, s_, v_, a_);
            if (t_ >= amount_.len) {
                v_ = a_ = 0.f;
                if (how_ == BACK) { how_ = AWAY; s_ = c_ = cv_ = 0.f; return; }
                s_ = 1.f;
                how_ = THERE;
            }
        }
        s_ = saturate(s_);

        // a soft push on each beat, a longer one on the bar
        const float bt = std::max(0.f, (float)(m.beat - b0_));
        auto pulse = [](float x, float up, float k) { return (1.f - std::exp(-x * up)) * std::exp(-x * k); };
        beat_ = approach(beat_, on ? pulse(bt - std::floor(bt), 14.f, 3.f) : 0.f, 24.f, dt);
        bar_ = approach(bar_, on ? pulse(4.f * (bt * 0.25f - std::floor(bt * 0.25f)), 7.f, 1.3f) : 0.f, 16.f, dt);
        if (how_ == BACK) far_.at(t_, c_, cv_, ca_);
        else if (sdt > 0.f) {
            const float cv = approach(cv_, CRUISE * smoothstepf(0.f, 1.f, s_) * (on ? 0.8f + 0.75f * beat_ + 0.35f * bar_ : 0.8f), 9.f, sdt);
            ca_ = approach(ca_, (cv - cv_) / sdt, 12.f, sdt);
            cv_ = cv;
            c_ += cv_ * sdt;
        }
        side_ += sdt * (0.5f + 0.4f * bar_); // from one side of the valley to the other
    }

private:
    static constexpr float WAY = 2.8f, RETURN = 1.9f; // about how long it takes to get there, and back (s)
    static constexpr float CRUISE = 2.35f;
    // from a place, a speed and a push, eased to a place at rest (a quintic)
    struct Course {
        float p[6] = {}, len = 1.f;
        void set(float s, float v, float a, float to, float T) {
            const float d = to - s, T2 = T * T, T3 = T2 * T;
            p[0] = s; p[1] = v; p[2] = 0.5f * a;
            p[3] = (20.f * d - 12.f * v * T - 3.f * a * T2) / (2.f * T3);
            p[4] = (-30.f * d + 16.f * v * T + 3.f * a * T2) / (2.f * T3 * T);
            p[5] = (12.f * d - 6.f * v * T - a * T2) / (2.f * T3 * T2);
            len = T;
        }
        void at(float t, float& s, float& v, float& a) const {
            t = std::clamp(t, 0.f, len);
            const float t2 = t * t, t3 = t2 * t;
            s = p[0] + p[1] * t + p[2] * t2 + p[3] * t3 + p[4] * t2 * t2 + p[5] * t3 * t2;
            v = p[1] + 2.f * p[2] * t + 3.f * p[3] * t2 + 4.f * p[4] * t3 + 5.f * p[5] * t2 * t2;
            a = 2.f * p[2] + 6.f * p[3] * t + 12.f * p[4] * t2 + 20.f * p[5] * t3;
        }
    };
    enum How { AWAY, COMING, THERE, BACK } how_ = AWAY;
    Course amount_, far_;
    bool on_ = false;
    float t_ = 0.f, rate_ = 1.f;                 // since it left or turned back; the song's seconds in one of ours
    float s_ = 0.f, v_ = 0.f, a_ = 0.f;          // the amount, its speed, its push
    float c_ = 0.f, cv_ = 0.f, ca_ = 0.f;        // how far on, the same
    float side_ = 0.f, beat_ = 0.f, bar_ = 0.f;
    double b0_ = 0.0, beatWas_ = 0.0;
};
