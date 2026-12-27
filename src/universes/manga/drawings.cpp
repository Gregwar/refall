// MANGA: its drawings. Places of a town by the sea, a season of it: a hill and its great cloud, a train over the
// paddies, a shrine's stairs, a level crossing, a cat on a wall... Board units, y up, each in its panel's own frame from its
// lower left corner; the hill lies in the page's, so that it can come out over both sides of it.
#include <algorithm>
#include <cmath>

#include "layout.hpp"
#include "universes/manga/manga.hpp"

using namespace manga;

namespace {
float ease(float t) { t = saturate(t); return t * t * (3.f - 2.f * t); }
float frac(float x) { return x - std::floor(x); }
float h01(uint64_t s) { return (float)(splitmix64(s) >> 40) / 16777216.f; }
vec3 rgb(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
float crest(float x) { return -7.5f + 2.3f * std::exp(-(x + 17.f) * (x + 17.f) / 120.f) + 0.18f * std::sin(x * 0.55f) - 0.028f * (x + 15.f); }
constexpr float HORIZON = -5.6f;
const char* RAMEN = "\xE3\x83\xA9\xE3\x83\xBC\xE3\x83\xA1\xE3\x83\xB3"; // ramen
const char* COFFEE = "\xE3\x82\xB3\xE3\x83\xBC\xE3\x83\x92\xE3\x83\xBC"; // coffee
const char* BREAD = "\xE3\x83\x91\xE3\x83\xB3"; // bread
const char* TOBACCO = "\xE3\x82\xBF\xE3\x83\x90\xE3\x82\xB3"; // tobacco
const char* BUS = "\xE3\x83\x90\xE3\x82\xB9"; // bus
} // namespace

vec3 MangaUniverse::lit(unsigned c) const { return rgb(c) * K(AMB); }
vec3 MangaUniverse::shd(unsigned c) const { return rgb(c) * K(SHD); }

void MangaUniverse::sky(float x0, float y0, float x1, float y1, float dusk, float tone) {
    Paint k;
    k.kind = SKY;
    k.p[0] = dusk;
    k.p[1] = tone;
    const float uv[8] = {x0, 0, x1, 0, x1, 1, x0, 1};
    quad(X({x0, y1}), X({x1, y1}), X({x1, y0}), X({x0, y0}), k, uv);
    k.kind = FLAT;
    k.c = lerp(K(S3), K(D3), dusk);
    quad(X({x0, y0}), X({x1, y0}), X({x1, y0 - 30.f}), X({x0, y0 - 30.f}), k);
}

// A great cloud: its base's middle, its width, its height.
void MangaUniverse::heap(float cx, float cy, float w, float h, uint64_t seed, float haze) {
    struct P { V2 c; float r, h; uint64_t q; };
    P ps[72];
    const int n = low_ ? 46 : 72;
    for (int i = 0; i < n; i++) {
        const uint64_t q = splitmix64(seed * 131 + i * 7);
        const float t = std::pow((i + 0.5f) / n, 0.85f), hh = 1.f - t;
        const float wd = w * 0.5f * (0.20f + 0.80f * std::pow(t, 0.75f)) * (1.f + 0.24f * std::sin(hh * 9.f + (float)(seed % 7)));
        const float x = h01(q) * 2.f - 1.f, r = w * (0.09f + 0.11f * h01(q + 1)) * (0.62f + 0.75f * t);
        ps[i] = {{cx + w * 0.07f * std::sin(hh * 4.f + (float)(seed % 5)) + x * wd, cy + h * hh * (1.f - 0.20f * x * x) + 0.05f * r * std::sin(time_ * 0.35f + (float)(q % 9))}, r, hh, q};
    }
    std::sort(ps, ps + n, [](const P& a, const P& b) { return a.h > b.h; });
    for (int i = 0; i < n; i++) puff(ps[i].c, ps[i].r, 0.30f + 0.62f * ps[i].h, h01(ps[i].q + 5) * 8.f, saturate(haze + 0.55f * smoothstepf(0.16f, 0.f, ps[i].h)));
}

// A clump of leaves: a dark mass, its lit clumps over it, leaves ticked along their rims.
void MangaUniverse::leaves(const V2& c, float r, uint64_t seed, unsigned col, float dark) {
    auto clump = [&](const V2& m, float q, uint64_t s, const vec3& k, float tone, float line) {
        Pts p;
        const int n = 20;
        for (int i = 0; i < n; i++) {
            const float a = i * TAU / n, w = 1.f + 0.13f * std::sin(a * 5.f + (float)(s % 7)) + 0.10f * (h01(s + i) - 0.5f);
            const V2 sw{0.03f * r * std::sin(windT_ * 1.6f + m.x + i), 0.f};
            p.push_back(m + polar(a, q * w) + sw);
            p.push_back(m + polar(a + 0.5f * TAU / n, q * w * 0.90f) + sw);
        }
        shape(p, k, tone, line);
    };
    clump(c, r, seed, shd(col), dark, 1.5f);
    for (int i = 0; i < 6; i++) {
        const uint64_t s = splitmix64(seed * 31 + i);
        const V2 m = c + V2{(h01(s) - 0.42f) * r * 1.15f, (h01(s + 1) - 0.36f) * r * 1.1f};
        const float q = r * (0.30f + 0.18f * h01(s + 2));
        clump(m, q, s, lerp(shd(col), lit(col), 0.45f + 0.55f * h01(s + 3)), dark * 0.35f, 1.0f);
        for (int j = 0; j < 4; j++) {
            const V2 t = m + polar(-2.4f + 0.5f * j, q * 0.65f);
            pen({t, t + V2{0.10f * r, -0.05f * r}, t + V2{0.17f * r, 0.f}}, 1.0f, 1);
        }
    }
}

// A house from its street: walls, a tiled roof, a window.
void MangaUniverse::house(float x, float y, float w, float h, uint64_t s, float far) {
    const unsigned W[4] = {0xf4ead8, 0xe6ddd0, 0xf2e2d8, 0xdfe6e4}, R[4] = {0x5c6c8c, 0x8c5a50, 0x66707a, 0x4f6a72};
    const vec3 haze = K(S3);
    const vec3 wall = lerp(lit(W[s % 4]), haze, far), roof = lerp(shd(R[s / 4 % 4]), haze, far);
    const float ln = 1.5f * (1.f - 0.6f * far);
    box(x, y, x + w, y + h, wall, 0.f, ln);
    box(x, y, x + 0.24f * w, y + h, lerp(shd(W[s % 4]), haze, far), 0.30f * (1.f - far), 0.f);
    shape({{x - 0.10f * w, y + h}, {x + 0.14f * w, y + h * 1.45f}, {x + 0.86f * w, y + h * 1.45f}, {x + 1.10f * w, y + h}}, roof, far > 0.5f ? 0.45f : 0.72f, ln);
    if (far < 0.6f)
        for (int i = 1; i < 6; i++) { const float u = i / 6.f; pen({{lerpf(x - 0.10f * w, x + 1.10f * w, u), y + h}, {lerpf(x + 0.14f * w, x + 0.86f * w, u), y + h * 1.45f}}, 0.9f, 0); }
    for (int i = 0; i < 2; i++) {
        const float a = x + (0.34f + 0.32f * i) * w;
        box(a, y + 0.38f * h, a + 0.20f * w, y + 0.76f * h, lerp((s + i) % 3 ? shd(0x8fb4d0) : K(SUN), haze, far), (s + i) % 3 ? 0.5f : 0.f, ln * 0.8f);
        if (far < 0.6f) pen({{a + 0.10f * w, y + 0.38f * h}, {a + 0.10f * w, y + 0.76f * h}}, 0.9f, 0);
    }
}

void MangaUniverse::wires(const Pts& a, const Pts& b, float sag) {
    for (size_t i = 0; i < a.size(); i++) {
        Pts l;
        for (int j = 0; j <= 22; j++) {
            const float u = j / 22.f;
            l.push_back(mix(a[i], b[i], u) - V2{0.f, (sag + 0.04f * std::sin(time_ * 1.1f + i * 2.f) * wind_) * 4.f * u * (1.f - u)});
        }
        pen(l, 1.4f, 0);
    }
}

// A pole, its arms, insulators, transformer (s: its size).
void MangaUniverse::pole(float x, float y0, float y1, float s) {
    const vec3 c = lit(0x9a958c), d = shd(0x8a857c);
    box(x - 0.13f * s, y0, x + 0.13f * s, y1, c, 0.f, 1.5f);
    box(x - 0.13f * s, y0, x - 0.01f * s, y1, d, 0.45f, 0.f);
    for (int i = 0; i < 2; i++) {
        const float y = y1 - (0.55f + 1.05f * i) * s, w = (1.25f + 0.1f * i) * s;
        box(x - w, y - 0.09f * s, x + w, y + 0.09f * s, d, 0.55f, 1.3f);
        for (int j = -1; j <= 1; j += 2) box(x + j * 0.8f * w - 0.08f * s, y + 0.09f * s, x + j * 0.8f * w + 0.08f * s, y + 0.34f * s, lit(0xf2efe6), 0.f, 1.1f);
    }
    box(x + 0.2f * s, y1 - 3.85f * s, x + 0.95f * s, y1 - 2.45f * s, lit(0xa8a8a4), 0.f, 1.5f);
    box(x + 0.2f * s, y1 - 3.85f * s, x + 0.45f * s, y1 - 2.45f * s, d, 0.45f, 0.f);
}

// The umbrella: from the hand along `ang` (0 up), its radius, how open it is.
void MangaUniverse::umbrella(const V2& hand, float ang, float r, float open) {
    const float spin = 0.4f + 0.15f * windT_ * open;
    const float o = ease(open);
    const vec3 n = normalize(vec3(std::sin(ang), std::cos(ang), 0.30f));
    const vec3 e1 = normalize(cross(vec3(0, 0, 1), n)), e2 = cross(n, e1);
    const float len0 = r * 1.28f, R = r * lerpf(0.085f, 1.f, o), H = lerpf(r * 1.05f, r * 0.44f, o);
    const V2 top{hand.x + n.x * len0, hand.y + n.y * len0};
        const V2 base{top.x - n.x * H, top.y - n.y * H}; // the rim's middle
    auto P = [&](float phi, float q, float& z) {
        const float s = std::sin(q * 1.25f) / std::sin(1.25f), h = (std::cos(q * 1.25f) - std::cos(1.25f)) / (1.f - std::cos(1.25f)) * H;
        const vec3 v = (e1 * std::cos(phi) + e2 * std::sin(phi)) * (s * R) + n * h;
        z = v.z;
        return V2{base.x + v.x, base.y + v.y};
    };
    pen({{hand.x - n.x * r * 0.20f, hand.y - n.y * r * 0.20f}, {top.x + n.x * r * 0.08f, top.y + n.y * r * 0.08f}}, std::max(1.6f, r * k_ * 45.f * 0.05f), 0);
    int order[8];
    float zs[8];
    for (int i = 0; i < 8; i++) { order[i] = i; P(spin + (i + 0.5f) * TAU / 8.f, 0.9f, zs[i]); }
    std::sort(order, order + 8, [&](int a, int b) { return zs[a] < zs[b]; });
    const vec3 L = normalize(vec3(0.75f, 0.6f, 0.35f));
    for (int g : order) {
        const float p0 = spin + g * TAU / 8.f, mid = p0 + TAU / 16.f;
        const int M = 5, N = 4;
        float z;
        Pts out;
        for (int i = 0; i <= M; i++) out.push_back(P(p0, i / (float)M, z));
        for (int j = 1; j < N; j++) out.push_back(P(p0 + j * TAU / 8.f / N, 1.f - 0.075f * std::sin(PI * j / N), z));
        for (int i = M; i >= 1; i--) out.push_back(P(p0 + TAU / 8.f, i / (float)M, z));
        const vec3 nn = normalize((e1 * std::cos(mid) + e2 * std::sin(mid)) * 0.8f + n * 0.6f);
        const bool inside = zs[g] < -0.02f * R;
        const float li = dot(nn, L);
        const float dk = inside ? 0.75f : li > 0.45f ? 0.f : li > 0.f ? 0.28f : 0.5f;
        shape(out, K(RED) * lerp(K(AMB), K(SHD), dk > 0.f ? 0.8f : 0.f), dk, 1.5f);
    }
}

// The girl, seen from behind, small, an umbrella in her hand (0 shut at her side .. 1 open over her shoulder).
void MangaUniverse::girl(const V2& feet, float k, float wind, float umb) {
    const V2 org = org_;
    const float k0 = k_, t = windT_;
    org_ = V2{org_.x + feet.x * k_, org_.y + feet.y * k_};
    k_ *= k;
    const vec3 skin = shd(0xf4cfb4), skinL = lit(0xf8d8c0), shirt = lit(0xfaf9f4), shirtD = shd(0xeef0f6), navy = shd(0x46578c), navyL = lit(0x5468a0), hairC = shd(0x3a2e38);
    const float ra = ease(umb), sway = std::sin(t * 2.f);
    auto arm = [&](float side, float a1, float a2) {
        const V2 s{side * 7.2f, 79.4f}, e = s + V2{std::sin(a1), -std::cos(a1)} * 13.4f, h = e + V2{std::sin(a2), -std::cos(a2)} * 13.f;
        shape(limb({s, mix(s, e, 0.5f), e, mix(e, h, 0.4f), h}, {2.2f, 2.f, 1.6f, 1.6f, 1.2f}), side > 0 ? skinL : skin, side > 0 ? 0.f : 0.18f, 1.2f);
        const V2 c = s + V2{std::sin(a1), -std::cos(a1)} * 7.f;
        shape(limb({s + V2{-side * 1.4f, 1.8f}, mix(s, c, 0.55f), c}, {2.8f, 3.8f, 3.6f}), side > 0 ? shirt : shirtD, side > 0 ? 0.f : 0.22f, 1.3f);
        return h;
    };
    // shoes, socks, what shows of her legs under a long skirt
    for (int i = -1; i <= 1; i += 2) {
        const float x = i * 3.4f + 0.4f;
        shape(limb({{x, 24.f}, {x + i * 0.2f, 18.f}, {x, 9.f}}, {2.8f, 2.9f, 1.8f}), skin, 0.15f, 1.2f);
        shape(limb({{x, 13.f}, {x, 8.f}, {x, 4.f}}, {2.3f, 1.9f, 1.8f}), lit(0xf6f6f2), 0.f, 1.1f);
        shape(curve({{x - 2.1f, 4.6f}, {x - 2.5f, 1.8f}, {x - 1.8f, -0.4f}, {x + 1.9f, -0.4f}, {x + 2.5f, 1.8f}, {x + 2.1f, 4.6f}}, true, "!    !", 3), shd(0x503830), 1.f, 1.2f);
    }
    // the skirt, below the knee, pleated, its hem in the wind
    {
        const int n = 10;
        auto hem = [&](float u) { const float x = -1.f + 2.f * u, w = std::sin(t * 3.f - u * 5.f); return V2{x * (11.f + 1.6f * wind) + wind * (4.6f + 1.8f * w), 20.f + 0.8f * x * x + wind * (2.4f * u + 1.2f * u * w)}; };
        auto waist = [&](float u) { return V2{(-1.f + 2.f * u) * 5.6f, 61.5f}; };
        Pts p;
        for (int i = 0; i <= n; i++) p.push_back(waist(i / (float)n));
        p.push_back(mix(waist(1.f), hem(1.f), 0.35f) + V2{1.5f, 0.f});
        for (int i = n; i >= 0; i--) p.push_back(hem(i / (float)n) + V2{0.f, i % 2 ? -0.6f : 0.6f});
        p.push_back(mix(waist(0.f), hem(0.f), 0.35f) - V2{1.5f, 0.f});
        shape(p, navy, 0.72f, 1.5f);
        for (int i = 1; i < n; i += 2) {
            const float a = i / (float)n, b = (i + 1.f) / n;
            shape({waist(a) - V2{0, 1.f}, waist(b) - V2{0, 1.f}, hem(b) + V2{0.f, 0.5f}, hem(a)}, lerp(navy, navyL, 0.3f + 0.7f * a), 0.45f, 0.f);
            pen({waist(b), mix(waist(b), hem(b), 0.5f), hem(b)}, 1.0f, 2);
        }
    }
    arm(-1.f, -0.18f - 0.10f * wind, -0.08f - 0.12f * wind);
    shape(curve({{-2.4f, 84.4f}, {-7.6f, 81.2f}, {-7.4f, 74.f}, {-6.6f, 66.f}, {-5.9f, 60.6f}, {5.9f, 60.6f}, {7.0f, 66.f}, {7.6f, 74.f}, {7.6f, 81.2f}, {2.4f, 84.4f}}, true, "!   !!   !", 4), shirt, 0.f, 1.4f);
    shape(curve({{-7.4f, 80.f}, {-7.4f, 74.f}, {-6.6f, 66.f}, {-5.9f, 60.8f}, {-2.4f, 60.8f}, {-3.4f, 70.f}, {-2.2f, 80.f}}, true, "!  !!  ", 3), shirtD, 0.22f, 0.f);
    for (int i = 0; i < 3; i++) pen({{-3.4f + 3.2f * i, 61.4f}, {-2.6f + 2.9f * i, 65.f}, {-3.0f + 2.8f * i, 69.5f}}, 1.0f, 2);
    shape({{-6.4f, 82.6f}, {6.4f, 82.6f}, {7.0f, 71.8f}, {-6.9f, 71.8f}}, navy, 0.72f, 1.3f);
    pen({{-5.6f, 81.f}, {-5.9f, 73.2f}, {5.9f, 73.2f}, {5.4f, 81.f}}, 0.8f, 0);
    // her arm and the umbrella, then her hair over it
    const float a1 = lerpf(0.22f, 0.55f, ra), a2 = lerpf(0.02f, 2.75f, ra);
    const V2 e = V2{7.2f, 79.4f} + V2{std::sin(a1), -std::cos(a1)} * 13.4f, h = e + V2{std::sin(a2), -std::cos(a2)} * 13.f;
    arm(1.f, a1, a2);
    umbrella(h, lerpf(2.95f, 0.30f + 0.05f * sway, ra), 38.f, umb);
    disc(h, 1.7f, skinL, 0.f, 1.0f);
    {
        const float blow = 0.10f + 1.0f * wind;
        auto lock = [&](float x, float y, float L, float w, float a0, float a1, float ph, float tone) {
            Pts l, r;
            V2 p{x, 92.6f + y};
            for (int i = 0; i <= 9; i++) {
                const float u = i / 9.f, a = lerpf(a0, a1, std::pow(u, 0.62f)) + (0.08f + 0.24f * wind) * u * std::sin(t * 3.f + ph - u * 3.6f);
                const V2 d{std::sin(a), -std::cos(a)}, nn{d.y, -d.x};
                const float wd = w * 0.5f * std::pow(std::sin(PI * (0.34f + 0.66f * u)), 0.62f);
                l.push_back(p + nn * wd);
                r.push_back(p - nn * wd);
                p = p + d * (L / 9.f);
            }
            l.insert(l.end(), r.rbegin(), r.rend());
            shape(l, hairC, tone, 1.0f);
        };
        for (int i = 0; i < 11; i++) {
            const float u = i / 10.f, r = h01(i * 3 + 1);
            lock(-5.6f + 11.2f * u, -0.5f - 2.5f * std::fabs(u - 0.5f) + 1.5f * r, 33.f + 8.f * r, 7.8f - 1.6f * r, 0.3f * (u - 0.5f), blow + lerpf(-0.32f, 0.32f, u), i * 1.1f, i % 3 == 1 ? 0.72f : 1.f);
        }
        Pts cap;
        for (V2 q : curve({{0.6f, 8.5f}, {-4.6f, 7.0f}, {-7.6f, 2.6f}, {-7.9f, -3.f}, {-8.4f, -8.8f}, {-5.2f, -7.f}, {-3.4f, -11.2f}, {-0.6f, -7.6f}, {1.8f, -11.8f}, {4.0f, -7.4f}, {7.4f, -9.4f}, {7.7f, -3.f}, {7.8f, 2.8f}, {5.4f, 7.0f}}, true, "    ! ! ! !", 4)) {
            const float d = saturate((-2.f - q.y) / 9.f);
            cap.push_back({q.x + d * blow * 4.6f, 92.6f + q.y + d * blow * 1.4f});
        }
        shape(cap, hairC, 1.f, 1.2f);
        for (int i = 0; i < 7; i++) { // its shine, left white
            const float u = i / 6.f, x = -4.8f + 9.6f * u, y = 95.6f - 1.7f * (2.f * u - 1.f) * (2.f * u - 1.f), q = 1.2f + 1.2f * h01(i * 13 + 5);
            shape({{x - 0.35f, y + q}, {x + 0.35f, y + q}, {x * 1.05f, y - q}}, lerp(hairC, K(PAPER), 0.75f), 0.f, 0.f);
        }
    }
    org_ = org;
    k_ = k0;
}

// A white bird: a body, two long wings (flap -1 .. 1).
void MangaUniverse::bird(const V2& c, float k, float b, float fl) {
    auto P = [&](float x, float y) { return V2{c.x + (x * std::cos(b) - y * std::sin(b)) * k, c.y + (x * std::sin(b) + y * std::cos(b)) * k}; };
    for (int d = -1; d <= 1; d += 2) {
        const float el = 0.42f + 0.34f * fl, ti = 0.18f + 0.8f * fl;
        shape(curve({P(0.f, 0.10f), P(d * 0.75f, el), P(d * 1.95f, ti), P(d * 1.0f, el - 0.20f), P(d * 0.12f, -0.12f)}, true, "  !", 4), lit(0xffffff), d < 0 ? 0.18f : 0.f, 1.2f);
    }
    shape(curve({P(-0.16f, 0.f), P(0.f, 0.24f), P(0.16f, 0.f), P(0.f, -0.42f)}, true, "", 3), lit(0xf4f4f0), 0.f, 1.1f);
}

void MangaUniverse::gulls(float x0, float x1, float y0, float y1, int n, float s) {
    for (int i = 0; i < n; i++) {
        const float ph = time_ * (0.22f + 0.04f * i) + i * 1.9f;
        bird({lerpf(x0, x1, 0.5f + 0.5f * std::sin(ph)), lerpf(y0, y1, 0.5f + 0.5f * std::sin(ph * 0.73f + i))}, s * (0.6f + 0.4f * h01(i * 5 + 1)), 0.40f * std::cos(ph),
             std::sin(time_ * 5.f + i * 2.f) * smoothstepf(-0.1f, 0.6f, std::sin(time_ * 0.5f + i * 1.7f)));
    }
}

// ===================================================================================================== the drawings

// The hill over the bay (page units): its panel is a window on it; the drop opens it to both pages.
void MangaUniverse::hill(float gust, float umb, float wide, float late, float evening) {
    const float W = std::max(viewH_.x + 1.f, layout::compact ? 36.f : 23.f), dx = time_ * 0.05f, blow = wide * windT_ * 0.35f;
    sky(-W, HORIZON, W, 13.f, evening, 0.62f);
    for (int i = 0; i < 6; i++) heap(-19.f + i * 7.8f + 2.f * h01(i * 3 + 1) + dx, HORIZON - 0.4f, 7.f + 4.f * h01(i * 5), 2.2f + 2.4f * h01(i * 7 + 2), (uint64_t)(11 + i), 0.70f);
    heap(-15.5f + dx + blow * 0.3f, HORIZON - 0.6f, 12.f, 9.6f, 61, 0.12f);
    if (wide > 0.f) {
        heap(14.6f + dx + blow * 0.2f, HORIZON - 0.6f, 17.f * (1.f + 0.10f * late), 14.6f * (1.f + 0.24f * late), 31, 0.04f);
        for (int i = 0; i < 3; i++) heap(-W - 6.f + std::fmod(blow * 1.2f + i * 19.f + 8.f, 2.f * W + 12.f), 9.4f + 0.8f * i, 7.f, 2.2f, (uint64_t)(231 + i), 0.18f);
    }
    // the bay, a far shore
    {
        Paint k;
        k.kind = SEA;
        const vec3 far0 = lerp(K(W0), K(D3), 0.6f * evening), near0 = lerp(K(W1), K(D1), 0.45f * evening);
        k.c = far0;
        k.p[0] = near0.x; k.p[1] = near0.y; k.p[2] = near0.z; k.p[3] = 0.75f;
        const float uv[8] = {-W, 0, W, 0, W, 1, -W, 1};
        quad(X({-W, HORIZON}), X({W, HORIZON}), X({W, HORIZON - 4.f}), X({-W, HORIZON - 4.f}), k, uv);
        Pts far{{-W, HORIZON}};
        for (int i = 0; i <= 50; i++) { const float x = -W + 2.f * W * i / 50.f; far.push_back({x, HORIZON + std::max(0.f, 0.6f * (std::sin(x * 0.17f + 0.6f) + 0.45f * std::sin(x * 0.55f) + 0.4f))}); }
        far.push_back({W, HORIZON});
        shape(far, lerp(shd(0x6f8fae), lerp(K(S3), K(D3), evening), 0.5f), 0.30f, 0.f);
    }
    // the train of the paddies runs along the shore, once the page is open, and later the next one, the other way
    if (wide > 0.01f) {
        const float y = HORIZON - 0.62f, u = std::fmod(openT_, 19.f) * 5.0f, x = ((int)(openT_ / 19.f) % 2) ? -34.f + u : 23.f - u;
        box(-W, y - 0.35f, W, y, shd(0x8a9a78), 0.4f, 1.0f);
        for (int c = 0; c < 3; c++) {
            const float a = x + c * 3.5f;
            shape(curve({{a, y}, {a, y + 0.72f}, {a + 0.15f, y + 0.85f}, {a + 3.2f, y + 0.85f}, {a + 3.35f, y + 0.72f}, {a + 3.35f, y}}, true, "!!!!!!", 1), lit(0xf6eeda), 0.f, 1.2f);
            box(a, y + 0.12f, a + 3.35f, y + 0.28f, K(RED) * K(AMB), 0.35f, 0.f);
            for (int i = 0; i < 6; i++) box(a + 0.22f + i * 0.51f, y + 0.40f, a + 0.58f + i * 0.51f, y + 0.68f, shd(0x6f9cc0), 0.72f, 0.8f);
        }
    }
    // the poles and their wires
    const float py = crest(-19.4f) - 0.3f;
    if (wide > 0.f) {
        wires({{-20.4f, 8.6f}, {-18.4f, 8.6f}, {-20.5f, 7.5f}, {-18.3f, 7.5f}}, {{17.9f, 1.9f}, {19.1f, 1.9f}, {17.85f, 1.3f}, {19.15f, 1.3f}}, 2.6f);
        pole(18.5f, crest(18.5f) - 0.3f, 2.2f, 0.55f);
        wires({{17.9f, 1.9f}, {19.1f, 1.9f}}, {{34.f, 1.f}, {36.f, 1.f}}, 1.f);
    } else wires({{-20.4f, 8.6f}, {-18.4f, 8.6f}, {-20.5f, 7.5f}, {-18.3f, 7.5f}}, {{17.9f, 1.9f}, {19.1f, 1.9f}, {17.85f, 1.3f}, {19.15f, 1.3f}}, 2.6f);
    pole(-19.4f, py, 9.2f, 1.f);
    // the slope
    {
        Paint k;
        k.kind = FIELD;
        k.c = K(G0);
        k.p[0] = K(G1).x; k.p[1] = K(G1).y; k.p[2] = K(G1).z; k.p[3] = windT_ * 2.1f;
        Pts top;
        for (int i = 0; i <= 60; i++) { const float x = -W + 2.f * W * i / 60.f; top.push_back({x, crest(x)}); }
        for (int i = 0; i < 60; i++) {
            const V2 a = top[i], b = top[i + 1];
            const float uv[8] = {a.x, 0, b.x, 0, b.x, 9, a.x, 9};
            quad(X(a), X(b), X({b.x, b.y - 9.f}), X({a.x, a.y - 9.f}), k, uv);
        }
        for (int row = 0; row < 4; row++) {
            const int n = row == 0 ? 260 : 120 - 18 * row;
            for (int i = 0; i < n; i++) {
                const uint64_t q = splitmix64(row * 1000 + i);
                const float x = -W + 2.f * W * (i + h01(q)) / n;
                if (wide <= 0.f && x > -10.5f) break;
                const float dep = row == 0 ? 0.04f : row * 1.2f + 1.0f * h01(q + 1), y = crest(x) - dep, h = row == 0 ? 0.26f + 0.42f * h01(q + 2) : 0.34f + 0.36f * h01(q + 2) + 0.14f * row;
                const float w = std::sin(x * 0.55f + dep * 0.35f - windT_ * 2.1f), lean = 0.2f + (0.4f + 0.8f * gust) * wind_ * (0.65f + 0.5f * w) + 0.35f * (h01(q + 3) - 0.5f);
                pen({{x, y}, {x + h * lean * 0.35f, y + h * 0.55f}, {x + h * lean, y + h * std::sqrt(std::max(0.25f, 1.f - 0.4f * lean * lean))}}, 1.5f + 0.5f * row, 2);
            }
        }
    }
    girl({-15.4f, crest(-15.4f) - 0.12f}, 0.066f, saturate(0.35f + 0.7f * wind_ * (0.5f + gust)), umb);
    if (wide > 0.f) {
        gulls(9.f, 20.f, 1.5f, 8.f, 3, 0.7f * wide);
        // birds put up by the gust, out of the grass, away over the bay
        for (int i = 0; i < 13; i++) {
            const float t = openT_ - 0.05f - 0.07f * i, u = h01(i * 7 + 2), v = h01(i * 7 + 3);
            if (t <= 0.f || t > 6.f) continue;
            const float g = t * (1.f + 0.25f * t), x = 8.5f + 12.f * u + (1.2f + 2.2f * v) * g * (i % 3 ? 1.f : -0.6f), y = crest(8.5f + 12.f * u) - 0.3f + (2.6f + 1.8f * u) * g;
            bird({x, y}, (0.62f + 0.35f * v) / (1.f + 0.10f * g), 0.25f * std::sin(t * 2.f + i), std::sin(t * 17.f + i * 2.f));
        }
    }
}

// A train over the paddies, evening.
void MangaUniverse::train(float W, float H) {
    const float hz = 2.55f;
    sky(-1.f, hz, W + 1.f, H + 0.5f, 0.85f, 0.45f);
    disc({W * 0.30f, hz + 1.55f}, 0.62f, lerp(K(SUN), vec3(1.f), 0.35f), 0.f, 1.2f);
    heap(W * 0.66f + time_ * 0.03f, hz + 0.1f, 5.5f, 1.3f, 71, 0.45f);
    heap(W * 0.10f + time_ * 0.03f, hz + 1.9f, 5.f, 1.2f, 73, 0.35f);
    Pts m{{-1.f, hz}};
    for (int i = 0; i <= 30; i++) { const float x = -1.f + (W + 2.f) * i / 30.f; m.push_back({x, hz + 0.35f + 0.55f * std::fabs(std::sin(x * 0.42f + 1.f)) + 0.22f * std::sin(x * 1.3f)}); }
    m.push_back({W + 1.f, hz});
    shape(m, lerp(shd(0x6a7aa8), K(D3), 0.35f), 0.42f, 1.2f);
    // the paddies: water, the sky in it, rows of rice going away
    Paint k;
    k.kind = SEA;
    k.c = lerp(K(D3), K(D2), 0.4f);
    const vec3 near = lerp(K(D1), K(D0), 0.4f);
    k.p[0] = near.x; k.p[1] = near.y; k.p[2] = near.z; k.p[3] = 0.f;
    const float uv[8] = {0, 0, W, 0, W, 1, 0, 1};
    quad(X({-1.f, hz}), X({W + 1.f, hz}), X({W + 1.f, -0.5f}), X({-1.f, -0.5f}), k, uv);
    const V2 V{W * 0.42f, hz + 0.25f};
    for (int j = 0; j < 4; j++) { // low banks between the fields
        const float y = hz - 0.34f - 0.17f * j * j - 0.14f * j;
        shape({{-1.f, y}, {W + 1.f, y + 0.05f}, {W + 1.f, y - 0.05f - 0.022f * j}, {-1.f, y - 0.06f - 0.022f * j}}, lit(0x9cb868), 0.35f, 1.1f);
    }
    for (int i = -9; i <= 9; i++) {
        const V2 b{V.x + i * 2.3f, -0.6f};
        for (int j = 0; j < 9; j++) {
            const float u = 1.f - std::pow(0.80f, (float)j + 0.4f), v = 1.f - std::pow(0.80f, (float)j + 0.4f) * 0.98f;
            const V2 p = mix(b, V, u);
            (void)v;
            if (p.y > hz - 0.35f) continue;
            const float s = 0.34f * (1.f - u) + 0.05f, sw = 0.10f * s * std::sin(windT_ * 2.2f + p.x);
            for (int q = -1; q <= 1; q++) pen({p, {p.x + q * 0.35f * s + sw, p.y + s}}, 1.7f * (1.f - u) + 0.5f, 2);
        }
    }
    // its bank, its posts, the train
    const float y = hz - 0.02f;
    shape({{-1.f, y + 0.18f}, {W + 1.f, y + 0.18f}, {W + 1.f, y - 0.20f}, {-1.f, y - 0.20f}}, shd(0x8c9a68), 0.5f, 1.2f);
    const float x = W + 2.f - std::fmod(trainX_ * 0.9f, W + 26.f);
    for (int c = 0; c < 2; c++) {
        const float a = x + c * 4.55f, L = 4.4f;
        shape({{a + 0.05f, y + 0.24f}, {a, y + 1.02f}, {a + 0.14f, y + 1.20f}, {a + L - 0.14f, y + 1.20f}, {a + L, y + 1.02f}, {a + L - 0.05f, y + 0.24f}}, lit(0xf6e9cc), 0.f, 1.5f);
        box(a + 0.03f, y + 0.40f, a + L - 0.03f, y + 0.56f, K(RED) * K(AMB), 0.5f, 0.f);
        for (int i = 0; i < 8; i++) {
            const bool door = i == 1 || i == 6;
            box(a + 0.20f + i * 0.51f, y + (door ? 0.32f : 0.66f), a + 0.56f + i * 0.51f, y + 1.02f, lerp(K(SUN), vec3(1.f), 0.2f), 0.f, 1.1f);
        }
        box(a + 1.2f, y + 1.20f, a + 2.2f, y + 1.30f, shd(0x8a8a8a), 0.6f, 1.0f);
        for (int i = 0; i < 4; i++) disc({a + 0.55f + i * 1.1f, y + 0.24f}, 0.11f, shd(0x40404a), 1.f, 0.f);
    }
    for (int i = 0; i < 5; i++) {
        const float px0 = 1.2f + i * 3.6f;
        box(px0 - 0.05f, y, px0 + 0.05f, y + 2.0f, shd(0x7a7470), 0.85f, 0.f);
        pen({{px0 - 0.05f, y + 1.8f}, {px0 + 0.62f, y + 1.66f}}, 2.0f, 0);
    }
    pen({{-1.f, y + 1.66f}, {W * 0.5f, y + 1.60f}, {W + 1.f, y + 1.66f}}, 1.1f, 0);
    // near us, tall grass in black
    for (int i = 0; i < 46; i++) {
        const float gx = -0.5f + (W + 1.f) * h01(i * 5 + 1), h = 0.45f + 0.85f * h01(i * 5 + 2) * (gx < W * 0.35f || gx > W * 0.8f ? 1.f : 0.45f), l = 0.25f * std::sin(windT_ * 1.8f + gx) + 0.3f * (h01(i * 5 + 3) - 0.3f);
        pen({{gx, -0.3f}, {gx + l * 0.3f * h, h * 0.55f}, {gx + l * h, h}}, 4.2f, 2);
    }
}

// The stairs of a shrine under the trees.
void MangaUniverse::stairs(float W, float H) {
    sky(-1.f, H * 0.45f, W + 1.f, H + 0.5f, 0.f, 0.40f);
    heap(W * 0.5f + time_ * 0.03f, H * 0.54f, W * 0.9f, H * 0.22f, 83, 0.15f);
    const float top = H * 0.56f, cx = W * 0.50f;
    // the wood behind
    for (int i = 0; i < 7; i++) {
        const float sd = i % 2 ? 1.f : -1.f, u = i / 6.f;
        leaves({cx + sd * W * (0.36f + 0.10f * h01(i * 3)), top + H * (0.03f + 0.11f * u)}, W * 0.19f, (uint64_t)(301 + i), i % 3 ? 0x5e9a58 : 0x4d8860, 0.62f);
    }
    // the torii at the top
    {
        const float s = std::min(W, H * 0.80f) * 0.17f, y = top - 0.05f;
        const vec3 r = K(RED) * K(AMB), rd = K(RED) * K(SHD);
        for (int d = -1; d <= 1; d += 2) {
            shape({{cx + d * s * 0.74f - 0.10f * s, y + 1.72f * s}, {cx + d * s * 0.74f + 0.10f * s, y + 1.72f * s}, {cx + d * s * 0.84f + 0.13f * s, y}, {cx + d * s * 0.84f - 0.13f * s, y}}, d > 0 ? r : rd, d > 0 ? 0.f : 0.35f, 1.6f);
            box(cx + d * s * 0.84f - 0.17f * s, y, cx + d * s * 0.84f + 0.17f * s, y + 0.18f * s, shd(0x3a3a40), 1.f, 1.f);
        }
        box(cx - s * 1.02f, y + 1.26f * s, cx + s * 1.02f, y + 1.42f * s, rd, 0.25f, 1.5f);
        box(cx - 0.10f * s, y + 1.42f * s, cx + 0.10f * s, y + 1.72f * s, shd(0x3a3a40), 0.8f, 1.2f);
        shape(curve({{cx - 1.42f * s, y + 2.02f * s}, {cx, y + 1.86f * s}, {cx + 1.42f * s, y + 2.02f * s}, {cx + 1.36f * s, y + 1.80f * s}, {cx, y + 1.70f * s}, {cx - 1.36f * s, y + 1.80f * s}}, true, "! !! !", 5), r, 0.f, 1.6f);
        shape(curve({{cx - 1.48f * s, y + 2.18f * s}, {cx, y + 2.00f * s}, {cx + 1.48f * s, y + 2.18f * s}, {cx + 1.42f * s, y + 2.02f * s}, {cx, y + 1.86f * s}, {cx - 1.42f * s, y + 2.02f * s}}, true, "! !! !", 5), shd(0x34343c), 1.f, 1.4f);
        // its rope, its paper
        pen({{cx - 0.72f * s, y + 1.24f * s}, {cx, y + 1.10f * s}, {cx + 0.72f * s, y + 1.24f * s}}, 3.f, 0);
        for (int i = -1; i <= 1; i++) { const float px0 = cx + i * 0.36f * s, sw = 0.05f * s * std::sin(windT_ * 2.f + i); shape({{px0 - 0.05f * s, y + 1.13f * s}, {px0 + 0.05f * s, y + 1.13f * s}, {px0 + 0.09f * s + sw, y + 0.90f * s}, {px0 - 0.02f * s + sw, y + 0.90f * s}}, lit(0xffffff), 0.f, 1.f); }
    }
    // the banks, mossy, and the stairs
    const V2 V{cx, top + H * 0.10f};
    const float y0 = -1.f;
    for (int d = -1; d <= 1; d += 2) shape({{cx + d * W * 0.115f, top}, {cx + d * W * 0.62f, top + 0.4f}, {cx + d * W * 0.75f, y0 - 6.f}, {cx + d * W * 0.40f, y0}}, d > 0 ? lit(0x8fb070) : shd(0x7fa468), d > 0 ? 0.18f : 0.5f, 1.3f);
    for (int d = -1; d <= 1; d += 2)
        for (int i = 0; i < 90; i++) { // their grass
            const float u = h01(i * 7 + (d > 0 ? 1 : 501)), v = h01(i * 7 + (d > 0 ? 2 : 502)), y = lerpf(top + 0.1f, y0, u), x = cx + d * (lerpf(W * 0.13f, W * 0.42f, u) + v * W * 0.40f), h = 0.10f + 0.34f * u, l = 0.12f * std::sin(windT_ * 1.8f + x);
            for (int j = -1; j <= 1; j++) pen({{x, y}, {x + (0.35f * j + l) * h, y + h}}, 1.0f + 0.7f * u, 2);
        }
    for (int d = -1; d <= 1; d += 2)
        for (int i = 0; i < 3; i++) leaves({cx + d * W * (0.46f + 0.06f * i), lerpf(top, y0, 0.22f + 0.27f * i)}, W * (0.055f + 0.02f * i), (uint64_t)(371 + i * 2 + d), 0x6aa65a, 0.6f);
    const int n = 17;
    float py = top;
    for (int i = 0; i < n; i++) {
        const float u = std::pow((i + 1.f) / n, 1.55f), y = lerpf(top, y0, u), w0 = lerpf(W * 0.115f, W * 0.40f, saturate((top - py) / (top - y0))), w = lerpf(W * 0.115f, W * 0.40f, u), r = (py - y) * 0.52f;
        shape({{cx - w0, py}, {cx + w0, py}, {cx + w, y + r}, {cx - w, y + r}}, lit(0xe8e2d4), 0.f, 1.f);
        shape({{cx - w, y + r}, {cx + w, y + r}, {cx + w, y}, {cx - w, y}}, shd(0xb8b2a8), 0.38f, 1.3f);
        for (int j = 0; j < 3; j++) { const float jx = cx + w * (h01(i * 9 + j) * 1.8f - 0.9f); pen({{jx, y + r}, {jx + 0.03f, y}}, 1.f, 0); }
        py = y;
    }
    // the shade of the leaves across them
    for (int i = 0; i < 34; i++) {
        const uint64_t q = splitmix64(i * 77 + 5);
        const float u = h01(q), y = lerpf(top, 0.f, u), w = lerpf(W * 0.10f, W * 0.36f, u), x = cx + w * (h01(q + 1) * 1.2f - 0.6f), r = (0.05f + 0.06f * h01(q + 2)) * W * (0.25f + u);
        Pts p;
        for (int j = 0; j < 9; j++) p.push_back({x + 0.06f * std::sin(windT_ + i) + std::cos(j * TAU / 9) * r * (1.f + 0.4f * (h01(q + j + 9) - 0.5f)), y + std::sin(j * TAU / 9) * r * 0.34f});
        shape(p, shd(0xb0b0b4), 0.55f, 0.f);
    }
    // stone lanterns
    for (int d = -1; d <= 1; d += 2)
        for (int i = 0; i < 2; i++) {
            const float u = i ? 0.72f : 0.30f, s = lerpf(0.5f, 1.25f, u), x = cx + d * lerpf(W * 0.17f, W * 0.40f, u), y = lerpf(top, y0, u);
            const vec3 c = d > 0 ? lit(0xc8c6bc) : shd(0xb8b6ae);
            const float t = d > 0 ? 0.f : 0.42f;
            box(x - 0.12f * s, y, x + 0.12f * s, y + 0.9f * s, c, t, 1.3f);
            box(x - 0.30f * s, y - 0.12f * s, x + 0.30f * s, y + 0.10f * s, c, t, 1.3f);
            box(x - 0.26f * s, y + 0.9f * s, x + 0.26f * s, y + 1.02f * s, c, t, 1.2f);
            box(x - 0.19f * s, y + 1.02f * s, x + 0.19f * s, y + 1.34f * s, c, t, 1.2f);
            box(x - 0.09f * s, y + 1.07f * s, x + 0.09f * s, y + 1.28f * s, K(SUN), 0.f, 1.0f);
            shape(curve({{x - 0.42f * s, y + 1.36f * s}, {x - 0.16f * s, y + 1.52f * s}, {x, y + 1.68f * s}, {x + 0.16f * s, y + 1.52f * s}, {x + 0.42f * s, y + 1.36f * s}}, true, "!   !", 3), c, t, 1.3f);
        }
    // the near branches, dark, over us
    pen({{W + 0.5f, H * 0.80f}, {W * 0.80f, H * 0.86f}, {W * 0.58f, H * 0.90f}}, 7.f, 2);
    for (int i = 0; i < 6; i++) leaves({W * (1.02f - 0.10f * i), H * (0.93f - 0.035f * (i % 3)) + 0.05f * std::sin(windT_ + i)}, W * 0.12f, (uint64_t)(351 + i), 0x5f9c50, 0.80f);
    leaves({-0.1f, H * 0.95f}, W * 0.20f, 361, 0x5f9c50, 0.85f);
    leaves({-0.3f, H * 0.80f}, W * 0.13f, 362, 0x558f50, 0.85f);
    for (int i = 0; i < 5; i++) { // a leaf falling now and then
        const float q = frac(time_ * 0.055f + i * 0.21f), x = W * (0.25f + 0.6f * h01(i * 3 + 7)) + 0.5f * std::sin(q * 14.f + i), y = H * (0.88f - 0.9f * q), a = q * 20.f + i;
        shape({{x + std::cos(a) * 0.16f, y + std::sin(a) * 0.08f}, {x, y + 0.06f}, {x - std::cos(a) * 0.16f, y - std::sin(a) * 0.08f}, {x, y - 0.06f}}, lit(0xa8c860), 0.f, 1.f);
    }
}

// The bay from the sea wall.
void MangaUniverse::bay(float W, float H) {
    const float hz = H * 0.42f;
    sky(-1.f, hz, W + 1.f, H + 0.5f, 0.f, 0.50f);
    heap(W * 0.80f + time_ * 0.035f, hz - 0.2f, W * 0.46f, H * 0.50f, 41, 0.06f);
    heap(W * 0.22f + time_ * 0.03f, hz - 0.2f, W * 0.34f, H * 0.17f, 43, 0.45f);
    Paint k;
    k.kind = SEA;
    k.c = K(W0);
    k.p[0] = K(W1).x; k.p[1] = K(W1).y; k.p[2] = K(W1).z; k.p[3] = 0.9f;
    const float uv[8] = {0, 0, W, 0, W, 1, 0, 1};
    quad(X({-1.f, hz}), X({W + 1.f, hz}), X({W + 1.f, -0.5f}), X({-1.f, -0.5f}), k, uv);
    pen({{-1.f, hz}, {W + 1.f, hz}}, 1.2f, 0);
    // an island, pines on it
    shape(curve({{W * 0.10f, hz - 0.03f}, {W * 0.13f, hz + 0.36f}, {W * 0.20f, hz + 0.66f}, {W * 0.27f, hz + 0.42f}, {W * 0.32f, hz - 0.03f}}, true, "!   !", 5), lerp(shd(0x6f9a78), K(S3), 0.2f), 0.52f, 1.3f);
    // the headland, its lighthouse
    shape(curve({{W * 0.52f, hz - 0.25f}, {W * 0.56f, hz + 0.45f}, {W * 0.62f, hz + 0.95f}, {W * 0.76f, hz + 1.15f}, {W * 0.90f, hz + 1.0f}, {W + 1.f, hz + 1.5f}, {W + 1.f, hz - 0.55f}, {W * 0.8f, hz - 0.45f}}, true, "!    !! ", 5), lit(0x9cc078), 0.f, 1.5f);
    shape(curve({{W * 0.52f, hz - 0.25f}, {W * 0.56f, hz + 0.40f}, {W * 0.60f, hz + 0.52f}, {W * 0.66f, hz + 0.30f}, {W * 0.76f, hz + 0.42f}, {W * 0.88f, hz + 0.20f}, {W + 1.f, hz + 0.35f}, {W + 1.f, hz - 0.55f}, {W * 0.8f, hz - 0.45f}}, true, "!      !! ", 5), shd(0xb09a82), 0.40f, 1.2f);
    for (int i = 0; i < 22; i++) { const float x = W * (0.55f + 0.44f * i / 21.f), y = hz + 0.25f + 0.1f * h01(i); pen({{x, y}, {x - 0.05f, y - 0.25f - 0.35f * h01(i + 40)}}, 1.3f, 2); }
    {
        const float x = W * 0.70f, y = hz + 1.10f, s = 0.95f;
        shape({{x - 0.24f * s, y + 2.0f * s}, {x + 0.24f * s, y + 2.0f * s}, {x + 0.36f * s, y}, {x - 0.36f * s, y}}, lit(0xffffff), 0.f, 1.6f);
        shape({{x - 0.24f * s, y + 2.0f * s}, {x - 0.06f * s, y + 2.0f * s}, {x - 0.10f * s, y}, {x - 0.36f * s, y}}, shd(0xe6e6ee), 0.32f, 0.f);
        box(x - 0.34f * s, y + 2.0f * s, x + 0.34f * s, y + 2.12f * s, shd(0x50505a), 0.9f, 1.2f);
        box(x - 0.18f * s, y + 2.12f * s, x + 0.18f * s, y + 2.48f * s, lerp(K(SUN), vec3(1.f), 0.3f), 0.f, 1.3f);
        shape({{x - 0.26f * s, y + 2.48f * s}, {x, y + 2.80f * s}, {x + 0.26f * s, y + 2.48f * s}}, K(RED) * K(AMB), 0.2f, 1.4f);
        house(x + 0.75f, y - 0.05f, 1.1f, 0.42f, 6, 0.f);
    }
    // a sail going by
    {
        const float x = std::fmod(time_ * 0.10f, 1.f) * 0.f + W * 0.44f - 0.6f * std::sin(time_ * 0.05f), y = hz - 0.85f + 0.03f * std::sin(time_ * 1.3f), r = 0.04f * std::sin(time_ * 1.1f);
        shape(curve({{x - 0.62f, y + 0.04f}, {x + 0.70f, y + 0.12f}, {x + 0.46f, y - 0.18f}, {x - 0.42f, y - 0.18f}}, true, "!!!!", 1), lit(0xffffff), 0.f, 1.4f);
        pen({{x - 0.05f, y + 0.05f}, {x - 0.05f + r, y + 1.75f}}, 1.8f, 0);
        shape(curve({{x + r, y + 1.70f}, {x + 0.40f, y + 0.95f}, {x + 0.62f, y + 0.26f}, {x + 0.02f, y + 0.26f}}, true, "!  !", 4), lit(0xffffff), 0.f, 1.3f);
        shape(curve({{x - 0.10f + r, y + 1.50f}, {x - 0.36f, y + 0.80f}, {x - 0.56f, y + 0.28f}, {x - 0.10f, y + 0.28f}}, true, "!  !", 4), K(RED) * K(AMB), 0.2f, 1.3f);
    }
    gulls(W * 0.06f, W * 0.50f, hz + 1.0f, hz + H * 0.32f, 3, 0.50f);
    // the sea wall, its rail, grass at its foot
    shape({{-1.f, H * 0.135f}, {W + 1.f, H * 0.085f}, {W + 1.f, -1.f}, {-1.f, -1.f}}, lit(0xe6e0d4), 0.f, 1.8f);
    shape({{-1.f, H * 0.095f}, {W + 1.f, H * 0.05f}, {W + 1.f, -1.f}, {-1.f, -1.f}}, shd(0xc8c0b4), 0.30f, 1.0f);
    for (int i = 0; i < 9; i++) { const float x = W * (0.03f + 0.12f * i); pen({{x, H * (0.095f - 0.005f * i)}, {x + 0.04f, -0.5f}}, 1.0f, 0); }
    for (int i = 0; i < 7; i++) { const float x = W * (0.02f + 0.165f * i), y = H * (0.133f - 0.0082f * i); box(x - 0.06f, y, x + 0.06f, y + 0.95f, lit(0xffffff), 0.f, 1.4f); }
    for (int j = 0; j < 2; j++) { const float y = 0.88f - 0.38f * j; shape({{-1.f, H * 0.135f + y}, {W + 1.f, H * 0.085f + y}, {W + 1.f, H * 0.085f + y - 0.11f}, {-1.f, H * 0.135f + y - 0.11f}}, lit(0xffffff), 0.f, 1.3f); }
}

// The level crossing, its lamps lit in turn on the beats.
void MangaUniverse::crossing(float W, float H) {
    const float hz = H * 0.34f;
    sky(-1.f, hz, W + 1.f, H + 0.5f, 0.f, 0.60f);
    heap(W * 0.62f + time_ * 0.03f, hz + 0.2f, W * 1.05f, H * 0.40f, 91, 0.05f);
    // the street beyond, going down to the sea
    const V2 V{W * 0.44f, hz + 0.1f};
    shape({{-1.f, V.y - 0.12f}, {W + 1.f, V.y - 0.12f}, {W + 1.f, -1.f}, {-1.f, -1.f}}, lit(0xe4dccc), 0.f, 1.f);
    grade(-1.f, V.y - 2.2f, W + 1.f, V.y - 0.12f, shd(0xb8b0a4), 0.42f, 0.05f, 1.f, 0.f);
    for (int d = -1; d <= 1; d += 2)
        for (int i = 0; i < 4; i++) {
            const float z = 6.f - 1.45f * i, s = 1.f / z * 5.2f, x = V.x + d * (0.55f + 0.32f) * s * 1.3f;
            house(d > 0 ? x : x - 1.5f * s, V.y - 0.42f * s, 1.5f * s, 1.25f * s, (uint64_t)(17 + i * 5 + d), saturate(0.55f - 0.18f * i));
        }
    shape({{V.x - 0.15f, V.y}, {V.x + 0.15f, V.y}, {W * 0.98f, -1.f}, {-W * 0.12f, -1.f}}, lit(0xd8d4cc), 0.f, 1.4f);
    for (int i = 0; i < 6; i++) { const float a = std::pow(0.62f, (float)i), b = a * 0.80f; shape({mix(V, {W * 0.42f, -1.f}, a), mix(V, {W * 0.45f, -1.f}, a), mix(V, {W * 0.45f, -1.f}, b), mix(V, {W * 0.42f, -1.f}, b)}, lit(0xffffff), 0.f, 1.f); }
    // the poles along it
    for (int i = 0; i < 3; i++) { const float z = 1.f + 1.5f * (2 - i), s = 1.55f / z; pole(V.x + 1.75f * s + 0.15f, V.y - 0.35f * s, V.y + 4.4f * s, 0.55f * s); }
    wires({{V.x + 2.0f, V.y + 5.95f}, {V.x + 3.4f, V.y + 5.95f}}, {{V.x + 0.75f, V.y + 1.66f}, {V.x + 1.1f, V.y + 1.66f}}, 0.35f);
    wires({{W + 1.f, H * 0.93f}, {W + 1.f, H * 0.90f}}, {{V.x + 2.0f, V.y + 5.95f}, {V.x + 3.4f, V.y + 5.95f}}, 0.3f);
    // the rails across, on their sleepers
    const float ry = H * 0.155f;
    shape({{-1.f, ry + 0.95f}, {W + 1.f, ry + 1.15f}, {W + 1.f, ry - 0.45f}, {-1.f, ry - 0.65f}}, shd(0xb0a698), 0.34f, 1.2f);
    for (int i = 0; i < 26; i++) { const float x = -0.8f + i * (W + 1.6f) / 25.f; shape({{x, ry + 0.75f}, {x + 0.16f, ry + 0.76f}, {x + 0.10f, ry - 0.38f}, {x - 0.10f, ry - 0.39f}}, shd(0x6a5a50), 0.72f, 0.f); }
    for (int j = 0; j < 2; j++) { const float y = ry + (j ? 0.55f : -0.18f); shape({{-1.f, y - 0.05f}, {W + 1.f, y + 0.12f}, {W + 1.f, y}, {-1.f, y - 0.17f}}, lit(0xc8ccd4), 0.f, 1.5f); }
    // the mast
    {
        const float x = W * 0.77f, y0 = H * 0.05f, y1 = H * 0.70f, s = W * 0.105f;
        for (int i = 0; i < 9; i++) { const float a = lerpf(y0, y1, i / 9.f), b = lerpf(y0, y1, (i + 1) / 9.f); box(x - 0.14f * s, a, x + 0.14f * s, b, i % 2 ? shd(0x34343a) : lit(0xf8cc3c), i % 2 ? 1.f : 0.f, 1.5f); }
        box(x - 0.42f * s, y0 - 0.3f, x + 0.42f * s, y0 + 0.35f, lit(0xd0ccc4), 0.2f, 1.6f);
        auto X2 = [&](float a) {
            const V2 c{x, y1 - 0.15f * s}, u = polar(a), n{-u.y, u.x};
            for (int i = 0; i < 6; i++) {
                const float p0 = -2.1f + 0.7f * i, p1 = p0 + 0.7f;
                shape({c + u * (p0 * s) + n * (0.20f * s), c + u * (p1 * s) + n * (0.20f * s), c + u * (p1 * s) - n * (0.20f * s), c + u * (p0 * s) - n * (0.20f * s)}, i % 2 ? shd(0x34343a) : lit(0xf8cc3c), i % 2 ? 1.f : 0.f, 1.5f);
            }
        };
        X2(0.52f);
        X2(PI - 0.52f);
        const float ly = y1 - 2.35f * s;
        box(x - 1.35f * s, ly - 0.10f * s, x + 1.35f * s, ly + 0.10f * s, shd(0x4a4a52), 0.85f, 1.4f);
        for (int d = 0; d < 2; d++) {
            const float lx = x + (d ? 1.f : -1.f) * 1.05f * s, on = lamp_[d];
            disc({lx, ly}, 0.62f * s, shd(0x2c2c32), 1.f, 1.8f);
            disc({lx, ly}, 0.40f * s, lerp(shd(0x8a2a28), K(RED), on), 0.6f * (1.f - on), 1.3f);
            if (on > 0.05f) for (int i = 0; i < 8; i++) { const V2 u = polar(i * TAU / 8.f + 0.2f); pen({V2{lx, ly} + u * (0.72f * s), V2{lx, ly} + u * ((0.72f + 0.42f * on) * s)}, 1.8f * on, 2); }
        }
        // the barrier, down
        const V2 a{x + 0.2f * s, H * 0.215f}, b{-1.f, H * 0.235f};
        for (int i = 0; i < 9; i++) { const V2 p = mix(a, b, i / 9.f), q = mix(a, b, (i + 1) / 9.f); shape({p + V2{0, 0.10f * s}, q + V2{0, 0.08f * s}, q - V2{0, 0.08f * s}, p - V2{0, 0.10f * s}}, i % 2 ? shd(0x34343a) : lit(0xf8cc3c), i % 2 ? 1.f : 0.f, 1.4f); }
        box(x - 0.45f * s, H * 0.17f, x + 0.55f * s, H * 0.26f, lit(0xd8d8d4), 0.15f, 1.6f);
    }
    for (int i = 0; i < 40; i++) { const float x = i < 24 ? W * 0.30f * h01(i * 3) : W * (0.85f + 0.2f * h01(i * 3)), h = 0.4f + 0.9f * h01(i * 3 + 1); pen({{x, -0.2f}, {x + 0.08f * std::sin(windT_ + x), h * 0.6f}, {x + 0.25f * h * (0.4f + wind_), h}}, 3.2f, 2); }
}

// A cat on a wall.
void MangaUniverse::cat(float W, float H) {
    sky(-1.f, 0.4f, W + 1.f, H + 0.5f, 0.25f, 0.40f);
    heap(W * 0.24f + time_ * 0.03f, 1.6f, 7.f, 2.4f, 53, 0.10f);
    // roofs behind
    for (int i = 0; i < 3; i++) house(W * (0.34f + 0.23f * i), 1.05f - 0.25f * i, 2.5f, 0.85f, (uint64_t)(33 + i * 7), 0.12f);
    leaves({W * 0.05f, H * 0.60f}, 1.35f, 401, 0x5c9854, 0.70f);
    leaves({W * 0.13f, H * 0.46f}, 0.95f, 402, 0x6aa65a, 0.62f);
    // the wall: blocks, a coping, one of its openwork stones
    const float y = H * 0.40f;
    shape({{-1.f, y}, {W + 1.f, y - 0.55f}, {W + 1.f, -1.f}, {-1.f, -1.f}}, lit(0xddd6cc), 0.f, 1.5f);
    for (int j = 1; j < 4; j++) pen({{-1.f, y - 0.78f * j}, {W + 1.f, y - 0.55f - 0.70f * j}}, 1.2f, 0);
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 9; i++) { const float x = (i + 0.5f * (j % 2)) * W / 8.f, a = y - 0.55f * x / W - 0.75f * j; pen({{x, a}, {x, a - 0.76f}}, 1.1f, 0); }
    grade(-1.f, -0.5f, W + 1.f, y - 0.9f, shd(0xc4bcb0), 0.05f, 0.40f, 0.f, 0.7f);
    shape({{-1.f, y + 0.26f}, {W + 1.f, y - 0.29f}, {W + 1.f, y - 0.55f}, {-1.f, y}}, lit(0xf0ebe2), 0.f, 1.7f);
    shape({{-1.f, y + 0.06f}, {W + 1.f, y - 0.49f}, {W + 1.f, y - 0.62f}, {-1.f, y - 0.07f}}, shd(0xb4aca4), 0.5f, 0.f);
    hatch({W * 0.62f, y - 0.95f}, {W * 0.98f, y - 1.15f}, {W * 0.58f, y - 1.9f}, {W * 0.94f, y - 2.1f}, 22, 1.2f, 9);
}

// The roof of an old block: laundry, a tank, the town.
void MangaUniverse::rooftop(float W, float H) {
    const float hz = H * 0.26f;
    sky(-1.f, hz, W + 1.f, H + 0.5f, 0.6f, 0.58f);
    heap(W * 0.30f + time_ * 0.04f, hz + 0.2f, W * 0.95f, H * 0.34f, 63, 0.08f);
    heap(W * 0.95f + time_ * 0.03f, hz + H * 0.42f, W * 0.5f, H * 0.09f, 65, 0.25f);
    // the town, in three depths
    for (int l = 0; l < 3; l++)
        for (int i = 0; i < 9 - l; i++) {
            const uint64_t q = splitmix64(l * 100 + i);
            const float w = W * (0.10f + 0.05f * h01(q)) * (1.f + 0.25f * l), x = -0.4f + (W + 0.8f) * i / (8.f - l) - w * 0.5f, h = H * (0.05f + 0.11f * h01(q + 1)) + 0.25f * l;
            const vec3 c = lerp(l == 2 ? lit(0xdcd4ce) : shd(0xb4b0c0), K(D3), 0.65f - 0.28f * l);
            box(x, hz - 1.6f, x + w, hz - 0.45f * l + h, c, 0.12f + 0.14f * l, 0.8f + 0.3f * l);
            box(x, hz - 1.6f, x + w * 0.28f, hz - 0.45f * l + h, lerp(shd(0x9a98b0), K(D3), 0.5f - 0.2f * l), 0.32f + 0.10f * l, 0.f);
            for (int a = 0; a < 3; a++)
                for (int b = 0; b < 4 + l; b++) { const float wx = x + w * (0.36f + 0.20f * a), wy = hz - 0.45f * l + h - 0.32f - 0.36f * b; const bool on = h01(q + a * 7 + b) < 0.35f; box(wx, wy - 0.16f, wx + w * 0.11f, wy, on ? K(SUN) : shd(0x5a6484), on ? 0.f : 0.6f, 0.f); }
        }
    // the roof, its parapet
    const float ry = H * 0.165f;
    shape({{-1.f, ry}, {W + 1.f, ry + 0.25f}, {W + 1.f, -1.f}, {-1.f, -1.f}}, lit(0xd2ccc4), 0.f, 1.6f);
    grade(-1.f, -0.4f, W + 1.f, ry - 0.6f, shd(0xb0a8a4), 0.05f, 0.35f, 0.f, 0.8f);
    shape({{-1.f, ry + 0.62f}, {W + 1.f, ry + 0.87f}, {W + 1.f, ry + 0.25f}, {-1.f, ry}}, lit(0xe8e2d8), 0.f, 1.5f);
    for (int j = 1; j < 5; j++) { const float y = ry - 0.32f * j * (1.f + 0.32f * j); pen({{-1.f, y}, {W + 1.f, y + 0.22f}}, 0.9f, 0); }
    for (int i = 0; i < 7; i++) { const float x = W * (0.06f + 0.15f * i); pen({{x, ry + 0.22f * x / W}, {W * 0.5f + (x - W * 0.5f) * 1.9f, -0.5f}}, 0.9f, 0); }
    for (int i = 0; i < 4; i++) { // pots, a stool
        const float x = W * (0.09f + 0.115f * i), y = ry - 0.75f - 0.10f * (i % 2), r = 0.26f + 0.06f * (i % 3);
        leaves({x, y + 0.72f + 0.12f * (i % 2)}, r * 1.35f, (uint64_t)(431 + i), i % 2 ? 0x6aa65a : 0x5c9854, 0.5f);
        shape({{x - r, y + 0.42f}, {x + r, y + 0.42f}, {x + r * 0.72f, y - 0.12f}, {x - r * 0.72f, y - 0.12f}}, lit(0xc87850), i % 2 ? 0.25f : 0.f, 1.5f);
    }
    // a tank on its legs
    {
        const float x = W * 0.74f, y = ry + 0.55f, s = W * 0.155f;
        for (int i = -1; i <= 1; i += 2) { box(x + i * 0.72f * s - 0.07f * s, y - 0.4f, x + i * 0.72f * s + 0.07f * s, y + 1.5f * s, shd(0x6a645e), 0.85f, 1.2f); }
        pen({{x - 0.72f * s, y}, {x + 0.72f * s, y + 1.45f * s}}, 2.f, 0);
        pen({{x + 0.72f * s, y}, {x - 0.72f * s, y + 1.45f * s}}, 2.f, 0);
        shape(curve({{x - s, y + 3.0f * s}, {x - s, y + 1.5f * s}, {x, y + 1.36f * s}, {x + s, y + 1.5f * s}, {x + s, y + 3.0f * s}, {x, y + 3.12f * s}}, true, "!! !! ", 4), lit(0xe6dccc), 0.f, 1.8f);
        shape(curve({{x - s, y + 3.0f * s}, {x - s, y + 1.5f * s}, {x - 0.5f * s, y + 1.40f * s}, {x - 0.42f * s, y + 3.08f * s}}, true, "!!!!", 2), shd(0xb8ac9c), 0.42f, 0.f);
        for (int i = 1; i < 4; i++) pen(curve({{x - s, y + (1.5f + 0.38f * i) * s}, {x, y + (1.38f + 0.38f * i) * s}, {x + s, y + (1.5f + 0.38f * i) * s}}, false, "", 5), 1.3f, 0);
        shape(curve({{x - 1.1f * s, y + 3.0f * s}, {x, y + 2.88f * s}, {x + 1.1f * s, y + 3.0f * s}, {x, y + 3.72f * s}}, true, "! !!", 4), shd(0x7c6660), 0.72f, 1.6f);
        for (int i = 0; i < 6; i++) pen({{x + 0.30f * s, y + (0.1f + 0.5f * i) * s}, {x + 0.52f * s, y + (0.1f + 0.5f * i) * s}}, 1.6f, 0);
    }
    // the laundry, in the wind
    {
        const float x0 = -0.4f, x1 = W * 0.60f, y = ry + H * 0.235f;
        box(W * 0.60f - 0.06f, ry, W * 0.60f + 0.06f, y + 0.35f, shd(0x7a7470), 0.72f, 1.3f);
        auto line = [&](float u) { return V2{lerpf(x0, x1, u), y - 0.30f * 4.f * u * (1.f - u) + 0.1f}; };
        Pts l;
        for (int i = 0; i <= 14; i++) l.push_back(line(i / 14.f));
        pen(l, 1.6f, 0);
        const float at[4] = {0.03f, 0.31f, 0.60f, 0.80f}, wd[4] = {0.25f, 0.26f, 0.16f, 0.15f}, hh[4] = {2.1f, 2.0f, 1.2f, 1.25f};
        for (int i = 0; i < 4; i++) {
            const float b = wind_ * (0.55f + 0.35f * std::sin(windT_ * 2.4f + i * 1.3f));
            Pts p;
            for (int j = 0; j <= 4; j++) p.push_back(line(at[i] + wd[i] * j / 4.f));
            for (int j = 4; j >= 0; j--) { const V2 t = line(at[i] + wd[i] * j / 4.f); p.push_back({t.x + b * hh[i] * 0.55f + 0.06f * std::sin(windT_ * 3.f + j), t.y - hh[i] * (1.f - 0.20f * b) + 0.10f * std::sin(windT_ * 3.4f + j * 1.4f)}); }
            shape(p, i == 2 ? K(RED) * K(AMB) : i == 3 ? lit(0x8fb4dc) : lit(0xffffff), i == 2 ? 0.3f : i == 3 ? 0.18f : 0.f, 1.6f);
            for (int j = 1; j < 4; j++) pen({p[j], mix(p[j], p[9 - j], 0.55f) + V2{0.05f, 0.f}, p[9 - j]}, 1.1f, 2);
        }
    }
    pen({{W * 0.92f, ry + 0.8f}, {W * 0.92f, ry + H * 0.30f}}, 2.2f, 0); // an aerial
    for (int i = 0; i < 4; i++) pen({{W * 0.92f - 0.55f + 0.09f * i, ry + H * 0.29f - 0.24f * i}, {W * 0.92f + 0.55f - 0.09f * i, ry + H * 0.29f - 0.24f * i}}, 1.6f, 0);
}

// Rain on a street of small shops, someone going home.
void MangaUniverse::rain(float W, float H) {
    const V2 V{W * 0.52f, H * 0.44f};
    sky(-1.f, V.y, W + 1.f, H + 0.5f, 0.35f, 0.70f);
    grade(-1.f, V.y, W + 1.f, H + 0.5f, shd(0x8894a8), 0.60f, 0.20f, 0.75f, 0.35f);
    auto P = [&](float x, float y, float z) { return V2{V.x + x / z, V.y + y / z}; };
    const float G = -H * 0.50f, X0 = W * 0.52f;
    // the ground, wet
    shape({P(-X0, G, 6.f), P(X0, G, 6.f), P(X0 * 1.6f, G, 0.75f), P(-X0 * 1.6f, G, 0.75f)}, shd(0x9aa0b4), 0.34f, 1.2f);
    // both sides, from the farthest
    for (int i = 5; i >= 0; i--)
        for (int d = -1; d <= 1; d += 2) {
            const uint64_t q = splitmix64(i * 7 + (d > 0 ? 100 : 0));
            const float z0 = 0.80f + 0.78f * i, z1 = z0 + 0.74f, h = H * (0.36f + 0.14f * h01(q)), far = saturate(i * 0.14f);
            const vec3 haze = lerp(K(S2), shd(0xa0a8b8), 0.5f), wall = lerp(d > 0 ? lit(0xd8cabc) : shd(0xb8aca8), haze, far);
            const float ts = d > 0 ? 0.10f : 0.40f, ln = 1.7f - 0.2f * i;
            shape({P(d * X0, h, z1), P(d * X0, h, z0), P(d * X0, G, z0), P(d * X0, G, z1)}, wall, ts * (1.f - far), ln);
            // a floor above: windows
            for (int w = 0; w < 2; w++) {
                const float a = lerpf(z1, z0, 0.18f + 0.42f * w), b = lerpf(z1, z0, 0.42f + 0.42f * w);
                const bool on = (q >> (w + 3)) & 1;
                shape({P(d * X0, h * 0.78f, a), P(d * X0, h * 0.78f, b), P(d * X0, h * 0.36f, b), P(d * X0, h * 0.36f, a)}, on ? K(SUN) : shd(0x5c6880), on ? 0.f : 0.72f, ln * 0.8f);
            }
            // the shop: its lit front, its awning
            shape({P(d * X0, -H * 0.10f, lerpf(z1, z0, 0.10f)), P(d * X0, -H * 0.10f, lerpf(z1, z0, 0.92f)), P(d * X0, G * 0.96f, lerpf(z1, z0, 0.92f)), P(d * X0, G * 0.96f, lerpf(z1, z0, 0.10f))}, i % 2 ? shd(0x6a5a58) : lerp(K(SUN), vec3(1.f), 0.25f), i % 2 ? 0.85f : 0.f, ln);
            for (int s = 0; s < 5; s++) {
                const float a = lerpf(z1, z0, s / 5.f), b = lerpf(z1, z0, (s + 1) / 5.f), o = X0 * 0.76f;
                shape({P(d * X0, H * 0.02f, a), P(d * X0, H * 0.02f, b), P(d * o, -H * 0.10f, b), P(d * o, -H * 0.10f, a)}, s % 2 ? lit(0xfaf6ec) : ((q >> 6) % 3 ? K(RED) * K(AMB) : lit(0x5f9a8c)), s % 2 ? 0.f : 0.35f, ln * 0.7f);
            }
            // a hanging sign
            if (i < 4) {
                const char* W4[4] = {RAMEN, COFFEE, BREAD, TOBACCO};
                const int id = (int)((i * 2 + (d > 0)) % 4), n = id < 2 ? 4 : id == 2 ? 2 : 3;
                const float z = z0 + 0.10f, sz = H * 0.052f / z, hs = (n * 1.12f + 0.35f) * sz;
                const V2 c = P(d * X0 * 0.80f, H * 0.17f, z);
                const vec3 bg = id == 0 ? K(RED) * K(AMB) : lit(0xfdf6e4);
                box(c.x - 0.72f * sz, c.y - hs * 0.5f, c.x + 0.72f * sz, c.y + hs * 0.5f, bg, 0.f, ln);
                sign(W4[id], c, sz, true, id == 0 ? lit(0xffffff) : shd(0x302830), id == 0 ? 0.f : 1.f);
            }
        }
    // wires overhead
    for (int i = 0; i < 4; i++) pen(curve({P(-X0, H * (0.44f - 0.03f * i), 0.8f), P(-X0 * 0.1f, H * (0.36f + 0.02f * i), 1.6f + 0.2f * i), P(X0, H * (0.46f - 0.02f * i), 1.1f)}, false, "", 8), 1.4f, 0);
    // the lights in the wet ground
    for (int i = 0; i < 16; i++) {
        const float z = 0.9f + 2.6f * h01(i * 5), x = X0 * (h01(i * 5 + 1) * 1.7f - 0.85f), l = H * (0.03f + 0.05f * h01(i * 5 + 2)) / z;
        const V2 a = P(x, G, z);
        shape({{a.x - 0.10f / z, a.y}, {a.x + 0.10f / z, a.y}, {a.x + 0.06f / z, a.y - l * 1.6f}, {a.x - 0.06f / z, a.y - l * 1.6f}}, lerp(K(SUN), vec3(1.f), 0.3f), 0.f, 0.f);
    }
    // someone under an umbrella, going away
    {
        const float walk = std::sin((float)beat_ * PI * 0.5f), s = H * 0.0165f;
        const V2 f = P(-X0 * 0.10f, G, 1.65f);
        for (int d = -1; d <= 1; d += 2) shape(limb({{f.x + d * 0.35f * s * 2.f, f.y + 4.6f * s}, {f.x + d * 0.8f * s, f.y + 0.3f * s + std::max(0.f, d * walk) * 0.5f * s}}, {0.62f * s, 0.42f * s}), shd(0x34343e), 1.f, 1.f);
        shape(curve({{f.x - 1.1f * s, f.y + 10.f * s}, {f.x - 1.7f * s, f.y + 6.f * s}, {f.x - 2.1f * s, f.y + 2.6f * s}, {f.x + 2.1f * s, f.y + 2.6f * s}, {f.x + 1.7f * s, f.y + 6.f * s}, {f.x + 1.1f * s, f.y + 10.f * s}}, true, "!  !! !", 3), shd(0x8a7458), 0.52f, 1.5f);
        for (int i = 0; i < 3; i++) pen({{f.x - 0.9f * s + 0.9f * i * s, f.y + 2.7f * s}, {f.x - 0.6f * s + 0.6f * i * s, f.y + 6.5f * s}}, 1.f, 2);
        umbrella({f.x + 0.5f * s, f.y + 6.8f * s}, 0.10f + 0.02f * walk, 5.0f * s, 1.f);
    }
    // the rain, its rings
    for (int i = 0; i < 90; i++) {
        const float q = frac(h01(i * 3) + time_ * (0.75f + 0.5f * h01(i * 3 + 1)) * lerpf(1.f, 0.1f, slow_)), x = (W + 2.f) * h01(i * 3 + 2) - 0.5f, y = H * (1.05f - 1.15f * q), l = 0.35f + 0.5f * h01(i * 7);
        pen({{x, y}, {x - 0.07f * l, y - l}}, 1.5f, 1);
    }
    for (int i = 0; i < 12; i++) {
        const float q = frac(time_ * 0.9f + i * 0.37f), z = 0.95f + 1.6f * h01(i * 11 + (int)(time_ * 0.9f + i * 0.37f) * 5), x = X0 * (h01(i * 11 + 1 + (int)(time_ * 0.9f + i * 0.37f) * 3) * 1.6f - 0.8f), r = 0.42f * q / z;
        const V2 c = P(x, G, z);
        Pts p;
        for (int j = 0; j <= 14; j++) p.push_back({c.x + std::cos(j * TAU / 14.f) * r, c.y + std::sin(j * TAU / 14.f) * r * 0.3f});
        pen(p, 1.6f * (1.f - q) + 0.2f, 0);
    }
}

// A wind chime under the eaves.
void MangaUniverse::chime(float W, float H) {
    sky(-1.f, 0.f, W + 1.f, H + 0.5f, 0.f, 0.45f);
    heap(W * 0.68f + time_ * 0.03f, H * 0.06f, W * 1.0f, H * 0.52f, 77, 0.05f);
    leaves({W * 0.02f, H * 0.10f}, W * 0.20f, 411, 0x62a058, 0.62f);
    leaves({W * 0.20f, H * 0.02f}, W * 0.15f, 412, 0x72ac5e, 0.55f);
    // the eaves, in black, a blind rolled up
    shape({{-1.f, H * 0.90f}, {W + 1.f, H * 0.80f}, {W + 1.f, H + 1.f}, {-1.f, H + 1.f}}, shd(0x54443e), 0.9f, 1.8f);
    for (int i = 0; i < 9; i++) { const float x = W * (0.02f + 0.125f * i), y = H * (0.90f - 0.10f * (x / W)); shape({{x, y + 0.06f}, {x + 0.34f, y + 0.02f}, {x + 0.34f, y - 0.42f}, {x, y - 0.38f}}, shd(0x6e5a4e), 1.f, 1.2f); }
    // the chime
    const V2 a{W * 0.38f, H * 0.845f};
    const float s = std::min(W, H) * 0.15f, th = chimeA_;
    auto P = [&](float x, float y) { const float c = std::cos(th), n = std::sin(th); return V2{a.x + x * c - y * n, a.y + x * n + y * c}; };
    auto Q = [&](float x, float y) { const float t2 = th * 2.1f + 0.10f * std::sin(windT_ * 1.7f), c = std::cos(t2), n = std::sin(t2); const V2 o = P(0.f, -3.1f * s); return V2{o.x + x * c - y * n, o.y + x * n + y * c}; };
    pen({a, P(0.f, -1.0f * s)}, 1.6f, 0);
    {
        Pts g;
        for (int i = 0; i <= 20; i++) { const float an = lerpf(-0.62f, PI + 0.62f, i / 20.f); g.push_back(P(std::cos(an) * 1.12f * s, -2.0f * s + std::sin(an) * 1.02f * s)); }
        shape(g, lerp(K(CLIT), lit(0xbfe4f0), 0.55f), 0.f, 2.0f);
        // goldfish painted on the glass
        for (int i = 0; i < 2; i++) {
            const V2 o{i ? 0.42f * s : -0.38f * s, (i ? -1.72f : -2.18f) * s};
            const float d = i ? -1.f : 1.f;
            shape(curve({P(o.x + d * 0.30f * s, o.y), P(o.x, o.y + 0.15f * s), P(o.x - d * 0.24f * s, o.y + 0.02f * s), P(o.x - d * 0.52f * s, o.y + 0.17f * s), P(o.x - d * 0.44f * s, o.y - 0.02f * s), P(o.x - d * 0.52f * s, o.y - 0.18f * s), P(o.x - d * 0.22f * s, o.y - 0.05f * s), P(o.x, o.y - 0.14f * s)}, true, "   ! !", 3), K(RED), 0.25f, 1.2f);
        }
        pen(curve({P(-0.80f * s, -1.55f * s), P(-0.55f * s, -1.22f * s), P(-0.18f * s, -1.10f * s)}, false, "", 5), 2.6f, 1);
        pen(curve({P(0.86f * s, -2.35f * s), P(0.95f * s, -2.0f * s), P(0.84f * s, -1.66f * s)}, false, "", 5), 1.4f, 1);
        pen(curve({P(-0.90f * s, -2.60f * s), P(0.f, -2.74f * s), P(0.90f * s, -2.60f * s)}, false, "", 6), 1.6f, 0);
    }
    pen({P(0.f, -1.9f * s), P(0.f, -3.1f * s), Q(0.f, -0.5f * s)}, 1.4f, 0);
    shape({Q(-0.36f * s, -0.5f * s), Q(0.36f * s, -0.5f * s), Q(0.36f * s, -2.5f * s), Q(-0.36f * s, -2.5f * s)}, lit(0xfffdf4), 0.f, 1.6f);
    for (int i = 0; i < 3; i++) shape({Q(-0.36f * s, (-1.70f - 0.28f * i) * s), Q(0.36f * s, (-1.58f - 0.28f * i) * s), Q(0.36f * s, (-1.70f - 0.28f * i) * s), Q(-0.36f * s, (-1.82f - 0.28f * i) * s)}, lit(0x6fa8d4), 0.3f, 0.f);
    // its sound
    for (int i = 0; i < 3; i++) {
        const float q = saturate(std::fabs(chimeV_) * 1.2f), r = (1.7f + 0.34f * i) * s;
        if (q < 0.05f) break;
        Pts p;
        for (int j = 0; j <= 8; j++) p.push_back(P(std::cos(0.10f + j * 0.09f) * r, -1.9f * s + std::sin(0.10f + j * 0.09f) * r));
        pen(p, 1.8f * q, 1);
    }
}

// A bus stop above the sea, sunflowers.
void MangaUniverse::stop(float W, float H) {
    const float hz = H * 0.36f;
    sky(-1.f, hz, W + 1.f, H + 0.5f, 0.f, 0.52f);
    heap(W * 0.42f + time_ * 0.03f, hz - 0.1f, W * 0.40f, H * 0.42f, 47, 0.10f);
    heap(W * 0.92f + time_ * 0.03f, hz - 0.1f, W * 0.30f, H * 0.62f, 49, 0.05f);
    Paint k;
    k.kind = SEA;
    k.c = K(W0);
    k.p[0] = K(W1).x; k.p[1] = K(W1).y; k.p[2] = K(W1).z; k.p[3] = 0.8f;
    const float uv[8] = {0, 0, W, 0, W, 1, 0, 1};
    quad(X({-1.f, hz}), X({W + 1.f, hz}), X({W + 1.f, 0.5f}), X({-1.f, 0.5f}), k, uv);
    pen({{-1.f, hz}, {W + 1.f, hz}}, 1.1f, 0);
    // the road
    shape({{-1.f, H * 0.20f}, {W + 1.f, H * 0.24f}, {W + 1.f, -1.f}, {-1.f, -1.f}}, lit(0xd6d2ca), 0.f, 1.6f);
    shape({{-1.f, H * 0.20f}, {W + 1.f, H * 0.24f}, {W + 1.f, H * 0.205f}, {-1.f, H * 0.165f}}, shd(0xaea69c), 0.4f, 1.1f);
    // the shelter
    {
        const float x = W * 0.36f, y = H * 0.16f, w = W * 0.21f, h = H * 0.40f;
        box(x, y, x + w, y + h, shd(0xa88c70), 0.45f, 1.6f);
        for (int i = 1; i < 9; i++) pen({{x + w * i / 9.f, y}, {x + w * i / 9.f, y + h}}, 1.0f, 0);
        box(x + 0.18f, y + h * 0.42f, x + w * 0.42f, y + h * 0.82f, lerp(K(W0), K(S3), 0.5f), 0.f, 1.4f);
        box(x + w * 0.55f, y + h * 0.40f, x + w * 0.90f, y + h * 0.80f, lit(0xf8f0dc), 0.f, 1.2f);
        for (int i = 0; i < 4; i++) pen({{x + w * 0.60f, y + h * (0.72f - 0.08f * i)}, {x + w * 0.84f, y + h * (0.72f - 0.08f * i)}}, 1.f, 0);
        box(x + 0.15f, y + h * 0.20f, x + w - 0.15f, y + h * 0.27f, lit(0xd8b088), 0.f, 1.4f);
        for (int i = 0; i < 3; i++) box(x + 0.3f + i * (w - 0.7f) * 0.5f, y - 0.02f, x + 0.38f + i * (w - 0.7f) * 0.5f, y + h * 0.20f, shd(0x6a5444), 0.85f, 1.f);
        shape({{x - 0.35f, y + h}, {x + w + 0.35f, y + h + 0.05f}, {x + w + 0.15f, y + h + 0.52f}, {x - 0.1f, y + h + 0.46f}}, shd(0x5a6a80), 0.72f, 1.7f);
        for (int i = 1; i < 12; i++) { const float u = i / 12.f; pen({{lerpf(x - 0.35f, x + w + 0.35f, u), y + h + 0.03f}, {lerpf(x - 0.1f, x + w + 0.15f, u), y + h + 0.48f}}, 0.9f, 0); }
    }
    // the stop's sign
    {
        const float x = W * 0.66f, y = H * 0.13f, r = H * 0.085f;
        box(x - 0.05f, y, x + 0.05f, y + H * 0.46f, lit(0xe0dcd4), 0.f, 1.5f);
        disc({x, y + H * 0.50f}, r, K(RED) * K(AMB), 0.f, 1.7f);
        disc({x, y + H * 0.50f}, r * 0.74f, lit(0xffffff), 0.f, 1.1f);
        sign(BUS, {x, y + H * 0.50f}, r * 0.52f, false, shd(0x302830), 1.f);
        box(x - r * 0.9f, y + H * 0.24f, x + r * 0.9f, y + H * 0.39f, lit(0xfdfaf0), 0.f, 1.4f);
        for (int i = 0; i < 4; i++) pen({{x - r * 0.7f, y + H * (0.365f - 0.03f * i)}, {x + r * 0.7f, y + H * (0.365f - 0.03f * i)}}, 0.9f, 0);
        shape({{x - 0.45f, y + 0.1f}, {x + 0.45f, y + 0.1f}, {x + 0.55f, y - 0.14f}, {x - 0.55f, y - 0.14f}}, shd(0xb4b0a8), 0.4f, 1.4f);
    }
    // sunflowers, near
    for (int i = 0; i < 7; i++) {
        const float x = i < 4 ? W * (0.045f + 0.068f * i) : W * (0.80f + 0.075f * (i - 4)), h = H * (0.32f + 0.20f * h01(i * 3 + 1)), sw = 0.10f * std::sin(windT_ * 1.5f + i) * (0.4f + wind_), r = H * (0.062f + 0.02f * h01(i * 3 + 2));
        const V2 c{x + sw, h};
        pen({{x, -0.3f}, {x + sw * 0.4f, h * 0.55f}, c}, 3.4f, 0);
        for (int j = 0; j < 3; j++) { const float ly = h * (0.25f + 0.22f * j), d = (i + j) % 2 ? 1.f : -1.f; shape(curve({{x, ly}, {x + d * r * 0.9f, ly + r * 0.5f}, {x + d * r * 1.7f, ly + r * 0.1f}, {x + d * r * 0.8f, ly - r * 0.25f}}, true, "! !", 4), lit(0x6fa850), 0.35f, 1.3f); }
        for (int j = 0; j < 14; j++) { const float a = j * TAU / 14.f + i; const V2 u = polar(a), n{-u.y, u.x}; shape(curve({c + u * (r * 0.5f) + n * (r * 0.16f), c + u * (r * 0.95f) + n * (r * 0.17f), c + u * (r * 1.32f), c + u * (r * 0.95f) - n * (r * 0.17f), c + u * (r * 0.5f) - n * (r * 0.16f)}, true, "! ! !", 2), lit(0xffc93a), j % 3 == 0 ? 0.18f : 0.f, 1.1f); }
        disc(c, r * 0.58f, shd(0x6a4630), 0.86f, 1.4f);
    }
}

// A street going down to the sea.
void MangaUniverse::slope(float W, float H) {
    const float hz = H * 0.48f;
    sky(-1.f, hz, W + 1.f, H + 0.5f, 0.9f, 0.62f);
    disc({W * 0.52f, hz + H * 0.075f}, W * 0.085f, lerp(K(SUN), vec3(1.f), 0.4f), 0.f, 1.3f);
    heap(W * 0.30f + time_ * 0.03f, hz + H * 0.16f, W * 0.9f, H * 0.12f, 57, 0.15f);
    Paint k;
    k.kind = SEA;
    k.c = lerp(K(D3), K(D2), 0.35f);
    const vec3 nr = lerp(K(D2), K(D1), 0.55f);
    k.p[0] = nr.x; k.p[1] = nr.y; k.p[2] = nr.z; k.p[3] = 0.4f;
    const float uv[8] = {0, 0, W, 0, W, 1, 0, 1};
    quad(X({-1.f, hz}), X({W + 1.f, hz}), X({W + 1.f, hz - H * 0.14f}), X({-1.f, hz - H * 0.14f}), k, uv);
    pen({{-1.f, hz}, {W + 1.f, hz}}, 1.1f, 0);
    const V2 V{W * 0.52f, hz - H * 0.10f};
    shape({{V.x - W * 0.05f, V.y}, {V.x + W * 0.05f, V.y}, {W * 1.02f, -1.f}, {-W * 0.02f, -1.f}}, lit(0xd8cec4), 0.f, 1.5f);
    // its houses, down both sides
    for (int i = 4; i >= 0; i--)
        for (int d = -1; d <= 1; d += 2) {
            const float s = std::pow(0.62f, (float)i), n = std::pow(0.62f, (float)i + 1.f);
            const float xa = V.x + d * W * 0.50f * s, xb = V.x + d * W * 0.50f * n, ya = V.y - H * 0.42f * s, yb = V.y - H * 0.42f * n, ha = H * (0.40f + 0.06f * h01(i * 5 + d + 2)) * s;
            const float hb = ha * 0.62f;
            const vec3 wall = lerp(d > 0 ? shd(0xc4b2a8) : lit(0xf0dcc6), K(D3), 0.09f * i);
            shape({{xb, yb + hb}, {xa, ya + ha}, {xa, ya}, {xb, yb}}, wall, d > 0 ? 0.40f : 0.f, 1.7f - 0.2f * i);
            // the roof's edge, tiles
            shape({{xb, yb + hb * 1.02f}, {xa, ya + ha * 1.02f}, {xa - d * W * 0.07f * s, ya + ha * 0.93f}, {xb - d * W * 0.07f * n, yb + hb * 0.93f}}, shd(0x5c6478), 0.86f, 1.5f - 0.2f * i);
            shape({{xb, yb + hb * 1.02f}, {xa, ya + ha * 1.02f}, {xa + d * W * 0.2f * s, ya + ha * 1.35f}, {xb + d * W * 0.2f * n, yb + hb * 1.35f}}, lerp(shd(0x7c8498), K(D3), 0.1f * i), 0.6f, 1.4f - 0.2f * i);
            for (int j = 1; j < 6; j++) { const float u = j / 6.f; const V2 p = mix(V2{xb, yb + hb * 1.02f}, V2{xa, ya + ha * 1.02f}, u), q = mix(V2{xb + d * W * 0.2f * n, yb + hb * 1.35f}, V2{xa + d * W * 0.2f * s, ya + ha * 1.35f}, u); pen({p, q}, 0.9f, 0); }
            for (int f = 0; f < 2; f++)
                for (int w = 0; w < 2; w++) {
                    const float u0 = 0.16f + 0.42f * w, u1 = u0 + 0.26f, v0 = 0.16f + 0.40f * f, v1 = v0 + 0.24f;
                    auto at = [&](float u, float v) { return V2{lerpf(xb, xa, u), lerpf(yb, ya, u) + lerpf(hb, ha, u) * v}; };
                    const bool on = (i + f * 2 + w + (d > 0)) % 3 == 0;
                    shape({at(u0, v1), at(u1, v1), at(u1, v0), at(u0, v0)}, on ? K(SUN) : shd(0x56607c), on ? 0.f : 0.72f, 1.3f - 0.15f * i);
                }
        }
    // rail, steps' edge lines, poles and a net of wires
    for (int i = 0; i < 6; i++) { const float u = std::pow(0.66f, (float)i), y = V.y - H * 0.40f * u; pen({{V.x - W * 0.40f * u, y}, {V.x + W * 0.40f * u, y}}, 1.2f, 0); }
    for (int i = 0; i < 3; i++) { const float u = std::pow(0.60f, (float)(2 - i)); pole(V.x - W * 0.34f * u, V.y - H * 0.36f * u, V.y + H * 0.42f * u, 0.85f * u); }
    auto arm = [&](int i, int j, int d) { const float u = std::pow(0.60f, (float)(2 - i)); return V2{V.x - W * 0.34f * u + d * (1.0f + 0.1f * j) * 0.85f * u, V.y + H * 0.42f * u - (0.55f + 1.05f * j) * 0.85f * u + 0.3f * u}; };
    for (int i = 0; i < 2; i++) wires({arm(i, 0, -1), arm(i, 0, 1), arm(i, 1, -1), arm(i, 1, 1)}, {arm(i + 1, 0, -1), arm(i + 1, 0, 1), arm(i + 1, 1, -1), arm(i + 1, 1, 1)}, 0.25f);
    wires({arm(2, 0, 1), arm(2, 1, 1), arm(2, 1, -1)}, {{W + 1.f, H * 0.98f}, {W + 1.f, H * 0.90f}, {W + 1.f, H * 0.86f}}, 0.5f);
    wires({arm(2, 0, -1), arm(2, 1, -1)}, {{-1.f, H * 1.02f}, {-1.f, H * 0.95f}}, 0.2f);
    leaves({W * 0.97f, H * 0.13f}, W * 0.17f, 421, 0x5c9450, 0.80f);
    leaves({W * 0.03f, H * 0.04f}, W * 0.15f, 422, 0x5c9450, 0.80f);
    // a cat's way: a bicycle left against the wall
}

// A vending machine, its light on the evening.
void MangaUniverse::vending(float W, float H) {
    sky(-1.f, H * 0.2f, W + 1.f, H + 0.5f, 0.7f, 0.85f);
    box(-1.f, H * 0.17f, W + 1.f, H * 0.86f, shd(0x8c94a8), 0.55f, 1.4f);
    for (int j = 0; j < 7; j++) pen({{-1.f, H * (0.27f + 0.095f * j)}, {W + 1.f, H * (0.27f + 0.095f * j)}}, 1.f, 0);
    box(-1.f, -1.f, W + 1.f, H * 0.17f, shd(0x9a94a0), 0.35f, 1.5f);
    const float x = W * 0.24f, w = W * 0.52f, y = H * 0.10f, h = H * 0.70f;
    shape({{x - 0.5f, H * 0.16f}, {x + w + 0.5f, H * 0.16f}, {x + w + 1.3f, -0.6f}, {x - 1.3f, -0.6f}}, lerp(K(SUN), vec3(1.f), 0.35f), 0.f, 0.f);
    box(x, y, x + w, y + h, K(RED) * K(AMB), 0.f, 2.0f);
    box(x + w * 0.86f, y, x + w, y + h, K(RED) * K(SHD), 0.45f, 1.2f);
    box(x + w * 0.07f, y + h * 0.42f, x + w * 0.80f, y + h * 0.93f, lerp(K(SUN), vec3(1.f), 0.6f), 0.f, 1.6f);
    const unsigned C[5] = {0x4a90d8, 0xe8b430, 0x58a868, 0xd8584a, 0xe8e4dc};
    for (int j = 0; j < 3; j++) {
        const float yy = y + h * (0.45f + 0.16f * j);
        for (int i = 0; i < 5; i++) { const float a = x + w * (0.11f + 0.138f * i); box(a, yy, a + w * 0.085f, yy + h * 0.105f, lit(C[(i * 2 + j) % 5]), (i + j) % 3 ? 0.f : 0.3f, 1.1f); }
        pen({{x + w * 0.07f, yy - h * 0.012f}, {x + w * 0.80f, yy - h * 0.012f}}, 1.4f, 0);
    }
    box(x + w * 0.12f, y + h * 0.07f, x + w * 0.70f, y + h * 0.18f, shd(0x34343c), 1.f, 1.4f);
    box(x + w * 0.56f, y + h * 0.24f, x + w * 0.78f, y + h * 0.36f, lit(0xe0dcd4), 0.f, 1.2f);
    disc({x + w * 0.63f, y + h * 0.30f}, 0.07f, shd(0x34343c), 1.f, 0.f);
    for (int i = 0; i < 3; i++) { const float a = time_ * (1.1f + 0.3f * i) + i * 2.f; disc({x + w * 0.45f + 0.9f * std::cos(a) * w * 0.4f, y + h * 0.98f + 0.28f * std::sin(a * 1.7f)}, 0.045f, shd(0x34343c), 1.f, 0.f); } // moths
}

// A gull on a post.
void MangaUniverse::post(float W, float H) {
    const float hz = H * 0.42f;
    sky(-1.f, hz, W + 1.f, H + 0.5f, 0.3f, 0.35f);
    heap(W * 0.2f + time_ * 0.03f, hz - 0.1f, W * 0.9f, H * 0.35f, 97, 0.25f);
    Paint k;
    k.kind = SEA;
    k.c = K(W0);
    k.p[0] = K(W1).x; k.p[1] = K(W1).y; k.p[2] = K(W1).z; k.p[3] = 0.8f;
    const float uv[8] = {0, 0, W, 0, W, 1, 0, 1};
    quad(X({-1.f, hz}), X({W + 1.f, hz}), X({W + 1.f, -1.f}), X({-1.f, -1.f}), k, uv);
    const float x = W * 0.60f, y = H * 0.38f, s = H * 0.17f, look = std::sin(time_ * 0.5f) > 0.6f ? -1.f : 1.f;
    box(x - 0.42f * s, -1.f, x + 0.42f * s, y, shd(0x8a7462), 0.45f, 1.7f);
    for (int i = 0; i < 4; i++) pen({{x - 0.28f * s + 0.18f * i * s, y - 0.1f}, {x - 0.26f * s + 0.18f * i * s, 0.f}}, 1.1f, 2);
    for (int d = 0; d < 2; d++) pen({{x + (0.0f + 0.2f * d) * s, y}, {x + (0.02f + 0.18f * d) * s, y + 0.5f * s}}, 2.f, 0);
    shape(curve({{x + 0.75f * s, y + 1.15f * s}, {x + 0.35f * s, y + 1.35f * s}, {x - 0.45f * s, y + 0.95f * s}, {x - 1.5f * s, y + 0.55f * s}, {x - 0.6f * s, y + 0.45f * s}, {x + 0.3f * s, y + 0.42f * s}, {x + 0.8f * s, y + 0.75f * s}}, true, "   !", 5), lit(0xffffff), 0.f, 1.7f);
    shape(curve({{x + 0.3f * s, y + 1.2f * s}, {x - 0.45f * s, y + 0.98f * s}, {x - 1.6f * s, y + 0.60f * s}, {x - 0.5f * s, y + 0.62f * s}, {x + 0.25f * s, y + 0.85f * s}}, true, "  !", 5), shd(0x9aa4b4), 0.42f, 1.4f);
    disc({x + 0.62f * s, y + 1.45f * s}, 0.36f * s, lit(0xffffff), 0.f, 1.6f);
    shape({{x + (0.62f + 0.30f * look) * s, y + 1.54f * s}, {x + (0.62f + 0.78f * look) * s, y + 1.38f * s}, {x + (0.62f + 0.28f * look) * s, y + 1.34f * s}}, lit(0xf4b030), 0.f, 1.3f);
    disc({x + (0.62f + 0.12f * look) * s, y + 1.52f * s}, 0.05f * s, shd(0x202028), 1.f, 0.f);
}

// What comes out of its frame: the cat, its tail hanging over the page (page units, the panel's corners).
void MangaUniverse::over(int scene, const V2* q, float a) {
    if (scene != CAT || a < 0.5f) return;
    const V2 org = org_;
    const float k0 = k_;
    const float H = q[0].y - q[3].y, W = q[1].x - q[0].x;
    k_ = 1.25f * std::min(1.f, H / 4.6f); // (smaller in a low panel, and clear of the section's caption)
    const float x = std::min(std::max(q[0].x + 0.60f * W, bare_ ? -99.f : capW_ + 0.45f + 1.4f * k_), q[1].x - 1.55f * k_), u = (x - q[0].x) / W;
    org_ = {x, q[3].y + H * 0.40f + 0.26f - 0.55f * u};
    const vec3 c = shd(0x3a3440), l = lit(0xf0ece4);
    const float br = 0.02f * std::sin(time_ * 1.4f), sw = std::sin(time_ * 0.9f), ear = std::sin(time_ * 0.7f) > 0.93f ? 0.06f : 0.f;
    // its tail, over the wall and out of the panel
    Pts t;
    for (int i = 0; i <= 9; i++) { const float v = i / 9.f; t.push_back({-1.02f - 0.30f * std::sin(v * 2.4f) + 0.24f * sw * v * v, 0.24f - 2.0f * v + 0.25f * v * v}); }
    shape(limb(t, {0.12f, 0.13f, 0.13f, 0.13f, 0.12f, 0.12f, 0.12f, 0.12f, 0.11f, 0.05f}), c, 1.f, 1.6f);
    // lying along the wall
    shape(curve({{-1.12f, 0.06f}, {-1.18f, 0.42f}, {-0.86f, 0.76f + br}, {-0.2f, 0.80f + br}, {0.42f, 0.70f}, {0.80f, 0.56f}, {1.05f, 0.05f}, {0.4f, -0.02f}, {-0.5f, 0.f}}, true, "!     !", 5), c, 1.f, 1.8f);
    shape(limb({{0.65f, 0.16f}, {1.05f, 0.04f}, {1.36f, -0.02f}}, {0.14f, 0.12f, 0.10f}), c, 1.f, 1.4f);
    shape(limb({{1.26f, 0.f}, {1.42f, -0.02f}}, {0.10f, 0.09f}), l, 0.f, 1.2f);
    // the head
    shape(curve({{0.62f, 0.86f}, {0.66f, 1.12f}, {0.72f, 1.40f + ear}, {0.92f, 1.22f}, {1.14f, 1.22f}, {1.36f, 1.38f}, {1.40f, 1.08f}, {1.42f, 0.82f}, {1.24f, 0.58f}, {0.98f, 0.52f}, {0.74f, 0.62f}}, true, "  !!!!", 4), c, 1.f, 1.8f);
    const float bl = frac(time_ * 0.13f) > 0.975f ? 0.12f : 1.f;
    for (int d = -1; d <= 1; d += 2) {
        const float x = 1.06f + 0.19f * d;
        shape(curve({{x - 0.10f, 0.92f}, {x, 0.92f + 0.085f * bl}, {x + 0.10f, 0.92f}, {x, 0.92f - 0.07f * bl}}, true, "! !", 3), lerp(K(SUN), vec3(1.f), 0.1f), 0.f, 0.f);
        shape(curve({{x - 0.022f, 0.92f}, {x, 0.92f + 0.08f * bl}, {x + 0.022f, 0.92f}, {x, 0.92f - 0.065f * bl}}, true, "! !", 2), c, 1.f, 0.f);
        // whiskers, left white
        for (int j = 0; j < 2; j++) shape({{1.06f + 0.10f * d, 0.74f - 0.03f * j}, {1.06f + 0.52f * d, 0.80f - 0.13f * j}, {1.06f + 0.10f * d, 0.725f - 0.03f * j}}, l, 0.f, 0.f);
    }
    shape({{1.02f, 0.79f}, {1.10f, 0.79f}, {1.06f, 0.745f}}, lit(0xe8a0a0), 0.f, 0.f);
    org_ = org;
    k_ = k0;
}
