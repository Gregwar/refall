#pragma once
// SHADOW: a little model of the game on a table, lit by a vintage projector; the playfield is its shadow on the
// wall behind (see shadow.cpp).
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"
#include "worlds/shadow/storm.hpp"

class ShadowWorld : public World {
public:
    ~ShadowWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { storm_.end(); }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void kick(float amount) override { kickIn_ = std::max(kickIn_, amount); }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    // ---- The board: piece ids (a piece's cells merge into one block), uploaded as a small texture.
    int ids_[22][10] = {}, board_[22][10] = {};
    int nextId_ = 1;
    void syncIds(const Game& g);
    void uploadBoard(const Game& g);
    GLuint cellsTex_ = 0;
    float rowY_[22] = {}, slot_[24] = {};
    float piece_[16] = {}, ghost_[16] = {}, pieceType_ = 0.f;
    std::vector<float> prev_;

    // ---- Clears: the row's shadow shrinks away; on the model its blocks are lifted out and set on the stacks.
    struct Flight {
        vec3 from, to, axis;
        float t, dur, spin;
        int type, dest; // dest: its color's stack (0..6) or the box (7)
        int slot;       // its place there
        float drop;     // how much of the drop's color it has (World::thrownAt)
    };
    std::vector<Flight> flights_;
    struct Shrink { float x, y, t; int type; float drop; };
    std::vector<Shrink> shrinks_;
    int pile_[8] = {}, reserved_[8] = {}; // the seven stacks in the tray, then the box
    int pileDrop_[9] = {};                // which of their blocks came in the drop's colors: a bit each (the box: 24 and 24)
    static int slotOf(int dest, int n);
    vec3 dropGel(int type) const;         // a type's glass in the drop (linear)
    vec3 pileSlot(int dest, int n) const;
    int pileDest(int type) const;
    vec2 pileCenter(int type) const;

    // ---- The HUD (its lettering: hudLine, the host letters it).
    void drawHud(const std::vector<HudRect>& panels);
    float hudMul_ = 1.f; // the frame's fade, on the inks
    float wallLightAt(float px, float py) const; // how lit the wall is at a pixel (0..1)

    // ---- GL.
    GLuint progWall_ = 0, progModel_ = 0, progHaze_ = 0, progFinal_ = 0, progCompose_ = 0, progPanel_ = 0;
    GLuint quadVbo_ = 0, rectVao_ = 0, panelVao_ = 0, panelVbo_ = 0;
    ugl::Target sceneT_, modelT_;
    mat4 vp_;
    vec2 viewC_{0, 0}, viewH_{1, 1};
    float modelRect_[4] = {-21.8f, -12.2f, -11.3f, 2.6f}; // board space (x0, y0, x1, y1)
    vec3 eye_, fwd_, right_, up_;
    vec2 tan_{1, 1};
    vec3 lensPos_, lensDir_;   // the projector this frame (rolled in and aimed in the setup)
    vec3 lensPos0_, lensDir0_; // its place once set up
    vec2 lensScreen_{-18, -7};
    // the setup's choreography (setupAt: from the frame's setup, at rest at 1)
    struct Setup {
        vec3 lensPos, lensDir;
        float lamp = 1.f, iris = 1.f, fill = 0.f;
        vec2 key{0, 0}, off{0, 0}, scale{1, 1}; // the shadow thrown askew: keystone, shift, stretch
        float rot = 0.f, blur = 0.f;
    };
    void setupModelCamera();
    void placeLens(const vec3& pos, const vec3& dir);
    // the wall: its matter, the glass's waves, the pieces' light round them; the model's glow
    bool corner_ = true; // the model is on the screen
    GLuint progMatter_ = 0, progCaustic_ = 0, progGlow_ = 0, spillTex_ = 0;
    ugl::Target matterT_, foldsT_, glowT_[2];
    float glowRect_[4] = {};
    void bakeMatter();
    void uploadSpill();
    void drawWall(const Setup& su, const vec3& lamp, const float* circle, bool model, bool bare, const std::vector<float>& clr);
    void drawGlow(const vec3& light1);
    Setup setupAt(float s) const;
    void setCommon(GLuint prog);

    // ---- Song, variant, staging.
    int variant_ = 0;
    uint64_t seed_ = 1;
    int level_ = 1;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    shadow_storm::Storm storm_; // the drop (storm.hpp)
    float kickIn_ = 0.f;
    float swirl_ = 0.f, swirlAmp_ = 0.f;
    float time_ = 0.f, worldTime_ = 0.f;
    bool slowOn_ = false;
    float slow_ = 0.f;
    float overT_ = -1.f;
    float dimT_ = 0.f;
    Rng rng_{139};
};
