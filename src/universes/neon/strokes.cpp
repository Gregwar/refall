// NEON's drop: great strokes of the skyline's own paint (see strokes.hpp).
#include "universes/neon/strokes.hpp"

#include <algorithm>
#include <cmath>

#include "layout.hpp"
#include "universes/neon/shaders.hpp"

namespace {
using ugl::set1f;
using ugl::set1i;
using ugl::set4f;

constexpr float EYE = 24.f;          // how far we stand from the board's plane
constexpr float HOME_T = 1.8f;       // the way home, seconds

float h1(float x) { const float s = std::sin(x * 127.1f + 3.7f) * 43758.547f; return s - std::floor(s); }
float out3(float x) { x = 1.f - saturate(x); return 1.f - x * x * x; }
float ease(float x) { return smoothstepf(0.f, 1.f, x); }
// a notch: quickly there, a little past it, back
float notch(float x) { return x <= 0.f ? 0.f : 1.f - std::exp(-7.f * x) * std::cos(7.5f * x); }
float headAt(float t) { return 1.25f * out3(t / 1.1f); }    // how much of a stroke is drawn, t beats after its throw
} // namespace

NeonStrokes::~NeonStrokes() {
    if (prog_) glDeleteProgram(prog_);
    if (thread_) glDeleteProgram(thread_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
}

bool NeonStrokes::init() {
    using namespace neon_shaders;
    prog_ = ugl::program(STROKE_VS, withCommon((std::string("#version 330 core\n") + STROKE_COMMON + STROKE_FS).c_str()).c_str(), "neon strokes");
    thread_ = ugl::program(THREAD_VS, withCommon((std::string("#version 330 core\n") + STROKE_COMMON + THREAD_FS).c_str()).c_str(), "neon threads");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    for (int i = 0; i < 3; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, 48, (void*)(sizeof(float) * 4 * i));
    }
    glBindVertexArray(0);
    return prog_ && thread_;
}

// A stroke's path, x along it (0..1), t beats after its throw; z toward us.
vec3 NeonStrokes::at(const Stroke& s, float x, float t) const {
    const float q = h1(s.seed * 91.f), q2 = h1(s.seed * 47.f), sd = s.side;
    vec3 p;
    if (s.kind == 0) {
        // round the well, coming nearer as it turns
        const float a = 2.1f * sd + sd * x * TAU * 1.12f;
        const float r = 15.5f + 5.f * x;
        p = {std::cos(a) * r * 1.12f, std::sin(a) * r * 0.86f + 0.5f, -16.f + 15.f * x};
    } else if (s.kind == 1) {
        // from far behind the skyline, up and over, out past us
        const float y0 = -7.f + 3.f * q, top = 9.f + 7.f * q2;
        p = {sd * (4.f + 25.f * std::pow(std::max(x, 0.f), 0.85f) + 6.f * std::sin(x * PI)), y0 + (top - y0) * std::sin(std::min(1.f, x * 1.1f) * PI * 0.8f), -52.f + 58.f * x};
    } else if (s.kind == 2) {
        // a curl standing on its side of the city
        const float a = 0.6f + x * TAU * 1.25f + q * 2.f, r = 3.5f + 8.f * x;
        p = {sd * (15.5f + 1.5f * q) + std::cos(a) * r * sd, -1.f + 5.f * (q2 - 0.5f) + std::sin(a) * r, -20.f + 20.f * x};
    } else {
        // a long S falling from the sky to the street
        p = {sd * (13.f + 9.f * x + 6.5f * std::sin(x * TAU * 0.95f + q * 2.f)), 17.f - 34.f * x, -26.f + 28.f * x};
    }
    // it never stops: a wave runs along it, wider on the beats; the whole drifts toward us
    const float w = (0.5f + 1.1f * pulse_) * (0.4f + x);
    p.x += w * std::sin(x * 9.f - beat_ * 1.57f + s.seed * 30.f);
    p.y += w * std::cos(x * 7.f - beat_ * 1.57f + s.seed * 50.f);
    p.z += 1.1f * t;
    return p;
}

// The three thrown on the hit: out past us on both sides, and round the well.
void NeonStrokes::leads(Stroke o[3], float beat) const {
    o[0] = {beat, 0.31f, 0.15f, 1, -1.f};
    o[1] = {beat, 0.77f, 0.75f, 1, 1.f};
    o[2] = {beat, 0.53f, 0.45f, 0, 1.f};
}

// n threads between a stroke and the towers of its side, clear of the HUD's columns where there is room.
void NeonStrokes::weave(const Stroke& s, bool back, int n, const View& v, const std::vector<Tower>& towers) {
    const float side = s.kind == 0 ? -1.f : s.side;   // (those round the well leave from its left)
    std::vector<int> all;
    for (const float edge : {layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[0], 0.f}) {
        all.clear();
        for (int i = 0; i < (int)towers.size(); i++) {
            const float x = towers[i].x - v.c.x;
            if (towers[i].full && x * side > edge && std::fabs(x) < v.h.x + 0.5f * towers[i].hw) all.push_back(i);
        }
        if (all.size() >= 3) break;
    }
    if (all.empty()) return;
    std::sort(all.begin(), all.end(), [&](int a, int b) { return std::fabs(towers[a].x - v.c.x) < std::fabs(towers[b].x - v.c.x); });
    for (int k = 0; k < n; k++) {
        const float r = h1(k * 1.93f + s.seed * 17.f), r2 = h1(k * 3.71f + s.seed * 5.f);
        const Tower& T = towers[all[(size_t)((k + r * 0.6f) * all.size() / n) % all.size()]];
        const float dx = (r2 * 2.f - 1.f) * 0.7f * T.hw;
        threads_.push_back({s, T.x + dx, T.base + T.h * lerpf(0.45f, 0.7f, r2), T.u, T.phase, T.tint, saturate((k + r) / n), r, back, 0.f});
    }
}

void NeonStrokes::step(const MusicState& m, float beat, float dt, bool playing, const View& v, const std::vector<Tower>& towers, std::vector<float>& level) {
    const float spb = 60.f / std::clamp(m.bpm, 60.f, 220.f), was = beat_;
    beat_ = beat;
    // the way to the drop: whole pairs of beats, about two seconds and a half
    const float way = 2.f * std::max(1.f, std::round(1.25f / spb)), to = m.hasSong && m.toDrop >= 0.f ? m.toDrop / spb : -1.f;
    const bool in = m.inDrop && playing, coming = !in && playing && to >= 0.f && to <= way;
    if (phase_ == IN && std::fabs(beat - was) > 4.f && in) { strokes_.clear(); hit_ = std::floor(beat + 0.5f); n_ = -2; }   // (a jump in the song)

    if (in && phase_ != IN) {
        // the hit: on a beat, or wherever the section starts
        const float near = std::floor(beat + 0.5f);
        hit_ = std::fabs(beat - near) < 0.12f ? near : beat;
        age_ = in_ = 0.f;
        since_ = 99.f;
        n_ = -1;
        if (phase_ == OUT) {
            // nothing announced it: the threads run up after the strokes
            Stroke l[3];
            leads(l, beat);
            for (const Stroke& s : l) weave(s, false, 6, v, towers);
            gather_ = 0.f;
        }
        phase_ = IN;
    } else if (coming && phase_ != COMING) {
        phase_ = COMING;
        threads_.erase(std::remove_if(threads_.begin(), threads_.end(), [](const Thread& t) { return !t.back; }), threads_.end());
        Stroke l[3];
        leads(l, beat);
        for (const Stroke& s : l) weave(s, false, 6, v, towers);
        gather_ = 0.f;
        way_ = std::max(to, 0.25f);
    } else if (!in && !coming && phase_ != OUT) {
        phase_ = OUT;
    }
    if (phase_ != IN && was_ == IN) {
        // it is over: every stroke runs home, the wet ones down new threads (what was thrown for the next beat is not)
        since_ = 0.f;
        strokes_.erase(std::remove_if(strokes_.begin(), strokes_.end(), [&](const Stroke& s) { return s.beat > beat_; }), strokes_.end());
        for (Stroke& s : strokes_) {
            if (s.home >= 0.f) continue;
            s.home = 0.f;
            if (s.kind != 3 && beat_ - s.beat < 3.f) weave(s, true, 5, v, towers);
        }
    }
    was_ = phase_;

    // ---- The beats of the drop.
    const float b0 = phase_ == IN ? beat - hit_ : beat;
    const long n = (long)std::floor(b0 + 1e-3f);
    ph_ = saturate(b0 - (float)n);
    age_ += dt;
    since_ += dt;
    if (phase_ == IN) {
        in_ = std::min(FULL, in_ + dt / 0.11f);
        if (n_ == -1) {
            // one more on the hit itself, past us on the right
            strokes_.push_back({beat_, h1(-1.3f), h1(-2.9f), 1, 1.f});
            n_ = -2;
        }
        const long b = n < 0 && b0 > -0.05f ? -2 : std::max(0L, n);   // (the section can start a frame ahead of its beat)
        if (b != n_ && b >= 0) {
            if (b == 0 || n_ == -2) {
                Stroke l[3];
                leads(l, beat_ - 0.12f);
                strokes_.insert(strokes_.end(), l, l + 3);
            } else if (b % 4 == 0) {
                strokes_.push_back({beat_, h1(b * 1.3f), 0.5f + b * 0.11f, 0, b % 8 ? -1.f : 1.f});
            } else {
                const float s = b % 2 ? 1.f : -1.f;
                strokes_.push_back({beat_, h1(b * 1.3f), h1(b * 2.9f), 1 + (int)((b / 2) % 3), s});
                if (b % 4 == 2) strokes_.push_back({beat_ + 0.25f, h1(b * 1.9f), h1(b * 3.9f) + 0.4f, 1 + (int)((b / 2 + 1) % 3), -s});
            }
            n_ = b;
        }
        bar_ = b < 0 ? 0.f : std::floor(b / 4.f) + notch((float)(b % 4) + ph_);
    }
    for (Stroke& s : strokes_)
        if (s.home >= 0.f) s.home += dt;
    strokes_.erase(std::remove_if(strokes_.begin(), strokes_.end(), [&](const Stroke& s) { return beat_ - s.beat > 8.f || beat_ < s.beat - 1.f || s.home > HOME_T; }), strokes_.end());

    // ---- The scene given over to it, and back; the towers' paint, going before the hit, home at the end.
    if (phase_ == IN) amount_ = std::max(amount_, in_);
    else amount_ = std::max(0.f, FULL * (1.f - ease(since_ / HOME_T)) - (since_ > 50.f ? FULL : 0.f));
    pulse_ = std::exp(-ph_ * 3.2f) * saturate(amount_ / FULL);
    if (phase_ == COMING) gather_ = saturate(1.f - to / way_);
    else if (phase_ == IN) gather_ = std::min(1.f, gather_ + dt / 0.3f);
    else gather_ = std::max(0.f, gather_ - dt / 0.7f);
    const float gone = phase_ == IN ? std::max(0.5f * std::pow(gather_, 1.4f), saturate(age_ / 0.25f))
                     : std::max(0.5f * std::pow(gather_, 1.4f) * (since_ < 50.f && phase_ == OUT ? 0.f : 1.f), 1.f - ease((since_ - 0.35f) / (HOME_T - 0.35f)));
    drained_ = gone;
    level.resize(towers.size());
    for (size_t i = 0; i < towers.size(); i++) {
        const float r = h1(i * 2.17f + 0.4f) * 0.3f;
        level[i] = 1.f - ease((drained_ * 1.3f - r) / 1.f);
    }
    for (Thread& t : threads_) {
        if (t.back) t.t += dt;
        else t.t = phase_ == IN ? std::max(t.t, 0.f) + dt : t.t;
    }
    threads_.erase(std::remove_if(threads_.begin(), threads_.end(), [&](const Thread& t) {
        return t.back ? t.t > HOME_T : (t.t > 1.2f || (phase_ == OUT && gather_ <= 0.f)); }), threads_.end());
}

void NeonStrokes::uniforms(GLuint p, const View& v) const {
    glUseProgram(p);
    float lab[15];
    for (int i = 0; i < 5; i++) { lab[i * 3] = v.lab[i].x; lab[i * 3 + 1] = v.lab[i].y; lab[i * 3 + 2] = v.lab[i].z; }
    glUniform3fv(ugl::U(p, "uLab"), 5, lab);
    set4f(p, "uView", v.c.x, v.c.y, v.h.x, v.h.y);
    set1f(p, "uIn", in_);
    // (the strokes come at once, their light over the first two beats: no jump of the picture's brightness)
    set1f(p, "uGain", lerpf(0.5f, 1.f, smoothstepf(0.f, 1.1f, age_)));
    set1f(p, "uPhi", v.phase);
    set1f(p, "uSeed", std::fmod(v.seed, 17.f));
    // what stays readable: the lettering, the previews, the gauge
    std::vector<vec4> box;
    const float s = 2.f * v.h.y / v.height;
    if (v.boxes)
        for (const vec4& b : *v.boxes)
            if (box.size() < 15 && b.z > b.x)
                box.push_back({v.c.x - v.h.x + (b.x + b.z) * 0.5f * s, v.c.y + v.h.y - (b.y + b.w) * 0.5f * s, (b.z - b.x) * 0.5f * s, (b.w - b.y) * 0.5f * s});
    for (int i = 0; i < 3; i++) box.push_back({layout::nextCenter(i).x, layout::nextCenter(i).y, 0.9f, 0.7f});
    box.push_back({layout::HOLD_CENTER.x, layout::HOLD_CENTER.y, 0.9f, 0.7f});
    box.push_back({layout::GAUGE_CENTER.x, layout::GAUGE_CENTER.y, 0.9f, 0.9f});
    glUniform4fv(ugl::U(p, "uBox"), (GLsizei)box.size(), &box[0].x);
    set1i(p, "uBoxes", (int)box.size());
}

void NeonStrokes::draw(const View& v) {
    if (strokes_.empty()) return;
    constexpr int N = 110;
    uniforms(prog_, v);
    set1f(prog_, "uDist", EYE);
    buf_.clear();
    std::vector<float> tails;
    // the newest are laid over the older
    for (const Stroke& s : strokes_) {
        const float t = beat_ - s.beat;
        if (t < 0.f) continue;
        const float q = h1(s.seed * 91.f), dry = smoothstepf(3.f, 6.6f, t);
        // home: the paint drawn back along its way, or down it for the one that falls to the street
        const float w = s.home < 0.f ? 0.f : ease(s.home / 1.3f);
        const float head = (w > 0.f && s.kind != 3 ? std::min(headAt(t), 1.06f) * (1.f - w) : headAt(t));
        tails.push_back(s.kind == 3 ? 1.3f * w : 0.f);
        const float width = s.kind == 0 ? 2.5f : s.kind == 2 ? 1.9f : 2.6f + 1.2f * q;
        float len = 0.f;
        vec3 prev = at(s, 0.f, t);
        for (int i = 0; i <= N; i++) {
            const float x = (float)i / N;
            const vec3 p = at(s, x, t), g = normalize(at(s, x + 0.004f, t) - at(s, x - 0.004f, t));
            len += length(p - prev);
            prev = p;
            // the brush turns in the hand: the ribbon seen flat, then nearly on its edge
            const vec3 eye = normalize(vec3{v.c.x, v.c.y, EYE} - p);
            vec3 side = normalize(cross(g, eye));
            const vec3 up = normalize(cross(side, g));
            const float tw = 0.95f * std::sin(x * 6.f + s.seed * 40.f + beat_ * 0.35f);
            side = side * std::cos(tw) + up * std::sin(tw);
            const float wd = width * (0.55f + 0.45f * std::sin(std::min(1.f, x * 1.3f) * PI * 0.62f));
            const vec3 nrm = cross(side, g);
            const float li = (0.62f + 0.38f * h1(s.seed * 13.f)) * (0.42f + 0.5f * std::fabs(dot(nrm, eye)) + 0.35f * std::max(0.f, dot(nrm, normalize(vec3{0.f, 0.8f, 0.3f}))));
            for (int e = -1; e <= 1; e += 2) {
                const vec3 a = p + side * (1.35f * wd * e);
                const float d[12] = {a.x, a.y, a.z, x, (float)e, len, s.seed, wd, s.u, head, dry, li};
                buf_.insert(buf_.end(), d, d + 12);
            }
        }
    }
    if (tails.empty()) return;
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, buf_.size() * sizeof(float), buf_.data(), GL_STREAM_DRAW);
    for (size_t i = 0; i < tails.size(); i++) {
        set1f(prog_, "uTail", tails[i]);
        glDrawArrays(GL_TRIANGLE_STRIP, (GLint)i * 2 * (N + 1), 2 * (N + 1));
    }
}

void NeonStrokes::drawThreads(const View& v, bool front) {
    if (threads_.empty()) return;
    constexpr int N = 40;
    uniforms(thread_, v);
    buf_.clear();
    int count = 0;
    for (const Thread& T : threads_) {
        if (front != (T.back || phase_ != IN)) continue;
        // the paint is between lo and hi, from the tower (0) to the stroke (1)
        float lo, hi;
        if (T.back) {
            hi = 1.f - ease((T.t - 1.0f - 0.2f * T.r) / 0.6f);
            lo = 1.f - ease((T.t - 0.45f - 0.3f * T.r) / 0.6f);
        } else {
            const float g = saturate((gather_ - 0.45f * T.r) / (1.f - 0.45f * T.r));
            hi = std::pow(g, 1.25f);
            lo = ease((T.t - 0.10f * T.r) / 0.45f);
        }
        if (hi - lo < 0.004f) continue;
        // where it joins the stroke's path: here and there along what of it is clear of the well and the columns
        const float t = std::max(0.f, beat_ - T.s.beat);
        const float ts = T.back ? t : phase_ == IN ? std::max(0.f, beat_ - hit_) : 0.f;
        auto seen = [&](float x) { const vec3 p = at(T.s, x, ts); const float k = EYE / (EYE - p.z); return vec2{v.c.x + (p.x - v.c.x) * k, v.c.y + (p.y - v.c.y) * k}; };
        const float out = std::min(layout::RIGHT_COLUMN[2] + 0.8f, v.h.x - 0.8f);
        float x0 = 0.03f, most = 0.f;
        for (float x = 0.03f; x < 0.4f; x += 0.01f) {
            const float a = std::fabs(seen(x).x - v.c.x);
            if (a > most) { most = a; x0 = x; }
            if (a > out) break;
        }
        const float xj = (T.s.kind == 0 ? 0.08f : x0) + (T.s.kind == 1 ? 0.22f : 0.10f) * T.along;
        const vec2 J = seen(xj), j2 = seen(xj + 0.02f);
        if (J.y < T.y + 1.f) continue;   // (it passes under the roof)
        const float gl = std::max(1e-3f, std::hypot(j2.x - J.x, j2.y - J.y));
        const float far = std::hypot(J.x - T.x, J.y - T.y), k1 = 0.40f * far, k2 = 0.30f * far;
        // (up from its roof, then leaning a little the way the stroke goes)
        const vec2 A{T.x + 0.4f * std::sin(beat_ * 0.8f + T.r * 40.f), T.y + k1}, B{J.x - 0.45f * (j2.x - J.x) / gl * k2, J.y - k2};
        auto on = [&](float x) {
            const float a = 1.f - x, c0 = a * a * a, c1 = 3.f * a * a * x, c2 = 3.f * a * x * x, c3 = x * x * x;
            const float sw = 0.22f * std::sin(x * PI) * std::sin(x * 7.f - beat_ * 1.57f + T.r * 30.f);
            return vec2{T.x * c0 + A.x * c1 + B.x * c2 + J.x * c3 + sw, T.y * c0 + A.y * c1 + B.y * c2 + J.y * c3 + 0.4f * sw};
        };
        const float color = T.s.u + (((J.x - v.c.x) / v.h.x) * 0.5f) * 0.35f;
        for (int i = 0; i <= N; i++) {
            const float x = lerpf(lo, hi, (float)i / N);
            const vec2 p = on(x), a = on(x - 0.01f), b = on(x + 0.01f);
            const float l = std::max(1e-4f, std::hypot(b.x - a.x, b.y - a.y));
            const float tip = std::min(smoothstepf(0.f, 1.6f, (hi - x) * far + 0.12f), smoothstepf(0.f, 1.6f, (x - lo) * far + (lo > 0.f ? 0.12f : 2.f)));
            const float w = (0.045f + 0.035f * T.r) * (0.35f + 0.65f * tip);
            for (int e = -1; e <= 1; e += 2) {
                const float d[12] = {p.x - (b.y - a.y) / l * w * e, p.y + (b.x - a.x) / l * w * e, x, (float)e, T.u, T.phase, color, T.tint, tip, T.r, x * far, 0.f};
                // (one strip for all: the ends doubled)
                if (count && !i && e < 0) { buf_.insert(buf_.end(), buf_.end() - 12, buf_.end()); buf_.insert(buf_.end(), d, d + 12); count += 2; }
                buf_.insert(buf_.end(), d, d + 12);
                count++;
            }
        }
    }
    if (!count) return;
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, buf_.size() * sizeof(float), buf_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, count);
}

vec3 NeonStrokes::light(const View& v, int side) const {
    if (amount_ <= 0.f) return vec3(0.f);
    float u = std::fmod(std::fabs(0.5f + 0.36f * side + 0.1f * bar_), 2.f);
    u = (u > 1.f ? 2.f - u : u) * 4.f;
    const int i = std::min(3, (int)u);
    const vec3 L = lerp(v.lab[i], v.lab[i + 1], u - i);
    float l = L.x + 0.3963377774f * L.y + 0.2158037573f * L.z, m = L.x - 0.1055613458f * L.y - 0.0638541728f * L.z,
          s = L.x - 0.0894841775f * L.y - 1.2914855480f * L.z;
    l = l * l * l; m = m * m * m; s = s * s * s;
    return vec3{std::max(0.f, 4.0767416621f * l - 3.3077085540f * m + 0.2309624716f * s),
                std::max(0.f, -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s),
                std::max(0.f, -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s)} * (amount_ * (0.45f + 0.55f * pulse_));
}
