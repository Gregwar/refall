#pragma once
// RECYCLE: a table seen from above, the pieces assembled from heaps of cubes beside the well (see recycle.cpp).
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "universe.hpp"

class RecycleUniverse : public Universe {
public:
    ~RecycleUniverse() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override;
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void levelUp() override;
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

    // A variant's colors (linear RGB) and materials.
    struct Palette {
        vec3 table, tray, ink, accent, pile, key, amb, vein, high;
        vec3 piece[7], ramp[4][2]; // the drop's colors: a wave's, from where it starts to where it ends
        float dark, tableGloss, gloss, stone, chips, wood, woodPiece, sheer, grain, lamp, soft, glow, glowPiece, waveGlow, tone;
    };

private:
    // ---- The heaps. A formation lays the cubes out on both sides of the well: piles, each an ordered list of
    // slots (bottom to top, the order they fill in); a pile holds its first `count` slots.
    // (u, v: a slot's place in its side, -1 .. 1 from the well outward, bottom to top)
    enum Form { F_HEAPS, F_FIELD };
    struct Slot { vec3 home; float rot; float key; float u = 0.f, v = 0.f; };
    enum { EMPTY = 0, FULL = 1, RESERVED = 2 };
    struct Occ {
        int state = EMPTY;
        vec3 from{};          // where its move started
        float t = 1.f, dur = 0.5f, delay = 0.f, arc = 0.f, rotFrom = 0.f;
        float hopT = 9.f, hopA = 0.f, hopDelay = 0.f; // a hop in place
        vec3 tint{};          // the color it came back with
        float tintAge = 99.f; // seconds since (it turns over to its heap's)
        vec3 shown{};         // last drawn position
        float rotShown = 0.f;
    };
    struct Pile {
        int side = 1;         // -1 left, +1 right
        float weight = 1.f;   // its share of its side's cubes
        std::vector<Slot> slots;
        std::vector<Occ> occ;
    };
    std::vector<Pile> piles_;
    Form form_ = F_HEAPS;
    void buildForm(Form f, std::vector<Pile>& out);
    // every cube to its place in another formation, all there in `seconds` (0: at once)
    void switchForm(Form f, float seconds);
    // A pile cube for a new piece (the top of the fullest pile on that side, -1 if none), and a slot for a cube
    // coming back (on the emptiest pile of that side).
    bool takeCube(int side, vec3& pos, float& rot, vec3& col);
    bool reserveSlot(int side, int& pile, int& slot);
    vec3 slotPos(const Pile& p, int i) const;
    // ---- The choreography: what a slot shows now, worked out from the song's beat alone.
    struct Show { float z = 0.f, turn = 0.f, lit = 0.f, still = 0.f; vec3 up, under; };
    Show show(const Pile& p, int i) const;
    float toneAt(const Pile& p, int i, float z) const; // the height its color is taken by (the field's own relief left out)
    static float front(int way, float u, float v, int side); // how late a wave reaches a slot, 0 .. 1
    // a wave of the drop: the beat it starts on the left, on the right; its way, its colors, the beats it takes to
    // cross a side, its height
    struct Wave { double start[2]; int way, ramp; float cross, high; };
    std::vector<Wave> waves_;

    // ---- Cubes in the air: from the heaps to the piece or the stack, from a cleared row back to the heaps.
    enum Target { T_PIECE, T_CELL, T_PILE, T_SPAWN }; // T_SPAWN: the next piece's place at the top, before it appears
    struct Flight {
        vec3 from{};
        float rotFrom = 0.f;
        Target target = T_PILE;
        int a = 0, b = 0;      // T_PIECE: the piece's cell index; T_CELL: x, y; T_PILE: pile, slot; T_SPAWN: cell, type
        float t = 0.f, dur = 0.4f, delay = 0.f, arc = 1.f;
        int type = -1;         // the color it flies with (piece type), -1 neutral
        vec3 fromCol{};        // its color at the start
        int floor = 0;         // several rows leaving at once: one above the other
        int path = 0;          // 0 an arc, 1 out of the well along its row, 2 in over the well's open top
        bool realTime = true;
        bool coast = false;    // sent elsewhere mid-flight: it carries on at speed (no easing in from rest)
        vec3 last{};
    };
    std::vector<Flight> flights_;
    bool incoming_[22][10] = {};   // a stack cell whose cube is still flying in
    bool mirror_[22][10] = {};     // the stack as we know it (from the events)
    bool pieceIn_ = false;         // we have assembled the current piece
    int pieceType_ = -1;
    bool pieceArrived_[4] = {};
    float pending_ = 0.f;          // the dotted outline of a piece whose cubes are still coming (0 .. 1)
    vec3 lastPiece_[4];            // where the piece's cubes were drawn last frame
    bool lastPieceOk_ = false;
    int lastPieceType_ = -1;
    bool fresh_ = true;
    int total_ = 232;              // the cubes in the world
    float fallRate_ = 1.5f;        // how fast pieces fall (rows a second, smoothed): a fast game assembles faster
    float fallY_ = 0.f, fallAge_ = 9.f; // fallAge_: seconds since the piece spawned
    bool fallOk_ = false;
    void assemblePiece(const Game& g, bool instant);
    // the four cubes of a piece flying from a heap to it (T_PIECE: the current piece; T_SPAWN: the next one's place)
    void launchCubes(const Game& g, const Piece& p, Target target, float pace);
    // the next piece's cubes, sent to its place at the top as a piece locks (they get there in `window` seconds)
    void preassemble(const Game& g, float window);
    void sendSpawnHome(); // the next piece's cubes back to the heaps (it did not come)
    void sendHome(const vec3& from, int type, float delay, float dur, float arc, bool realTime, int floor = 0);
    std::vector<vec2> way(const Flight& fl, const vec3& to) const;
    void reconcile(const Game& g);
    vec3 targetPos(const Flight& fl, const Game& g) const;
    int boardCubes(const Game& g) const;

    // ---- Drawing.
    struct Inst { float a[4], b[4], c[4], d[4], e[4]; };
    std::vector<Inst> cubes_, flat_;
    // a cube: its center, its side, its colors up and under (shown by `split`), its glow, yaw, turn over round an axis
    void addCube(const vec3& top, float side, const vec3& up, const vec3& under, float split, float glow, float yaw, float turn,
                 float axis, int mask, float seed, float squash, bool piece);
    void buildScene(const Game& g, bool bare);
    float glowOf(float z) const;
    vec3 toned(const vec3& c, float z) const;
    vec3 pieceCol(int t) const { return pal_.piece[std::clamp(t, 0, 6)]; }

    // ---- The HUD (its lettering: hudLine, the host letters it).
    float fade_ = 1.f; // the frame's fade in, the HUD's own (it was lettered under the post's fade and dim)
    void drawHud(const std::vector<HudRect>& panels);

    // ---- GL.
    GLuint progMatter_ = 0, progTable_ = 0, progShadow_ = 0, progCube_ = 0, progSpread_ = 0, progFlat_ = 0, progShape_ = 0, progPost_ = 0;
    GLuint meshVbo_ = 0, meshIbo_ = 0, instVao_ = 0, instVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0;
    GLuint shadowFbo_ = 0, shadowTex_ = 0;
    int shadowW_ = 0, shadowH_ = 0, meshN_ = 0;
    ugl::MsTarget ms_;
    ugl::Target sceneT_, spreadT_, matterT_;
    float matterOf_[8] = {}; // what it was drawn with
    mat4 vp_;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};
    vec3 light_{-0.4f, 0.6f, 0.7f}; // toward the light
    void lightUniforms(GLuint prog, float bridge) const;
    void drawInst(GLuint prog, const std::vector<Inst>& v, int count);

    // ---- Song, variant.
    int variant_ = 0;
    bool palSet_ = false;
    Palette pal_{}, basePal_{};

    // ---- Staging: continuous level 0 calm .. 2 peak.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    DropMove move_;                 // the cubes laid out ahead of the drop, for its hit
    bool dropMode_ = false;         // the drop's waves run
    bool hit_ = false;              // it hits now
    int sent_ = 0;                  // the waves sent since the hit
    double beat_ = 0.0, hitBeat_ = 0.0;
    float swell_ = 0.f, sweep_ = 0.f, still_ = 0.f; // the chorus's slow relief, the light's turn, the hush before a hit
    double lastTick_ = -1.0;
    void ripple(float amp, float spread, float delay = 0.f);

    // ---- Effects.
    bool slowOn_ = false;
    float slow_ = 0.f;
    float setup_ = 1.f, teardown_ = 0.f; // the frame's (see buildScene: the heaps rained in, lifted away)
    float dimT_ = 0.f;
    Bridge bridge_;
    int alt_ = 0; // (which side a row goes to: one, then the other)
    Rng rng_{4242};
};
