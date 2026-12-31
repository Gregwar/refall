// ARCHITECT's yard (see yard.hpp): WHITE ROOM's way with its cubes. A fixed step (120 Hz), a block still for a moment
// turned into a static body (a heap costs nothing, and a block landing on it wakes only what it hits), a block gone waking
// those it held.
#include "worlds/architect/yard.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib> // (before q3.h, which takes rand() for granted)

#include "q3.h"
#include "worlds/architect/site.hpp"

namespace arch_yard {

namespace {

constexpr float GRAVITY = 30.f, STEP = 1.f / 120.f;
constexpr int MAX_STEPS = 4;      // per frame (after a long frame the blocks lag rather than cost more)
constexpr float H = arch_site::BLOCK_S * 0.5f;
// A block that turns solid (see land) inside one lying there is a ghost: it has a layer of its own (one of 30), which
// those leave until it is clear of them.
constexpr int GHOST = 1 << 30, SOLID = ~GHOST;
constexpr float GHOST_MAX = 1.f;  // (one still inside another by then meets it all the same)
constexpr float BUSY_MAX = 6.f;   // seconds a block may keep moving (wedged, jittering) before it is held where it is
constexpr float FREEZE = 0.25f;   // seconds still before a block turns static
constexpr float STILL_V = 0.15f, STILL_W = 0.3f; // still: slower than this (units/s, radians/s)
constexpr float SKIN = 0.004f;    // (a resting box sinks into what holds it by the solver's slop: the colliders a little larger)

q3Vec3 qv(const vec3& v) { return q3Vec3(v.x, v.y, v.z); }
vec3 vq(const q3Vec3& v) { return vec3(v.x, v.y, v.z); }
void axesOf(const vec4& q, vec3 (&ax)[3]) {
    const float x = q.x, y = q.y, z = q.z, w = q.w;
    ax[0] = vec3(1.f - 2.f * (y * y + z * z), 2.f * (x * y + w * z), 2.f * (x * z - w * y));
    ax[1] = vec3(2.f * (x * y - w * z), 1.f - 2.f * (x * x + z * z), 2.f * (y * z + w * x));
    ax[2] = vec3(2.f * (x * z + w * y), 2.f * (y * z - w * x), 1.f - 2.f * (x * x + y * y));
}
// how deep two blocks overlap: the least overlap over the separating axes (< 0: apart)
float overlap(const vec3& pa, const vec4& qa, const vec3& pb, const vec4& qb) {
    vec3 A[3], B[3], L[15];
    axesOf(qa, A);
    axesOf(qb, B);
    int n = 0;
    for (int i = 0; i < 3; i++) { L[n++] = A[i]; L[n++] = B[i]; }
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            const vec3 c = cross(A[i], B[j]);
            if (dot(c, c) > 1e-4f) L[n++] = normalize(c);
        }
    const vec3 d = pb - pa;
    float o = 1e9f;
    for (int k = 0; k < n; k++) {
        float r = 0.f;
        for (int i = 0; i < 3; i++) r += H * (std::fabs(dot(A[i], L[k])) + std::fabs(dot(B[i], L[k])));
        o = std::min(o, r - std::fabs(dot(d, L[k])));
    }
    return o;
}
struct Waker : q3QueryCallback {
    bool ReportShape(q3Box* box) override {
        box->body->SetToAwake();
        return true;
    }
};

} // namespace

Yard::Yard() { b_.reserve(CAP + 64); }
Yard::~Yard() = default;

// The place as the blocks feel it (static boxes): the ground, the front of the yard (nothing comes nearer than `front`: the
// well and the HUD's panes stand before it, and the HUD's lines in the screen's lower corners), its far sides, the arena's
// foot, and a wall far behind the well.
void Yard::place(float front, float clear, float eye) {
    clearX_ = clear;
    eyeZ_ = eye;
    b_.clear();
    acc_ = 0.f;
    world_ = std::make_unique<q3Scene>(STEP, q3Vec3(0.f, -GRAVITY, 0.f), 10);
    q3BodyDef def;
    def.bodyType = eStaticBody;
    def.layers = ~0;
    q3Body* ground = world_->CreateBody(def);
    auto add = [&](const vec3& c, const vec3& size, float yaw) {
        q3Transform tx;
        q3Identity(tx);
        tx.position = qv(c);
        tx.rotation = q3Quaternion(q3Vec3(0.f, 1.f, 0.f), yaw).ToMat3();
        q3BoxDef box;
        box.Set(tx, qv(size));
        box.SetFriction(0.9f);
        box.SetRestitution(0.f);
        ground->AddBox(box);
    };
    const float BIG = 60.f;
    add(vec3(0.f, -1.f + SKIN, 0.f), vec3(2.f * BIG, 2.f, 2.f * BIG), 0.f);
    add(vec3(0.f, BIG * 0.5f, front + 5.f), vec3(2.f * BIG, BIG, 10.f), 0.f);
    add(vec3(0.f, 5.f, -17.f), vec3(26.f, 10.f, 5.f), 0.f);
    for (int s = -1; s <= 1; s += 2) add(vec3(s * 28.f, BIG * 0.5f, -10.f), vec3(4.f, BIG, 40.f), 0.f);
    for (int k = -4; k <= 4; k++) { // (a wall of flat strips round the arena's foot)
        const float a = k * 0.3f, r = arch_site::RADIUS - 5.6f + 1.f;
        add(vec3(std::sin(a) * r, 5.f, -std::cos(a) * r), vec3(8.2f, 10.f, 2.f), -a);
    }
}

// A block's body at its pose: dynamic (moving), or static (frozen).
void Yard::make(Block& e, bool dynamic, const vec3& v, const vec3& w) {
    if (e.body) world_->RemoveBody(e.body);
    q3BodyDef def;
    def.bodyType = dynamic ? eDynamicBody : eStaticBody;
    def.position = qv(e.p1);
    const vec4& q = e.q1;
    const float s = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
    def.axis = s > 1e-6f ? q3Vec3(q.x / s, q.y / s, q.z / s) : q3Vec3(0.f, 1.f, 0.f);
    def.angle = 2.f * std::atan2(s, q.w);
    def.linearVelocity = qv(v);
    def.angularVelocity = qv(w);
    def.layers = e.layers;
    def.angularDamping = 0.8f;
    e.body = world_->CreateBody(def);
    q3BoxDef box;
    q3Transform tx;
    q3Identity(tx);
    const float d = 2.f * (H + SKIN);
    box.Set(tx, q3Vec3(d, d, d));
    box.SetFriction(0.8f);
    box.SetRestitution(0.12f);
    e.body->AddBox(box);
    e.frozen = !dynamic;
    e.still = 0.f;
    if (!dynamic) e.busy = 0.f;
    e.rest = e.p1;
}

// A block moved (or is gone): the frozen ones it touches wake, those above it (they may have rested or leant on it), or
// all of them after a hit.
void Yard::wake(const Block& m, bool hard) {
    for (Block& o : b_) {
        if (!o.frozen || &o == &m) continue;
        const vec3 d = o.p1 - m.p1, r = o.ext + m.ext + vec3(0.08f);
        if (std::fabs(d.x) > r.x || std::fabs(d.y) > r.y || std::fabs(d.z) > r.z) continue;
        if (hard || d.y > 0.25f * H) make(o, true, vec3(0.f), vec3(0.f));
    }
}

void Yard::throwOut(const vec3& from, const vec3& to, float up, const vec3& spin, int type, float seed, int side, float drop) {
    Block e;
    const float T = (up + std::sqrt(up * up + 2.f * GRAVITY * std::max(0.f, from.y - to.y))) / GRAVITY; // its flight
    const vec3 v((to.x - from.x) / T, up, (to.z - from.z) / T);
    e.p0 = e.p1 = e.rest = from;
    e.q0 = e.q1 = vec4(0.f, 0.f, 0.f, 1.f);
    e.ext = vec3(H, H, H);
    e.type = type;
    e.seed = seed;
    e.drop = drop;
    e.id = ++idSeq_;
    e.side = side;
    e.layers = 0;
    e.flying = true;
    make(e, true, v, spin);
    b_.push_back(e);
    // over the cap (rows still coming when there is nothing left to build): the oldest at rest shrinks away
    int n = 0;
    for (const Block& o : b_) n += o.gone <= 0.f;
    if (n > CAP)
        for (Block& o : b_)
            if (o.frozen && o.gone <= 0.f) { o.gone = 1e-3f; break; }
}

void Yard::turn(float k) {
    for (Block& e : b_) {
        e.settled |= e.lain > 0.f;
        if (!e.settled || (e.drop > 0.f && e.drop < 1.f)) e.drop = std::max(e.drop, k);
    }
}

// Behind the well a row's blocks fly through each other (they would knock each other down there); from its side on, they are
// solid: those inside another at that moment, once they are clear of it.
void Yard::land(size_t i) {
    Block& e = b_[i];
    e.flying = false;
    e.layers = SOLID;
    for (Block& o : b_)
        if (&o != &e && !o.ghost && !o.flying && length(o.p1 - e.p1) < 3.5f * H && overlap(e.p1, e.q1, o.p1, o.q1) > 0.f) {
            if (!e.ghost) {
                e.ghost = 1 << (ghostSeq_++ % 30);
                e.layers = e.ghost | GHOST;
            }
            o.layers &= ~e.ghost;
            o.body->SetLayers(o.layers);
        }
    make(e, true, vq(e.body->GetLinearVelocity()), vq(e.body->GetAngularVelocity()));
}

void Yard::step(float dt) {
    acc_ += dt;
    int n = 0;
    for (; acc_ >= STEP && n < MAX_STEPS; n++, acc_ -= STEP) {
        for (Block& e : b_) {
            e.p0 = e.p1;
            e.q0 = e.q1;
            if (e.frozen) { e.lain += STEP; continue; }
            if (e.flying) {
                if (std::fabs(e.p1.x) < clearX_ * (1.f - e.p1.z / eyeZ_) + 0.3f && e.p1.y > 1.f) continue;
                land(&e - b_.data());
            }
            const q3Vec3 lv = e.body->GetLinearVelocity(), av = e.body->GetAngularVelocity();
            const bool awake = e.body->IsAwake();
            if (std::fabs(e.p1.x) < clearX_ * (1.f - e.p1.z / eyeZ_) && std::fabs(lv.x) < 6.f && lv.y < 3.f && e.p1.y < 4.f) { // out of there
                if (!awake) e.body->SetToAwake();
                e.body->SetLinearVelocity(q3Vec3(approach(lv.x, e.side ? 6.f : -6.f, 14.f, STEP), lv.y, lv.z));
                e.still = 0.f;
                e.busy = std::min(e.busy, 2.f);
                continue;
            }
            if (!awake || (q3Dot(lv, lv) < STILL_V * STILL_V && q3Dot(av, av) < STILL_W * STILL_W)) e.still += STEP;
            else e.still = 0.f;
            if ((e.still > FREEZE || e.busy > BUSY_MAX) && !e.ghost) { make(e, false, vec3(0.f), vec3(0.f)); continue; }
            if (awake) e.busy += STEP;
        }
        world_->Step();
        for (Block& e : b_) {
            if (e.frozen) continue;
            e.p1 = vq(e.body->GetTransform().position);
            const q3Quaternion r = e.body->GetQuaternion();
            e.q1 = vec4(r.x, r.y, r.z, r.w);
            vec3 ax[3];
            axesOf(e.q1, ax);
            for (int k = 0; k < 3; k++) (&e.ext.x)[k] = H * (std::fabs((&ax[0].x)[k]) + std::fabs((&ax[1].x)[k]) + std::fabs((&ax[2].x)[k]));
        }
        for (size_t i = 0; i < b_.size(); i++) {
            const Block& e = b_[i];
            if (e.frozen || e.flying || !e.body->IsAwake()) continue;
            const q3Vec3 v = e.body->GetLinearVelocity();
            const vec3 d = e.p1 - e.rest;
            if (dot(d, d) > 0.08f * 0.08f) {
                b_[i].lain = 0.f; // (it has left its place: it has to lie a while again)
                wake(e, q3Dot(v, v) > 16.f);
            }
        }
    }
    if (n == MAX_STEPS) acc_ = std::min(acc_, STEP);
    for (Block& e : b_) {
        if (!e.ghost) continue;
        bool clear = e.busy > GHOST_MAX;
        if (!clear) {
            clear = true;
            for (const Block& o : b_) {
                if (&o == &e || o.ghost || o.flying || (o.layers & e.ghost)) continue;
                const vec3 d = o.p1 - e.p1, r = o.ext + e.ext;
                if (std::fabs(d.x) < r.x && std::fabs(d.y) < r.y && std::fabs(d.z) < r.z && overlap(e.p1, e.q1, o.p1, o.q1) > 0.f) { clear = false; break; }
            }
        }
        if (!clear) continue;
        for (Block& o : b_)
            if (&o != &e && !o.ghost && !o.flying && !(o.layers & e.ghost)) {
                o.layers |= e.ghost;
                o.body->SetLayers(o.layers);
            }
        // (a new body, so that those already touching it are found)
        e.ghost = 0;
        e.layers = SOLID;
        make(e, true, vq(e.body->GetLinearVelocity()), vq(e.body->GetAngularVelocity()));
    }
    for (size_t i = 0; i < b_.size();) {
        if (b_[i].gone > 0.f && (b_[i].gone += dt / 1.2f) >= 1.f) drop(i);
        else i++;
    }
}

void Yard::drop(size_t i) {
    const Block e = b_[i];
    b_[i] = b_.back();
    b_.pop_back();
    world_->RemoveBody(e.body);
    if (e.ghost)
        for (Block& o : b_)
            if (!o.ghost && !o.flying && !(o.layers & e.ghost)) {
                o.layers |= e.ghost;
                o.body->SetLayers(o.layers);
            }
    wake(e, false);
    q3AABB box;
    box.min = qv(e.p1 - e.ext - vec3(0.1f));
    box.max = qv(e.p1 + e.ext + vec3(0.1f));
    Waker w;
    world_->QueryAABB(&w, box);
}
void Yard::take(size_t i) { drop(i); }

bool Yard::exposed(size_t i) const {
    const Block& e = b_[i];
    for (const Block& o : b_)
        if (&o != &e && o.p1.y > e.p1.y + 0.3f * H && std::fabs(o.p1.x - e.p1.x) < 1.5f * H && std::fabs(o.p1.z - e.p1.z) < 1.5f * H) return false;
    return true;
}

void Yard::pose(size_t i, vec3& p, vec4& q) const {
    const Block& e = b_[i];
    const float k = saturate(acc_ / STEP);
    p = lerp(e.p0, e.p1, k);
    const float d = e.q0.x * e.q1.x + e.q0.y * e.q1.y + e.q0.z * e.q1.z + e.q0.w * e.q1.w, s = d < 0.f ? -1.f : 1.f;
    vec4 r(lerpf(e.q0.x, e.q1.x * s, k), lerpf(e.q0.y, e.q1.y * s, k), lerpf(e.q0.z, e.q1.z * s, k), lerpf(e.q0.w, e.q1.w * s, k));
    const float l = 1.f / std::sqrt(std::max(1e-9f, r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w));
    q = vec4(r.x * l, r.y * l, r.z * l, r.w * l);
}

} // namespace arch_yard
