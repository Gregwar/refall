#include "game.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace {

// Spawn orientation, y-down, inside an n x n box.
struct Shape { int n; int cells[4][2]; };
const Shape SHAPES[PIECE_COUNT] = {
    {4, {{0, 1}, {1, 1}, {2, 1}, {3, 1}}}, // I
    {2, {{0, 0}, {1, 0}, {0, 1}, {1, 1}}}, // O
    {3, {{1, 0}, {0, 1}, {1, 1}, {2, 1}}}, // T
    {3, {{1, 0}, {2, 0}, {0, 1}, {1, 1}}}, // S
    {3, {{0, 0}, {1, 0}, {1, 1}, {2, 1}}}, // Z
    {3, {{0, 0}, {0, 1}, {1, 1}, {2, 1}}}, // J
    {3, {{2, 0}, {0, 1}, {1, 1}, {2, 1}}}, // L
};

// SRS kicks in y-up convention (standard tables); index [fromState][dir], dir 0 = CW, 1 = CCW.
const int KICKS_JLSTZ[4][2][5][2] = {
    {{{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}}, {{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}}},     // 0->R, 0->L
    {{{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}}, {{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}}},         // R->2, R->0
    {{{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}}, {{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}}},     // 2->L, 2->R
    {{{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}}, {{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}}},   // L->0, L->2
};
const int KICKS_I[4][2][5][2] = {
    {{{0, 0}, {-2, 0}, {1, 0}, {-2, -1}, {1, 2}}, {{0, 0}, {-1, 0}, {2, 0}, {-1, 2}, {2, -1}}},     // 0->R, 0->L
    {{{0, 0}, {-1, 0}, {2, 0}, {-1, 2}, {2, -1}}, {{0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2}}},     // R->2, R->0
    {{{0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2}}, {{0, 0}, {1, 0}, {-2, 0}, {1, -2}, {-2, 1}}},     // 2->L, 2->R
    {{{0, 0}, {1, 0}, {-2, 0}, {1, -2}, {-2, 1}}, {{0, 0}, {-2, 0}, {1, 0}, {-2, -1}, {1, 2}}},     // L->0, L->2
};

} // namespace

Game::Game() { reset(1); }

void Game::reset(uint64_t seed) {
    for (auto& row : board_)
        for (auto& c : row) c = Cell{};
    rng_ = Rng(seed);
    bag_.clear();
    next_.clear();
    for (int i = 0; i < 5; i++) next_.push_back(drawFromBag());
    holdType_ = -1;
    holdUsed_ = false;
    score_ = lines_ = 0;
    combo_ = -1;
    bonusLines_ = 0;
    bonusActive_ = lastWasQuad_ = false;
    bonusLeft_ = 0;
    active_ = false;
    over_ = halted_ = false;
    earlyN_ = earlyShift_ = 0;
    earlyHold_ = 0;
    twentyG_ = false; // a session started after a game over starts fresh
    spawnDelay_ = 0.4f;
    std::fill(std::begin(rowOffset_), std::end(rowOffset_), 0.f);
}

int Game::drawFromBag() {
    if (bag_.empty()) {
        for (int i = 0; i < PIECE_COUNT; i++) bag_.push_back(i);
        for (size_t i = bag_.size(); i > 1; i--) std::swap(bag_[i - 1], bag_[rng_.next() % i]);
    }
    int t = bag_.back();
    bag_.pop_back();
    return t;
}

void Game::pieceCells(const Piece& p, int out[4][2]) const {
    const Shape& s = SHAPES[p.type];
    for (int i = 0; i < 4; i++) {
        int x = s.cells[i][0], y = s.cells[i][1];
        for (int r = 0; r < ((p.rot % 4) + 4) % 4; r++) { // rotate CW in y-down space
            int nx = s.n - 1 - y, ny = x;
            x = nx;
            y = ny;
        }
        out[i][0] = p.x + x;
        out[i][1] = p.y + y;
    }
}

bool Game::collides(const Piece& p) const {
    int c[4][2];
    pieceCells(p, c);
    for (auto& q : c) {
        if (q[0] < 0 || q[0] >= W || q[1] >= H) return true;
        if (q[1] >= 0 && board_[q[1]][q[0]].type >= 0) return true;
    }
    return false;
}

int Game::ghostY() const {
    Piece p = cur_;
    while (!collides(p)) p.y++;
    return p.y - 1;
}

int Game::stackHeight() const {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (board_[y][x].type >= 0) return H - y;
    return 0;
}

void Game::spawn(int type) {
    cur_ = Piece{type, 0, type == O ? 4 : 3, 0};
    if (collides(cur_)) {
        // Top out: the board dissolves (renderer) and the game ends until restart().
        GameEvent ev{GameEvent::TopOut};
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (board_[y][x].type >= 0) ev.cells.push_back({x, y, board_[y][x].type});
        events_.push_back(ev);
        for (auto& row : board_)
            for (auto& c : row) c = Cell{};
        best_ = std::max(best_, score_);
        endBonus();
        over_ = true;
        active_ = false;
        return;
    }
    // Drop into view immediately if possible.
    Piece p = cur_;
    p.y++;
    if (!collides(p)) cur_ = p;
    active_ = true;
    grounded_ = false;
    lockTimer_ = 0;
    lockResets_ = 0;
    events_.push_back({GameEvent::Spawn});
    if (heldShift_) move(heldShift_); // the initial shift (see setHeldShift)
    visX_ = (float)cur_.x;
    visY_ = seenY_ = (float)cur_.y;
}

void Game::respawn() {
    if (!active_ || over_) return;
    spawn(cur_.type);
}

void Game::clearStack() {
    if (over_) return;
    for (auto& row : board_)
        for (Cell& c : row) c = Cell{};
    std::fill(std::begin(rowOffset_), std::end(rowOffset_), 0.f);
    fallHold_ = 0;
    respawn();
}

void Game::makeBlank() {
    reset(1);
    next_.assign(next_.size(), -1);
}

void Game::onMoved() {
    Piece below = cur_;
    below.y++;
    bool g = collides(below);
    if (g && lockResets_ < maxResets()) {
        lockTimer_ = 0;
        if (grounded_) lockResets_++;
    }
    grounded_ = g;
}

bool Game::tryPlace(const Piece& p) {
    if (collides(p)) return false;
    cur_ = p;
    return true;
}

bool Game::move(int dx) {
    if (!active_) return false;
    Piece p = cur_;
    p.x += dx;
    if (!tryPlace(p)) return false;
    onMoved();
    GameEvent ev{GameEvent::Move};
    ev.x = (float)cur_.x;
    events_.push_back(ev);
    return true;
}

void Game::bump(int dx) {
    if (!active_) return;
    int c[4][2];
    pieceCells(cur_, c);
    for (const auto& q : c)
        if (q[0] + dx < 0 || q[0] + dx >= W) { bumps_++; bumpWay_ = dx; return; }
}

bool Game::rotate(int dir) {
    if (!active_ || cur_.type == O) return false;
    int from = cur_.rot;
    int d = dir > 0 ? 0 : 1;
    const auto& kicks = cur_.type == I ? KICKS_I : KICKS_JLSTZ;
    for (int k = 0; k < 5; k++) {
        Piece p = cur_;
        p.rot = (from + (dir > 0 ? 1 : 3)) % 4;
        p.x += kicks[from][d][k][0];
        p.y -= kicks[from][d][k][1]; // table is y-up
        if (tryPlace(p)) {
            visX_ = (float)cur_.x;
            visY_ = seenY_ = (float)cur_.y;
            onMoved();
            GameEvent ev{GameEvent::Rotate};
            ev.x = (float)cur_.x;
            ev.count = dir;
            events_.push_back(ev);
            return true;
        }
    }
    return false;
}

bool Game::softDrop() {
    if (!active_) return false;
    Piece p = cur_;
    p.y++;
    if (!tryPlace(p)) return false;
    score_ += 1;
    onMoved();
    return true;
}

bool Game::settle() {
    if (!active_ || !bonusActive_) return false;
    Piece below = cur_;
    below.y++;
    if (!collides(below)) return false;
    lockPiece();
    return true;
}

void Game::hardDrop() {
    if (!active_) return;
    int gy = ghostY();
    int dist = gy - cur_.y;
    cur_.y = gy;
    score_ += 2 * dist;
    GameEvent ev{GameEvent::HardDrop};
    ev.count = dist;
    ev.x = (float)cur_.x;
    int c[4][2];
    pieceCells(cur_, c);
    for (auto& q : c) ev.cells.push_back({q[0], q[1], cur_.type});
    events_.push_back(ev);
    visY_ = seenY_ = (float)cur_.y;
    lockPiece(true);
}

void Game::hold() {
    if (!active_ || holdUsed_) return;
    int t = cur_.type;
    if (holdType_ < 0) {
        holdType_ = t;
        int n = next_.front();
        next_.pop_front();
        next_.push_back(drawFromBag());
        spawn(n);
    } else {
        int h = holdType_;
        holdType_ = t;
        spawn(h);
    }
    holdUsed_ = true;
    events_.push_back({GameEvent::Hold});
}

void Game::gravityStep() {
    if (!active_) return;
    Piece p = cur_;
    p.y++;
    if (tryPlace(p)) onMoved();
}

void Game::lockPiece(bool dropped) {
    int c[4][2];
    pieceCells(cur_, c);
    GameEvent lockEv{GameEvent::Lock};
    float mx = 0;
    const int32_t serial = ++pieceSerial_;
    for (auto& q : c) {
        if (q[1] >= 0) board_[q[1]][q[0]] = Cell{(int8_t)cur_.type, 1.f, dropped, serial};
        lockEv.cells.push_back({q[0], q[1], cur_.type});
        mx += q[0];
    }
    lockEv.x = mx / 4;
    events_.push_back(lockEv);
    active_ = false;
    holdUsed_ = false;
    // (a piece laid while the stack still comes down: it is down, the piece's cells are of its rows)
    if (clearDelay_ < CLEAR_DELAY) { std::fill(std::begin(rowOffset_), std::end(rowOffset_), 0.f); fallHold_ = 0; }

    // Line clears.
    std::vector<int> full;
    for (int y = 0; y < H; y++) {
        bool f = true;
        for (int x = 0; x < W && f; x++) f = board_[y][x].type >= 0;
        if (f) full.push_back(y);
    }
    if (!full.empty()) {
        GameEvent ev{GameEvent::Clear};
        ev.count = (int)full.size();
        ev.x = lockEv.x;
        for (int y : full)
            for (int x = 0; x < W; x++) ev.cells.push_back({x, y, board_[y][x].type});
        // Compact rows, tracking how far each surviving row falls (for smooth animation).
        Cell nb[H][W];
        float off[H] = {};
        int dst = H - 1;
        for (int y = H - 1; y >= 0; y--) {
            if (std::find(full.begin(), full.end(), y) != full.end()) continue;
            std::memcpy(nb[dst], board_[y], sizeof(board_[y]));
            off[dst] = rowOffset_[y] + (float)(dst - y);
            dst--;
        }
        for (; dst >= 0; dst--) {
            for (int x = 0; x < W; x++) nb[dst][x] = Cell{};
            off[dst] = 0;
        }
        std::memcpy(board_, nb, sizeof(board_));
        std::memcpy(rowOffset_, off, sizeof(off));
        static const int pts[5] = {0, 100, 300, 500, 800};
        combo_++;
        const bool quadClear = full.size() >= 4;
        ev.backToBack = quadClear && lastWasQuad_;
        ev.bonus = quadClear ? QUAD_BONUS * (ev.backToBack ? 2 : 1) : 0;
        ev.points = pts[std::min(4, (int)full.size())] + 50 * combo_ + ev.bonus;
        lastWasQuad_ = quadClear;
        score_ += ev.points;
        lines_ += (int)full.size();
        const int steps = (int)full.size() + (quadClear ? QUAD_EXTRA_STEPS : 0);
        const bool charged = bonusAllowed_ && !bonusActive_ && bonusLines_ < bonusLines() && bonusLines_ + steps >= bonusLines();
        if (!bonusActive_ && bonusAllowed_) bonusLines_ = std::min(bonusLines(), bonusLines_ + steps);
        best_ = std::max(best_, score_);
        events_.push_back(ev);
        if (charged) events_.push_back({GameEvent::BonusReady});
        spawnDelay_ = (float)clearDelay_ / 1000.f;
        justCleared_ = true;
        fallHold_ = 0.3f * clearTime(); // let the cleared blocks dissolve before the stack settles
    } else {
        combo_ = -1;
        spawnDelay_ = 0.06f;
    }
}

void Game::restart() {
    for (auto& row : board_)
        for (auto& c : row) c = Cell{};
    std::fill(std::begin(rowOffset_), std::end(rowOffset_), 0.f);
    score_ = lines_ = 0;
    combo_ = -1;
    bonusLines_ = 0;
    bonusActive_ = lastWasQuad_ = false;
    bonusLeft_ = 0;
    holdType_ = -1;
    holdUsed_ = false;
    active_ = false;
    over_ = halted_ = false;
    earlyN_ = earlyShift_ = 0;
    earlyHold_ = 0;
    spawnDelay_ = 0.6f;
}

void Game::debugClearBoard() {
    for (auto& row : board_)
        for (auto& c : row) c = Cell{};
    std::fill(std::begin(rowOffset_), std::end(rowOffset_), 0.f);
}

void Game::debugFillBoard(uint64_t seed) {
    Rng r(seed ^ 0xF111B0A4Dull);
    for (auto& row : board_)
        for (auto& c : row) c = Cell{};
    std::fill(std::begin(rowOffset_), std::end(rowOffset_), 0.f);
    over_ = false;
    const int well = (int)(r.next() % W);
    int h = 5 + (int)(r.next() % 4);
    // Test hook: REFALL_FILL_HEIGHT=N fills the columns about N rows high instead (1..18: a world's look as its
    // stack grows; the same draws, so the same well).
    static const int fillH = std::getenv("REFALL_FILL_HEIGHT") ? std::clamp(std::atoi(std::getenv("REFALL_FILL_HEIGHT")), 1, 18) : 0;
    const int lo = fillH ? std::max(1, fillH - 2) : 3, hi = fillH ? fillH + 1 : 10;
    if (fillH) h = fillH;
    int target[W];
    for (int x = 0; x < W; x++) {
        h = std::clamp(h + (int)(r.next() % 5) - 2, lo, hi);
        target[x] = x == well ? 0 : h;
    }
    static const bool over = std::getenv("REFALL_FILL_OVER") != nullptr; // (test hook: some columns over the well's top)
    if (over) for (int x = 0; x < W; x++) if (x != well) target[x] = x < 3 || x > 7 ? 22 : 15 + (x * 5) % 3;
    // Real pieces (in bags of seven) dropped into place up to about those heights, each where it leaves the flattest
    // surface, never over a hole, the well kept open; each told as a Fill event: the worlds that join a piece's
    // cells join them, and nothing lands.
    Rng pr(seed ^ 0x5EEDF111ull);
    int bag[7], bagN = 0, misses = 0;
    for (int n = 0; n < 80 && misses < 14; n++) {
        if (bagN == 0) {
            for (int i = 0; i < 7; i++) bag[i] = i;
            for (int i = 6; i > 0; i--) std::swap(bag[i], bag[(int)(pr.next() % (uint64_t)(i + 1))]);
            bagN = 7;
        }
        const int type = bag[--bagN];
        int colH[W];
        for (int x = 0; x < W; x++) {
            colH[x] = 0;
            for (int y = 0; y < H; y++)
                if (board_[y][x].type >= 0) { colH[x] = H - y; break; }
        }
        Piece best{type, 0, 0, 0};
        float bestScore = 1e9f;
        for (int rot = 0; rot < 4; rot++)
            for (int px = -2; px < W; px++) {
                Piece p{type, rot, px, 0};
                if (collides(p)) continue;
                while (true) {
                    Piece d = p;
                    d.y++;
                    if (collides(d)) break;
                    p = d;
                }
                int cs[4][2];
                pieceCells(p, cs);
                auto inP = [&](int x, int y) {
                    for (auto& c : cs)
                        if (c[0] == x && c[1] == y) return true;
                    return false;
                };
                bool ok = true;
                int nh[W];
                std::copy(colH, colH + W, nh);
                for (auto& c : cs) {
                    const int x = c[0], y = c[1];
                    if (x == well || H - y > target[x] || (y < HIDDEN && !over)) { ok = false; break; }
                    if (y + 1 < H && board_[y + 1][x].type < 0 && !inP(x, y + 1)) { ok = false; break; } // (a hole)
                    nh[x] = std::max(nh[x], H - y);
                }
                if (!ok) continue;
                float score = 0.f;
                for (int x = 0; x + 1 < W; x++)
                    if (x != well && x + 1 != well) score += (float)std::abs(nh[x] - nh[x + 1]);
                for (auto& c : cs) score += 0.3f * (float)(H - c[1]); // (low first)
                score += (float)(pr.next() % 100) * 0.01f;             // (ties broken at random)
                if (score < bestScore) { bestScore = score; best = p; }
            }
        if (bestScore >= 1e9f) { misses++; continue; }
        misses = 0;
        int cs[4][2];
        pieceCells(best, cs);
        GameEvent ev{GameEvent::Fill};
        const int32_t serial = ++pieceSerial_;
        for (auto& c : cs) {
            board_[c[1]][c[0]].type = (int8_t)type;
            board_[c[1]][c[0]].piece = serial;
            ev.cells.push_back({c[0], c[1], type});
        }
        events_.push_back(ev);
    }
    holdType_ = (int)(r.next() % 7);
    holdUsed_ = false;
    spawn((int)(r.next() % 7));
}

void Game::lay(const std::vector<GameEvent::CellInfo>& cells) {
    GameEvent ev{GameEvent::Fill};
    const int32_t serial = ++pieceSerial_;
    for (const GameEvent::CellInfo& c : cells) {
        if (c.x < 0 || c.x >= W || c.y < 0 || c.y >= H) continue;
        board_[c.y][c.x] = Cell{(int8_t)c.type, 0.f, false, serial};
        ev.cells.push_back(c);
    }
    events_.push_back(ev);
}

bool Game::activateBonus() {
    if (!bonusReady()) return false;
    bonusActive_ = true;
    bonusLeft_ = bonusSeconds();
    bonusLines_ = 0;
    lockTimer_ = 0; // (a piece about to lock gets all the bonus to think)
    // a piece hyperdropped to the stack goes back up as far as its column lets it (the bonus has no hyperdrop)
    if (twentyG_ && active_) {
        Piece p = cur_;
        while (p.y > 1) {
            Piece up = p;
            up.y--;
            if (collides(up)) break;
            p = up;
        }
        if (p.y != cur_.y) {
            cur_ = p;
            visY_ = seenY_ = (float)p.y;
            grounded_ = false;
            lockResets_ = 0;
        }
    }
    events_.push_back({GameEvent::BonusStart});
    return true;
}

void Game::endBonus() {
    if (!bonusActive_) return;
    bonusActive_ = false;
    bonusLeft_ = 0;
    lockTimer_ = 0; // (a fresh lock delay as the fall comes back)
    events_.push_back({GameEvent::BonusEnd});
}

void Game::update(float dt) {
    if (over_) return;
    if (bonusActive_) {
        bonusLeft_ -= dt;
        if (bonusLeft_ <= 0) endBonus();
    }
    fallHold_ = std::max(0.f, fallHold_ - dt);
    const float rate = 7.f / clearTime();
    for (int y = 0; y < H; y++) {
        if (fallHold_ <= 0) rowOffset_[y] = approach(rowOffset_[y], 0.f, rate, dt);
        if (rowOffset_[y] < 0.001f) rowOffset_[y] = 0;
        for (int x = 0; x < W; x++) board_[y][x].flash = std::max(0.f, board_[y][x].flash - dt / LOCK_FX_SECONDS);
    }
    if (!active_) {
        if (halted_) return;
        spawnDelay_ -= dt;
        earlyHold_ -= dt;
        if ((earlyShiftAt_ -= dt) <= 0.f) earlyShift_ = 0;
        int kept = 0;
        for (int i = 0; i < earlyN_; i++)
            if ((earlyAt_[i] -= dt) > 0.f) { early_[kept] = early_[i]; earlyAt_[kept++] = earlyAt_[i]; }
        earlyN_ = kept;
        // (a frame at least without a piece: the run may end there, and the worlds see one go and another come)
        if (std::exchange(justCleared_, false)) return;
        if (spawnDelay_ <= 0) {
            int n = next_.front();
            next_.pop_front();
            next_.push_back(drawFromBag());
            spawn(n);
            playEarly();
            pressRows();
        }
        return;
    }
    visX_ = (float)cur_.x; // sideways moves are instant (smoothing them reads as input lag)
    Piece below = cur_;
    below.y++;
    grounded_ = collides(below);
    // The drawn row. A slow fall: it slides after each step (an easing at 22/s). A fast fall (from ~8 rows/s, all of it
    // from 20): it glides at the fall's speed, a row behind where the gravity has got to (y - 1 + the share of the next
    // row: steady between the steps and across them), so the uneven steps a frame takes don't show and it trails by
    // half a row on average, not by speed / 22 rows (2.7 at 60 rows/s). It never goes back (after a spawn or a turn it
    // waits for the glide to come by) nor past the real row; on the stack it comes down at that speed (no easing tail).
    const float glide = smoothstepf(8.f, 20.f, fallSpeed_), y = (float)cur_.y, was = visY_;
    if (glide <= 0.f) visY_ = approach(visY_, y, 22.f, dt);
    else if (grounded_) visY_ = std::min(y, std::max(approach(visY_, y, 22.f, dt), visY_ + glide * fallSpeed_ * dt));
    else {
        const float target = y - glide * (1.f - std::clamp(fallFrac_, 0.f, 1.f));
        visY_ = std::clamp(approach(visY_ + glide * fallSpeed_ * dt, target, 22.f, dt), was, std::max(was, y));
    }
    // (the lock's clock waits for the piece as it used to be drawn: an easing at 22/s behind the row, which trails the
    // real one a little in a fast fall; kept so the time on the stack stays what it was, the drawn piece arriving earlier)
    seenY_ = approach(seenY_, y, 22.f, dt);
    pressRows();
    if (grounded_) {
        // (the bonus: a resting piece waits for a hard drop; and the clock waits until the piece, as above, has come to
        // rest too)
        const bool seen = seenY_ > (float)cur_.y - 0.2f;
        if (!bonusActive_ && seen) lockTimer_ += dt;
        if (lockTimer_ >= lockDelay()) { lockPiece(); justCleared_ = false; } // (this frame is the one without a piece)
    } else {
        lockTimer_ = 0;
    }
}

void Game::playEarly() {
    if (active_ && earlyHold_ > 0.f) hold();
    int tap = earlyShift_;
    if (tap * heldShift_ > 0) tap -= heldShift_; // (the last one still held: the piece has moved by it)
    for (; tap && active_ && move(tap > 0 ? 1 : -1); tap -= tap > 0 ? 1 : -1) {}
    for (int i = 0; i < earlyN_ && active_; i++) rotate(early_[i]);
    earlyN_ = earlyShift_ = 0;
    earlyHold_ = 0;
}

// With a short pause after a line the piece may meet rows still coming down: they are never seen higher than it lets them.
void Game::pressRows() {
    if (clearDelay_ >= CLEAR_DELAY || !active_) return;
    int c[4][2];
    pieceCells(cur_, c);
    float over = 0.f;
    for (const auto& q : c)
        for (int y = std::max(0, q[1] + 1); y < H; y++)
            if (board_[y][q[0]].type >= 0) { // (the first cell under this one)
                over = std::max(over, rowOffset_[y] - ((float)(y - q[1] - 1) + (float)cur_.y - visY_));
                break;
            }
    if (over > 0.f)
        for (float& o : rowOffset_) o = std::max(0.f, o - over);
}

// ---- Autoplay: classic weighted heuristic (Pierre Dellacherie-lite).
bool Game::planMove(int& bestRot, int& bestX) const {
    if (!active_) return false;
    double bestScore = -1e18;
    bool found = false;
    for (int rot = 0; rot < 4; rot++) {
        for (int x = -2; x < W; x++) {
            Piece p = cur_;
            p.rot = rot;
            p.x = x;
            p.y = 0;
            if (collides(p)) continue;
            while (true) {
                Piece q = p;
                q.y++;
                if (collides(q)) break;
                p = q;
            }
            int8_t b[H][W];
            for (int yy = 0; yy < H; yy++)
                for (int xx = 0; xx < W; xx++) b[yy][xx] = board_[yy][xx].type >= 0;
            int c[4][2];
            pieceCells(p, c);
            double landing = 0;
            for (auto& q : c) {
                if (q[1] >= 0) b[q[1]][q[0]] = 1;
                landing += H - q[1];
            }
            int cleared = 0;
            for (int yy = 0; yy < H; yy++) {
                bool f = true;
                for (int xx = 0; xx < W; xx++) f = f && b[yy][xx];
                if (f) {
                    cleared++;
                    for (int k = yy; k > 0; k--) std::memcpy(b[k], b[k - 1], W);
                    std::memset(b[0], 0, W);
                }
            }
            int heights[W], holes = 0, agg = 0, bump = 0, wells = 0;
            for (int xx = 0; xx < W; xx++) {
                heights[xx] = 0;
                for (int yy = 0; yy < H; yy++)
                    if (b[yy][xx]) { heights[xx] = H - yy; break; }
                for (int yy = H - heights[xx] + 1; yy < H; yy++)
                    if (!b[yy][xx]) holes++;
                agg += heights[xx];
            }
            for (int xx = 0; xx + 1 < W; xx++) bump += std::abs(heights[xx] - heights[xx + 1]);
            for (int xx = 0; xx < W; xx++) {
                int l = xx > 0 ? heights[xx - 1] : 99, r = xx < W - 1 ? heights[xx + 1] : 99;
                int d = std::min(l, r) - heights[xx];
                if (d > 2) wells += d;
            }
            double s = -0.51 * agg + 0.76 * cleared * cleared - 0.36 * holes * 3 - 0.18 * bump - 0.1 * wells -
                       0.05 * landing;
            // Test hook: REFALL_TEST_QUAD=1 keeps the right column free and waits for an I to clear four lines at once
            // (to check a world's quad in a clip).
            static const bool quadTest = std::getenv("REFALL_TEST_QUAD") != nullptr;
            if (quadTest) {
                bool right = false;
                for (auto& q : c) right = right || q[0] == W - 1;
                if (cleared >= 4) s += 100.0;
                else if (right) s -= 30.0;
                else s -= 2.0 * cleared - 0.05 * wells;
            }
            if (s > bestScore) {
                bestScore = s;
                bestRot = rot;
                bestX = x;
                found = true;
            }
        }
    }
    return found;
}
