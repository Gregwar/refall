#pragma once
// WATERCOLOR: wet watercolor on cold-press paper (see watercolor.cpp).
#include <string>
#include <vector>

#include "text.hpp"
#include "ugl.hpp"
#include "world.hpp"
#include "worlds/watercolor/wayin.hpp"

class WatercolorWorld : public World {
public:
    ~WatercolorWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override;
    void levelUp() override;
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

    // A painting (linear RGB once loaded; the pigments as the color of a full wash on white paper).
    struct Palette {
        vec3 paper, ink, skyTop, skyLow, sun, far, mid, near, tree, accent;
        vec3 piece[7];
        float horizon, reach, sunX, sunY, sunR, sunLift, sunPaint, farH, farRough, midH, midRough, nearType,
            treeType, gran, wet, body;
    };

private:
    struct CellInst { float a0[4], a1[4], a2[4], a3[4]; };
    struct LineInst { float a0[4], a1[4]; };
    struct DropInst { float a0[4], a1[4], a2[4]; };
    struct Vert { float x, y, r, g, b, a; };
    std::vector<CellInst> cells_;
    std::vector<LineInst> pencil_;
    std::vector<DropInst> drops_;   // this frame's blooms, for the wet layer
    void cell(float x, float y, float half, int mask, const vec3& K, float alpha, int kind, float wet, float seed,
              float extra = 0.f, const vec3& body = vec3(0.f), float bodyAmt = 0.f);
    void pencilLine(vec2 a, vec2 b, float width, float alpha, float seed);
    // a bloom of pigment in the sheet: kind 0 a drop, 1 a backrun, 2 spatter
    void drop(vec2 p, float r, float life, const vec3& K, float strength, int kind = 0);

    void simulate(const Game& game, const MusicState& music, float dt, float wdt);
    void buildBoard(const Game& game);
    void drawLand();
    void drawBlooms();
    void drawPanels(const std::vector<HudRect>& panels);
    int pickVariant(const SongLook& look) const;
    vec2 skySpot(bool big);      // somewhere in the painted sky, away from the well and the columns
    vec3 pieceK(int type, float drop = 0.f) const; // (drop: how far it has changed for the drop's pigment)
    // A piece's cell: at the drop's hit the other pigment runs into its wash (the cell shader; `mask` says how far).
    void wash(float x, float y, float half, int mask, int type, float drop, float alpha, int kind, float wet, float seed, float extra);
    vec3 dropColor(float wp);

    // ---- Text: lettered by the host (hudLine), as ink in the painting's pigment.
    text::Lettering ink_;

    // ---- GL.
    GLuint progPaper_ = 0, progLand_ = 0, progBloom_ = 0, progComp_ = 0, progCell_ = 0, progPencil_ = 0,
           progShape_ = 0, progPost_ = 0;
    GLuint quadVbo_ = 0, cellVao_ = 0, cellVbo_ = 0, lineVao_ = 0, lineVbo_ = 0, bloomVao_ = 0, bloomVbo_ = 0,
           shapeVao_ = 0, shapeVbo_ = 0, noiseTex_ = 0;
    ugl::Target paperT_, landT_, wetT_, sceneT_;
    GLuint hideTex_ = 0;             // the landscape's second picture: what stands before the sky's blooms
    void createTargets();
    void buildNoise();
    void bindNoise(GLuint prog, int unit);
    mat4 vp_;
    vec2 viewC_{0, 0.4f}, viewH_{22, 12.4f};
    float px_ = 0.05f;

    // ---- Song, variant, palette.
    int variant_ = 0;
    bool palSet_ = false;
    Palette pal_{};
    uint64_t seed_ = 0;
    float seedF_ = 0.f;
    vec4 backruns_[3];  // the painting's own backruns in the sky

    // ---- Scene level: continuous 0 calm .. 2 peak.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    float energy_ = 0.5f;
    float laid_ = 0.f;               // how much of the painting is painted in (0 a sketch .. 1 whole): it only grows
    WayIn way_;                      // the drop
    float sway_ = 0.f;               // the scene's slow breathing in the livelier parts

    // ---- Music.
    double lastBeat_ = -1.0;
    float prevKick_ = 0.f, kickIn_ = 0.f, sinceKick_ = 9.f;
    int beatCount_ = 0;

    // ---- Effects.
    struct Lifted { float x, y, t, delay; int type; float drop; }; // a cleared cell being lifted (drop: World::thrownAt)
    std::vector<Lifted> lifted_;
    struct Running { float x, y, t, delay; int type; float seed, drop; }; // game over: the stack running down
    std::vector<Running> running_;
    struct Dot { vec2 p; float r, t, life; int type; float drop; }; // spatter on the well's paper
    struct Bloom { vec2 p; float r, t, life; vec3 K; float strength, seed; int kind; };
    std::vector<Bloom> blooms_;
    std::vector<Dot> dots_;
    float flood_ = 0.f, floodT_ = 9.f;
    vec3 floodK_{0.f};

    // ---- Game state seen by the world.
    bool slowOn_ = false;
    float slow_ = 0.f;
    float overT_ = -1.f, run_ = 0.f;
    float dimT_ = 0.f;
    bool bare_ = false; // this frame is a break's: the painting alone, no pencil frame, no pieces
    Bridge bridge_;
    Rng rng_{909};
};
