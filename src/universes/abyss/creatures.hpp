#pragma once
// ABYSS's living things, in 3D behind the board: the seabed and its few lights, the marine snow, one or two animals
// passing far off, and the giant that comes for a drop. Drawn into a multisampled layer of its own, then laid over the
// water, quiet behind the well and the columns.
//
// The drops: two, one drawn for each drop of the song (nextDrop). Either comes up out of the dark ahead of the hit,
// all but unlit; on the hit its light spreads along it; at the end the light goes out and it sinks back.
//   UNDER THE BELL  a medusa wider than the sea comes down over the board: her canals, her frilled mouth arms, her
//                   tentacles; the light goes round her margin and down them
//   LIT ARMS        an octopus of the deep opens its web behind the board; the light runs out along its suckers
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"

class AbyssCreatures {
public:
    enum Kind { MEDUSA, PARASOL, SQUID, OARFISH, WHALE, BELL, ARMS }; // (the last two: the drops' giants)
    // Where a variant takes place: who passes there, the seabed's shape, what grows on it.
    struct Scene {
        Kind a, b;
        float level, side, climb, relief; // the seabed: see uShape in GROUND_GLSL
        int grows, count;                 // see uCol there; how many colonies
    };
    struct Look {
        vec3 water, glow, glow2, snow;
        float boxes[3][4];   // the well, the columns
        float level;         // the song: 0 calm, 0.5 a verse, 1 a peak
        float light, there;  // the lights of the sea, the whole layer (1 .. 0: slow motion, a game over, a bridge)
    };
    bool init();
    void resize(int width, int height, vec2 viewC, vec2 viewH, float dist, float fovDeg);
    void destroy();
    // (for a rehearsal: which drop comes next; the passers two by two, false once all have been)
    void nextIs(int k) { which_ = 1 - (k & 1); }
    bool rare(int k);
    bool pale_ = false;
    void setScene(const Scene& s, uint64_t seed);
    // descent: how fast the water goes by (the dive of a song's setup)
    void step(bool drop, bool playing, const MusicState& m, float level, float descent, float dt, float wdt);
    void draw(const Look& k, GLuint sceneFbo);
    float drop() const { return drop_.s; }             // how much the drop's giant is there
    // The giant's light on the board: where from (y 1: above, 0: both sides), how much, the beat.
    vec4 lit() const { return {0.f, which_ == 0 ? 1.f : 0.f, shown_, pulse_}; }

    static constexpr int W = 128;                      // nodes along a curve

private:
    struct Grid { GLuint vao = 0, vbo = 0, ibo = 0; int n = 0; };
    enum { G_BELL, G_TENTACLE, G_FRILL, G_WEB, G_ARM, G_SUCKER, G_CIRRUS, G_OAR, G_DORSAL, G_PLUME, G_SQUID, G_FIN, G_EYE,
           G_SQUIDARM, G_WHALE, G_GROUND, G_LIFE, G_QUAD, G_COUNT };
    enum { P_BELL, P_TENTACLE, P_FRILL, P_WEB, P_ARM, P_SUCKER, P_CIRRUS, P_OAR, P_DORSAL, P_PLUME, P_SQUID, P_FIN, P_EYE,
           P_SQUIDARM, P_WHALE, P_GROUND, P_LIFE, P_SNOW, P_COUNT };
    // One of them this frame: its curves (the first, how many of its first sort), the beats it swims by, its light.
    struct Body {
        Kind kind = MEDUSA;
        int first = 0, n = 0;
        float beat = 0.f, life = 1.f, dim = 1.f, front = 9.f, there = 1.f; // see uLife, uDim, uFront, uEnv
        vec4 at{0, 0, 0, 1};
        float bell[4] = {}, len = 1.f;
    };
    struct Passer { Kind kind = MEDUSA; float x = 0, dir = 1, y = 0, z = 0, size = 1, t = 0, seed = 0; };
    static Grid grid(int nu, int nv);
    void drawGrid(int g, int count);
    GLuint use(int prog, const Body& b);
    int addCurve(const std::vector<vec3>& p, const std::vector<float>& r, vec3 n0, float e, const std::vector<vec3>* ns = nullptr);
    void upload();
    float halfWidth(float z) const { return viewH_.x * (eye_.z - z) / eye_.z; }
    void enter(Passer& p, int lane, float at);
    void addMedusa(Body b, bool parasol);              // b.at, b.bell set
    void addSquid(const Passer& p, Body b);
    void addOarfish(const Passer& p, Body b);
    void addWhale(const Passer& p, Body b);
    void addBell();
    void addArms();
    void drawBody(const Body& b, bool clear);          // what is solid of it, then what is clear

    Scene scene_{MEDUSA, SQUID, -13.f, 1.f, 10.f, 4.f, 1, 5};
    Look look_{};
    vec3 g1_, g2_, snowC_;                             // the two glows, evened out over the palettes
    uint64_t seed_ = 1;
    float seedF_ = 0.f, t_ = 0.f, sink_ = 0.f, level_ = 0.f, clock_ = 0.f;
    float col_[8][4] = {}, colAt_[8] = {};             // (colAt_: how far across the screen, -1 .. 1)
    Passer pass_[2];
    Rng rng_{1};

    // ---- The drop.
    DropMove drop_;
    Rng draw_{1};
    int which_ = -1;
    double base_ = 0;                                  // the beat of its hit
    float beats_ = 0.f, front_ = -1.f, glow_ = 0.f, shown_ = 0.f, pulse_ = 0.f, open_ = 0.f;

    int width_ = 1, height_ = 1;
    vec3 eye_;
    mat4 vp_;
    vec2 viewC_, viewH_;
    ugl::MsTarget ms_;
    ugl::Target flat_;
    GLuint curveTex_ = 0, comp_ = 0, progs_[P_COUNT] = {};
    Grid grids_[G_COUNT];
    std::vector<float> texels_;                        // two rows of W texels a curve
    std::vector<Body> bodies_;
};
