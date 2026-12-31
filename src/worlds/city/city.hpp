#pragma once
// CITY: a dark city at night, the well the front of a skyscraper whose windows are the cells (see city.cpp).
#include <vector>

#include "ugl.hpp"
#include "world.hpp"

class CityWorld : public World {
public:
    ~CityWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { inDrop_ = false; }
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void levelUp() override { refresh(1.f); }
    void render(const Frame& f, GLuint fbo) override;
    TransitionHints hints() const override;
    HudInk hudInk(const HudText& h) override;
    bool dropColors() const override { return true; }
    vec3 pieceLight(int type, float k, float& on) const; // a room's light; k: how far it has changed for the drop's (it goes out, and on again: `on`)
    bool scalableScene() const override { return true; }
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }

private:
    // ---- What is built: instances of a few shapes, cut in floors so that a tower can wring itself.
    enum Shape { BLOCK, BOX, PYRAMID, CONE, DOME, TREE, SHAPES };
    struct Inst { float a[24]; };
    std::vector<Inst> things_[SHAPES];
    int first_[SHAPES] = {}, count_[SHAPES] = {};
    struct Dot { float a[12]; };
    std::vector<Dot> dots_, solids_;
    void dot(const vec3& p, float r, const vec3& c, float a, int shape = 0, const vec3& half = vec3(0.f));

    struct Tower {
        float x = 0.f, z = 0.f, hw = 5.f, hd = 4.f; // its middle
        float floors = 20.f, seed = 0.f, lit = 0.4f;
        int style = 0, crown = 0, stone = 0, tiers = 0;
        float far = 0.f, phase = 0.f;
        bool line = false; // one of those whose edges are lit in a drop
        // live
        float twist = 0.f, edge = 0.f; // how far up its edges are lit
    };
    std::vector<Tower> towers_;
    void plan();
    Inst& put(Shape s, const vec3& foot, float yaw, const vec3& size, float seed, const vec3& col, int kind);
    void build(Tower& t);
    void outline(float x, float y, float z, float hw, float h, float thin, float seed);
    void dance(float dt);
    void buildScene();
    const Tower* now_ = nullptr; // the tower being built (its twist, for put)
    float nowH_ = 1.f;

    // ---- A cleared floor's light, on its way up the well's tower.
    struct Rise { float y = 0.f, t = 99.f, k = 0.f; };
    Rise rises_[4];
    int nextRise_ = 0;

    // ---- The board's windows: what each shows, eased.
    struct Lit { vec3 c; float on = 0.f, right = 0.f, up = 0.f, corner = 0.f, ghost = 0.f, hold = 0.f; };
    Lit lit_[Game::H][Game::W];
    vec3 ghostC_;
    void updateWindows(const Game* game, float dt); // null: no game
    GLuint cellsTex_ = 0, linksTex_ = 0;
    struct Cell_ { float a[8]; };
    std::vector<Cell_> cells_;
    void previews(const Game& g);

    // ---- GL.
    GLuint progThing_ = 0, progMirror_ = 0, progDepth_ = 0, progMirrorDepth_ = 0, progSky_ = 0, progGround_ = 0, progTower_ = 0, progCell_ = 0, progDot_ = 0, progDown_ = 0,
           progBlur_ = 0, progFinal_ = 0, progRing_ = 0, progPlain_ = 0;
    GLuint shapeVbo_ = 0, instVbo_ = 0, thingVao_ = 0, dotVao_ = 0, dotVbo_ = 0, cellVao_ = 0, emptyVao_ = 0;
    ugl::MsTarget ms_;
    ugl::Target scene_, refl_, bloomA_, bloomB_, bloomC_, bloomD_;
    bool low_ = false;
    vec2 viewC_, viewH_;
    vec3 eye_;
    mat4 vp_, inv_;
    void common(GLuint p, bool mirror);
    void drawThings();
    void drawDots(const std::vector<Dot>& d, bool mirror);
    vec2 toScreen(const vec3& p) const;

    int variant_ = 0;
    float lv_ = 1.f, lvTo_ = 1.f, lvRate_ = 1.f;
    bool inDrop_ = false, slowOn_ = false;
    float out_ = 0.f; // how many of the city's windows are out already, a drop coming
    float dropT_ = 99.f, party_ = 0.f;
    float slow_ = 0.f, over_ = 0.f, dimT_ = 0.f, time_ = 0.f, setup_ = 1.f, teardown_ = 0.f;
    float drive_ = 0.f, train_ = 0.f; // clocks of what moves
    double beat_ = 0.0;
    Bridge bridge_;
    Rng rng_{9091};
};
