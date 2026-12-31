// MANGA: the pen. Triangles in pixels in one program, drawn for their colors, then for their ink and tones, and
// the page composed of both (shaders.hpp).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "worlds/manga/manga.hpp"
#include "worlds/manga/shaders.hpp"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

using namespace manga;

namespace {
// Dela Gothic One (the street's signs, in katakana), SIL Open Font License, see OFL-DelaGothicOne.txt.
const unsigned char FONT_DELA[] = {
#include "worlds/manga/DelaGothicOne-Regular.ttf.inc"
};
float crossZ(const V2& a, const V2& b, const V2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
float areaOf(const std::vector<V2>& p) {
    float s = 0;
    for (size_t i = 0; i < p.size(); i++) {
        const V2 &a = p[i], &b = p[(i + 1) % p.size()];
        s += a.x * b.y - b.x * a.y;
    }
    return s;
}
float knot(uint64_t seed, float k) { return (float)(splitmix64(seed ^ (uint64_t)(int64_t)k * 0x9E3779B97F4A7C15ull) >> 40) / 8388608.f - 1.f; }
float wave(uint64_t seed, float x) {
    const float i = std::floor(x), f = x - i;
    return lerpf(knot(seed, i), knot(seed, i + 1.f), f * f * (3.f - 2.f * f));
}
} // namespace

// Ears cut off one by one (outlines of some tens of points).
void MangaWorld::ears(const Pts& p, std::vector<int>& out) {
    std::vector<int>& idx = bufI_;
    idx.resize(p.size());
    for (size_t i = 0; i < p.size(); i++) idx[i] = (int)i;
    if (areaOf(p) < 0) std::reverse(idx.begin(), idx.end());
    out.clear();
    int guard = 0;
    while (idx.size() > 3 && guard++ < 600) {
        bool cut = false;
        const int n = (int)idx.size();
        for (int i = 0; i < n && !cut; i++) {
            const int a = idx[(i + n - 1) % n], b = idx[i], c = idx[(i + 1) % n];
            if (crossZ(p[a], p[b], p[c]) <= 1e-6f) continue;
            bool in = false;
            for (int j : idx)
                if (j != a && j != b && j != c && crossZ(p[a], p[b], p[j]) >= 0 && crossZ(p[b], p[c], p[j]) >= 0 && crossZ(p[c], p[a], p[j]) >= 0) { in = true; break; }
            if (in) continue;
            out.insert(out.end(), {a, b, c});
            idx.erase(idx.begin() + i);
            cut = true;
        }
        if (!cut) idx.erase(idx.begin());
    }
    if (idx.size() == 3) out.insert(out.end(), idx.begin(), idx.end());
}

// A curve through the points; corners: a '!' for each point kept sharp.
MangaWorld::Pts MangaWorld::curve(const Pts& p, bool closed, const char* corners, int n) {
    const int m = (int)p.size(), nc = (int)std::strlen(corners);
    std::vector<V2> out;
    for (int i = 0; i < (closed ? m : m - 1); i++) {
        const int i1 = (i + 1) % m;
        const V2 &a = p[i], &b = p[i1], d = b - a;
        const V2 before = closed || i ? p[(i + m - 1) % m] : a, after = closed || i + 2 < m ? p[(i + 2) % m] : b;
        const float L = len(d);
        auto tangent = [&](V2 t, int at) {
            if (at < nc && corners[at] == '!') return d;
            t = t * 0.5f;
            const float l = len(t);
            return l > 1e-6f ? t * std::min(1.f, 1.15f * L / l) : t;
        };
        const V2 t0 = tangent(b - before, i), t1 = tangent(after - a, i1);
        for (int j = 0; j < n; j++) {
            const float u = j / (float)n, u2 = u * u, u3 = u2 * u;
            out.push_back(a * (2 * u3 - 3 * u2 + 1) + b * (3 * u2 - 2 * u3) + t0 * (u3 - 2 * u2 + u) + t1 * (u3 - u2));
        }
    }
    if (!closed) out.push_back(p.back());
    return out;
}

// A limb along its joints, its half widths at them.
MangaWorld::Pts MangaWorld::limb(const Pts& axis, const std::vector<float>& w) {
    const int n = (int)axis.size();
    Pts l, r;
    for (int i = 0; i < n; i++) {
        const V2 d = axis[std::min(n - 1, i + 1)] - axis[std::max(0, i - 1)];
        const float m = std::max(1e-4f, len(d));
        const V2 nn{-d.y / m, d.x / m};
        l.push_back(axis[i] + nn * w[i]);
        r.push_back(axis[i] - nn * w[i]);
    }
    Pts a = curve(l, false, "", 4), b = curve(r, false, "", 4);
    a.insert(a.end(), b.rbegin(), b.rend());
    return a;
}

bool MangaWorld::unseen(const V2* q, int n, float m) const {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i < n; i++) { x0 = std::min(x0, q[i].x); x1 = std::max(x1, q[i].x); y0 = std::min(y0, q[i].y); y1 = std::max(y1, q[i].y); }
    x0 -= m; y0 -= m; x1 += m; y1 += m;
    return x1 < cull_[0] || x0 > cull_[2] || y1 < cull_[1] || y0 > cull_[3] || (clip_ > 0 && x0 > hide_[0] && x1 < hide_[2] && y0 > hide_[1] && y1 < hide_[3]);
}

void MangaWorld::setClip(int slot, const V2* q) {
    for (int e = 0; e < 4; e++) {
        const V2 a = px(q[e]), b = px(q[(e + 1) % 4]);
        float nx = -(b.y - a.y), ny = b.x - a.x;
        const float l = std::max(1e-5f, std::hypot(nx, ny));
        nx /= l;
        ny /= l;
        clipEq_[slot][e][0] = nx;
        clipEq_[slot][e][1] = ny;
        clipEq_[slot][e][2] = -(nx * a.x + ny * a.y) + 0.5f;
    }
}

MangaWorld::Vert MangaWorld::vert(const Paint& k) const {
    auto byte = [](float x) { return (uint8_t)(saturate(x) * 255.f + 0.5f); };
    return {0.f, 0.f, 0.f, 0.f, {k.p[0], k.p[1], k.p[2], k.p[3]}, {byte(k.c.x), byte(k.c.y), byte(k.c.z), byte(k.a)}, {byte(k.tone), byte(k.ink), (uint8_t)clip_, (uint8_t)k.kind}};
}

void MangaWorld::tri(const V2& a, const V2& b, const V2& c, const Paint& k) {
    const size_t n = verts_.size();
    verts_.resize(n + 3, vert(k));
    const V2* p[3] = {&a, &b, &c};
    for (int i = 0; i < 3; i++) { verts_[n + i].x = p[i]->x; verts_[n + i].y = p[i]->y; }
}

void MangaWorld::quad(const V2& a, const V2& b, const V2& c, const V2& d, const Paint& k, const float* uv) {
    static const int I[6] = {0, 1, 2, 0, 2, 3};
    const V2* p[4] = {&a, &b, &c, &d};
    const size_t n = verts_.size();
    verts_.resize(n + 6, vert(k));
    for (int i = 0; i < 6; i++) {
        Vert& t = verts_[n + i];
        t.x = p[I[i]]->x;
        t.y = p[I[i]]->y;
        if (uv) { t.u = uv[I[i] * 2]; t.v = uv[I[i] * 2 + 1]; }
    }
}

// A shape: its color and tone, its outline by pen, its weight on the side away from the light (the upper right).
void MangaWorld::shape(const V2* p, int n, const vec3& c, float tone, float line) {
    if (n < 3) return;
    Pts& q = bufQ_;
    q.resize(n);
    for (int i = 0; i < n; i++) q[i] = X(p[i]);
    if (unseen(q.data(), n, (rim_ ? 12.f : 3.f) * s_)) return;
    if (rim_) { if (line > 0.f) outline(q, line); return; }
    Paint k;
    k.c = c;
    k.tone = tone;
    if (n <= 4) {
        tri(q[0], q[1], q[2], k);
        if (n == 4) tri(q[0], q[2], q[3], k);
    } else {
        std::vector<int>& t = bufT_;
        ears(q, t);
        const Vert w = vert(k);
        for (size_t i = 0; i + 2 < t.size(); i += 3) lay(q[t[i]], q[t[i + 1]], q[t[i + 2]], w);
    }
    if (line > 0.f) outline(q, line);
}

// A shut line round what was just filled (pixels).
void MangaWorld::outline(const Pts& q, float line) {
    const int n = (int)q.size();
    const float o = areaOf(q) > 0 ? 1.f : -1.f, lw = (rim_ ? line * lineK_ + 9.f : line * lineK_) * s_;
    Paint pk;
    if (rim_) { pk.c = K(PAPER); pk.p[3] = 1.f; }
    else pk.ink = 1.f;
    // each edge a stroke of its own at a corner, mitred along a curve
    Pts& e = bufE_;
    e.resize(n);
    for (int i = 0; i < n; i++) {
        const V2 d = q[(i + 1) % n] - q[i];
        const float l = std::max(1e-4f, len(d));
        e[i] = V2{d.y / l, -d.x / l} * o;
    }
    auto w = [&](const V2& nn) { return rim_ ? lw * 0.5f : lw * 0.5f * clampf(1.05f - 0.55f * (nn.x * 0.6f - nn.y * 0.8f), 0.45f, 1.6f); };
    const Vert ink = vert(pk);
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        auto at = [&](int a, int b) {
            const V2 s = e[a] + e[b];
            const float l = len(s);
            return l < 1.2f ? e[i] : s * (1.f / l); // (a corner: this edge's own)
        };
        const V2 n0 = at((i + n - 1) % n, i), n1 = at(i, j);
        const float w0 = w(n0), w1 = w(n1);
        lay(q[i] + n0 * w0, q[j] + n1 * w1, q[j] - n1 * w1, q[i] - n0 * w0, ink);
    }
}

float MangaWorld::taper(int kind, int i, int n) {
    if (kind == 0) return 1.f;
    static const auto table = [] { // (of a few points most of the time)
        std::vector<float> v(2 * 25 * 25, 1.f);
        for (int m = 2; m < 25; m++)
            for (int j = 0; j < m; j++) {
                const float u = j / (float)(m - 1);
                v[m * 25 + j] = 0.15f + 0.85f * std::pow(std::max(0.f, std::sin(PI * u)), 0.6f);
                v[(25 + m) * 25 + j] = std::pow(1.f - u, 0.8f);
            }
        return v;
    }();
    if (n < 25) return table[((kind == 2 ? 25 : 0) + n) * 25 + i];
    const float u = i / (float)(n - 1);
    return kind == 1 ? 0.15f + 0.85f * std::pow(std::max(0.f, std::sin(PI * u)), 0.6f) : std::pow(1.f - u, 0.8f);
}

void MangaWorld::pen(const V2* p, int n, float w, int taper) {
    if (n < 2 || rim_) return;
    Pts &q = bufQ_, &l = bufL_, &r = bufR_;
    q.resize(n);
    for (int i = 0; i < n; i++) q[i] = X(p[i]);
    if (unseen(q.data(), n, w * s_ + 1.f)) return;
    l.resize(n);
    r.resize(n);
    Paint k;
    k.ink = 1.f;
    float lw = w * s_ * lineK_;
    if (lw < 0.9f) { k.a = lw / 0.9f; lw = 0.9f; }
    for (int i = 0; i < n; i++) {
        const V2 d = q[std::min(n - 1, i + 1)] - q[std::max(0, i - 1)];
        const float m = std::max(1e-4f, len(d)), t = MangaWorld::taper(taper, i, n);
        const V2 nn{-d.y / m * lw * 0.5f * t, d.x / m * lw * 0.5f * t};
        l[i] = q[i] + nn;
        r[i] = q[i] - nn;
    }
    const Vert t0 = vert(k);
    for (int i = 0; i + 1 < n; i++) lay(l[i], l[i + 1], r[i + 1], r[i], t0);
}

void MangaWorld::hatch(const V2& a0, const V2& a1, const V2& b0, const V2& b1, int n, float w, uint64_t seed) {
    for (int i = 0; i < n; i++) {
        const float u = (i + 0.5f + 0.3f * knot(seed, (float)i)) / n, e = 0.72f + 0.28f * knot(seed + 7, (float)i);
        const V2 a = mix(a0, a1, u), b = mix(a, mix(b0, b1, u), e);
        pen({a, mix(a, b, 0.5f), b}, w, 2);
    }
}

void MangaWorld::disc(const V2& c, float r, const vec3& col, float tone, float line) {
    Pts p;
    const int n = std::clamp((int)(r * k_ * unit_ * 0.9f), 10, 40);
    for (int i = 0; i < n; i++) p.push_back(c + polar(i * TAU / n, r));
    shape(p, col, tone, line);
}

void MangaWorld::puff(const V2& c, float r, float h, float seed, float haze, float a) {
    Paint k;
    k.kind = CLOUD;
    k.c = vec3(1.f);
    k.a = a;
    const V2 q = X(c);
    const float R = r * k_ * unit_;
    const V2 box[2] = {{q.x - R, q.y - R}, {q.x + R, q.y + R}};
    if (unseen(box, 2, 0.f)) return;
    k.p[0] = R; k.p[1] = h; k.p[2] = seed; k.p[3] = haze;
    const float uv[8] = {-1, -1, 1, -1, 1, 1, -1, 1};
    quad({q.x - R, q.y - R}, {q.x + R, q.y - R}, {q.x + R, q.y + R}, {q.x - R, q.y + R}, k, uv);
}

void MangaWorld::grade(float x0, float y0, float x1, float y1, const vec3& c, float t0, float t1, float a0, float a1) {
    Paint k;
    k.kind = GRADE;
    k.c = c;
    k.a = a0;
    const float uv[8] = {t0, 0, t0, 0, t1, 0, t1, 0};
    const size_t n = verts_.size();
    quad(X({x0, y1}), X({x1, y1}), X({x1, y0}), X({x0, y0}), k, uv);
    for (int i : {2, 4, 5}) verts_[n + i].a[3] = (uint8_t)(saturate(a1) * 255.f + 0.5f);
}

// A sign's word, in katakana; size: a letter's height; ink: 1 lettered by pen, 0 in its color.
void MangaWorld::sign(const char* s, const V2& c, float size, bool vertical, const vec3& col, float ink) {
    std::vector<int> cps;
    for (const unsigned char* q = (const unsigned char*)s; q[0] && q[1] && q[2]; q += 3) cps.push_back(((q[0] & 15) << 12) | ((q[1] & 63) << 6) | (q[2] & 63));
    const int n = (int)cps.size();
    for (int i = 0; i < n; i++) {
        const Glyph* g = nullptr;
        for (const Glyph& x : glyphs_)
            if (x.cp == cps[i]) g = &x;
        if (!g) continue;
        const float k = size / cap_, w = g->w * k * 0.5f, h = g->h * k * 0.5f, o = ((n - 1) * 0.5f - i) * size * 1.08f;
        const V2 m = vertical ? V2{c.x, c.y + o} : V2{c.x - o, c.y};
        Paint p;
        p.kind = GLYPH;
        p.c = col;
        p.ink = ink;
        p.p[0] = 255.f / 128.f * 10.f * k * k_ * unit_;
        const bool bar = vertical && cps[i] == 0x30FC; // (the long vowel stands up in a column)
        const float uv[8] = {g->u0, g->v0, g->u1, g->v0, g->u1, g->v1, g->u0, g->v1};
        if (bar) quad(X({m.x + h, m.y + w}), X({m.x + h, m.y - w}), X({m.x - h, m.y - w}), X({m.x - h, m.y + w}), p, uv);
        else quad(X({m.x - w, m.y + h}), X({m.x + w, m.y + h}), X({m.x + w, m.y - h}), X({m.x - w, m.y - h}), p, uv);
    }
}

// A ruled line gone over by pen: its width breathing, running a hair past its ends (board units, whatever the scene's).
void MangaWorld::brush(const V2& a0, const V2& b0, float w0, uint64_t seed, float upTo) {
    const V2 a = px(a0), b = px(b0), d = b - a;
    const float l = len(d), w = w0 * s_;
    if (l < 1.f || upTo <= 0.f) return;
    const V2 u{d.x / l, d.y / l}, n{-u.y, u.x};
    const float o0 = w * 0.5f, o1 = w * (0.6f + 1.1f * std::fabs(knot(seed, 2))), s1 = lerpf(-o0, l + o1, upTo);
    const int k = std::max(3, (int)((s1 + o0) / (16.f * s_)));
    Paint pt;
    pt.ink = 1.f;
    V2 p0, p1;
    for (int i = 0; i <= k; i++) {
        const float s = lerpf(-o0, s1, i / (float)k);
        float wd = w * 0.5f * (0.90f + 0.16f * wave(seed + 9, s / (60.f * s_)));
        if (s > l) wd *= 1.f - (s - l) / o1;
        const float off = 0.35f * s_ * wave(seed + 5, s / (80.f * s_));
        const V2 c{a.x + u.x * s + n.x * off, a.y + u.y * s + n.y * off}, q0 = c + n * wd, q1 = c - n * wd;
        if (i) quad(p0, q0, q1, p1, pt);
        p0 = q0;
        p1 = q1;
    }
}

// =====================================================================================================

void MangaWorld::compose(GLuint fbo) {
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, verts_.size() * sizeof(Vert), verts_.data(), GL_STREAM_DRAW);
    glUseProgram(prog_);
    ugl::set2f(prog_, "uRes", (float)width_, (float)height_);
    ugl::set1f(prog_, "uUnit", unit_);
    ugl::set1f(prog_, "uTime", time_);
    ugl::set1f(prog_, "uFine", low_ || gfx::light() ? 0.f : 1.f);
    glUniform3fv(ugl::U(prog_, "uClip"), CLIPS * 4, &clipEq_[0][0][0]);
    glUniform1fv(ugl::U(prog_, "uStage"), CLIPS, stage_);
    const V2 wc = px(-16.f, 0.f);
    ugl::set3f(prog_, "uWave", vec3(wc.x, wc.y, wave_ * unit_));
    glUniform3fv(ugl::U(prog_, "uSky"), 8, &cur_[S0].x);
    glUniform3fv(ugl::U(prog_, "uCloud"), 3, &cur_[CLIT].x);
    if (lattice_.tex2) lattice_.bind();
    ugl::set1i(prog_, "uFont", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    glViewport(0, 0, width_, height_);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    ugl::set1i(prog_, "uPass", 0);
    ugl::set1f(prog_, "uMix", 0.f);
    const size_t mark = shown_.empty() ? verts_.size() : std::min(mark_, verts_.size());
    if (mark) glDrawArrays(GL_TRIANGLES, 0, (GLsizei)mark);
    for (const Shown& q : shown_) { // (the monsters, between the page and the game's panels)
        const Film& f = films_[q.film];
        glBindVertexArray(f.vao[f.cur ^ 1]);
        ugl::set1f(prog_, "uMix", std::max(q.mix, 1e-5f));
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)f.v[f.cur].size());
    }
    if (!shown_.empty()) {
        glBindVertexArray(vao_);
        ugl::set1f(prog_, "uMix", 0.f);
        if (verts_.size() > mark) glDrawArrays(GL_TRIANGLES, (GLint)mark, (GLsizei)(verts_.size() - mark));
        shown_.clear();
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_);
    for (int i = 0; i < 2; i++) {
        glReadBuffer(GL_COLOR_ATTACHMENT0 + i);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, i ? ink_.fbo : wash_.fbo);
        glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    verts_.clear();
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(pageProg_);
    ugl::set1i(pageProg_, "uWash", 0);
    ugl::set1i(pageProg_, "uInkT", 1);
    ugl::set2f(pageProg_, "uRes", (float)width_, (float)height_);
    ugl::set1f(pageProg_, "uUnit", unit_);
    ugl::set1f(pageProg_, "uDuo", duo_);
    ugl::set3f(pageProg_, "uPaper", K(PAPER));
    ugl::set3f(pageProg_, "uInk", K(INK));
    ugl::set3f(pageProg_, "uTone", K(TONE));
    ugl::set3f(pageProg_, "uPencil", K(PENCIL));
    const float night = ugl::luma(K(PAPER)) < 0.4f ? 1.f : 0.f;
    ugl::set1f(pageProg_, "uNight", night);
    ugl::set3f(pageProg_, "uBlack", night > 0.f ? K(TONE) : K(INK));
    ugl::set3f(pageProg_, "uLit", lerp(K(PAPER), K(CLIT), 0.30f));
    ugl::set3f(pageProg_, "uRed", K(RED));
    ugl::set3f(pageProg_, "uLamp", K(SUN));
    ugl::set3f(pageProg_, "uDuoA", K(D0));
    ugl::set3f(pageProg_, "uDuoB", K(D2));
    {
        const float t = rent_, out = std::min(1.f, t / 0.10f), back = saturate((t - 0.55f) / 0.55f), k = (1.f - (1.f - out) * (1.f - out)) * (1.f - back * back * (3.f - 2.f * back));
        ugl::set3f(pageProg_, "uRent", vec3(px(0.f, rentY_).y, t < 1.1f ? rentWay_ * k * 0.42f * unit_ : 0.f, k * 1.5f * s_));
        for (int i = solids_; i < 5; i++) solid_[i] = vec4(-9.f, -9.f, -9.f, -9.f);
        glUniform4fv(ugl::U(pageProg_, "uSolid"), 5, &solid_[0].x);
    }
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, ink_.tex);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, wash_.tex);
    ugl::drawFullscreen();
    glEnable(GL_BLEND);
}

void MangaWorld::sharp() {
    if (verts_.empty()) return;
    glUseProgram(prog_);
    ugl::set1i(prog_, "uPass", 2);
    {
        const vec3 b = ugl::toSrgb(bridge_.ink), paper = K(PAPER);
        const bool night = ugl::luma(paper) < 0.4f;
        const vec3 l = night ? vec3(0.03f, 0.04f, 0.09f) : K(INK), sh = night ? K(INK) : paper;
        const float br = saturate(bridge_.amount);
        ugl::set4f(prog_, "uBridge", b.x, b.y, b.z, br * br * (3.f - 2.f * br));
        ugl::set3f(prog_, "uLine", l);
        ugl::set3f(prog_, "uSheet", sh);
        vec3 from[7];
        for (int i = 0; i < 7; i++) from[i] = pieceInk(i, dropBlocks_ && dropBlocks_->back ? 1.f : 0.f);
        glUniform3fv(ugl::U(prog_, "uFrom"), 7, &from[0].x);
    }
    ugl::set2f(prog_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, verts_.size() * sizeof(Vert), verts_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts_.size());
    verts_.clear();
}

// A buffer of triangles, and the one their next places are read from.
void MangaWorld::attribs(GLuint vbo, GLuint next) {
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    auto attrib = [&](int i, int n, GLenum type, size_t at) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, n, type, type == GL_UNSIGNED_BYTE, sizeof(Vert), (void*)at);
    };
    attrib(0, 2, GL_FLOAT, offsetof(Vert, x));
    attrib(1, 2, GL_FLOAT, offsetof(Vert, u));
    attrib(2, 4, GL_FLOAT, offsetof(Vert, p));
    attrib(3, 4, GL_UNSIGNED_BYTE, offsetof(Vert, a));
    attrib(4, 4, GL_UNSIGNED_BYTE, offsetof(Vert, b));
    glBindBuffer(GL_ARRAY_BUFFER, next);
    attrib(5, 2, GL_FLOAT, offsetof(Vert, x));
}

bool MangaWorld::init(int width, int height) {
    if (gfx::light()) {
        lattice_.make("float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }", "hash");
        std::string fs = manga_shaders::FS;
        fs.insert(fs.find('\n') + 1, std::string("#define LATTICE\n") + ugl::LATTICE_GLSL);
        prog_ = ugl::program(manga_shaders::VS, fs.c_str(), "manga pen");
        ugl::Lattice::use(prog_);
    } else prog_ = ugl::program(manga_shaders::VS, manga_shaders::FS, "manga pen");
    if (lattice_.tex2) {
        std::string fs = manga_shaders::PAGE_FS;
        fs.insert(fs.find('\n') + 1, std::string("#define LATTICE\n") + ugl::LATTICE_GLSL);
        pageProg_ = ugl::program(ugl::FULLSCREEN_VS, fs.c_str(), "manga page");
        ugl::Lattice::use(pageProg_);
    } else pageProg_ = ugl::program(ugl::FULLSCREEN_VS, manga_shaders::PAGE_FS, "manga page");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    attribs(vbo_, vbo_);
    for (Film& f : films_) {
        glGenVertexArrays(2, f.vao);
        glGenBuffers(2, f.vbo);
        for (int i = 0; i < 2; i++) {
            glBindVertexArray(f.vao[i]);
            attribs(f.vbo[i], f.vbo[i ^ 1]);
            f.v[i].reserve(&f == &films_[BEASTS] ? 60000 : 20000);
        }
    }
    shown_.reserve(BEASTS + 1);
    glBindVertexArray(0);

    // the signs' letters, as distance fields: ラーメンコヒパタバス
    stbtt_fontinfo font;
    const int AW = 1024, AH = 512, PAD = 10;
    std::vector<unsigned char> atlas((size_t)AW * AH, 0);
    if (stbtt_InitFont(&font, FONT_DELA, stbtt_GetFontOffsetForIndex(FONT_DELA, 0))) {
        const float k = stbtt_ScaleForPixelHeight(&font, 80.f);
        int x0, y0, x1, y1, x = 1, y = 1, row = 0;
        cap_ = stbtt_GetCodepointBox(&font, 0x30E9, &x0, &y0, &x1, &y1) ? (y1 - y0) * k : 60.f;
        for (int cp : {0x30E9, 0x30FC, 0x30E1, 0x30F3, 0x30B3, 0x30D2, 0x30D1, 0x30BF, 0x30D0, 0x30B9}) {
            int w, h, ox, oy;
            unsigned char* b = stbtt_GetCodepointSDF(&font, k, cp, PAD, 128, 128.f / PAD, &w, &h, &ox, &oy);
            if (!b) continue;
            if (x + w + 1 > AW) { x = 1; y += row + 1; row = 0; }
            if (y + h < AH) {
                for (int r = 0; r < h; r++) std::memcpy(&atlas[(size_t)(y + r) * AW + x], b + r * w, w);
                glyphs_.push_back({cp, x / (float)AW, y / (float)AH, (x + w) / (float)AW, (y + h) / (float)AH, (float)w, (float)h});
            }
            x += w + 1;
            row = std::max(row, h);
            stbtt_FreeSDF(b, nullptr);
        }
    }
    glGenTextures(1, &atlas_);
    glBindTexture(GL_TEXTURE_2D, atlas_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, AW, AH, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    makeStencils();
    for (Part& q : parts_) { q.v.reserve(9000); q.face.reserve(24); }
    for (auto& q : shards_) q.reserve(9000);
    verts_.reserve(160000);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void MangaWorld::resize(int width, int height) {
    for (Film& f : films_) f.fresh = true;
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f);
    viewH_ = vec2{hh * width_ / height_, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    unit_ = height_ / (2.f * hh);
    s_ = height_ / 1080.f;
    if (msFbo_) glDeleteFramebuffers(1, &msFbo_);
    if (msColor_[0]) glDeleteRenderbuffers(2, msColor_);
    GLint most = 0; // (a console: two samples of each picture, their blending over many strokes most of its GPU's time)
    glGetIntegerv(GL_MAX_SAMPLES, &most);
    // (the strokes' two pictures in one drawing)
    glGenRenderbuffers(2, msColor_);
    glGenFramebuffers(1, &msFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_);
    for (int i = 0; i < 2; i++) {
        glBindRenderbuffer(GL_RENDERBUFFER, msColor_[i]);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, gfx::msaa(std::min(gfx::light() ? 2 : 4, (int)most)), GL_RGBA8, width_, height_);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_RENDERBUFFER, msColor_[i]);
    }
    const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, both);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) std::fprintf(stderr, "[gl] manga page: incomplete target\n");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    for (ugl::Target* t : {&wash_, &ink_}) { t->destroy(); t->create(width_, height_); }
}

MangaWorld::~MangaWorld() {
    for (GLuint p : {prog_, pageProg_}) glDeleteProgram(p);
    glDeleteVertexArrays(1, &vao_);
    glDeleteBuffers(1, &vbo_);
    for (Film& f : films_) { glDeleteVertexArrays(2, f.vao); glDeleteBuffers(2, f.vbo); }
    if (msFbo_) glDeleteFramebuffers(1, &msFbo_);
    if (msColor_[0]) glDeleteRenderbuffers(2, msColor_);
    if (atlas_) glDeleteTextures(1, &atlas_);
    lattice_.destroy();
    wash_.destroy();
    ink_.destroy();
}
