#include "dropcolors.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "ugl.hpp"

namespace {

struct Known { const char* world; unsigned color[7]; }; // I O T S Z J L
// "WORLD:VARIANT", or "WORLD" for all of its variants that have no line of their own.
const Known LOOKS[] = {
#include "dropcolors.inc"
};

constexpr float ONE = 0.24f, APART = 0.024f; // seconds: a piece's change; how much later a cell farther from the frame
constexpr float GO = 0.33f;                  // back, all at once, before the drop's end

} // namespace

bool DropColors::look(const char* world, const char* variant, int pick, vec3 (&c)[7]) {
    const size_t n = std::strlen(world);
    const auto own = [&](const Known& k) { return std::strncmp(k.world, world, n) == 0 && k.world[n] == ':' && std::strcmp(k.world + n + 1, variant) == 0; };
    const auto all = [&](const Known& k) { return std::strcmp(k.world, world) == 0; };
    int lines = 0;
    for (const Known& k : LOOKS) lines += own(k);
    const Known* found = nullptr;
    int at = lines ? pick % lines : 0;
    for (const Known& k : LOOKS)
        if (lines ? own(k) && at-- == 0 : all(k)) { found = &k; break; }
    if (!found) return false;
    for (int i = 0; i < 7; i++) {
        const unsigned h = found->color[i];
        c[i] = ugl::toLinear(vec3((float)(h >> 16 & 255), (float)(h >> 8 & 255), (float)(h & 255)) * (1.f / 255.f));
    }
    return true;
}

void DropColors::step(float dt, const Game& game) {
    if (game.over()) { over_ = true; return; }
    const dropglow::State& s = want_;
    const bool on = enabled_ && s.on && s.tau >= 0.f && s.left * s.beatSec > GO;
    if (std::exchange(over_, false) && !on) { in_ = false; back_ = 0.f; } // (a new game, the drop over meanwhile: its first piece in its own color)
    // Another line of its colors, at the hit itself: what the drop before threw and still lies about has that one's until then.
    if (!s.on || s.tau < 0.f) drawn_ = false;
    else if (!drawn_ && back_ <= 0.f) {
        drawn_ = true;
        dice_ = (dice_ + (unsigned)(s.beatSec * 1e5f)) * 1664525u + 1013904223u;
        pick_ = (pick_ + 1 + (int)((dice_ >> 16) % 3)) % 27720; // (one of the next three: with four lines or more, never the last one's)
    }
    if (on && !in_ && back_ <= 0.f) { // (a drop met on its way, the option put on: all at once)
        late_ = s.tau > 0.5f;
        t_ = 0.f;
    }
    if (on) {
        in_ = true;
        back_ = std::min(1.f, back_ + dt / GO);
        if (t_ == 0.f) back_ = 1.f;
        t_ = late_ ? t_ + dt : std::max(t_, s.tau);
    } else {
        in_ = false;
        back_ = std::max(0.f, back_ - dt / (enabled_ ? GO : 0.15f));
    }
    b_.back = !on;
    const auto change = [&](float far) { return smoothstepf(0.f, 1.f, saturate((t_ - (late_ ? 0.f : APART * far)) / ONE)) * back_; };
    b_.loose = back_ > 0.f ? change(0.f) : 0.f;
    const bool even = back_ <= 0.f || t_ > ONE + APART * 6.f;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (even || game.cell(x, y).type < 0) { b_.cell[y][x] = b_.loose; continue; }
            // (a piece as one: its cell nearest to the frame)
            int far = std::min(std::min(x, Game::W - 1 - x), Game::H - 1 - y);
            for (int v = std::max(0, y - 3); v < std::min(Game::H, y + 4); v++)
                for (int u = std::max(0, x - 3); u < std::min(Game::W, x + 4); u++)
                    if (game.cell(x, y).piece && game.cell(u, v).piece == game.cell(x, y).piece) far = std::min(far, std::min(std::min(u, Game::W - 1 - u), Game::H - 1 - v));
            b_.cell[y][x] = change((float)far);
        }
}

void DropColors::give(World::DropBlocks& to) const {
    std::copy(&b_.cell[0][0], &b_.cell[0][0] + Game::H * Game::W, &to.cell[0][0]);
    to.loose = b_.loose;
    to.back = b_.back;
}
