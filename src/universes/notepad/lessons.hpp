#pragma once
// NOTEPAD's margins: the notebook is a player's. While the song plays he sketches the pieces in the margins (Study);
// in a drop he explains moves there, on small wells, each played out on the beats.
//
// No move is drawn from memory: each lesson is a stack, the pieces that come and the keys pressed, and what is drawn is what
// the game itself (Game: its rotations, its kicks, its hold, its line clears) does with them. tools/lessoncheck.cpp plays
// them all and fails on one that the rules don't allow or that doesn't show what it says.
#include <cstdint>
#include <string>
#include <vector>

#include "game.hpp"
#include "mathutil.hpp"

namespace notepad_lessons {

// The page's tools (the marks' shader knows them by these numbers).
enum Tool { T_PENCIL = 0, T_PEN = 1, T_MARKER = 2, T_CHALK = 3, T_CPENCIL = 4 };

enum ElemKind { E_LINE = 0, E_SEGS = 1, E_TEXT = 2 };

// One thing the hand draws: a line (a polyline), a hatching (strokes, in pairs of points, in the order they are drawn) or a
// word. Its id and pose make its key: what moves is drawn anew (the old one rubbed out).
struct Elem {
    uint32_t id = 0;
    uint32_t pose = 0;
    int kind = E_LINE;
    std::vector<vec2> pts;     // board units
    uint32_t col = 0;          // sRGB
    int tool = 0;
    float width = 0.05f, alpha = 1.f;
    float t0 = 0.f, dur = 0.f; // song beats: when the hand starts drawing it, and how long it takes (0: at once)
    float residue = 0.3f;      // what the eraser leaves of it when it goes
    float press = 0.f;         // the pen's pressure along a line: 0 even, 1 leant on at its start, lifted at its end
    std::string text;          // E_TEXT: centred on pts[0], `width` its size
};

struct Lesson {
    const char* name;
    int kind;                       // what it must show (SPIN..., checked)
    std::vector<const char*> stack; // the bottom rows, the lowest last ('#' filled)
    const char* pieces;             // in the order they come ("IOTSZJL")
    std::vector<const char*> keys;  // for each piece laid: l r a cell, c a turns (clockwise, back), D down as far as it goes, H the
                                    // hard drop, h hold; '|': the position the move starts from
    int x, w, h;                    // the part of the well shown: its first column, how many, its rows
    int lines;                      // cleared in all
};
enum Kind { SPIN, KICK, TUCK, QUAD, HOLD, FLAT, DIG, COMBO, EMPTY };

using Board = std::vector<signed char>; // Game::W x Game::H, from the top: -1 empty, 0..6 a piece laid, 7 the stack

// One piece of a lesson, as the game played it.
struct Play {
    int type = 0;
    Board before, after;
    Piece high, landed, start, end; // over the well, where it first rests, where the move starts from, where it is laid
    bool moved = false;             // it has a move to show (a '|')
    int turn = 0;                   // the way it is turned in it (+1 clockwise)
    int kick[2] = {0, 0};           // how far that turn pushed it (cells right, cells down)
    bool turnedLast = false;        // the last thing it did was a turn
    std::vector<int> full;          // the rows it fills
    int combo = -1;
    int held = -1;                  // the piece put aside for it
    std::vector<int> ids;           // `after`: which piece of the lesson each cell is of (-1: the stack's)
};
struct Played {
    std::vector<Play> plays;
    std::string wrong; // why the game refused it ("" fine)
};
const std::vector<Lesson>& lessons();
Played play(const Lesson& l);          // on the game's own rules
std::string check(const Lesson& l, const Played& p); // "" if it shows what it says

// ---------------------------------------------------------------- what is on the margins
struct Laid { // a piece as the player sketches it: an outline in his pen (its hatching: Hand::hatched), never in its colour, that
              // is the board's, HOLD's and NEXT's
    uint64_t key = 0;
    int type = 0, n = 0;
    int cells[4][2] = {};
    vec2 origin;       // the middle of the cell (0, 0)
    float scale = 1.f;
    bool dashed = false; // only where it will land
    float bold = 1.f;    // how many times gone over
};
struct Rect { float x0 = 0, y0 = 0, x1 = 0, y1 = 0; };

class Study {
public:
    Study();
    void reset(uint64_t seed);
    // the margins (the second alone on an upright screen: `solo`)
    void place(const Rect r[2], bool solo);
    // Each frame; true when something on the page changes.
    bool step(double beat, int stage);
    // The lessons: from the hit, till the drop's end (the last ones stay a moment, ticked).
    void drop(double beat);
    void end(double beat);
    bool turned() { const bool t = turned_; turned_ = false; return t; } // the page was cleared for another lesson
    // what happens in the game
    void held(int type) { heldType_ = type; }
    void cleared(int lines) { tally_ += lines; }
    // What to draw at a beat, on paper or on the blackboard.
    void build(bool paper, double beat, std::vector<Elem>& out, std::vector<Laid>& pieces) const;

private:
    struct Shot { float at; int play; int phase; };
    struct Ready { Played p; std::vector<Shot> shots; };
    struct Sketch { int kind = 0, side = 0, slot = 0, a = 0, b = 0; double born = 0; uint32_t id = 0; };
    int shotAt(int lesson, float b) const;
    void lesson(struct Hand& h, std::vector<Laid>& pieces, int side, int index, int instance, float b, double beat) const;
    void sketch(struct Hand& h, std::vector<Laid>& pieces, const Sketch& s, double beat) const;
    int nth(int side, int block) const;
    void draw(double beat, int stage);

    std::vector<Ready> ready_;
    std::vector<int> deck_;
    int dealt_ = 0; // pairs shown so far
    Rect r_[2];
    bool solo_ = false, teach_ = false, turned_ = false;
    double drop0_ = 0, end_ = -1;
    uint64_t sig_ = 0;
    Rng rng_{5};
    std::vector<Sketch> sketches_;
    double next_ = -1e9, last_ = 0;
    uint32_t serial_ = 1;
    int heldType_ = -1, tally_ = 0, lastKind_ = -1;
};

} // namespace notepad_lessons
