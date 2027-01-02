#pragma once
// The difficulty on the title card (before each song): a fine line low on the screen, lit up to the speed of the level
// about to start, on a log scale of all the game's speeds, in their colours; a mark at each difficulty's own at this level; at the lit
// end, the difficulty and the speed ("EXPERT x13"). A mode of free play's says its name before them, or alone in the middle, with
// its record, when it has no difficulty. It comes in after the title and goes as the card leaves the middle.
#include <string>
#include <vector>

#include "campaign.hpp"
#include "difficulty.hpp"
#include "menupaint.hpp"
#include "renderer.hpp"

namespace carddiff {

// The fall's speed at a velocity under a gravity multiplier (free play's difficulty, the Voyage's EXPERT), in a section
// at x1 (App::updateGravity): 1 is velocity 1 on HARD, so at level 1 it is the multiplier the menu shows.
float speed(float velocity, float multiplier);
// The Voyage's gravity multiplier on a difficulty, on top of its velocities: EASY and NORMAL as slow as in free play, EXPERT's (and MASTER's)
// a little more than HARD's.
float voyageMultiplier(int diff);
// A level of the Voyage's, on a difficulty.
float levelSpeed(const CampaignSong& level, int diff);
// The slowest and the fastest of a voyage's levels on a difficulty.
void range(const Campaign& voyage, int diff, float& lo, float& hi);
// How far a speed is, 0 to 1, from the slowest to the fastest of its difficulty (`lo`, `hi`; log scale). One speed all along: 1 at the
// very fast (MASTER), else 0.
float share(float speed, float lo, float hi);
// The colour of that: a gentle orange where a difficulty begins, red where it ends.
Col heat(float share);
// A line of those, level: its colours at places evenly apart, blended between them (one strip: it fades without a seam).
void strip(Painter& p, float x0, float x1, float y, float width, const std::vector<Col>& colours);
// "x0.45", "x1.4", "x9.3", "x22.4": two decimals under 2, one from there on, no trailing zeros.
std::string ratio(float speed);

struct State {
    float lo = 1.f, hi = 1.f; // the slowest and the fastest speeds of the difficulty played: the colours' ends
    int diff = DIFF_NORMAL;
    std::string mode;     // "GARBAGE" ("": nothing said of it)
    bool scale = true;    // false: the mode alone, no difficulty, no line
    std::string record;   // and its best time ("": none)
    float speeds[DIFF_COUNT] = {1, 1, 1, 1, 1}; // this level's on each difficulty
    float t = 0;                                // seconds since it began to come in
    float out = 0;                              // 0 .. 1: gone
};
void draw(Painter& p, int w, int h, const Renderer::CardPlace& at, const State& s);

} // namespace carddiff
