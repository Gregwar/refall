// NOTEPAD's margins: a player's sketches and lessons (see lessons.hpp).
#include "universes/notepad/lessons.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace notepad_lessons {

using Poly = std::vector<vec2>;

const std::vector<Lesson>& lessons() {
    static const std::vector<Lesson> L = {
        {"T-SPIN DOUBLE", SPIN, {"####......", "###...####", "####.#####"}, "T", {"cD|c"}, 1, 7, 8, 2},
        {"QUAD", QUAD, {"###....#..", "#########.", "#########.", "#########.", "#########."}, "I", {"crrrrH"}, 3, 7, 9, 4},
        {"T-SPIN TRIPLE", SPIN, {"####......", "###.......", "###.######", "###..#####", "###.######"}, "T", {"rDl|c"}, 1, 7, 9, 3},
        {"WALL KICK", KICK, {"...#######", "#.########"}, "T", {"cllllD|cD"}, 0, 7, 8, 2},
        {"HOLD", HOLD, {"#......##.", "###...####", "#########."}, "SJ", {"h", "H"}, 1, 7, 8, 1},
        {"S-SPIN", SPIN, {".....#####", "###.######", "###..#####", "####.#####"}, "S", {"D|a"}, 1, 7, 8, 3},
        {"DIG", DIG, {"##...#####", "#####.####"}, "JT", {"lH", "ccrH"}, 1, 7, 8, 2},
        {"T-SPIN SINGLE", SPIN, {"####......", "###...###.", "####.#####"}, "T", {"cD|c"}, 3, 7, 8, 1},
        {"SLIDE UNDER", TUCK, {"####......", "###...####", "###...####"}, "OI", {"D|l", "cH"}, 1, 7, 8, 2},
        {"COMBO", COMBO, {"####....##", "####...###", "####...###", "####...###", "####...###"}, "JOL", {"rH", "rH", "ccrH"}, 2, 7, 10, 4},
        {"L-SPIN", SPIN, {"###.......", "##........", "###.######", "###.######", "###..#####"}, "L", {"Dl|c"}, 1, 7, 9, 3},
        {"KEEP IT FLAT", FLAT, {"#.......#.", "##.#.##.#.", "#######.#.", "#######.#."}, "TLI", {"ccllH", "ccrH", "crrH"}, 0, 9, 9, 0},
        {"EMPTY WELL", EMPTY, {"###.....##", "###..#.###"}, "OT", {"lH", "ccrrH"}, 2, 7, 8, 2},
    };
    return L;
}

// =====================================================================================================
// The game plays them
// =====================================================================================================

namespace {
const char NAMES[] = "IOTSZJL";
int typeOf(char c) { return (int)(std::strchr(NAMES, c) - NAMES); }
constexpr int W = Game::W, H = Game::H;
signed char& at(Board& b, int x, int y) { return b[(size_t)(y * W + x)]; }
signed char at(const Board& b, int x, int y) { return x < 0 || x >= W || y >= H ? (signed char)7 : y < 0 ? (signed char)-1 : b[(size_t)(y * W + x)]; }
bool fits(const Game& g, const Board& b, const Piece& p) {
    int c[4][2];
    g.pieceCells(p, c);
    for (const auto& q : c) if (at(b, q[0], q[1]) >= 0) return false;
    return true;
}
} // namespace

Played play(const Lesson& l) {
    Played r;
    auto wrong = [&](const std::string& why) { r.wrong = why; return r; };
    const int n = (int)std::strlen(l.pieces);
    // the first deal that brings these pieces in this order (the bags are the game's: no order it would not deal)
    Game g;
    uint64_t seed = 1;
    for (;; seed++) {
        if (seed > 200000) return wrong("no deal brings " + std::string(l.pieces));
        g.reset(seed);
        bool ok = true;
        for (int i = 0; i < n && ok; i++) ok = g.next(i) == typeOf(l.pieces[i]);
        if (ok) break;
    }
    std::vector<GameEvent::CellInfo> cells;
    const int rows = (int)l.stack.size();
    for (int i = 0; i < rows; i++)
        for (int x = 0; x < W; x++) if (l.stack[(size_t)i][x] == '#') cells.push_back({x, H - rows + i, 0});
    g.lay(cells);
    const int32_t stack = g.cell(cells[0].x, cells[0].y).piece;
    auto copy = [&](Board& b, std::vector<int>* ids) {
        b.assign((size_t)(W * H), -1);
        if (ids) ids->assign((size_t)(W * H), -1);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const Cell& c = g.cell(x, y);
                if (c.type < 0) continue;
                at(b, x, y) = c.piece == stack ? (signed char)7 : c.type;
                if (ids) (*ids)[(size_t)(y * W + x)] = c.piece == stack ? -1 : c.piece - stack - 1;
            }
    };
    auto wait = [&]() { for (int i = 0; i < 100 && !g.hasPiece(); i++) g.update(0.02f); return g.hasPiece(); };
    int held = -1;
    for (size_t k = 0; k < l.keys.size(); k++) {
        if (!wait()) return wrong("no piece came");
        const std::string keys = l.keys[k];
        if (keys == "h") {
            held = g.piece().type;
            g.hold();
            if (g.holdType() != held || !g.holdUsed()) return wrong("the hold was refused");
            continue;
        }
        Play p;
        p.type = g.piece().type;
        p.held = held;
        held = -1;
        copy(p.before, nullptr);
        bool fell = false;
        for (char c : keys) {
            const Piece was = g.piece();
            bool ok = true;
            switch (c) {
            case 'l': ok = g.move(-1); p.turnedLast = false; break;
            case 'r': ok = g.move(1); p.turnedLast = false; break;
            case 'c': case 'a': {
                ok = g.rotate(c == 'c' ? 1 : -1);
                p.turnedLast = true;
                if (p.moved) {
                    p.turn = c == 'c' ? 1 : -1;
                    p.kick[0] = g.piece().x - was.x;
                    p.kick[1] = g.piece().y - was.y;
                }
                break;
            }
            case 'D': case 'H':
                if (!fell) p.high = was;
                if (c == 'D') { while (g.softDrop()) {} }
                else {
                    p.end = was;
                    p.end.y = g.ghostY();
                }
                if (!fell) { p.landed = c == 'D' ? g.piece() : p.end; fell = true; }
                break;
            case '|': p.moved = true; p.start = was; break;
            default: return wrong("an unknown key");
            }
            if (!ok) return wrong(std::string("'") + c + "' refused in " + keys);
        }
        if (keys.back() != 'H') {
            p.end = g.piece();
            if (g.ghostY() != p.end.y) return wrong("it is not resting at the end of " + keys);
        }
        if (!p.moved) p.start = p.end;
        // the rows it fills
        Board b = p.before;
        int c[4][2];
        g.pieceCells(p.end, c);
        for (const auto& q : c) at(b, q[0], q[1]) = (signed char)p.type;
        for (int y = 0; y < H; y++) {
            bool f = true;
            for (int x = 0; x < W && f; x++) f = at(b, x, y) >= 0;
            if (f) p.full.push_back(y);
        }
        g.events().clear();
        g.hardDrop(); // laid (it rests already, but for an 'H')
        int lines = 0;
        for (const GameEvent& e : g.events()) if (e.type == GameEvent::Clear) lines = e.count;
        if (lines != (int)p.full.size()) return wrong("the game clears other rows");
        p.combo = g.combo();
        copy(p.after, &p.ids);
        r.plays.push_back(std::move(p));
    }
    return r;
}

std::string check(const Lesson& l, const Played& r) {
    if (!r.wrong.empty()) return r.wrong;
    Game g;
    int lines = 0;
    for (const Play& p : r.plays) lines += (int)p.full.size();
    if (lines != l.lines) return "it clears " + std::to_string(lines) + " rows, not " + std::to_string(l.lines);
    for (const char* row : l.stack) if (!std::strchr(row, '.')) return "a full row in its stack";
    const Play &a = r.plays.front(), &z = r.plays.back();
    // straight down from the top it does not get there
    auto dropped = [&](const Play& p) {
        Piece q = p.end;
        for (q.y = 0; q.y < p.end.y; q.y++) if (!fits(g, p.before, q)) return false;
        return true;
    };
    for (const Play& p : r.plays) { // all of it in the part shown
        int c[4][2];
        for (const Piece* q : {&p.landed, &p.start, &p.end}) {
            g.pieceCells(*q, c);
            for (const auto& e : c) if (e[0] < l.x || e[0] >= l.x + l.w || e[1] < H - l.h) return "it leaves the part of the well shown";
        }
    }
    switch (l.kind) {
    case SPIN: case KICK: {
        if (!a.moved || a.turn == 0) return "no turn";
        if (l.kind == SPIN && !a.turnedLast) return "the turn is not the last thing it does";
        if (l.kind == SPIN && dropped(a)) return "it could simply be dropped there";
        for (const auto& d : {std::pair<int, int>{-1, 0}, {1, 0}, {0, -1}, {0, 1}}) {
            Piece q = a.end;
            q.x += d.first;
            q.y += d.second;
            if (l.kind == SPIN && fits(g, a.before, q)) return "it is not locked in";
        }
        if (a.type == T && l.kind == SPIN) { // three of the four corners round its middle filled
            int n = 0;
            for (int dx : {0, 2}) for (int dy : {0, 2}) n += at(a.before, a.end.x + dx, a.end.y + dy) >= 0;
            if (n < 3) return "fewer than three corners";
        }
        if (l.kind == KICK) {
            Piece q = a.start; // turned where it is, it would be through the wall
            q.rot = (q.rot + (a.turn > 0 ? 1 : 3)) % 4;
            int c[4][2], out = 0;
            g.pieceCells(q, c);
            for (const auto& e : c) out += e[0] < 0 || e[0] >= W;
            if (!out || a.kick[0] == 0) return "no kick off the wall";
        }
        break;
    }
    case TUCK: if (!a.moved || a.turn || dropped(a)) return "nothing slides under"; break;
    case QUAD: if (z.full.size() != 4) return "not four rows"; break;
    case HOLD: if (a.held < 0) return "nothing held"; break;
    case COMBO: for (size_t i = 0; i < r.plays.size(); i++) if (r.plays[i].combo != (int)i) return "the combo breaks"; break;
    case EMPTY: for (signed char c : z.after) if (c >= 0) return "the well is not empty"; break;
    case FLAT: case DIG: {
        auto tops = [&](const Board& b, bool& hole) {
            std::vector<int> t;
            hole = false;
            for (int x = 0; x < W; x++) {
                int y = 0;
                while (y < H && at(b, x, y) < 0) y++;
                t.push_back(y);
                for (; y < H; y++) hole |= at(b, x, y) < 0;
            }
            return t;
        };
        bool h0, h1;
        tops(a.before, h0);
        const std::vector<int> t = tops(z.after, h1);
        if (h1) return "it leaves a hole";
        if (l.kind == DIG && !h0) return "no hole to dig to";
        if (l.kind == FLAT) for (int x = 1; x < l.w; x++) if (t[(size_t)x] != t[0]) return "it is not flat";
        break;
    }
    }
    return "";
}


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

enum Phase { ALOFT, PRE, HINT, FINAL, STRUCK, AFTER, WRONG, SWAP };
enum SketchKind { S_TURNS, S_HOLE, S_CROSSED, S_FALL, S_SOLID, S_FIT, S_PENCIL, S_HELD, S_COUNT };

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
    // A piece's hatching, across all of it: one way (its own in a lesson: `way`), the piece that moves twice over and close.
    void hatched(uint32_t thing, const Laid& l, int way, bool moves, float t0 = -1e6f, float speed = 0.f) {
        static const float WAY[4] = {-0.80f, 0.06f, 1.50f, 0.80f};
        const float c = l.scale, small = c < 0.9f ? 1.55f : 1.f;
        for (int pass = 0; pass < (moves ? 2 : 1); pass++) {
            const float an = WAY[way & 3] + (pass ? 1.05f : 0.f), gap = (moves ? 0.135f : 0.21f) * small;
            const vec2 d = V(std::cos(an), std::sin(an)), n = V(-d.y, d.x);
            begin(thing + (uint32_t)pass, t0, speed, (moves ? 0.16f : 0.24f) * (P.tool == T_CHALK ? 0.5f : 1.f)); // (chalk dust shows more)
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
            strokes(std::move(s), P.ink, moves ? 0.95f : 0.7f, moves ? 0.95f : 0.75f);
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
// a turn's arrow over the top of something, round c
Poly over(vec2 c, float rad, int way) {
    Poly p;
    for (int i = 0; i <= 12; i++) {
        const float a = (way > 0 ? 200.f - 215.f * i / 12.f : -20.f + 215.f * i / 12.f) * PI / 180.f;
        p.push_back(c + V(std::cos(a), std::sin(a)) * rad);
    }
    return p;
}
} // namespace

// =====================================================================================================
// The margins
// =====================================================================================================

Study::Study() {
    for (const Lesson& l : lessons()) {
        Ready r;
        r.p = play(l);
        const int n = (int)r.p.plays.size();
        auto shot = [&](float at, int k, int phase) { r.shots.push_back({at, k, phase}); };
        const Play& a = r.p.plays[0];
        auto rows = [&](int k) { return !r.p.plays[(size_t)k].full.empty(); };
        if (l.kind == HOLD) { shot(0.f, 0, WRONG); shot(1.f, 0, SWAP); shot(2.f, 0, FINAL); shot(2.7f, 0, STRUCK); shot(3.2f, 0, AFTER); }
        else if (n == 1 && a.moved) { shot(0.f, 0, PRE); shot(1.f, 0, HINT); shot(2.f, 0, FINAL); shot(2.7f, 0, STRUCK); shot(3.2f, 0, AFTER); shot(3.7f, 0, ALOFT); }
        else if (n == 1) { shot(0.f, 0, FINAL); shot(1.f, 0, STRUCK); shot(1.8f, 0, AFTER); shot(2.5f, 0, ALOFT); }
        else if (n == 2) {
            shot(0.f, 0, a.moved ? PRE : FINAL);
            if (a.moved) { shot(0.5f, 0, HINT); shot(1.f, 0, FINAL); }
            else if (rows(0)) { shot(0.6f, 0, STRUCK); shot(1.f, 0, AFTER); }
            shot(1.5f, 1, ALOFT); shot(2.f, 1, FINAL); shot(2.7f, 1, STRUCK); shot(3.2f, 1, AFTER); shot(3.7f, 0, ALOFT);
        } else {
            for (int k = 0; k < n; k++) {
                shot((float)k, k, FINAL);
                if (rows(k)) { shot(k + 0.35f, k, STRUCK); shot(k + 0.6f, k, AFTER); }
                if (k + 1 < n) shot(k + 0.75f, k + 1, ALOFT);
            }
            shot(3.6f, 0, ALOFT);
        }
        ready_.push_back(std::move(r));
    }
    reset(1);
}

void Study::reset(uint64_t seed) {
    rng_ = Rng(mixk(seed, 0x57DD));
    deck_.clear();
    for (int i = 0; i < (int)ready_.size(); i++) deck_.push_back(i);
    // (the first two always the ones it is all about; the rest as the song deals them)
    for (size_t i = deck_.size(); i > 3; i--) std::swap(deck_[i - 1], deck_[2 + (size_t)(rng_.next() % (i - 2))]);
    dealt_ = 0;
    teach_ = false;
    end_ = -1;
    sketches_.clear();
    next_ = -1e9;
    tally_ = 0;
    heldType_ = lastKind_ = -1;
}

void Study::place(const Rect r[2], bool solo) {
    r_[0] = r[0];
    r_[1] = r[1];
    solo_ = solo;
}

int Study::nth(int side, int block) const {
    const int p = dealt_ + block, n = (int)deck_.size();
    return deck_[(size_t)((solo_ ? p : 2 * p + side) % n)];
}

void Study::drop(double beat) {
    if (teach_) dealt_ += std::max(1, (int)std::floor((beat - drop0_) / 8.0));
    teach_ = turned_ = true;
    drop0_ = beat;
    end_ = -1;
    sketches_.clear();
}
void Study::end(double beat) { if (teach_ && end_ < 0) end_ = beat; }

int Study::shotAt(int lesson, float b) const {
    const std::vector<Shot>& s = ready_[(size_t)lesson].shots;
    int i = 0;
    while (i + 1 < (int)s.size() && s[(size_t)i + 1].at <= b + 1e-3f) i++;
    return i;
}

bool Study::step(double beat, int stage) {
    uint64_t s = 1;
    auto h = [&](int64_t v) { s = (s ^ (uint64_t)v) * 1099511628211ull; };
    if (teach_) {
        if (beat < drop0_ - 0.5 || beat > last_ + 8.0) { drop0_ = std::floor(beat); turned_ = true; } // (a seek)
        if (end_ >= 0 && beat > end_ + 6.0) {
            dealt_ += std::max(1, (int)std::ceil((end_ - drop0_) / 8.0));
            teach_ = false;
            turned_ = true;
            end_ = -1;
            next_ = beat + 2.0;
        }
    }
    if (teach_) {
        const double b = (end_ >= 0 ? end_ : beat) - drop0_;
        const int block = std::max(0, (int)std::floor(b / 8.0));
        const float c = (float)std::fmod(std::max(b, 0.0), 4.0);
        if (end_ < 0 && block != (int)std::floor(std::max(0.0, last_ - drop0_) / 8.0)) turned_ = true;
        h(block);
        for (int k = 0; k < 2; k++) h(shotAt(nth(k, block), c));
        h((int)(std::floor(b / 4.0)));
        h(end_ >= 0 ? 100 + (int)std::floor((beat - end_) * 2.0) : 0);
    } else {
        draw(beat, stage);
        for (const Sketch& k : sketches_) { h(k.id); h(std::min(20, (int)std::floor((beat - k.born) * 2.0))); }
        h(tally_);
    }
    last_ = beat;
    const bool changed = s != sig_;
    sig_ = s;
    return changed;
}

// Another sketch now and then, a bar or two apart, where there is room, else where the oldest is.
void Study::draw(double beat, int stage) {
    if (next_ < -1e8 || beat < last_ - 1.0 || beat > next_ + 32.0) next_ = std::ceil(beat / 4.0) * 4.0 - 4.0;
    if (beat < next_) return;
    next_ = std::floor(beat / 4.0) * 4.0 + (stage == 0 ? 8.0 : 4.0);
    const int slots = solo_ ? 1 : 6;
    Sketch s;
    int free[6], n = 0;
    for (int i = 0; i < slots; i++) {
        bool taken = false;
        for (const Sketch& k : sketches_) taken |= k.side * 3 + k.slot == (solo_ ? 3 : i);
        if (!taken) free[n++] = solo_ ? 3 : i;
    }
    if (n > (solo_ ? 0 : 1)) { // (one place always left empty)
        // on the other side than the last one
        int pick = free[rng_.irange(0, n - 1)];
        for (int t = 0; t < 6 && !sketches_.empty() && pick / 3 == sketches_.back().side; t++) pick = free[rng_.irange(0, n - 1)];
        s.side = pick / 3;
        s.slot = pick % 3;
    } else {
        s.side = sketches_.front().side;
        s.slot = sketches_.front().slot;
        if (beat - sketches_.front().born < 14.0) return;
        sketches_.erase(sketches_.begin());
    }
    if (heldType_ >= 0 && (solo_ || (s.side == 0 ? s.slot < 2 : s.slot == 0))) { s.kind = S_HELD; s.a = heldType_; heldType_ = -1; }
    else {
        auto shown = [&](int kind) { for (const Sketch& k : sketches_) if (k.kind == kind) return true; return false; };
        // (beside HOLD and NEXT nothing that is a piece on its own: a stack, a try, the turns of one)
        const bool beside = !solo_ && (s.side == 0 ? s.slot == 2 : s.slot >= 1);
        const int kinds = beside ? S_SOLID : S_HELD;
        for (int t = 0; t < 30; t++) {
            s.kind = rng_.irange(0, kinds - 1);
            if (!shown(s.kind) && s.kind != lastKind_ && !(s.kind == S_TURNS && (solo_ || (s.side == 0 && s.slot == 2)))) break; // (no room for that under the title)
        }
        static const int LIKED[6] = {T, L, S, J, Z, I};
        s.a = LIKED[rng_.irange(0, s.kind == S_TURNS || s.kind == S_PENCIL ? 4 : 5)];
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
    if (teach_) {
        const double b = std::max(0.0, (end_ >= 0 ? end_ : beat) - drop0_);
        const int block = (int)std::floor(b / 8.0);
        for (int k = solo_ ? 1 : 0; k < 2; k++) lesson(h, pieces, k, nth(k, block), (dealt_ + block) * 2 + k, (float)(b - 8.0 * block), beat);
    } else
        for (const Sketch& s : sketches_) sketch(h, pieces, s, beat);
    // the rows cleared so far, ticked in a corner, five by five
    if (!solo_ && tally_ > 0) {
        const int n = (tally_ - 1) % 30 + 1;
        const vec2 o = V(r_[1].x1 - 5.6f, r_[1].y0 + 0.15f);
        for (int i = 0; i < n; i++) {
            const float x = (float)(i / 5) * 0.95f;
            h.begin(900000u + (uint32_t)(tally_ - 1) / 30u * 64u + (uint32_t)i, -1e6f, 0.f, 0.25f);
            if (i % 5 == 4) h.line({o + V(x - 0.12f, 0.12f), o + V(x + 0.68f, 0.58f)}, h.P.grey, 1.f);
            else h.line({o + V(x + 0.17f * (i % 5), 0.68f), o + V(x + 0.17f * (i % 5) - 0.03f, 0.02f)}, h.P.grey, 1.f, 1.f, -1, 0.5f);
        }
    }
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

// A lesson `b` beats in: its small well on the page's squares, the piece where it has got to, what the pen says of it.
void Study::lesson(Hand& h, std::vector<Laid>& pieces, int side, int index, int instance, float b, double beat) const {
    const Lesson& L = lessons()[(size_t)index];
    const Ready& R = ready_[(size_t)index];
    const Game g;
    const Rect& m = r_[side];
    const Pens& P = h.P;
    const float c = solo_ ? 0.5f : 1.f; // (a cell is a printed square, or a quarter of one)
    const float tl = (float)beat - (end_ >= 0 ? (float)(beat - end_) : 0.f) - b; // the beat it began on
    const float x0 = std::round((0.5f * (m.x0 + m.x1) - 0.5f * L.w * c) / c) * c;
    const float y0 = solo_ ? std::ceil(m.y0 / c + 0.4f) * c : std::round(0.5f * (m.y0 + m.y1) - 0.5f * L.h - 0.6f);
    const vec2 o = V(x0 - L.x * c, y0 + H * c); // the corner of the cell (0, 0)
    auto mid = [&](float x, float y) { return o + V((x + 0.5f) * c, -(y + 0.5f) * c); };
    const vec2 cell0 = mid(0.f, 0.f);
    const uint32_t id = 100000u + (uint32_t)instance * 1024u;
    const uint64_t key = mixk(0x1E550Aull, (uint64_t)instance);
    const float cycle = std::fmod(b, 4.f);
    const int round = (int)(b / 4.f);
    Shot s = R.shots[(size_t)shotAt(index, cycle)];
    const bool over = end_ >= 0;
    const int last = (int)R.p.plays.size() - 1;
    if (over) s = {0.f, last, FINAL};
    const Play& p = R.p.plays[(size_t)s.play];
    const float ts = tl + 4.f * round + s.at; // the beat this drawing began on
    const int hy = H - L.h;

    // ---- the well: its floor, its walls where they are, torn off elsewhere
    h.begin(id, tl, 60.f, 0.30f);
    const vec2 bl = V(x0, y0), br = V(x0 + L.w * c, y0);
    const float top = (float)L.h * c;
    h.line({bl + V(-0.15f, 0.f), br + V(0.15f, 0.02f)}, 0, 1.4f);
    if (!over && cycle < 0.45f) { // (each bar's first beat: the ground gone over, hard)
        h.begin(id + 6u + (uint32_t)round, tl + 4.f * round, 60.f, 0.25f);
        h.line({bl + V(-0.45f, -0.07f), br + V(0.45f, -0.05f)}, 0, solo_ ? 2.f : 3.2f, 1.f, -1, 1.4f);
        h.line({br + V(0.35f, -0.16f), bl + V(-0.35f, -0.15f)}, 0, solo_ ? 1.2f : 2.f, 1.f, -1, 1.4f);
    }
    h.begin(id + 8u, tl, 60.f, 0.30f);
    for (int q = 0; q < 2; q++) {
        const vec2 e = q ? br : bl;
        if (q ? L.x + L.w == W : L.x == 0) h.line({e + V(0.f, -0.12f), e + V(q ? 0.04f : -0.04f, top + 0.2f)}, 0, 1.25f);
        else { // (the page's own zigzag for what goes on)
            Poly z;
            for (int i = 0; i <= 2 * L.h; i++) z.push_back(e + V((i & 1 ? 0.14f : -0.10f) * c, top * i / (2.f * L.h)));
            h.line(z, P.grey, 0.8f, 0.75f, -1, 0.5f);
        }
    }
    // ---- its name, underlined
    const float ny = y0 + top + (solo_ ? 0.42f : 1.05f), nx = 0.5f * (bl.x + br.x), size = solo_ ? 0.52f : 1.25f;
    h.begin(id + 1u, tl, 0.f, 0.35f);
    h.text(V(nx, ny), L.name, P.ink, size);
    h.begin(id + 2u, tl + 0.1f, 30.f, 0.35f);
    const float hw = 0.25f * size * (float)std::strlen(L.name);
    h.line({V(nx - hw, ny - 0.62f * size), V(nx + hw, ny - 0.55f * size)}, P.red, solo_ ? 1.4f : 2.6f, 1.f, P.red_tool);

    // ---- the stack, the pieces of the lesson laid already
    const Board& bd = s.phase == AFTER ? p.after : p.before;
    h.stack(id + 64u, [&](int x, int y) { return at(bd, x, y) == 7; }, L.x, L.x + L.w - 1, hy, H - 1, o, c, tl - 0.12f, 200.f);
    const std::vector<int>* ids = s.phase == AFTER ? &p.ids : s.play > 0 ? &R.p.plays[(size_t)s.play - 1].ids : nullptr;
    if (ids)
        for (int k = 0; k <= last; k++) {
            Laid l;
            l.key = mixk(key, (uint64_t)k);
            l.origin = cell0;
            l.scale = c;
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++)
                    if ((*ids)[(size_t)(y * W + x)] == k && l.n < 4) { l.cells[l.n][0] = x; l.cells[l.n++][1] = y; l.type = at(bd, x, y); }
            if (!l.n) continue;
            l.bold = 1.5f;
            pieces.push_back(l);
            h.hatched(id + 300u + (uint32_t)k * 4u, l, k, false);
        }
    // ---- the piece
    auto show = [&](const Piece& q, bool dashed) {
        Laid l = laid(mixk(key, (uint64_t)s.play + (dashed ? 100u : 0u)), g, q, cell0, c);
        l.dashed = dashed;
        l.bold = 2.5f;
        pieces.push_back(l);
        if (!dashed) h.hatched(id + 320u + (uint32_t)s.play * 4u, l, s.play, true);
    };
    auto centre = [&](const Piece& q) {
        int e[4][2];
        g.pieceCells(q, e);
        vec2 a = V(0.f, 0.f);
        for (const auto& z : e) a = a + mid((float)z[0], (float)z[1]) * 0.25f;
        return a;
    };
    auto lifted = [&](Piece q) { // up in the part of the well shown
        int e[4][2];
        g.pieceCells(q, e);
        int t = H;
        for (const auto& z : e) t = std::min(t, z[1]);
        q.y += hy - t;
        return q;
    };
    auto fall = [&](const Piece& from, const Piece& to, bool hit) {
        const vec2 a = centre(from), z = centre(to);
        h.begin(id + 200u + (uint32_t)s.play, ts, 0.f, 0.22f);
        if (len(a - z) > 1.6f * c) h.dashes(a + V(0.f, -0.8f * c), V(a.x, z.y + 1.0f * c), P.grey, 0.9f, 0.85f);
        if (!hit) return;
        // slammed: the lines of its fall, the shock where it lands
        int e[4][2], x0i = W, x1i = -1, y1i = 0, y0i = H;
        g.pieceCells(to, e);
        for (const auto& q : e) { x0i = std::min(x0i, e[0][0]); x0i = std::min(x0i, q[0]); x1i = std::max(x1i, q[0]); y1i = std::max(y1i, q[1]); y0i = std::min(y0i, q[1]); }
        h.begin(id + 210u + (uint32_t)(round * 4 + s.play), ts, 0.f, 0.12f);
        const float l = cycle - s.at < 0.5f ? 1.f : 0.f;
        if (l <= 0.f || over) return;
        const float wd = (float)(x1i - x0i + 1);
        for (int k = 0; k < 5; k++) { // (the pen thrown down after it)
            const float x = x0i + wd * (0.06f + 0.22f * k);
            h.line({o + V(x * c, -(y0i - 0.25f - 0.25f * (k & 1)) * c), o + V((x + 0.03f) * c, -(y0i - 2.6f + 0.55f * (k & 1)) * c)}, P.ink, k & 1 ? 1.2f : 2.f, 0.95f);
        }
        for (int q : {-1, 1}) { // (from the ground beside it, wherever that is)
            const int x = q < 0 ? x0i - 1 : x1i + 1;
            if (x < 0 || x >= W) continue;
            int y = std::max(0, y0i - 1);
            while (y < H && at(p.before, x, y) < 0) y++;
            if (y > y1i + 1) y = y1i + 1;
            for (int k = 0; k < 4; k++) {
                const float a2 = 0.12f + 0.40f * k;
                const vec2 f = o + V((q < 0 ? x0i - 0.12f : x1i + 1.12f) * c, -((float)y - 0.08f) * c), d = V(q * std::cos(a2), std::sin(a2)) * c;
                h.line({f + d * 0.25f, f + d * (k & 1 ? 1.05f : 1.6f)}, P.red, solo_ ? 1.9f : 3.f, 1.f, P.red_tool, 0.4f);
            }
        }
    };
    switch (s.phase) {
    case ALOFT:
        if (last > 0) { h.begin(id + 280u + (uint32_t)s.play, ts, 0.f, 0.25f); h.text(centre(lifted(p.high)) + V(-2.3f, 0.f) * c, std::to_string(s.play + 1), P.ink, 1.3f * c); }
        show(lifted(p.high), false); show(p.moved ? p.landed : p.end, true); fall(lifted(p.high), p.moved ? p.landed : p.end, false); break;
    case WRONG: { // the piece that has come does not fit: it would leave a hole
        Piece q{typeOf(L.pieces[0]), 0, 3, 1};
        while (true) { Piece d = q; d.y++; if (!fits(g, p.before, d)) break; q = d; }
        Laid up = laid(mixk(key, 50u), g, lifted(q), cell0, c);
        up.bold = 2.5f;
        pieces.push_back(up);
        h.hatched(id + 340u, up, 3, true);
        Laid d = laid(mixk(key, 150u), g, q, cell0, c);
        d.dashed = true;
        pieces.push_back(d);
        fall(lifted(q), q, false);
        const vec2 e = centre(q);
        h.begin(id + 220u, ts + 0.3f, 14.f, 0.3f);
        h.line({e + V(-1.5f, 1.1f) * c, e + V(1.5f, -1.1f) * c}, P.red, 3.2f, 0.95f, P.red_tool);
        h.line({e + V(1.5f, 1.15f) * c, e + V(-1.45f, -1.15f) * c}, P.red, 3.2f, 0.95f, P.red_tool);
        break;
    }
    case SWAP: show(lifted(p.high), false); show(p.end, true); fall(lifted(p.high), p.end, false); break;
    case PRE: case HINT:
        show(p.start, false);
        show(p.end, true);
        fall(lifted(p.high), p.landed, s.phase == PRE);
        if (p.landed.x != p.start.x && s.phase == PRE) { // slid along first
            const vec2 a = centre(p.landed), z = centre(p.start), u = V(0.f, 1.35f * c);
            h.begin(id + 221u, tl + 4.f * round + 0.35f, 10.f, 0.25f);
            h.arrow({a + u - (z - a) * 0.35f, (a + z) * 0.5f + u * 1.2f, z + u + (z - a) * 0.25f}, P.ink, 2.f, P.tool, 0.4f * c);
        }
        if (s.phase == HINT) {
            h.begin(id + 222u, ts, 24.f, 0.3f);
            if (p.turn) h.arrow(notepad_lessons::over(centre(p.start), 1.95f * c, p.turn), P.red, solo_ ? 2.f : 3.4f, P.red_tool, 0.7f * c);
            else {
                const vec2 a = centre(p.start), z = centre(p.end), u = V(0.f, 1.5f * c);
                h.arrow({a + u, (a + z) * 0.5f + u, z + u + V((z.x - a.x) * 0.4f, 0.f)}, P.red, 3.4f, P.red_tool, 0.65f * c);
            }
            if (L.kind == KICK) { // the wall it is pushed off
                h.begin(id + 223u, ts, 24.f, 0.3f);
                const vec2 a = centre(p.start);
                for (int k = -1; k <= 1; k++) h.line({V(x0 - 0.1f, a.y + 0.55f * k * c), V(x0 - 0.9f * c, a.y + 0.95f * k * c)}, P.red, 2.6f, 1.f, P.red_tool, 0.4f);
            }
        }
        break;
    case FINAL: case STRUCK: {
        show(p.end, false);
        const bool slam = !p.moved;
        if (slam) fall(lifted(p.high), p.end, true);
        else if (s.phase == FINAL && !over) { // in: the strokes round it
            const vec2 e = centre(p.end);
            h.begin(id + 224u + (uint32_t)round, ts, 0.f, 0.14f);
            for (int k = 0; k < 7; k++) {
                const float a = (15.f + 25.f * k) * PI / 180.f;
                const vec2 d = V(std::cos(a), std::sin(a)) * c;
                h.line({e + d * 2.05f, e + d * (k & 1 ? 2.6f : 3.1f)}, P.red, solo_ ? 1.8f : 2.8f, 1.f, P.red_tool, 0.4f);
            }
        }
        if (s.phase == STRUCK || over)
            for (size_t k = 0; k < p.full.size(); k++) {
                h.begin(id + 230u + (uint32_t)(s.play * 8) + (uint32_t)k, over ? tl : ts + 0.06f * k, 60.f, 0.32f);
                Poly z;
                const float y = (float)p.full[k];
                for (int i = 0; i <= 14; i++) z.push_back(o + V((L.x - 0.3f + (L.w + 0.6f) * i / 14.f) * c, -(y + 0.5f + (i & 1 ? 0.13f : -0.13f)) * c));
                h.line(z, P.red, solo_ ? 1.8f : 3.2f, 1.f, P.red_tool, 0.8f);
            }
        if (L.kind == COMBO && p.combo > 0) { // (as the game counts it: from the second)
            h.begin(id + 260u + (uint32_t)s.play, ts, 0.f, 0.3f); h.text(o + V((L.x + L.w + 0.75f) * c, -(p.full[0] + 0.5f) * c), std::to_string(p.combo), P.red, 1.9f * c); }
        break;
    }
    case AFTER:
        if (L.kind == EMPTY && s.play == last) { // nothing left: it shines
            h.begin(id + 270u, ts, 0.f, 0.25f);
            const vec2 e = V(nx, y0 + 0.5f * c);
            for (int k = 0; k < 11; k++) {
                const float a = (4.f + 17.2f * k) * PI / 180.f;
                const vec2 d = V(std::cos(a), std::sin(a)) * c;
                h.line({e + d * 1.2f, e + d * (k & 1 ? 2.3f : 3.6f)}, k & 1 ? P.ink : P.red, k & 1 ? 2.f : 3.2f, 1.f, k & 1 ? P.tool : P.red_tool, 0.5f);
            }
        }
        if (L.kind == COMBO && s.play == last) { // what the game says of it
            h.begin(id + 272u, ts, 0.f, 0.3f);
            h.text(V(nx, y0 + 0.5f * top), "COMBO " + std::to_string(p.combo), P.red, 1.7f * c);
        }
        if (L.kind == QUAD) {
            h.begin(id + 273u, ts, 0.f, 0.3f);
            h.text(V(nx - 0.6f * c, y0 + 0.5f * top), "x4", P.red, 2.2f * c);
        }
        break;
    default: break;
    }
    // the hole to dig to, circled while it is covered
    if (L.kind == DIG && s.play == 0 && s.phase != AFTER)
        for (int x = L.x; x < L.x + L.w; x++)
            if (at(p.before, x, H - 1) < 0) {
                h.begin(id + 271u, tl + 0.2f, 20.f, 0.3f);
                h.line(h.ring(mid((float)x, H - 1.f), 0.78f * c, 0.72f * c, 1.2f, 1.2f), P.red, 2.8f, 1.f, P.red_tool);
            }

    // ---- under it, small: what it is made of
    if (!solo_) {
        const float q = 0.5f, y = y0 - 1.9f;
        auto small = [&](int k, Piece z, float x, bool bare, int way = 0) {
            z.x = z.y = 0;
            Laid l = laid(mixk(key, 300u + (uint64_t)k), g, z, V(0.f, 0.f), q);
            vec2 a = V(0.f, 0.f);
            for (const auto& e : l.cells) a = a + V((float)e[0], -(float)e[1]) * (0.25f * q);
            l.origin = V(std::round((x - a.x) * 2.f) * 0.5f + 0.25f, std::round((y - a.y) * 2.f) * 0.5f + 0.25f);
            l.bold = bare ? 1.f : 1.7f;
            pieces.push_back(l);
            if (!bare) h.hatched(id + 360u + (uint32_t)k * 4u, l, way, false);
        };
        if (p.turn) {
            small(0, p.start, nx - 2.1f, true);
            Poly a;
            h.begin(id + 3u, tl + 0.25f, 20.f, 0.3f);
            for (int i = 0; i <= 8; i++) a.push_back(V(nx - 0.85f + 1.6f * i / 8.f, y + 0.55f * std::sin(PI * i / 8.f)));
            h.arrow(a, P.red, 2.4f, P.red_tool, 0.4f);
            small(1, p.end, nx + 2.1f, false);
        } else if (L.kind == HOLD) {
            Piece z;
            z.type = typeOf(L.pieces[0]);
            h.begin(id + 3u, tl + 0.25f, 20.f, 0.3f);
            h.line({V(nx - 3.1f, y + 0.85f), V(nx - 1.1f, y + 0.88f), V(nx - 1.12f, y - 0.8f), V(nx - 3.05f, y - 0.78f), V(nx - 3.1f, y + 0.95f)}, 0, 1.f);
            h.arrow({V(nx - 0.6f, y + 0.25f), V(nx, y + 0.42f), V(nx + 0.7f, y + 0.25f)}, P.red, 2.2f, P.red_tool, 0.35f);
            h.arrow({V(nx + 0.7f, y - 0.25f), V(nx, y - 0.42f), V(nx - 0.6f, y - 0.25f)}, P.red, 2.2f, P.red_tool, 0.35f);
            if (s.phase != WRONG) small(0, z, nx - 2.1f, false, 3);
            small(1, p.end, nx + 2.1f, false);
        } else if (last > 0)
            for (int k = 0; k <= last; k++) {
                const float x = nx + 0.35f + (k - 0.5f * last) * 3.f;
                small(k, R.p.plays[(size_t)k].end, x + 0.2f, false, k);
                h.begin(id + 380u + (uint32_t)k, tl, 0.f, 0.3f);
                h.text(V(x - 1.1f, y + 0.1f), std::to_string(k + 1), P.ink, 1.3f);
            }
    }
    // ---- learned: ringed, ticked
    if (over) {
        const float te = (float)end_ + 0.25f;
        h.begin(id + 4u, te, 26.f, 0.35f);
        h.line(h.ring(V(nx, ny - 0.02f), std::min(hw + 0.75f * size, (m.x1 + 0.35f - nx) / 1.1f), 0.80f * size, 1.15f, 2.2f), P.red, solo_ ? 1.8f : 3.f, 1.f, P.red_tool);
        const vec2 v = V(br.x - 0.2f * c, y0 + top - 1.4f * c);
        h.begin(id + 5u, te + 1.1f, 14.f, 0.35f);
        h.line({v + V(-1.3f, 0.1f) * c, v + V(-0.75f, -0.55f) * c, v + V(0.55f, 1.25f) * c}, P.red, solo_ ? 2.4f : 4.2f, 1.f, P.red_tool, 0.7f);
    }
}

// A sketch in the margin: a stroke at a time, over its first two or three beats.
void Study::sketch(Hand& h, std::vector<Laid>& pieces, const Sketch& s, double beat) const {
    const Game g;
    const Rect& m = r_[s.side];
    const Pens& P = h.P;
    const float c = solo_ ? 0.5f : 1.f, age = (float)(beat - s.born), t0 = (float)s.born;
    const float slotH = solo_ ? m.y1 - m.y0 : (m.y1 - m.y0 - 1.2f) / 3.f;
    const vec2 q = V(0.5f * (m.x0 + m.x1) + (solo_ ? 0.f : s.kind == S_TURNS ? (s.side ? 0.6f : -0.6f) : (s.side ? 1.f : -1.f) * (s.slot % 2 ? 1.2f : 0.7f)), // (away from the HUD's columns)
                      solo_ ? m.y0 + 0.5f * slotH : m.y0 + 1.2f + (s.slot + 0.5f) * slotH);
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
        if (!bare) h.hatched(id + 80u + (uint32_t)k * 4u, l, k + (s.kind == S_FIT ? 1 : 0), false, t0 + born + 0.8f, 9.f); // (its outline, then its shade)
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
    case S_TURNS: { // round and round: its four rotations
        static const float AT[4][2] = {{-1.f, 1.f}, {1.f, 1.f}, {1.f, -1.f}, {-1.f, -1.f}};
        for (int k = 0; k < 4; k++) put(k, s.a, k, q + V(AT[k][0] * 2.0f, AT[k][1] * 1.75f), 0.5f * k, k != s.b, 1.f);
        h.begin(id + 1u, t0 + 0.3f, 5.f);
        h.arrow({q + V(-0.8f, 2.75f), q + V(-0.3f, 3.05f), q + V(0.3f, 3.05f), q + V(0.8f, 2.75f)}, P.red, 2.4f, P.red_tool, 0.45f);
        h.begin(id + 2u, t0 + 0.9f, 5.f);
        h.arrow({q + V(3.5f, 0.85f), q + V(3.75f, 0.3f), q + V(3.75f, -0.3f), q + V(3.5f, -0.85f)}, P.red, 2.4f, P.red_tool, 0.45f);
        h.begin(id + 3u, t0 + 1.5f, 5.f);
        h.arrow({q + V(0.8f, -2.75f), q + V(0.3f, -3.05f), q + V(-0.3f, -3.05f), q + V(-0.8f, -2.75f)}, P.red, 2.4f, P.red_tool, 0.45f);
        break;
    }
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
        h.hatched(id + 84u, l, 2, false, t0 + 2.8f, 9.f);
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
        if (age > 3.6f) h.text(o + V(s.side && !solo_ ? -1.f : 6.f, -0.8f) * c, "?", P.red, 1.3f * c);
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
        if (age >= 1.5f) { pieces.push_back(l); h.hatched(id + 80u, l, 0, false, t0 + 2.3f, 9.f); }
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
            h.hatched(id + 84u, l, 0, false, t0 + 2.6f, 9.f);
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

} // namespace notepad_lessons
