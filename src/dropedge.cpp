#include "dropedge.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "ugl.hpp"

namespace {

// How much of it there is: a streak's lane every so many cells along the border (fewer: rarer), how deep the border is at the
// sides and at the top and the bottom (cells; its inner half fades out), how strong the streaks are.
constexpr float APART = 0.62f, DEEP = 7.2f, DEEP_TOP = 5.6f, STRENGTH = 1.f;

constexpr int STEPS = 9, FLOATS = 8; // the pieces of a streak; what is told of each
constexpr int MOST = 420, KEEP = 32; // the streaks at most, the boxes they keep clear of

const char* VS = R"(#version 330 core
layout(location = 0) in vec2 aAt;     // along it (0 .. 1), on which side of it (-1, 1)
layout(location = 1) in vec4 aWay;    // from where, which way (pixels, top-left origin; a unit)
layout(location = 2) in vec4 aStreak; // how it bends, its length, how soft it is (pixels), its strength
uniform vec2 uRes;
uniform float uCell;
uniform vec2 uDeep;      // the border's depth, in pixels: at the sides, at the top and the bottom
uniform vec4 uKeep[32];  // what they keep clear of (x0, y0, x1, y1): the well, the HUD's columns, its lines
uniform int uKept;
uniform vec3 uScene[36]; // the scenery's colors, nine by four from the top left, to the very edges
out vec2 vP;
out vec4 vStreak;
out vec3 vScene;
void main() {
    float u = aAt.x, len = aStreak.y, slope = aStreak.x * 4.0 * (1.0 - 2.0 * u) / len, half_ = 3.2 * aStreak.z + 1.0;
    vec2 n = vec2(-aWay.w, aWay.z), at = aWay.xy + aWay.zw * u * len + n * aStreak.x * 4.0 * u * (1.0 - u);
    // the border alone, its inner limit soft; clear of the well, the HUD's columns and its lines
    float k = smoothstep(0.0, 0.62, length(max(1.0 - min(at, uRes - at) / uDeep, 0.0)));
    for (int i = 0; i < uKept; i++) {
        float away = length(max(max(uKeep[i].xy - at, at - uKeep[i].zw), 0.0));
        k = min(k, smoothstep(0.05, i < 3 ? 1.5 : 0.8, (away - aStreak.z) / uCell));
    }
    vP = at + (n - aWay.zw * slope) / sqrt(1.0 + slope * slope) * half_ * aAt.y;
    vStreak = vec4(u, half_ * aAt.y, aStreak.z, k * aStreak.w);
    vec2 g = clamp(at / uRes, 0.0, 0.9999) * vec2(8.0, 3.0), f = fract(g);
    int c = int(g.y) * 9 + int(g.x);
    vScene = mix(mix(uScene[c], uScene[c + 1], f.x), mix(uScene[c + 9], uScene[c + 10], f.x), f.y);
    gl_Position = vec4(vP.x / uRes.x * 2.0 - 1.0, 1.0 - vP.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
const char* FS = R"(#version 330 core
in vec2 vP;
in vec4 vStreak; // along it, across it and how soft it is (pixels), its strength
in vec3 vScene;
out vec4 frag;
uniform vec4 uPiece; // the falling piece over the well
uniform float uCell;
void main() {
    // a soft body, a finer light within it, a faint glow round it; its ends long faded, as wide as the rest
    float y = vStreak.y / max(vStreak.z, 0.5), a = vStreak.x;
    float body = 0.69 * exp(-y * y) + 0.21 * exp(-y * y * 6.0) + 0.1 * exp(-y * y * 0.3);
    body *= smoothstep(0.0, 0.5, a) * smoothstep(1.0, 0.6, a) * (1.0 - smoothstep(2.6, 3.2, abs(y)));
    float m = vStreak.w * body;
    m *= smoothstep(0.02, 0.5, length(max(max(uPiece.xy - vP, vP - uPiece.zw), 0.0)) / uCell); // (behind the piece coming in)
    if (m <= 0.0005) discard;
    float day = dot(vScene, vec3(0.299, 0.587, 0.114));
    m = min(m * mix(1.0, 1.45, smoothstep(0.25, 0.55, day)), 0.96); // (a pale light shows less by day)
    // a pale light tinted by the scenery; where that is near white, a richer shade of it
    float hi = max(max(vScene.r, vScene.g), max(vScene.b, 0.06));
    vec3 pale = mix(vec3(1.0), vScene / hi, 0.22) * mix(0.86, 1.0, smoothstep(0.05, 0.4, day));
    vec3 deep = hi * pow(vScene / hi, vec3(2.6)) * vec3(0.58, 0.63, 0.73);
    vec3 c = mix(pale, deep, smoothstep(0.76, 0.81, min(vScene.r, min(vScene.g, vScene.b))));
    float n = (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0; // (no banding)
    frag = vec4(max(c * m + n * smoothstep(0.0, 0.02, m), 0.0), m);
}
)";

float draw01(int i, int n, int k) { // (the same lane, the same streak, the same draw)
    uint32_t h = (uint32_t)i * 374761393u + (uint32_t)n * 668265263u + (uint32_t)k * 2246822519u + 1013904223u;
    h = (h ^ (h >> 15)) * 2246822519u;
    h = (h ^ (h >> 13)) * 3266489917u;
    return (float)((h ^ (h >> 16)) & 0xffffff) / 16777216.f;
}

} // namespace

namespace dropedge {

State at(const Analysis& an, double t) {
    State s;
    const float beatSec = 60.f / std::clamp(an.fp.bpm, 40.f, 220.f);
    const auto wholeBeats = [&](double room) { // about 4.5 s of whole beats: 16, 8 or 4, fewer where there is less room
        int best = 8;
        float far = 1e9f;
        for (int n : {4, 8, 16}) {
            const float d = std::fabs(std::log(n * beatSec / 4.5f));
            if (d < far) { far = d; best = n; }
        }
        while (best > 2 && best * beatSec > room) best /= 2;
        return (float)best;
    };
    double before = -1e9; // the end of the drop before
    for (size_t i = 0; i < an.segments.size(); i++) {
        if (an.segments[i].kind != SEG_DROP) continue;
        const double start = an.segments[i].start;
        double end = an.segments[i].end;
        for (size_t j = i + 1; j < an.segments.size() && an.segments[j].start < end + 4.0 * beatSec; j++)
            if (an.segments[j].kind == SEG_DROP) {
                end = an.segments[j].end;
                i = j;
            }
        if (end - start < 2.0 * DROP_OUT_LEAD) continue;
        s.span = wholeBeats(start - before) * beatSec;
        before = end;
        if (t >= end) continue;
        if (t < start - s.span) break;
        s.on = true;
        s.tau = (float)(t - start);
        s.left = (float)(an.beatPosition(end) - an.beatPosition(t));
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
    float strip[(STEPS + 1) * 4];
    for (int i = 0; i <= STEPS; i++)
        for (int s = 0; s < 2; s++) {
            strip[i * 4 + s * 2] = (float)i / STEPS;
            strip[i * 4 + s * 2 + 1] = s ? 1.f : -1.f;
        }
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &strip_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, strip_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(strip), strip, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(MOST * FLOATS * sizeof(float)), nullptr, GL_DYNAMIC_DRAW);
    for (int i = 0; i < 2; i++) {
        glEnableVertexAttribArray((GLuint)(1 + i));
        glVertexAttribPointer((GLuint)(1 + i), 4, GL_FLOAT, GL_FALSE, FLOATS * sizeof(float), (void*)(i * 4 * sizeof(float)));
        glVertexAttribDivisor((GLuint)(1 + i), 1);
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    v_.reserve(MOST * FLOATS);
    if (!prog_) return;
    // drawn once with the states of play, nothing to see: no driver builds it later
    Place p;
    p.w = p.h = 64;
    v_.assign({32.f, 32.f, 1.f, 0.f, 0.f, 16.f, 2.f, 0.f});
    submit(p);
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
    const bool shows = now_.light > 0.003f;
    if (!shows) fresh_ = true;
    return shows;
}

void Edge::draw(const Place& p, float amount) {
    if (!prog_ || amount <= 0.f) return;
    const bool fresh = fresh_;
    const float dt = dt_;
    fresh_ = false;
    for (int i = 0; i < COLORS; i++) // (followed over a third of a second)
        for (float vec3::*k : {&vec3::x, &vec3::y, &vec3::z}) color_[i].*k = fresh ? p.color[i].*k : approach(color_[i].*k, p.color[i].*k, 3.f, dt);

    const float near = now_.near, light = now_.light;
    const float c = p.cell, W = (float)p.w / c, H = (float)p.h / c, round = 2.f * (W + H); // (in cells)
    const float grown = lerpf(0.62f, 1.f, near), all = amount * smoothstepf(0.f, 0.9f, light) * STRENGTH;
    time_ += dt * lerpf(0.8f, 1.f, near) * lerpf(0.55f, 1.f, light);

    v_.clear();
    // The lanes, evenly along the border: in each, one streak after the other, each a little elsewhere in it. First the near
    // ones, out of focus, then the fine ones.
    for (const bool blurred : {true, false}) {
        const int count = std::max((int)std::lround(round / (blurred ? 5.5f * APART : APART)), 8);
        const float life = blurred ? 3.f : 3.8f; // (s)
        for (int i = 0; i < count; i++) {
            const int lane = blurred ? 1000 + i : i;
            // (spread over the time as they are along the border: never many neighbours going at once)
            const double t = time_ / life + (double)i * 0.6180339887 + (blurred ? 0.37 : 0.0);
            const int n = (int)std::floor(t);
            const float a = (float)(t - n), shown = smoothstepf(0.f, 0.34f, a) * smoothstepf(1.f, 0.6f, a);
            // in the approach, more and more, every part of the border alike
            float order = 0.f, f = 0.5f;
            for (int b = i; b; b >>= 1, f *= 0.5f) order += f * (float)(b & 1);
            const float k = shown * smoothstepf(order * 0.85f - 0.1f, order * 0.85f + 0.15f, near + 0.04f) * all;
            if (k <= 0.003f || v_.size() >= (size_t)(MOST * FLOATS)) continue;
            // where it leaves the screen, and which way: out from the middle
            float u = std::fmod(((float)i + 0.5f + 0.7f * (draw01(lane, n, 0) - 0.5f)) / (float)count * round, round);
            vec2 e;
            if (u < W) e = {u, 0.f};
            else if ((u -= W) < H) e = {W, u};
            else if ((u -= H) < W) e = {W - u, H};
            else e = {0.f, H - (u - W)};
            vec2 d = {e.x - 0.5f * W, e.y - 0.5f * H};
            const float l = std::hypot(d.x, d.y);
            d = {d.x / l, d.y / l};
            // its length, where its head is (from the edge) as it glides, how soft and how strong it is
            const float len = (blurred ? lerpf(6.f, 10.f, draw01(lane, n, 1)) : lerpf(6.f, 11.f, draw01(lane, n, 1))) * grown;
            const float head = blurred ? lerpf(0.f, 2.f, draw01(lane, n, 3)) + 3.6f * a : lerpf(-1.6f, 1.8f, draw01(lane, n, 3)) + 2.4f * a;
            const float r = draw01(lane, n, 2), soft = blurred ? lerpf(0.3f, 0.5f, r) : lerpf(0.045f, 0.085f, r * r);
            const float strong = blurred ? 0.3f : lerpf(0.4f, 0.95f, draw01(lane, n, 5)), from = head - len;
            for (float x : {(e.x + d.x * from) * c, (e.y + d.y * from) * c, d.x, d.y, 0.4f * (draw01(lane, n, 4) - 0.5f) * c, len * c, std::max(soft * c, 1.1f), k * strong}) v_.push_back(x);
        }
    }
    submit(p);
}

void Edge::submit(const Place& p) {
    if (v_.empty()) return;
    const float c = p.cell, small = (float)std::min(p.w, p.h) / 24.f;
    float keep[KEEP * 4];
    int kept = 0;
    for (const vec4& k : p.keep)
        if (kept < KEEP && k.z > k.x) {
            const float box[4] = {k.x, k.y, k.z, k.w};
            std::copy(box, box + 4, keep + 4 * kept++);
        }
    glViewport(0, 0, p.w, p.h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the frame's own alpha as it is)
    glUseProgram(prog_);
    ugl::set2f(prog_, "uRes", (float)p.w, (float)p.h);
    ugl::set1f(prog_, "uCell", c);
    ugl::set2f(prog_, "uDeep", DEEP * small, DEEP_TOP * small);
    if (kept) glUniform4fv(ugl::U(prog_, "uKeep"), kept, keep);
    ugl::set1i(prog_, "uKept", kept);
    glUniform3fv(ugl::U(prog_, "uScene"), COLORS, &color_[0].x);
    ugl::set4f(prog_, "uPiece", p.piece.x, p.piece.y, p.piece.z, p.piece.w);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(MOST * FLOATS * sizeof(float)), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(v_.size() * sizeof(float)), v_.data());
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, (STEPS + 1) * 2, (GLsizei)(v_.size() / FLOATS));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_BLEND);
}

} // namespace dropedge
