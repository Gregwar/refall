#pragma once
// BLUEPRINT's parts as solids: closed meshes made as a drafter's CAD would (profiles extruded, revolved, lofted), with
// the edges a pen draws: the sharp ones, and the smooth ones that only show where they are the solid's outline.
#include <vector>

#include "mathutil.hpp"

namespace blueprint {

using Loop = std::vector<vec2>;

struct Vert { float p[3], n[3]; };
// An edge: its ends, its two faces' normals, the pen's way along its chain (s0..s1 of it, begun at `start`, in `dur`, of
// the part's own drawing 0..1), the length run so far (for the dashes), its weight, and smooth (drawn as an outline only).
struct Edge { float a[3], b[3], n0[3], n1[3], s0, s1, start, dur, run, weight, smooth; };

struct Solid {
    std::vector<Vert> tri; // three by three
    std::vector<Edge> edges;
    int chains = 0;

    void append(const Solid& o, const mat4& m);
    // A profile (its outer loop, then its holes) from z0 to z1. `sharp`: the angle (degrees) from which a corner is an edge.
    void extrude(const std::vector<Loop>& loops, float z0, float z1, float sharp = 24.f, float weight = 1.f);
    // A closed profile (x: the radius, y: along Z), counterclockwise, turned about Z in n steps.
    void revolve(const Loop& prof, int n, float sharp = 24.f, float weight = 1.f);
    // (`ends`: their outlines drawn, or left out where a piece goes on into the next)
    // Sections with the same number of points, joined (a blade); `corners`: the points whose lines are edges.
    void loft(const std::vector<std::vector<vec3>>& sections, const std::vector<int>& corners, float weight = 1.f, bool ends = true);
    // A round bar along a path
    void tube(const std::vector<vec3>& path, float r, int n, float weight = 1.f, bool ends = true);
    void box(vec3 a, vec3 b);

private:
    void face(const vec3& a, const vec3& b, const vec3& c, const vec3& na, const vec3& nb, const vec3& nc);
    void quad(const vec3& a, const vec3& b, const vec3& c, const vec3& d, const vec3& na, const vec3& nb, const vec3& nc, const vec3& nd);
    void chain(const std::vector<vec3>& p, const std::vector<vec3>& n0, const std::vector<vec3>& n1, float start, float dur, float weight, bool smooth);
};

mat4 translate(float x, float y, float z);
mat4 scale(float s);
mat4 rotX(float a);
mat4 rotY(float a);
mat4 rotZ(float a);

Loop circle(float r, int n, vec2 c = {0, 0}, float a0 = 0.f);
// An involute gear's outline: N teeth of module m (pitch radius m N / 2), a tooth on angle 0. `inner`: the hole of a
// ring gear (its spaces, a tooth of the mating one on angle 0).
Loop gearLoop(int N, float m, bool inner = false);
// The spaces between `n` arms: sectors from r0 to r1, the arms `arm` wide, their corners rounded
std::vector<Loop> crossings(int n, float r0, float r1, float arm);
// A bar with round ends from a to b, of half widths ra and rb
Loop link(vec2 a, vec2 b, float ra, float rb, int n = 14);
// A regular polygon, a flat facing angle a0, `apothem` from the center
Loop polygon(int n, float apothem, float a0);

} // namespace blueprint
