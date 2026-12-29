// VECTOR's butterfly (see butterfly.hpp).
#include "universes/vector/butterfly.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {
float h1(float n) { const float s = std::sin(n) * 43758.5453f; return s - std::floor(s); }
constexpr float TIP = 1.34f, TOP = 0.89f; // how far the outer beams go, in wing spans: to the side, up (the wings flat)
} // namespace

// One long trajectory, its lobes set apart (its middle, where the beams cross, is behind the well), kept as the places it
// has on the fore wings and on the hind ones: only turned and folded afterwards.
Butterfly::Butterfly() : knots_(KNOTS) {
    double x = 2, y = 3, z = 20;
    for (int i = -2000; i < KNOTS * STEP; i++) {
        for (int s = 0; s < 4; s++) {
            const double h = 0.001, dx = 10 * (y - x), dy = x * (28 - z) - y, dz = x * y - 8.0 / 3 * z;
            const double mx = x + dx * h / 2, my = y + dy * h / 2, mz = z + dz * h / 2;
            x += h * 10 * (my - mx);
            y += h * (mx * (28 - mz) - my);
            z += h * (mx * my - 8.0 / 3 * mz);
        }
        if (i < 0 || i % STEP) continue;
        Knot& k = knots_[i / STEP];
        vec3 p((float)x / 19.f, (float)(z - 24.5) / 22.f, (float)(y - x) / 24.f);
        k.reach = std::fabs(p.x);
        const float ex = k.reach - 0.446f, ey = p.y - 0.11f, r = std::sqrt(ex * ex + ey * ey * 0.75f); // from the lobe's heart
        k.eye = 1.f - smoothstepf(0.10f, 0.26f, r);
        k.rim = smoothstepf(0.42f, 0.74f, r);
        p.x += 0.34f * std::tanh(4.f * p.x);
        p.y += 0.10f * std::fabs(p.x);
        const float s = p.x < 0 ? -1.f : 1.f, ax = std::fabs(p.x) * 0.72f, ay = p.y * 0.78f;
        k.at[1] = vec3(s * (ax * 0.80f + ay * 0.45f + 0.02f), -ax * 0.62f + ay * 0.80f - 0.32f, p.z * 0.7f);
        k.at[0] = vec3(p.x, p.y + 0.16f, p.z);
    }
    for (int j = 0; j <= SEGS + 1; j++) {
        const float u = saturate(j / (float)SEGS);
        fall_[j] = std::pow(1.f - u, 1.25f);
        old_[j] = smoothstepf(0.3f, 1.f, u);
        head_[j] = std::exp(-j * 0.21f);
    }
}

void Butterfly::song(float duration, const vec3& eye, const vec3& body, const vec3& rim, const vec3& dust) {
    duration_ = duration;
    eye_ = eye;
    body_ = body;
    rim_ = rim * 1.3f;
    dust_ = dust;
}

void Butterfly::draw(const Music& m, float dist, float halfW, float halfH, const Emit& emit) {
    const float dt = m.dt;
    // ---- How far the song is, and its part: the only things that make the wings.
    // (Test hook: REFALL_VECTOR_PROGRESS=0..1 holds the song's progress there.)
    static const float forced = std::getenv("REFALL_VECTOR_PROGRESS") ? (float)std::atof(std::getenv("REFALL_VECTOR_PROGRESS")) : -1.f;
    const float prog = forced >= 0.f ? forced : m.song && duration_ > 1.f ? saturate((float)(m.beat * 60.0 / std::max(40.f, m.bpm)) / duration_) : 0.4f;
    const float count = lerpf(20.f, (float)BEAMS, std::pow(prog, 0.8f)) * (0.55f + 0.2f * m.mid + 0.25f * m.peak);
    const float span = lerpf(18.f, 23.f, prog) * (0.92f + 0.05f * m.mid + 0.07f * m.peak);
    if (!started_) { count_ = count; span_ = span; started_ = true; }
    count_ = approach(count_, count, 0.7f, dt);
    span_ = approach(span_, span, 0.9f, dt);

    // ---- The drop's hold on it: a spring, so that it leaves its place and comes back to it without a jolt, whenever the
    // drop ends.
    {
        const float w = m.drop ? 7.f : 4.2f, to = m.drop ? 1.f : 0.f;
        for (float left = std::min(dt, 0.1f); left > 0.f; left -= 0.01f) {
            const float h = std::min(left, 0.01f);
            v_ += (w * w * (to - d_) - 2.f * w * v_) * h;
            d_ += v_ * h;
        }
        if (!m.drop && std::fabs(d_) < 0.0005f && std::fabs(v_) < 0.002f) d_ = v_ = 0.f;
    }
    // ---- Its beats: the song's from the drop's hit on, half as fast in slow time; it falls back in step smoothly (after
    // slow time, a new song, a seek, or a drop hitting while it still comes back from the last one).
    if (m.song) {
        const double step = m.beat - beat_;
        if (beat_ >= 0 && step > 0 && step < 1) t_ += (float)step * lerpf(1.f, 0.5f, m.slow);
        beat_ = m.beat;
        if (hit_) {
            anchor_ = std::round(m.beat);
            if (d_ < 0.05f) t_ = (float)(m.beat - anchor_);
        }
        if (m.slow < 0.05f) {
            const float e = (float)std::remainder(m.beat - anchor_ - t_, 4.0);
            t_ += e * (1.f - std::exp(-1.5f * dt));
        }
    } else {
        t_ += dt * 2.f;
        beat_ = -1;
    }
    hit_ = false;
    const float t = t_, d = saturate(d_);

    const float tempo = std::clamp(m.bpm / 125.f, 0.7f, 1.4f);
    run_ += dt * tempo * (100.f + 110.f * m.mid + 90.f * m.peak + 160.f * d);
    if (run_ > (double)KNOTS * STEP * 64) run_ -= (double)KNOTS * STEP * 64;

    // ---- The beat of the wings: a slow one every four bars in a calm part, every two at a peak; in the drop one every two
    // beats, thrown open on the beat and folding back slowly, wider on the bars. The hind ones follow a little late.
    phase_ += dt * m.bpm / 60.f * TAU / lerpf(16.f, 8.f, m.peak);
    if (phase_ > TAU * 64.f) phase_ -= TAU * 64.f;
    auto fold = [&](float late) {
        const float calm = 0.30f + (0.15f + 0.08f * m.mid + 0.12f * m.peak) * std::sin(phase_ - late * 1.5f);
        const float b = (t - late) * 0.5f, p = b - std::floor(b);
        const bool odd = ((int)std::floor(b) & 1) != 0;
        const float from = odd ? 0.62f : 0.80f, to = odd ? 0.80f : 0.62f;
        return lerpf(calm, (1.f - smoothstepf(0.f, 0.30f, p)) * from + smoothstepf(0.34f, 1.f, p) * to - 0.02f, d);
    };
    const float fore = fold(0.f), hind = fold(0.22f);
    flex_ = approach(flex_, dt > 0.f ? std::clamp((fore - last_) / dt, -4.f, 4.f) : 0.f, 14.f, dt);
    last_ = fore;

    // ---- Its flight in the drop: a drift and a small turn from one side to the other in four bars, lifted by each stroke.
    const float turn = std::sin(t * TAU / 16.f), lift = std::sin((t - 0.35f) * PI);
    Pose q;
    q.c = vec3(-3.4f * turn * d_, 0.8f + (1.5f * std::sin(t * TAU / 8.f) + 0.7f * lift) * d_, -26.f - 0.35f * span_ + 3.f * d_);
    q.yaw = 0.19f * turn * d_;
    q.roll = 0.05f * std::sin(m.time * 0.17f) + 0.10f * turn * d_;
    q.pitch = 0.10f * std::sin(m.time * 0.21f) + 0.08f * std::sin(t * TAU / 16.f + 1.2f) * d_;
    // it spreads as far as both wings stay whole on the screen, the near one too
    const float away = dist - q.c.z, k = halfW * 0.98f;
    const float side = (k * away - std::fabs(q.c.x)) / (TIP * (std::cos(q.yaw) + k * std::sqrt(q.yaw * q.yaw + 0.0004f)));
    const float rest = std::min(span_, 1.1f * k * (dist + 26.f + 0.35f * span_) / TIP); // (a narrow window: smaller at rest too)
    const float up = 1.04f * halfH * away / TOP;
    const float wide = std::clamp(std::min(side, up), 1.15f * rest, 1.6f * rest);
    q.s = lerpf(rest, wide, d_);

    dust(m, dist, halfW, emit);
    // (the same light, spread over larger wings)
    const float light = (0.50f + 0.20f * m.mid + 0.26f * m.peak) * std::pow(rest / q.s, 1.8f);
    wings(q, fore, hind, light, (0.25f * m.mid + 0.45f * m.peak) * (1.f - 0.6f * d), m.barT, emit);
}

// The beams (the last one fading in), a third of them on the hind wings; `fore` and `hind` the fold of each pair.
void Butterfly::wings(const Pose& q, float fore, float hind, float light, float wave, float barT, const Emit& emit) const {
    const float cr = std::cos(q.roll), sr = std::sin(q.roll), cp = std::cos(q.pitch), sp = std::sin(q.pitch), cy = std::cos(q.yaw), sy = std::sin(q.yaw);
    auto axis = [&](vec3 v) {
        v = vec3(v.x * cr - v.y * sr, v.x * sr + v.y * cr, v.z);
        v = vec3(v.x, v.y * cp - v.z * sp, v.y * sp + v.z * cp);
        return vec3(v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy);
    };
    const vec3 X = axis(vec3(q.s, 0, 0)), Y = axis(vec3(0, q.s * 0.62f, 0)), Z = axis(vec3(0, 0, q.s * 0.8f));
    const float cs[2] = {std::cos(fore), std::cos(hind)}, sn[2] = {std::sin(fore), std::sin(hind)}, bend = std::clamp(-0.09f * flex_, -0.3f, 0.3f);
    const int n = (int)std::ceil(count_);
    for (int i = 0; i < n; i++) {
        const double head = run_ + h1(i * 7.13f + 0.5f) * (KNOTS * STEP);
        const long long base = (long long)std::floor(head / STEP);
        const float lead = (float)(head / STEP - (double)base);
        const int pair = i % 3 == 2;
        const float in = light * std::min(1.f, count_ - i) * (0.75f + 0.5f * h1(i * 3.9f));
        vec3 last, lastC;
        float lastH = 0.f, lastReach = 0.f;
        for (int j = 0; j <= SEGS; j++) {
            // the knots stay where they are as the head runs on; the first segment grows from the last one passed
            const Knot& k = knots_[(size_t)((base - (j ? j - 1 : -1)) & (KNOTS - 1))];
            const vec3 r = j ? k.at[pair] : lerp(knots_[(size_t)(base & (KNOTS - 1))].at[pair], k.at[pair], lead);
            // folded about the body; the tips bend behind the stroke
            const float x = std::fabs(r.x), e = 0.10f * r.y + bend * x, c = cs[pair] - e * sn[pair], s = sn[pair] + e * cs[pair];
            const vec3 p = q.c + X * (r.x * c) + Y * r.y + Z * (x * s + 0.45f * r.z);
            const float w = j ? j - 1 + lead : 0.f;
            const int m = (int)w;
            const float u = w - m, fade = lerpf(fall_[m], fall_[m + 1], u), age = lerpf(old_[m], old_[m + 1], u), hot = lerpf(head_[m], head_[m + 1], u);
            // the light: white at the head, the wing's color there (an eye, a body, a rim), the tube's oldest afterglow; a
            // wave runs out along the wings on the bars
            const float d = (k.reach - 1.2f * barT) * 4.f, wv = 1.f + (d > -3.f && d < 3.f ? wave * std::exp(-d * d) : 0.f);
            vec3 col = body_ + (eye_ - body_) * k.eye;
            col = col + (rim_ - col) * k.rim;
            col = (col + (rim_ - col) * age) * (in * fade * wv);
            const float hh = hot * 0.6f * in;
            if (j && std::fabs(k.reach - lastReach) < 0.5f) emit(last, p, lastC, col, 0.85f + 0.55f * hot, lastH, hh); // (not across the orbit's own end)
            last = p;
            lastC = col;
            lastH = hh;
            lastReach = k.reach;
        }
    }
}

// A few points of light far behind, drifting.
void Butterfly::dust(const Music& m, float dist, float halfW, const Emit& emit) const {
    for (int i = 0; i < 110; i++) {
        const float a = h1(i * 3.1f), b = h1(i * 7.7f), z = -40.f - 150.f * h1(i * 2.3f), t = b + m.time * 0.003f * (1.f + 2.f * a);
        const vec3 p((a * 2.f - 1.f) * (dist - z) * halfW * 1.05f, ((t - std::floor(t)) * 2.f - 1.f) * (dist - z) * 0.36f, z);
        const vec3 c = dust_ * (0.42f * h1(i * 5.3f) * (0.6f + 0.4f * std::sin(m.time * 0.8f + i)));
        emit(p, p, c, c, 1.4f, 0.f, 0.f);
    }
}
