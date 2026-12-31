#pragma once
// The drop told by the blocks, drawn by the world itself (OPTIONS > EXPERIENCE > DROP BLOCKS): for as long as the drop lasts its
// seven pieces have seven other colors, chosen by hand for each of its variants (dropcolors.inc), and whatever it makes of a
// piece's color (its matter, its cracks, its light, its glow, its reflections, its ghost, what a cleared row throws) follows by
// itself: World::DropBlocks, read where the world reads its own palette. No pass over the picture, nothing to pay for.
// This is the course of it, told from the song's clock: each piece of the stack changes in a quarter of a second from the hit,
// those against the frame first; at the drop's end all go back at once. A pause, a game over leave them as they are.
// (A world that has no line there, or does not do it, keeps its own colors. How to: docs/drop-colors.md.)
#include "dropglow.hpp"
#include "game.hpp"
#include "world.hpp"

class DropColors {
public:
    // The seven colors (linear) of a world's variant (its names, as the registry's). False: it has none in the table. Several
    // lines (four or more) for one variant: one of them is drawn at each drop, never the last one's again (pick()).
    static bool look(const char* world, const char* variant, int pick, vec3 (&c)[7]);
    int pick() const { return pick_; }
    void seed(unsigned s) { dice_ ^= s; pick_ = (int)(s % 27720u); } // (a run's own: not the same ones at each)

    void enable(bool on) { enabled_ = on; }
    void set(const dropglow::State& s) { want_ = s; }
    void step(float dt, const Game& game);
    // How far each block has changed, for a world (its colors are put in by look()).
    void give(World::DropBlocks& to) const;

private:
    dropglow::State want_;
    bool enabled_ = false, in_ = false, late_ = false;
    int pick_ = 0;
    bool drawn_ = false; // this drop has its line
    bool over_ = false;  // the game is over: all stays as it is
    unsigned dice_ = 0x9e3779b9u;
    float t_ = 0.f, back_ = 0.f; // seconds since the change began; on its way back, how much is left
    World::DropBlocks b_; // (its colors aside)
};
