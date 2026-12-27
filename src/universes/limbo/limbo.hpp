#pragma once
// LIMBO: a monochrome world of silhouettes in fog (see limbo.cpp).
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "universe.hpp"

class LimboUniverse : public Universe {
public:
    ~LimboUniverse() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { dropMode_ = false; }
    void refresh(float) override {}
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void levelUp() override { warm_ = std::max(warm_, 0.5f); }
    void kick(float amount) override { kickIn_ = std::max(kickIn_, amount); }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;
    HudInk hudInk(const HudText& h) override;

private:
    // ---- The silhouettes: one instance per limb, beam, pine, blade, bird; each on its depth's channel.
    struct Prim { float a[4], b[4], c[4]; }; // the shape | r0 r1 kind extra | flex0 flex1 layer alpha
    enum Layer { L_FAR, L_EDGE, L_MID, L_NEAR, L_FORE, L_LAMP, L_POST };
    std::vector<Prim> still_, moving_; // what stands (made again as something grows), what moves by itself
    bool worldDirty_ = true;

    // A bare tree, grown once from its seed: its limbs, each with how far along the tree it starts and ends.
    struct Limb { vec2 a, b; float r0, r1, d0, d1; };
    struct Tree { std::vector<Limb> limbs; std::vector<vec2> tips; float h = 1.f; vec2 bough; };
    static Tree growTree(uint64_t seed, float h, float lean, float wide, float wind, int points, float trunk);

    // What stands in the world. `grow` >= 0: a thing the play adds (its place in the order).
    enum Kind { K_TREE, K_PINE, K_CHURCH, K_CHIMNEYS, K_WATERTOWER, K_MILL, K_GRASS, K_POST, K_BIRD, K_LANTERN, K_PYLON, K_FIGURE, K_BOUGH, K_HOUSES };
    struct Thing {
        int kind, layer;
        float x, y, size;
        uint64_t seed;
        int grow = -1, host = -1;
        float shown = 1.f;
        Tree tree;
    };
    std::vector<Thing> things_;
    static constexpr int GROW_COUNT = 48;       // how many things the play can add (one a cleared row)
    static constexpr float GROW_SECONDS = 3.2f; // how long one takes to grow
    int grown_ = 0;
    bool grownInit_ = false;
    void placeWorld();
    void buildStill();
    void buildMoving();
    void put(std::vector<Prim>& out, const Thing& t);
    struct Lamp { vec2 p; float flex, size, a; };
    std::vector<Lamp> lamps_;
    // the ground: each depth's ridge
    static constexpr int RIDGE_N = 2048;
    std::vector<float> ridge_[5];
    float ridgeX0_ = -30.f, ridgeW_ = 60.f;
    float groundAt(int layer, float x) const;

    // ---- The pieces.
    struct CellInst { float a[4], b[4]; }; // x, y, half, mask | kind, dissolve, alpha, seed
    std::vector<CellInst> cells_, ghost_;
    int ids_[22][10] = {};
    int nextId_ = 1;
    void syncIds(const Game& g);
    void buildBoard(const Game& g);
    struct Fading { float x, y; int mask; float t, delay, seed; };
    std::vector<Fading> fading_;

    // ---- What drifts: a row's motes, the ash or the snow, the flocks.
    struct Mote { vec2 p, v; float r, a, life, t; int tone; };
    std::vector<Mote> motes_;
    struct MoteInst { float a[4], b[4], c[4]; };
    std::vector<MoteInst> flakes_, moteInst_, halos_;
    void buildFlakes();
    void drawMotes(const std::vector<MoteInst>& v);
    struct Bird { vec2 p, v; float flap, t, size; int layer; };
    std::vector<Bird> flock_;
    void takeOff(int n, float x, float spread, float side, float speed);

    // ---- GL.
    GLuint progSil_ = 0, progGround_ = 0, progFog_ = 0, progRays_ = 0, progScene_ = 0, progPiece_ = 0, progMote_ = 0, progFinal_ = 0, progPanel_ = 0;
    GLuint quadVbo_ = 0, stillVao_ = 0, stillVbo_ = 0, movVao_ = 0, movVbo_ = 0, cellVao_ = 0, cellVbo_ = 0, moteVao_ = 0, moteVbo_ = 0;
    GLuint noiseTex_ = 0, ridgeTex_ = 0;
    GLuint maskFbo_ = 0, maskTex_[2] = {}, smallFbo_ = 0, smallTex_[2] = {};
    int smallW_ = 1, smallH_ = 1;
    ugl::Target sceneT_, fogT_, rayT_;
    void freeMasks();
    mat4 vp_;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};
    float px_ = 0.03f; // a pixel (board units)

    // ---- Song, staging.
    int variant_ = 0;
    uint64_t seed_ = 1;
    bool hasLevel_ = false;
    int level_ = 1;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    // the drop: the moon over the sun (its move foreseen), then the night running out from it
    bool dropMode_ = false;
    DropMove eclipse_;
    float moon_ = 0.f, held_ = 0.f, away_ = 0.f;     // how far the moon is on the sun; since it began to leave
    float bands_[8] = {}, turn_ = 0.f;
    float night_ = 0.f;                 // 0 day .. 1 the night has run everywhere
    float gust_ = 0.f, gustGoal_ = 0.f, deep_ = 0.f; // the wind at the hit; the drop's own look (0..1)
    vec2 moonFrom_{1.f, 0.6f};
    float warm_ = 0.f;                  // a quad: the light warms for a moment
    float kickIn_ = 0.f, lampKick_ = 0.f, breath_ = 0.f;
    float time_ = 0.f, worldTime_ = 0.f, drift_[3] = {}, millAngle_ = 0.f;
    double beat_ = 0.0;
    bool slowOn_ = false;
    float slow_ = 0.f, overT_ = -1.f, over_ = 0.f, dimT_ = 0.f;
    bool bare_ = false;
    Bridge bridge_;
    Rng rng_{777};
};
