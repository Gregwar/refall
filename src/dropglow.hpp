#pragma once
// The drop's glow, the same over every universe: a light behind the well that turns what is there into its negative. It says
// a drop is coming, that it is on, and that it ends: in the last bars before the hit it climbs the well's sides and closes
// over its top on the hit; through the drop it swells on the beats; over the drop's last bars each beat is dimmer, until it
// is out as it ends. Nothing inside the well: a full negative at its very edge, gone about two cells away; near a mid-grey,
// its own negative, pushed paler or deeper. So it shows on any world, in no color of its own. All of it is told from the
// song's clock: a pause holds it, a jump in the song brings it gently to where it should be. One ring of three quads, the
// blending alone: no pass, no copy of the frame, no texture; its program is made with the renderer.
#include <functional>

#include <glad/gl.h>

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
    bool announce = false; // it only announces the drop, and leaves in the second after the hit (--glow-announces)
    float out = 8.f;      // beats it takes to go out before that end: about 4.5 s, a third of the drop at most
};
State at(const Analysis& an, double songTime);

// Where a universe's well ends outside its cells (its frame, its walls), in cells: beside them, over them, its corners'
// radius; `shaft`: open upwards, its walls running off the screen (the light climbs them, nothing across); `steps`: storeys
// over it, each a cell narrower on both sides and a cell higher.
struct WellEdge {
    float side = 0.1f, top = 0.06f, round = 0.f;
    bool shaft = false;
    int steps = 0;
    bool one = false; // the light goes paler, or deeper, all round: a scenery that is both light and dark, or a pale mid-tone
};
WellEdge wellEdge(const char* universe);

// The homography of the well's plane (board space) to clip space, column by column; false: seen edge on.
bool plane(int w, int h, const std::function<vec2(const vec3&)>& project, float m[9]);

// What is behind the light, at four heights on each side of the well (from the bottom up) and over it.
struct Ground {
    struct Spot { float luma = 0.f, light = 0.f; }; // how light it is: its luma, and as the eye has it
    Spot left[4], right[4], top;
    float pane = 0.f; // the well itself, inside: its luma
    static Spot spot(const vec3& color); // (sRGB)
};

class Glow {
public:
    void init();
    void set(const State& s) { want_ = s; } // (a default State: none, e.g. where nothing speeds up)
    // One frame's time; true when there is something to draw.
    bool step(float dt, bool playing);
    // Into the bound framebuffer (w x h pixels). `project`: board space to pixels, top-left origin; `piece`: the falling
    // piece's four cells (board space), in front of the light, null: none; `apart` 0 .. 1: under the slow-motion bonus's look,
    // whose pale halo lies along the well: the light stands off it, softer and wider.
    void draw(int w, int h, const std::function<vec2(const vec3&)>& project, const WellEdge& e, const Ground& g,
              const vec2* piece, float alpha, float apart);
    // --negative-well, a trial: the well itself, its blocks with it, in its negative from the hit to the drop's end.
    void turnWell(int w, int h, const std::function<vec2(const vec3&)>& project, const WellEdge& e);

private:
    // How far the light goes (0 .. 1), its strength at its foot and at its tip, the tip's own, the way ahead's.
    struct Look { float fill = 0.f, foot = 0.f, tip = 0.f, spark = 0.f, path = 0.f; };
    static Look look(const State& s);
    State want_;
    float goal_[5] = {}, off_[5] = {}; // the look wanted, and how far from it what shows still is
    Look now_;
    float beat_ = 0.f, swell_ = 1.f;   // the beat's envelope, the light it leaves
    float luma_[9] = {};               // the scenery's at each spot (left, right, the top), eased
    float way_[9] = {}, side_[9] = {}, pane_ = 0.f; // which way it goes there (-1 deeper .. 1 paler), eased; the well's luma
    float whole_ = 1.f, mean_ = 0.f, one_ = 0.f;   // the way of the whole, and as it is held all round (WellEdge::one)
    bool fresh_ = true;
    void ways(const Ground& g, bool one);
    float dt_ = 0.f;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0;
};

} // namespace dropglow
