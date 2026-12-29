// ORIGAMI's drop, the dragon of the sun: on its first beat the sun opens round its rosette in three dishes of deep pleats
// and a paper dragon, a bellows as long as the bay, bursts out of its heart; it is one body from there, under the water
// and up again on the other side, so that both sides of the well move at once. It circles the sun, dives through its
// heart, passes low behind the well, rounds the right side, and so on. It surges on every beat as the dishes turn a tooth
// against one another; on the bars its jaws open and the dishes fold shut and open again in another paper. At the end it
// goes back into the sun and the sea as the sun folds to its place. (On a tall screen it swims under the board.)
#include <algorithm>
#include <cmath>

#include "layout.hpp"
#include "universes/origami/origami.hpp"
#include "universes/origami/papers.hpp"

using namespace origami;

namespace {
float easeOut(float u) { u = 1.f - saturate(u); return 1.f - u * u * u; }
float hash1(int i) { const float s = std::sin(i * 127.1f + 3.7f) * 43758.5453f; return s - std::floor(s); }
constexpr float HIT = 0.16f, LEAVE = 1.0f; // seconds
} // namespace

void OrigamiUniverse::Spring::step(float to, float freq, float damp, float dt) {
    const float w = TAU * freq;
    for (int i = 0; i < 4; i++) {
        v += (w * w * (to - x) - 2.f * damp * w * v) * dt * 0.25f;
        x += v * dt * 0.25f;
    }
}

// The section's own clock: its beats and bars, and what moves with them.
void OrigamiUniverse::dropStart() {
    drop_ = Drop();
    drop_.on = true;
    drop_.bars = 1;
    drop_.kick.v = 9.f;
}

void OrigamiUniverse::dropUpdate(const MusicState& m, float dt) {
    Drop& s = drop_;
    if (!s.on || dt <= 0.f) return;
    s.t += dt;
    if (!m.inDrop && s.t > 0.25f && !s.ending) { s.ending = true; s.barT = 0.f; }
    if (s.ending) s.out += dt;
    s.beatT += dt;
    s.barT += dt;
    s.clock += dt;
    bool beat = false, bar = false;
    if (m.hasSong) {
        const long b = (long)std::floor(m.beat + 0.02);
        if (s.beat >= 0 && b > s.beat && s.t > 0.15f) { beat = true; bar = b % 4 == 0; }
        s.beat = b;
    } else if (s.clock > 0.5f) { s.clock = 0.f; beat = true; bar = (s.beats + 1) % 4 == 0; }
    if (s.ending) beat = bar = false;
    if (beat) { s.beats++; s.beatT = 0.f; s.kick.v += bar ? 9.f : 5.5f; }
    if (bar) { s.bars++; s.barT = 0.f; }
    s.amt = s.ending ? 1.f - ease(0.f, LEAVE, s.out) : easeOut(s.t / HIT);
    s.kick.step(0.f, 1.6f, 0.38f, dt);                        // a nod on every beat, a bigger one on the bars
    s.turn.step((float)s.beats, 2.8f, 0.60f, dt);              // the beats, each a quick step
    s.barTurn.step((float)(s.bars - 1), 1.7f, 0.62f, dt);      // the bars
    s.along += dt * (0.55f + 1.5f * std::exp(-5.f * s.beatT) + 1.4f * std::exp(-3.f * s.barT));
    if (s.ending && s.out > LEAVE + 0.1f) s.on = false;
}

// Its body along its way, from the head back: a bellows of pleats, a crest, a head folded from a few sheets.
void OrigamiUniverse::drawDragon(const Dragon& d) {
    const Drop& s = drop_;
    const VariantDef& D = VARIANTS[variant_];
    const vec3 back = d.back, belly = d.belly, fin = d.fin, core = lin(D.core);
    constexpr int N = 210, K = 10; // (its pleats, its sides)
    Pt ring[2][K];
    const vec4 at = d.way(d.head);
    const vec3 pc(at.x, at.y, at.z);
    vec3 dirHead(1, 0, 0), upHead(0, 1, 0);
    for (int j = 0; j <= N; j++) {
        // the bellows: its pleats run together and apart along it, a wave on every beat
        const float u = (float)j / N, bunch = 0.010f * std::sin(TAU * (u * 5.f - s.turn.x * 0.5f));
        const float q = d.head - (u + bunch * u * 4.f * (1.f - u)) * d.length;
        const vec4 w = d.way(q), w1 = d.way(q + 0.004f), w0 = d.way(q - 0.004f);
        const vec3 p(w.x, w.y, w.z), dir = normalize(vec3(w1.x - w0.x, w1.y - w0.y, w1.z - w0.z));
        const float R0 = 1.75f * d.show * w.w;
        const vec3 side = normalize(cross(dir, vec3(0.05f, 1.f, 0.12f))), up = cross(side, dir);
        if (j == 0) { dirHead = dir; upHead = up; }
        const bool ridge = j & 1;
        const float body = std::min(1.f, 0.62f + u * 3.f) * std::pow(std::max(0.f, 1.f - u), 0.30f);
        const float r = R0 * body * (ridge ? 1.f : 0.70f);
        for (int k = 0; k < K; k++) {
            const float a = TAU * (k + 0.5f * (j & 1)) / K, ca = std::cos(a), sa = std::sin(a);
            const float under = ease(0.15f, -0.55f, sa) ;
            Pt& v = ring[j & 1][k];
            v.p = p + side * (ca * r) + up * (sa * r * 1.08f);
            v.c = mixs(ridge ? back : back * 0.72f, belly, saturate(under));
            v.ao = ridge ? 1.1f : 0.5f;
        }
        if (j > 0) {
            const Pt *A = ring[(j + 1) & 1], *B = ring[j & 1];
            for (int k = 0; k < K; k++) {
                const int k1 = (k + 1) % K;
                if (j & 1) { tri(world_, A[k], A[k1], B[k], NEAR, 1.6f); tri(world_, A[k1], B[k1], B[k], NEAR, 1.6f); }
                else { tri(world_, A[k], A[k1], B[k1], NEAR, 1.6f); tri(world_, A[k], B[k1], B[k], NEAR, 1.6f); }
            }
        }
        // the crest: a folded spike on every other ridge
        if (ridge && j > 3 && j < N - 3) {
            const float h = r * (0.75f + 0.5f * hash1(j)) + 0.25f;
            const vec3 foot0 = p + up * (r * 0.95f) + dir * 0.35f, foot1 = p + up * (r * 0.95f) - dir * 0.35f, tipp = p + up * (r + h) - dir * (0.9f * h);
            const vec3 bulge = p + up * (r + 0.35f * h) - dir * (0.2f * h);
            for (int z = -1; z <= 1; z += 2) {
                const Pt m{bulge + side * (0.16f * z), fin, 1.f};
                tri(world_, Pt{foot0, fin, 0.8f}, m, Pt{tipp, core, 1.f}, NEAR, 1.4f);
                tri(world_, m, Pt{foot1, fin, 0.8f}, Pt{tipp, core, 1.f}, NEAR, 1.4f);
            }
        }
    }
    // the head: a folded wedge, a hinged jaw that opens on the bars, horns, a pleated ruff
    if (d.show > 0.01f) {
        const vec3 f = dirHead, u = upHead, sd = normalize(cross(f, u));
        const float S = 1.70f * d.show * at.w, jaw = 0.22f + 0.45f * std::exp(-2.2f * s.barT) + 0.10f * std::exp(-5.f * s.beatT);
        auto H = [&](float x, float y, float z) { return pc + (f * x + u * y + sd * z) * S; };
        auto T = [&](const vec3& a, const vec3& b, const vec3& c, const vec3& col, float ao = 1.f) { tri(world_, Pt{a, col, ao}, Pt{b, col, ao}, Pt{c, col, ao}, NEAR, 1.8f); };
        const vec3 dark = back * 0.75f;
        // the ruff, a fan of pleats behind the head
        const int M = 13;
        for (int i = 0; i < 2 * M; i++) {
            auto E = [&](int k, float r) {
                const float a = lerpf(-0.75f, PI + 0.75f, (float)k / (2 * M));
                return H(-0.35f - 0.42f * r + ((k & 1) ? 0.f : -0.38f), 0.1f + r * std::sin(a), r * std::cos(a));
            };
            const vec3 c0 = (i / 2) & 1 ? fin : lin(D.sunOut);
            quad(world_, Pt{E(i, 0.8f), back, 0.7f}, Pt{E(i + 1, 0.8f), back, 0.7f}, Pt{E(i + 1, (i + 1) & 1 ? 2.0f : 1.75f), c0, 1.1f}, Pt{E(i, i & 1 ? 2.0f : 1.75f), c0, 1.1f}, NEAR, 1.2f);
        }
        for (int z = -1; z <= 1; z += 2) {
            const float k = (float)z;
            const vec3 crown = H(-0.4f, 0.95f, 0), brow = H(0.9f, 0.85f, 0.42f * k), cheek = H(-0.3f, -0.05f, 0.95f * k), nose = H(2.55f, 0.42f, 0), nost = H(2.45f, 0.35f, 0.34f * k), lip = H(2.6f, 0.0f, 0.2f * k), corner = H(0.35f, -0.12f, 0.72f * k), bridge = H(1.2f, 0.72f, 0);
            T(crown, brow, bridge, back); T(crown, cheek, brow, dark); T(brow, nost, bridge, back); T(bridge, nost, nose, back);
            T(brow, corner, nost, dark); T(cheek, corner, brow, back); T(nost, corner, lip, dark); T(nose, nost, lip, fin);
            // the upper teeth: a zigzag fold
            for (int i = 0; i < 5; i++) {
                const vec3 a = lerp(lip, corner, i / 5.f), b = lerp(lip, corner, (i + 1) / 5.f);
                T(a, b, (a + b) * 0.5f - u * (0.26f * S), core);
            }
            // the jaw, turned about its hinge
            const float cj = std::cos(jaw), sj = std::sin(jaw);
            auto J = [&](float x, float y, float zz) { const float dx = x - 0.1f, dy = y + 0.2f; return H(0.1f + dx * cj + dy * sj, -0.2f - dx * sj + dy * cj, zz); };
            const vec3 j0 = J(0.1f, -0.2f, 0.66f * k), j1 = J(2.25f, -0.22f, 0.16f * k), j2 = J(0.1f, -0.62f, 0), j3 = J(2.1f, -0.42f, 0), t0 = J(0.3f, -0.18f, 0), t1 = J(2.0f, -0.12f, 0);
            T(j0, j1, j2, back); T(j1, j3, j2, dark); T(j0, j1, t1, lin(D.sunOut), 0.8f); T(j0, t1, t0, lin(D.sunOut), 0.6f);
            for (int i = 0; i < 4; i++) {
                const vec3 a = lerp(j1, j0, i / 4.5f), b = lerp(j1, j0, (i + 1) / 4.5f);
                T(a, b, (a + b) * 0.5f + u * (0.22f * S), core);
            }
            // the eye, the horn, a whisker
            const vec3 e = H(0.98f, 0.52f, 0.62f * k);
            T(e + f * (0.34f * S), e + u * (0.24f * S), e - f * (0.30f * S), core, 1.4f); T(e + f * (0.34f * S), e - u * (0.10f * S), e - f * (0.30f * S), core, 1.4f);
            const vec3 e2 = e + sd * (0.03f * S * k);
            T(e2 + f * (0.13f * S), e2 + u * (0.17f * S), e2 - f * (0.10f * S), vec3(0.015f), 1.f);
            const vec3 h0 = H(-0.1f, 0.85f, 0.35f * k), h1 = H(-0.45f, 0.75f, 0.55f * k), h2 = H(-1.5f, 1.95f, 0.8f * k), h3 = H(-1.35f, 1.75f, 0.95f * k), h4 = H(-2.7f, 2.1f, 1.25f * k), h5 = H(-1.2f, 2.9f, 0.9f * k);
            T(h0, h1, h2, fin); T(h1, h3, h2, fin * 0.8f); T(h2, h3, h4, fin); T(h2, h3, h5, core);
            vec3 w0 = nost;
            for (int i = 0; i < 5; i++) {
                const float v = (i + 1) / 5.f;
                const vec3 w1 = H(2.45f - 4.2f * v * v, 0.35f + 0.5f * std::sin(v * 5.f - 6.f * s.t) * v, (0.4f + 1.5f * v) * k);
                quad(world_, Pt{w0, fin}, Pt{w1, fin}, Pt{w1 + u * (0.13f * S * (1.f - v * 0.8f)), fin}, Pt{w0 + u * (0.13f * S), fin}, NEAR, 1.f);
                w0 = w1;
            }
        }
    }
}

void OrigamiUniverse::buildDrop() {
    glow_ = sunGlow_ = vec3(0.f);
    if (!drop_.on || bare_) return;
    const Drop& s = drop_;
    const VariantDef& D = VARIANTS[variant_];
    const bool dark = D.dark > 0.5f;
    // the dragon's papers, away from the sun's; the tiers', near the sky's
    const unsigned BACK[6] = {0x1b9c86, 0x3b46b0, 0xd6402f, 0xe8482f, 0x1fa592, 0xc4352a}, BELLY[6] = {0xffe2a0, 0xffe0a8, 0xffe6ae, 0xffdf8e, 0xffe6a0, 0xf0d9a4}, FIN[6] = {0xffc24a, 0xffc85a, 0xffd668, 0xfff0c4, 0xffd45c, 0xf3e2b8};
    const vec3 sky = mixs(lin(D.skyTop), lin(D.skyLow), 0.45f), hot = lin(D.sunOut), core = lin(D.core);
    const vec3 CALM[4] = {mixs(sky, dark ? lin(D.foot) : core, dark ? 0.55f : 0.84f), mixs(sky, hot, dark ? 0.17f : 0.24f), mixs(sky, lin(D.foot), dark ? 0.85f : 0.13f), mixs(sky, lin(D.sunIn), dark ? 0.06f : 0.62f)};
    const vec2 at = sunAt();
    const float leave = s.ending ? s.out : 0.f;

    // ---- The tiers: three dishes of deep pleats, the inner one the nearest, the sky seen between them.
    const float R[3][2] = {{4.5f, 6.5f}, {7.2f, 10.3f}, {11.2f, 15.2f}}, Zt[3] = {-20.f, -27.f, -34.f};
    for (int t = 0; t < 3; t++) {
        const float turn = (t & 1 ? 1.f : -1.f) * (s.turn.x * TAU / 44.f + s.barTurn.x * TAU / 18.f) / (1.f + 0.2f * t);
        const float u = s.bars > 1 && !s.ending ? saturate((s.barT - 0.05f * t) / 0.40f) : 1.f, shut = std::sin(PI * u);
        const int turnNo = s.bars + (u < 0.5f ? -1 : 0);
        const float o = (s.ending ? 1.f - ease(0.f, 0.62f, leave - 0.12f - 0.10f * (2 - t)) : easeOut((s.t - 0.035f * t) / 0.20f) * (1.f + 0.10f * std::sin(PI * saturate((s.t - 0.1f) / 0.5f)))) * (1.f - 0.72f * shut);
        if (o < 0.02f) continue;
        const int n = 17 + 6 * t;
        const float k = (EYE - Zt[t]) / EYE, r0 = R[t][0] * lerpf(0.75f, 1.f, saturate(o)), r1 = lerpf(r0, R[t][1], o) * (1.f + 0.014f * s.kick.x), wide = (R[t][1] - R[t][0]) * k;
        const vec3 c = t == 0 ? mixs(hot, sky, dark ? 0.42f : 0.12f) : CALM[(turnNo + 2 * t) & 3], rim = t == 0 ? lin(D.sunIn) : mixs(c, hot, dark ? 0.45f : 0.30f);
        auto P = [&](int i, float v, const vec3& col, float ao) { // v 0 the inner edge .. 1 the rim
            const float a = TAU * i / (2 * n) + turn, r = lerpf(r0, r1, v);
            const bool in = i & 1;
            // a dish, its rim toward us, its pleats deeper outward and deeper still as it shuts
            const float dep = (in ? -1.f : 1.f) * wide * 0.17f * (0.45f + 0.55f * v) * lerpf(2.0f, 1.f, saturate(o));
            const vec3 p = fromScreen(vec2{at.x + r * std::cos(a), at.y + r * std::sin(a)}, Zt[t]);
            return Pt{p + vec3(0.f, 0.f, 0.42f * wide * v * v + dep), col, (in ? 0.76f : 1.20f) * ao * (dark ? 0.74f : 1.f)};
        };
        for (int i = 0; i < 2 * n; i++) {
            const float am = TAU * (i + 0.5f) / (2 * n) + turn;
            if (at.y + r1 * std::sin(am) < -13.f || at.x + r0 * std::cos(am) < viewC_.x - viewH_.x - 3.f) continue;
            quad(world_, P(i, 0.f, c, 0.8f), P(i + 1, 0.f, c, 0.8f), P(i + 1, 0.5f, c, 0.95f), P(i, 0.5f, c, 0.95f), WORLD, 1.5f, 1 | 4);
            quad(world_, P(i, 0.5f, c, 0.95f), P(i + 1, 0.5f, c, 0.95f), P(i + 1, 0.92f, c, 1.05f), P(i, 0.92f, c, 1.05f), WORLD, 1.5f, 1 | 4);
            quad(world_, P(i, 0.92f, rim, 1.1f), P(i + 1, 0.92f, rim, 1.1f), P(i + 1, 1.f, rim, 1.1f), P(i, 1.f, rim, 1.1f), WORLD, 1.f, 0);
        }
    }

    // ---- The dragon's way: round the sun over its first tier, in through its heart, out behind that tier, low over the
    // water behind the well, up and round on the right, under the water, up again on the left.
    const float W = std::min(viewH_.x, 24.f), o = W / 22.f, X = at.x - viewC_.x, Y = std::min(at.y, 3.1f); // (it keeps under the song's name, off the scores)
    std::vector<vec3> C = {{-10.6f, -15.5f, 7.f}, {-13.6f * o, -8.6f, 6.f}, {-18.8f * o, -5.0f, 3.f}, {X - 5.2f, Y - 2.6f, -4.f}, {X - 4.8f, Y + 2.7f, -9.f}, {X - 1.3f, Y + 4.8f, -11.f}, {X + 1.7f, Y + 2.9f, -12.f}, {X + 1.8f, Y - 0.9f, -13.f},
                           {X - 0.4f, Y - 2.4f, -16.f}, {X - 2.2f, Y - 0.2f, -20.5f}, {X - 3.8f, Y - 3.6f, -23.5f}, {X + 0.6f, Y - 8.2f, -23.f}, {-7.6f, -10.2f, -20.f}, {0.f, -9.6f, -17.f}, {7.6f, -9.4f, -9.f},
                           {13.4f * o, -6.0f, -1.f}, {13.9f * o, 1.6f, 0.f}, {16.2f * o, 7.2f, 0.f}, {19.8f * o, 4.4f, 4.f}, {19.4f * o, -3.4f, 7.f}, {15.2f * o, -7.0f, 8.f}, {12.8f, -15.f, 6.f}, {4.f, -20.f, 3.f}, {-5.f, -20.f, 3.f}};
    const bool narrow = viewH_.x < 14.f;
    if (narrow) { // a tall screen: over the water under the board, the columns left alone
        const float e = viewH_.x - 1.6f, b = viewC_.y - viewH_.y;
        C = {{-e, -15.4f, 0.f}, {-0.62f * e, -12.9f, 0.f}, {-0.2f * e, -14.9f, 0.f}, {0.3f * e, -12.8f, 0.f}, {0.8f * e, -13.6f, 0.f}, {e, -16.2f, 0.f}, {0.55f * e, b + 1.9f, 0.f}, {0.f, b + 3.8f, 0.f}, {-0.6f * e, b + 1.8f, 0.f}};
        for (vec3& p : C) p.z = eye_.z - 0.78f * (eye_.y - GROUND) * EYE / (eye_.y - p.y);
    }
    constexpr int NT = 220;
    const int NC = (int)C.size();
    auto curve = [&](float v) {
        const int i = (int)v;
        const float t = v - i;
        const vec3 &a = C[(i + NC - 1) % NC], &b = C[i % NC], &c = C[(i + 1) % NC], &d = C[(i + 2) % NC];
        return (b * 2.f + (c - a) * t + (a * 2.f - b * 5.f + c * 4.f - d) * (t * t) + (b * 3.f - a - c * 3.f + d) * (t * t * t)) * 0.5f;
    };
    // (by its length on screen: it goes at an even pace)
    float len[NT + 1] = {0.f};
    vec3 last = curve(0.f);
    for (int i = 1; i <= NT; i++) {
        const vec3 p = curve(std::min((float)NC - 1e-3f, (float)NC * i / NT));
        const float dx = p.x - last.x, dy = p.y - last.y, dz = 0.35f * (p.z - last.z);
        // (much faster where nothing of it shows: behind the first tier and the peak, behind the well, under the sea)
        const float v = (float)NC * i / NT;
        const float hidden = narrow ? 0.f : ease(9.4f, 10.4f, v) * (1.f - ease(13.6f, 14.6f, v)) + ease(20.6f, 21.4f, v) * (1.f - ease(23.f, 23.9f, v));
        len[i] = len[i - 1] + std::sqrt(dx * dx + dy * dy + dz * dz) * (1.f - 0.80f * hidden);
        last = p;
    }
    const float all = len[NT];
    const float out = s.ending ? 1.f - ease(0.f, 0.86f, leave) : easeOut(s.t / 0.24f);
    auto way = [&](float q) {
        q -= std::floor(q);
        const float want = q * all;
        const int i = std::min(NT, std::max(1, (int)(std::lower_bound(len, len + NT + 1, want) - len)));
        const float v = clampf((i - 1 + (want - len[i - 1]) / std::max(1e-4f, len[i] - len[i - 1])) * NC / NT, 0.f, NC - 1e-3f);
        vec3 p = curve(v);
        float w = 0.86f * (1.f - p.z / EYE);
        // the coil out of the sun's heart, the rest of it out of the sea; at the end back the same ways
        if (out < 1.f) {
            const float coil = narrow ? 0.f : ease(1.2f, 2.6f, v) * (1.f - ease(9.6f, 11.f, v));
            const vec3 deep(p.x, p.y - 18.f * (1.f - out), p.z);
            p = lerp(deep, lerp(vec3(X, at.y, -22.f), p, out), coil);
            w *= lerpf(1.f, 0.15f + 0.85f * out, coil);
        }
        return vec4(fromScreen(vec2{viewC_.x + p.x, p.y}, p.z), w);
    };
    const float head = 0.205f + 0.02f * easeOut(s.t / 0.24f) + (s.along - 0.55f * s.t) * 0.066f + s.t * 0.070f;
    const float show = s.ending ? 1.f - ease(0.30f, 0.74f, leave) : 1.f;
    if (show > 0.15f) drawDragon({way, head, narrow ? 0.66f : 0.80f, show, lin(BACK[variant_]), lin(BELLY[variant_]), lin(FIN[variant_])});
    // both light the pieces: the sun from its side, the dragon from where its head is
    const vec4 h = way(head);
    glow_ = lerp(lin(BELLY[variant_]), lin(BACK[variant_]), 0.35f) * (s.amt * (0.13f + 0.12f * std::exp(-4.f * s.beatT)));
    glowDir_ = normalize(vec3(clampf((h.x - viewC_.x) * 0.08f, -1.f, 1.f), clampf(h.y * 0.05f, -0.5f, 0.5f), 0.6f));
    sunGlow_ = hot * (0.15f * s.amt);
}
