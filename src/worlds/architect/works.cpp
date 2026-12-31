// ARCHITECT's works: the blocks thrown out of the well, their heaps, the four cranes and the arena they build.
//
// A cleared row's blocks are thrown out from behind the well to one side or the other (each colour has its own part of
// the arena: the warm ones go left, the cool ones right), and lie there in a heap (yard.cpp). A crane chooses the bay of its
// arm that is the furthest behind, comes over the heap, hooks up to eight blocks lying on top of it, each on its own
// sling, hoists them (they come together under the hook as the piece of wall they will be, drawn apart), carries them over
// their places and lets them down one after the other. The cranes always leave some blocks in the heap while the song
// goes on, more when rows keep coming, and hurry when it grows; at the end they take them all.
#include <algorithm>
#include <cstdlib>

#include "layout.hpp"
#include "worlds/architect/architect.hpp"

namespace as = arch_site;
using as::qAxis;
using as::qMul;
using as::qRot;
using as::qYaw;
using as::Q;

namespace {

constexpr float SLING = 2.3f;               // the hook over its load's top
constexpr float HOOK_T = 0.45f;             // the slings going down to the blocks
constexpr int LOAD = 8;                     // blocks at a time
constexpr float LAIN = 1.6f;                // seconds a block lies in the heap before a crane may take it
constexpr float HEAP_X = 16.f, HEAP_Z = -8.4f; // the heaps' middles
// Where each piece's colour goes along the arena: red, orange, yellow, green, cyan, blue, violet (I O T S Z J L).
constexpr float HUE[7] = {4.5f / 7.f, 2.5f / 7.f, 6.5f / 7.f, 3.5f / 7.f, 0.5f / 7.f, 5.5f / 7.f, 1.5f / 7.f};

float smoother(float t) {
    t = saturate(t);
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}
float wrapPi(float a) {
    while (a > PI) a -= TAU;
    while (a < -PI) a += TAU;
    return a;
}
float dotQ(const Q& a, const Q& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
Q nlerp(const Q& a, const Q& b, float t) {
    const float s = dotQ(a, b) < 0.f ? -1.f : 1.f;
    Q q{lerpf(a.x, b.x * s, t), lerpf(a.y, b.y * s, t), lerpf(a.z, b.z * s, t), lerpf(a.w, b.w * s, t)};
    const float l = 1.f / std::sqrt(std::max(1e-9f, dotQ(q, q)));
    return {q.x * l, q.y * l, q.z * l, q.w * l};
}
// A cube lies as well on any of its faces: of the 24 ways to lie square at `yaw`, the one nearest to how it is.
Q squareTo(const Q& now, float yaw) {
    static const std::vector<Q> turns = [] {
        std::vector<Q> v;
        const Q up[6] = {Q{}, qAxis(vec3(1, 0, 0), PI * 0.5f), qAxis(vec3(1, 0, 0), PI), qAxis(vec3(1, 0, 0), -PI * 0.5f),
                         qAxis(vec3(0, 0, 1), PI * 0.5f), qAxis(vec3(0, 0, 1), -PI * 0.5f)};
        for (const Q& u : up)
            for (int k = 0; k < 4; k++) v.push_back(qMul(qYaw(k * PI * 0.5f), u));
        return v;
    }();
    Q best;
    float most = -1.f;
    for (const Q& t : turns) {
        const Q q = qMul(qYaw(yaw), t);
        const float d = std::fabs(dotQ(q, now));
        if (d > most) { most = d; best = q; }
    }
    return best;
}

} // namespace

// =====================================================================================================
// The site
// =====================================================================================================

vec3 ArchitectWorld::heapAt(int arm) const {
    const float s = arm ? 1.f : -1.f;
    return narrow_ ? vec3(s * 9.2f, 0.f, -5.2f) : vec3(s * HEAP_X, 0.f, HEAP_Z);
}

void ArchitectWorld::newSite(int lines) {
    narrow_ = layout::compact;
    siteLines_ = lines;
    // (the arms start clear of the HUD's panes, a little nearer on a squarer screen)
    const float aspect = (float)width_ / height_;
    plan_ = as::makePlan(lines * 10, narrow_ ? 0.2f : lerpf(0.46f, 0.615f, smoothstepf(1.33f, 1.72f, aspect)));
    laid_.assign(plan_.slots.size(), Laid{});
    bays_.assign(plan_.bays.size(), BayState{});
    yard_.place(narrow_ ? -0.85f : -4.2f, narrow_ ? 6.1f : 8.f, layout::camera(width_, height_).dist);
    laidN_ = brought_ = broughtTo_[0] = broughtTo_[1] = 0;
    clearing_.clear();
    sink_ = 0.f;
    p_ = 0.f;
    sinceThrow_ = 99.f;
    placeCranes();
}

// Two cranes for each arm, behind it: one with its mast in sight, one behind the HUD's pane, its jib alone seen.
void ArchitectWorld::placeCranes() {
    for (int i = 0; i < 4; i++) {
        Crane& c = cranes_[i];
        c = Crane{};
        c.load.reserve(LOAD);
        c.arm = i & 1;
        const float s = c.arm ? 1.f : -1.f;
        const bool outer = i < 2;
        c.base = narrow_ ? vec3(s * (outer ? 15.f : 8.f), 0.f, outer ? -34.f : -40.f) : outer ? vec3(s * 23.2f, 0.f, -30.f) : vec3(s * 15.5f, 0.f, -36.f);
        c.mast = std::max(plan_.top + (outer ? 7.f : 10.f) + (c.arm ? 0.f : 1.f), 18.f);
        c.jib = outer ? 31.f : 36.f;
    }
}

int ArchitectWorld::heapCount(int arm) const {
    int n = 0;
    for (const arch_yard::Block& b : yard_.blocks()) n += (b.p1.x > 0.f) == (arm == 1) && b.frozen && b.gone <= 0.f;
    return n;
}

float ArchitectWorld::reserve(int arm) const {
    const float end = smoothstepf(0.7f, 0.95f, (float)brought_ / std::max(1, plan_.need));
    return lerpf(std::min(lerpf(18.f, 9.f, smoothstepf(5.f, 14.f, sinceThrow_)), 6.f + 0.25f * broughtTo_[arm]), laidN_ >= plan_.need ? 18.f : 0.f, end);
}

// A block of the well thrown out of it (x, y: its cell), to the side its colour is wanted on.
void ArchitectWorld::throwBlock(int x, int y, int type, float seed, float power, float drop) {
    int side = HUE[type] < 0.49f ? 0 : HUE[type] > 0.51f ? 1 : broughtTo_[0] <= broughtTo_[1] ? 0 : 1;
    // (the arms take as many each: a colour that comes more than the others spills over)
    if (broughtTo_[side] > broughtTo_[1 - side] + 24) side = 1 - side;
    broughtTo_[side]++;
    brought_++;
    sinceThrow_ = 0.f;
    const float s = side ? 1.f : -1.f;
    // (thrown from behind the well, the two sides in two lanes; it lands short of the heap's middle and rolls on)
    const vec3 from = layout::cellPos((float)x, (float)y) + vec3(0.f, as::WELL_Y, (narrow_ ? -1.5f : -5.f) - (side ? 0.f : 1.f));
    const float u = rng_.range(-1.f, 1.f) + rng_.range(-1.f, 1.f), v = rng_.range(-1.f, 1.f) + rng_.range(-1.f, 1.f);
    const vec3 heap = heapAt(side);
    const vec3 to((heap.x + s * (0.8f * u - 1.5f)) * (0.9f + 0.1f * power), as::BLOCK_S * 0.5f, heap.z + 0.8f + 0.55f * v);
    const vec3 dir = normalize(vec3(to.x - from.x, 0.f, to.z - from.z));
    const vec3 axis = normalize(cross(vec3(0.f, 1.f, 0.f), dir) + vec3(rng_.range(-0.5f, 0.5f), rng_.range(-0.5f, 0.5f), rng_.range(-0.5f, 0.5f)));
    yard_.throwOut(from, to, rng_.range(6.f, 13.5f) * power, axis * (rng_.range(3.f, 9.f) * (rng_.chance(0.8f) ? 1.f : -1.f)), type, seed, side, drop);
}

// A still: `blocks` blocks have come out of the well, all laid but the heaps.
void ArchitectWorld::layAtOnce(int blocks) {
    Rng r(seed_ ^ 0xA11CEull);
    int bag[7], left = 0;
    auto draw = [&] {
        if (left == 0) {
            for (int i = 0; i < 7; i++) bag[i] = i;
            for (int i = 6; i > 0; i--) std::swap(bag[i], bag[r.irange(0, i)]);
            left = 7;
        }
        return bag[--left];
    };
    std::vector<int> pool[2];
    const int heap = blocks >= plan_.need ? 0 : std::min(blocks / 4, 44);
    int n[2] = {0, 0};
    for (int k = 0; k < blocks; k++) {
        const int t = draw();
        int side = HUE[t] < 0.49f ? 0 : HUE[t] > 0.51f ? 1 : n[0] <= n[1] ? 0 : 1;
        if (n[side] > n[1 - side] + 24) side = 1 - side;
        n[side]++;
        pool[side].push_back(t);
        const bool last = k + 1 == blocks;
        for (int arm = 0; arm < 2; arm++) {
            std::vector<int>& P = pool[arm];
            while ((int)P.size() > (last ? heap / 2 : 26)) {
                int at = -1;
                float least = 1e9f;
                for (size_t b = 0; b < plan_.bays.size(); b++) {
                    const as::Bay& B = plan_.bays[b];
                    if (B.arm != arm || bays_[b].next >= B.count) continue;
                    const float ratio = (float)bays_[b].next / B.count + (B.extra ? 2.f : 0.f);
                    if (ratio < least) { least = ratio; at = (int)b; }
                }
                if (at < 0) break;
                const int s = plan_.bays[at].first + bays_[at].next++;
                size_t best = 0;
                for (size_t i = 1; i < P.size(); i++)
                    if (std::fabs(HUE[P[i]] - plan_.slots[s].u) < std::fabs(HUE[P[best]] - plan_.slots[s].u)) best = i;
                laid_[s] = {P[best], r.range(0.001f, 1.f), squareTo(qYaw(plan_.slots[s].yaw + PI * 0.5f * r.irange(0, 3)), plan_.slots[s].yaw)};
                laidN_++;
                P.erase(P.begin() + best);
            }
        }
    }
    for (int arm = 0; arm < 2; arm++)
        for (int t : pool[arm]) {
            throwBlock(r.irange(0, 9), r.irange(14, 21), t, r.range(0.001f, 1.f), 1.f);
            for (int i = 0; i < 3; i++) yard_.step(1.f / 30.f);
        }
    for (int i = 0; i < 90; i++) yard_.step(1.f / 30.f);
    brought_ = blocks;
    broughtTo_[0] = n[0];
    broughtTo_[1] = n[1];
    p_ = saturate((float)brought_ / plan_.need);
}

// =====================================================================================================
// The cranes
// =====================================================================================================

vec3 ArchitectWorld::trolleyPos(const Crane& c) const {
    return vec3(c.base.x + std::cos(c.a) * c.r, c.mast + 0.2f, c.base.z - std::sin(c.a) * c.r);
}
vec3 ArchitectWorld::hookPos(const Crane& c) const {
    const vec3 t = trolleyPos(c);
    return vec3(t.x + c.sx, c.h, t.z + c.sz);
}

// The next bay to work on, and where in the heap to go for its blocks. False: nothing to do for now.
bool ArchitectWorld::startJob(Crane& c) {
    const std::vector<arch_yard::Block>& B = yard_.blocks();
    const Crane* other = nullptr;
    for (const Crane& o : cranes_)
        if (&o != &c && o.arm == c.arm) other = &o;
    free_.clear();
    int lying = 0;
    for (size_t i = 0; i < B.size(); i++) {
        if ((B[i].p1.x > 0.f) != (c.arm == 1) || !B[i].frozen || B[i].gone > 0.f) continue;
        lying++;
        if (B[i].lain < LAIN) continue;
        // (not where the other crane is at work)
        if (other && other->phase >= 1 && other->phase <= 3 && std::fabs(B[i].p1.x - other->from.x) < 3.2f && std::fabs(B[i].p1.z - other->from.z) < 3.2f) continue;
        if (yard_.exposed(i)) free_.push_back((int)i);
    }
    if (other && other->phase >= 1 && other->phase <= 3) lying -= std::min(LOAD, lying);
    const bool all = brought_ >= plan_.need; // (nothing to wait for any more)
    const float spare = lying - reserve(c.arm);
    if (free_.empty() || spare < (all && laidN_ < plan_.need ? 1.f : 4.f)) return false;
    // the bay furthest behind, or one whose colours are there
    bool whole = true;
    for (size_t b = 0; b < bays_.size(); b++)
        if (plan_.bays[b].arm == c.arm && !plan_.bays[b].extra && bays_[b].next < plan_.bays[b].count) whole = false;
    int at = -1;
    float least = 1e9f;
    for (size_t b = 0; b < bays_.size(); b++) {
        const as::Bay& y = plan_.bays[b];
        if (y.arm != c.arm || y.extra != whole || bays_[b].taken || bays_[b].next >= y.count) continue;
        const float u = plan_.slots[y.first + bays_[b].next].u;
        int fit = 0;
        for (int i : free_) fit += std::fabs(HUE[B[i].type] - u) < 0.12f;
        const float cost = (float)bays_[b].next / y.count + 0.4f * (1.f - std::min(fit, 6) / 6.f) + (y.extra ? 0.01f * b : 0.f);
        if (cost < least) { least = cost; at = (int)b; }
    }
    if (at < 0) return false;
    // the heap's block to go for: of the bay's colour, high up, or lying apart for long
    const float u = plan_.slots[plan_.bays[at].first + bays_[at].next].u;
    int go = -1;
    least = 1e9f;
    for (int i : free_) {
        const float cost = 9.f * std::fabs(HUE[B[i].type] - u) - 0.35f * B[i].p1.y - 0.05f * std::min(B[i].lain, 45.f);
        if (cost < least) { least = cost; go = i; }
    }
    c.bay = at;
    bays_[at].taken = true;
    c.from = vec3(B[go].p1.x, 0.f, B[go].p1.z);
    c.phase = 1;
    c.t = 0.f;
    return true;
}

// Over the heap: the blocks it takes (as many as are free round there), each to its place.
void ArchitectWorld::hookOn(Crane& c) {
    const std::vector<arch_yard::Block>& B = yard_.blocks();
    const as::Bay& y = plan_.bays[c.bay];
    BayState& bay = bays_[c.bay];
    int room = std::min(LOAD, y.count - bay.next), lying = 0;
    for (const arch_yard::Block& b : B) lying += (b.p1.x > 0.f) == (c.arm == 1) && b.frozen && b.gone <= 0.f;
    room = std::min(room, std::max(1, lying - (int)reserve(c.arm)));
    c.load.clear();
    const bool all = brought_ >= plan_.need;
    for (int k = 0; k < room; k++) {
        const float u = plan_.slots[y.first + bay.next + k].u;
        int best = -1;
        float least = 1e9f;
        for (size_t i = 0; i < B.size(); i++) {
            const arch_yard::Block& b = B[i];
            const float dx = b.p1.x - c.from.x, dz = b.p1.z - c.from.z;
            if (!b.frozen || b.lain < LAIN || b.gone > 0.f || dx * dx + dz * dz > 4.f * 4.f) continue;
            bool held = false;
            for (const Crane& o : cranes_)
                for (const Held& h : o.load) held |= h.id == b.id;
            for (const Held& h : c.load) held |= h.id == b.id;
            if (held) continue;
            // (nothing on it, but what goes with it)
            bool under = false;
            for (const arch_yard::Block& o : B)
                if (&o != &b && o.p1.y > b.p1.y + 0.13f && std::fabs(o.p1.x - b.p1.x) < 0.68f && std::fabs(o.p1.z - b.p1.z) < 0.68f) {
                    bool with = false;
                    for (const Held& h : c.load) with |= h.id == o.id;
                    if (!with) { under = true; break; }
                }
            if (under) continue;
            const float cost = 9.f * std::fabs(HUE[b.type] - u) - 0.3f * b.p1.y + 0.1f * std::sqrt(dx * dx + dz * dz);
            if (cost < least) { least = cost; best = (int)i; }
        }
        if (best < 0) break;
        // (a colour that does not belong there waits for its own bay, unless the heap grows or it is the end)
        if (!all && k > 0 && std::fabs(HUE[B[best].type] - u) > lerpf(0.12f, 0.24f, rush_)) break;
        Held h;
        h.type = B[best].type;
        h.id = B[best].id;
        h.seed = B[best].seed;
        h.drop = B[best].drop;
        h.p0 = h.p = B[best].p1;
        const vec4& q = B[best].q1;
        h.q0 = h.q = Q{q.x, q.y, q.z, q.w};
        c.load.push_back(h);
    }
    // (lifted off from the top of the heap)
    std::sort(c.load.begin(), c.load.end(), [](const Held& a, const Held& b) { return a.p0.y > b.p0.y; });
    for (size_t i = 0; i < c.load.size(); i++) c.load[i].wait = 0.05f * i;
    // the places in the order of the arena, the blocks in the order of their colours
    const int n = (int)c.load.size();
    if (n == 0) return;
    int order[LOAD];
    for (int i = 0; i < n; i++) order[i] = y.first + bay.next + i;
    std::sort(order, order + n, [&](int a, int b) { return plan_.slots[a].u != plan_.slots[b].u ? plan_.slots[a].u < plan_.slots[b].u : a < b; });
    std::sort(c.load.begin(), c.load.end(), [](const Held& a, const Held& b) { return HUE[a.type] != HUE[b.type] ? HUE[a.type] < HUE[b.type] : a.id < b.id; });
    vec3 mid(0.f, 0.f, 0.f);
    for (int i = 0; i < n; i++) mid = mid + plan_.slots[order[i]].c / (float)n;
    float top = -1e9f, high = 0.f;
    for (int i = 0; i < n; i++) {
        Held& h = c.load[i];
        h.slot = order[i];
        const as::Slot& s = plan_.slots[h.slot];
        // (drawn apart, each on a sling of its own length: never a row of blocks side by side, that would look like a piece)
        h.off = (s.c - mid) * 1.62f + vec3(0.f, 0.62f * ((h.slot - y.first) % 3), 0.f);
        h.q1 = squareTo(h.q0, s.yaw);
        top = std::max(top, h.off.y);
        high = std::max(high, s.c.y);
    }
    for (Held& h : c.load) h.off.y -= top + SLING;
    bay.next += n;
    c.to = vec3(mid.x, mid.y + top, mid.z);     // (the load's top, over its places)
    c.hoist = high + SLING + 2.8f;
    // (a load's lower row never comes down on what is there: laid from the lowest up)
    std::sort(c.load.begin(), c.load.end(), [&](const Held& a, const Held& b) { return a.slot < b.slot; });
}

void ArchitectWorld::updateCrane(Crane& c, float dt) {
    const float s = c.arm ? 1.f : -1.f;
    auto angleTo = [&](const vec3& p) { return c.a + wrapPi(std::atan2(-(p.z - c.base.z), p.x - c.base.x) - c.a); };
    auto radiusTo = [&](const vec3& p) {
        const float x = p.x - c.base.x, z = p.z - c.base.z;
        return std::clamp(std::sqrt(x * x + z * z), 3.5f, c.jib - 0.8f);
    };
    const vec3 heap = heapAt(c.arm);
    if (!c.primed) {
        const vec3 d(heap.x - c.base.x, 0.f, heap.z - c.base.z);
        c.a = c.ta = std::atan2(-d.z, d.x) + (&c < cranes_ + 2 ? 0.25f : -0.2f) * s;
        c.r = c.tr = radiusTo(heap) - 5.f;
        c.h = c.th = c.mast - 6.f;
        c.lastT = trolleyPos(c);
        c.primed = true;
    }
    const float speed = 1.f + 0.6f * rush_;
    if (c.phase == 0 && sink_ <= 0.f) startJob(c);
    c.t += dt;
    const vec3 at = c.phase >= 5 ? c.to : c.from;
    const float away = std::fabs(wrapPi(c.a - angleTo(at))) * c.r + std::fabs(c.r - radiusTo(at));
    const bool over = away < 0.6f && std::fabs(c.av) * c.r + std::fabs(c.rv) < 1.6f;
    auto next = [&](int phase) { c.phase = phase; c.t = 0.f; };
    switch (c.phase) {
    case 1: { // over the heap, coming down as it gets there
        c.ta = angleTo(c.from);
        c.tr = radiusTo(c.from);
        c.th = away > 7.f ? std::max(c.h, 9.f) : 5.4f + 0.55f * away;
        if (over && std::fabs(c.h - c.th) < 0.45f && std::fabs(c.sx) + std::fabs(c.sz) < 0.6f) {
            hookOn(c);
            if (c.load.empty()) { bays_[c.bay].taken = false; c.bay = -1; next(0); }
            else next(3);
        }
        break;
    }
    case 3: // the slings go down, one to a block; then they are off the heap
        if (c.t * speed > HOOK_T + 0.15f) {
            for (Held& h : c.load) {
                for (size_t i = 0; i < yard_.blocks().size(); i++)
                    if (yard_.blocks()[i].id == h.id) {
                        vec4 q;
                        yard_.pose(i, h.p0, q);
                        h.q0 = Q{q.x, q.y, q.z, q.w};
                        yard_.take(i);
                        break;
                    }
                h.t = 0.f;
            }
            next(4);
        }
        break;
    case 4: // up
        c.th = std::max(c.hoist, 9.f);
        if (c.h > c.th - 3.5f && c.t > 0.5f) next(5);
        break;
    case 5: // across
        c.ta = angleTo(c.to);
        c.tr = radiusTo(c.to);
        c.th = away < 3.f ? c.to.y + SLING + 1.1f + 0.5f * away : std::max(c.hoist, 9.f);
        if (over && std::fabs(c.h - c.th) < 0.4f && std::fabs(c.sx) + std::fabs(c.sz) < 0.5f) next(6);
        break;
    case 6: { // let down one after the other
        bool done = true;
        for (size_t i = 0; i < c.load.size(); i++) {
            Held& h = c.load[i];
            if (h.slot < 0) continue;
            if (!h.down) {
                if (c.t * speed < 0.07f * i) { done = false; continue; }
                h.down = true;
                h.t = 0.f;
                h.from = h.p;
                h.fromQ = h.q;
            }
            h.t += dt * speed;
            const float k = saturate(h.t / 0.55f);
            const as::Slot& sl = plan_.slots[h.slot];
            const float xz = smoothstepf(0.f, 0.62f, k), y = smoother(smoothstepf(0.12f, 1.f, k) * 0.5f + 0.5f * k);
            h.p = vec3(lerpf(h.from.x, sl.c.x, xz), lerpf(h.from.y, sl.c.y, y), lerpf(h.from.z, sl.c.z, xz));
            h.q = nlerp(h.fromQ, h.q1, xz);
            if (k >= 1.f) {
                laid_[h.slot] = {h.type, h.seed, h.q1, h.drop};
                laidN_++;
                h.slot = -1;
            } else done = false;
        }
        if (done) next(7);
        break;
    }
    case 7: // the slings come up
        if (c.t * speed > 0.22f) {
            c.load.clear();
            bays_[c.bay].taken = false;
            c.bay = -1;
            next(8);
        }
        break;
    case 8: // clear of the wall, free
        c.th = std::min(c.mast - 3.f, c.to.y + SLING + 2.6f);
        if (c.h > c.th - 1.2f) next(0);
        break;
    default: { // between two loads: it stands by over the heap, turning a little
        const float t = worldTime_ + 37.f * (float)(&c - cranes_);
        const vec3 d(heap.x - c.base.x, 0.f, heap.z - c.base.z);
        c.ta = c.a + wrapPi(std::atan2(-d.z, d.x) + 0.16f * std::sin(t * 0.13f) + (&c < cranes_ + 2 ? 0.2f : -0.16f) * s - c.a);
        c.tr = radiusTo(heap) - 4.f + 3.f * std::sin(t * 0.09f);
        c.th = c.mast - 7.f + 1.5f * std::sin(t * 0.11f);
        break;
    }
    }
    // ---- the motion: critically damped springs, capped speeds (eased starts and stops), then the sway
    const float idle = c.phase == 0 && c.t > 0.5f ? 0.3f : 1.f;
    const int sub = std::max(1, (int)std::ceil(dt * 120.f));
    const float h = dt / sub;
    for (int k = 0; k < sub; k++) {
        auto spring = [&](float& x, float& v, float target, float w, float vmax) {
            v += (w * w * (target - x) - 2.f * w * v) * h;
            v = std::clamp(v, -vmax, vmax);
            x += v * h;
        };
        spring(c.a, c.av, c.ta, 2.9f * std::sqrt(speed), 0.58f * speed * idle);
        spring(c.r, c.rv, c.tr, 3.f * std::sqrt(speed), 9.5f * speed * idle);
        spring(c.h, c.hv, c.th, 4.f * std::sqrt(speed), 10.f * speed * idle);
        const vec3 tp = trolleyPos(c), v = (tp - c.lastT) / h, acc = (v - c.lastV) / h;
        c.lastT = tp;
        c.lastV = v;
        const float L = std::max(3.f, c.mast - c.h), w2 = 40.f / L;
        c.svx += (-w2 * c.sx - 2.6f * c.svx - std::clamp(acc.x, -14.f, 14.f) * 0.11f) * h;
        c.svz += (-w2 * c.sz - 2.6f * c.svz - std::clamp(acc.z, -14.f, 14.f) * 0.11f) * h;
        c.sx = std::clamp(c.sx + c.svx * h, -1.5f, 1.5f);
        c.sz = std::clamp(c.sz + c.svz * h, -1.5f, 1.5f);
    }
    // ---- the load: it leaves the heap upward, then comes together under the hook
    if (c.phase == 4 || c.phase == 5 || c.phase == 6) {
        const vec3 hk = hookPos(c);
        for (size_t i = 0; i < c.load.size(); i++) {
            Held& b = c.load[i];
            if (b.down) continue;
            b.t += dt * speed;
            const float k = saturate((b.t - b.wait) / 1.15f);
            const vec3 to = hk + b.off;
            const float y = smoother(k), xz = smoothstepf(0.22f, 1.f, k);
            b.p = vec3(lerpf(b.p0.x, to.x, xz), lerpf(b.p0.y, to.y, y), lerpf(b.p0.z, to.z, xz));
            b.q = nlerp(b.q0, b.q1, smoothstepf(0.1f, 0.9f, k));
        }
    }
}

// =====================================================================================================
// A frame of the works
// =====================================================================================================

void ArchitectWorld::updateWorks(float dt, float workDt) {
    if (sink_ > 0.f) { // (a new game: all of it goes back into the ground, then the bare court)
        sink_ += dt / 1.3f;
        if (sink_ >= 1.f) newSite((int)std::lround(sceneLines()));
        return;
    }
    sinceThrow_ += dt;
    // the cleared blocks: pushed back through the well, then thrown (at the real speed, even in slow motion)
    for (size_t i = 0; i < clearing_.size();) {
        ClearCell& c = clearing_[i];
        c.t += dt * clearPace_;
        if (c.t < c.delay + 0.13f) { i++; continue; }
        throwBlock(c.x, c.y, c.type, c.seed, c.power, c.drop);
        clearing_[i] = clearing_.back();
        clearing_.pop_back();
    }
    yard_.step(dt);
    if (workDt <= 1e-6f) return; // (a paused frame moves nothing)
    const int most = std::max(heapCount(0), heapCount(1));
    const float want = std::max(smoothstepf(16.f, 52.f, (float)most), laidN_ < plan_.need ? 1.5f * smoothstepf(0.75f, 0.95f, (float)brought_ / plan_.need) : 0.f); // (the end: nothing may be left out)
    rush_ = approach(rush_, want, 0.8f, workDt);
    for (Crane& c : cranes_) {
        updateCrane(c, workDt);
        c.beacon = approach(c.beacon, 0.f, 1.5f, dt);
    }
    p_ = std::min(saturate((float)brought_ / std::max(1, plan_.need)), p_ + 0.02f * workDt);
}

void ArchitectWorld::pushBlock(const vec3& p, const Q& q, int type, float seed, float scale, float drop) {
    const vec3 col = pieceCol(type, drop);
    const float s = as::BLOCK_S * scale;
    inst_[as::BOX].push_back({{p.x, p.y, p.z, seed}, {s, s, s, (float)as::BLOCK}, {col.x, col.y, col.z, 0.f}, {q.x, q.y, q.z, q.w}, {0.f, 0.f, 0.f, 0.f}});
}

void ArchitectWorld::drawWorks() {
    const float down = sink_ > 0.f ? -(plan_.top + 2.f) * smoothstepf(0.f, 1.f, sink_) : 0.f;
    for (size_t i = 0; i < laid_.size(); i++)
        if (laid_[i].type >= 0) pushBlock(plan_.slots[i].c + vec3(0.f, down, 0.f), laid_[i].q, laid_[i].type, laid_[i].seed, 1.f, laid_[i].drop);
    yard_.turn(thrownAt(0.f)); // (thrown in a drop, they keep its colors: in the heap, on the hook, in the building)
    const std::vector<arch_yard::Block>& B = yard_.blocks();
    for (size_t i = 0; i < B.size(); i++) {
        vec3 p;
        vec4 q;
        yard_.pose(i, p, q);
        pushBlock(p + vec3(0.f, down, 0.f), Q{q.x, q.y, q.z, q.w}, B[i].type, B[i].seed, 1.f - B[i].gone, B[i].drop);
    }
    for (const Crane& c : cranes_) {
        if (c.phase < 4 || c.phase > 6) continue; // (before, they are the heap's; after, the arena's)
        for (const Held& h : c.load)
            if (h.slot >= 0) pushBlock(h.p + vec3(0.f, down, 0.f), h.q, h.type, h.seed, 1.f, h.drop);
    }
}

void ArchitectWorld::drawCranes() {
    const as::Palette& P = pal_;
    const vec3 paint = P.crane, dark(0.05f, 0.05f, 0.055f), steel(0.35f, 0.36f, 0.38f);
    auto rod = [&](const vec3& a, const vec3& b, float w, int mat, const vec3& col) {
        const vec3 d = b - a;
        const float l = length(d);
        if (l > 1e-3f) pushRaw(as::CYL, (a + b) * 0.5f, vec3(w, l, w), as::qFromY(d), mat, col);
    };
    for (const Crane& c : cranes_) {
        // the pad, the mast
        pushRaw(as::BOX, c.base + vec3(0, 0.3f, 0), vec3(4.2f, 0.6f, 4.2f), Q{}, as::CONCRETE, P.concrete * 0.95f);
        pushRaw(as::BOX, c.base + vec3(0, 0.3f + c.mast * 0.5f, 0), vec3(1.5f, c.mast, 1.5f), Q{}, as::LATTICE, paint);
        const Q q = qYaw(c.a);
        const vec3 dir(std::cos(c.a), 0.f, -std::sin(c.a));
        const vec3 top = c.base + vec3(0, c.mast + 0.3f, 0);
        // the slewing ring and the cab
        pushRaw(as::BOX, top + vec3(0, 0.4f, 0), vec3(2.f, 0.8f, 2.f), q, as::STEEL, paint * 0.85f);
        pushRaw(as::BOX, top + vec3(0, 1.1f, 0) + qRot(q, vec3(0.8f, 0.f, 1.35f)), vec3(1.4f, 1.6f, 1.2f), q, as::STEEL, vec3(0.85f, 0.85f, 0.82f));
        pushRaw(as::BOX, top + vec3(0, 1.3f, 0) + qRot(q, vec3(1.51f, 0.f, 1.35f)), vec3(0.04f, 0.9f, 1.f), q, as::FRAME, vec3(0.04f, 0.06f, 0.08f));
        // the tower's head, the jib and the counter-jib with its ballast
        const float headH = 3.4f, J = c.jib, C = 8.f;
        pushRaw(as::BOX, top + vec3(0, 0.8f + headH * 0.5f, 0), vec3(1.f, headH, 1.f), q, as::LATTICE, paint);
        const vec3 jy = top + vec3(0, 1.25f, 0);
        pushRaw(as::BOX, jy + dir * (J * 0.5f + 0.5f), vec3(J, 0.95f, 0.95f), q, as::LATTICE, paint);
        pushRaw(as::BOX, jy - dir * (C * 0.5f + 0.5f), vec3(C, 0.8f, 1.2f), q, as::LATTICE, paint);
        pushRaw(as::BOX, jy - dir * (C * 0.5f + 0.5f) + vec3(0, 0.45f, 0), vec3(C, 0.1f, 1.3f), q, as::STEEL, steel);
        for (int k = 0; k < 3; k++)
            pushRaw(as::BOX, jy - dir * (C - 0.5f - k * 0.95f) + vec3(0, -0.8f, 0), vec3(0.9f, 1.7f, 1.6f), q, as::CONCRETE, vec3(0.32f, 0.32f, 0.31f));
        const vec3 apex = top + vec3(0, 0.8f + headH, 0);
        rod(apex, jy + dir * (J * 0.62f) + vec3(0, 0.45f, 0), 0.08f, as::STEEL, steel);
        rod(apex, jy - dir * (C + 0.3f) + vec3(0, 0.45f, 0), 0.08f, as::STEEL, steel);
        // its lamps: at the apex and the tip (lit at night, and by a quad)
        const float lit = std::max(night_, c.beacon);
        if (lit > 0.02f)
            for (const vec3& p : {apex + vec3(0, 0.25f, 0), jy + dir * (J + 0.5f)}) glow(p, 0.8f + 0.5f * c.beacon, vec3(1.f, 0.12f, 0.06f) * (2.6f * lit), 0.4f);
        // the trolley, the cables, the hook block
        const vec3 tp = trolleyPos(c) + vec3(0, 0.35f, 0), hk = hookPos(c);
        pushRaw(as::BOX, tp, vec3(1.1f, 0.4f, 1.2f), q, as::STEEL, steel);
        for (float o : {-0.16f, 0.16f}) {
            const vec3 side = qRot(q, vec3(0, 0, o));
            rod(tp + side, hk + side * 0.6f + vec3(0, 0.45f, 0), 0.05f, as::CABLE, dark);
        }
        pushRaw(as::BOX, hk + vec3(0, 0.15f, 0), vec3(0.6f, 0.8f, 0.42f), q, as::STEEL, vec3(0.88f, 0.54f, 0.02f));
        // the slings, one to a block: going down to it, holding it, coming up again
        const vec3 ring = hk - vec3(0, 0.25f, 0);
        const float speed = 1.f + 0.6f * rush_;
        for (const Held& b : c.load) {
            const vec3 lug = b.p + vec3(0, as::BLOCK_S * 0.5f, 0);
            float k = 1.f;
            if (c.phase == 3) k = smoothstepf(0.f, HOOK_T, c.t * speed);
            else if (c.phase == 7) k = 1.f - smoothstepf(0.f, 0.22f, c.t * speed);
            if (k > 0.02f) rod(ring, ring + (lug - ring) * k, 0.045f, as::CABLE, dark);
        }
    }
}
