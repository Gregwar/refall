#pragma once
// BLUEPRINT's subjects: five machines (and one staircase), modelled part by part, moving as they really do.
#include <string>
#include <vector>

#include "universes/blueprint/solid.hpp"

namespace blueprint {

enum Metal { STEEL, BRASS, COPPER, DARK, RED, BLUE, METALS };
enum Subject { CLOCK, RADIAL, GEARBOX, TURBINE, STAIR, SUBJECTS };

struct Part {
    int solid = 0;
    int metal = STEEL;
    vec3 apart;            // where the exploded view takes it (along its axis)
    float order = 0.f;     // when it is drawn and comes into place, 0..1
    bool cut = true;       // a section cuts it (never a shaft, a pin nor a tooth: the drafting convention)
};

// A machine: its axis Z, its size about 1 to 2 units of radius.
struct Machine {
    std::string title;             // "EPICYCLIC GEARBOX"
    std::vector<Solid> solids;
    std::vector<Part> parts;
    float radius = 1.f;            // its reach across the axis
    float z0 = -1.f, z1 = 1.f;     // along it
    void (*pose)(double turn, std::vector<mat4>& at, std::vector<float>& glow) = nullptr; // at a time in bars
    std::vector<vec2> circles;     // construction circles about the axis (radius, 1: a center line)
    std::vector<vec4> rounds;      // others: x, y, radius
};

Machine makeMachine(int subject);

} // namespace blueprint
