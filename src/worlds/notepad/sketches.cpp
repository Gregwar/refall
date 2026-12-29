// NOTEPAD's free place on an upright screen: a player's small sketches (see sketches.hpp).
#include "universes/notepad/sketches.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace notepad_sketches {

using Poly = std::vector<vec2>;

// =====================================================================================================
// The hand
// =====================================================================================================

namespace {
vec2 V(float x, float y) { return vec2{x, y}; }
vec2 operator+(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
vec2 operator-(vec2 a, vec2 b) { return {a.x - b.x, a.y - b.y}; }
vec2 operator*(vec2 a, float k) { return {a.x * k, a.y * k}; }
float len(vec2 a) { return std::hypot(a.x, a.y); }
vec2 unit(vec2 a) { const float l = len(a); return l > 1e-6f ? a * (1.f / l) : V(0.f, 0.f); }
uint64_t mixk(uint64_t a, uint64_t b) { return splitmix64(a ^ (b * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull)); }

enum SketchKind { S_HOLE, S_CROSSED, S_FALL, S_SOLID, S_FIT, S_PENCIL, S_HELD };

struct Pens { uint32_t ink, red, grey; int tool, red_tool; float w; }; // (red for the marks, all the rest in the pen)
const Pens PAPER{0x1b2030, 0xec3a3a, 0x5a5b62, T_PEN, T_MARKER, 0.062f}, BOARD{0xeeefe8, 0xf79494, 0xa4aba5, T_CHALK, T_CHALK, 0.074f};
} // namespace

// What the player draws besides the pieces: lines of his pen, each with its own drift, drawn from a beat at the hand's pace.
struct Hand {
    std::vector<Elem>& out;
    const Pens& P;
    uint32_t id = 0;
    int k = 0;
    Rng r{1};
    float at = -1e6f, pace = 0.f; // (the beat it starts on, board units a beat; 0: at once)
    float ghost = 0.32f;
    Hand(std::vector<Elem>& o, const Pens& p) : out(o), P(p) {}
    void begin(uint32_t thing, float t0 = -1e6f, float speed = 0.f, float left = 0.32f) {
        id = thing;
        k = 0;
        r = Rng(mixk(thing, 0x1E55));
        at = t0;
        pace = speed;
        ghost = left;
    }
    Elem& add(int kind, float length) {
        out.emplace_back();
        Elem& e = out.back();
        e.id = id * 64u + (uint32_t)std::min(k++, 63);
        e.kind = kind;
        e.t0 = at;
        e.dur = pace > 0.f ? std::max(0.03f, length / pace) : 0.f;
        e.residue = ghost;
        at += e.dur;
        return e;
    }
    void line(Poly p, uint32_t col = 0, float w = 1.f, float a = 1.f, int tool = -1, float drift = 1.f) {
        if (p.size() < 2) return;
        if (p.size() == 2) p = {p[0], p[0] + (p[1] - p[0]) * 0.34f, p[0] + (p[1] - p[0]) * 0.67f, p[1]};
        const float f = r.range(0.5f, 0.9f), g = r.range(1.4f, 2.4f), u = r.range(0.f, TAU), v = r.range(0.f, TAU);
        float acc = 0.f;
        for (size_t i = 0; i < p.size(); i++) {
            if (i) acc += len(p[i] - p[i - 1]);
            p[i] = p[i] + V(0.7f * std::sin(acc * f + u) + 0.3f * std::sin(acc * g + v), 0.7f * std::sin(acc * f + v) + 0.3f * std::sin(acc * g + u)) * (0.030f * drift);
        }
        Elem& e = add(E_LINE, acc);
        e.pts = std::move(p);
        e.col = col ? col : P.ink;
        e.tool = tool < 0 ? P.tool : tool;
        e.width = P.w * w;
        e.alpha = a;
        e.press = 0.7f;
    }
    void strokes(std::vector<vec2> s, uint32_t col, float w, float a) {
        if (s.size() < 2) return;
        float l = 0.f;
        for (size_t i = 0; i + 1 < s.size(); i += 2) l += len(s[i + 1] - s[i]) * 0.3f;
        Elem& e = add(E_SEGS, l);
        e.pts = std::move(s);
        e.col = col;
        e.tool = P.tool;
        e.width = P.w * w;
        e.alpha = a;
    }
    void text(vec2 c, const std::string& t, uint32_t col, float size, float a = 1.f) {
        Elem& e = add(E_TEXT, 0.f);
        e.pts = {c};
        e.text = t;
        e.col = col;
        e.width = size;
        e.alpha = a;
    }
    // an arrow along a curve, its head in two strokes
    void arrow(const Poly& p, uint32_t col, float w, int tool, float head) {
        line(p, col, w, 1.f, tool);
        const vec2 e = p.back(), d = unit(e - p[p.size() > 3 ? p.size() - 3 : 0]);
        for (float s : {1.f, -1.f}) {
            const float a = 2.55f * s;
            line({e, e + V(d.x * std::cos(a) - d.y * std::sin(a), d.x * std::sin(a) + d.y * std::cos(a)) * head}, col, w, 1.f, tool, 0.4f);
        }
    }
    void dashes(vec2 a, vec2 b, uint32_t col, float w, float al) {
        std::vector<vec2> s;
        const float l = len(b - a);
        const vec2 d = unit(b - a);
        for (float t = 0.f; t < l - 0.1f; t += 0.46f) { s.push_back(a + d * t); s.push_back(a + d * std::min(l, t + 0.27f)); }
        strokes(s, col, w, al);
    }
    Poly ring(vec2 c, float rx, float ry, float turns, float a0) {
        Poly p;
        const int n = std::max(8, (int)(turns * 20.f));
        for (int i = 0; i <= n; i++) {
            const float u = (float)i / n * turns, a = a0 - u * TAU, q = 1.f + 0.07f * u + 0.04f * std::sin(2.f * a + c.x);
            p.push_back(c + V(rx * q * std::cos(a), ry * q * std::sin(a)));
        }
        return p;
    }
    // A piece's hatching, across all of it: one way (`way`).
    void hatched(uint32_t thing, const Laid& l, int way, float t0 = -1e6f, float speed = 0.f) {
        static const float WAY[4] = {-0.80f, 0.06f, 1.50f, 0.80f};
        const float c = l.scale, small = c < 0.9f ? 1.55f : 1.f;
        {
            const float an = WAY[way & 3], gap = 0.21f * small;
            const vec2 d = V(std::cos(an), std::sin(an)), n = V(-d.y, d.x);
            begin(thing, t0, speed, 0.24f * (P.tool == T_CHALK ? 0.5f : 1.f)); // (chalk dust shows more)
            std::vector<vec2> s;
            float lo = 1e9f, hi = -1e9f;
            for (int i = 0; i < l.n; i++)
                for (int k = 0; k < 4; k++) {
                    const vec2 q = V(l.cells[i][0] + (k & 1 ? 0.5f : -0.5f), -l.cells[i][1] + (k & 2 ? 0.5f : -0.5f));
                    lo = std::min(lo, q.x * n.x + q.y * n.y);
                    hi = std::max(hi, q.x * n.x + q.y * n.y);
                }
            for (float u = lo + 0.4f * gap; u < hi; u += gap) {
                std::vector<std::pair<float, float>> in; // the stretches of this line inside its cells
                for (int i = 0; i < l.n; i++) {
                    const float qx = (float)l.cells[i][0], qy = -(float)l.cells[i][1];
                    float a = -1e9f, b = 1e9f;
                    for (int k = 0; k < 2; k++) {
                        const float dd = k ? d.y : d.x, pp = u * (k ? n.y : n.x) - (k ? qy : qx);
                        if (std::fabs(dd) < 1e-5f) { if (std::fabs(pp) > 0.5f) b = -1e9f; continue; }
                        const float e0 = (-0.5f - pp) / dd, e1 = (0.5f - pp) / dd;
                        a = std::max(a, std::min(e0, e1));
                        b = std::min(b, std::max(e0, e1));
                    }
                    if (b - a > 0.02f) in.push_back({a, b});
                }
                std::sort(in.begin(), in.end());
                for (size_t i = 0; i < in.size();) {
                    const float a = in[i].first;
                    float b = in[i++].second;
                    while (i < in.size() && in[i].first < b + 0.03f) b = std::max(b, in[i++].second);
                    if (b - a < 0.16f) continue;
                    const float off = r.range(-0.015f, 0.015f);
                    vec2 p = l.origin + (n * (u + off) + d * (a + r.range(0.03f, 0.11f))) * c, q = l.origin + (n * (u - off) + d * (b - r.range(0.03f, 0.11f))) * c;
                    if (s.size() & 2) std::swap(p, q);
                    s.push_back(p);
                    s.push_back(q);
                }
            }
            strokes(std::move(s), P.ink, 0.7f, 0.75f);
        }
    }
    // a piece of a stack: hatched row by row, gone round where it ends (`filled`, over the cells x0 .. x1, y0 .. y1; o: the
    // corner of the cell (0, 0), rows downward)
    template <class F> void stack(uint32_t thing, F filled, int x0, int x1, int y0, int y1, vec2 o, float c, float t0, float speed) {
        for (int y = y0; y <= y1; y++) {
            std::vector<vec2> s;
            uint32_t mask = 0;
            for (int x = x0; x <= x1; x++) if (filled(x, y)) mask |= 1u << (x - x0);
            if (!mask) continue;
            begin(thing + (uint32_t)(y - y0), t0 + 0.05f * (float)(y1 - y), speed);
            for (int x = x0; x <= x1;) {
                if (!filled(x, y)) { x++; continue; }
                int e = x;
                while (e <= x1 && filled(e, y)) e++;
                const float a = (float)x, b = (float)e;
                for (float u = a - 0.86f; u < b; u += 0.42f) { // (up to the right, back and forth, never quite to the edges)
                    const float v0 = std::max(0.f, a - u), v1 = std::min(1.f, b - u);
                    if (v1 - v0 < 0.12f) continue;
                    vec2 p = o + V((u + v0 + r.range(-0.03f, 0.05f)) * c, -((float)y + 1.f - v0 - 0.05f) * c), q = o + V((u + v1 + r.range(-0.05f, 0.03f)) * c, -((float)y + 1.f - v1 + 0.05f) * c);
                    if (s.size() & 2) std::swap(p, q);
                    s.push_back(p);
                    s.push_back(q);
                }
                x = e;
            }
            strokes(std::move(s), P.grey, 0.62f, 0.62f);
        }
        // its edge, one long line at a time
        begin(thing + 40u, t0, speed);
        auto f = [&](int x, int y) { return x >= x0 && x <= x1 && y >= y0 && y <= y1 && filled(x, y); };
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                if (f(x, y) == (y > y0 && f(x, y - 1))) continue;
                if (x > x0 && f(x - 1, y) != (y > y0 && f(x - 1, y - 1)) && f(x - 1, y) == f(x, y)) continue;
                int e = x;
                while (e <= x1 && f(e, y) != (y > y0 && f(e, y - 1)) && f(e, y) == f(x, y)) e++;
                line({o + V((float)x * c - r.range(0.f, 0.10f), -(float)y * c), o + V((float)e * c + r.range(0.f, 0.10f), -(float)y * c)}, 0, 1.f, 1.f, -1, 0.8f);
            }
        for (int x = x0 + 1; x <= x1; x++)
            for (int y = y0; y <= y1; y++) {
                if (f(x, y) == f(x - 1, y) || (y > y0 && f(x, y - 1) != f(x - 1, y - 1) && f(x, y - 1) == f(x, y))) continue;
                int e = y;
                while (e <= y1 && f(x, e) != f(x - 1, e) && f(x, e) == f(x, y)) e++;
                line({o + V((float)x * c, -(float)y * c + r.range(0.f, 0.10f)), o + V((float)x * c, -(float)e * c - r.range(0.f, 0.08f))}, 0, 1.f, 1.f, -1, 0.8f);
            }
    }
};

namespace {
Laid laid(uint64_t key, const Game& g, const Piece& p, vec2 origin, float scale) {
    Laid l;
    l.key = key;
    l.type = p.type;
    l.n = 4;
    g.pieceCells(p, l.cells);
    l.origin = origin;
    l.scale = scale;
    return l;
}
} // namespace

// =====================================================================================================
// The margins
// =====================================================================================================

void Study::reset(uint64_t seed) {
    rng_ = Rng(mixk(seed, 0x57DD));
    sketches_.clear();
    next_ = -1e9;
    heldType_ = lastKind_ = -1;
}

bool Study::step(double beat, int stage) {
    uint64_t s = 1;
    auto h = [&](int64_t v) { s = (s ^ (uint64_t)v) * 1099511628211ull; };
    draw(beat, stage);
    for (const Sketch& k : sketches_) { h(k.id); h(std::min(20, (int)std::floor((beat - k.born) * 2.0))); }
    last_ = beat;
    const bool changed = s != sig_;
    sig_ = s;
    return changed;
}

// Another sketch now and then, in the place of the last one.
void Study::draw(double beat, int stage) {
    if (next_ < -1e8 || beat < last_ - 1.0 || beat > next_ + 32.0) next_ = std::ceil(beat / 4.0) * 4.0 - 4.0;
    if (beat < next_) return;
    next_ = std::floor(beat / 4.0) * 4.0 + (stage == 0 ? 8.0 : 4.0);
    if (!sketches_.empty()) {
        if (beat - sketches_.front().born < 14.0) return;
        sketches_.clear();
    }
    Sketch s;
    if (heldType_ >= 0) { s.kind = S_HELD; s.a = heldType_; heldType_ = -1; }
    else {
        do s.kind = rng_.irange(0, S_HELD - 1);
        while (s.kind == lastKind_);
        static const int LIKED[6] = {T, L, S, J, Z, I};
        s.a = LIKED[rng_.irange(0, s.kind == S_PENCIL ? 4 : 5)];
    }
    lastKind_ = s.kind;
    s.b = rng_.irange(0, 3);
    s.born = beat;
    s.id = serial_++;
    sketches_.push_back(s);
}

void Study::build(bool paper, double beat, std::vector<Elem>& out, std::vector<Laid>& pieces) const {
    out.clear();
    pieces.clear();
    Hand h(out, paper ? PAPER : BOARD);
    for (const Sketch& s : sketches_) sketch(h, pieces, s, beat);
    // (what doesn't move keeps its key)
    for (Elem& e : out) {
        uint64_t s = 1469598103934665603ull;
        auto add = [&](uint64_t v) { s = (s ^ v) * 1099511628211ull; };
        add(e.col);
        for (const vec2& q : e.pts) { add((uint64_t)(int64_t)std::lround(q.x * 200.f)); add((uint64_t)(int64_t)std::lround(q.y * 200.f)); }
        for (char ch : e.text) add((uint64_t)(unsigned char)ch);
        e.pose = (uint32_t)(s ^ (s >> 32));
    }
}

// A sketch in the margin: a stroke at a time, over its first two or three beats.
void Study::sketch(Hand& h, std::vector<Laid>& pieces, const Sketch& s, double beat) const {
    const Game g;
    const Pens& P = h.P;
    const float c = 0.5f, age = (float)(beat - s.born), t0 = (float)s.born;
    const vec2 q = V(0.5f * (room_.x0 + room_.x1), 0.5f * (room_.y0 + room_.y1));
    const uint32_t id = 4000000u + s.id * 128u;
    const uint64_t key = mixk(0x5CE7C4ull, s.id);
    // a piece whose cells' box is centred on `at`, on the page's squares
    auto put = [&](int k, int type, int rot, vec2 at, float born, bool bare, float scale) {
        if (age < born) return Laid{};
        Piece z{type, rot, 0, 0};
        Laid l = laid(mixk(key, (uint64_t)k), g, z, V(0.f, 0.f), scale);
        int x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (const auto& e : l.cells) { x0 = std::min(x0, e[0]); x1 = std::max(x1, e[0]); y0 = std::min(y0, e[1]); y1 = std::max(y1, e[1]); }
        const vec2 a = V(0.5f * (x0 + x1), -0.5f * (y0 + y1)) * scale;
        l.origin = V((std::round((at.x - a.x) / scale - 0.5f) + 0.5f) * scale, (std::round((at.y - a.y) / scale - 0.5f) + 0.5f) * scale);
        l.bold = bare ? 1.f : 1.5f;
        pieces.push_back(l);
        if (!bare) h.hatched(id + 80u + (uint32_t)k * 4u, l, k + (s.kind == S_FIT ? 1 : 0), t0 + born + 0.8f, 9.f); // (its outline, then its shade)
        return l;
    };
    auto stackOf = [&](std::initializer_list<const char*> rows, vec2 at, float born) {
        std::vector<const char*> r(rows);
        const int w = (int)std::strlen(r[0]), n = (int)r.size();
        const vec2 o = V(std::round((at.x - 0.5f * w * c) / c) * c, std::round((at.y + 0.5f * n * c) / c) * c);
        h.stack(id + 32u, [&](int x, int y) { return r[(size_t)y][x] == '#'; }, 0, w - 1, 0, n - 1, o, c, t0 + born, 9.f);
        return o;
    };
    switch (s.kind) {
    case S_FIT: { // two that make a block
        const int type = s.b & 1 ? J : L;
        const Laid a = put(0, type, 0, q + V(-0.5f, -0.5f) * c, 0.f, false, c);
        if (age < 2.f) break;
        Piece z{type, 2, 0, 0};
        Laid l = laid(mixk(key, 1u), g, z, a.origin, c);
        // (J: the other over it, a column to the right; L: to the left)
        const int dx = type == J ? 1 : -1;
        const bool in = age >= 7.f;
        for (auto& e : l.cells) { e[0] += dx; e[1] -= in ? 1 : 3; }
        l.bold = 1.5f;
        pieces.push_back(l);
        h.hatched(id + 84u, l, 2, t0 + 2.8f, 9.f);
        if (!in) {
            h.begin(id + 1u, t0 + 3.f, 5.f);
            const vec2 u = l.origin + V((float)dx + 1.f, 0.55f) * c;
            h.arrow({u + V(-0.8f, 0.4f) * c, u + V(-0.9f, -0.2f) * c, u + V(-0.8f, -0.8f) * c}, P.red, 2.4f, P.red_tool, 0.4f * c);
        } else {
            h.begin(id + 2u, t0 + 7.5f, 5.f);
            h.line({q + V(2.2f, 0.f) * c, q + V(2.6f, -0.5f) * c, q + V(3.6f, 1.f) * c}, P.red, 2.f, 0.9f, P.red_tool);
        }
        break;
    }
    case S_HOLE: { // the thing not to do
        static const int X[4] = {1, 2, 3, 2};
        const int x = X[s.b];
        std::string r1 = "#####", r0 = "####.";
        r1[(size_t)x] = '.';
        const vec2 o = stackOf({r0.c_str(), r1.c_str(), "#####"}, q, 0.f);
        h.begin(id + 1u, t0 + 2.4f, 7.f);
        const vec2 e = o + V(x + 0.5f, -1.5f) * c;
        h.line(h.ring(e, 0.85f * c, 0.80f * c, 1.3f, 0.8f), P.red, 2.f, 0.9f, P.red_tool);
        h.begin(id + 2u, t0 + 3.6f, 0.f);
        if (age > 3.6f) h.text(o + V(6.f, -0.8f) * c, "?", P.red, 1.3f * c);
        break;
    }
    case S_SOLID: { // in perspective
        Piece z{s.a, s.b & 1 ? 1 : 0, 0, 0};
        int e[4][2];
        g.pieceCells(z, e);
        auto in = [&](int x, int y) { for (const auto& k : e) if (k[0] == x && k[1] == y) return true; return false; };
        const vec2 o = V(std::round(q.x - 1.5f * c), std::round(q.y + 1.5f * c)), d = V(0.42f, 0.36f) * c;
        auto at = [&](int x, int y) { return o + V((float)x, -(float)y) * c; };
        h.begin(id + 1u, t0, 6.f);
        for (const auto& k : e) { // the front
            const int x = k[0], y = k[1];
            if (!in(x, y - 1)) h.line({at(x, y), at(x + 1, y)});
            if (!in(x, y + 1)) h.line({at(x, y + 1), at(x + 1, y + 1)});
            if (!in(x - 1, y)) h.line({at(x, y), at(x, y + 1)});
            if (!in(x + 1, y)) h.line({at(x + 1, y), at(x + 1, y + 1)});
        }
        for (const auto& k : e) { // the top and the side, going back
            const int x = k[0], y = k[1];
            if (!in(x, y - 1)) {
                h.line({at(x, y), at(x, y) + d}, 0, 0.8f);
                if (!in(x + 1, y - 1)) h.line({at(x, y) + d, at(x + 1, y) + d}, 0, 0.8f);
                if (!in(x + 1, y)) h.line({at(x + 1, y), at(x + 1, y) + d}, 0, 0.8f);
            }
            if (!in(x + 1, y)) {
                if (!in(x + 1, y - 1)) h.line({at(x + 1, y) + d, at(x + 1, y + 1) + d}, 0, 0.8f);
                if (!in(x + 1, y + 1) && !in(x, y + 1)) h.line({at(x + 1, y + 1), at(x + 1, y + 1) + d}, 0, 0.8f);
                std::vector<vec2> f; // its shade
                for (float u = 0.15f; u < 1.f; u += 0.19f) { f.push_back(at(x + 1, y) + V(0.02f, -u * c)); f.push_back(at(x + 1, y) + d + V(-0.02f, -u * c)); }
                h.strokes(f, P.grey, 0.7f, 0.85f);
            }
        }
        break;
    }
    case S_FALL: { // where it will go: over a bit of stack, dotted down to its place
        static const char* const ROWS[4][2] = {{"##.##", "#####"}, {"#..##", "#####"}, {"##..#", "#####"}, {"#...#", "#####"}};
        static const int WHAT[4][3] = {{T, 2, 1}, {S, 0, 1}, {O, 0, 2}, {J, 0, 1}}; // (a piece, its turn, its first column)
        const int v = s.b & 3;
        const vec2 o = stackOf({ROWS[v][0], ROWS[v][1]}, q + V(0.f, -2.5f) * c, 0.f);
        Piece z{WHAT[v][0], WHAT[v][1], 0, 0};
        Laid l = laid(mixk(key, 0u), g, z, V(0.f, 0.f), c);
        int x0 = 9, y1 = -9;
        for (const auto& e : l.cells) { x0 = std::min(x0, e[0]); y1 = std::max(y1, e[1]); }
        Laid d = l;
        d.key = mixk(key, 1u);
        d.dashed = true;
        // (down as far as the bit of stack lets it)
        int down = -9;
        for (int y = -6; y < 3; y++) {
            bool ok = true;
            for (const auto& e : l.cells) {
                const int cx = e[0] - x0 + WHAT[v][2], cy = e[1] - y1 + y;
                ok = ok && !(cy >= 2 || (cy >= 0 && cx >= 0 && cx < 5 && ROWS[v][cy][cx] == '#'));
            }
            if (!ok) break;
            down = y;
        }
        const auto at = [&](int rows) { return o + V((WHAT[v][2] - x0 + 0.5f) * c, -(rows - y1 + 0.5f) * c); };
        d.origin = at(down);
        l.origin = at(down - 3);
        l.bold = 1.5f;
        if (age >= 1.5f) { pieces.push_back(l); h.hatched(id + 80u, l, 0, t0 + 2.3f, 9.f); }
        if (age >= 4.f) pieces.push_back(d);
        h.begin(id + 1u, t0 + 3.2f, 6.f);
        const float ax = o.x + (WHAT[v][2] + 1.f) * c;
        h.dashes(V(ax, o.y + (3.f - down - 1.1f) * c), V(ax, o.y - (down - 1.2f) * c), P.ink, 1.1f, 0.9f);
        break;
    }
    case S_PENCIL: { // only its construction
        const Laid l = put(0, s.a, s.b, q, 0.6f, true, c);
        h.begin(id + 1u, t0, 9.f);
        for (int k = 0; k < 4; k++) {
            const float u = -1.5f + k;
            if (l.n) {
                const vec2 e = l.origin + V(1.f, -1.f) * c;
                h.line({e + V(u, 2.1f) * c, e + V(u + 0.02f, -2.1f) * c}, P.grey, 0.6f, 0.5f);
                h.line({e + V(-2.1f, u) * c, e + V(2.1f, u - 0.02f) * c}, P.grey, 0.6f, 0.5f);
            }
        }
        break;
    }
    case S_CROSSED: { // tried, no good
        const vec2 o = stackOf({"#...#", "##.##"}, q + V(0.f, -1.f) * c, 0.f);
        if (age >= 1.8f) {
            Laid l;
            l.key = mixk(key, 1u);
            l.type = O;
            l.n = 4;
            l.origin = o + V(0.5f, -0.5f) * c;
            l.scale = c;
            const int e[4][2] = {{1, -1}, {2, -1}, {1, 0}, {2, 0}};
            std::memcpy(l.cells, e, sizeof(e));
            l.bold = 1.5f;
            pieces.push_back(l);
            h.hatched(id + 84u, l, 0, t0 + 2.6f, 9.f);
        }
        h.begin(id + 1u, t0 + 4.f, 9.f);
        h.line({o + V(-0.3f, 1.4f) * c, o + V(5.3f, -2.3f) * c}, P.red, 2.f, 0.9f, P.red_tool);
        h.line({o + V(5.2f, 1.5f) * c, o + V(-0.2f, -2.2f) * c}, P.red, 2.f, 0.9f, P.red_tool);
        break;
    }
    default: { // the piece put aside just now
        h.begin(id + 1u, t0, 12.f);
        h.line({q + V(-2.5f, 1.6f) * c, q + V(2.4f, 1.65f) * c, q + V(2.45f, -1.6f) * c, q + V(-2.45f, -1.55f) * c, q + V(-2.5f, 1.75f) * c}, 0, 1.f);
        put(0, s.a, 0, q, 1.f, false, c);
        h.begin(id + 2u, t0 + 2.5f, 0.f);
        if (age > 2.5f) h.text(q + V(0.f, 2.3f) * c, "for later", P.grey, 0.75f * c);
        break;
    }
    }
}

} // namespace notepad_sketches
