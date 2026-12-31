#include "droprings.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "layout.hpp"
#include "ugl.hpp"

namespace {

const char* VS = R"(#version 330 core
layout(location = 0) in vec2 aPos; // board space
uniform mat3 uPlane;
out vec2 vP;
void main() {
    vP = aPos;
    vec3 q = uPlane * vec3(aPos, 1.0);
    gl_Position = vec4(q.xy, 0.0, q.z);
}
)";
const char* FS = R"(#version 330 core
in vec2 vP;
out vec4 frag;
uniform vec4 uEdge;     // the well's outer edge: half its width, its top, its corners' radius, the storeys over it
uniform float uFoot;
uniform vec4 uBand[10]; // the bands: from, to, how much is seen, their color (-1: the frame's, across it)
uniform int uCount;
uniform vec3 uFrame, uRing;
uniform float uMost;    // two of them over one another are no less seen through
uniform vec2 uPiece[4]; // the falling piece, in front
uniform vec4 uOver[2];  // the stack's two rows over the well's top, in front too: their blocks, a bit a column; how high
uniform float uLid;     // a block's top, seen over it
uniform float uAlpha;
float box(vec2 p, vec2 lo, vec2 hi, float r) {
    vec2 q = abs(p - 0.5 * (lo + hi)) - 0.5 * (hi - lo) + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
void main() {
    float d = box(vP, vec2(-uEdge.x, uFoot), uEdge.xy, max(uEdge.z, 0.02));
    for (float n = 1.0; n <= uEdge.w; n += 1.0) d = min(d, box(vP, vec2(n - uEdge.x, uEdge.y - 1.0), uEdge.xy + vec2(-n, n), 0.02));
    float px = max(length(fwidth(vP)) * 0.7071, 1e-4), a = 0.0, t = 0.0;
    if (d < -px) discard;
    for (int i = 0; i < uCount; i++) {
        vec4 b = uBand[i];
        float k = b.z * clamp(0.5 + (d - b.x) / px, 0.0, 1.0) * clamp(0.5 + (b.y - d) / px, 0.0, 1.0);
        a += k;
        t += k * (b.w < 0.0 ? 0.8 * clamp((d - b.x) / max(b.y - b.x, px), 0.0, 1.0) : b.w);
    }
    if (a < 0.003) discard;
    t /= a;
    a = min(a, uMost);
    // (a roof up to the screen's top: it fades there, not cut)
    if (uEdge.w > 0.0) a *= 1.0 - smoothstep(10.6, 11.9, vP.y);
    if (vP.y > 9.5) {
        for (int i = 0; i < 4; i++) a *= smoothstep(0.0, px, box(vP, uPiece[i] - 0.5, uPiece[i] + vec2(0.5, 0.5 + uLid), 0.0));
        for (int i = 0; i < 2; i++) {
            int c = int(floor(vP.x + 5.0));
            float y = vP.y - uOver[i].y;
            if (c >= 0 && c < 10 && y > 0.0 && y < 1.0 + uLid && ((int(uOver[i].x) >> c) & 1) != 0) a = 0.0;
        }
    }
    frag = vec4(mix(uFrame, uRing, clamp(t, 0.0, 1.0)), a * uAlpha);
}
)";

// How thick the frame gets, a ring, how far off one starts (cells); how much of a ring and of the frame is seen, before a
// world's own share (Look::seen); a ring the frame gives off, and its swell on that beat.
constexpr float FRAME = 0.4f, RING = 0.2f, REACH = 1.9f, RING_SEEN = 0.75f, FRAME_SEEN = 0.94f, OUT_SEEN = 0.72f, SWELL = 0.1f;
constexpr float OUT_SECONDS = 0.8f; // how long one goes out at most
constexpr float LEAST = 0.345f;     // seconds between two rings: never more than three in one
constexpr int VERTS = 24;

struct Known { const char* world; DropRings::Look look; };
// Its own colors, a world's ("WORLD") or one of its variants' ("WORLD:VARIANT", looked for first).
const Known LOOKS[] = {
#include "droprings.inc"
};

// The rings come on the beat, or on a share or a multiple of it: the finest step that keeps to LEAST.
float stepOf(float beatSec) {
    float step = 1.f;
    while (step * beatSec < LEAST) step *= 2.f;
    while (step * beatSec * 0.5f >= LEAST) step *= 0.5f;
    return step;
}

} // namespace

DropRings::Look DropRings::look(const char* world, const char* variant, const vec3& ink, const vec3& accent) {
    const size_t n = std::strlen(world);
    const Known* all = nullptr;
    for (const Known& k : LOOKS) {
        if (std::strncmp(k.world, world, n) != 0) continue;
        if (k.world[n] == ':' && std::strcmp(k.world + n + 1, variant) == 0) return k.look;
        if (k.world[n] == 0) all = &k;
    }
    if (all) return all->look;
    return {lerp(ink, accent, 0.45f), accent};
}

DropRings::Look DropRings::mix(const Look& a, const Look& b, float t) {
    const auto of = [](const vec3& drop, const vec3& before, bool own) { return own ? drop : before; };
    const bool x = a.dropFrame.x >= 0.f, y = b.dropFrame.x >= 0.f;
    Look l{lerp(a.frame, b.frame, t), lerp(a.ring, b.ring, t), lerpf(a.seen, b.seen, t), lerpf(a.out, b.out, t)};
    if (x || y) {
        l.dropFrame = lerp(of(a.dropFrame, a.frame, x), of(b.dropFrame, b.frame, y), t);
        l.dropRing = lerp(of(a.dropRing, a.ring, x), of(b.dropRing, b.ring, y), t);
    }
    return l;
}

void DropRings::init() {
    prog_ = ugl::program(VS, FS, "drop rings");
    if (!prog_) return;
    const auto at = [&](const char* n) { return ugl::U(prog_, n); };
    u_ = {at("uPlane"), at("uEdge"), at("uFoot"), at("uBand"), at("uCount"), at("uFrame"), at("uRing"), at("uMost"), at("uPiece"), at("uOver"), at("uLid"), at("uAlpha")};
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, VERTS * 2 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    // drawn once with the states of play, transparent: no driver builds it later
    n_ = 1;
    b_[0] = {0.f, 1.f, 1.f, 0.f};
    draw(64, 64, Game(), [](const vec3& p) { return vec2{32.f + p.x, 32.f - p.y}; }, {}, {}, {}, 1e-6f);
    n_ = 0;
}

// =====================================================================================================
// The course
// =====================================================================================================

void DropRings::step(float dt, bool playing) {
    if (!prog_) return;
    if (!enabled_) { s_.on = leaving_ = false; amp_ = width_ = 0.f; n_ = 0; return; } // (put on again: it fades in)
    play_ = std::clamp(play_ + (playing ? dt / 0.3f : -dt / 0.25f), 0.f, 1.f);
    // where the song jumps it leaves where it is, then comes in where it should be
    const dropglow::State& now = want_;
    const bool jumped = now.on && s_.on && (now.tau < s_.tau - 0.05f || now.tau > s_.tau + dt + 0.25f);
    if (now.on && !jumped && !leaving_) {
        s_ = now;
        amp_ = std::min(1.f, amp_ + dt / 0.3f);
    } else if (s_.on) {
        leaving_ = true;
        amp_ = s_.left <= 0.05f ? 0.f : amp_ - dt / 0.25f;
        s_.tau += dt;
        s_.beat += dt / s_.beatSec;
        s_.left -= dt / s_.beatSec;
        if (amp_ <= 0.f) { s_.on = leaving_ = false; amp_ = 0.f; }
    }
    n_ = 0;
    width_ = 0.f;
    if (!s_.on || amp_ * play_ <= 0.f || s_.left <= 0.f) return;
    if (s_.tau < 0.f) before();
    else after();
}

void DropRings::put(float in, float out, float alpha, float tint) {
    if (n_ < BANDS && alpha * amp_ * play_ > 0.004f && out - in > 0.001f) b_[n_++] = {in, out, alpha * amp_ * play_, tint};
}

// The rings' arrivals back from the hit: the last ones a step apart, the others two. Each comes in the time since the one
// before it and half again, faster and faster.
void DropRings::before() {
    const float step = stepOf(s_.beatSec), all = std::max(1.f, std::round(s_.span / s_.beatSec)), left = -s_.beat;
    float at[6];
    int rings = 0;
    for (const float k : {7.f, 5.f, 3.f, 2.f, 1.f, 0.f}) // (beats before the hit, the first ring's first)
        if (k == 0.f || k * step <= all - step + 1e-3f) at[rings++] = k * step;
    const float share = most_ / rings, reach = std::max(room_ - RING, 0.3f);
    float w = 0.f;
    for (int i = 0; i < rings; i++) {
        const float since = (at[i] - left) * s_.beatSec, before = i ? at[i - 1] - at[i] : all - at[i], way = (i ? 1.5f * before : before) * s_.beatSec;
        if (since >= 0.f) {
            w += share + std::max(RING - share, 0.f) * std::exp(-since / 0.09f); // (all of the ring first, then what it leaves)
            continue;
        }
        const float u = 1.f + since / way;
        if (u <= 0.f) continue;
        const float d = w + std::max(reach - w, 0.1f) * (1.f - u * std::sqrt(u));
        put(d, d + RING, lerpf(RING_SEEN, FRAME_SEEN, u * u * u) * smoothstepf(0.f, 0.3f, u), saturate(d / 1.2f));
    }
    width_ = w * amp_;
    put(0.f, width_, FRAME_SEEN * smoothstepf(0.f, 0.04f, width_), -1.f);
}

void DropRings::after() {
    const float step = stepOf(s_.beatSec);
    // over its last four steps (two in a short one) the frame thins back
    const int outs = s_.beat + s_.left >= 7.7f * step ? 4 : 2; // (not 8: a drop just that long would waver)
    float still = 1.f;
    for (int i = 0; i < outs; i++) {
        const float t = ((outs - i) * step - s_.left) * s_.beatSec;
        if (t > 0.f) still -= (1.f - std::exp(-t / 0.07f)) / outs;
    }
    // on each beat (every second one in a fast song) it swells and gives off a ring
    const float every = std::max(step, 1.f), len = every * s_.beatSec, q = s_.beat / every, since = (q - std::floor(q)) * len;
    const float fall = 0.3f * len, rest = std::exp(-len / fall);
    const float pulse = std::max((std::exp(-since / fall) - rest) / (1.f - rest), smoothstepf(0.06f, 0.f, len - since));
    const float swell = SWELL * pulse * (1.f - std::exp(-s_.tau / 0.25f)) * saturate(s_.left - outs * step);
    width_ = (most_ * still * (1.f + swell) + std::max(RING - most_ / 6.f, 0.f) * std::exp(-s_.tau / 0.12f)) * amp_ * smoothstepf(0.f, 0.1f, s_.left);
    put(0.f, width_, FRAME_SEEN * smoothstepf(0.f, 0.04f, width_), -1.f);
    const float weak = lerpf(0.35f, 1.f, saturate(s_.left / (outs * step + 1.f))) * smoothstepf(0.f, 0.3f, s_.left * s_.beatSec);
    const float life = std::min(OUT_SECONDS, 1.4f * len);
    for (float k = std::floor(q); k >= 0.f; k -= 1.f) {
        const float u = (q - k) * len / life;
        if (u >= 1.f) break;
        // (slower and slower, gone before the HUD's columns)
        const float out = width_ + std::max(room_ - width_, 0.1f) * (1.f - (1.f - u) * std::sqrt(1.f - u));
        put(std::max(width_, out - RING), out, OUT_SEEN * weak * (1.f - smoothstepf(0.25f, 1.f, u)), std::min(1.f, 0.4f + u) + 2.f); // (+ 2: the world's own share, Look::out)
    }
}

// =====================================================================================================
// The picture
// =====================================================================================================

void DropRings::draw(int w, int h, const Game& game, const std::function<vec2(const vec3&)>& project, const dropglow::WellEdge& e,
                     const DropWaves::Fit& fit, const Look& look, float alpha) {
    // where the HUD's columns begin (previews as big as the well's cells go further): no ring goes that far, the frame stays well clear of them (known for the next frame)
    const float X = 5.f + e.side, hud = layout::COL_X - layout::PANE_HW - (fit.big ? 0.45f : 0.f) - X;
    most_ = std::clamp(hud - 0.65f, 0.15f, FRAME);
    room_ = std::clamp(hud, 0.3f, REACH);
    if (!prog_ || !n_ || alpha <= 0.f) return;
    float m[9];
    if (!dropglow::plane(w, h, project, m)) return;
    float reach = 0.f, bands[BANDS * 4];
    for (int i = 0; i < n_; i++) {
        const bool out = b_[i].tint >= 2.f;
        const float k[4] = {b_[i].in, b_[i].out, b_[i].alpha * look.seen * (out ? look.out : 1.f), out ? b_[i].tint - 2.f : b_[i].tint};
        std::copy(k, k + 4, bands + i * 4);
        reach = std::max(reach, b_[i].out + 0.1f);
    }
    // the four sides of the well, its corners with the upright ones; a well with no top goes on up
    const float T = e.shaft ? 16.f : 10.f + e.top, F = -10.f - std::clamp(e.side, 0.05f, 0.45f), in = 0.1f + e.round, U = T + e.steps + reach;
    const float R[4][4] = {{-X - reach, F - reach, -X + in, U}, {X - in, F - reach, X + reach, U}, {-X + in, F - reach, X - in, F + in}, {-X + in, T - in, X - in, U}};
    float v[VERTS * 2], *o = v;
    const int quads = e.shaft ? 3 : 4;
    for (int i = 0; i < quads; i++) {
        const float *r = R[i], p[12] = {r[0], r[1], r[2], r[1], r[2], r[3], r[0], r[1], r[2], r[3], r[0], r[3]};
        o = std::copy(p, p + 12, o);
    }
    // what stands over the well's top: the falling piece, the stack's two rows there
    float piece[8], over[2][4] = {};
    for (float& p : piece) p = -1e3f;
    if (game.hasPiece()) {
        const Piece& p = game.piece();
        const float dx = fit.rows ? 0.f : game.pieceVisualX() - p.x, dy = fit.floors ? 0.f : game.pieceVisualY() - p.y;
        int c[4][2];
        game.pieceCells(p, c);
        for (int i = 0; i < 4; i++) {
            const vec3 q = layout::cellPos(c[i][0] + dx, c[i][1] + dy);
            piece[i * 2] = q.x;
            piece[i * 2 + 1] = q.y;
        }
    }
    for (int y = 0; y < Game::HIDDEN; y++) {
        int row = 0;
        for (int x = 0; x < Game::W; x++) row |= (game.cell(x, y).type >= 0 ? 1 : 0) << x;
        over[y][0] = (float)row;
        over[y][1] = layout::cellPos(0.f, y - game.rowOffset(y)).y - 0.5f;
    }
    const float t = look.dropFrame.x >= 0.f ? smoothstepf(0.f, 0.2f, s_.tau) : 0.f;
    const vec3 frame = lerp(look.frame, look.dropFrame, t), ring = lerp(look.ring, look.dropRing, t);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the frame's own alpha as it is)
    glUseProgram(prog_);
    glUniformMatrix3fv(u_.plane, 1, GL_FALSE, m);
    glUniform4f(u_.edge, X, T, e.round, (float)e.steps);
    glUniform1f(u_.foot, F);
    glUniform4fv(u_.bands, n_, bands);
    glUniform1i(u_.count, n_);
    glUniform3f(u_.frame, frame.x, frame.y, frame.z);
    glUniform3f(u_.ring, ring.x, ring.y, ring.z);
    glUniform1f(u_.most, 0.95f * look.seen);
    glUniform2fv(u_.piece, 4, piece);
    glUniform4fv(u_.over, 2, &over[0][0]);
    glUniform1f(u_.lid, fit.lid);
    glUniform1f(u_.alpha, alpha);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(quads * 12 * sizeof(float)), v);
    glDrawArrays(GL_TRIANGLES, 0, quads * 6);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_BLEND);
}
