#pragma once
// The drop's cue, the same over every universe: speed, as in a free fall. Lines stream out of a vanishing point behind the well
// and are seen in the borders of the screen alone, the middle left empty: thin strokes tapered at both ends, attached to
// nothing, in the negative of the picture there, longer, wider and faster as they come. They say a drop is coming, that it is
// on, and that it ends: a few slow ones in the last bars before the hit, then more, longer, faster up to it; through the drop
// full speed, with a burst on every second beat; over its last bars they slow down, shorten and thin out. Each runs in a lane
// of its own (two would undo each other's negative) and thins out by the well, the HUD's columns and its lines; the falling
// piece is in front. All of it is told from the song's clock: a pause holds it, a jump in the song brings it gently to where
// it should be. One draw of the lines alone, the blending alone: no pass, no copy of the frame, no texture; its program is
// made with the renderer.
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

// The screen, in pixels (top-left origin).
struct Place {
    int w = 1, h = 1;
    float cell = 30.f;          // a cell of the well
    std::vector<vec4> keep;     // what the lines thin out by (x0, y0, x1, y1): the well, the HUD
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
    // How near the hit (0 .. 1, 1 through the drop), how much there is of it (1, down to 0 at its end).
    struct Look { float near = 0.f, light = 0.f; };
    static Look look(const State& s);
    void line(const Place& p, const vec2& deep, const vec2& d, float tail, float head, float half);
    void submit(const Place& p, const vec2& deep);
    State want_;
    float goal_[2] = {}, off_[2] = {}; // the look wanted, and how far from it what shows still is
    Look now_;
    float pulse_ = 0.f;                // the beat's burst
    double flow_ = 0.0;                // how long the lines have run, at full speed (s)
    std::vector<float> v_;
    bool fresh_ = true;
    float luma_[9] = {}, side_ = 1.f, way_ = 1.f; // the picture's lightness there, eased; which way its mid-greys go (-1 deeper, 1 paler)
    float dt_ = 0.f;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0;
};

} // namespace dropedge
