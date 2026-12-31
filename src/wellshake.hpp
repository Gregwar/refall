#pragma once
// The well shaken a little by its pieces: knocked down by a hard drop (the further it fell, the harder) and, less, by a piece
// landing on its own; knocked sideways by a piece brought against its left or right wall, or pushed into it again. A short
// knock, back in place within a quarter of a second. In a drop, lightly, by the music too: down on each beat, or every
// second one, from the hit on (OPTIONS > EXPERIENCE > SHAKE ON BEAT). OPTIONS > EXPERIENCE > WELL SHAKE says how strong, or off.
// The host does it over the finished picture, without the world knowing: the well and its frame are redrawn a few pixels
// away, from a copy; round them (sideways, on each side of its column) the shift dies away over a cell, so nothing is uncovered and the scenery, HOLD, NEXT and the
// HUD's letters stay where they are.
#include <functional>

#include <glad/gl.h>

#include "dropglow.hpp"
#include "game.hpp"
#include "mathutil.hpp"

class WellShake {
public:
    enum Level { OFF, LOW, MEDIUM, HIGH, LEVELS };
    ~WellShake();
    void init();
    void room(int w, int h); // (its copy of the picture made ready)
    void setLevel(int level);
    static constexpr int BEATS = 1; // (at first)
    void setBeats(int every) { every_ = every; } // in a drop: on each beat (1), every second one (2), or not (0)
    void onEvent(const GameEvent& ev);
    void set(const dropglow::State& s) { drop_ = s; }
    // One frame's time; `playing`: false in a pause and once the game is over.
    void step(float dt, const Game& game, bool playing);
    // Over the bound framebuffer (w x h pixels); `side`, `top`: how far the well's frame goes out of its cells (cells).
    void draw(int w, int h, const std::function<vec2(const vec3&)>& project, float side, float top);

private:
    void paint(int w, int h, int rx, int ry, int rw, int rh, const vec4& well, float round, const vec2& shift);
    void knock(float x, float y); // (cells, at its furthest)
    int level_ = MEDIUM;
    dropglow::State drop_;
    int every_ = BEATS;
    int beat_ = -1; // the last of the drop's knocks (-1: none yet)
    vec2 at_, speed_; // where the well is (cells, y up), and how fast it goes
    // what the piece did: where it was, how far it slid without a stop
    int x_ = 0, bumps_ = 0;
    bool known_ = false, landed_ = false;
    float slid_ = 0.f, idle_ = 0.f;
    int way_ = 0;
    GLuint prog_ = 0, tex_ = 0;
    int tw_ = 0, th_ = 0;
};
