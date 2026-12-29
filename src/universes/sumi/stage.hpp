#pragma once
// SUMI's drops: what is painted beside the board for a DROP section, over the sheet and under the game. Four, one drawn
// for each drop of the song (nextDrop), never the same twice running: the bamboo in the wind, suminagashi, the scroll,
// the carp. Each is foreseen (DropMove), stays for the section, then dries away; the next one may come in meanwhile.
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"

class SumiStage {
public:
    // What the universe draws with, this frame.
    struct Sheet {
        vec3 paper, ink, ink2, accent;
        float onDark = 0.f, show = 1.f, px = 0.02f;
        vec2 c, h; // the view's center, half extents
        mat4 vp;
        GLuint paperTex = 0;
    };
    ~SumiStage();
    // compile: the universe's (its noise put in front)
    bool init(GLuint (*compile)(const char* vs, const char* fs, const char* name));
    void song(uint64_t seed);                   // the draw of the drops, by the song
    void nextIs(int k) { next_ = k % DROPS; }   // (the rehearsal: each of them in turn)
    void update(const MusicState& m, bool playing, float dt, float slow, const Sheet& s);
    void draw(const Sheet& s);
    float hush() const { return 1.f - (1.f - hush(a_)) * (1.f - hush(old_)); } // how far the usual landscape has gone, 0 .. 1
    float travel() const { return pace_; }      // the scroll: the landscape's own ranges go along (world units a second)
    bool on() const { return a_.on || old_.on; }
    bool holds() const { return holds(a_) || holds(old_); } // the peak's own marks wait for it to be gone

private:
    struct Mark { vec2 p[4]; float w, kind, seed, alpha, u0, u1, dry, tone, reveal, taper, cover, len, w1, pad[3]; };
    enum { LINE = 0, LEAF = 1, CULM = 2, WASH = 3, CLAW = 4, DISC = 5 };
    enum { BAMBOO, FLOAT, SCROLL, CARP, DROPS };
    struct Culm { float x, w, lean, bend, alpha, tone, seed, late; std::vector<float> nodes; };
    struct Ink { vec2 at; float t0, r2, a0, seed, red, out; }; // out: when it began to close again (< 0: not yet)
    // One drop's painting.
    struct Act {
        bool on = false, leaving = false;
        bool hit = false;      // its drop has hit
        bool own = false;      // it came in as another was leaving: its entrance by its own clock
        int which = 0;
        float clock = 0.f;     // seconds from the hit (before it: negative), slowed with the world
        float in = 0.f;        // how far it has come in
        float out = 0.f;       // how far it has left, evenly in time
        float gone = 1.f;      // what is left of it
        Rng rng{1};
        std::vector<Culm> culms;
        std::vector<Ink> inks;
        int bar = -1, let = 0; // suminagashi: the last pair of beats a drop fell on, how many were let down
        float way = 0.f;       // the scroll: how far the foreground has travelled (world)
        float head[3] = {}, breath = 0.f; // the carp: where each is on their round (radians), their own time
    };
    static float hush(const Act& a);
    static bool holds(const Act& a);
    void begin(const Sheet& s);
    void step(Act& a, float dt, float slow, const Sheet& s);

    Mark& mark(int kind, vec2 a, vec2 b, vec2 c, vec2 d, float w, float alpha, float seed);
    void drawMarks(const Sheet& s);
    void shared(GLuint p, const Sheet& s);
    void growBamboo(const Sheet& s);
    void bamboo(const Sheet& s);
    void floatInk(const Sheet& s);
    void scroll(const Sheet& s);
    void pine(vec2 at, float k, float seed);
    void boat(vec2 at, float k, float seed);
    void bridge(vec2 at, float k, float seed, float walked);
    void crane(vec2 at, float k, float beat, float alpha);
    void swim(const Sheet& s, float dt);
    void carp(const Sheet& s);

    GLuint progStroke_ = 0, progFloat_ = 0, progCrag_ = 0, progKoi_ = 0;
    GLuint stripVbo_ = 0, markVbo_ = 0, markVao_ = 0, koiVao_ = 0, koiVbo_ = 0, emptyVao_ = 0;
    std::vector<Mark> marks_;
    std::vector<float> mesh_; // the carp's points, this frame
    DropMove move_;
    Act a_, old_;             // the one at work, the one before it still leaving
    Rng draw_{1};
    int last_ = -1, next_ = -1; // the last one drawn, the one to come
    float pace_ = 0.f;
    double beat_ = 0;
};
