#pragma once
// The difficulty on the title card (before each song): a fine line low on the screen, lit up to the speed of the level
// about to start, on a log scale of all the game's speeds, in their colours; a mark at each difficulty's own at this level; at the lit
// end, the difficulty and the speed ("EXPERT x13"). It comes in after the title and goes as the card leaves the middle.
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
// A level of the Voyage's, on a difficulty (EXPERT's gravity on the Voyage: a little more than HARD's).
constexpr float EXPERT_VOYAGE_SPEED = 1.15f;
float levelSpeed(const CampaignSong& level, int diff);
// A speed's colour, on a log scale too: a gentle orange for the Voyage's slowest levels, red for the fastest.
Col heat(float speed);
// A line of those, level: its colours at places evenly apart, blended between them (one strip: it fades without a seam).
void strip(Painter& p, float x0, float x1, float y, float width, const std::vector<Col>& colours);
// "x0.45", "x1.4", "x9.3", "x22.4": two decimals under 2, one from there on, no trailing zeros.
std::string ratio(float speed);

struct State {
    int diff = DIFF_NORMAL;
    float speeds[DIFF_COUNT] = {1, 1, 1, 1, 1}; // this level's on each difficulty
    float t = 0;                                // seconds since it began to come in
    float out = 0;                              // 0 .. 1: gone
};
void draw(Painter& p, int w, int h, const Renderer::CardPlace& at, const State& s);

} // namespace carddiff
