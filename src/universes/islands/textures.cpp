// ISLANDS' small repeating textures, worked out once as the universe is made (mipmapped: what is finer than a pixel fades
// into its mean, nothing shimmers far away): the noises, the sea's ripples and its foam, the forest's crowns seen from
// above, the light's net under the water.
#include <algorithm>
#include <cmath>
#include <vector>

#include <glad/gl.h>

#include "universes/islands/world.hpp"

namespace isl {

namespace {

// value noise repeating every `per` cells
float pnoise(float x, float y, int per, uint32_t seed) {
    const int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float u = x - (float)xi, v = y - (float)yi;
    u = u * u * u * (u * (u * 6.f - 15.f) + 10.f);
    v = v * v * v * (v * (v * 6.f - 15.f) + 10.f);
    auto h = [&](int a, int b) { return hashf(hashu((uint32_t)(((a % per) + per) % per) * 7919u + (uint32_t)(((b % per) + per) % per) * 104729u + seed)); };
    return lerpf(lerpf(h(xi, yi), h(xi + 1, yi), u), lerpf(h(xi, yi + 1), h(xi + 1, yi + 1), u), v);
}
float pfbm(float x, float y, int per, int oct, uint32_t seed) {
    float s = 0.f, a = 0.5f, n = 0.f;
    for (int i = 0; i < oct; i++) {
        s += a * pnoise(x * (float)per, y * (float)per, per, seed + (uint32_t)i * 131u);
        n += a;
        a *= 0.5f;
        per *= 2;
    }
    return s / n;
}

GLuint upload(int n, const std::vector<unsigned char>& px) {
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glGenerateMipmap(GL_TEXTURE_2D);
    return t;
}
unsigned char b8(float v) { return (unsigned char)std::clamp((int)std::lround(v * 255.f), 0, 255); }

// jittered cells, `per` a side, repeating: the nearest point's distance and number, the second nearest's distance
struct Cells { float d1, d2; uint32_t id; float cx, cy; };
Cells cells(float x, float y, int per, uint32_t seed) {
    x *= (float)per;
    y *= (float)per;
    const int xi = (int)std::floor(x), yi = (int)std::floor(y);
    Cells c{9.f, 9.f, 0, 0, 0};
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            const int a = (((xi + i) % per) + per) % per, b = (((yi + j) % per) + per) % per;
            const uint32_t h = hashu((uint32_t)a * 7919u + (uint32_t)b * 104729u + seed);
            const float px = (float)(xi + i) + 0.15f + 0.7f * hashf(h), py = (float)(yi + j) + 0.15f + 0.7f * hashf(h + 1u);
            const float d = std::sqrt((px - x) * (px - x) + (py - y) * (py - y));
            if (d < c.d1) { c.d2 = c.d1; c.d1 = d; c.id = h; c.cx = x - px; c.cy = y - py; }
            else if (d < c.d2) c.d2 = d;
        }
    return c;
}

} // namespace

void bakeTextures(unsigned tex[4]) {
    const int N = 256;
    std::vector<unsigned char> px((size_t)N * N * 4);
    auto each = [&](auto f) {
        for (int j = 0; j < N; j++)
            for (int i = 0; i < N; i++) f((float)i / N, (float)j / N, &px[((size_t)j * N + i) * 4]);
    };
    // the noises: three broad ones, a fine grain
    each([&](float u, float v, unsigned char* o) {
        o[0] = b8((pfbm(u, v, 4, 5, 1u) - 0.5f) * 1.6f + 0.5f);
        o[1] = b8((pfbm(u, v, 8, 5, 2u) - 0.5f) * 1.6f + 0.5f);
        o[2] = b8((pfbm(u, v, 16, 4, 3u) - 0.5f) * 1.6f + 0.5f);
        o[3] = b8((pfbm(u, v, 48, 2, 4u) - 0.5f) * 1.4f + 0.5f);
    });
    tex[0] = upload(N, px);
    // the ripples: a sum of waves, each a whole number of times across the tile, their slopes and their height; the foam's
    // lace
    {
        struct W { int kx, ky; float a, ph; };
        std::vector<W> ws;
        for (uint32_t k = 0; ws.size() < 46; k++) {
            const float an = (hashf(k * 3u + 11u) - 0.5f) * 4.6f, len = 3.f + 23.f * hashf(k * 3u + 12u) * hashf(k * 7u + 13u);
            const W w{(int)std::lround(std::cos(an) * len), (int)std::lround(std::sin(an) * len), 0.f, hashf(k * 3u + 14u) * TAU};
            const float l = std::sqrt((float)(w.kx * w.kx + w.ky * w.ky));
            if (l < 2.f) continue;
            ws.push_back({w.kx, w.ky, 1.f / std::pow(l, 1.25f), w.ph});
        }
        std::vector<float> f((size_t)N * N * 3);
        std::vector<float> sn(1024);
        for (int i = 0; i < 1024; i++) sn[i] = std::sin(TAU * i / 1024.f);
        float ms = 1e-6f, mh = 1e-6f;
        for (int j = 0; j < N; j++)
            for (int i = 0; i < N; i++) {
                float sx = 0, sy = 0, h = 0;
                for (const W& w : ws) {
                    const int p = (((w.kx * i + w.ky * j) * (1024 / N) + (int)(w.ph * 163.f)) % 1024 + 1024) % 1024;
                    h += w.a * sn[p];
                    const float c = w.a * sn[(p + 256) & 1023];
                    sx += c * (float)w.kx;
                    sy += c * (float)w.ky;
                }
                float* o = &f[((size_t)j * N + i) * 3];
                o[0] = sx; o[1] = sy; o[2] = h;
                ms = std::max({ms, std::fabs(sx), std::fabs(sy)});
                mh = std::max(mh, std::fabs(h));
            }
        each([&](float u, float v, unsigned char* o) {
            const float* g = &f[((size_t)std::lround(v * N) * N + (size_t)std::lround(u * N)) * 3];
            o[0] = b8(0.5f + 0.5f * g[0] / ms);
            o[1] = b8(0.5f + 0.5f * g[1] / ms);
            o[2] = b8(0.5f + 0.5f * g[2] / mh);
            const Cells a = cells(u + 0.03f * pfbm(u, v, 6, 2, 21u), v + 0.03f * pfbm(u, v, 6, 2, 22u), 12, 31u), b = cells(u, v, 25, 32u);
            o[3] = b8(0.65f * std::pow(saturate(1.f - (a.d2 - a.d1) * 1.5f), 2.f) + 0.35f * std::pow(saturate(1.f - (b.d2 - b.d1) * 1.5f), 2.f));
        });
        tex[1] = upload(N, px);
    }
    // the crowns: round heads side by side, their slopes, their height, a number each
    {
        const int per = 14;
        auto height = [&](float u, float v) {
            const Cells c = cells(u, v, per, 51u);
            const float r = c.d1 / (0.62f + 0.3f * hashf(c.id + 5u));
            const float dome = std::sqrt(std::max(0.f, 1.f - r * r)) * (0.65f + 0.35f * hashf(c.id + 9u));
            return dome * (0.82f + 0.36f * (pfbm(u, v, 56, 2, 52u) - 0.5f) * 2.f);
        };
        std::vector<float> h((size_t)N * N);
        for (int j = 0; j < N; j++)
            for (int i = 0; i < N; i++) h[(size_t)j * N + i] = height((float)i / N, (float)j / N);
        each([&](float u, float v, unsigned char* o) {
            const int i = (int)std::lround(u * N), j = (int)std::lround(v * N);
            auto H = [&](int a, int b) { return h[(size_t)((b + N) % N) * N + (size_t)((a + N) % N)]; };
            const Cells c = cells(u, v, per, 51u);
            o[0] = b8(0.5f + (H(i - 1, j) - H(i + 1, j)) * 1.6f);
            o[1] = b8(0.5f + (H(i, j - 1) - H(i, j + 1)) * 1.6f);
            o[2] = b8(H(i, j));
            o[3] = b8(hashf(c.id + 3u));
        });
        tex[2] = upload(N, px);
    }
    // the light's net under a rippled surface, two of them
    each([&](float u, float v, unsigned char* o) {
        for (int k = 0; k < 4; k++) {
            const float t = 23.f + 5.f * (float)k, X = u * TAU - 250.f, Y = v * TAU - 250.f;
            float ix = X, iy = Y, c = 1.f;
            for (int n = 0; n < 5; n++) {
                const float tt = t * (1.f - 3.5f / (float)(n + 1));
                const float nx = X + std::cos(tt - ix) + std::sin(tt + iy), ny = Y + std::sin(tt - iy) + std::cos(tt + ix);
                ix = nx;
                iy = ny;
                const float a = X / (std::sin(ix + tt) / 0.005f), b = Y / (std::cos(iy + tt) / 0.005f);
                c += 1.f / std::max(1e-4f, std::sqrt(a * a + b * b));
            }
            c = 1.17f - std::pow(c / 5.f, 1.4f);
            o[k] = b8(std::pow(std::fabs(c), 8.f));
        }
    });
    tex[3] = upload(N, px);
    glBindTexture(GL_TEXTURE_2D, 0);
}

} // namespace isl
