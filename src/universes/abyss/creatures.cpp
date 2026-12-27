// ABYSS's living things (see creatures.hpp).
#include "universes/abyss/creatures.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "universes/abyss/creature_shaders.hpp"

namespace {
namespace sh = abyss_creatures;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;

GLuint make(const std::string& vs, const char* fs, const char* name, const char* more = "") {
    const std::string head = std::string("#version 330 core\n") + sh::COMMON;
    return ugl::program((head + vs).c_str(), (head + sh::LIT + more + fs).c_str(), name);
}
float hashf(float x) { const float s = std::sin(x * 12.9898f + 4.1f) * 43758.5453f; return s - std::floor(s); }
float wrap(float x) { return x - std::floor(x); }
vec3 rotate(const vec3& v, const vec3& k, float a) {
    const float c = std::cos(a), s = std::sin(a);
    return v * c + cross(k, v) * s + k * (dot(k, v) * (1.f - c));
}
// (a curve worked out at every fourth node only: the ones between, on a smooth line through them)
constexpr int EVERY = 4;
int next(int i) { return i == AbyssCreatures::W - 1 ? AbyssCreatures::W : std::min(i + EVERY, AbyssCreatures::W - 1); }
void between(std::vector<vec3>& p, std::vector<float>& r) {
    const int n = (int)p.size();
    for (int i = 0; i + 1 < n; i += EVERY) {
        const int a = std::max(i - EVERY, 0), c = std::min(i + EVERY, n - 1), d = std::min(i + 2 * EVERY, n - 1);
        for (int j = i + 1; j < c; j++) {
            const float f = (float)(j - i) / (c - i);
            p[j] = p[i] + ((p[c] - p[a]) + ((p[a] * 2.f - p[i] * 5.f + p[c] * 4.f - p[d]) + ((p[i] - p[c]) * 3.f + p[d] - p[a]) * f) * f) * (0.5f * f);
            r[j] = lerpf(r[i], r[c], f);
        }
    }
}

// The bell's pulse and its margin, as in BELL_GLSL (before its place and size).
float shut(float b) {
    const float f = wrap(b);
    return smoothstepf(0.f, 0.2f, f) * (1.f - smoothstepf(0.24f, 1.f, f)) * (std::fmod(std::floor(b), 2.f) < 0.5f ? 1.f : 0.6f);
}
// (what of it is left at a moment behind the margin's, `lag` beats: rounder and weaker, water damps it)
float trailed(float b, float lag) {
    const float k = saturate(lag * 1.6f);
    const float f = wrap(b), soft = 0.5f - 0.5f * std::cos(TAU * std::pow(f, 0.75f));
    return lerpf(shut(b), 0.6f * soft, k) * std::exp(-2.6f * lag);
}
vec3 leaning(vec3 p, const float* bell) {
    const float cz = std::cos(bell[2]), sz = std::sin(bell[2]), cx = std::cos(bell[3]), sx = std::sin(bell[3]);
    p = vec3(p.x * cz - p.y * sz, p.x * sz + p.y * cz, p.z);
    return vec3(p.x, p.y * cx - p.z * sx, p.y * sx + p.z * cx);
}
vec3 marginAt(float phi, float beat, const float* bell, float t, float lag) {
    const float c = trailed(std::max(beat - 0.16f, 0.f), lag), lap = std::pow(std::fabs(std::sin(phi * 8.f)), 0.7f);
    const float a = 1.5f + 0.35f * c + 0.05f * lap;
    const float r = bell[1] * std::sin(a) * (1.f - 0.17f * c) * (1.f + 0.03f * lap) + 0.35f * std::sin(phi * 3.f + t * 0.7f);
    const float y = bell[0] * std::cos(a) * (1.f + 0.12f * c) - 0.7f * lap;
    return leaning(vec3(r * std::sin(phi), y, r * std::cos(phi)), bell);
}
vec3 xyz(const vec4& v) { return {v.x, v.y, v.z}; }
// The same strength of light whatever the palette (the pale ones would wash the deep out), a pale one given back its hue.
vec3 even(vec3 c, float want) {
    const float hi = std::max({c.x, c.y, c.z, 0.01f}), sat = 1.f - std::min({c.x, c.y, c.z}) / hi, l = luminance(c);
    c = vec3(l) + (c - vec3(l)) * (1.f + 1.2f * (1.f - smoothstepf(0.2f, 0.7f, sat)));
    c = vec3(std::max(c.x, 0.f), std::max(c.y, 0.f), std::max(c.z, 0.f));
    return c * std::min({1.6f, want / std::max(luminance(c), 0.04f), 0.95f / std::max({c.x, c.y, c.z, 0.05f})});
}
} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

AbyssCreatures::Grid AbyssCreatures::grid(int nu, int nv) {
    std::vector<float> v;
    std::vector<unsigned> ix;
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++) { v.push_back((float)i / nu); v.push_back((float)j / nv); }
    for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {
            const unsigned a = j * (nu + 1) + i, b = a + 1, c = a + nu + 1, d = c + 1;
            ix.insert(ix.end(), {a, b, c, b, d, c});
        }
    Grid g;
    g.n = (int)ix.size();
    glGenVertexArrays(1, &g.vao);
    glGenBuffers(1, &g.vbo);
    glGenBuffers(1, &g.ibo);
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * sizeof(unsigned), ix.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindVertexArray(0);
    return g;
}

bool AbyssCreatures::init() {
    comp_ = ugl::program(ugl::FULLSCREEN_VS, sh::COMPOSITE_FS, "abyss creatures composite");
    glGenTextures(1, &curveTex_);
    const std::string bell = sh::BELL_GLSL, spline = sh::SPLINE_GLSL, squid = sh::SQUID_GLSL, ground = sh::GROUND_GLSL;
    progs_[P_BELL] = make(bell + sh::BELL_VS, sh::BELL_FS, "abyss bell");
    progs_[P_TENTACLE] = make(sh::TUBE_VS, sh::TENTACLE_FS, "abyss tentacle");
    progs_[P_FRILL] = make(sh::FRILL_VS, sh::FRILL_FS, "abyss frill");
    progs_[P_OAR] = make(spline + sh::OAR_VS, sh::OAR_FS, "abyss oarfish");
    progs_[P_DORSAL] = make(spline + sh::DORSAL_VS, sh::DORSAL_FS, "abyss dorsal");
    progs_[P_PLUME] = make(sh::TUBE_VS, sh::PLUME_FS, "abyss plume");
    progs_[P_SQUID] = make(squid + sh::SQUID_VS, sh::SQUID_FS, "abyss squid");
    progs_[P_FIN] = make(squid + sh::FIN_VS, sh::FIN_FS, "abyss fin");
    progs_[P_EYE] = make(squid + sh::EYE_VS, sh::EYE_FS, "abyss eye");
    progs_[P_SQUIDARM] = make(sh::TUBE_VS, sh::SQUIDARM_FS, "abyss squid arm");
    progs_[P_WHALE] = make(sh::WHALE_VS, sh::WHALE_FS, "abyss whale");
    progs_[P_GROUND] = make(ground + sh::GROUND_VS, sh::GROUND_FS, "abyss seabed", sh::GROUND_GLSL);
    progs_[P_LIFE] = make(ground + sh::LIFE_VS, sh::LIFE_FS, "abyss colony", sh::GROUND_GLSL);
    progs_[P_SNOW] = make(sh::SNOW_VS, sh::SNOW_FS, "abyss snow");
    static const int SIZE[G_COUNT][2] = {{224, 48}, {8, 254}, {12, 380}, {28, 300}, {6, 700},
                                         {8, 127}, {28, 60}, {8, 24}, {20, 14}, {8, 64}, {48, 72}, {170, 80}, {22, 40}, {1, 1}};
    for (int i = 0; i < G_COUNT; i++) grids_[i] = grid(SIZE[i][0], SIZE[i][1]);
    return glGetError() == GL_NO_ERROR;
}

void AbyssCreatures::resize(int width, int height, vec2 viewC, vec2 viewH, float dist, float fovDeg) {
    width_ = width;
    height_ = height;
    viewC_ = viewC;
    viewH_ = viewH;
    eye_ = vec3(viewC.x, viewC.y, dist);
    // (the board's plane, z = 0, falls on the same pixels as the flat view's)
    vp_ = mat4::perspective(fovDeg * PI / 180.f, (float)width / height, 2.f, 500.f) *
          mat4::lookAt(eye_, vec3(viewC.x, viewC.y, 0.f), vec3(0, 1, 0));
    const int k = gfx::effectsLow() ? 2 : 1; // (EFFECTS low: at half the resolution)
    ms_.create(std::max(1, width / k), std::max(1, height / k), 4);
    flat_.create(ms_.w, ms_.h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
}

void AbyssCreatures::destroy() {
    ms_.destroy();
    flat_.destroy();
    for (GLuint p : progs_) glDeleteProgram(p);
    for (Grid& g : grids_) {
        glDeleteVertexArrays(1, &g.vao);
        glDeleteBuffers(1, &g.vbo);
        glDeleteBuffers(1, &g.ibo);
    }
    glDeleteProgram(comp_);
    glDeleteTextures(1, &curveTex_);
}

void AbyssCreatures::setScene(const Scene& s, uint64_t seed) {
    scene_ = s;
    seed_ = seed;
    seedF_ = (float)(seed % 97) * 0.31f;
    rng_ = Rng(seed ^ 0xC2EA7ull);
    // the colonies: in sight on either side of the well, more of them up the slope, none crowded together
    for (auto& c : col_) c[0] = c[1] = c[2] = c[3] = 0.f;
    for (int i = 0; i < std::min(scene_.count, 8); i++) {
        float best[2] = {0, 0}, far = -1.f;
        for (int tries = 0; tries < 12; tries++) {
            const float sd = scene_.side == 0.f ? (i % 2 ? 1.f : -1.f) : (i % 3 == 2 ? -scene_.side : scene_.side);
            const float z = sd < 0.f ? -15.f - 24.f * rng_.uniform() : -2.f - 34.f * rng_.uniform(), x = sd * rng_.range(0.57f, 0.96f);
            float d = 99.f;
            for (int j = 0; j < i; j++) d = std::min(d, std::hypot((x - colAt_[j]) * 34.f, (z - col_[j][1]) * 0.7f));
            if (d > far) { far = d; best[0] = x; best[1] = z; }
        }
        colAt_[i] = best[0]; col_[i][1] = best[1];
        col_[i][2] = (float)scene_.grows;
        col_[i][3] = rng_.uniform();
    }
    // (both the same way, half a crossing apart: one on each side of the well)
    pass_[0].dir = pass_[1].dir = rng_.chance(0.5f) ? 1.f : -1.f;
    enter(pass_[0], 0, 0.21f);
    enter(pass_[1], 1, 0.71f);
}

// =====================================================================================================
// Who passes
// =====================================================================================================

// A new one from beyond the screen's edge (at: how far across it is already).
void AbyssCreatures::enter(Passer& p, int lane, float at) {
    p.kind = lane ? scene_.b : scene_.a;
    p.seed = (float)rng_.irange(0, 40);
    p.t = 0.f;
    switch (p.kind) {
    case SQUID: p.size = rng_.range(13.f, 16.f); p.z = rng_.range(-22.f, -14.f); p.y = rng_.range(1.f, 7.f); break;
    case OARFISH: p.size = 46.f; p.z = rng_.range(-26.f, -18.f); p.y = rng_.range(0.f, 6.f); break;
    case WHALE: p.size = 46.f; p.z = rng_.range(-46.f, -38.f); p.y = rng_.range(2.f, 8.f); break;
    case PARASOL: p.size = rng_.range(0.19f, 0.24f); p.z = rng_.range(-24.f, -14.f); p.y = rng_.range(3.f, 8.f); break;
    default: p.size = rng_.range(0.15f, 0.20f); p.z = rng_.range(-26.f, -12.f); p.y = rng_.range(2.f, 8.f); break;
    }
    const float reach = halfWidth(p.z) + (p.kind == OARFISH || p.kind == WHALE ? p.size * 0.5f : 9.f);
    p.x = p.dir * reach * (2.f * at - 1.f);
}

void AbyssCreatures::step(const MusicState& m, float level, float descent, float dt, float wdt) {
    if (dt <= 0.f) return;
    t_ += wdt;
    level_ = level;
    sink_ += (0.35f - 26.f * descent) * wdt;
    sink_ = std::fmod(sink_ + 4000.f, 4000.f);
    // the passers swim by the song too, a stroke and a light running along them on every bar
    if (m.hasSong) clock_ = (float)(m.beat * 0.25 - 64.0 * std::floor(m.beat / 256.0));
    else clock_ = std::fmod(clock_ + 0.4f * wdt, 64.f);
    for (int i = 0; i < 2; i++) {
        Passer& p = pass_[i];
        p.t += wdt;
        const float reach = halfWidth(p.z) + (p.kind == OARFISH || p.kind == WHALE ? p.size * 0.5f : 9.f);
        p.x += p.dir * reach / 40.f * wdt * (0.85f + 0.3f * level);
        if (p.dir * p.x > reach) enter(p, i, 0.f);
    }
}

// =====================================================================================================
// Their bodies
// =====================================================================================================

int AbyssCreatures::addCurve(const std::vector<vec3>& p, const std::vector<float>& r, vec3 n, float e, const std::vector<vec3>* ns) {
    const size_t at = texels_.size();
    texels_.resize(at + 8 * W);
    float* a = &texels_[at], *b = a + 4 * W;
    for (int i = 0; i < W; i++) {
        const vec3 t = normalize(p[std::min(i + 1, W - 1)] - p[std::max(i - 1, 0)]);
        if (ns) n = (*ns)[i];
        n = normalize(n - t * dot(n, t)); // (carried along without twisting)
        a[i * 4] = p[i].x; a[i * 4 + 1] = p[i].y; a[i * 4 + 2] = p[i].z; a[i * 4 + 3] = r[i];
        b[i * 4] = n.x; b[i * 4 + 1] = n.y; b[i * 4 + 2] = n.z; b[i * 4 + 3] = e;
    }
    return (int)(at / (8 * W));
}

// A medusa where b.at and b.bell say: its margin's tentacles, its mouth's arms (a parasol: flat, long frilled arms).
void AbyssCreatures::addMedusa(Body b, bool parasol) {
    const int TENT = parasol ? 16 : 26, FRILLS = parasol ? 4 : 3;
    std::vector<vec3> p(W);
    std::vector<float> r(W);
    const float k = b.at.w, thin = 0.022f * (eye_.z - b.at.z) / eye_.z;
    const float trail[4] = {0.f, 0.f, b.bell[2] * 0.75f, b.bell[3] * 0.4f};
    const vec3 down = leaning(vec3(0, -1, 0), trail), side = normalize(cross(down, vec3(0, 0, 1))), back = cross(side, down);
    b.first = (int)(texels_.size() / (8 * W));
    b.n = TENT;
    const float s0 = b.len; // (its seed, here)
    for (int i = 0; i < TENT; i++) {
        const float phi = (i + 0.5f * hashf(i * 1.3f + s0)) * TAU / TENT, h = hashf(i * 2.7f + s0), len = lerpf(26.f, parasol ? 44.f : 62.f, h * h);
        for (int j = 0; j < W; j = next(j)) {
            const float t = j / (W - 1.f);
            const vec3 q = marginAt(phi, b.beat - 0.9f * t, b.bell, t_ - t, 0.9f * t) + down * (t * len) +
                           side * ((2.6f * std::sin(t * 5.f - t_ * 0.7f + i * 0.5f + s0) + 0.8f * std::sin(t * 13.f - t_ * 1.3f + i)) * t) +
                           back * (2.2f * std::cos(t * 4.f - t_ * 0.6f + i) * t);
            p[j] = q * k + xyz(b.at);
            r[j] = std::max((i % 4 == 1 ? 0.30f : 0.16f) * (1.f - 0.6f * t) * k, thin);
        }
        between(p, r);
        addCurve(p, r, vec3(0, 0, 1), 0.f);
    }
    for (int i = 0; i < FRILLS; i++) {
        const float a = i * TAU / FRILLS + 0.6f + s0, len = parasol ? 62.f - 7.f * i : 34.f - 5.f * i;
        for (int j = 0; j < W; j = next(j)) {
            const float t = j / (W - 1.f);
            const vec3 q = leaning(vec3(std::cos(a) * 3.f * (1.f - t), b.bell[0] * 0.55f, std::sin(a) * 3.f * (1.f - t)), b.bell) * (1.f - t) +
                           down * (t * len) + side * ((3.6f * std::sin(t * 5.f - t_ * 0.6f + i * 2.f + s0) + 3.f * std::cos(a)) * t) +
                           back * (3.f * std::sin(a + t * 3.f) * t);
            p[j] = q * k + xyz(b.at);
            r[j] = (parasol ? 3.6f : 2.4f) * k * smoothstepf(0.f, 0.15f, t + 0.04f) * (1.f - 0.8f * t * t);
        }
        between(p, r);
        const float ang = 0.4f + i * 1.3f + 0.5f * std::sin(t_ * 0.3f + i);
        addCurve(p, r, side * std::sin(ang) + back * std::cos(ang), 0.f);
    }
    b.len = (float)FRILLS;
    bodies_.push_back(b);
}

// The glass squid, gliding tail first, its fins rowing, its arms gathered behind.
void AbyssCreatures::addSquid(const Passer& s, Body b) {
    const float f = wrap(b.beat), jet = 0.75f * smoothstepf(0.f, 0.14f, f) * (1.f - smoothstepf(0.2f, 0.95f, f));
    const float ang = -s.dir * (1.12f + 0.16f * std::sin(t_ * 0.21f + s.seed));
    const vec3 axis = normalize(vec3(-std::sin(ang), std::cos(ang), 0.22f * std::sin(t_ * 0.17f + s.seed)));
    const vec3 mid(s.x + s.dir * 0.5f * jet, s.y + 0.8f * std::sin(t_ * 0.23f + s.seed), s.z);
    vec3 n = normalize(cross(axis, vec3(0, 0, 1)));
    n = rotate(n, axis, PI * 0.5f + 0.5f * std::sin(t_ * 0.19f + s.seed)); // its back more or less to us
    const vec3 side = normalize(cross(axis, n));
    const float L = s.size;
    std::vector<vec3> p(W);
    std::vector<float> r(W);
    for (int i = 0; i < W; i++) {
        const float t = i / (W - 1.f);
        p[i] = mid + axis * (L * (0.5f - t)) + side * (0.03f * L * std::sin(t * 3.f + t_ * 0.6f + s.seed));
        r[i] = L;
    }
    b.kind = SQUID;
    b.first = addCurve(p, r, n, jet);
    const vec3 root = p[W - 1], back = axis * -1.f;
    b.n = 10;
    for (int a = 0; a < 10; a++) {
        const bool tent = a >= 8; // (eight arms; two tentacles, longer)
        const float ph = tent ? (a == 8 ? 0.5f : -0.5f) * PI : (a + 0.5f) * TAU / 8.f;
        const vec3 rad = n * std::cos(ph) + side * std::sin(ph), tw = normalize(cross(back, rad));
        const float len = L * (tent ? 1.05f : 0.50f + 0.08f * std::cos(ph * 2.f));
        vec3 q = root + rad * (0.032f * L);
        for (int i = 0, to; i < W; i = to) {
            to = next(i);
            const float t = i / (W - 1.f);
            p[i] = q;
            const float lag = wrap(b.beat - 0.35f * t);
            const float spread = (tent ? 0.08f : 0.34f) * smoothstepf(0.1f, 0.9f, lag) * std::sin(PI * std::min(1.f, 0.25f + t * 0.9f)) + 0.05f;
            const float wv = (0.10f + 0.5f * t) * 0.5f * std::sin(t * 6.f - t_ * 1.6f + a * 1.7f + s.seed);
            q = q + normalize(back * std::cos(spread) + rad * (std::sin(spread) * (1.f - 1.5f * t)) + tw * wv - vec3(0, 0.25f * t, 0)) * (len * (to - i) / (W - 1));
            const float club = tent ? 0.011f * smoothstepf(0.80f, 0.88f, t) * (1.f - smoothstepf(0.92f, 1.f, t)) : 0.f;
            r[i] = L * ((tent ? 0.0065f : 0.0165f * std::pow(1.f - t, 0.8f)) + club + 0.0012f);
        }
        between(p, r);
        addCurve(p, r, rad * -1.f, 0.f);
    }
    bodies_.push_back(b);
}

// The oarfish: a ribbon going by nearly straight, its back fin rippling, the crest streaming from its forehead.
void AbyssCreatures::addOarfish(const Passer& s, Body b) {
    const float LEN = s.size;
    std::vector<vec3> p(W), n(W);
    std::vector<float> r(W);
    for (int i = 0; i < W; i++) {
        const float t = i / (W - 1.f), L = t * LEN, x = s.x + s.dir * (0.5f * LEN - L);
        const float w = x * 0.13f * s.dir - t_ * 0.10f + s.seed;
        p[i] = vec3(x, s.y + 2.6f * std::sin(w) + (0.3f + 1.1f * t) * std::sin(t * 9.f - t_ * 1.1f), s.z + 4.5f * std::cos(w * 0.8f));
        const float roll = 0.22f * std::sin(w * 1.3f + 1.f);
        n[i] = vec3(0.f, std::cos(roll), std::sin(roll));
        r[i] = 1.9f * std::pow(saturate((L + 0.02f) / 3.6f), 0.42f) * (1.f - 0.985f * std::pow(t, 1.5f)) * (0.86f + 0.14f * smoothstepf(2.f, 9.f, L));
    }
    b.kind = OARFISH;
    b.len = LEN;
    b.first = addCurve(p, r, vec3(0, 1, 0), 0.f, &n);
    const vec3 head = p[3], neck = p[11], fwd = normalize(p[1] - p[5]), up = normalize(n[3] - fwd * dot(n[3], fwd)), side = normalize(cross(fwd, up));
    const float hr = r[4];
    const int CREST = 7;
    b.n = CREST + 2;
    for (int i = 0; i < b.n; i++) {
        const bool oar = i >= CREST;
        const float len = oar ? 12.f : 8.f - 0.75f * i, sd = oar ? (i == CREST ? 1.f : -1.f) : 0.3f * std::sin(i * 2.4f);
        vec3 q = oar ? neck - up * hr * 0.95f + side * sd * 0.25f : head + up * hr * 0.95f - fwd * (0.28f * i);
        for (int j = 0, to; j < W; j = to) {
            to = next(j);
            const float t = j / (W - 1.f);
            p[j] = q;
            const float bend = oar ? 0.35f + 0.9f * t : 1.35f * (1.f - std::exp(-3.f * t)) + 0.1f * i;
            const float wav = 0.4f * std::sin(t * 6.f - t_ * 1.3f + i * 0.8f) * t;
            const vec3 d = oar ? up * -std::cos(bend + wav) - fwd * std::sin(bend + wav) + side * sd * 0.35f
                               : up * std::cos(bend + wav) - fwd * std::sin(bend + wav) + side * sd * 0.4f;
            q = q + normalize(d) * (len * (to - j) / (W - 1));
            const float leaf = smoothstepf(0.8f, 0.88f, t) * (1.f - smoothstepf(0.93f, 1.f, t));
            r[j] = (oar ? 0.09f : 0.065f) * (1.f - 0.5f * t) + leaf * (oar ? 0.6f : 0.28f);
        }
        between(p, r);
        addCurve(p, r, up * 0.4f + fwd, 0.f);
    }
    bodies_.push_back(b);
}

// The whale, a slow beat running down to its flukes.
void AbyssCreatures::addWhale(const Passer& s, Body b) {
    std::vector<vec3> p(W), n(W);
    std::vector<float> r(W, s.size);
    const float pitch = 0.07f * std::sin(t_ * 0.09f + s.seed);
    for (int i = 0; i < W; i++) {
        const float t = i / (W - 1.f), x = 0.5f - t;
        const float beat = 0.034f * std::sin(t_ * 0.9f - t * 3.2f) * std::pow(t, 2.f) - 0.015f * t * t;
        p[i] = vec3(s.x + s.dir * s.size * x, s.y + s.size * (x * pitch + beat), s.z + s.size * 0.10f * x);
        const float roll = 0.16f + 0.10f * std::sin(t_ * 0.13f + s.seed);
        n[i] = vec3(0.f, std::cos(roll), -std::sin(roll) ); // (its back a little away: we see its flank and throat)
    }
    b.kind = WHALE;
    b.first = addCurve(p, r, vec3(0, 1, 0), 0.f, &n);
    bodies_.push_back(b);
}

// =====================================================================================================
// Drawing
// =====================================================================================================

void AbyssCreatures::upload() {
    if (texels_.empty()) texels_.resize(8 * W, 0.f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, curveTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, W, (GLsizei)(texels_.size() / (4 * W)), 0, GL_RGBA, GL_FLOAT, texels_.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

void AbyssCreatures::drawGrid(int g, int count) {
    glBindVertexArray(grids_[g].vao);
    glDrawElementsInstanced(GL_TRIANGLES, grids_[g].n, GL_UNSIGNED_INT, nullptr, count);
}

GLuint AbyssCreatures::use(int i, const Body& b) {
    const GLuint p = progs_[i];
    glUseProgram(p);
    ugl::setMat(p, "uVP", vp_);
    set3f(p, "uEye", eye_);
    set3f(p, "uG1", g1_);
    set3f(p, "uG2", g2_);
    set3f(p, "uWater", look_.water);
    set3f(p, "uSnow", snowC_);
    set1f(p, "uT", std::fmod(t_, 3600.f));
    set1f(p, "uBeat", b.beat);
    set1f(p, "uPulse", 0.f);
    set1f(p, "uSeed", seedF_);
    set1f(p, "uEnv", b.there * look_.there);
    set1f(p, "uLife", b.life * look_.light);
    set1f(p, "uDim", b.dim);
    set1f(p, "uFront", b.front);
    set1f(p, "uAmb", level_);
    set1f(p, "uPixel", 2.f * viewH_.y / height_ / eye_.z);
    set1i(p, "uCurves", 0);
    return p;
}

void AbyssCreatures::drawBody(const Body& b, bool clear) {
    GLuint p = 0;
    switch (b.kind) {
    case MEDUSA: case PARASOL: {
        if (!clear) {
            p = use(P_TENTACLE, b);
            set1i(p, "uFirst", b.first);
            set2f(p, "uFlat", 1.f, 1.f);
            drawGrid(G_TENTACLE, b.n);
        }
        auto bell = [&](float inner) {
            p = use(P_BELL, b);
            set4f(p, "uBell", b.bell[0], b.bell[1], b.bell[2], b.bell[3]);
            set4f(p, "uAt", b.at.x, b.at.y, b.at.z, b.at.w);
            set1f(p, "uInner", inner);
            set1f(p, "uFine", 0.25f);
            drawGrid(G_BELL, 1);
        };
        if (clear) {
            bell(1.f);
            p = use(P_FRILL, b);
            set1i(p, "uFirst", b.first + b.n);
            drawGrid(G_FRILL, (int)b.len);
        }
        if (clear) bell(0.f);
        break;
    }
    case SQUID: {
        auto part = [&](int prog, int g, int which, int count) {
            p = use(prog, b);
            set1i(p, "uStep", 1);
            set1i(p, "uFirst", b.first);
            set1i(p, "uPart", which);
            drawGrid(g, count);
        };
        if (!clear) {
            part(P_SQUID, G_SQUID, 2, 1);
            part(P_EYE, G_EYE, 0, 2);
            p = use(P_SQUIDARM, b);
            set1i(p, "uFirst", b.first + 1);
            set2f(p, "uFlat", 1.f, 1.f);
            drawGrid(G_SQUIDARM, b.n);
        } else {
            part(P_FIN, G_FIN, 0, 2);
            part(P_SQUID, G_SQUID, 1, 1);
            glEnable(GL_CULL_FACE); // the far side of the mantle, then the near one
            for (GLenum face : {GL_FRONT, GL_BACK}) {
                glCullFace(face);
                part(P_SQUID, G_SQUID, 0, 1);
            }
            glDisable(GL_CULL_FACE);
        }
        break;
    }
    case OARFISH:
        if (!clear) {
            p = use(P_OAR, b);
            set1i(p, "uFirst", b.first);
            set1f(p, "uLen", b.len);
            drawGrid(G_OAR, 1);
            p = use(P_PLUME, b);
            set1i(p, "uFirst", b.first + 1);
            set2f(p, "uFlat", 1.f, 0.35f);
            drawGrid(G_PLUME, b.n);
        } else {
            p = use(P_DORSAL, b);
            set1i(p, "uFirst", b.first);
            set1f(p, "uLen", b.len);
            set1f(p, "uUp", 0.35f);
            drawGrid(G_DORSAL, 1);
        }
        break;
    case WHALE:
        if (clear) break;
        p = use(P_WHALE, b);
        set1i(p, "uFirst", b.first);
        for (int i = 0; i < 4; i++) {
            set1i(p, "uPart", i);
            drawGrid(G_WHALE, 1);
        }
        break;
    }
}

void AbyssCreatures::draw(const Look& k, GLuint sceneFbo) {
    if (k.there <= 0.003f) return;
    look_ = k;
    g1_ = even(k.glow, 0.40f);
    g2_ = even(k.glow2, 0.34f);
    snowC_ = k.snow * std::min(1.6f, 0.8f / std::max(luminance(k.snow), 0.04f));

    // ---- Who is there.
    texels_.clear();
    bodies_.clear();
    for (int i = 0; i < 2; i++) {
        const Passer& q = pass_[i];
        const float room = q.kind == OARFISH || q.kind == WHALE ? q.size * 0.55f : 8.f;
        if (std::fabs(q.x) > halfWidth(q.z) + room) continue;
        Body b;
        b.beat = 8.f + clock_;
        // brighter with the song, the second one only from the verses on
        b.life = lerpf(0.65f, 1.8f, level_) * (q.kind == WHALE ? 1.5f : 1.f) * (i ? smoothstepf(0.f, 0.35f, level_) : 1.f);
        b.there = i ? smoothstepf(0.f, 0.35f, level_) : 1.f;
        if (b.life < 0.01f) continue;
        if (q.kind == SQUID) addSquid(q, b);
        else if (q.kind == OARFISH) addOarfish(q, b);
        else if (q.kind == WHALE) addWhale(q, b);
        else {
            const bool parasol = q.kind == PARASOL;
            b.kind = q.kind;
            b.at = {q.x, q.y + 1.2f * std::sin(t_ * 0.11f + q.seed) + 0.25f * shut(b.beat), q.z, q.size};
            b.bell[0] = parasol ? 13.f : 24.f;
            b.bell[1] = parasol ? 27.f : 23.f;
            b.bell[2] = -q.dir * (0.45f + 0.12f * std::sin(t_ * 0.13f + q.seed));
            b.bell[3] = -0.12f + 0.12f * std::sin(t_ * 0.09f + q.seed);
            b.len = q.seed;
            addMedusa(b, parasol);
        }
    }
    upload();

    for (int i = 0; i < 8; i++) col_[i][0] = colAt_[i] * halfWidth(col_[i][1]);

    // ---- The solid ones, far to near by the depth buffer, then the clear ones.
    ms_.bind();
    glClearColor(0, 0, 0, 0);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    const Body sea;
    auto ground = [&](int prog) {
        const GLuint p = use(prog, sea);
        set4f(p, "uShape", scene_.level, scene_.side, scene_.climb, scene_.relief);
        glUniform4fv(ugl::U(p, "uCol"), 8, &col_[0][0]);
        set2f(p, "uWide", viewH_.x, viewH_.y);
        return p;
    };
    for (const Body& b : bodies_) {
        glDepthMask(b.there > 0.99f ? GL_TRUE : GL_FALSE); // (one fading away hides nothing behind it)
        drawBody(b, false);
    }
    glDepthMask(GL_TRUE);
    set1i(ground(P_LIFE), "uPer", 9);
    drawGrid(G_LIFE, 9 * std::min(scene_.count, 8));
    ground(P_GROUND);
    drawGrid(G_GROUND, 1);
    glDepthMask(GL_FALSE);
    const GLuint p = use(P_SNOW, sea);
    set2f(p, "uWide", viewH_.x, viewH_.y);
    set1f(p, "uSink", sink_);
    drawGrid(G_QUAD, 420);
    for (const Body& b : bodies_) drawBody(b, true);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    ms_.resolve(flat_);

    // ---- Over the water.
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(comp_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, flat_.tex);
    set1i(comp_, "uLayer", 0);
    set4f(comp_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    const char* names[3] = {"uWell", "uColL", "uColR"};
    for (int i = 0; i < 3; i++) set4f(comp_, names[i], k.boxes[i][0], k.boxes[i][1], k.boxes[i][2], k.boxes[i][3]);
    set1f(comp_, "uWellK", 0.022f);
    set1f(comp_, "uColK", 0.30f);
    ugl::drawFullscreen();
}
