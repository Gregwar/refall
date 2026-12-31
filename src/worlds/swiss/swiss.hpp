#pragma once
// SWISS POSTER: a travel poster that is a real country, a little red train living in it (see swiss.cpp).
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "world.hpp"
#include "worlds/swiss/posters.hpp"
#include "worlds/swiss/landscape.hpp"

class SwissWorld : public World {
public:
    ~SwissWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void refresh(float strength) override { (void)strength; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    bool scalableScene() const override { return true; }
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;
    HudInk hudInk(const HudText& h) override;

private:
    const swiss::Poster& poster() const { return swiss::POSTERS[variant_]; }

    // ---- Flat shapes (pixels): rectangles, rounded plates, discs, each clipped to a rectangle.
    struct Shape { float r[4], c[4], k[4], clip[4]; };
    std::vector<Shape> shapes_, rules_;
    void rectPx(float x0, float y0, float x1, float y1, const vec3& c, float a);
    void rectPxClip(float x0, float y0, float x1, float y1, const vec3& c, float a, const float clip[4]);
    void rectB(float x0, float y0, float x1, float y1, const vec3& c, float a); // board units (y up)
    void plateB(float x0, float y0, float x1, float y1, float radius, const vec3& c, float a);
    void discB(float cx, float cy, float r, const vec3& c, float a);
    void flushShapes();
    vec2 px(float x, float y) const; // board -> pixels
    float unitPx_ = 45.f;            // pixels per board unit

    // ---- The railway (railway.cpp): the train, what joins it, the camera.
    struct Pose { vec3 eye, look; float fov = 38.f; };
    // A coach: its paint (a row's ten cells), how far behind the engine it runs; `join` counts up from the clear that sent it: it
    // flies from the well to its place in the train, drops on the rails at JOIN_S.
    // (drop: how much of the drop's colors its paint has, World::thrownAt)
    struct Coach { float a = 0.f, b = 0.f, off = 0.f, join = 99.f, side = 1.f, y = 0.f, drop = 0.f; };
    struct Puff { vec3 p, v; float t, size; };
    struct Balloon { float a, b; vec3 at; float t, drop; };
    static constexpr float JOIN_S = 1.35f;
    std::vector<Coach> coaches_;
    std::vector<Puff> puffs_;
    std::vector<Balloon> balloons_;
    int balloonAt_ = 0;
    float s_ = 60.f, v_ = 4.5f;      // the engine along the line, its speed
    float hop_ = -1.f;               // the train taken elsewhere: it folds away, comes out again where it is due
    bool placed_ = false;
    bool due_ = false;               // on its way to the mouth, `late_` behind its time
    float late_ = 0.f;
    double puffBeat_ = 0.0;
    DropMove dm_;
    float ride_ = 0.f, rideFrom_ = 0.f, rideBack_ = -1.f; // the camera's share: 0 the composed view .. 1 with the train
    std::vector<Pose> chase_[2];     // the camera's place for each half unit of the line (from CHASE_D0)
    void layChase();
    Pose chaseAt(float s) const;
    std::vector<Pose> views_;
    int view_ = 0;
    float viewT_ = 0.f, viewMove_ = 1.f;
    Pose from_, pose_, shown_;       // the composed view: where it left from, where it is; the camera drawn
    void composeViews();
    void nextView(int to);
    int lastLines_ = 0;
    void trainOf(int coaches);       // a train to start with
    bool joinTrain(const GameEvent& ev);
    float place(int coach) const { return 2.75f + 2.5f * coach; }
    int bestPlace(float& side) const; // where in the train a coach is best seen joining it
    void moveTrain(const MusicState& m, bool playing, float dt, float sdt);
    void moveCamera(const MusicState& m, float dt, float sdt);
    float shows(int view) const;
    mat4 viewOf(const Pose& p) const;
    bool inWorld(const mat4& vp, const vec3& p, vec2& board) const; // a place of the country in board units

    // ---- The country (country.cpp).
    struct Buf { GLuint vao = 0, vbo = 0, ibo = 0; int n = 0; };
    Buf land_, built_, tunnel_, clouds_;
    enum Toy { T_FIR, T_LOCO, T_COACH, T_BALLOON, T_PUFF, T_BOAT, TOYS };
    Buf toy_[TOYS];
    GLuint toyVbo_[TOYS] = {};
    std::vector<swiss::Inst> many_[TOYS];
    GLuint glintVao_ = 0, glintVbo_ = 0;
    int glints_ = 0;
    GLuint progWorld_ = 0, progMany_ = 0, progSky_ = 0, progLake_ = 0, progDepth_ = 0, progDepthMany_ = 0;
    GLuint shadowFbo_ = 0, shadowTex_ = 0, trainFbo_ = 0, trainTex_ = 0;
    int shadowN_ = 0, trainN_ = 0;
    bool light_ = false, shadowLaid_ = false;
    mat4 lightVP_{}, trainVP_{}, worldVP_{};
    ugl::MsTarget worldMs_;
    ugl::Target worldT_;
    int wW_ = 1, wH_ = 1;
    float sink_[5] = {};
    float dusk_ = 0.f;
    vec3 tones_[swiss::MAT_COUNT * 3];
    void mix();                      // the poster's inks, material by material
    bool initCountry();
    void freeCountry();
    void layShadows();               // the country's own: once
    void fillTrain();
    void trainShadow();
    void drawCountry(GLuint fbo);
    void dress(GLuint prog, const mat4& vp, bool mirror);
    void drawMany(int toy);

    // ---- Pieces: one id per piece (its cells merge into one flat shape).
    int ids_[22][10] = {};
    int nextId_ = 1;
    void syncIds(const Game& g);
    struct Wipe { float y; int type[10], mask[10]; float t, delay, dir, drop[10]; };
    std::vector<Wipe> wipes_;
    vec3 pieceColor(int type, float drop = 0.f) const; // (drop: how far it has changed for the drop's color)
    void drawCell(float x, float y, float half, int mask, const vec3& c, float a, bool snap = true);
    void drawRule(float x, float y, float half, int mask, float in, float th, const vec3& c, float a);
    void drawPiece(float x, float y, float half, int mask, int type, float drop, float a);
    float toInk_ = 0.f;              // the bridge: the pieces in its ink
    void drawBoard(const Game& g);

    // ---- GL.
    GLuint progShape_ = 0;
    GLuint quadVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0;
    mat4 vp_;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};

    // ---- Song, variant.
    int variant_ = 0;
    uint64_t seed_ = 1;

    // ---- Staging.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f;
    float time_ = 0.f, sceneT_ = 0.f;
    double beat_ = 0.0;
    bool inDrop_ = false;
    bool slowOn_ = false;
    float slow_ = 0.f;
    float overT_ = -1.f;
    bool upright_ = false;
    bool bare_ = false; // this frame is the world alone (a break): the country, no game, no panel
    float dimT_ = 0.f;
    Bridge bridge_;
    Rng rng_{4242};
};
