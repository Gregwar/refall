// NOTEPAD's margin drawings (see art.hpp). A few rings of simple shapes, or a creature in a dozen lines, drawn with the pen
// the pieces are outlined with: no two petals alike, circles that close a little off, lines that overshoot or fall short.
// The hand's errors come from what is drawn and its pose, so that a thing keeps them while it stays, and has others each
// time it is drawn again. Petals behind others stop at their edge, as one draws them.
#include "universes/notepad/art.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace notepad_art {
namespace {
using Pts = std::vector<vec2>;
vec2 V(float x, float y) { return vec2{x, y}; }
vec2 operator+(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
vec2 operator-(vec2 a, vec2 b) { return {a.x - b.x, a.y - b.y}; }
vec2 operator*(vec2 a, float k) { return {a.x * k, a.y * k}; }
float len(vec2 a) { return std::hypot(a.x, a.y); }
vec2 pol(float r, float a) { return {r * std::cos(a), r * std::sin(a)}; }
vec2 turn(vec2 p, float a) { const float c = std::cos(a), s = std::sin(a); return {c * p.x - s * p.y, s * p.x + c * p.y}; }
vec2 bez(vec2 a, vec2 b, vec2 c, vec2 d, float t) {
    const float u = 1.f - t;
    return a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
}
uint64_t mix(uint64_t a, uint64_t b) { return splitmix64(a ^ (b * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull)); }
Pts spline(const Pts& k, bool closed, int per) {
    Pts out;
    const int n = (int)k.size();
    auto at = [&](int i) { return closed ? k[(i % n + n) % n] : k[std::clamp(i, 0, n - 1)]; };
    for (int i = 0; i < (closed ? n : n - 1); i++)
        for (int j = 0; j < per; j++) {
            const float t = (float)j / per;
            const vec2 a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
            out.push_back((b * 2.f + (c - a) * t + (a * 2.f - b * 5.f + c * 4.f - d) * (t * t) + (b * 3.f - a - c * 3.f + d) * (t * t * t)) * 0.5f);
        }
    out.push_back(closed ? out[0] : k.back());
    return out;
}
bool in(const Pts& p, vec2 q) {
    bool r = false;
    for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
        if ((p[i].y > q.y) != (p[j].y > q.y) && q.x < (p[j].x - p[i].x) * (q.y - p[i].y) / (p[j].y - p[i].y) + p[i].x) r = !r;
    return r;
}

// ---------------------------------------------------------------- the hand
struct Hand {
    std::vector<Line>& out;
    float now = 0.f;    // its time so far (the length drawn)
    uint64_t thing = 0; // what it draws, in which pose
    int k = 0;
    Rng r{1};
    std::function<bool(vec2)> hidden; // behind what is already drawn
    void begin(uint64_t id, uint64_t pose) { thing = mix(id, pose); k = 0; r = Rng(thing); }
    float off(float a) { return r.range(-a, a); }
    void put(Pts p, bool segs, int ink, float w, float alpha, float residue) {
        if (p.size() < 2) return;
        Line l;
        l.key = mix(thing, 100 + (uint64_t)k++);
        l.t0 = now;
        for (size_t i = 0; i + 1 < p.size(); i += segs ? 2 : 1) now += len(p[i + 1] - p[i]) * (ink == LEAD ? .3f : 1.f); // (the plan: quickly)
        now += .35f; // (the pen lifted)
        l.dur = now - l.t0 - .3f;
        l.pts = std::make_shared<const Pts>(std::move(p)); l.segs = segs; l.ink = ink; l.width = w; l.alpha = alpha; l.residue = residue;
        out.push_back(std::move(l));
    }
    // a line, as far as nothing is in front of it
    void line(const Pts& p, float w = .08f, int ink = PEN, float alpha = 1.f) {
        const float res = ink == LEAD ? .25f : 1.f;
        if (!hidden) { put(p, false, ink, w, alpha, res); return; }
        Pts cur;
        const int slot = k;
        int piece = 0;
        auto flush = [&] { if (cur.size() > 1) { k = slot * 8 + 1000 + piece++; put(cur, false, ink, w, alpha, res); } cur.clear(); };
        bool was = false;
        for (size_t i = 0; i < p.size(); i++) {
            const bool h = hidden(p[i]), changed = i > 0 && h != was;
            was = h;
            if (changed) { // where it goes behind
                vec2 a = p[i - 1], b = p[i];
                for (int s = 0; s < 6; s++) { const vec2 m = (a + b) * .5f; if (hidden(m) == h) b = m; else a = m; }
                const vec2 e = (a + b) * .5f;
                if (h) { cur.push_back(e); flush(); } else cur.push_back(e);
            }
            if (!h) cur.push_back(p[i]);
        }
        flush();
        k = slot + 1;
    }
    // a circle: not quite one, its end past its beginning
    void circle(vec2 o, float rad, float w = .08f, int ink = PEN, float alpha = 1.f) {
        const float a0 = r.range(0, TAU), p1 = r.range(0, TAU), p2 = r.range(0, TAU), e = std::min(.05f, .014f + .012f / rad), miss = off(.03f) + .02f;
        const int n = std::clamp((int)(10 + rad * 7), 10, 44);
        const float more = std::min(.5f, .16f + .12f / rad);
        Pts p;
        for (int i = 0; i <= n; i++) {
            const float t = (float)i / n, a = a0 + (TAU + more) * t;
            p.push_back(o + pol(rad * (1 + e * std::sin(2 * a + p1) + .6f * e * std::sin(3 * a + p2) + miss * (t - .5f)), a));
        }
        line(p, w, ink, alpha);
    }
    void dot(vec2 o, float s = .11f) { // the pen turned on the spot
        Pts p;
        const float a = r.range(0, TAU), q = s * r.range(.30f, .42f);
        for (int i = 0; i <= 6; i++) p.push_back(o + pol(q * (1 - .05f * i), a + i * 1.15f));
        put(p, false, PEN, s * .85f, 1.f, .7f);
    }
    void curl(vec2 o, float rad, float a, float dir, float rounds) { // a spiral inward
        Pts p;
        const int n = (int)(rounds * 11);
        for (int i = 0; i <= n; i++) { const float t = (float)i / n; p.push_back(o + pol(rad * (1 - .86f * t) * (1 + off(.03f)), a + dir * TAU * rounds * t)); }
        line(p);
    }
    // A stroke of colour (no part of the sketch)
    void color(Pts p, int col, float w, float alpha) {
        const float keep = now;
        put(std::move(p), false, COLOR + col, w, alpha, .7f);
        now = keep;
        out.back().t0 = out.back().dur = 0;
    }
    // Colour thrown into a shape along its length: strokes side by side, short of the edge here, past it there
    void rub(const std::function<bool(vec2)>& shape, vec2 o, float a, float l, float half, int col, bool paper, float every = 1.f) {
        const float gap = (paper ? .235f : .27f) * every, w = paper ? .25f : .33f;
        const vec2 t = pol(1, a), n = V(-t.y, t.x);
        Pts p;
        bool flip = r.chance(.5f);
        for (float c = -half + gap * r.range(.35f, .7f); c < half; c += gap * r.range(.85f, 1.25f)) {
            const float lean = off(.07f);
            float s0 = 1e9f, s1 = -1e9f;
            for (int i = 0; i <= 14; i++) {
                const float s = l * i / 14.f;
                const vec2 q = o + t * s + n * (c + lean * s);
                if (shape(q) && !(hidden && hidden(q))) { s0 = std::min(s0, s); s1 = std::max(s1, s); }
            }
            if (s1 - s0 < .22f) continue;
            s0 += r.range(-.02f, .16f); s1 -= r.range(-.05f, .30f);
            if (s1 - s0 < .12f) continue;
            const vec2 q0 = o + t * s0 + n * (c + lean * s0), q1 = o + t * s1 + n * (c + lean * s1);
            p.push_back(flip ? q1 : q0); p.push_back(flip ? q0 : q1);
            flip = !flip;
        }
        const float keep = now;
        put(p, true, COLOR + col, w, paper ? .8f : .7f, paper ? .55f : .6f);
        now = keep; // (colour is no part of the sketch)
        if (!out.empty() && out.back().segs) { out.back().t0 = 0; out.back().dur = 0; }
    }
};

// ---------------------------------------------------------------- flowers and suns: rings round a heart
enum Shape { PETAL, ROUND, LEAF, DROP, RAY, WAVE, ARCH, LOOP, DOT, HOOP, CURL };
float half(Shape s, float x) { // a petal's half width along it (0..1)
    x = clampf(x, 0.f, 1.f);
    switch (s) {
    case ROUND: return std::sqrt(std::max(0.f, 1 - std::pow((x - .58f) / (x < .58f ? .72f : .42f), 2.f)));
    case LEAF: return std::sin(PI * std::pow(x, .85f));
    case DROP: return x < .62f ? std::pow(x / .62f, 1.35f) : std::sqrt(std::max(0.f, 1 - std::pow((x - .62f) / .38f, 2.f)));
    case RAY: return 1 - x;
    case ARCH: case LOOP: return std::sqrt(std::max(0.f, 1 - x * x));
    default: return x < .45f ? .55f + .45f * std::sin(PI * .5f * x / .45f) : std::cos(PI * .5f * std::pow((x - .45f) / .55f, 1.25f));
    }
}
struct Ring {
    Shape s;
    int n;
    float r0, r1, w; // from, to, half width
    float at;        // where the first is (in steps)
    int inside;      // 0 nothing, 1 a midline, 2 a smaller one in it, 3 lines from its foot, 4 a dot, 5 ribs
    int col;         // -1 none
    int born;        // the bar of the drop it comes in (0: sketched)
};
struct Flower { std::vector<Ring> rings; float heart; int seeds; int col; vec2 at; bool stem; };

const Flower& flower(int k) {
    static const Flower F[4] = {
        // a daisy, petals in the gaps of petals
        {{{LOOP, 10, .95f, 1.55f, .30f, 0, 0, 1, 0},
          {PETAL, 10, 1.45f, 3.15f, .62f, 0, 3, 0, 0},
          {PETAL, 10, 1.9f, 4.35f, .70f, .5f, 1, 2, 0},
          {DOT, 10, 4.75f, 4.75f, .13f, 0, 0, -1, 0},
          {ARCH, 10, 4.95f, 5.75f, 1.52f, .5f, 0, 1, 0},
          {DOT, 10, 6.0f, 6.0f, .10f, .5f, 0, -1, 0},
          {LEAF, 10, 4.7f, 6.75f, .62f, 0, 1, 3, 2},
          {DROP, 10, 5.95f, 6.85f, .30f, .5f, 0, 0, 3}}, .92f, 7, 1, V(.225f, .2f), false},
        // eight and eight: drops, hearts of loops, curls
        {{{DROP, 8, .75f, 2.0f, .38f, 0, 4, 2, 0},
          {HOOP, 1, 2.2f, 2.2f, 0, 0, 0, -1, 0},
          {RAY, 16, 2.25f, 2.85f, .22f, 0, 0, 1, 0},
          {ROUND, 8, 2.75f, 4.55f, .82f, .5f, 2, 0, 0},
          {CURL, 8, 4.45f, 4.45f, .42f, 0, 0, -1, 0},
          {LEAF, 8, 4.4f, 6.1f, .38f, .5f, 5, 3, 0},
          {DOT, 16, 5.55f, 5.55f, .10f, .25f, 0, -1, 0},
          {PETAL, 8, 4.75f, 6.6f, .70f, 0, 1, 2, 2},
          {DROP, 16, 6.2f, 6.95f, .22f, .25f, 0, 1, 3}}, .62f, 1, 1, V(.225f, -.4f), false},
        // a big flower on its stem
        {{{RAY, 12, .85f, 1.35f, .16f, 0, 0, 1, 0},
          {LEAF, 9, 1.25f, 3.75f, .60f, 0, 3, 0, 0},
          {LEAF, 9, 1.7f, 4.6f, .58f, .5f, 1, 2, 0},
          {DOT, 9, 4.35f, 4.35f, .12f, 0, 0, -1, 0},
          {PETAL, 9, 4.7f, 6.2f, .52f, 0, 1, 3, 2}}, .82f, 12, 1, V(.44f, 2.5f), true},
        // a sun
        {{{HOOP, 1, 2.2f, 2.2f, 0, 0, 0, -1, 0},
          {RAY, 10, 2.45f, 4.9f, .52f, 0, 1, 0, 0},
          {WAVE, 10, 2.5f, 5.0f, .20f, .5f, 0, -1, 0},
          {DOT, 10, 5.35f, 5.35f, .13f, .5f, 0, -1, 0},
          {LOOP, 20, 2.2f, 2.62f, .24f, .25f, 0, 1, 0},
          {RAY, 10, 5.0f, 6.6f, .30f, .5f, 0, 2, 2},
          {DROP, 10, 5.5f, 6.85f, .32f, 0, 0, 0, 3}}, 1.75f, 2, 1, V(.23f, .6f), false},
    };
    return F[k];
}

// How a ring stands in a pose: turned, opened, bigger
struct Stand { float turn = 0, open = 1, wide = 1, size = 1; bool there = true; uint64_t id = 0; };
Stand stand(const Ring& g, int k, int halfs, int bar) {
    Stand s;
    if (halfs < 0) { s.there = g.born == 0; return s; }
    const int beat = halfs / 2, second = halfs % 2, off = (beat + k) % 2;
    s.size = 1.f + .035f * std::min(bar, 3);
    if (g.born) {
        const int from = (g.born - 1) * 8;
        s.there = halfs >= from;
        if (halfs == from) { s.open = .55f; s.wide = .8f; }
    }
    // each beat a ring in two throws its petals open, the other draws them in; they settle on the half beat
    if (g.s != HOOP && beat >= 1) {
        const float more = std::min(1.f, .7f + .15f * bar);
        s.open *= 1.f + more * (off ? (second ? .16f : .34f) : (second ? -.16f : -.32f));
        s.wide *= 1.f + more * (off ? (second ? .10f : .22f) : (second ? -.20f : -.40f));
    }
    // from the second bar they step round, one ring one way, the next the other
    if (bar >= 1 && g.n > 1) s.turn = (k % 2 ? 1.f : -1.f) * .5f * (float)((beat - 4 + (k % 2)) / 2 + (g.s == DOT ? beat - 4 : 0));
    s.id = 1 + (uint64_t)std::lround(s.open * 100) + 1000 * (uint64_t)std::lround(s.wide * 100) + 1000000ull * (uint64_t)std::lround(s.size * 100) + 1000000000ull * (uint64_t)(std::lround(s.turn * 2) + 512);
    return s;
}

// each petal its own hand: how much it leans, longer or shorter; c, s its angle's
struct Own { float a, l, w, tip, c, s; };
struct Bloom { const Flower& f; vec2 o; float k; std::vector<Stand> st; uint64_t id; std::vector<std::vector<Own>> own; };
// the angle and the frame of the ith of a ring
float angle(const Bloom& b, size_t k, int i, float hand) {
    const Ring& g = b.f.rings[k];
    return PI / 2 + ((float)i + g.at + b.st[k].turn) * TAU / g.n + hand;
}
void settle(Bloom& b) { // (once a pose: every point drawn asks what is in front of it)
    b.own.resize(b.f.rings.size());
    for (size_t k = 0; k < b.f.rings.size(); k++) {
        const float n = (float)b.f.rings[k].n;
        for (int i = 0; i < b.f.rings[k].n; i++) {
            Rng r(mix(mix(mix(b.id, 7 + k), 31 + (uint64_t)i), b.st[k].id));
            Own w{r.range(-.11f, .11f) * TAU / n, 1 + r.range(-.055f, .055f), 1 + r.range(-.10f, .10f), r.range(-.16f, .16f), 0, 0};
            const float a = angle(b, k, i, w.a);
            w.c = std::cos(a); w.s = std::sin(a);
            b.own[k].push_back(w);
        }
    }
}
// behind the heart or a petal of the first rings
bool behind(const Bloom& b, size_t rings, vec2 q) {
    const vec2 d = (q - b.o) * (1 / b.k);
    const float r = len(d);
    if (r < b.f.heart) return true;
    float a = 0;
    bool known = false;
    for (size_t k = 0; k < rings; k++) {
        const Ring& g = b.f.rings[k];
        const Stand& st = b.st[k];
        if (g.s >= DOT || g.s == WAVE || !st.there) continue;
        const float R0 = g.r0 * st.size, span = (g.r1 - g.r0) * st.open * st.size;
        if (r < R0 * .95f || r > (R0 + span * 1.06f) * 1.05f) continue;
        if (!known) { a = std::atan2(d.y, d.x); known = true; }
        const int near = (int)std::lround((a - angle(b, k, 0, 0)) * g.n / TAU);
        for (int j = near - 1; j <= near + 1; j++) {
            const Own& w = b.own[k][(size_t)(((j % g.n) + g.n) % g.n)];
            const vec2 p = V(d.x * w.c + d.y * w.s, d.y * w.c - d.x * w.s);
            const float x = (p.x - R0) / (span * w.l);
            if (x < -.02f || x > 1) continue;
            if (std::fabs(p.y - w.tip * g.w * x * x) < g.w * st.wide * st.size * w.w * half(g.s, x)) return true;
        }
    }
    return false;
}

void bloom(Hand& h, const Bloom& b, int colored, bool paper) {
    const Flower& f = b.f;
    auto at = [&](float r, float a) { return b.o + pol(r * b.k, a); };
    // the plan, in light pencil: a cross, the rings' circles
    h.hidden = nullptr;
    const float far = 5.9f;
    if (!f.stem) {
        for (int i = 0; i < 4; i++) { h.begin(mix(b.id, 900), (uint64_t)i); const float a = i * PI / 4 + h.off(.03f); h.line({at(-far * h.r.range(.93f, 1.05f), a), at(far * h.r.range(.93f, 1.05f), a + h.off(.02f))}, .042f, LEAD, .5f); }
        for (float r : {f.rings[1].r1, f.rings[f.rings.size() > 4 ? 4 : 2].r1}) { h.begin(mix(b.id, 901), (uint64_t)(r * 100)); h.circle(b.o, r * b.k, .042f, LEAD, .5f); }
    } else { h.begin(mix(b.id, 901), 1); h.circle(b.o, 4.6f * b.k, .042f, LEAD, .5f); }
    // its heart
    h.begin(mix(b.id, 902), 0);
    h.circle(b.o, f.heart * b.k);
    if (f.seeds == 1) h.curl(b.o + V(.02f, 0), f.heart * .72f * b.k, 1.f, 1.f, 2.2f);
    else if (f.seeds == 2) { h.circle(b.o, f.heart * .82f * b.k, .06f); h.curl(b.o, f.heart * .62f * b.k, 2.f, -1.f, 2.6f); }
    else for (int i = 0; i < f.seeds; i++) h.dot(b.o + (f.seeds > 7 ? pol(.2f + .15f * std::sqrt((float)i), i * 2.4f) : i ? pol(.5f, i * TAU / (f.seeds - 1) + h.off(.1f)) : V(0, 0)) * b.k, .10f);
    if (colored > 0) { h.begin(mix(b.id, 903), 0); const float R = f.heart * b.k; h.rub([&](vec2 q) { return len(q - b.o) < R; }, b.o - pol(R, .7f), .7f, 2 * R, R, f.col, paper); }
    for (size_t k = 0; k < f.rings.size(); k++) {
        const Ring& g = f.rings[k];
        const Stand& s = b.st[k];
        if (!s.there) continue;
        h.hidden = [&](vec2 q) { return behind(b, k, q); };
        const float z = s.size * b.k; // (a size with the bars)
        if (g.s == HOOP) { h.begin(mix(b.id, 7 + k), s.id); h.circle(b.o, g.r0 * z); continue; }
        for (int i = 0; i < g.n; i++) {
            h.begin(mix(mix(b.id, 7 + k), 31 + (uint64_t)i), s.id);
            const Own& w = b.own[k][(size_t)i];
            const float a = angle(b, k, i, w.a);
            const float r0 = g.r0 * z, L = (g.r1 - g.r0) * s.open * w.l * z, W = g.w * s.wide * w.w * z;
            auto P = [&](float x, float y) { return b.o + turn(V(r0 + L * x, y * W + w.tip * g.w * z * x * x), a); };
            const bool lit = colored > (int)k + 1 && g.col >= 0;
            if (g.s == DOT) { h.dot(at(g.r0 * s.size * (1 + .25f * (s.open - 1)), a), g.w * 1.1f); continue; }
            if (g.s == CURL) { for (int e = -1; e <= 1; e += 2) h.curl(b.o + turn(V(r0 + W * .2f, e * W * 1.05f), a), W, a + (e > 0 ? -1.9f : 1.9f), (float)e, 1.35f); continue; }
            if (g.s == WAVE) { Pts q; for (int j = 0; j <= 12; j++) q.push_back(P(j / 12.f, std::sin(j * .95f) * (1 - .3f * j / 12.f))); h.line(q); continue; }
            if (lit) h.rub([&](vec2 q) { const vec2 l = turn(q - b.o, -a); const float x = (l.x - r0) / L; return x > .02f && x < 1 && std::fabs(l.y - w.tip * g.w * z * x * x) < W * half(g.s, x); },
                           b.o + pol(r0, a), a, L, W, g.col, paper);
            // its outline: up one side and down the other, in one go or two
            const int n = g.s == RAY ? 3 : 8;
            const bool two = h.r.chance(.4f) || g.s == RAY;
            const float past = h.r.range(.0f, .05f), gapL = h.r.range(-.04f, .05f), gapR = h.r.range(-.05f, .06f);
            Pts q, e;
            for (int j = 0; j <= n; j++) { const float t = std::sin(PI * .5f * j / n), x = gapL + (1 - gapL + (two ? past : 0.f)) * t; q.push_back(P(x, (j == n ? (two ? -.10f : 0.f) : half(g.s, x)) * (1 + h.off(.025f)))); }
            for (int j = n; j >= 0; j--) { const float t = std::sin(PI * .5f * j / n), x = gapR + (1 - gapR + (two ? past * .4f : 0.f)) * t; e.push_back(P(x, -(j == n ? (two ? -.07f : 0.f) : half(g.s, x)) * (1 + h.off(.025f)))); }
            if (two) { h.line(q); h.line(e); } else { q.insert(q.end(), e.begin() + 1, e.end()); h.line(q); }
            const float fine = .056f;
            if (g.inside == 1 || g.inside == 5) h.line({P(h.r.range(.0f, .12f), h.off(.06f)), P(.42f, h.off(.08f)), P(h.r.range(.70f, .84f), h.off(.05f))}, fine);
            if (g.inside == 5) for (int j = 0; j < 3; j++) for (int d = -1; d <= 1; d += 2) { const float x = .22f + .17f * j + h.off(.02f); h.line({P(x, 0), P(x + .16f, d * .72f * half(g.s, x + .16f))}, fine); }
            if (g.inside == 2) { Pts m; for (int j = -6; j <= 6; j++) { const float x = .16f + .60f * std::cos(PI * .5f * j / 6.f); m.push_back(P(x, (j < 0 ? -1.f : 1.f) * half(g.s, x) * .58f * std::fabs(std::sin(PI * .5f * j / 6.f)) * (1 + h.off(.05f)))); } h.line(m, fine); h.dot(P(.42f, h.off(.05f)), .12f); }
            if (g.inside == 3) for (int j = -1; j <= 1; j++) h.line({P(.06f, j * .30f), P(.28f, j * .36f + h.off(.04f)), P((j ? .44f : .60f) + h.off(.05f), j * .33f + h.off(.05f))}, fine);
            if (g.inside == 4) h.dot(P(.64f, h.off(.08f)), .14f);
        }
    }
    h.hidden = nullptr;
}

// A stem, two leaves: they sway from side to side on the beats
void stem(Hand& h, uint64_t id, vec2 o, float foot, int beat, int colored, bool paper) {
    const float s = beat < 0 ? 0.f : (beat % 2 ? .35f : -.35f);
    h.hidden = [&](vec2 q) { return len(q - o) < 4.75f; };
    h.begin(id, (uint64_t)(beat < 0 ? 9 : beat % 2));
    const vec2 b = V(o.x + .5f, foot);
    auto S = [&](float t) { return bez(o - V(0, .2f), V(o.x - .3f, o.y - 5.f), V(o.x + 1.1f + s, foot + 4.f), b, t); };
    Pts p, q;
    for (int i = 0; i <= 14; i++) { const vec2 v = S(i / 14.f); p.push_back(v + V(-.13f + h.off(.02f), 0)); q.push_back(v + V(.13f + h.off(.02f), 0)); }
    h.line(p); h.line(q);
    h.hidden = nullptr;
    for (int d = -1; d <= 1; d += 2) {
        h.begin(mix(id, 5 + (uint64_t)(d + 1)), (uint64_t)(beat < 0 ? 9 : beat % 2));
        const vec2 a = S(d > 0 ? .80f : .70f);
        const float an = (d > 0 ? .62f : PI - .75f) + s * .35f * d, L = d > 0 ? 3.1f : 3.3f;
        auto P = [&](float x, float y) { return a + turn(V(L * x, y * .78f + .25f * x * x * d), an); };
        if (colored > 1) h.rub([&](vec2 v) { const vec2 l = turn(v - a, -an); const float x = l.x / L; return x > 0 && x < 1 && std::fabs(l.y - .25f * x * x * d) < .78f * half(LEAF, x); }, a, an, L, .8f, 3, paper);
        Pts u, w;
        for (int i = 0; i <= 8; i++) { const float x = i / 8.f; u.push_back(P(x, half(LEAF, x))); w.push_back(P(1.04f - x, -half(LEAF, 1 - x))); }
        h.line(u); h.line(w);
        h.line({P(.0f, 0), P(.45f, h.off(.05f)), P(.86f, 0)}, .056f);
        for (int i = 0; i < 3; i++) for (int e = -1; e <= 1; e += 2) { const float x = .24f + .18f * i; h.line({P(x, 0), P(x + .14f, e * .66f * half(LEAF, x + .14f))}, .056f); }
    }
}

// ---------------------------------------------------------------- a butterfly over a few flowers
void butterfly(Hand& h, uint64_t id, vec2 c, float out, float foot, int halfs, int colored, bool paper) {
    // where it is: hovering; in the drop it flits round, a wing beat each half beat
    vec2 at = c;
    float open = 1.f, lean = .12f;
    if (halfs >= 2) {
        const float t = (halfs - 2) * .42f, big = std::min(1.f, .5f + halfs / 24.f);
        at = c + V(1.15f * std::sin(t) * out, 2.5f * std::sin(t * .7f)) * big;
        lean = .12f + .30f * std::cos(t);
    }
    if (halfs >= 0) open = halfs % 2 ? .42f : 1.08f;
    const uint64_t pose = halfs < 0 ? 0 : 1 + (uint64_t)halfs;
    const float K = 1.02f;
    auto T = [&](vec2 p) { return at + turn(p * K, lean * out); };
    // a wing: its edge, a line inside, spots
    const Pts top{V(.12f, .45f), V(.9f, 1.9f), V(2.3f, 3.05f), V(3.55f, 3.1f), V(3.75f, 2.1f), V(3.1f, .95f), V(1.7f, .25f), V(.15f, .15f)};
    const Pts low{V(.15f, .05f), V(1.5f, -.05f), V(2.55f, -.75f), V(2.6f, -1.85f), V(1.75f, -2.5f), V(.95f, -1.75f), V(.14f, -.35f)};
    for (int s = -1; s <= 1; s += 2)
        for (int w = 0; w < 2; w++) {
            h.begin(mix(id, 10 + (uint64_t)(s + 1) + (uint64_t)w), pose);
            Pts k = w ? low : top;
            for (vec2& v : k) v = T(V((v.x + h.off(.09f)) * open * s, v.y + h.off(.09f) - (1.08f - open) * .25f * v.x));
            const Pts e = spline(k, false, 4);
            auto I = [&](float x, float y) { return T(V(x * open * s, y - (1.08f - open) * .25f * x)); };
            if (colored > 1 + w) {
                const vec2 a = I(0, w ? -.1f : .2f), b = w ? I(2.2f, -2.0f) : I(3.3f, 2.5f);
                const float an = std::atan2(b.y - a.y, b.x - a.x);
                h.rub([&](vec2 q) { return in(e, q); }, a, an, 4.4f, 1.7f, w ? 1 : 0, paper);
            }
            h.line(e);
            if (w == 0) {
                h.line(spline({I(.55f, .62f), I(1.7f, 1.75f), I(2.75f, 2.25f)}, false, 4), .056f);
                h.line(spline({I(.6f, .45f), I(1.7f, 1.1f), I(2.75f, 1.45f)}, false, 4), .056f);
                h.circle(I(3.0f, 2.5f), .27f, .06f);
                h.dot(I(2.55f, 2.62f), .1f); h.dot(I(3.15f, 1.95f), .1f);
            } else {
                h.circle(I(1.75f, -1.35f), .34f, .06f);
                h.dot(I(1.75f, -1.35f), .13f);
                h.line({I(.4f, -.2f), I(.95f, -.62f), I(1.25f, -.95f)}, .056f);
            }
        }
    h.begin(mix(id, 20), pose); // the body
    Pts b;
    for (int i = 0; i <= 16; i++) { const float a = PI / 2 + (TAU + .2f) * i / 16.f; b.push_back(T(V(.17f * std::cos(a) + h.off(.01f), -.35f + 1.05f * std::sin(a)))); }
    if (colored > 0) h.rub([&](vec2 q) { return in(b, q); }, T(V(0, -1.4f)), PI / 2 + lean * out, 2.2f, .2f, 2, paper);
    h.line(b);
    for (int i = 0; i < 3; i++) h.line({T(V(-.15f, -.2f - .28f * i)), T(V(.15f, -.24f - .28f * i))}, .056f);
    h.circle(T(V(0, .87f)), .2f);
    for (int s = -1; s <= 1; s += 2) { h.line(spline({T(V(.06f * s, 1.05f)), T(V(.35f * s, 1.65f)), T(V(.85f * s, 1.95f))}, false, 4), .056f); h.dot(T(V(.9f * s, 1.97f)), .13f); }
    // the way it came, in dashes, a loop in it
    h.begin(mix(id, 30), 0);
    for (int i = 0; i < 17; i++) {
        auto W = [&](float t) { return V(c.x + out * (-1.5f - 1.6f * std::sin(t * 5.4f) * (1 - .3f * t)), c.y - 3.6f - 3.7f * t + 1.1f * std::sin(t * 7.f)); };
        const float t = i / 17.f;
        h.line({W(t), W(t + .032f)}, .056f, PEN, .9f);
    }
    // flowers below
    for (int i = 0; i < 3; i++) {
        const int sway = halfs < 0 ? 2 : (halfs / 2 + i) % 2;
        h.begin(mix(id, 40 + (uint64_t)i), (uint64_t)sway);
        const float x = c.x + (i - 1) * 2.45f + .3f, H = i == 1 ? 2.5f : 3.5f - .5f * i, d = sway == 2 ? .1f : sway ? .5f : -.4f;
        const vec2 t = V(x + d, foot + H);
        const Pts st = spline({V(x + .1f, foot), V(x - .1f, foot + H * .5f), t}, false, 4);
        h.circle(t, .26f);
        for (int j = 0; j < 6; j++) {
            const float a = j * TAU / 6 + .3f + h.off(.09f), L = .98f + h.off(.08f);
            auto P = [&](float u, float y) { return t + turn(V(.24f + (L - .24f) * u, y * .30f), a); };
            if (colored > 3) h.rub([&](vec2 q) { const vec2 l = turn(q - t, -a); const float u = (l.x - .24f) / (L - .24f); return u > 0 && u < 1 && std::fabs(l.y) < .3f * half(ROUND, u); }, t + pol(.24f, a), a, L, .3f, i == 1 ? 0 : 2, paper);
            Pts q;
            for (int m = -6; m <= 6; m++) { const float u = std::cos(PI * .5f * m / 6.f); q.push_back(P(u, (m < 0 ? -1.f : 1.f) * half(ROUND, u))); }
            h.line(q);
        }
        h.hidden = [&](vec2 q) { return len(q - t) < 1.0f; };
        h.line(st);
        h.hidden = nullptr;
        const vec2 m = st[2];
        const float a = i % 2 ? 2.5f : .6f;
        auto P = [&](float u, float y) { return m + turn(V(1.1f * u, y * .27f), a); };
        if (colored > 3) h.rub([&](vec2 q) { const vec2 l = turn(q - m, -a); const float u = l.x / 1.1f; return u > 0 && u < 1 && std::fabs(l.y) < .27f * half(LEAF, u); }, m, a, 1.1f, .3f, 3, paper);
        Pts q;
        for (int j = 0; j <= 12; j++) { const float u = 1 - std::fabs(j - 6) / 6.f; q.push_back(P(u, (j < 6 ? 1.f : -1.f) * half(LEAF, u))); }
        h.line(q);
    }
}

// ---------------------------------------------------------------- a fish among weeds
void fish(Hand& h, uint64_t id, vec2 c, float out, float foot, float top, int halfs, int colored, bool paper) {
    // at rest across the margin; in the drop it swims round, its tail to one side then the other
    auto way = [&](float t) { return c + V(out * 1.75f * std::cos(t), 4.3f * std::sin(t)); };
    const float K = 1.12f;
    float t = -.35f, wag = .25f;
    vec2 at = c;
    float dir = out > 0 ? .10f : PI - .10f;
    if (halfs >= 1) {
        t = -PI / 2 + (halfs - 1) * (.40f + .02f * std::min(halfs / 8, 3));
        at = way(t);
        const vec2 d = way(t + .05f) - way(t - .05f);
        dir = std::atan2(d.y, d.x);
        wag = halfs % 2 ? .85f : -.85f;
    }
    const uint64_t pose = halfs < 1 ? 0 : 1 + (uint64_t)halfs;
    const float up = std::cos(dir) < 0 ? -1.f : 1.f; // (its back on top)
    auto T = [&](float x, float y) { // x from the tail (-) to the nose, bent toward the tail
        const float back = std::max(0.f, .8f - x), b = wag * .055f * back * back;
        return at + turn(V(x, y * up + b) * K, dir);
    };
    h.begin(mix(id, 1), pose);
    auto body = [](float x) { const float u = (x + 2.3f) / 4.9f; return 1.28f * std::pow(std::max(0.f, std::sin(PI * std::pow(clampf(u, 0, 1), 1.12f))), .8f); };
    Pts a, b, all;
    for (int i = 0; i <= 14; i++) { const float x = 2.6f - 5.1f * i / 14.f; a.push_back(T(x, i == 14 ? -.12f : body(x) * (1 + h.off(.015f)))); b.push_back(T(x, i == 14 ? .14f : -body(x) * .92f * (1 + h.off(.015f)))); }
    all = a; all.insert(all.end(), b.rbegin(), b.rend());
    const Pts tail = spline({T(-2.25f, .1f), T(-2.95f, .75f), T(-3.75f, 1.45f), T(-3.55f, .55f), T(-3.35f, .0f), T(-3.6f, -.6f), T(-3.7f, -1.4f), T(-2.9f, -.7f), T(-2.25f, -.12f)}, false, 3);
    const Pts fin = spline({T(1.0f, 1.12f), T(.35f, 1.95f), T(-.7f, 2.05f), T(-.95f, 1.35f), T(-.85f, .95f)}, false, 4);
    const Pts belly = spline({T(.35f, -1.1f), T(-.05f, -1.75f), T(-.75f, -1.8f), T(-.65f, -1.02f)}, false, 4);
    const Pts side = spline({T(.85f, -.12f), T(.25f, -.62f), T(-.35f, -.72f), T(-.15f, -.2f), T(.62f, .1f)}, false, 4);
    if (colored > 0) {
        h.rub([&](vec2 q) { return in(all, q) && len(q - T(2.0f, 0)) > .8f; }, T(1.5f, 0), dir + PI, 4.2f, 1.3f, 0, paper);
        if (colored > 1) h.rub([&](vec2 q) { return in(tail, q); }, T(-2.2f, 0), dir + PI - wag * .3f * up * 0.f, 1.8f, 1.5f, 1, paper);
        if (colored > 1) h.rub([&](vec2 q) { return in(fin, q); }, T(-1.0f, 1.0f), dir + 1.0f * up, 1.7f, 1.3f, 1, paper);
        if (colored > 1) h.rub([&](vec2 q) { return in(belly, q); }, T(-.2f, -1.0f), dir - 1.8f * up, 1.2f, .7f, 1, paper);
    }
    h.line(a); h.line(b); h.line(tail); h.line(fin); h.line(belly); h.line(side, .06f);
    for (int i = 0; i < 3; i++) h.line({T(.45f - .5f * i, 1.28f), T(.15f - .5f * i, 1.72f)}, .056f);
    for (int s = -1; s <= 1; s += 2) h.line({T(-2.55f, .12f * s), T(-3.25f, .62f * s)}, .056f);
    h.line(spline({T(1.45f, .98f), T(1.12f, .2f), T(1.4f, -.82f)}, false, 4)); // the gill
    h.circle(T(1.98f, .30f), .25f); h.dot(T(2.02f, .30f), .15f);
    h.line({T(2.52f, -.22f), T(2.25f, -.32f), T(2.05f, -.24f)}, .06f);
    for (int r = 0; r < 3; r++) for (int i = 0; i < (r == 2 ? 2 : 3); i++) { // a few scales
        const float x = .55f - .72f * r, y = (i - (r == 2 ? .5f : 1.f)) * .62f + (r % 2 ? .0f : .05f);
        Pts q; for (int j = 0; j <= 5; j++) { const float an = PI * .5f + PI * j / 5.f; q.push_back(T(x + .30f * std::cos(an) - .1f, y + .28f * std::sin(an))); }
        if (std::fabs(y) < body(x) * .8f) h.line(q, .056f);
    }
    // bubbles going up, a step a beat
    for (int i = 0; i < 6; i++) {
        const int n = halfs < 0 ? 0 : halfs;
        const float u = std::fmod(.12f + .17f * i + n * .06f, 1.f);
        h.begin(mix(id, 50 + (uint64_t)i), halfs < 0 ? 0 : 1 + (uint64_t)n);
        const vec2 o = V(c.x + out * (3.4f + .5f * std::sin(i * 2.1f + u * 6.f)), foot + 2.f + (top - foot - 3.f) * u);
        const float r = .16f + .07f * (i % 3);
        if (colored > 2) h.rub([&](vec2 q) { return len(q - o) < r; }, o - V(r, 0), 0, 2 * r, r, 2, paper);
        h.circle(o, r, .06f);
    }
    // weeds from the bottom, swaying; two waves on top
    for (int i = 0; i < 4; i++) {
        const int sway = halfs < 0 ? 2 : (halfs / 2 + i) % 2;
        h.begin(mix(id, 60 + (uint64_t)i), (uint64_t)sway);
        const float x = c.x + out * (-3.6f + 2.15f * i + (i == 3 ? .3f : 0.f)), H = 3.1f + 1.3f * std::sin(i * 2.3f + .8f), s = sway == 2 ? .15f : sway ? .5f : -.5f;
        auto M = [&](float u) { return V(x + s * u * u + .20f * std::sin(u * 8.f + i), foot + H * u); };
        if (colored > 2) { // (one stroke up it)
            Pts w;
            for (int j = 0; j <= 7; j++) w.push_back(M(.03f + .11f * j) + V(.05f, 0));
            h.color(w, 3, .30f, paper ? .8f : .7f);
        }
        Pts l, r;
        for (int j = 0; j <= 9; j++) { const float u = j / 9.f; l.push_back(M(u) - V(.34f * (1 - u) + h.off(.02f), 0)); r.push_back(M(1 - u) + V(.34f * u + h.off(.02f), 0)); }
        h.line(l); h.line(r);
        h.line({M(.08f), M(.35f), M(.62f)}, .056f);
    }
    for (int i = 0; i < 2; i++) {
        h.begin(mix(id, 70 + (uint64_t)i), 0);
        Pts q;
        for (int j = 0; j <= 26; j++) q.push_back(V(c.x + out * (-4.3f + .5f * i + j * (.32f - .03f * i)), top - .8f * i + .20f * std::sin(j * .95f + i)));
        h.line(q);
    }
}

// The hit: colour thrown out from the heart, wide strokes, over two drawings; each bar after it, a few short ones round it
void burst(Hand& h, uint64_t id, vec2 o, float R, int quarter, int halfs) {
    const bool hit = quarter < 2, bar = halfs >= 8 && halfs % 8 == 0;
    if (halfs < 0 || (!hit && !bar)) return;
    h.hidden = nullptr;
    h.begin(mix(id, 800), (uint64_t)(quarter < 2 ? quarter : 100 + halfs));
    const int n = hit ? 13 : 16;
    for (int i = 0; i < n; i++) {
        const float a = (i + h.off(.28f)) * TAU / n, l = hit ? h.r.range(.78f, 1.08f) : h.r.range(.95f, 1.1f);
        const float a0 = hit ? (quarter ? .42f : .16f) : 1.02f, a1 = hit ? (quarter ? 1.12f : .62f) * l : 1.18f * l;
        h.color({o + pol(R * a0, a), o + pol(R * a1, a + h.off(.05f))}, i % 4, hit ? h.r.range(.42f, .58f) : .26f, .85f);
    }
}

// what goes with what; each drawing: a flower's rings (0..3), 4 the butterfly, 5 the fish
const int PAIRS[3][2] = {{0, 1}, {4, 2}, {5, 3}};
// four inks each, on paper, on the board
const uint32_t PAL[6][2][4] = {
    {{0xf0639a, 0xfbbb3a, 0x8f6fd0, 0x3fb39a}, {0xf58ab4, 0xf7d071, 0xb49bec, 0x7fd8c0}},
    {{0x2f9fc4, 0xfab43c, 0xf0705a, 0x7bb661}, {0x7cc6e6, 0xf8d078, 0xf6978a, 0xabd98c}},
    {{0xf4694f, 0xfbbf38, 0xf7a0b4, 0x62b06a}, {0xf79383, 0xf8d472, 0xf8bccb, 0x98d596}},
    {{0xfbae2c, 0xf2743c, 0xf0608a, 0xf7cf5a}, {0xf9cc6a, 0xf6a076, 0xf591ae, 0xf8e09a}},
    {{0x4b8fe0, 0xfaa63a, 0xec5f7e, 0x62b56e}, {0x8bb8f2, 0xf8c878, 0xf490a6, 0x9ad89c}},
    {{0xf5813c, 0xf2566a, 0x5cb8dc, 0x55b08a}, {0xf8a878, 0xf5909c, 0x96d6ee, 0x8dd8b4}},
};
} // namespace

int Art::kind(int side) const { return PAIRS[(pair_ + turn_) % 3][side ^ (int)(((seed_ >> 9) + (uint64_t)turn_) & 1)]; }
uint32_t Art::color(int side, int k, bool paper) const { return PAL[kind(side)][paper ? 0 : 1][std::clamp(k, 0, 3)]; }

void Art::reset(uint64_t seed) {
    seed_ = splitmix64(seed ^ 0xA27ull);
    pair_ = (int)(seed_ % 3);
    turn_ = 0;
    progress_ = -1.f;
    begun_ = 0; dropB_ = endB_ = rubB_ = -1;
    rub_ = 0;
    hit_ = ended_ = false;
    pose_ = {};
    now_ = next_ = {};
}
void Art::place(const Room r[2], bool paper) {
    bool same = paper == paper_;
    paper_ = paper;
    for (int s = 0; s < 2; s++) {
        same &= r[s].edge == room_[s].edge && r[s].out == room_[s].out && r[s].y0 == room_[s].y0 && r[s].y1 == room_[s].y1;
        room_[s] = r[s];
    }
    if (!same) now_.sig = next_.sig = 0;
}

Art::Pose Art::poseAt(float b) {
    Pose p;
    p.rest = false;
    p.colored = std::min(12, 1 + (int)(b * 4.f)); // a ring each quarter of a beat
    p.quarter = b < .5f ? (int)(b * 4.f) : 2;
    p.half = (int)(b * 2.f);
    p.bar = p.half / 8;
    return p;
}
uint64_t Art::signature(const Pose& p) const {
    return mix(mix(mix(3 + (uint64_t)(p.half + 1), (uint64_t)p.colored), (uint64_t)p.quarter), mix((uint64_t)turn_ * 2 + p.rest, seed_)) | 1;
}

bool Art::step(double beat, float bpm, float toDrop, float dt) {
    const float spb = 60.f / std::max(40.f, bpm);
    if (beat < begun_) begun_ = std::floor(beat);
    if (hit_) { hit_ = false; dropB_ = beat - .02; endB_ = rubB_ = -1; rub_ = 0; }
    if (ended_) { ended_ = false; if (dropB_ >= 0) endB_ = beat; }
    Pose p, then; // now, and the next one if it is known
    bool known = false;
    int rub = rub_;
    if (dropB_ < 0) {
        const float gone = (float)(beat - begun_) * spb;
        const float t = saturate(toDrop >= 0.f ? gone / std::max(1.f, gone + toDrop) : gone / 70.f);
        progress_ = progress_ < 0.f ? t : std::max(progress_, std::min(t, progress_ + .25f * dt));
        if (toDrop >= 0.f && toDrop < 2.f) { then = poseAt(0.f); known = true; }
    } else {
        progress_ = 2.f; // whatever is missing at once
        const float b = std::max(0.f, (float)(beat - dropB_));
        if (endB_ < 0) {
            p = poseAt(b);
            then = poseAt(b < 3.f ? (std::floor(b * 4.f) + 1.01f) / 4.f : (std::floor(b * 2.f) + 1.01f) / 2.f);
            known = true;
        } else p.colored = 12;
        if (endB_ >= 0 && rubB_ < 0 && beat - endB_ > 28 && (toDrop < 0.f || toDrop > 12.f)) rubB_ = beat;
        if (rubB_ >= 0) {
            rub = 1 + (int)((beat - rubB_) * 2.f); // rubbed out from the top, band after band
            if (rub > 13) { turn_++; rub = 0; begun_ = beat; dropB_ = endB_ = rubB_ = -1; progress_ = 0.f; p = {}; }
        }
    }
    const uint64_t s = signature(p);
    if (s == now_.sig && rub == rub_) {
        // (nothing new to draw: the next pose made ready, one margin at a time)
        if (known && signature(then) != s) {
            if (next_.sig != signature(then)) { next_.sig = signature(then); next_.done = 0; }
            if (next_.done < 2) { build(next_, then, next_.done); next_.done++; }
        }
        return false;
    }
    if (s != now_.sig) {
        if (next_.sig == s) std::swap(now_, next_);
        else { now_.sig = s; now_.done = 0; }
        for (; now_.done < 2; now_.done++) build(now_, p, now_.done);
        next_.sig = 0;
        if (p.half != pose_.half && p.half >= 0 && p.half % 2 == 0) beaten_ = true;
        pose_ = p;
    }
    rub_ = rub;
    if (rub_ > 0) {
        beaten_ = true;
        for (int k = 0; k < 2; k++) {
            const Room& m = room_[k];
            const float cut = m.y1 + 1.f - (m.y1 - m.y0 + 2.f) * rub_ / 12.f;
            std::vector<Line>& l = now_.side[k];
            l.erase(std::remove_if(l.begin(), l.end(), [&](const Line& i) {
                float y = 0;
                for (vec2 q : *i.pts) y += q.y;
                return y / i.pts->size() > cut; }), l.end());
        }
    }
    return true;
}

void Art::build(Sheet& to, const Pose& pose, int side) const {
    std::vector<Line>& out = to.side[side];
    out.clear();
    Hand h{out};
    const Room& m = room_[side];
    const int k = kind(side);
    const uint64_t id = mix(seed_ + (uint64_t)turn_, 77 + (uint64_t)side);
    const float in = m.out > 0 ? 1.f : -1.f, W = std::fabs(m.out), mid = (m.y0 + m.y1) * .5f;
    const vec2 heart = k < 4 ? V(m.edge + m.out * flower(k).at.x, mid + flower(k).at.y) : V(m.edge + m.out * .47f, mid + (k == 4 ? 2.6f : .4f));
    if (k < 4) {
        const Flower& f = flower(k);
        Bloom b{f, heart, std::min(1.f, W / 10.4f), {}, id, {}};
        for (size_t i = 0; i < f.rings.size(); i++) b.st.push_back(stand(f.rings[i], (int)i, pose.half, pose.bar));
        settle(b);
        bloom(h, b, pose.colored, paper_);
        if (f.stem) stem(h, mix(id, 3), b.o, m.y0 + .3f, pose.half < 0 ? -1 : pose.half / 2, pose.colored, paper_);
    } else if (k == 4) butterfly(h, id, heart, in, m.y0 + .4f, pose.half, pose.colored, paper_);
    else fish(h, id, heart, in, m.y0 + .3f, m.y1 - .6f, pose.half, pose.colored, paper_);
    burst(h, mix(id, 9), heart, k < 4 && !flower(k).stem ? 5.6f : 4.4f, pose.quarter, pose.half);
    // (never under the HUD)
    out.erase(std::remove_if(out.begin(), out.end(), [&](const Line& l) {
        return std::any_of(l.pts->begin(), l.pts->end(), [&](vec2 q) { return (q.x - m.edge) * in > W; }); }), out.end());
    const float T = std::max(1.f, h.now);
    for (Line& l : out) { l.t0 /= T; l.dur /= T; }
}

} // namespace notepad_art
