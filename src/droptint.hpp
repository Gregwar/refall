#pragma once
// The drop told by the blocks (OPTIONS > EXPERIENCE > DROP BLOCKS): while it lasts the whole stack, the falling piece, its
// ghost, HOLD and NEXT are one thing, a single vivid tint of the world's, or one gradient between two colors running through
// all of them; what is there is no longer a pile of seven colors, at any moment of it. The pieces are told apart by steps of
// lightness (two that touch have not the same one) and by their own outlines.
// The host makes it over the finished picture, before the rings and the HUD's letters, without the world knowing: it draws the
// cells it knows to be full and gives each pixel, read from a copy of the picture, the tint, as much lighter or darker than its
// piece's as it was: the blocks keep their matter, their bevels, their gaps. In each world's own colors (LOOKS, droptint.cpp).
// It comes from the well's frame inwards, in a third of a second from the hit, and goes back all at once at the drop's end. All
// of it is told from the song's clock; a pause gives the blocks back. Nothing is built, made nor compiled in play.
#include <functional>
#include <vector>

#include <glad/gl.h>

#include "dropglow.hpp"
#include "dropwaves.hpp"
#include "game.hpp"
#include "mathutil.hpp"

class DropTint {
public:
    enum Way { TINT, UP, ACROSS, RISING, HEART, POSTER, SCALE }; // one tint; two colors: from the foot up, from left to right, from the lower left, from the stack's heart out; POSTER: each piece one or the other, flat;
    // (with `other`: `a` or one of the two there); SCALE: `a` then `other`, from the foot up, a map's
    // A world's: its tint, or its two colors (sRGB); how it runs; how dark a line
    // is laid at the pieces' limits (0 .. 1); GLOW: blocks drawn in lines of light
    // on the dark, which spill a little out of their cells; SOFT: even steps, the light ones paler;
    // CALM: a matter too marked for one color (hot veins, cells of several tones): its limits alone kept; GOLD: a yellow whose dark
    // steps stay gold, not orange; SHINE: no tint, each block its own color, lit from within, a little of it around the stack;
    // BRIGHT: its violets' dark steps half as dark, as full.
    struct Look { bool on = true; vec3 a{0.9f, 0.6f, 0.2f}, b{-1.f}; Way way = TINT; float seam = 0.72f; enum Drawn { PLAIN, GLOW, SOFT, CALM, GOLD, SHINE, BRIGHT } drawn = PLAIN; bool slides = false; int others = 0; vec3 other[4]; bool sides = false, paper = false; }; // (slides: a cleared row goes out of the well sideways; others: one of them or `a`, drawn for each drop; sides: HOLD and NEXT are seen from the side, on a panel of their own; paper: printed on it, its white stays in the hatchings)
    // The one of a world's variant (its names, as the registry's); one with no line of its own: the hue of its rings (`ring`).
    static Look look(const char* world, const char* variant, const vec3& ring, bool lightWell);

    ~DropTint();
    void init();
    void enable(bool on) { enabled_ = on; } // (at any moment: off, the blocks are their own again at once)
    void room(int w, int h); // (its own copy of the picture made ready, where the host has none)
    void set(const dropglow::State& s) { want_ = s; }
    // The world's colors, from now on (cheap when they are the same).
    void setLook(const Look& l);
    void onEvent(const GameEvent& ev); // (a row cleared: its blocks keep the tint as they go)
    // One frame's time; `playing`: false in a pause and once the game is over.
    void step(float dt, bool playing, const Game& game);
    // The seven pieces' colors now (linear), at the board's left and at its right, and how much of them there is.
    float tones(vec3 (&c)[2][7]) const;
    bool shows() const { return enabled_ && prog_ && amp_ * play_ > 0.f && look_.on; }
    // Over the bound framebuffer (w x h pixels). `picture`: a copy of it, w x h, or 0: it copies what it needs.
    void draw(int w, int h, const Game& game, const std::function<vec2(const vec3&)>& project, GLuint picture, const DropWaves::Fit& fit, float alpha);

private:
    dropglow::State want_, s_;
    float amp_ = 0.f, play_ = 1.f, in_ = 0.f; // how much of it there is; how far it has come from the frame
    bool leaving_ = false, enabled_ = false;
    Look look_, asked_; // (what shows; what the world gives, others included)
    int pick_ = 0;
    bool drawn_ = false;
    uint32_t draw_ = 0x9e3779b9u;
    void resolve();
    // ---- The colors made ready: by step of lightness, then along the gradient (linear RGB).
    static constexpr int STEPS = 17, ALONG = 33;
    vec3 ramp_[STEPS][ALONG];
    bool made_ = false;
    vec3 colorAt(float step, float x, float y) const;
    float posterAt(float step) const;
    // ---- Each piece of the stack's step, by its number: chosen as it is laid, away from those it touches.
    struct Laid { int32_t piece = 0; float from = 0.f, step = 0.f, age = 1e3f; };
    static constexpr int LAID = 1024;
    Laid laid_[LAID];
    float stepOf(const Game& game, int x, int y) const;
    void lay(const Game& game, float dt);
    // ---- The cells.
    struct Vert { float x, y, amount, light; float open[4]; float color[3], how; float cells[8]; }; // (light: just laid, + twice its type; mode 0: a block, 1: its hue alone)
    void quad(float x, float y, float half, int joined, int near, float step, const float (&cells)[8], float shown, float light, float mode);
    void halo(float x, float y, int type, int near, float shown);
    std::vector<Vert> verts_;
    // ---- What is no longer a block: a cleared row's as it goes, their debris, a trail, sparks. Each type's own color is kept as
    // the world draws it (read from the picture into seven pixels, never read back): what has it in the well takes the tint's.
    struct Gone { float x, y, step, age; int type; };
    Gone gone_[Game::W * 4];
    int goneN_ = 0;
    float stepAt_[Game::H][Game::W] = {};
    GLuint keyProg_ = 0, ownProg_ = 0, own_ = 0, ownFbo_ = 0, rampTex_ = 0;
    void readOwn(int w, int h, const float* m, const Game& game);
    void keyed(int w, int h, const float* m, const Game& game, float alpha);
    bool ownNew_ = true;
    float lid_ = 0.f, spill_ = 0.f;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0, tex_ = 0;
    int tw_ = 0, th_ = 0;
    void paint(int w, int h, const float* m, float alpha);
    void send(const std::vector<Vert>& v);
    std::vector<Vert> own2_, sides_; // (the two small passes'; round HOLD's and NEXT's cells)
};
