// CELESTIAL OCEAN's drops: one of two, drawn at random for each and never the same twice running. Each is one continuous
// move of the scene as it stands, its sea, its sky, its stars and its lit world (OceanScene, from the usual view), made
// ahead of the drop so that all is in place on its first beat, and back after it (dropmove.hpp).
//   MIRROR     the eye rises a little as the sea goes still, a mirror with every star in it; the Milky Way stands up in an
//              arch over the well, and its reflection makes it a ring all round. The stars turn on the beats, and on each
//              beat a ring runs out over the water from under the well, a broader one on the bar
//   MOONRISE   the moon, or the planet, comes behind the well and grows as wide as the view, its foot in the sea, its
//              ground or its clouds in sight. Its day goes round its edge, its light over all the water, and the sea heaves
//              towards it, bar by bar
#include <algorithm>
#include <cmath>

#include "layout.hpp"
#include "universes/skyocean/skyocean.hpp"

namespace {
float ease(float t) { t = saturate(t); return t * t * t * (t * (t * 6.f - 15.f) + 10.f); }
float wave(double beats, double period, float at = 0.f) { return std::cos(TAU * (float)(beats / period - std::floor(beats / period)) - at); }
} // namespace

void SkyOceanUniverse::stepDrop(const MusicState& m, float dt, float wdt) {
    if (dt <= 0.f) return; // (a pause: all as it is)
    // (a jump in the song: its movements go on from where they are)
    if (lastSeen_ >= 0.0 && std::fabs(beat_ - lastSeen_) > 1.0) base_ += std::round(beat_ - lastSeen_);
    lastSeen_ = beat_;
    if (drop_.how == DropMove::AWAY) { drop_.lead = 2.7f; drop_.back = 1.6f; drop_.spring = 5.5f; }
    // (test hook: REFALL_CELESTIAL_DROP=1 MIRROR, 2 MOONRISE)
    if (drop_.move(inDrop_, m, overT_ < 0.f, dt)) {
        which_ = nextDrop(draw_, which_, DROPS, "REFALL_CELESTIAL_DROP");
        base_ = std::round(beat_ + std::max(drop_.to, 0.f) * m.bpm / 60.f);
        go_ = beatK_ = barK_ = 0.f;
        for (vec4& r : rings_) r = {0.f, 1.f, 0.f, 0.f};
    }
    scene_ = OceanScene();
    if (drop_.how == DropMove::AWAY) return;
    const double b = beat_ - base_;
    const long long n = (long long)std::floor(b + 1e-4);
    auto push = [](double x, float k) { const float f = (float)(x - std::floor(x)); return (1.f - std::exp(-f * 22.f)) * std::exp(-f * k); };
    go_ = approach(go_, drop_.on ? 1.f : 0.f, drop_.on ? 7.f : 2.5f, dt);
    beatK_ = approach(beatK_, drop_.on ? push(b, 3.2f) : 0.f, 30.f, dt);
    barK_ = approach(barK_, drop_.on ? push(b * 0.25, 5.f) : 0.f, 30.f, dt);
    if (which_ == MIRROR && drop_.on && n != lastBeat_ && drop_.s > 0.6f) {
        const bool bar = (n & 3) == 0;
        rings_[nextRing_++ % 4] = {2.f, bar ? 7.f : 4.f, bar ? 0.24f : 0.13f, 0.f};
    }
    lastBeat_ = n;
    if (which_ == MIRROR) playMirror(drop_.s, wdt);
    else playMoonrise(drop_.s, b);
}

void SkyOceanUniverse::playMirror(float s, float wdt) {
    OceanScene& c = scene_;
    c.horizon = lerpf(c.horizon, -1.4f, s);
    c.eye = lerpf(c.eye, 5.5f, s);
    c.mirror = ease(s * 1.15f - 0.10f);
    c.arch = s * (0.55f + 0.45f * go_);
    c.sea = 1.f - s;
    c.wind = lerpf(1.f, 0.02f, s);
    c.pole = {0.f, lerpf(2.f, -6.7f, s)};
    c.spin = s * (0.03f + go_ * (0.075f + 0.10f * beatK_));
    // the world a little lower, to have its double under it: where (a share of the view's half width, board units), its size
    static const float AT[4][3] = {{0.80f, -0.2f, 3.2f}, {1.36f, 1.5f, 13.6f}, {-0.90f, -0.6f, 4.2f}, {0.80f, -0.2f, 1.9f}};
    const float* w = AT[variant_ & 3];
    c.world[0] = w[0] * viewH_.x;
    c.world[1] = w[1];
    c.world[2] = w[2];
    c.worldK = viewH_.x < 15.f ? 0.f : s; // (a screen held upright: it stays over the well)
    for (vec4& r : rings_) {
        r.x += 38.f * wdt;
        r.z *= std::exp(-0.75f * wdt);
    }
}

void SkyOceanUniverse::playMoonrise(float s, double b) {
    OceanScene& c = scene_;
    const float wide = std::min(1.f, viewH_.x / 21.2f);
    c.world[1] = lerpf(-16.f, -2.6f + 0.5f * wave(b, 8.0) * go_, ease(s));
    c.world[2] = (15.6f + 0.25f * barK_) * wide;
    c.worldK = ease(s * 1.05f);
    // its day, from one side of its edge to the other
    const float an = 1.35f * wave(b, 16.0, 1.2f) * go_ + (variant_ == 2 ? -0.5f : 0.5f) * (1.f - go_);
    c.sun = normalize(vec3{std::sin(an) * 0.95f, std::cos(an) * 0.90f, -1.35f});
    c.sunK = s;
    c.relief = s;
    c.path = s;
    c.sea = lerpf(1.f, 1.25f, s);
    c.tide = s * (0.35f + go_ * (0.30f + 0.35f * wave(b, 4.0)));
    c.sail = s * go_ * (3.f + 6.f * beatK_);
}
