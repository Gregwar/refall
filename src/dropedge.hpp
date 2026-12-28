#pragma once
// The drop's cue, the same over every universe: streaks of air rushing past, as in a free fall. Slender strokes of soft light
// run outwards from the well along the whole border of the screen, its four sides and its corners alike, the middle left
// clear: long, fine, nearly straight, their ends long faded, a few near ones among them large and out of focus. Each glides
// slowly for a few seconds in a lane of its own, coming and going slowly, so that no part of the border is ever empty. Pale,
// tinted by the scenery; where that is near white, a richer shade of it. They say a drop is coming, that it is on, and that
// it ends: a few all round in the last bars before the hit, then more and longer up to it; steady through the drop; fading
// out over its last bars. Nothing follows the beat. They thin out by the well, the HUD's columns and its lines; the falling
// piece is in front. All of it is told from the song's clock: a pause holds it, a jump in the song brings it gently to where
// it should be. One instanced draw, the blending alone: no pass, no copy of the frame, no texture; its program is made with
// the renderer.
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
    float left = 1e6f;    // beats to the end
    float out = 8.f;      // beats it takes to go out before that end: about 4.5 s, a third of the drop at most
};
State at(const Analysis& an, double songTime);

constexpr int COLORS = 9 * 4;
// The screen, in pixels (top-left origin).
struct Place {
    int w = 1, h = 1;
    float cell = 30.f;          // a cell of the well
    std::vector<vec4> keep;     // what they thin out by (x0, y0, x1, y1): the well, the HUD's two columns, its lines
    vec4 piece{-1e5f, -1e5f, -1e5f, -1e5f}; // the falling piece where it stands out of the well: all of it in front
    vec3 color[COLORS];         // the picture's color (sRGB), nine by four from the top left, to the very edges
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
    void submit(const Place& p);
    State want_;
    float goal_[2] = {}, off_[2] = {}; // the look wanted, and how far from it what shows still is
    Look now_;
    double time_ = 0.0;                // how long they have glided (s)
    vec3 color_[COLORS];                   // the picture's colors, eased
    std::vector<float> v_;
    bool fresh_ = true;
    float dt_ = 0.f;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0, strip_ = 0;
};

} // namespace dropedge
