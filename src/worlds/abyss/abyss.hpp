#pragma once
// ABYSS: the deep sea, lit only by living things (see abyss.cpp).
#include <string>
#include <vector>

#include "world.hpp"
#include "worlds/abyss/creatures.hpp"

class AbyssWorld : public World {
public:
    ~AbyssWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float) override { inDrop_ = true; }
    void rehearseDrop(int k) override { creatures_.nextIs(k); }
    bool rehearseRare(int k) override { return creatures_.rare(k); }
    void dropEnd() override { inDrop_ = false; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override;
    void levelUp() override;
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool dropColors() const override { return true; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

    // The palette of a variant (linear RGB once loaded).
    struct Palette {
        vec3 deep, water, surf, glow, glow2, snow;
        vec3 piece[7];
    };

private:
    // ---- Instanced primitives.
    struct Tile { float a0[4], a1[4], a2[4], a3[4]; };   // see TILE_VS
    struct Sprite { float a0[4], a1[4], a2[4]; };        // see SPRITE_VS
    std::vector<Tile> tiles_;
    std::vector<Sprite> back_, fx_;                      // sprite layers (the well's glass, the effects)
    void tile(float x, float y, float hw, float hh, const vec3& c, float alpha, int kind, float age, int type,
              int mask, float scale = 1.f, float light = 1.f, float e2 = 0.f, float e3 = 0.f);
    // kind 0 soft dot, 3 thread (a..b), 4 photophore (a dot with a sharp core)
    void sprite(std::vector<Sprite>& out, int kind, vec2 a, vec2 b, float size, const vec3& c, float alpha,
                float p0 = 0.f, float p1 = 0.f);

    // ---- Scene parts.
    void simulate(float dt, float wdt);
    // (drop: how far it is to the drop's color, more light in it than in the others)
    vec3 jelly(int type, float drop) const { return blockColor(pal_.piece[type], type, drop) * (1.f + 0.4f * drop); }
    void buildBoard(const Game& game);
    void buildFx();
    void drawTiles(const std::vector<Tile>& v);
    void bloomAndPost(const Frame& f, GLuint fbo, float world);
    void setBoxes(GLuint prog) const;
    void drawWorld();
    void drawSprites(const std::vector<Sprite>& v);
    void drawPanels(const std::vector<HudRect>& panels);
    int pickVariant(const SongLook& look) const;

    // ---- The HUD's lettering (hudLine: the host letters it): a color of the scene as the post shows it.
    vec3 display(const vec3& linear) const;

    // ---- GL.
    GLuint progWorld_ = 0, progTile_ = 0, progSprite_ = 0, progShape_ = 0,
           progDown_ = 0, progUp_ = 0, progPost_ = 0;
    GLuint quadVbo_ = 0, tileVao_ = 0, tileVbo_ = 0, spriteVao_ = 0, spriteVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0;
    GLuint sceneFbo_ = 0, sceneTex_ = 0;
    static constexpr int BLOOM_MIPS = 6;
    GLuint bloomFbo_[BLOOM_MIPS] = {}, bloomTex_[BLOOM_MIPS] = {};
    int bloomW_[BLOOM_MIPS] = {}, bloomH_[BLOOM_MIPS] = {};
    void createTargets();
    void destroyTargets();
    mat4 vp_;
    vec2 viewC_{0, 0.4f}, viewH_{22, 12.4f};
    float px_ = 0.05f; // board units per pixel

    // ---- Song, variant, palette.
    int variant_ = 0;
    bool palSet_ = false;
    Palette pal_{};
    uint64_t seed_ = 0;
    AbyssCreatures creatures_;
    bool inDrop_ = false;

    // ---- Scene level: continuous 0 calm .. 2 peak.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;

    // ---- Music-driven state.
    float worldTime_ = 0.f;
    float flash_ = 0.f;
    float life_ = 0.f, peak_ = 0.f, rays_ = 1.f;
    float flashS_ = 0.f; // flash_ as shown (eased in)

    // ---- Effects.
    struct Spark { float x, y, vx, vy, t, life, delay, size; vec3 col; float twinkle; int kind; int type = -1; float drop = 0.f; }; // (type: a block's, 0.8 of its color in col; drop: World::thrownAt)
    std::vector<Spark> sparks_;
    struct Dying { float x, y, t, delay, out, vx, vy; int type, mask; bool sink; float drop = 0.f; };
    std::vector<Dying> dying_;
    // a cleared cell's jelly (type >= 0) or a tiny trailing bubble (type -1) rising in a bubble to the top, where it pops
    // ox, oy: a drawing offset left by a merge, eased back to zero; rd: the drawn radius, easing to r (a merge
    // never makes a bubble jump or pop)
    struct Bubble { float x, y, vx, vy, t, delay, r, seed, buoy; int type; float ox = 0.f, oy = 0.f, rd = 0.f, drop = 0.f; };
    std::vector<Bubble> bubbles_;
    float quadT_ = 99.f;

    // ---- Game state seen by the world.
    bool slowOn_ = false;
    float slow_ = 0.f, slowT_ = 0.f;
    float lureX_ = -15.f, lureY_ = -2.f;
    float overT_ = -1.f, over_ = 0.f;
    float dimT_ = 0.f;
    bool bare_ = false; // this frame is a break's: the sea alone, no well, no columns, no jelly blocks
    // around a song (Frame::setup / teardown): 1 at the surface .. 0 down in the deep; the living lights out (one by
    // one); the water closing to black
    float descent_ = 0.f, phaseOut_ = 0.f, closing_ = 0.f;
    Bridge bridge_;
    Rng rng_{4242};
};
