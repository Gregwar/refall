#pragma once
// CELESTIAL OCEAN: a night ocean under space, lit by one world that hangs over it (see skyocean.cpp).
#include <string>
#include <vector>

#include "ugl.hpp"
#include "universe.hpp"

class SkyOceanUniverse : public Universe {
public:
    ~SkyOceanUniverse() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override { (void)strength; dropHit_ = true; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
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
    bool dropHit_ = false, inDrop_ = false, slowOn_ = false;
    float slow_ = 0.f, over_ = 0.f, overT_ = -1.f, dim_ = 0.f, fade_ = 1.f;
    float setup_ = 1.f, down_ = 0.f; // Frame::setup, teardown
    Bridge bridge_;
    void stage(const Frame& f, float dt, float wdt);

    // ---- The ocean
    float sea_ = 0.8f;             // how high it runs
    float clock_ = 0.f;            // the waves' own clock
    float turn_ = 0.f, turnV_ = 0.f; // the stars' slow turn
    float move_ = 0.f, moveV_ = 0.f; // the drop's great swell: 0 .. 1
    float gather_ = 0.f;           // drawn in, just before it
    float roll_ = 0.f;             // its place, in turns of eight beats
    double hitBeat_ = 0.0;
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
    struct Fading { float x, y; int type, mask; float t; Tag tag; };
    std::vector<Fading> fading_, overCells_;
    void cell(float x, float y, float half, int mask, int type, float alpha, int mode, float erase, float drain, Tag t);
    void buildBoard(const Game& g);
    void drawPanels(const std::vector<HudRect>& panels);

    vec3 piece_[7], veilC_, railC_, inkC_, accentC_; // linear, easing to a new song's
    bool colorsSet_ = false;
    GLuint quadVbo_ = 0, cellVao_ = 0, cellVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0;
    GLuint progVeil_ = 0, progCell_ = 0, progShape_ = 0, progPost_ = 0;
    text::Lettering lettering_[2];
};
