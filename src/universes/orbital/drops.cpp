// ORBITAL STATION's drops (see drops.hpp): the cameras of the three moves, what each draws.
#include "universes/orbital/drops.hpp"

#include "universes/orbital/builder.hpp"
#include "universes/orbital/drop_shaders.hpp"
#include "universes/orbital/shaders.hpp"

using namespace orbital;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::setMat;

namespace {
std::string withHead(const char* src, const std::string& head) {
    std::string s(src);
    s.insert(s.find('\n') + 1, head);
    return s;
}
static void instances(GLuint& vbo, const std::vector<float>& in, int n) {
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, in.size() * sizeof(float), in.data(), GL_STATIC_DRAW);
    for (int i = 0; i < n; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 4 * n, (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glBindVertexArray(0);
}
} // namespace

void OrbitalUniverse::Drop::init() {
    namespace ds = orbital_drop_shaders;
    // (the noise from the planet's baked lattice)
    const std::string head = std::string("#define NOISE3_TEX\n#define NOISE3_N 128.0\n") + orbital_shaders::COMMON_GLSL;
    auto make = [&](const char* fs, const char* name) {
        return ugl::program(withHead(ugl::FULLSCREEN_VS, head).c_str(), withHead(fs, head + ds::RAY_GLSL).c_str(), name);
    };
    progDawn = make(ds::DAWN_FS, "orbital dawn");
    progStorm = make(ds::STORM_FS, "orbital storm");
    progSheet = make(ds::SHEET_FS, "orbital ring sheet");
    progIce = ugl::program(withHead(ds::ICE_VS, head).c_str(), withHead(ds::ICE_FS, head).c_str(), "orbital ice");
    makeIce(0);
    makeIce(1);
}

void OrbitalUniverse::Drop::pick() {
    static const int forced = std::getenv("REFALL_ORBITAL_DROP") ? std::atoi(std::getenv("REFALL_ORBITAL_DROP")) : 0;
    if (forced >= 1 && forced <= COUNT) which = forced - 1;
    else which = which < 0 ? draw.irange(0, COUNT - 1) : (which + draw.irange(1, COUNT - 1)) % COUNT;
}

// The boulders: a ball (an icosahedron, cut finer for the big ones), thrown over their field once.
void OrbitalUniverse::Drop::makeIce(int m) {
    const float g = 1.618034f;
    const vec3 V[12] = {{-1, g, 0}, {1, g, 0}, {-1, -g, 0}, {1, -g, 0}, {0, -1, g}, {0, 1, g}, {0, -1, -g}, {0, 1, -g}, {g, 0, -1}, {g, 0, 1}, {-g, 0, -1}, {-g, 0, 1}};
    const int F[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                          {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    std::vector<vec3> tri;
    for (auto& f : F)
        for (int i : f) tri.push_back(normalize(V[i]));
    for (int pass = 0; pass < (m ? 1 : 3); pass++) {
        std::vector<vec3> n;
        for (size_t i = 0; i < tri.size(); i += 3) {
            const vec3 a = tri[i], b = tri[i + 1], c = tri[i + 2];
            const vec3 ab = normalize(a + b), bc = normalize(b + c), ca = normalize(c + a);
            for (const vec3& v : {a, ab, ca, ab, b, bc, ca, bc, c, ab, bc, ca}) n.push_back(v);
        }
        tri.swap(n);
    }
    iceVerts[m] = (GLsizei)tri.size();
    std::vector<float> in;
    Rng r{0x1CE + (uint64_t)m};
    for (int i = 0; i < (m ? 1100 : 80); i++) {
        const float u = r.uniform();
        const float s = m ? 0.05f + 0.22f * u * u * u : 0.26f + 0.62f * u * u * u;
        in.insert(in.end(), {r.uniform(), r.uniform(), r.uniform(), s, r.uniform(), r.uniform(), r.uniform(), r.uniform()});
    }
    iceCount[m] = (GLsizei)(in.size() / 8);
    glGenVertexArrays(1, &iceVao[m]);
    glBindVertexArray(iceVao[m]);
    glGenBuffers(1, &iceVbo[m]);
    glBindBuffer(GL_ARRAY_BUFFER, iceVbo[m]);
    glBufferData(GL_ARRAY_BUFFER, tri.size() * sizeof(vec3), tri.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(vec3), nullptr);
    instances(iceInst[m], in, 2);
}

void OrbitalUniverse::Drop::update(bool drop, const MusicState& m, bool playing, float step, bool planetScale) {
    dt = step;
    if (dt <= 0.f) return;
    const bool known = m.hasSong && m.toDrop >= 0.f && playing;
    const float to = known ? m.toDrop : -1.f;
    const bool jumped = known && lastTo >= 0.f && std::fabs(lastTo - to - dt * rate) > 0.25f;
    if (known && lastTo >= 0.f && !jumped) rate = approach(rate, std::clamp((lastTo - to) / dt, 0.1f, 2.f), 6.f, dt);
    lastTo = to;
    if (drop && !on) {
        b0 = std::round(m.beat);
        lastBeat = -1;
        since = 0.f;
    }
    on = drop;
    if (on) since += dt;

    // how long the way there is: about 2.8 s, whole pairs of beats
    const float pair = 120.f / std::clamp(m.bpm, 40.f, 220.f), way = pair * std::max(1.f, std::round(2.8f / pair));
    const float stay = way + BACK_T + 0.4f; // (another one so close: no point in going back)
    const bool wanted = on || (known && to <= ((how == THERE || how == SPRING) ? stay : way + 0.01f));
    if (wanted) {
        if (how == AWAY || how == BACK || (how == COMING && jumped && !on)) {
            if (how == AWAY) { pick(); whole = planetScale; reach = -1.f; go = 0.f; sunk = lit = 0.f; turned = vec4(); }
            if (how != COMING) { v /= rate; a /= rate * rate; }
            if (!on && to >= 1.2f) { course(1.f, to + dt * rate); how = COMING; } // (from where it was a frame ago)
            else { v *= rate; how = SPRING; }
        }
    } else if (how != AWAY && how != BACK) {
        if (how == COMING) { v *= rate; a *= rate * rate; }
        course(0.f, std::max(1.3f, BACK_T * std::sqrt(std::max(s, 0.f))));
        how = BACK;
    }
    if (how == COMING) {
        if (on) { s = 1.f; v = a = 0.f; how = THERE; } // (the song's clock has brought it there)
        else along(len - to);
    } else if (how == BACK) {
        along(at + dt);
        if (at >= len) { s = v = a = 0.f; how = AWAY; }
    } else if (how == SPRING) {
        const int n = std::max(1, (int)std::ceil(dt / 0.004f));
        for (int i = 0; i < n; i++) {
            a = 3.6f * 3.6f * (1.f - s) - 2.f * 3.6f * v;
            v += a * dt / n;
            s += v * dt / n;
        }
    }
    s = std::clamp(s, 0.f, 1.f);
    if (how == AWAY) return;

    // the scene's own answer to the hit: from a moment before it to a moment after (once there, for one not foreseen)
    const float h = on ? (how == SPRING ? since - 0.95f : since) : how == COMING || how == THERE ? -to : -9.f;
    if (how == BACK) {
        sunk = approach(sunk, 0.f, 1.2f, dt);
        lit = approach(lit, 0.f, 1.2f, dt);
    } else {
        sunk = std::max(sunk, smoothstepf(-0.26f, 0.08f, h));
        lit = std::max(lit, which == ICE_RINGS ? smoothstepf(-0.06f, 0.45f, h) : smoothstepf(-0.05f, 0.18f, h));
    }
    const float bt = std::max(0.f, (float)(m.beat - b0));
    const float fb = bt - std::floor(bt), f4 = 4.f * (bt * 0.25f - std::floor(bt * 0.25f));
    auto pulse = [](float x, float k) { return (1.f - std::exp(-x * 26.f)) * std::exp(-x * k); };
    hit = approach(hit, on ? pulse(fb, 3.6f) : 0.f, 40.f, dt);
    bar = approach(bar, on && bt >= 4.f ? pulse(f4, 1.6f) : 0.f, 40.f, dt);
    pace = approach(pace, on ? 0.8f : 0.3f, 5.f, dt); // (slow until the hit sets it going)
    go += dt * (pace + 0.7f * hit + 0.5f * bar);
    const int ib = (int)std::floor(bt);
    if (on && ib != lastBeat) {
        lastBeat = ib;
        // on the hit a glow runs once round the wall; then a flash in it on each beat, by turns left and right of the
        // well, both on the downbeat
        for (int i = 0; i < (ib > 0 && ib % 4 == 0 ? 2 : 1); i++) {
            const float side = (ib + i) % 2 ? 1.f : -1.f, an = rng.range(-0.7f, 0.7f);
            Bolt& b = bolts[nextBolt++ % 4];
            b.r0 = rng.range(1.35f, 1.9f);
            b.an = side > 0.f ? an : PI - an;
            b.run = ib == 0 ? -TAU / 0.9f : 0.f;
            b.k = ib == 0 ? 0.7f : ib % 4 == 0 ? 0.95f : 0.7f;
            b.r = ib == 0 ? 0.42f : rng.range(0.28f, 0.45f);
            b.age = 0.f;
        }
    }
    for (Bolt& b : bolts) {
        b.age += dt;
        const float an = b.an + b.run * std::min(b.age, 0.9f);
        b.x = b.r0 * std::cos(an);
        b.z = b.r0 * std::sin(an);
        b.lit = b.k * (1.f - std::exp(-b.age * 9.f)) * (b.run != 0.f ? 1.f - smoothstepf(0.55f, 1.3f, b.age) : std::exp(-b.age * 4.f));
    }
}

namespace {
vec3 slerpDir(const vec3& a, const vec3& b, float t) {
    const float c = std::clamp(dot(a, b), -1.f, 1.f), an = std::acos(c);
    if (an < 1e-4f) return a;
    return normalize(a * (std::sin((1.f - t) * an) / std::sin(an)) + b * (std::sin(t * an) / std::sin(an)));
}
// k of the turn from the axes (l, r, u) to (l1, r1, u1). `q` is that turn as a quaternion, kept from frame to frame: past
// a half turn, as the usual view itself moves, it goes on the same way round instead of flipping to the shorter one.
void turnTo(vec3& l, vec3& r, vec3& u, const vec3& l1, const vec3& r1, const vec3& u1, float k, vec4& q) {
    float m[3][3];
    const float a[3][3] = {{l.x, l.y, l.z}, {r.x, r.y, r.z}, {u.x, u.y, u.z}}, b[3][3] = {{l1.x, l1.y, l1.z}, {r1.x, r1.y, r1.z}, {u1.x, u1.y, u1.z}};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) m[i][j] = b[0][i] * a[0][j] + b[1][i] * a[1][j] + b[2][i] * a[2][j];
    vec4 n;
    const float w2 = 1.f + m[0][0] + m[1][1] + m[2][2], x2 = 1.f + m[0][0] - m[1][1] - m[2][2], y2 = 1.f - m[0][0] + m[1][1] - m[2][2],
                z2 = 1.f - m[0][0] - m[1][1] + m[2][2];
    if (w2 >= x2 && w2 >= y2 && w2 >= z2) n = vec4(m[2][1] - m[1][2], m[0][2] - m[2][0], m[1][0] - m[0][1], w2);
    else if (x2 >= y2 && x2 >= z2) n = vec4(x2, m[0][1] + m[1][0], m[0][2] + m[2][0], m[2][1] - m[1][2]);
    else if (y2 >= z2) n = vec4(m[0][1] + m[1][0], y2, m[1][2] + m[2][1], m[0][2] - m[2][0]);
    else n = vec4(m[0][2] + m[2][0], m[1][2] + m[2][1], z2, m[1][0] - m[0][1]);
    const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z + n.w * n.w), was = n.x * q.x + n.y * q.y + n.z * q.z + n.w * q.w;
    const float f = (was != 0.f ? was < 0.f : n.w < 0.f) ? -1.f / len : 1.f / len;
    q = vec4(n.x * f, n.y * f, n.z * f, n.w * f);
    const vec3 ax(q.x, q.y, q.z);
    const float sn = length(ax);
    if (sn < 1e-5f) return;
    for (vec3* v : {&l, &r, &u}) *v = rotateAxis(*v, ax / sn, 2.f * std::atan2(sn, q.w) * k);
}
} // namespace

// The drop's camera and lights for this frame, from the station's camera (updateCamera has set it).
void OrbitalUniverse::dropCamera() {
    Drop& T = *drop_;
    const float s = T.s;
    const vec3 E0 = eye_ - EARTH_C, L0 = look_, R0 = camR_, U0 = camU_;
    T.cam = {E0, L0, R0, U0};
    T.sunDir = normalize(pal_.sunDir);
    T.litDir = normalize(pal_.litDir);
    T.sunVis = pal_.sunVis;
    T.sunOut = 0.f;
    T.keyDir = normalize(pal_.keyDir);
    T.keyC = pal_.keyC * pal_.keyK;
    T.cellFill = vec3(0.f);
    if (s <= 0.f) return;
    const float d0 = length(E0), alt0 = d0 - R_PLANET;
    const vec3 u0 = E0 / d0;
    const vec3 h0 = normalize(L0 - u0 * dot(L0, u0));  // the way it looks, over the ground
    // turns v as the way traveled turns the vertical (from u0 to u1, s of it)
    auto carry = [&](const vec3& v, const vec3& axis, float a) { return rotateAxis(v, axis, a); };
    if (T.which == Drop::ICE_RINGS) {
        // the rings stand in a plane through the planet and us, its edge just out of the picture on the right: up along
        // it, turned to look down its length, leaned over until it lies as a plain with the globe on the left
        const float az = std::atan(tanH_ * aspect_) + 9.f * PI / 180.f;
        const vec3 r0 = cross(h0, u0), t = h0 * std::cos(az) + r0 * std::sin(az), n = cross(u0, t);
        T.ringN = n;
        // (the boulders' field runs down the middle of the picture, open round the well)
        T.ringF = normalize(t * std::cos(0.50f) - u0 * std::sin(0.50f));
        T.over = 0.026f * s * (1.f + 0.35f * std::sin(T.go * 0.5f));
        const float dist = R_PLANET + alt0 * std::pow(0.80f * R_PLANET / alt0, s);
        const vec3 l1 = normalize(t * std::cos(0.50f) - u0 * std::sin(0.50f) - n * 0.09f);
        const vec3 a1 = normalize(n * std::cos(0.42f) + u0 * std::sin(0.42f)), r1 = normalize(cross(l1, a1));
        // the shortest turn from the one to the other
        vec3 l = L0, r = R0, a = U0;
        turnTo(l, r, a, l1, r1, cross(r1, l1), s, T.turned);
        T.cam = {u0 * dist + n * (T.over * R_PLANET), l, r, a};
        T.lamp = normalize(l1 * 0.12f + r1 * 0.80f + n * 0.50f);
        T.litDir = pal_.keyMoon > 0.5f ? T.litDir : slerpDir(T.litDir, variant_ == 1 ? normalize(l1 * 0.62f + r1 * 0.74f + n * 0.25f) : T.lamp, s);
        const vec3 k = T.lamp;
        T.keyDir = R0 * dot(k, r1) + U0 * std::max(dot(k, cross(r1, l1)), 0.2f) + L0 * (dot(k, l1) - 0.3f);
        T.cellFill = vec3(0.75f, 0.9f, 1.f) * (0.05f + 0.04f * T.hit);
    } else if (T.which == Drop::RING_OF_DAWN) {
        // where to: behind the planet from the sun, its disc a little smaller than the picture is high
        const vec3 sun = T.sunDir;
        const float d1 = 2.38f * R_PLANET, rho1 = std::asin(R_PLANET / d1);
        // the sun just behind the rim, sliding slowly round it; still over it until the hit, out for a moment on each bar
        const float beta = rho1 * 0.955f, out = rho1 * s * (0.11f * (1.f - T.sunk) + 0.055f * T.bar);
        const vec3 e = rotateAxis(normalize(u0 - sun * dot(u0, sun)), sun, -0.09f * T.go);
        const vec3 u1 = normalize(sun * -std::cos(beta) + e * std::sin(beta));
        const float an = std::acos(std::clamp(dot(u0, u1), -1.f, 1.f));
        const vec3 ax = normalize(cross(u0, u1));
        const vec3 u = carry(u0, ax, an * s), h = carry(h0, ax, an * s);
        const float dist = R_PLANET + alt0 * std::pow((d1 - R_PLANET) / alt0, s);
        const float rho0 = std::asin(std::min(1.f, R_PLANET / d0)), rho = std::asin(std::min(1.f, R_PLANET / dist));
        // the look kept by where the planet's far rim stands in the picture: from where it was, up to the ring's top
        const float th0 = std::acos(std::clamp(-dot(L0, u0), -1.f, 1.f));
        auto frame = [](const vec3& up, const vec3& hd, float th, vec3& l, vec3& r, vec3& a) {
            l = up * -std::cos(th) + hd * std::sin(th);
            a = hd * std::cos(th) + up * std::sin(th);
            r = cross(l, a);
        };
        vec3 l, r, a, l0, r0, a0;
        frame(u0, h0, th0, l0, r0, a0);
        frame(u, h, rho - lerpf(rho0 - th0, rho1, s), l, r, a);
        // (what little the usual view is tilted from that, let go on the way)
        auto part = [&](const vec3& v) { return r * dot(v, r0) + a * dot(v, a0) + l * dot(v, l0); };
        vec3 L = part(L0), R = part(R0), U = part(U0);
        turnTo(L, R, U, l, r, a, s, T.turned);
        T.cam = {u * dist, L, R, U};
        T.litDir = slerpDir(T.litDir, sun, s);
        T.sunDir = normalize(sun * std::cos(out) + e * std::sin(out));
        T.sunVis = lerpf(pal_.sunVis, 0.7f, s);
        T.sunOut = smoothstepf(0.985f, 1.02f, std::acos(std::clamp(-dot(u, T.sunDir), -1.f, 1.f)) / rho);
        // lit along the rim from where the sun stands behind the planet, some of it from our side
        const vec3 sd(dot(sun, R), dot(sun, T.cam.U), 0.f), side = normalize(sd + vec3(0.f, 0.02f, 0.f));
        T.keyDir = R0 * (side.x * 0.62f) + U0 * (side.y * 0.62f + 0.25f) - L0 * 0.55f;
        T.keyC = lerp(pal_.keyC * pal_.keyK, vec3(1.f, 0.90f, 0.80f) * (pal_.keyMoon > 0.5f ? 1.1f : 1.7f), 0.8f);
        T.cellFill = vec3(1.f, 0.80f, 0.60f) * (0.05f + 0.05f * T.hit);
    } else {
        // the storm lies beyond the horizon ahead; there, a little short of it, looking down into its eye
        const float unit = 1.68e5f, alt1 = 2.5f * unit;
        const float ahead = std::acos(std::min(1.f, R_PLANET / d0)) + 13.5f * PI / 180.f, an = ahead - 0.86f * unit / R_PLANET;
        const vec3 ax = normalize(cross(u0, h0));
        T.stormY = carry(u0, ax, ahead);
        T.stormZ = carry(h0, ax, ahead) * -1.f;
        // the station's camera tips over it, and the whole flies on
        const float pitch0 = std::asin(std::clamp(dot(L0, u0), -1.f, 1.f)), pitch = lerpf(pitch0, -1.22f, s);
        const vec3 fw = h0 * std::cos(pitch) + u0 * std::sin(pitch);
        const vec3 fw0 = h0 * std::cos(pitch0) + u0 * std::sin(pitch0);
        const vec3 tr = cross(fw0, fw);
        const float ta = std::asin(std::clamp(length(tr), 0.f, 1.f));
        const vec3 tx = ta > 1e-6f ? normalize(tr) : R0;
        const vec3 l = rotateAxis(L0, tx, ta), up = rotateAxis(U0, tx, ta), r = cross(l, up);
        const vec3 u = carry(u0, ax, an * s);
        const float dist = R_PLANET + alt0 * std::pow(alt1 / alt0, s);
        if (!T.whole) swing(l, r, up, s);
        T.cam = {u * dist, carry(l, ax, an * s), carry(r, ax, an * s), carry(up, ax, an * s)};
        // the light kept from the same side as the station travels, lower over the storm (its relief)
        const vec3 X = cross(T.stormY, T.stormZ);
        const vec3 low = normalize(X * -0.84f + T.stormY * 0.40f + T.stormZ * -0.34f);
        T.stormSun = low;
        T.sunDir = carry(T.sunDir, ax, an * s);
        T.litDir = carry(T.litDir, ax, an * s);
        const vec3 lo = normalize(camR_ * -0.6f + camU_ * 0.5f - look_ * 0.7f);
        T.keyDir = lo;
        float fl = 0.f;
        for (const Drop::Bolt& b : T.bolts) fl += b.lit;
        T.cellFill = vec3(0.75f, 0.88f, 1.f) * (0.04f + 0.08f * std::min(fl, 1.f));
    }
    if (T.whole) {
        eye_ = EARTH_C + T.cam.E;
        look_ = T.cam.L;
        camR_ = T.cam.R;
        camU_ = T.cam.U;
        const float D = length(eye_ - camA_);
        const float zn = std::max(0.05f, std::min(D, length(T.cam.E) - R_PLANET) * 0.03f);
        const float zf = std::max({D * 3.f + camF_ * 8.f, length(eye_ - EARTH_C) + R_PLANET * 1.5f, length(eye_ - MOON_C) + R_MOON * 2.f});
        vp3_ = mat4::perspective(2.f * std::atan(tanH_), aspect_, zn, zf) * mat4::lookAt(vec3(0.f), look_, camU_);
    }
}

// The station's camera turned to look along fw, the station framed as it was (k: how far the framing has followed).
void OrbitalUniverse::swing(const vec3& fw, const vec3& r, const vec3& u, float k) {
    float need0 = 1e-3f, need1 = 1e-3f;
    const float lr = lerpf(0.2f, 0.97f, smoothstepf(std::log(250.f), std::log(5000.f), std::log(std::max(camF_, 1.f))));
    const vec3 r1 = camR_, u1 = normalize(cross(camR_, vec3(0, -1, 0) * 0.94f + cross(vec3(0, 1, 0), camR_) * 0.34f));
    for (const Module& m : plan_) {
        if (m.state != 2 || m.fading) continue;
        for (int s = 0; s < m.nsph; s++) {
            const vec3 c = vec3(m.sph[s].x, m.sph[s].y, m.sph[s].z) - camA_;
            const float rr = m.sph[s].w;
            auto need = [&](const vec3& a, const vec3& b, float& n) {
                const float x = dot(c, a), y = dot(c, b);
                n = std::max({n, (x + rr) / ((0.93f - camSx_) * aspect_), (rr - x) / (lr * aspect_), (y + rr) / (0.86f - camSy_), (rr - y) / (0.92f + camSy_)});
            };
            need(camR_, camU_, need0);
            need(r1, u1, need1);                 // (as seen once there: the same all along the move)
        }
    }
    // (eased: a module docked in the drop never jolts it)
    Drop& T = *drop_;
    const float want = std::clamp(need1 / need0, 0.7f, 2.5f);
    T.reach = T.reach < 0.f ? want : approach(T.reach, want, 1.8f, T.dt);
    const float D = camF_ / tanH_ * lerpf(1.f, T.reach, k) * (1.f + 0.7f * away_ * away_);
    const vec3 dirA = normalize(fw + r * (camSx_ * tanH_ * aspect_) + u * (camSy_ * tanH_));
    eye_ = camA_ - dirA * D;
    look_ = fw;
    camR_ = r;
    camU_ = u;
    const float zn = std::max(0.05f, D * 0.03f);
    const float zf = std::max({D * 30.f + camF_ * 8.f, length(eye_ - EARTH_C) + R_PLANET * 1.5f, length(eye_ - MOON_C) + R_MOON * 2.f});
    vp3_ = mat4::perspective(2.f * std::atan(tanH_), aspect_, zn, zf) * mat4::lookAt(vec3(0.f), fw, u);
}

// Where a thing far off (the Moon) shows from the station: the sky's camera laid on the station's.
vec3 OrbitalUniverse::dropPlace(const vec3& p) const {
    if (drop_->s <= 0.f || drop_->whole) return p;
    const Drop::Cam& c = drop_->cam;
    const vec3 d = p - EARTH_C - c.E;
    return eye_ + camR_ * dot(d, c.R) + camU_ * dot(d, c.U) + look_ * dot(d, c.L);
}

// Over the sky, on the planet (premultiplied; the stars' share, in alpha, hidden behind it).
void OrbitalUniverse::dropSky(float world) {
    Drop& T = *drop_;
    const GLuint p = T.which == Drop::ICE_RINGS ? T.progSheet : T.which == Drop::EYE_OF_THE_STORM ? T.progStorm : T.progDawn;
    if (T.s <= 0.f || world <= 0.f) return;
    skyT_.bind();
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(p);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_3D, noise3Tex_);
    set1i(p, "uNoise3", 0);
    set3f(p, "uLook", T.cam.L);
    set3f(p, "uCamR", T.cam.R);
    set3f(p, "uCamU", T.cam.U);
    set2f(p, "uTan", tanH_ * aspect_, tanH_);
    const bool night = pal_.keyMoon > 0.5f, red = pal_.planetType > 0.5f, dawn = variant_ == 1;
    if (T.which == Drop::ICE_RINGS) {
        set1f(p, "uK", world);
        set3f(p, "uE", T.cam.E / R_PLANET);
        set3f(p, "uN", T.ringN);
        set3f(p, "uSun", T.lamp);
        set3f(p, "uSunC", iceLight() * 0.42f);
        set3f(p, "uIceC", iceTone());
        set3f(p, "uAmb", pal_.planetType > 0.5f ? vec3(0.030f, 0.016f, 0.012f) : vec3(0.010f, 0.022f, 0.046f));
        set1f(p, "uCome", T.lit);
        set1f(p, "uOut", lerpf(1.1f, 3.f, smoothstepf(0.f, 0.8f, T.s)));
    } else if (T.which == Drop::RING_OF_DAWN) {
        const float d = length(T.cam.E);
        const vec3 n = T.cam.E * (-1.f / d);
        const vec3 nx = normalize(T.cam.R - n * dot(T.cam.R, n)), ny = cross(nx, n);
        set1f(p, "uK", world * smoothstepf(0.35f, 0.97f, T.s) * lerpf(0.52f, 1.08f, T.lit));
        set3f(p, "uNad", n);
        set3f(p, "uNx", nx);
        set3f(p, "uNy", ny);
        set1f(p, "uRim", std::asin(R_PLANET / d));
        set1f(p, "uSunA", std::atan2(dot(T.sunDir, ny), dot(T.sunDir, nx)));
        set1f(p, "uSun", T.sunOut);
        set1f(p, "uBreath", 1.f + 0.16f * T.hit + 0.16f * T.bar);
        set3f(p, "uGold", red ? vec3(0.85f, 0.95f, 1.15f) : night ? vec3(0.95f, 1.05f, 0.85f) : vec3(1.2f, 0.86f, 0.50f));
        set3f(p, "uRed", red ? vec3(0.30f, 0.50f, 1.05f) : night ? vec3(0.10f, 0.95f, 0.62f) : dawn ? vec3(1.1f, 0.24f, 0.10f) : vec3(1.0f, 0.36f, 0.14f));
        set3f(p, "uBlue", red ? vec3(0.80f, 0.30f, 0.14f) : night ? vec3(0.42f, 0.16f, 0.85f) : dawn ? vec3(0.42f, 0.10f, 0.50f) : vec3(0.12f, 0.36f, 1.05f));
    } else {
        const float unit = 1.68e5f;
        // the storm's hour: the variant's own light
        const float g = night ? 0.27f : dawn ? 0.29f : red ? 0.72f : 0.85f;
        const vec3 sunC = night ? vec3(0.18f, 0.25f, 0.37f) : dawn ? vec3(0.85f, 0.41f, 0.20f) : red ? vec3(0.63f, 0.45f, 0.32f) : vec3(0.62f, 0.58f, 0.53f);
        const vec3 amb = night ? vec3(0.028f, 0.05f, 0.075f) : dawn ? vec3(0.075f, 0.055f, 0.13f) : red ? vec3(0.09f, 0.045f, 0.03f) : vec3(0.07f, 0.11f, 0.19f);
        const vec3 cl = red ? vec3(0.78f, 0.40f, 0.21f) : vec3(0.88f, 0.92f, 0.98f), deep = red ? vec3(0.20f, 0.075f, 0.04f) : vec3(0.20f, 0.27f, 0.40f);
        const vec3 sea = red ? vec3(0.060f, 0.022f, 0.014f) : night ? vec3(0.003f, 0.012f, 0.02f) : dawn ? vec3(0.012f, 0.014f, 0.045f) : vec3(0.006f, 0.032f, 0.080f);
        const vec3 bolt = night ? vec3(0.50f, 1.f, 0.88f) : red ? vec3(0.62f, 0.78f, 1.f) : dawn ? vec3(1.f, 0.80f, 0.98f) : vec3(0.72f, 0.86f, 1.f);
        const vec3 X = cross(T.stormY, T.stormZ), Y = T.stormY, Z = T.stormZ, O = T.cam.E / unit;
        set1f(p, "uK", world);
        set3f(p, "uO", vec3(dot(O, X), dot(O, Y), dot(O, Z)));
        set3f(p, "uX", X);
        set3f(p, "uY", Y);
        set3f(p, "uZ", Z);
        set1f(p, "uRs", R_PLANET / unit);
        set1f(p, "uPix", 2.f * tanH_ / skyT_.h);
        set3f(p, "uSun", vec3(dot(T.stormSun, X), dot(T.stormSun, Y), dot(T.stormSun, Z)));
        set3f(p, "uSunC", sunC * g);
        set3f(p, "uAmb", amb * g);
        set3f(p, "uCloudC", cl);
        set3f(p, "uDeepC", deep);
        set3f(p, "uSea", sea * g);
        set3f(p, "uSeaHi", (sea * 2.6f + vec3(0.f, 0.01f, 0.012f)) * g);
        set3f(p, "uBoltC", bolt * (1.5f * std::sqrt(g)));
        set3f(p, "uAir", night ? vec3(0.f) : dawn ? pal_.atmoTwi * 0.3f : pal_.atmoDay * 0.6f);
        set1f(p, "uSpin", T.go * 0.42f);
        float v[16];
        for (int i = 0; i < 4; i++) {
            const Drop::Bolt& b = T.bolts[i];
            v[i * 4] = b.x; v[i * 4 + 1] = b.z; v[i * 4 + 2] = b.lit; v[i * 4 + 3] = b.r;
        }
        glUniform4fv(ugl::U(p, "uBolt"), 4, v);
    }
    ugl::drawFullscreen();
    glDisable(GL_BLEND);
}

// The ice: blue white, rose at dawn, copper by the red planet; the light on it.
vec3 OrbitalUniverse::iceTone() const { return pal_.planetType > 0.5f ? vec3(1.f, 0.70f, 0.50f) : variant_ == 1 ? vec3(0.86f, 0.86f, 1.f) : vec3(0.68f, 0.86f, 1.f); }
vec3 OrbitalUniverse::iceLight() const {
    if (pal_.keyMoon > 0.5f) return vec3(0.62f, 0.74f, 0.95f);
    return variant_ == 1 ? vec3(1.62f, 1.18f, 1.10f) : pal_.keyC * 0.75f;
}

// The rings' boulders round the station (depth tested with it).
void OrbitalUniverse::dropSolids(float world) {
    Drop& T = *drop_;
    if (T.which != 1 || T.s <= 0.f || world <= 0.f) return;
    const GLuint p = T.progIce;
    glUseProgram(p);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_3D, noise3Tex_);
    set1i(p, "uNoise3", 0);
    setMat(p, "uVP", vp3_);
    auto st = [&](const vec3& v) { return camR_ * dot(v, T.cam.R) + camU_ * dot(v, T.cam.U) + look_ * dot(v, T.cam.L); };
    const vec3 r = cross(T.ringF, T.ringN);
    set3f(p, "uR", st(r));
    set3f(p, "uN", st(T.ringN));
    set3f(p, "uF", st(T.ringF));
    set3f(p, "uBox", vec3(17.f, 3.2f, 46.f));
    set3f(p, "uShift", vec3(T.go * 0.006f, 0.f, 1.f - std::fmod(T.go * 0.075f, 1.f)));
    set1f(p, "uAway", 60.f * (1.f - smoothstepf(0.25f, 1.f, T.s)));
    set1f(p, "uKick", -T.over * 62.f);
    set1f(p, "uUnit", camF_ / tanH_ / 9.f);
    set1f(p, "uTime", T.go);
    set1f(p, "uK", world);
    set1f(p, "uGap", 1.f);
    set1f(p, "uCome", T.lit);
    set3f(p, "uSun", st(T.lamp));
    set3f(p, "uSunC", iceLight() * 0.55f);
    set3f(p, "uIceC", iceTone());
    set3f(p, "uFillC", pal_.planetType > 0.5f ? vec3(0.13f, 0.07f, 0.05f) : vec3(0.05f, 0.08f, 0.14f));
    set3f(p, "uFillDir", st(normalize(T.cam.E) * -1.f));
    for (int m = 0; m < 2; m++) {
        glBindVertexArray(T.iceVao[m]);
        glDrawArraysInstanced(GL_TRIANGLES, 0, T.iceVerts[m], T.iceCount[m]);
    }
}

// Seen from right above (EYE OF THE STORM), what comes in from over the station would pass before the eye: gone there.
float OrbitalUniverse::dropNear(const vec3& at) const {
    if (drop_->which != Drop::EYE_OF_THE_STORM || drop_->s <= 0.f || drop_->whole) return 1.f;
    const float z = dot(at - eye_, look_) / std::max(length(camA_ - eye_), 1.f);
    return lerpf(1.f, smoothstepf(0.62f, 0.85f, z), smoothstepf(0.f, 0.5f, drop_->s));
}
