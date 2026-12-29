// BRUTALIST's two drops, in turn:
//
//   DRAWERS: the facades are drawers of concrete: their bays slide out of the walls and back on the beats.
//   MONOLITHS: rows of piers shoot up out of the plaza on both sides, their heights played on the beats like an organ.
//
// All of it moves boxes: the facade's by groups (uGroup, a few uniforms: nothing uploaded), the piers and the modules
// among the boxes of the frame. Their shadows do the rest: the light stays the same.
#include <algorithm>
#include <cmath>

#include "universes/brutalist/brutalist.hpp"
#include "universes/brutalist/world.hpp"

using namespace brutalist_world;

namespace {

// Heavy things let go at once, a little past their place and back: 0 .. 1 over u 0 .. 1.
float lock(float u) {
    u = saturate(u);
    const float k = u - 1.f;
    return 1.f + 2.1f * k * k * k + 1.1f * k * k;
}
static_assert(GROUPS == 37, "shaders.hpp: uGroup's size, and the last one (35.5)");

// ---- DRAWERS: how far out (0 .. 1) a bay stands on beat n: a checkerboard, a stair running along the facade, whole
// columns marching away from the well, whole storeys.
float drawer(int col, int row, int n) {
    if (n < 0) return 0.f;
    const int bar = n < 4 ? 0 : 1 + (n / 4 - 1) % 3;
    switch (bar) {
    case 0: return (col + row + n) % 2 ? 0.f : 0.62f;
    case 1: return (float)((col + row + n) % 4) / 3.f * 0.85f;
    case 2: return (col - n % 3 + 3) % 3 ? 0.08f : 1.f;
    default: return (row + n) % 2 ? 0.f : 1.f - 0.07f * col;
    }
}
float drawerAt(float beat, int col, int row) {
    const float t = std::max(0.f, beat - 0.045f * col);
    const int n = (int)std::floor(t);
    return lerpf(drawer(col, row, n - 1), drawer(col, row, n), lock((t - n) / 0.7f));
}

// ---- MONOLITHS: the height of a pier on beat n, over the ground: a valley opened round the well, every other pier
// struck in turn; a crest running outwards; two stairs crossing; the whole organ.
constexpr int PIER_ROWS = 3, PIER_COLS = 8;
float pier(int col, int row, int n) {
    if (n < 0) return 0.f;
    const int bar = n < 4 ? 0 : 1 + (n / 4 - 1) % 3;
    const float back = 3.6f * row; // (the farther ones taller: each row shows over the one before)
    switch (bar) {
    case 0: return 3.5f + back + 1.1f * col + ((col + row + n) % 2 ? 0.f : 6.5f);
    case 1: { const int d = std::abs((col - 2 * n + 16) % 8 - 4); return 3.f + back + (d >= 3 ? 14.f : d == 2 ? 7.f : 1.f); }
    case 2: return 3.f + back + 2.4f * ((row % 2 ? col + n : 15 - col + n) % 8);
    default: return (n % 2 ? 3.f : 9.f) + back + ((col / 2 + n) % 2 ? 12.f : 2.f) + 0.5f * col;
    }
}
float pierAt(float beat, int col, int row) {
    const float t = std::max(0.f, beat - 0.012f * col - 0.02f * row);
    const int n = (int)std::floor(t);
    return lerpf(pier(col, row, n - 1), pier(col, row, n), lock((t - n) / 0.7f));
}

} // namespace

// The drop's own clock: beats since the hit; `dropOut_` 1 in the drop, down to 0 as everything goes back to its place.
void BrutalistUniverse::stepDrop(bool isDrop, float dt) {
    if (isDrop && !dropWas_) {
        dropBeat0_ = std::round(beat_);
        // one, then the other; the song tells which comes first
        dropKind_ = (seed_ + (uint64_t)dropCount_++) % 2 ? MONOLITHS : DRAWERS;
    }
    dropWas_ = isDrop;
    dropOut_ = isDrop ? 1.f : std::max(0.f, dropOut_ - dt / 1.6f);
    drawers_ = dropKind_ == DRAWERS ? smoothstepf(0.f, 1.f, dropOut_) : 0.f;
    const float b = std::max(0.f, beat_ - dropBeat0_);
    for (int r = 0; r < BAY_ROWS; r++)
        for (int c = 0; c < BAY_COLS; c++) group_[G_BAY + r * BAY_COLS + c] = drawers_ > 0.f ? 10.5f * drawers_ * drawerAt(b, c, r) : 0.f;
}

// (what stands behind the HUD changes at once: the letters follow it at once)
HudInk BrutalistUniverse::hudInk(const HudText& h) {
    HudInk k = Universe::hudInk(h);
    k.quick = dropOut_ > 0.f;
    return k;
}

float BrutalistUniverse::moduleOut(const Module& m) const {
    // (far off, and few of them at first: they come out twice as far)
    return drawers_ > 0.f ? 25.f * drawers_ * drawerAt(std::max(0.f, beat_ - dropBeat0_), m.col, m.level + 1) : 0.f;
}

void BrutalistUniverse::dropBoxes(std::vector<Box>& out) {
    if (dropOut_ <= 0.f || dropKind_ != MONOLITHS) return;
    const float b = std::max(0.f, beat_ - dropBeat0_), k = smoothstepf(0.f, 1.f, dropOut_);
    for (int side = -1; side <= 1; side += 2)
        for (int row = 0; row < PIER_ROWS; row++)
            for (int col = 0; col < PIER_COLS; col++) {
                const float h = pierAt(b, col, row) * k;
                if (h <= 0.f) continue;
                // cast whole, it comes up out of the ground (its texture with it)
                const float half = 18.f, tone = 0.78f + 0.22f * ((col * 5 + row * 3) % 4) / 3.f;
                const vec3 c(side * (11.4f + 1.4f * row + 3.5f * col), Y_G + h - half, -5.6f - 4.4f * row);
                box(out, c, vec3(1.45f, half, 1.45f), pal_.conc * tone, M_CONC + 16 * G_LOCAL, 0, (float)((col + 2 * row) % 3), 0.8f, 0.13f * col + 0.31f * row);
            }
}
