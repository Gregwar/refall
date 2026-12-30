#pragma once
// How the keyboard's and the gamepad's held keys play (OPTIONS > HANDLING), as players of the genre name it:
//   DAS  how long left or right is held before it repeats, ms (from the press to the first repeated step)
//   ARR  from a repeated step to the next, ms; 0: straight to the wall
//   DCD  a piece appearing (after a drop or a hold) or turned under a direction already repeating: how long that one waits, ms
//   SDF  the soft drop: so many times the fall's own speed, SDF_INSTANT to the floor at once (it doesn't lock), or
//        SDF_STEADY, the same 30 rows a second whatever the fall
//   LCD  the pause after a line: from a clear to the next piece, ms; 0: at once (Game::setClearDelay)
// The defaults are the game's as it always was, to the frame (tools/campaigncheck.cpp).
#include <string>

struct Handling {
    static constexpr int SDF_STEADY = 0, SDF_LEAST = 5, SDF_MOST = 40, SDF_INSTANT = 1000;
    int das = 150, arr = 33, dcd = 0, sdf = SDF_STEADY, lcd = 500;
    static Handling fast() { Handling h; h.das = 100; h.arr = 0; h.sdf = SDF_INSTANT; h.lcd = 0; return h; } // (the page's RESET TO: these, or the defaults)

    enum Row { ARR, SDF, DAS, DCD, LCD, ROWS }; // (the page's order)
    struct Range { int least, most, step; };
    static Range range(Row r); // (SDF: none of the kind, see change())
    // A row's value moved by `steps` steps (`fast`: a held key's, larger ones), kept in its range.
    void change(Row r, int steps, bool fast = false);
    float place(Row r) const;       // where it is in its range, 0 to 1
    std::string say(Row r) const;   // "33 MS", "x12", "INSTANT"
    void clamp();
    int& ms(Row r) { return r == ARR ? arr : r == DAS ? das : r == DCD ? dcd : lcd; } // (every row but SDF)
    int ms(Row r) const { return const_cast<Handling*>(this)->ms(r); }
    bool operator==(const Handling& o) const { return das == o.das && arr == o.arr && dcd == o.dcd && sdf == o.sdf && lcd == o.lcd; }
    bool operator!=(const Handling& o) const { return !(*this == o); }
};

// The steps the held keys take, frame by frame, whatever the frames' length: a step falls due at a time of its own and is
// taken by the first frame past it.
class HeldKeys {
public:
    enum Key { LEFT, RIGHT, DOWN };
    static constexpr int WALL = 10, FLOOR = 22; // ("straight to the wall", "to the floor": as many steps as the well is wide, high)
    void set(const Handling& h) { h_ = h; }
    const Handling& handling() const { return h_; }
    // A key's steps this frame: `down` now, `was` the frame before; `fall`: the fall's own speed, rows a second.
    int step(Key k, bool down, bool was, float dt, float fall);
    float held(Key k) const { return (float)k_[k].held; }
    // A piece appeared, or was turned: a direction that repeats waits for DCD.
    void cut();
    // Whether a piece appearing now moves at once by the direction held (`k`): not where DCD holds a repeating one back.
    bool shiftsAtOnce(Key k) const { return h_.dcd == 0 || !repeats(k); }

private:
    struct State {
        float held = 0, acc = 0; // seconds since the press; the steps' clock
        double next = 0;         // the next step's time, since the press
    } k_[3];
    Handling h_;
    bool usual() const { const Handling d; return h_.das == d.das && h_.arr == d.arr && h_.dcd == d.dcd; }
    bool repeats(Key k) const { return k_[k].held >= (float)h_.das * 1e-3f - 1e-5f; }
};
