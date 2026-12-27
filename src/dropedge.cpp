#include "dropedge.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "ugl.hpp"

namespace {

// How deep the border the lines keep to is, in parts of the way from the screen's edge to the well (they come in over the
// first third of it): 0.16 very discreet, 0.25 plain, 0.36 strong.
constexpr float BORDER = 0.16f;

const char* VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;  // pixels, top-left origin
layout(location = 1) in vec4 aLine; // along it from its tail, across it, its length, half its width (pixels)
layout(location = 2) in float aFree; // 1: nothing near, 0: by the well, the HUD
uniform vec2 uRes;
out vec2 vP;
out vec4 vLine;
out float vFree;
void main() {
    vP = aPos;
    vLine = aLine;
    vFree = aFree;
    gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
const char* FS = R"(#version 330 core
in vec2 vP;
in vec4 vLine;
in float vFree;
out vec4 frag;
uniform vec2 uRes;
uniform float uCell;
uniform vec2 uRim;           // how deep the border they keep to is, at the sides, at the top and the bottom
uniform vec4 uPiece;         // the falling piece over the well
uniform vec4 uLumaL, uLumaR; // the picture's lightness up the left, up the right, from the bottom
uniform vec2 uTop;           // the same at the top; which way a mid-grey is pushed: -1 deeper, 1 paler
float up(vec4 s, float y) { return y < 1.0 ? mix(s.x, s.y, y) : y < 2.0 ? mix(s.y, s.z, y - 1.0) : mix(s.z, s.w, y - 2.0); }
float lumaAt(vec2 u) {
    float y = clamp((1.0 - u.y) * 4.0 - 0.5, 0.0, 3.0);
    return mix(mix(up(uLumaL, y), up(uLumaR, y), u.x), uTop.x, smoothstep(0.35, 0.1, u.y) * smoothstep(0.5, 0.2, abs(u.x - 0.5)));
}
void main() {
    float a = clamp(vLine.x / vLine.z, 0.0, 1.0);
    // a long tail, widest at three quarters, a pointed head
    float w = vLine.w * vFree * (a < 0.74 ? pow(a / 0.74, 0.9) : 1.0 - pow((a - 0.74) / 0.26, 1.8));
    float m = 0.97 * clamp(w - abs(vLine.y) + 0.5, 0.0, 1.0) * clamp(2.0 * w, 0.0, 1.0);
    // (behind the piece coming in)
    m *= smoothstep(0.02, 0.2, length(max(max(uPiece.xy - vP, vP - uPiece.zw), 0.0)) / uCell);
    if (m <= 0.0) discard;
    // the picture in its negative: the blending (1 - what is there) x rgb + what is there x (1 - a) turns it over as much as
    // rgb = a says; one of the two held back pushes it paler or deeper, where it is a grey its negative does not change
    float grey = lumaAt(vP / uRes), push = uTop.y * (1.0 - smoothstep(0.1, 0.34, abs(grey - 0.5)));
    vec2 to = vec2(1.0 - 0.6 * max(-push, 0.0), 1.0 - 0.6 * max(push, 0.0));
    // coming in: half there, no half negative (a grey) but a paler, or a deeper, shade of the scenery's own color
    float in_ = smoothstep(0.0, 0.5, length(max(1.0 - min(vP, uRes - vP) / uRim, 0.0)));
    float dir = mix(uTop.y, clamp((0.5 - grey) * 8.0, -1.0, 1.0), smoothstep(0.06, 0.2, abs(grey - 0.5)));
    to = mix(0.7 * in_ * vec2(max(dir, 0.0), max(-dir, 0.0)), to, smoothstep(0.35, 1.0, in_));
    frag = vec4(vec3(m * to.x), m * to.y);
}
)";

constexpr int VERT = 7, STEPS = 32; // a vertex's floats; the pieces of a line at most
constexpr size_t MOST = 1500 * 6;   // the vertices at most

float draw01(int i, int64_t n, int k) { // (the same lane and line, the same draw)
    uint32_t h = (uint32_t)i * 374761393u + (uint32_t)(n & 0xffffffff) * 668265263u + (uint32_t)k * 2246822519u + 1013904223u;
    h = (h ^ (h >> 15)) * 2246822519u;
    h = (h ^ (h >> 13)) * 3266489917u;
    return (float)((h ^ (h >> 16)) & 0xffffff) / 16777216.f;
}

float away(const vec2& p, const vec4& b) { // from a box
    const float x = std::max({b.x - p.x, p.x - b.z, 0.f}), y = std::max({b.y - p.y, p.y - b.w, 0.f});
    return std::sqrt(x * x + y * y);
}

// How far into the border a place is: 0 at its inner limit, 1 at the edge of the screen; the corners rounded.
float rim(const dropedge::Place& p, const vec2& deep, const vec2& at) {
    return std::hypot(std::max(1.f - std::min(at.x, p.w - at.x) / deep.x, 0.f), std::max(1.f - std::min(at.y, p.h - at.y) / deep.y, 0.f));
}

} // namespace

namespace dropedge {

State at(const Analysis& an, double t) {
    State s;
    s.beatSec = 60.f / std::clamp(an.fp.bpm, 40.f, 220.f);
    const auto wholeBeats = [&](double room) { // about 4.5 s of whole beats: 16, 8 or 4, fewer where there is less room
        int best = 8;
        float far = 1e9f;
        for (int n : {4, 8, 16}) {
            const float d = std::fabs(std::log(n * s.beatSec / 4.5f));
            if (d < far) { far = d; best = n; }
        }
        while (best > 2 && best * s.beatSec > room) best /= 2;
        return (float)best;
    };
    double before = -1e9; // the end of the drop before
    for (size_t i = 0; i < an.segments.size(); i++) {
        if (an.segments[i].kind != SEG_DROP) continue;
        const double start = an.segments[i].start;
        double end = an.segments[i].end;
        for (size_t j = i + 1; j < an.segments.size() && an.segments[j].start < end + 4.0 * s.beatSec; j++)
            if (an.segments[j].kind == SEG_DROP) {
                end = an.segments[j].end;
                i = j;
            }
        if (end - start < 2.0 * DROP_OUT_LEAD) continue;
        s.span = wholeBeats(start - before) * s.beatSec;
        before = end;
        if (t >= end) continue;
        if (t < start - s.span) break;
        const double b0 = an.beatPosition(start), b = an.beatPosition(t);
        s.on = true;
        s.tau = (float)(t - start);
        s.beat = (float)(b - b0);
        s.left = (float)(an.beatPosition(end) - b);
        s.out = wholeBeats((end - start) / 3.0);
        break;
    }
    return s;
}

Edge::Look Edge::look(const State& s) {
    if (!s.on) return {};
    if (s.tau < 0.f) return {saturate(1.f + s.tau / s.span), saturate((s.tau + s.span) / 0.5f)};
    return {1.f, lerpf(1.f, 0.3f, saturate(1.f - s.left / s.out)) * smoothstepf(0.f, 1.f, s.left)}; // (going, at the end)
}

void Edge::init() {
    prog_ = ugl::program(VS, FS, "drop edge");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(MOST * VERT * sizeof(float)), nullptr, GL_DYNAMIC_DRAW);
    const int size[3] = {2, 4, 1}, at[3] = {0, 2, 6};
    for (int i = 0; i < 3; i++) {
        glEnableVertexAttribArray((GLuint)i);
        glVertexAttribPointer((GLuint)i, size[i], GL_FLOAT, GL_FALSE, VERT * sizeof(float), (void*)(at[i] * sizeof(float)));
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    v_.reserve(MOST * VERT);
    if (!prog_) return;
    // drawn once with the states of play, nothing to see: no driver builds it later
    Place p;
    p.w = p.h = 64;
    for (int i = 0; i < 6; i++) {
        const float f[VERT] = {i % 2 ? 40.f : 20.f, i > 1 ? 40.f : 20.f, 5.f, 0.f, 10.f, 0.f, 0.f};
        v_.insert(v_.end(), f, f + VERT);
    }
    submit(p, {8.f, 8.f});
}

bool Edge::step(float dt, bool playing) {
    if (!prog_) return false;
    dt_ = dt;
    // what it should be now, straight from the song's clock; where that jumps (a jump in the song, a game over, a drop's
    // middle entered), what shows glides there
    const State& s = want_;
    const Look goal = playing ? look(s) : Look{};
    const float now[2] = {goal.near, goal.light};
    bool jumped = false;
    for (int i = 0; i < 2; i++) jumped |= std::fabs(now[i] - goal_[i]) > 0.2f;
    float shown[2];
    for (int i = 0; i < 2; i++) {
        if (jumped) off_[i] += goal_[i] - now[i];
        goal_[i] = now[i];
        off_[i] = approach(off_[i], 0.f, 6.f, dt);
        if (std::fabs(off_[i]) < 0.002f) off_[i] = 0.f;
        shown[i] = saturate(now[i] + off_[i]);
    }
    now_ = {shown[0], shown[1]};

    // The beats: up in the last 60 ms before each, down softly to the next one. In the approach every one, harder and harder;
    // from the hit on every second one (the kick, not the snare that answers it; every one in a very slow song), a bar's
    // first the strongest.
    float pulse = 0.f;
    if (s.on) {
        const float every = s.tau >= 0.f && s.beatSec < 0.75f ? 2.f : 1.f, len = every * s.beatSec;
        const float n = std::floor(s.beat / every), since = (s.beat / every - n) * len, to = len - since;
        const auto peak = [&](float k) {
            if (k >= 0.f) return std::fmod(k * every, 4.f) < 0.5f ? 1.f : 0.9f;
            return lerpf(0.4f, 1.f, saturate(1.f + k * s.beatSec / s.span));
        };
        const float fall = (s.tau < 0.f ? 0.3f : 0.36f) * len, rest = std::exp(-len / fall);
        pulse = std::max(peak(n) * (std::exp(-since / fall) - rest) / (1.f - rest), peak(n + 1.f) * smoothstepf(0.06f, 0.f, to));
    }
    // (never at once, where the song jumps)
    pulse_ = std::clamp(pulse, pulse_ - 9.f * dt, pulse_ + 28.f * dt);
    const bool shows = now_.light > 0.003f;
    if (!shows) fresh_ = true;
    return shows;
}

// A line, from its tail to its head (parts of the way `d` from the middle to the edge), `half` its width wide, in pixels.
void Edge::line(const Place& p, const vec2& deep, const vec2& d, float tail, float head, float half) {
    // (they run outwards: one whose head is not in the border yet is not there)
    const vec2 mid = {0.5f * p.w, 0.5f * p.h};
    if (half < 0.15f || head <= tail || rim(p, deep, vec2{mid.x + d.x * head, mid.y + d.y * head}) <= 0.f) return;
    const float c = p.cell;
    const int n = std::clamp((int)std::ceil((head - tail) * std::hypot(d.x, d.y) / (0.85f * c)), 1, STEPS);
    if (v_.size() + (size_t)(n * 6 * VERT) > MOST * VERT) return;
    vec2 at[STEPS + 1];
    float free[STEPS + 1], along[STEPS + 1];
    for (int i = 0; i <= n; i++) {
        const float r = lerpf(tail, head, (float)i / n);
        at[i] = vec2{mid.x + d.x * r, mid.y + d.y * r};
        along[i] = i ? along[i - 1] + std::hypot(at[i].x - at[i - 1].x, at[i].y - at[i - 1].y) : 0.f;
        free[i] = 1e9f;
        for (const vec4& k : p.keep)
            if (k.z > k.x) free[i] = std::min(free[i], away(at[i], k));
        free[i] = smoothstepf(0.3f, 1.5f, (free[i] - half) / c) * smoothstepf(0.f, 0.3f, rim(p, deep, at[i]));
    }
    const float b = half * 1.5f + 1.5f;
    const float l = std::hypot(d.x, d.y);
    const vec2 side = {-d.y / l * b, d.x / l * b};
    const float all = std::max(along[n], 1.f);
    for (int i = 0; i < n; i++) {
        if (free[i] <= 0.f && free[i + 1] <= 0.f) continue;
        for (int k : {0, 1, 2, 1, 2, 3}) {
            const int j = i + k / 2;
            const float s = k % 2 ? 1.f : -1.f;
            const float f[VERT] = {at[j].x + side.x * s, at[j].y + side.y * s, along[j], b * s, all, half, free[j]};
            v_.insert(v_.end(), f, f + VERT);
        }
    }
}

void Edge::draw(const Place& p, float amount) {
    if (!prog_ || amount <= 0.f) return;
    const bool fresh = fresh_;
    const float dt = dt_;
    fresh_ = false;
    // the picture there, followed over a third of a second; one frame round the screen: its mid-greys all go one way
    float mean = 0.f;
    for (int i = 0; i < 9; i++) {
        luma_[i] = fresh ? p.luma[i] : approach(luma_[i], p.luma[i], 5.f, dt);
        mean += luma_[i] / 9.f;
    }
    if (fresh || std::fabs(mean - 0.5f) > 0.05f) side_ = mean < 0.5f ? 1.f : -1.f;
    way_ = fresh ? side_ : approach(way_, side_, 6.f, dt);

    const float near = now_.near, light = now_.light;
    const float c = p.cell, W = (float)p.w / c, H = (float)p.h / c; // (in cells)
    const float speed = lerpf(0.28f, 1.f, near * near) * lerpf(0.12f, 1.f, light) * (1.f + pulse_ * near);
    const float stretch = lerpf(0.4f, 1.f, near) * lerpf(0.35f, 1.f, light) * (1.f + 0.4f * pulse_ * near);
    const float crowd = 1.15f * lerpf(0.32f, 1.f, near * near) * light; // (the share of the lines that are there)
    flow_ += dt * speed;
    // (as deep at the sides as on a wide screen, in proportion to a smaller one; the top and the bottom, nearer the well, less)
    const float small = std::min(W, H) / 24.f * c;
    const vec2 deep = {BORDER * 16.f * small, BORDER * 12.f * small};
    // (seen whole in the border, not as spikes of the edge)
    const float brief = 0.52f + 1.65f * (BORDER - 0.16f);

    v_.clear();
    // the lanes, in groups: a wide one, near and fast, finer ones by it, farther and slower, then a gap
    static const struct { float at, depth, half; } GROUP[] = {{0.f, 1.f, 0.29f}, {0.18f, 0.15f, 0.06f}, {0.42f, 0.65f, 0.16f}, {0.56f, 0.05f, 0.05f}, {0.78f, 0.35f, 0.08f}};
    const int groups = std::clamp((int)std::lround(2.f * (W + H) / 8.f), 10, 20);
    for (int g = 0; g < groups; g++)
        for (int j = 0; j < 5; j++) {
            const int seed = 1000 + g * 5 + j;
            // where it leaves the screen (evenly along its edge, not round the well: a wide screen's sides are not bare)
            float u = std::fmod((g + GROUP[j].at + 0.1f * (draw01(seed, 0, 9) - 0.5f)) / groups + 0.013f, 1.f) * 2.f * (W + H);
            vec2 e;
            if (u < W) e = {u, 0.f};
            else if ((u -= W) < H) e = {W, u};
            else if ((u -= H) < W) e = {W - u, H};
            else e = {0.f, H - (u - W)};
            const vec2 d = {(e.x - 0.5f * W) * c, (e.y - 0.5f * H) * c};
            const float far = std::hypot(d.x, d.y) / c, base = lerpf(0.24f, 0.44f, GROUP[j].depth);
            // its lines, one after the other, in the logarithm of the distance, as the perspective has it: 1.2 at the edge
            const float apart = base * 1.8f * brief, slack = base * 0.35f * brief, longest = base * 1.5f;
            const double run = flow_ * 2.3f * lerpf(0.55f, 1.f, GROUP[j].depth) + 97.0 * draw01(seed, 0, 7);
            for (int64_t i = (int64_t)std::floor((run - 1.2f - longest - slack) / apart); (double)i * apart < run; i++) {
                const float head = (float)(run - (double)i * apart) - slack * draw01(seed, i, 0);
                const float there = smoothstepf(0.f, 0.15f, crowd - draw01(seed, i, 1));
                if (head <= 0.f || head >= 1.2f + longest || there <= 0.f) continue;
                const float len = base * lerpf(0.7f, 1.f, draw01(seed, i, 2)) * stretch * brief, a = std::exp(head - len - 1.2f), b = std::exp(head - 1.2f);
                // (wider as they come; slow ones, short, stay slender)
                const float half = std::min(GROUP[j].half, 0.05f * (b - a) * far) * smoothstepf(0.5f, 0.75f, b) * std::min(b, 1.2f);
                line(p, deep, d, a, b, half * c * amount * there * lerpf(0.7f, 1.15f, draw01(seed, i, 3)));
            }
        }
    submit(p, deep);
}

void Edge::submit(const Place& p, const vec2& deep) {
    if (v_.empty()) return;
    glViewport(0, 0, p.w, p.h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the frame's own alpha as it is)
    glUseProgram(prog_);
    ugl::set2f(prog_, "uRes", (float)p.w, (float)p.h);
    ugl::set1f(prog_, "uCell", p.cell);
    ugl::set2f(prog_, "uRim", deep.x, deep.y);
    ugl::set4f(prog_, "uPiece", p.piece.x, p.piece.y, p.piece.z, p.piece.w);
    glUniform4fv(ugl::U(prog_, "uLumaL"), 1, luma_);
    glUniform4fv(ugl::U(prog_, "uLumaR"), 1, luma_ + 4);
    ugl::set2f(prog_, "uTop", luma_[8], way_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(MOST * VERT * sizeof(float)), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(v_.size() * sizeof(float)), v_.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v_.size() / VERT));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_BLEND);
}

} // namespace dropedge
