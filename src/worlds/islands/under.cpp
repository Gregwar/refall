// ISLANDS' drop: the dive. The camera comes down to the sea in the seconds before it (MusicState::toDrop), goes through the
// surface on its first beat, explores the reef under the route for the whole section, and comes back up at its end; a drop
// nobody announced dives from the hit. The reef (reef.cpp) is made ahead along the route all the time, so it is there
// whenever the camera goes in. Down there: shoals, now and then a turtle and a ray, hulls passing over, bubbles on the way
// in.
//
// Across the surface the picture is both: what is over the waterline on the glass, what is under it.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "layout.hpp"
#include "universes/islands/islands.hpp"
#include "universes/islands/look.hpp"
#include "universes/islands/shaders.hpp"
#include "universes/islands/under_shaders.hpp"

using isl::inverse;
using isl::lin;
using isl::Q;
using isl::qAxis;
using isl::qMul;
using isl::qYaw;
using ugl::set1f;
using ugl::set1i;
using ugl::set3f;
using ugl::setMat;

namespace {
constexpr float LEAD = 6.5f;          // the seconds of the song it takes to come down
constexpr float IN = -3.4f, OUT = 3.f; // the speeds it goes through the surface at (m/s)
// Test hooks: REFALL_ISLANDS_UNDER=1 keeps the camera under the water, REFALL_ISLANDS_SUDDEN=1 leaves the drops unannounced.
bool hookUnder() {
    static const bool on = std::getenv("REFALL_ISLANDS_UNDER") != nullptr;
    return on;
}
bool hookSudden() {
    static const bool on = std::getenv("REFALL_ISLANDS_SUDDEN") != nullptr;
    return on;
}
} // namespace

// =====================================================================================================
// The dive
// =====================================================================================================

// A course from where the eye is to the height y at the speed v, in T seconds, smooth to the second order.
void IslandsUniverse::diveCourse(float y, float v, float T) {
    Dive& d = dive_;
    const float D = y - d.y, T2 = T * T, T3 = T2 * T;
    d.p[0] = d.y; d.p[1] = d.v; d.p[2] = 0.5f * d.a;
    d.p[3] = (20.f * D - (8.f * v + 12.f * d.v) * T - 3.f * d.a * T2) / (2.f * T3);
    d.p[4] = (-30.f * D + (14.f * v + 16.f * d.v) * T + 3.f * d.a * T2) / (2.f * T3 * T);
    d.p[5] = (12.f * D - 6.f * (v + d.v) * T - d.a * T2) / (2.f * T3 * T2);
    d.len = T;
    d.at = 0.f;
}
void IslandsUniverse::diveAlong(float t) {
    Dive& d = dive_;
    d.at = std::clamp(t, 0.f, d.len);
    const float t1 = d.at, t2 = t1 * t1, t3 = t2 * t1;
    const float* p = d.p;
    d.y = p[0] + p[1] * t1 + p[2] * t2 + p[3] * t3 + p[4] * t2 * t2 + p[5] * t3 * t2;
    d.v = p[1] + 2.f * p[2] * t1 + 3.f * p[3] * t2 + 4.f * p[4] * t3 + 5.f * p[5] * t2 * t2;
    d.a = 2.f * p[2] + 6.f * p[3] * t1 + 12.f * p[4] * t2 + 20.f * p[5] * t3;
}

// The height wanted under the water: over the reef's channel as it comes, well under the surface.
float IslandsUniverse::diveDepth() const {
    float g = -100.f;
    for (int i = 0; i <= 8; i++)
        for (const float lat : {-2.5f, 0.f, 2.5f}) g = std::max(g, reef_.height(s_ + 2.5 * i, lat));
    if (g < -99.f) return -7.f;
    return std::clamp(g + 4.6f, -11.f, -3.2f) + 0.35f * std::sin(worldTime_ * 0.37f);
}

void IslandsUniverse::updateDive(const MusicState& music, float dt) {
    Dive& d = dive_;
    const bool playing = music.hasSong && overT_ < 0.f;
    const float to = playing && music.toDrop >= 0.f && !hookSudden() ? music.toDrop : 1e9f;
    const bool in = (playing && music.inDrop) || hookUnder();
    // a slow surge, every two beats
    {
        const float p = music.hasSong ? (float)(music.beat * 0.5 - std::floor(music.beat * 0.5)) : 0.f;
        swell_ = approach(swell_, music.hasSong ? std::pow(0.5f + 0.5f * std::cos(TAU * (p - 0.1f)), 2.f) : 0.35f, 5.f, dt);
    }
    if (!camInit_) {
        d = Dive{};
        if (in) { // (come into in the middle of a drop: it is down there)
            d.how = DEEP;
            d.y = -7.f;
        }
        low_ = in ? 1.f : 0.f;
        return;
    }
    if (dt <= 0.f) return;
    d.since += dt;
    if (d.how == ABOVE) { // (its height is the flight's)
        d.v = (alt_ - d.y) / dt;
        d.y = alt_;
        d.a = 0.f;
    }
    if (in && d.how != DEEP && !(d.how == COMING && !d.song)) {
        if (d.how == COMING && to > 1.f && d.y < 1.5f) { d.y = std::min(d.y, 0.f); d.how = DEEP; d.since = 0.f; } // (the song's clock brought it there)
        else if (d.y <= 0.f) d.how = DEEP;
        else {
            d.how = COMING;
            d.song = false;
            d.v = std::clamp(d.v, -20.f, 20.f);
            diveCourse(0.f, IN * 1.2f, std::clamp(0.9f + d.y / 42.f, 0.9f, 2.5f));
        }
    } else if (!in && to <= LEAD && (d.how == ABOVE || d.how == CLIMB || (d.how == COMING && std::fabs(d.len - d.at - to) > 0.5f)) && to > 0.8f) {
        d.how = COMING;
        d.song = true;
        d.v = std::clamp(d.v, -20.f, 20.f);
        diveCourse(0.f, IN, to);
    } else if (!in && (d.how == DEEP || (d.how == COMING && to > LEAD + 1.f && d.y > 0.f))) {
        if (d.how == COMING) {
            d.how = CLIMB;
            diveCourse(std::max(30.f, d.y), 0.f, 3.f);
        } else {
            d.how = RISING;
            diveCourse(0.f, OUT, 1.9f + 0.06f * std::fabs(d.y));
        }
    }
    switch (d.how) {
    case COMING:
        diveAlong(d.song ? std::max(d.at, d.len - to) : d.at + dt);
        if (!d.song && d.at >= d.len) { d.how = in ? DEEP : CLIMB; d.since = 0.f; }
        break;
    case DEEP: {
        // (eased on by a spring: the speed it came in at dies away in the water)
        const float goal = diveDepth(), w = d.since < 4.f ? 0.95f : 0.6f;
        const int n = std::max(1, (int)std::ceil(dt / 0.01f));
        for (int i = 0; i < n; i++) {
            d.a = w * w * (goal - d.y) - 2.f * w * d.v;
            d.v += d.a * dt / n;
            d.y += d.v * dt / n;
        }
        const float ground = std::max(reef_.height(s_, 0.f), reef_.height(s_ + 3.0, 0.f));
        if (d.y < ground + 1.8f) { d.y = ground + 1.8f; d.v = std::max(d.v, 0.f); }
        d.y = std::min(d.y, d.since < 1.f ? 0.f : -1.f);
        break;
    }
    case RISING:
        diveAlong(d.at + dt);
        if (d.at >= d.len) {
            d.how = CLIMB;
            diveCourse(30.f, 8.f, 3.8f);
        }
        break;
    case CLIMB:
        diveAlong(d.at + dt);
        if (d.at >= d.len) { // the flight takes it over at its height and its speed
            d.how = ABOVE;
            logAlt_.x = std::log(std::max(1.f, d.y));
            logAlt_.v = d.v / std::max(1.f, d.y);
            tgtPrev_ = logAlt_.x;
            tgtVel_ = 0.f;
            hardS_.x = std::min(hardS_.x, d.y - 4.f);
        }
        break;
    default: break;
    }
    const float want = d.how == ABOVE ? 0.f : d.how == CLIMB ? 1.f - smoothstepf(0.2f, 1.f, d.at / d.len) : d.how == COMING ? smoothstepf(0.f, 0.8f, d.at / d.len) : 1.f;
    low_ = approach(low_, want, 3.f, dt);
}

// =====================================================================================================
// What lives there
// =====================================================================================================

void IslandsUniverse::updateUnder(float dt) {
    // (the reef made ahead at all times; the further the faster it flies)
    reef_.update(*world_, s_, 26.f, 150.f + 2.5f * vel_);
    for (const auto& g : reef_.segs)
        if (g->fresh) {
            glBindBuffer(GL_ARRAY_BUFFER, reefVbo_[g->slot]);
            glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(g->v.size() * sizeof(isl::ReefVert)), g->v.data());
            g->fresh = false;
        }
    const bool down = dive_.y < 1.5f;
    if (!down || dt <= 0.f) {
        if (dive_.y > 6.f) { // (all of it set out again for the next dive)
            shoals_.clear();
            bubbles_.clear();
            turtle_ = ray_ = Swimmer{};
            for (Hull& h : hulls_) h.on = false;
            turtleWait_ = 0.6f;
            rayWait_ = 3.5f;
        }
        return;
    }
    // ---- the shoals: some go along with the camera, some come the other way
    const int want = gfx::effectsLow() ? 5 : 8;
    const bool first = shoals_.empty();
    shoals_.erase(std::remove_if(shoals_.begin(), shoals_.end(), [&](const Shoal& h) { return h.s < s_ - 14.0 || h.s > s_ + 120.0; }), shoals_.end());
    while ((int)shoals_.size() < want) {
        Shoal h;
        const int k = (int)shoals_.size();
        h.s = s_ + (first ? 12.f + 9.f * k : rng_.range(66.f, 96.f));
        h.lat = (rng_.chance(0.5f) ? 1.f : -1.f) * rng_.range(5.f, 13.f);
        h.up = rng_.range(1.6f, 7.f);
        h.v = rng_.chance(0.7f) ? vel_ * rng_.range(0.45f, 0.85f) : -rng_.range(0.6f, 1.4f);
        h.seed = rng_.uniform();
        h.kind = rng_.irange(0, 3);
        h.n = h.kind == 1 ? rng_.irange(5, 12) : rng_.irange(34, 80);
        if (gfx::effectsLow()) h.n = h.n * 2 / 3;
        h.wide = rng_.range(0.8f, 1.3f);
        h.age = first ? 9.f : 0.f;
        shoals_.push_back(h);
    }
    for (Shoal& h : shoals_) {
        h.s += (double)(h.v * dt);
        h.age += dt;
    }
    // ---- a turtle, a ray: each in its turn comes the other way, passing on one side
    auto swimmer = [&](Swimmer& w, float& wait, float from, float lat, float up, float again) {
        if (!w.on) {
            wait -= dt;
            if (wait > 0.f) return;
            w = Swimmer{s_ + from, lat * (float)swimSide_, up, 0.f, 0.f, true};
            swimSide_ = -swimSide_;
        }
        w.age += dt;
        w.v = -0.9f;
        w.s += (double)(w.v * dt);
        if (w.s < s_ - 6.0) { w.on = false; wait = again; }
    };
    swimmer(turtle_, turtleWait_, 40.f, 5.2f, -0.8f, 6.f);
    swimmer(ray_, rayWait_, 50.f, 6.5f, 2.2f, 8.f);
    // ---- the hulls over it
    for (int i = 0; i < 3; i++) {
        Hull& h = hulls_[i];
        const vec3 d = h.p - eye_;
        if (h.on && (dot(d, fwd_) < -14.f || length(d) > 110.f)) h.on = false;
        if (!h.on) {
            const isl::RoutePt r = world_->route(s_ + 30.0 + 22.0 * i);
            const float lat = (i % 2 ? 1.f : -1.f) * rng_.range(9.f, 24.f);
            h.on = true;
            h.age = 0.f;
            h.p = vec3(r.x - std::sin(r.head) * lat, 0.f, r.z + std::cos(r.head) * lat);
            h.head = r.head + (lat > 0.f ? -1.f : 1.f) * rng_.range(0.25f, 0.8f);
            h.v = rng_.range(2.6f, 4.4f);
        }
        h.age += dt;
        h.p = h.p + vec3(std::cos(h.head), 0.f, std::sin(h.head)) * (h.v * dt);
    }
    // ---- the bubbles: a cloud of them as it goes in, rising
    if (dive_.how == DEEP && dive_.since < 0.7f && bubbles_.size() < 130) {
        for (int k = 0; k < 4; k++) {
            Bubble b;
            const float D = rng_.range(1.1f, 4.f);
            b.p = eye_ + fwd_ * D + right_ * (D * rng_.range(-1.f, 1.f)) + up_ * (D * rng_.range(-0.5f, 0.55f));
            b.p.y = std::min(b.p.y, -0.05f);
            b.v = fwd_ * (vel_ * 0.85f) + vec3(rng_.range(-0.4f, 0.4f), rng_.range(-1.4f, 0.2f), rng_.range(-0.4f, 0.4f));
            b.r = 0.006f + 0.04f * std::pow(rng_.uniform(), 3.f);
            b.t = 0.f;
            b.life = rng_.range(0.9f, 2.2f);
            bubbles_.push_back(b);
        }
    }
    for (Bubble& b : bubbles_) {
        b.t += dt;
        const vec3 rise(0.f, 0.9f + 9.f * b.r, 0.f);
        b.v = lerp(b.v, rise, 1.f - std::exp(-1.6f * dt));
        b.p = b.p + b.v * dt + vec3(std::sin(b.t * 9.f + b.r * 900.f), 0.f, std::cos(b.t * 8.f + b.r * 700.f)) * (0.12f * dt);
    }
    bubbles_.erase(std::remove_if(bubbles_.begin(), bubbles_.end(), [](const Bubble& b) { return b.t > b.life || b.p.y > -0.02f; }), bubbles_.end());
}

// What is in view: the reef's stretches, what grows on them, the shoals, the animals, the hulls.
void IslandsUniverse::gatherUnder() {
    using namespace isl;
    for (auto& v : life_) v.clear();
    reefDraws_.clear();
    auto row = [&](int i) { return std::sqrt(vp_.at(i, 0) * vp_.at(i, 0) + vp_.at(i, 1) * vp_.at(i, 1) + vp_.at(i, 2) * vp_.at(i, 2)); };
    const float sx = row(0), sy = row(1);
    // (how big it is in the picture, in pixels; 0 out of it)
    auto seen = [&](const vec3& c, float r) {
        const vec4 q = vp_ * vec4(c.x, c.y, c.z, 1.f);
        if (q.w < -r || std::fabs(q.x) > std::max(q.w, 0.f) + r * (sx + 1.f) || std::fabs(q.y) > std::max(q.w, 0.f) + r * (sy + 1.f)) return 0.f;
        return r * sy * (float)wH_ / std::max(q.w, 0.1f);
    };
    const float reach = light_ ? 62.f : 82.f;
    for (const auto& g : reef_.segs) {
        if (!g->ready || g->fresh) continue;
        const vec3 o = g->o - eye_;
        if (seen(o + vec3(0.f, -14.f, 0.f), 100.f) <= 0.f || length(o) > 150.f) continue;
        reefDraws_.push_back(g.get());
        for (const Part& p : g->life) {
            const vec3 c = vec3(p.in.a[0], p.in.a[1], p.in.a[2]) + o;
            const float r = std::max(p.in.b[0], p.in.b[1]), d = length(c);
            if (d > reach) continue;
            if (seen(c, r) < (light_ ? 8.f : 2.5f)) continue;
            Inst q = p.in;
            const float k = 1.f - smoothstepf(reach * 0.8f, reach, d);
            for (int i = 0; i < 3; i++) q.b[i] *= k;
            q.a[0] += g->o.x;
            q.a[2] += g->o.z;
            life_[p.mesh].push_back(q);
        }
    }
    std::sort(reefDraws_.begin(), reefDraws_.end(), [&](const Reef::Seg* a, const Reef::Seg* b) { return length(a->o - eye_) < length(b->o - eye_); });
    // a point beside the route, and how it runs there
    auto at = [&](double s, float lat, float y, float& head) {
        const RoutePt r = world_->route(s);
        head = r.head;
        return vec3(r.x - std::sin(r.head) * lat, y, r.z + std::cos(r.head) * lat);
    };
    for (const Shoal& h : shoals_) {
        float head;
        const float wander = 1.6f * std::sin(worldTime_ * 0.23f + h.seed * 20.f), lat = h.lat + wander;
        const float ground = std::max({reef_.height(h.s, lat), reef_.height(h.s + 4.0, lat), reef_.height(h.s - 4.0, lat), -30.f});
        const vec3 c = at(h.s, lat, std::min(ground + h.up + 1.f, -1.8f), head);
        const float along = h.v >= 0.f ? head : head + PI, turn = 0.35f * std::cos(worldTime_ * 0.23f + h.seed * 20.f) * (h.v >= 0.f ? 1.f : -1.f);
        const vec3 f(std::cos(along), 0.f, std::sin(along)), n(-f.z, 0.f, f.x);
        const float S = (h.kind == 1 ? 0.8f : h.kind == 2 ? 0.55f : 0.5f), R = h.kind == 1 ? 1.9f : 0.62f * std::cbrt((float)h.n) * h.wide;
        const vec3 tone = h.kind == 0 ? vec3(0.22f, 0.42f, 0.62f) : h.kind == 1 ? vec3(0.8f, 0.55f, 0.06f) : h.kind == 2 ? vec3(0.62f, 0.66f, 0.56f) : vec3(0.16f, 0.2f, 0.45f);
        const float in = smoothstepf(0.f, 2.f, h.age);
        if (seen(c - eye_, R * 2.5f) <= 0.f) continue;
        for (int i = 0; i < h.n; i++) {
            const uint32_t k = (uint32_t)(h.seed * 1e6f) + (uint32_t)i * 7919u;
            const float a = hashf(k) * TAU, u = hashf(k + 1u) * 2.f - 1.f, r = std::cbrt(hashf(k + 2u)), w = std::sqrt(1.f - u * u), t = worldTime_ * (0.35f + 0.3f * hashf(k + 3u)) + hashf(k + 4u) * 30.f;
            const vec3 p = c + f * (R * 1.9f * r * w * std::cos(a) + 0.35f * std::sin(t)) + n * (R * r * w * std::sin(a) + 0.2f * std::sin(t * 1.3f + 1.f)) + vec3(0.f, R * 0.6f * r * u + 0.16f * std::sin(t * 0.9f + 2.f), 0.f);
            const float yaw = -(along + turn + 0.16f * std::sin(t * 1.3f)), pitch = 0.1f * std::cos(t * 0.9f);
            const float s = S * (0.8f + 0.4f * hashf(k + 5u)) * in;
            Inst q = inst(R_FISH, p, vec3(s, s * (h.kind == 1 || h.kind == 3 ? 1.35f : 1.f), s), qMul(qYaw(yaw), qAxis(vec3(0, 0, 1), pitch)), tone * (0.85f + 0.3f * hashf(k + 6u)), (float)h.kind, hashf(k + 7u));
            if (p.y < -0.6f) life_[R_FISH].push_back(q);
        }
    }
    auto animal = [&](const Swimmer& w, int kind, float size, const vec3& tone, float lean) { // (leaning: over 0, its belly to the camera)
        if (!w.on) return;
        float head;
        const float t = w.age, lat = w.lat + (w.lat > 0.f ? 1.f : -1.f) * 0.8f * std::sin(t * 0.4f);
        const float ground = std::max({reef_.height(w.s, lat), reef_.height(w.s + 3.0, lat), -30.f});
        const float y = std::min(std::max(eye_.y + w.up + 0.5f * std::sin(t * 0.5f), ground + 1.4f), -1.4f);
        const vec3 p = at(w.s, lat, y, head);
        const float side = w.lat > 0.f ? 1.f : -1.f;
        const Q q = qMul(qMul(qYaw(-(head + PI + side * (0.32f + 0.2f * std::cos(t * 0.4f)))), qAxis(vec3(0, 0, 1), 0.12f + 0.1f * std::cos(t * 0.5f))), qAxis(vec3(1, 0, 0), side * (0.12f * std::sin(t * 0.4f) - lean)));
        life_[kind].push_back(inst(kind, p, vec3(size * smoothstepf(0.f, 1.5f, t)), q, tone, 0.f, 0.31f));
    };
    animal(turtle_, R_TURTLE, 2.1f, vec3(0.3f), -0.32f);
    animal(ray_, R_RAY, 4.4f, vec3(0.3f), 0.4f);
    for (const Hull& h : hulls_) {
        if (!h.on) continue;
        life_[R_HULL].push_back(inst(R_HULL, h.p + vec3(0.f, 0.35f, 0.f), vec3(10.f, 1.25f, 3.2f) * smoothstepf(0.f, 2.f, h.age), qYaw(-h.head), vec3(0.34f, 0.33f, 0.32f), 0.f, 0.2f));
        life_[R_HULL].push_back(inst(R_HULL, h.p + vec3(0.f, -0.6f, 0.f), vec3(1.7f, 1.2f, 0.28f) * smoothstepf(0.f, 2.f, h.age), qYaw(-h.head), vec3(0.2f), 0.f, 0.2f)); // its keel
    }
}

// =====================================================================================================
// Drawn
// =====================================================================================================

void IslandsUniverse::setUnder(GLuint p) {
    const isl::VariantDef& V = isl::VARIANTS[variant_];
    set3f(p, "uEye", eye_);
    set3f(p, "uSunDir", sunUnder_);
    set1f(p, "uTime", worldTime_);
    set3f(p, "uExt", vec3(V.ext[0], V.ext[1], V.ext[2]));
    set1f(p, "uFog", V.fog);
    ugl::set2f(p, "uInvRes", 1.f / wW_, 1.f / wH_);
    float pal[isl::UNDER_COUNT * 3];
    for (int i = 0; i < isl::UNDER_COUNT; i++) {
        const vec3 c = lin(V.under[i]);
        pal[i * 3] = c.x; pal[i * 3 + 1] = c.y; pal[i * 3 + 2] = c.z;
    }
    glUniform3fv(ugl::U(p, "uUnder"), isl::UNDER_COUNT, pal);
    set1i(p, "uNoiseT", 1);
    set1i(p, "uWaveT", 2);
    set1i(p, "uCrownT", 3);
    set1i(p, "uCausT", 4);
    set1i(p, "uShaftT", 0);
}

void IslandsUniverse::drawShafts() {
    shaftT_.bind();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glUseProgram(progShaft_);
    setMat(progShaft_, "uInvVP", invVp_);
    set3f(progShaft_, "uEye", eye_);
    set3f(progShaft_, "uSunDir", sunUnder_);
    set1f(progShaft_, "uTime", worldTime_);
    set1i(progShaft_, "uSteps", light_ ? 7 : 14);
    set1i(progShaft_, "uCausT", 4);
    set1i(progShaft_, "uNoiseT", 1);
    ugl::drawFullscreen();
}

// The picture from under the water; crossing: only below the waterline, over what is drawn above it.
void IslandsUniverse::drawUnder(bool crossing) {
    const float eyeY = eye_.y;
    eye_.y = std::min(eyeY, dive_.y);
    eye_.y = std::min(eye_.y, -0.25f);
    near_ = 0.12f;
    far_ = 260.f;
    proj_ = mat4::perspective(fov_ * PI / 180.f, (float)width_ / height_, near_, far_);
    vp_ = proj_ * view_;
    invVp_ = inverse(vp_);
    gatherUnder();
    for (int m = 0; m < isl::R_COUNT; m++) {
        if (life_[m].empty()) continue;
        glBindBuffer(GL_ARRAY_BUFFER, lifeInst_[m]);
        glBufferData(GL_ARRAY_BUFFER, life_[m].size() * sizeof(Inst), life_[m].data(), GL_STREAM_DRAW);
    }
    drawShafts();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shaftT_.tex);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    glViewport(0, 0, wW_, wH_);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);
    auto lineOf = [&](GLuint p) {
        ugl::set4f(p, "uLine", line_, lineTilt_, 0.016f, (float)width_ / height_);
        set1f(p, "uLineT", worldTime_);
    };
    if (crossing) {
        const int top = std::clamp((int)((line_ + 0.05f) * wH_), 0, wH_);
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, wW_, top);
        glClear(GL_DEPTH_BUFFER_BIT);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glDepthRange(0.0, 0.0);
        glUseProgram(progMask_);
        lineOf(progMask_);
        ugl::drawFullscreen();
        glDepthRange(0.0, 1.0);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    } else {
        glClearColor(0.f, 0.f, 0.f, 0.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    // what grows and swims there
    glUseProgram(progLife_);
    setUnder(progLife_);
    setMat(progLife_, "uVP", vp_);
    for (int m = 0; m < isl::R_COUNT; m++) {
        if (life_[m].empty()) continue;
        glBindVertexArray(lifeVao_[m]);
        glDrawArraysInstanced(GL_TRIANGLES, 0, lifeCount_[m], (GLsizei)life_[m].size());
    }
    // the ground
    glUseProgram(progReef_);
    setUnder(progReef_);
    setMat(progReef_, "uVP", vp_);
    {
        const double ax = (double)eye_.x + world_->ox, az = (double)eye_.z + world_->oz, T = 4032.0; // (a whole number of each repeat)
        ugl::set2f(progReef_, "uTile", (float)(ax - std::floor(ax / T) * T), (float)(az - std::floor(az / T) * T));
        const GLint uOff = ugl::U(progReef_, "uOff");
        for (const isl::Reef::Seg* g : reefDraws_) {
            glUniform3f(uOff, g->o.x - eye_.x, -eye_.y, g->o.z - eye_.z);
            glBindVertexArray(reefVao_[g->slot]);
            glDrawElements(GL_TRIANGLES, reefIdxCount_, GL_UNSIGNED_SHORT, nullptr);
        }
    }
    // the water behind, the surface over it
    glDepthRange(1.0, 1.0);
    glDepthMask(GL_FALSE);
    glUseProgram(progBlue_);
    setUnder(progBlue_);
    setMat(progBlue_, "uInvVP", invVp_);
    {
        float h[12];
        for (int i = 0; i < 3; i++) {
            h[i * 4] = hulls_[i].p.x; h[i * 4 + 1] = hulls_[i].p.z; h[i * 4 + 2] = hulls_[i].head;
            h[i * 4 + 3] = hulls_[i].on ? hulls_[i].v : 0.f;
        }
        glUniform4fv(ugl::U(progBlue_, "uHulls"), 3, h);
    }
    ugl::drawFullscreen();
    glDepthRange(0.0, 1.0);
    // the bubbles, the waterline
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    {
        std::vector<float> v;
        v.reserve(bubbles_.size() * 8 + 8);
        for (const Bubble& b : bubbles_) {
            const vec3 p = b.p - eye_;
            const float d = length(p), a = smoothstepf(0.f, 0.12f, b.t) * (1.f - smoothstepf(b.life * 0.6f, b.life, b.t)) * smoothstepf(0.4f, 0.9f, d);
            const float f[8] = {p.x, p.y, p.z, b.r, a, 0.f, 0.f, 0.f};
            v.insert(v.end(), f, f + 8);
        }
        if (v.empty()) v.assign(8, 0.f); // (drawn from the first time on: not a program new to the driver in play)
        glUseProgram(progBubble_);
        setUnder(progBubble_);
        setMat(progBubble_, "uVP", vp_);
        set3f(progBubble_, "uRight", right_);
        set3f(progBubble_, "uUp", up_);
        glBindVertexArray(bubbleVao_);
        glBindBuffer(GL_ARRAY_BUFFER, bubbleVbo_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)(v.size() / 8));
    }
    if (crossing) {
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_DEPTH_TEST);
        glUseProgram(progEdge_);
        lineOf(progEdge_);
        const isl::VariantDef& V = isl::VARIANTS[variant_];
        set3f(progEdge_, "uLight", lin(V.under[2]) * 0.9f + vec3(0.12f) * V.under[2].k);
        set3f(progEdge_, "uDark", lin(V.under[0]) * 0.8f);
        ugl::drawFullscreen();
        glEnable(GL_DEPTH_TEST);
    }
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    eye_.y = eyeY;
}
