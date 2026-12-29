#pragma once
// MIRROR: glass cubes in a liminal room, among floating mirrors that reflect them (see mirror.cpp).
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "universe.hpp"

class MirrorUniverse : public Universe {
public:
    ~MirrorUniverse() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void refresh(float strength) override;
    void levelUp() override { sheen(0, 0.8f); }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    bool scalableWorld() const override { return true; }
    int wW_ = 1, wH_ = 1; // the room's buffer (the world's share of the resolution)
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    struct Inst { float pos[4], rot[4], tint[4], fx[4]; };
    // the glass's light: each column's color and height
    float colLight_[Game::W * 4] = {};
    bool colInit_ = false;   // (the column lights eased from the second frame on)
    float lightDt_ = 0.f;
    float spawnT_ = 9.f, lastPieceY_ = -99.f;      // since the piece came in; its height the frame before
    float fall_[16] = {};    // the falling piece's cubes, for the mirrors
    vec3 fallTint_{0.f};
    std::vector<Inst> world_, ui_; // ui_: the ghost, the previews
    void cube(std::vector<Inst>& out, const vec3& c, float half, const float q[4], const vec3& tint, float kind,
              float alpha, float flash, float frost);
    void buildCubes(const Game& g);
    vec3 tintOf(int t) const;
    vec3 bich_[2] = {vec3(1.f), vec3(1.f)};   // the drop's two colors (eased), how far the pieces have turned to them
    vec3 pair_[2] = {vec3(1.f), vec3(1.f)};   // the same, as the variant has them
    float bichK_ = 0.f;

    // ---- The mirrors: two a side (left 0, 1; right 2, 3), the first of each pair the one that comes to the front.
    static constexpr int MIRRORS = 4;
    struct Mirror {
        vec3 c, r, u, n;
        float sheenT = 9.f, sheenAmp = 0.f;
    };
    Mirror mir_[MIRRORS];
    double path_ = 0.0;        // their drift
    float spinT_ = 9.f;        // a quad: each mirror turns once around, one after the other
    float reach_ = 0.f;        // the drift's width (the music's energy, smoothed)
    float arrive_ = 1.f, leave_ = 0.f; // the setup floats the mirrors down into place, the teardown lifts them away
    float lit_ = 1.f;          // the setup / teardown: the room's lights coming up, going down
    void updateMirrors(float dt, float wdt);
    void sheen(int i, float amp);
    vec3 edgeAt(int side, double beat) const; // the light in the glass's edges at a beat of the song

    // ---- Clears: shards of glass drifting back and dissolving.
    struct Shard { vec3 p, v, axis, tint; float spin, ang, t, life, size, delay; int col, row; }; // (col, row: its cube's, -1 but for one of its shards)
    std::vector<Shard> shards_;
    float overT_ = -1.f;
    int overTop_ = 0;

    // ---- The HUD's panels (its lettering: hudLine, the host letters it).
    void drawHud(const std::vector<HudRect>& panels);

    // ---- GL.
    GLuint progRoom_ = 0, progCube_ = 0, progCopy_ = 0, progMirror_ = 0, progFinal_ = 0, progPanel_ = 0;
    GLuint cubeVao_ = 0, cubeVbo_ = 0, instVbo_ = 0, panelVao_ = 0, panelVbo_ = 0;
    GLuint boardTex_ = 0, boardLin_ = 0; // the board's glass (nearest; filtered, for the glow)
    int cubeVerts_ = 0;
    GLuint msFbo_ = 0, msColor_ = 0, msDepth_ = 0;
    ugl::Target roomT_, sceneT_;
    mat4 vp_;
    vec3 eye_;
    float tanH_ = 0.34f;
    bool upright_ = false;     // an upright screen: one pair of mirrors, over the well
    void drawCubes(const std::vector<Inst>& v);

    // ---- Variant, lights (eased).
    int variant_ = 0;
    bool palSet_ = false;
    vec3 keyCol_, washA_, washB_, washT_, openA_, openB_, haze_, floor_, panelCol_;

    // ---- Level, drop, music.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    DropMove move_;            // the drop: the mirrors come face to face
    float dropK_ = 0.f;        // its light (0 .. 1)
    float lightIn_ = 0.f;      // beats since the light came into the corridor
    double beat_ = 0.0;        // the song's beats, or the clock's
    float emit_ = 0.35f, glow_ = 1.f; // the cubes' own light, its pools in the room
    float energy_ = 0.4f;
    float slow_ = 0.f;
    bool slowOn_ = false;
    float time_ = 0.f;
    float dimT_ = 0.f;
    bool bare_ = false;
    Bridge bridge_;
    Rng rng_{4242};
};
