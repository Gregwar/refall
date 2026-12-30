#pragma once
// The drop told by the blocks too: waves of light run down through them, each block lighter in its own color, the same over every
// world. The glow round the well (dropglow) alone announces it; from the hit on, a wave runs down the well, the way the
// pieces fall, through the falling piece, the stack, HOLD and NEXT: the first one is on the floor a beat after the hit, then
// one lands on each of the glow's beats (every second one of the song, every one in a very slow song). Over the drop's last
// bars they are slower and fainter as the glow goes, the last one gone with it.
// The host makes it over the finished picture, under the HUD's letters and the slow motion's look, without the world
// knowing: it draws the cells it knows to be full, each pixel read from a copy of the picture (the one the HUD's eyes make
// anyway, or its own) and laid back lighter. Never darker, never paler: under a ceiling a little below a light well's own
// lightness, what is left of the way goes to the color. A stack all white (LIMBO's) has nowhere to go: the gaps between its
// blocks are lighter. What is the well's own between the blocks, the ghost, the grid, the frame, the empty cells stay as they are.
// How strong: LIGHTER and the others beside it, in dropwaves.cpp; blocks that are not just their cells: KNOWN there.
#include <functional>
#include <vector>

#include <glad/gl.h>

#include "dropglow.hpp"
#include "game.hpp"
#include "mathutil.hpp"

class DropWaves {
public:
    // Where a world's blocks are not just their cells.
    struct Fit {
        float lid = 0.f;     // their tops, seen over them (in cells)
        bool rows = false;   // the stack falls by whole rows after a clear, a piece moves by whole columns
        bool floors = false; // and falls by whole rows
        bool big = false;    // the previews at the size of the well's cells, in its squares
    };
    ~DropWaves();
    void init();
    void room(int w, int h); // (its own copy of the picture made ready)
    void set(const dropglow::State& s) { want_ = s; }
    // One frame's time; `playing`: false in a pause (they go for its menus) and once the game is over.
    void step(float dt, bool playing);
    bool shows() const { return n_ > 0; }
    // Over the bound framebuffer (w x h pixels). `picture`: a copy of it, w x h, or 0: it copies what it needs. `seen`: the
    // picture's color round a place (pixels, top-left origin), a frame late, small; false: not known. `fit`: the world's.
    void draw(int w, int h, const Game& game, const std::function<vec2(const vec3&)>& project, GLuint picture,
              const std::function<bool(const vec2&, vec3&)>& seen, const Fit& fit, float alpha, float dt);
    static Fit fit(const char* world);

private:
    // ---- The course, from the song's clock alone (a pause holds it, slow motion stretches it, a world coming in finds it
    // as it is): where the waves are (board units) and how strong.
    void wave(float at, float way, float k, bool last);
    float at(float y) const;    // how much of a wave there is at a height, a quick rise, a long tail behind
    dropglow::State want_, s_;
    float amp_ = 0.f, play_ = 0.f;
    bool leaving_ = false;
    vec2 w_[6];
    int n_ = 0;
    // ---- The cells.
    struct Vert { float x, y, w, open[4], ground[3]; };
    void quad(float x, float y, float half, int joined, const vec3& ground, float shown = 1.f); // (shown: how much of the cell is drawn)
    void look(const Game& game, const std::function<vec2(const vec3&)>& project, const std::function<bool(const vec2&, vec3&)>& seen, float dt);
    void paint(int w, int h, const float* m, float alpha);
    std::vector<Vert> verts_;
    vec3 ground_[Game::H];  // the well's own color at each row, eased
    float way_ = 1.f, side_ = 1.f; // 1: a dark well, -1: a light one; eased
    float well_ = 0.f;             // its lightest row, as the eye has it, eased
    float plain_ = 0.f;            // 1: the stack all white, or all black (LIMBO), eased
    bool white_ = false;
    float lid_ = 0.f;
    bool fresh_ = true;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0, tex_ = 0;
    int tw_ = 0, th_ = 0;
};
