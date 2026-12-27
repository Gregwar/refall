#include "universes/pixel/rings.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "mathutil.hpp"

namespace pixu {

namespace {
constexpr float LIFE = 6.f; // beats a ring lasts
constexpr float FADE = 1.f; // seconds the last ones take to go at the drop's end
constexpr int REACH = 360;  // canvas pixels: farther than any ring goes
float easeOut(float t) { t = saturate(t); return 1.f - (1.f - t) * (1.f - t) * (1.f - t); }

// Each place's tones: a ring's flanks, then its heart, one pixel in two (gold woven into white where the sky is pale).
constexpr uint8_t TONE[8][3] = {{5, 6, 6}, {5, 6, 6}, {5, 7, 5}, {4, 14, 14}, {6, 8, 8}, {5, 6, 6}, {4, 5, 5}, {6, 7, 6}};
} // namespace

void Rings::start(double beat) {
    on_ = true;
    beat_ = beat;
    first_ = next_ = std::floor(beat + 0.5);
    for (Ring& r : rings_) r.out = std::max(r.out, 0.001f); // (another drop's, still on their way)
}

void Rings::step(double beat, float dt) {
    if (beat < beat_ - 1.0 || beat > beat_ + 4.0) { // another song, or a jump in this one
        rings_.clear();
        first_ = next_ = std::floor(beat + 0.5);
    }
    beat_ = beat;
    for (; on_ && next_ <= beat + 0.5 && (next_ <= beat || next_ == first_); next_ += 1.0)
        rings_.push_back({next_, next_ == first_ || std::fmod(next_, 4.0) == 0.0, next_ == first_, 0.f});
    for (size_t i = 0; i < rings_.size();) {
        Ring& r = rings_[i];
        if (!on_ || r.out > 0.f) r.out += dt;
        if (beat - r.born > LIFE || r.out > FADE) rings_.erase(rings_.begin() + (long)i);
        else i++;
    }
}

void Rings::draw(Canvas& cv, Theme place, int sunX, int sunY, int bottom, const std::vector<Box>& letters) const {
    if (rings_.empty()) return;
    std::array<float, REACH> amt{}; // the light at each distance from the sun
    for (const Ring& g : rings_) {
        const float age = std::max(0.f, (float)(beat_ - g.born));
        const float r = 13.f + 44.f * age + (g.first ? 44.f * easeOut(age * 1.8f) : 0.f); // (the first one springs out)
        const float w = (g.broad ? 12.f : 6.f) + age * 0.8f;
        const float a = (g.broad ? 1.f : 0.72f) * saturate(1.f - age / LIFE) * saturate(age * 9.f + 0.5f) * (1.f - smoothstepf(0.f, FADE, g.out));
        for (int d = std::max(0, (int)(r - 2 * w)); d < std::min(REACH, (int)(r + 2 * w)); d++)
            amt[(size_t)d] = std::max(amt[(size_t)d], a * std::exp(-(d - r) * (d - r) / (w * w)));
    }
    const uint8_t* q = TONE[(int)place];
    for (int y = 0; y < std::min(bottom, cv.h); y++)
        for (int x = 0; x < cv.w; x++) {
            const size_t i = (size_t)y * cv.w + x;
            if ((cv.cls[i] & 0x3F) != K_SKY) continue;
            const int dx = x - sunX, dy = y - sunY, d = (int)std::sqrt((float)(dx * dx + dy * dy));
            if (d >= REACH || amt[(size_t)d] < 0.12f) continue;
            float a = amt[(size_t)d];
            for (const Box& b : letters) { // a quarter of it under them, back to the whole in ten pixels
                const float away = std::hypot((float)std::max({b.x0 - x, x - b.x1 + 1, 0}), (float)std::max({b.y0 - y, y - b.y1 + 1, 0}));
                if (away < 10.f) a = std::min(a, amt[(size_t)d] * (0.25f + 0.075f * away));
            }
            a = std::floor(a * 5.f + 0.35f) / 5.f; // five steps
            if (dith(a * 0.95f, x, y)) cv.px[i] = q[a > 0.5f ? 1 + ((x + y) & 1) : 0];
        }
}

void Rings::light(Canvas& cv, const Variant& V, const Palette& P, int x0, int y0, int x1, int y1) const {
    if (rings_.empty()) return;
    float near = 0; // the newest ring's
    for (const Ring& g : rings_) near = std::max(near, (1.f - smoothstepf(0.f, FADE, g.out)) * (0.2f + 0.2f * std::exp(-3.f * std::max(0.f, (float)(beat_ - g.born)))));
    const float mid = y0 + 96.f, reach = 90.f;
    for (int side = 0; side < 2; side++) {
        const float amt = near * ((V.sunX >= 0.5f) == (side == 1) ? 1.f : 0.5f);
        for (int y = std::max(0, y0 - 20); y < std::min(y1, cv.h); y++) {
            const float a = amt * saturate(1.25f - std::fabs(y - mid) / reach);
            int lit = 0;
            for (int i = 0; i < x1 - x0 && lit < 3; i++) { // the first block a ray meets in this row
                const int x = side ? x1 - 1 - i : x0 + i;
                if (!cv.in(x, y) || cv.kind(x, y) != K_STACK) { if (lit) break; continue; }
                if (lit == 0 ? dith(a * 1.5f, x, y) : dith((a - 0.35f * lit) * 1.2f, x, y))
                    cv.set(x, y, lit == 0 ? V.sun : P.lighter[cv.get(x, y)], K_STACK);
                lit++;
            }
        }
    }
}

} // namespace pixu
