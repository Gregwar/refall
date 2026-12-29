#include "freemodes.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

#include "campaign.hpp"

namespace freemodes {

const char* name(int mode) {
    static const char* N[FREE_MODE_COUNT] = {"JOURNEY", "40 LINES", "GARBAGE", "NONSTOP"};
    return N[std::clamp(mode, 0, (int)FREE_MODE_COUNT - 1)];
}

const char* about(int mode) {
    static const char* N[FREE_MODE_COUNT] = {"A NEW WORLD FOR EACH SONG", "AGAINST THE CLOCK", "CLEAN THE WELL", "ONE WORLD, NO BREAK"};
    return N[std::clamp(mode, 0, (int)FREE_MODE_COUNT - 1)];
}

bool parse(const std::string& s, int* mode) {
    std::string t;
    for (char c : s) t += (char)std::tolower((unsigned char)c);
    if (t == "journey" || t == "continuous") *mode = FREE_JOURNEY; // (continuous: its former name)
    else if (t == "nonstop") *mode = FREE_NONSTOP;
    else if (t == "40" || t == "40lines" || t == "40-lines" || t == "40 lines") *mode = FREE_FORTY;
    else if (t == "garbage") *mode = FREE_GARBAGE;
    else return false;
    return true;
}

std::string clock(int64_t h) {
    char b[40];
    std::snprintf(b, sizeof(b), "%d:%02d.%02d", (int)(h / 6000), (int)(h / 100 % 60), (int)(h % 100));
    return b;
}

// ---- the garbage

namespace {
struct Shape { int type; int cells[4][2]; }; // a piece as it may lie, from its first cell in reading order

const std::vector<Shape>& shapes() {
    static const std::vector<Shape> list = [] {
        std::vector<Shape> v;
        const Game g;
        for (int t = 0; t < PIECE_COUNT; t++)
            for (int r = 0; r < (t == O ? 1 : t == I || t == S || t == Z ? 2 : 4); r++) {
                int c[4][2];
                g.pieceCells(Piece{t, r, 0, 0}, c);
                std::vector<std::pair<int, int>> q; // (row, column)
                for (const auto& e : c) q.push_back({e[1], e[0]});
                std::sort(q.begin(), q.end());
                Shape s{t, {}};
                for (int i = 0; i < 4; i++) { s.cells[i][0] = q[(size_t)i].second - q[0].second; s.cells[i][1] = q[(size_t)i].first - q[0].first; }
                v.push_back(s);
            }
        return v;
    }();
    return list;
}
} // namespace

void layGarbage(Game& game, uint64_t seed) {
    constexpr int W = Game::W, R = GARBAGE_ROWS;
    Rng rng(seed ^ 0x6A2BA6Eull);
    const auto draw = [&](int n) { return (int)(rng.next() % (uint64_t)n); };
    // the holes: one a row, two in about a third of them, never under the one of the row above (nothing to clean at a
    // stroke), nor all on one side
    bool full[R][W];
    int above[2] = {-9, -9};
    for (int y = 0; y < R; y++) {
        int h[2] = {-9, -9};
        do h[0] = draw(W);
        while (h[0] == above[0] || h[0] == above[1]);
        if (draw(3) == 0)
            for (int tries = 0; tries < 20 && h[1] < 0; tries++)
                if (const int x = draw(W); x != h[0] && x != above[0] && x != above[1]) h[1] = x;
        for (int x = 0; x < W; x++) full[y][x] = x != h[0] && x != h[1];
        above[0] = h[0];
        above[1] = h[1];
    }
    // cut into pieces: of a few ways, the one that leaves the fewest odd bits and the fewest neighbours alike (some worlds
    // draw those as one)
    std::vector<std::vector<GameEvent::CellInfo>> best;
    int leastOdd = 1 << 20;
    for (int go = 0; go < 80; go++) {
        int id[R][W] = {}, kind[R][W];
        for (auto& row : kind)
            for (int& k : row) k = -1;
        std::vector<std::vector<GameEvent::CellInfo>> pieces;
        int odd = 0;
        const auto free = [&](int x, int y) { return x >= 0 && x < W && y >= 0 && y < R && full[y][x] && !id[y][x]; };
        const auto alike = [&](int x, int y, int type) { // the pieces of that type round a cell
            int a = 0;
            for (const auto& d : {std::pair<int, int>{1, 0}, {0, 1}, {-1, 0}, {0, -1}}) {
                const int ax = x + d.first, ay = y + d.second;
                a += ax >= 0 && ax < W && ay >= 0 && ay < R && kind[ay][ax] == type;
            }
            return a;
        };
        for (int y = 0; y < R; y++)
            for (int x = 0; x < W; x++) {
                if (!free(x, y)) continue;
                std::vector<const Shape*> fits;
                int least = 99;
                for (const Shape& s : shapes()) {
                    bool ok = true;
                    for (const auto& c : s.cells) ok = ok && free(x + c[0], y + c[1]);
                    if (!ok) continue;
                    int a = 0;
                    for (const auto& c : s.cells) a += alike(x + c[0], y + c[1], s.type);
                    if (a < least) { least = a; fits.clear(); }
                    if (a == least) fits.push_back(&s);
                }
                pieces.emplace_back();
                const int n = (int)pieces.size();
                if (!fits.empty()) {
                    const Shape& s = *fits[(size_t)draw((int)fits.size())];
                    odd += 3 * least;
                    for (const auto& c : s.cells) {
                        id[y + c[1]][x + c[0]] = n;
                        kind[y + c[1]][x + c[0]] = s.type;
                        pieces.back().push_back({x + c[0], Game::H - R + y + c[1], s.type});
                    }
                    continue;
                }
                // what is left of a piece: this cell and those free that touch it, up to three, in a shape one piece holds
                std::vector<std::pair<int, int>> bit{{x, y}};
                id[y][x] = n;
                for (size_t i = 0; i < bit.size() && bit.size() < 3; i++)
                    for (const auto& d : {std::pair<int, int>{1, 0}, {0, 1}, {-1, 0}, {0, -1}}) {
                        const int bx = bit[i].first + d.first, by = bit[i].second + d.second;
                        if (bit.size() < 3 && free(bx, by)) { id[by][bx] = n; bit.push_back({bx, by}); }
                    }
                std::sort(bit.begin(), bit.end(), [](const auto& a, const auto& b) { return a.second != b.second ? a.second < b.second : a.first < b.first; });
                std::vector<int> types;
                for (const Shape& s : shapes()) // (the pieces that hold it)
                    for (int from = 0; from < 4; from++) {
                        size_t in = 0;
                        for (const auto& b : bit)
                            for (const auto& c : s.cells)
                                in += b.first - bit[0].first == c[0] - s.cells[from][0] && b.second - bit[0].second == c[1] - s.cells[from][1];
                        if (in != bit.size()) continue;
                        int a = 0;
                        for (const auto& b : bit) a += alike(b.first, b.second, s.type);
                        if (a < least) { least = a; types.clear(); }
                        if (a == least) types.push_back(s.type);
                    }
                const int type = types.empty() ? (int)T : types[(size_t)draw((int)types.size())];
                for (const auto& b : bit) {
                    kind[b.second][b.first] = type;
                    pieces.back().push_back({b.first, Game::H - R + b.second, type});
                }
                odd += 4 - (int)bit.size() + 3 * (least < 99 ? least : 0);
            }
        if (odd < leastOdd) { leastOdd = odd; best = pieces; }
    }
    for (const auto& cells : best) game.lay(cells);
}

// ---- the computer's play

namespace {
struct Well { uint16_t row[Game::H] = {}; }; // (a bit a column)
constexpr uint16_t FULL = (1 << Game::W) - 1;

// A piece dropped at (rot, x): false when it doesn't fit; what it is worth by itself (where it lands, the rows it clears).
bool drop(const Game& g, Well& b, int type, int rot, int x, double& worth) {
    int c[4][2];
    g.pieceCells(Piece{type, rot, x, 0}, c);
    const auto hits = [&](int y) {
        for (const auto& q : c)
            if (q[0] < 0 || q[0] >= Game::W || q[1] + y >= Game::H || (q[1] + y >= 0 && b.row[q[1] + y] >> q[0] & 1)) return true;
        return false;
    };
    if (hits(0)) return false;
    int y = 0;
    while (!hits(y + 1)) y++;
    double land = 0;
    for (const auto& q : c) {
        if (q[1] + y >= 0) b.row[q[1] + y] |= (uint16_t)(1 << q[0]);
        land += (Game::H - q[1] - y) * 0.25;
    }
    int cleared = 0, own = 0;
    for (int r = 0; r < Game::H; r++)
        if (b.row[r] == FULL) {
            cleared++;
            for (const auto& q : c) own += q[1] + y == r;
            for (int k = r; k > 0; k--) b.row[k] = b.row[k - 1];
            b.row[0] = 0;
        }
    worth += -4.5 * land + 3.4 * cleared * own;
    return true;
}

// How clean it is (Dellacherie's: the rows' and columns' changes, the holes, the wells; what lies on a hole too).
double clean(const Well& b) {
    double s = 0;
    for (int r = 0; r < Game::H; r++) {
        if (!b.row[r]) continue;
        const unsigned q = (unsigned)b.row[r] << 1 | 1u | 1u << (Game::W + 1);
        for (int i = 0; i <= Game::W; i++) s -= 3.2 * ((q >> i & 1) != (q >> (i + 1) & 1));
    }
    for (int x = 0; x < Game::W; x++) {
        int over = 0;
        bool was = false;
        for (int r = 0; r < Game::H; r++) {
            const bool on = b.row[r] >> x & 1;
            s -= 9.3 * (on != was);
            if (on) over++;
            else if (over) s -= 7.9 + 0.6 * over;
            was = on;
        }
        s -= 9.3 * !was;
        for (int r = 0, deep = 0; r < Game::H; r++) {
            const bool l = x == 0 || (b.row[r] >> (x - 1) & 1), e = x == Game::W - 1 || (b.row[r] >> (x + 1) & 1);
            deep = !(b.row[r] >> x & 1) && l && e ? deep + 1 : 0;
            s -= 3.4 * deep;
        }
    }
    return s;
}
} // namespace

bool planDig(const Game& g, int& rot, int& x) {
    if (!g.hasPiece()) return false;
    Well b;
    for (int y = 0; y < Game::H; y++)
        for (int q = 0; q < Game::W; q++)
            if (g.cell(q, y).type >= 0) b.row[y] |= (uint16_t)(1 << q);
    double best = -1e18;
    for (int r = 0; r < 4; r++)
        for (int q = -2; q < Game::W; q++) {
            Well one = b;
            double worth = 0;
            if (!drop(g, one, g.piece().type, r, q, worth)) continue;
            double then = -1e6;
            for (int r2 = 0; r2 < 4; r2++)
                for (int q2 = -2; q2 < Game::W; q2++) {
                    Well two = one;
                    double w2 = 0;
                    if (g.next(0) >= 0 && drop(g, two, g.next(0), r2, q2, w2)) then = std::max(then, w2 + clean(two));
                }
            if (worth + then > best) { best = worth + then; rot = r; x = q; }
        }
    return best > -1e17;
}

// ---- a run

void Run::event(const GameEvent& ev, const Game& game) {
    if (ev.type == GameEvent::Spawn) started = true;
    if (ev.type == GameEvent::Lock) pieces++;
    if (won || game.over()) return;
    if (mode == FREE_FORTY) won = ev.type == GameEvent::Clear && game.lines() >= FORTY;
    else if (mode == FREE_GARBAGE) won = ev.type == GameEvent::Lock && game.stackHeight() <= GOAL_ROWS;
}

void Run::tick(double now, bool playing) {
    const bool runs = playing && started && !won;
    if (runs && last_ >= 0) seconds += std::max(0.0, now - last_);
    last_ = runs ? now : -1;
}

// ---- the records

std::string Records::key(int mode, int diff) {
    return mode == FREE_FORTY ? "40-lines" : std::string("garbage:") + difficultyName(diff);
}

void Records::load(const std::string& path) {
    path_ = path;
    clear();
    std::ifstream f(path);
    for (std::string line; std::getline(f, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
        const std::string k = line.substr(0, a);
        bool known = k == key(FREE_FORTY, 0);
        for (int d = 0; d < DIFF_COUNT; d++) known = known || k == key(FREE_GARBAGE, d);
        const int64_t t = a == std::string::npos ? 0 : (int64_t)std::llround(std::atof(line.c_str() + a + 1) * 100.0);
        if (known && t > 0) best_[k] = {t, b == std::string::npos ? 0 : (int64_t)std::atoll(line.c_str() + b + 1)};
        else if (!known) others_ += line + "\n";
    }
}

int64_t Records::best(int mode, int diff) const {
    const auto it = timed(mode) ? best_.find(key(mode, diff)) : best_.end();
    return it == best_.end() ? 0 : it->second.time;
}

bool Records::add(int mode, int diff, int64_t t, bool keep) {
    if (!timed(mode) || t <= 0) return false;
    const int64_t before = best(mode, diff);
    if (before > 0 && t >= before) return false;
    best_[key(mode, diff)] = {t, (int64_t)std::time(nullptr)};
    if (!keep || path_.empty()) return true;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path_).parent_path(), ec);
    const std::string tmp = path_ + ".tmp";
    if (FILE* f = std::fopen(tmp.c_str(), "w")) {
        std::fprintf(f, "# Refall: FREE PLAY's records: the mode, the time in seconds, when\n");
        for (const auto& [k, b] : best_)
            std::fprintf(f, "%s\t%d.%02d\t%lld\n", k.c_str(), (int)(b.time / 100), (int)(b.time % 100), (long long)b.when);
        std::fputs(others_.c_str(), f);
        std::fclose(f);
        std::filesystem::rename(tmp, path_, ec);
    }
    return true;
}

bool Records::any(const std::string& path, int64_t* when) {
    Records r;
    r.load(path);
    for (const auto& [k, b] : r.best_)
        if (when) *when = std::max(*when, b.when);
    return !r.best_.empty() || !r.others_.empty();
}

} // namespace freemodes
