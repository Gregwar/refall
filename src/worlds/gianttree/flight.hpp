#pragma once
// GIANT TREE's drop: the leaves' flight. A little before it the crown shivers and swells, its clumps ruffling into
// leaves; on the hit it lets them go, the clumps thinning out one after the other down to the boughs, and they fly as
// one great scarf round the well: over it, far and fine, down past us at the left, large and near, under the picture
// and up again round the tree. It breathes with the beats and turns into another shape on each bar (a ribbon, a wave, a
// veil opened wide, a twist), a wave of light running through it as the leaves show their two faces. At the drop's end
// it parts, both its ends come home the shorter way, and the crown is whole again. Its way keeps clear of the lettering
// and the panels; it is placed about the eye, in units of its distance to the crown: the same at any height.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "ugl.hpp"
#include "universes/gianttree/shaders.hpp"

class LeafFlight {
public:
    // What it sees of the world (positions relative to the eye).
    struct View {
        vec3 eye, look, right, up;
        float tanX, tanY, D;             // D: the camera's distance to the crown
        vec3 crown, tip;                 // the crown's middle, the trunk's tip
        float crownR, W, jelly;          // the crown's radius, scale (meters), squash
        const std::vector<float>* puffs; // the tree's (GiantTreeMesh), and its growth
        float g;
        float time;
        vec3 leaf, leaf2, shade, blossom; // the crown's colors
        vec3 top, under;                  // the leaves' two faces in flight
        float columns;                    // where the HUD's columns end (the picture's half width)
        const std::vector<vec4>* clear;   // the boxes left clear (x0, y0, x1, y1, -1..1) and how softly
        const std::vector<float>* soft;
        // a point of the view: sx, sy its place on the screen (-1..1), d its depth
        vec3 at(float sx, float sy, float d) const { return (look + right * (sx * tanX) + up * (sy * tanY)) * (d * D); }
    };

    void init(GLuint program);
    void destroy();
    // One frame of its time. want: in the drop; beat, bpm: the song's; toDrop: MusicState's; shed: the game over's fall.
    void step(bool want, double beat, float bpm, float toDrop, float shed, float dt);
    void reset(); // (another tree)
    void build(const View& v);
    template <class Setup>
    void draw(const Setup& setup) {
        if (inst_.empty()) return;
        glUseProgram(prog_);
        setup(prog_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, ivbo_);
        glBufferData(GL_ARRAY_BUFFER, inst_.size() * sizeof(Inst), inst_.data(), GL_STREAM_DRAW);
        glDrawElementsInstanced(GL_TRIANGLES, count_, GL_UNSIGNED_SHORT, nullptr, (GLsizei)inst_.size());
    }

    bool live() const { return on_ || gone_ < TAIL; }
    // 0..1: from the crown getting ready to the leaves all home (the camera keeps closer to the crown meanwhile)
    float hold() const { return hold_; }
    // the crown: how much of its leaves is gone, how much it shivers, swells
    vec3 crown() const { return {loose_, shiver_, swell_}; }
    // its light on the pieces
    float lit() const { return lit_; }

private:
    static constexpr float TAIL = 3.4f;    // from the drop's end to the crown whole (seconds)
    static constexpr float LEN = 0.6f;     // the scarf's length (laps)
    static constexpr float LAP = 13.f;     // a lap (beats)
    static constexpr float READY = 2.f;    // getting ready before a drop it knows of (seconds)
    static constexpr float CARRY = 0.9f;   // another drop met on the way home: from where they are (seconds)
    static constexpr int COUNT = 3400;

    // A leaf: the puff it grows on and where on it, its place in the scarf (u from its head, v across, w its thickness).
    struct Leaf { int puff; vec3 on; float u, v, w, size, s1, s2; };
    struct Pose { vec3 p, d, n; float size = 0.f; };   // (in the camera's axes, units of D)
    struct Inst { vec3 p; float len; vec3 dir; float bend; vec3 nrm; float pad; vec3 top; float pad2; vec3 under; float pad3; };
    std::vector<Leaf> leaves_;
    std::vector<Pose> pose_, from_;
    std::vector<Inst> inst_;
    void pick(const View& v);

    GLuint prog_ = 0, vao_ = 0, vbo_ = 0, ibo_ = 0, ivbo_ = 0;
    GLsizei count_ = 0;

    bool on_ = false;
    double songBeat_ = 0.0;
    float beat_ = 0.f, sec_ = 0.f, gone_ = 99.f;     // since the hit (beats, seconds), since the drop's end
    float head_ = 0.f, speed_ = 0.f;                 // the scarf's head (laps), its speed (laps a second)
    float ready_ = 0.f, ready0_ = 0.f, hold_ = 0.f;
    float loose_ = 0.f, loose0_ = 0.f, shiver_ = 0.f, swell_ = 0.f, shed_ = 0.f, lit_ = 0.f;
    float carry_ = 99.f;
};
