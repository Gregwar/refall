#pragma once
// SWISS POSTER's country: one landscape, built once on the CPU for every poster (the palettes and the seasons are the
// shaders'), and the railway through it. World units: a wagon is 2.3 long. x to the east, y up, z to the south, where the
// posters are composed from; the lake lies at y = 0.
#include <vector>

#include "mathutil.hpp"

namespace swiss {

// What a surface is made of (shaders.hpp: its tones).
enum Mat {
    M_GROUND, M_PEAK, M_STONE, M_WALL, M_ROOF, M_TIMBER, M_WINDOW, M_FIR, M_LARCH, M_BED, M_TUNNEL, M_CLOUD, M_PATH,
    M_WATER, M_DARK, M_LIVERY, M_CREAM, M_PAINT, M_PUFF, M_LAMP, M_SAIL, M_FIELD, MAT_COUNT
};
// What rises together as the poster is set up: far to near.
enum Class { C_FAR, C_GROUND, C_BUILT, C_TREES, C_SKY, CLASS_COUNT };

struct Vtx {
    vec3 p, n;
    float mat, u, v, k; // (k: a peak's snow line, over the poster's own)
    vec3 f;             // the form it belongs to: its haze is the whole form's, flat
    float cls;
};

struct Mesh {
    std::vector<Vtx> v;
    std::vector<unsigned> i;
    // where the next shapes go: turned by yaw, scaled, moved; their form's place, their class
    vec3 at{0.f}, form{0.f};
    float yaw = 0.f, scale = 1.f, cls = C_BUILT, k = 0.f;
    vec3 place(const vec3& p) const;
    vec3 turn(const vec3& n) const;
    unsigned add(const vec3& p, const vec3& n, int mat, float u = 0.f, float v = 0.f);
    // flat faces, turned to look toward `out`
    void tri(vec3 a, vec3 b, vec3 c, const vec3& out, int mat);
    void quad(const vec3& a, const vec3& b, const vec3& c, const vec3& d, const vec3& out, int mat, float u0 = 0.f, float u1 = 0.f, float v0 = 0.f, float v1 = 0.f);
    void box(const vec3& lo, const vec3& hi, int mat, int top = -1); // (no underside)
    void tube(const vec3& a, const vec3& b, float ra, float rb, int n, int mat, bool cap); // a round one from a to b
};

struct Inst { vec4 a, b, c; }; // place, scale | forward, height's scale | paint, paint, phase, kind

// The line: a loop seen in two stretches, joined by two tunnels: the upper one (from the tunnel over the gorge: the
// viaduct, the spiral hill, the high shelf) and the lakeside. s runs along the whole loop, 0 where the train comes
// out over the gorge.
struct Track {
    static constexpr float STEP = 0.5f, IN = 11.f, OUT = 13.f; // under the hill: from a way in, to the way out
    std::vector<vec3> p[2];    // each stretch's points every STEP
    std::vector<char> bridge[2];
    float len[2] = {};
    float total = 0.f;
    float helix0 = 0.f, helix1 = 0.f; // the spiral, along s
    struct At { vec3 pos, fwd; int side; float out; }; // side: the stretch it is on; out: how far outside its nearer mouth (negative: under the hill)
    // under the hill, the stretch whose tunnel it is seen from (prefer 0, 1; -1: the nearer)
    At at(float s, int prefer = -1) const;
    float wrap(float s) const { s = std::fmod(s, total); return s < 0.f ? s + total : s; }
    vec3 on(int side, float d, vec3* fwd = nullptr) const; // (straight on beyond its ends)
};

struct Landscape {
    Mesh land, built, tunnel, clouds; // the ground and the peaks; the line and the houses; the tunnels' inside; the sky's
    Mesh fir, loco, coach, balloon, puff, boat; // drawn many times
    std::vector<Inst> firs;
    std::vector<vec3> glints;         // the light's touches on the lake
    Track track;
    vec3 hill;                        // the spiral hill's middle
    // the ground's height (the line's cuttings in it), from the mesh's own grid
    float ground(float x, float z) const;
    bool hides(const vec3& eye, const vec3& at) const; // the ground between them
    std::vector<float> grid;
};
const Landscape& landscape(); // (built at its first use)

} // namespace swiss
