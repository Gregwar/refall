// SAKURA: what goes by. Each drawing is made from a seed (its box in the board's units, its zero on the ground line), in the
// order a hand would: the wash, the shade, the lines. Spring is drawn apart (Brush::bloom), over the same box.
#include <algorithm>
#include <cmath>

#include "worlds/sakura/sakura.hpp"

namespace sakura {

namespace {

Pig leaf(float k, float blue = 0.25f) { return {k, 0.f, k * blue, 0.f, 0.f, 1.f}; }
const Pig BARE{};

Pts line2(const V2& a, const V2& b, float sag, int n = 5) {
    Pts p;
    for (int i = 0; i <= n; i++) {
        const float u = (float)i / (float)n;
        V2 q = mix(a, b, u);
        q.y -= sag * 4.f * u * (1.f - u);
        p.push_back(q);
    }
    return p;
}

// ---------------------------------------------------------------- the sky

// A heap of cloud: rounds set along its back, the outline where none hides another, each arc curling in a little.
void cloud(Brush& b, float W, float H) {
    struct Round { V2 c; float r; };
    std::vector<Round> rs;
    Dice& d = b.dice;
    const float peak = d.in(-0.22f, 0.22f), base = H * 0.13f;
    auto back = [&](float x) { // the heap's own line
        const float u = clampf((x / (W * 0.5f) - peak) / (1.f + (x > peak * W * 0.5f ? -peak : peak)), -1.f, 1.f);
        return base + (H - base) * std::pow(std::max(0.f, 1.f - u * u), 1.3f) * (0.88f + 0.16f * wave(b.dice.s, x * 0.9f));
    };
    for (float x = -W * 0.47f; x < W * 0.47f;) {
        const float top = back(x), r = clampf(top * d.in(0.26f, 0.46f), H * 0.09f, H * 0.34f);
        rs.push_back({{x, std::max(base, top - r)}, r});
        x += r * d.in(0.75f, 1.25f);
    }
    const size_t outer = rs.size();
    for (size_t i = 0; i < outer; i++) // (and its body under them)
        if (rs[i].c.y > base + rs[i].r) rs.push_back({{rs[i].c.x + d.pm(0.3f) * rs[i].r, rs[i].c.y * 0.5f}, rs[i].r * 1.15f});
    for (const Round& q : rs) { Pts t{{q.c.x - q.r * 0.96f, q.c.y}, {q.c.x + q.r * 0.96f, q.c.y}}, o{{q.c.x - q.r * 0.96f, 0.f}, {q.c.x + q.r * 0.96f, 0.f}}; b.strip(t, o, BARE, BARE); }
    std::vector<Round> back2front = rs;
    std::sort(back2front.begin(), back2front.end(), [](const Round& p, const Round& q) { return p.c.y > q.c.y; });
    for (size_t k = 0; k < back2front.size(); k++) { // (each round hides the shade of those behind; its own lies at its lower right)
        const Round& q = back2front[k];
        Pts p;
        for (int i = 0; i < 48; i++) p.push_back(q.c + polar((float)i * TAU / 48.f, q.r));
        b.fill(p, BARE);
        const V2 to = polar(d.in(2.0f, 2.5f), q.r * d.in(0.26f, 0.40f)); // (toward the light)
        for (int pass = 0; pass < 2; pass++) {
            Pts o, i;
            const float in = pass ? 0.5f : 1.f;
            for (int j = 0; j <= 24; j++) { const float a = lerpf(-2.5f, 0.75f, (float)j / 24.f); o.push_back(q.c + polar(a, q.r * 1.005f)); i.push_back(q.c + to * (in * std::pow(std::sin(PI * (float)j / 24.f), 0.8f)) + polar(a, q.r * (1.f - 0.06f * std::fabs(wave(d.s + k, a * 2.3f))))); }
            b.strip(o, i, glaze(0.02f, 0.05f, 0.11f), glaze(0.02f, 0.04f, 0.07f));
        }
    }
    b.mode(Brush::ATOP);
    for (int i = 0; i < 7; i++) b.blob({d.pm(W * 0.40f), base * d.in(0.5f, 1.4f)}, W * d.in(0.14f, 0.24f), H * 0.10f, glaze(0.02f, 0.06f, 0.14f), 0.9f, 0.6f);
    b.mode(Brush::OVER);
    auto hidden = [&](const V2& p, const Round* but) {
        for (const Round& o : rs) if (&o != but && len(p - o.c) < o.r - 0.004f) return true;
        return p.y < base * 0.9f;
    };
    for (size_t i = 0; i < outer; i++) {
        const Round& q = rs[i];
        const int N = 90;
        int start = -1;
        for (int j = 0; j < N; j++) if (hidden(q.c + polar((float)j * TAU / N, q.r), &q)) { start = j; break; }
        if (start < 0) continue;
        Pts arc;
        auto flushArc = [&](float from) {
            if (arc.size() > 5) {
                // (its clockwise end curls into the heap)
                const float a1 = from;
                Pts p;
                for (int k = 6; k > 0; k--) { const float u = (float)k / 6.f; p.push_back(q.c + polar(a1 - 0.5f * u, q.r * (1.f - 0.16f * u * u))); }
                if (arc.size() < 14) p.clear();
                p.insert(p.end(), arc.begin(), arc.end());
                b.pen(p, 1.9f, 1, 0.92f);
            }
            arc.clear();
        };
        float a0 = 0.f;
        for (int j = 1; j <= N; j++) {
            const float a = (float)(start + j) * TAU / N;
            const V2 p = q.c + polar(a, q.r);
            if (hidden(p, &q)) { flushArc(a0); continue; }
            if (arc.empty()) a0 = a;
            arc.push_back(p);
        }
        flushArc(a0);
        // a short line or two inside, following the round, and a few strokes of shade
        if (q.r > H * 0.14f && d.u() < 0.7f) {
            const float a = d.in(0.7f, 1.6f), r = q.r * d.in(0.62f, 0.78f);
            Pts p;
            for (int k = 0; k <= 9; k++) p.push_back(q.c + polar(a + 0.13f * (float)k, r + 0.02f * (float)k * q.r * 0.3f));
            b.pen(p, 1.2f, 1, 0.6f);
        }
        if (q.r > H * 0.16f) {
            const float a = d.in(-1.3f, -0.9f);
            const int n = d.to(4) + 5;
            for (int k = 0; k < n; k++) {
                const V2 o = q.c + polar(a + 0.13f * (float)k, q.r * d.in(0.72f, 0.9f));
                b.pen({o, o + V2{-0.5f, -0.28f} * (q.r * 0.3f), o + V2{-1.1f, -0.48f} * (q.r * 0.3f)}, 1.0f, 2, 0.30f);
            }
        }
    }
    b.sink(0.f, H * 0.30f);
}

// A long bar of mist, as on a painted scroll: bare paper, one thin line on its back.
void wisp(Brush& b, float W, float H) {
    Dice& d = b.dice;
    Pts top, bot;
    const int n = 40;
    for (int i = 0; i <= n; i++) {
        const float u = (float)i / n * 2.f - 1.f, e = std::pow(std::max(0.f, 1.f - std::pow(std::fabs(u), 6.f)), 0.5f);
        const float x = u * W * 0.5f;
        top.push_back({x, H * 0.5f + e * H * (0.20f + 0.14f * wave(d.s + 1, x * 0.35f))});
        bot.push_back({x, H * 0.5f - e * H * (0.20f + 0.10f * wave(d.s + 2, x * 0.3f))});
    }
    b.strip(top, bot, BARE, BARE);
    Pts l(top.begin() + 2, top.begin() + n / 2 + d.to(8)), m(bot.begin() + n / 2, bot.end() - 2);
    b.pen(l, 1.3f, 1, 0.55f);
    b.pen(m, 1.1f, 1, 0.4f);
}

void birds(Brush& b) {
    Dice& d = b.dice;
    for (int i = 0; i < 5; i++) {
        const V2 c{-1.5f + 0.75f * (float)i + d.pm(0.2f), 0.9f + 0.28f * (float)i * (i & 1 ? 1.f : 0.5f) + d.pm(0.15f)};
        const float s = d.in(0.20f, 0.28f), t = d.pm(0.25f);
        b.pen(curve({c + V2{-s, s * (0.30f + t)}, c + V2{-s * 0.45f, s * 0.42f}, c, c + V2{s * 0.45f, s * 0.48f}, c + V2{s * 1.05f, s * (0.22f - t)}}, 4), 1.5f, 1, 0.9f);
    }
}

// ---------------------------------------------------------------- far away

// The great mountain: two long concave slopes, snow running down its gullies, the right flank in the shade.
void fuji(Brush& b, float W, float H) {
    Dice& d = b.dice;
    const uint64_t s = d.s;
    const float flat = 0.035f, lean = d.in(0.90f, 1.10f);
    auto half = [&](float y, float side) { // the half width at a height
        const float t = clampf(1.f - y / H, 0.f, 1.f);
        return W * 0.5f * (flat + (1.f - flat) * (0.40f * t + 0.60f * t * t * t) ) * (side > 0 ? lean : 2.f - lean);
    };
    auto P = [&](float u, float t) { // a gully (-1..1) at a depth under the summit (0..1)
        const float y = H * (1.f - t) + 0.10f * wave(s + 3, u * 9.f) * (1.f - t) * (t < 0.06f ? 1.f : 0.f);
        return V2{u * half(H * (1.f - t), u) + 0.10f * t * wave(s + 7, t * 7.f + u * 31.f), y - 0.05f * (1.f - std::fabs(u)) * (t < 0.02f ? 1.f : 0.f)};
    };
    const int C = 90, R = 26;
    for (int i = 0; i < R; i++) {
        Pts a, c;
        const float t0 = (float)i / R, t1 = (float)(i + 1) / R;
        for (int j = 0; j <= C; j++) { const float u = (float)j / C * 2.f - 1.f; a.push_back(P(u, t0)); c.push_back(P(u, t1)); }
        auto k = [&](float t) { return Pig{0.10f * t, 0.05f, 0.62f - 0.18f * t, 0, 0, 1}; };
        b.strip(a, c, k(t0), k(t1));
    }
    b.mode(Brush::ATOP);
    // the right flank, and slivers of shade along the gullies
    for (int pass = 0; pass < 2; pass++) {
        Pts a, c;
        for (int i = 0; i <= 24; i++) { const float t = (float)i / 24.f; a.push_back(P(0.16f - 0.10f * t + 0.05f * wave(s + 11 + pass, t * 9.f) + 0.22f * (float)pass, t)); c.push_back(P(1.f, t)); }
        b.strip(a, c, glaze(0.f, 0.03f, 0.13f), glaze(0.f, 0.03f, 0.13f));
    }
    b.mode(Brush::OVER);
    // the snow: bare paper, its edge in long teeth
    auto snow = [&](float u) {
        float t = 0.27f + 0.05f * wave(s + 21, u * 3.f);
        const float f = u * 11.f + 0.7f * wave(s + 22, u * 5.f), g = u * 27.f + 2.f;
        t += 0.17f * std::pow(1.f - std::fabs(2.f * (f - std::floor(f)) - 1.f), 1.6f) * (0.6f + 0.4f * wave(s + 23, std::floor(f)));
        t += 0.06f * std::pow(1.f - std::fabs(2.f * (g - std::floor(g)) - 1.f), 1.4f);
        return t;
    };
    const int S = 260;
    for (int i = 0; i < 12; i++) {
        Pts a, c;
        for (int j = 0; j <= S; j++) {
            const float u = (float)j / S * 2.f - 1.f, t = snow(u);
            a.push_back(P(u, t * (float)i / 12.f));
            c.push_back(P(u, t * (float)(i + 1) / 12.f));
        }
        b.strip(a, c, BARE, BARE);
    }
    b.mode(Brush::ATOP);
    { // the snow's own shade, a pale blue
        for (int i = 0; i < 24; i++) { // (thinning out downward)
            Pts a, c;
            const float t0 = 0.55f * (float)i / 24.f, t1 = 0.55f * (float)(i + 1) / 24.f;
            for (int j = 0; j <= 12; j++) { const float u = (float)j / 12.f; a.push_back(P(lerpf(0.16f + 0.05f * wave(s + 31, t0 * 16.f), 1.f, u), t0)); c.push_back(P(lerpf(0.16f + 0.05f * wave(s + 31, t1 * 16.f), 1.f, u), t1)); }
            auto k = [](float t) { const float q = saturate((0.55f - t) / 0.3f); return glaze(0, 0.03f * q, 0.20f * q); };
            b.strip(a, c, k(t0), k(t1));
        }
    }
    for (int i = 0; i < 30; i++) {
        const float u = d.in(-0.85f, 0.95f), t0 = d.in(0.05f, 0.5f), t1 = t0 + d.in(0.12f, 0.35f), w = d.in(0.02f, 0.05f);
        Pts a, c;
        for (int j = 0; j <= 12; j++) { const float q = (float)j / 12.f, t = lerpf(t0, t1, q), k = std::sin(PI * q); a.push_back(P(u, t)); c.push_back(P(u + w * k, t)); }
        const float k = u > 0.f ? 0.34f : 0.18f;
        b.strip(a, c, glaze(0, 0.04f, k), glaze(0, 0.03f, k * 0.6f));
    }
    // the gullies by pen, broken, and the hatching of the shaded side
    for (int i = 0; i < 44; i++) {
        const float u = -0.94f + 1.9f * ((float)i + d.u()) / 44.f;
        float t = d.in(0.02f, 0.30f);
        for (int k = 0; k < 2; k++) {
            const float t1 = std::min(0.86f, t + d.in(0.10f, 0.30f));
            Pts p;
            for (int j = 0; j <= 10; j++) p.push_back(P(u + 0.008f * wave(s + 41 + i, (float)j * 0.7f), lerpf(t, t1, (float)j / 10.f)));
            b.pen(p, u > 0.1f ? 1.5f : 1.1f, 1, (u > 0.1f ? 0.75f : 0.5f) * (1.f - 0.5f * t));
            t = t1 + d.in(0.04f, 0.16f);
            if (t > 0.75f) break;
        }
    }
    for (int i = 0; i < 46; i++) {
        const float u = d.in(0.16f, 0.96f), t = d.in(0.08f, 0.62f);
        const V2 a = P(u, t), e = P(u + 0.004f, t + 0.07f);
        const V2 dir = (e - a) * d.in(0.7f, 1.3f);
        b.hatch(a, a + V2{0.5f, -0.10f}, dir, 5, 1.0f, 0.42f);
    }
    // the forests of its foot
    for (int i = 0; i < 26; i++) {
        const float t = d.in(0.66f, 0.90f), u = d.pm(0.95f);
        b.blob(P(u, t), d.in(0.8f, 2.2f), d.in(0.10f, 0.26f), glaze(0.28f, 0.02f, 0.20f), 0.5f, 0.7f, u > 0 ? -0.16f : 0.16f);
    }
    b.mode(Brush::OVER);
    // its line: thin in the light, firm in the shade
    for (int side = -1; side <= 1; side += 2) {
        float t = 0.f;
        while (t < 0.9f) {
            const float t1 = std::min(0.95f, t + d.in(0.2f, 0.5f));
            Pts p;
            for (int j = 0; j <= 26; j++) p.push_back(P((float)side, lerpf(t, t1, (float)j / 26.f)));
            b.pen(p, side > 0 ? 2.3f : 1.7f, 1, 0.95f - 0.35f * t);
            t = t1 - 0.01f;
        }
    }
    Pts top;
    for (int j = 0; j <= 16; j++) top.push_back(P((float)j / 8.f - 1.f, 0.f));
    b.pen(top, 2.f, 1);
    b.sink(H * 0.02f, H * 0.26f);
}

// A ridge line: peaks and saddles, 0..1.
float crest(uint64_t s, float x, float rough) {
    return clampf(0.55f + 0.42f * wave(s, x * 0.16f) + 0.16f * rough * wave(s + 1, x * 0.47f) + 0.07f * rough * wave(s + 2, x * 1.3f) + 0.03f * rough * wave(s + 3, x * 3.7f), 0.02f, 1.2f);
}

// Mountains one behind the other, nearly all in wash.
void range(Brush& b, float W, float H) {
    Dice& d = b.dice;
    for (int l = 0; l < 3; l++) {
        const uint64_t s = d.s + 100 * l;
        const float h = H * (1.f - 0.27f * (float)l), k = 0.20f + 0.16f * (float)l;
        Pts a, m, c;
        for (float x = -W * 0.5f; x <= W * 0.5f + 0.01f; x += 0.12f) {
            const float u = 2.f * x / W, e = std::pow(std::max(0.f, 1.f - u * u), 0.7f);
            const float y = h * crest(s, x, 1.f) * e;
            a.push_back({x, y}); m.push_back({x, y * 0.45f}); c.push_back({x, 0.f});
        }
        b.strip(a, m, {0.05f, 0.02f, k * 1.25f, 0, 0, 1}, {0.05f, 0.02f, k * 0.55f, 0, 0, 1});
        b.strip(m, c, {0.05f, 0.02f, k * 0.55f, 0, 0, 1}, {0.02f, 0.f, 0.03f, 0, 0, 1});
        b.pen(a, 1.1f + 0.35f * (float)l, 1, 0.35f + 0.2f * (float)l);
        b.mode(Brush::ATOP);
        for (size_t i = 8; i + 8 < a.size(); i++) { // (from each summit a spur comes down, hatched on its right)
            if (!(a[i].y >= a[i - 7].y && a[i].y >= a[i + 7].y && a[i].y >= a[i - 1].y && a[i].y > a[i + 1].y)) continue;
            V2 q = a[i];
            Pts p{q};
            for (int j = 0; j < 7; j++) { q = q + V2{d.in(-0.10f, 0.32f), -d.in(0.16f, 0.34f)} * (0.5f + 0.16f * h); p.push_back(q); }
            b.pen(curve(p, 4), 1.2f, 2, 0.35f + 0.15f * (float)l);
            for (size_t j = 0; j + 1 < p.size(); j++) b.hatch(p[j], p[j + 1], V2{0.34f, -0.50f} * (0.5f + 0.1f * h), 5, 1.0f, 0.22f + 0.08f * (float)l);
        }
        b.mode(Brush::OVER);
    }
    b.sink(0.f, H * 0.34f);
}

// ---------------------------------------------------------------- trees

// A cedar: boughs hanging from a straight trunk, ragged, dark on the right.
void cedar(Brush& b, const V2& f, float h, float k = 1.f) {
    Dice& d = b.dice;
    const float w = h * d.in(0.17f, 0.23f);
    Pts l, r;
    const int n = 9;
    for (int i = 0; i <= n; i++) {
        const float t = (float)i / n, e = w * std::pow(t, 0.85f) * (0.86f + 0.2f * (i & 1)) + 0.01f;
        l.push_back(f + V2{-e + d.pm(0.04f) * h * 0.2f, h * (1.f - t * 0.92f)});
        r.push_back(f + V2{e + d.pm(0.04f) * h * 0.2f, h * (1.f - t * 0.92f) - 0.02f * h});
    }
    b.strip(l, r, leaf(0.50f * k, 0.5f), leaf(0.78f * k, 0.6f));
    const int m = std::clamp((int)(h * 11.f), 9, 40);
    for (int i = 0; i < m; i++) {
        const float t = ((float)i + d.u()) / (float)m, e = w * std::pow(t, 0.85f) * d.in(0.75f, 1.2f), y = h * (1.f - t * 0.92f);
        for (int s = -1; s <= 1; s += 2) {
            const V2 a = f + V2{(float)s * e * d.in(0.0f, 0.35f), y + 0.05f * h}, c = f + V2{(float)s * e, y - 0.06f * h * d.in(0.6f, 1.4f)};
            b.pen({a, mix(a, c, 0.5f) + V2{0, 0.012f * h}, c}, s > 0 ? 1.5f : 1.15f, 2, (s > 0 ? 0.85f : 0.6f) * k);
        }
    }
    b.pen({f + V2{0, h * 1.03f}, f + V2{0.01f * h, h * 0.9f}}, 1.3f, 0, 0.85f * k);
    b.pen({f + V2{0, 0.1f * h}, f + V2{0, -0.02f}}, 1.8f, 0, 0.8f * k);
}

// A round clump of leaves: a scalloped line, small u-shaped marks inside, its shade at the lower right.
void clump(Brush& b, const V2& c, float rx, float ry, const Pig& k, float line, float dark) {
    Dice& d = b.dice;
    const int n = std::clamp((int)((rx + ry) * 9.f), 8, 34);
    Pts p;
    for (int i = 0; i < n * 4; i++) {
        const float a = (float)i / (float)(n * 4) * TAU, u = (float)(i % 4) / 4.f, e = 1.f + 0.13f * std::sin(PI * u) + 0.08f * wave(d.s, a * 1.9f);
        p.push_back(c + V2{std::cos(a) * rx * e, std::sin(a) * ry * e});
    }
    b.fill(p, k, 0.6f);
    b.mode(Brush::ATOP);
    b.blob(c + V2{rx * 0.35f, -ry * 0.40f}, rx * 0.85f, ry * 0.65f, glaze(k.g * 0.55f, 0.03f, 0.14f + k.b * 0.4f), 0.6f, 0.9f);
    b.mode(Brush::OVER);
    for (int i = 0; i < n; i++) { // the outline, a scallop at a time, some left out in the light
        const float a = (float)i / (float)n * TAU, lit = std::cos(a - 2.2f);
        if (lit > 0.3f && d.u() < 0.35f) continue;
        Pts q(p.begin() + i * 4, p.begin() + std::min((i + 1) * 4 + 1, n * 4));
        b.pen(q, line * (1.1f - 0.4f * lit), 1, dark);
    }
    const int m = (int)((float)n * 1.1f);
    for (int i = 0; i < m; i++) {
        const float a = d.in(-2.4f, 0.9f), r = d.in(0.25f, 0.88f), s = 0.05f + 0.03f * d.u();
        const V2 q = c + V2{std::cos(a) * rx * r, std::sin(a) * ry * r};
        b.pen({q + V2{-s, s * 0.4f}, q + V2{-s * 0.3f, -s * 0.5f}, q + V2{s * 0.5f, -s * 0.4f}, q + V2{s, s * 0.5f}}, line * 0.75f, 1, dark * 0.7f);
    }
}

// One spray of pine needles.
void needles(Brush& b, const V2& c, float r, float lean, int n, float w, float dark) {
    Dice& d = b.dice;
    for (int i = 0; i < n; i++) {
        const float a = PI * 0.5f - lean + ((float)i / (float)(n - 1) - 0.5f) * 2.7f + d.pm(0.10f), l = r * d.in(0.72f, 1.12f) * (1.f - 0.22f * std::fabs((float)i / (float)(n - 1) - 0.5f));
        const V2 e = c + polar(a, l);
        b.pen({c + polar(a, l * 0.08f), mix(c, e, 0.55f) + V2{0.f, 0.02f * r}, e}, w, 2, dark * d.in(0.75f, 1.f));
    }
}

// A cushion of needles, flat below, domed above: sprays laid row on row, from its back to its foot.
void cushion(Brush& b, const V2& c, float w, float h, float scale) {
    Dice& d = b.dice;
    const uint64_t s = d.s;
    auto dome = [&](float u) { return h * std::pow(std::max(0.f, 1.f - u * u), 0.55f) * (0.84f + 0.24f * wave(s, u * 3.1f + 5.f)); };
    Pts top, bot;
    for (int i = 0; i <= 24; i++) {
        const float u = (float)i / 12.f - 1.f;
        top.push_back(c + V2{u * w, dome(u)});
        bot.push_back(c + V2{u * w * 0.94f, -h * 0.16f * (1.f - u * u) * (0.7f + 0.5f * wave(s + 1, u * 5.f))});
    }
    b.strip(top, bot, {0.42f, 0.03f, 0.10f, 0, 0, 1}, {0.80f, 0.06f, 0.34f, 0, 0, 1});
    const float r = 0.36f * scale, step = 0.235f * scale;
    const int rows = std::max(2, (int)std::lround(h / (0.25f * scale)));
    for (int j = 0; j < rows; j++) {
        const float v = 1.f - ((float)j + 0.35f) / (float)rows; // 1 its back .. 0 its foot
        const int n = std::max(3, (int)(2.f * w / step));
        for (int i = 0; i < n; i++) {
            const float u = (((float)i + 0.5f + d.pm(0.34f)) / (float)n * 2.f - 1.f) * 0.98f;
            const float y = dome(u) * v - h * 0.06f;
            if (dome(u) < h * 0.25f && j > 1) continue;
            const V2 q = c + V2{u * w, y + d.pm(0.04f) * scale};
            const float t = 0.34f + 0.42f * (1.f - v) + 0.14f * u;
            b.blob(q + V2{0.f, 0.08f * scale}, r * 0.86f, r * 0.60f, {t, 0.04f, 0.10f + 0.26f * (1.f - v), 0, 0, 1}, 0.35f, 0.92f);
            needles(b, q, r, u * 0.55f, 9, 1.35f, 0.72f + 0.25f * (1.f - v));
        }
    }
    // its foot in the shade
    b.mode(Brush::ATOP);
    b.blob(c + V2{0.12f * w, 0.02f * h}, w * 0.95f, h * 0.30f, glaze(0.20f, 0.05f, 0.30f), 0.7f, 0.8f);
    b.mode(Brush::OVER);
    for (int i = 0; i < (int)(w * 9.f / scale); i++) {
        const float u = d.pm(0.9f);
        const V2 q = c + V2{u * w, -h * 0.08f * (1.f - u * u)};
        b.pen({q + V2{-0.03f, 0.10f}, q, q + V2{0.02f + 0.06f * u, -0.10f * scale}}, 1.1f, 2, 0.8f);
    }
}

// Wood: limbs gathered, then laid twice, a dark one and the wood over it a little toward the light, so that one line goes
// round them all, heavier in the shade.
struct Limb { Pts axis; float w0, w1; bool bark; };
void wood(Brush& b, const std::vector<Limb>& ls, const Pig& k, float line) {
    Dice& d = b.dice;
    struct Side { Pts l, r; };
    auto sides = [&](const Limb& m, float more, const V2& o, uint64_t s) {
        Side q;
        const int n = (int)m.axis.size();
        for (int i = 0; i < n; i++) {
            const V2 t = m.axis[std::min(n - 1, i + 1)] - m.axis[std::max(0, i - 1)];
            const float e = std::max(1e-4f, len(t)), u = (float)i / (float)(n - 1), w = lerpf(m.w0, m.w1, std::pow(u, 0.75f)) * (1.f + 0.15f * wave(s, u * 7.f)) + more;
            const V2 nn{-t.y / e * w, t.x / e * w};
            q.l.push_back(m.axis[i] + nn + o);
            q.r.push_back(m.axis[i] - nn + o);
        }
        return q;
    };
    const float px = line / 45.f;
    const uint64_t s0 = d.s;
    for (size_t i = 0; i < ls.size(); i++) {
        const Side q = sides(ls[i], px * 0.62f, {px * 0.16f, -px * 0.16f}, s0 + i);
        b.ink(q.l, q.r);
        b.pen(q.l, 1.0f, 0, 0.9f); // (its edges smooth)
        b.pen(q.r, 1.0f, 0, 0.9f);
    }
    for (size_t i = 0; i < ls.size(); i++) {
        const Limb& m = ls[i];
        const Side q = sides(m, -px * 0.30f, {-px * 0.16f, px * 0.16f}, s0 + i);
        Pig dk = k * 1.45f;
        dk.b += 0.16f;
        // (darker on whichever side is turned from the light)
        const V2 t = m.axis.back() - m.axis.front();
        const bool right = -t.x + t.y > 0.f || t.y > std::fabs(t.x);
        b.strip(q.l, q.r, right ? k : dk, right ? dk : k);
        if (!m.bark) continue;
        for (size_t j = 1; j + 1 < q.l.size(); j++) {
            const V2 a = right ? q.l[j] : q.r[j], c = right ? q.r[j] : q.l[j], g = m.axis[j + 1] - m.axis[j];
            for (int n = 0; n < 4; n++) {
                const float u = d.in(0.12f, 0.95f);
                const V2 o = mix(a, c, u);
                b.pen({o, o + (c - a) * 0.10f + g * 0.35f, o + (c - a) * 0.03f + g * d.in(0.6f, 1.2f)}, 1.15f, 1, 0.35f + 0.5f * u);
            }
        }
    }
}

// The pine: a trunk that has known the wind, its boughs held level, a cushion of needles on each.
void pine(Brush& b, float H, float lean, float scale) {
    Dice& d = b.dice;
    const float sw = d.in(0.060f, 0.095f) * H, ph = d.in(0.f, TAU), turns = d.in(5.2f, 6.8f);
    Pts ax;
    for (int i = 0; i <= 8; i++) {
        const float t = (float)i / 8.f;
        ax.push_back({lean * H * t * (0.5f + 0.5f * t) + sw * (std::sin(ph + t * turns) - std::sin(ph)) * (0.35f + 0.8f * t), H * 0.90f * std::pow(t, 0.94f)});
    }
    const Pts trunk = curve(ax, 5);
    auto on = [&](float t) { const float f = t * (float)(trunk.size() - 1); const int i = std::min((int)trunk.size() - 2, (int)f); return mix(trunk[i], trunk[i + 1], f - (float)i); };
    struct Pad { V2 c; float w, h; };
    std::vector<Pad> pads;
    std::vector<Limb> ls;
    const int L = 6 + d.to(2);
    int side = d.u() < 0.5f ? 1 : -1;
    for (int i = 0; i < L; i++, side = -side) {
        const float t = 0.30f + 0.58f * (float)i / (float)(L - 1) + d.pm(0.025f), reach = H * (0.09f + 0.23f * (1.f - t)) * d.in(0.80f, 1.25f);
        const V2 a = on(t), e = a + V2{(float)side * reach, H * d.in(0.01f, 0.06f)}, m = mix(a, e, 0.40f) + V2{0.f, H * d.in(0.012f, 0.04f)}, n = mix(a, e, 0.72f) + V2{0.f, -H * 0.014f};
        ls.push_back({curve({a, m, n, e}, 5), 0.022f * H * (1.2f - t * 0.7f), 0.006f * H, false});
        const float w = H * (0.100f + 0.115f * (1.f - t)) * d.in(0.9f, 1.15f);
        pads.push_back({e + V2{(float)side * w * 0.08f, 0.f}, w, w * d.in(0.42f, 0.54f)});
        if (d.u() < 0.85f) pads.push_back({m + V2{(float)side * w * 0.14f, H * 0.036f}, w * 0.72f, w * 0.36f}); // a smaller one nearer the trunk
        if (i < 3 && d.u() < 0.75f) { // and a twig going down
            const V2 q = e + V2{(float)side * w * d.in(0.55f, 0.85f), -H * d.in(0.045f, 0.075f)};
            ls.push_back({curve({n, mix(n, q, 0.6f) + V2{0, 0.01f * H}, q}, 4), 0.008f * H, 0.004f * H, false});
            pads.push_back({q, w * 0.66f, w * 0.32f});
        }
    }
    Limb tr{trunk, 0.046f * H, 0.010f * H, true};
    ls.push_back(tr);
    for (int s = -1; s <= 1; s += 2) // its roots
        ls.push_back({curve({{0.012f * H * (float)s, 0.06f * H}, {0.045f * H * (float)s, 0.018f * H}, {0.095f * H * (float)s, -0.016f * H}}, 4), 0.020f * H, 0.005f * H, false});
    std::swap(ls[ls.size() - 3], ls.back());
    wood(b, ls, {0.02f, 0.44f, 0.16f, 0, 0, 1}, 1.9f);
    pads.push_back({on(1.f) + V2{0.f, -0.01f * H}, H * 0.115f, H * 0.070f});
    std::sort(pads.begin(), pads.end(), [](const Pad& p, const Pad& q) { return p.c.y > q.c.y; });
    for (const Pad& p : pads) cushion(b, p.c, p.w, p.h, scale);
}

// The cherry tree: bare boughs; and, drawn the same way a second time, its blossom.
struct Twig { V2 at; float when; };
void bough(Brush& b, const V2& p, float a, float l, float w, int depth, std::vector<Twig>& tips, std::vector<Limb>& ls, std::vector<Limb>& fine) {
    Dice& d = b.dice;
    Pts ax{p};
    V2 q = p;
    // (it reaches out, then lifts or hangs a little)
    const float out = std::cos(a) > 0 ? 1.f : -1.f, bend = depth == 0 ? d.pm(0.25f) : d.in(-0.38f, 0.22f) * out * (depth > 2 ? 1.2f : 0.8f);
    for (int i = 0; i < 5; i++) { a += bend * 0.22f + d.pm(0.07f); q = q + polar(a, l * 0.2f); ax.push_back(q); }
    const Pts c = curve(ax, 4);
    (w > 0.05f ? ls : fine).push_back({c, w, w * (depth == 0 ? 0.80f : 0.58f), depth < 2});
    if (depth >= 2) for (int i = 2; i <= 5; i += depth > 3 ? 1 : 2) tips.push_back({ax[i], 0.10f + 0.12f * (float)depth + 0.2f * d.u()});
    if (depth >= 5) return;
    const int kids = depth == 0 ? 3 + d.to(2) : 2 + (d.u() < 0.30f ? 1 : 0);
    for (int i = 0; i < kids; i++) {
        const float u = (float)i / (float)(kids - 1) * 2.f - 1.f, open = depth == 0 ? 1.02f : 0.44f;
        float na = depth == 0 ? PI * 0.5f - u * open + d.pm(0.10f) : a + u * open + d.pm(0.16f);
        if (std::sin(na) < -0.15f) na += (std::cos(na) > 0 ? 0.45f : -0.45f); // (not down to the grass)
        bough(b, ax[depth == 0 ? 5 : i == 1 ? 5 : 3], na, l * (depth == 0 ? 1.18f : d.in(0.64f, 0.84f)), w * (depth == 0 ? 0.56f : 0.58f), depth + 1, tips, ls, fine);
    }
}
std::vector<Twig> cherryWood(Brush& b, const V2& foot, float H, float lean) {
    std::vector<Twig> tips;
    std::vector<Limb> ls, fine;
    bough(b, foot + V2{0.f, -0.10f}, PI * 0.5f - lean, H * 0.25f, H * 0.046f, 0, tips, ls, fine);
    for (const Limb& l : fine) b.pen(l.axis, std::max(1.05f, l.w0 * 66.f), 2, 0.68f);
    for (int s = -1; s <= 1; s += 2) ls.push_back({curve({foot + V2{0.012f * H * (float)s, 0.06f * H}, foot + V2{0.045f * H * (float)s, 0.016f * H}, foot + V2{0.10f * H * (float)s, -0.02f * H}}, 4), 0.022f * H, 0.005f * H, false});
    std::reverse(ls.begin(), ls.end()); // (the trunk over its boughs)
    wood(b, ls, {0.f, 0.44f, 0.30f, 0, 0, 1}, std::min(1.9f, 0.9f + 0.12f * H));
    for (const Twig& t : tips) if (b.dice.u() < 0.35f) b.pen({t.at, t.at + V2{b.dice.pm(0.05f), 0.06f}}, 2.2f, 1, 0.7f); // buds
    return tips;
}
// A cloud of blossom: petals dabbed from its heart out, paler to the light, a scallop of line here and there.
void blossom(Brush& b, const V2& c, float r, float when) {
    Dice& d = b.dice;
    const int n = (int)(16.f + 40.f * r);
    b.thr = clampf(when, 0.02f, 0.8f);
    for (int i = 0; i < 5; i++) b.blob(c + polar(d.in(0.f, TAU), r * 0.3f), r * 0.72f, r * 0.58f, {0, 0, 0, 0.50f, 0, 1}, 0.25f, 0.96f);
    for (int i = 0; i < n; i++) {
        const float q = std::sqrt(d.u()), a = d.in(0.f, TAU);
        const V2 o{std::cos(a) * q * r, std::sin(a) * q * r * 0.82f};
        const float lit = clampf(0.5f + 0.5f * (o.y - o.x * 0.5f) / r, 0.f, 1.f);
        b.thr = clampf(when + 0.14f * q, 0.02f, 0.88f);
        b.blob(c + o, r * d.in(0.16f, 0.28f), r * d.in(0.13f, 0.22f), {0, 0, 0, clampf(0.92f - 0.80f * lit + d.pm(0.16f), 0.06f, 1.f), 0, 1}, 0.2f, 0.95f, a);
    }
    const int m = (int)(7.f + 12.f * r);
    for (int i = 0; i < m; i++) {
        const float a = d.in(-2.6f, 1.4f), q = d.in(0.55f, 1.04f), s = d.in(0.05f, 0.085f);
        const V2 o = c + V2{std::cos(a) * q * r, std::sin(a) * q * r * 0.82f};
        Pts p;
        for (int k = 0; k <= 6; k++) p.push_back(o + polar(a - 1.5f + 3.0f * (float)k / 6.f, s));
        b.pen(p, 1.0f, 1, 0.42f);
    }
}
void cherryBloom(Brush& b, const std::vector<Twig>& tips, float H) {
    Dice& d = b.dice;
    for (const Twig& t : tips) blossom(b, t.at + V2{d.pm(0.03f) * H, d.pm(0.025f) * H}, H * d.in(0.042f, 0.072f), t.when);
}

// ---------------------------------------------------------------- the hills

struct Ridge { uint64_t s; float W, H, skew; };
float ridgeY(const Ridge& r, float x) {
    const float u = clampf(2.f * x / r.W + r.skew * (1.f - 4.f * x * x / (r.W * r.W)), -1.f, 1.f);
    return r.H * std::pow(0.5f + 0.5f * std::cos(PI * u), 0.72f) * (0.92f + 0.13f * wave(r.s, x * 0.42f)) + 0.05f * wave(r.s + 1, x * 2.1f);
}

// A wooded hill. Its back is trees, its flank washes and a few groves.
void hill(Brush& b, const Ridge& r, bool spring) {
    Dice& d = b.dice;
    const float W = r.W;
    auto groves = [&](bool pink) { // (the same places in both drawings)
        Dice g(r.s + 77);
        const int n = (int)(W * 0.8f);
        for (int i = 0; i < n; i++) {
            const float x = g.pm(0.42f) * W, t = g.in(0.30f, 0.92f), s = g.in(0.5f, 1.f), when = g.in(0.05f, 0.5f);
            const bool cherry = g.u() < 0.52f;
            const V2 c{x, ridgeY(r, x) * t};
            if (!pink) {
                b.mode(Brush::ATOP);
                b.blob(c, 0.9f * s, 0.24f * s, glaze(0.30f, 0.02f, 0.16f), 0.4f, 0.8f);
                b.mode(Brush::OVER);
                if (cherry) { for (int k = 0; k < 4; k++) { const V2 f = c + V2{d.pm(0.6f) * s, d.pm(0.08f)}; b.pen({f, f + V2{d.pm(0.05f), 0.20f}, f + V2{d.pm(0.12f), 0.34f * s}}, 1.1f, 2, 0.5f); } }
                else for (int k = 0; k < 5; k++) cedar(b, c + V2{((float)k - 2.f) * 0.26f * s + d.pm(0.06f), d.pm(0.05f)}, d.in(0.45f, 0.8f) * s, 0.72f);
            } else if (cherry)
                for (int k = 0; k < 4; k++) blossom(b, c + V2{((float)k - 1.5f) * 0.40f * s + d.pm(0.1f), 0.20f + d.pm(0.10f)}, d.in(0.20f, 0.36f) * s, when + 0.1f * d.u());
        }
    };
    if (spring) {
        groves(true);
        Dice g(r.s + 78);
        for (float x = -W * 0.42f; x < W * 0.42f; x += g.in(0.45f, 2.6f)) blossom(b, {x, ridgeY(r, x) + 0.02f}, g.in(0.16f, 0.36f), g.in(0.1f, 0.55f));
        return;
    }
    Pts a, m, c;
    for (float x = -W * 0.5f; x <= W * 0.5f + 0.01f; x += 0.10f) { const float y = ridgeY(r, x); a.push_back({x, y}); m.push_back({x, y * 0.5f}); c.push_back({x, 0.f}); }
    b.strip(a, m, {0.44f, 0.05f, 0.34f, 0, 0, 1}, {0.30f, 0.06f, 0.14f, 0, 0, 1});
    b.strip(m, c, {0.30f, 0.06f, 0.14f, 0, 0, 1}, {0.14f, 0.05f, 0.05f, 0, 0, 1});
    b.mode(Brush::ATOP);
    for (int i = 0; i < (int)(W * 0.9f); i++) {
        const float x = d.pm(0.46f) * W, t = d.in(0.25f, 0.95f);
        b.blob({x, ridgeY(r, x) * t}, d.in(0.6f, 1.9f), d.in(0.14f, 0.40f), glaze(0.24f, 0.03f, 0.16f), 0.45f, 0.75f, (ridgeY(r, x + 0.5f) - ridgeY(r, x - 0.5f)) * t);
    }
    for (int i = 0; i < (int)(W * 1.3f); i++) { // (hatching, down the slope)
        const float x = d.pm(0.45f) * W, t = d.in(0.3f, 0.95f), sl = ridgeY(r, x + 0.3f) - ridgeY(r, x - 0.3f);
        const V2 q{x, ridgeY(r, x) * t};
        b.hatch(q, q + V2{d.in(0.5f, 1.0f), sl * t}, V2{-0.16f, -0.26f}, 7, 1.0f, 0.34f);
    }
    b.mode(Brush::OVER);
    // the trees along its back: bumps of foliage, here and there a cedar standing out
    for (float x = -W * 0.46f; x < W * 0.46f;) {
        const float y = ridgeY(r, x), s = d.in(0.10f, 0.20f) * clampf(y * 2.f, 0.3f, 1.2f);
        if (d.u() < 0.13f) cedar(b, {x, y - 0.06f}, d.in(0.45f, 0.85f), 0.85f);
        else {
            Pts p;
            for (int k = 0; k <= 7; k++) { const float e = PI * (1.f - (float)k / 7.f); p.push_back({x + std::cos(e) * s, y - 0.03f + std::sin(e) * s * d.in(0.8f, 1.05f)}); }
            b.fill(p, {0.50f, 0.04f, 0.38f, 0, 0, 1}, 0.f);
            b.pen(p, 1.5f, 1, 0.80f);
            for (int k = 0; k < 3; k++) { const float e = d.pm(0.7f) * s; b.pen({{x + e + 0.02f, y + s * 0.3f}, {x + e - 0.02f, y - s * d.in(0.4f, 1.4f)}}, 1.0f, 2, 0.5f); }
        }
        x += s * d.in(1.2f, 1.9f);
    }
    groves(false);
    b.sink(-0.05f, r.H * 0.42f, 0.95f);
}

// Rice terraces: a hill cut in steps, each a curved dike over a sheet of water.
void terrace(Brush& b, const Ridge& r) {
    Dice& d = b.dice;
    const int n = 7;
    Pts a, c;
    for (float x = -r.W * 0.5f; x <= r.W * 0.5f; x += 0.12f) { a.push_back({x, ridgeY(r, x)}); c.push_back({x, 0.f}); }
    b.strip(a, c, {0.40f, 0.06f, 0.22f, 0, 0, 1}, {0.24f, 0.08f, 0.06f, 0, 0, 1});
    auto step = [&](int i, float x) {
        const float t = 1.f - std::pow((float)i / (float)n, 0.86f);
        return ridgeY(r, x) * t * 0.90f + 0.11f * wave(r.s + 50 + i, x * 0.55f) * (1.f - 0.3f * t);
    };
    for (int i = 0; i < n; i++) {
        Pts e, f, w;
        for (float x = -r.W * 0.47f; x <= r.W * 0.47f; x += 0.10f) {
            const float y = step(i, x), h = std::max(0.f, y - step(i + 1, x));
            e.push_back({x, y}); f.push_back({x, y - h * 0.34f}); w.push_back({x, y - h * 0.96f});
        }
        b.strip(e, f, {0.50f, 0.10f, 0.16f, 0, 0, 1}, {0.34f, 0.14f, 0.10f, 0, 0, 1}); // the grassy bank
        b.strip(f, w, {0.02f, 0.02f, 0.16f, 0, 0, 1}, {0.02f, 0.f, 0.06f, 0, 0, 1});   // its water
        b.pen(e, 1.6f, 1, 0.78f);
        b.pen(f, 1.0f, 1, 0.5f);
        for (size_t j = 2; j + 2 < e.size(); j++) { // the bank hatched; seedlings in rows
            if (d.u() < 0.55f) b.pen({e[j], mix(e[j], f[j], 0.55f) + V2{-0.03f, 0.f}, f[j] + V2{-0.05f, 0.f}}, 1.0f, 2, 0.5f);
            if (j % 3 == 0) for (int k = 1; k <= 2; k++) {
                const V2 q = mix(f[j], w[j], 0.33f * (float)k);
                if (f[j].y - w[j].y > 0.16f) b.pen({q, q + V2{0.015f, 0.07f}}, 1.0f, 2, 0.45f);
            }
        }
        for (int k = 0; k < 3; k++) { // (now and then a dike across)
            const size_t j = (size_t)d.to((int)e.size());
            b.pen({f[j], w[j] + V2{0.12f, 0.f}}, 1.2f, 0, 0.55f);
        }
    }
    for (float x = -r.W * 0.44f; x < r.W * 0.44f; x += d.in(0.25f, 1.3f)) cedar(b, {x, ridgeY(r, x) - 0.1f}, d.in(0.4f, 0.9f), 0.85f);
    b.sink(-0.05f, r.H * 0.16f, 0.95f);
}

// ---------------------------------------------------------------- the far shore

// A spit of land low on the water. Gives its back's line.
Pts spit(Brush& b, float x0, float x1, float h, uint64_t s) {
    Dice& d = b.dice;
    Pts a, c;
    for (int i = 0; i <= 60; i++) {
        const float u = (float)i / 30.f - 1.f, x = lerpf(x0, x1, (float)i / 60.f);
        const float e = std::pow(std::max(0.f, 1.f - std::pow(std::fabs(u), 2.6f)), 0.8f);
        a.push_back({x, 0.02f + h * e * (0.78f + 0.3f * wave(s, x * 0.35f))});
        c.push_back({x, -0.10f * e * (1.f + 0.6f * wave(s + 1, x * 0.9f))});
    }
    b.strip(a, c, {0.24f, 0.10f, 0.02f, 0, 0, 1}, {0.22f, 0.26f, 0.06f, 0, 0, 1});
    b.mode(Brush::ATOP);
    for (int i = 0; i < 12; i++) b.blob({d.in(x0, x1), h * d.in(0.1f, 0.8f)}, d.in(0.5f, 1.6f), d.in(0.06f, 0.16f), glaze(0.26f, 0.05f, 0.05f), 0.4f, 0.8f);
    b.mode(Brush::OVER);
    b.pen(c, 1.9f, 1, 0.85f);
    Pts t(a.begin() + 3, a.end() - 3);
    b.pen(t, 1.1f, 1, 0.55f);
    for (int i = 0; i < (int)((x1 - x0) * 5.f); i++) { // grass along its edge, and its shade on the water
        const int j = 2 + d.to(56);
        const V2 q = d.u() < 0.5f ? a[j] : mix(a[j], c[j], d.u());
        b.pen({q, q + V2{d.pm(0.04f), 0.07f}, q + V2{d.pm(0.12f), 0.13f * d.in(0.7f, 1.4f)}}, 1.1f, 2, 0.6f);
        if (i % 3 == 0) { const V2 w = c[j] + V2{0.f, -d.in(0.05f, 0.22f)}; const float l = d.in(0.2f, 0.7f); b.pen({w + V2{-l, 0.f}, w + V2{0.f, 0.012f}, w + V2{l, 0.f}}, 1.1f, 1, 0.5f); }
    }
    return a;
}
float backY(const Pts& a, float x) {
    for (size_t i = 0; i + 1 < a.size(); i++) if (x <= a[i + 1].x) return lerpf(a[i].y, a[i + 1].y, saturate((x - a[i].x) / std::max(1e-4f, a[i + 1].x - a[i].x)));
    return 0.f;
}

// A house: a wide thatched or tiled roof, low walls, a dark opening.
void house(Brush& b, const V2& f, float w, bool thatch) {
    Dice& d = b.dice;
    const float h = w * 0.26f, rh = w * (thatch ? 0.46f : 0.30f), e = w * 0.13f;
    b.fill({f + V2{-w * 0.5f, h * 1.1f}, f + V2{w * 0.5f, h * 1.1f}, f + V2{w * 0.5f, 0.f}, f + V2{-w * 0.5f, 0.f}}, {0, 0.08f, 0.02f, 0, 0, 1});
    b.fill({f + V2{-w * 0.06f, h * 0.9f}, f + V2{w * 0.20f, h * 0.9f}, f + V2{w * 0.20f, 0.f}, f + V2{-w * 0.06f, 0.f}}, {0, 0.42f, 0.34f, 0, 0, 1});
    for (float x : {-0.5f, -0.28f, -0.06f, 0.20f, 0.5f}) b.pen({f + V2{x * w, h * 1.1f}, f + V2{x * w, 0.f}}, 1.3f, 0, 0.85f);
    b.pen({f + V2{-w * 0.5f, h * 0.45f}, f + V2{-w * 0.06f, h * 0.45f}}, 1.0f, 0, 0.6f);
    b.pen({f + V2{-w * 0.56f, 0.f}, f + V2{0, -0.01f}, f + V2{w * 0.56f, 0.f}}, 1.6f, 1, 0.9f);
    // (its eaves curve up)
    const V2 L = f + V2{-w * 0.5f - e, h * 0.92f}, R = f + V2{w * 0.5f + e, h * 0.92f}, A = f + V2{-w * 0.30f, h + rh}, B = f + V2{w * 0.30f, h + rh};
    Pts eave = line2(L, R, 0.05f * w, 10), left = line2(A, L, 0.05f * w, 6), right = line2(B, R, 0.05f * w, 6);
    Pts p{A, B};
    p.insert(p.end(), right.begin() + 1, right.end());
    p.insert(p.end(), eave.rbegin() + 1, eave.rend() - 1);
    p.insert(p.end(), left.rbegin(), left.rend() - 1);
    const Pig roof = thatch ? Pig{0.04f, 0.50f, 0.10f, 0, 0, 1} : Pig{0.02f, 0.10f, 0.58f, 0, 0, 1};
    b.fill(p, roof);
    b.mode(Brush::ATOP);
    b.blob(mix(B, R, 0.5f), w * 0.34f, rh * 0.8f, glaze(0, 0.16f, 0.26f), 0.7f, 0.8f);
    const int n = thatch ? 20 : 15;
    for (int i = 0; i < n; i++) {
        const float u = ((float)i + 0.5f) / (float)n;
        const V2 q0 = mix(A, B, u), q1 = mix(L, R, u);
        if (thatch) { const float t0 = d.in(0.f, 0.5f), t1 = t0 + d.in(0.25f, 0.5f); b.pen({mix(q0, q1, t0), mix(q0, q1, std::min(1.f, t1))}, 1.1f, 2, 0.55f); }
        else b.pen({q0, mix(q0, q1, 0.5f) + V2{0, -0.015f * w}, q1}, 1.1f, 0, 0.55f);
    }
    b.mode(Brush::OVER);
    b.pen(eave, 2.2f, 1, 1.f);
    b.pen(left, 1.4f, 1, 0.9f);
    b.pen(right, 1.9f, 1, 0.95f);
    b.pen({A + V2{-0.06f * w, 0.01f * w}, mix(A, B, 0.5f), B + V2{0.06f * w, 0.01f * w}}, 2.6f, 1, 1.f);
}

// The gate standing in the water.
void gate(Brush& b, const V2& f, float H) {
    Dice& d = b.dice;
    const float w = H * 0.60f, r = H * 0.040f;
    const Pig red{0, 0.05f, 0.f, 0, 0.92f, 1};
    for (int s = -1; s <= 1; s += 2) { // (the small posts behind, then the great ones, leaning in)
        const float x = (float)s * w * 0.5f;
        b.fill({f + V2{x - r * 0.5f + (float)s * 0.13f * H, 0.34f * H}, f + V2{x + r * 0.5f + (float)s * 0.13f * H, 0.34f * H}, f + V2{x + r * 0.6f + (float)s * 0.14f * H, 0.f}, f + V2{x - r * 0.6f + (float)s * 0.14f * H, 0.f}}, {0, 0.1f, 0.14f, 0, 0.7f, 1});
        b.pen({f + V2{x + r * 0.55f + (float)s * 0.13f * H, 0.34f * H}, f + V2{x + r * 0.6f + (float)s * 0.14f * H, 0.f}}, 1.4f, 0, 0.9f);
        b.pen({f + V2{x, 0.27f * H}, f + V2{x + (float)s * 0.14f * H, 0.27f * H}}, 2.2f, 0, 0.9f);
        const V2 t = f + V2{x * 0.93f, 0.86f * H}, g = f + V2{x * 1.04f, 0.f};
        b.fill({t + V2{-r, 0.f}, t + V2{r, 0.f}, g + V2{r * 1.15f, 0.f}, g + V2{-r * 1.15f, 0.f}}, red);
        b.mode(Brush::ATOP);
        b.strip({t + V2{r * 0.1f, 0.f}, g + V2{r * 0.1f, 0.f}}, {t + V2{r, 0.f}, g + V2{r * 1.15f, 0.f}}, glaze(0, 0.1f, 0.3f), glaze(0, 0.1f, 0.3f));
        b.mode(Brush::OVER);
        b.pen({t + V2{-r, 0.f}, mix(t, g, 0.5f) + V2{-r * 1.08f, 0.f}, g + V2{-r * 1.15f, 0.f}}, 1.3f, 0, 0.9f);
        b.pen({t + V2{r, 0.f}, mix(t, g, 0.5f) + V2{r * 1.08f, 0.f}, g + V2{r * 1.15f, 0.f}}, 2.0f, 0, 1.f);
        b.hatch(t + V2{r * 0.2f, -0.06f * H}, g + V2{r * 0.25f, 0.08f * H}, V2{r * 0.8f, -0.02f * H}, 16, 1.0f, 0.5f);
        b.fill({g + V2{-r * 1.3f, 0.07f * H}, g + V2{r * 1.3f, 0.07f * H}, g + V2{r * 1.4f, 0.f}, g + V2{-r * 1.4f, 0.f}}, {0, 0.3f, 0.6f, 0, 0, 1});
    }
    auto beam = [&](float y, float half, float th, float up, const Pig& k, float line) {
        Pts a, c;
        for (int i = 0; i <= 20; i++) { const float u = (float)i / 10.f - 1.f; a.push_back(f + V2{u * half * 1.02f, y + th + up * std::pow(std::fabs(u), 2.4f)}); c.push_back(f + V2{u * half * 0.97f, y + up * std::pow(std::fabs(u), 2.4f)}); }
        b.strip(a, c, k, k * 1.15f);
        b.pen(a, line, 0, 1.f);
        b.pen(c, line * 1.25f, 0, 1.f);
        b.pen({a.front(), c.front()}, line, 0);
        b.pen({a.back(), c.back()}, line, 0);
    };
    beam(0.70f * H, w * 0.66f, 0.055f * H, 0.f, red, 1.4f);
    b.fill({f + V2{-0.03f * H, 0.86f * H}, f + V2{0.03f * H, 0.86f * H}, f + V2{0.03f * H, 0.755f * H}, f + V2{-0.03f * H, 0.755f * H}}, {0, 0.2f, 0.5f, 0, 0, 1});
    beam(0.855f * H, w * 0.80f, 0.055f * H, 0.045f * H, red, 1.5f);
    beam(0.912f * H, w * 0.86f, 0.045f * H, 0.055f * H, {0, 0.34f, 0.72f, 0, 0, 1}, 1.7f);
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 4; i++) { const V2 q = f + V2{(float)s * w * 0.53f, -0.05f - 0.07f * (float)i}; const float l = d.in(0.2f, 0.5f); b.pen({q + V2{-l, 0}, q + V2{0, 0.01f}, q + V2{l, 0}}, 1.2f, 1, 0.55f); }
}

// A round wooden bridge from one bank to the other.
void bridge(Brush& b, float x0, float x1, float h) {
    auto Y = [&](float u) { return 0.16f + h * std::pow(std::max(0.f, std::sin(PI * u)), 0.9f); };
    const int n = 36;
    Pts deck, under, rail, rail2;
    for (int i = 0; i <= n; i++) {
        const float u = (float)i / n, x = lerpf(x0, x1, u);
        deck.push_back({x, Y(u)}); under.push_back({x, Y(u) - 0.15f}); rail.push_back({x, Y(u) + 0.44f}); rail2.push_back({x, Y(u) + 0.25f});
    }
    for (int i : {8, 14, 22, 28}) { // its piles
        const V2 a = under[i];
        b.fill({a + V2{-0.05f, 0}, a + V2{0.05f, 0}, {a.x + 0.06f, -0.05f}, {a.x - 0.06f, -0.05f}}, {0, 0.5f, 0.3f, 0, 0, 1});
        b.pen({a + V2{0.05f, 0}, {a.x + 0.06f, -0.05f}}, 1.5f, 0);
        b.pen({a + V2{-0.05f, 0}, {a.x - 0.06f, -0.05f}}, 1.0f, 0, 0.8f);
    }
    b.pen({under[8] + V2{0, -0.3f}, under[14] + V2{0, -0.55f}}, 1.3f, 0, 0.8f);
    b.pen({under[28] + V2{0, -0.3f}, under[22] + V2{0, -0.55f}}, 1.3f, 0, 0.8f);
    b.strip(deck, under, {0, 0.30f, 0.05f, 0, 0.25f, 1}, {0, 0.5f, 0.25f, 0, 0.25f, 1});
    b.pen(deck, 1.5f, 0);
    b.pen(under, 2.1f, 0);
    for (int i = 1; i < n; i++) b.pen({deck[i], under[i]}, 1.0f, 0, 0.45f);
    for (int i = 0; i <= n; i += 4) {
        const V2 p = deck[i];
        b.fill({p + V2{-0.04f, 0.56f}, p + V2{0.04f, 0.56f}, p + V2{0.04f, 0}, p + V2{-0.04f, 0}}, {0, 0.2f, 0.05f, 0, 0.55f, 1});
        b.pen({p + V2{0.04f, 0.56f}, p + V2{0.04f, 0}}, 1.3f, 0);
        b.pen({p + V2{-0.055f, 0.58f}, p + V2{0.055f, 0.58f}}, 2.2f, 0);
    }
    Pig red{0, 0.1f, 0, 0, 0.7f, 1};
    b.line(rail, 3.4f, red);
    b.line(rail2, 2.2f, red);
    Pts up = rail, lo = rail;
    for (V2& p : up) p.y += 0.04f;
    for (V2& p : lo) p.y -= 0.04f;
    b.pen(up, 1.1f, 0, 0.9f);
    b.pen(lo, 1.4f, 0);
    b.pen(rail2, 1.1f, 0, 0.8f);
}

// Rocks out of the water.
void rock(Brush& b, const V2& f, float w, float h) {
    Dice& d = b.dice;
    Pts p{{-w * 0.5f, 0}};
    const int n = 6;
    for (int i = 1; i < n; i++) { const float u = (float)i / n * 2.f - 1.f; p.push_back({u * w * 0.5f + d.pm(0.05f) * w, h * std::pow(1.f - u * u, 0.6f) * d.in(0.72f, 1.1f)}); }
    p.push_back({w * 0.5f, 0});
    Pts q;
    for (const V2& v : p) q.push_back(f + v);
    b.fill(q, {0.04f, 0.20f, 0.20f, 0, 0, 1});
    b.mode(Brush::ATOP);
    for (int i = 2; i < n; i++) { // each face turned from the light, then its hatching
        const V2 a = q[i], c = q[i + 1], g = f + V2{d.in(0.05f, 0.3f) * w, d.in(0.f, 0.2f) * h};
        b.strip({a, c}, {g, {c.x, f.y}}, glaze(0, 0.10f, 0.24f), glaze(0, 0.16f, 0.34f));
        b.pen({a, mix(a, g, 0.5f) + V2{d.pm(0.05f) * w, 0}, mix(a, g, 0.9f)}, 1.5f, 2, 0.85f);
        b.hatch(a, c, V2{-0.10f * w, -0.42f * h}, 8, 1.0f, 0.55f);
    }
    b.mode(Brush::OVER);
    for (int i = 0; i + 1 < (int)q.size(); i++) b.pen({q[i], mix(q[i], q[i + 1], 0.5f) + V2{d.pm(0.015f), d.pm(0.015f)} * w, q[i + 1]}, i < 3 ? 1.7f : 2.4f, 0);
    for (int i = 0; i < 5; i++) { const V2 o = f + V2{d.pm(0.5f) * w, -0.03f - 0.06f * (float)i}; const float l = d.in(0.2f, 0.5f) * w; b.pen({o + V2{-l, 0}, o + V2{0, 0.02f}, o + V2{l, 0}}, 1.2f, 1, 0.6f); }
}

// ---------------------------------------------------------------- the near bank

// A tuft of long grass, blown one way.
void tuft(Brush& b, const V2& f, float h, int n, float lean, float dark) {
    Dice& d = b.dice;
    for (int i = 0; i < n; i++) {
        const float u = d.pm(1.f), a = u * 0.42f + lean * 0.35f, l = h * d.in(0.45f, 1.1f) * (1.f - 0.35f * u * u), c = (u * 0.5f + lean) * d.in(0.3f, 1.1f);
        const V2 o = f + V2{u * 0.22f * h, d.pm(0.03f) * h};
        const Pts p = curve({o, o + V2{a * l * 0.28f, l * 0.48f}, o + V2{(a * 0.7f + c * 0.30f) * l, l * 0.84f}, o + V2{(a + c * 0.9f) * l * 0.85f, l * (1.f - 0.22f * std::fabs(c))}}, 3);
        if (i & 1) b.line(p, 1.8f, {0.62f, 0.10f, 0.12f, 0, 0, 1}, 1.f, 0.8f); // (a blade in wash, one in ink)
        else b.pen(p, 1.25f, 2, dark * d.in(0.5f, 0.95f));
    }
}

float bankY(uint64_t s, float W, float x) {
    const float u = 2.f * x / W, e = std::pow(std::max(0.f, 1.f - std::pow(std::fabs(u), 3.2f)), 0.75f);
    return -3.0f + e * (2.9f + 0.45f * wave(s, x * 0.20f) + 0.10f * wave(s + 1, x * 0.9f));
}
void bank(Brush& b, float W, uint64_t s, bool spring) {
    Dice& d = b.dice;
    if (spring) { // petals fallen in the grass
        for (int i = 0; i < (int)(W * 16.f); i++) {
            const float x = d.pm(0.47f) * W, y = bankY(s, W, x) - d.u() * d.u() * 2.2f;
            b.thr = d.in(0.35f, 0.85f);
            b.blob({x, y}, d.in(0.04f, 0.08f), d.in(0.025f, 0.045f), {0, 0, 0, d.in(0.35f, 0.9f), 0, 1}, 0.25f, 0.95f, d.pm(0.6f));
        }
        return;
    }
    Pts a, m, c;
    for (float x = -W * 0.5f; x <= W * 0.5f + 0.01f; x += 0.12f) { const float y = bankY(s, W, x); a.push_back({x, y}); m.push_back({x, std::min(y, -1.1f + 0.3f * y)}); c.push_back({x, -5.2f}); }
    b.strip(a, m, {0.16f, 0.10f, 0.f, 0, 0, 1}, {0.30f, 0.14f, 0.04f, 0, 0, 1});
    b.strip(m, c, {0.30f, 0.14f, 0.04f, 0, 0, 1}, {0.40f, 0.20f, 0.10f, 0, 0, 1});
    b.mode(Brush::ATOP);
    for (int i = 0; i < (int)(W * 2.2f); i++) {
        const float x = d.pm(0.49f) * W, y = bankY(s, W, x) - d.in(0.1f, 3.4f);
        b.blob({x, y}, d.in(0.5f, 2.0f), d.in(0.10f, 0.32f), i % 4 ? glaze(0.26f, 0.06f, 0.06f) : glaze(0.05f, 0.22f, 0.02f), 0.4f, 0.75f, d.pm(0.12f));
    }
    b.mode(Brush::OVER);
    for (size_t i = 4; i + 30 < a.size();) { // its line, broken
        const size_t k = 14 + (size_t)d.to(40), e = std::min(a.size() - 3, i + k);
        b.pen(Pts(a.begin() + (long)i, a.begin() + (long)e), 1.8f, 1, 0.85f);
        i = e + 2 + (size_t)d.to(9);
    }
    for (int i = 0; i < (int)(W * 2.4f); i++) { // the slope, in short strokes lying with it
        const float x = d.pm(0.48f) * W, y = bankY(s, W, x) - d.in(0.25f, 3.6f);
        b.hatch({x, y}, {x + d.in(0.4f, 1.0f), y + d.pm(0.05f)}, {d.in(0.05f, 0.12f), d.in(0.10f, 0.2f)}, 5, 1.1f, 0.5f);
    }
    for (int i = 0; i < 2 + d.to(2); i++) { const float x = d.pm(0.38f) * W; rock(b, {x, bankY(s, W, x) - d.in(0.3f, 1.2f)}, d.in(0.7f, 1.5f), d.in(0.4f, 0.8f)); }
    const float lean = d.in(0.25f, 0.6f);
    for (float x = -W * 0.46f; x < W * 0.46f; x += d.in(0.08f, 0.42f)) {
        const float thick = 0.5f + 0.5f * wave(s + 9, x * 0.45f); // (by clumps, bare between)
        if (thick > 0.25f) tuft(b, {x, bankY(s, W, x) - d.in(0.f, 0.22f)}, d.in(0.25f, 0.85f) * (0.5f + 0.7f * thick), 6 + d.to(6), lean, 0.85f);
    }
    for (int i = 0; i < (int)(W * 0.55f); i++) {
        const float x = d.pm(0.47f) * W, y = bankY(s, W, x) - d.in(0.5f, 3.0f);
        for (int k = 0; k < 3; k++) tuft(b, {x + d.pm(0.5f), y - 0.1f * (float)k}, d.in(0.35f, 0.9f), 8 + d.to(7), lean, 0.9f);
    }
    for (int j = 0; j <= 8; j++) { const float x = (-0.36f + 0.09f * (float)j) * W; for (int k = 0; k < 4; k++) tuft(b, {x + d.pm(0.7f), bankY(s, W, x) - 0.42f}, d.in(0.4f, 0.75f), 9, lean, 0.85f); } // (where a tree may stand)
}

// Tall plumed grass.
void reeds(Brush& b, float w, float h) {
    Dice& d = b.dice;
    const int n = 9 + d.to(6);
    for (int i = 0; i < n; i++) {
        const V2 f{d.pm(0.5f) * w, 0.f};
        const float l = h * d.in(0.6f, 1.f), k = d.in(0.18f, 0.5f);
        const Pts p = curve({f, f + V2{0.04f * l, l * 0.4f}, f + V2{0.13f * l * (k + 0.5f), l * 0.76f}, f + V2{0.34f * l * (k + 0.5f), l}}, 5);
        b.pen(p, 1.35f, 2, 0.8f);
        const size_t from = p.size() * 7 / 10;
        for (int j = 0; j < 34; j++) { // its plume: fine hairs hanging to one side
            const float u = (float)j / 34.f;
            const V2 q = mix(p[from + (size_t)(u * (float)(p.size() - 1 - from))], p.back(), 0.2f * u);
            const float s = (1.f - 0.6f * u) * h * 0.075f;
            b.line({q, q + V2{0.6f * s, 0.25f * s}, q + V2{1.5f * s, -0.15f * s * d.u()}}, 2.6f, {0, 0.14f, 0, 0, 0, 1});
            b.pen({q, q + V2{0.6f * s, 0.30f * s}, q + V2{1.5f * s, -0.1f * s}}, 1.0f, 2, 0.38f);
        }
    }
    tuft(b, {0, 0}, h * 0.60f, 22, 0.5f, 0.8f);
    tuft(b, {-w * 0.3f, 0}, h * 0.45f, 14, 0.2f, 0.8f);
    tuft(b, {w * 0.3f, 0}, h * 0.5f, 14, 0.7f, 0.8f);
}

// Bamboo: a few stems going up out of the picture, their leaves in threes.
void bamboo(Brush& b, float w, float h) {
    Dice& d = b.dice;
    struct Stem { float x, lean, r; };
    std::vector<Stem> st;
    static const float AT[5] = {-0.46f, -0.20f, -0.08f, 0.24f, 0.44f};
    for (float x : AT) st.push_back({x * w + d.pm(0.2f), d.in(-0.035f, 0.06f), d.in(0.07f, 0.15f)});
    std::sort(st.begin(), st.end(), [](const Stem& p, const Stem& q) { return p.r < q.r; });
    for (const Stem& s : st) {
        auto at = [&](float y) { return V2{s.x + s.lean * y + 0.045f * y * y * s.lean, y}; };
        const float k = 0.55f + 0.45f * (s.r - 0.07f) / 0.07f;
        for (float y = -0.2f; y < h;) {
            const float e = std::min(h, y + d.in(1.2f, 1.9f));
            const V2 a = at(y + 0.03f), c = at(e - 0.03f), r{s.r, 0};
            b.strip({a - r, c - r}, {a, c}, {0.34f * k, 0.05f, 0.04f, 0, 0, 1}, {0.42f * k, 0.05f, 0.08f, 0, 0, 1});
            b.strip({a, c}, {a + r, c + r}, {0.42f * k, 0.05f, 0.08f, 0, 0, 1}, {0.70f * k, 0.06f, 0.26f, 0, 0, 1});
            b.pen({a - r * 1.05f, mix(a, c, 0.5f) - r * 0.98f, c - r * 1.05f}, 1.3f, 0, 0.85f * k);
            b.pen({a + r * 1.05f, mix(a, c, 0.5f) + r * 0.98f, c + r * 1.05f}, 1.9f, 0, k);
            b.pen({c - r * 1.25f, c + V2{0, -0.03f}, c + r * 1.25f}, 2.0f, 1, k);
            b.hatch(c + r * 0.1f, c + r * 0.95f, V2{0.f, -0.22f}, 4, 1.0f, 0.5f * k);
            y = e;
        }
    }
    for (int i = 0; i < 84; i++) { // the leaves: long drops hanging from thin twigs, in the upper half
        const Stem& s = st[(size_t)d.to((int)st.size())];
        const float y = h * d.in(0.34f, 1.f), dir = d.u() < 0.5f ? -1.f : 1.f;
        const V2 o{s.x + s.lean * y + 0.045f * y * y * s.lean, y}, e = o + V2{dir * d.in(0.4f, 1.1f), d.in(0.05f, 0.4f)};
        b.pen({o, mix(o, e, 0.5f) + V2{0, 0.06f}, e}, 1.2f, 2, 0.8f);
        const int n = 3 + d.to(4);
        for (int j = 0; j < n; j++) {
            const V2 q = mix(o, e, d.in(0.5f, 1.f));
            const float a = -PI * 0.5f + dir * d.in(0.1f, 1.1f) + d.pm(0.3f), l = d.in(0.45f, 0.85f), r = l * 0.085f;
            const V2 u = polar(a), v{-u.y, u.x};
            const Pts p{q, q + u * (l * 0.25f) + v * r, q + u * (l * 0.6f) + v * (r * 0.8f), q + u * l, q + u * (l * 0.6f) - v * (r * 0.8f), q + u * (l * 0.25f) - v * r};
            const float t = d.in(0.38f, 0.85f);
            b.fill(p, {t, 0.03f, 0.12f + 0.3f * (t - 0.38f), 0, 0, 1}, 0.f);
            b.pen({p[0], p[1], p[2], p[3]}, 1.1f, 1, 0.8f);
            b.pen({p[0], p[5], p[4], p[3]}, 1.4f, 1, 0.9f);
        }
    }
}

// Long thin strokes lying on the water.
void ripple(Brush& b, float W, float H, bool spring) {
    Dice& d = b.dice;
    if (spring) { // petals on the water, in rafts
        for (int i = 0; i < 9; i++) {
            const V2 c{d.pm(0.42f) * W, d.in(0.1f, 0.9f) * H};
            const float when = d.in(0.3f, 0.7f), l = d.in(0.5f, 1.6f);
            for (int j = 0; j < 34; j++) {
                b.thr = clampf(when + d.pm(0.12f), 0.05f, 0.88f);
                const float u = d.pm(1.f) * d.u();
                b.blob(c + V2{u * l, d.pm(0.10f) * (1.f - std::fabs(u))}, d.in(0.045f, 0.08f), d.in(0.018f, 0.032f), {0, 0, 0, d.in(0.3f, 0.85f), 0, 1}, 0.25f, 0.95f);
            }
        }
        return;
    }
    for (int i = 0; i < 26; i++) {
        const V2 c{d.pm(0.44f) * W, d.in(0.03f, 0.97f) * H};
        const float l = d.in(0.3f, 1.5f) * (1.f - 0.5f * c.y / H), s = d.in(0.01f, 0.035f);
        Pts p;
        for (int j = 0; j <= 12; j++) { const float u = (float)j / 6.f - 1.f; p.push_back(c + V2{u * l, s * std::sin(u * l * 5.f + (float)i)}); }
        b.pen(p, 1.3f, 1, 0.42f);
        if (d.u() < 0.35f) b.pen({c + V2{-l * 0.3f, -0.07f}, c + V2{l * 0.1f, -0.06f}, c + V2{l * 0.5f, -0.07f}}, 1.1f, 1, 0.32f);
    }
}

// The dikes of flooded fields, seedlings in rows between them.
void paddy(Brush& b, float W) {
    Dice& d = b.dice;
    for (int i = 0; i < 3; i++) {
        const float y = 2.3f - 1.05f * (float)i;
        const uint64_t s = d.s;
        Pts a, c;
        for (int j = 0; j <= 50; j++) { const float u = (float)j / 50.f, x = lerpf(-W * 0.5f, W * 0.5f, u), e = std::pow(std::max(0.f, std::sin(PI * u)), 0.4f); const float q = y + 0.25f * wave(s, x * 0.16f); a.push_back({x, q + 0.13f * e}); c.push_back({x, q - 0.10f * e * (1.f + 0.4f * (float)i)}); }
        b.strip(a, c, {0.42f, 0.12f, 0.06f, 0, 0, 1}, {0.40f, 0.34f, 0.14f, 0, 0, 1});
        b.pen(a, 1.2f, 1, 0.7f);
        b.pen(c, 2.0f, 1, 0.9f);
        for (int j = 2; j < 49; j++) if (d.u() < 0.7f) tuft(b, mix(a[j], c[j], d.in(0.f, 0.6f)), d.in(0.14f, 0.26f) * (1.f + 0.2f * (float)i), 4, 0.3f, 0.75f);
        for (int r = 1; r <= 2; r++) for (int j = 1; j < 50; j++) {
            const V2 q = a[j] + V2{0.1f * (float)r, 0.30f * (float)r};
            if (i == 0 && r == 2) continue;
            b.pen({q, q + V2{0.03f, 0.13f}}, 1.1f, 2, 0.55f);
            b.pen({q, q + V2{-0.04f, 0.11f}}, 1.0f, 2, 0.5f);
        }
    }
}

} // namespace

void Scenery::paint(float density, uint64_t from) {
    ppu = density;
    seed = from;
    Brush b;
    if (!b.init()) return;
    uint64_t s = splitmix64(from);
    auto next = [&] { return s = splitmix64(s + 17); };
    auto add = [&](Kind k, const Item& i) { of[k].push_back(i); };
    for (int i = 0; i < 6; i++) {
        const uint64_t q = next();
        Dice d(q);
        const float W = d.in(7.f, 15.f), H = W * d.in(0.26f, 0.40f);
        b.begin(-W * 0.58f, -0.05f, W * 0.58f, H * 1.16f, ppu, q);
        cloud(b, W, H);
        add(CLOUD, {b.end(), {}});
    }
    for (int i = 0; i < 3; i++) {
        const float W = 9.f + 3.f * (float)i, H = 1.2f;
        b.begin(-W * 0.52f, 0.f, W * 0.52f, H, ppu, next());
        wisp(b, W, H);
        add(WISP, {b.end(), {}});
    }
    b.begin(-2.6f, 0.f, 2.6f, 2.8f, ppu, next());
    birds(b);
    add(BIRDS, {b.end(), {}});
    for (int i = 0; i < 2; i++) {
        const float W = i ? 30.f : 38.f, H = i ? 8.4f : 10.8f;
        b.begin(-W * 0.57f, -0.1f, W * 0.57f, H + 0.3f, ppu, next());
        fuji(b, W, H);
        add(FUJI, {b.end(), {}});
    }
    for (int i = 0; i < 3; i++) {
        const float W = 30.f, H = 6.0f + (float)i;
        b.begin(-W * 0.5f, 0.f, W * 0.5f, H * 1.25f, ppu, next());
        range(b, W, H);
        add(RANGE, {b.end(), {}});
    }
    for (int i = 0; i < 5; i++) {
        const uint64_t q = next();
        Dice d(q);
        const Ridge r{q, d.in(17.f, 25.f), d.in(2.2f, 4.0f), d.pm(0.35f)};
        const float x = r.W * 0.5f + 0.1f, y = r.H * 1.2f + 1.0f;
        Item it;
        b.begin(-x, -0.1f, x, y, ppu, q);
        hill(b, r, false);
        it.plain = b.end();
        b.begin(-x, -0.1f, x, y, ppu, q + 1);
        b.bloom = true;
        hill(b, r, true);
        it.bloom = b.end();
        add(HILL, it);
    }
    for (int i = 0; i < 2; i++) {
        const uint64_t q = next();
        Dice d(q);
        const Ridge r{q, 21.f + 2.f * (float)i, d.in(3.4f, 4.4f), d.pm(0.3f)};
        b.begin(-r.W * 0.5f - 0.1f, -0.1f, r.W * 0.5f + 0.1f, r.H * 1.2f + 1.1f, ppu, q);
        terrace(b, r);
        add(TERRACE, {b.end(), {}});
    }
    // the far shore: a spit with something on it
    for (int i = 0; i < 2; i++) { // cedars and round trees
        const uint64_t q = next();
        b.begin(-8.5f, -0.6f, 8.5f, 4.2f, ppu, q);
        const Pts a = spit(b, -8.f, 8.f, 0.45f, q);
        Dice& d = b.dice;
        for (int j = 0; j < 7; j++) { const float x = d.in(-6.f, 1.f); clump(b, {x, backY(a, x) + 0.30f}, d.in(0.4f, 0.8f), d.in(0.3f, 0.5f), leaf(0.42f, 0.3f), 1.5f, 0.85f); }
        std::vector<float> xs;
        for (int j = 0; j < 9; j++) xs.push_back(d.in(-5.f, 5.5f));
        std::sort(xs.begin(), xs.end());
        for (float x : xs) cedar(b, {x, backY(a, x) - 0.06f}, d.in(1.3f, 3.1f) * (1.f - 0.06f * std::fabs(x)));
        for (int j = 0; j < 5; j++) { const float x = d.in(-6.5f, 6.5f); clump(b, {x, backY(a, x) + 0.16f}, d.in(0.3f, 0.6f), d.in(0.2f, 0.32f), leaf(0.34f, 0.2f), 1.5f, 0.85f); }
        add(GROVE, {b.end(), {}});
    }
    for (int i = 0; i < 2; i++) { // two small pines
        const uint64_t q = next();
        b.begin(-7.5f, -0.6f, 7.5f, 4.4f, ppu, q);
        const Pts a = spit(b, -7.f, 7.f, 0.40f, q);
        for (float x : {-1.9f, 0.3f}) {
            const V2 f{x + b.dice.pm(0.5f), 0.f}; // (drawn about its own foot)
            b.shift({f.x, backY(a, f.x) - 0.03f});
            pine(b, b.dice.in(3.0f, 3.9f), b.dice.pm(0.16f), 0.52f);
            b.shift({0, 0});
        }
        for (int j = 0; j < 5; j++) { const float x = b.dice.in(-5.5f, 5.5f); clump(b, {x, backY(a, x) + 0.14f}, b.dice.in(0.3f, 0.55f), b.dice.in(0.18f, 0.3f), leaf(0.36f, 0.2f), 1.5f, 0.85f); }
        add(SPIT, {b.end(), {}});
    }
    for (int i = 0; i < 2; i++) { // a hamlet
        const uint64_t q = next();
        b.begin(-9.f, -0.6f, 9.f, 3.6f, ppu, q);
        const Pts a = spit(b, -8.5f, 8.5f, 0.40f, q);
        Dice& d = b.dice;
        for (int j = 0; j < 8; j++) { const float x = d.in(-6.f, 6.f); if (j & 1) cedar(b, {x, backY(a, x)}, d.in(1.2f, 2.4f), 0.85f); else clump(b, {x, backY(a, x) + 0.4f}, d.in(0.5f, 0.8f), d.in(0.4f, 0.6f), leaf(0.40f, 0.3f), 1.4f, 0.8f); }
        for (float x : {-4.4f, 1.0f, 4.6f}) { const float o = x + d.pm(0.4f); house(b, {o, backY(a, o) + 0.10f}, d.in(1.5f, 1.9f), d.u() < 0.6f); }
        for (float x : {-2.2f, 2.9f}) { const float o = x + d.pm(0.4f); house(b, {o, backY(a, o) - 0.12f}, d.in(1.9f, 2.4f), d.u() < 0.6f); }
        for (int j = 0; j < 6; j++) { const float x = d.in(-7.f, 7.f); clump(b, {x, backY(a, x) - 0.05f}, d.in(0.3f, 0.5f), d.in(0.16f, 0.26f), leaf(0.36f, 0.2f), 1.4f, 0.85f); }
        add(HAMLET, {b.end(), {}});
    }
    { // the gate
        b.begin(-4.f, -0.6f, 4.f, 4.9f, ppu, next());
        gate(b, {0, 0}, 4.6f);
        add(GATE, {b.end(), {}});
    }
    { // the bridge between two banks
        const uint64_t q = next();
        b.begin(-9.5f, -0.6f, 9.5f, 3.4f, ppu, q);
        const Pts l = spit(b, -9.f, -2.2f, 0.45f, q), r = spit(b, 2.4f, 9.f, 0.42f, q + 5);
        for (int j = 0; j < 6; j++) { const float x = b.dice.in(-8.f, -4.f); clump(b, {x, backY(l, x) + 0.25f}, b.dice.in(0.4f, 0.8f), b.dice.in(0.3f, 0.5f), leaf(0.42f, 0.3f), 1.5f, 0.85f); }
        for (int j = 0; j < 4; j++) { const float x = b.dice.in(4.6f, 7.8f); cedar(b, {x, backY(r, x) - 0.05f}, b.dice.in(1.4f, 2.7f)); }
        bridge(b, -3.6f, 3.8f, 1.35f);
        add(BRIDGE, {b.end(), {}});
    }
    for (int i = 0; i < 2; i++) { // rocks, a pine holding on to them
        b.begin(-3.6f, -0.5f, 3.6f, 4.8f, ppu, next());
        rock(b, {-1.2f, 0}, 1.7f, 0.8f);
        b.shift({0.35f, 1.0f});
        pine(b, 3.3f, i ? 0.22f : -0.24f, 0.55f);
        b.shift({0, 0});
        rock(b, {0.4f, 0}, 2.7f, 1.35f);
        rock(b, {2.0f, -0.05f}, 1.2f, 0.45f);
        add(ROCKS, {b.end(), {}});
    }
    for (int i = 0; i < 2; i++) { // cherry trees on a spit
        const uint64_t q = next();
        Item it;
        std::vector<Twig> tips;
        b.begin(-9.6f, -0.6f, 9.6f, 5.f, ppu, q);
        const Pts a = spit(b, -8.f, 8.f, 0.42f, q);
        for (float x : {-5.2f, -2.9f, -0.2f, 2.3f, 5.0f}) {
            const float o = x + b.dice.pm(0.5f);
            const std::vector<Twig> t = cherryWood(b, {o, backY(a, o)}, b.dice.in(2.7f, 3.6f), b.dice.pm(0.15f));
            tips.insert(tips.end(), t.begin(), t.end());
        }
        it.plain = b.end();
        b.begin(-9.6f, -0.6f, 9.6f, 5.f, ppu, q + 1);
        b.bloom = true;
        cherryBloom(b, tips, 4.6f);
        it.bloom = b.end();
        add(CHERRYSPIT, it);
    }
    for (int i = 0; i < 3; i++) {
        const uint64_t q = next();
        const float W = 27.f + 4.f * (float)i;
        Item it;
        b.begin(-W * 0.5f, -4.4f, W * 0.5f, 1.6f, ppu, q);
        bank(b, W, q, false);
        it.plain = b.end();
        for (int j = 0; j <= 8; j++) { const float x = (-0.36f + 0.09f * (float)j) * W; it.plain.at.push_back({x, bankY(q, W, x)}); }
        b.begin(-W * 0.5f, -4.4f, W * 0.5f, 1.6f, ppu, q + 1);
        b.bloom = true;
        bank(b, W, q, true);
        it.bloom = b.end();
        add(BANK, it);
    }
    for (int i = 0; i < 4; i++) {
        b.begin(-6.4f, -0.4f, 6.4f, 10.6f, ppu, next());
        const float H = b.dice.in(8.2f, 9.6f);
        pine(b, H, b.dice.in(0.06f, 0.20f) * (i & 1 ? 1.f : -1.f), 1.f);
        add(PINE, {b.end(), {}});
    }
    for (int i = 0; i < 4; i++) {
        const uint64_t q = next();
        Item it;
        b.begin(-9.4f, -0.4f, 9.4f, 10.6f, ppu, q);
        const float H = b.dice.in(7.6f, 8.8f);
        const std::vector<Twig> tips = cherryWood(b, {0, 0}, H, b.dice.in(0.05f, 0.24f) * (i & 1 ? 1.f : -1.f));
        it.plain = b.end();
        b.begin(-9.4f, -0.4f, 9.4f, 10.6f, ppu, q + 1);
        b.bloom = true;
        cherryBloom(b, tips, H);
        it.bloom = b.end();
        add(CHERRY, it);
    }
    for (int i = 0; i < 2; i++) { b.begin(-4.4f, -0.3f, 6.4f, 23.5f, ppu, next()); bamboo(b, 4.4f, 23.5f); add(BAMBOO, {b.end(), {}}); }
    for (int i = 0; i < 3; i++) { b.begin(-2.8f, -0.2f, 4.0f, 4.8f, ppu, next()); reeds(b, 2.0f, 4.1f); add(REEDS, {b.end(), {}}); }
    for (int i = 0; i < 2; i++) {
        b.begin(-3.2f, -0.3f, 3.2f, 2.6f, ppu, next());
        for (int j = 0; j < 7; j++) { const V2 c{b.dice.pm(2.0f), 0.f}; clump(b, {c.x, b.dice.in(0.35f, 1.2f) * (1.f - 0.09f * c.x * c.x)}, b.dice.in(0.6f, 1.0f), b.dice.in(0.45f, 0.75f), leaf(b.dice.in(0.34f, 0.5f), 0.25f), 1.7f, 0.9f); }
        add(BUSH, {b.end(), {}});
    }
    for (int i = 0; i < 2; i++) {
        const uint64_t q = next();
        Item it;
        b.begin(-7.f, 0.f, 7.f, 2.4f, ppu, q);
        ripple(b, 14.f, 2.4f, false);
        it.plain = b.end();
        b.begin(-7.f, 0.f, 7.f, 2.4f, ppu, q + 1);
        b.bloom = true;
        ripple(b, 14.f, 2.4f, true);
        it.bloom = b.end();
        add(RIPPLE, it);
    }
    for (int i = 0; i < 2; i++) { b.begin(-12.f, -0.6f, 12.f, 3.3f, ppu, next()); paddy(b, 23.f); add(PADDY, {b.end(), {}}); }
    b.destroy();
}

Scenery::~Scenery() {
    for (auto& k : of)
        for (Item& i : k) { glDeleteTextures(2, i.plain.tex); glDeleteTextures(2, i.bloom.tex); }
}

} // namespace sakura
