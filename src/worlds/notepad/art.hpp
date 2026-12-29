#pragma once
// NOTEPAD's margins: one drawing in each, as someone doodles in a notebook with one pen: a
// flower drawn ring after ring, a sun, a butterfly, a fish. It grows as the song plays; in its drops it is coloured and
// moves, each pose drawn anew (see art.cpp).
#include <cstdint>
#include <memory>
#include <vector>

#include "mathutil.hpp"

namespace notepad_art {

enum Ink { LEAD = 0, PEN = 1, COLOR = 2 }; // light pencil, the pen, then the drawing's colours

// What the hand draws: a line, or strokes side by side (`segs`: points in pairs). What changes pose is another thing: the
// old one is rubbed out by the page.
struct Line {
    uint64_t key = 0;
    std::shared_ptr<const std::vector<vec2>> pts; // board units
    bool segs = false;
    int ink = PEN;
    float width = .07f, alpha = 1.f;
    float t0 = 0.f, dur = 0.f; // when it is drawn: 0..1, the whole sketch
    float residue = .4f;     // what the eraser leaves of it
};
struct Room { float edge = 0, out = 0, y0 = 0, y1 = 0; }; // a margin: the page's edge, how far in it goes (+-), its bottom and top

class Art {
public:
    void reset(uint64_t seed);
    void place(const Room r[2], bool paper);
    void drop() { hit_ = true; }
    void dropEnd() { ended_ = true; }
    // Each frame; true when a new pose is to be drawn. The next pose of a drop is made ready before its beat, a margin a
    // frame (the hit's too).
    bool step(double beat, float bpm, float toDrop, float dt);
    bool beaten() { const bool b = beaten_; beaten_ = false; return b; } // the eraser goes over it all once more
    const std::vector<Line>& lines(int side) const { return now_.side[side]; }
    float drawn() const { return progress_; }                   // how much of the sketch is on the page
    uint32_t color(int side, int k, bool paper) const;          // sRGB

private:
    struct Pose { int half = -1; int quarter = 99; int colored = 0; int bar = 0; bool rest = true; }; // half beats since the hit
    struct Sheet { std::vector<Line> side[2]; uint64_t sig = 0; int done = 0; };
    static Pose poseAt(float beat);
    uint64_t signature(const Pose& p) const;
    void build(Sheet& s, const Pose& p, int side) const;
    int kind(int side) const; // which drawing
    Sheet now_, next_;
    Room room_[2] = {};
    uint64_t seed_ = 0;
    bool paper_ = true;
    int pair_ = 0, turn_ = 0, rub_ = 0;
    bool hit_ = false, ended_ = false, beaten_ = false;
    float progress_ = -1.f;
    double begun_ = 0., dropB_ = -1., endB_ = -1., rubB_ = -1.;
    Pose pose_;
};

} // namespace notepad_art
