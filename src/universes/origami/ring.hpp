#pragma once
// ORIGAMI's drop, the TURNING RING: a giant kaleidocycle (sixteen paper tetrahedra hinged edge to edge in a ring) bursts out
// from behind the well and keeps turning inside out round it, a quarter turn on every beat, each bringing up a new face and
// its colour at once, a half turn on the bars. The sheet around the well is drawn in 3D for it, as facets of paper lit one
// by one with their shadows; the well stays a flat window over it, never crossed, and the flock flies in front.
#include <vector>

#include "ugl.hpp"
#include "universe.hpp"

class OrigamiRing {
public:
    struct Look {
        vec3 sheet, other, paper[8]; // linear: the sheet, its coloured side, the seven papers and the accent
        vec3 light;                  // toward the light
        float dark, warm, level;     // as the sheet's own pass
        vec2 viewC, viewH;
        int variant;
        GLuint shadows;              // the shadows of what lies over the sheet
    };
    ~OrigamiRing();
    void init();
    void resize(int width, int height);
    void drop();
    void update(const MusicState& m, float dt);
    bool active() const { return on_; }
    // The sheet round the well, over the flat one in `scene` (its color only: the stack's mask is left alone).
    void draw(const ugl::Target& scene, const Look& k);

private:
    struct Vtx { vec3 p, n, c, b; float d[4]; float ao, band; };
    struct Spring {
        float x = 0.f, v = 0.f;
        void step(float to, float freq, float damp, float dt);
    };
    std::vector<Vtx> v_;
    bool on_ = false, ending_ = false;
    float t_ = 0.f, out_ = 0.f, amount_ = 0.f; // since the hit, since the end; 0 the flat sheet .. 1 the drop
    float bar_ = 9.f;                          // since the last bar
    long beat_ = -1;
    int beats_ = 0;
    float clock_ = 0.f;
    Spring turn_;
    float target_ = 0.f, spin_ = 0.f;
    vec2 viewH_{22, 12.4f};

    void tri(vec3 a, vec3 b, vec3 c, const vec3& front, const vec3& back, float ao = 1.f, float band = 0.f, int open = 0);
    void ground(float z, const vec3& c);
    void build(const Look& k);

    GLuint progPaper_ = 0, progDepth_ = 0, progOut_ = 0, vao_ = 0, vbo_ = 0, shadowTex_ = 0, shadowFbo_ = 0;
    int shadowSize_ = 1536, w_ = 1, h_ = 1;
    ugl::MsTarget ms_;
    ugl::Target flat_;
};
