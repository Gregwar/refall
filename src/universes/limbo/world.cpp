// LIMBO's world: the ground's ridges, the trees, the structures, what the play adds, what flies.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "universes/limbo/limbo.hpp"

namespace {
vec2 V2(float x, float y) { return vec2{x, y}; }
vec2 mad(vec2 a, vec2 d, float s) { return {a.x + d.x * s, a.y + d.y * s}; }
vec2 dirOf(float a) { return {std::cos(a), std::sin(a)}; }
float dist2(vec2 a, vec2 b) { const float x = a.x - b.x, y = a.y - b.y; return x * x + y * y; }
float bump(float x, float c, float w) { const float u = (x - c) / w; return std::exp(-u * u); }
// smooth value noise along a line
struct Line1 {
    uint64_t seed;
    float at(float x) const {
        const float i = std::floor(x), f = x - i, k = f * f * (3.f - 2.f * f);
        auto h = [&](float n) { return Rng(seed ^ (uint64_t)(int64_t)(n * 7919.f + 1e6f)).uniform() * 2.f - 1.f; };
        return lerpf(h(i), h(i + 1.f), k);
    }
};
} // namespace

// =====================================================================================================
// A bare tree
// =====================================================================================================

// It grows toward points of light scattered in its crown (space colonization): its limbs share the room as a real
// tree's do, no two alike; as thick as what they carry. h: its height; lean, wind: how its trunk and its crown are bent.
LimboUniverse::Tree LimboUniverse::growTree(uint64_t seed, float h, float lean, float wide, float wind, int points, float trunk) {
    Rng r(seed);
    Tree t;
    t.h = h;
    const float D = h * 0.0195f;
    struct Node { vec2 p; int parent; vec2 pull; int n; float leaves, d; int kids; float bend; };
    std::vector<Node> nodes;
    // the trunk: a slow S, thick at its foot
    vec2 p = V2(0.f, -0.25f);
    float a = PI * 0.5f - lean;
    const float bendA = r.range(-0.5f, 0.5f), bendB = r.range(0.f, TAU), bole = h * r.range(0.26f, 0.34f);
    nodes.push_back({p, -1, V2(0, 0), 0, 0.f, 0.f, 0, 0.f});
    while (p.y < bole) {
        a += 0.05f * std::sin(p.y / h * 14.f + bendB) + bendA * 0.045f + r.range(-0.05f, 0.05f);
        p = mad(p, dirOf(a), D);
        nodes.back().kids = 1;
        nodes.push_back({p, (int)nodes.size() - 1, V2(0, 0), 0, 0.f, 0.f, 0, 0.f});
        if (nodes.size() > 70) break;
    }
    // the crown: a few uneven masses, drawn out by the wind
    struct Mass { vec2 c; float rx, ry; } mass[5];
    const float cy = h * 0.66f, side = r.chance(0.5f) ? 1.f : -1.f;
    mass[0] = {V2(p.x + wind * h * 0.1f, cy), h * 0.3f * wide, h * 0.27f};
    mass[1] = {V2(p.x + side * h * 0.27f * wide + wind * h * 0.16f, h * r.range(0.5f, 0.6f)), h * 0.24f * wide, h * 0.14f};
    mass[2] = {V2(p.x - side * h * 0.3f * wide + wind * h * 0.16f, h * r.range(0.6f, 0.72f)), h * 0.2f * wide, h * 0.13f};
    mass[3] = {V2(p.x + r.range(-0.1f, 0.1f) * h + wind * h * 0.2f, h * 0.86f), h * 0.17f * wide, h * 0.13f};
    mass[4] = {V2(p.x - side * h * 0.42f * wide, h * r.range(0.42f, 0.5f)), h * 0.12f * wide, h * 0.08f};
    struct Goal { vec2 p; int near; float d; };
    std::vector<Goal> goals;
    for (int i = 0; i < points; i++) {
        const int k = r.weighted({0.4f, 0.2f, 0.17f, 0.13f, 0.1f});
        const float an = r.range(0.f, TAU), q = std::pow(r.uniform(), 0.38f);
        const vec2 g = V2(mass[k].c.x + std::cos(an) * q * mass[k].rx, mass[k].c.y + std::sin(an) * q * mass[k].ry);
        goals.push_back({g, -1, 1e9f});
    }
    auto look = [&](int from) {
        for (Goal& g : goals)
            for (int i = from; i < (int)nodes.size(); i++) {
                const float d = dist2(g.p, nodes[i].p);
                if (d < g.d) { g.d = d; g.near = i; }
            }
    };
    // (the lower half of the trunk stays bare)
    const int first = (int)nodes.size() * 2 / 3;
    look(first);
    const float kill = D * 1.9f;
    for (int it = 0; it < 110 && !goals.empty() && nodes.size() < 2600; it++) {
        const int n0 = (int)nodes.size();
        for (Node& n : nodes) { n.pull = V2(0, 0); n.n = 0; }
        for (const Goal& g : goals) {
            if (g.near < 0) continue;
            Node& n = nodes[g.near];
            const float d = std::sqrt(std::max(g.d, 1e-6f));
            n.pull = V2(n.pull.x + (g.p.x - n.p.x) / d, n.pull.y + (g.p.y - n.p.y) / d);
            n.n++;
        }
        for (int i = 0; i < n0; i++) {
            if (!nodes[i].n || nodes[i].kids > 3) continue;
            vec2 u = nodes[i].pull;
            const float l = std::sqrt(u.x * u.x + u.y * u.y);
            if (l < 1e-3f) continue;
            // it turns slowly from where it was going, a little gnarled
            vec2 was = V2(0.f, 1.f);
            if (nodes[i].parent >= 0) {
                const vec2 q = nodes[nodes[i].parent].p;
                was = V2((nodes[i].p.x - q.x) / D, (nodes[i].p.y - q.y) / D);
            }
            const float an = std::atan2(u.y / l + was.y * 0.55f, u.x / l + was.x * 0.55f) + r.range(-0.38f, 0.38f);
            const vec2 np = mad(nodes[i].p, dirOf(an), D * r.range(0.8f, 1.15f));
            nodes.push_back({np, i, V2(0, 0), 0, 0.f, 0.f, 0, 0.f});
            nodes[i].kids++;
        }
        if ((int)nodes.size() == n0) break;
        look(n0);
        goals.erase(std::remove_if(goals.begin(), goals.end(), [&](const Goal& g) { return g.d < kill * kill; }), goals.end());
    }
    // the last twigs, fine and short
    const int n1 = (int)nodes.size();
    for (int i = first; i < n1; i++) {
        const bool tip = nodes[i].kids == 0;
        if (!tip && !r.chance(0.1f)) continue;
        const vec2 q = nodes[nodes[i].parent].p;
        const float b = std::atan2(nodes[i].p.y - q.y, nodes[i].p.x - q.x);
        for (int k = 0; k < (tip ? 2 : 1); k++) {
            float an = b + (tip ? (k ? -1.f : 1.f) * r.range(0.15f, 0.6f) : (r.chance(0.5f) ? 1.f : -1.f) * r.range(0.6f, 1.1f));
            int at = i;
            for (int j = 0, m = r.irange(2, 5); j < m; j++) {
                nodes.push_back({mad(nodes[at].p, dirOf(an), D * r.range(0.8f, 1.3f)), at, V2(0, 0), 0, 0.f, 0.f, 0, 0.f});
                nodes[at].kids++;
                at = (int)nodes.size() - 1;
                an += r.range(-0.3f, 0.3f);
            }
        }
    }
    // how far along, and how much each carries
    float far = 1e-3f;
    for (Node& n : nodes)
        if (n.parent >= 0) { n.d = nodes[n.parent].d + std::sqrt(dist2(n.p, nodes[n.parent].p)); far = std::max(far, n.d); }
    for (int i = (int)nodes.size() - 1; i > 0; i--) {
        if (nodes[i].kids == 0) nodes[i].leaves = 1.f;
        nodes[nodes[i].parent].leaves += nodes[i].leaves;
    }
    const float tip = h * 0.0014f + 0.002f, all = std::max(2.f, nodes[0].leaves), power = std::log(trunk / tip) / std::log(all);
    auto radius = [&](const Node& n) {
        float q = tip * std::pow(std::max(1.f, n.leaves), power);
        return q * (1.f + 0.9f * std::exp(-std::max(n.p.y, 0.f) / (trunk * 1.1f))); // (its foot spreads)
    };
    for (size_t i = 1; i < nodes.size(); i++) {
        const Node &n = nodes[i], &q = nodes[n.parent];
        // (a limb leaves the trunk at its own width)
        t.limbs.push_back({q.p, n.p, std::min(radius(q), radius(n) * 1.25f), radius(n), q.d / far, n.d / far});
        if (n.kids == 0) t.tips.push_back(n.p);
    }
    // its roots
    for (int k = 0; k < 5; k++) {
        const float s = k % 2 ? 1.f : -1.f, l = trunk * r.range(1.8f, 4.f);
        t.limbs.push_back({V2(s * trunk * 0.4f, trunk * r.range(0.4f, 1.1f)), V2(s * l, -trunk * r.range(0.2f, 0.7f)), trunk * r.range(0.3f, 0.5f), trunk * 0.08f, 0.f, 0.12f});
    }
    // a strong low bough on the well's side, where a lantern may hang
    float best = -1e9f;
    for (const Node& n : nodes) {
        const float s = -n.p.x * 1.f - std::fabs(n.p.y - h * 0.5f) * 0.9f + (n.leaves > 5.f ? 0.f : -h);
        if (s > best) { best = s; t.bough = n.p; }
    }
    return t;
}

// =====================================================================================================
// Where everything stands
// =====================================================================================================

float LimboUniverse::groundAt(int layer, float x) const {
    const std::vector<float>& h = ridge_[layer];
    if (h.empty()) return -10.f;
    const float u = clampf((x - ridgeX0_) / ridgeW_ * RIDGE_N - 0.5f, 0.f, RIDGE_N - 1.001f);
    const int i = (int)u;
    return lerpf(h[i], h[i + 1], u - i);
}

void LimboUniverse::placeWorld() {
    things_.clear();
    worldDirty_ = true;
    grownInit_ = false;
    Rng r(seed_ ^ 0x11B0ull);
    const float hw = viewH_.x, bottom = viewC_.y - viewH_.y;
    // the side areas, from the HUD's columns to the screen's edges: places are given for a 16:9 screen
    const float k = std::max(0.4f, (hw - 10.6f) / 10.f);
    auto X = [&](float x) { return (x < 0.f ? -1.f : 1.f) * (std::fabs(x) < 10.6f ? std::fabs(x) : 10.6f + (std::fabs(x) - 10.6f) * k); };

    // ---- The ground: far hills, the forest's rise, the mid ground, the near one, the dark edge of the picture. Low
    // behind the well, where the light pools, and rising to the sides.
    ridgeW_ = 2.f * hw + 6.f;
    ridgeX0_ = -hw - 3.f;
    const Line1 n1{seed_ ^ 0xA1}, n2{seed_ ^ 0xA2}, n3{seed_ ^ 0xA3};
    const float low = std::min(0.f, bottom + 11.6f); // (a taller screen's ground lies lower)
    for (int l = 0; l < 5; l++) {
        ridge_[l].resize(RIDGE_N);
        for (int i = 0; i < RIDGE_N; i++) {
            const float x = ridgeX0_ + ridgeW_ * (i + 0.5f) / RIDGE_N, u = std::min(1.f, std::fabs(x) / hw), o = l * 37.f;
            float y = 0.f;
            switch (l) {
            case L_FAR: y = -6.1f + 2.0f * u * u + 0.95f * n1.at(x * 0.13f + o) + 0.35f * n2.at(x * 0.41f + o) + 0.07f * n3.at(x * 1.7f + o); break;
            case L_EDGE: y = -7.9f + 1.5f * u * u + 0.6f * n1.at(x * 0.19f + o) + 0.2f * n2.at(x * 0.57f + o) + 0.05f * n3.at(x * 2.3f + o); break;
            case L_MID: y = -9.75f + 1.1f * bump(x, X(-15.6f), 3.6f) + 0.5f * bump(x, X(19.f), 4.f) + 0.28f * n1.at(x * 0.23f + o) + 0.12f * n2.at(x * 0.8f + o) + 0.05f * n3.at(x * 3.1f + o); break;
            case L_NEAR: y = -11.05f + 1.25f * bump(x, X(17.2f), 3.4f) + 0.35f * bump(x, X(-12.f), 4.f) + 0.14f * n1.at(x * 0.31f + o) + 0.07f * n2.at(x * 1.3f + o) + 0.035f * n3.at(x * 5.f + o); break;
            default: // the nearest: a black bank in the left corner, under the section and the universe's name, another right
                y = -11.75f + 3.6f * smoothstepf(X(-11.4f), X(-17.5f), x) + 1.4f * smoothstepf(X(16.8f), X(22.f), x) +
                    0.16f * n1.at(x * 0.4f + o) + 0.06f * n2.at(x * 1.9f + o);
            }
            ridge_[l][i] = y + low;
        }
    }

    auto add = [&](int kind, int layer, float x, float y, float size, int grow = -1, int host = -1) {
        Thing t;
        t.kind = kind; t.layer = layer; t.x = x; t.y = y; t.size = size;
        t.seed = r.next(); t.grow = grow; t.host = host;
        t.shown = grow < 0 ? 1.f : 0.f;
        things_.push_back(t);
        return (int)things_.size() - 1;
    };
    auto stand = [&](int kind, int layer, float x, float size, int grow = -1, float sink = 0.06f) {
        return add(kind, layer, x, groundAt(layer, x) - sink, size, grow);
    };
    auto tree = [&](int layer, float x, float h, float lean, float wide, float wind, int points, float trunk, int grow = -1) {
        const int i = stand(K_TREE, layer, x, 1.f, grow);
        things_[i].tree = growTree(things_[i].seed, h, lean, wide, wind, points, trunk);
        return i;
    };

    // ---- Always there. The forest's edge: pines in stands, clearings between them, a few bare trees.
    for (float x = -hw - 1.f; x < hw + 1.f;) {
        const float dense = n1.at(x * 0.22f + 91.f) + 0.55f * smoothstepf(6.f, 12.f, std::fabs(x));
        if (dense > -0.15f) {
            const float s = r.range(1.1f, 2.1f) * (0.85f + 0.55f * saturate(dense)) * (r.chance(0.16f) ? 1.4f : 1.f);
            if (r.chance(0.86f)) stand(K_PINE, L_EDGE, x, s, -1, 0.12f);
            else tree(L_EDGE, x, s * 1.05f, r.range(-0.12f, 0.12f), 1.f, r.range(-0.4f, 0.4f), 90, 0.055f);
            x += r.range(0.28f, 0.95f);
        } else x += r.range(0.8f, 1.7f);
    }
    // far away: the windmill on its hill, a church
    stand(K_MILL, L_FAR, X(-15.2f), 1.05f, -1, 0.25f);
    stand(K_CHURCH, L_FAR, X(12.9f), 1.f, -1, 0.3f);
    // the mid ground: a bare tree on the left, someone under it with a lantern
    tree(L_MID, X(-17.2f), 6.6f, -0.1f, 0.95f, 0.55f, 380, 0.17f);
    stand(K_FIGURE, L_MID, X(-13.6f), 1.f, -1, 0.03f);
    // near: the big bare tree, a lantern hanging from its bough
    const int big = tree(L_NEAR, X(17.4f), 9.4f, 0.1f, 1.02f, -0.55f, 900, 0.36f);
    add(K_LANTERN, L_NEAR, 0.f, 0.f, 1.5f, -1, big);
    // a bough reaching into the picture's corner, out of focus
    {
        const int i = add(K_BOUGH, L_FORE, hw + 1.6f, viewC_.y + viewH_.y + 0.1f, 1.f);
        things_[i].tree = growTree(things_[i].seed, 7.f, 0.1f, 0.8f, 0.f, 130, 0.24f);
    }
    for (float x : {-11.4f, -8.4f, 7.6f, 12.f, 14.2f, 20.f}) stand(K_GRASS, L_NEAR, X(x) + r.range(-0.5f, 0.5f), r.range(0.7f, 1.05f));
    for (float x : {-19.5f, -16.4f, -14.f, 18.6f, 21.f}) stand(K_GRASS, L_FORE, X(x) + r.range(-0.4f, 0.4f), r.range(1.1f, 1.7f));
    add(K_BIRD, L_NEAR, 0.f, 0.f, 1.f, -1, big);

    // ---- What the play adds, one thing a cleared row: small and large, near and far in turn.
    const int order[16] = {K_BIRD, K_GRASS, K_TREE, K_CHIMNEYS, K_LANTERN, K_BIRD, K_PINE, K_POST,
                           K_WATERTOWER, K_BIRD, K_PINE, K_TREE, K_GRASS, K_PYLON, K_BIRD, K_LANTERN};
    // (their places: each kind goes through its own, so that nothing piles up)
    const float treeX[6] = {-11.9f, 11.5f, 20.6f, -20.4f, 14.9f, -14.4f}, farX[9] = {19.4f, -19.6f, -11.7f, 15.8f, 11.2f, -12.6f, 20.9f, -18.2f, 13.6f};
    const float postX[3] = {12.6f, -20.2f, 19.4f}, lampX[6] = {-11.1f, 14.4f, 20.6f, 11.9f, -9.2f, 18.7f};
    const int farK[9] = {K_CHIMNEYS, K_WATERTOWER, K_PYLON, K_HOUSES, K_PYLON, K_HOUSES, K_HOUSES, K_PINE, K_PINE};
    int nTree = 0, nFar = 0, nPost = 0, nLamp = 0, trees[6] = {};
    float s = 1.f;
    for (int g = 0; g < GROW_COUNT; g++) {
        s = -s;
        switch (order[g % 16]) {
        case K_BIRD: add(K_BIRD, L_NEAR, 0.f, 0.f, r.range(0.85f, 1.1f), g, nTree > 0 && r.chance(0.45f) ? trees[r.irange(0, nTree - 1)] : big); break;
        case K_GRASS: stand(K_GRASS, L_NEAR, X(s * r.range(7.f, 19.f)), r.range(0.8f, 1.25f), g); break;
        case K_TREE: {
            const float h = r.range(3.4f, 5.4f);
            trees[nTree] = tree(L_MID, X(treeX[nTree] + r.range(-0.3f, 0.3f)), h, r.range(-0.14f, 0.14f), r.range(0.75f, 1.1f), r.range(-0.6f, 0.6f), (int)(70 * h), 0.03f * h, g);
            nTree = std::min(5, nTree + 1);
            break;
        }
        case K_CHIMNEYS: case K_WATERTOWER: case K_PYLON:
        {
            const int k = nFar++ % 9;
            if (farK[k] == K_PINE) stand(K_PINE, L_MID, X(farX[k]), r.range(2.8f, 4.2f), g, 0.15f);
            else stand(farK[k], L_FAR, X(farX[k]), r.range(0.8f, 1.05f), g, 0.2f);
            break;
        }
        case K_PINE: stand(K_PINE, L_MID, X(s * r.range(11.2f, 20.5f)), r.range(2.6f, 4.4f), g, 0.15f); break;
        case K_POST: stand(K_POST, L_MID, X(postX[nPost++ % 3]), r.range(0.9f, 1.1f), g, 0.1f); break;
        case K_LANTERN: stand(K_LANTERN, L_MID, X(lampX[nLamp++ % 6]), r.range(0.9f, 1.15f), g); break; // (on a post)
        default: break;
        }
    }
}

// =====================================================================================================
// Drawing them
// =====================================================================================================

void LimboUniverse::put(std::vector<Prim>& out, const Thing& t) {
    const float g = smoothstepf(0.f, 1.f, t.shown), L = (float)t.layer;
    Rng r(t.seed);
    auto limb = [&](vec2 a, vec2 b, float r0, float r1, float f0 = 0.f, float f1 = 0.f, float al = 1.f, float bark = 0.f, float lay = -1.f) {
        out.push_back({{a.x, a.y, b.x, b.y}, {r0, r1, 0.f, bark}, {f0, f1, lay < 0.f ? L : lay, al}});
    };
    auto beam = [&](float x0, float y0, float x1, float y1, float w0, float w1, float al = 1.f, float f0 = 0.f, float f1 = 0.f, float lay = -1.f) {
        out.push_back({{x0, y0, x1, y1}, {w0, w1, 2.f, 0.f}, {f0, f1, lay < 0.f ? L : lay, al}});
    };
    auto disc = [&](float x, float y, float rx, float ry, float al = 1.f, float f = 0.f, float ang = 0.f) {
        out.push_back({{x, y, 0, 0}, {rx, ry, 1.f, ang}, {f, f, L, al}});
    };
    // a lantern hanging at p (which bends by f), of size s
    auto lantern = [&](vec2 p, float f, float s, float al) {
        const float w = 0.15f * s, h = 0.42f * s;
        limb(p, V2(p.x, p.y - 0.1f * s), 0.015f * s, 0.015f * s, f, f, al);
        beam(p.x, p.y - 0.06f * s, p.x, p.y - 0.17f * s, 0.03f * s, w * 1.25f, al, f, f);
        beam(p.x, p.y - 0.16f * s, p.x, p.y - 0.16f * s - h, w, w * 0.8f, al, f, f);
        beam(p.x, p.y - 0.15f * s - h, p.x, p.y - 0.22f * s - h, w * 1.05f, w * 1.05f, al, f, f);
        for (int k = -1; k <= 1; k += 2) // its panes, a bar between them
            beam(p.x + k * w * 0.42f, p.y - 0.2f * s, p.x + k * w * 0.38f, p.y - 0.12f * s - h, w * 0.33f, w * 0.27f, al, f, f, (float)L_LAMP);
        lamps_.push_back({V2(p.x, p.y - 0.16f * s - h * 0.5f), f, s, al});
    };
    switch (t.kind) {
    case K_TREE: {
        // (it comes up limb after limb)
        const float G = g * 1.25f, flex = (t.layer == L_NEAR ? 0.34f : t.layer == L_MID ? 0.24f : 0.07f);
        auto fl = [&](vec2 p) { const float u = std::max(p.y, 0.f) / t.tree.h; return flex * u * std::sqrt(u); };
        const float bark = t.layer == L_NEAR ? 0.4f : t.layer == L_MID ? 0.25f : 0.f;
        for (const Limb& m : t.tree.limbs) {
            if (G <= m.d0) continue;
            const float u = std::min(1.f, (G - m.d0) / std::max(1e-4f, m.d1 - m.d0)), rs = smoothstepf(0.f, 0.4f, G - m.d0 + 0.02f);
            const vec2 b = V2(lerpf(m.a.x, m.b.x, u), lerpf(m.a.y, m.b.y, u));
            limb(V2(t.x + m.a.x, t.y + m.a.y), V2(t.x + b.x, t.y + b.y), m.r0 * rs, lerpf(m.r0, m.r1, u) * rs, fl(m.a), fl(b), 1.f, m.r0 > 0.05f ? bark : 0.f);
        }
        break;
    }
    case K_PINE: {
        const float h = t.size * (0.3f + 0.7f * g), w = h * r.range(0.17f, 0.25f);
        out.push_back({{t.x, t.y, h, r.range(-0.05f, 0.05f) * h}, {w, 0.f, 3.f, r.range(0.f, 60.f)}, {0.03f * h, 0.f, L, smoothstepf(0.f, 0.3f, g)}});
        break;
    }
    case K_GRASS: {
        const bool fore = t.layer == L_FORE;
        const int n = (int)((fore ? 26 : 30) * t.size);
        for (int i = 0; i < n; i++) {
            const float u = r.range(-1.f, 1.f), x = t.x + u * std::fabs(u) * 1.7f * t.size;
            const float h = (fore ? 1.15f : 0.62f) * t.size * r.range(0.35f, 1.15f) * (1.f - 0.45f * std::fabs(u)) * g;
            if (h < 0.02f) continue;
            const float lean = h * (r.range(-0.4f, 0.45f) + 0.12f);
            out.push_back({{x, groundAt(t.layer, x) - 0.05f, h, lean}, {fore ? 0.055f : 0.026f, 0.f, 5.f, 0.f}, {0.55f * h, 0.f, L, 1.f}});
            if (!fore && r.chance(0.1f)) // an ear, now and then
                limb(V2(x + lean, groundAt(t.layer, x) - 0.05f + h), V2(x + lean * 1.12f, groundAt(t.layer, x) + h + 0.08f), 0.022f, 0.008f, 0.55f * h, 0.6f * h);
        }
        break;
    }
    case K_POST: {
        // a few posts of an old fence, their wires slack
        float px = t.x, py = groundAt(t.layer, px), lean0 = 0.f, h0 = 0.f;
        for (int i = 0; i < 4; i++) {
            const float x = t.x + i * 0.95f - 1.4f, y = groundAt(t.layer, x), h = t.size * r.range(0.75f, 0.95f) * smoothstepf(i * 0.15f, 0.55f + i * 0.15f, g), lean = r.range(-0.14f, 0.14f);
            if (h > 0.02f) beam(x, y - 0.1f, x + lean * h, y + h, 0.045f, 0.035f);
            if (i > 0)
                for (int w = 0; w < 2; w++) {
                    const float u = w ? 0.55f : 0.88f, al = smoothstepf(0.75f, 1.f, g);
                    if (al <= 0.f) continue;
                    vec2 a = V2(px + lean0 * h0 * u, py + h0 * u);
                    const vec2 b = V2(x + lean * h * u, y + h * u), q = a;
                    for (int j = 1; j <= 5; j++) {
                        const float v = j / 5.f;
                        const vec2 c = V2(lerpf(q.x, b.x, v), lerpf(q.y, b.y, v) - 0.3f * v * (1.f - v));
                        limb(a, c, 0.008f, 0.008f, 0.f, 0.f, al);
                        a = c;
                    }
                }
            px = x; py = y; lean0 = lean; h0 = h;
        }
        break;
    }
    case K_LANTERN: {
        if (t.host >= 0) {
            // hanging from its tree's bough
            const Thing& h = things_[t.host];
            const vec2 b = V2(h.x + h.tree.bough.x, h.y + h.tree.bough.y);
            const float u = std::max(h.tree.bough.y, 0.f) / h.tree.h, f = 0.34f * u * std::sqrt(u), l = t.size * g;
            for (int i = 0; i < 6; i++)
                limb(V2(b.x, b.y - l * i / 6.f), V2(b.x, b.y - l * (i + 1) / 6.f), 0.014f, 0.014f, f + 0.03f * i, f + 0.03f * (i + 1));
            lantern(V2(b.x, b.y - l), f + 0.18f, 1.25f, smoothstepf(0.1f, 0.6f, g));
        } else {
            // on a post with an arm, leaning a little
            const float h = 1.9f * t.size * smoothstepf(0.f, 0.7f, g), s = t.x > 0.f ? -1.f : 1.f, lean = r.range(-0.05f, 0.05f);
            beam(t.x, t.y - 0.1f, t.x + lean * h, t.y + h, 0.045f, 0.03f);
            const vec2 top = V2(t.x + lean * h, t.y + h - 0.04f);
            limb(top, V2(top.x + s * 0.22f, top.y + 0.1f), 0.018f, 0.016f);
            limb(V2(top.x + s * 0.22f, top.y + 0.1f), V2(top.x + s * 0.42f, top.y + 0.02f), 0.016f, 0.014f);
            lantern(V2(top.x + s * 0.42f, top.y + 0.02f), 0.04f, 0.85f, smoothstepf(0.6f, 1.f, g));
        }
        break;
    }
    case K_FIGURE: {
        // someone small, in a long coat, a lantern in the hand
        const float s = 0.92f, x = t.x, y = t.y;
        limb(V2(x - 0.05f * s, y), V2(x - 0.03f * s, y + 0.3f * s), 0.032f * s, 0.035f * s);
        limb(V2(x + 0.06f * s, y), V2(x + 0.03f * s, y + 0.3f * s), 0.032f * s, 0.035f * s);
        out.push_back({{x + 0.01f * s, y + 0.2f * s, x, y + 0.66f * s}, {0.135f * s, 0.06f * s, 2.f, 0.f}, {0.02f, 0.f, L, 1.f}});
        disc(x, y + 0.63f * s, 0.075f * s, 0.05f * s);
        disc(x + 0.015f * s, y + 0.77f * s, 0.062f * s, 0.075f * s);
        limb(V2(x - 0.01f * s, y + 0.68f * s), V2(x - 0.2f * s, y + 0.62f * s), 0.022f * s, 0.008f * s, 0.02f, 0.12f); // a scarf
        limb(V2(x + 0.03f * s, y + 0.61f * s), V2(x + 0.2f * s, y + 0.5f * s), 0.024f * s, 0.018f * s, 0.f, 0.01f);
        lantern(V2(x + 0.2f * s, y + 0.5f * s), 0.01f, 0.42f, 1.f);
        break;
    }
    case K_BOUGH: {
        // hanging into the corner: a limb as a tree grows them, laid over
        const float a = PI * 0.5f + 0.62f, c = std::cos(a), sn = std::sin(a);
        auto at = [&](vec2 p) { return V2(t.x + p.x * c - p.y * sn, t.y + p.x * sn + p.y * c); };
        for (const Limb& m : t.tree.limbs) {
            if (m.d0 == 0.f && m.d1 == 0.12f) continue; // (no roots)
            const float f0 = 0.22f * std::max(m.a.y, 0.f) / t.tree.h, f1 = 0.22f * std::max(m.b.y, 0.f) / t.tree.h;
            limb(at(m.a), at(m.b), m.r0, m.r1, f0, f1);
        }
        break;
    }
    case K_CHURCH: {
        // a church far off: its nave, its tower and spire, a cross
        const float s = t.size, y = t.y - (1.f - g) * 2.f, x = t.x;
        beam(x, y, x, y + 3.3f * s, 0.5f * s, 0.46f * s, g);
        beam(x, y + 3.25f * s, x, y + 3.42f * s, 0.56f * s, 0.54f * s, g);
        beam(x, y + 3.4f * s, x, y + 6.7f * s, 0.46f * s, 0.f, g);
        limb(V2(x, y + 6.5f * s), V2(x, y + 7.2f * s), 0.025f * s, 0.02f * s, 0.f, 0.f, g);
        limb(V2(x - 0.15f * s, y + 6.98f * s), V2(x + 0.15f * s, y + 6.98f * s), 0.02f * s, 0.02f * s, 0.f, 0.f, g);
        for (int k = -1; k <= 1; k += 2) beam(x + k * 0.42f * s, y + 3.3f * s, x + k * 0.42f * s, y + 4.15f * s, 0.09f * s, 0.f, g);
        beam(x + 1.4f * s, y, x + 1.4f * s, y + 1.5f * s, 1.05f * s, 1.05f * s, g);
        beam(x + 1.4f * s, y + 1.5f * s, x + 1.4f * s, y + 2.45f * s, 1.16f * s, 0.75f * s, g);
        beam(x + 2.6f * s, y, x + 2.6f * s, y + 1.05f * s, 0.4f * s, 0.4f * s, g);
        beam(x + 2.6f * s, y + 1.05f * s, x + 2.6f * s, y + 1.6f * s, 0.45f * s, 0.1f * s, g);
        break;
    }
    case K_CHIMNEYS: {
        // a works long shut: two chimneys, a saw roof
        const float s = t.size, y = t.y - (1.f - g) * 2.f, x = t.x;
        beam(x - 0.5f * s, y, x - 0.5f * s, y + 5.4f * s, 0.26f * s, 0.16f * s, g);
        beam(x - 0.5f * s, y + 5.3f * s, x - 0.5f * s, y + 5.5f * s, 0.21f * s, 0.21f * s, g);
        beam(x + 0.35f * s, y, x + 0.35f * s, y + 4.1f * s, 0.22f * s, 0.14f * s, g);
        beam(x + 0.35f * s, y + 4.02f * s, x + 0.35f * s, y + 4.18f * s, 0.18f * s, 0.18f * s, g);
        beam(x, y, x, y + 1.f * s, 1.6f * s, 1.6f * s, g);
        for (int k = 0; k < 4; k++) limb(V2(x + (-1.45f + 0.8f * k) * s, y + 1.3f * s), V2(x + (-0.85f + 0.8f * k) * s, y + 0.95f * s), 0.09f * s, 0.05f * s, 0.f, 0.f, g);
        break;
    }
    case K_HOUSES: {
        // a few low houses, a window lit in one
        const float s = t.size, y = t.y - (1.f - g) * 1.5f;
        for (int k = 0; k < 3; k++) {
            const float x = t.x + (k - 1) * 0.95f * s + r.range(-0.1f, 0.1f), w = r.range(0.36f, 0.52f) * s, h = r.range(0.5f, 0.75f) * s, z = groundAt(t.layer, x) - t.y;
            beam(x, y + z - 0.2f, x, y + z + h, w, w, g);
            beam(x, y + z + h, x, y + z + h + w * r.range(0.9f, 1.3f), w * 1.15f, 0.f, g);
            const float c = x + (r.chance(0.5f) ? 1.f : -1.f) * w * 0.5f;
            beam(c, y + z + h, c, y + z + h + w * 1.1f, 0.07f * s, 0.07f * s, g);
            if (k == 1) beam(x - 0.1f * s, y + z + h * 0.45f, x - 0.1f * s, y + z + h * 0.75f, 0.055f * s, 0.055f * s, g * 0.8f, 0.f, 0.f, (float)L_LAMP);
        }
        break;
    }
    case K_WATERTOWER: {
        const float s = t.size, y = t.y - (1.f - g) * 2.f, x = t.x, h = 3.3f * s;
        for (int k = -1; k <= 1; k += 2) {
            limb(V2(x + k * 0.85f * s, y), V2(x + k * 0.62f * s, y + h), 0.05f * s, 0.05f * s, 0.f, 0.f, g);
            limb(V2(x + k * 0.32f * s, y), V2(x + k * 0.24f * s, y + h), 0.04f * s, 0.04f * s, 0.f, 0.f, g);
            for (int j = 0; j < 3; j++)
                limb(V2(x - k * lerpf(0.85f, 0.62f, j / 3.f) * s, y + h * j / 3.f), V2(x + k * lerpf(0.85f, 0.62f, (j + 1) / 3.f) * s, y + h * (j + 1) / 3.f), 0.018f * s, 0.018f * s, 0.f, 0.f, g);
        }
        beam(x, y + h - 0.05f * s, x, y + h + 0.08f * s, 0.95f * s, 0.95f * s, g);
        beam(x, y + h, x, y + h + 1.35f * s, 0.78f * s, 0.82f * s, g);
        beam(x, y + h + 1.32f * s, x, y + h + 2.f * s, 0.92f * s, 0.05f * s, g);
        limb(V2(x, y + h + 1.9f * s), V2(x, y + h + 2.25f * s), 0.02f * s, 0.02f * s, 0.f, 0.f, g);
        break;
    }
    case K_PYLON: {
        const float s = t.size, h = 5.6f * s, y = t.y - (1.f - g) * 2.f, x = t.x;
        auto w = [&](float u) { return s * (u < 0.62f ? lerpf(0.8f, 0.16f, u / 0.62f) : 0.16f - 0.1f * (u - 0.62f) / 0.38f); };
        for (int j = 0; j < 8; j++) {
            const float u0 = j / 8.f, u1 = (j + 1) / 8.f;
            for (int k = -1; k <= 1; k += 2) {
                limb(V2(x + k * w(u0), y + h * u0), V2(x + k * w(u1), y + h * u1), 0.032f * s, 0.028f * s, 0.f, 0.f, g);
                limb(V2(x - k * w(u0), y + h * u0), V2(x + k * w(u1), y + h * u1), 0.014f * s, 0.014f * s, 0.f, 0.f, g);
            }
        }
        for (int j = 0; j < 3; j++) {
            const float yy = y + h * (0.66f + 0.14f * j), a = s * (1.15f - 0.22f * std::fabs(j - 0.6f));
            for (int k = -1; k <= 1; k += 2) {
                limb(V2(x, yy + 0.2f * s), V2(x + k * a, yy), 0.024f * s, 0.018f * s, 0.f, 0.f, g);
                limb(V2(x, yy), V2(x + k * a, yy), 0.02f * s, 0.016f * s, 0.f, 0.f, g);
                limb(V2(x + k * a, yy), V2(x + k * a, yy - 0.24f * s), 0.016f * s, 0.016f * s, 0.f, 0.f, g);
            }
        }
        break;
    }
    case K_MILL: {
        // the windmill's body: a tower drawn in toward its cap, a gallery, a tail (its sails turn: buildMoving)
        const float s = t.size, y = t.y, x = t.x;
        beam(x, y, x, y + 1.5f * s, 1.02f * s, 0.94f * s);
        beam(x, y + 1.48f * s, x, y + 3.9f * s, 0.9f * s, 0.56f * s);
        beam(x, y + 1.42f * s, x, y + 1.52f * s, 1.32f * s, 1.32f * s);
        for (int k = -4; k <= 4; k++) limb(V2(x + k * 0.32f * s, y + 1.5f * s), V2(x + k * 0.32f * s, y + 1.82f * s), 0.014f * s, 0.014f * s);
        limb(V2(x - 1.3f * s, y + 1.82f * s), V2(x + 1.3f * s, y + 1.82f * s), 0.018f * s, 0.018f * s);
        for (int k = -1; k <= 1; k += 2) limb(V2(x + k * 1.25f * s, y + 1.42f * s), V2(x + k * 0.9f * s, y + 0.95f * s), 0.03f * s, 0.03f * s);
        disc(x, y + 3.95f * s, 0.66f * s, 0.52f * s);
        beam(x, y + 3.7f * s, x, y + 3.95f * s, 0.66f * s, 0.66f * s);
        limb(V2(x - 0.4f * s, y + 4.f * s), V2(x - 1.35f * s, y + 2.1f * s), 0.03f * s, 0.03f * s);
        limb(V2(x, y + 4.4f * s), V2(x, y + 4.75f * s), 0.025f * s, 0.01f * s);
        break;
    }
    default: break;
    }
}

void LimboUniverse::buildStill() {
    still_.clear();
    lamps_.clear();
    for (const Thing& t : things_)
        if (t.shown > 0.002f && t.kind != K_BIRD) put(still_, t);
}

// What moves by itself: the windmill's sails, the birds (landing, perched, in flight).
void LimboUniverse::buildMoving() {
    moving_.clear();
    auto limb = [&](float L, vec2 a, vec2 b, float r0, float r1, float al = 1.f, float f = 0.f) {
        moving_.push_back({{a.x, a.y, b.x, b.y}, {r0, r1, 0.f, 0.f}, {f, f, L, al}});
    };
    auto fly = [&](float L, vec2 p, float flap, float s, float dir, float al) {
        moving_.push_back({{p.x, p.y, flap, dir}, {s, 0.f, 6.f, 0.f}, {0.f, 0.f, L, al}});
    };
    for (const Thing& t : things_) {
        if (t.kind == K_MILL && t.shown > 0.002f) {
            const float s = t.size, L = (float)t.layer;
            const vec2 hub = V2(t.x + 0.05f * s, t.y + 3.95f * s);
            for (int k = 0; k < 4; k++) {
                const float a = millAngle_ + 0.5f + k * PI * 0.5f;
                const vec2 u = dirOf(a), n = dirOf(a + PI * 0.5f);
                auto at = [&](float along, float across) { return mad(mad(hub, u, along * s), n, across * s); };
                limb(L, hub, at(3.1f, 0.f), 0.055f * s, 0.025f * s);
                limb(L, at(0.75f, 0.5f), at(3.05f, 0.44f), 0.018f * s, 0.018f * s);
                limb(L, at(0.75f, 0.25f), at(3.05f, 0.22f), 0.01f * s, 0.01f * s);
                for (int j = 0; j <= 8; j++) limb(L, at(0.75f + j * 0.2875f, 0.f), at(0.75f + j * 0.2875f, 0.5f - 0.0075f * j), 0.014f * s, 0.014f * s);
                // (an old sail: some of its cloth still there)
                if (k != 1) moving_.push_back({{at(1.05f + 0.3f * k, 0.25f).x, at(1.05f + 0.3f * k, 0.25f).y, at(2.2f + 0.2f * k, 0.24f).x, at(2.2f + 0.2f * k, 0.24f).y},
                                               {0.24f * s, 0.22f * s, 2.f, 0.f}, {0.f, 0.f, L, 0.55f}});
            }
            limb(L, hub, mad(hub, V2(0.f, 1.f), 0.01f), 0.13f * s, 0.13f * s);
        }
        if (t.kind != K_BIRD || t.shown <= 0.002f || t.host < 0) continue;
        const Thing& h = things_[t.host];
        if (h.shown < 0.99f || h.tree.tips.empty()) continue;
        Rng r(t.seed);
        // a high, outer twig
        vec2 best = h.tree.tips[0];
        float score = -1e9f;
        for (int k = 0; k < 7; k++) {
            const vec2 q = h.tree.tips[r.irange(0, (int)h.tree.tips.size() - 1)];
            const float sc = q.y + 0.25f * std::fabs(q.x) + r.range(0.f, h.tree.h * 0.25f);
            if (sc > score) { score = sc; best = q; }
        }
        const float s = (h.layer == L_NEAR ? 0.62f : 0.42f) * t.size, L = (float)h.layer, d = (t.seed & 4) ? 1.f : -1.f;
        const float u = best.y / h.tree.h, f = (h.layer == L_NEAR ? 0.34f : 0.24f) * u * std::sqrt(u);
        const float land = smoothstepf(0.f, 0.92f, t.shown);
        const vec2 p = V2(h.x + best.x - d * 4.5f * (1.f - land), h.y + best.y + 0.1f * s + 2.4f * (1.f - land) * (1.f - land));
        if (land < 0.985f) {
            fly(L, p, std::sin(worldTime_ * 11.f) * 0.7f * saturate((1.f - land) * 4.f) + 0.25f, 0.62f * s, d, smoothstepf(0.f, 0.12f, t.shown));
            continue;
        }
        // perched: its body, its head, its beak, its tail
        const float nod = std::sin(worldTime_ * 0.7f + (float)(t.seed % 7)) > 0.8f ? 0.03f * s : 0.f;
        moving_.push_back({{p.x, p.y + 0.15f * s, 0, 0}, {0.27f * s, 0.15f * s, 1.f, d * 0.55f}, {f, f, L, 1.f}});
        moving_.push_back({{p.x + d * 0.2f * s, p.y + 0.35f * s - nod, 0, 0}, {0.11f * s, 0.1f * s, 1.f, 0.f}, {f, f, L, 1.f}});
        limb(L, V2(p.x + d * 0.26f * s, p.y + 0.35f * s - nod), V2(p.x + d * 0.42f * s, p.y + 0.32f * s - nod * 1.5f), 0.04f * s, 0.006f * s, 1.f, f);
        limb(L, V2(p.x - d * 0.18f * s, p.y + 0.05f * s), V2(p.x - d * 0.5f * s, p.y - 0.12f * s), 0.06f * s, 0.03f * s, 1.f, f);
        limb(L, V2(p.x, p.y + 0.05f * s), V2(p.x, p.y - 0.12f * s), 0.015f * s, 0.015f * s, 1.f, f);
    }
    for (const Bird& b : flock_) {
        if (b.t < 0.f) continue;
        const float al = smoothstepf(0.f, 0.5f, b.t) * (1.f - smoothstepf(11.f, 14.f, b.t));
        // a few strokes, then a glide
        const float glide = smoothstepf(0.2f, 0.7f, std::sin(b.flap * 0.13f + b.size * 40.f));
        fly((float)b.layer, b.p, lerpf(std::sin(b.flap) * 0.75f, 0.22f, glide), b.size, b.v.x > 0.f ? 1.f : -1.f, al);
    }
}

// A flock leaves the forest's edge.
void LimboUniverse::takeOff(int n, float x, float spread, float side, float speed) {
    for (int k = 0; k < n; k++) {
        Bird b;
        const float bx = x + rng_.range(-spread, spread);
        b.p = V2(bx, groundAt(L_EDGE, bx) + rng_.range(0.6f, 1.8f));
        b.v = V2(side * rng_.range(0.7f, 1.3f) * speed, rng_.range(0.8f, 1.5f) * speed);
        b.flap = rng_.range(0.f, TAU);
        b.t = -rng_.range(0.f, 1.3f);
        b.layer = rng_.chance(0.6f) ? L_EDGE : L_MID;
        b.size = rng_.range(0.24f, 0.4f) * (b.layer == L_MID ? 1.4f : 1.f);
        flock_.push_back(b);
    }
}
