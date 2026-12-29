#pragma once
// The butterfly behind VECTOR's well. Nothing of it is drawn: beams follow a strange attractor (Lorenz's, whose two lobes
// are two wings, one on each side of the well) and only their afterglow is seen. It follows the song alone: more beams
// and wider wings as the song goes on and from a calm part to a peak, a wave of light along the wings on the bars. In a
// drop the same butterfly, from where it is, spreads nearly to the screen's edges, beats its wings on the music, drifts
// and turns a little in depth; it comes back to its place when the drop ends.
#include <functional>
#include <vector>

#include "mathutil.hpp"

class Butterfly {
public:
    Butterfly();
    // A new song: its length in seconds (0: unknown), the variant's colors (linear).
    void song(float duration, const vec3& eye, const vec3& body, const vec3& rim, const vec3& dust);
    void hit() { hit_ = true; } // a drop's first beat
    float spread() const { return d_; } // how far the drop holds it (0 its place .. about 1)

    struct Music {
        float dt = 0;            // seconds, slowed in the bonus
        float slow = 0, time = 0;
        double beat = 0;         // the song's
        float bpm = 120;
        bool song = false, drop = false;
        float mid = 0, peak = 0; // the scene level
        float barT = 9;          // seconds since the last downbeat
    };
    // a, b, their colors, the width, the white-hot part at each end
    using Emit = std::function<void(const vec3&, const vec3&, const vec3&, const vec3&, float, float, float)>;
    // One frame, seen by the layout's camera from `dist`; half the screen's width and height at a distance of 1.
    void draw(const Music& m, float dist, float halfW, float halfH, const Emit& emit);

private:
    static constexpr int STEP = 2, KNOTS = 16384, SEGS = 225; // the orbit's points a segment, its knots kept, an afterglow's segments
    static constexpr int BEAMS = 60;
    struct Knot { vec3 at[2]; float eye, rim, reach; };      // its place on a fore wing, on a hind one; its color; |x|
    struct Pose { vec3 c; float s, yaw, roll, pitch; };
    void wings(const Pose& q, float fore, float hind, float light, float wave, float barT, const Emit& emit) const;
    void dust(const Music& m, float dist, float halfW, const Emit& emit) const;

    std::vector<Knot> knots_;
    float fall_[SEGS + 2], old_[SEGS + 2], head_[SEGS + 2];  // an afterglow's light, age and white head, along it
    vec3 eye_, body_, rim_, dust_;
    float duration_ = 0.f, count_ = 20.f, span_ = 18.f, phase_ = 0.f, flex_ = 0.f, last_ = 0.3f;
    float d_ = 0.f, v_ = 0.f;                                // the drop's hold, a spring
    double run_ = 0;                                         // how far the beams have run
    float t_ = 0.f;                                          // beats of its own since the drop's hit
    double anchor_ = 0, beat_ = -1;
    bool started_ = false, hit_ = false;
};
