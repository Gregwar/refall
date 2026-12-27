#pragma once
// ORBITAL STATION's drops: three, one drawn for each drop of the song, never the same twice running. Each is one
// continuous move of the station and its camera from the usual view, made ahead of the drop so that all is in place on its
// first beat, held for the section, and back; nothing is swapped. The hit has its own answer in the settled scene.
//
//   RING OF DAWN      the station falls back round to the night side, climbing: the planet rises before it and its air
//                     shows all round as a ring; on the hit the sun slips behind the rim and the ring lights up
//   ICE RINGS         the station climbs and leans over into the planet's rings: the globe swings to the left, the plain
//                     of ice comes in from the right; on the hit the sunlight comes over it, its boulders drift by
//   EYE OF THE STORM  the station flies on over the planet and tips to look straight down: a hurricane comes up over the
//                     horizon and settles below, its eye under the well; on the hit it starts to turn, a glow runs round it
//
// While the station is small by the planet, it travels with its camera: the planet, the sun and the stars move (the
// sky's camera, Drop::cam). Once it reaches over the planet (the elevator, the rings round it), the camera itself goes.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "ugl.hpp"
#include "universes/orbital/orbital.hpp"

struct OrbitalUniverse::Drop {
    enum Which { RING_OF_DAWN, ICE_RINGS, EYE_OF_THE_STORM, COUNT };
    struct Cam { vec3 E, L, R, U; };  // the sky's camera, from the planet's center (meters)
    int which = -1;                   // the one on its way, on, or going back; else the last one seen
    Rng draw{1};                      // (seeded by the song: the same drops each time it is replayed)
    // the move, 0 the usual view .. 1 there
    float s = 0.f, v = 0.f;
    bool on = false, whole = false;   // whole: the station's own camera goes (chosen as a move starts)
    static constexpr float BACK_T = 2.4f; // the way back (seconds)
    float sunk = 0.f, lit = 0.f;      // the hit's own event, 0 .. 1: the sun gone behind the planet, the light come
    float pace = 0.3f;
    double b0 = 0.0;
    float hit = 0.f, bar = 0.f;       // soft pulses on each beat, on each bar
    float go = 0.f;                   // seconds there, a little faster on the beats
    int lastBeat = -1;
    float dt = 0.f;
    Cam cam{};
    vec3 sunDir{0, 1, 0}, litDir{0, 1, 0}; // (the sky's)
    float sunVis = 1.f, sunOut = 0.f;
    vec3 stormY{0, 1, 0}, stormZ{0, 0, 1}, stormSun{0, 1, 0}; // the storm's place: up, toward us; its light
    float reach = -1.f;               // how much farther off the station is seen whole from above
    vec4 turned;                      // the turn from the usual view to the one there (turnTo)
    vec3 keyDir{0, 1, 0}, keyC{1.f}, cellFill{0.f};
    struct Bolt { float x = 0, z = 0, k = 0, r = 1, age = 9.f, r0 = 1.5f, an = 0, run = 0, lit = 0; };
    Bolt bolts[4];
    int nextBolt = 0;
    Rng rng{0x5EED};
    GLuint progStorm = 0, progDawn = 0, progSheet = 0, progIce = 0;
    GLuint iceVao[2] = {}, iceVbo[2] = {}, iceInst[2] = {};
    GLsizei iceVerts[2] = {}, iceCount[2] = {};
    vec3 ringN{0, 1, 0}, ringF{0, 0, 1}, lamp{0, 1, 0}; // the rings' plane, the way along it, the light on them
    float over = 0.f;                                  // how high over it we are (planet radii)

    ~Drop() {
        for (GLuint p : {progStorm, progDawn, progSheet, progIce})
            if (p) glDeleteProgram(p);
        for (int m = 0; m < 2; m++) {
            if (iceVao[m]) glDeleteVertexArrays(1, &iceVao[m]);
            if (iceVbo[m]) glDeleteBuffers(1, &iceVbo[m]);
            if (iceInst[m]) glDeleteBuffers(1, &iceInst[m]);
        }
    }
    void init();
    // the next one: any but the last (test hook: REFALL_ORBITAL_DROP=1..3 keeps to one, in the order above)
    void pick();

    void makeIce(int m);

    // ---- The move. Foreseen (MusicState::toDrop), it leaves on a beat and eases in and out to be there on the hit, by
    // the song's clock; a drop not foreseen sends it off from the hit, on a spring. Whatever calls it back or on takes it
    // over at the place, the speed and the push it has.
    enum How { AWAY, COMING, SPRING, THERE, BACK };
    How how = AWAY;
    float a = 0.f;                                  // its push (with s and v, by the clock it runs on)
    float p[6] = {}, len = 1.f, at = 0.f;           // the eased course: s along it, its length, where on it
    float rate = 1.f, lastTo = -1.f;                // the song's seconds in one of ours; toDrop the frame before
    float since = 0.f;                              // since the hit
    void course(float to, float T) {
        const float d = to - s, T2 = T * T, T3 = T2 * T;
        p[0] = s; p[1] = v; p[2] = 0.5f * a;
        p[3] = (20.f * d - 12.f * v * T - 3.f * a * T2) / (2.f * T3);
        p[4] = (-30.f * d + 16.f * v * T + 3.f * a * T2) / (2.f * T3 * T);
        p[5] = (12.f * d - 6.f * v * T - a * T2) / (2.f * T3 * T2);
        len = T;
        at = 0.f;
    }
    void along(float t) {
        at = std::clamp(t, 0.f, len);
        const float t1 = at, t2 = t1 * t1, t3 = t2 * t1;
        s = p[0] + p[1] * t1 + p[2] * t2 + p[3] * t3 + p[4] * t2 * t2 + p[5] * t3 * t2;
        v = p[1] + 2.f * p[2] * t1 + 3.f * p[3] * t2 + 4.f * p[4] * t3 + 5.f * p[5] * t2 * t2;
        a = 2.f * p[2] + 6.f * p[3] * t1 + 12.f * p[4] * t2 + 20.f * p[5] * t3;
    }

    void update(bool drop, const MusicState& m, bool playing, float step, bool planetScale);
};
