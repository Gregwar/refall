// ISLANDS' reef: its ground along the route, what grows on it, the animals' shapes (see reef.hpp).
#include "worlds/islands/reef.hpp"

#include <algorithm>
#include <cmath>

namespace isl {

namespace {

float ss(float a, float b, float x) { return smoothstepf(a, b, x); }

struct MB {
    std::vector<float>& v;
    void vert(const vec3& p, const vec3& n, float a = 0.f, float b = 0.f) {
        const float f[8] = {p.x, p.y, p.z, n.x, n.y, n.z, a, b};
        v.insert(v.end(), f, f + 8);
    }
    void tri(const vec3& a, const vec3& b, const vec3& c, float ax = 0.f, float t0 = 0.f, float t1 = 0.f, float t2 = 0.f) {
        const vec3 n = normalize(cross(b - a, c - a));
        vert(a, n, ax, t0); vert(b, n, ax, t1); vert(c, n, ax, t2);
    }
};

// a surface of su x sv squares over [0, 1]^2, its normals its own
template <class F> void surface(MB& m, int su, int sv, float part, F at, bool flip = false) {
    // at(u, v, along) -> the point
    auto V = [&](int i, int j) {
        const float u = (float)i / su, v = (float)j / sv, e = 0.01f;
        float along = 0.f, dum;
        const vec3 p = at(u, v, along);
        const float u0 = std::max(0.f, u - e), u1 = std::min(1.f, u + e);
        auto normal = [&](float w) { return cross(at(u, std::min(1.f, w + e), dum) - at(u, std::max(0.f, w - e), dum), at(u1, w, dum) - at(u0, w, dum)); };
        vec3 n = normal(v);
        if (length(n) < 1e-6f) n = normal(v < 0.5f ? v + 0.03f : v - 0.03f); // (at a pole: the way it has beside it)
        n = normalize(n);
        m.vert(p, flip ? n * -1.f : n, part, along);
    };
    for (int j = 0; j < sv; j++)
        for (int i = 0; i < su; i++) {
            V(i, j); V(i + 1, j); V(i + 1, j + 1);
            V(i, j); V(i + 1, j + 1); V(i, j + 1);
        }
}

void branch(std::vector<float>& v, const vec3& a, const vec3& dir, float len, float r, int level, uint32_t h, float base) {
    const vec3 side = normalize(cross(dir, vec3(0.3f, 0.1f, 1.f))), up = cross(side, dir);
    const vec3 mid = a + dir * (len * 0.5f) + side * (len * 0.08f * (hashf(h) - 0.5f)), end = a + normalize(dir + vec3(0.f, 0.22f, 0.f)) * len;
    addTube(v, {a, mid, end}, {r, r * 0.85f, r * (level ? 0.7f : 0.35f)}, 5, 0.f, base, level ? base + 0.3f : 1.f);
    if (!level) return;
    const int n = level == 2 ? 4 : 3;
    for (int k = 0; k < n; k++) {
        const float an = TAU * ((float)k + 0.6f * hashf(h * 5u + (uint32_t)k)) / (float)n, open = 0.5f + 0.35f * hashf(h * 7u + (uint32_t)k);
        const vec3 d = normalize(dir * std::cos(open) + (side * std::cos(an) + up * std::sin(an)) * std::sin(open) + vec3(0.f, 0.25f, 0.f));
        branch(v, lerp(mid, end, 0.3f + 0.7f * hashf(h * 11u + (uint32_t)k)), d, len * (0.62f + 0.25f * hashf(h * 13u + (uint32_t)k)), r * 0.68f, level - 1, h * 31u + (uint32_t)k + 1u, base + 0.3f);
    }
}

void fan(MB& m, const vec3& a, float an, float len, float w, int level, uint32_t h) {
    const vec3 d(std::cos(an), std::sin(an), 0.f), s(-d.y, d.x, 0.f), b = a + d * len;
    const float w1 = w * 0.75f, z = 0.05f * std::sin(a.x * 6.f);
    const vec3 n = normalize(vec3(0.35f * a.x, 0.f, 1.f)), o(0.f, 0.f, z);
    for (const vec3& p : {a - s * w, a + s * w, b + s * w1, a - s * w, b + s * w1, b - s * w1}) m.vert(p + o, n, 0.f, 0.f);
    if (!level) return;
    const float k = 0.24f + 0.14f * hashf(h), k2 = 0.24f + 0.14f * hashf(h + 1u);
    fan(m, b, lerpf(an + k, PI * 0.5f, 0.06f), len * 0.86f, w1, level - 1, h * 3u + 5u);
    fan(m, b, lerpf(an - k2, PI * 0.5f, 0.06f), len * 0.86f, w1, level - 1, h * 3u + 7u);
}

} // namespace

std::vector<float> buildLife(int kind) {
    std::vector<float> v;
    MB m{v};
    switch (kind) {
    case R_BRAIN:
        surface(m, 22, 9, 0.f, [](float u, float w, float& al) {
            const float ph = TAU * u, th = w * PI * 0.56f;
            const vec3 d(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
            const float k = 1.f + 0.16f * (std::sin(d.x * 4.f + 1.f) * std::sin(d.z * 5.f) + 0.5f * std::sin(d.y * 7.f + d.x * 6.f));
            al = d.y;
            return vec3(d.x * 0.5f, d.y * 0.42f, d.z * 0.5f) * k;
        });
        break;
    case R_TABLE: {
        auto rim = [](float an) { return 0.5f * (0.86f + 0.1f * std::sin(an * 3.f + 0.7f) + 0.06f * std::sin(an * 7.f) + 0.035f * std::sin(an * 17.f)); };
        for (int side = 0; side < 2; side++)
            surface(m, 34, 5, 0.f, [&](float u, float w, float& al) {
                const float an = TAU * u, r = rim(an) * w;
                al = w;
                return vec3(std::cos(an) * r, 0.42f + 0.09f * w * w + 0.016f * w * std::sin(an * 9.f + w * 8.f) - (side ? 0.035f * (1.f - w * w * w) + 0.004f : 0.f), std::sin(an) * r);
            }, side == 1);
        addTube(v, {vec3(0.03f, -0.12f, 0.f), vec3(0.f, 0.16f, 0.02f), vec3(0.f, 0.375f, 0.f)}, {0.13f, 0.07f, 0.16f}, 9, 0.f, 0.f, 0.f);
        break;
    }
    case R_STAG:
        for (int k = 0; k < 4; k++) {
            const float an = TAU * k / 4.f + 0.5f;
            branch(v, vec3(std::cos(an) * 0.08f, -0.08f, std::sin(an) * 0.08f), normalize(vec3(std::cos(an) * 0.55f, 0.8f, std::sin(an) * 0.55f)), 0.36f, 0.04f, 2, 17u + (uint32_t)k * 101u, 0.f);
        }
        break;
    case R_FAN: fan(m, vec3(0.f, -0.06f, 0.f), PI * 0.5f, 0.2f, 0.02f, 6, 9u); break;
    case R_TUBE:
        for (int k = 0; k < 6; k++) {
            const float an = TAU * k / 6.f + 0.4f * hashf(k * 3u + 5u), r = k == 0 ? 0.03f : 0.17f, h = 0.5f + 0.5f * hashf(k * 7u + 2u), R = 0.075f + 0.03f * hashf(k * 11u);
            const vec3 b(std::cos(an) * r, -0.08f, std::sin(an) * r), t = b + vec3(std::cos(an) * 0.16f * h, h + 0.08f, std::sin(an) * 0.16f * h);
            addTube(v, {b, lerp(b, t, 0.5f) + vec3(0.f, 0.02f, 0.f), lerp(b, t, 0.9f), t}, {R * 0.7f, R, R * 1.08f, R * 1.12f}, 11, 0.f, 0.f, 1.f);
            addTube(v, {t, lerp(b, t, 0.7f)}, {R * 1.12f, R * 0.7f}, 11, 1.f, 1.f, 1.f);
        }
        break;
    case R_WHIP:
        for (int k = 0; k < 11; k++) {
            const float an = TAU * k / 11.f, l = 0.55f + 0.45f * hashf(k * 5u + 3u), o = 0.12f + 0.26f * hashf(k * 9u + 1u);
            const vec3 d(std::cos(an), 0.f, std::sin(an));
            std::vector<vec3> c;
            std::vector<float> r;
            for (int i = 0; i <= 5; i++) {
                const float t = i / 5.f;
                c.push_back(d * (0.03f + o * t * t) + vec3(0.f, l * t - 0.05f, 0.f));
                r.push_back(0.014f * (1.2f - 0.7f * t));
            }
            addTube(v, c, r, 4, 0.f, 0.f, 1.f);
        }
        break;
    case R_BOULDER: return buildMesh(M_ROCK);
    case R_HULL: return buildMesh(M_HULL);
    case R_FISH: {
        // 1 long, its head at x 0.5: a body in rings, a forked tail, two fins
        auto H = [](float x) { return 0.19f * std::pow(std::max(0.f, std::sin(PI * std::pow(1.f - x, 0.72f))), 0.75f) * (1.f - 0.25f * (1.f - x)) + 0.022f * (1.f - x); };
        surface(m, 12, 11, 0.f, [&](float u, float w, float& al) {
            const float an = TAU * u, h = H(w);
            al = w;
            return vec3(-0.36f + 0.86f * w, std::sin(an) * h, std::cos(an) * h * 0.42f);
        });
        const vec3 r(-0.33f, 0.f, 0.f);
        for (int s = -1; s <= 1; s += 2) {
            const float S = (float)s;
            m.tri(r + vec3(0.f, 0.02f * S, 0.f), vec3(-0.5f, 0.15f * S, 0.f), vec3(-0.42f, 0.f, 0.f), 2.f);
            m.tri(r + vec3(0.f, 0.02f * S, 0.f), vec3(-0.42f, 0.f, 0.f), r, 2.f);
            m.tri(vec3(0.22f, 0.15f * S, 0.f), vec3(-0.12f, 0.215f * S, 0.f), vec3(-0.2f, 0.1f * S, 0.f), 1.f, 0.5f, 0.4f, 0.3f);
        }
        break;
    }
    case R_TURTLE: {
        surface(m, 20, 12, 0.f, [](float u, float w, float& al) {
            const float ph = TAU * u, y = std::cos(PI * w), r = std::sin(PI * w);
            const float x = std::cos(ph) * r, z = std::sin(ph) * r;
            al = 0.f;
            const float rim = 1.f + 0.05f * std::exp(-y * y * 60.f);
            return vec3(x * 0.42f * (1.f - 0.08f * x) * rim, y * (y > 0.f ? 0.2f : 0.07f), z * 0.35f * (1.f - 0.14f * x) * rim);
        });
        surface(m, 10, 7, 3.f, [](float u, float w, float& al) { // the head
            const float ph = TAU * u, y = std::cos(PI * w), r = std::sin(PI * w);
            al = 0.f;
            return vec3(0.51f + std::cos(ph) * r * 0.14f, 0.03f + y * 0.085f, std::sin(ph) * r * 0.085f);
        });
        for (int s = -1; s <= 1; s += 2)
            for (int back = 0; back < 2; back++) {
                const vec3 a = back ? vec3(-0.32f, -0.02f, 0.2f * s) : vec3(0.26f, 0.f, 0.24f * s), d = back ? vec3(-0.22f, -0.02f, 0.16f * s) : vec3(-0.2f, -0.03f, 0.48f * s);
                const float c = back ? 0.08f : 0.115f;
                for (int face = 0; face < 2; face++)
                    surface(m, 4, 7, back ? 2.f : 1.f, [&](float u, float w, float& al) {
                        const float ch = c * std::sqrt(std::max(0.f, 1.f - w * w * 0.92f)) * (0.75f + 0.5f * w * (1.f - w) * 2.f);
                        al = w;
                        return a + d * w + vec3((u - 0.5f) * 2.f * ch + (back ? 0.f : 0.1f * std::sin(PI * w)), (face ? -0.012f : 0.012f) * std::sin(PI * u) * (1.f - w), 0.f);
                    }, face == 1);
            }
        break;
    }
    case R_RAY:
        // wings swept to their tips, a body between, a thin tail: 1 across
        for (int face = 0; face < 2; face++)
            surface(m, 12, 26, 0.f, [&](float u, float w, float& al) {
                const float z = w * 2.f - 1.f, a = std::fabs(z), lead = 0.26f - 0.42f * std::pow(a, 1.55f) + 0.02f * std::exp(-a * a * 90.f), trail = lerpf(-0.24f - 0.1f * std::pow(a, 2.4f) + 0.096f * std::sin(PI * a), lead - 0.012f, ss(0.72f, 1.f, a));
                const float th = 0.065f * std::pow(1.f - a, 0.8f) * std::sqrt(std::max(0.f, u * (1.f - u))) * 1.7f * (0.6f + 0.9f * std::exp(-a * a * 20.f));
                al = a;
                return vec3(lerpf(trail, lead, u), (face ? -0.7f : 1.f) * th, z * 0.5f);
            }, face == 1);
        for (int s = -1; s <= 1; s += 2) addTube(v, {vec3(0.24f, 0.f, 0.05f * s), vec3(0.31f, -0.005f, 0.055f * s), vec3(0.35f, -0.02f, 0.045f * s)}, {0.012f, 0.012f, 0.004f}, 5, 0.f, 0.f, 0.f);
        addTube(v, {vec3(-0.2f, 0.f, 0.f), vec3(-0.45f, 0.01f, 0.f), vec3(-0.8f, 0.f, 0.02f)}, {0.012f, 0.007f, 0.002f}, 5, 0.f, 0.f, 0.f);
        break;
    default: break;
    }
    return v;
}

// =====================================================================================================
// The ground
// =====================================================================================================

float reefLat(int col) {
    const float u = (float)col / (float)(REEF_COLS - 1) * 2.f - 1.f;
    return std::sinh(u * 2.3f) / std::sinh(2.3f) * 94.f;
}

namespace {

struct Bed { float h, reef, rock; };

// The ground at a point: s along the route, lat beside it, its absolute place (x, z).
Bed bedAt(double sAlong, float lat, float x, float z, uint32_t seed) {
    const float s = (float)sAlong, a = std::fabs(lat);
    // which side the reef rises on, how strongly
    const float t = ss(0.3f, 0.7f, noise2(s / 210.f, 3.5f, seed)) * 2.f - 1.f, k = t * (lat > 0.f ? 1.f : -1.f);
    const float up = std::max(k, 0.f), down = std::max(-k, 0.f);
    const float n1 = fbm2(x / 26.f, z / 26.f, seed + 1u, 4) - 0.5f, n2 = fbm2(x / 9.f, z / 9.f, seed + 2u, 3) - 0.5f;
    Bed b{};
    b.h = -13.5f + 3.f * (noise2(s / 95.f, 9.5f, seed) - 0.5f);
    // the reef: a slope in two steps, its top a few meters under the surface
    const float e = a + n1 * 22.f;
    b.h += up * (4.2f * ss(4.5f, 12.f, e) + 5.6f * ss(22.f, 34.f, e)) + (1.f - up - down) * 2.4f * ss(12.f, 34.f, e);
    // the drop-off: the floor bends down into the blue
    b.h -= down * (4.f * ss(12.f, 30.f, e) + 30.f * ss(26.f, 58.f, e));
    const float open = ss(2.5f, 9.f, a);
    b.h += (n1 * 3.4f + n2 * 1.3f) * open + n2 * 0.35f;
    b.reef = saturate(open * (0.36f + up * ss(4.f, 10.f, e) + 1.7f * std::max(0.f, n1 + 0.06f) + 0.5f * down * ss(14.f, 26.f, e)));
    // heads of coral rock standing on the sand, here and there
    const float C = 15.f, cx = std::floor(x / C), cz = std::floor(z / C);
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            const uint32_t h = hashu((uint32_t)(int)(cx + i) * 7919u + (uint32_t)(int)(cz + j) * 104729u + seed * 13u);
            if (hashf(h) > 0.62f) continue;
            const float px = (cx + i + 0.5f + 0.6f * (hashf(h + 1u) - 0.5f)) * C, pz = (cz + j + 0.5f + 0.6f * (hashf(h + 2u) - 0.5f)) * C;
            const float R = 2.2f + 3.6f * hashf(h + 3u) * hashf(h + 4u), d = std::sqrt((x - px) * (x - px) + (z - pz) * (z - pz)) / (R * (1.f + 0.9f * n2));
            if (d > 1.25f) continue;
            const float m = std::sqrt(ss(1.2f, 0.3f, d)) * ss(5.f, 10.f, a);
            b.h += m * R * (0.75f + 0.6f * hashf(h + 5u));
            b.reef = std::max(b.reef, m);
        }
    // (rough where it is reef: knobs and hollows)
    b.h += b.reef * (fbm2(x / 3.4f, z / 3.4f, seed + 5u, 2) - 0.45f) * 1.7f * open;
    b.h = std::min(b.h, -2.f + 0.6f * n2);
    b.rock = b.reef;
    return b;
}

} // namespace

void Reef::build(const Job& j, Seg& out) {
    const int R = REEF_ROWS, C = REEF_COLS;
    const double s0 = (double)out.k * REEF_LEN;
    const float ds = REEF_LEN / (float)(R - 1);
    const Job::Row mid = {0.5f * (j.rows[R / 2].x + j.rows[R / 2 + 1].x), 0.5f * (j.rows[R / 2].z + j.rows[R / 2 + 1].z), 0.f};
    std::vector<vec3> p((size_t)(R + 2) * C);
    std::vector<Bed> bd((size_t)(R + 2) * C);
    auto ground = [&](double s, float lat, float x, float z) {
        Bed b = bedAt(s, lat, (float)(x + j.ox), (float)(z + j.oz), j.seed);
        // the shelf of an island beside the route, its reef; a way kept open through it
        const float w = ss(10.f, 48.f, std::fabs(lat));
        if (w > 0.f)
            for (const Job::Near& n : j.near) {
                const float lx = x - n.x, lz = z - n.z;
                if (std::fabs(lx) > n.isl->ext || std::fabs(lz) > n.isl->ext) continue;
                const Ground g = groundAt(*n.isl, lx, lz);
                if (g.h <= b.h) continue;
                const float h = std::min(g.h, 1.f);
                b.reef = lerpf(b.reef, std::max(b.reef * 0.6f, g.reef), saturate((h - b.h) * w));
                b.rock = lerpf(b.rock, std::max(b.reef, g.rock), saturate((h - b.h) * w));
                b.h = lerpf(b.h, h, w);
            }
        return b;
    };
    for (int i = 0; i < R + 2; i++)
        for (int c = 0; c < C; c++) {
            const Job::Row& r = j.rows[i];
            const float lat = reefLat(c), x = r.x - std::sin(r.head) * lat, z = r.z + std::cos(r.head) * lat;
            const Bed b = ground(s0 + (double)((float)(i - 1) * ds), lat, x, z);
            bd[(size_t)i * C + c] = b;
            p[(size_t)i * C + c] = vec3(x - mid.x, b.h, z - mid.z);
        }
    auto P = [&](int i, int c) -> const vec3& { return p[(size_t)std::clamp(i, 0, R + 1) * C + std::clamp(c, 0, C - 1)]; };
    auto u8 = [](float f) { return (unsigned char)std::clamp((int)std::lround(f * 255.f), 0, 255); };
    out.v.resize((size_t)R * C);
    for (int i = 0; i < R; i++)
        for (int c = 0; c < C; c++) {
            const int I = i + 1;
            const vec3& q = P(I, c);
            vec3 n = normalize(cross(P(I, c + 1) - P(I, c - 1), P(I + 1, c) - P(I - 1, c)));
            if (n.y < 0.f) n = n * -1.f;
            const float avg = 0.25f * (P(I - 1, c).y + P(I + 1, c).y + P(I, c - 1).y + P(I, c + 1).y);
            const float avg2 = 0.5f * (P(I, c - 3).y + P(I, c + 3).y);
            const float ao = (1.f - 0.45f * saturate((avg - q.y) * 1.6f)) * (1.f - 0.4f * saturate((avg2 - q.y) * 0.35f));
            const Bed& b = bd[(size_t)I * C + c];
            const float steep = ss(0.25f, 0.5f, 1.f - n.y);
            ReefVert& o = out.v[(size_t)i * C + c];
            o = {q.x, q.y, q.z, {u8(n.x * 0.5f + 0.5f), u8(n.y * 0.5f + 0.5f), u8(n.z * 0.5f + 0.5f), 0}, {u8(b.reef), u8(std::max(b.rock, steep)), u8(ao), 0}};
        }
    // ---- what grows there
    uint32_t h = hashu((uint32_t)(out.k * 2654435761LL) ^ j.seed * 77u);
    auto rnd = [&] { h = hashu(h + 0x9E3779B9u); return (float)(h & 0xFFFFFF) / 16777216.f; };
    auto range = [&](float a, float b) { return a + (b - a) * rnd(); };
    const vec3 tones[] = {vec3(0.62f, 0.36f, 0.15f), vec3(0.72f, 0.56f, 0.24f), vec3(0.58f, 0.24f, 0.48f), vec3(0.85f, 0.32f, 0.26f), vec3(0.34f, 0.48f, 0.34f), vec3(0.88f, 0.60f, 0.40f)};
    const int tries = 760;
    for (int n = 0; n < tries; n++) {
        const float u = rnd(), v = rnd(), sg = rnd() < 0.5f ? -1.f : 1.f;
        const float lat = sg * (0.6f + 50.f * std::pow(rnd(), 1.7f));
        const float fi = 1.f + u * (float)(R - 1);
        const int i0 = std::min((int)fi, R - 1);
        const float f = fi - (float)i0;
        const Job::Row &ra = j.rows[i0], &rb = j.rows[i0 + 1];
        const float hd = lerpf(ra.head, rb.head, f), x = lerpf(ra.x, rb.x, f) - std::sin(hd) * lat, z = lerpf(ra.z, rb.z, f) + std::cos(hd) * lat;
        const double s = s0 + (double)(u * REEF_LEN);
        const Bed b = ground(s, lat, x, z);
        const float a = std::fabs(lat);
        if (b.h > -1.6f) continue;
        const float bx = ground(s, lat, x + 0.8f, z).h, bz = ground(s, lat, x, z + 0.8f).h;
        const vec3 nr = normalize(vec3(b.h - bx, 0.8f, b.h - bz));
        const vec3 up = normalize(vec3(nr.x * 0.6f, 1.f, nr.z * 0.6f));
        // (turned about its own axis, leaning with the ground)
        const vec3 ax = cross(vec3(0, 1, 0), up);
        const float al = length(ax);
        const Q q = qMul(al > 1e-3f ? qAxis(ax, std::asin(std::min(1.f, al))) : Q{}, qYaw(rnd() * TAU));
        auto put = [&](int kind, const vec3& sc, const vec3& col, float sink = 0.05f) {
            // (the ground about its foot in its shade)
            const float rs = 0.42f * sc.x + 0.5f;
            for (int I = 0; I < R; I++)
                for (int c = 0; c < C; c++) {
                    ReefVert& g = out.v[(size_t)I * C + c];
                    const float dx = g.x - (x - mid.x), dz = g.z - (z - mid.z), d2 = (dx * dx + dz * dz) / (rs * rs);
                    if (d2 < 4.f) g.m[2] = (unsigned char)((float)g.m[2] * (1.f - 0.5f * std::exp(-d2)));
                }
            out.life.push_back({kind, inst(kind, vec3(x - mid.x, b.h - sink * sc.y, z - mid.z), sc, q, col, rnd(), rnd())});
        };
        const float tall = ss(2.f, 9.f, a); // (what is near the way stays low)
        const vec3 col = tones[(int)(rnd() * 5.99f)] * range(0.8f, 1.2f);
        if (b.reef > 0.38f) {
            if (rnd() > 0.35f + 0.65f * b.reef) continue;
            if (v < 0.27f) { const float w = range(0.7f, 2.1f) * (0.5f + 0.5f * tall); put(R_BRAIN, vec3(w, w * range(0.8f, 1.1f), w), col); }
            else if (v < 0.47f && nr.y > 0.74f) { const float w = range(1.4f, 3.4f) * (0.4f + 0.6f * tall); put(R_TABLE, vec3(w, w * range(0.5f, 0.75f), w), lerp(vec3(0.52f, 0.33f, 0.14f), vec3(0.3f, 0.27f, 0.42f), rnd()), 0.14f); }
            else if (v < 0.67f) { const float w = range(0.9f, 1.9f) * (0.5f + 0.5f * tall); put(R_STAG, vec3(w), lerp(vec3(0.85f, 0.58f, 0.24f), vec3(0.5f, 0.45f, 0.85f), rnd() < 0.3f ? 1.f : 0.f)); }
            else if (v < 0.76f) { const float w = range(1.f, 2.2f) * (0.5f + 0.5f * tall); put(R_FAN, vec3(w), rnd() < 0.5f ? vec3(0.42f, 0.1f, 0.36f) : vec3(0.68f, 0.3f, 0.1f)); }
            else if (v < 0.85f) { const float w = range(0.7f, 1.5f) * (0.5f + 0.5f * tall); put(R_TUBE, vec3(w), rnd() < 0.5f ? vec3(0.62f, 0.44f, 0.1f) : vec3(0.42f, 0.2f, 0.42f)); }
            else if (v < 0.93f) { const float w = range(0.9f, 1.8f) * (0.5f + 0.5f * tall); put(R_WHIP, vec3(w), vec3(0.44f, 0.3f, 0.2f)); }
            else { const float w = range(0.8f, 2.6f) * (0.4f + 0.6f * tall); put(R_BOULDER, vec3(w, w * 0.8f, w), vec3(0.4f), -0.12f); }
        } else if (rnd() < 0.24f) {
            const float w = range(0.4f, 1.5f) * (0.4f + 0.6f * tall);
            if (v < 0.36f) put(R_BOULDER, vec3(w, w * 0.7f, w), vec3(0.4f), -0.1f);
            else if (v < 0.54f) put(R_WHIP, vec3(w * 0.9f), vec3(0.4f, 0.32f, 0.2f));
            else if (v < 0.72f) put(R_STAG, vec3(w * 1.1f), vec3(0.85f, 0.58f, 0.24f));
            else put(R_BRAIN, vec3(w * 0.9f), col);
        }
    }
    out.o = vec3(mid.x, 0.f, mid.z);
}

Reef::Reef() {
    worker_ = std::thread([this] {
        for (;;) {
            Job j;
            {
                std::unique_lock<std::mutex> l(mu_);
                cv_.wait(l, [&] { return quit_ || !jobs_.empty(); });
                if (quit_) return;
                j = std::move(jobs_.front());
                jobs_.pop_front();
            }
            build(j, *j.seg);
            std::lock_guard<std::mutex> l(mu_);
            done_.push_back(j.seg);
        }
    });
}
Reef::~Reef() {
    {
        std::lock_guard<std::mutex> l(mu_);
        quit_ = true;
        jobs_.clear();
    }
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
}

void Reef::reset(uint64_t seed) {
    std::lock_guard<std::mutex> l(mu_);
    jobs_.clear();
    segs.clear();
    done_.clear();
    seed_ = hashu((uint32_t)seed + 991u) % 100000u;
}

void Reef::rebase(float dx, float dz) {
    for (auto& g : segs) { g->o.x -= dx; g->o.z -= dz; }
}

void Reef::update(const Archipelago& w, double s, float behind, float ahead) {
    {
        std::lock_guard<std::mutex> l(mu_);
        for (auto& g : done_) {
            g->ready = g->fresh = true;
            // (its middle where the route is now: the local origin may have moved since)
            const RoutePt r = w.route(((double)g->k + 0.5) * REEF_LEN);
            g->o = vec3(r.x, 0.f, r.z);
        }
        done_.clear();
    }
    const long long k0 = (long long)std::floor((s - behind) / REEF_LEN), k1 = std::min(k0 + REEF_SLOTS - 2, (long long)std::floor((s + ahead) / REEF_LEN));
    segs.erase(std::remove_if(segs.begin(), segs.end(), [&](const std::shared_ptr<Seg>& g) { return g->k < k0 || g->k > k1; }), segs.end());
    for (long long k = k0; k <= k1; k++) {
        if (k < 0 || std::any_of(segs.begin(), segs.end(), [&](const std::shared_ptr<Seg>& g) { return g->k == k; })) continue;
        Job j;
        j.seg = std::make_shared<Seg>();
        j.seg->k = k;
        // (a buffer none of the others has)
        for (int c = 0; c < REEF_SLOTS && j.seg->slot < 0; c++)
            if (std::none_of(segs.begin(), segs.end(), [&](const std::shared_ptr<Seg>& g) { return g->slot == c; })) j.seg->slot = c;
        j.seed = seed_;
        j.ox = w.ox;
        j.oz = w.oz;
        for (int i = 0; i < REEF_ROWS + 2; i++) {
            const RoutePt r = w.route((double)k * REEF_LEN + (double)((float)(i - 1) * REEF_LEN / (float)(REEF_ROWS - 1)));
            j.rows[i] = {r.x, r.z, r.head};
        }
        const vec3 c(j.rows[REEF_ROWS / 2].x, 0.f, j.rows[REEF_ROWS / 2].z);
        for (const auto& I : w.islands)
            if (std::fabs(I->x - c.x) < I->ext + 120.f && std::fabs(I->z - c.z) < I->ext + 120.f) j.near.push_back({I, I->x, I->z});
        segs.push_back(j.seg);
        std::lock_guard<std::mutex> l(mu_);
        jobs_.push_back(std::move(j));
        cv_.notify_one();
    }
}

float Reef::height(double s, float lat) const {
    const long long k = (long long)std::floor(s / REEF_LEN);
    for (const auto& g : segs) {
        if (g->k != k || !g->ready) continue;
        const float r = (float)((s - (double)k * REEF_LEN) / REEF_LEN) * (float)(REEF_ROWS - 1);
        const int i = std::clamp((int)r, 0, REEF_ROWS - 2);
        const float u = std::asinh(lat / 94.f * std::sinh(2.3f)) / 2.3f, cf = (u * 0.5f + 0.5f) * (float)(REEF_COLS - 1);
        const int c = std::clamp((int)cf, 0, REEF_COLS - 2);
        auto H = [&](int a, int b) { return g->v[(size_t)a * REEF_COLS + b].y; };
        const float fr = saturate(r - (float)i), fc = saturate(cf - (float)c);
        return lerpf(lerpf(H(i, c), H(i, c + 1), fc), lerpf(H(i + 1, c), H(i + 1, c + 1), fc), fr);
    }
    return -100.f;
}

} // namespace isl
