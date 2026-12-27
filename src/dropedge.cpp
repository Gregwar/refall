#include "dropedge.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "ugl.hpp"

namespace {

const char* VS = R"(#version 330 core
layout(location = 0) in vec3 aPos; // pixels, top-left origin; a shard's number, -1: the band
uniform vec2 uRes;
out vec2 vP;
flat out float vShard;
void main() {
    vP = aPos.xy;
    vShard = aPos.z;
    gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
const char* FS = R"(#version 330 core
in vec2 vP;
flat in float vShard;
out vec4 frag;
uniform vec2 uRes;
uniform float uCell;
uniform vec4 uBand;      // its depth at the left, the right, the top and the bottom
uniform vec4 uTour;      // how far closed, how strong at its start and at its front, how much the beat swells it
uniform float uFlow;
uniform float uCount;    // the shards round the screen
uniform vec4 uShard[56]; // from, to
uniform float uWide[56]; // half their width at the edge
uniform vec4 uLines[6];  // lines of text in the band's way
uniform vec4 uPiece;     // the falling piece over the well
uniform vec4 uLumaL, uLumaR; // the picture's lightness up the left, up the right, from the bottom
uniform vec2 uTop;       // the same at the top; which way a mid-grey is pushed: -1 deeper, 1 paler
float up(vec4 s, float y) { return y < 1.0 ? mix(s.x, s.y, y) : y < 2.0 ? mix(s.y, s.z, y - 1.0) : mix(s.z, s.w, y - 2.0); }
float lumaAt(vec2 u) {
    float y = clamp((1.0 - u.y) * 4.0 - 0.5, 0.0, 3.0);
    return mix(mix(up(uLumaL, y), up(uLumaR, y), u.x), uTop.x, smoothstep(0.35, 0.1, u.y) * smoothstep(0.5, 0.2, abs(u.x - 0.5)));
}
float hash1(float n) { n = fract(n * 0.1031); n *= n + 33.33; n *= n + n; return fract(n); }
float streak(float a) { float i = floor(a), f = a - i; return mix(hash1(i + 90.0), hash1(i + 91.0), f * f * (3.0 - 2.0 * f)); }
// a blade: straight, its width falling to a needle; one half of it a little less turned over, a facet
float shard(int n) {
    vec2 a = uShard[n].xy, d = uShard[n].zw - a;
    float len = length(d);
    if (len < 1.0) return 0.0;
    d /= len;
    vec2 p = vP - a;
    float along = dot(p, d) / len, across = dot(p, vec2(-d.y, d.x));
    float w = uWide[n] * (1.0 - along) * (0.55 + 0.45 * (1.0 - along));
    float m = clamp(w - abs(across) + 0.5, 0.0, 1.0) * clamp(w * 2.0, 0.0, 1.0) * step(along, 1.0);
    return m * (across > 0.0 ? 0.97 : 0.8);
}
void main() {
    vec2 q = vec2(min(vP.x / uBand.x, (uRes.x - vP.x) / uBand.y), min(vP.y / uBand.z, (uRes.y - vP.y) / uBand.w));
    float depth = min(q.x, q.y), m = 0.0, grey = lumaAt(vP / uRes);
    if (vShard >= 0.0) { // (over the band, the band's own pixels have it)
        if (depth < 1.0) discard;
        m = shard(int(vShard + 0.5));
    } else {
        // where along the tour: from the bottom's middle, clockwise
        float whole = 2.0 * (uRes.x + uRes.y), u;
        if (q.x < q.y) u = vP.x < 0.5 * uRes.x ? 0.5 * uRes.x + uRes.y - vP.y : 1.5 * uRes.x + uRes.y + vP.y;
        else u = vP.y < 0.5 * uRes.y ? 0.5 * uRes.x + uRes.y + vP.x : vP.x < 0.5 * uRes.x ? 0.5 * uRes.x - vP.x : whole + 0.5 * uRes.x - vP.x;
        u /= whole;
        float way = abs(fract(2.0 * u) - 0.5) * 2.0, f = 0.15 + 1.1 * uTour.x;
        float k = mix(uTour.y, uTour.z, smoothstep(f - 0.6, f, way)) * smoothstep(f, f - 0.25, way);
        // thinner by the lines of text
        float thin = 1.0;
        for (int n = 0; n < 6; n++) {
            vec2 o = max(max(uLines[n].xy - vP, vP - uLines[n].zw), 0.0);
            thin = min(thin, mix(0.22, 1.0, smoothstep(0.5, 3.5, length(o) / uCell)));
        }
        // its streaks point to the middle
        vec2 c = vP - 0.5 * uRes;
        float a = atan(c.y, c.x);
        float s = 0.5 * streak(a * 19.0 + 0.35 * uFlow) + 0.5 * streak(a * 67.0 - 0.6 * uFlow);
        // (by day a half negative is a muddy grey, as wide as the band is soft: thinner there, its edge nearly crisp)
        float day = smoothstep(0.3, 0.55, grey);
        float x = depth / max(k * thin * (0.42 + 0.3 * uTour.w + 0.75 * s * s * (1.0 + 0.5 * uTour.w)) * (1.0 - 0.5 * day), 1e-3);
        float fall = (0.62 * exp(-x * 5.5) + 0.38 * exp(-x * x * 6.0)) * (1.0 - smoothstep(0.7, 1.0, x));
        m = 0.96 * smoothstep(0.26 * day, 0.8 - 0.42 * day, fall * 1.15) * smoothstep(0.0, 0.05, k);
        m += (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0 * smoothstep(0.0, 0.02, m);
        // and the shards that start here
        float n0 = floor(u * uCount);
        for (float i = -2.0; i < 2.5; i += 1.0) m = max(m, shard(int(mod(n0 + i, uCount))));
    }
    // (behind the piece coming in)
    m *= smoothstep(0.02, 0.2, length(max(max(uPiece.xy - vP, vP - uPiece.zw), 0.0)) / uCell);
    if (m <= 0.0) discard;
    float push = uTop.y * (1.0 - smoothstep(0.1, 0.34, abs(grey - 0.5)));
    frag = vec4(vec3(m * (1.0 - 0.6 * max(-push, 0.0))), m * (1.0 - 0.6 * max(push, 0.0)));
}
)";

float draw01(int i, int n, int k) { // (the same place and beat, the same draw)
    uint32_t h = (uint32_t)i * 374761393u + (uint32_t)n * 668265263u + (uint32_t)k * 2246822519u + 1013904223u;
    h = (h ^ (h >> 15)) * 2246822519u;
    h = (h ^ (h >> 13)) * 3266489917u;
    return (float)((h ^ (h >> 16)) & 0xffffff) / 16777216.f;
}

// How far from `a` along `d` (a unit) before the box, stood off by `by`.
float before(const vec2& a, const vec2& d, const vec4& b, float by) {
    const float lo[2] = {b.x - by, b.y - by}, hi[2] = {b.z + by, b.w + by}, o[2] = {a.x, a.y}, v[2] = {d.x, d.y};
    float in = 0.f, out = 1e9f;
    for (int i = 0; i < 2; i++) {
        if (std::fabs(v[i]) < 1e-5f) {
            if (o[i] < lo[i] || o[i] > hi[i]) return 1e9f;
            continue;
        }
        const float t0 = (lo[i] - o[i]) / v[i], t1 = (hi[i] - o[i]) / v[i];
        in = std::max(in, std::min(t0, t1));
        out = std::min(out, std::max(t0, t1));
    }
    return in < out ? in : 1e9f;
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
    if (s.tau < 0.f) {
        const float in = saturate((s.tau + s.span) / 0.5f);
        return {saturate(1.f + s.tau / s.span), 0.72f * in, in};
    }
    const float light = lerpf(1.f, 0.3f, saturate(1.f - s.left / s.out)) * smoothstepf(0.f, 1.f, s.left); // (going, at the end)
    return {1.f, std::min(1.f, 1.6f * lerpf(0.45f, 1.f, smoothstepf(0.f, 0.12f, s.tau)) * light), light};
}

void Edge::init() {
    prog_ = ugl::program(VS, FS, "drop edge");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (MOST + 4) * 18 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    if (!prog_) return;
    // drawn once with the states of play, transparent: no driver builds it later
    Place p;
    p.w = p.h = 64;
    p.cell = 4.f;
    p.band = vec4{4.f, 4.f, 4.f, 4.f};
    draw(p, 1e-6f);
    fresh_ = true;
}

bool Edge::step(float dt, bool playing) {
    if (!prog_) return false;
    dt_ = dt;
    // what it should be now, straight from the song's clock; where that jumps (a jump in the song, a game over, a drop's
    // middle entered), what shows glides there
    const State& s = want_;
    const Look goal = playing ? look(s) : Look{};
    const float now[3] = {goal.fill, goal.start, goal.front};
    bool jumped = false;
    for (int i = 0; i < 3; i++) jumped |= std::fabs(now[i] - goal_[i]) > 0.2f;
    float shown[3];
    for (int i = 0; i < 3; i++) {
        if (jumped) off_[i] += goal_[i] - now[i];
        goal_[i] = now[i];
        off_[i] = approach(off_[i], 0.f, 6.f, dt);
        if (std::fabs(off_[i]) < 0.002f) off_[i] = 0.f;
        shown[i] = saturate(now[i] + off_[i]);
    }
    now_ = {shown[0], shown[1], shown[2]};

    // The beats: up in the last 60 ms before each, down softly to the next one. In the approach every one, harder and harder;
    // from the hit on every second one (the kick, not the snare that answers it; every one in a very slow song), a bar's
    // first the strongest.
    float pulse = 0.f;
    int number = number_;
    if (s.on) {
        const float every = s.tau >= 0.f && s.beatSec < 0.75f ? 2.f : 1.f, len = every * s.beatSec;
        const float n = std::floor(s.beat / every), since = (s.beat / every - n) * len, to = len - since;
        const auto peak = [&](float k) {
            if (k >= 0.f) return std::fmod(k * every, 4.f) < 0.5f ? 1.f : 0.9f;
            return lerpf(0.4f, 1.f, saturate(1.f + k * s.beatSec / s.span));
        };
        const float fall = (s.tau < 0.f ? 0.3f : 0.36f) * len, rest = std::exp(-len / fall);
        pulse = std::max(peak(n) * (std::exp(-since / fall) - rest) / (1.f - rest), peak(n + 1.f) * smoothstepf(0.06f, 0.f, to));
        number = (int)std::floor((s.beat + 0.06f / s.beatSec) / every);
    }
    // (another beat's shards once the last ones are back; after a jump they draw back first)
    if (number != number_ && pulse_ > 0.05f) pulse = 0.f;
    pulse_ = std::clamp(pulse, pulse_ - 9.f * dt, pulse_ + 28.f * dt);
    if (pulse_ <= 0.05f) number_ = number;
    const float near = s.on ? s.tau < 0.f ? saturate(1.f + s.tau / s.span) : 1.f : 0.f;
    flow_ = std::fmod(flow_ + dt * (lerpf(0.35f, 1.f, near * near) + 4.f * pulse_), 1000.f);

    const bool shows = now_.fill > 0.f && (now_.front > 0.003f || now_.start > 0.003f);
    if (!shows) fresh_ = true;
    return shows;
}

void Edge::draw(const Place& p, float amount) {
    if (!prog_ || amount <= 0.f) return;
    const float W = (float)p.w, H = (float)p.h, whole = 2.f * (W + H), cell = p.cell;
    const int count = std::clamp((int)std::lround(whole / cell / 2.6f), 24, MOST);
    const bool fresh = fresh_ || count_ != count;
    const float dt = dt_;
    fresh_ = false;
    count_ = count;
    // the picture there, followed over a third of a second; one frame round the screen: its mid-greys all go one way
    float mean = 0.f;
    for (int i = 0; i < 9; i++) {
        luma_[i] = fresh ? p.luma[i] : approach(luma_[i], p.luma[i], 5.f, dt);
        mean += luma_[i] / 9.f;
    }
    if (fresh || std::fabs(mean - 0.5f) > 0.05f) side_ = mean < 0.5f ? 1.f : -1.f;
    way_ = fresh ? side_ : approach(way_, side_, 6.f, dt);
    const vec2 mid{0.5f * W, 0.5f * H};

    float v[(MOST + 4) * 18], *o = v;
    const auto quad = [&](const vec2& a, const vec2& b, const vec2& c, const vec2& d, float n) {
        for (const vec2* q : {&a, &b, &c, &a, &c, &d}) {
            *o++ = q->x;
            *o++ = q->y;
            *o++ = n;
        }
    };
    const vec4 b = p.band;
    quad({0.f, 0.f}, {W, 0.f}, {W, b.z}, {0.f, b.z}, -1.f);
    quad({0.f, H - b.w}, {W, H - b.w}, {W, H}, {0.f, H}, -1.f);
    quad({0.f, b.z}, {b.x, b.z}, {b.x, H - b.w}, {0.f, H - b.w}, -1.f);
    quad({W - b.y, b.z}, {W, b.z}, {W, H - b.w}, {W - b.y, H - b.w}, -1.f);

    float at[MOST * 4] = {}, wide[MOST] = {};
    for (int i = 0; i < count; i++) {
        const bool stays = i % 3 == 0; // (one in three is always there; the others are drawn anew on each beat)
        const int n = stays ? 0 : number_ < 0 ? 1000 - number_ : 1 + number_;
        const float r0 = draw01(i, n, 0), r1 = draw01(i, n, 1), r2 = draw01(i, n, 2), r3 = draw01(i, n, 3);
        float u = ((float)i + 0.5f + 0.7f * (r0 - 0.5f)) / (float)count;
        const float way = std::fabs(std::fmod(2.f * u, 1.f) - 0.5f) * 2.f; // (from the middle of the sides, both ways, to the top's and the bottom's)
        // its place, from the bottom's middle clockwise
        float t = u * whole;
        vec2 a;
        if (t < 0.5f * W) a = {0.5f * W - t, H};
        else if ((t -= 0.5f * W) < H) a = {0.f, H - t};
        else if ((t -= H) < W) a = {t, 0.f};
        else if ((t -= W) < H) a = {W, t};
        else a = {W - (t - H), H};
        // towards the middle, give or take
        const float turn = 0.22f * (r1 - 0.5f);
        vec2 d = {mid.x - a.x, mid.y - a.y};
        const float len = std::sqrt(d.x * d.x + d.y * d.y), cs = std::cos(turn), sn = std::sin(turn);
        d = {(d.x * cs - d.y * sn) / len, (d.x * sn + d.y * cs) / len};
        float room = 1e9f;
        for (const vec4& k : p.keep) room = std::min(room, before(a, d, k, 0.45f * cell));
        room_[i] = fresh || drawn_[i] != n ? room : approach(std::min(room_[i], 60.f * cell), std::min(room, 60.f * cell), 5.f, dt);
        drawn_[i] = n;
        // when its turn comes, in the approach; fewer and fewer at the end
        const float f = 0.12f + now_.fill, come = smoothstepf(way, way + 0.12f, f);
        const float k = come * lerpf(now_.start, now_.front, smoothstepf(f - 0.6f, f, way)) * smoothstepf(0.f, 0.25f, now_.front - 0.55f * r3 + 0.02f);
        float want = 0.f;
        if (stays) want = (3.f + 4.2f * r2) * (0.55f + 0.7f * pulse_);
        else if (r3 < 0.62f) want = (2.4f + 7.f * r2 * r2) * smoothstepf(0.04f, 1.f, pulse_) * 1.1f;
        const float reach = std::min(want * cell, 0.96f * room_[i]) * k * amount;
        if (reach < 0.25f * cell) continue;
        const vec2 to = {a.x + d.x * reach, a.y + d.y * reach};
        const float half = cell * std::min(0.06f + 0.05f * reach / cell, 0.36f) * lerpf(0.6f, 1.2f, r0) * smoothstepf(0.25f, 0.8f, reach / cell);
        at[i * 4] = a.x;
        at[i * 4 + 1] = a.y;
        at[i * 4 + 2] = to.x;
        at[i * 4 + 3] = to.y;
        wide[i] = half;
        const vec2 s = {-d.y * (half + 1.5f), d.x * (half + 1.5f)};
        quad({a.x + s.x, a.y + s.y}, {a.x - s.x, a.y - s.y}, {to.x - s.x * 0.4f, to.y - s.y * 0.4f}, {to.x + s.x * 0.4f, to.y + s.y * 0.4f}, (float)i);
    }
    // the lines of text nearest the edges
    float lines[24];
    std::fill(lines, lines + 24, -1e5f);
    int have = 0;
    for (size_t i = p.lines; i < p.keep.size() && have < 6; i++) {
        const vec4& k = p.keep[i];
        if (k.z <= k.x || (k.x > b.x + cell && k.z < W - b.y - cell && k.y > b.z + cell && k.w < H - b.w - cell)) continue;
        const float at4[4] = {k.x, k.y, k.z, k.w};
        std::copy(at4, at4 + 4, lines + 4 * have++);
    }

    glViewport(0, 0, p.w, p.h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the frame's own alpha as it is)
    glUseProgram(prog_);
    ugl::set2f(prog_, "uRes", W, H);
    ugl::set1f(prog_, "uCell", cell);
    ugl::set4f(prog_, "uBand", b.x, b.y, b.z, b.w);
    ugl::set4f(prog_, "uTour", now_.fill, now_.start * amount, now_.front * amount, pulse_);
    ugl::set1f(prog_, "uFlow", flow_);
    ugl::set1f(prog_, "uCount", (float)count);
    glUniform4fv(ugl::U(prog_, "uShard"), MOST, at);
    glUniform1fv(ugl::U(prog_, "uWide"), MOST, wide);
    glUniform4fv(ugl::U(prog_, "uLines"), 6, lines);
    ugl::set4f(prog_, "uPiece", p.piece.x, p.piece.y, p.piece.z, p.piece.w);
    glUniform4fv(ugl::U(prog_, "uLumaL"), 1, luma_);
    glUniform4fv(ugl::U(prog_, "uLumaR"), 1, luma_ + 4);
    ugl::set2f(prog_, "uTop", luma_[8], way_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)((o - v) * sizeof(float)), v);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)((o - v) / 3));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_BLEND);
}

} // namespace dropedge
