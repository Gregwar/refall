#include "dropwaves.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "layout.hpp"
#include "ugl.hpp"

namespace {

const char* VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;  // board space; how much of a wave there is
layout(location = 1) in vec4 aOpen; // how far each open side is (cells)
layout(location = 2) in vec3 aGround;
uniform mat3 uPlane;
out float vW;
out vec4 vOpen;
out vec3 vGround;
void main() {
    vW = aPos.z; vOpen = aOpen; vGround = aGround;
    vec3 q = uPlane * vec3(aPos.xy, 1.0);
    gl_Position = vec4(q.xy, 0.0, q.z);
}
)";
const char* FS = R"(#version 330 core
in float vW;
in vec4 vOpen;
in vec3 vGround;
out vec4 frag;
uniform sampler2D uPic;
uniform vec2 uLift;  // a wave: how much lighter (as the eye has it), how much richer
uniform float uDark; // a stack all black: how much of the well comes into it
uniform float uWell; // how light a light well is where no shadow lies (0: a dark one)
uniform float uSeam; // a stack all white, which cannot be lighter: the gaps between its blocks are, this much (0: any other)
uniform float uPale; // how much paler a color that is full already may get
uniform float uAlpha;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
void main() {
    vec3 c = texelFetch(uPic, ivec2(gl_FragCoord.xy), 0).rgb;
    vec2 o = min(vOpen.xy, vOpen.zw);
    float d = min(o.x, o.y), px = max(fwidth(d), 1e-4);
    float cover = clamp(d / px, 0.0, 1.0) * uAlpha;
    // what is the well's own, between the blocks, round their corners: left as it is
    vec3 off = abs(c - vGround);
    float block = smoothstep(0.03, 0.14, max(off.r, max(off.g, off.b)));
    if (uSeam > 0.0) {
        if (cover * vW < 0.004) discard;
        frag = vec4(max(c, mix(c, vec3(0.93, 0.94, 0.95), uSeam * vW * (1.0 - block))), cover);
        return;
    }
    cover *= block;
    if (cover < 0.004) discard;
    vec3 l = c * c;
    float y = dot(l, LUMA), hi = max(l.r, max(l.g, l.b)), lo = min(l.r, min(l.g, l.b));
    // up to a ceiling: under the well's own lightness on a light one, under a glare on a dark one. What it leaves of the
    // lift goes to the color, at the same light: never below what it was, never paler
    float a = pow(max(y, 1e-4), 1.0 / 3.0), g = max(pow(dot(vGround * vGround, LUMA), 1.0 / 3.0), uWell);
    float top = min(0.9, mix(0.9, g - 0.08, smoothstep(0.55, 0.72, g)));
    top = min(0.92, top + 0.14 * smoothstep(0.3, 0.95, 1.0 - lo / max(hi, 1e-3))); // (a vivid color stands out by itself)
    float want = uLift.x * vW + 1e-5, left = max(top - a, 1e-4);
    float up = pow(1.0 + left * (1.0 - exp(-want / left)) / a, 3.0), most = max(0.97 / max(hi, 1e-3), 1.0001);
    up = 1.0 + (most - 1.0) * (1.0 - exp(-(up - 1.0) / (most - 1.0)));
    float got = a * (pow(up, 1.0 / 3.0) - 1.0) / want;
    float full = smoothstep(0.87, 0.98, hi);
    l *= up; y *= up; hi *= up; lo *= up;
    float room = max(0.95 * min(y / max(y - lo, 1e-3), (1.0 - y) / max(hi - y, 1e-3)) - 1.0, 1e-3);
    float s = 1.0 + room * (1.0 - exp(-uLift.y * (1.6 - got) * vW / room));
    vec3 rich = sqrt(max(vec3(y) + (l - y) * s, 0.0)), lit = sqrt(l);
    float was = dot(c, LUMA), more = dot(lit, LUMA), less = dot(rich, LUMA); // (no richer than keeps it as light as it was)
    c = mix(lit, rich, less < was ? clamp((more - was) / max(more - less, 1e-4), 0.0, 1.0) : 1.0);
    // a color already full (one of its lights at its most) has no way up but paler: a little, on a dark well alone
    c = mix(c, vec3(1.0), uPale * vW * full * (1.0 - smoothstep(0.45, 0.62, g)) * (1.0 - smoothstep(0.86, 0.97, a)));
    c = max(c, mix(c, vGround, uDark * vW)); // (blocks all black)
    frag = vec4(c, cover);
}
)";

// How strong a wave is: how much lighter a block gets (of 1, black to white as the eye has it), how much richer; for a stack
// with no color, all white: the gaps between its blocks lighter; all black: a little of the well in it; for a color that is
// full already, how much paler.
constexpr float LIGHTER = 0.14f, RICHER = 0.55f, SEAMS = 0.45f, UNDARK = 0.24f, PALER = 0.36f;

constexpr int MAX_VERTS = (Game::H * Game::W + 4 + 16) * 6;
constexpr float TRAVEL = 1.1f; // how long one takes down the well, in seconds (two beats at least)
constexpr float TOP = 13.f, FLOOR = -9.5f, POURED = (TOP - FLOOR) / (10.5f - FLOOR); // (the first: from the well's top on the hit)

// Those whose blocks are not just their cells: solid ones seen a little from above, their tops; those falling row by row; the
// previews as big as the well's blocks, in its squares.
struct Known { const char* world; DropWaves::Fit fit; };
const Known KNOWN[] = {
    {"BRICKS", {0.24f}}, {"BIOME", {0.17f}}, {"DOCKS", {0.13f}}, {"PLANKS", {0.2f}}, {"LIBRARY", {0.14f}}, {"MIRROR", {0.1f}},
    {"BRUTALIST", {0.1f}}, {"WHITE ROOM", {0.1f}}, {"CITY", {0.f, true, true}}, {"NOTEPAD", {0.f, true, false, true}},
};

} // namespace

DropWaves::Fit DropWaves::fit(const char* world) {
    for (const Known& k : KNOWN)
        if (std::strcmp(k.world, world) == 0) return k.fit;
    return {};
}

DropWaves::~DropWaves() {
    if (tex_) glDeleteTextures(1, &tex_);
}

void DropWaves::init() {
    prog_ = ugl::program(VS, FS, "drop waves");
    if (!prog_) return;
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, MAX_VERTS * sizeof(Vert), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vert), (const void*)offsetof(Vert, open));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (const void*)offsetof(Vert, ground));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    verts_.reserve(MAX_VERTS);
    // drawn once with the states of play, transparent: no driver builds it later
    room(1, 1);
    for (const float x : {0.f, 1.f, 1.f}) verts_.push_back({x, verts_.size() > 1 ? 1.f : 0.f, 0.f, {1.f, 1.f, 1.f, 1.f}, {0.f, 0.f, 0.f}});
    const float m[9] = {1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f};
    glBindTexture(GL_TEXTURE_2D, tex_);
    paint(64, 64, m, 0.f);
}

// The copy's texture, at the picture's size (made at the start and as the window changes, where the picture is not at hand).
void DropWaves::room(int w, int h) {
    if (!prog_ || (tex_ && tw_ == w && th_ == h)) return;
    if (!tex_) glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    tw_ = w;
    th_ = h;
}

// =====================================================================================================
// The course
// =====================================================================================================

void DropWaves::step(float dt, bool playing) {
    if (!prog_) return;
    const dropglow::State& now = want_;
    // (a pause's menus lie over the well, in the picture: nothing over them)
    play_ = std::clamp(play_ + (playing ? dt / 0.3f : -dt / 0.15f), 0.f, 1.f);
    const bool want = now.on;
    // where the song jumps they fade out where they are, then in where they should be
    const bool jumped = want && s_.on && (now.tau < s_.tau - 0.05f || now.tau > s_.tau + dt + 0.25f);
    if (want && !jumped && !leaving_) {
        s_ = now;
        amp_ = std::min(1.f, amp_ + dt / 0.3f);
    } else if (s_.on) {
        leaving_ = true;
        amp_ = s_.left <= 0.1f ? 0.f : amp_ - dt / 0.25f;
        s_.tau += dt;
        s_.beat += dt / s_.beatSec;
        s_.left -= dt / s_.beatSec;
        if (amp_ <= 0.f) { s_.on = leaving_ = false; amp_ = 0.f; }
    }
    n_ = 0;
    if (!s_.on || amp_ * play_ <= 0.f || s_.beat < 0.f) { fresh_ = true; return; } // (none before the hit)
    const float every = s_.beatSec < 0.75f ? 2.f : 1.f, way = std::clamp(TRAVEL / s_.beatSec, 2.f, 3.f); // (as the glow beats)
    const float all = std::round(s_.beat + s_.left), out = std::max(s_.out, every);
    // each by the beat it reaches the floor on, from the hit
    if (s_.beat < 4.f) wave(1.f, POURED, 1.f, false); // (from the top, as the glow closes there)
    for (float at = std::max(4.f, std::floor(s_.beat / every - 1.f) * every); at < std::min(std::max(all, 4.f) + 0.5f * every, s_.beat + 6.f); at += every) {
        const bool last = at > all - 0.5f * every;
        const float land = last ? all : at, gone = saturate((land - all + out) / out);
        wave(land, std::min(way + 1.5f * gone, land - 1.f), lerpf(1.f, 0.4f, gone), last);
    }
}

// One on its way, steadily, past the floor and out; `last`: gone as it gets there.
void DropWaves::wave(float at, float way, float k, bool last) {
    const float u = 1.f + (s_.beat - at) / std::max(way, 0.5f), y = TOP - (TOP - FLOOR) * u;
    if (u <= 0.f || y < FLOOR - 7.f || n_ >= 6) return;
    k *= smoothstepf(0.f, 0.12f, u) * smoothstepf(FLOOR - 7.f, FLOOR - 1.f, y);
    if (last) k *= 1.f - smoothstepf(0.75f, 1.f, u);
    w_[n_++] = {y, k * amp_ * play_};
}

float DropWaves::at(float y) const {
    float m = 0.f;
    for (int i = 0; i < n_; i++) {
        const float d = (y - w_[i].x) / (y > w_[i].x ? 4.f : 1.f);
        m = std::max(m, w_[i].y * std::exp(-d * d));
    }
    return m;
}

// =====================================================================================================
// The picture
// =====================================================================================================

// The well's own color, row by row, where nothing lies in it, and whether the stack is all white or all black: from the
// picture a frame ago.
void DropWaves::look(const Game& game, const std::function<vec2(const vec3&)>& project, const std::function<bool(const vec2&, vec3&)>& seen, float dt) {
    bool full[Game::H + 4][Game::W] = {};
    if (game.hasPiece()) {
        for (const int y : {(int)std::floor(game.pieceVisualY()), (int)std::ceil(game.pieceVisualY()), game.piece().y, game.ghostY()}) {
            Piece p = game.piece();
            p.y = y;
            int c[4][2];
            game.pieceCells(p, c);
            for (auto& q : c)
                if (q[0] >= 0 && q[0] < Game::W && q[1] >= 0 && q[1] < Game::H) full[q[1]][q[0]] = true;
        }
    }
    vec3 row[Game::H];
    bool known[Game::H] = {}, any = false;
    vec3 all(0.f), c;
    float n = 0.f, colored = 0.f, light = 0.f, blocks = 0.f;
    for (int y = Game::HIDDEN; y < Game::H; y++) {
        vec3 sum(0.f);
        float k = 0.f;
        for (int x = 0; x < Game::W; x++) {
            const bool block = game.cell(x, y).type >= 0;
            if ((!block && full[y][x]) || !seen(project(layout::cellPos((float)x, (float)y)), c)) continue;
            if (block) {
                colored += std::max({c.x, c.y, c.z}) - std::min({c.x, c.y, c.z});
                light += ugl::luma(c);
                blocks += 1.f;
            } else {
                sum = sum + c;
                k += 1.f;
            }
        }
        if (k < 1.f) continue;
        row[y] = sum * (1.f / k);
        known[y] = any = true;
        all = all + sum;
        n += k;
    }
    if (blocks > 0.f) {
        const float l = light / blocks, plain = (1.f - smoothstepf(0.05f, 0.1f, colored / blocks)) * std::max(smoothstepf(0.75f, 0.85f, l), smoothstepf(0.2f, 0.1f, l));
        white_ = l > 0.5f;
        plain_ = fresh_ ? plain : approach(plain_, plain, 8.f, dt);
    }
    if (!any) return;
    const vec3 mean = all * (1.f / n);
    const float l = ugl::luma(mean);
    if (fresh_ || std::fabs(l - 0.45f) > 0.04f) way_ = l < 0.45f ? 1.f : -1.f;
    side_ = fresh_ ? way_ : approach(side_, way_, 8.f, dt);
    float best = 0.f; // (squared: as the shader reads the light)
    for (int y = Game::HIDDEN; y < Game::H; y++)
        if (known[y]) best = std::max(best, ugl::luma(row[y] * row[y]));
    well_ = fresh_ ? std::cbrt(best) : approach(well_, std::cbrt(best), 8.f, dt);
    // (a full row: as the one over it)
    vec3 last = mean;
    for (int y = Game::HIDDEN; y < Game::H; y++) {
        if (known[y]) last = row[y];
        const float t = fresh_ ? 1.f : approach(0.f, 1.f, 12.f, dt);
        ground_[y] = ground_[y] + (last - ground_[y]) * t;
    }
    // (over the top: the scene's own there, where no cell lies)
    for (int y = 0; y < Game::HIDDEN; y++) {
        vec3 sum(0.f);
        float k = 0.f;
        for (int x = 0; x < Game::W; x++)
            if (game.cell(x, y).type < 0 && !full[y][x] && seen(project(layout::cellPos((float)x, (float)y)), c)) {
                sum = sum + c;
                k += 1.f;
            }
        const vec3 to = k > 0.f ? sum * (1.f / k) : ground_[Game::HIDDEN];
        ground_[y] = ground_[y] + (to - ground_[y]) * (fresh_ ? 1.f : approach(0.f, 1.f, 12.f, dt));
    }
    fresh_ = false;
}

// One cell, half a side `half`; joined: the sides (1 left, 2 below, 4 right, 8 above) another one lies against.
void DropWaves::quad(float x, float y, float half, int joined, const vec3& ground, float shown) {
    if (verts_.size() + 6 > MAX_VERTS) return;
    const float lo = at(y - half) * shown, hi = at(y + half) * shown;
    if (std::max(lo, hi) < 0.004f) return;
    const float S = 2.f * half, FAR = 9.f, top = joined & 8 ? 0.f : lid_ * S;
    Vert v[4];
    for (int i = 0; i < 4; i++) { // left below, right below, right above, left above
        const bool r = i == 1 || i == 2, u = i > 1;
        v[i] = {x + (r ? half : -half), y + (u ? half + top : -half), u ? hi : lo,
                {joined & 1 ? FAR : r ? S : 0.f, joined & 2 ? FAR : u ? S + top : 0.f, joined & 4 ? FAR : r ? 0.f : S, joined & 8 ? FAR : u ? 0.f : S + top},
                {ground.x, ground.y, ground.z}};
    }
    for (int i : {0, 1, 2, 0, 2, 3}) verts_.push_back(v[i]);
}

void DropWaves::draw(int w, int h, const Game& game, const std::function<vec2(const vec3&)>& project, GLuint picture,
                     const std::function<bool(const vec2&, vec3&)>& seen, const Fit& fit, float alpha, float dt) {
    if (!shows() || alpha <= 0.f) return;
    float m[9];
    if (!dropglow::plane(w, h, project, m)) return;
    look(game, project, seen, dt);
    lid_ = fit.lid;
    const auto offset = [&](int y) { return fit.rows ? std::round(game.rowOffset(y)) : game.rowOffset(y); };
    verts_.clear();
    for (int y = 0; y < Game::H; y++) // (those over the top too, as faint as they are drawn)
        for (int x = 0; x < Game::W; x++) {
            if (game.cell(x, y).type < 0) continue;
            const auto by = [&](int dx, int dy) { // (rows apart while they fall after a clear)
                const int u = x + dx, v = y + dy;
                return u >= 0 && u < Game::W && v >= 0 && v < Game::H && game.cell(u, v).type >= 0 &&
                       std::fabs(offset(v) - offset(y)) < 0.02f;
            };
            const vec3 p = layout::cellPos((float)x, y - offset(y));
            quad(p.x, p.y, 0.5f, (by(-1, 0) ? 1 : 0) | (by(0, 1) ? 2 : 0) | (by(1, 0) ? 4 : 0) | (by(0, -1) ? 8 : 0), ground_[y], layout::shown(p.y));
        }
    const auto joined = [](const int (&c)[4][2], int i) {
        int j = 0;
        for (const auto& q : c) {
            const int dx = q[0] - c[i][0], dy = q[1] - c[i][1];
            j |= (dx == -1 && dy == 0 ? 1 : 0) | (dx == 0 && dy == 1 ? 2 : 0) | (dx == 1 && dy == 0 ? 4 : 0) | (dx == 0 && dy == -1 ? 8 : 0);
        }
        return j;
    };
    int c[4][2];
    if (game.hasPiece()) {
        const Piece& p = game.piece();
        game.pieceCells(p, c);
        for (int i = 0; i < 4; i++) {
            const float y = c[i][1] + (fit.floors ? 0.f : game.pieceVisualY() - p.y);
            if (y < -0.5f) continue;
            const vec3 q = layout::cellPos(c[i][0] + (fit.rows ? 0.f : game.pieceVisualX() - p.x), y);
            quad(q.x, q.y, 0.5f, joined(c, i), ground_[std::clamp((int)std::lround(y), 0, Game::H - 1)]);
        }
    }
    const auto preview = [&](int type, vec3 at, float sc) {
        if (type < 0) return;
        game.pieceCells(Piece{type, 0, 0, 0}, c);
        int x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (const auto& q : c) {
            x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]);
            y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]);
        }
        if (fit.big) { // (its cells on the well's squares)
            sc = 1.f;
            at.x = std::floor(at.x - (x0 + x1) * 0.5f) + 0.5f + (x0 + x1) * 0.5f;
            at.y = std::floor(at.y + (y0 + y1) * 0.5f) + 0.5f - (y0 + y1) * 0.5f;
        }
        vec3 ground = ground_[Game::HIDDEN];
        // (the column's own: beside the piece)
        seen(project(vec3(at.x, at.y + (0.5f * (y1 - y0 + 1) + 0.45f) * sc, 0.f)), ground);
        for (int i = 0; i < 4; i++)
            quad(at.x + (c[i][0] - (x0 + x1) * 0.5f) * sc, at.y - (c[i][1] - (y0 + y1) * 0.5f) * sc, 0.5f * sc, joined(c, i), ground);
    };
    preview(game.holdType(), layout::HOLD_CENTER, layout::previewScale(0));
    for (int i = 0; i < 3; i++) preview(game.next(i), layout::nextCenter(i), layout::previewScale(i));
    if (verts_.empty()) return;

    glActiveTexture(GL_TEXTURE0);
    if (picture) glBindTexture(GL_TEXTURE_2D, picture);
    else {
        room(w, h);
        glBindTexture(GL_TEXTURE_2D, tex_);
        // the cells to draw, no more
        vec2 lo{1e6f, 1e6f}, hi{-1e6f, -1e6f};
        for (const Vert& v : verts_) {
            const float q = m[2] * v.x + m[5] * v.y + m[8];
            const vec2 p{(m[0] * v.x + m[3] * v.y + m[6]) / q, (m[1] * v.x + m[4] * v.y + m[7]) / q};
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
        }
        const int x0 = std::clamp((int)((lo.x * 0.5f + 0.5f) * w) - 1, 0, w), x1 = std::clamp((int)((hi.x * 0.5f + 0.5f) * w) + 2, x0, w);
        const int y0 = std::clamp((int)((lo.y * 0.5f + 0.5f) * h) - 1, 0, h), y1 = std::clamp((int)((hi.y * 0.5f + 0.5f) * h) + 2, y0, h);
        if (x1 > x0 && y1 > y0) glCopyTexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, x0, y0, x1 - x0, y1 - y0);
    }
    paint(w, h, m, alpha);
}

// verts_, read from the texture bound
void DropWaves::paint(int w, int h, const float* m, float alpha) {
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the frame's own alpha as it is)
    glUseProgram(prog_);
    glUniformMatrix3fv(ugl::U(prog_, "uPlane"), 1, GL_FALSE, m);
    ugl::set1i(prog_, "uPic", 0);
    ugl::set1f(prog_, "uAlpha", alpha);
    ugl::set2f(prog_, "uLift", LIGHTER, RICHER);
    ugl::set1f(prog_, "uPale", PALER);
    ugl::set1f(prog_, "uWell", well_ * std::max(0.f, -side_));
    ugl::set1f(prog_, "uSeam", white_ ? SEAMS * plain_ : 0.f);
    ugl::set1f(prog_, "uDark", white_ ? 0.f : UNDARK * plain_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, MAX_VERTS * sizeof(Vert), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(verts_.size() * sizeof(Vert)), verts_.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts_.size());
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_BLEND);
}
