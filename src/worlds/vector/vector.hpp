#pragma once
// VECTOR: a color tube, a butterfly of light behind the well (see vector.cpp and butterfly.hpp).
#include <algorithm>
#include <vector>

#include "text.hpp"
#include "world.hpp"
#include "worlds/vector/butterfly.hpp"

text::Font* vectorFont(); // the stroke font (strokes.cpp)

// One variant: its name, the light of the well and the HUD (linear), the pieces' seven colors (sRGB 0xRRGGBB,
// I O T S Z J L), the picture's.
struct VectorVariant {
    const char* name;
    vec3 ink;
    unsigned piece[7];
    unsigned world[4];
};

class VectorWorld : public World {
public:
    VectorWorld() { colors(); }
    ~VectorWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { inDrop_ = false; }
    void refresh(float strength) override { swell_ = std::max(swell_, 0.5f * strength); }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { bonus_ = on; }
    void levelUp() override { flashWell_ = 1.f; }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return var_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    // ---- The song: the variant, the scene level, the clocks.
    int var_ = 0;
    const VectorVariant& pal() const;
    void colors();
    vec3 pieceC_[7], worldC_[4]; // the variant's colors, linear
    bool hasSong_ = false, bonus_ = false, inDrop_ = false;
    float lv_ = 1.f, lvTo_ = 1.f;        // 0 calm .. 2 peak, eased
    float wMid_ = 0.f, wPeak_ = 0.f;
    float dropT_ = 99.f, barT_ = 9.f;    // seconds since the drop hit, since the last downbeat
    long long lastBeat_ = -1;
    float time_ = 0.f;                   // the picture's clock (slowed in the bonus, held in a pause)
    float slow_ = 0.f, dim_ = 0.f;       // the bonus, a pause
    float swell_ = 0.f, flashWell_ = 0.f, overT_ = -1.f, degauss_ = 0.f;
    Bridge bridge_;
    float hudGain_ = 1.f, hudOn_ = 1.f, px_ = 1.f;
    Butterfly butterfly_;

    // ---- Beams (colors linear, `hot` the white part; layer 0 the picture, 1 the board; a negative width: the beam
    // dwells at its ends) and cells.
    struct Beam { vec4 a, b, ca, cb; };
    std::vector<Beam> beams_;
    void beam(const vec3& a, const vec3& b, const vec3& ca, const vec3& cb, float width, float hotA, float hotB, int layer);
    struct CellI { vec4 p, d; vec2 s; };
    std::vector<CellI> cells_;
    void board(const Game& g);
    void cell(const vec3& c, float size, int mask, int type, float drop, float in, float hot, float sx = 1.f, float sy = 1.f); // (drop: how far it has changed for the drop's color)
    void shape(const int cells[4][2], const vec3& org, float size, int type, float in, float hot);
    // The cells of a cleared row (or of a lost game's stack) folding up where they are.
    struct Fold { vec3 p; int type, mask; float t, delay, drop; };
    std::vector<Fold> folds_;
    void folds(float dt, bool draw);

    // ---- GL.
    GLuint pLine_ = 0, pCell_ = 0, pPanel_ = 0, pDecay_ = 0, pDown_ = 0, pUp_ = 0, pComp_ = 0;
    GLuint corner_ = 0, vbo_ = 0, vao_ = 0, cellVbo_ = 0, cellVao_ = 0, panelVbo_ = 0, panelVao_ = 0;
    // Two persistence pairs: the whole frame's, and the bare frame's (a break: the picture alone, its own phosphor).
    GLuint fbo_[4] = {}, tex_[4] = {};
    int cur_[2] = {};
    double accTime_[2] = {-1.0, -1.0};
    static constexpr int MIPS = 5;
    GLuint bFbo_[MIPS] = {}, bTex_[MIPS] = {};
    int bw_[MIPS] = {}, bh_[MIPS] = {};
    void targets();
    void freeTargets();
    mat4 vp_;
};
