// MANGA: its monsters as they are drawn, one evening's spirits: a masked crow with three legs, a moth whose wings stare, a
// stag's skull in a torn cloak, a fish of bones with an ember in it, a centipede in armor; in the drop, the great serpent they
// belong to. Ink, bone and red. Each in units of its own, about a hundred for its length, its poses worked out every frame
// (wings in space, cloth and spines as waves); each is drawn twice, first a rim of bare paper round its whole outline, as a
// figure that comes out of its frame has one.
#include <algorithm>
#include <cmath>

#include "layout.hpp"
#include "universes/manga/manga.hpp"

using namespace manga;

namespace {
float ease(float t) { t = saturate(t); return t * t * (3.f - 2.f * t); }
float h01(uint64_t s) { return (float)(splitmix64(s) >> 40) / 16777216.f; }
vec3 rgb(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
V2 rot(const V2& p, float a) { const float c = std::cos(a), s = std::sin(a); return {p.x * c - p.y * s, p.x * s + p.y * c}; }
V2 side(const V2& d) { const float l = std::max(1e-5f, len(d)); return {-d.y / l, d.x / l}; }
constexpr unsigned BLACK = 0x1a1722, SHEEN = 0x5a5478, BONE = 0xf4ecd8, BONED = 0xbcae9c;
} // namespace

// ------------------------------------------------------------------------------------------------- the stencils
// Outlines that keep their shape: their curves and triangles worked out once.
void MangaUniverse::makeStencils() {
    auto add = [&](Sten id, const Pts& p, const char* corners, int n = 5) {
        Stencil& s = stencils_[id];
        s.p = curve(p, true, corners, n);
        ears(s.p, s.t);
    };
    // the crow's mask: a beak of bone, its lower half, its eye
    add(CROW_SKULL, {{-13, 0}, {-11, 5.6f}, {-4, 9}, {4, 8.8f}, {11, 6}, {23, 7}, {35, 4.4f}, {45, -3}, {49, -15}, {42, -8}, {32, -4.4f}, {18, -3.6f}, {8, -5.4f}, {2, -9.4f}, {-5, -8.4f}, {-11, -5}}, "    !   !    !");
    add(CROW_JAW, {{4, -7.4f}, {10, -5.8f}, {20, -5.6f}, {31, -7}, {39, -11.4f}, {28, -10.8f}, {15, -11.2f}, {6, -11.4f}}, "!   !");
    add(CROW_EYE, {{-5, 0}, {-1.5f, 4.4f}, {6, 4}, {11, 1.6f}, {4, -0.6f}}, "!  !", 4);
    // the moth: its fore wing, the band along it, the pale field; its hind wing and what it carries
    add(MOTH_FORE, {{3, 5}, {14, 18}, {32, 33}, {54, 44}, {72, 45}, {79, 38}, {72, 33}, {74, 25}, {67, 22}, {68, 13}, {60, 10}, {59, 1}, {48, 0}, {42, -7}, {30, -5}, {20, -8}, {5, -3}}, "!    ! ! ! ! ! !");
    add(MOTH_FIELD, {{10, 7}, {24, 19}, {40, 29}, {56, 35}, {62, 31}, {58, 25}, {52, 20}, {48, 11}, {40, 5}, {28, 1}, {14, 1}}, "!   ! ! !");
    add(MOTH_HIND, {{3, -1}, {20, -4}, {38, -7}, {52, -16}, {55, -28}, {49, -31}, {51, -40}, {43, -41}, {42, -50}, {35, -50}, {38, -66}, {44, -84}, {33, -72}, {26, -56}, {20, -45}, {12, -30}, {4, -14}}, "!    ! ! !  !    ");
    add(MOTH_IRIS, {{-9, 1}, {-6, 8}, {1, 10.5f}, {8, 7}, {10.5f, 0}, {7, -7.5f}, {0, -10}, {-7, -6.5f}}, "", 4);
    add(MOTH_HEAD, {{0, 15}, {4.5f, 14}, {7, 9.5f}, {6, 4}, {3.4f, 0.5f}, {2.6f, -5}, {0, -9}, {-2.6f, -5}, {-3.4f, 0.5f}, {-6, 4}, {-7, 9.5f}, {-4.5f, 14}}, "      !", 4);
    // the stag's skull, from the front, its sockets
    add(STAG_SKULL, {{0, 17}, {6, 16}, {11, 12}, {14.5f, 8}, {13, 3}, {9, -1}, {7.6f, -9}, {6.4f, -18}, {7, -26}, {4.6f, -32}, {0, -33}, {-4.6f, -32}, {-7, -26}, {-6.4f, -18}, {-7.6f, -9}, {-9, -1}, {-13, 3}, {-14.5f, 8}, {-11, 12}, {-6, 16}}, "   !             !", 4);
    add(STAG_EYE, {{4.4f, 3.2f}, {7, 7.2f}, {11.6f, 7.6f}, {11, 3.4f}, {7.6f, 0.6f}}, "!  !", 4);
    add(STAG_NOSE, {{0.7f, -13}, {3.4f, -18}, {3.6f, -25}, {1.8f, -28.6f}, {0.7f, -27}}, "!  !!", 4);
    // the fish's skull, seen from its side, its jaw round its hinge, its sockets
    add(FISH_SKULL, {{-7, 0}, {-9, 8}, {-22, 19}, {-6, 16.5f}, {8, 16}, {17, 14.5f}, {21, 9.6f}, {36, 5.6f}, {49, 5}, {57, 0}, {59, -7}, {50, -3}, {38, -2.6f}, {26, -4.6f}, {17, -9}, {10, -17}, {0, -14.5f}, {-5, -6}}, "  !  !    !    ! ");
    add(FISH_JAW, {{-4, 4}, {1, -4}, {12, -9.6f}, {26, -12}, {41, -9}, {52, -1}, {58, 11}, {50, 2.6f}, {40, -2.4f}, {28, -4.8f}, {16, -3}, {6, 4}}, "      !    !");
    add(FISH_EYE, {{5, 6}, {8, 10.6f}, {18, 11.4f}, {21, 7.6f}, {13, 5}}, "!  !", 4);
    add(FISH_GILL, {{-5.4f, 9.5f}, {-1.4f, 11}, {0.6f, 3}, {3, -8}, {-1.4f, -3}}, "! !!", 4);
    add(FLAME, {{0, -9}, {6.5f, -6}, {8, 0}, {5, 6}, {6, 13}, {1.5f, 9}, {-1, 18}, {-4.4f, 8}, {-8, 9.5f}, {-7, 2}, {-8, -3}, {-5, -7.5f}}, "    ! ! !", 4);
    // the centipede's head
    add(PEDE_HEAD, {{-9, 0}, {-8, 6}, {-10, 11}, {0, 8.8f}, {9, 6}, {17, 1.6f}, {17, -1.6f}, {9, -6}, {0, -8.8f}, {-10, -11}, {-8, -6}}, "  !      !", 4);
    add(PEDE_FANG, {{0, 5}, {5, 11.6f}, {15, 12}, {24, 7}, {27, -0.6f}, {20, 4}, {12, 6}, {6, 3}}, "!   !", 4);
    // the great serpent's: a long skull of bone, brow and jaw, horns; along +x, its crest up
    add(GREAT_SKULL, {{-24, -4}, {-27, 7}, {-22, 17}, {-12, 22}, {-3, 21}, {5, 25}, {12, 18.5f}, {24, 14}, {38, 12.4f}, {50, 14.5f}, {59, 13}, {65, 6}, {63, -1}, {55, -3}, {44, -1.6f}, {31, -3.6f}, {18, -4.6f}, {6, -9}, {-4, -17}, {-15, -13}}, "!    !!       !   !");
    add(GREAT_JAW, {{-6, 4}, {2, -1}, {13, -7.6f}, {27, -9.6f}, {41, -8.4f}, {51, -4}, {58, 3.4f}, {54, -8}, {45, -15}, {30, -17}, {13, -15.6f}, {4, -18}, {-6, -9}}, "!     !   !");
    add(GREAT_EYE, {{-3, 9}, {2, 14.6f}, {12, 13.4f}, {16, 9.4f}, {8, 6}, {1, 5}}, "!  !", 4);
    add(GREAT_HOLE, {{49, 6}, {52, 9.8f}, {58, 8}, {54, 4.6f}}, "! !", 4);
    add(GREAT_CHEEK, {{-21, 3}, {-15, 12}, {-7, 9}, {-5, 1}, {-9, -9}, {-15, -5}}, "!  ! ", 4);
}

// A stencil through a map of its points; line: its outline's width (see shape()).
template <class F> void MangaUniverse::stencil(Sten id, F at, const vec3& c, float tone, float line) {
    const Stencil& s = stencils_[id];
    const int n = (int)s.p.size();
    Pts& q = bufQ_;
    q.resize(n);
    for (int i = 0; i < n; i++) q[i] = X(at(s.p[i]));
    if (rim_) { if (line > 0.f) outline(q, line); return; }
    Paint k;
    k.c = c;
    k.tone = tone;
    for (size_t i = 0; i + 2 < s.t.size(); i += 3) tri(q[s.t[i]], q[s.t[i + 1]], q[s.t[i + 2]], k);
    if (line > 0.f) outline(q, line);
}

// A band between two edges, open or shut at its ends by them; inked all round.
void MangaUniverse::band(const Pts& l, const Pts& r, const vec3& c, float tone, float line) {
    const int n = (int)std::min(l.size(), r.size());
    Pts& q = bufQ_;
    q.clear();
    for (int i = 0; i < n; i++) q.push_back(X(l[i]));
    for (int i = n - 1; i >= 0; i--) q.push_back(X(r[i]));
    if (rim_) { if (line > 0.f) outline(q, line); return; }
    Paint k;
    k.c = c;
    k.tone = tone;
    for (int i = 0; i + 1 < n; i++) quad(q[i], q[i + 1], q[2 * n - 2 - i], q[2 * n - 1 - i], k);
    if (line > 0.f) outline(q, line);
}

// A limb: a band along an axis, its half widths going through the given ones.
void MangaUniverse::spine(const Pts& a, std::initializer_list<float> w, const vec3& c, float tone, float line) {
    const int n = (int)a.size(), m = (int)w.size();
    Pts &l = bandL_, &r = bandR_;
    l.clear();
    r.clear();
    for (int i = 0; i < n; i++) {
        const float u = i / (float)(n - 1) * (m - 1);
        const int j = std::min(m - 2, (int)u);
        const float f = u - j, h = lerpf(w.begin()[j], w.begin()[j + 1], f * f * (3.f - 2.f * f) * 0.5f + f * 0.5f);
        const V2 s = side(a[std::min(n - 1, i + 1)] - a[std::max(0, i - 1)]);
        l.push_back(a[i] + s * h);
        r.push_back(a[i] - s * h);
    }
    band(l, r, c, tone, line);
}

// A line drawn in a color: bone on the black.
void MangaUniverse::scratch(const V2* p, int n, float w, int taper, const vec3& c) {
    if (rim_ || n < 2) return;
    Paint k;
    k.c = c;
    float lw = w * s_ * lineK_;
    if (lw < 0.9f) { k.a = lw / 0.9f; lw = 0.9f; }
    V2 l0, r0;
    for (int i = 0; i < n; i++) {
        const V2 q = X(p[i]), s = side(X(p[std::min(n - 1, i + 1)]) - X(p[std::max(0, i - 1)]));
        const float u = i / (float)(n - 1), t = taper == 1 ? 0.15f + 0.85f * std::pow(std::max(0.f, std::sin(PI * u)), 0.6f) : taper == 2 ? std::pow(1.f - u, 0.8f) : 1.f;
        const V2 a = q + s * (lw * 0.5f * t), b = q - s * (lw * 0.5f * t);
        if (i) quad(l0, a, b, r0, k);
        l0 = a;
        r0 = b;
    }
}

// ------------------------------------------------------------------------------------------------- the crow
// Its wings are feathers on three bones, turned in space; its body flies along +x.
void MangaUniverse::crow(const Pose& o) {
    const float cy = std::cos(o.yaw), sy = std::sin(o.yaw), sp = 0.30f, cp = 0.95f, w = o.t * 5.2f, glide = o.glide;
    auto P = [&](float x, float y, float z) { return V2{x * cy + z * sy, y * cp + (z * cy - x * sy) * sp}; };
    auto P3 = [&](const vec3& p) { return P(p.x, p.y, p.z); };
    const vec3 blk = shd(BLACK), shn = lerp(shd(BLACK), shd(SHEEN), 0.75f), bone = lit(BONE), boneD = shd(BONED), pale = lerp(blk, bone, 0.8f);
    const float beat = lerpf(1.f, 0.16f, glide), bob = -2.2f * std::sin(w + 0.4f) * beat;
    auto wing = [&](float sd, bool under) {
        const float a1 = 0.20f + 0.72f * beat * std::sin(w) + 0.10f * glide, a2 = a1 - 0.10f + 0.62f * beat * std::sin(w - 0.95f), a3 = a2 - 0.06f + 0.50f * beat * std::sin(w - 1.5f);
        const float fold = saturate(0.5f - 0.5f * std::sin(w + 1.57f)) * beat; // (drawn in on the way up)
        auto dir = [&](float a, float back) { return normalize(vec3(-back, std::sin(a), std::cos(a) * sd)); };
        const vec3 S(9.f, 5.f + bob, 5.f * sd), d1 = dir(a1, 0.10f + 0.35f * fold), d2 = dir(a2, -0.10f + 0.50f * fold), d3 = dir(a3, 0.30f + 0.6f * fold);
        const vec3 E = S + d1 * 24.f, W = E + d2 * 27.f, T = W + d3 * 12.f;
        const vec3 back(-1.f, 0.f, 0.f);
        auto feather = [&](const vec3& r, const vec3& f, const vec3& across, float L, float wd, float flex, const vec3& c, float tone, float ln, bool ragged) {
            Pts &l = bandL_, &q = bandR_;
            l.clear();
            q.clear();
            static const float U[7] = {0.f, 0.2f, 0.45f, 0.7f, 0.86f, 0.95f, 1.f}, H[7] = {0.55f, 0.85f, 1.f, 0.92f, 0.66f, 0.34f, 0.f};
            for (int i = 0; i < 7; i++) {
                const vec3 m = r + f * (L * U[i]) + vec3(0.f, flex * U[i] * U[i], 0.f);
                const float hh = wd * H[i], nick = ragged && i == 4 ? 0.45f : 1.f;
                l.push_back(P3(m + across * hh));
                q.push_back(P3(m - across * (hh * nick)));
            }
            band(l, q, c, tone, ln);
            // (its quill, where the light falls)
            if (!rim_ && !under) { const V2 v[3] = {l[1] + (q[1] - l[1]) * 0.4f, l[3] + (q[3] - l[3]) * 0.4f, l[5] + (q[5] - l[5]) * 0.4f}; scratch(v, 3, 0.8f, 1, lerp(blk, pale, 0.42f)); }
        };
        const float fx = -9.f * std::cos(w - 0.8f) * beat;
        const vec3 c0 = under ? shn : blk;
        for (int i = 0; i < 8; i++) { // the secondaries, from the body out
            const float u = i / 7.f;
            const vec3 r = u < 0.5f ? S + (E - S) * (u * 2.f) : E + (W - E) * (u * 2.f - 1.f), d = u < 0.5f ? d1 : d2;
            feather(r, normalize(back + d * (0.05f + 0.25f * u)), d, 30.f + 5.f * u - 3.f * h01(i * 7 + 1), 4.6f, fx * 0.5f, c0, under ? 0.55f : 1.f, 0.9f, i % 3 == 1);
        }
        for (int i = 0; i < 8; i++) { // the primaries, fanned from the hand
            const float u = i / 7.f, a = lerpf(1.30f, 0.10f, u) * (1.f - 0.25f * fold);
            const vec3 r = W + (T - W) * u, f = normalize(back * std::sin(a) + d3 * std::cos(a)), ac = normalize(d3 * std::sin(a) - back * std::cos(a));
            feather(r, f, ac, lerpf(36.f, 47.f, std::sin(u * 2.2f)) - 10.f * std::max(0.f, u - 0.8f) * 5.f * 0.6f, 3.5f, fx * (0.7f + 0.6f * u), c0, under ? 0.55f : 1.f, 0.9f, i % 3 == 0);
        }
        if (!under)
            for (int i = 0; i < 11; i++) { // the coverts, lit
                const float u = i / 10.f;
                const vec3 r = u < 0.45f ? S + (E - S) * (u / 0.45f) : u < 0.9f ? E + (W - E) * ((u - 0.45f) / 0.45f) : W + (T - W) * ((u - 0.9f) * 6.f), d = u < 0.45f ? d1 : u < 0.9f ? d2 : d3;
                feather(r, normalize(back + d * (0.1f + 0.35f * u)), d, 15.f - 4.f * u, 4.0f, 0.f, shn, 0.42f, 0.9f, false);
            }
        const Pts arm = curve({P3(S), P3(E), P3(W), P3(T)}, false, "", 4);
        spine(arm, {5.f, 3.6f, 3.f, 1.2f}, blk, 1.f, 1.2f);
    };
    const bool right = cy >= 0.f;
    const float far = sy > 0.f ? 1.f : -1.f; // (the wing whose side is turned away)
    (void)right;
    wing(far, true);
    // the tail, torn; the three legs trailing
    for (int i = 0; i < 6; i++) {
        const float u = i / 5.f - 0.5f, a = PI + 0.62f * u + 0.06f * std::sin(o.t * 3.f + i), L = 44.f - 26.f * std::fabs(u) + 5.f * h01(i + 40);
        const V2 r = P(-24.f, 0.f + bob, u * 10.f);
        const V2 d = P(std::cos(a) * L, std::sin(a) * L * 0.55f - 5.f, u * 22.f);
        const Pts ax = curve({r, r + d * 0.5f + V2{0.f, 1.6f * std::sin(o.t * 4.f + i)}, r + d}, false, "", 4);
        spine(ax, {2.4f, 4.4f, 4.0f, 0.2f}, blk, 1.f, 0.9f);
        const V2 q[3] = {ax[1], ax[4], ax[7]};
        scratch(q, 3, 0.8f, 1, lerp(blk, pale, 0.42f));
    }
    for (int i = 0; i < 3; i++) {
        const float sw = 3.f * std::sin(o.t * 2.6f + i * 1.7f), z = (i - 1) * 6.f * (far > 0.f ? -1.f : 1.f);
        const V2 h = P(-6.f + 5.f * i, -9.f + bob, z), k = P(-13.f + 5.f * i, -19.f + bob * 0.5f, z), f = P(-31.f + 7.f * i, -27.f + sw + 2.f * (i == 1), z);
        spine(curve({h, k, f}, false, "", 4), {3.6f, 2.4f, 1.5f}, blk, 1.f, 1.0f);
        for (int j = 0; j < 3; j++) {
            const float a = 3.5f + 0.55f * (j - 1) + 0.12f * std::sin(o.t * 3.f + j);
            const V2 d1 = P(std::cos(a) * 8.f, std::sin(a) * 8.f, 0.f), d2 = P(std::cos(a + 0.75f) * 7.f, std::sin(a + 0.75f) * 7.f, 0.f);
            spine(curve({f, f + d1, f + d1 + d2}, false, "", 3), {1.5f, 1.3f, 0.1f}, bone, 0.f, 1.0f);
        }
    }
    // its body, the ruff in points, the mask
    const Pts ax = curve({P(-27.f, -1.f + bob, 0.f), P(-12.f, -1.f + bob, 0.f), P(6.f, 1.f + bob, 0.f), P(20.f, 6.f + bob, 0.f), P(29.f, 10.f + bob * 0.8f, 0.f)}, false, "", 5);
    spine(ax, {4.f, 10.f, 12.5f, 10.f, 7.f}, blk, 1.f, 1.3f);
    for (int i = 0; i < 9; i++) { // (ticks of down on its breast)
        const float x = -14.f + 4.4f * i, y = -7.f - 2.4f * std::sin(i * 0.5f) + 3.f * h01(i * 3);
        const V2 q[2] = {P(x + 2.f, y + bob + 2.f, 0.f), P(x - 3.4f, y + bob - 0.4f, 0.f)};
        scratch(q, 2, 1.1f, 2, pale);
    }
    const V2 hd = P(31.f, 12.f + bob * 0.6f, 0.f);
    const float nod = 0.10f * std::sin(o.t * 1.3f + o.seed * 9.f) - 0.12f + o.look;
    const float hx = cy >= 0.f ? std::max(0.45f, cy * 1.05f) : std::min(-0.45f, cy * 1.05f);
    auto H = [&](const V2& p) { const V2 q = rot(p, nod); return V2{hd.x + q.x * hx, hd.y + q.y}; };
    for (int i = 0; i < 14; i++) {
        const float a = 1.62f + 0.24f * i, L = 17.f + 9.f * h01(i * 5 + 2) + 1.4f * std::sin(o.t * 6.f + i);
        const V2 c{-4.f, 0.f}, d = polar(a, L), s = side(d) * 4.0f, q[3] = {c + s, c + V2{d.x * 1.15f, d.y}, c - s};
        Pts v;
        for (const V2& e : q) v.push_back(H(e));
        shape(v, blk, 1.f, 0.9f);
    }
    stencil(CROW_JAW, H, boneD, 0.22f, 1.1f);
    stencil(CROW_SKULL, H, bone, 0.f, 1.3f);
    stencil(CROW_EYE, H, blk, 1.f, 0.f);
    { const V2 e[3] = {H({-1.f, 1.4f}), H({3.f, 2.6f}), H({7.4f, 1.9f})}; scratch(e, 3, 2.6f, 1, K(RED)); }
    if (!rim_) {
        Pts v; // (the beak's shaded side)
        for (const V2& q : curve({{7, -4.8f}, {18, -3.4f}, {32, -4.2f}, {42, -7.6f}, {48, -13.6f}, {43, -4}, {32, 0}, {18, 0.4f}}, true, "!   !", 3)) v.push_back(H(q));
        shape(v, boneD, 0.24f, 0.f);
        const V2 a[4] = {H({9, 5.4f}), H({20, 4.6f}), H({32, 2.2f}), H({41, -3.f})}, b[3] = {H({-8, -3}), H({-3, -5.2f}), H({5, -3})}, c[3] = {H({14, 3}), H({18, 2.2f}), H({22, 0.8f})}, d[3] = {H({-5, 8.6f}), H({-3, 6.4f}), H({-6, 4})}, e[3] = {H({-6, 1}), H({0, 5.6f}), H({9, 4.4f})};
        pen(a, 4, 1.0f, 1); pen(b, 3, 1.1f, 1); pen(c, 3, 2.2f, 1); pen(d, 3, 1.f, 2); pen(e, 3, 1.8f, 1);
    }
    for (int i = 0; i < 2; i++) { // red cords at its neck
        Pts q;
        for (int j = 0; j <= 7; j++) { const float v = j / 7.f; q.push_back(P(20.f - (26.f + 12.f * i) * v, -4.f + bob - (4.f + 9.f * i) * v + 5.f * v * std::sin(o.t * 5.f - v * 4.f + i), (far > 0.f ? -1.f : 1.f) * 9.f)); }
        spine(q, {1.6f, 1.3f, 1.9f, 0.1f}, K(RED), 0.f, 1.0f);
    }
    wing(-far, false);
}

// ------------------------------------------------------------------------------------------------- the moth
void MangaUniverse::moth(const Pose& o) {
    const float w = o.t * 4.0f;
    const vec3 blk = shd(BLACK), shn = lerp(shd(BLACK), shd(SHEEN), 0.62f), bone = lit(BONE), boneD = shd(BONED), pale = lerp(blk, bone, 0.85f);
    const float bob = 2.0f * std::sin(w - 0.6f);
    // the wings turn about the body: towards one, away; their tips a little late
    auto wing = [&](float sd, bool hind) {
        return [=](const V2& p) {
            const float lag = std::fabs(p.x) * 0.010f + (hind ? 0.35f : 0.f), b = 0.34f + 0.52f * std::sin(w - lag) + (hind ? 0.f : 0.05f);
            const float x = p.x * std::cos(b) * (1.f + sd * 0.10f * o.lean), z = p.x * std::sin(b);
            return V2{sd * x, p.y + z * 0.34f + bob};
        };
    };
    for (float sd : {-1.f, 1.f}) {
        const auto H = wing(sd, true);
        stencil(MOTH_HIND, H, shn, 0.62f, 1.3f);
        if (rim_) continue;
        for (int i = 0; i < 6; i++) { // veins
            const V2 e[6] = {{48, -22}, {47, -33}, {41, -43}, {34, -54}, {22, -42}, {12, -27}};
            const V2 a = H({8.f, -6.f}), b = H(mix(V2{8.f, -6.f}, e[i], 0.5f) + V2{1.f, -1.f}), c = H(e[i]);
            const V2 q[3] = {a, b, c};
            pen(q, 3, 1.1f, 2);
        }
        auto E = [&](float k) { return [=](const V2& p) { return H({30.f + p.x * k, -24.f + p.y * k}); }; };
        stencil(MOTH_IRIS, E(1.28f), blk, 1.f, 0.f);
        stencil(MOTH_IRIS, E(1.06f), bone, 0.f, 0.f);
        stencil(MOTH_IRIS, E(0.86f), K(RED), 0.f, 1.0f);
        stencil(MOTH_IRIS, E(0.48f), blk, 1.f, 0.f);
        const V2 g[3] = {H({26.5f, -20.f}), H({28.f, -18.f}), H({31.f, -18.2f})};
        scratch(g, 3, 2.2f, 1, bone);
    }
    // the abdomen: rings of armor, long, swaying
    {
        const float sw = std::sin(o.t * 1.7f + o.seed * 5.f) * 0.18f - o.lean * 0.3f;
        V2 p{0.f, -4.f + bob}, prev = p;
        for (int i = 0; i < 9; i++) {
            const float u = i / 8.f, a = -PI / 2 + sw * u * 2.f, h = lerpf(8.2f, 1.4f, std::pow(u, 1.3f)), h2 = lerpf(8.2f, 1.4f, std::pow(std::min(1.f, u + 0.125f), 1.3f)), L = 6.6f - 1.6f * u;
            const V2 d = polar(a), s = side(d);
            const V2 q = p + d * L;
            Pts r{p + s * h, p - s * h, mix(p, q, 0.8f) - s * (h * 1.02f), q - s * h2, q + s * h2, mix(p, q, 0.8f) + s * (h * 1.02f)};
            shape(r, i % 2 ? shn : blk, i % 2 ? 0.5f : 1.f, 1.0f);
            const V2 c[3] = {q - s * (h2 * 0.9f), q + d * 1.4f, q + s * (h2 * 0.9f)};
            scratch(c, 3, 1.1f, 1, pale);
            prev = p;
            p = q;
        }
        const V2 d = p - prev;
        spine({p, p + d * 0.8f, p + d * 1.9f}, {1.4f, 1.f, 0.05f}, bone, 0.f, 1.f);
    }
    for (float sd : {-1.f, 1.f}) {
        const auto F = wing(sd, false);
        stencil(MOTH_FORE, F, blk, 1.f, 1.5f);
        if (rim_) continue;
        stencil(MOTH_FIELD, F, boneD, 0.16f, 0.f);
        // its veins and its bars, by pen
        static const V2 V[6][3] = {{{10, 7}, {34, 22}, {60, 33}}, {{10, 7}, {34, 18}, {58, 25}}, {{10, 6}, {32, 13}, {52, 19}}, {{11, 4}, {30, 8}, {48, 11}}, {{12, 3}, {26, 5}, {40, 5}}, {{12, 2}, {20, 1.6f}, {28, 1}}};
        for (auto& v : V) { const V2 q[3] = {F(v[0]), F(v[1]), F(v[2])}; pen(q, 3, 1.3f, 0); }
        for (int j = 0; j < 3; j++) {
            Pts b;
            for (int i = 0; i <= 8; i++) { const float u = i / 8.f; b.push_back(F(mix(V2{22.f + 11.f * j, 1.f + 2.5f * j}, V2{20.f + 13.f * j, 15.f + 8.6f * j}, u) + V2{3.0f * std::sin(u * PI), 0.f})); }
            pen(b.data(), (int)b.size(), 3.0f - 0.4f * j, 1);
        }
        auto E = [&](float k) { return [=](const V2& p) { return F({47.f + p.x * k, 21.f + p.y * k}); }; };
        stencil(MOTH_IRIS, E(0.74f), blk, 1.f, 0.f);
        stencil(MOTH_IRIS, E(0.52f), bone, 0.f, 0.f);
        stencil(MOTH_IRIS, E(0.30f), blk, 1.f, 0.f);
        // a pale thread along the ragged edge
        const V2 e[9] = {F({72, 41}), F({70, 35}), F({67, 30}), F({64, 23}), F({61, 14}), F({54, 7}), F({46, 1.5f}), F({36, -2}), F({22, -4})};
        scratch(e, 9, 1.3f, 1, pale);
        for (int i = 0; i < 7; i++) { const V2 m = mix(e[i], e[i + 1], 0.5f), n = F({66.f - 5.5f * i, 38.f - 6.2f * i}); const V2 q[2] = {m, mix(m, n, 0.3f)}; scratch(q, 2, 1.f, 2, pale); }
    }
    // the thorax: fur in points
    for (int r = 0; r < 3; r++)
        for (int i = 0; i < 9; i++) {
            const float a = PI * 0.5f + (i - 4) * 0.62f + 0.2f * r, L = (15.f - 3.4f * r) + 2.f * h01(r * 9 + i);
            const V2 c{0.f, 4.f + bob}, d = polar(a, L), s = side(d) * 3.6f;
            shape({c + s, c + V2{d.x * 0.9f, d.y}, c - s}, r == 1 ? shn : blk, r == 1 ? 0.55f : 1.f, 0.9f);
        }
    // antennae: combs
    const float turn = o.lean * 2.f + 1.4f * std::sin(o.t * 0.9f + o.seed * 7.f);
    for (float sd : {-1.f, 1.f}) {
        const float tw = 0.10f * std::sin(o.t * 2.2f + sd);
        Pts a;
        for (int i = 0; i <= 10; i++) { const float u = i / 10.f; a.push_back({turn + sd * (3.f + 27.f * std::pow(u, 0.8f)), 24.f + bob + 25.f * std::sin(u * 2.0f) + tw * 30.f * u}); }
        spine(a, {1.3f, 1.0f, 0.2f}, blk, 1.f, 0.8f);
        if (rim_) continue;
        for (int i = 3; i < 30; i++) {
            const int j = i / 3;
            const V2 at = mix(a[j], a[std::min(10, j + 1)], (i % 3) / 3.f), d = a[std::min(10, j + 1)] - a[j - 1], n = side(d) * (9.f * std::sin(PI * (0.10f + 0.84f * i / 30.f)));
            for (float q : {-1.f, 1.f}) { const V2 v[3] = {at, at + n * (0.6f * q) + d * 0.2f, at + n * q + d * 0.6f}; pen(v, 3, 1.5f, 2); }
        }
    }
    // the head: a small mask of bone, its mandibles
    auto M = [&](const V2& p) { return V2{p.x + turn, p.y + 12.f + bob}; };
    for (float sd : {-1.f, 1.f}) spine(curve({M({sd * 2.6f, -2.f}), M({sd * 6.4f, -7.f}), M({sd * 1.6f, -14.f})}, false, "", 4), {2.f, 1.8f, 0.1f}, blk, 1.f, 0.9f);
    stencil(MOTH_HEAD, M, bone, 0.f, 1.2f);
    for (float sd : {-1.f, 1.f}) {
        Pts e{M({sd * 1.0f, 4.6f}), M({sd * 3.4f, 9.4f}), M({sd * 5.6f, 9.2f}), M({sd * 4.6f, 5.4f})};
        shape(e, blk, 1.f, 0.f);
        const V2 q[2] = {M({sd * 2.6f, 6.6f}), M({sd * 4.4f, 8.2f})};
        scratch(q, 2, 1.8f, 0, K(RED));
    }
    if (!rim_) { const V2 q[3] = {M({0, 14}), M({0.4f, 9.f}), M({-0.2f, 1.f})}; pen(q, 3, 0.9f, 1); }
}

// ------------------------------------------------------------------------------------------------- the stag's wraith
void MangaUniverse::wraith(const Pose& o) {
    const vec3 blk = shd(BLACK), shn = lerp(shd(BLACK), shd(SHEEN), 0.55f), bone = lit(BONE), boneD = shd(BONED), pale = lerp(blk, bone, 0.8f);
    const float t = o.t, drift = clampf(o.lean, -1.2f, 1.2f), sway = std::sin(t * 1.1f + o.seed * 6.f);
    // a cloth hanging from a yoke: columns of it swing late, its foot torn
    auto cloth = [&](const V2& a, const V2& b, float L, float spread, int cols, uint64_t seed, float ph, const vec3& c, float tone, float lines) {
        const int R = 7;
        auto at = [&](float u, float v, float len2) {
            const V2 top = mix(a, b, u) + V2{0.f, 3.5f * std::sin(PI * u)};
            const float x = (u - 0.5f) * spread * std::pow(v, 0.8f) + len2 * 0.10f * v * v * v * std::sin(u * 17.f + ph + t * 0.8f) - drift * 34.f * v * v + 7.5f * v * std::sin(t * 2.1f - v * 3.4f + u * 3.2f + ph) + 3.f * sway * v;
            return V2{top.x + x, top.y - len2 * v * (1.f - 0.10f * std::fabs(drift)) + 2.5f * v * std::sin(t * 1.6f + u * 7.f)};
        };
        const int n = cols * 6;
        V2 g[2][10];
        // (the foot: long points that curl, deep notches between them)
        auto len = [&](int i) {
            const int c = i / 6, k = i % 6;
            const float r = h01(seed + c * 11), tip = 0.86f + 0.36f * r, cut = 0.42f + 0.22f * h01(seed + c * 7 + (k > 3 ? 7 : 0)), s = std::pow(1.f - std::fabs(k - 3.f) / 3.f, 1.7f);
            return L * lerpf(cut, tip, s) * (0.74f + 0.40f * std::sin(PI * (0.12f + 0.76f * i / n)));
        };
        Pts edge;
        for (int j = 0; j <= R; j++) edge.push_back(at(0.f, j / (float)R, len(0)));
        for (int i = 1; i < n; i++) edge.push_back(at(i / (float)n, 1.f, len(i)));
        for (int j = R; j >= 0; j--) edge.push_back(at(1.f, j / (float)R, len(n)));
        for (int i = 1; i < 6; i++) edge.push_back(at(1.f - i / 6.f, 0.f, 1.f));
        if (!rim_) {
            Paint k;
            k.c = c;
            k.tone = tone;
            for (int i = 0; i <= n; i++) {
                for (int j = 0; j <= R; j++) g[1][j] = X(at(i / (float)n, j / (float)R, len(i)));
                if (i) for (int j = 0; j < R; j++) quad(g[0][j], g[1][j], g[1][j + 1], g[0][j + 1], k);
                for (int j = 0; j <= R; j++) g[0][j] = g[1][j];
            }
        }
        Pts& q = bufQ_;
        q.clear();
        for (const V2& p : edge) q.push_back(X(p));
        outline(q, 1.3f);
        if (rim_) return;
        for (int i = 2; i < n; i += 2) { // the folds: a line of light down some of them, forked at the foot
            if (h01(seed * 3 + i) > lines) continue;
            const float u = i / (float)n, v0 = 0.10f + 0.30f * h01(seed + i * 5), v1 = 0.55f + 0.38f * h01(seed + i * 6);
            V2 v[6];
            for (int j = 0; j < 6; j++) v[j] = at(u + 0.012f * std::sin(j * 1.3f + i), lerpf(v0, v1, j / 5.f), len(i));
            scratch(v, 6, 1.0f + 0.9f * h01(seed + i * 9), 1, pale);
        }
    };
    const float lift = 2.f * std::sin(t * 1.4f);
    // the arms: sleeves in rags, long bones of hands
    auto arm = [&](float sd) {
        // (one hangs, the other reaches out, the claws of both hooked down)
        const float up = sd > 0.f ? 1.f : 0.f, a = sd * (1.00f + 0.25f * up + 0.12f * std::sin(t * 0.9f + sd * 1.3f + o.seed * 4.f)) + 0.15f * drift, b = sd * (0.16f + 1.05f * up + 0.20f * std::sin(t * 1.1f + sd + 2.f));
        const V2 s{sd * 14.f, -22.f + lift}, e = s + V2{std::sin(a), -std::cos(a)} * 25.f, h = e + V2{std::sin(b), -std::cos(b)} * 27.f;
        cloth(mix(s, e, 0.30f) + V2{0.f, 2.f}, mix(e, h, 0.30f) + V2{sd * 1.f, 1.0f}, 44.f, 10.f, 3, sd > 0 ? 71 : 83, sd * 1.7f, shn, 0.62f, 0.5f);
        spine(curve({s, e, h}, false, "", 6), {7.f, 5.2f, 4.2f, 2.6f, 1.8f}, blk, 1.f, 1.3f);
        cloth(mix(s, e, 0.75f) + V2{sd * 1.f, 3.f}, mix(e, h, 0.62f) + V2{0.f, 1.5f}, 26.f, 6.f, 2, sd > 0 ? 171 : 183, sd, blk, 1.f, 0.4f);
        for (int i = 0; i < 5; i++) {
            const bool thumb = i == 4;
            const float f = b * 0.75f + (thumb ? -sd * 1.1f : (i - 1.5f) * 0.36f), g = f - sd * (0.38f + 0.40f * up - (thumb ? 0.7f : 0.f)) - 0.16f * std::sin(t * 1.7f + i * 0.8f), q = thumb ? 0.62f : 1.f - 0.10f * std::fabs(i - 1.6f);
            const V2 k = h + V2{std::sin(f), -std::cos(f)} * (12.f * q), m = k + V2{std::sin(g), -std::cos(g)} * (10.f * q), z = m + V2{std::sin(g - sd * 0.45f), -std::cos(g - sd * 0.45f)} * (11.f * q);
            spine(curve({h, k, m, z}, false, "", 3), {1.3f, 1.15f, 1.5f, 1.1f, 1.3f, 0.05f}, bone, 0.f, 1.0f);
        }
    };
    cloth({-15.f, -19.f + lift}, {15.f, -19.f + lift}, 124.f, 58.f, 6, 11, 0.f, shn, 0.62f, 0.35f);
    arm(-1.f);
    arm(1.f);
    cloth({-17.f, -18.f + lift}, {17.f, -18.f + lift}, 96.f, 36.f, 6, 29, 1.2f, blk, 1.f, 0.6f);
    // two cords of red, streaming
    for (int i = 0; i < 2; i++) {
        Pts a;
        const float sd = i ? 1.f : -1.f;
        for (int j = 0; j <= 9; j++) { const float v = j / 9.f; a.push_back({sd * (7.f + 9.f * v) - drift * 34.f * v * v + 8.f * v * std::sin(t * 2.7f - v * 4.4f + sd), -23.f + lift - (52.f + 9.f * i) * v}); }
        spine(a, {1.9f, 1.5f, 2.2f, 0.2f}, K(RED), 0.f, 1.0f);
    }
    // a mantle of torn points over the shoulders
    for (int i = 0; i < 11; i++) {
        const float u = (i % 2 ? 1.f : -1.f) * (1.f - i / 10.f), L = 22.f + 7.f * h01(i * 13);
        const V2 c{u * 13.f, -13.f - 7.f * u * u + lift}, d{u * 13.f - drift * 5.f, -L + 7.f * std::fabs(u)}, s{4.4f, -2.4f * u};
        shape({c - s, c + s, c + d + V2{0.f, 1.5f * std::sin(t * 2.f + i)}}, i % 2 ? shn : blk, i % 2 ? 0.5f : 1.f, 1.0f);
    }
    // the skull and its antlers, tilting slowly
    const float tilt = 0.13f * std::sin(t * 0.7f + o.seed * 11.f) - 0.10f * drift + o.look * 0.8f, tx = 0.16f * std::sin(t * 0.45f + o.seed * 3.f);
    const V2 pv{0.f, -12.f + lift};
    auto H = [&](const V2& p) { return pv + rot(V2{p.x * (1.f - 0.3f * tx * (p.x > 0 ? 1.f : -1.f)) + tx * 9.f * (p.y < 0.f ? -p.y / 33.f : 0.f), p.y + 14.f}, tilt); };
    for (float sd : {-1.f, 1.f}) {
        auto br = [&](std::initializer_list<V2> p, float w0, float w1, float w2) {
            Pts q;
            for (const V2& v : p) q.push_back(H({sd * v.x, v.y}));
            spine(curve(q, false, "", 4), {w0, w1, w2}, boneD, 0.30f, 1.1f);
            if (rim_) return;
            Pts r;
            for (const V2& v : p) r.push_back(H({sd * v.x + 0.6f, v.y + 0.3f}));
            r = curve(r, false, "", 4);
            scratch(r.data(), (int)r.size(), 1.6f, 1, bone);
        };
        br({{16, 32}, {25, 34}, {33, 44}}, 1.8f, 1.3f, 0.1f);
        br({{27, 44}, {38, 46}, {47, 58}}, 1.8f, 1.3f, 0.1f);
        br({{9, 22}, {17, 18}, {26, 24}}, 1.8f, 1.3f, 0.1f);
        br({{26, 60}, {18, 66}, {15, 78}}, 1.6f, 1.2f, 0.1f);
        br({{7, 13}, {12, 26}, {25, 40}, {29, 58}, {25, 74}, {30, 90}}, 3.1f, 2.4f, 0.1f);
    }
    stencil(STAG_SKULL, H, bone, 0.f, 1.5f);
    if (!rim_) { // its shaded side
        Pts v{H({-6, 15.4f}), H({-10.6f, 11.6f}), H({-13.6f, 7.8f}), H({-12.4f, 3.2f}), H({-8.4f, -1.2f}), H({-7, -9}), H({-5.9f, -18}), H({-6.4f, -26}), H({-4.2f, -31}), H({-3.2f, -24}), H({-3.4f, -12}), H({-5.6f, 0}), H({-6.6f, 8})};
        shape(v, boneD, 0.26f, 0.f);
    }
    for (float sd : {-1.f, 1.f}) {
        auto E = [&](const V2& p) { return H({sd * p.x, p.y}); };
        stencil(STAG_EYE, E, blk, 1.f, 0.f);
        stencil(STAG_NOSE, E, blk, 1.f, 0.f);
        if (rim_) continue;
        { const V2 e[2] = {H({sd * 6.0f, 3.4f}), H({sd * 10.6f, 6.2f})}; scratch(e, 2, 3.0f, 1, K(RED)); }
        const V2 a[3] = {H({sd * 2.2f, 11.f}), H({sd * 3.0f, 2.f}), H({sd * 2.2f, -10.f})}, b[3] = {H({sd * 9.6f, -0.6f}), H({sd * 7.f, -4.f}), H({sd * 5.4f, -12.f})}, c[3] = {H({sd * 5.4f, 13.f}), H({sd * 9.f, 10.4f}), H({sd * 13.f, 8.6f})};
        pen(a, 3, 0.9f, 1); pen(b, 3, 1.1f, 2); pen(c, 3, 1.0f, 1);
    }
    if (!rim_) { const V2 a[5] = {H({0.6f, 16}), H({1.6f, 12}), H({0.2f, 9}), H({1.1f, 5}), H({0.3f, 1})}; pen(a, 5, 1.0f, 2); }
}

// ------------------------------------------------------------------------------------------------- the fish of bones
void MangaUniverse::fish(const Pose& o) {
    const float cy = std::cos(o.yaw), sy = std::sin(o.yaw);
    const vec3 blk = shd(BLACK), shn = lerp(shd(BLACK), shd(SHEEN), 0.6f), bone = lit(BONE), boneD = shd(BONED);
    const float fx = cy >= 0.f ? std::max(0.5f, cy) : std::min(-0.5f, cy);
    // the spine: a wave going down it, from the skull to the tail
    auto S = [&](float u) { const float a = 2.f + 11.f * u; return V2{(12.f - 88.f * u) * fx + 7.f * sy * u * std::sin(o.t * 3.2f - u * 5.f), 4.f + a * std::sin(o.t * 3.2f - u * 5.2f) * 0.75f}; };
    auto N = [&](float u) { V2 d = S(u - 0.02f) - S(u + 0.02f); V2 n = side(d); return n.y < 0.f ? n * -1.f : n; };
    const float fw = fx > 0 ? 1.f : -1.f;
    // the tail and the fins: rays, a torn web between them
    auto web = [&](const V2& r, float a0, float a1, float L, int n, float ph, uint64_t seed) {
        V2 tip[9], in[9];
        for (int i = 0; i < n; i++) {
            const float u = i / (float)(n - 1), a = lerpf(a0, a1, u) + 0.10f * std::sin(o.t * 3.2f + ph - u);
            const float l = L * (0.72f + 0.36f * std::fabs(u - 0.5f) * 2.f) * (0.9f + 0.2f * h01(seed + i));
            tip[i] = r + V2{std::cos(a) * l * fx, std::sin(a) * l};
            in[i] = r + V2{std::cos(a) * l * 0.18f * fx, std::sin(a) * l * 0.18f};
        }
        for (int i = 0; i + 1 < n; i++) {
            const V2 m = mix(tip[i], tip[i + 1], 0.5f), q = mix(r, m, 0.62f + 0.22f * h01(seed + i * 3));
            shape({in[i], mix(r, tip[i], 0.94f), q, mix(r, tip[i + 1], 0.94f), in[i + 1]}, shn, 0.62f, 0.9f);
        }
        for (int i = 0; i < n; i++) spine({r, mix(r, tip[i], 0.5f), tip[i]}, {1.3f, 0.9f, 0.1f}, bone, 0.f, 0.9f);
    };
    web(S(1.f), PI - 0.95f, PI + 0.95f, 34.f, 7, -5.2f, 5);
    for (int i = 0; i < 9; i++) { // the back's spines, their web
        const float u0 = 0.10f + 0.075f * i, u1 = u0 + 0.075f, h0 = 23.f * std::sin(PI * (0.16f + 0.72f * i / 9.f)), h1 = 23.f * std::sin(PI * (0.16f + 0.72f * (i + 1) / 9.f));
        const V2 a = S(u0) + N(u0) * 3.f, b = S(u1) + N(u1) * 3.f, ta = a + N(u0) * h0 - V2{h0 * 0.55f * fw, 0.f}, tb = b + N(u1) * h1 - V2{h1 * 0.55f * fw, 0.f};
        if (i < 8) shape({a, mix(a, ta, 0.92f), mix(mix(ta, tb, 0.5f), mix(a, b, 0.5f), 0.34f + 0.2f * h01(i * 3)), mix(b, tb, 0.9f), b}, shn, 0.62f, 0.9f);
        spine({a, mix(a, ta, 0.55f) + V2{0.8f * fw, 0.4f}, ta}, {1.3f, 0.9f, 0.1f}, bone, 0.f, 0.9f);
    }
    // the ribs: the far ones in shade, the ember, the near ones
    auto ribs = [&](bool far) {
        for (int i = 0; i < 10; i++) {
            const float u = 0.08f + 0.066f * i, L = 27.f * std::pow(std::sin(PI * (0.20f + 0.72f * i / 10.f)), 0.8f), open = 0.9f + 0.10f * std::sin(o.t * 1.6f);
            const V2 a = S(u) - N(u) * 1.5f, n = N(u) * -1.f, off = far ? V2{3.f * fw, 0.f} : V2{0.f, 0.f};
            const Pts ax = curve({a + off, a + off + n * (L * 0.40f) - V2{L * 0.34f * fw * open, 0.f}, a + off + n * (L * 0.80f) - V2{L * 0.32f * fw * open, 0.f}, a + off + n * L - V2{L * (far ? 0.02f : 0.10f) * fw, 0.f}}, false, "", 3);
            spine(ax, {1.7f, 1.5f, 1.3f, 0.2f}, far ? boneD : bone, far ? 0.42f : 0.f, far ? 0.9f : 1.1f);
        }
    };
    ribs(true);
    {
        const V2 c = S(0.24f) + V2{-1.f * fw, -14.f};
        auto F = [&](float k) { return [=](const V2& p) { const float up = saturate((p.y + 9.f) / 27.f); return c + V2{(p.x + 3.4f * up * std::sin(o.t * 6.f + p.y * 0.30f)) * k - 6.f * up * fw * k, (p.y * (1.f + 0.10f * std::sin(o.t * 9.f + p.x))) * k}; }; };
        stencil(FLAME, F(0.92f), K(RED), 0.f, 1.1f);
        if (!rim_) stencil(FLAME, F(0.46f), K(SUN), 0.f, 0.f);
    }
    for (int i = 17; i >= 0; i--) { // vertebrae
        const float u = 0.02f + 0.055f * i, h = lerpf(3.8f, 1.6f, u);
        const V2 a = S(u), n = N(u), d = side(n) * -fw;
        const float L = 2.1f;
        shape({a + n * h - d * L, a + n * (h * 0.62f), a + n * h + d * L, a - n * h + d * L, a - n * (h * 0.62f), a - n * h - d * L}, bone, 0.f, 1.0f);
    }
    ribs(false);
    // a fin at its breast
    web(S(0.06f) + V2{0.f, -9.f}, PI + 0.45f + 0.3f * std::sin(o.t * 2.f), PI + 1.15f + 0.3f * std::sin(o.t * 2.f), 24.f, 4, 1.f, 77);
    // the skull, its jaw working, needles for teeth
    const V2 hd = S(0.f) + V2{2.f * fw, -1.f};
    const float tl = 0.06f * std::sin(o.t * 3.2f + 0.6f) + o.look, gape = 0.20f + 0.10f * std::sin(o.t * 1.5f + o.seed * 7.f);
    auto H = [&](const V2& p) { const V2 q = rot(p, tl); return V2{hd.x + q.x * fx, hd.y + q.y}; };
    auto J = [&](const V2& p) { const V2 q = rot(p, -gape); return H({q.x + 3.f, q.y - 8.f}); };
    if (!rim_) { Pts v{J({4, 0}), J({14, -6}), J({28, -7}), J({37, -5}), H({38, -2}), H({24, -4}), H({9, -12})}; shape(v, blk, 1.f, 0.f); }
    static const float UP[8] = {9, 19, 8, 14, 7, 10, 5, 5}, LO[8] = {10, 21, 8, 15, 7, 10, 5, 4};
    for (int i = 0; i < 8; i++) { const float x = 52.f - 4.4f * i, y = x > 38 ? -2.f : -2.f - 0.20f * (38 - x), L = UP[i]; shape({H({x + 1.7f, y + 1.f}), H({x - 1.7f, y + 1.f}), H({x - 2.4f, y - L * 0.55f}), H({x - 1.0f, y - L}), H({x + 0.5f, y - L * 0.55f})}, bone, 0.f, 0.9f); }
    stencil(FISH_JAW, J, boneD, 0.20f, 1.2f);
    for (int i = 0; i < 8; i++) { const float x = 50.f - 4.6f * i, L = LO[i], y = x > 45 ? 0.5f : x > 36 ? -2.6f : -4.6f; shape({J({x + 1.6f, y - 0.8f}), J({x - 1.6f, y - 0.8f}), J({x - 2.2f, y + L * 0.55f}), J({x - 0.6f, y + L}), J({x + 0.6f, y + L * 0.55f})}, bone, 0.f, 0.9f); }
    stencil(FISH_SKULL, H, bone, 0.f, 1.4f);
    stencil(FISH_EYE, H, blk, 1.f, 0.f);
    stencil(FISH_GILL, H, blk, 1.f, 0.f);
    if (rim_) return;
    { const V2 e[3] = {H({9, 7.6f}), H({13.5f, 9}), H({18.5f, 8.8f})}; scratch(e, 3, 3.f, 1, K(RED)); }
    { Pts v; for (const V2& q : curve({{-4, -6}, {1, -13}, {9.6f, -16}, {16, -8.4f}, {26, -4}, {38, -2}, {50, -2.4f}, {38, 1.2f}, {24, 0.4f}, {13, -3}, {5, -6}}, true, "!     !", 3)) v.push_back(H(q)); shape(v, boneD, 0.24f, 0.f); }
    const V2 a[4] = {H({22, 6}), H({32, 3.4f}), H({42, 3.2f}), H({52, 1})}, b[4] = {H({-14, 15}), H({-4, 13.4f}), H({8, 13.6f}), H({20, 12.2f})}, c[3] = {H({3, 3}), H({9, -1}), H({18, -2.4f})}, d[3] = {H({44, 4.2f}), H({48, 3.0f}), H({52, 3.0f})};
    pen(a, 4, 1.1f, 1); pen(b, 4, 1.0f, 1); pen(c, 3, 1.2f, 1); pen(d, 3, 2.2f, 1);
}

// ------------------------------------------------------------------------------------------------- the centipede
// Seen from above, along the way its head has gone (`way`: board units, its head first, evenly spaced; `u`: its scale).
void MangaUniverse::pede(const V2* way, int n, float u, float t) {
    const vec3 blk = shd(BLACK), shn = lerp(shd(BLACK), shd(SHEEN), 0.62f), bone = lit(BONE), pale = lerp(blk, bone, 0.85f), red = K(RED) * lerp(K(AMB), K(SHD), 0.5f);
    auto width = [&](float v) { return u * 5.6f * (0.72f + 0.42f * std::sin(PI * std::min(1.f, v * 1.5f + 0.18f))) * (1.f - 0.62f * smoothstepf(0.55f, 1.f, v)); };
    for (int i = n - 2; i >= 1; i--) {
        const float v = i / (float)(n - 1), w = width(v);
        const V2 d = way[i - 1] - way[i + 1], f = d * (1.f / std::max(1e-4f, len(d))), s = side(d), c = way[i];
        const float step = len(way[i - 1] - way[i]);
        // legs, each a little later than the one before it
        for (float q : {-1.f, 1.f}) {
            const float ph = std::sin(t * 9.f - i * 0.85f + (q > 0 ? 0.f : 1.2f)), L = u * (i == n - 2 ? 22.f : 15.f - 4.f * v), sw = 0.42f * ph - (i == n - 2 ? 2.0f : 0.25f + 0.5f * v);
            const V2 a = c + s * (q * w * 0.85f), k = a + s * (q * L * 0.52f) + f * (L * 0.30f * sw), e = k + s * (q * L * 0.34f) + f * (L * (0.75f * sw - 0.22f));
            spine(curve({a, k, e}, false, "", 3), {u * 1.5f, u * 1.1f, u * 0.08f}, red, 0.f, 1.0f);
        }
        // its plate: a shield, wider at its back, a light along it, a rim of bone
        const V2 fr = c + f * (step * 0.62f), bk = c - f * (step * 0.60f);
        Pts& p = plate_;
        p.clear();
        p.push_back(fr + s * (w * 0.72f));
        p.push_back(c + s * (w * 0.98f));
        p.push_back(bk + s * (w * 1.12f));
        p.push_back(bk + s * (w * 0.5f) - f * (step * 0.16f));
        p.push_back(bk - s * (w * 0.5f) - f * (step * 0.16f));
        p.push_back(bk - s * (w * 1.12f));
        p.push_back(c - s * (w * 0.98f));
        p.push_back(fr - s * (w * 0.72f));
        shape(p, blk, 1.f, 1.3f);
        if (rim_) continue;
        const float lx = s.x * 0.6f + s.y * 0.8f, m = lx > 0.f ? 1.f : -1.f; // (the side turned to the light)
        shape({fr + s * (w * 0.62f * m), c + s * (w * 0.84f * m), bk + s * (w * 0.94f * m) + f * (step * 0.12f), bk + s * (w * 0.30f * m) + f * (step * 0.05f), fr + s * (w * 0.22f * m)}, shn, 0.42f, 0.f);
        const V2 r[4] = {bk + s * (w * 1.02f), bk + s * (w * 0.45f) - f * (step * 0.10f), bk - s * (w * 0.45f) - f * (step * 0.10f), bk - s * (w * 1.02f)};
        scratch(r, 4, 1.5f, 1, pale);
    }
    const V2 d = way[0] - way[2];
    const float a = std::atan2(d.y, d.x);
    auto H = [&](const V2& p) { return way[0] + rot(p * u, a + 0.10f * std::sin(t * 3.f)); };
    for (float q : {-1.f, 1.f}) {
        const float o = 0.12f * std::sin(t * 4.f + q);
        spine(curve({H({7, q * 3.f}), H({19, q * (11.f + 10.f * o)}), H({34, q * (17.f - 16.f * o)}), H({50, q * (30.f + 14.f * o)})}, false, "", 7), {u * 1.0f, u * 0.8f, u * 0.6f, u * 0.05f}, red, 0.f, 0.9f);
        const float g = 0.14f + 0.14f * std::sin(t * 2.3f);
        auto F = [&](const V2& p) { const V2 r = rot(p, g); return H({r.x + 1.f, q * r.y}); };
        stencil(PEDE_FANG, F, blk, 1.f, 1.1f);
        if (!rim_) { const V2 z[3] = {F({7, 10.4f}), F({15, 10.8f}), F({22, 6.4f})}; scratch(z, 3, 1.6f, 1, pale); }
    }
    stencil(PEDE_HEAD, H, bone, 0.f, 1.5f);
    if (rim_) return;
    for (float q : {-1.f, 1.f}) {
        shape({H({1.f, q * 2.4f}), H({10.f, q * 1.8f}), H({7.6f, q * 4.4f}), H({0.4f, q * 5.8f})}, blk, 1.f, 0.f);
        const V2 e[2] = {H({2.6f, q * 3.8f}), H({7.8f, q * 2.8f})}, c[3] = {H({-8, q * 8.f}), H({-3, q * 5.f}), H({-6, q * 2.f})}, d[2] = {H({11, q * 3.6f}), H({15, q * 1.4f})};
        scratch(e, 2, 2.6f, 1, K(RED));
        pen(c, 3, 1.2f, 2);
        pen(d, 2, 1.2f, 1);
    }
    const V2 v[4] = {H({-8, 0}), H({-1, 0.5f}), H({6, -0.4f}), H({14, 0})};
    pen(v, 4, 1.2f, 1);
}

// ------------------------------------------------------------------------------------------------- the great serpent
// Along `way` (its head first, evenly spaced; the crest to `out`'s side of it), from the point i0 to i1; u: its scale.
void MangaUniverse::serpent(const V2* way, int n, int i0, int i1, int full, float u, float t, float out) {
    const vec3 blk = shd(BLACK), shn = lerp(shd(BLACK), shd(SHEEN), 0.6f), bone = lit(BONE), boneD = shd(BONED), pale = lerp(blk, bone, 0.8f), red = K(RED);
    auto width = [&](int i) { const float v = i / (float)full; return u * 13.f * (0.62f + 0.38f * smoothstepf(0.f, 0.16f, v)) * (1.f - 0.92f * smoothstepf(0.45f, 1.f, v)); };
    auto fwd = [&](int i) { const V2 d = way[std::max(0, i - 1)] - way[std::min(n - 1, i + 1)]; return d * (1.f / std::max(1e-4f, len(d))); };
    i1 = std::min(i1, n - 1);
    const float step = len(way[1] - way[0]);
    // the mane: long flames of it along the back, behind the body
    for (int i = i1; i >= i0; i--) {
        const V2 f = fwd(i), s = side(f) * out;
        const float w = width(i), v = i / (float)full, L = (u * 30.f * (1.f - 0.65f * v) + w * 0.4f) * (0.72f + 0.5f * h01(i * 17 + 3)), wv = std::sin(t * 3.6f - i * 0.55f);
        const V2 a = way[i] + s * (w * 0.55f), b = a + s * (L * 0.50f) - f * (L * (0.55f + 0.10f * wv)), c = b + s * (L * (0.16f + 0.16f * wv)) - f * (L * 0.62f);
        spine(curve({a, b, c}, false, "", 4), {step * 0.85f, step * 0.62f, 0.02f}, i % 3 == 1 ? red * K(SHD) : red, i % 3 == 1 ? 0.30f : 0.f, 1.1f);
    }
    // its legs, on the side of the belly
    for (int j = 0; j < 2; j++) {
        const int i = (int)(full * (j ? 0.52f : 0.20f));
        if (i < i0 || i > i1) continue;
        for (int far = 1; far >= 0; far--) {
            const V2 f = fwd(i), s = side(f) * -out, a = way[i + far * 2] + s * (width(i) * 0.6f);
            const float sw = 0.35f * std::sin(t * 1.6f + j * 2.f + far * 1.8f), L = u * 26.f;
            const V2 k = a + s * (L * 0.75f) - f * (L * (0.35f - sw * 0.4f)), h = k + s * (L * 0.42f) + f * (L * (0.62f + sw * 0.5f));
            spine(curve({a, k, h}, false, "", 5), {u * 8.f, u * 5.f, u * 3.2f}, far ? shn : blk, far ? 0.6f : 1.f, 1.3f);
            for (int c = 0; c < 4; c++) {
                const float g = (c == 3 ? 2.4f : -0.65f + 0.62f * c) + 0.12f * std::sin(t * 2.f + c);
                const V2 d = f * std::cos(g) + s * std::sin(g), e = h + d * (u * 9.f), m = e + (d * 0.75f + s * 0.75f) * (u * 8.f);
                spine(curve({h, e, m}, false, "", 3), {u * 2.4f, u * 2.f, u * 0.1f}, bone, far ? 0.25f : 0.f, 1.0f);
            }
        }
    }
    // the body: black, its belly in plates of bone, a light along its back
    Pts &l = longL_, &r = longR_;
    l.clear();
    r.clear();
    for (int i = i0; i <= i1; i++) { const V2 s = side(fwd(i)) * out; const float w = width(i); l.push_back(way[i] + s * w); r.push_back(way[i] - s * w); }
    band(l, r, blk, 1.f, 1.6f);
    if (!rim_) {
        for (int i = i0; i < i1; i++) {
            const V2 f = fwd(i), s = side(f) * out, s1 = side(fwd(i + 1)) * out;
            const float w = width(i), w1 = width(i + 1);
            // a plate of its belly
            shape({way[i] - s * (w * 0.46f), way[i] - s * (w * 0.96f), way[i + 1] - s1 * (w1 * 0.96f) , way[i + 1] - s1 * (w1 * 0.52f)}, bone, i % 2 ? 0.f : 0.12f, 0.f);
            const V2 q[3] = {way[i] - s * (w * 0.42f), way[i] - s * (w * 0.7f) - f * (step * 0.22f), way[i] - s * (w * 0.98f)};
            pen(q, 3, 1.5f, 0);
        }
        Pts& e = plate_;
        e.clear();
        for (int i = i0; i <= i1; i++) e.push_back(way[i] - side(fwd(i)) * (out * width(i) * 0.44f));
        pen(e.data(), (int)e.size(), 1.6f, 0);
        // scales: rows of small arcs, fewer in the dark
        for (int i = i0; i < i1; i++) {
            const V2 f = fwd(i), s = side(f) * out;
            const float w = width(i);
            if (w < u * 2.f) continue;
            for (int k = 0; k < 3; k++) {
                const float y = 0.70f - 0.36f * k, x = (k % 2) * 0.5f * step;
                if (k && h01(i * 5 + k) < 0.30f * k) continue;
                const V2 c = way[i] + s * (w * y) - f * x, q[4] = {c + s * (w * 0.17f) + f * (step * 0.30f), c + s * (w * 0.13f) - f * (step * 0.18f), c - s * (w * 0.09f) - f * (step * 0.24f), c - s * (w * 0.17f) + f * (step * 0.12f)};
                scratch(q, 4, 1.5f, 1, lerp(blk, pale, k == 0 ? 0.95f : 0.6f));
            }
        }
    }
    if (i0 > 0) return;
    // ---- the head
    const V2 f = way[0] - way[3];
    const float a = std::atan2(f.y, f.x), hk = u * 1.05f, nod = 0.05f * std::sin(t * 1.1f), gape = 0.24f + 0.12f * std::sin(t * 0.8f);
    auto H = [&](const V2& p) { return way[0] + rot(V2{p.x, p.y * out} * hk, a + nod * out); };
    auto J = [&](const V2& p) { const V2 q = rot(p, -gape); return H({q.x - 6.f, q.y - 9.f}); };
    auto limb2 = [&](std::initializer_list<V2> p, std::initializer_list<float> w, const vec3& c, float tone, float ln, int m = 5) {
        Pts q;
        for (const V2& v : p) q.push_back(H(v));
        spine(curve(q, false, "", m), w, c, tone, ln);
    };
    auto wh = [&](float ph, float k) { return k * std::sin(t * 2.2f + ph); };
    // the mane round the head
    for (int i = 0; i < 13; i++) {
        const float g = 1.75f + 0.225f * i, L = 38.f + 22.f * h01(i * 3 + 9), w = wh(i * 0.6f, 5.f);
        const V2 c{-14.f, 2.f}, d = polar(g, L), e = c + d * 0.55f + V2{0.f, w * 0.4f}, m = c + d + V2{-14.f, w + 5.f};
        limb2({c, e, m}, {hk * 7.f, hk * 5.4f, hk * 0.1f}, i % 3 == 1 ? red * K(SHD) : red, i % 3 == 1 ? 0.30f : 0.f, 1.3f, 4);
    }
    // horns: far, near
    for (int far = 1; far >= 0; far--) {
        const vec3 c = far ? boneD : bone;
        const float x = far ? 7.f : 0.f, tn = far ? 0.4f : 0.f;
        limb2({{-21.f + x, 38}, {-32.f + x, 40}, {-42.f + x, 50}}, {hk * 2.4f, hk * 1.8f, hk * 0.1f}, c, tn, 1.2f);
        limb2({{-9.f + x, 18}, {-15.f + x, 34}, {-32.f + x, 48}, {-55.f + x, 53}, {-72.f + x, 66}}, {hk * 4.6f, hk * 3.6f, hk * 2.8f, hk * 0.1f}, c, tn, 1.4f);
    }
    if (!rim_) { Pts v{J({-3, 0}), J({14, -6}), J({30, -9}), J({50, -5}), H({56, -1}), H({30, -2}), H({6, -7}), H({-6, -14})}; shape(v, blk, 1.f, 0.f); }
    // a beard of ink under the jaw
    for (int i = 0; i < 5; i++) {
        const V2 r = rot({9.f + 7.f * i, -11.f}, -gape) + V2{-6.f, -9.f};
        limb2({r, r + V2{-10.f, -13.f - 2.f * i + wh(i, 2.f)}, r + V2{-27.f, -20.f - 3.f * i + wh(i + 1.f, 5.f)}}, {hk * 3.0f, hk * 2.f, hk * 0.1f}, blk, 1.f, 1.0f, 4);
    }
    for (int i = 0; i < 10; i++) { const float x = 60.f - 4.6f * i, L = i == 1 || i == 2 ? 15.f - 3.f * i : 6.f + 3.f * h01(i * 7); shape({H({x + 2.1f, -0.6f}), H({x - 2.1f, -0.8f}), H({x - 1.8f, -1.5f - L})}, bone, 0.f, 1.0f); }
    stencil(GREAT_JAW, J, boneD, 0.18f, 1.6f);
    for (int i = 0; i < 9; i++) { const float x = 53.f - 4.8f * i, L = i == 1 ? 13.f : 5.f + 3.f * h01(i * 5 + 2), y = x > 48 ? -3.f : -7.4f; shape({J({x + 1.9f, y}), J({x - 1.9f, y}), J({x - 1.4f, y + L})}, bone, 0.f, 1.0f); }
    stencil(GREAT_SKULL, H, bone, 0.f, 1.9f);
    if (!rim_) { Pts v; for (V2 p : curve({{-23, -4}, {-15, -12.4f}, {-4, -16}, {5, -8.6f}, {18, -4}, {31, -3}, {44, -1}, {55, -2.2f}, {48, 1.4f}, {32, 1}, {18, 1.6f}, {4, -1}, {-8, -6}}, true, "!      !", 3)) v.push_back(H(p)); shape(v, boneD, 0.24f, 0.f); }
    stencil(GREAT_EYE, H, blk, 1.f, 0.f);
    stencil(GREAT_HOLE, H, blk, 1.f, 0.f);
    stencil(GREAT_CHEEK, H, blk, 1.f, 0.f);
    // whiskers
    for (float q : {0.f, 1.f}) limb2({{56.f - 5.f * q, 5.f}, {70.f, 14.f + 10.f * q + wh(q, 4.f)}, {58.f, 32.f + 12.f * q + wh(q + 1.f, 6.f)}, {26.f - 14.f * q, 38.f + 14.f * q + wh(q + 2.f, 9.f)}, {-6.f - 16.f * q, 58.f + 8.f * q + wh(q + 3.f, 10.f)}}, {hk * 1.7f, hk * 1.4f, hk * 1.0f, hk * 0.1f}, red, 0.f, 1.0f);
    if (rim_) return;
    Pts iris{H({5.4f, 9.4f}), H({8.f, 11.8f}), H({11.f, 10.6f}), H({8.6f, 8.2f})};
    shape(iris, red, 0.f, 0.f);
    const V2 c1[5] = {H({14, 13}), H({24, 9.6f}), H({36, 8.4f}), H({46, 10}), H({52, 12})}, c2[4] = {H({-20, 16}), H({-10, 18.6f}), H({-2, 17}), H({4, 20})}, c3[4] = {H({20, 5}), H({30, 3.6f}), H({40, 4.4f}), H({47, 3.6f})}, c4[4] = {H({-2, 4}), H({4, 0}), H({12, -1.4f}), H({19, 0.6f})}, c5[3] = {H({-24, 6}), H({-22.6f, 10}), H({-18, 14})};
    pen(c1, 5, 1.6f, 1); pen(c2, 4, 1.3f, 1); pen(c3, 4, 1.3f, 1); pen(c4, 4, 1.5f, 1); pen(c5, 3, 1.4f, 1);
    for (int i = 0; i < 4; i++) { const V2 q[2] = {H({26.f + 4.5f * i, 12.4f - 0.3f * i}), H({28.f + 4.5f * i, 9.6f - 0.2f * i})}; pen(q, 2, 1.1f, 2); }
}

// One of them, where it is; its rim of paper first.
void MangaUniverse::draw(const Beast& b) {
    const V2 org = org_;
    const float k0 = k_;
    lineK_ = clampf(0.85f + 0.50f * b.size, 0.9f, 1.6f);
    static const float SCALE[KINDS] = {0.086f, 0.060f, 0.056f, 0.072f, 0.078f};
    const float k = SCALE[b.kind] * b.size;
    Pose o;
    o.t = b.ph; o.yaw = b.yaw; o.seed = b.seed; o.glide = b.glide; o.lean = b.lean; o.look = b.look;
    for (int pass = 0; pass < 2; pass++) {
        rim_ = pass == 0;
        if (b.kind == PEDE) { org_ = {0, 0}; k_ = 1.f; pede(b.way, PEDE_N, k, b.ph); }
        else {
            org_ = b.p;
            k_ = k;
            rc_ = std::cos(b.roll);
            rs_ = std::sin(b.roll);
            switch (b.kind) {
            case CROW: crow(o); break;
            case MOTH: moth(o); break;
            case WRAITH: org_.y += 22.f * k; wraith(o); break;
            default: fish(o); break;
            }
            rc_ = 1.f;
            rs_ = 0.f;
        }
    }
    rim_ = false;
    lineK_ = 1.f;
    org_ = org;
    k_ = k0;
}
