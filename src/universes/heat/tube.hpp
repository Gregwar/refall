#pragma once
// HEAT's drop: the cave opens into a lava tube and the camera flies down it, an arch or two on each beat, banking one
// way then the other on the bars; every fourth arch is cracked through, its fissures alight. It replaces the cave
// around the well for the whole drop and leaves the well, the pieces and their colormap alone. Written as temperatures
// like the rest of the picture (r temperature, b light, a coverage) into a target of its own, then laid round the well
// and the previews' boxes, dimmed behind the HUD's columns.
#include "ugl.hpp"
#include "universe.hpp"

class HeatTube {
public:
    void init();
    void resize(int width, int height, vec2 viewC, vec2 viewH);
    void destroy();
    void hit(uint64_t seed);
    void end() { on_ = false; }
    void update(const MusicState& music, float dt);
    void render(const ugl::Target& temp, float well); // over `temp`; well: 1, or 0 with no board

private:
    bool on_ = false, rebase_ = false;
    float amt_ = 0.f, t_ = 0.f, bps_ = 2.f, clock_ = 0.f; // how much of it is there (0: none), seconds since the hit
    double beat0_ = 0.0, beat_ = 0.0;
    uint64_t seed_ = 1;
    int width_ = 0, height_ = 0;
    vec2 viewC_, viewH_;
    GLuint progTube_ = 0, progLay_ = 0;
    ugl::Target scene_;
    void common(GLuint p);
};
