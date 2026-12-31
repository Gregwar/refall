#pragma once
// PLANKS: wooden plank blocks in a white studio; every cell a solid block of three stained planks, and every cleared
// row pushes its planks out, Jenga style, to build a plank village of thin planks beside the well: a
// tower, a temple, a track with a train, a pagoda, a house (see planks.cpp).
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"
#include "worlds/planks/build.hpp"

class PlanksWorld : public World {
public:
    ~PlanksWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { dropMode_ = false; }
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void levelUp() override;
    void kick(float amount) override { kickIn_ = std::max(kickIn_, amount); }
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

private:
    using Q = planks_build::Q;
    // ---- Instances: one format for every plank, the board and the plinth (see shaders.hpp).
    struct Inst { float a[4], b[4], c[4], d[4], e[4]; };
    std::vector<Inst> inst_;
    size_t previewStart_ = 0, previewEnd_ = 0; // the previews (no shadow)
    void push(const vec3& c, const vec3& size, const Q& q, const vec3& tint, float tintK, float seed, float stack,
              float grain, float mat = 0.f, float glow = 0.f, float fog = 0.f);
    // A cell of the well: three thick planks laid flat (a unit block centered on c, scaled by sc, turned by q).
    void pushCell(const vec3& c, float sc, const Q& q, int type, float drop, float seed, float stack, float gap, int skipPlank = -1,
                  float glow = 0.f, float top = 0.f); // (top: the height a stack's cell is seen at, paler over the well's)
    vec3 cellPlankPos(int k, vec3* size, Q* q) const; // the cell's k-th plank (unit cell)
    int cellPlanks() const;

    // ---- The well.
    float seeds_[22][10] = {};
    float press_[22][10] = {}, pressV_[22][10] = {};
    float settle_[22][10] = {};   // since the cell locked (its courses settling)
    int lockCount_ = 0;
    void syncCells(const Game& g);
    void buildBoard(const Game& g);
    std::vector<float> flat_;     // the ghost's outline

    // ---- The village: each side's program of planks (build.hpp), the planks it has received.
    struct Slot {
        int state = 0;            // 0 waiting, 1 in flight, 2 placed
        float t = 0.f;            // since it landed
        int type = 0;
        bool painted = false;     // a quad's plank keeps its paint
        float drop = 0.f;         // how much of the drop's color it came with (World::thrownAt)
        float seed = 0.f;
    };
    std::vector<planks_build::PDef> prog_[2];
    std::vector<Slot> slots_[2];
    int reserved_[2] = {0, 0}, extras_[2] = {0, 0};
    float lastArrive_[2] = {0.f, 0.f};
    void resetVillage();
    void ensureProgram(int side, int n);
    planks_build::PDef placed(int side, int i, bool withMotion) const; // the plank's pose now
    void placeNow(int side, int type);
    float slotTintK(bool painted) const;
    void buildVillage();
    // the train: its position along the track (arc length), speed
    float trainS_ = 0.f, trainV_ = 0.f, trainDir_ = 1.f;
    bool trainBuilt() const;

    // ---- Planks in flight from a cleared row to the village, the row's other planks pushed back into the board.
    struct Flight {
        int side = 0, idx = 0, type = 0;
        bool painted = false;
        float drop = 0.f;         // how much of the drop's color it has
        vec3 p0{0, 0, 0}, runFrom{0, 0, 0}, slideTo{0, 0, 0};
        float t = 0.f, slideDur = 0.2f, runDur = 0.3f, arcDur = 1.2f, seed = 0.f, lane = -9.6f;
        int phase = 0;
    };
    std::vector<Flight> flights_;
    struct ClearCell { int x, y, type; float seed, t, delay, drop; };
    std::vector<ClearCell> clearing_;
    struct Fall { vec3 p, v; Q q0, q1; float t, delay, seed; int type; float sc; bool stackCell; float drop; };
    std::vector<Fall> falls_;    // game over: the stack's cells dropping into the plinth
    void updateFlights(float dt);
    int hookLines_ = 0;

    // ---- The village's game over: every plank topples, from the top down.
    struct Topple { vec3 p0, p1; Q q0, q1; int type; bool painted; float seed, delay, dur, t, drop; };
    std::vector<Topple> topple_;
    float toppleFade_ = 0.f;
    bool toppled_ = false;
    void toppleVillage();

    // ---- The HUD (its lettering: hudLine, the host letters it).
    void drawHud(const Game& g, const std::vector<HudRect>& panels);
    void hudInks(vec3& ink, vec3& halo, vec3& accent) const;
    std::vector<float> shapes_;
    void flushShapes();

    // ---- GL.
    GLuint progFirst_ = 0; // (a light machine's)
    GLuint progStudio_ = 0, progPlank_ = 0, progShadow_ = 0, progPre_ = 0, progPreTable_ = 0, progSsao_ = 0,
           progBlur_ = 0, progFlat_ = 0, progFinal_ = 0, progShape_ = 0;
    GLuint boxVbo_ = 0, boxVao_ = 0, instVbo_ = 0, flatVao_ = 0, flatVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0;
    GLuint msFbo_ = 0, msColor_ = 0, msDepth_ = 0;
    ugl::Target lowT_;  // the scene at its share of the resolution (sceneScale), resolved
    ugl::MsTarget upT_; // it upscaled, the well and the pieces drawn over it at the full resolution
    int wW_ = 1, wH_ = 1;
    GLuint shadowFbo_[2] = {0, 0}, shadowTex_[2] = {0, 0};
    GLuint preFbo_ = 0, prePos_ = 0, preNrm_ = 0, preDepth_ = 0;
    ugl::Target sceneT_, aoT_[2];
    int samples_ = 4;
    mat4 vp_, view_, proj_, invVp_, lightVp_[2];
    vec3 eye_{0, 5, 34}, eyeHome_{0, 5, 34}; // this frame's eye, the layout's (the setup and teardown move it)
    void drawPlanks(GLuint prog, bool shadow, size_t from = 0, size_t to = (size_t)-1); // (not shadow: the instances [from, to))
    size_t villageEnd_ = 0; // where the village's instances end (the board's after)

    // ---- Song, variant.
    int variant_ = 0;
    uint64_t seed_ = 1;
    vec3 pieceTint(int type, float k) const; // linear; k: how far it has changed for the drop's color
    vec3 backdrop() const;

    // ---- Staging: continuous level 0 calm .. 2 peak.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    float energy_ = 0.5f;
    bool dropMode_ = false;
    float dropRelease_ = 0.f;
    float swell_ = 0.f;
    float kickIn_ = 0.f;
    double lastHalf_ = -1.0;
    float beatClock_ = 0.f, beatLen_ = 0.5f;
    double beat_ = 0.0;
    bool hasBeat_ = false;
    float rippleT_ = 9.f, rippleA_ = 0.f;   // a wave running up the constructions
    // The drop's shake-up: in cycles of two bars, the village's planks burst off their builds, tumble in the air and
    // build them again, from the bottom up; every other time each lands in another plank's place (the colors mixed),
    // the next time back in its own. It stops once a cycle has put them all back in their own places after the drop.
    bool shake_ = false, songDrop_ = false;
    double shakeBeat0_ = 0.0;
    int shakeCycle_ = -1;
    float shakeU_ = 0.f;                     // within the cycle (0..1)
    std::vector<int> shakeFrom_[2], shakeTo_[2]; // a slot's plank: from / to which slot's place (-1: it stays)
    void shakeMap(int cycle, int side, std::vector<int>& out) const;
    void shakePose(int side, int i, planks_build::PDef& d) const;
    vec4 keepOut_[5];                        // the well, the HUD's columns and its corners' text on the screen (pixels): no plank thrown there
    bool keptOut(const vec3& p) const;       // a point that would show over one of them
    // each cycle its own dance in the air (0 a burst, 1 a whirlwind bursting open, 2 a ring turning in the sky, 3 a
    // firework), around a center for each side (placed clear of the well and the HUD) and its size
    int shakeMode_ = 0;
    vec3 shakeF_[2];
    float shakeR_[2] = {6.f, 6.f};
    float glowAll_ = 0.f;
    float time_ = 0.f, worldTime_ = 0.f;

    bool slowOn_ = false;
    float slow_ = 0.f;
    float overT_ = -1.f;
    float dimT_ = 0.f;
    bool bare_ = false;
    int lines_ = -1;
    Bridge bridge_;
    Rng rng_{91};
};
