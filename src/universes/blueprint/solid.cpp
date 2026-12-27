// BLUEPRINT's solids (see solid.hpp).
#include "universes/blueprint/solid.hpp"

#include <algorithm>
#include <cmath>

namespace blueprint {

namespace {
vec3 V3(vec2 p, float z) { return {p.x, p.y, z}; }
float area(const Loop& l) {
    float a = 0.f;
    for (size_t i = 0; i < l.size(); i++) {
        const vec2 p = l[i], q = l[(i + 1) % l.size()];
        a += p.x * q.y - q.x * p.y;
    }
    return a * 0.5f;
}
float cross2(vec2 a, vec2 b, vec2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

// A profile with holes in triangles: the holes joined to the outline by bridges, then ears cut off.
std::vector<vec2> triangulate(const std::vector<Loop>& loops) {
    Loop poly = loops[0];
    std::vector<Loop> holes(loops.begin() + 1, loops.end());
    auto maxX = [](const Loop& l) {
        size_t k = 0;
        for (size_t i = 1; i < l.size(); i++)
            if (l[i].x > l[k].x) k = i;
        return k;
    };
    std::sort(holes.begin(), holes.end(), [&](const Loop& a, const Loop& b) { return a[maxX(a)].x > b[maxX(b)].x; });
    for (const Loop& h : holes) {
        const size_t hk = maxX(h);
        const vec2 M = h[hk];
        // the outline's nearest point it sees: no edge between
        size_t best = 0;
        float bd = 1e30f;
        for (size_t i = 0; i < poly.size(); i++) {
            const vec2 P = poly[i];
            const float d = (P.x - M.x) * (P.x - M.x) + (P.y - M.y) * (P.y - M.y);
            if (d >= bd || P.x < M.x - 1e-6f) continue;
            // (the bridge must leave inside the corner there)
            const vec2 A = poly[(i + poly.size() - 1) % poly.size()], B = poly[(i + 1) % poly.size()];
            const bool convex = cross2(A, P, B) >= 0.f;
            const bool in = convex ? (cross2(A, P, M) > 0.f && cross2(P, B, M) > 0.f) : !(cross2(A, P, M) <= 0.f && cross2(P, B, M) <= 0.f);
            if (!in) continue;
            bool clear = true;
            for (size_t j = 0; j < poly.size() && clear; j++) {
                const vec2 a = poly[j], b = poly[(j + 1) % poly.size()];
                auto same = [](vec2 u, vec2 v) { return std::fabs(u.x - v.x) + std::fabs(u.y - v.y) < 1e-7f; };
                if (same(a, P) || same(b, P)) continue;
                if (cross2(a, b, M) * cross2(a, b, P) < 0.f && cross2(M, P, a) * cross2(M, P, b) < 0.f) clear = false;
            }
            if (clear) { bd = d; best = i; }
        }
        Loop out(poly.begin(), poly.begin() + best + 1);
        for (size_t i = 0; i <= h.size(); i++) out.push_back(h[(hk + i) % h.size()]);
        out.insert(out.end(), poly.begin() + best, poly.end());
        poly = std::move(out);
    }
    std::vector<vec2> tri;
    std::vector<int> id(poly.size());
    for (size_t i = 0; i < id.size(); i++) id[i] = (int)i;
    size_t at = 0, misses = 0;
    while (id.size() > 3 && misses <= id.size()) {
        const size_t n = id.size();
        at %= n;
        const vec2 a = poly[id[(at + n - 1) % n]], b = poly[id[at]], c = poly[id[(at + 1) % n]];
        bool ear = cross2(a, b, c) > 1e-12f;
        for (size_t j = 0; j < n && ear; j++) {
            const vec2 p = poly[id[j]];
            auto same = [](vec2 u, vec2 v) { return u.x == v.x && u.y == v.y; };
            if (same(p, a) || same(p, b) || same(p, c)) continue;
            if (cross2(a, b, p) >= 0.f && cross2(b, c, p) >= 0.f && cross2(c, a, p) >= 0.f) ear = false;
        }
        const bool flat = std::fabs(cross2(a, b, c)) <= 1e-12f;
        if (ear || flat) {
            if (ear) { tri.push_back(a); tri.push_back(b); tri.push_back(c); }
            id.erase(id.begin() + at);
            misses = 0;
            at += 1; // (go round: fewer slivers)
        } else {
            at++;
            misses++;
        }
    }
    if (id.size() == 3)
        for (int k : id) tri.push_back(poly[k]);
    return tri;
}
} // namespace

mat4 translate(float x, float y, float z) {
    mat4 m = mat4::identity();
    m.at(0, 3) = x; m.at(1, 3) = y; m.at(2, 3) = z;
    return m;
}
mat4 scale(float s) {
    mat4 m = mat4::identity();
    m.at(0, 0) = m.at(1, 1) = m.at(2, 2) = s;
    return m;
}
mat4 rotX(float a) {
    mat4 m = mat4::identity();
    const float c = std::cos(a), s = std::sin(a);
    m.at(1, 1) = c; m.at(1, 2) = -s; m.at(2, 1) = s; m.at(2, 2) = c;
    return m;
}
mat4 rotY(float a) {
    mat4 m = mat4::identity();
    const float c = std::cos(a), s = std::sin(a);
    m.at(0, 0) = c; m.at(0, 2) = s; m.at(2, 0) = -s; m.at(2, 2) = c;
    return m;
}
mat4 rotZ(float a) {
    mat4 m = mat4::identity();
    const float c = std::cos(a), s = std::sin(a);
    m.at(0, 0) = c; m.at(0, 1) = -s; m.at(1, 0) = s; m.at(1, 1) = c;
    return m;
}

// ---- Outlines

Loop circle(float r, int n, vec2 c, float a0) {
    Loop l;
    for (int i = 0; i < n; i++) l.push_back({c.x + r * std::cos(a0 + TAU * i / n), c.y + r * std::sin(a0 + TAU * i / n)});
    return l;
}

Loop gearLoop(int N, float m, bool inner) {
    const float r = m * N * 0.5f, al = 20.f * PI / 180.f, rb = r * std::cos(al);
    const float ra = r + m * (inner ? 1.22f : 0.97f), rd = r - m * (inner ? 0.95f : 1.22f);
    auto inv = [](float a) { return std::tan(a) - a; };
    const float play = inner ? 0.02f : -0.02f; // (a hair of play, of the tooth's own thickness)
    auto half = [&](float rho) {
        const float c = std::min(1.f, rb / rho);
        return PI / (2 * N) * (1.f + play) + inv(al) - inv(std::acos(c));
    };
    Loop l;
    const int F = 5;
    const float r0 = std::max(rd, rb);
    for (int i = 0; i < N; i++) {
        const float t = TAU * i / N;
        std::vector<vec2> side; // radius, half angle: from the root to the tip
        if (rd < rb) side.push_back({rd, half(rb) + 0.1f * PI / N});
        for (int k = 0; k <= F; k++) {
            const float rho = r0 + (ra - r0) * k / F;
            side.push_back({rho, std::max(half(rho), 0.04f / N)});
        }
        auto put = [&](vec2 s, float sg) { l.push_back({s.x * std::cos(t + sg * s.y), s.x * std::sin(t + sg * s.y)}); };
        for (const vec2& s : side) put(s, -1.f);
        for (auto s = side.rbegin(); s != side.rend(); ++s) put(*s, 1.f);
    }
    return l;
}

std::vector<Loop> crossings(int n, float r0, float r1, float arm) {
    std::vector<Loop> out;
    const float hw = arm * 0.5f;
    for (int i = 0; i < n; i++) {
        const float c = TAU * (i + 0.5f) / n, h = PI / n;
        const float a0 = h - std::asin(std::min(0.99f, hw / r0)), a1 = h - std::asin(std::min(0.99f, hw / r1));
        Loop l;
        auto P = [&](float r, float a) { return vec2{r * std::cos(c + a), r * std::sin(c + a)}; };
        const int K = 16;
        for (int k = 0; k <= K; k++) l.push_back(P(r1, lerpf(-a1, a1, k / (float)K)));
        for (int k = 0; k <= 8; k++) l.push_back(P(r0, lerpf(a0, -a0, k / 8.f)));
        // round its corners
        const float rad = std::min((r1 - r0) * 0.18f, arm * 1.2f);
        Loop o;
        for (size_t k = 0; k < l.size(); k++) {
            const vec2 a = l[(k + l.size() - 1) % l.size()], b = l[k], d = l[(k + 1) % l.size()];
            const vec2 u{a.x - b.x, a.y - b.y}, v{d.x - b.x, d.y - b.y};
            const float lu = std::sqrt(u.x * u.x + u.y * u.y), lv = std::sqrt(v.x * v.x + v.y * v.y);
            const float cs = (u.x * v.x + u.y * v.y) / std::max(1e-9f, lu * lv);
            if (cs < -0.8f) { o.push_back(b); continue; }
            const float ru = std::min(rad, lu * 0.9f), rv = std::min(rad, lv * 0.9f);
            const vec2 p0{b.x + u.x / lu * ru, b.y + u.y / lu * ru}, p1{b.x + v.x / lv * rv, b.y + v.y / lv * rv};
            for (int q = 0; q <= 5; q++) {
                const float t = q / 5.f, w0 = (1 - t) * (1 - t), w1 = 2 * t * (1 - t), w2 = t * t;
                o.push_back({p0.x * w0 + b.x * w1 + p1.x * w2, p0.y * w0 + b.y * w1 + p1.y * w2});
            }
        }
        out.push_back(o);
    }
    return out;
}

Loop link(vec2 a, vec2 b, float ra, float rb, int n) {
    const float dx = b.x - a.x, dy = b.y - a.y, L = std::sqrt(dx * dx + dy * dy), t = std::atan2(dy, dx);
    const float k = std::acos(clampf((ra - rb) / std::max(L, 1e-6f), -1.f, 1.f)); // where the common tangents touch
    Loop l;
    for (int i = 0; i <= n; i++) {
        const float w = t + lerpf(-k, k, i / (float)n);
        l.push_back({b.x + rb * std::cos(w), b.y + rb * std::sin(w)});
    }
    for (int i = 0; i <= n; i++) {
        const float w = t + lerpf(k, TAU - k, i / (float)n);
        l.push_back({a.x + ra * std::cos(w), a.y + ra * std::sin(w)});
    }
    return l;
}

Loop polygon(int n, float apothem, float a0) {
    Loop l;
    for (int i = 0; i < n; i++) {
        const float t = a0 + TAU * (i + 0.5f) / n, r = apothem / std::cos(PI / n);
        l.push_back({r * std::cos(t), r * std::sin(t)});
    }
    return l;
}

// ---- Solids

void Solid::face(const vec3& a, const vec3& b, const vec3& c, const vec3& na, const vec3& nb, const vec3& nc) {
    tri.push_back({{a.x, a.y, a.z}, {na.x, na.y, na.z}});
    tri.push_back({{b.x, b.y, b.z}, {nb.x, nb.y, nb.z}});
    tri.push_back({{c.x, c.y, c.z}, {nc.x, nc.y, nc.z}});
}
void Solid::quad(const vec3& a, const vec3& b, const vec3& c, const vec3& d, const vec3& na, const vec3& nb, const vec3& nc, const vec3& nd) {
    face(a, b, c, na, nb, nc);
    face(a, c, d, na, nc, nd);
}

void Solid::chain(const std::vector<vec3>& p, const std::vector<vec3>& n0, const std::vector<vec3>& n1, float start, float dur, float weight, bool smooth) {
    float total = 0.f;
    for (size_t i = 1; i < p.size(); i++) total += length(p[i] - p[i - 1]);
    if (total < 1e-7f) return;
    // (each chain a little later than the last, over and over: several pens, none in step)
    // (but a smooth surface's outline all at once: it is one line, whichever facets it lies on)
    const float shift = smooth && p.size() == 2 ? 0.1f : std::fmod(chains++ * 0.381966f, 1.f) * 0.3f;
    float run = 0.f;
    for (size_t i = 1; i < p.size(); i++) {
        const float L = length(p[i] - p[i - 1]);
        if (L < 1e-7f) continue;
        const vec3 &a = p[i - 1], &b = p[i], &u = n0[std::min(i - 1, n0.size() - 1)], &v = n1[std::min(i - 1, n1.size() - 1)];
        edges.push_back({{a.x, a.y, a.z}, {b.x, b.y, b.z}, {u.x, u.y, u.z}, {v.x, v.y, v.z}, run / total, (run + L) / total,
                         start + shift * (1.f - start) * 0.8f, dur, run, weight, smooth ? 1.f : 0.f});
        run += L;
    }
}

void Solid::append(const Solid& o, const mat4& m) {
    auto P = [&](const float* p) { const vec4 q = m * vec4(p[0], p[1], p[2], 1.f); return vec3(q.x, q.y, q.z); };
    auto N = [&](const float* p) { const vec4 q = m * vec4(p[0], p[1], p[2], 0.f); return normalize(vec3(q.x, q.y, q.z)); };
    for (const Vert& v : o.tri) {
        const vec3 p = P(v.p), n = N(v.n);
        tri.push_back({{p.x, p.y, p.z}, {n.x, n.y, n.z}});
    }
    for (Edge e : o.edges) {
        const vec3 a = P(e.a), b = P(e.b), u = N(e.n0), v = N(e.n1);
        float* to[4] = {e.a, e.b, e.n0, e.n1};
        const vec3* from[4] = {&a, &b, &u, &v};
        for (int k = 0; k < 4; k++) { to[k][0] = from[k]->x; to[k][1] = from[k]->y; to[k][2] = from[k]->z; }
        edges.push_back(e);
    }
    chains += o.chains;
}

void Solid::extrude(const std::vector<Loop>& in, float z0, float z1, float sharp, float weight) {
    std::vector<Loop> loops = in;
    for (size_t k = 0; k < loops.size(); k++)
        if ((area(loops[k]) > 0.f) != (k == 0)) std::reverse(loops[k].begin(), loops[k].end());
    const std::vector<vec2> t = triangulate(loops);
    const vec3 up(0, 0, 1), dn(0, 0, -1);
    for (size_t i = 0; i + 2 < t.size(); i += 3) {
        face(V3(t[i], z1), V3(t[i + 1], z1), V3(t[i + 2], z1), up, up, up);
        face(V3(t[i + 2], z0), V3(t[i + 1], z0), V3(t[i], z0), dn, dn, dn);
    }
    const float cs = std::cos(sharp * PI / 180.f);
    for (const Loop& l : loops) {
        const size_t n = l.size();
        std::vector<vec3> fn(n);
        for (size_t i = 0; i < n; i++) {
            const vec2 a = l[i], b = l[(i + 1) % n];
            fn[i] = normalize(vec3(b.y - a.y, a.x - b.x, 0.f));
        }
        std::vector<vec3> c0, c1;
        for (size_t i = 0; i < n; i++) {
            const vec2 a = l[i], b = l[(i + 1) % n];
            const vec3 &pn = fn[(i + n - 1) % n], &nn = fn[(i + 1) % n];
            const vec3 na = dot(pn, fn[i]) > cs ? normalize(pn + fn[i]) : fn[i], nb = dot(nn, fn[i]) > cs ? normalize(nn + fn[i]) : fn[i];
            quad(V3(a, z0), V3(b, z0), V3(b, z1), V3(a, z1), na, nb, nb, na);
            c0.push_back(V3(a, z0));
            c1.push_back(V3(a, z1));
            const bool edge = dot(pn, fn[i]) <= cs;
            chain({V3(a, z1), V3(a, z0)}, {pn}, {fn[i]}, 0.42f, 0.26f, weight, !edge);
        }
        c0.push_back(c0[0]);
        c1.push_back(c1[0]);
        chain(c1, fn, std::vector<vec3>(n, up), 0.f, 0.62f, weight, false);
        chain(c0, fn, std::vector<vec3>(n, dn), 0.4f, 0.5f, weight, false);
    }
}

void Solid::revolve(const Loop& in, int n, float sharp, float weight) {
    Loop prof = in;
    if (area(prof) < 0.f) std::reverse(prof.begin(), prof.end());
    const size_t m = prof.size();
    const float cs = std::cos(sharp * PI / 180.f);
    std::vector<vec2> fn(m);
    std::vector<char> live(m, 1);
    for (size_t i = 0; i < m; i++) {
        const vec2 a = prof[i], b = prof[(i + 1) % m];
        const vec3 k = normalize(vec3(b.y - a.y, a.x - b.x, 0.f));
        fn[i] = {k.x, k.y};
        live[i] = !(a.x < 1e-6f && b.x < 1e-6f);
    }
    auto at = [&](vec2 p, float t) { return vec3(p.x * std::cos(t), p.x * std::sin(t), p.y); };
    auto nat = [&](vec2 q, float t) { return normalize(vec3(q.x * std::cos(t), q.x * std::sin(t), q.y)); };
    for (size_t i = 0; i < m; i++) {
        if (!live[i]) continue;
        const size_t ip = (i + m - 1) % m, ix = (i + 1) % m;
        const vec2 a = prof[i], b = prof[ix];
        auto mix = [&](size_t o) {
            const float d = fn[o].x * fn[i].x + fn[o].y * fn[i].y;
            return live[o] && d > cs ? vec2{fn[o].x + fn[i].x, fn[o].y + fn[i].y} : fn[i];
        };
        const vec2 na = mix(ip), nb = mix(ix);
        for (int k = 0; k < n; k++) {
            const float t0 = TAU * k / n, t1 = TAU * (k + 1) / n;
            if (a.x < 1e-6f) face(at(a, t0), at(b, t1), at(b, t0), nat(na, t0), nat(nb, t1), nat(nb, t0));
            else if (b.x < 1e-6f) face(at(a, t0), at(a, t1), at(b, t0), nat(na, t0), nat(na, t1), nat(nb, t0));
            else quad(at(a, t0), at(a, t1), at(b, t1), at(b, t0), nat(na, t0), nat(na, t1), nat(nb, t1), nat(nb, t0));
            // the generator: an outline only (flat rings have none)
            if (std::fabs(fn[i].x) > 0.02f) chain({at(a, t0), at(b, t0)}, {nat(fn[i], t0 - PI / n)}, {nat(fn[i], t0 + PI / n)}, 0.35f, 0.3f, weight, true);
        }
        if (a.x > 1e-6f && live[ip]) {
            std::vector<vec3> p, u, v;
            for (int k = 0; k <= n; k++) p.push_back(at(a, TAU * k / n));
            for (int k = 0; k < n; k++) { u.push_back(nat(fn[ip], TAU * (k + 0.5f) / n)); v.push_back(nat(fn[i], TAU * (k + 0.5f) / n)); }
            chain(p, u, v, 0.05f, 0.6f, weight, fn[ip].x * fn[i].x + fn[ip].y * fn[i].y > cs);
        }
    }
}

void Solid::loft(const std::vector<std::vector<vec3>>& sec, const std::vector<int>& corners, float weight, bool ends) {
    const int n = (int)sec[0].size(), S = (int)sec.size();
    auto FN = [&](int s, int i) {
        const vec3 &a = sec[s][i], &b = sec[s][(i + 1) % n], &d = sec[s + 1][i];
        return normalize(cross(b - a, d - a));
    };
    std::vector<char> isC(n, 0);
    for (int c : corners) isC[c] = 1;
    for (int s = 0; s + 1 < S; s++)
        for (int i = 0; i < n; i++) {
            const int j = (i + 1) % n;
            const vec3 f = FN(s, i), p = FN(s, (i + n - 1) % n), x = FN(s, j);
            const vec3 na = isC[i] ? f : normalize(f + p), nb = isC[j] ? f : normalize(f + x);
            quad(sec[s][i], sec[s][j], sec[s + 1][j], sec[s + 1][i], na, nb, nb, na);
            if (!isC[i]) chain({sec[s][i], sec[s + 1][i]}, {p}, {f}, 0.3f, 0.4f, weight, true);
        }
    for (int c : corners) {
        std::vector<vec3> p;
        for (int s = 0; s < S; s++) p.push_back(sec[s][c]);
        chain(p, {FN(0, (c + n - 1) % n)}, {FN(0, c)}, 0.1f, 0.5f, weight, false);
    }
    // its ends: a fan, the sections convex enough
    for (int e = 0; e < 2; e++) {
        const std::vector<vec3>& q = sec[e ? S - 1 : 0];
        vec3 c(0, 0, 0), nn = FN(e ? S - 2 : 0, 0);
        for (const vec3& v : q) c += v;
        c = c / (float)n;
        nn = normalize(cross(q[n / 3] - q[0], q[2 * n / 3] - q[0]));
        if (dot(nn, c - (e ? sec[0][0] : sec[S - 1][0])) < 0.f) nn = nn * -1.f;
        std::vector<vec3> loop = q;
        loop.push_back(q[0]);
        for (int i = 0; i < n; i++) {
            const vec3 &a = q[i], &b = q[(i + 1) % n];
            if (e) face(c, a, b, nn, nn, nn);
            else face(c, b, a, nn, nn, nn);
        }
        if (!ends) continue;
        std::vector<vec3> fs;
        for (int i = 0; i < n; i++) fs.push_back(FN(e ? S - 2 : 0, i));
        chain(loop, fs, std::vector<vec3>(n, nn), e ? 0.35f : 0.f, 0.5f, weight, false);
    }
}

void Solid::tube(const std::vector<vec3>& path, float r, int n, float weight, bool ends) {
    const size_t m = path.size();
    std::vector<std::vector<vec3>> pt(m), nr(m);
    for (size_t i = 0; i < m; i++) {
        const vec3 t = normalize(path[std::min(i + 1, m - 1)] - path[i ? i - 1 : 0]);
        const vec3 s = normalize(cross(t, std::fabs(t.z) > 0.95f ? vec3(1, 0, 0) : vec3(0, 0, 1))), u = cross(s, t);
        for (int k = 0; k < n; k++) {
            const vec3 d = s * std::cos(TAU * k / n) + u * std::sin(TAU * k / n);
            nr[i].push_back(d);
            pt[i].push_back(path[i] + d * r);
        }
    }
    // (counterclockwise seen from the end of the path: s, u, -t)
    for (size_t i = 0; i + 1 < m; i++)
        for (int k = 0; k < n; k++) {
            const int j = (k + 1) % n;
            quad(pt[i][j], pt[i][k], pt[i + 1][k], pt[i + 1][j], nr[i][j], nr[i][k], nr[i + 1][k], nr[i + 1][j]);
        }
    for (int k = 0; k < n; k++) {
        std::vector<vec3> p, u, v;
        for (size_t i = 0; i < m; i++) p.push_back(pt[i][k]);
        for (size_t i = 0; i + 1 < m; i++) {
            u.push_back(normalize(nr[i][(k + n - 1) % n] + nr[i][k]));
            v.push_back(normalize(nr[i][k] + nr[i][(k + 1) % n]));
        }
        chain(p, u, v, 0.05f, 0.7f, weight, true);
    }
    for (int e = 0; e < 2; e++) {
        const size_t i = e ? m - 1 : 0;
        const vec3 t = normalize(path[i] - path[e ? m - 2 : 1]);
        std::vector<vec3> loop = pt[i];
        loop.push_back(pt[i][0]);
        for (int k = 0; k < n; k++) {
            const int j = (k + 1) % n;
            if (e) face(path[i], pt[i][j], pt[i][k], t, t, t);
            else face(path[i], pt[i][k], pt[i][j], t, t, t);
        }
        if (ends) chain(loop, nr[i], std::vector<vec3>(n, t), 0.f, 0.4f, weight, false);
    }
}

void Solid::box(vec3 a, vec3 b) {
    extrude({{{a.x, a.y}, {b.x, a.y}, {b.x, b.y}, {a.x, b.y}}}, a.z, b.z);
}

} // namespace blueprint
