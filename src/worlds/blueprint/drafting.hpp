#pragma once
// BLUEPRINT's machines on the GPU: a view of one (orthographic as on a drawing, or in perspective, or anywhere between),
// its faces washed or in colour, its lines traced by the pen, hidden ones taken away, a section cut through it.
#include <memory>
#include <vector>

#include "ugl.hpp"
#include "universes/blueprint/machines.hpp"

namespace blueprint {

struct View {
    mat4 turn = mat4::identity();  // the machine's axes -> the view's (x right, y up, z to the eye), its scale in
    vec3 off;                      // moved there (board units)
    vec2 center;                   // where on the sheet
    float k = 0.f;                 // 1 / the eye's distance (0: orthographic)
    float zNear = 60.f, zFar = -60.f; // what the depth holds (to the eye, away)
    float d0 = 0.f, d1 = 1.f;      // its share of the depth (a view in front of another)
    float apart = 0.f;             // the exploded view
    float drawn = 1.f;             // the pen's way through it, 0..1
    float ink = 1.f, wash = 1.f, color = 0.f, hidden = 0.f, weight = 1.f;
    float cutInk = 0.f;            // the section's outline in the accent
    float glow = 0.f;              // the light that follows its motion
    vec4 cut{0, 0, 1, 0};          // the section plane (machine axes): what is in front of it (n.p > w) is taken off
    bool cutting = false;
};

struct Inks {
    vec3 line, hidden, accent, paper, metal[METALS];
    vec3 light;       // where from (view axes)
};

class Drafting {
public:
    ~Drafting();
    bool init();
    void resize(int w, int h);
    const Machine& machine(int subject);          // made at its first use
    void prepare(int subject);
    // Draws the views' faces into a target of its own, then onto the target bound by the caller
    void faces(int subject, const std::vector<View>& views, double bars, const Inks& inks, vec2 viewC, vec2 viewH, GLuint onto, float shade);
    // The pen's lines, into the target bound by the caller (gathered with MAX)
    void lines(int subject, const std::vector<View>& views, double bars, const Inks& inks, vec2 viewC, vec2 viewH, float widthPx);
    // A point of the machine on the sheet (board units)
    static vec2 place(const View& v, const vec3& p);
    static float partDrawn(const View& v, const Part& p);

private:
    struct Range { int tri0, triN, edge0, edgeN; float reach; };
    struct Loaded {
        Machine m;
        GLuint vaoTri = 0, vboTri = 0, vaoEdge = 0, vboEdge = 0;
        std::vector<Range> ranges;
    };
    std::unique_ptr<Loaded> loaded_[SUBJECTS];
    GLuint progFace_ = 0, progCut_ = 0, progLine_ = 0, progOnto_ = 0, quad_ = 0, cutVao_ = 0, cutVbo_ = 0;
    ugl::Target faceT_;
    int w_ = 1, h_ = 1;
    std::vector<mat4> at_;
    std::vector<float> glow_;
    Loaded& get(int subject);
    void edgeVao(GLuint vao, GLuint vbo);
    void bindEdges(int first);
    mat4 poseOf(const Loaded& l, const View& v, size_t i) const;
    void common(GLuint prog, const View& v, vec2 viewC, vec2 viewH) const;
    std::vector<Edge> cutLines_;
    void slice(const Loaded& l, const View& v);
};

} // namespace blueprint
