#pragma once
// The paper crane of ORIGAMI, folded from a square as a real one is: the square collapses into the preliminary base, the
// two petal folds make the bird base (both motions solved exactly: no facet stretches), the legs are narrowed, swung up
// into the neck and the tail, the head is folded, the wings come down.
#include <cmath>
#include <vector>

#include "mathutil.hpp"

namespace paper_crane {

// A facet: its corners in space and on the unfolded square (which tells its two sides apart); layers: how many sheets
// thick it is there; cut: the distance of each corner to the square's own edge (99: none near).
struct Facet {
    vec3 p[3];
    vec2 uv[3];
    float layers;
    float cut[3];
    bool solid = true; // both its sides the paper's colored one (two sheets back to back), else its white one shows
};

// The steps, each 0..1.
struct Pose {
    float collapse = 1.f, petal = 1.f, narrow = 1.f, swing = 1.f, head = 1.f, wings = 1.f;
    float flap = 0.f; // radians: the wings above (+) or under their rest
    float curl = 0.f; // the tips' lag behind the wing beat
};
constexpr float FOLD_STEPS = 6.f;
// The pose `f` steps in, 0 the open square .. FOLD_STEPS the crane.
Pose poseAt(float f);

// Local units: the square's half diagonal is sqrt(2); neck to +x, up +y, the near wing to +z.
void build(const Pose& k, std::vector<Facet>& out);

} // namespace paper_crane
