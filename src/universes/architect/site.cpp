// ARCHITECT's site: the arena's plan, course by course, and the trees around it (see site.hpp).
//
// The arena: two curved arms embracing the well, like the wings of an amphitheatre: four piers each, arcades between them in
// storeys, each lower than the one under it, stepping down from their far ends toward the well. A storey is some courses of
// pier, two blocks wide, then three courses reaching half a block further each toward its neighbours: the arch closes by
// steps, each block resting on half of the one under it, so it can be laid block by block with nothing holding it up.
// Where there is no neighbour the pier goes straight up. The storeys over the ground's stand back, a terrace before them.
#include "universes/architect/site.hpp"

#include <algorithm>

namespace arch_site {

namespace {

float hashf(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return (x & 0xFFFFFF) / 16777216.f;
}

Part shape(int mesh, const vec3& c, const vec3& s, int mat, const vec3& col, const Q& q = Q{}) {
    Part p;
    p.c = c;
    p.s = s;
    p.q = q;
    p.mesh = mesh;
    p.mat = mat;
    p.col = col;
    return p;
}
// A rod from a to b (a cylinder or a box), of the given thickness.
Part rod(int mesh, const vec3& a, const vec3& b, float w, int mat, const vec3& col) {
    const vec3 d = b - a;
    return shape(mesh, (a + b) * 0.5f, vec3(w, length(d), w), mat, col, qFromY(d));
}

// ---------------------------------------------------------------- trees and plants (parts around a base point)
void olive(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    const float a = hashf(seed) * 6.28f;
    const vec3 lean(std::cos(a) * 0.5f, 1.f, std::sin(a) * 0.5f);
    const vec3 k1 = b + vec3(lean.x * 0.6f, 1.3f, lean.z * 0.6f) * s;
    o.push_back(rod(CYL, b, k1, 0.42f * s, BARK, P.bark));
    o.push_back(rod(CYL, k1, k1 + vec3(-0.5f, 1.1f, 0.3f) * s, 0.26f * s, BARK, P.bark));
    o.push_back(rod(CYL, k1, k1 + vec3(0.6f, 1.0f, -0.3f) * s, 0.24f * s, BARK, P.bark));
    for (int i = 0; i < 6; i++) {
        const float u = hashf(seed * 7 + i), v = hashf(seed * 13 + i), w = hashf(seed * 29 + i);
        const vec3 c = k1 + vec3((u - 0.5f) * 3.0f, 1.3f + v * 1.2f, (w - 0.5f) * 2.6f) * s;
        const float r = (1.5f + 0.7f * v) * s;
        Part p = shape(SPHERE, c, vec3(r * 1.25f, r * 0.8f, r * 1.2f), FOLIAGE, i % 2 ? P.leaf : P.leaf2);
        p.param = u;
        o.push_back(p);
    }
}
void cypress(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    o.push_back(rod(CYL, b, b + vec3(0, 1.0f * s, 0), 0.3f * s, BARK, P.bark));
    const vec3 dark = P.leaf2 * 0.55f;
    Part p = shape(SPHERE, b + vec3(0, 4.2f * s, 0), vec3(1.7f, 8.0f, 1.7f) * s, FOLIAGE, dark);
    p.param = hashf(seed);
    o.push_back(p);
    o.push_back(shape(SPHERE, b + vec3(0.15f, 6.4f * s, 0.1f), vec3(1.2f, 4.0f, 1.2f) * s, FOLIAGE, dark * 1.1f));
}
void umbrellaPine(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    // a stone pine: a tall leaning trunk forking into a few limbs, a wide flat dome of clumps on them
    const float lean = (hashf(seed) - 0.5f) * 2.f;
    const vec3 fork = b + vec3(lean, 6.5f, 0.f) * s;
    o.push_back(rod(CYL, b, fork, 0.45f * s, BARK, P.bark));
    for (int i = 0; i < 9; i++) {
        const float u = hashf(seed * 3 + i), v = hashf(seed * 5 + i);
        const float a = 6.2831f * i / 9.f + u;
        const float rr = i == 0 ? 0.f : (1.6f + 2.4f * v);
        const vec3 c = fork + vec3(std::cos(a) * rr * 1.2f, 2.3f + (1.f - rr / 4.f) * 0.9f + u * 0.4f, std::sin(a) * rr * 0.9f) * s;
        if (i % 2 == 1) o.push_back(rod(CYL, fork, c - vec3(0, 0.5f * s, 0), 0.18f * s, BARK, P.bark));
        Part p = shape(SPHERE, c, vec3(3.0f + u, 1.5f + 0.4f * v, 2.8f + v) * s, FOLIAGE, (i % 3 ? P.leaf2 : P.leaf2 * 1.25f) * 0.85f);
        p.param = u;
        o.push_back(p);
    }
}
void fir(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    o.push_back(rod(CYL, b, b + vec3(0, 2.f * s, 0), 0.35f * s, BARK, P.bark));
    const vec3 g = P.leaf2 * (0.55f + 0.2f * hashf(seed));
    for (int i = 0; i < 4; i++) {
        const float y = (1.3f + i * 2.1f) * s, r = (3.6f - i * 0.75f) * s;
        Part p = shape(CONE, b + vec3(0, y + 1.6f * s, 0), vec3(r, 3.6f * s, r), FOLIAGE, g * (1.f + 0.06f * i));
        p.q = qYaw(hashf(seed + i) * 6.f);
        o.push_back(p);
    }
}
void birch(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    const vec3 top = b + vec3((hashf(seed) - 0.5f) * 0.8f, 6.f, 0.f) * s;
    o.push_back(rod(CYL, b, top, 0.28f * s, BARK, vec3(0.75f, 0.72f, 0.68f)));
    for (int i = 0; i < 5; i++) {
        const float u = hashf(seed * 3 + i), v = hashf(seed * 5 + i);
        Part p = shape(SPHERE, top + vec3((u - 0.5f) * 2.4f, -1.2f + v * 2.2f, (v - 0.5f) * 2.f) * s,
                       vec3(2.2f, 2.4f, 2.1f) * s * (0.8f + 0.3f * u), FOLIAGE, i % 2 ? P.leaf : P.leaf2);
        p.param = u;
        o.push_back(p);
    }
}
void palm(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    const float a = hashf(seed) * 6.28f, bend = 0.12f + 0.12f * hashf(seed + 9);
    vec3 p0 = b;
    const int SEG = 6;
    const float H = 8.5f * s;
    vec3 dir(0, 1, 0);
    for (int i = 0; i < SEG; i++) {
        const float u = (i + 1.f) / SEG;
        const vec3 p1 = b + vec3(std::cos(a) * bend * u * u * H, u * H, std::sin(a) * bend * u * u * H);
        o.push_back(rod(CYL, p0, p1, (0.42f - 0.12f * u) * s, BARK, P.bark * (i % 2 ? 1.f : 0.9f)));
        dir = p1 - p0;
        p0 = p1;
    }
    const int F = 11;
    for (int i = 0; i < F; i++) {
        const float az = 6.2831f * i / F + hashf(seed * 3 + i) * 0.4f;
        const float up = 0.35f - 0.5f * hashf(seed * 7 + i);
        vec3 q0 = p0;
        for (int k = 0; k < 2; k++) {
            const float droop = up - 0.55f * k;
            const vec3 d(std::cos(az) * std::cos(droop), std::sin(droop), std::sin(az) * std::cos(droop));
            const float len = (k == 0 ? 2.4f : 2.2f) * s;
            Part f;
            f.mesh = BOX;
            f.mat = FROND;
            f.col = k == 0 ? P.leaf : P.leaf * 0.92f;
            f.s = vec3(len, 0.04f * s, 1.5f * s);
            f.c = q0 + d * (len * 0.5f);
            // the frond's length along +x, turned to d, its blade flat
            f.q = qMul(qYaw(-az), qAxis(vec3(0, 0, 1), droop));
            f.param = (float)k;
            o.push_back(f);
            q0 = q0 + d * len;
        }
    }
}
void bush(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    for (int i = 0; i < 3; i++) {
        const float u = hashf(seed * 3 + i), v = hashf(seed * 11 + i);
        Part p = shape(SPHERE, b + vec3((u - 0.5f) * 1.6f, 0.6f + v * 0.3f, (v - 0.5f) * 1.2f) * s, vec3(1.7f, 1.3f, 1.6f) * s,
                       FOLIAGE, i % 2 ? P.leaf : P.leaf2);
        p.param = u;
        o.push_back(p);
    }
}
void cactus(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    const float H = (4.f + 2.f * hashf(seed)) * s, r = 0.55f * s;
    const vec3 g = P.leaf;
    o.push_back(shape(CYL, b + vec3(0, H * 0.5f, 0), vec3(r, H, r), CACTUS, g));
    o.push_back(shape(SPHERE, b + vec3(0, H, 0), vec3(r, r, r), CACTUS, g));
    for (int k = 0; k < 2; k++) {
        if (hashf(seed + k * 31) < 0.3f) continue;
        const float sg = k ? 1.f : -1.f, y = H * (0.35f + 0.2f * hashf(seed + k));
        const float ah = H * (0.25f + 0.2f * hashf(seed + 7 * k));
        const vec3 e0 = b + vec3(sg * 1.1f * s, y, 0);
        o.push_back(rod(CYL, b + vec3(0, y, 0), e0, r * 0.75f, CACTUS, g));
        o.push_back(shape(CYL, e0 + vec3(0, ah * 0.5f, 0), vec3(r * 0.75f, ah, r * 0.75f), CACTUS, g));
        o.push_back(shape(SPHERE, e0 + vec3(0, ah, 0), vec3(r * 0.75f), CACTUS, g));
    }
}
void agave(std::vector<Part>& o, const Palette& P, const vec3& b, float s, uint32_t seed) {
    const vec3 g = mixc(P.leaf, vec3(0.45f, 0.55f, 0.55f), 0.5f);
    for (int i = 0; i < 9; i++) {
        const float az = 6.2831f * i / 9.f + hashf(seed + i);
        const float tilt = 0.5f + 0.5f * hashf(seed * 3 + i);
        const vec3 d(std::cos(az) * std::sin(tilt), std::cos(tilt), std::sin(az) * std::sin(tilt));
        o.push_back(shape(CONE, b + d * (0.75f * s), vec3(0.35f, 1.6f, 0.12f) * s, CACTUS, g, qMul(qFromY(d), qYaw(az))));
    }
}

void tree(std::vector<Part>& o, const Palette& P, int kind, const vec3& b, float s, uint32_t seed) {
    switch (kind) {
    case 0: olive(o, P, b, s, seed); break;
    case 1: cypress(o, P, b, s, seed); break;
    case 2: umbrellaPine(o, P, b, s, seed); break;
    case 3: fir(o, P, b, s, seed); break;
    case 4: birch(o, P, b, s, seed); break;
    case 5: palm(o, P, b, s, seed); break;
    case 6: bush(o, P, b, s, seed); break;
    case 7: cactus(o, P, b, s, seed); break;
    default: agave(o, P, b, s, seed); break;
    }
}

} // namespace

// ---------------------------------------------------------------- the arena
namespace {
struct Course { float x[5]; int n; }; // where the blocks of a course are, across a pier (blocks from its middle)
constexpr int PIER[3] = {5, 3, 2};    // the courses of pier of each storey
constexpr int courses(int storey) { return PIER[storey] + 3; }
// The course `row` of a storey; in, out: the piers beside it (toward the well, away from it) go as high.
Course courseOf(int storey, int row, bool in, bool out) {
    const int k = row - PIER[storey];
    if (k < 0 || (!in && !out)) return {{-0.5f, 0.5f}, 2};
    if (in && out) return k == 0 ? Course{{-1.f, 0.f, 1.f}, 3} : k == 1 ? Course{{-1.5f, -0.5f, 0.5f, 1.5f}, 4} : Course{{-2.f, -1.f, 0.f, 1.f, 2.f}, 5};
    Course c = k == 0 ? Course{{-0.5f, 1.f}, 2} : k == 1 ? Course{{-0.5f, 0.5f, 1.5f}, 3} : Course{{-0.5f, 0.75f, 2.f}, 3};
    if (in)
        for (float& x : c.x) x = -x;
    return c;
}
} // namespace

Plan makePlan(int blocks, float angle0) {
    // its size: how thick it is, how high each pier (a stair, from the well out), for nearest under what the song brings
    const int target = std::max(80, (int)(blocks * 0.925f));
    int h[PIERS] = {1, 1, 1, 1}, thick = 1;
    float least = 1e9f;
    auto layers = [](int T, int storey) { return storey == 0 ? T : std::max(1, T - 1); };
    for (int T = 1; T <= 5; T++)
        for (int a = 1; a <= 2; a++)
            for (int b = a; b <= 3; b++)
                for (int c = b; c <= 3; c++)
                    for (const int d : {c}) { // (an arch at the top, not a pier alone)
                        const int v[PIERS] = {a, b, c, d};
                        int n = 0;
                        for (int p = 0; p < PIERS; p++)
                            for (int s = 0; s < v[p]; s++)
                                for (int r = 0; r < courses(s); r++) n += layers(T, s) * courseOf(s, r, p > 0 && v[p - 1] > s, p + 1 < PIERS && v[p + 1] > s).n;
                        n *= ARMS;
                        if (n > target) continue;
                        const float cost = target - n + 10.f * (std::abs(a - 1) + std::abs(b - 2) + std::abs(c - 3) + std::abs(d - 3)) +
                                           40.f * (std::max(0, b - a - 1) + std::max(0, c - b - 1) + std::max(0, d - c - 1));
                        if (cost < least) {
                            least = cost;
                            std::copy(v, v + PIERS, h);
                            thick = T;
                        }
                    }

    Plan P;
    P.layers = thick;
    P.angle0 = angle0;
    P.step = PITCH / (RADIUS + BLOCK_S * 0.5f);
    for (int arm = 0; arm < ARMS; arm++)
        for (int p = 0; p < PIERS; p++) {
            Bay B;
            B.arm = arm;
            B.first = (int)P.slots.size();
            const float mid = angle0 + (PIER_STEP * p + 1.f) * P.step;
            int row = 0;
            for (int s = 0; s < h[p]; s++)
                for (int r = 0; r < courses(s); r++, row++) {
                    const Course c = courseOf(s, r, p > 0 && h[p - 1] > s, p + 1 < PIERS && h[p + 1] > s);
                    for (int j = thick - 1; j >= thick - layers(thick, s); j--) // (from the back)
                        for (int i = 0; i < c.n; i++) {
                            const float a = mid + c.x[i] * P.step, r2 = RADIUS + BLOCK_S * 0.5f + j * PITCH;
                            Slot o;
                            o.c = vec3((arm ? 1.f : -1.f) * std::sin(a) * r2, (row + 0.5f) * BLOCK_S, -std::cos(a) * r2);
                            o.yaw = arm ? -a : a;
                            o.u = a; // (for now)
                            P.slots.push_back(o);
                            P.top = std::max(P.top, (row + 1) * BLOCK_S);
                        }
                }
            B.count = (int)P.slots.size() - B.first;
            P.bays.push_back(B);
        }
    P.need = (int)P.slots.size();
    // where each one is along the arena, by the blocks: as many on either side as of the colours that go there
    {
        std::vector<int> order(P.need);
        for (int i = 0; i < P.need; i++) order[i] = i;
        auto along = [&](int i) { return P.slots[i].c.x < 0.f ? -P.slots[i].u : P.slots[i].u; }; // (the left arm's far end .. the right one's)
        std::sort(order.begin(), order.end(), [&](int a, int b) { return along(a) != along(b) ? along(a) < along(b) : a < b; });
        std::vector<float> u(P.need);
        for (int i = 0; i < P.need; i++) u[order[i]] = (i + 0.5f) / P.need;
        // (the seats: as what stands behind them)
        std::vector<std::pair<float, float>> at;
        for (int i = 0; i < P.need; i++) at.push_back({along(order[i]), (i + 0.5f) / P.need});
        for (int i = 0; i < P.need; i++) P.slots[i].u = u[i];
        // ---- the seats: three steps before each arm, for the rows still coming once it stands
        for (int step = 0; step < 3; step++)
            for (int arm = 0; arm < ARMS; arm++)
                for (int b = 0; b < PIERS; b++) {
                    Bay B;
                    B.arm = arm;
                    B.extra = true;
                    B.first = (int)P.slots.size();
                    const float mid = angle0 + (PIER_STEP * b + 1.f) * P.step, r = RADIUS - 5.f + step * PITCH + BLOCK_S * 0.5f;
                    for (int row = 0; row <= step; row++)
                        for (int i = 0; i < 4; i++) { // (four across: nearer the well, a bay is narrower)
                            const float a = mid + (i - 1.5f) * P.step * PIER_STEP / 4.f;
                            Slot s;
                            s.c = vec3((arm ? 1.f : -1.f) * std::sin(a) * r, (row + 0.5f) * BLOCK_S, -std::cos(a) * r);
                            s.yaw = arm ? -a : a;
                            const float key = arm ? a : -a;
                            const auto it = std::lower_bound(at.begin(), at.end(), std::make_pair(key, 0.f));
                            s.u = it == at.end() ? 1.f : it->second;
                            P.slots.push_back(s);
                        }
                    B.count = (int)P.slots.size() - B.first;
                    P.bays.push_back(B);
                }
    }
    return P;
}

// ---------------------------------------------------------------- the scenery: what stands in the field from the start
std::vector<Part> scenery(const Palette& P, uint64_t seed) {
    std::vector<Part> o;
    const uint32_t sd = (uint32_t)(seed % 100000u);
    // a few big trees near the site
    struct T { float x, z, s; int k; };
    std::vector<T> near;
    const int big = P.flora == 0 ? 2 : P.flora == 1 ? 3 : P.flora == 2 ? 5 : 7, slim = P.flora == 0 ? 1 : P.flora == 1 ? 4 : P.flora == 2 ? 5 : 7,
              low = P.flora == 0 ? 0 : P.flora == 1 ? 3 : P.flora == 2 ? 6 : 8;
    near = {{-40.f, -36.f, 1.25f, big}, {-33.f, -44.f, 1.0f, slim}, {-29.5f, -46.f, 0.85f, slim}, {-24.f, -52.f, 0.8f, low}, {-46.f, -27.f, 1.0f, low},
            {38.f, -42.f, 1.2f, big}, {27.f, -47.f, 0.8f, low}, {44.f, -31.f, 1.0f, slim}, {47.f, -34.f, 0.85f, slim}, {31.5f, -58.f, 1.1f, big}};
    for (size_t i = 0; i < near.size(); i++) tree(o, P, near[i].k, vec3(near[i].x, 0.f, near[i].z), near[i].s, sd + (uint32_t)i * 7);
    // the far tree line (a band behind the site, thinner where the sea opens)
    const int far = P.flora == 3 ? 14 : 40;
    for (int i = 0; i < far; i++) {
        const float u = hashf(sd * 3 + i * 11), v = hashf(sd * 7 + i * 13), w = hashf(sd * 5 + i * 17);
        const float x = -120.f + 240.f * (i + u * 0.8f) / far;
        const float z = -55.f - v * 60.f;
        int k;
        switch (P.flora) {
        case 0: k = w < 0.45f ? 1 : (w < 0.75f ? 2 : 0); break;
        case 1: k = w < 0.75f ? 3 : 4; break;
        case 2: k = w < 0.6f ? 5 : 6; break;
        default: k = w < 0.5f ? 7 : 8; break;
        }
        if ((P.flora == 0 || P.flora == 2) && std::fabs(x) < 70.f && w < 0.75f) continue;
        tree(o, P, k, vec3(x, 0.f, z), 0.9f + 0.6f * u, sd + 1000u + (uint32_t)i);
    }
    // bushes on the field's edges
    for (int i = 0; i < 10; i++) {
        const float u = hashf(sd * 19 + i), v = hashf(sd * 23 + i);
        const float side = i % 2 ? 1.f : -1.f;
        const vec3 b(side * (34.f + u * 20.f), 0.f, -20.f + v * 34.f);
        if (P.flora == 3) agave(o, P, b, 0.8f + u * 0.4f, sd + 300u + i);
        else bush(o, P, b, 0.8f + u * 0.5f, sd + 300u + i);
    }
    return o;
}

} // namespace arch_site
