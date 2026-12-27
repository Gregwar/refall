// BLUEPRINT's subjects (see machines.hpp).
#include "universes/blueprint/machines.hpp"

#include <cmath>

namespace blueprint {

namespace {
vec2 pol(float r, float a) { return {r * std::cos(a), r * std::sin(a)}; }
float turns(double t) { return (float)((t - std::floor(t)) * TAU); }

int add(Machine& m, Solid s) {
    m.solids.push_back(std::move(s));
    return (int)m.solids.size() - 1;
}
void part(Machine& m, int solid, int metal, vec3 apart, float order, bool cut = true) {
    Part p;
    p.solid = solid; p.metal = metal; p.apart = apart; p.order = order; p.cut = cut;
    m.parts.push_back(p);
}
// A round bar on Z, its ends chamfered
Loop bar(float r, float z0, float z1, float c = 0.f) {
    if (c <= 0.f) c = r * 0.18f;
    return {{0, z0}, {r - c, z0}, {r, z0 + c}, {r, z1 - c}, {r - c, z1}, {0, z1}};
}
Loop ring(float r0, float r1, float z0, float z1) { return {{r0, z0}, {r1, z0}, {r1, z1}, {r0, z1}}; }
Solid revolved(const Loop& p, int n) {
    Solid s;
    s.revolve(p, n);
    return s;
}
std::vector<Loop> with(Loop outer, const std::vector<Loop>& holes) {
    std::vector<Loop> l{std::move(outer)};
    l.insert(l.end(), holes.begin(), holes.end());
    return l;
}
std::vector<Loop> holesOn(int n, float R, float r, float a0 = 0.f, int k = 24) {
    std::vector<Loop> l;
    for (int i = 0; i < n; i++) l.push_back(circle(r, k, pol(R, a0 + TAU * i / n)));
    return l;
}

// =====================================================================================================
// A clock's going train: the great wheel, two more, the escape wheel, a deadbeat anchor and its pendulum. It moves by
// beats, as such a clock does: half a tooth of the escape wheel each, every wheel in its true ratio.
// =====================================================================================================
constexpr int ESC = 30, W3 = 60, P3 = 14, W2 = 64, P2 = 16, W1 = 72, PE = 14;
constexpr float M3 = 0.036f, M2 = 0.042f, M1 = 0.05f, RE = 0.66f; // modules; the escape wheel's radius
constexpr float AE_X = 0.f, AE_Y = 2.55f;
struct Train {
    vec2 e, a3, a2, a1, anchor;
    Train() {
        e = {AE_X, AE_Y};
        auto next = [](vec2 p, float d, float deg) { return vec2{p.x + d * std::cos(deg * PI / 180.f), p.y + d * std::sin(deg * PI / 180.f)}; };
        a3 = next(e, M3 * (PE + W3) * 0.5f, -122.f);
        a2 = next(a3, M2 * (P3 + W2) * 0.5f, -48.f);
        a1 = next(a2, M1 * (P2 + W1) * 0.5f, -106.f);
        anchor = {e.x, e.y + RE * std::sqrt(2.f)};
    }
};
const Train& train() { static const Train t; return t; }
constexpr float SWING = 0.052f; // the anchor's half swing (radians)

void poseClock(double bars, std::vector<mat4>& at, std::vector<float>& glow) {
    const Train& t = train();
    // the pendulum swings a beat a side; the wheel drops as it passes the middle, and waits
    const double b = bars * 4.0;
    const float th = SWING * (float)std::cos(PI * (b - 2.0 * std::floor(b / 2.0)));
    const double u = b - 0.5, fl = std::floor(u);
    const float f = (float)(u - fl), drop = f < 0.3f ? 1.f - std::pow(1.f - f / 0.3f, 3.f) : 1.f;
    const double step = PI / ESC;               // half a tooth
    const double e = -(fl + drop) * step + step * 0.5 + step * 0.42; // the escape wheel, clockwise (a tooth on a pallet)
    auto mesh = [](double a, vec2 cA, vec2 cB, int nA, int nB) { // the angle of B, driven through teeth by A
        const double be = std::atan2(cB.y - cA.y, cB.x - cA.x);
        return be + PI - PI / nB - (double)nA / nB * (a - be);
    };
    const double w3 = mesh(e, t.e, t.a3, PE, W3), w2 = mesh(w3, t.a3, t.a2, P3, W2), w1 = mesh(w2, t.a2, t.a1, P2, W1);
    auto on = [](vec2 c, double a) { return translate(c.x, c.y, 0.f) * rotZ((float)std::fmod(a, (double)TAU)); };
    const mat4 E = on(t.e, e), T3 = on(t.a3, w3), T2 = on(t.a2, w2), T1 = on(t.a1, w1), A = on(t.anchor, th);
    at = {mat4::identity(), T1, T1, T2, T2, T3, T3, E, E, A, A, A};
    glow.assign(at.size(), 0.f);
    const float hit = std::exp(-f * 5.f);
    glow[7] = hit; glow[9] = hit * 0.8f; glow[5] = hit * 0.4f; glow[3] = hit * 0.25f;
}

Machine makeClock() {
    Machine m;
    m.title = "REGULATOR MOVEMENT";
    const Train& t = train();
    auto wheel = [&](int N, float mod, int arms, float bore, float hub, float z0, float z1) {
        const float r = N * mod * 0.5f, rim = r - 1.22f * mod - r * 0.085f - 0.02f;
        std::vector<Loop> h = crossings(arms, hub, rim, 0.075f + r * 0.035f);
        h.push_back(circle(bore, 28));
        Solid s;
        s.extrude(with(gearLoop(N, mod), h), z0, z1);
        return s;
    };
    auto arbor = [&](int N, float mod, float pz0, float pz1, float z0, float z1) {
        Solid s;
        if (N) s.extrude({gearLoop(N, mod)}, pz0, pz1);
        const float r = 0.045f;
        s.revolve({{0, z0}, {r * 0.5f, z0}, {r * 0.5f, z0 + 0.06f}, {r, z0 + 0.06f}, {r, z1 - 0.06f}, {r * 0.5f, z1 - 0.06f}, {r * 0.5f, z1}, {0, z1}}, 24);
        return s;
    };
    // the frame: a slender plate from arbor to arbor, a boss at each, behind; its bridge in front
    Solid plate;
    {
        const vec2 c[6] = {t.anchor, t.e, t.a3, t.a2, t.a1, {t.a1.x, t.a1.y - 2.05f}};
        for (int i = 0; i < 5; i++) plate.extrude({link(c[i], c[i + 1], 0.085f, 0.085f, 10)}, -0.62f, -0.55f);
        for (int i = 0; i < 6; i++) {
            Solid b = revolved({{0.05f, -0.66f}, {0.17f, -0.66f}, {0.17f, -0.5f}, {0.05f, -0.5f}}, 32);
            plate.append(b, translate(c[i].x, c[i].y, 0.f));
        }
    }
    part(m, add(m, plate), DARK, {0, 0, -1.05f}, 0.f);
    // the great wheel and its barrel
    part(m, add(m, wheel(W1, M1, 6, 0.09f, 0.62f, -0.4f, -0.3f)), BRASS, {0, 0, -0.7f}, 0.08f);
    {
        Solid s = arbor(0, 0, 0, 0, -0.66f, 0.62f);
        s.revolve({{0.05f, -0.28f}, {0.62f, -0.28f}, {0.62f, -0.2f}, {0.54f, -0.2f}, {0.54f, 0.34f}, {0.62f, 0.34f}, {0.62f, 0.42f}, {0.05f, 0.42f}}, 72);
        for (int i = 0; i < 9; i++) { // the cord's turns
            Loop w;
            for (int k = 0; k < 10; k++) w.push_back({0.55f + 0.028f * std::cos(TAU * k / 10), -0.165f + i * 0.0565f + 0.028f * std::sin(TAU * k / 10)});
            s.revolve(w, 72, 60.f, 0.6f);
        }
        part(m, add(m, s), COPPER, {0, 0, -0.35f}, 0.16f);
    }
    part(m, add(m, wheel(W2, M2, 5, 0.05f, 0.3f, -0.12f, -0.03f)), BRASS, {0, 0, 0.3f}, 0.26f);
    part(m, add(m, arbor(P2, M1, -0.42f, -0.28f, -0.66f, 0.4f)), STEEL, {0, 0, 0.05f}, 0.32f, false);
    part(m, add(m, wheel(W3, M3, 5, 0.05f, 0.24f, 0.14f, 0.22f)), BRASS, {0, 0, 1.15f}, 0.42f);
    part(m, add(m, arbor(P3, M2, -0.14f, -0.01f, -0.66f, 0.5f)), STEEL, {0, 0, 0.95f}, 0.48f, false);
    // the escape wheel: thirty slender teeth, their fronts undercut
    {
        Loop o;
        for (int i = 0; i < ESC; i++) {
            const float a = TAU * i / ESC, p = TAU / ESC, r0 = RE * 0.8f;
            // (turning clockwise: the tip leads, a little hooked)
            o.push_back(pol(r0, a + 0.16f * p));
            o.push_back(pol(RE, a));
            o.push_back(pol(RE, a + 0.035f * p));
            o.push_back(pol(r0 * 1.06f, a + 0.5f * p));
            o.push_back(pol(r0, a + 0.74f * p));
        }
        std::vector<Loop> h = crossings(5, 0.17f, RE * 0.68f, 0.06f);
        h.push_back(circle(0.045f, 24));
        Solid s;
        s.extrude(with(o, h), 0.4f, 0.46f);
        part(m, add(m, s), RED, {0, 0, 1.55f}, 0.56f);
        part(m, add(m, arbor(PE, M3, 0.12f, 0.25f, -0.66f, 0.62f)), STEEL, {0, 0, 1.4f}, 0.6f, false);
    }
    // the anchor: its two pallets are arcs about its own pivot (a deadbeat), 7 1/2 teeth apart
    {
        const float half = PI / ESC * 0.42f; // half a pallet, as the wheel sees it
        Loop o;
        auto arc = [&](float r, float a0, float a1, int n) { for (int i = 0; i <= n; i++) o.push_back(pol(r, lerpf(a0, a1, i / (float)n))); };
        const float D = PI / 180.f;
        const float R0 = RE - RE * half, R1 = RE + RE * half; // the pallets' inner and outer faces, about the pivot
        // counterclockwise: out by the right arm, back under it, over the hub, the left arm
        arc(R1, -45.f * D - 0.07f, -30.f * D, 8);
        arc(0.34f, -2.f * D, 182.f * D, 20);
        arc(R1, 210.f * D, 225.f * D + 0.015f, 8);
        arc(R0, 225.f * D + 0.07f, 214.f * D, 8);
        arc(0.2f, 206.f * D, 334.f * D, 14);
        arc(R0, -34.f * D, -45.f * D - 0.015f, 8);
        Solid s;
        s.extrude({o, circle(0.05f, 24)}, 0.37f, 0.49f);
        part(m, add(m, s), STEEL, {0, 0, 1.8f}, 0.68f);
        part(m, add(m, revolved(bar(0.05f, -0.66f, 0.95f), 24)), STEEL, {0, 0, 1.75f}, 0.72f, false);
        // the pendulum, in front of it all
        Solid p;
        const float L = 6.35f;
        p.extrude({{{-0.035f, -L}, {0.035f, -L}, {0.035f, 0.18f}, {-0.035f, 0.18f}}}, 0.76f, 0.8f);
        Solid bob = revolved({{0, 0.62f}, {0.3f, 0.64f}, {0.52f, 0.7f}, {0.6f, 0.76f}, {0.6f, 0.8f}, {0.52f, 0.86f}, {0.3f, 0.92f}, {0, 0.94f}}, 72);
        p.append(bob, translate(0, -L + 0.45f, 0));
        p.extrude({polygon(6, 0.1f, 0.f)}, 0.73f, 0.83f);
        part(m, add(m, p), COPPER, {0, 0, 2.0f}, 0.84f);
    }
    m.radius = 3.7f;
    m.z0 = -0.7f; m.z1 = 0.95f;
    m.pose = poseClock;
    m.rounds = {vec4(t.e.x, t.e.y, RE, 0), vec4(t.a3.x, t.a3.y, W3 * M3 * 0.5f, 0), vec4(t.a2.x, t.a2.y, W2 * M2 * 0.5f, 0), vec4(t.a1.x, t.a1.y, W1 * M1 * 0.5f, 0)};
    return m;
}

// =====================================================================================================
// A radial engine: seven cylinders, a master rod and its six articulated ones, on one crankpin.
// =====================================================================================================
constexpr int CYL = 7;
constexpr float CRANK = 0.27f, ROD = 1.02f, KNUCKLE = 0.13f;
float cylAngle(int i) { return PI / 2 - TAU * i / CYL; }

void poseRadial(double bars, std::vector<mat4>& at, std::vector<float>& glow) {
    // a turn a bar; four strokes: a cylinder fires every other turn, in the order 1 3 5 7 2 4 6
    const double turn = bars;
    const float th = -turns(turn) + PI / 2;
    const vec2 pin = pol(CRANK, th);
    at.assign(3 + CYL * 3 + 3, mat4::identity());
    glow.assign(at.size(), 0.f);
    at[1] = rotZ(th);                                     // the crankshaft, its pin on angle 0
    float master = 0.f;
    for (int i = 0; i < CYL; i++) {
        const float a = cylAngle(i);
        const vec2 ax{std::cos(a), std::sin(a)}, no{-ax.y, ax.x};
        vec2 from = pin;
        float L = ROD;
        if (i > 0) {
            const vec2 k = pol(KNUCKLE, master + a - cylAngle(0));
            from = {pin.x + k.x, pin.y + k.y};
            L = ROD - KNUCKLE;
        }
        const float side = from.x * no.x + from.y * no.y, along = from.x * ax.x + from.y * ax.y;
        const float rise = along + std::sqrt(std::max(0.f, L * L - side * side));
        const float lean = a + std::asin(clampf(-side / L, -1.f, 1.f));
        if (i == 0) master = lean;
        at[3 + i] = rotZ(a);
        at[3 + CYL + i] = rotZ(a) * translate(rise, 0, 0);
        at[3 + CYL * 2 + i] = translate(from.x, from.y, 0) * rotZ(lean);
        // its fire: at the top, then the push down
        const double ph = turn + (a - PI / 2) / TAU;      // 0 when the crank points up this cylinder
        const double n = std::floor(ph);
        const float f = (float)(ph - n);
        const bool power = (((long long)n + i) & 1) == 0; // (every other one round the crank: evenly apart)
        const float fire = power ? std::exp(-f * 5.5f) * smoothstepf(0.f, 0.02f, f) : 0.f;
        glow[3 + i] = fire;
        glow[3 + CYL + i] = fire;
        glow[3 + CYL * 2 + i] = fire * 0.35f;
    }
    at[3 + CYL * 3] = mat4::identity();
    at[3 + CYL * 3 + 1] = rotZ(th);
    at[3 + CYL * 3 + 2] = mat4::identity();
}

Machine makeRadial() {
    Machine m;
    m.title = "RADIAL ENGINE, 7 CYL.";
    const float A = 0.83f, bore = 0.255f; // the case's flats, the cylinders' bore
    // 0 the case: its front and rear walls, the posts between the bores
    {
        Solid s;
        const Loop hept = polygon(CYL, A, PI / 2);
        s.extrude(with(hept, {circle(0.5f, 72)}), 0.33f, 0.4f);
        s.extrude(with(hept, {circle(0.5f, 72)}), -0.4f, -0.33f);
        for (int i = 0; i < CYL; i++) {
            const float c = cylAngle(i) - PI / CYL, w = 0.315f; // (the post round the corner at c)
            const float rc = A / std::cos(PI / CYL);
            auto side = [&](float sg) { // along the flat of the cylinder at c + sg pi / 7, to its bore's wall
                const float a = c + sg * PI / CYL;
                const vec2 ax{std::cos(a), std::sin(a)}, no{-ax.y, ax.x};
                const float k = -sg * w;
                return std::pair<vec2, vec2>{{ax.x * A + no.x * k, ax.y * A + no.y * k}, {ax.x * (A - 0.13f) + no.x * k, ax.y * (A - 0.13f) + no.y * k}};
            };
            const auto l = side(-1.f), r = side(1.f);
            s.extrude({{l.second, l.first, pol(rc, c), r.first, r.second, pol(rc - 0.14f, c)}}, -0.33f, 0.33f);
        }
        part(m, add(m, s), DARK, {0, 0, 0}, 0.f);
    }
    // 1 the crankshaft: the pin on +X, webs and counterweights
    {
        Solid s;
        s.append(revolved(bar(0.075f, -0.15f, 0.15f), 32), translate(CRANK, 0, 0));
        Loop web;
        for (int i = 0; i <= 10; i++) web.push_back({CRANK + 0.12f * std::cos(-PI / 2 + PI * i / 10), 0.12f * std::sin(-PI / 2 + PI * i / 10)});
        web.push_back({0.05f, 0.14f});
        for (int i = 0; i <= 16; i++) web.push_back(pol(0.44f, PI * 0.62f + PI * 0.76f * i / 16));
        web.push_back({0.05f, -0.14f});
        s.extrude({web}, 0.15f, 0.24f);
        s.extrude({web}, -0.24f, -0.15f);
        s.revolve(bar(0.11f, 0.24f, 0.72f), 40);
        s.revolve(bar(0.11f, -0.72f, -0.24f), 40);
        part(m, add(m, s), STEEL, {0, 0, -1.6f}, 0.1f, false);
    }
    // 2 the rear cover
    part(m, add(m, revolved({{0.12f, -0.62f}, {0.34f, -0.62f}, {0.4f, -0.56f}, {0.4f, -0.46f}, {0.62f, -0.46f}, {0.62f, -0.4f}, {0.12f, -0.4f}}, 72)), DARK, {0, 0, -0.8f}, 0.05f);
    // cylinders: a finned barrel, its head and its two rocker boxes
    int cyl;
    {
        Solid s;
        Loop p{{bore, 0.72f}, {0.3f, 0.72f}, {0.3f, 0.835f}, {0.375f, 0.835f}, {0.375f, 0.875f}, {0.31f, 0.875f}};
        const int F = 6;
        for (int i = 0; i < F; i++) {
            const float y = 0.93f + i * 0.07f;
            p.push_back({0.31f, y}); p.push_back({0.375f, y}); p.push_back({0.375f, y + 0.02f}); p.push_back({0.31f, y + 0.02f});
        }
        p.push_back({0.31f, 1.36f}); p.push_back({0.4f, 1.36f}); p.push_back({0.4f, 1.4f});
        for (int i = 0; i < 4; i++) {
            const float y = 1.43f + i * 0.055f, r = 0.395f - i * 0.03f;
            p.push_back({r - 0.05f, y - 0.03f + 0.012f}); p.push_back({r - 0.05f, y}); p.push_back({r, y}); p.push_back({r, y + 0.02f});
        }
        p.push_back({0.22f, 1.63f}); p.push_back({0.2f, 1.68f}); p.push_back({0, 1.7f}); p.push_back({0, 1.5f});
        p.push_back({0.16f, 1.48f}); p.push_back({bore, 1.4f});
        Solid b;
        b.revolve(p, 56, 24.f, 0.75f);
        s.append(b, rotY(PI / 2)); // its axis on +X
        for (int k = -1; k <= 1; k += 2) {
            Solid box;
            box.extrude({link({-0.045f, 0}, {0.05f, 0}, 0.05f, 0.056f, 10)}, -0.08f, 0.13f);
            box.extrude({link({-0.03f, 0}, {0.035f, 0}, 0.035f, 0.04f, 8)}, 0.13f, 0.155f, 24.f, 0.7f);
            s.append(box, translate(1.625f, k * 0.14f, 0.02f) * rotZ(k * 0.45f));
            s.append(revolved(bar(0.025f, 0.f, 0.78f), 14), translate(0.86f, k * 0.15f, 0.42f) * rotY(PI / 2 + 0.0f) * rotX(k * 0.05f));
        }
        cyl = add(m, s);
    }
    int piston;
    {
        Solid s, b;
        const float r = bore - 0.006f;
        Loop p{{r * 0.82f, -0.17f}, {r, -0.17f}, {r, 0.06f}};
        for (int i = 0; i < 3; i++) {
            const float y = 0.06f + i * 0.045f;
            p.push_back({r - 0.022f, y}); p.push_back({r - 0.022f, y + 0.018f}); p.push_back({r, y + 0.018f});
            if (i < 2) p.push_back({r, y + 0.045f});
        }
        p.push_back({r, 0.19f}); p.push_back({r - 0.03f, 0.21f}); p.push_back({0, 0.23f}); p.push_back({0, 0.15f}); p.push_back({r * 0.82f, 0.13f});
        b.revolve(p, 48);
        s.append(b, rotY(PI / 2));
        piston = add(m, s);
    }
    int master, rod;
    auto rodOf = [&](float L, float big, bool isMaster) {
        Solid s;
        const float w0 = isMaster ? 0.06f : 0.038f, w1 = 0.04f;
        if (isMaster) {
            std::vector<Loop> h{circle(0.076f, 28)};
            for (int i = 1; i < CYL; i++) h.push_back(circle(0.026f, 14, pol(KNUCKLE, -TAU * i / CYL)));
            s.extrude(with(circle(big, 56), h), -0.05f, 0.05f);
            s.extrude({{{big * 0.985f, -w0}, {L - 0.075f, -w1}, {L - 0.075f, w1}, {big * 0.985f, w0}}}, -0.028f, 0.028f);
        } else {
            s.extrude({circle(big, 24), circle(0.025f, 14)}, 0.054f, 0.085f);
            s.extrude({{{big * 0.9f, -w0}, {L - 0.075f, -w1}, {L - 0.075f, w1}, {big * 0.9f, w0}}}, 0.054f, 0.085f);
        }
        s.extrude({circle(0.082f, 32, {L, 0}), circle(0.045f, 20, {L, 0})}, isMaster ? -0.07f : 0.03f, 0.1f);
        s.append(revolved(bar(0.044f, -0.2f, 0.2f), 20), translate(L, 0, 0));
        return s;
    };
    master = add(m, rodOf(ROD, 0.178f, true));
    rod = add(m, rodOf(ROD - KNUCKLE, 0.05f, false));
    for (int i = 0; i < CYL; i++) {
        const float a = cylAngle(i);
        part(m, cyl, STEEL, vec3(std::cos(a), std::sin(a), 0) * 1.15f, 0.42f + 0.06f * i);
    }
    for (int i = 0; i < CYL; i++) {
        const float a = cylAngle(i);
        part(m, piston, COPPER, vec3(std::cos(a), std::sin(a), 0) * 0.62f, 0.26f + 0.05f * i);
    }
    for (int i = 0; i < CYL; i++) {
        const float a = cylAngle(i);
        part(m, i ? rod : master, i ? BRASS : RED, vec3(std::cos(a), std::sin(a), 0) * (i ? 0.2f : 0.f), 0.18f + 0.04f * i, false);
    }
    // the front: the nose, the propeller's hub, the ring of bolts
    part(m, add(m, revolved({{0.12f, 0.4f}, {0.62f, 0.4f}, {0.62f, 0.47f}, {0.5f, 0.47f}, {0.3f, 0.6f}, {0.22f, 0.8f}, {0.22f, 0.92f}, {0.12f, 0.92f}}, 72)), DARK, {0, 0, 1.0f}, 0.82f);
    {
        Solid s;
        s.revolve({{0, 0.74f}, {0.1f, 0.74f}, {0.1f, 0.96f}, {0.2f, 0.96f}, {0.2f, 1.02f}, {0.1f, 1.02f}, {0.1f, 1.2f}, {0.07f, 1.23f}, {0, 1.23f}}, 48);
        part(m, add(m, s), BRASS, {0, 0, 1.7f}, 0.9f, false);
    }
    {
        Solid s;
        for (int i = 0; i < 14; i++) {
            Solid b;
            b.extrude({polygon(6, 0.024f, 0.f)}, 0.47f, 0.505f);
            s.append(b, translate(pol(0.565f, TAU * i / 14).x, pol(0.565f, TAU * i / 14).y, 0));
        }
        part(m, add(m, s), BRASS, {0, 0, 1.3f}, 0.95f, false);
    }
    m.radius = 1.76f;
    m.z0 = -0.72f; m.z1 = 1.23f;
    m.pose = poseRadial;
    m.circles = {{CRANK, 1}, {A, 0}, {1.7f, 1}};
    return m;
}

// =====================================================================================================
// An epicyclic gearbox: the ring held, the sun driving, three planets, their carrier turning slower.
// =====================================================================================================
constexpr int NS = 18, NP = 21, NR = 60;
constexpr float GM = 0.0365f;

void poseGearbox(double bars, std::vector<mat4>& at, std::vector<float>& glow) {
    // the carrier: a turn in twelve bars
    const double c = bars / 12.0;
    const float ca = -turns(c), sa = -turns(c * (NS + NR) / NS);
    const float orbit = GM * (NS + NP) * 0.5f;
    at = {mat4::identity(), mat4::identity(), rotZ(ca), rotZ(sa)};
    glow.assign(11, 0.f);
    const double b = bars * 4.0;
    for (int i = 0; i < 3; i++) {
        const float a = ca + TAU * i / 3;
        const vec2 p = pol(orbit, a);
        const float spin = -turns(c * (1.0 - (double)NR / NP)) + TAU * i / 3;
        at.push_back(translate(p.x, p.y, 0) * rotZ(spin));
        const double u = (b - i) / 3.0;
        glow[4 + i] = std::exp(-(float)(u - std::floor(u)) * 4.5f);
    }
    at.push_back(rotZ(ca));             // the pins
    at.push_back(mat4::identity());     // the front flange
    at.push_back(mat4::identity());     // its bolts
    at.push_back(rotZ(sa));             // the input shaft
}

Machine makeGearbox() {
    Machine m;
    m.title = "EPICYCLIC GEARBOX";
    const float rr = GM * NR * 0.5f, orbit = GM * (NS + NP) * 0.5f, out = rr + 0.2f;
    // 0 the ring gear, eight lugs for its bolts
    {
        Loop o;
        for (int i = 0; i < 8; i++) {
            const float a = TAU * i / 8;
            for (int k = 0; k <= 10; k++) o.push_back(pol(out, a + 0.13f + (TAU / 8 - 0.26f) * k / 10));
            const vec2 c = pol(out + 0.02f, a + TAU / 8);
            for (int k = 1; k < 10; k++) {
                const vec2 q = pol(0.105f, a + TAU / 8 - PI / 2 + PI * k / 10);
                o.push_back({c.x + q.x, c.y + q.y});
            }
        }
        std::vector<Loop> h = holesOn(8, out + 0.02f, 0.045f, 0.f, 20);
        h.push_back(gearLoop(NR, GM, true));
        Solid s;
        s.extrude(with(o, h), -0.2f, 0.2f);
        part(m, add(m, s), STEEL, {0, 0, 0}, 0.f);
    }
    // 1 the rear housing: a dish, its bearing, the output's collar
    part(m, add(m, revolved({{0.27f, -0.92f}, {0.4f, -0.92f}, {0.4f, -0.62f}, {0.62f, -0.5f}, {out - 0.02f, -0.42f}, {out - 0.02f, -0.2f}, {out - 0.12f, -0.2f},
                             {out - 0.12f, -0.34f}, {0.6f, -0.42f}, {0.36f, -0.52f}, {0.27f, -0.52f}}, 96)), DARK, {0, 0, -1.75f}, 0.1f);
    // 2 the carrier and the output shaft: three arms
    {
        Loop o;
        for (int i = 0; i < 3; i++) {
            const float a = TAU * i / 3;
            const vec2 c = pol(orbit, a);
            for (int k = 0; k <= 16; k++) {
                const vec2 q = pol(0.19f, a - PI * 0.62f + PI * 1.24f * k / 16);
                o.push_back({c.x + q.x, c.y + q.y});
            }
            for (int k = 1; k < 8; k++) o.push_back(pol(0.40f, a + PI / 3 - 0.45f + 0.9f * k / 8));
        }
        std::vector<Loop> h = holesOn(3, orbit, 0.075f, 0.f, 28);
        Solid s;
        s.extrude(with(o, h), -0.34f, -0.24f);
        s.revolve({{0, -1.35f}, {0.2f, -1.35f}, {0.22f, -1.33f}, {0.22f, -0.95f}, {0.25f, -0.95f}, {0.25f, -0.34f}, {0, -0.34f}}, 56);
        part(m, add(m, s), COPPER, {0, 0, -0.95f}, 0.22f, false);
    }
    // 3 the sun
    {
        Loop b = circle(0.13f, 36);
        Solid s;
        s.extrude({gearLoop(NS, GM), b}, -0.2f, 0.2f);
        part(m, add(m, s), RED, {0, 0, 0.55f}, 0.36f);
    }
    // 4..6 the planets
    {
        const float r = GM * NP * 0.5f;
        std::vector<Loop> h = holesOn(6, r * 0.56f, r * 0.13f, TAU / 12, 20);
        h.push_back(circle(0.075f, 28));
        Solid s;
        s.extrude(with(gearLoop(NP, GM), h), -0.2f, 0.2f);
        s.revolve({{0.076f, 0.2f}, {0.13f, 0.2f}, {0.13f, 0.225f}, {0.076f, 0.225f}}, 36);
        const int g = add(m, s);
        for (int i = 0; i < 3; i++) part(m, g, BRASS, {0, 0, 0.25f}, 0.44f + 0.09f * i);
    }
    // 7 their pins
    {
        Solid s, p = revolved(bar(0.072f, -0.37f, 0.27f), 24);
        for (int i = 0; i < 3; i++) s.append(p, translate(pol(orbit, TAU * i / 3).x, pol(orbit, TAU * i / 3).y, 0));
        part(m, add(m, s), STEEL, {0, 0, 1.0f}, 0.72f, false);
    }
    // 8 the front flange: an open ring, its rim and holes
    {
        Solid s;
        std::vector<Loop> h = holesOn(8, out + 0.02f, 0.045f, 0.f, 20);
        h.push_back(circle(rr - 0.06f, 96));
        Loop o;
        for (int i = 0; i < 8; i++) {
            const float a = TAU * i / 8;
            for (int k = 0; k <= 10; k++) o.push_back(pol(out, a + 0.13f + (TAU / 8 - 0.26f) * k / 10));
            const vec2 c = pol(out + 0.02f, a + TAU / 8);
            for (int k = 1; k < 10; k++) {
                const vec2 q = pol(0.105f, a + TAU / 8 - PI / 2 + PI * k / 10);
                o.push_back({c.x + q.x, c.y + q.y});
            }
        }
        s.extrude(with(o, h), 0.2f, 0.27f);
        part(m, add(m, s), DARK, {0, 0, 1.45f}, 0.8f);
    }
    // 9 its bolts
    {
        Solid s;
        for (int i = 0; i < 8; i++) {
            const vec2 c = pol(out + 0.02f, TAU * i / 8);
            Solid b;
            b.extrude({polygon(6, 0.066f, 0.2f)}, 0.27f, 0.33f);
            b.revolve(bar(0.036f, -0.24f, 0.27f), 16);
            s.append(b, translate(c.x, c.y, 0));
        }
        part(m, add(m, s), BRASS, {0, 0, 1.95f}, 0.9f, false);
    }
    // 10 the input shaft, keyed
    {
        Solid s;
        s.revolve({{0, -0.23f}, {0.125f, -0.23f}, {0.125f, 0.27f}, {0.19f, 0.27f}, {0.19f, 0.36f}, {0.14f, 0.36f}, {0.14f, 1.05f}, {0.12f, 1.07f}, {0, 1.07f}}, 48);
        s.extrude({link({0.f, -0.1f}, {0.f, 0.1f}, 0.03f, 0.03f, 8)}, 0.f, 0.04f);
        part(m, add(m, s), STEEL, {0, 0, 1.6f}, 0.6f, false);
    }
    m.radius = out + 0.125f;
    m.z0 = -1.35f; m.z1 = 1.07f;
    m.pose = poseGearbox;
    m.circles = {{rr, 1}, {orbit, 1}, {GM * NS * 0.5f, 1}, {out + 0.02f, 1}};
    return m;
}

// =====================================================================================================
// A turbofan: the fan, four compressor stages and their vanes, the burner, two turbine stages, in its casing.
// =====================================================================================================
void poseTurbine(double bars, std::vector<mat4>& at, std::vector<float>& glow) {
    const float a = -turns(bars / 4.0), f = -turns(bars / 8.0);
    const mat4 I = mat4::identity(), R = rotZ(a), F = rotZ(f);
    at = {F, F, F, R, R, R, R, R, I, I, I, R, R, I, I, I};
    glow.assign(at.size(), 0.f);
    const double b = bars * 2.0;
    glow[10] = 0.55f + 0.45f * std::exp(-(float)(b - std::floor(b)) * 3.f); // the burner
    glow[11] = glow[10] * 0.6f;
    glow[12] = glow[10] * 0.4f;
}

std::vector<vec3> foil(float r, float z, float chord, float thick, float camber, float stagger) {
    std::vector<vec3> p;
    const int n = 12;
    const float c = std::cos(stagger), s = std::sin(stagger);
    for (int i = 0; i < n; i++) {
        const float t = TAU * i / n, x = std::cos(t) * 0.5f, y = std::sin(t) * thick * (0.62f - 0.38f * std::cos(t)) + camber * (1.f - 4.f * x * x);
        const float u = x * chord, v = y * chord;
        p.push_back({r, u * c - v * s, z + u * s + v * c});
    }
    return p;
}

Machine makeTurbine() {
    Machine m;
    m.title = "TURBOFAN, 2 SHAFT";
    auto stage = [&](int blades, float hub, float tip, float z, float chord, float stag0, float stag1, float camber, float th) {
        Solid s;
        s.revolve({{0.09f, z - 0.035f}, {hub * 0.72f, z - 0.035f}, {hub * 0.8f, z - chord * 0.42f}, {hub, z - chord * 0.42f}, {hub, z + chord * 0.42f}, {hub * 0.8f, z + chord * 0.42f},
                   {hub * 0.72f, z + 0.035f}, {0.09f, z + 0.035f}}, 72);
        Solid b;
        const int S = 4;
        std::vector<std::vector<vec3>> sec;
        for (int k = 0; k < S; k++) {
            const float t = k / (S - 1.f);
            sec.push_back(foil(lerpf(hub * 0.995f, tip, t), z, chord * lerpf(1.f, 0.92f, t), th * lerpf(1.f, 0.6f, t), camber * lerpf(1.f, 0.5f, t), lerpf(stag0, stag1, t)));
        }
        b.loft(sec, {0, 6}, 0.8f);
        for (int i = 0; i < blades; i++) s.append(b, rotZ(TAU * i / blades));
        return s;
    };
    // (the front at +Z)
    part(m, add(m, revolved({{0, 1.95f}, {0.3f, 1.42f}, {0.32f, 1.28f}, {0, 1.28f}}, 64)), RED, {0, 0, 1.75f}, 0.62f, false);           // 0 the spinner
    part(m, add(m, stage(20, 0.32f, 1.13f, 1.2f, 0.3f, 1.25f, 0.62f, 0.07f, 0.09f)), BRASS, {0, 0, 1.25f}, 0.5f, false);                 // 1 the fan
    part(m, add(m, revolved(bar(0.06f, -1.75f, 1.35f), 28)), STEEL, {0, 0, 0}, 0.05f, false);                                             // 2 its shaft
    const float zc[4] = {0.66f, 0.4f, 0.16f, -0.06f};
    for (int i = 0; i < 4; i++)                                                                                                           // 3..6 the compressor
        part(m, add(m, stage(26 + i * 2, 0.36f + 0.035f * i, 0.62f - 0.03f * i, zc[i], 0.13f - 0.01f * i, 1.1f, 0.8f, 0.08f, 0.1f)), STEEL, {0, 0, 0.72f - 0.24f * i}, 0.32f - 0.05f * i, false);
    part(m, add(m, revolved({{0.075f, -1.25f}, {0.088f, -1.25f}, {0.088f, 0.75f}, {0.075f, 0.75f}}, 36)), STEEL, {0, 0, -0.1f}, 0.1f, false); // 7 the core's shaft
    {   // 8 the vanes, in their half rings
        Solid s;
        for (int i = 0; i < 4; i++) {
            const float z = zc[i] - 0.12f, r1 = 0.625f - 0.03f * i, r0 = 0.4f + 0.035f * i;
            Solid b;
            b.loft({foil(r0, z, 0.075f, 0.1f, 0.08f, -1.2f), foil(r1, z, 0.075f, 0.1f, 0.08f, -1.2f)}, {0, 6}, 0.6f);
            for (int k = 0; k < 30; k++) s.append(b, rotZ(TAU * k / 30));
            s.revolve(ring(r1, r1 + 0.03f, z - 0.05f, z + 0.05f), 80);
        }
        part(m, add(m, s), DARK, {0, 0, 0.36f}, 0.42f, false);
    }
    // 9 the core's casing
    part(m, add(m, revolved({{0.7f, 0.86f}, {0.74f, 0.82f}, {0.735f, 0.3f}, {0.68f, -0.2f}, {0.7f, -0.45f}, {0.7f, -0.85f}, {0.6f, -1.15f}, {0.62f, -1.5f}, {0.585f, -1.5f}, {0.565f, -1.15f},
                             {0.66f, -0.83f}, {0.66f, -0.45f}, {0.64f, -0.2f}, {0.69f, 0.3f}, {0.695f, 0.8f}}, 96)), STEEL, {0, 0, -0.45f}, 0.72f);
    {   // 10 the burner: two liners, twelve nozzles
        Solid s;
        s.revolve({{0.56f, -0.3f}, {0.6f, -0.36f}, {0.6f, -0.82f}, {0.585f, -0.82f}, {0.585f, -0.37f}, {0.55f, -0.32f}}, 80);
        s.revolve({{0.4f, -0.3f}, {0.41f, -0.32f}, {0.38f, -0.37f}, {0.38f, -0.82f}, {0.365f, -0.82f}, {0.365f, -0.36f}}, 80);
        for (int i = 0; i < 12; i++) {
            Solid n = revolved({{0, -0.42f}, {0.05f, -0.42f}, {0.035f, -0.3f}, {0.018f, -0.28f}, {0.018f, -0.22f}, {0, -0.22f}}, 18);
            const vec2 c = pol(0.482f, TAU * i / 12);
            s.append(n, translate(c.x, c.y, 0));
        }
        part(m, add(m, s), COPPER, {0, 0, -0.35f}, 0.24f);
    }
    part(m, add(m, stage(34, 0.4f, 0.565f, -0.95f, 0.12f, -1.0f, -0.8f, 0.1f, 0.12f)), RED, {0, 0, -0.6f}, 0.28f, false);                 // 11 the turbines
    part(m, add(m, stage(30, 0.36f, 0.555f, -1.2f, 0.13f, -1.0f, -0.75f, 0.1f, 0.12f)), COPPER, {0, 0, -0.95f}, 0.34f, false);            // 12
    // 13 the exhaust cone
    part(m, add(m, revolved({{0, -2.05f}, {0.05f, -2.03f}, {0.24f, -1.6f}, {0.34f, -1.36f}, {0.34f, -1.32f}, {0, -1.32f}}, 64)), DARK, {0, 0, -1.5f}, 0.8f);
    // 14 the nacelle
    {
        Loop p;
        auto rOut = [](float t) { return 1.2f + 0.14f * std::sin(PI * std::pow(t, 0.8f)) - 0.16f * t * t; };
        const int K = 18;
        for (int i = 0; i <= K; i++) { const float t = i / (float)K; p.push_back({rOut(t), 1.72f - 2.1f * t}); }   // outside, front to rear
        for (int i = K; i >= 0; i--) { const float t = i / (float)K; p.push_back({std::min(rOut(t) - 0.03f - 0.1f * std::sin(PI * t), 1.16f - 0.06f * t * t + 0.02f), 1.72f - 2.1f * t}); }
        p.push_back({1.175f, 1.75f});
        part(m, add(m, revolved(p, 112)), BLUE, {0, 0, 0.35f}, 0.88f);
    }
    // 15 the outlet vanes between the two
    {
        Solid s, b;
        b.loft({foil(0.72f, 0.62f, 0.2f, 0.08f, 0.04f, 1.45f), foil(1.15f, 0.62f, 0.2f, 0.08f, 0.04f, 1.45f)}, {0, 6}, 0.8f);
        for (int i = 0; i < 14; i++) s.append(b, rotZ(TAU * i / 14));
        part(m, add(m, s), DARK, {0, 0, 0.35f}, 0.78f, false);
    }
    m.radius = 1.34f;
    m.z0 = -2.05f; m.z1 = 1.95f;
    m.pose = poseTurbine;
    m.circles = {{1.13f, 1}, {0.32f, 0}, {1.34f, 0}};
    return m;
}

// =====================================================================================================
// A helical staircase round an open well: one step, its strings, balusters and rails, sixteen to a turn.
// =====================================================================================================
constexpr int STEPS = 40, AROUND = 16;
constexpr float RISE = 0.0975f, RI = 0.4f, RO = 1.f;

mat4 stepAt(float k) { return translate(0, 0, k * RISE) * rotZ(k * TAU / AROUND); }

void poseStair(double bars, std::vector<mat4>& at, std::vector<float>& glow) {
    static const std::vector<mat4> fixed = [] {
        std::vector<mat4> v;
        for (int i = 0; i < STEPS; i++) {
            v.push_back(stepAt(i - STEPS * 0.5f + 0.5f));
        }
        return v;
    }();
    at = fixed;
    glow.assign(at.size(), 0.f);
    // a light goes up the steps, a turn a bar
    const double p = bars * AROUND;
    for (size_t i = 0; i < at.size(); i++) {
        double d = (p - (double)i) / (2.0 * AROUND);
        d -= std::floor(d);
        const float w = (float)std::min(d, 1.0 - d) * 2.f; // (soft before and behind)
        glow[i] = std::exp(-w * w * 26.f);
    }
}

Machine makeStair() {
    Machine m;
    m.title = "HELICAL STAIR, OPEN WELL";
    Solid s;
    const float da = TAU / AROUND;
    {   // the tread, its nosing over the one below
        Loop t;
        const float a0 = -da * 0.62f, a1 = da * 0.5f;
        for (int i = 0; i <= 6; i++) t.push_back(pol(RO - 0.03f, lerpf(a0, a1, i / 6.f)));
        for (int i = 0; i <= 4; i++) t.push_back(pol(RI + 0.03f, lerpf(a1, a0, i / 4.f)));
        s.extrude({t}, -0.012f, 0.016f, 24.f, 1.1f);
        Loop r; // the riser under its front
        const float ar = -da * 0.5f;
        const vec2 u = pol(1.f, ar), n{-u.y, u.x};
        for (vec2 q : {vec2{RI + 0.03f, 0.f}, vec2{RO - 0.03f, 0.f}, vec2{RO - 0.03f, 0.014f}, vec2{RI + 0.03f, 0.014f}}) r.push_back({u.x * q.x + n.x * q.y, u.y * q.x + n.y * q.y});
        s.extrude({r}, -RISE + 0.016f, -0.012f, 24.f, 0.7f);
    }
    auto band = [&](float r0, float r1, float z0, float z1, float w) { // a string: a rectangle along the helix, one step of it
        std::vector<std::vector<vec3>> sec;
        const int K = 6;
        for (int k = 0; k <= K; k++) {
            const float t = k / (float)K - 0.5f, a = t * da, z = t * RISE;
            auto P = [&](float r, float h) { return vec3(r * std::cos(a), r * std::sin(a), z + h); };
            // (counterclockwise seen from where it goes)
            sec.push_back({P(r1, z0), P(r0, z0), P(r0, z1), P(r1, z1)});
        }
        s.loft(sec, {0, 1, 2, 3}, w, false);
    };
    band(RO - 0.03f, RO, -0.13f, 0.05f, 1.2f);
    band(RI, RI + 0.03f, -0.13f, 0.05f, 1.2f);
    const float H = 0.42f;
    for (int e = 0; e < 2; e++) {
        const float r = e ? RI + 0.015f : RO - 0.015f;
        std::vector<vec3> p;
        for (int k = 0; k <= 6; k++) {
            const float t = k / 6.f - 0.5f;
            p.push_back({r * std::cos(t * da), r * std::sin(t * da), t * RISE + H});
        }
        s.tube(p, 0.02f, 10, 1.2f, false);
        const int B = e ? 1 : 2;
        for (int k = 0; k < B; k++) {
            const float t = (k + 0.5f) / B - 0.5f;
            const vec2 c = pol(r, t * da);
            s.append(revolved(bar(0.0075f, 0.05f + t * RISE, H - 0.015f + t * RISE), 8), translate(c.x, c.y, 0));
        }
    }
    const int g = add(m, s);
    for (int i = 0; i < STEPS; i++) {
        part(m, g, BLUE, vec3(0, 0, (i - STEPS * 0.5f) * 0.07f), 0.04f + 0.9f * i / STEPS);
    }
    m.radius = 1.02f;
    m.z0 = -STEPS * RISE * 0.5f - 0.1f; m.z1 = STEPS * RISE * 0.5f + H;
    m.pose = poseStair;
    m.circles = {{RO, 0}, {RI, 0}, {0.7f, 1}};
    return m;
}
} // namespace

Machine makeMachine(int s) {
    switch (s) {
    case CLOCK: return makeClock();
    case RADIAL: return makeRadial();
    case GEARBOX: return makeGearbox();
    case TURBINE: return makeTurbine();
    default: return makeStair();
    }
}

} // namespace blueprint
