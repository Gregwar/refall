#pragma once
// Game rules: SRS rotation with wall kicks, 7-bag, hold, ghost, lock delay.
// Topping out dissolves the board and ends the game; restart() starts a new one (best score is kept).
#include <algorithm>
#include <cstdint>
#include <deque>
#include <vector>

#include "difficulty.hpp"
#include "mathutil.hpp"

enum PieceType { I = 0, O, T, S, Z, J, L, PIECE_COUNT };

struct Cell {
    int8_t type = -1;   // -1 empty, else PieceType
    float flash = 0.f;  // 1 when the cell locks, down to 0 over Game::LOCK_FX_SECONDS (lock effects)
    bool dropped = false; // locked by a hard drop (an impact), not after resting through the lock delay
    // the piece that laid it (a serial, 0 none): it moves with the cell as the rows come down, so a world meeting a
    // stack it did not see built (a change of world) still knows which cells were one piece (Game::samePiece)
    int32_t piece = 0;
};

struct GameEvent {
    enum Type { Move, Rotate, Lock, HardDrop, Clear, Hold, Spawn, TopOut, BonusReady, BonusStart, BonusEnd, Fill } type;
    int count = 0;                 // lines cleared / rows dropped
    int points = 0;                // Clear: points scored; for a quad, the quad bonus included
    int bonus = 0;                 // Clear: quad bonus points (doubled back-to-back)
    bool backToBack = false;       // Clear: a quad right after another quad
    float x = 0;                   // mean column, for stereo pan
    struct CellInfo { int x, y, type; };
    std::vector<CellInfo> cells;   // cells involved (locked cells, cleared cells, dissolved cells)
};

struct Piece {
    int type = 0, rot = 0, x = 3, y = 0;
};

class Game {
public:
    static constexpr int W = 10, H = 22, HIDDEN = 2;
    // A cell of the stack over the well's top (it is there: it stands in the way, and comes back down): drawn, fainter.
    static constexpr float OVER_TOP = 0.55f;
    // (y: where the cell is seen, y - rowOffset(y): it comes back to itself as it falls into the well)
    static float shown(float y) { return OVER_TOP + (1.f - OVER_TOP) * std::clamp(y - (float)(HIDDEN - 1), 0.f, 1.f); }
    static constexpr float LOCK_FX_SECONDS = 4.f; // longest lock effect

    Game();
    void reset(uint64_t seed);

    // Controls. Return true when something changed.
    bool move(int dx);
    // A side pressed that the piece could not move to: counted when it is the well's wall that stopped it (WellShake).
    void bump(int dx);
    int bumps() const { return bumps_; }
    int bumpWay() const { return bumpWay_; }
    // The sideways direction the player holds (-1, 0, +1), given each frame: a piece appears already moved one cell
    // that way (an initial shift), before any gravity, so a direction held before it appears always counts (in 20G
    // the piece would otherwise reach the stack first, and a press shorter than the auto-repeat delay was lost).
    void setHeldShift(int dir) { heldShift_ = dir; }
    // A turn or a hold asked for between two pieces, too soon by a moment: kept for the next one, not lost.
    static constexpr float EARLY = 0.25f; // (how long before it, seconds; what was pressed earlier is forgotten)
    void askTurn(int dir) { if (!over_ && earlyN_ < 2) { early_[earlyN_] = dir; earlyAt_[earlyN_++] = EARLY; } }
    // A tap to the side too, let go before the piece came (held, it moves the piece by itself: setHeldShift).
    void askShift(int dir) { if (!over_) { earlyShift_ = std::clamp(earlyShift_ + dir, -3, 3); earlyShiftAt_ = EARLY; } }
    void askHold() { if (!over_) earlyHold_ = EARLY; }
    // OPTIONS > HANDLING's LCD (kept by reset()): from a clear to the next piece, ms; 0: the frame after. The board is
    // compacted at once whatever it is; the stack is seen coming down in the same way, only faster with a shorter one.
    static constexpr int CLEAR_DELAY = 500;
    void setClearDelay(int ms) { clearDelay_ = std::clamp(ms, 0, CLEAR_DELAY); }
    // How much faster than usual a cleared row's blocks go (World::clearPace_): they stand over the stack come down.
    float clearPace() const { return 1.f / std::max(0.3f, (float)clearDelay_ / (float)CLEAR_DELAY); }
    // The fall as gravity runs it this frame, for the drawn piece: how far toward its next row the piece has got (0..1)
    // and the rows per second it falls at (0: no steady fall, the drawn piece slides after each step).
    void setFallGlide(float frac, float rowsPerSec) { fallFrac_ = frac; fallSpeed_ = rowsPerSec; }
    bool rotate(int dir); // +1 CW, -1 CCW
    bool softDrop();      // one row
    // The bonus: a piece resting on the stack set down (by a fresh press of down, as a hard drop would); false if
    // none rests there or no bonus runs
    bool settle();
    void hardDrop();
    void hold();
    // Gravity tick, driven by the music's beat.
    void gravityStep();
    // Timers (lock delay, spawn delay) and visual smoothing.
    void update(float dt);
    // Game over: the board has been cleared (the renderer dissolves it) and play waits for restart().
    bool over() const { return over_; }
    void restart();
    // A break between songs: the falling piece goes back to the top, to fall again when play resumes.
    void respawn();
    // The stack gone, all the rest kept (the score, the lines, the held piece, the next ones, the bonus): see the app's
    // ZONE_EMPTIES_STACK.
    void clearStack();
    // An empty board with no piece and no previews (next() is -1): what worlds draw when the game is hidden.
    void makeBlank();
    // Testing (B key): fill the bonus gauge.
    void debugChargeBonus() {
        if (bonusActive_ || over_ || !bonusAllowed_ || bonusLines_ >= bonusLines()) return;
        bonusLines_ = bonusLines();
        events_.push_back({GameEvent::BonusReady});
    }
    // Testing (scene reviews): replaces the board with a mid-game stack that uses every piece color, with a
    // well so no row is full, a held piece and a fresh piece at the top.
    void debugFillBoard(uint64_t seed);
    void debugClearBoard(); // (some frames before it, over a stack that was played: the worlds let go of its pieces)
    // A piece of a stack that was not played (free play's garbage): its cells laid at once as one piece, told as a Fill event.
    void lay(const std::vector<GameEvent::CellInfo>& cells);
    // Free play's modes: a run won (no piece comes any more, what is cleared settles; until the next game), and one without
    // the slow-motion bonus (its gauge never charges; kept by reset()).
    void halt() { halted_ = true; active_ = false; endBonus(); }
    void setBonusAllowed(bool on) { bonusAllowed_ = on; }
    bool bonusAllowed() const { return bonusAllowed_; }
    // The host's rehearsal of a world (Renderer::rehearse): lines cleared, with no play.
    void debugAddLines(int n) { lines_ += n; }
    // Debugging: add the lines needed to reach the next level.
    void skipToNextLevel() {
        if (fixedLevel_ <= 0.f && level() < MAX_LEVEL) lines_ += LINES_PER_LEVEL - lines_ % LINES_PER_LEVEL;
    }

    // Queries
    const Cell& cell(int x, int y) const { return board_[y][x]; }
    // two cells laid by the same piece (either without a serial: the same type, as a guess)
    bool samePiece(int x0, int y0, int x1, int y1) const {
        const Cell &a = board_[y0][x0], &b = board_[y1][x1];
        if (a.type < 0 || b.type < 0 || a.type != b.type) return false;
        return a.piece && b.piece ? a.piece == b.piece : true;
    }
    bool hasPiece() const { return active_; }
    float spawnIn() const { return active_ ? 0.f : std::max(0.f, spawnDelay_); } // seconds until the next piece appears
    bool grounded() const { return active_ && grounded_; } // the piece rests on the stack (as of the last update)
    const Piece& piece() const { return cur_; }
    void pieceCells(const Piece& p, int out[4][2]) const;
    int ghostY() const;
    int holdType() const { return holdType_; }
    bool holdUsed() const { return holdUsed_; }
    int next(int i) const { return next_[i]; }
    float rowOffset(int y) const { return rowOffset_[y]; }
    // the stack at rest: the rows above a clear have fallen into place (within a hundredth of a row)
    bool settled() const {
        if (fallHold_ > 0) return false;
        for (float o : rowOffset_)
            if (o > 0.01f) return false;
        return true;
    }
    float pieceVisualY() const { return visY_; }
    float pieceVisualX() const { return visX_; }
    float lockProgress() const { return grounded_ ? lockTimer_ / lockDelay() : 0.f; }
    bool collides(const Piece& p) const;
    int stackHeight() const;

    int score() const { return score_; }
    int lastScore() const { return score_; } // final score while the game is over
    int lines() const { return lines_; }
    // Level: the starting one (1, or free play's choice) + one per 20 lines, up to MAX_LEVEL. difficulty() is 0 at level 1 .. 1 at PLATEAU_LEVEL and stays there
    // (the lock delay stops shrinking); the fall's speed goes on past the plateau, see speedDifficulty().
    static constexpr int MAX_LEVEL = 40, PLATEAU_LEVEL = 20, LINES_PER_LEVEL = 20;
    // A fixed level (the campaign: each song's velocity is set by the campaign data, lines don't raise it) may be
    // fractional (e.g. 7.5); 0 goes back to levels rising with lines.
    int level() const {
        return fixedLevel_ > 0.f ? std::clamp((int)(fixedLevel_ + 0.5f), 1, MAX_LEVEL) : std::min(MAX_LEVEL, startLevel_ + (levelHeld_ ? 0 : lines_ / LINES_PER_LEVEL));
    }
    // The level a game starts at (kept by reset(): a game over starts again from it).
    void setStartLevel(int level) { startLevel_ = std::clamp(level, 1, MAX_LEVEL); }
    int startLevel() const { return startLevel_; }
    // The level stays the one it starts at, whatever the lines (free play's GARBAGE, a run against the clock).
    void setLevelHeld(bool held) { levelHeld_ = held; }
    // The velocity: the fixed one, or the level reached with the lines (level 1 .. MAX_LEVEL is velocity 1 .. MAX_VELOCITY:
    // the same scale).
    static constexpr float MAX_VELOCITY = 40.f, TWENTY_G = 30.f; // (20G: see the app's gravity)
    static constexpr float TWENTY_G_EXPERT = 24.f;                 // (EXPERT's: from 24)
    // The velocity from which hyperdrop can happen on a difficulty: HARD TWENTY_G, EXPERT (and MASTER) TWENTY_G_EXPERT; -1: never.
    static float hyperdropFrom(int diff) { return diff == DIFF_HARD ? TWENTY_G : expertRules(diff) ? TWENTY_G_EXPERT : -1.f; }
    float velocity() const {
        return fixedLevel_ > 0.f ? std::clamp(fixedLevel_, 1.f, MAX_VELOCITY)
                                 : 1.f + (level() - 1) * (MAX_VELOCITY - 1.f) / float(MAX_LEVEL - 1);
    }
    float difficulty() const { return std::clamp((velocity() - 1.f) / float(PLATEAU_LEVEL - 1), 0.f, 1.f); }
    // The fall's speed at a velocity: as difficulty(), but it goes on past the plateau, up to MAX_VELOCITY (x10 at
    // velocity 20, x19.5 at 40, under the gravity's cap in rows per second).
    static float speedDifficulty(float velocity) {
        return (std::clamp(velocity, 1.f, MAX_VELOCITY) - 1.f) / float(PLATEAU_LEVEL - 1);
    }
    void setFixedLevel(float level) { fixedLevel_ = level; }
    // 20G (the game calls it hyperdrop): the app drops each piece to the stack at once; the lock delay is then a little longer
    void setTwentyG(bool on) { twentyG_ = on; }
    // The run's difficulty (DIFF_EASY .. DIFF_MASTER; kept by reset()): EXPERT and MASTER have shorter lock delays.
    void setRunDifficulty(int d) { runDiff_ = d; }
    int runDifficulty() const { return runDiff_; }
    bool twentyG() const { return twentyG_; }
    float fixedLevel() const { return fixedLevel_; }
    int best() const { return best_; }
    int combo() const { return combo_; }

    // Slow-motion bonus: each cleared line charges one step of a gauge (bonusLines() steps to fill it; a
    // quad charges one extra step, so 5). Once full, activateBonus()
    // starts it: the gauge drains over bonusSeconds(). Meanwhile nothing falls (the app stops gravity, the song keeps
    // its speed) and a piece resting on the stack never locks by itself (a hard drop, or down pressed again once it
    // rests, sets it down: settle()): time to think or hold; when it ends, a resting piece gets a fresh lock delay.
    // Lines cleared during the bonus don't charge it. EASY's and NORMAL's charge in fewer lines; EXPERT's is weaker: more lines to charge it, shorter.
    static constexpr int BONUS_LINES_EASY = 8, BONUS_LINES = 12, BONUS_LINES_EXPERT = 20;
    static constexpr float BONUS_SECONDS = 10.f, BONUS_SECONDS_EXPERT = 5.f;
    int bonusLines() const { return expertRules(runDiff_) ? BONUS_LINES_EXPERT : runDiff_ <= DIFF_NORMAL ? BONUS_LINES_EASY : BONUS_LINES; }
    float bonusSeconds() const { return expertRules(runDiff_) ? BONUS_SECONDS_EXPERT : BONUS_SECONDS; }
    // Gauge level 0..1 (while active: the time left).
    float bonusGauge() const {
        return bonusActive_ ? bonusLeft_ / bonusSeconds() : std::min(1.f, bonusLines_ / (float)bonusLines());
    }
    bool bonusReady() const { return !bonusActive_ && !over_ && bonusLines_ >= bonusLines(); }
    bool bonusActive() const { return bonusActive_; }
    float bonusLeft() const { return bonusActive_ ? bonusLeft_ : 0.f; }
    bool activateBonus();
    // A quad bonus on top of the line score, doubled for back-to-back quads.
    static constexpr int QUAD_BONUS = 400;
    static constexpr int QUAD_EXTRA_STEPS = 1; // a quad charges 4 + 1 gauge steps

    std::vector<GameEvent>& events() { return events_; }

    // Autoplay helper: best (rot, x) for the current piece.
    bool planMove(int& rot, int& x) const;

private:
    // Lock delay: 0.55 s at level 1 down to 0.5 s at the plateau (level 20), and 0.5 s in 20G (the pieces fall to the
    // stack at once, see setTwentyG): a fast fall never leaves less time to slide and turn a piece than 20G does.
    // EASY: 0.8 s throughout, NORMAL 0.7 s, EXPERT 0.4 s, MASTER 0.3 s. Its clock only runs once the piece is seen to rest (see update).
    float lockDelay() const {
        if (runDiff_ == DIFF_MASTER) return MASTER_LOCK_DELAY;
        if (runDiff_ == DIFF_EXPERT) return EXPERT_LOCK_DELAY;
        if (runDiff_ == DIFF_EASY) return EASY_LOCK_DELAY;
        if (runDiff_ == DIFF_NORMAL) return NORMAL_LOCK_DELAY;
        return twentyG_ ? 0.5f : 0.55f - 0.05f * difficulty();
    }
    static constexpr float EASY_LOCK_DELAY = 0.8f, NORMAL_LOCK_DELAY = 0.7f, EXPERT_LOCK_DELAY = 0.4f, MASTER_LOCK_DELAY = 0.3f;

    // Move resets: how many slides or turns of a resting piece restart its lock delay (EXPERT: fewer, MASTER fewer again).
    static constexpr int MAX_RESETS = 15, MAX_RESETS_EXPERT = 10, MAX_RESETS_MASTER = 5;
    int maxResets() const {
        return runDiff_ == DIFF_MASTER ? MAX_RESETS_MASTER : runDiff_ == DIFF_EXPERT ? MAX_RESETS_EXPERT : MAX_RESETS;
    }

    void spawn(int type);
    void lockPiece(bool dropped = false);
    int drawFromBag();
    void onMoved();
    bool tryPlace(const Piece& p);
    void pressRows();
    float clearTime() const { return std::max(CLEAR_LEAST, (float)clearDelay_ / (float)CLEAR_DELAY); } // (how long the stack takes to come down, to the usual)

    Cell board_[H][W];
    Piece cur_;
    bool active_ = false;
    int holdType_ = -1;
    int32_t pieceSerial_ = 0; // the last piece laid (Cell::piece)
    bool holdUsed_ = false;
    std::deque<int> next_;
    std::vector<int> bag_;
    Rng rng_{1};
    float lockTimer_ = 0;
    int lockResets_ = 0;
    bool grounded_ = false;
    bool twentyG_ = false;
    int runDiff_ = DIFF_HARD;
    int heldShift_ = 0;
    int bumps_ = 0, bumpWay_ = 0;
    float spawnDelay_ = 0;
    float rowOffset_[H] = {};
    float fallHold_ = 0;
    static constexpr float CLEAR_LEAST = 0.15f; // (a clear still seen: a tenth of a second)
    int clearDelay_ = CLEAR_DELAY;
    bool justCleared_ = false;
    int early_[2] = {}, earlyN_ = 0; // (askTurn, askHold)
    float earlyAt_[2] = {}, earlyHold_ = 0, earlyShiftAt_ = 0;
    int earlyShift_ = 0;
    void playEarly();
    bool over_ = false, halted_ = false, bonusAllowed_ = true;
    float visX_ = 0, visY_ = 0;
    float fallFrac_ = 0, fallSpeed_ = 0;
    bool levelHeld_ = false;
    float seenY_ = 0; // the row the lock delay waits for (see update)
    int score_ = 0, lines_ = 0, best_ = 0, combo_ = -1;
    int bonusLines_ = 0; // gauge steps charged
    bool bonusActive_ = false, lastWasQuad_ = false;
    float bonusLeft_ = 0;
    float fixedLevel_ = 0;
    int startLevel_ = 1;
    void endBonus();
    std::vector<GameEvent> events_;
};

// For a world whose pieces are ids of the form n * 8 + type + 1 (n its own lock count), the id of a stack's cell it
// did not see locked (a change of world): one for all the cells of that piece, out of the range of its own ids; a
// cell of no known piece: alone (-1 - its index).
inline int foreignPieceId(const Game& g, int x, int y) {
    const Cell& c = g.cell(x, y);
    if (c.type < 0 || c.piece <= 0) return -1 - (y * Game::W + x);
    return ((1 << 22) + (c.piece & ((1 << 22) - 1))) * 8 + c.type + 1;
}

