#include "handling.hpp"

#include <algorithm>
#include <cmath>

Handling::Range Handling::range(Row r) {
    switch (r) {
    case ARR: return {0, 100, 1};
    case DAS: return {30, 400, 5};
    case DCD: return {0, 200, 5};
    default: return {SDF_LEAST, SDF_MOST, 1};
    }
}

void Handling::change(Row r, int steps, bool fast) {
    if (!steps) return;
    const Range g = range(r);
    if (r == SDF) { // (the steady one, then the factors, then at once)
        const int n = SDF_MOST - SDF_LEAST + 2;
        const int at = sdf == SDF_STEADY ? 0 : sdf >= SDF_INSTANT ? n : sdf - SDF_LEAST + 1, to = std::clamp(at + steps * (fast ? 3 : 1), 0, n);
        sdf = to == 0 ? SDF_STEADY : to == n ? SDF_INSTANT : SDF_LEAST + to - 1;
        return;
    }
    int& v = r == ARR ? arr : r == DAS ? das : dcd;
    const int by = g.step * (fast ? (r == ARR ? 4 : 3) : 1);
    v = std::clamp(v + steps * by, g.least, g.most);
}

float Handling::place(Row r) const {
    const Range g = range(r);
    if (r == SDF) return sdf == SDF_STEADY ? 0.f : sdf >= SDF_INSTANT ? 1.f : (float)(sdf - SDF_LEAST + 1) / (float)(SDF_MOST - SDF_LEAST + 2);
    return (float)((r == ARR ? arr : r == DAS ? das : dcd) - g.least) / (float)(g.most - g.least);
}

std::string Handling::say(Row r) const {
    if (r == SDF) return sdf == SDF_STEADY ? "30 ROWS/S" : sdf >= SDF_INSTANT ? "INSTANT" : "x" + std::to_string(sdf);
    return std::to_string(r == ARR ? arr : r == DAS ? das : dcd) + " MS";
}

void Handling::clamp() {
    for (Row r : {ARR, DAS, DCD}) {
        int& v = r == ARR ? arr : r == DAS ? das : dcd;
        v = std::clamp(v, range(r).least, range(r).most);
    }
    if (sdf < SDF_LEAST) sdf = sdf > 0 ? SDF_LEAST : SDF_STEADY;
    else if (sdf > SDF_MOST) sdf = SDF_INSTANT;
}

namespace {
// What the game did before there was a choice: a direction's clock starts at the frame that passes USUAL_WAIT, that frame counted,
// the soft drop's at the press. (At 60 frames a second the first repeat comes 150 ms after the press, as DAS says; at others up
// to a hundredth of a second later.)
constexpr float USUAL_WAIT = 0.13f, USUAL_EACH = 0.033f;
} // namespace

int HeldKeys::step(Key k, bool down, bool was, float dt, float fall) {
    State& s = k_[k];
    if (!down || !was) {
        s = State{};
        s.next = h_.das * 1e-3;
        // (pressed: a step at once; the soft drop that goes to the floor, all of them)
        return !down ? 0 : k == DOWN && h_.sdf >= Handling::SDF_INSTANT ? FLOOR : 1;
    }
    s.held += dt;
    int n = 0;
    if (k == DOWN) {
        if (h_.sdf >= Handling::SDF_INSTANT) return FLOOR;
        // (a factor counts the fall itself, that goes on under it)
        const float each = h_.sdf == Handling::SDF_STEADY ? USUAL_EACH : 1.f / (std::max(0.1f, fall) * (float)(h_.sdf - 1));
        s.acc += dt;
        while (s.acc >= each && n < FLOOR) { s.acc -= each; n++; }
        if (n == FLOOR) s.acc = 0.f;
        return n;
    }
    if (usual()) {
        if (s.held >= USUAL_WAIT) {
            s.acc += dt;
            while (s.acc >= USUAL_EACH) { s.acc -= USUAL_EACH; n++; }
        }
        return n;
    }
    constexpr double EVEN = 1e-5; // (a step due on the frame itself, whatever the sum of the frames' lengths lost)
    if (s.held + EVEN < s.next) return 0;
    if (h_.arr == 0) return WALL;
    const double each = h_.arr * 1e-3;
    n = (int)std::floor((s.held + EVEN - s.next) / each) + 1;
    s.next += n * each;
    return n;
}

void HeldKeys::cut() {
    if (h_.dcd == 0) return;
    for (Key k : {LEFT, RIGHT})
        if (repeats(k)) k_[k].next = std::max(k_[k].next, k_[k].held + h_.dcd * 1e-3);
}
