#pragma once
// RAINY WINDOW: a night window pane, a city out of focus behind it, rain on the glass (see rainy.cpp).
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"

class RainyWorld : public World {
public:
    ~RainyWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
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

private:
    // ---- The pieces' tiles (instanced quads, board units).
    // x, y, half, mask | color, alpha | kind, progress, glint, seed | the beads' pattern origin at the tile's center
    struct CellInst { float a[4], b[4], c[4], d[4]; };
    std::vector<CellInst> cells_;
    int ids_[22][10] = {};
    // each tile's origin in the pattern of the beads on it (cell units): fixed to its piece (the falling piece's the
    // same as once it is locked: its beads neither slide as it falls nor change on the lock), carried down with its row
    float noise_[22][10][2] = {};
    static vec2 pieceShift(int id);
    float glint_[22][10] = {};
    float pool_[22][10] = {};  // water resting on a cell's top face (0..1)
    float poolShow_[22][10] = {}; // the pools as drawn, easing toward pool_
    int nextId_ = 1;
    void syncIds(const Game& g);
    void buildBoard(const Game& g);
    struct Melt { float x, y; int type, mask; float t, delay, nx, ny, drop; }; // a tile turning to water (a clear, game over)
    std::vector<Melt> melt_;

    // ---- The water on the glass (CPU): running and stuck drops, small beads, the mist.
    enum DropState { STUCK, RUN, SLIDE, GONE };
    struct Drop {
        float x, y, r;
        float vy = 0.f, vx = 0.f;
        DropState st = STUCK;
        float grow = 0.f;      // appearing 0..1
        float travel = 0.f;    // distance since the last trail bead
        float gap = 0.3f;      // distance to the next one
        float tx = 0.f;        // SLIDE: the x it slides to
        int row = 0;           // SLIDE: the row whose top face it slides on
        float wig = 0.f;       // meander phase
        float fade = 1.f;      // GONE: shrinking away
        bool merging = false;  // GONE: flowing into the drop that took it, at (mx, my)
        float mx = 0.f, my = 0.f;
        // what is drawn eases toward the simulation, so a drop never jumps: its radius, its stretch, an offset
        // left when it is set onto a piece's top
        float rv = -1.f, el = 0.f, oy = 0.f;
    };
    std::vector<Drop> drops_;
    struct Bead { float x, y, r, grow, dry, dryMax; }; // dry > 0: a trail bead drying away
    std::vector<Bead> beads_;
    std::vector<float> mist_;
    int mw_ = 0, mh_ = 0;
    float rainAcc_ = 0.f, stuckAcc_ = 0.f;
    void spawnBead(float x, float y, float r, float grow);
    bool spawnStuck(bool anywhere);
    void releaseRuns(int n, bool upper);
    void stepWater(const Game& g, float dt);
    bool occupied(const Game& g, int cx, int cy) const;
    float hudBox(int b, int k) const;
    float hudMask(float x, float y) const;
    void clearMist(float x, float y, float r);
    struct WInst { float a[4], b[4]; };   // x, y, r, elong | height scale
    std::vector<WInst> water_;
    void buildWater(const Game& g);

    // ---- The city out of focus: bokeh discs.
    struct Light {
        float x, y, r, base;  // board units, brightness
        int pal;              // palette slot 0..3
        float on = 1.f, onTo = 1.f;
        float vx = 0.f;       // cars drift
        bool bass = false;    // glows with the kicks of a peak
        float soft = 0.1f;
    };
    std::vector<Light> lights_;
    struct Lantern { float x, y, r, t, life; int type; float drop; }; // a quad: the rows' colors rising into the city
    std::vector<Lantern> lanterns_;
    struct BInst { float a[4], b[4]; };   // x, y, r, intensity | rgb, softness
    std::vector<BInst> bokeh_;
    void planCity();

    // ---- The HUD (its lettering: hudLine, the host letters it).
    void drawHud(const Game& g, const std::vector<HudRect>& panels);
    void hudInks(vec3& ink, vec3& halo, vec3& acc) const;
    std::vector<float> shapes_;
    void flushShapes();
    void disc(float cx, float cy, float r, const vec3& c, float a);

    // ---- The drop: the side panes shatter from the board out.
    void stepBreak(const MusicState& music, float wdt);
    void drawBreak(float seedU, const float* hudBoxes);
    float brkEnv_ = 0.f, brkAge_ = 0.f, brkOut_ = 1.f, brkDry_ = 0.f, brkBeat_ = 0.f; // presence, s since it, its end 0..1, the board dry, beats
    double brkBeat0_ = 0.0;
    // a shard: a polygon of a side pane around its center, its tilt on a spring, or falling
    struct Shard {
        std::vector<vec2> p;             // from its center
        vec2 c, out;                     // its center, the way out from the board
        float far = 0.f, seed = 0.f;     // its distance from the board
        vec2 lean, tilt, vtilt;          // the tilt it settles at, now, its speed
        float push = 0.f, vpush = 0.f;   // toward us
        float hit = -1.f, hitK = 0.f;    // the shock on its way: seconds left, strength
        float light = 0.f;
        int st = 0;                      // 0 in the pane, 1 falling, 2 gone
        vec2 pos, vel;
        float rot = 0.f, vrot = 0.f;
    };
    std::vector<Shard> shards_;
    int shardBeat_ = 0;
    void breakPanes();
    void stepShards(float dt);
    void drawShards();
    void breakUniforms(GLuint p, float seedU, const float* hudBoxes);
    GLuint progBroken_ = 0, progShard_ = 0, shardVao_ = 0, shardVbo_ = 0;
    ugl::Target brokenT_;

    // ---- GL.
    GLuint progSky_ = 0, progBokeh_ = 0, progBlur_ = 0, progWater_ = 0, progGlass_ = 0, progCell_ = 0, progFinal_ = 0,
           progShape_ = 0;
    GLuint quadVbo_ = 0, cellVao_ = 0, cellVbo_ = 0, waterVao_ = 0, waterVbo_ = 0, bokehVao_ = 0, bokehVbo_ = 0,
           shapeVao_ = 0, shapeVbo_ = 0, mistTexId_ = 0;
    ugl::Target cityT_, blurA_, blurB_, waterT_, sceneT_;
    mat4 vp_;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};

    // ---- Song, variant.
    int variant_ = 0;
    uint64_t seed_ = 1;
    vec3 sky(int i) const;       // 0 top, 1 bottom (linear)
    vec3 lamp(int i) const;      // the city's four light colors now (linear), between the variant's and the drop's
    vec3 tint(int i, float k = 0.f) const; // a piece's hue (linear); k: how far it has changed for the drop's color
    vec3 accent() const;

    // ---- Staging: continuous level 0 calm .. 2 peak.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    float energy_ = 0.5f;
    bool dropMode_ = false;
    float dev_ = 0.f;            // the drop's city colors 0..1
    float swell_ = 0.f;          // the drop's light swell
    float swellAim_ = 0.f;       // (what it swells to: in a tenth of a second, no longer at once)
    float waveT_ = -1.f;         // the drop's fade to its colors (s since the drop; -1: none)
    float kickIn_ = 0.f;
    double lastHalf_ = -1.0, lastBar_ = -1.0;
    float beatClock_ = 0.f;
    float time_ = 0.f, worldTime_ = 0.f;

    bool slowOn_ = false;
    float slow_ = 0.f;
    float overT_ = -1.f, over_ = 0.f;
    float dimT_ = 0.f;
    bool bare_ = false; // this frame is a break's: the window and the rain alone
    Bridge bridge_;
    Rng rng_{777};
};
