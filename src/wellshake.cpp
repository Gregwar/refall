#include "wellshake.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "layout.hpp"
#include "ugl.hpp"

namespace {

const char* FS = R"(#version 330 core
out vec4 frag;
uniform sampler2D uPic;
uniform vec2 uTexel;
uniform vec4 uWell;  // what moves as one: x0, y0, x1, y1 (pixels, from the bottom left)
uniform float uRound; // and how far round it the shift dies away
uniform vec2 uShift;
void main() {
    vec2 p = gl_FragCoord.xy, out_ = max(max(uWell.xy - p, p - uWell.zw), 0.0) / uRound;
    vec2 k = 1.0 - smoothstep(0.0, 1.0, out_); // (sideways: all the well's column, whose frame may go up to the screen's edge)
    frag = vec4(texture(uPic, (p - vec2(uShift.x, uShift.y * k.y) * k.x) * uTexel).rgb, 1.0);
}
)";

// How far a knock goes, in cells, at MEDIUM: a hard drop from a row up and from high, a piece landing by itself, one tapped
// against a wall and one that slid into it.
constexpr float DROP_NEAR = 0.09f, DROP_FAR = 0.2f, LANDING = 0.045f, WALL_TAP = 0.06f, WALL_SLIDE = 0.14f;
constexpr float BEAT = 0.07f, HIT = 0.16f; // the drop's: on its beats, and on its first one
constexpr float FULL_DROP = 14.f;          // the rows of a full one
constexpr float MOST = 0.3f;               // however many come together
constexpr float SCALE[WellShake::LEVELS] = {0.f, 0.5f, 1.f, 1.8f};
constexpr float STIFF = 42.f, DAMP = 0.42f; // the spring that brings it back: furthest after 30 ms, one faint swing past
constexpr float ROUND = 0.95f;

} // namespace

WellShake::~WellShake() {
    if (tex_) glDeleteTextures(1, &tex_);
}

void WellShake::init() {
    prog_ = ugl::program(ugl::FULLSCREEN_VS, FS, "well shake");
    if (!prog_) return;
    // drawn once with the states of play: no driver builds it at the first knock
    room(8, 8);
    paint(8, 8, 0, 0, 8, 8, vec4(2.f, 2.f, 6.f, 6.f), 1.f, vec2{0.f, 0.f});
}

void WellShake::room(int w, int h) {
    if (!prog_ || (tex_ && tw_ == w && th_ == h)) return;
    if (!tex_) glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    tw_ = w;
    th_ = h;
}

void WellShake::setLevel(int level) {
    level_ = std::clamp(level, 0, (int)LEVELS - 1);
    if (level_ == OFF) at_ = speed_ = vec2{0.f, 0.f};
}

void WellShake::knock(float x, float y) {
    // the speed that takes the spring that far
    const float far = std::exp(-DAMP / std::sqrt(1.f - DAMP * DAMP) * std::acos(DAMP));
    const float k = SCALE[level_] * STIFF / far, most = MOST * k;
    speed_ = {std::clamp(speed_.x + x * k, -most, most), std::clamp(speed_.y + y * k, -most, most)};
}

void WellShake::onEvent(const GameEvent& ev) {
    if (ev.type == GameEvent::HardDrop) knock(0.f, -lerpf(DROP_NEAR, DROP_FAR, saturate(ev.count / FULL_DROP)));
    // (another piece, or this one turned, that a wall may have pushed aside: not a move)
    if (ev.type == GameEvent::Spawn || ev.type == GameEvent::Rotate || ev.type == GameEvent::Hold) known_ = false;
    if (ev.type == GameEvent::Spawn || ev.type == GameEvent::Hold) landed_ = false;
}

void WellShake::step(float dt, const Game& game, bool playing) {
    idle_ += dt;
    if (!playing || !game.hasPiece()) {
        known_ = false;
        bumps_ = game.bumps();
    } else {
        const Piece& p = game.piece();
        int c[4][2], left = Game::W, right = -1;
        game.pieceCells(p, c);
        for (const auto& q : c) {
            left = std::min(left, q[0]);
            right = std::max(right, q[0]);
        }
        const bool landed = game.grounded();
        if (known_) {
            if (const int dx = p.x - x_) {
                const int way = dx > 0 ? 1 : -1;
                slid_ = way == way_ && idle_ < 0.09f ? slid_ + std::abs(dx) : std::abs(dx);
                way_ = way;
                idle_ = 0.f;
                if (way > 0 ? right == Game::W - 1 : left == 0) knock(way * lerpf(WALL_TAP, WALL_SLIDE, saturate((slid_ - 1.f) / 3.f)), 0.f);
            }
        }
        if (landed && !landed_) knock(0.f, -LANDING);
        if (game.bumps() != bumps_) knock(game.bumpWay() * WALL_TAP, 0.f);
        bumps_ = game.bumps();
        x_ = p.x;
        landed_ = landed; // (slid off a ledge, then down again: another landing)
        known_ = true;
    }
    // the drop's beats: every second one of the song, every one in a very slow song, as the waves
    if (!drop_.on || drop_.beat < 0.f) beat_ = -1;
    else {
        const float every = drop_.beatSec < 0.75f ? 2.f : 1.f;
        const int n = (int)std::floor(drop_.beat / every + 1e-3f);
        // (only as a beat comes: not where the song jumps into the middle of one; gone with the glow over the drop's last bars)
        if (n != beat_ && playing && onBeat_ && (drop_.beat - n * every) * drop_.beatSec < 0.08f)
            knock(0.f, -(n == 0 ? HIT : BEAT * lerpf(0.4f, 1.f, saturate(drop_.left / std::max(drop_.out, 1.f)))));
        beat_ = n;
    }
    // small steps of its own, the same whatever the frames' length
    for (float left = std::min(dt, 0.1f); left > 0.f; left -= 0.002f) {
        const float h = std::min(left, 0.002f);
        speed_.x -= (at_.x * STIFF * STIFF + speed_.x * 2.f * DAMP * STIFF) * h;
        speed_.y -= (at_.y * STIFF * STIFF + speed_.y * 2.f * DAMP * STIFF) * h;
        at_.x += speed_.x * h;
        at_.y += speed_.y * h;
    }
}

void WellShake::draw(int w, int h, const std::function<vec2(const vec3&)>& project, float side, float top) {
    if (!prog_ || level_ == OFF) return;
    const vec2 a = project({-5.f, -10.f, 0.f}), b = project({5.f, 10.f, 0.f});
    const float cell = (b.x - a.x) / 10.f;
    static const char* held = std::getenv("REFALL_TEST_SHAKE"); // ("X,Y": held there, in cells, to look at its edges)
    vec2 at = at_;
    if (held) std::sscanf(held, "%f,%f", &at.x, &at.y);
    const vec2 shift{at.x * cell, at.y * cell};
    if (cell <= 0.f || std::max(std::fabs(shift.x), std::fabs(shift.y)) < 0.25f) return;
    const float round = ROUND * cell;
    const float x0 = a.x - (side + 0.1f) * cell, x1 = b.x + (side + 0.1f) * cell, y0 = h - a.y - (side + 0.1f) * cell, y1 = h - b.y + (top + 0.1f) * cell;
    const bool column = std::fabs(shift.x) >= 0.05f;
    const int rx = std::clamp((int)(x0 - round) - 1, 0, w), ry = column ? 0 : std::clamp((int)(y0 - round) - 1, 0, h);
    const int rw = std::clamp((int)(x1 + round) + 2, rx, w) - rx, rh = (column ? h : std::clamp((int)(y1 + round) + 2, ry, h)) - ry;
    if (rw <= 0 || rh <= 0) return;
    room(w, h);
    paint(w, h, rx, ry, rw, rh, vec4(x0, y0, x1, y1), round, shift);
}

void WellShake::paint(int w, int h, int rx, int ry, int rw, int rh, const vec4& well, float round, const vec2& shift) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, rx, ry, rx, ry, rw, rh);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_SCISSOR_TEST);
    glScissor(rx, ry, rw, rh);
    glUseProgram(prog_);
    ugl::set1i(prog_, "uPic", 0);
    ugl::set2f(prog_, "uTexel", 1.f / w, 1.f / h);
    ugl::set4f(prog_, "uWell", well.x, well.y, well.z, well.w);
    ugl::set1f(prog_, "uRound", round);
    ugl::set2f(prog_, "uShift", shift.x, shift.y);
    ugl::drawFullscreen();
    glDisable(GL_SCISSOR_TEST);
    glBindTexture(GL_TEXTURE_2D, 0);
}
