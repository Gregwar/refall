#include "carddiff.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game.hpp"
#include "layout.hpp"

namespace carddiff {

namespace {
constexpr float SLOWEST = 0.3f, TOP = 27.7f; // the scale's ends (under EASY's x0.45; the gravity's cap: 60 rows a second)

float easeOut(float k) { k = 1.f - saturate(k); return 1.f - k * k * k; }
float place(float speed) { return saturate(std::log(std::max(speed, SLOWEST) / SLOWEST) / std::log(TOP / SLOWEST)); }
} // namespace

float speed(float velocity, float multiplier) {
    return std::min((1.f + 9.f * Game::speedDifficulty(velocity)) * multiplier, TOP);
}

float voyageMultiplier(int diff) { return diff < DIFF_HARD ? freePlayMultiplier(diff) : expertRules(diff) ? 1.15f : 1.f; }

float levelSpeed(const CampaignSong& level, int diff) {
    return speed(level.level[diff], voyageMultiplier(diff));
}

void range(const Campaign& c, int diff, float& lo, float& hi) {
    lo = hi = c.levels() ? levelSpeed(c.level(0), diff) : 1.f;
    for (int i = 1; i < c.levels(); i++) {
        const float v = levelSpeed(c.level(i), diff);
        lo = std::min(lo, v), hi = std::max(hi, v);
    }
}

float share(float v, float lo, float hi) {
    if (hi < lo * 1.05f) return lo > 15.f ? 1.f : 0.f;
    return saturate(std::log(std::max(v, 0.01f) / lo) / std::log(hi / lo));
}

Col heat(float k) {
    return k < 0.5f ? mixc(hex(0xffbd6b), hex(0xff8638), k * 2.f) : mixc(hex(0xff8638), hex(0xff3c36), k * 2.f - 1.f);
}

void strip(Painter& p, float x0, float x1, float y, float width, const std::vector<Col>& c) {
    const float h = std::max(1.f, std::round(width)), top = std::round(y - h * 0.5f), step = (x1 - x0) / (float)std::max<size_t>(1, c.size() - 1);
    for (size_t i = 0; i + 1 < c.size(); i++) {
        const float a = x0 + step * (float)i, b = a + step;
        p.tri(a, top, b, top, b, top + h, c[i], c[i + 1], c[i + 1]);
        p.tri(a, top, b, top + h, a, top + h, c[i], c[i + 1], c[i]);
    }
}

std::string ratio(float v) {
    char b[24];
    std::snprintf(b, sizeof(b), v < 1.995f ? "x%.2f" : "x%.1f", v);
    std::string s = b;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s;
}

void draw(Painter& p, int w, int h, const Renderer::CardPlace& at, const State& s) {
    const float gone = 1.f - saturate(s.out);
    if (!at.ok || s.t <= 0.f || gone <= 0.f) return;
    const float W = (float)w, H = (float)h, in = smoothstepf(0.f, 0.5f, s.t);
    // the inks: the card's, and the speeds' colours (deeper as a light world comes up)
    const float day = 1.f - 0.5f * at.day;
    auto ink = [&](float a) { return Col{at.ink.x, at.ink.y, at.ink.z, a * in}; };
    auto warm = [&](float speed) { const Col c = heat(share(speed, s.lo, s.hi)); return Col{c.r * day, c.g * day, c.b * day, in}; };
    const float x0 = W * (layout::compact ? 0.08f : layout::touchPx > 0.f ? 0.5f - 0.5f * layout::cardW() : 0.16f), len = W - 2.f * x0, y = layout::areaH(H) * 0.84f;
    const float lw = std::max(1.f, H / 720.f), to = len * place(s.speeds[s.diff]) * easeOut((s.t - 0.05f) / 0.8f);
    // the words: a share of the world's capitals, never too small to read on a phone, never wider than the line
    const Painter::Font f = Painter::JOSEFIN;
    const float track = 0.3f, gap = 0.9f, apart = 1.8f; // (ems: before the speed; after the mode)
    float em = std::max({at.cap * 0.8f / p.capHeight(f, 1.f), std::min(W, H) * 0.022f, 12.f * std::max(layout::touchPx, layout::renderShare)});
    struct Word { std::string s; float before; Col c; };
    std::vector<Word> words;
    if (!s.mode.empty()) words.push_back({s.mode, 0.f, ink(1.f)});
    if (s.scale) {
        words.push_back({difficultyName(s.diff), s.mode.empty() ? 0.f : apart, ink(1.f)});
        words.push_back({ratio(s.speeds[s.diff]), gap, warm(s.speeds[s.diff])});
    } else if (!s.record.empty()) {
        const Col gold = hex(0xffcf6b);
        words.push_back({"BEST " + s.record, apart, Col{gold.r * day, gold.g * day, gold.b * day, in}});
    }
    float wide = 0.f; // (ems)
    for (const Word& q : words) wide += q.before + p.width(f, q.s, 100.f, track) / 100.f;
    em = std::min(em, len / std::max(1.f, wide));
    const auto say = [&](float middle) {
        const float half = 0.5f * wide * em, base = y - std::max(H * 0.032f, em * 0.9f);
        float x = std::clamp(middle, x0 + half, std::max(x0 + half, x0 + len - half)) - half;
        for (const Word& q : words) {
            x += q.before * em;
            p.text(f, q.s, x, base, em, q.c, -1, track);
            x += p.width(f, q.s, em, track);
        }
    };
    p.begin(w, h);
    p.setFade(gone);
    if (!s.scale) {
        say(0.5f * W);
        p.setFade(1.f);
        p.end();
        return;
    }
    p.line(x0, y, x0 + len, y, lw, ink(0.26f));
    for (int d = 0; d < DIFF_COUNT; d++) {
        if (d == s.diff) continue; // (the lit end)
        const float mx = len * place(s.speeds[d]);
        p.circle(x0 + mx, y, lw * 4.6f, Col{0.f, 0.f, 0.f, in * (1.f - at.day)}); // (the line stops short of it)
        p.circle(x0 + mx, y, lw * 2.9f, mx <= to + 1.f ? warm(s.speeds[d]) : ink(0.55f));
    }
    const auto speedAt = [&](float k) { return SLOWEST * std::pow(TOP / SLOWEST, k); }; // (the speed at a place along the line)
    std::vector<Col> lit;
    for (int i = 0; i <= 32; i++) lit.push_back(warm(speedAt(to / len * (float)i / 32.f)));
    strip(p, x0, x0 + to, y, lw * 1.9f, lit);
    p.circle(x0 + to, y, lw * 5.f, warm(speedAt(to / len)));
    say(x0 + to); // (over its end, kept inside the line)
    p.setFade(1.f);
    p.end();
}

} // namespace carddiff
