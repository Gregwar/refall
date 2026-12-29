#pragma once
// LIBRARY's drops: two, one drawn for each drop of the song, never the same twice running. Each is one continuous move of
// the room and its camera from the usual view, made ahead of the drop (MusicState::toDrop) so that all is in place on its
// first beat, held for the section, and back the same way; nothing is swapped.
//
//   PAPER SAILS      the camera comes down to the water as a sea rises round the room, a ship now: a hull, two masts, sails
//                    made of pages. The swell runs under her with the beats; the first great wave breaks on the hit, one a
//                    bar after it, left and right in turn, the sails filling
//   ENDLESS SHELVES  the camera comes in over the floor and tips up: on top of the walls the shelves go on growing, case
//                    after case, closing round into a well of books without end, a color a floor. On the hit its floors
//                    start to turn, a notch a beat, one way and the other like a lock's rings, and the eye rises in it
#include <algorithm>
#include <cmath>
#include <vector>

#include "ugl.hpp"
#include "universes/library/library.hpp"

struct LibraryUniverse::Drop {
    enum Which { PAPER_SAILS, ENDLESS_SHELVES, COUNT };
    explicit Drop(LibraryUniverse& lib) : u(lib) {}
    ~Drop();
    void init();
    void update(const MusicState& m, bool playing, float step);
    bool away() const { return how == AWAY; }                      // the usual view: nothing here is drawn
    bool sails() const { return how != AWAY && which == PAPER_SAILS; }
    bool shelves() const { return how != AWAY && which == ENDLESS_SHELVES; }
    bool roomSeen() const { return !(shelves() && s >= 1.f && rise > 2.6f); }  // (else well below us)

    // the frame's steps, in their order (LibraryUniverse::render)
    void camera();      // the room's camera moved (its usual one just set)
    void props();       // the ship's parts, the spray, among the room's moving instances
    void sky();         // under everything, in the backdrop's place
    void world();       // after the room, in its depth: the shelves, the sea, the paper
    float faint(const vec3& p) const;  // a cleared line's book and its light near this camera: 1 as ever .. 0

    // a new song (the screen is dark): the usual view, the drops drawn from its seed (the same ones each time it is replayed)
    void song(uint64_t seed);
    void show(uint64_t seed, int k) { song(seed); which = k % COUNT; } // (the kth one next)

private:
    LibraryUniverse& u;
    Rng draw{1};
    int which = 0;      // the one on its way, on, or going back; else the next to come
    int last = -1;      // the last one seen
    void pick();

    // ---- The move, s: 0 the usual view .. 1 there. Foreseen, it leaves on a beat and eases in and out to be there on the
    // hit, by the song's clock; a drop not foreseen sends it off from the hit, on a spring. Whatever calls it back or on
    // takes it over at the place, the speed and the push it has.
    enum How { AWAY, COMING, SPRING, THERE, BACK };
    How how = AWAY;
    float s = 0.f, v = 0.f, a = 0.f;
    float p[6] = {}, len = 1.f, at = 0.f;           // the eased course: s along it, its length, where on it
    float rate = 1.f, lastTo = -1.f;                // the song's seconds in one of ours; toDrop the frame before
    bool on = false, fresh = false;                 // in the drop's section; a move just begun
    double b0 = 0.0;
    float dt = 0.f;
    float beat = 0.f;                               // beats since the hit (before it, to it: negative)
    float swell = 0.f;                              // the same, never jumping (a drop close after another)
    float alive = 0.f, hop = 0.f;                   // the drop itself, eased; a soft pulse on each beat
    void course(float to, float T);
    void along(float t);
    float wayTime() const, backTime() const;        // how long the way there and the way back are (seconds, about)

    // ---- What both draw with
    struct Sheet { float c[4], x[4], y[4], col[4]; };
    std::vector<Sheet> sheets;
    void sheet(const vec3& c, const vec3& X, const vec3& Y, float bend, float sag, const vec3& col, float lines, float seed);
    static Inst solid(const vec3& c, const vec3& X, const vec3& Y, const vec3& Z, const vec3& col, int mat, float p0 = 0.f);
    void toon(GLuint prog) const;
    static void grid(int nx, int ny, GLuint& vb, GLuint& ib, GLsizei& count);
    GLuint progSheet = 0, progSea = 0, progSky = 0;
    GLuint sheetVao = 0, sheetMesh = 0, sheetIdx = 0, sheetInst = 0, seaVao = 0, seaMesh = 0, seaIdx = 0;
    GLsizei sheetN = 0, seaN = 0;
    Rng rng{0x5A115};

    // ---- PAPER SAILS
    struct Spray { vec3 p, v; float r, t; };
    struct Leaf { vec3 p, v, axis; float a, w, size, t, seed; };
    std::vector<Spray> spray;
    std::vector<Leaf> leaves;
    vec3 eyeS, fwdS, rightS, upS;                   // the sea's camera (the room's moves with the ship)
    mat4 vpS;
    float roll = 0.f, pitch = 0.f, heave = 0.f;
    float seaK = 0.f, seaY = -99.f, seaReach = 0.f; // the swell's height, the water's level, how far it shows
    float bigX = 0.f, big = 0.f;                    // the great wave
    int lastBeat = -1;
    vec3 shipAx[3];
    vec3 toShip(const vec3& q) const;
    vec3 unspread(const vec3& q) const;
    void sailsCamera();
    void ship();
    void sea();

    // ---- ENDLESS SHELVES
    static constexpr float WELL_R = 6.4f, FLOOR_H = 3.5f, WELL_Z = 1.2f;
    static constexpr int CASES = 14, FLOORS = 12, HUES = 6;
    static constexpr int HUE[HUES] = {4, 6, 1, 3, 5, 2};  // the floors' colors, as the pieces' (round the wheel, from red)
    enum { B_CYL = HUES, B_DOME = HUES + 1, B_COUNT = HUES + 2 };
    GLuint wellVao[B_COUNT] = {}, wellVbo[B_COUNT] = {};
    size_t wellN[B_COUNT] = {};                     // a floor: its boxes in each color, its round parts
    int wellVariant = -1;
    float turning = 0.f;                            // the beats they have turned for since the hit (the last one finished)
    float rise = 0.f, riseV = 0.f;                  // how high in it (floors)
    void buildWell();
    void buildFloor(int hue, std::vector<Inst>& boxes, std::vector<Inst>* cyls, std::vector<Inst>* domes);
    float notch[HUES * 2] = {}, turned[HUES * 2] = {}; // each floor's turn, in half cases; what it had at the hit
    vec3 wellFog() const;                           // the light it is lost in, far up
    float wellBase() const;                         // where its first floor stands: on the walls
    void shelvesCamera();
    void well();
};
