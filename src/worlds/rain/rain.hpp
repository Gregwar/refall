#pragma once
// RAIN: a colorful street at dusk in the rain; the rain pours over the blocks, the falling piece shelters the cells
// under it, cleared rows are thrown out to two piles on the sides where the rain falls on them too (see rain.cpp).
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "world.hpp"

class RainWorld : public World {
public:
    ~RainWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float) override { dropMode_ = true; }
    void dropEnd() override { dropMode_ = false; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void kick(float amount) override { kickIn_ = std::max(kickIn_, amount); }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    // ---- Shapes and tiles (pixels).
    struct Shape { float g[4], c[4], k[4]; };
    struct Tile { float g[4], c[4], p[4], e[4], f[4]; }; // (the sugar: see SUGAR_VS)
    std::vector<Shape> shapes_;
    std::vector<Tile> tiles_;
    void box(float cx, float cy, float hx, float hy, const vec3& c, float a, float round = 0.f, float outline = 0.f);
    void disc(float cx, float cy, float rx, float ry, const vec3& c, float a, float soft = 0.f);
    void ring(float cx, float cy, float rx, float ry, float w, const vec3& c, float a);
    void seg(float x0, float y0, float x1, float y1, float w, const vec3& c, float a, float tail = 0.f);
    void flushShapes();
    void flushTiles();
    vec2 px(float x, float y) const;
    float unitPx_ = 45.f;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};

    // ---- The HUD (its lettering: hudLine, the host letters it).
    void drawHud(const std::vector<HudRect>& panels);
    void drawPreviews(const Game& g);

    // ---- The rain: near streaks with physics, splashes, drips running down the faces.
    struct Drop { float x, y, vx, vy, len, a; bool drip; };
    struct Spark { float x, y, vx, vy, t, life, r; };      // a splash's droplet
    struct Crown { float x, y, t, w; };                      // a splash's flat crown at the impact
    struct Run { float x, y, side, v, t; };              // a drip running down a face
    std::vector<Drop> drops_;
    std::vector<Spark> sparks_;
    std::vector<Crown> crowns_;
    std::vector<Run> runs_;
    float spawnAcc_ = 0.f;
    // the solids the rain meets, rebuilt every frame: per well column the cells' [bottom, top] spans
    struct Span { float b, t; int kind; int cx, cy; };      // kind 0 stack (cx, cy its cell), 1 piece, 2 floor
    std::vector<Span> cols_[10];
    void buildSolids(const Game& g);
    bool solidAt(float x, float y) const;
    // the highest surface at x at or below y (board units); -1e9 when none (off screen)
    float surfaceBelow(float x, float y, int* kind, int* cx, int* cy, bool* inside) const;
    void impact(float x, float y, float speed, int kind, int cx, int cy);
    void stepRain(float dt, float rdt);
    void drawRain();

    // ---- The heaps: cleared tiles thrown out of the well, then tumbling rigid boxes (a small 2D solver of our own)
    // settling on the street in the side bands, where the rain melts them.
    struct Body {
        int id, type, side;
        float seed, half;              // half size (board units)
        float x, y, vx, vy, a, w;      // center, velocity, angle (radians, counterclockwise), angular velocity
        float fade, fadeRate;
        bool fading, solid, asleep;
        float still, awake;            // seconds nearly still, seconds awake (both put a body to sleep)
        // the throw: a scripted arc (Hermite) out of the well to its release over the band, then physics
        bool thrown;                   // waiting in its row for its turn (then thrown: a ballistic impulse)
        float t, delay, x0, y0, tx1, ty1;
        bool inBand;                   // reached its band (its walls hold it from then on)
        float age, melt, slump;        // seconds since its throw; 0 firm .. 1 gone; how far it has sunk since it last moved
        float drop;                    // how much of the drop's color it has (World::thrownAt)
        bool settled;                  // it has lain once: its color stays as it is
    };
    std::vector<Body> bodies_;
    int nextBody_ = 1;
    float bandIn_ = 11.9f, bandOut_ = 21.f, ground_ = -11.6f;
    float physAcc_ = 0.f;
    float leftOut_ = 21.f;                      // the left heap's outer wall (clear of the HUD's corner lines)
    vec2 signPos_[2];                           // the blade signs over the heaps (board units)
    float flood_ = 0.f;                         // the storm's flooding street
    std::vector<vec4> textRects_;      // the HUD's bottom corner lines (board units): the heaps dim under them
    void eject(int x, int y, int type, float delay);
    void stepHeaps(float dt);
    void physicsStep(float h);
    void drawHeaps();
    bool bodyInside(const Body& b, float x, float y) const;
    float textCover(float x, float y) const;

    // ---- The foreground: some of a clear's tiles (the ones nearest the walls) come out through the glass toward the
    // camera: they fall along the well's outer wall (clear of the HUD's lettering), grow as they come closer, land
    // with a splash at the bottom of the picture beside the well, and melt there in the rain, each into a pool of its color.
    struct Fore {
        int type, side;
        float seed, half;              // half size at scale 1 (board units)
        float x, y, vx, vy, a, w, s;   // center (board units), velocity, angle, angular velocity, scale (closer: larger)
        float sMax, t, delay, x0, y0, a0, xOut, tx, aT, T;
        int stage;                     // 0 waiting in its cell, 1 out through the glass, 2 falling, 3 bouncing, 4 melting
        float melt, rate, wet, gone;   // melt 0 firm .. 1 dissolved; gone: the puddle's fading after
        float rainAcc, wob;
        float drop;                    // how much of the drop's color it has
    };
    std::vector<Fore> fores_;
    std::vector<Spark> fsparks_;      // the foreground's splashes (in front of everything)
    std::vector<Crown> fcrowns_;
    std::vector<vec4> hudRects_;      // every HUD line beside the well (board units): the foreground keeps clear of them
    float foreGround_ = -11.2f;
    struct Near { float x, y, v, len, w, a; };
    std::vector<Near> nearRain_;    // a few big out-of-focus streaks right in front of the camera
    bool foreTake(int side);
    void ejectFore(int x, int y, int type, float delay);
    float foreExt(const Fore& f, float s) const;
    float foreClampX(int side, float x, float y, float ext) const;
    void foreSplash(float x, float y, float s, float strength, const vec3& col);
    void stepFore(float dt, float rdt);
    void drawFore();

    // ---- The board.
    float wet_[Game::H][Game::W] = {};
    float seeds_[Game::H][Game::W] = {};
    vec3 pieceColor(int type, float k) const; // k: how far it has changed for the drop's color (sRGB)
    void drawBoard(const Game& g);

    // ---- GL.
    GLuint progShape_ = 0;
    GLuint quadVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0, tileVao_ = 0, tileVbo_ = 0;
    mat4 vp_;

    // ---- Song, staging.
    int variant_ = 0;
    uint64_t seed_ = 1;
    int level_ = 1;
    float energy_ = 0.5f;
    bool dropMode_ = false;
    float rain_ = 0.4f;      // the rain's intensity shown (0 drizzle .. 1 downpour)
    float storm_ = 0.f;      // the drop's thunderstorm (0..1, held for the whole drop section)
    float lights_ = 1.f;     // the setup / teardown: how many of the street's lights are on (0..1)
    float shower_ = 1.f;     // the setup / teardown: the rain starting, stopping (scales the near rain)
    float glow_ = 0.8f;
    float flash_ = 0.f;      // the soft lightning glow
    vec2 flashPos_{0, 8};
    long flashBar_ = -1000;
    float strikeT_ = 9.f;    // seconds since the last one
    float strikeAmp_ = 0.f;
    double dropBeat0_ = 0.0; // the beat the drop started on
    bool wasDrop_ = false;
    float kickIn_ = 0.f;
    float time_ = 0.f, rainT_ = 0.f;
    bool slowOn_ = false;
    float slow_ = 0.f;
    float dimT_ = 0.f;
    bool bare_ = false;
    Bridge bridge_;
    Rng rng_{777};

    // ---- The street, its ground, the rain all over it, the storm, the sugar (street.cpp).
    GLuint progStreet_ = 0, progBlur_ = 0, progPic_ = 0, progWell_ = 0, progRain_ = 0, progStreak_ = 0, progSugar_ = 0;
    GLuint streakVao_ = 0, streakVbo_ = 0, glyphs_ = 0;
    ugl::Target street_, glowA_, glowB_, wideA_, wideB_;
    DropMove move_;                 // the storm's coming, foreseen
    float moodB_ = 0.f, hit_ = 9.f; // its second mood; seconds since the hit
    double fallen_ = 0.0;           // how far the street's rain has fallen
    float gustT_ = 0.f, waveT_ = 9.f, waveA_ = 0.f; // the sheets' clock; the ring on the water: its age, its strength
    long waveBeat_ = -1000;
    struct Streak { float s[4], k[4]; }; // the rain on the board: head, tail (pixels); half width, alpha
    std::vector<Streak> streaks_;
    float slantNow() const;
    vec3 waterTint() const;
    void initStreet();
    void resizeStreet();
    void freeStreet();
    void palettes(GLuint p) const;
    void stage(const Frame& f, float dt, float rdt);
    void drawStreet(const Frame& f, GLuint fbo);
    void drawFarRain();
    void flushStreaks();
    int links(const Game& g, int x, int y) const;   // the neighbours of the same piece (8 bits: left, right, down, up, the corners)
    void cell(float bx, float by, float half, const vec3& c, float a, float seed, float wet, bool plain, int mask);
    void ghost(const int c[4][2], const vec3& col);
    void drawStack(const Game& g);
    void drawPiece(const Game& g, int type, vec2 center, float sc, float alpha);
    void cube(float bx, float by, float hx, float hy, float angle, const vec3& c, float a, float seed, float melt, float light);
    void pool(float bx, float by, float r, const vec3& c, float a, float seed);
};
