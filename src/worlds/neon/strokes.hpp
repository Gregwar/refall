#pragma once
// NEON's drop: great strokes of wet paint thrown through the night, the skyline's own.
//
// Two or three seconds before the drop the towers' paint loosens and sinks in them, drawn up in fine threads that lean
// out to where the first strokes will pass. On the hit they are off: broad ribbons of brushed paint, in space, from
// behind the skyline out past us on both sides and one right round the well; then one or two on every beat, a turn
// round the well on each bar, each drying away a few beats after. The drop over, the strokes in the air run back the way
// they came and down the threads into the towers, which fill up again.
//
// The ribbons are cut here, from their paths (at), a triangle strip each; so are the threads.
#include <vector>

#include "ugl.hpp"
#include "universe.hpp"

class NeonStrokes {
public:
    // a tower: its place, its paint's color (the spectrum's place, phase), whether it has one (0 a ghost of the back
    // row), whether it can give some
    struct Tower { float x, hw, base, h, u, phase, tint; bool full; };
    struct View {
        vec2 c, h;                   // center, half extents (board units)
        vec3 lab[5];
        const std::vector<vec4>* boxes = nullptr;   // the lettering's, pixels
        int height = 1;              // the frame's, pixels
        float phase = 0, seed = 0;
    };
    ~NeonStrokes();
    bool init();
    // each frame, before draw: the towers as they stand, their paint left in `level` (1 all .. 0 none)
    void step(const MusicState& m, float beat, float dt, bool playing, const View& v, const std::vector<Tower>& towers, std::vector<float>& level);
    void draw(const View& v);          // the strokes, behind the skyline
    void drawThreads(const View& v, bool front);   // the threads: behind the strokes from the hit on, else in front of all
    void forget() { threads_.clear(); strokes_.clear(); phase_ = OUT; drained_ = 0; }   // (another city)
    float amount() const { return amount_; }   // how far the scene is the drop's (0 .. FULL)
    vec3 light(const View& v, int side) const; // what falls on the pieces from the left (-1), the right (1)
    static constexpr float FULL = 1.2f;

private:
    struct Stroke {
        float beat = 0, seed = 0, u = 0;   // when it was thrown, its look, its color
        int kind = 0;                      // 0 round the well, 1 past us from behind the skyline, 2 a great curl, 3 an S from the sky
        float side = 1;
        float home = -1;                   // the drop over: since when it runs home (seconds)
    };
    // a thread, from a tower's paint to a stroke's path
    struct Thread { Stroke s; float x, y, u, phase, tint, along, r; bool back; float t; };
    enum Phase { OUT, COMING, IN };
    Phase phase_ = OUT, was_ = OUT;  // out of a drop, on the way to one, in it
    float way_ = 4;                  // the way to it, beats
    std::vector<Stroke> strokes_;
    std::vector<Thread> threads_;
    std::vector<float> buf_;
    float beat_ = 0, hit_ = 0;       // the song's beat, the hit's
    long n_ = 0;                     // the beat of the drop
    float ph_ = 0, pulse_ = 0, bar_ = 0;
    float age_ = 0, in_ = 0, amount_ = 0, gather_ = 0, drained_ = 0, since_ = 99;
    GLuint prog_ = 0, thread_ = 0, vao_ = 0, vbo_ = 0;
    void leads(Stroke out[3], float beat) const;
    void weave(const Stroke& s, bool back, int n, const View& v, const std::vector<Tower>& towers);
    vec3 at(const Stroke& s, float x, float t) const;
    void uniforms(GLuint p, const View& v) const;
};
