#pragma once
// ARCHITECT's yard: the blocks of the cleared rows as rigid bodies (qu3e, as WHITE ROOM's cubes). They are thrown out
// from behind the well, tumble, bounce, roll and come to rest in a heap on either side of it, on the ground and on each
// other; the cranes take them from there, and what lay on one that is gone settles again (yard.cpp).
#include <memory>
#include <vector>

#include "mathutil.hpp"

class q3Scene;
class q3Body;

namespace arch_yard {

struct Block {
    q3Body* body = nullptr;
    int layers = 0;            // its collision layers (see GHOST in yard.cpp)
    int ghost = 0;             // come down inside blocks lying there: a layer of its own until it is clear of them
    float busy = 0.f;          // seconds moving since it last froze
    bool flying = false;       // behind the well: through anything
    bool frozen = false;       // long at rest: a static body (it wakes when what holds it moves)
    float still = 0.f;         // seconds still
    float lain = 0.f;          // seconds it has lain at rest
    vec3 p0, p1;               // the last two steps' centres (drawn in between)
    vec4 q0, q1;               // ... and orientations (quaternions)
    vec3 ext;                  // half size of its bounding box
    vec3 rest;                 // where it last lay still (moving off it wakes the frozen ones it held)
    int type = 0, side = 0;    // its piece; the heap it is thrown to (0 left, 1 right)
    int id = 0;                // its number, for the cranes
    float seed = 0.f;
    float drop = 0.f;          // how much of the drop's color it has (World::thrownAt)
    bool settled = false;      // it has lain once: its color stays as it is
    float gone = 0.f;          // over the yard's cap: 0 .. 1 it shrinks away
};

class Yard {
public:
    Yard();
    ~Yard();
    // An empty yard. Nothing comes nearer the camera than `front`, nor stays behind the well or against its sides as they are
    // seen (it would look like a part of the stack): `clear`, how far from its middle a block may lie, on the well's plane,
    // seen from `eye` before it.
    void place(float front, float clear, float eye);
    // A block thrown out of the well at `from`, to land about `to`, `up` its upward kick.
    void throwOut(const vec3& from, const vec3& to, float up, const vec3& spin, int type, float seed, int side, float drop);
    void turn(float k);                       // the drop's color on those still on their way
    void step(float dt);
    void take(size_t i);                      // off the heap: what lay on it settles again
    bool exposed(size_t i) const;             // nothing lies on it
    void pose(size_t i, vec3& p, vec4& q) const; // between the last two steps
    const std::vector<Block>& blocks() const { return b_; }
    static constexpr int CAP = 220;

private:
    std::vector<Block> b_;
    std::unique_ptr<q3Scene> world_;
    float acc_ = 0.f, clearX_ = 7.2f, eyeZ_ = 35.f;
    int ghostSeq_ = 0, idSeq_ = 0;
    void make(Block& e, bool dynamic, const vec3& v, const vec3& w);
    void wake(const Block& m, bool hard);
    void land(size_t i);
    void drop(size_t i); // its body and its layer given back
};

} // namespace arch_yard
