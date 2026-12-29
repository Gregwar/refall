// SWISS POSTER's country and its railway: see landscape.hpp.
#include "worlds/swiss/landscape.hpp"

#include <algorithm>
#include <cmath>

namespace swiss {

namespace {

constexpr float GX0 = -132.f, GX1 = 132.f, GZ0 = -92.f, GZ1 = 128.f, CELL = 1.1f;
constexpr int GW = (int)((GX1 - GX0) / CELL) + 1, GH = (int)((GZ1 - GZ0) / CELL) + 1;
const vec3 HILL(-42.f, 0.f, -18.f);
constexpr float HX_R0 = 22.f, HX_R1 = 11.f, HX_Y0 = 13.8f, HX_Y1 = 25.8f, HX_TURNS = 1.75f; // the spiral

float ss(float a, float b, float x) { return smoothstepf(a, b, x); }
float smax(float a, float b, float k) { const float h = std::max(k - std::fabs(a - b), 0.f) / k; return std::max(a, b) + h * h * k * 0.25f; }

float shoreN(float x) { return 20.f + 2.2f * std::sin(x * 0.055f + 1.f) + 1.1f * std::sin(x * 0.13f + 2.f); }
float shoreS(float x) { return 84.f + 5.f * std::sin(x * 0.04f) + 2.f * std::sin(x * 0.11f + 1.f); }
float gorgeX(float z) { return 40.f + 3.2f * std::sin(z * 0.06f + 0.5f); }
constexpr float GORGE_HEAD = -74.f;

// The lie of the land, before the line is cut into it.
float lie(float x, float z) {
    // how far inland, from the lake's nearest shore
    const float tn = shoreN(x) - z, ts = z - shoreS(x), te = std::fabs(x) - 116.f - 3.f * std::sin(z * 0.08f);
    const float t = std::max(std::max(tn, ts), te);
    if (t < 0.f) return std::max(-2.5f, t * 0.45f);
    const float bank = 2.f * ss(0.f, 4.f, t);
    // the north side: a flat shore, a hillside of meadows, a shelf, then the mountains' feet
    float n = bank + 11.4f * ss(11.f, 33.f, tn) + 1.f * ss(40.f, 60.f, tn) + 17.f * ss(62.f, 82.f, tn) + 10.f * ss(84.f, 112.f, tn);
    n += (0.9f * std::sin(x * 0.11f + z * 0.05f) + 0.7f * std::sin(x * 0.07f - z * 0.13f + 2.f)) * ss(8.f, 24.f, tn);
    const float s = bank + 9.f * ss(3.f, 45.f, ts) + 1.2f * std::sin(x * 0.09f + 1.f) * ss(2.f, 14.f, ts);
    const float e = bank + 14.f * ss(2.f, 26.f, te);
    float y = tn > 0.f ? n : ts > 0.f ? s : e;
    if (tn > 0.f && te > -20.f) y = smax(y, e + 2.f, 4.f);
    // the spiral hill
    const float r = std::hypot(x - HILL.x, z - HILL.z);
    const float slope = (HX_Y1 - HX_Y0) / (HX_R0 - HX_R1);
    const float cone = r < HX_R1 - 1.f ? HX_Y1 + 1.1f * ss(0.f, 1.f, (HX_R1 - 1.f - r) / 7.f) * 3.2f : HX_Y1 - (r - HX_R1) * slope;
    if (tn > -2.f) y = smax(y, cone, 3.f);
    // the hills the tunnels go through, to the east and to the west
    const float edge = 62.6f + 1.5f * std::sin(z * 0.21f);
    if (x > edge && tn > -6.f) y += (9.f * (1.f - std::exp((edge - x) / 2.5f)) + 32.f * ss(0.f, 46.f, x - edge)) * ss(-6.f, 6.f, tn);
    if (x < -84.6f && tn > -8.f) y += (8.f * (1.f - std::exp((x + 84.6f) / 2.5f)) + 22.f * ss(0.f, 34.f, -84.6f - x)) * ss(-8.f, 4.f, tn);
    // the gorge
    if (z < shoreN(x) + 2.f && z > GORGE_HEAD - 14.f) {
        const float d = std::fabs(x - gorgeX(z)), head = ss(GORGE_HEAD, GORGE_HEAD + 8.f, z);
        const float fl = lerpf(0.35f, 5.f, ss(16.f, GORGE_HEAD, z)) - 0.9f * (1.f - ss(1.5f, 3.f, d));
        const float w = lerpf(9.f, 13.5f, ss(16.f, -12.f, z)) - 3.f * ss(-30.f, GORGE_HEAD, z);
        const float g = std::max(ss(3.2f, w, d), 1.f - head);
        y = lerpf(std::min(fl, y), y, g);
    }
    return y;
}

// ---- The line.

vec3 spline(const std::vector<vec3>& q, float t) { // (uniform Catmull-Rom)
    const int n = (int)q.size(), i = std::clamp((int)t, 0, n - 2);
    const float f = t - i;
    const vec3 b = q[i], c = q[i + 1], a = i > 0 ? q[i - 1] : b * 2.f - c, d = i + 2 < n ? q[i + 2] : c * 2.f - b;
    return (b * 2.f + (c - a) * f + (a * 2.f - b * 5.f + c * 4.f - d) * (f * f) + (b * 3.f - a - c * 3.f + d) * (f * f * f)) * 0.5f;
}

std::vector<vec3> even(const std::vector<vec3>& in) { // (a point every STEP)
    std::vector<vec3> out{in[0]};
    float left = Track::STEP;
    vec3 at = in[0];
    for (size_t k = 1; k < in.size();) {
        const float d = length(in[k] - at);
        if (d < left) { left -= d; at = in[k++]; continue; }
        at = at + (in[k] - at) * (left / d);
        out.push_back(at);
        left = Track::STEP;
    }
    return out;
}

std::vector<vec3> smooth(std::vector<vec3> v, int r, int rounds) { // (its ends kept, and their directions)
    const int n = (int)v.size();
    for (int k = 0; k < rounds; k++) {
        std::vector<vec3> o = v;
        for (int i = 1; i < n - 1; i++) {
            const int w = std::min({r, i, n - 1 - i});
            vec3 s(0.f);
            for (int j = -w; j <= w; j++) s += v[i + j];
            o[i] = s / (float)(2 * w + 1);
        }
        v = o;
    }
    return v;
}

void layTrack(Track& t) {
    std::vector<vec3> up;
    const std::vector<vec3> a{{66.f, 14.f, -13.f}, {62.f, 14.f, -12.f}, {52.f, 14.f, -8.6f}, {41.f, 14.f, -7.f}, {30.f, 14.f, -8.6f}, {20.f, 14.f, -13.5f}, {11.f, 13.9f, -21.f},
                              {1.f, 13.8f, -30.f}, {-11.f, 13.8f, -36.5f}, {-25.f, 13.8f, -39.6f}};
    for (float x = 1.f; x <= (float)a.size() - 1.f; x += 0.02f) up.push_back(spline(a, x));
    const float a0 = 0.7f; // where the spiral is met, past the north
    const int n = 1400;
    int h0 = 0, h1 = 0;
    h0 = (int)up.size();
    for (int i = 0; i <= n; i++) {
        const float k = (float)i / n, an = lerpf(-0.45f, HX_TURNS * TAU - a0 + 0.55f, k), kk = saturate((an) / (HX_TURNS * TAU));
        const float r = lerpf(HX_R0, HX_R1, kk);
        up.push_back({HILL.x - std::sin(an) * r, lerpf(HX_Y0, HX_Y1, kk), HILL.z - std::cos(an) * r});
    }
    h1 = (int)up.size();
    const vec3 last = up.back();
    const std::vector<vec3> b{up[up.size() - 220], last, {-29.f, 26.4f, -30.f}, {-26.f, 26.9f, -43.f}, {-17.f, 27.8f, -55.f}, {-3.f, 29.f, -61.f}, {14.f, 30.2f, -63.f}, {30.f, 31.2f, -64.f},
                              {46.f, 32.2f, -64.f}, {61.f, 33.f, -63.f}, {68.f, 33.2f, -62.6f}};
    for (float x = 1.02f; x <= (float)b.size() - 2.f; x += 0.02f) up.push_back(spline(b, x));
    const vec3 p0 = up[h0], p1 = up[h1 - 1];
    t.p[0] = even(smooth(even(up), 7, 3));
    auto nearest = [&](const vec3& q) {
        int best = 0;
        for (int i = 0; i < (int)t.p[0].size(); i++)
            if (length(t.p[0][i] - q) < length(t.p[0][best] - q)) best = i;
        return best * Track::STEP;
    };
    t.helix0 = nearest(p0);
    t.helix1 = nearest(p1);
    const std::vector<vec3> c{{-90.f, 2.6f, 11.6f}, {-84.f, 2.6f, 12.4f}, {-68.f, 2.6f, 14.6f}, {-50.f, 2.7f, 15.4f}, {-30.f, 2.8f, 14.6f}, {-10.f, 2.9f, 13.2f}, {10.f, 3.1f, 11.6f},
                              {30.f, 3.3f, 9.6f}, {46.f, 3.5f, 8.4f}, {62.f, 3.6f, 7.6f}, {68.f, 3.6f, 7.4f}};
    std::vector<vec3> lo;
    for (float x = 1.f; x <= (float)c.size() - 2.f; x += 0.02f) lo.push_back(spline(c, x));
    t.p[1] = even(smooth(even(lo), 6, 2));
    t.total = 0.f;
    for (int k = 0; k < 2; k++) {
        t.len[k] = (t.p[k].size() - 1) * Track::STEP;
        t.total += t.len[k] + Track::IN + Track::OUT;
        // where the ground is far below, a viaduct; the short gaps between two joined, its ends inside the slopes
        const int m = (int)t.p[k].size();
        std::vector<char> b0(m);
        for (int i = 0; i < m; i++) b0[i] = t.p[k][i].y - lie(t.p[k][i].x, t.p[k][i].z) > 2.4f;
        for (int i = 0; i < m; i++)
            if (!b0[i]) {
                bool l = false, r = false;
                for (int j = std::max(0, i - 8); j < i; j++) l |= b0[j];
                for (int j = i + 1; j < std::min(m, i + 9); j++) r |= b0[j];
                if (l && r) b0[i] = 2;
            }
        t.bridge[k].assign(m, 0);
        for (int i = 0; i < m; i++)
            for (int j = std::max(0, i - 3); j <= std::min(m - 1, i + 3); j++) t.bridge[k][i] |= b0[j] ? 1 : 0;
    }
}

} // namespace

vec3 Track::on(int side, float d, vec3* fwd) const {
    const std::vector<vec3>& q = p[side];
    const int n = (int)q.size();
    if (d <= 0.f || d >= len[side]) {
        const vec3 e = d <= 0.f ? q[0] : q[n - 1];
        vec3 f = d <= 0.f ? q[3] - q[0] : q[n - 1] - q[n - 4];
        f.y = 0.f;
        f = normalize(f);
        if (fwd) *fwd = f;
        return e + f * (d <= 0.f ? d : d - len[side]);
    }
    const float x = d / STEP;
    const int i = std::min((int)x, n - 2);
    if (fwd) {
        // (the direction eased between the points)
        auto dir = [&](int j) { return normalize(q[std::min(n - 1, j + 1)] - q[std::max(0, j - 1)]); };
        *fwd = normalize(lerp(dir(i), dir(i + 1), x - i));
    }
    return lerp(q[i], q[i + 1], x - i);
}

Track::At Track::at(float s, int prefer) const {
    s = wrap(s);
    At a;
    float d = 0.f;
    const float e0 = len[0], b1 = e0 + IN + OUT, e1 = b1 + len[1];
    if (s <= e0) { a.side = 0; d = s; }
    else if (s < b1) { // from the high shelf down to the lake
        a.side = prefer >= 0 ? prefer : s < e0 + IN ? 0 : 1;
        d = a.side == 0 ? s : s - b1;
    } else if (s <= e1) { a.side = 1; d = s - b1; }
    else { // from the lake up to the gorge
        a.side = prefer >= 0 ? prefer : s < e1 + IN ? 1 : 0;
        d = a.side == 1 ? s - b1 : s - total;
    }
    a.pos = on(a.side, d, &a.fwd);
    a.out = std::min(d, len[a.side] - d);
    return a;
}

// ---- Shapes.

vec3 Mesh::turn(const vec3& n) const {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {n.x * c + n.z * s, n.y, -n.x * s + n.z * c};
}
vec3 Mesh::place(const vec3& p) const { return at + turn(p) * scale; }

unsigned Mesh::add(const vec3& p, const vec3& n, int mat, float u, float w) {
    v.push_back({place(p), turn(n), (float)mat, u, w, k, form, cls});
    return (unsigned)v.size() - 1;
}

void Mesh::tri(vec3 a, vec3 b, vec3 c, const vec3& out, int mat) {
    vec3 n = cross(b - a, c - a);
    if (dot(n, out) < 0.f) { std::swap(b, c); n = n * -1.f; }
    n = normalize(n);
    const unsigned q = add(a, n, mat);
    add(b, n, mat);
    add(c, n, mat);
    i.insert(i.end(), {q, q + 1, q + 2});
}

void Mesh::quad(const vec3& a, const vec3& b, const vec3& c, const vec3& d, const vec3& out, int mat, float u0, float u1, float v0, float v1) {
    vec3 n = cross(b - a, c - a) + cross(c - a, d - a);
    const bool flip = dot(n, out) < 0.f;
    n = normalize(flip ? n * -1.f : n);
    const unsigned q = add(a, n, mat, u0, v0);
    add(b, n, mat, u1, v0);
    add(c, n, mat, u1, v1);
    add(d, n, mat, u0, v1);
    if (flip) i.insert(i.end(), {q, q + 2, q + 1, q, q + 3, q + 2});
    else i.insert(i.end(), {q, q + 1, q + 2, q, q + 2, q + 3});
}

void Mesh::box(const vec3& a, const vec3& b, int mat, int top) {
    if (top < 0) top = mat;
    quad({a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, {0, 0, 1}, mat);
    quad({a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}, {0, 0, -1}, mat);
    quad({a.x, a.y, a.z}, {a.x, a.y, b.z}, {a.x, b.y, b.z}, {a.x, b.y, a.z}, {-1, 0, 0}, mat);
    quad({b.x, a.y, a.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}, {1, 0, 0}, mat);
    quad({a.x, b.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, {0, 1, 0}, top);
}

void Mesh::tube(const vec3& a, const vec3& b, float ra, float rb, int n, int mat, bool cap) {
    const vec3 ax = normalize(b - a), s = normalize(cross(ax, std::fabs(ax.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0))), t = cross(s, ax);
    const unsigned q = (unsigned)v.size();
    const float sl = (ra - rb) / std::max(1e-3f, length(b - a));
    for (int j = 0; j <= n; j++) {
        const float an = TAU * j / n;
        const vec3 r = s * std::cos(an) + t * std::sin(an), nn = normalize(r + ax * sl);
        add(a + r * ra, nn, mat);
        add(b + r * rb, nn, mat);
    }
    for (int j = 0; j < n; j++) {
        const unsigned k0 = q + 2 * j;
        // (s, t, ax: a right-handed turn, the outside in front)
        const vec3 e = cross(v[k0 + 1].p - v[k0].p, v[k0 + 2].p - v[k0].p) + cross(v[k0 + 3].p - v[k0].p, v[k0 + 2].p - v[k0].p) * -1.f;
        const bool flip = dot(e, v[k0].n) < 0.f;
        if (flip) i.insert(i.end(), {k0, k0 + 2, k0 + 1, k0 + 1, k0 + 2, k0 + 3});
        else i.insert(i.end(), {k0, k0 + 1, k0 + 2, k0 + 1, k0 + 3, k0 + 2});
    }
    if (!cap) return;
    for (int j = 0; j < n; j++) {
        const float a0 = TAU * j / n, a1 = TAU * (j + 1) / n;
        tri(b, b + (s * std::cos(a0) + t * std::sin(a0)) * rb, b + (s * std::cos(a1) + t * std::sin(a1)) * rb, ax, mat);
    }
}

namespace {

// ---- The mountains: ridges down from a summit, a gully between two, each flank one flat tone cut along jagged edges.
struct PeakDef { float x, z, base, R, H, snow, steep; int ridges; int seed; };

void peak(Mesh& m, const PeakDef& d) {
    Rng r((uint64_t)d.seed * 977u + 13u);
    static const float T[] = {0.f, 0.1f, 0.22f, 0.36f, 0.52f, 0.7f, 0.86f, 1.f};
    const int nt = 8, nr = d.ridges, na = nr * 2; // (ridge, gully, ridge...)
    std::vector<std::vector<vec3>> q(na, std::vector<vec3>(nt));
    const float turn = r.range(0.f, TAU);
    std::vector<float> ang(na);
    for (int k = 0; k < na; k++) ang[k] = turn + TAU * (k + (k & 1 ? r.range(-0.22f, 0.22f) : r.range(-0.28f, 0.28f))) / na;
    for (int k = 0; k < na; k++) {
        const bool gully = k & 1;
        const float reach = d.R * (gully ? r.range(0.86f, 1.f) : r.range(0.98f, 1.22f));
        float bend = 0.f;
        const float drift = r.range(-0.16f, 0.16f);
        for (int j = 0; j < nt; j++) {
            const float t = T[j];
            bend += j ? r.range(-0.05f, 0.05f) : 0.f;
            const float an = ang[k] + drift * t + bend * (j < nt - 1 ? 1.f : 0.5f);
            float h = std::pow(1.f - t, d.steep);
            if (gully) h *= 1.f - 0.42f * std::sin(PI * std::min(1.f, t * 1.12f));
            else if (j && j < nt - 1) h += r.range(-0.012f, 0.05f) * (1.f - t) * (j > 1 ? 1.f : 0.f); // (a shoulder)
            const float rad = reach * t * (j && j < nt - 1 ? r.range(0.93f, 1.07f) : 1.f);
            q[k][j] = {d.x + std::cos(an) * rad, d.base + d.H * h - (j == nt - 1 ? 14.f : 0.f), d.z + std::sin(an) * rad};
        }
    }
    m.cls = C_FAR;
    m.form = {d.x, d.base + d.H * 0.4f, d.z + d.R * 0.3f};
    m.k = d.snow;
    for (int k = 0; k < na; k++) {
        const int e = (k + 1) % na;
        // the flank's own direction: every facet leans on it
        vec3 whole(0.f);
        auto up = [](vec3 n) { return n.y < 0.f ? n * -1.f : n; };
        for (int j = 0; j < nt - 1; j++) whole += up(cross(q[e][j + 1] - q[k][j], q[k][j + 1] - q[k][j]));
        whole = normalize(whole);
        const float a0 = d.R * 0.55f * ang[k], a1 = d.R * 0.55f * (e ? ang[e] : ang[e] + TAU);
        auto face = [&](const vec3& a, const vec3& b, const vec3& c, float ua, float ub, float uc) {
            const vec3 n = cross(b - a, c - a);
            const bool flip = n.y < 0.f;
            const vec3 nn = normalize(whole * 0.72f + normalize(flip ? n * -1.f : n) * 0.28f);
            const unsigned s = m.add(a, nn, M_PEAK, ua, a.y);
            m.add(b, nn, M_PEAK, ub, b.y);
            m.add(c, nn, M_PEAK, uc, c.y);
            if (flip) m.i.insert(m.i.end(), {s, s + 2, s + 1});
            else m.i.insert(m.i.end(), {s, s + 1, s + 2});
        };
        for (int j = 0; j < nt - 1; j++) {
            face(q[k][j], q[k][j + 1], q[e][j + 1], a0, a0, a1);
            if (j) face(q[k][j], q[e][j + 1], q[e][j], a0, a1, a1);
        }
    }
    m.k = 0.f;
}

const PeakDef PEAKS[] = {
    // over the lake, seen from the south: a horn to the east of the well, a massif to the west, a col between them
    {64.f, -138.f, 24.f, 62.f, 82.f, 0.f, 1.42f, 5, 21}, {112.f, -128.f, 20.f, 56.f, 50.f, 0.f, 1.1f, 6, 5}, {20.f, -150.f, 22.f, 52.f, 46.f, 0.f, 1.15f, 6, 9},
    {-34.f, -132.f, 22.f, 52.f, 52.f, 0.f, 1.18f, 6, 32}, {-84.f, -128.f, 20.f, 60.f, 66.f, 0.f, 1.25f, 5, 14}, {-128.f, -96.f, 14.f, 54.f, 50.f, 0.f, 1.12f, 6, 17},
    // the near ones, without snow: over the tunnels, to the west
    {140.f, -58.f, 24.f, 46.f, 46.f, 60.f, 1.05f, 6, 41}, {144.f, 14.f, 14.f, 42.f, 44.f, 60.f, 1.08f, 6, 43}, {-126.f, -14.f, 12.f, 38.f, 32.f, 60.f, 1.1f, 6, 47},
    // all round, for a view that turns
    {168.f, -40.f, 10.f, 62.f, 70.f, 0.f, 1.2f, 6, 51}, {176.f, 52.f, 8.f, 66.f, 58.f, 0.f, 1.15f, 6, 53}, {-176.f, -40.f, 10.f, 62.f, 64.f, 0.f, 1.25f, 5, 55}, {-172.f, 40.f, 8.f, 60.f, 52.f, 0.f, 1.1f, 6, 57},
    {-150.f, 120.f, 4.f, 66.f, 46.f, 8.f, 1.1f, 6, 61}, {-70.f, 176.f, 4.f, 66.f, 44.f, 6.f, 1.12f, 6, 63}, {12.f, 190.f, 4.f, 64.f, 56.f, 0.f, 1.2f, 6, 65}, {88.f, 176.f, 4.f, 66.f, 42.f, 6.f, 1.1f, 6, 67}, {152.f, 124.f, 4.f, 60.f, 50.f, 4.f, 1.1f, 6, 69},
};

// ---- A house: a gabled one, its ridge along x.
void house(Mesh& m, const vec3& at, float yaw, float s, float L, float W, float H, bool chalet) {
    m.at = at;
    m.yaw = yaw;
    m.scale = s;
    m.form = at;
    const float g = W * 0.42f, x = L * 0.5f, z = W * 0.5f, lo = -1.6f, mid = H * (chalet ? 0.45f : 1.f);
    m.quad({-x, lo, z}, {x, lo, z}, {x, mid, z}, {-x, mid, z}, {0, 0, 1}, M_WALL);
    m.quad({-x, lo, -z}, {x, lo, -z}, {x, mid, -z}, {-x, mid, -z}, {0, 0, -1}, M_WALL);
    const int w2 = chalet ? M_TIMBER : M_WALL;
    if (chalet) {
        m.quad({-x, mid, z}, {x, mid, z}, {x, H, z}, {-x, H, z}, {0, 0, 1}, w2);
        m.quad({-x, mid, -z}, {x, mid, -z}, {x, H, -z}, {-x, H, -z}, {0, 0, -1}, w2);
    }
    for (float e : {-1.f, 1.f}) {
        m.quad({e * x, lo, -z}, {e * x, lo, z}, {e * x, mid, z}, {e * x, mid, -z}, {e, 0, 0}, M_WALL);
        if (chalet) m.quad({e * x, mid, -z}, {e * x, mid, z}, {e * x, H, z}, {e * x, H, -z}, {e, 0, 0}, w2);
        m.tri({e * x, H, -z}, {e * x, H, z}, {e * x, H + g, 0.f}, {e, 0, 0}, w2);
        // its windows
        const float ww = 0.13f * W, o = e * (x + 0.02f);
        for (float c : {-0.24f, 0.24f})
            for (float h : {0.22f, 0.68f})
                m.quad({o, h * H - 0.09f * H, c * W - ww * 0.6f}, {o, h * H - 0.09f * H, c * W + ww * 0.6f}, {o, h * H + 0.12f * H, c * W + ww * 0.6f}, {o, h * H + 0.12f * H, c * W - ww * 0.6f}, {e, 0, 0}, M_WINDOW);
    }
    for (float e : {-1.f, 1.f}) {
        const int n = std::max(2, (int)(L / 0.75f));
        for (int k = 0; k < n; k++) {
            const float c = lerpf(-x, x, (k + 0.5f) / n), o = e * (z + 0.02f);
            for (float h : {0.22f, 0.68f}) m.quad({c - 0.15f, h * H - 0.09f * H, o}, {c + 0.15f, h * H - 0.09f * H, o}, {c + 0.15f, h * H + 0.12f * H, o}, {c - 0.15f, h * H + 0.12f * H, o}, {0, 0, e}, M_WINDOW);
        }
        // the roof: a slab a side, out over the walls
        const float ov = 0.22f * W, dz = z + ov, dy = -ov * g / z, th = 0.1f * W, lx = x + 0.16f * W;
        m.quad({-lx, H + dy + th, e * dz}, {lx, H + dy + th, e * dz}, {lx, H + g + th, 0.f}, {-lx, H + g + th, 0.f}, {0, 1, e}, M_ROOF);
        m.quad({-lx, H + dy, e * dz}, {lx, H + dy, e * dz}, {lx, H + dy + th, e * dz}, {-lx, H + dy + th, e * dz}, {0, 0, e}, M_ROOF);
        for (float f : {-1.f, 1.f}) m.quad({f * lx, H + dy, e * dz}, {f * lx, H + dy + th, e * dz}, {f * lx, H + g + th, 0.f}, {f * lx, H + g, 0.f}, {f, 0, 0}, M_ROOF);
    }
}

void church(Mesh& m, const vec3& at, float yaw, float s) {
    house(m, at, yaw, s, 3.6f, 1.9f, 1.7f, false);
    const float x0 = -2.8f, x1 = -1.6f, z = 0.6f, h = 4.f, xm = (x0 + x1) * 0.5f;
    m.box({x0, -1.6f, -z}, {x1, h, z}, M_WALL);
    for (float e : {-1.f, 1.f}) {
        m.quad({xm - 0.17f, h - 0.95f, e * (z + 0.02f)}, {xm + 0.17f, h - 0.95f, e * (z + 0.02f)}, {xm + 0.17f, h - 0.3f, e * (z + 0.02f)}, {xm - 0.17f, h - 0.3f, e * (z + 0.02f)}, {0, 0, e}, M_WINDOW);
        const float o = xm + e * (0.62f);
        m.quad({o, h - 0.95f, -0.17f}, {o, h - 0.95f, 0.17f}, {o, h - 0.3f, 0.17f}, {o, h - 0.3f, -0.17f}, {e, 0, 0}, M_WINDOW);
    }
    const vec3 top{xm, h + 3.f, 0.f};
    const float o = 0.14f;
    m.tri({x0 - o, h, z + o}, {x1 + o, h, z + o}, top, {0, 0.3f, 1}, M_LIVERY);
    m.tri({x0 - o, h, -z - o}, {x1 + o, h, -z - o}, top, {0, 0.3f, -1}, M_LIVERY);
    m.tri({x0 - o, h, -z - o}, {x0 - o, h, z + o}, top, {-1, 0.3f, 0}, M_LIVERY);
    m.tri({x1 + o, h, -z - o}, {x1 + o, h, z + o}, top, {1, 0.3f, 0}, M_LIVERY);
}

void stand(Mesh& m) { m.at = vec3(0.f); m.yaw = 0.f; m.scale = 1.f; }

// ---- The line's works: its bed, its viaducts, its tunnels' mouths and insides.
vec3 sideOf(const vec3& f) { return normalize(cross(f, vec3(0, 1, 0))); } // (to the right of the way it goes)

void works(Landscape& w) {
    Mesh& m = w.built;
    stand(m);
    const Track& t = w.track;
    constexpr float HW = 1.15f;
    for (int k = 0; k < 2; k++) {
        const std::vector<vec3>& p = t.p[k];
        const int n = (int)p.size(), under = (int)(Track::IN + 19.f) * 2;
        // the bed and its banks, on into the tunnels
        for (int j = -under; j < n - 1 + under; j += 2) {
            vec3 f0, f1;
            const vec3 a = t.on(k, j * Track::STEP, &f0), b = t.on(k, (j + 2) * Track::STEP, &f1), s0 = sideOf(f0), s1 = sideOf(f1), up(0, 1, 0);
            Mesh& o = j < 0 || j >= n - 1 ? w.tunnel : m;
            o.form = a;
            o.quad(a - s0 * HW, a + s0 * HW, b + s1 * HW, b - s1 * HW, up, M_BED);
            for (size_t q = o.v.size() - 4; q < o.v.size(); q++) { // (u across, v along)
                o.v[q].u = (q - (o.v.size() - 4)) == 0 || (q - (o.v.size() - 4)) == 3 ? -HW : HW;
                o.v[q].v = (q - (o.v.size() - 4)) < 2 ? j * Track::STEP : (j + 2) * Track::STEP;
            }
            if (j < 0 || j >= n - 1 || t.bridge[k][j]) continue;
            const float d = j * Track::STEP;
            const bool hill = k == 0 && d > t.helix0 - 4.f && d < t.helix1 + 6.f; // (it turns to the left: its outside is the right)
            for (float e : {-1.f, 1.f}) {
                const float dn = hill && e > 0.f ? 7.6f : 2.2f, sp = hill && e > 0.f ? 0.95f : 0.9f;
                m.quad(a + s0 * (e * HW), b + s1 * (e * HW), b + s1 * (e * (HW + sp)) - up * dn, a + s0 * (e * (HW + sp)) - up * dn, s0 * e + up * 0.1f, M_STONE);
                if (dn < 3.f) continue;
                // a coping along its top
                m.quad(a + s0 * (HW + 0.12f), b + s1 * (HW + 0.12f), b + s1 * (HW + 0.16f) - up * 0.4f, a + s0 * (HW + 0.16f) - up * 0.4f, s0, M_CREAM);
                m.quad(a + s0 * HW, b + s1 * HW, b + s1 * (HW + 0.12f), a + s0 * (HW + 0.12f), up, M_CREAM);
            }
        }
        // the viaducts: arches of about 6 units, their piers down to the ground
        for (int j = 0; j < n; j++) {
            if (!t.bridge[k][j]) continue;
            int e = j;
            while (e + 1 < n && t.bridge[k][e + 1]) e++;
            const float d0 = j * Track::STEP, L = (e - j) * Track::STEP;
            const int spans = std::max(1, (int)std::lround(L / 6.f));
            const float sp = L / spans, pw = 1.25f, R = (sp - pw) * 0.5f, crown = 0.75f, W = 1.35f;
            for (int q = 0; q <= spans; q++) { // a pier
                const float c = d0 + q * sp;
                vec3 f;
                const vec3 o = t.on(k, c, &f);
                f.y = 0.f;
                f = normalize(f);
                const vec3 s = sideOf(f);
                const float top = o.y - crown - R, foot = std::min(lie(o.x, o.z), std::min(lie(o.x + s.x * 2.f, o.z + s.z * 2.f), lie(o.x - s.x * 2.f, o.z - s.z * 2.f))) - 1.f;
                if (foot > top) continue;
                const float spread = 0.02f * (top - foot);
                auto at = [&](float a, float b, float y, float sprd) { return vec3(o.x, y, o.z) + f * (a * (pw * 0.5f + sprd)) + s * (b * (W + sprd * 1.6f)); };
                m.form = {o.x, o.y - 5.f, o.z};
                for (float b : {-1.f, 1.f}) {
                    m.quad(at(-1, b, foot, spread), at(1, b, foot, spread), at(1, b, top, 0), at(-1, b, top, 0), s * b, M_STONE);
                    m.quad(at(b, -1, foot, spread), at(b, 1, foot, spread), at(b, 1, top, 0), at(b, -1, top, 0), f * b, M_STONE);
                    // its impost
                    m.quad(at(-1, b, top - 0.25f, 0.12f), at(1, b, top - 0.25f, 0.12f), at(1, b, top, 0.12f), at(-1, b, top, 0.12f), s * b, M_CREAM);
                }
            }
            const int SEG = 10;
            for (int q = 0; q < spans; q++)
                for (int g = -1; g <= SEG; g++) { // the wall over an arch, its vault
                    // along the span: the half pier, the arch's segments, the half pier
                    const float c0 = d0 + q * sp;
                    auto arch = [&](int i, float& along, float& drop) {
                        const float an = PI * (1.f - (float)i / SEG);
                        along = c0 + pw * 0.5f + R + R * std::cos(an);
                        drop = crown + R - R * std::sin(an);
                    };
                    float a0, a1, h0, h1;
                    if (g < 0) { a0 = c0; a1 = c0 + pw * 0.5f; h0 = h1 = crown + R; }
                    else if (g == SEG) { a0 = c0 + sp - pw * 0.5f; a1 = c0 + sp; h0 = h1 = crown + R; }
                    else { arch(g, a0, h0); arch(g + 1, a1, h1); }
                    vec3 f0, f1;
                    const vec3 o0 = t.on(k, a0, &f0), o1 = t.on(k, a1, &f1), s0 = sideOf(f0), s1 = sideOf(f1), up(0, 1, 0);
                    m.form = {o0.x, o0.y - 5.f, o0.z};
                    for (float b : {-1.f, 1.f}) {
                        m.quad(o0 + s0 * (b * W) - up * h0, o1 + s1 * (b * W) - up * h1, o1 + s1 * (b * W), o0 + s0 * (b * W), s0 * b, M_STONE);
                        // the parapet
                        const float pb = W + 0.14f;
                        m.quad(o0 + s0 * (b * pb) - up * 0.1f, o1 + s1 * (b * pb) - up * 0.1f, o1 + s1 * (b * pb) + up * 0.32f, o0 + s0 * (b * pb) + up * 0.32f, s0 * b, M_CREAM);
                        m.quad(o0 + s0 * (b * HW), o1 + s1 * (b * HW), o1 + s1 * (b * HW) + up * 0.32f, o0 + s0 * (b * HW) + up * 0.32f, s0 * -b, M_STONE);
                        m.quad(o0 + s0 * (b * HW) + up * 0.32f, o1 + s1 * (b * HW) + up * 0.32f, o1 + s1 * (b * pb) + up * 0.32f, o0 + s0 * (b * pb) + up * 0.32f, up, M_CREAM);
                    }
                    if (g >= 0 && g < SEG) {
                        const float an = PI * (1.f - (g + 0.5f) / SEG);
                        m.quad(o0 - s0 * W - up * h0, o1 - s1 * W - up * h1, o1 + s1 * W - up * h1, o0 + s0 * W - up * h0, f0 * -std::cos(an) - up * std::sin(an), M_STONE);
                    }
                }
            j = e;
        }
        // the mouths
        for (int e = 0; e < 2; e++) {
            vec3 f;
            const vec3 o = t.on(k, e ? t.len[k] : 0.f, &f);
            if (!e) f = f * -1.f; // (into the hill)
            f.y = 0.f;
            f = normalize(f);
            const vec3 s = sideOf(f), up(0, 1, 0);
            const float A = 2.3f, S0 = 2.1f, B = 4.f, H = 5.4f, D = 2.6f; // the arch's half width, its springing; the front's half width, height, depth
            m.form = o;
            auto at = [&](float a, float y, float d) { return o + s * a + up * y + f * d; };
            auto prof = [&](float a0) { return vec2{A * std::cos(a0), S0 + A * 0.95f * std::sin(a0)}; };
            const int SEG = 14;
            for (int g = 0; g < SEG; g++) {
                const vec2 a = prof(PI * g / SEG), b = prof(PI * (g + 1) / SEG);
                auto out = [&](const vec2& q) { // on the front's outline, straight out from q
                    const float dx = q.x, dy = q.y - S0, kx = std::fabs(dx) > 1e-3f ? B / std::fabs(dx) : 1e9f, ky = dy > 1e-3f ? (H - S0) / dy : 1e9f, kk = std::min(kx, ky);
                    return vec2{dx * kk, S0 + dy * kk};
                };
                vec2 oa = out(a), ob = out(b);
                m.quad(at(a.x, a.y, 0), at(b.x, b.y, 0), at(ob.x, ob.y, 0), at(oa.x, oa.y, 0), f * -1.f, M_STONE);
                if (std::fabs(oa.y - ob.y) > 0.01f && std::fabs(oa.x - ob.x) > 0.01f) m.tri(at(oa.x, oa.y, 0), at(ob.x, ob.y, 0), at(oa.x + ob.x > 0 ? B : -B, H, 0), f * -1.f, M_STONE);
                // the voussoirs, pale
                const float V = 1.17f;
                auto big = [&](const vec2& q) { return vec2{q.x * V, S0 + (q.y - S0) * V}; };
                const vec2 va = big(a), vb = big(b);
                m.quad(at(a.x, a.y, -0.12f), at(b.x, b.y, -0.12f), at(vb.x, vb.y, -0.12f), at(va.x, va.y, -0.12f), f * -1.f, M_CREAM);
            }
            for (float b : {-1.f, 1.f}) {
                m.quad(at(b * A, -2.f, 0), at(b * B, -2.f, 0), at(b * B, S0, 0), at(b * A, S0, 0), f * -1.f, M_STONE);
                m.quad(at(b * A, -0.2f, -0.12f), at(b * A * 1.17f, -0.2f, -0.12f), at(b * A * 1.17f, S0, -0.12f), at(b * A, S0, -0.12f), f * -1.f, M_CREAM);
                m.quad(at(b * B, -2.f, 0), at(b * B, -2.f, D), at(b * B, H, D), at(b * B, H, 0), s * b, M_STONE);
            }
            m.quad(at(-B - 0.25f, H, -0.3f), at(B + 0.25f, H, -0.3f), at(B + 0.25f, H, D), at(-B - 0.25f, H, D), up, M_CREAM);
            m.quad(at(-B - 0.25f, H - 0.4f, -0.3f), at(B + 0.25f, H - 0.4f, -0.3f), at(B + 0.25f, H, -0.3f), at(-B - 0.25f, H, -0.3f), f * -1.f, M_CREAM);
            // inside: u the way from the mouth
            Mesh& i = w.tunnel;
            i.form = o;
            const float LEN = 30.f;
            for (float d = 0.f; d < LEN; d += 3.f)
                for (int g = -1; g <= SEG; g++) {
                    vec2 a, b;
                    if (g < 0) { a = {A, -0.3f}; b = {A, S0}; }
                    else if (g == SEG) { a = {-A, S0}; b = {-A, -0.3f}; }
                    else { a = prof(PI * g / SEG); b = prof(PI * (g + 1) / SEG); }
                    i.quad(at(a.x, a.y, d), at(b.x, b.y, d), at(b.x, b.y, d + 3.f), at(a.x, a.y, d + 3.f), at(0, S0, d) - at((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, d), M_TUNNEL);
                    const size_t q = i.v.size() - 4;
                    i.v[q].u = i.v[q + 1].u = d;
                    i.v[q + 2].u = i.v[q + 3].u = d + 3.f;
                }
            i.quad(at(-A - 1.f, -1.f, LEN), at(A + 1.f, -1.f, LEN), at(A + 1.f, H, LEN), at(-A - 1.f, H, LEN), f * -1.f, M_TUNNEL, 3.f, 3.f); // (its end, in the dark)
            for (float b : {-1.f, 1.f}) i.quad(at(b * A, -0.12f, 0), at(b * HW, -0.12f, 0), at(b * HW, -0.12f, LEN), at(b * A, -0.12f, LEN), up, M_TUNNEL);
            // the lamps, on its left; the ribs and they as far ahead in both where one tunnel gives way to the other
            const float w1 = e ? -A + 0.12f : A - 0.12f;
            for (float d = e ? 3.f : 2.1f; d < LEN; d += 6.f)
                i.quad(at(w1, S0 + 0.35f, d), at(w1, S0 + 0.35f, d + 0.9f), at(w1, S0 + 0.62f, d + 0.9f), at(w1, S0 + 0.62f, d), s * (e ? 1.f : -1.f), M_LAMP);
        }
    }
}

// ---- What is drawn many times (each along x, its foot at the origin).
void toys(Landscape& w) {
    { // a fir: three tiers
        Mesh& m = w.fir;
        m.cls = C_TREES;
        m.tube({0, -0.6f, 0}, {0, 0.5f, 0}, 0.13f, 0.13f, 5, M_TIMBER, false);
        for (int k = 0; k < 3; k++) {
            const float y = 0.35f + 0.72f * k, r = 0.78f - 0.17f * k;
            m.tube({0, y, 0}, {0, y + 1.25f - 0.08f * k, 0}, r, 0.f, 8, M_FIR, false);
        }
    }
    { // the engine: a small red steam one
        Mesh& m = w.loco;
        m.box({-1.35f, 0.3f, -0.5f}, {1.35f, 0.5f, 0.5f}, M_DARK);
        m.box({-0.2f, 0.5f, -0.5f}, {0.95f, 0.95f, 0.5f}, M_LIVERY); // the side tanks
        m.tube({-0.3f, 0.92f, 0}, {1.12f, 0.92f, 0}, 0.36f, 0.36f, 14, M_LIVERY, true);
        m.tube({1.0f, 0.92f, 0}, {1.36f, 0.92f, 0}, 0.375f, 0.375f, 14, M_DARK, true);
        m.tube({1.36f, 0.92f, 0}, {1.4f, 0.92f, 0}, 0.24f, 0.24f, 12, M_CREAM, true);
        m.tube({1.12f, 1.2f, 0}, {1.12f, 1.78f, 0}, 0.11f, 0.17f, 10, M_DARK, true); // the chimney
        m.tube({0.45f, 1.2f, 0}, {0.45f, 1.48f, 0}, 0.17f, 0.12f, 10, M_CREAM, true); // the dome
        m.box({-1.35f, 0.5f, -0.52f}, {-0.25f, 1.02f, 0.52f}, M_LIVERY); // the cab
        for (float e : {-1.f, 1.f}) {
            m.quad({-1.28f, 1.02f, e * 0.5f}, {-0.32f, 1.02f, e * 0.5f}, {-0.32f, 1.5f, e * 0.5f}, {-1.28f, 1.5f, e * 0.5f}, {0, 0, e}, M_WINDOW);
            m.quad({-1.35f, 0.92f, e * 0.53f}, {0.95f, 0.92f, e * 0.53f}, {0.95f, 0.985f, e * 0.53f}, {-1.35f, 0.985f, e * 0.53f}, {0, 0, e}, M_CREAM); // its lining
            m.quad({e > 0 ? -0.3f : -1.3f, 1.02f, -0.5f}, {e > 0 ? -0.3f : -1.3f, 1.02f, 0.5f}, {e > 0 ? -0.3f : -1.3f, 1.5f, 0.5f}, {e > 0 ? -0.3f : -1.3f, 1.5f, -0.5f}, {e, 0, 0}, M_WINDOW);
            for (float x : {-1.32f, -0.8f, -0.3f}) m.box({x - 0.03f, 1.02f, e * 0.51f - 0.02f}, {x + 0.05f, 1.52f, e * 0.51f + 0.02f}, M_LIVERY);
            for (float x : {-0.85f, 0.05f, 0.85f}) m.tube({x, 0.27f, e * 0.42f}, {x, 0.27f, e * 0.54f}, 0.27f, 0.27f, 12, M_LIVERY, true), m.tube({x, 0.27f, e * 0.54f}, {x, 0.27f, e * 0.56f}, 0.13f, 0.13f, 8, M_CREAM, true);
        }
        m.box({-1.5f, 1.5f, -0.64f}, {-0.1f, 1.62f, 0.64f}, M_CREAM);
        m.box({1.35f, 0.34f, -0.5f}, {1.45f, 0.62f, 0.5f}, M_LIVERY);
    }
    { // a coach: the row on its sides, ten cells long (u: along the row)
        Mesh& m = w.coach;
        const float X = 1.13f, Z = 0.52f, y0 = 0.36f, y1 = 1.2f;
        m.box({-X, 0.2f, -0.4f}, {X, 0.36f, 0.4f}, M_DARK);
        for (float e : {-1.f, 1.f}) {
            m.quad({-X, y0, e * Z}, {X, y0, e * Z}, {X, y1, e * Z}, {-X, y1, e * Z}, {0, 0, e}, M_PAINT, 0.f, 10.f, 0.f, 1.f);
            m.quad({e * X, y0, -Z}, {e * X, y0, Z}, {e * X, y1, Z}, {e * X, y1, -Z}, {e, 0, 0}, M_PAINT, e < 0 ? 0.01f : 9.99f, e < 0 ? 0.01f : 9.99f, 0.f, 1.f);
            for (int k = 0; k < 5; k++) {
                const float c = lerpf(-X, X, (k + 0.5f) / 5.f), o = e * (Z + 0.012f);
                m.quad({c - 0.155f, 0.76f, o}, {c + 0.155f, 0.76f, o}, {c + 0.155f, 1.07f, o}, {c - 0.155f, 1.07f, o}, {0, 0, e}, M_WINDOW);
            }
            for (float x : {-0.75f, 0.75f}) m.tube({x, 0.2f, e * 0.4f}, {x, 0.2f, e * 0.5f}, 0.2f, 0.2f, 10, M_DARK, true);
        }
        // the roof, rounded
        const int n = 6;
        for (int k = 0; k < n; k++) {
            const float a = PI * k / n, b = PI * (k + 1) / n, RX = X + 0.07f, RZ = Z + 0.07f;
            const vec3 pa{0, y1 + 0.2f * std::sin(a), -RZ * std::cos(a)}, pb{0, y1 + 0.2f * std::sin(b), -RZ * std::cos(b)};
            const vec3 dx(RX, 0, 0), out{0, 1, -0.6f * std::cos((a + b) * 0.5f)};
            m.quad(pa - dx, pa + dx, pb + dx, pb - dx, out, M_CREAM);
            for (float e : {-1.f, 1.f}) m.tri(vec3(0, y1, 0) + dx * e, pa + dx * e, pb + dx * e, {e, 0, 0}, M_CREAM);
        }
        m.box({-X - 0.14f, 0.24f, -0.1f}, {-X, 0.34f, 0.1f}, M_DARK);
    }
    { // a balloon, its gores in the rows' colors (u)
        Mesh& m = w.balloon;
        const int G = 20, N = 14;
        auto prof = [](float t) { // its radius, its height
            const float a = PI * t;
            const float r = std::sin(a) * (t < 0.5f ? 1.f : lerpf(1.f, 0.62f, ss(0.5f, 1.f, t)) );
            return vec2{std::max(r, t > 0.9f ? 0.17f : 0.f), 1.25f + std::cos(a) * (t < 0.5f ? 1.f : 1.28f)};
        };
        for (int g = 0; g < G; g++)
            for (int k = 0; k < N; k++) {
                const float a0 = TAU * g / G, a1 = TAU * (g + 1) / G;
                const vec2 p = prof((float)k / N), q = prof((float)(k + 1) / N);
                const float sl = (p.y - q.y), rr = q.x - p.x;
                auto P = [&](const vec2& r, float a) { return vec3(std::cos(a) * r.x, r.y, std::sin(a) * r.x); };
                auto NN = [&](float a) { return normalize(vec3(std::cos(a) * sl, rr, std::sin(a) * sl)); };
                const float u = (g / 2) % 10 + 0.5f;
                const unsigned s = m.add(P(p, a0), NN(a0), M_PAINT, u);
                m.add(P(p, a1), NN(a1), M_PAINT, u);
                m.add(P(q, a1), NN(a1), M_PAINT, u);
                m.add(P(q, a0), NN(a0), M_PAINT, u);
                m.i.insert(m.i.end(), {s, s + 1, s + 2, s, s + 2, s + 3});
            }
        for (int k = 0; k < 4; k++) {
            const float a = TAU * (k + 0.5f) / 4;
            m.tube({std::cos(a) * 0.12f, -0.36f, std::sin(a) * 0.12f}, {std::cos(a) * 0.17f, 0.02f, std::sin(a) * 0.17f}, 0.012f, 0.012f, 4, M_DARK, false);
        }
        m.box({-0.13f, -0.58f, -0.13f}, {0.13f, -0.36f, 0.13f}, M_TIMBER, M_DARK);
    }
    { // a puff of steam
        Mesh& m = w.puff;
        const int G = 24, N = 14;
        for (int k = 0; k <= N; k++)
            for (int g = 0; g <= G; g++) {
                const float a = PI * k / N, b = TAU * g / G;
                const vec3 n(std::sin(a) * std::cos(b), std::cos(a), std::sin(a) * std::sin(b));
                m.add(n, n, M_PUFF);
            }
        for (int k = 0; k < N; k++)
            for (int g = 0; g < G; g++) {
                const unsigned a = k * (G + 1) + g, b = a + G + 1;
                m.i.insert(m.i.end(), {a, a + 1, b + 1, a, b + 1, b});
            }
    }
    { // a sailing boat
        Mesh& m = w.boat;
        const vec3 bow(1.35f, 0.42f, 0), l(-0.9f, 0.36f, 0.42f), r(-0.9f, 0.36f, -0.42f), k(0.2f, -0.05f, 0.f), ks(-0.85f, -0.05f, 0.f);
        m.tri(bow, l, k, {0, 0, 1}, M_LIVERY);
        m.tri(l, k, ks, {0, 0, 1}, M_LIVERY);
        m.tri(bow, r, k, {0, 0, -1}, M_LIVERY);
        m.tri(r, k, ks, {0, 0, -1}, M_LIVERY);
        m.tri(l, r, ks, {-1, 0, 0}, M_LIVERY);
        m.tri(bow, l, r, {0, 1, 0}, M_CREAM);
        for (float e : {-1.f, 1.f}) {
            m.tri({0.1f, 0.6f, 0}, {-0.95f, 0.66f, 0}, {0.1f, 3.f, 0}, {0, 0, e}, M_SAIL);
            m.tri({0.24f, 0.6f, 0}, {1.2f, 0.56f, 0}, {0.24f, 2.5f, 0}, {0, 0, e}, M_SAIL);
        }
    }
}

float gridAt(const std::vector<float>& g, float x, float z) {
    const float u = clampf((x - GX0) / CELL, 0.f, GW - 1.001f), v = clampf((z - GZ0) / CELL, 0.f, GH - 1.001f);
    const int i = (int)u, j = (int)v;
    const float a = u - i, b = v - j;
    return lerpf(lerpf(g[j * GW + i], g[j * GW + i + 1], a), lerpf(g[(j + 1) * GW + i], g[(j + 1) * GW + i + 1], a), b);
}

// Where a place is from a tunnel's mouth (k: 0..3): how far into the hill, how far aside; the line's height there.
float mouth(const Track& t, int k, float x, float z, float& in, float& across) {
    vec3 f;
    const vec3 o = t.on(k & 1, k & 2 ? t.len[k & 1] : 0.f, &f);
    in = ((x - o.x) * f.x + (z - o.z) * f.z) * (k & 2 ? 1.f : -1.f);
    across = std::fabs((x - o.x) * f.z - (z - o.z) * f.x);
    return o.y;
}

void land(Landscape& w) {
    // the line cut into the ground, where it is not on a viaduct
    const Track& t = w.track;
    std::vector<float> near(GW * GH, 1e9f), ty(GW * GH, 0.f);
    for (int k = 0; k < 2; k++)
        for (size_t q = 0; q < t.p[k].size(); q++) {
            const vec3& p = t.p[k][q];
            if (t.bridge[k][q] || p.x > 60.8f || p.x < -83.f) continue; // (nor at the tunnels' mouths: the hill stands on them)
            const int ci = (int)((p.x - GX0) / CELL), cj = (int)((p.z - GZ0) / CELL);
            for (int j = std::max(0, cj - 6); j <= std::min(GH - 1, cj + 7); j++)
                for (int i = std::max(0, ci - 6); i <= std::min(GW - 1, ci + 7); i++) {
                    const float d = std::hypot(GX0 + i * CELL - p.x, GZ0 + j * CELL - p.z);
                    if (d < near[j * GW + i]) { near[j * GW + i] = d; ty[j * GW + i] = p.y; }
                }
        }
    w.grid.resize(GW * GH);
    for (int j = 0; j < GH; j++)
        for (int i = 0; i < GW; i++) {
            const float x = GX0 + i * CELL, z = GZ0 + j * CELL, y = lie(x, z), d = near[j * GW + i];
            float& o = w.grid[j * GW + i];
            o = y;
            if (d < 7.f && x < 61.4f && x > -84.2f) {
                const float bed = ty[j * GW + i] - 0.45f;
                o = lerpf(bed, y, y > bed ? ss(2.2f, 5.2f, d) : ss(1.6f, 6.5f, d));
            }
            // over a tunnel's mouth the hill stands at once
            for (int k = 0; k < 4; k++) {
                float in, across;
                const float ty0 = mouth(t, k, x, z, in, across);
                if (in > 0.2f && in < 40.f) o = lerpf(o, std::max(o, ty0 + 4.9f + 0.3f * std::min(in, 12.f)), 1.f - ss(3.4f, 9.f, across));
            }
            // the spiral hill: a level terrace for each turn, up to the next one's wall
            const float hx = x - HILL.x, hz = z - HILL.z, r = std::hypot(hx, hz);
            if (r < HX_R0 + 0.7f && r > 1.f) {
                float an = std::atan2(-hx, -hz);
                if (an < 0.f) an += TAU;
                float in = 1e9f, out = -1.f, yo = 0.f; // the nearest turns inside and outside of here
                for (float q = an; q < HX_TURNS * TAU; q += TAU) {
                    const float kk = q / (HX_TURNS * TAU), ru = lerpf(HX_R0, HX_R1, kk) + 0.65f;
                    if (r <= ru) { out = ru; yo = lerpf(HX_Y0, HX_Y1, kk) - 0.45f; }
                    else in = std::min(in, r - ru);
                }
                if (out > 0.f) {
                    const float gap = out - 0.65f - r; // (inward of the turn)
                    const bool above = an + TAU < HX_TURNS * TAU && out > HX_R0 - 8.f; // (another turn over it)
                    o = above ? yo : lerpf(yo, y, ss(2.f, 6.5f, gap));
                }
            }
        }
    Mesh& m = w.land;
    stand(m);
    m.cls = C_GROUND;
    std::vector<int> at(GW * GH, -1);
    auto vert = [&](int i, int j) {
        int& a = at[j * GW + i];
        if (a < 0) {
            auto h = [&](int x, int y) { return w.grid[std::clamp(y, 0, GH - 1) * GW + std::clamp(x, 0, GW - 1)]; };
            const vec3 n = normalize(vec3(h(i - 1, j) - h(i + 1, j), 2.f * CELL, h(i, j - 1) - h(i, j + 1)));
            const vec3 p(GX0 + i * CELL, h(i, j), GZ0 + j * CELL);
            m.form = p;
            a = (int)m.add(p, n, M_GROUND);
        }
        return (unsigned)a;
    };
    for (int j = 0; j + 1 < GH; j++)
        for (int i = 0; i + 1 < GW; i++) {
            const float a = w.grid[j * GW + i], b = w.grid[j * GW + i + 1], c = w.grid[(j + 1) * GW + i + 1], d = w.grid[(j + 1) * GW + i];
            if (std::max({a, b, c, d}) < -0.6f) continue; // (under the lake)
            // (open at the tunnels' mouths, behind their fronts)
            bool open = false;
            for (int k = 0; k < 4; k++) {
                float in, across;
                mouth(t, k, GX0 + (i + 0.5f) * CELL, GZ0 + (j + 0.5f) * CELL, in, across);
                open |= in > -0.7f && in < 2.f && across < 3.1f;
            }
            if (open) continue;
            const unsigned va = vert(i, j), vb = vert(i + 1, j), vc = vert(i + 1, j + 1), vd = vert(i, j + 1);
            if (std::fabs(a - c) < std::fabs(b - d)) m.i.insert(m.i.end(), {va, vd, vc, va, vc, vb});
            else m.i.insert(m.i.end(), {va, vd, vb, vb, vd, vc});
        }
    for (const PeakDef& p : PEAKS) peak(m, p);
    // the river down the gorge, its fall at the head
    m.cls = C_GROUND;
    vec3 last(0.f);
    for (float z = GORGE_HEAD + 7.f; z < 24.f; z += 1.5f) {
        const vec3 p(gorgeX(z), std::max(0.05f, lerpf(0.35f, 5.f, ss(16.f, GORGE_HEAD, z)) - 0.35f), z);
        if (z > GORGE_HEAD + 7.f) {
            m.form = p;
            m.quad(last - vec3(2.3f, 0, 0), last + vec3(2.3f, 0, 0), p + vec3(2.3f, 0, 0), p - vec3(2.3f, 0, 0), {0, 1, 0}, M_WATER, 0.f, 1.f, last.z, p.z);
        }
        last = p;
    }
}

void settle(Landscape& w) {
    Mesh& m = w.built;
    auto on = [&](float x, float z) { return vec3(x, w.ground(x, z), z); };
    m.cls = C_BUILT;
    church(m, on(HILL.x + 0.6f, HILL.z), 0.35f, 1.25f);
    church(m, on(21.f, 2.4f), 0.2f, 1.05f);
    struct H { float x, z, yaw, s, L, W; bool c; };
    static const H HOUSES[] = {
        {14.5f, 5.2f, 1.4f, 1.f, 2.6f, 2.f, true}, {17.f, 0.2f, 0.4f, 0.95f, 2.6f, 1.9f, false}, {25.6f, 4.4f, 1.8f, 1.f, 2.8f, 2.f, false}, {24.8f, -0.4f, 0.1f, 0.95f, 2.6f, 2.f, true}, {28.2f, 1.6f, 1.3f, 0.9f, 2.4f, 1.8f, true},
        {11.f, 0.8f, 0.9f, 0.9f, 2.5f, 1.9f, false}, {20.2f, 6.6f, 0.f, 0.9f, 3.6f, 1.7f, false}, {8.2f, 5.8f, 1.7f, 0.9f, 2.4f, 1.9f, true}, {13.6f, -3.6f, 0.2f, 0.85f, 2.4f, 1.8f, true}, {31.f, 5.f, 1.5f, 0.85f, 2.2f, 1.7f, false},
        {-4.f, 3.4f, 0.6f, 0.9f, 2.6f, 2.f, true}, {-9.f, -5.f, 1.1f, 0.85f, 2.4f, 1.9f, true}, {-1.5f, -12.f, 0.3f, 0.8f, 2.4f, 1.9f, true}, {52.f, 1.6f, 1.2f, 0.85f, 2.4f, 1.9f, true},
        {-66.f, 7.f, 0.3f, 0.9f, 2.6f, 2.f, true}, {-71.f, 9.f, 1.3f, 0.85f, 2.4f, 1.8f, false}, {6.f, -50.f, 0.2f, 0.8f, 2.6f, 2.f, true}, {-8.f, -52.f, 0.9f, 0.75f, 2.4f, 1.9f, true},
        {-30.f, 96.f, 0.4f, 1.f, 2.6f, 2.f, true}, {-26.f, 99.f, 1.3f, 0.95f, 2.4f, 1.9f, true}, {38.f, 98.f, 0.8f, 1.f, 2.8f, 2.f, true},
    };
    for (const H& h : HOUSES) house(m, on(h.x, h.z), h.yaw, h.s, h.L, h.W, 1.9f, h.c);
    stand(m);
    // fields near the farms, in stripes, and the paths from the village
    m.cls = C_GROUND;
    auto drape = [&](const vec3& p) { return vec3(p.x, w.ground(p.x, p.z) + 0.14f, p.z); };
    struct F { float x, z, yaw, L, W; };
    static const F FIELDS[] = {{-9.f, 5.4f, 0.15f, 9.f, 5.f}, {2.f, -4.f, 0.5f, 9.f, 6.f}, {-13.f, -12.f, -0.2f, 8.f, 7.f}, {9.f, -9.f, 0.15f, 6.f, 5.f}, {-2.f, -52.f, 0.3f, 10.f, 6.f}, {18.f, -56.f, -0.1f, 9.f, 5.f}, {-46.f, 98.f, 0.2f, 10.f, 8.f}, {24.f, 100.f, -0.3f, 10.f, 8.f}};
    for (const F& f : FIELDS) {
        m.form = {f.x, w.ground(f.x, f.z), f.z};
        const vec3 a(std::cos(f.yaw), 0, -std::sin(f.yaw)), b(std::sin(f.yaw), 0, std::cos(f.yaw));
        const int nx = 8, nz = 8;
        for (int i = 0; i < nx; i++)
            for (int j = 0; j < nz; j++) {
                auto at = [&](int q, int r) { return drape(m.form + a * (f.L * ((float)q / nx - 0.5f)) + b * (f.W * ((float)r / nz - 0.5f))); };
                m.quad(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), {0, 1, 0}, M_FIELD, 0.f, 0.f, f.W * j / nz, f.W * (j + 1) / nz);
            }
    }
    static const std::vector<vec3> PATHS[] = {
        {{16.f, 0, 3.4f}, {10.f, 0, 3.2f}, {4.f, 0, 2.6f}, {-2.f, 0, 0.2f}, {-6.f, 0, -4.f}, {-7.f, 0, -8.6f}, {-3.f, 0, -13.f}, {3.f, 0, -16.f}, {6.f, 0, -20.6f}},
        {{17.6f, 0, 4.f}, {23.f, 0, 2.f}, {28.f, 0, 4.f}, {33.f, 0, 3.2f}},
        {{16.f, 0, 3.4f}, {14.6f, 0, 8.f}},
        {{-3.f, 0, -47.f}, {5.f, 0, -46.f}, {12.f, 0, -49.f}, {20.f, 0, -50.f}},
        {{-68.f, 0, 10.4f}, {-60.f, 0, 8.4f}, {-52.f, 0, 10.f}, {-44.f, 0, 11.f}},
    };
    for (const std::vector<vec3>& q : PATHS) {
        std::vector<vec3> c;
        for (float x = 0.f; x <= (float)q.size() - 1.f; x += 0.08f) c.push_back(spline(q, x));
        for (size_t k = 0; k + 1 < c.size(); k++) {
            const vec3 s0 = sideOf(normalize(c[std::min(k + 1, c.size() - 1)] - c[k])), s1 = sideOf(normalize(c[std::min(k + 2, c.size() - 1)] - c[std::min(k + 1, c.size() - 2)]));
            m.form = drape(c[k]);
            m.quad(drape(c[k] - s0 * 0.42f), drape(c[k] + s0 * 0.42f), drape(c[k + 1] + s1 * 0.42f), drape(c[k + 1] - s1 * 0.42f), {0, 1, 0}, M_PATH);
        }
    }
    m.cls = C_BUILT;
    // the fall at the gorge's head
    {
        m.cls = C_GROUND;
        vec3 last(0.f);
        for (float z = GORGE_HEAD - 14.f; z < GORGE_HEAD + 9.f; z += 0.9f) { // (it hugs the rock, and the brook above it)
            const vec3 p(gorgeX(z), w.ground(gorgeX(z), z) + 0.3f, z);
            m.form = p;
            if (z > GORGE_HEAD - 13.5f) m.quad(last - vec3(1.3f, 0, 0), last + vec3(1.3f, 0, 0), p + vec3(1.3f, 0, 0), p - vec3(1.3f, 0, 0), {0, 1, 0.5f}, M_WATER, 0.f, 1.f, last.z - last.y, p.z - p.y);
            last = p;
        }
        m.cls = C_BUILT;
    }

    // the firs: in woods, clear of the line, the houses and the water
    Rng r(77);
    auto free = [&](float x, float z, float dist) {
        for (int k = 0; k < 2; k++)
            for (size_t q = 0; q < w.track.p[k].size(); q += 3) {
                const vec3& p = w.track.p[k][q];
                if (std::hypot(p.x - x, p.z - z) < dist) return false;
            }
        for (const H& h : HOUSES)
            if (std::hypot(h.x - x, h.z - z) < 2.8f) return false;
        return std::hypot(21.f - x, 2.4f - z) > 4.f;
    };
    auto fir = [&](float x, float z, float s) {
        const float y = w.ground(x, z);
        if (y < 0.9f || !free(x, z, 2.9f)) return;
        w.firs.push_back({vec4(x, y, z, s), vec4(1.f, 0.f, 0.f, r.range(0.9f, 1.25f)), vec4(0.f, r.uniform(), r.range(0.f, TAU), 0.f)});
    };
    auto wood = [&](float x, float z, float rx, float rz, int n, float s) {
        for (int k = 0; k < n; k++) {
            const float a = r.range(0.f, TAU), d = std::sqrt(r.uniform());
            fir(x + std::cos(a) * d * rx, z + std::sin(a) * d * rz, s * r.range(0.8f, 1.2f));
        }
    };
    wood(52.f, -22.f, 6.f, 10.f, 34, 1.5f); wood(27.f, -26.f, 5.f, 12.f, 34, 1.5f); wood(56.f, -44.f, 5.f, 12.f, 36, 1.5f); wood(26.f, -48.f, 5.f, 9.f, 26, 1.5f);
    wood(72.f, -28.f, 9.f, 11.f, 60, 1.6f); wood(74.f, -2.f, 9.f, 9.f, 50, 1.6f); wood(70.f, 16.f, 6.f, 5.f, 16, 1.5f); wood(76.f, -56.f, 8.f, 12.f, 40, 1.5f);
    wood(-2.f, -46.f, 9.f, 4.f, 24, 1.5f); wood(8.f, -38.f, 10.f, 5.f, 26, 1.5f); wood(-18.f, -4.f, 4.f, 6.f, 12, 1.4f); wood(-14.f, -48.f, 7.f, 4.f, 16, 1.4f);
    wood(-68.f, -8.f, 9.f, 12.f, 60, 1.6f); wood(-74.f, -34.f, 14.f, 12.f, 70, 1.6f); wood(-96.f, 2.f, 9.f, 12.f, 60, 1.6f); wood(-56.f, -46.f, 14.f, 7.f, 50, 1.5f);
    wood(0.f, -74.f, 24.f, 5.f, 50, 1.4f); wood(-46.f, -70.f, 18.f, 7.f, 54, 1.4f); wood(56.f, -76.f, 12.f, 5.f, 20, 1.4f); wood(-88.f, -60.f, 16.f, 12.f, 60, 1.5f);
    wood(HILL.x, HILL.z, 7.f, 7.f, 10, 1.1f); wood(HILL.x - 6.f, HILL.z + 26.f, 12.f, 3.f, 12, 1.3f);
    wood(-60.f, 100.f, 24.f, 9.f, 70, 1.7f); wood(6.f, 104.f, 22.f, 8.f, 60, 1.7f); wood(70.f, 102.f, 24.f, 9.f, 70, 1.7f); wood(-104.f, 60.f, 10.f, 26.f, 40, 1.6f);
    wood(126.f, 40.f, 6.f, 24.f, 34, 1.6f);
}

// A cloud: round heads on a flat foot (or a long flat one), two tones; turned to the middle of the country.
void cloud(Mesh& m, float az, float dist, float y, float s, float flat, int seed) {
    Rng r((uint64_t)seed * 131u + 7u);
    m.cls = C_SKY;
    m.at = {std::sin(az) * dist, y, -std::cos(az) * dist};
    m.yaw = -az;
    m.scale = s;
    m.form = m.at;
    const float L = r.range(3.f, 4.4f);
    struct D { float x, r; } d[6];
    const int n = 5;
    for (int k = 0; k < n; k++) {
        const float u = (k + 0.5f) / n * 2.f - 1.f;
        d[k] = {u * L * 0.78f + r.range(-0.2f, 0.2f), (1.25f - 0.75f * std::fabs(u + r.range(-0.2f, 0.2f))) * flat};
    }
    const int N = 64;
    auto top = [&](float x) {
        float h = 0.f;
        const float e = 0.42f * flat; // (its ends, rounded)
        const float ex = std::fabs(x) - (L - e);
        h = ex < 0.f ? e : std::sqrt(std::max(0.f, e * e - ex * ex));
        for (int k = 0; k < n; k++) {
            const float q = d[k].r * d[k].r - (x - d[k].x) * (x - d[k].x) * flat * flat;
            if (q > 0.f) h = std::max(h, std::sqrt(q) + 0.12f * flat);
        }
        return h;
    };
    for (int k = 0; k < N; k++) {
        const float x0 = lerpf(-L, L, (float)k / N), x1 = lerpf(-L, L, (float)(k + 1) / N), h0 = top(x0), h1 = top(x1);
        const float e = 0.42f * flat, b0 = -std::sqrt(std::max(0.f, e * e - std::pow(std::max(0.f, std::fabs(x0) - (L - e)), 2.f))), b1 = -std::sqrt(std::max(0.f, e * e - std::pow(std::max(0.f, std::fabs(x1) - (L - e)), 2.f)));
        m.quad({x0, b0 * 0.55f, 0}, {x1, b1 * 0.55f, 0}, {x1, h1, 0}, {x0, h0, 0}, {0, 0, 1}, M_CLOUD);
        const size_t q = m.v.size() - 4;
        // (v: how high over its foot; u: along it)
        for (int j = 0; j < 4; j++) { m.v[q + j].v = (j < 2 ? (j ? b1 : b0) * 0.55f : j == 2 ? h1 : h0) / flat; m.v[q + j].u = (j == 0 || j == 3 ? x0 : x1); }
    }
}

Landscape make() {
    Landscape w;
    w.hill = HILL;
    layTrack(w.track);
    land(w);
    works(w);
    settle(w);
    toys(w);
    // every face turned as its normals say
    for (Mesh* m : {&w.land, &w.built, &w.tunnel, &w.fir, &w.loco, &w.coach, &w.balloon, &w.puff, &w.boat})
        for (size_t k = 0; k + 2 < m->i.size(); k += 3) {
            const Vtx &a = m->v[m->i[k]], &b = m->v[m->i[k + 1]], &c = m->v[m->i[k + 2]];
            if (dot(cross(b.p - a.p, c.p - a.p), a.n + b.n + c.n) < 0.f) std::swap(m->i[k + 1], m->i[k + 2]);
        }
    return w;
}

} // namespace

float Landscape::ground(float x, float z) const { return gridAt(grid, x, z); }

bool Landscape::hides(const vec3& eye, const vec3& at) const {
    for (int k = 1; k < 60; k++) {
        const vec3 p = lerp(at, eye, k / 60.f);
        if (k * length(eye - at) > 60.f * 2.f && ground(p.x, p.z) > p.y) return true;
    }
    return false;
}

const Landscape& landscape() {
    static const Landscape w = [] {
        Landscape o = make();
        Rng r(5);
        for (int k = 0; k < 11; k++) cloud(o.clouds, TAU * (k + r.range(0.2f, 0.8f)) / 11.f, r.range(250.f, 300.f), r.range(74.f, 128.f), r.range(8.f, 14.f), 1.f, k);
        for (int k = 0; k < 9; k++) cloud(o.clouds, TAU * (k + r.range(0.2f, 0.8f)) / 9.f, r.range(170.f, 215.f), r.range(56.f, 82.f), r.range(5.f, 8.f), 0.55f, 40 + k);
        for (int k = 0; k < 420; k++) {
            const float x = r.range(-112.f, 112.f), z = r.range(20.f, 88.f);
            if (o.ground(x, z) < -0.9f) o.glints.push_back({x, z, r.uniform()});
        }
        return o;
    }();
    return w;
}

} // namespace swiss
