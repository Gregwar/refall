// MYCELIUM's network: a fungal network grown once per game from a seed, on the plane the globe unrolls to without
// bending any angle: u, the log of the distance from the spore (the sphere's stereographic one), and the bearing. A
// thread's step is the same there at every scale, a millimeter of moss or around the Earth. A few cords wind their way
// out all along, keeping apart, splitting and joining; threads leave them on both sides, run along between the others
// where there is room and end on the first they meet; finer ones do the same between these; tufts of hairs open into
// what stays empty. Threads never cross: they enclose islands, as veins do. Mapped onto the planet (myc::toWorld), each
// thread carries the growth at which it is born, so the shaders reveal it against the growth.
#include <algorithm>
#include <cmath>

#include "universes/mycelium/mycelium.hpp"

namespace {

// The journey: lines -> the network's reach (meters), interpolated in log space.
// The pacing lives here alone (to rescale it, scale the lines column). The lines are on the 50-line scale:
// paceLines() rescales the real lines to the song's length (50 for a 3:20 song). The whole journey fits in some 50
// lines (one song): something new every five lines or so, the first millimeters a little quicker (some 2x farther a line), then
// about 1.6x a line, the last lines slowly wrapping the globe.
struct Stage { float lines, reach; };
const Stage STAGES[] = {
    {0, 0.002f}, {1.2f, 0.005f}, {2.6f, 0.014f}, {4.2f, 0.045f}, {6, 0.18f}, {8, 0.9f}, {10.3f, 4.5f}, {13, 22.f},
    {16, 110.f}, {19.5f, 550.f}, {22.5f, 2800.f}, {26, 1.4e4f}, {29.5f, 7.5e4f}, {34, 4.e5f}, {38, 2.e6f},
    {43, 6.5e6f}, {46, 1.2e7f}, {48.5f, 1.45e7f}, {50, 1.6e7f},
};
constexpr int STAGE_COUNT = (int)(sizeof(STAGES) / sizeof(STAGES[0]));

float gauss(Rng& r) { return (r.uniform() + r.uniform() + r.uniform() - 1.5f) * 1.41f; }
float wrapAng(float a) { return std::remainder(a, TAU); }

} // namespace

float myc::growthOf(float lines) {
    const float l = std::max(0.f, lines);
    float g;
    if (l >= STAGES[STAGE_COUNT - 1].lines) {
        g = std::log(STAGES[STAGE_COUNT - 1].reach) + (l - STAGES[STAGE_COUNT - 1].lines) * 0.004f;
    } else {
        int i = 0;
        while (i + 2 < STAGE_COUNT && STAGES[i + 1].lines <= l) i++;
        const float t = (l - STAGES[i].lines) / (STAGES[i + 1].lines - STAGES[i].lines);
        g = lerpf(std::log(STAGES[i].reach), std::log(STAGES[i + 1].reach), t);
    }
    return std::min(g, G_MAX);
}

MycNet buildMycNet(uint64_t seed) {
    MycNet net;
    Rng r(seed ^ 0xF1BE12ull);
    const double R2 = 2.0 * myc::R_EARTH;
    const float U0 = std::log(0.00009f), U1 = (float)std::log(R2 * std::tan(std::exp((double)myc::G_MAX) * 1.01 / R2));
    const float DS = 0.034f;
    // the distance along the ground (meters) at u; the scale there (meters a unit)
    auto rhoAt = [&](float u) { return std::atan(std::exp((double)u) / R2) * R2; };
    auto scaleAt = [&](float u) { return myc::R_EARTH * std::sin(rhoAt(u) / myc::R_EARTH); };

    struct P { float u, a; int thread; float s; };   // a point of a thread, `s` along it
    std::vector<P> pts;
    pts.reserve(130000);
    const float CELL = 0.13f;
    const int AN = (int)(TAU / CELL), UN = (int)((U1 - U0) / CELL) + 4;
    struct Q { float u, a, s; int thread, i; };      // (a point as its cell keeps it: read in one go)
    std::vector<std::vector<Q>> grid((size_t)(AN * UN));
    auto wrapI = [&](int j) { return ((j % AN) + AN) % AN; };
    auto cellOf = [&](float u, float a, int& i, int& j) {
        i = std::clamp((int)((u - U0) / CELL) + 1, 0, UN - 1);
        float w = std::fmod(a, TAU);
        if (w < 0) w += TAU;
        j = std::min(AN - 1, (int)(w / TAU * AN));
    };
    auto addPoint = [&](float u, float a, int thread, float s) {
        int i, j;
        cellOf(u, a, i, j);
        grid[(size_t)(i * AN + j)].push_back({u, a, s, thread, (int)pts.size()});
        pts.push_back({u, a, thread, s});
    };
    // the nearest point of another thread (its parent's near the fork left out)
    auto nearest = [&](float u, float a, int self, int parent, float forkS, float len, float maxD, int& hit) {
        int ci, cj;
        cellOf(u, a, ci, cj);
        float best = maxD * maxD;
        hit = -1;
        // the cells within reach
        const float w = TAU / AN, fu = (u - U0) / CELL + 1.f - ci, fa = [&] { float x = std::fmod(a, TAU); return (x < 0 ? x + TAU : x) / w - cj; }();
        const int i0 = fu * CELL < maxD ? -1 : 0, i1 = (1.f - fu) * CELL < maxD ? 1 : 0;
        const int j0 = fa * w < maxD ? -1 : 0, j1 = (1.f - fa) * w < maxD ? 1 : 0;
        for (int di = i0; di <= i1; di++) {
            if (ci + di < 0 || ci + di >= UN) continue;
            for (int dj = j0; dj <= j1; dj++)
                for (const Q& p : grid[(size_t)((ci + di) * AN + wrapI(cj + dj))]) {
                    const float du = p.u - u;
                    if (du * du >= best || p.thread == self) continue;
                    float da = std::fabs(p.a - a);
                    while (da > PI) da = std::fabs(da - TAU);
                    const float d = du * du + da * da;
                    if (d >= best || (p.thread == parent && std::fabs(p.s - forkS) < 0.10f + len)) continue;
                    best = d;
                    hit = p.i;
                }
        }
        return std::sqrt(best);
    };

    struct Raw { float u0, a0, u1, a1, w, g0, g1, q0, q1, cls, hash, kind; };
    std::vector<Raw> raw;
    raw.reserve(130000);
    // a thread as grown: its points, to fork from
    struct Node { float u, a, dir, g, q, s; int thread; float cls; };
    std::vector<Node> forks[3];
    int threads = 0;
    auto gRaw = [&](float u) { return (float)std::log(std::max(rhoAt(u), 1e-6)); };

    // Grows one thread until it meets another, runs out of room, or of length. cls: 2 a cord's side thread, 1 a finer one.
    auto grow = [&](Node from, float ang, float maxLen, float w0, float cls, float lag, int next, float every, float clear) {
        const int id = threads++;
        float u = from.u, a = from.a, dir = ang, k = 0.f, s = 0.f, g = from.g + lag, q = from.q, sinceFork = r.range(0.f, every);
        const float hash = r.uniform(), side0 = r.chance(0.5f) ? 1.f : -1.f;
        float side = side0;
        const float bend = r.range(-0.8f, 0.8f), extra = r.range(0.f, 0.12f);
        int steps = 0;
        std::vector<P> own;
        while (s < maxLen) {
            // it winds, leans outward, and turns toward the emptier side
            k += -k * DS * 5.f + gauss(r) * 0.62f;
            int h;
            const float dl = nearest(u + std::cos(dir + 0.7f) * 0.07f, a + std::sin(dir + 0.7f) * 0.07f, id, from.thread, from.s, s, 0.13f, h);
            const float dr = nearest(u + std::cos(dir - 0.7f) * 0.07f, a + std::sin(dir - 0.7f) * 0.07f, id, from.thread, from.s, s, 0.13f, h);
            const float turn = (dl - dr) / 0.13f;
            dir += (k + bend + turn * 7.f - wrapAng(dir) * 1.5f) * DS;
            float nu = u + std::cos(dir) * DS, na = a + std::sin(dir) * DS;
            if (nu > U1 || nu < U0 + 0.3f) break;
            nearest(nu, na, id, from.thread, from.s, s, clear, h);
            const bool fuse = h >= 0 && steps > 1;
            if (fuse) { nu = pts[(size_t)h].u; na = a + wrapAng(pts[(size_t)h].a - a); }
            const float left = 1.f - s / maxLen;
            const float len = std::sqrt((nu - u) * (nu - u) + (na - a) * (na - a));
            const float g1 = std::max(g + len * 0.8f, gRaw(nu) + extra), q1 = q + len * 0.85f;
            const float w = w0 * (0.55f + 0.45f * std::min(1.f, left * 2.f));
            raw.push_back({u, a, nu, na, w, g, g1, q, q1, cls, hash, 1.f});
            u = nu; a = na; g = g1; q = q1; s += len; steps++;
            own.push_back({u, a, id, s});
            if (fuse) break;
            sinceFork += len;
            if (next >= 0 && sinceFork > every && steps > 2) {
                sinceFork = r.range(-0.4f, 0.3f) * every;
                forks[next].push_back({u, a, dir + side * r.range(0.6f, 1.05f), g, q, s, id, cls});
                side = r.chance(0.8f) ? -side : side;
            }
        }
        for (const P& p : own) addPoint(p.u, p.a, id, p.s);
        return steps;
    };

    // ---- the cords: grown together, all along
    {
        struct Cord { float a, dir, k, g, q, s, w, hash, lag, every; int id, side; };
        std::vector<Cord> cords;
        const int n0 = 5;
        const float a0 = r.range(0.f, TAU);
        for (int i = 0; i < n0; i++) {
            Cord c{};
            c.a = a0 + (i + r.range(-0.2f, 0.2f)) * TAU / n0;
            c.lag = r.range(0.f, 0.22f);
            c.g = U0 + c.lag;
            c.q = U0;
            c.w = 1.f;
            c.hash = r.uniform();
            c.id = threads++;
            c.side = 1;
            cords.push_back(c);
        }
        for (float u = U0; u < U1; ) {
            const float du = DS * 0.85f;
            for (size_t i = 0; i < cords.size(); i++) {
                Cord& c = cords[i];
                float push = 0.f;
                for (size_t j = 0; j < cords.size(); j++) {
                    if (j == i) continue;
                    const float d = wrapAng(c.a - cords[j].a);
                    push += (d > 0.f ? 1.f : -1.f) * std::exp(-std::fabs(d) / 0.22f);
                }
                c.k += -c.k * DS * 4.f + gauss(r) * 0.75f;
                c.dir += (c.k + push * 2.2f - c.dir * 2.6f) * DS;
                c.dir = std::clamp(c.dir, -0.95f, 0.95f);
                const float na = c.a + std::tan(c.dir) * du, len = du / std::cos(c.dir);
                c.lag = std::clamp(c.lag + gauss(r) * 0.012f, 0.f, 0.3f);
                const float g1 = std::max(c.g + 0.004f, gRaw(u + du) + c.lag), q1 = c.q + len * 0.85f;
                c.w += (1.f - c.w) * 0.02f;
                raw.push_back({u, c.a, u + du, na, 0.0036f * (0.55f + 0.45f * c.w), c.g, g1, c.q, q1, 1.f, c.hash, 0.f});
                addPoint(u + du, na, c.id, c.s + len);
                c.a = na; c.g = g1; c.q = q1; c.s += len;
                c.every -= len;
                if (c.every <= 0.f) {
                    c.every = r.range(0.07f, 0.17f);
                    forks[0].push_back({u + du, na, c.dir + c.side * r.range(0.55f, 1.0f), g1, q1, c.s, c.id, 1.f});
                    c.side = r.chance(0.85f) ? -c.side : c.side;
                }
                if (r.chance(0.35f)) net.sites.push_back({(float)(rhoAt(u) * std::cos(na)), (float)(rhoAt(u) * std::sin(na)), g1, q1});
            }
            u += du;
            // one splits when there are few; two too close join
            if (cords.size() < 9 && r.chance(cords.size() < 7 ? 0.09f : 0.03f)) {
                Cord& p = cords[(size_t)r.irange(0, (int)cords.size() - 1)];
                Cord c = p;
                const float s = r.chance(0.5f) ? 1.f : -1.f;
                p.dir -= s * 0.2f;
                c.dir = p.dir + s * r.range(0.65f, 0.95f);
                c.w = 0.2f;
                c.k = 0.f;
                c.s = 0.f;
                c.hash = r.uniform();
                c.id = threads++;
                c.every = 0.15f;
                cords.push_back(c);
            }
            for (size_t i = 0; i < cords.size(); i++)
                for (size_t j = i + 1; j < cords.size(); j++)
                    if (std::fabs(wrapAng(cords[i].a - cords[j].a)) < 0.022f && cords[i].s > 0.4f && cords[j].s > 0.4f) {
                        const Cord& p = cords[i];
                        const Cord& c = cords[j];
                        raw.push_back({u, c.a, u + 0.02f, c.a + wrapAng(p.a - c.a), 0.0036f, c.g, c.g + 0.03f, c.q, c.q + 0.02f, 1.f, c.hash, 0.f});
                        cords.erase(cords.begin() + (long)j);
                        j--;
                    }
        }
    }
    // ---- the threads between, each family in the order they come
    auto run = [&](int fam, auto each) {
        std::sort(forks[fam].begin(), forks[fam].end(), [](const Node& a, const Node& b) { return a.g < b.g; });
        const std::vector<Node> f = forks[fam];
        for (const Node& n : f) each(n);
    };
    run(0, [&](const Node& n) { grow(n, n.dir, r.range(0.7f, 1.7f), 0.0021f, 0.62f, r.range(0.02f, 0.22f), 1, 0.11f, 0.026f); });
    run(1, [&](const Node& n) { grow(n, n.dir, r.range(0.25f, 0.75f), 0.0013f, 0.36f, r.range(0.04f, 0.3f), 2, 0.085f, 0.02f); });
    run(2, [&](const Node& n) {
        // a tuft of hairs
        int h;
        if (nearest(n.u + std::cos(n.dir) * 0.05f, n.a + std::sin(n.dir) * 0.05f, -1, n.thread, n.s, 0.f, 0.03f, h) < 0.03f) return;
        grow(n, n.dir, r.range(0.07f, 0.2f), 0.0008f, 0.16f, r.range(0.05f, 0.4f), -1, 1.f, 0.015f);
    });

    // the pulse coordinate, the length along the threads, fitted to ln(distance): a pulse keeps to the scale on screen
    double num = 0.0, den = 0.0;
    for (const Raw& s : raw) {
        const double l = std::log(rhoAt(s.u1)) - U0;
        num += (s.q1 - U0) * l;
        den += l * l;
    }
    const float fit = num > 0.0 ? (float)(den / num) : 1.f;
    auto qOf = [&](float q) { return U0 + (q - U0) * fit; };
    for (MycNet::Site& s : net.sites) s.q = qOf(s.q);
    net.seg.reserve(raw.size() * 16);
    for (const Raw& s : raw) {
        const double r0 = rhoAt(s.u0), r1 = rhoAt(s.u1), sc = scaleAt((s.u0 + s.u1) * 0.5f);
        const double ax = r0 * std::cos(s.a0), az = r0 * std::sin(s.a0), bx = r1 * std::cos(s.a1), bz = r1 * std::sin(s.a1);
        const float w = (float)(s.w * sc) * lerpf(1.f, 0.62f, smoothstepf(std::log(3.e5f), std::log(5.e6f), s.u1));
        const double L = std::sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
        const double lift = 0.7 * w + L * L / (8.0 * myc::R_EARTH);
        const vec3 A = myc::toWorld(ax, az, lift), B = myc::toWorld(bx, bz, lift);
        const float l0 = (float)std::log(r0), l1 = (float)std::log(r1);
        const float v[16] = {A.x, A.y, A.z, w, B.x, B.y, B.z, s.kind, s.g0, s.g1, qOf(s.q0), qOf(s.q1), s.hash, s.cls, l1, l1 - l0};
        net.seg.insert(net.seg.end(), v, v + 16);
    }
    return net;
}
