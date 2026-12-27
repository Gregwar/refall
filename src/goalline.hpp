#pragma once
// GARBAGE's line: a fine row of round dots across the well, the rows allowed under it, drawn by the host over every
// universe (and its pieces) at the same place. Each dot is pale with a dark rim, so that it reads on light and dark worlds
// and over any block; round, evenly apart and running a little out of the well on both sides, it is never taken for the
// ghost. Won, it lights up in gold from the middle out.
#include <glad/gl.h>

#include "mathutil.hpp"

class GoalLine {
public:
    ~GoalLine();
    void make(); // its program, made ahead (never in play)
    // From `a` to `b` (pixels, top-left origin), a column of the well `cell` pixels wide. `won`: seconds since the run was won, < 0 not yet.
    void draw(vec2 a, vec2 b, float cell, float alpha, float won, int w, int h);
private:
    GLuint prog_ = 0;
};
