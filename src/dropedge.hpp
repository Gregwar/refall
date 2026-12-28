#pragma once
// A trial (--air-announces): the drop announced by streaks of air round the screen instead of the glow round the well
// (dropglow.hpp). Slender strokes of soft light run outwards along the whole border, the middle left clear: a few all round in
// the last bars before the hit, then more and longer up to it, gone in the two seconds after. Pale, tinted by the scenery;
// where that is near white, a richer shade of it. They thin out by the well, the HUD's columns and its lines. One instanced
// draw, the blending alone; its program is made with the renderer, when asked for.
#include <vector>

#include <glad/gl.h>

#include "dropglow.hpp"
#include "mathutil.hpp"

namespace dropedge {

using State = dropglow::State; // where the song is round a drop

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
