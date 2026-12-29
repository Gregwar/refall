#pragma once
// ARCHITECT's site: the plan of the arena its cranes build out of the cleared blocks (every block's place, in the order
// they can be laid), and the trees of the land around it (site.cpp). World units: a cell of the well, about a metre; the
// ground is y = 0, the well stands at the origin, x to the right, z toward the camera.
#include <cmath>
#include <cstdint>
#include <vector>

#include "mathutil.hpp"

namespace arch_site {

struct Q { float x = 0, y = 0, z = 0, w = 1; };
inline Q qAxis(const vec3& axis, float ang) {
    const vec3 a = normalize(axis);
    const float s = std::sin(ang * 0.5f);
    return {a.x * s, a.y * s, a.z * s, std::cos(ang * 0.5f)};
}
inline Q qYaw(float ang) { return {0.f, std::sin(ang * 0.5f), 0.f, std::cos(ang * 0.5f)}; }
inline Q qMul(const Q& a, const Q& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline vec3 qRot(const Q& q, const vec3& v) {
    const vec3 u(q.x, q.y, q.z);
    return v + cross(u, cross(u, v) + v * q.w) * 2.f;
}
// The rotation taking +Y to the direction d.
inline Q qFromY(const vec3& d) {
    const vec3 n = normalize(d);
    const float c = n.y;
    if (c > 0.99999f) return Q{};
    if (c < -0.99999f) return qAxis(vec3(1, 0, 0), 3.14159265f);
    const vec3 ax = cross(vec3(0, 1, 0), n);
    return qAxis(ax, std::acos(std::max(-1.f, std::min(1.f, c))));
}

inline vec3 mixc(const vec3& a, const vec3& b, float t) { return a + (b - a) * t; }

enum Mesh { BOX = 0, SPHERE = 1, CYL = 2, CONE = 3, MESH_COUNT = 4 };
enum Mat { FOLIAGE = 5, BARK = 6, LATTICE = 7, STEEL = 8, FRAME = 11, LAMP = 12, CABLE = 14, FROND = 15, CONCRETE = 17, CACTUS = 19, BLOCK = 20 };

struct Part {
    vec3 c{0, 0, 0}, s{1, 1, 1};
    Q q;
    int mesh = BOX, mat = CONCRETE;
    vec3 col{1, 1, 1};       // linear
    float param = 0.f;       // foliage: its own tone
};

// The variant's palette for the site (linear colors).
struct Palette {
    vec3 concrete, leaf, leaf2, bark, crane;
    int flora = 0;              // 0 olive and cypress, 1 pines and birches, 2 palms, 3 cacti and agaves
};
// The land's trees, far and near.
std::vector<Part> scenery(const Palette& pal, uint64_t seed);

// ---------------------------------------------------------------- the arena's plan
constexpr float WELL_Y = 10.35f;     // the board's origin over the ground: the well stands on a low plinth
constexpr float BLOCK_S = 0.9f;      // a block, once out of the well (a cube)
constexpr float PITCH = 0.92f;       // from one block to the next along a course
constexpr float RADIUS = 30.f;       // the arena's inner face, round the well
constexpr int ARMS = 2, PIERS = 4;   // two arms, left and right of the well, of four piers each
constexpr float PIER_STEP = 5.f;     // from one pier to the next, in blocks (a pier is two wide)
constexpr float COURT = 34.f;        // the levelled court's radius

// A block's place.
struct Slot {
    vec3 c;       // its centre
    float yaw;    // it faces the well
    float u;      // where it is along the arena, 0 the left arm's far end .. 1 the right one's (what its colour follows)
};
// A bay, a pier and its share of the arches: its places in the order they are laid (each rests on the ones before it), one run of Plan::slots.
struct Bay {
    int arm = 0;       // 0 left, 1 right
    int first = 0, count = 0;
    bool extra = false; // the seats before the arena: once it is complete, for the rows still coming
};
struct Plan {
    std::vector<Slot> slots;
    std::vector<Bay> bays;
    int need = 0;      // the arena's blocks (the seats not counted)
    float angle0 = 0.f, step = 0.f; // the first pier's near side (radians from the well's back); a block's width
    int layers = 2;    // how thick it is, in blocks
    float top = 0.f;   // its height
};
// The arena for `blocks` blocks to come (it takes a little fewer: the last ones have to be laid before the song ends).
Plan makePlan(int blocks, float angle0);

} // namespace arch_site
