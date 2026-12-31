#pragma once
// ISLANDS: one continuous flight over an endless tropical archipelago, like drone footage, behind the well; in the drops
// the camera dives and explores under the water (under.cpp); the pieces painted shells (see islands.cpp).
#include <memory>
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"
#include "worlds/islands/reef.hpp"
#include "worlds/islands/archipelago.hpp"

class IslandsWorld : public World {
public:
    ~IslandsWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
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
    using Inst = isl::Inst;
    // ---- The world.
    std::unique_ptr<isl::Archipelago> archipelago_;
    int builtVariant_ = -1;
    void buildWorld();
    void uploadMeshes();

    // ---- The flight: the camera rides the route, its altitude, speed, heading and bank on critically damped
    // springs (smooth to the second order), from the music and what is ahead.
    struct Spring {
        float x = 0.f, v = 0.f;
        void step(float target, float omega, float dt);
    };
    double s_ = 0.0;                       // along the route
    Spring logAlt_, speed_, yawOff_, pitch_, bank_;
    float alt_ = 60.f, yaw_ = 0.f, vel_ = 20.f;
    float calmPhase_ = 0.f, cruisePhase_ = 0.f, heroW_ = 0.f, offTgt_ = 0.f;
    bool camInit_ = false;
    vec3 eye_{0, 60, 0}, fwd_{1, 0, 0}, up_{0, 1, 0}, right_{0, 0, 1};
    float curv_ = 0.f, near_ = 0.5f, far_ = 40000.f, fov_ = 50.f;
    void fly(float dt, float wdt, const std::string& section);
    float floorAhead(const vec3& from, float yaw, float v, float& hard) const;
    float tgtPrev_ = 0.f, tgtVel_ = 0.f;   // the floor ahead (log) last frame, its rate
    Spring hardS_;                         // the least altitude now (see floorAhead), eased in
    float clear_ = 60.f;                   // the eye's height over the ground (and what stands on it) under it

    mat4 view_, proj_, vp_, invVp_;
    mat4 bvp_;                             // the board's (the layout's)
    vec3 beye_;                            // its eye (board space)

    // ---- Life: boats, the seaplane, the birds, the clouds, the lanterns.
    struct Boat {
        int kind = 0;                      // 0 sailboat, 1 catamaran, 2 speedboat, 3 kayak
        vec3 p{0, 0, 0};
        float head = 0, speed = 0, cruise = 0, turn = 0, phase = 0, len = 10, beam = 3, age = 0;
        vec3 col{1, 1, 1};
        int stripe = 0;
        bool moored = false;
        // the fleet (the boats the cleared rows launched): its place along the route, its sails
        float scale = 1.f, unfurl = 1.f, sailCode = 0.f, latN = 0.f, latOff = 0.f, appear = 1.f, sink = 0.f, launchT = 99.f;
        vec3 sailCol{1, 1, 1}, jibCol{1, 1, 1}, launchP{0, 0, 0}, prevP{0, 0, 0};
        float prevS = -1.f;                // (the pop check, REFALL_ISLANDS_POPCHECK)
        double sb = 0.0;
        bool big = false, place = false;   // (place: put it at its place in the fleet, unseen)
        // the helm: its size as drawn (fully grown), the course it wants and the one it steers, how much of the
        // water ahead is open on that one, the open run on its present heading, the next look around
        float size = 1.f, goal = 0.f, want = 0.f, open = 1.f, ahead = 1e9f, plan = 0.f;
        float check = 0.f;                 // the next look at the water under it (and at its place in the fleet)
    };
    std::vector<Boat> boats_;
    std::vector<Boat> fleet_;
    float spread_ = 1.f;
    void launchBoat(const std::vector<int>& types, bool big);
    void updateFleet(float dt);
    void popCheck(std::vector<Boat>& list, const char* what, float dt);
    vec3 seaPointInBand(int side, float dist) const;
    void releaseFlockAt(const vec3& c, int n);
    void updateBoats(float dt);
    void spawnBoat(bool initial);
    // keeping to open water (the land and what stands in it): a hull's footprint, a course's free run, the helm
    bool seaClear(float x, float z, float r, float depth) const;
    bool aground(const Boat& b) const;
    float seaRun(const Boat& b, float head, float look, float keep) const;
    std::vector<vec3> track_;              // the camera's track ahead (the fleet keeps off it)
    float trackDist(const vec3& q, vec3* nearest = nullptr) const;
    void steer(Boat& b, float goal, float cruise, float keep, float dt);
    void boatParts(const Boat& b);
    float boatTop(const Boat& b, float* reach = nullptr) const;
    struct Plane { bool on = false; vec3 p{0, 0, 0}, v{0, 0, 0}; float bank = 0, t = 0; } plane_;
    float planeWait_ = 15.f;
    void updatePlane(float dt);
    struct Bird { vec3 off{0, 0, 0}; float phase = 0, glide = 0, size = 1; };
    struct Flock {
        vec3 c{0, 0, 0}, v{0, 0, 0};
        float age = 0, life = 10, scale = 1;
        bool frigate = false, follow = false;
        std::vector<Bird> birds;
    };
    std::vector<Flock> flocks_;
    int flockSide_ = 1;
    void releaseFlock(int n, bool big);
    void updateBirds(float dt);
    struct Lantern { vec3 p; float t; float seed; std::weak_ptr<isl::Island> on; };
    std::vector<Lantern> lanterns_;
    void lightLanterns(int n);

    // ---- Per-frame geometry.
    std::vector<Inst> inst_[isl::M_COUNT];
    std::vector<float> glows_;             // x y z (relative), size, r g b, soft
    void glow(const vec3& world, float size, const vec3& col, float soft = 0.3f);
    void push(const isl::Part& p);
    void gatherIslands();
    // ---- The drop: the camera goes through the surface on its first beat, and stays under the water for the section
    // (under.cpp). Its height is this move's from the seconds before until it is well up again.
    isl::Reef reef_;
    enum DiveHow { ABOVE, COMING, DEEP, RISING, CLIMB };
    struct Dive {
        DiveHow how = ABOVE;
        float y = 60.f, v = 0.f, a = 0.f;      // the eye's height, its speed, its push
        float p[6] = {}, len = 1.f, at = 0.f;  // an eased course: its height along it, how long, where on it
        bool song = false;                     // on the song's clock (a drop foreseen), else on ours
        float since = 99.f;                    // seconds since the camera went in
    } dive_;
    float low_ = 0.f;                          // how much the flight makes ready for the water, or is in it (0..1)
    float swell_ = 0.f;                        // the slow surge, every two beats
    float line_ = -1.f, lineTilt_ = 0.f;       // the waterline across the picture (0 its foot .. 1 its top; beyond: none)
    void updateDive(const MusicState& music, float dt);
    void diveCourse(float y, float v, float T);
    void diveAlong(float t);
    float diveDepth() const;                   // the height the eye wants down there
    struct Shoal { double s = 0; float lat = 0, up = 0, v = 0, seed = 0, age = 0, wide = 1; int n = 0, kind = 0; };
    std::vector<Shoal> shoals_;
    struct Swimmer { double s = 0; float lat = 0, up = 0, v = 0, age = 0; bool on = false; } turtle_, ray_;
    float turtleWait_ = 0.f, rayWait_ = 0.f;
    int swimSide_ = 1;
    struct Hull { vec3 p{0, 0, 0}; float head = 0, v = 0, age = 0; bool on = false; } hulls_[3];
    struct Bubble { vec3 p, v; float r, t, life; };
    std::vector<Bubble> bubbles_;
    void updateUnder(float dt);
    void gatherUnder();
    void setUnder(GLuint p);
    void drawUnder(bool crossing);
    void drawShafts();
    std::vector<Inst> life_[isl::R_COUNT];
    std::vector<isl::Reef::Seg*> reefDraws_;
    // ---- The clouds, painted once for the hour into a panorama: at once as the world is made, a strip a frame after
    ugl::Target clouds_[2];
    int cloudOn_ = 0, cloudRow_ = -1;
    void bakeClouds(bool whole);
    std::vector<float> shades_;                // the trees' shadows
    // ---- The cascades off the cliffs, and the foam at their feet (cascades.cpp).
    struct Foam { vec3 p; float r, dense, seed; }; // (relative to the eye)
    std::vector<Foam> foam_;
    std::vector<float> falls_;
    void foamPuff(const vec3& p, float r, float dense, float seed);
    void buildCascades();
    void drawCascades();
    struct Draw { isl::Island* I; float dist; };
    std::vector<Draw> draws_;

    // ---- The well.
    int ids_[22][10] = {};      // each cell's piece (its lock's number * 8 + its type + 1; 0 empty, < 0 alone): its shell
                                // runs on into its piece's other cells
    int loc_[22][10] = {};      // its place in its piece (x + y * 8), and the piece's own number (* 64): its shell's markings
    int lockCount_ = 0;
    float gridMask(int x, int y) const;
    void syncCells(const Game& g);
    void buildBoard(const Game& g);
    struct ClearCell { int x, y, type; float t, delay, mask, loc, drop; }; // (drop: how much of the drop's color it has)
    std::vector<ClearCell> clearing_;
    struct Grain { vec3 p, v; float t, life, size; };
    std::vector<Grain> grains_;
    std::vector<float> flat_;
    std::vector<float> pieces_;            // the pieces, a cell each (PIECE_VS), their shadows and the ghost first
    void quad(const vec3& c, float hw, float hh, const vec3& col, float a, float sx, float sy);
    vec3 pieceCol(int type, float k = 0.f) const; // k: how far it has changed for the drop's color
    float overT_ = -1.f;
    bool hardPending_ = false;

    // ---- The HUD (its lettering: hudLine, the host letters it).
    void drawHud(const Game& g, const std::vector<HudRect>& panels);
    void hudInks(vec3& ink, vec3& halo, vec3& accent) const;
    std::vector<float> shapes_;
    void flushShapes();
    const char* hourName() const;

    // ---- GL.
    GLuint progSky_ = 0, progTerrain_ = 0, progSeabed_ = 0, progObj_ = 0, progShade_ = 0, progWater_ = 0, progClouds_ = 0, progGlow_ = 0, progFall_ = 0,
           progFoam_ = 0, progFlat_ = 0, progPiece_ = 0, progFinal_ = 0, progShape_ = 0;
    GLuint progReef_ = 0, progLife_ = 0, progBlue_ = 0, progShaft_ = 0, progBubble_ = 0, progMask_ = 0, progEdge_ = 0;
    GLuint tex_[4] = {}; // (bakeTextures)
    GLuint lifeVao_[isl::R_COUNT] = {}, lifeVbo_[isl::R_COUNT] = {}, lifeInst_[isl::R_COUNT] = {};
    int lifeCount_[isl::R_COUNT] = {};
    GLuint reefVao_[isl::REEF_SLOTS] = {}, reefVbo_[isl::REEF_SLOTS] = {}, reefIdx_ = 0;
    int reefIdxCount_ = 0;
    GLuint bubbleVao_ = 0, bubbleVbo_ = 0, shadeVao_ = 0, shadeVbo_ = 0, pieceVao_ = 0, pieceVbo_ = 0;
    ugl::Target shaftT_;
    GLuint meshVao_[isl::M_COUNT] = {}, meshVbo_[isl::M_COUNT] = {}, instVbo_[isl::M_COUNT] = {};
    int meshCount_[isl::M_COUNT] = {};
    GLuint idx_[isl::LOD_COUNT] = {};
    int idxCount_[isl::LOD_COUNT] = {};
    GLuint quadVbo_ = 0, glowVao_ = 0, glowVbo_ = 0, foamVao_ = 0, foamVbo_ = 0, fallVao_ = 0, fallVbo_ = 0, flatVao_ = 0, flatVbo_ = 0, shapeVao_ = 0,
           shapeVbo_ = 0;
    GLuint msFbo_ = 0, msColor_ = 0, msDepth_ = 0;
    scenesplit::Scene split_; // the scene's drawing over several frames (sceneSplit)
    ugl::Target sceneT_, seabedT_;
    ugl::Target lowT_;  // the scene at its share of the resolution (sceneScale), resolved
    int wW_ = 1, wH_ = 1;
    GLuint seabedDepth_ = 0;
    int samples_ = 4;
    void sift();
    bool light_ = false; // (gfx::light, as it is made)
    void drawTerrain(GLuint prog, bool seabed);
    void drawObjects(GLuint prog);
    void setCommon(GLuint p);

    // ---- Song, variant, the hour.
    int variant_ = 0;
    uint64_t seed_ = 1;
    vec3 sunDir_{0, 1, 0}, sunUnder_{0, 1, 0};  // (as it is, and as it comes under the water)
    float lights_ = 0.f;                   // the windows and the lanterns lit (the variant's hour)
    vec3 backdrop() const;
    // ---- Staging: continuous level 0 calm .. 2 peak.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    float energy_ = 0.5f;
    float time_ = 0.f, worldTime_ = 0.f;
    bool slowOn_ = false;
    float slow_ = 0.f, dimT_ = 0.f;
    bool bare_ = false;
    Bridge bridge_;
    Rng rng_{91};
};
