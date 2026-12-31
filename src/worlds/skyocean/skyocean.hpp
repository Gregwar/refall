#pragma once
// CELESTIAL OCEAN: a night ocean under space, lit by one world that hangs over it (see skyocean.cpp).
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "world.hpp"

// How the ocean is seen and what it does: as the drops change it (drops.cpp).
struct OceanScene {
    float eye = 3.f, horizon = -6.7f;           // the eye over the water; the horizon's height on the board
    float sea = 1.f, wind = 1.f, path = 0.f;    // the waves' and the ripples' height (shares); the light's path, wide
    float tide = 0.f;                           // the sea higher towards the far
    float mirror = 0.f, arch = 0.f;             // the water a still mirror; the Milky Way's arch over the well
    float relief = 0.f;                         // the world's ground
    float spin = 0.f, sail = 0.f;               // the stars' turn's and our way's speeds, added
    vec2 pole{0, 2};                            // what the stars turn about
    float world[3] = {0, 0, 0}, worldK = 0.f;   // where the world goes, its size, how much of the way there
    vec3 sun{0, 0, 1};                          // the way to its sun there
    float sunK = 0.f;
};

class SkyOceanWorld : public World {
public:
    ~SkyOceanWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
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

private:
    // ---- The view: the board's own, flat; the ocean behind it has its perspective (see drawScene)
    mat4 vp_;
    vec2 viewH_{21, 11.9f}, viewC_{0, 0}; // half the view and its center, board units
    float pxPerUnit_ = 20.f;
    int variant_ = 0;

    // ---- The song
    float time_ = 0.f;             // the world's clock (slower in slow motion, stopped in a pause)
    double beat_ = 0.0;            // the song's beats (or a clock at 120)
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    bool hasLevel_ = false;
    float mid_ = 0.f, peak_ = 0.f; // 0..1: past calm, at a peak
    float bass_ = 0.f;
    bool inDrop_ = false, slowOn_ = false;
    float slow_ = 0.f, over_ = 0.f, overT_ = -1.f, dim_ = 0.f, fade_ = 1.f;
    float setup_ = 1.f, down_ = 0.f; // Frame::setup, teardown
    Bridge bridge_;
    void stage(const Frame& f, float dt, float wdt);

    // ---- The ocean
    float sea_ = 0.8f;             // how high it runs
    float clock_ = 0.f;            // the waves' own clock
    float turn_ = 0.f, turnV_ = 0.f; // the stars' slow turn
    vec2 shift_{0, -2};            // and where it has brought them (the sky's point p stands at turn * p + shift)
    float travel_ = 0.f, sailV_ = 0.f; // our way over the water, its speed
    OceanScene scene_;

    // ---- The drops (drops.cpp)
    enum Which { MIRROR, MOONRISE, DROPS };
    DropMove drop_;
    int which_ = -1;               // the one playing, or the last played
    Rng draw_{1};
    double base_ = 0.0;            // the beat its movements are counted from: its hit
    double lastSeen_ = -1.0;       // the song's beat the frame before
    long long lastBeat_ = -1;
    float go_ = 0.f, beatK_ = 0.f, barK_ = 0.f; // what the hit sets going; the beats' and the bars' push
    vec4 rings_[4];                // the mirror's rings: how far out, how wide, how strong
    int nextRing_ = 0;
    void stepDrop(const MusicState& m, float dt, float wdt);
    void playMirror(float s, float wdt);
    void playMoonrise(float s, double b);

    ugl::MsTarget ms_;
    ugl::Target sceneT_;
    ugl::Lattice lattice_;
    GLuint progSky_ = 0, progSea_ = 0, seaVao_ = 0, seaVbo_ = 0, seaEbo_ = 0;
    int seaCount_ = 0;
    void makeSea();
    void setPlace(GLuint prog) const;
    void drawScene();

    // ---- The pieces, each one shape: which piece a cell belongs to, and which of its cells it is
    struct Tag { int id = 0; int8_t px = 0, py = 0; };
    Tag tags_[22][10] = {};
    int nextId_ = 1;
    void syncTags(const Game& g);
    struct CellInst { float a[4], b[4], c[4], d[4]; };
    std::vector<CellInst> cells_;
    struct Fading { float x, y; int type, mask; float t; Tag tag; float drop = 0.f; }; // (drop: World::thrownAt)
    std::vector<Fading> fading_, overCells_;
    void cell(float x, float y, float half, int mask, int type, float drop, float alpha, int mode, float erase, float drain, Tag t);
    void buildBoard(const Game& g);
    void drawPanels(const std::vector<HudRect>& panels);

    vec3 piece_[7], veilC_, railC_, inkC_, accentC_; // linear, easing to a new song's
    bool colorsSet_ = false;
    GLuint quadVbo_ = 0, cellVao_ = 0, cellVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0;
    GLuint progVeil_ = 0, progCell_ = 0, progShape_ = 0, progPost_ = 0;
    text::Lettering lettering_[2];
};
