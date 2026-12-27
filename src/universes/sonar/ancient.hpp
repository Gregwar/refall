#pragma once
// SONAR's drop, THE ANCIENT CITY: the sonar's echo gives back what the ruins were. Every ruin the scene recorded as it
// built it (Scene::ruins) is completed in place by a drawing of light in fine lines, through which the real stone stays
// seen: the broken columns get their drums, their entablature and statues, the lone arch becomes an aqueduct, the steps
// lead up to a temple; a few great monuments stand beyond, outside the loop.
//
// A ping leaves a little ahead of the hit (MusicState::toDrop) and runs over the ruins; the city rises out of the sand
// on the first beat (a drop nobody announced: the same, from the hit); lights run along its cornices on the beats, a
// wave draws it again and adds to it on each bar; it goes from the far to the near as the section ends.
//
// The drawing is a set of line segments (some of them the outlines of round shapes, placed by the vertex shader) over a
// set of plain faces that only write the depth: what stands behind a wall of the ghost is hidden, as in an engraving;
// the picture under it, the real ruins, is not touched.
#include <functional>

#include "ugl.hpp"
#include "universes/sonar/scene.hpp"

class AncientCity {
public:
    ~AncientCity();
    void init(const sonar_scene::Scene& scene); // draws the whole city, once

    // One frame; playing: not after a game over (the city leaves).
    void update(float dt, double beat, float spb, const MusicState& music, bool playing);
    bool stands() const { return k_ > 0.f; }
    float speed() const { return on_ ? 0.9f : 0.f; } // what it adds to the glide
    float pitch() const { return pitch_; }           // the eye raised to it (radians)
    float light() const { return light_; }           // its light on the blocks
    float halo() const { return 1.f - 0.5f * k_; }   // the world's glow, less of it round so many fine lines

    // What the frame gives it to draw with.
    struct View {
        mat4 wvp;
        vec3 cam;
        float focal;                       // pixels for one unit at one unit's distance
        vec2 half;                         // half the picture, in pixels
        vec3 tint;
        float fade;
        std::function<void(GLuint)> world; // sets the world's shared uniforms on a program
    };
    void mesh(GLuint prog) const;          // the wave over the real ruins (the world's program, in use)
    void draw(const View& v) const;

private:
    bool on_ = false;
    float k_ = 0.f, since_ = 0.f, out_ = 0.f;  // its presence; seconds since the hit, since the end
    double beat_ = 0.0, beat0_ = 0.0;          // the song's beat, at the hit
    float spb_ = 0.5f;
    float front_ = 0.f, back_ = 1e3f;          // how far from the glide the ruins are lit, the city stands
    float ring_ = 0.f, ringK_ = 0.f;           // the sonar's wave: how far it has gone, how bright
    float pitch_ = 0.f, pitchV_ = 0.f, light_ = 0.f;

    GLuint lineProg_ = 0, faceProg_ = 0, lampProg_ = 0;
    GLuint lineVao_ = 0, lineVbo_ = 0, quad_ = 0, faceVao_ = 0, faceVbo_ = 0, faceIbo_ = 0, lampVao_ = 0, lampVbo_ = 0;
    GLsizei lineCount_ = 0, faceCount_ = 0, lampCount_ = 0;
};
