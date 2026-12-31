#pragma once
// ARCHITECT: the blocks of the cleared rows are thrown out of the well, lie in a heap on either side of it, and tower
// cranes take them there and build an arena round the well with them, over one song, on a green field (architect.cpp:
// the picture; works.cpp: the heaps, the cranes and what they lay; site.hpp: the plan; yard.hpp: the blocks' physics).
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"
#include "worlds/architect/day.hpp"
#include "worlds/architect/site.hpp"
#include "worlds/architect/yard.hpp"

class ArchitectWorld : public World {
public:
    ~ArchitectWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { dropMode_ = false; }
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    bool scalableScene() const override { return true; }
    bool splittableScene() const override { return true; }
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    using Q = arch_site::Q;
    using Part = arch_site::Part;
    // ---- Instances: one format for every solid (see shaders.hpp), one list per mesh.
    struct Inst { float a[4], b[4], c[4], d[4], e[4]; };
    std::vector<Inst> inst_[arch_site::MESH_COUNT];
    std::vector<Inst> blocks_;                     // the well's pieces (boxes, the board's camera)
    void push(const Part& p);
    void pushRaw(int mesh, const vec3& c, const vec3& s, const Q& q, int mat, const vec3& col);
    void pushBlock(const vec3& p, const Q& q, int type, float seed, float scale, float drop); // (drop: how much of the drop's color it has)

    // ---- The works (works.cpp): the plan, what is laid of it, the heaps.
    arch_site::Plan plan_;
    std::vector<Part> scenery_;
    arch_site::Palette pal_;
    int builtVariant_ = -1;
    void buildLand();
    struct Laid { int type = -1; float seed = 0.f; Q q; float drop = 0.f; }; // a place of the plan (type -1: nothing there yet)
    std::vector<Laid> laid_;
    struct BayState { int next = 0; bool taken = false; };  // the next of its places to lay; a crane is on it
    std::vector<BayState> bays_;
    int laidN_ = 0, brought_ = 0, broughtTo_[2] = {0, 0};   // the blocks laid; thrown out so far, in all and on each side
    arch_yard::Yard yard_;
    bool narrow_ = false;                          // the site for an upright screen: all of it nearer the well
    vec3 heapAt(int arm) const;                    // a heap's middle
    void newSite(int lines);                       // the bare court, the plan for the blocks of so many rows
    void layAtOnce(int blocks);                    // a still (test hook): so many blocks brought, laid but for the heaps
    void throwBlock(int x, int y, int type, float seed, float power, float drop = 0.f);
    void updateWorks(float dt, float workDt);
    float sinceThrow_ = 99.f, sink_ = 0.f;         // sink_: a new game, the works going back into the ground (0 .. 1)
    int siteLines_ = 0;                            // the rows the plan was made for
    bool newSong_ = false;                         // another song in the same world: a new site as soon as the picture is black
    int lastLines_ = -1;
    float rowAcc_ = 0.f;                           // (test hook: the rows sent by themselves)
    float p_ = 0.f;                                // how far the works are, 0 .. 1 (the hour follows it)
    void drawWorks();

    // ---- The cranes: two for each arm.
    struct Held {
        int type = 0, id = 0, slot = 0;
        float seed = 0.f, wait = 0.f, t = 0.f; // t: since the load left the heap (it follows `wait` later), then since it is let down
        vec3 p0, p;                 // where it was taken; where it is
        Q q0, q1, q;                // (q1: as it will lie)
        vec3 off;                   // its place on the hook, from the hook
        vec3 from; Q fromQ;         // as its letting down starts
        bool down = false;
        float drop = 0.f;           // how much of the drop's color it has: to its place in the building
    };
    struct Crane {
        int arm = 0;
        vec3 base; float mast = 24.f, jib = 28.f;
        float a = 0, av = 0, r = 12, rv = 0, h = 14, hv = 0;   // slew (radians), trolley, hook height
        float ta = 0, tr = 12, th = 14;
        float sx = 0, sz = 0, svx = 0, svz = 0;                 // the hook's sway
        vec3 lastT, lastV;
        bool primed = false;
        int bay = -1, phase = 0;
        float t = 0.f;              // in this phase
        vec3 from, to;              // over the heap, over the bay
        std::vector<Held> load;
        float hoist = 0.f;          // how high the hook has to go with it
        float beacon = 0.f;
    };
    Crane cranes_[4];
    void placeCranes();
    bool startJob(Crane& c);
    void hookOn(Crane& c);
    void updateCrane(Crane& c, float dt);
    void drawCranes();
    vec3 trolleyPos(const Crane& c) const;
    vec3 hookPos(const Crane& c) const;
    std::vector<int> free_;                        // (scratch) the heap's blocks a crane may take
    int heapCount(int arm) const;                  // the blocks lying there
    float reserve(int arm) const;                  // those the cranes leave there for now, so that a heap is always seen
    float rush_ = 0.f;                             // how pressed the cranes are, 0 .. 1 (1.5: the end)

    std::vector<float> glows_;                    // x y z size, r g b soft
    void glow(const vec3& p, float size, const vec3& col, float soft = 0.3f);

    // ---- The well.
    float seeds_[22][10] = {};
    void syncCells(const Game& g);
    void buildBoard(const Game& g);
    struct ClearCell { int x, y, type; float seed, t, delay, power, drop = 0.f; };
    std::vector<ClearCell> clearing_, lost_; // (lost_: a game over's stack)
    struct Dust { vec3 p, v; float t, life, size; };
    std::vector<Dust> dust_;
    std::vector<float> flat_;                     // soft quads in board space: x y z, r g b a, qx qy sx sy
    void quad(const vec3& c, float hw, float hh, const vec3& col, float a, float sx, float sy);
    void line(float x0, float y0, float x1, float y1, float z, float w, const vec3& col, float a);
    vec3 pieceCol(int type, float k) const; // k: how far it has changed for the drop's color
    float overT_ = -1.f;
    bool hardPending_ = false;

    // ---- The HUD (its lettering: hudLine, the host letters it).
    void drawHud(const std::vector<HudRect>& panels);
    void hudInks(vec3& ink, vec3& halo, vec3& accent) const;
    std::vector<float> shapes_;
    void flushShapes();
    const char* stageName() const;

    // ---- GL.
    GLuint progBg_ = 0, progInst_ = 0, progShadow_ = 0, progPre_ = 0, progDepth_ = 0, progPreGround_ = 0, progSsao_ = 0, progBlur_ = 0,
           progGlow_ = 0, progBlock_ = 0, progFlat_ = 0, progFinal_ = 0, progShape_ = 0, progPane_ = 0, progFrost_ = 0,
           progDof_ = 0, progDofComp_ = 0;
    GLuint paneVao_ = 0, paneVbo_ = 0;
    ugl::Target halfT_, frostA_, frostB_; // the panes' frosted glass: the world halved, quartered, blurred
    ugl::Target dofRes_, dofA_, dofB_;    // the depth of field: the world resolved, blurred at half resolution
    void drawPanes();
    GLuint meshVao_[arch_site::MESH_COUNT] = {}, meshVbo_[arch_site::MESH_COUNT] = {}, instVbo_[arch_site::MESH_COUNT] = {};
    int meshCount_[arch_site::MESH_COUNT] = {};
    GLuint blockVao_ = 0, blockVbo_ = 0;
    GLuint glowVao_ = 0, glowQuad_ = 0, glowVbo_ = 0, flatVao_ = 0, flatVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0;
    GLuint msFbo_ = 0, msColor_ = 0, msDepth_ = 0;
    scenesplit::Scene split_; // the scene's drawing over several frames (sceneSplit)
    ugl::Target lowT_;  // the scene at its share of the resolution (sceneScale), resolved
    ugl::MsTarget upT_; // it upscaled, the well and the pieces drawn over it at the full resolution
    int wW_ = 1, wH_ = 1;
    GLuint shadowFbo_ = 0, shadowTex_ = 0;
    GLuint preFbo_ = 0, prePos_ = 0, preNrm_ = 0, preDepth_ = 0;
    ugl::Target sceneT_, aoT_[2];
    int samples_ = 4, aoW_ = 1, aoH_ = 1;
    mat4 vp_, view_, proj_, invVp_, lightVp_;     // the world's camera
    vec3 eye_{0, 16, 50};
    mat4 bvp_;                                    // the board's (the layout's)
    vec3 beye_{0, 0, 40};
    float camSide_ = 0.f; // the camera a little aside, slowly (the well stays where it is: a shift lens)
    float camRise_ = 0.f; // the setup / teardown: the camera high and far, swung aside (0: its place; see render)
    void updateCamera();
    void drawInstances(GLuint prog, GLuint whole = 0);
    size_t whole_[arch_site::MESH_COUNT] = {}; // (a console: the instances with no hole in them, put first)
    GLuint progShadowW_ = 0, progPreW_ = 0, progDepthW_ = 0;

    // ---- Song, variant.
    int variant_ = 0;
    uint64_t seed_ = 1;
    vec3 backdrop() const;

    // ---- Staging: continuous level 0 calm .. 2 peak.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    float energy_ = 0.5f;
    bool dropMode_ = false;
    float swell_ = 0.f;
    arch_day::Day day_;      // the drop (day.hpp)
    float inkDark_ = 0.f;    // the HUD's inks: 0 the day's .. 1 the dusk's
    float time_ = 0.f, worldTime_ = 0.f;
    bool slowOn_ = false;
    float slow_ = 0.f, dimT_ = 0.f, night_ = 0.f;
    bool bare_ = false;
    Bridge bridge_;
    Rng rng_{77};
    const int shadowSize_ = gfx::shadowSize(4096); // its shadow map's size (OPTIONS > GRAPHICS > SHADOWS)
};
