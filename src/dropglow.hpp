#pragma once
// Where the song is round its drops, from its clock alone, for what tells them over every world: the ring and the frame round the
// well (droprings.hpp), the blocks' colors (dropcolors.hpp), the well's shake (wellshake.hpp). And where each world's well ends.
#include <functional>

#include "analysis.hpp"
#include "mathutil.hpp"

namespace dropglow {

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

// Where a world's well ends outside its cells (its frame, its walls), in cells: beside them, over them, its corners'
// radius; `shaft`: open upwards, its walls running off the screen (the frame climbs them, nothing across); `steps`: storeys
// over it, each a cell narrower on both sides and a cell higher.
struct WellEdge {
    float side = 0.1f, top = 0.06f, round = 0.f;
    bool shaft = false;
    int steps = 0;
};
WellEdge wellEdge(const char* world);

// The homography of the well's plane (board space) to clip space, column by column; false: seen edge on.
bool plane(int w, int h, const std::function<vec2(const vec3&)>& project, float m[9]);

} // namespace dropglow
