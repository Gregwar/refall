#pragma once
// LOST PANDA: a little panda's way home, cut out of coloured paper (see lostpanda.cpp).
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ugl.hpp"
#include "universe.hpp"

class LostPandaUniverse : public Universe {
public:
    ~LostPandaUniverse() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { dropMode_ = false; }
    void refresh(float strength) override { swell_ = std::max(swell_, 0.3f * strength); }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    bool scalableWorld() const override { return true; }
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;
    HudInk hudInk(const HudText& h) override;

    // A puppet's pose: every value eased toward its target, never set abruptly.
    struct Pose {
        float turn = 0.6f, walk = 0, phase = 0, sit = 0, mood = 0.3f, tilt = 0, hop = 0, lean = 0, blink = 0, joy = 0, surprise = 0,
              munch = 0, arms = 0, wipe = 0, tear = 0, hug = 0, lookX = 0.5f, lookY = 0, breath = 0, climb = 0;
        float earN = 0, earF = 0, earVN = 0, earVF = 0; // the ears' springs
        float blinkT = 2.f, blinkAge = 9.f;
    };

private:
    // ---- The way home: P the cub's place along it (its world x), C the camera's, camY_ its height.
    double P_ = 0.0, C_ = 0.0, camV_ = 0.0, vel_ = 0.0, stroll_ = 0.0, lineTarget_ = 0.0, trainX_ = -1000.0;
    float camY_ = 0.f, viewY_ = 0.f;
    enum { T_AWAY, T_ARRIVE, T_WAIT, T_RIDE, T_TERM, T_LEAVE, T_GONE };
    int train_ = T_AWAY;
    float rideS() const;
    float trainT_ = 0.f, door_ = 0.f, leaveT_ = 0.f, rideT_ = 0.f, noticeT_ = 0.f, arriveT_ = 0.f, lineDelay_ = 0.f;
    float lines_ = 0, linesShown_ = -1, linesWalk_ = 0; // paceLines(): 50 at scene completion
    bool placed_ = false;
    float xP_ = -16.f, kidH_ = 5.f, famS_ = 1.f, kidEndX_ = 12.f, momEndX_ = 15.f, dadEndX_ = 18.f;
    double pEnd_ = 1500.0;
    int stageAt_ = 0;
    std::string stageName_;
    void travel(const Frame& f, float wdt);

    // ---- The puppets' life.
    Pose kid_, mom_, dad_;
    int act_ = 0;
    float actT_ = 0.f, actDur_ = 3.f, joy_ = 0.f, reunion_ = 0.f, speed_ = 0.f, watch_ = 0.f;
    bool travelling_ = false;
    void chooseAct(float mood, int stage, bool home);
    void updateKid(float dt, float mood);
    void updatePose(Pose& p, float dt, const Pose& target, float rate);

    // ---- The birds: a cleared row folds itself into a paper bird that keeps the cub company for the rest of the way.
    struct Bird {
        vec2 p{0, 0}, v{0, 0}; // from the cub's head (board units)
        float age = 0.f, flap = 0.f, seed = 0.f, size = 0.4f, out = 0.f, face = 1.f, perch = 0.f;
        vec3 col{1.f};
    };
    std::vector<Bird> birds_;
    void updateBirds(float dt);
    struct Scrap { vec2 p{0, 0}, v{0, 0}; float age = 0.f, life = 1.f, size = 0.1f, turn = 0.f, spin = 0.f; vec3 col{1.f}; int mode = 4; };
    std::vector<Scrap> scraps_, hearts_;
    float heartT_ = 0.f;

    // ---- Pieces.
    struct CellInst { float a[4], b[4], c[4]; };
    std::vector<CellInst> cells_;
    void cell(float x, float y, float size, int mask, int type, float alpha, int mode, float fold = 0.f, float flash = 0.f);
    void buildBoard(const Game& g);
    struct Fading { float x, y; int type, mask; float t; };
    std::vector<Fading> fading_;
    struct SpriteInst { float a[4], b[4], c[4]; };
    std::vector<SpriteInst> sprites_;
    void sprite(vec2 p, float size, const vec3& col, float alpha, int mode, float turn = 0.f, float flap = 0.f);
    void drawSprites(const mat4& vp);

    // ---- The sheets.
    struct Lay { float k, haze, shadow, soft, dx, dy, blur, grain, alpha; };
    void sheetUniforms(GLuint prog, float k);
    void beginSheet(GLuint prog, float k);
    void lay(const Lay& l);
    void drawPanda(const Pose& p, vec2 feet, float h, float face, float adult, float alpha, const vec3& light, float roll);
    void drawHud(const std::vector<HudRect>& panels);
    GLuint progSky_ = 0, progFar_ = 0, progMid_ = 0, progNear_ = 0, progStage_ = 0, progCars_ = 0, progFront_ = 0, progDream_ = 0, progLay_ = 0,
           progPanda_ = 0, progSprite_ = 0, progWeather_ = 0, progCell_ = 0, progPost_ = 0, progShape_ = 0;
    GLuint quadVbo_ = 0, spriteVao_ = 0, spriteVbo_ = 0, cellVao_ = 0, cellVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0, fibre_ = 0;
    ugl::Target sheet_, soft_, world_, back_;
    void backMips();
    mat4 vp_, vpWorld_;       // the board's view; the scenery's (lifted by lift_ on an upright phone: the way under the well)
    float lift_ = 0.f;
    vec2 viewC_{0, 0}, viewH_{21, 11.9f};
    vec3 disc_{15.6f, 2.f, 4.f};                 // the drop's moon: center, radius
    float pxPerUnit_ = 20.f;

    // ---- The hour and the light at the camera's place.
    struct Look;
    std::unique_ptr<Look> look_;
    void dreamLook(Look& l) const; // the drop's light, the scene's own brightness kept
    void drawDream(int plane);
    float climbY() const;                        // how high its bamboo has taken the cub
    text::Lettering lettering_;

    // ---- Song, staging.
    int variant_ = 0;
    uint64_t seed_ = 1;
    int level_ = 1;
    bool hasLevel_ = false, dropMode_ = false, wasDrop_ = false, slowOn_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    float swell_ = 0.f, slow_ = 0.f, overT_ = -1.f, over_ = 0.f, dimT_ = 0.f, time_ = 0.f, fade_ = 1.f;
    float dream_ = 0.f, dreamT_ = 0.f, dreamBeat_ = 0.f; // the drop: how much of it, since its start, its beats
    float fold_ = 0.f;                                   // the scenery folded flat (the setup, the teardown, the drop)
    bool inMoon_ = true;                                 // the family is in the drop's moon (not once it is there)
    double ownBeat_ = 0.0, dropBeat0_ = 0.0, beat_ = 0.0;
    Bridge bridge_;
    Rng rng_{4242};
};
