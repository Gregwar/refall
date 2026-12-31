#pragma once
// FLUO: fluorescent paint splashed on a dark wall (see fluo.cpp).
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "world.hpp"

class FluoWorld : public World {
public:
    ~FluoWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    bool rehearseRare(int k) override { laidT_ = 0.f; return k < 1; } // (paint laid for good: the wall drawn over the one before)
    void dropEnd() override { inDrop_ = false; }
    void refresh(float strength) override { (void)strength; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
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
    // One instanced quad (the paint's strokes and the play share the layout: see shaders.hpp).
    struct Inst { float a0[4], a1[4], a2[4], a3[4]; };

    // A piece's paint, and its type: a drop's color takes its place.
    struct Tint { vec3 c; int type = 0; };

    // ---- Paint. A splash is a set of tapered strokes, each showing when the paint reaches it, and of runs dripping
    // from it; all of it is redrawn in the wet field while it moves, then laid for good in the persistent coat.
    struct Stroke {
        vec2 a, b;
        float ra, rb;
        float at, grow;   // when the paint gets there (s after the hit), how long it takes to be whole
        Tint color;
        float rough;
    };
    struct Run { vec2 p; float w, len, at, tau, seed; Tint color; };
    struct Splash {
        std::vector<Stroke> strokes;
        std::vector<Run> runs;
        float t = 0.f, end = 0.f;     // its clock, when all of it is still
        float birth = 0.f;
        int id = 0;                   // in the order they came
        float drop = 0.f, lands = 0.f; // how much of the drop's color it has (World::thrownAt: until it has struck the wall)
        vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f};
    };
    struct Fly {                      // a gob in flight from a cleared row to the wall
        vec2 a, ctrl, b;
        float t = 0.f, delay = 0.f, dur = 0.4f, r = 0.3f;
        Tint color;
        float drop = 0.f;
        float seed;
    };
    // ---- The drop: its waves of black light (how far each of the last three has gone, and the farthest), and the old
    // splashes hidden in the wall, shown where it is bare.
    float wave_[4] = {0.f, 0.f, 0.f, 0.f}, waveT_[3] = {-1.f, -1.f, -1.f}; // (waveT_: since they left; -1: not gone yet)
    int waves_ = 0;
    void layHidden();
    float lack_[2] = {0.f, 0.f}, lackTo_[2] = {0.f, 0.f}; // how bare each side was as the drop came (0 .. 1), eased
    float stay_ = 0.f;                // after the drop: what is left of the hidden splashes (stains, sinking)
    bool hiddenDue_ = false;
    uint64_t hiddenSeed_ = 1;

    float over_ = 0.f;                // after a game over: the wall cleaned soon
    struct Mark { vec2 p; float r, birth; }; // what was splashed lately, for the next one to find its place
    std::vector<Splash> splashes_;
    std::vector<Fly> flies_;
    std::vector<Mark> marks_;
    std::vector<Inst> wet_, wet2_;
    void add(Splash& s, vec2 a, vec2 b, float ra, float rb, float at, float grow, const Tint& c, float rough);
    void addRun(Splash& s, vec2 p, float w, float len, float at, const Tint& c);
    void ray(Splash& s, vec2 p, float ang, float len, float w, float at, float speed, const Tint& c, float sag);
    void spatter(Splash& s, vec2 p, float ang, float cone, float reach, int n, float size, float at, float speed, const Tint& c);
    void splash(vec2 c, vec2 dir, float R, const std::vector<Tint>& colors, float delay, float drop = 0.f);
    void whip(Splash& s, const std::function<vec2(float)>& path, float seconds, float W, int strands,
              const std::vector<Tint>& colors, float at, float threads);
    vec2 landing(float side, float y, float R);
    void burst(const std::vector<GameEvent::CellInfo>& cells, int lines, float delay0, float rowDelay);
    void updatePaint(float dt);
    static bool touch(const Splash& a, const Splash& b);
    void buildWet(const std::vector<const Splash*>& of, std::vector<Inst>& out) const;
    std::vector<Splash> laid_;        // just laid: still drawn wet over the coat as it was, that image giving way
    float laidT_ = 1.f;               // to the one with them laid (0 .. 1), so that nothing jumps
    int splashId_ = 0;
    void drawField(const ugl::Target& to, const std::vector<Inst>& q);
    void lay(const std::vector<const Splash*>& of, float birth);
    void clearPaint();
    float clock_ = 0.f;               // the wall's time (the paint's age)
    float side_ = 1.f;                // which side the next splash goes to

    // ---- Game over's cells, on until their gob leaves.
    struct Dying { int x, y, type, id; float t, delay, drop; };
    std::vector<Dying> dying_;

    // ---- Play.
    std::vector<Inst> play_;
    void cellInst(vec2 pos, float scale, int type, float drop, int mask, float alpha, float flash, bool ghost);
    void buildPlay(const Game& g, float t);
    void buildFlight();
    struct Speck { vec2 p, v; Tint color; float t, life, r, drop; };
    std::vector<Speck> specks_;

    void drawHud(const std::vector<HudRect>& panels, float mul);
    float hudMul_ = 1.f;

    // ---- GL.
    ugl::Lattice lattice_; // (a light machine's noises)
    GLuint progWall_ = 0, progField_ = 0, progStamp_ = 0, progGlow_ = 0, progBlur_ = 0, progComp_ = 0, progPlay_ = 0, progPanel_ = 0;
    GLuint quadVbo_ = 0, instVao_ = 0, instVbo_ = 0, panelVao_ = 0, panelVbo_ = 0;
    ugl::Target wall_[2], paint_[2], coat_[2], field_, field2_, glow_[2], flood_[2], hidden_[2];
    int cur_ = 0;                     // the persistent pair in use (the other: laid into)
    int wallKind_ = -1, wallCur_ = 0;
    float wallMix_ = 1.f;
    bool wallDirty_ = true, cleared_ = false, glowDirty_ = true;
    void setPaintTextures(GLuint prog, bool wet, bool before = false);
    mat4 vp_;
    vec2 viewC_{0, 0.4f}, viewH_{22, 12.4f};
    float px_ = 0.05f, glowAt_ = -9.f;

    // ---- Variant (colors eased toward it).
    int variant_ = 0;
    bool palSet_ = false;
    vec3 wallA_{0.f}, wallB_{0.f}, uvTint_{0.f}, text_{1.f}, accent_{1.f};
    vec3 piece_[7];
    Tint pieceTint(int type) const { return {piece_[type < 0 ? 0 : type > 6 ? 6 : type], type}; }
    vec3 now(const Tint& c, float k) const { return blockColor(c.c, c.type, k); } // k: how far it has changed for the drop's color

    // ---- Level and drop.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    bool inDrop_ = false;
    DropMove move_;
    double hitBeat_ = 0.0;            // the beat of the hit
    float dropT_ = 0.f;
    float lampT_ = 0.f, light_ = 1.f, slow_ = 0.f, time_ = 0.f, dimT_ = 0.f, wipe_ = 0.f, bpm_ = 120.f;
    bool slowOn_ = false, cleanedForEntry_ = false;

    // ---- Board bookkeeping: which piece each cell came from (one piece = one shape) and when it locked.
    struct PCell { int id = -1, type = -1; float lockT = -9.f; };
    PCell cells_[Game::H][Game::W];
    int pieceCounter_ = 1;
    float hardK_ = 0.f;
    int maskAt(const Game& g, int x, int y) const;
    void adoptUnknown(const Game& g);

    Bridge bridge_;
    Rng rng_{90210};
};
