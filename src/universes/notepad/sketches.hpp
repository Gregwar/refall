#pragma once
// NOTEPAD on an upright screen: no margin there is large enough for a drawing (art.hpp); in the one free place, under NEXT,
// the player sketches the pieces, one small sketch after another.
#include <cstdint>
#include <string>
#include <vector>

#include "game.hpp"
#include "mathutil.hpp"

namespace notepad_sketches {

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
    void reset(uint64_t seed);
    void place(const Rect& r) { room_ = r; }
    // Each frame; true when something on the page changes.
    bool step(double beat, int stage);
    void held(int type) { heldType_ = type; } // (put aside in the game)
    // What to draw at a beat, on paper or on the blackboard.
    void build(bool paper, double beat, std::vector<Elem>& out, std::vector<Laid>& pieces) const;

private:
    struct Sketch { int kind = 0, a = 0, b = 0; double born = 0; uint32_t id = 0; };
    void sketch(struct Hand& h, std::vector<Laid>& pieces, const Sketch& s, double beat) const;
    void draw(double beat, int stage);

    Rect room_;
    uint64_t sig_ = 0;
    Rng rng_{5};
    std::vector<Sketch> sketches_;
    double next_ = -1e9, last_ = 0;
    uint32_t serial_ = 1;
    int heldType_ = -1, lastKind_ = -1;
};

} // namespace notepad_sketches
