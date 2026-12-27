#pragma once
// The drop's cue, the same over every universe, round the edge of the screen: a band along its four sides that turns the
// picture there into its negative, soft and streaked, and long thin shards standing out of it towards the middle, like the
// lines of a rush seen in perspective. It says a drop is coming, that it is on, and that it ends: in the last bars before the
// hit the shards come one after another, from the middle of both sides, harder on every beat, and the tour closes at the top
// and the bottom on the hit; through the drop they shoot inwards on every second beat and draw back, one in three always
// there, the others somewhere else each time; over the drop's last bars they are shorter and rarer, then none. A shard stops
// short of the well, of the HUD's columns and of its lines; the band is thin by those and leaves the falling piece alone.
// All of it is told from the song's clock: a pause holds it, a jump in the song brings it gently to where it should be. One
// draw of the edges' strips and of the shards alone, the blending alone: no pass, no copy of the frame, no texture; its
// program is made with the renderer.
#include <vector>

#include <glad/gl.h>

#include "analysis.hpp"
#include "mathutil.hpp"

namespace dropedge {

// Where the song is round a drop, from the start of its approach to its end (its section's, on a bar: main lets go of a drop
// a little before, for what leaves with it to be gone by then). Drops running into each other, or nearly, are one.
struct State {
    bool on = false;
    float tau = 0.f;      // seconds since the hit (negative before it)
    float span = 4.f;     // how long the approach is: a whole number of beats, about 4.5 s
    float beat = 0.f;     // beats since the hit
    float beatSec = 0.5f; // a beat's length
    float left = 1e6f;    // beats to the end
    float out = 8.f;      // beats it takes to go out before that end: about 4.5 s, a third of the drop at most
};
State at(const Analysis& an, double songTime);

// The screen it goes round, in pixels (top-left origin).
struct Place {
    int w = 1, h = 1;
    float cell = 30.f;          // a cell of the well
    vec4 band{1.f, 1.f, 1.f, 1.f}; // the room for the band at the left, the right, the top and the bottom
    std::vector<vec4> keep;     // what the shards stop short of (x0, y0, x1, y1) ...
    size_t lines = 0;           // ... of which, from this one on, lines of text (the band is thin by them)
    vec4 piece{-1e5f, -1e5f, -1e5f, -1e5f}; // the falling piece where it stands out of the well: all of it in front
    float luma[9] = {};         // how light the picture is up the left, up the right (4 each, from the bottom), at the top
};

class Edge {
public:
    void init();
    void set(const State& s) { want_ = s; } // (a default State: none, e.g. where nothing speeds up)
    // One frame's time; true when there is something to draw.
    bool step(float dt, bool playing);
    // Into the bound framebuffer; `amount` 0 .. 1: how much of it.
    void draw(const Place& p, float amount);

private:
    static constexpr int MOST = 56; // the shards round the screen
    // How far the tour is closed (0 .. 1), how strong it is where it starts and at its front.
    struct Look { float fill = 0.f, start = 0.f, front = 0.f; };
    static Look look(const State& s);
    State want_;
    float goal_[3] = {}, off_[3] = {}; // the look wanted, and how far from it what shows still is
    Look now_;
    float pulse_ = 0.f, flow_ = 0.f;   // the beat's envelope, how far the streaks have run
    int number_ = 0;                   // the beat's number: each its own draw of shards
    bool fresh_ = true;
    float room_[MOST] = {};            // how long each shard may be, eased
    int drawn_[MOST] = {}, count_ = 0;
    float luma_[9] = {}, side_ = 1.f, way_ = 1.f; // the picture's lightness there, eased; which way its mid-greys go (-1 deeper, 1 paler)
    float dt_ = 0.f;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0;
};

} // namespace dropedge
