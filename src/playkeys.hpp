#pragma once
// A frame of the player's keys, given to a game: the run's, and the small well of OPTIONS > HANDLING.
#include "game.hpp"
#include "input.hpp"

inline void playKeys(Game& game, const Input& in) {
    for (int i = 0; i < in.repeatSteps(A_LEFT) && game.move(-1); i++) {}
    for (int i = 0; i < in.repeatSteps(A_RIGHT) && game.move(1); i++) {}
    // (the bonus: down pressed again on a piece already resting sets it down; held, it only brings it there)
    const bool rested = game.bonusActive() && game.grounded();
    for (int i = 0; i < in.repeatSteps(A_SOFT) && game.softDrop(); i++) {}
    if (rested && in.pressed(A_SOFT)) game.settle();
    if (in.pressed(A_CW)) game.rotate(1);
    if (in.pressed(A_CCW)) game.rotate(-1);
    if (in.pressed(A_HOLD)) game.hold();
    if (in.pressed(A_HARD)) game.hardDrop();
    if (in.pressed(A_BONUS)) game.activateBonus();
}
