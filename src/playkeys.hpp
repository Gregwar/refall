#pragma once
// A frame of the player's keys, given to a game one after the other as they were pressed: the run's, and the small well of OPTIONS > HANDLING.
#include "game.hpp"
#include "input.hpp"

inline void playMoment(Game& game, const Input::Moment& in) {
    for (const int dx : {-1, 1}) {
        const Action a = dx < 0 ? A_LEFT : A_RIGHT;
        int n = 0;
        while (n < in.repeatSteps(a) && game.move(dx)) n++;
        if (n == 0 && in.pressed(a)) game.bump(dx);
    }
    // (the bonus: down pressed again on a piece already resting sets it down; held, it only brings it there)
    const bool rested = game.bonusActive() && game.grounded();
    for (int i = 0; i < in.repeatSteps(A_SOFT) && game.softDrop(); i++) {}
    if (rested && in.pressed(A_SOFT)) game.settle();
    if (!game.hasPiece()) { // (between two pieces: for the next one)
        if (in.pressed(A_LEFT)) game.askShift(-1);
        if (in.pressed(A_RIGHT)) game.askShift(1);
        if (in.pressed(A_CW)) game.askTurn(1);
        if (in.pressed(A_CCW)) game.askTurn(-1);
        if (in.pressed(A_HOLD)) game.askHold();
    }
    if (in.pressed(A_CW)) game.rotate(1);
    if (in.pressed(A_CCW)) game.rotate(-1);
    if (in.pressed(A_HOLD)) game.hold();
    if (in.pressed(A_HARD)) game.hardDrop();
    if (in.pressed(A_BONUS)) game.activateBonus();
}

inline void playKeys(Game& game, const Input& in) {
    for (const Input::Moment& m : in.moments()) playMoment(game, m);
}
