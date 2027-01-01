// SAKURA: the brush and the pen. A drawing is gathered as triangles (fills, strokes, soft blots), then painted once into two
// textures of its own: what its washes weigh, and its ink; the page lets them through or not (shaders.hpp).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

#include "worlds/sakura/sakura.hpp"
#include "worlds/sakura/shaders.hpp"

namespace sakura {

namespace {
float crossZ(const V2& a, const V2& b, const V2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
float areaOf(const Pts& p) {
    float s = 0;
    for (size_t i = 0; i < p.size(); i++) {
        const V2 &a = p[i], &b = p[(i + 1) % p.size()];
        s += a.x * b.y - b.x * a.y;
    }
    return s;
}
float knot(uint64_t seed, float k) { return (float)(splitmix64(seed ^ (uint64_t)(int64_t)k * 0x9E3779B97F4A7C15ull) >> 40) / 8388608.f - 1.f; }
// Ears cut off one by one (outlines of some tens of points).
void ears(const Pts& p, std::vector<int>& out) {
    std::vector<int> idx(p.size());
    for (size_t i = 0; i < p.size(); i++) idx[i] = (int)i;
    if (areaOf(p) < 0) std::reverse(idx.begin(), idx.end());
    while (idx.size() > 3) {
        bool cut = false;
        const int n = (int)idx.size();
        for (int i = 0; i < n && !cut; i++) {
            const int a = idx[(i + n - 1) % n], b = idx[i], c = idx[(i + 1) % n];
            if (crossZ(p[a], p[b], p[c]) <= 1e-7f) continue;
            bool in = false;
            for (int j = 0; j < n && !in; j++) {
                const int q = idx[j];
                if (q == a || q == b || q == c) continue;
                in = crossZ(p[a], p[b], p[q]) >= 0 && crossZ(p[b], p[c], p[q]) >= 0 && crossZ(p[c], p[a], p[q]) >= 0;
            }
            if (in) continue;
            out.insert(out.end(), {a, b, c});
            idx.erase(idx.begin() + i);
            cut = true;
        }
        if (!cut) idx.erase(idx.begin());
    }
    if (idx.size() == 3) out.insert(out.end(), idx.begin(), idx.end());
}
Pts spline(const Pts& p, int n, bool shut) {
    const int m = (int)p.size();
    if (m < 3) return p;
    Pts out;
    for (int i = 0; i < (shut ? m : m - 1); i++) {
        auto at = [&](int j) { return shut ? p[(j + m) % m] : p[std::clamp(j, 0, m - 1)]; };
        const V2 a = at(i), b = at(i + 1), t0 = (b - at(i - 1)) * 0.5f, t1 = (at(i + 2) - a) * 0.5f;
        for (int j = 0; j < n; j++) {
            const float u = (float)j / (float)n, u2 = u * u, u3 = u2 * u;
            out.push_back(a * (2 * u3 - 3 * u2 + 1) + b * (3 * u2 - 2 * u3) + t0 * (u3 - 2 * u2 + u) + t1 * (u3 - u2));
        }
    }
    if (!shut) out.push_back(p.back());
    return out;
}
} // namespace

float wave(uint64_t seed, float x) {
    const float i = std::floor(x), f = x - i;
    return lerpf(knot(seed, i), knot(seed, i + 1.f), f * f * (3.f - 2.f * f));
}
Pts curve(const Pts& p, int n) { return spline(p, n, false); }
Pts ring(const Pts& p, int n) { return spline(p, n, true); }

bool Brush::init() {
    prog_ = ugl::program(sakura_shaders::PAINT_VS, sakura_shaders::PAINT_FS, "sakura brush");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenFramebuffers(1, &fbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    auto attrib = [&](GLuint i, int n, GLenum type, size_t at) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, n, type, type == GL_UNSIGNED_BYTE, sizeof(Vert), (void*)at);
    };
    attrib(0, 2, GL_FLOAT, offsetof(Vert, x));
    attrib(1, 2, GL_FLOAT, offsetof(Vert, u));
    attrib(2, 2, GL_FLOAT, offsetof(Vert, p));
    attrib(3, 4, GL_UNSIGNED_BYTE, offsetof(Vert, a));
    attrib(4, 4, GL_UNSIGNED_BYTE, offsetof(Vert, b));
    glBindVertexArray(0);
    return prog_ != 0;
}

void Brush::destroy() {
    glDeleteProgram(prog_);
    glDeleteVertexArrays(1, &vao_);
    glDeleteBuffers(1, &vbo_);
    glDeleteFramebuffers(1, &fbo_);
}

void Brush::begin(float x0, float y0, float x1, float y1, float ppu, uint64_t seed) {
    x0_ = x0; y0_ = y0; x1_ = x1; y1_ = y1;
    ppu_ = ppu;
    seed_ = seed;
    dice = Dice(seed);
    thr = 0.f;
    bloom = false;
    v_.clear();
    batches_.clear();
    mode_ = OVER;
    shift_ = {0, 0};
    shiftFrom_ = 0;
}

void Brush::mode(Mode m) {
    if (m == mode_) return;
    if (!v_.empty() && (batches_.empty() || batches_.back().to < v_.size())) batches_.push_back({mode_, v_.size()});
    mode_ = m;
}

void Brush::shift(const V2& o) {
    for (size_t i = shiftFrom_; i < v_.size(); i++) { v_[i].x += shift_.x; v_[i].y += shift_.y; }
    shiftFrom_ = v_.size();
    shift_ = o;
}

Brush::Vert Brush::vert(const Pig& k, float ink, float strength, int kind) const {
    auto byte = [](float x) { return (uint8_t)(saturate(x) * 255.f + 0.5f); };
    Vert t{};
    t.q = (float)kind;
    t.a[0] = byte(k.g); t.a[1] = byte(k.e); t.a[2] = byte(k.b); t.a[3] = byte(strength);
    t.b[0] = byte(ink); t.b[1] = byte(k.rose); t.b[2] = byte(bloom ? thr : k.red); t.b[3] = byte(k.cover);
    return t;
}

void Brush::stroke(const Pts& p, float w, int taper, const Vert& t0, float soft) {
    const int n = (int)p.size();
    if (n < 2) return;
    const uint64_t s = splitmix64(seed_ + v_.size());
    float arc = 0.f;
    Vert l0{}, r0{};
    for (int i = 0; i < n; i++) {
        const V2 d = p[std::min(n - 1, i + 1)] - p[std::max(0, i - 1)];
        const float m = std::max(1e-5f, len(d)), u = (float)i / (float)(n - 1);
        if (i) arc += len(p[i] - p[i - 1]);
        float k = taper == 0 ? 1.f : taper == 1 ? 0.12f + 0.88f * std::pow(std::max(0.f, std::sin(PI * u)), 0.55f) : std::pow(1.f - u, 0.7f) * 0.95f + 0.05f;
        if (n > 5) k *= 1.f + 0.28f * wave(s, arc * 1.7f); // (the hand's pressure)
        const float h = w * 0.5f * k * ppu_ / 45.f, e = h + 1.f;
        const V2 o{-d.y / m * e / ppu_, d.x / m * e / ppu_};
        Vert l = t0, r = t0;
        l.x = p[i].x + o.x; l.y = p[i].y + o.y; l.u = e;
        r.x = p[i].x - o.x; r.y = p[i].y - o.y; r.u = -e;
        l.v = r.v = arc;
        l.p = r.p = h;
        l.q = r.q = soft > 1.f ? std::min(98.f, soft * h) : 0.f;
        if (soft > 1.f) l.q = r.q = std::max(1.5f, std::min(98.f, (soft - 1.f) * h));
        if (i) v_.insert(v_.end(), {l0, l, r, l0, r, r0});
        l0 = l;
        r0 = r;
    }
}

void Brush::pen(const Pts& p, float w, int taper, float dark) {
    Pig k;
    stroke(p, w, taper, vert(k, 1.f, dark, 0), 1.f);
}

// soft: 1 a crisp edge .. 2 soft to its middle
void Brush::line(const Pts& p, float w, const Pig& k, float soft, float strength) { stroke(p, w, 0, vert(k, 0.f, strength, 0), soft); }

void Brush::fill(const Pts& p, const Pig& c, float edge) {
    if (p.size() < 3) return;
    std::vector<int> t;
    ears(p, t);
    Vert k = vert(c, 0.f, 1.f, -1);
    for (int i : t) { k.x = p[i].x; k.y = p[i].y; v_.push_back(k); }
    if (edge > 0.f) {
        Pts q = p;
        q.push_back(p[0]);
        line(q, 1.6f, c * (1.f + 0.25f * edge), 1.f);
    }
}

void Brush::strip(const Pts& top, const Pts& bottom, const Pig& a, const Pig& b) {
    const Vert ka = vert(a, 0.f, 1.f, -1), kb = vert(b, 0.f, 1.f, -1);
    for (size_t i = 0; i + 1 < top.size() && i + 1 < bottom.size(); i++) {
        Vert t0 = ka, t1 = ka, b0 = kb, b1 = kb;
        t0.x = top[i].x; t0.y = top[i].y; t1.x = top[i + 1].x; t1.y = top[i + 1].y;
        b0.x = bottom[i].x; b0.y = bottom[i].y; b1.x = bottom[i + 1].x; b1.y = bottom[i + 1].y;
        v_.insert(v_.end(), {t0, t1, b1, t0, b1, b0});
    }
}

void Brush::ink(const Pts& l, const Pts& r) {
    const Vert k = vert(Pig{}, 1.f, 1.f, -1);
    for (size_t i = 0; i + 1 < l.size() && i + 1 < r.size(); i++) {
        Vert q[4] = {k, k, k, k};
        const V2 p[4] = {l[i], l[i + 1], r[i + 1], r[i]};
        for (int j = 0; j < 4; j++) { q[j].x = p[j].x; q[j].y = p[j].y; }
        v_.insert(v_.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
    }
}

void Brush::blob(const V2& c, float rx, float ry, const Pig& k, float soft, float strength, float turn) {
    Vert t = vert(k, 0.f, strength, 100 + (int)std::lround(soft * 10.f));
    t.p = 0.9f / std::max(0.15f, std::min(rx, ry)); // (its edge wanders on its own scale)
    static const float S[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
    const float co = std::cos(turn), si = std::sin(turn);
    for (auto& s : S) {
        t.u = s[0] * 1.25f; t.v = s[1] * 1.25f;
        const float x = t.u * rx, y = t.v * ry;
        t.x = c.x + x * co - y * si;
        t.y = c.y + x * si + y * co;
        v_.push_back(t);
    }
}

void Brush::hatch(const V2& a0, const V2& a1, const V2& dir, int n, float w, float dark, float sag) {
    for (int i = 0; i < n; i++) {
        const float u = ((float)i + 0.5f + dice.pm(0.3f)) / (float)n, k = dice.in(0.6f, 1.1f);
        const V2 a = mix(a0, a1, u) + dir * dice.pm(0.12f), d = dir * k;
        pen({a, a + d * 0.35f + V2(0.f, -sag * 0.7f), a + d * 0.7f + V2(0.f, -sag * 0.6f), a + d}, w, 2, dark * dice.in(0.7f, 1.f));
    }
}

void Brush::sink(float y0, float y1, float upTo) {
    mode(LIFT);
    const int n = 48;
    for (int pass = 0; pass < 3; pass++) { // (a few soft lifts, their edges not one line)
        Pts a, b;
        for (int i = 0; i <= n; i++) {
            const float x = lerpf(x0_, x1_, (float)i / n), o = (y1 - y0) * (0.22f * wave(seed_ + 91 + pass, x * 0.35f) - 0.16f * pass);
            a.push_back({x, y1 + o});
            b.push_back({x, y0 + o * 0.6f});
        }
        Pig none, full;
        none.cover = 0.f;
        full.cover = upTo * (pass ? 0.75f : 1.f);
        strip(a, b, none, full);
        Pts c = b;
        for (V2& p : c) p.y = y0_;
        strip(b, c, full, full);
    }
    mode(OVER);
}

Drawing Brush::end() {
    Drawing d;
    d.x0 = x0_; d.y0 = y0_; d.x1 = x1_; d.y1 = y1_;
    GLint most = 4096, vp[4], was = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &was);
    const int w = std::clamp((int)std::ceil((x1_ - x0_) * ppu_), 8, (int)most), h = std::clamp((int)std::ceil((y1_ - y0_) * ppu_), 8, (int)most);
    if (batches_.empty() || batches_.back().to < v_.size()) batches_.push_back({mode_, v_.size()});
    glGenTextures(2, d.tex);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    for (int i = 0; i < 2; i++) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, d.tex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, d.tex[i], 0);
    }
    const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, both);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) std::fprintf(stderr, "[gl] sakura brush: incomplete target\n");
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(prog_);
    ugl::set4f(prog_, "uBox", x0_, y0_, x1_, y1_);
    ugl::set1f(prog_, "uPpu", ppu_);
    ugl::set2f(prog_, "uSeed", (float)(seed_ % 971), (float)(seed_ / 971 % 977));
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v_.size() * sizeof(Vert)), v_.data(), GL_STREAM_DRAW);
    glEnable(GL_BLEND);
    size_t from = 0;
    for (const Batch& b : batches_) {
        if (b.mode == OVER) glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else if (b.mode == ATOP) glBlendFunc(GL_DST_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        else glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
        if (b.to > from) glDrawArrays(GL_TRIANGLES, (GLint)from, (GLsizei)(b.to - from));
        from = b.to;
    }
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    for (int i = 0; i < 2; i++) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, 0, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)was);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    return d;
}

} // namespace sakura
