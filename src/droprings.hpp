#pragma once
// The drop told round the well (--drop-rings, a trial: in the place of the glow, dropglow.hpp, and of its waves through the
// blocks, dropwaves.hpp). Before the hit, rings close in on the well's frame, faster and faster, and each leaves it thicker,
// the last one on the hit; the frame stays thick through the drop, swelling a little on each beat and giving off a ring that
// goes out; over the drop's last beats it gives back what it was given, gone with it. In each world's own colors (LOOKS,
// droprings.cpp). All of it is told from the song's clock: a pause holds it, a jump in the song brings it gently to where it
// should be. Never over a cell of the well, HOLD, NEXT nor the HUD's words. A few quads round the well, the blending alone:
// no copy of the frame, no texture; its program is made with the renderer.
#include <functional>

#include <glad/gl.h>

#include "dropglow.hpp"
#include "dropwaves.hpp"
#include "game.hpp"
#include "mathutil.hpp"

class DropRings {
public:
    // A world's: the frame along the well, its outer edge and the rings (sRGB); how much of them is seen; how clear the rings
    // the frame gives off are; both colors in the drop, where the scenery turns from light to dark on the hit (< 0: the same).
    struct Look { vec3 frame{0.95f, 0.94f, 0.91f}, ring{0.8f, 0.8f, 0.85f}; float seen = 0.75f, out = 1.f; vec3 dropFrame{-1.f}, dropRing; };
    // The one of a world's variant (its names, as the registry's). `ink`, `accent`: its HUD's, for one that has none.
    static Look look(const char* world, const char* variant, const vec3& ink, const vec3& accent);
    static Look mix(const Look& a, const Look& b, float t); // (a change of world)

    void init();
    void enable(bool on) { enabled_ = on; } // (OPTIONS > DROP FRAME)
    bool on() const { return enabled_ && prog_ != 0; }
    void set(const dropglow::State& s) { want_ = s; }
    // One frame's time; `playing`: false once the game is over.
    void step(float dt, bool playing);
    bool shows() const { return n_ > 0; }
    float width() const { return width_; } // how thick the frame is, in cells (it moves with the well: WellShake)
    // Into the bound framebuffer (w x h pixels), over the picture. `project`: board space to pixels, top-left origin.
    void draw(int w, int h, const Game& game, const std::function<vec2(const vec3&)>& project, const dropglow::WellEdge& e,
              const DropWaves::Fit& fit, const Look& look, float alpha);

private:
    // ---- The course: the bands there are round the well now, from its edge out.
    static constexpr int BANDS = 10;
    struct Band { float in, out, alpha, tint; }; // cells; tint 0 .. 1: from the frame's color to the rings', -1: the frame's own, across it
    void put(float in, float out, float alpha, float tint);
    void before(); // (the hit)
    void after();
    dropglow::State want_, s_;
    float amp_ = 0.f, play_ = 1.f;
    bool leaving_ = false;
    Band b_[BANDS];
    int n_ = 0;
    float width_ = 0.f;
    float most_ = 0.4f, room_ = 1.5f; // how thick it may be, how far out a ring may go, in this layout and round this well
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0;
    bool enabled_ = false;
    struct { GLint plane, edge, foot, bands, count, frame, ring, most, piece, over, lid, alpha; } u_{};
};
