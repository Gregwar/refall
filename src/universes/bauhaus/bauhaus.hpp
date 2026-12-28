#pragma once
// BAUHAUS: the poster of cut paper on designed compositions, the drop its stage set (bauhaus.cpp).
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "universe.hpp"

class BauhausUniverse : public Universe {
public:
    BauhausUniverse() { move_.lead = 4.6f; move_.back = 3.6f; move_.spring = 2.6f; }
    ~BauhausUniverse() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override { (void)strength; dropMode_ = true; }
    void dropEnd() override { dropMode_ = false; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void refresh(float strength) override { (void)strength; }
    void setBonus(bool on) override { slowOn_ = on; }
    void kick(float amount) override { kickIn_ = std::max(kickIn_, amount); }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;
    HudInk hudInk(const HudText& h) override;

private:
    // ---- Flat shapes (pixels), each clipped to a rectangle; K_CELL a cell of a piece cut out of paper.
    enum Kind { K_BOX = 0, K_DISC = 1, K_TRI = 2, K_CELL = 3 };
    struct Shape { float a[4], c[4], k[4], e[4], clip[4]; };
    std::vector<Shape> shapes_;
    void shape(Kind kind, float cx, float cy, float hx, float hy, float rot, const vec3& c, float a,
               float p1 = 0.f, float p2 = 0.f, float p3 = 0.f, const float* clip = nullptr, float p4 = 0.f);
    void rectPx(float x0, float y0, float x1, float y1, const vec3& c, float a, const float* clip = nullptr);
    void flushShapes();
    vec2 px(float x, float y) const; // board -> pixels
    float unitPx_ = 45.f;            // pixels per board unit

    // ---- The poster: a few forms, each a card with a place of its own, moved from one designed composition to the next.
    static constexpr float STRIP_W = 11.2f; // half the width of the band the game is played on
    static constexpr int SLOTS = 12;
    struct Form {
        float x = 0, y = 0, s = 0, s2 = 0, rot = 0; // center, sizes (board units), rotation (radians, counterclockwise)
        vec3 col{0.f};
        bool on = false;
    };
    struct Element {
        Form cur, from, to;
        float t = 1.f, dur = 1.f, wait = 0.f;
        bool snap = false; // at a stroke, turning over in the air
        float hide = 0.f; // crossing the sheet, it skips the way it is out of sight: under the strip, this far on either side
    };
    Element el_[SLOTS];
    void crossings();
    Form place(float x, float y, float s, float s2, float rotDeg, bool flip) const; // a designed place -> the sheet's
    Form parked(int slot, const Form& at) const;                                 // out of sight under the strip
    void compose(long bar, float dur, bool instant, bool jump = false);
    void setTarget(int slot, const Form& to, float dur, float wait, bool instant);
    void updateElements(float dt);
    bool settled() const;
    float zoneK_ = 1.f, longK_ = 1.f, sizeK_ = 1.f; // the side zones' width and height, the forms' size against the design's
    bool upright_ = false;                          // a screen held upright: the strip lies across, the zones above and below

    // ---- The cards: every form cut out of thick paper, at its height over the sheet; lifted into space in a drop.
    struct Card {
        int kind;
        float hx, hy, p1, p2, p3;
        vec3 front, back;
        float a, seed, lift;
        vec3 c;
        float R[9];
    };
    std::vector<Card> cards_;
    void buildCards();
    void drawPoster();
    void setLight(GLuint prog);
    void setOccluders(GLuint prog);

    // ---- Pieces: one id per piece (its cells merge into one form).
    int ids_[22][10] = {};
    int nextId_ = 1;
    void syncIds(const Game& g);
    struct Wipe { float y; int type[10], mask[10]; float t, delay, dir; };
    std::vector<Wipe> wipes_;
    vec3 pieceColor(int type) const;
    void drawCell(float x, float y, float half, int mask, const vec3& c, float a, float round = 0.f,
                  const float* clip = nullptr);
    void drawBoard(const Game& g);
    void drawHud(const Frame& f);

    // ---- GL.
    GLuint progShape_ = 0, progComp_ = 0, progCard_ = 0, progShadow_ = 0, progSheet_ = 0;
    GLuint quadVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0, cubeVao_ = 0, cubeVbo_ = 0, quadVao_ = 0, pulp_ = 0;
    ugl::Target posterT_;
    mat4 vp_, vp3_; // the board; the poster in space (the sheet at z = 0 maps as vp_ does)
    vec3 eye_{0.f};
    float camDist_ = 36.f;
    vec3 lamp_{0.f}, spotDir_{0.f, 0.f, -1.f};
    float lightR_ = 0.f;
    float lit_[4] = {0.5f, 0.6f, 1.f, 0.f};
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};

    // ---- Song, variant, staging.
    int variant_ = 0;
    uint64_t seed_ = 1;
    vec3 ground_{1.f}, ink_{0.f}; // the band's paper and its ink as shown (slow motion turns them)
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    long bar_ = -1000, step_ = 0, era_ = 0;
    int comp_ = 0, shownLevel_ = -1;
    float whole_[SLOTS] = {};               // the whole turns each form makes on its way to the drop's stage (radians)
    float quadTurn_ = 0.f, quadTurnTo_ = 0.f, hop_ = 1.f;
    bool dropMode_ = false;
    DropMove move_;
    bool struck_ = false, hit_ = false;   // in a drop; its first frame
    float punch_ = 0.f, swing_ = 0.f;     // a beat's swell, which way the forms lean
    float stageX_ = 0.f, stageY_ = 0.f, stageAt_ = 0.f; // where its ground grows from, the move the frame before
    double dropBeat_ = 0.0, lastBeat_ = 0.0; // the stage's clock (beats)
    float setup_ = 1.f, teardown_ = 0.f;
    float kickIn_ = 0.f, kickShown_ = 0.f;
    float lockLine_ = 0.f, lockX0_ = 0.f, lockX1_ = 0.f, lockY_ = 0.f;
    float time_ = 0.f;
    bool slowOn_ = false;
    float slow_ = 0.f, overT_ = -1.f, dimT_ = 0.f;
    bool bare_ = false;
    vec4 lines_[2] = {vec4{-1e5f, -1e5f, -1e5f, -1e5f}, vec4{-1e5f, -1e5f, -1e5f, -1e5f}}; // the corner lines' place (board units: x0, y0, x1, y1), the shadows kept faint behind them
    float notch_[4] = {-STRIP_W, 12.f, -STRIP_W, -12.f}; // the strip's cut corners (the composite's uNotch)
    Bridge bridge_;
    Rng rng_{4242};
};
