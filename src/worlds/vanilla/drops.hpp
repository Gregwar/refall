#pragma once
// VANILLA's drops: flat things in the ground, round the well and behind it (the board is drawn over them). Each is a GLSL
// function of its own (drops.cpp, DROPS), which gives a color and how much of it at a place of the ground; they share their
// uniforms, so any may be laid over another. All are compiled in init.
#include <string>
#include <vector>

#include "ugl.hpp"

namespace vanilla {

// A drop as it goes: from the hit on, until it has left.
struct DropTime {
    float beats = 0.f; // since the hit, not stopping as it leaves
    float way = 0.f;   // the same in pairs of beats, each one a push that settles
    float gone = 0.f;  // 0 in the drop .. 1 it has left
};

struct DropLook {
    vec3 ground, hue[3];       // the palette's
    float x0, y0, wide, high;  // the view, in cells of the board (0, 0: the well's middle)
    vec2 well;                 // the well with its frame, half its size
    float round, px;           // its corners, a pixel
    float much = 1.f;
};

class Drops {
public:
    ~Drops();
    bool init();
    static int count();
    static const char* name(int i);
    // How it mixes: a quiet ground for another, a few big things that may go over one, or enough by itself.
    enum Kind { UNDER, OVER, ALONE };
    static Kind kind(int i);
    // "BANDS", "4", or two of them, one over the other: "PLEATS+DISCS". Empty: none so called.
    static std::vector<int> parse(const std::string& what);
    void draw(int i, const DropTime& t, const DropLook& l) const; // over what is there
private:
    std::vector<GLuint> prog_;
};

} // namespace vanilla
