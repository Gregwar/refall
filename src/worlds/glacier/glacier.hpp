#pragma once
// GLACIER: a melted hollow in the blue ice of a glacier, one opening on the day, a still lake that rises with the lines;
// in the drop the lake takes the whole picture at once (see glacier.cpp).
#include <cmath>
#include <cstdint>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"

class GlacierWorld : public World {
public:
    ~GlacierWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    bool rehearseRare(int k) override { dimT_ = 1.f; return k < 1; } // (the shade over it all)
    void dropEnd() override { drop_ = false; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool dropColors() const override { return true; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;
    HudInk hudInk(const HudText& h) override;

private:
    // ---- The cave, worked out once for a size of the screen: where the ice is, its slope, its light.
    GLuint progBake_ = 0, progCaustic_ = 0, progWorld_ = 0, progTone_ = 0, progCase_ = 0, progCell_ = 0, progSpeck_ = 0, progShape_ = 0;
    struct Cave { GLuint fbo = 0, tex[3] = {}; int w = 0, h = 0, done = 0; }; // (done: its bands worked out)
    Cave caves_[2]; // a rough one, made at once; the fine one, a band a frame
    float asked_ = -1e9f;
    void bake(Cave& c, int bands);
    ugl::Target world_, caustic_;
    mat4 vp_;
    vec2 viewC_{0, 0.4f}, viewH_{21, 11.9f};
    float scale_ = 1.f; // the world's measure: 11.9 of it from the middle of the screen to its top
    vec3 eye_{0, -2, 34};
    vec4 open_{0, 0, 0, 1};
    float ws(float y) const { return (y - viewC_.y) / scale_ + viewC_.y; } // a height of the board's in the world's

    // ---- The water: the run's level (board units), and the flood of the drop.
    float runLevel_ = -10.6f, runVel_ = 0.f, lines_ = 0.f, bottom_ = -10.65f, top_ = -3.4f;
    bool levelSet_ = false;
    float levelFor(float lines) const;
    float flood_ = 0.f, floodV_ = 0.f; // how far over the run's level the water stands (board units), its speed
    bool drop_ = false;
    float sunK_ = 0.f, wet_ = 0.f, pull_ = 0.f, sway_ = 0.f, swayTo_ = 0.f, openTo_ = 0.f, open2_ = 0.f;
    double lastBeat_ = -1.0, ownBeat_ = 0.0;
    struct Ring { float x, z, age, k; };
    std::vector<Ring> rings_;
    void ring(float x, float z, float k);
    struct Bubble { float x, y, r, v, ph; };
    std::vector<Bubble> bubbles_;
    struct Drop { vec3 p; float v; };
    std::vector<Drop> drops_;
    float dripAcc_ = 0.f;
    float run_ = 999.f, runK_ = 0.f; // the wave of light in the ice

    // ---- The blocks.
    // (a tile of their ice, worked out once; where a cell lies in its piece, how that one was turned as it landed, its
    // seed: kept with the stack's cells as the rows come down)
    ugl::Target ice_;
    struct Lie { float x = 0.f, y = 0.f; int rot = 0; float seed = 0.f; int32_t piece = 0; };
    Lie lies_[Game::H][Game::W];
    int laid_ = 0;
    void makeBlocks();
    const Lie& lieAt(const Game& g, int x, int y);
    static Lie lieOf(const Piece& p, const int (&c)[2], float seed);
    struct CellInst { float a[4], b[4], c[4], d[4]; };
    std::vector<CellInst> cells_;
    void cell(float x, float y, float half, int type, float drop, float alpha, int mode, int mask, float prog = 0.f, float flash = 0.f, float frost = 0.f, const Lie* lie = nullptr);
    void buildBoard(const Game& g);
    struct Melting { float x, y; int type, mask; float t, delay; Lie lie; float drop = 0.f; }; // (drop: World::thrownAt)
    std::vector<Melting> melting_;
    struct Over { int x, y, type, mask; Lie lie; float drop = 0.f; };
    std::vector<Over> over_;
    struct SpeckInst { float a[4], b[4]; };
    std::vector<SpeckInst> specks_;

    GLuint quadVbo_ = 0, cellVao_ = 0, cellVbo_ = 0, speckVao_ = 0, speckVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0;
    int variant_ = 0;
    uint64_t seed_ = 1;
    int lvl_ = 1;
    float lv_ = 1.f, energy_ = 0.5f, energyS_ = 0.5f;
    bool slowOn_ = false;
    float slow_ = 0.f, overT_ = -1.f, overK_ = 0.f, dimT_ = 0.f, fade_ = 1.f, time_ = 0.f, waterT_ = 0.f, lightT_ = 0.f;
    Bridge bridge_;
    Rng rng_{0x1CE};
};
