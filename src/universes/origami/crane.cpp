// The paper crane (see crane.hpp).
#include "universes/origami/crane.hpp"

namespace paper_crane {

namespace {
constexpr float R2 = 1.41421356f, K = R2 - 1.f; // K = tan 22.5: the petal fold's half width, and its height under the centre
constexpr float NARROW = 0.23f;                // a leg's half width once narrowed (tan 11.25 = 0.199, a little fuller here)
float ease(float u) { u = saturate(u); return u * u * (3.f - 2.f * u); }
vec2 onSquare(float azimuth, float r) { return {std::cos(azimuth) * r, std::sin(azimuth) * r}; }
vec3 turn(const vec3& p, const vec3& a, const vec3& k, float phi) {
    const vec3 v = p - a;
    const float c = std::cos(phi), s = std::sin(phi);
    return a + v * c + cross(k, v) * s + k * (dot(k, v) * (1.f - c));
}
} // namespace

Pose poseAt(float f) {
    auto u = [&](int i) { return ease(f - i); };
    Pose k;
    k.collapse = u(0);
    k.petal = u(1);
    k.narrow = u(2);
    k.swing = u(3);
    k.head = u(4);
    k.wings = u(5);
    return k;
}

void build(const Pose& k, std::vector<Facet>& out) {
    auto add = [&](const vec3& a, const vec3& b, const vec3& c, vec2 ua, vec2 ub, vec2 uc, float layers, float ca = 99.f, float cb = 99.f, float cc = 99.f, bool solid = true) {
        out.push_back({{a, b, c}, {ua, ub, uc}, layers, {ca, cb, cc}, solid});
    };
    if (k.collapse < 1.f) {
        // The preliminary base: eight right triangles round the centre, the corners' lines closing down onto the axis,
        // the edges' middles following at a constant 45 degrees; then the four flaps laid flat, two on each side.
        const float a = k.collapse, down = ease(a / 0.72f), flat = ease((a - 0.62f) / 0.38f);
        const float pc = (1.f - down) * PI * 0.5f;
        const float A = std::cos(pc), B = std::sin(pc) * 0.70710678f;
        const float pm = std::atan2(B, A) + std::acos(clampf(0.70710678f / std::sqrt(A * A + B * B), -1.f, 1.f));
        auto at = [&](float az, float pol, float r) { return vec3(r * std::sin(pol) * std::cos(az), -r * std::cos(pol), r * std::sin(pol) * std::sin(az)); };
        for (int q = 0; q < 4; q++) {
            const float ac = q * PI * 0.5f;
            const vec3 C = at(ac, pc, R2);
            for (int s = -1; s <= 1; s += 2) {
                const float am = ac + s * PI * 0.25f;
                // (the flaps 45 and 315 close on 0, 135 and 225 on 180)
                const float x = std::cos(am) > 0.f ? 0.f : PI;
                float d = am - x;
                while (d > PI) d -= TAU;
                while (d < -PI) d += TAU;
                const vec3 M = at(x + d * (1.f - flat), pm, 1.f) + vec3(0, 0, 0.004f * (d > 0.f ? 1.f : -1.f));
                add(vec3(0.f), M, C, {0, 0}, onSquare(am, 1.f), onSquare(ac, R2), 1.f, 1.f, 0.f, 0.f, false);
            }
        }
        return;
    }
    const float psi = PI * k.petal, h = psi * 0.5f;
    const float open = k.wings, spread = 0.13f * open;     // the body puffed up as the wings come down
    const float px = lerpf(K, 0.36f, open), oy = -0.05f * open;
    const vec3 O(0.f, oy, 0.f);
    for (int sz = -1; sz <= 1; sz += 2) {
        const float z = (float)sz;
        const float az = sz > 0 ? PI * 0.5f : PI * 1.5f; // this wing's corner on the square
        const vec3 Q(0.f, -K, z * (0.014f + spread * 1.12f));
        // the wing: up from the petal fold, then down over the body, curling along its length
        if (k.wings <= 0.f) {
            const vec3 C1 = Q + vec3(0.f, -std::cos(psi), z * (std::sin(psi) + 0.012f));
            for (int sx = -1; sx <= 1; sx += 2) {
                const vec3 P(sx * K, -K, z * 0.01f);
                const float am = sx > 0 ? (sz > 0 ? PI * 0.25f : PI * 1.75f) : (sz > 0 ? PI * 0.75f : PI * 1.25f);
                const float t = K * 2.f, kk = 2.f * std::cos(h) / t, mu = t * kk / (kk * kk + 1.f);
                const vec3 M(sx * kk * mu, -K - std::cos(h) * mu, z * (std::sin(h) * mu + 0.008f + 0.026f * k.petal));
                const float al = sx > 0 ? 0.f : (sz > 0 ? PI : -PI);
                add(C1, P, Q, onSquare(az, R2), onSquare(am, R2 * K), onSquare(az, K), 2.f, 99.f, 99.f, 99.f, false);
                add(C1, M, P, onSquare(az, R2), onSquare(am, 1.f), onSquare(am, R2 * K), 1.f, 0.012f, 0.012f, K * 0.7071f, false);
                if (k.narrow <= 0.f) add(vec3(0.f, -R2, z * 0.004f), M, P, onSquare(al, R2), onSquare(am, 1.f), onSquare(am, R2 * K), 1.f, 0.f, 0.f, K * 0.7071f, false);
            }
        } else {
            const int N = 4;
            vec3 c0 = Q, l0, r0, pm;
            const float rest = 1.27f * open - k.flap;
            for (int i = 0; i <= N; i++) {
                const float t = (float)i / N;
                if (i > 0) {
                    const float d = rest + (0.34f * open - k.curl) * ((t - 0.5f / N) - 0.35f);
                    c0 = c0 + vec3(-0.02f * open, std::cos(d), z * std::sin(d)) * (1.06f / N);
                }
                const float w = lerpf(K, 0.43f, open) * (1.f - t);
                const float d = rest + (0.34f * open - k.curl) * (t - 0.35f);
                const vec3 n(0.f, std::sin(d), -z * std::cos(d)); // (its under side: the middle crease stands a little)
                const vec3 mid = c0 + n * (0.05f * open * (1.f - t)), l = c0 + vec3(-w, 0, 0), r = c0 + vec3(w, 0, 0);
                if (i > 0) {
                    const float r0u = K + (t - 1.f / N), r1u = K + t, w1 = K * (1.f - t), w0 = K * (1.f - t + 1.f / N);
                    const vec2 dir = onSquare(az, 1.f), side = onSquare(az - PI * 0.5f, 1.f); // (side: to +x on the near wing)
                    const float fx = sz > 0 ? 1.f : -1.f;
                    auto uv = [&](float rr, float ww) { return vec2{dir.x * rr + side.x * ww * fx, dir.y * rr + side.y * ww * fx}; };
                    add(pm, r0, r, uv(r0u, 0), uv(r0u, w0), uv(r1u, w1), 1.6f, w0, 0.f, 0.f);
                    if (i < N) add(pm, r, mid, uv(r0u, 0), uv(r1u, w1), uv(r1u, 0), 1.6f, w0, 0.f, w1);
                    add(pm, l0, l, uv(r0u, 0), uv(r0u, -w0), uv(r1u, -w1), 1.6f, w0, 0.f, 0.f);
                    if (i < N) add(pm, l, mid, uv(r0u, 0), uv(r1u, -w1), uv(r1u, 0), 1.6f, w0, 0.f, w1);
                }
                l0 = l; r0 = r; pm = mid;
            }
        }
        // the body: the centre of the square, between the wings
        for (int sx = -1; sx <= 1; sx += 2) {
            const vec3 P(sx * px, -K, z * (0.01f + spread));
            const float am = sx > 0 ? (sz > 0 ? PI * 0.25f : PI * 1.75f) : (sz > 0 ? PI * 0.75f : PI * 1.25f);
            const float al = sx > 0 ? 0.f : (sz > 0 ? PI : -PI);
            add(O, P, Q, {0, 0}, onSquare(am, R2 * K), onSquare(az, K), 3.f);
            add(O, P, vec3(sx * px * 0.55f * open, -K, z * 0.002f), {0, 0}, onSquare(am, R2 * K), onSquare(al, K), 3.f);
            // a leg: narrowed, then swung up about the body's foot; the neck to +x, the tail to -x
            const float swing = k.swing * (sx > 0 ? 2.38f : 2.52f) * sx;
            const vec3 piv(sx * 0.13f, -0.56f, 0.f);
            const float halve = 0.045f * std::sin(PI * 0.5f * k.swing);
            auto T = [&](vec3 p, float out_) {
                p.z = z * (0.004f + out_ * halve);
                return turn(p, piv, vec3(0, 0, 1), swing);
            };
            const vec3 C2 = T(vec3(0.f, -R2, 0.f), 0.05f), Ql = T(vec3(0.f, -K, 0.f), 0.f);
            const vec3 Nn = T(vec3(sx * NARROW, -K, 0.f), 1.f);
            const vec2 uC = onSquare(al, R2), uQ = onSquare(al, K), uP = onSquare(am, R2 * K);
            const vec2 uN{lerpf(uQ.x, uP.x, NARROW / K), lerpf(uQ.y, uP.y, NARROW / K)};
            // the head: the tip turned down
            if (sx > 0 && k.head > 0.f) {
                const vec3 e0 = lerp(C2, Ql, 0.27f), e1 = lerp(C2, Nn, 0.2f);
                const vec3 tip = turn(C2, (e0 + e1) * 0.5f, vec3(0, 0, 1), -2.0f * k.head) + vec3(0, 0, z * 0.012f);
                const vec2 u0{lerpf(uC.x, uQ.x, 0.27f), lerpf(uC.y, uQ.y, 0.27f)}, u1{lerpf(uC.x, uN.x, 0.2f), lerpf(uC.y, uN.y, 0.2f)};
                add(e0, Nn, Ql, u0, uN, uQ, 3.f);
                add(e0, e1, Nn, u0, u1, uN, 3.f);
                add(tip, e1, e0, uC, u1, u0, 3.f);
            } else add(C2, Nn, Ql, uC, uN, uQ, 3.f);
            if (k.narrow < 1.f || k.swing <= 0.f) {
                vec3 flapP(sx * K, -K, z * 0.004f);
                const vec3 a(0.f, -R2, z * 0.004f), b(sx * NARROW, -K, z * 0.004f);
                flapP = turn(flapP, a, normalize(b - a), PI * 0.985f * k.narrow * sx * z);
                add(a, flapP, b, uC, uP, uN, 2.f);
            }
            // the belly, where the neck and the tail leave it
            if (k.swing > 0.f) {
                const float g = k.swing;
                const vec3 low(0.f, lerpf(-K, -0.79f, g), z * 0.05f * g), hip(sx * 0.15f * g, lerpf(-K, -0.755f, g), z * 0.05f * g);
                add(P, hip, Q, uP, uN, onSquare(az, K), 4.f);
                add(hip, low, Q, uN, uQ, onSquare(az, K), 4.f);
            }
        }
    }
    if (open > 0.f)
        for (int sx = -1; sx <= 1; sx += 2) // the sides of the back, stretched open
            add(O, vec3(sx * px, -K, 0.01f + spread), vec3(sx * px, -K, -0.01f - spread), {0, 0}, onSquare(sx > 0 ? PI * 0.25f : PI * 0.75f, R2 * K),
                onSquare(sx > 0 ? PI * 1.75f : PI * 1.25f, R2 * K), 3.f);
}

} // namespace paper_crane
