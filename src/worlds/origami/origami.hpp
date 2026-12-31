#pragma once
// ORIGAMI: a landscape folded out of dyed paper that rises with the lines, strings of paper cranes filling its sky, a
// paper dragon bursting out of its sun in the drops (see origami.cpp).
#include <functional>
#include <memory>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"
#include "worlds/origami/crane.hpp"

namespace origami {
struct Mountain;
struct Range;
}

class OrigamiWorld : public World {
public:
    ~OrigamiWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void levelUp() override { refresh(1.f); }
    void render(const Frame& f, GLuint fbo) override;
    TransitionHints hints() const override;
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;
    HudInk hudInk(const HudText& h) override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }

private:
    struct Vtx { vec3 p, n, c; float d[4]; float ao, layers, mat; vec2 uv; };
    using Mesh = std::vector<Vtx>;
    struct Rot { // a turn: roll about z, then yaw about y, then pitch about x
        vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
        vec3 operator*(const vec3& p) const { return x * p.x + y * p.y + z * p.z; }
    };
    static Rot rotation(float yaw, float pitch, float roll);

    // ---- Facets of paper: a corner, its color and how open to the sky it is.
    struct Pt { vec3 p, c; float ao = 1.f; };
    // (open: a bit per edge ab, bc, ca without a crease; cut: the corners' distances to the sheet's own edge)
    void tri(Mesh& o, const Pt& a, const Pt& b, const Pt& c, float mat, float layers = 1.f, int open = 0, const float* cut = nullptr) const;
    void quad(Mesh& o, const Pt& a, const Pt& b, const Pt& c, const Pt& d, float mat, float layers = 1.f, int open = 0) const;
    void flat(Mesh& o, float x0, float y0, float x1, float y1, float z, const vec3& col, float mat) const; // seen at these places

    // ---- The landscape.
    Mesh land_, world_, board_;
    float landKey_[3] = {-1.f, -1.f, -1.f};       // what the land was last built for
    float grown_ = 0.f, growV_ = 0.f;             // the lines the landscape shows (eased), 50 the whole
    float landLines_ = 0.f, open_ = 1.f;
    void buildLand(float lines, float open);
    void mountain(const origami::Mountain& m, float g, float open);
    void range(const origami::Range& r, float g, float open);
    void pine(const vec3& foot, float h, float g, int seed);
    void buildWater(float open);
    void buildSun(float open);
    vec2 sunAt() const;
    void buildClouds(float open);

    // ---- The drop (dragon.cpp).
    struct Spring {
        float x = 0.f, v = 0.f;
        void step(float to, float freq, float damp, float dt);
    };
    struct Drop {
        bool on = false, ending = false;
        float t = 0.f, out = 0.f, amt = 0.f;    // since the hit, since the end; 0 .. 1 the drop
        float beatT = 0.f, barT = 0.f, clock = 0.f, along = 0.f;
        long beat = -1;
        int beats = 0, bars = 0;                // (the hit begins the first bar)
        Spring kick, turn, barTurn;
    } drop_;
    vec3 glow_{0, 0, 0}, glowDir_{0, 0, 1};     // the dragon's light on the pieces
    vec3 sunGlow_{0, 0, 0};                     // the sun's, from its side
    void dropStart();
    void dropUpdate(const MusicState& m, float dt);
    void buildDrop();
    struct Dragon {
        std::function<vec4(float)> way; // its way, 0..1 round: a point, how large it is there
        float head, length, show;       // where its head is, how much of the way its body takes; 1 .. 0 gone
        vec3 back, belly, fin;
    };
    void drawDragon(const Dragon& d);

    // ---- The board.
    int32_t ids_[22][10] = {};
    void buildWell();
    void buildBoard(const Game& g);
    void cell(float x, float y, float z, float sc, int mask, bool square, const vec3& col, const vec3& to = vec3(0.f), float turned = 0.f); // (to, turned: folded over to another paper, facet by facet)
    // A piece's cell in its paper, and in the drop's as far as it has changed (tone: what is done to its color)
    void pieceCell(float x, float y, float z, float sc, int mask, int type, bool square, float drop, const std::function<vec3(const vec3&)>& tone);
    struct Folding { float x, y; int type, mask; bool square; float t, delay, drop; }; // a cell folding away (game over)
    std::vector<Folding> folding_;

    // ---- The cranes: one a cleared row, on their threads for the rest of the song.
    struct Slot { vec2 at; float z, scale; int strand; bool used; };
    struct Strand { float x, z; float bottom, low; };
    struct Crane {
        int slot = -1, color = 0;
        int strip[10] = {};
        float rowY = 0.f, side = 1.f;
        vec2 spot, at;           // where it is folded; where it is now (on screen, board units)
        float z = 0.f, scale = 1.f;
        float age = 0.f;         // since its row was cleared
        float yaw = 0.f, pitch = 0.f, roll = 0.f;
        float phase = 0.f, turn = 0.f;
        float wing = 9.f;        // since its last wing beat began
        float fly = 0.f;         // 1 in flight .. 0 on its thread
        bool leaving = false;
        float leaveT = 0.f;
        vec2 vel;
        bool quad = false;
        float drop = 0.f;        // how much of the drop's papers it has (World::thrownAt)
    };
    std::vector<Slot> slots_;
    std::vector<Strand> strands_;
    std::vector<Crane> cranes_;
    float lastSide_ = -1.f, swayT_ = 0.f, foldZ_ = 7.f;
    bool flownOff_ = false, prefilled_ = false;
    void planSlots();
    int takeSlot(float side);
    void addCrane(float rowY, const int* strip, int color, bool quad, float drop = 0.f);
    void flockAway();
    vec2 sway(int strand, float y) const;
    void updateCranes(const MusicState& m, float dt, float wdt, bool paused);
    void buildCranes(const MusicState& m);
    void buildStrip(const Crane& c);
    void drawCrane(Mesh& o, vec2 at, float z, float scale, const Rot& r, const paper_crane::Pose& k, const vec3& front, const vec3& back);
    vec3 fromScreen(vec2 at, float z) const { // the point at depth z seen at `at` on the board's plane
        const float k = 1.f - z / eye_.z;
        return {eye_.x + (at.x - eye_.x) * k, eye_.y + (at.y - eye_.y) * k, z};
    }

    // ---- GL.
    GLuint prog_ = 0, progDepth_ = 0, progFinal_ = 0, fibre_ = 0;
    GLuint vao_[2] = {}, vbo_[2] = {}, shTex_[2] = {}, shFbo_[2] = {};
    int shSize_ = 2048;
    bool first_ = false;
    ugl::MsTarget ms_;
    ugl::Target flat_;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};
    vec3 eye_{0, -4, 30};
    std::vector<paper_crane::Facet> facets_;

    // ---- Song, staging.
    int variant_ = 0;
    vec3 paper(int i) const; // 0..6 a piece's, 7 the accent
    vec3 paper(int i, float drop) const { return i < 7 ? blockColor(paper(i), i, drop) : paper(i); } // (drop: how far it has changed for the drop's)
    bool hasLevel_ = false;
    int level_ = 1;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    float lamp_ = 0.4f, sun_ = 0.4f, sunV_ = 0.f, hush_ = 0.f, wave_ = 0.f;
    double lastHalf_ = -1.0;
    float beatClock_ = 0.f, time_ = 0.f;
    bool slowOn_ = false, bare_ = false;
    float slow_ = 0.f, overT_ = -1.f, over_ = 0.f, dim_ = 0.f;
    Bridge bridge_;
    Rng rng_{321};
};
