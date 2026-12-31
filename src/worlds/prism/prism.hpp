#pragma once
// PRISM: a veil of colored light flowing out of a stack of clear glass, in the dark (see prism.cpp).
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"
#include "worlds/prism/dispersion.hpp"
#include "worlds/prism/silk.hpp"

class PrismWorld : public World {
public:
    ~PrismWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float) override { inDrop_ = level_ >= 2; }
    void dropEnd() override { inDrop_ = false; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    // ---- The light: the silk, out of the stack's low rows (their height, eased).
    prism_silk::Silk silk_;
    vec3 play_[7];           // its colors, the variant's
    float foot_ = -9.f, tall_ = 1.f;
    // what the blocks give it, on the right, on the left: how much, how much of its color, their color from the foot up
    float gives_[2] = {0.f, 0.f}, own_[2] = {0.f, 0.f};
    vec3 glass_[14];
    void stack(const Game& g, float dt);

    // ---- The pieces.
    struct Inst { float a0[4], a1[4], a2[4], a3[4]; };
    std::vector<Inst> cells_;
    struct Seen { int mask = 0; vec2 in, half; } seen_[Game::H][Game::W];
    // a cleared cube turning away: its place, how long it has, whether it is one of four rows
    struct Gone { vec2 at; int type; Seen s; float t, delay, life, four, drop; }; // (drop: World::thrownAt)
    std::vector<Gone> gone_;
    float lockT_[Game::H][Game::W];
    void look(const Game& g);
    void put(vec2 at, float size, int type, float drop, float alpha, float kind, const Seen& s, float glint, float gone); // (drop: how far it has changed for the drop's color)
    void pieces(const Game& g);

    float flare_ = 0.f;      // a cleared row: the silk breathes, barely
    vec3 left_{0.f};         // the light four rows leave a moment in the well (bottom, top, how much)

    prism_drop::Dispersion drop_;

    GLuint progAir_ = 0, progCell_ = 0, progOut_ = 0, progPanel_ = 0;
    GLuint quad_ = 0, inst_ = 0, cellVao_ = 0, panelVbo_ = 0, panelVao_ = 0;
    ugl::Target scene_;
    vec2 viewC_{0, 0.4f}, viewH_{22, 12.4f};
    float px_ = 0.05f;

    int variant_ = 0, level_ = 1;
    bool set_ = false, hasLevel_ = false, inDrop_ = false, slowOn_ = false, first_ = true;
    vec3 white_{1.f}, ink_{1.f}, accent_{1.f}, tint_[7];
    float lv_ = 1.f, time_ = 0.f, world_ = 0.f, slow_ = 0.f, dim_ = 0.f;
    Bridge bridge_;
};
