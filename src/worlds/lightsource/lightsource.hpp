#pragma once
// LIGHTSOURCE: the blocks are the only light, over a sea of clouds at night (see lightsource.cpp).
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"
#include "worlds/lightsource/clouds.hpp"

class LightsourceWorld : public World {
public:
    ~LightsourceWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { inDrop_ = false; }
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void kick(float amount) override { (void)amount; }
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
    struct Inst { float a0[4], a1[4], a2[4], a3[4]; };

    // ---- The board as LIGHTSOURCE knows it: which piece (lock) each cell came from, when it locked.
    int ids_[Game::H][Game::W];
    float lockAt_[Game::H][Game::W];
    int nextId_ = 1;
    void syncBoard(const Game& g);
    void collapseRows(const bool cleared[Game::H]);

    // ---- The lamps: a locked piece keeps shining, then dims smoothly to its ember.
    struct Lamp {
        int id = 0, type = 0;
        float age = 0.f, hold = 2.4f, seed = 0.f;
        float power = 1.f;
        float level = 0.f; // its intensity this frame
    };
    std::vector<Lamp> lamps_;
    float lampLevel(const Lamp& l) const;
    bool lampAlive(const Lamp& l) const;

    // ---- A clear's first instants: the rows gone from the board are still drawn, light and cast shadows where they were,
    // giving way to their burning cells. Meanwhile everything here works on "shown" rows: the board as it was before the
    // clear (the rows above have not started to fall), else the game's rows.
    static constexpr float RISE = 0.09f;     // a burning cell flaring up over the block it was
    static constexpr float GONE_FADE = 0.24f; // a gone row's shadow giving way (over before the stack falls)
    float goneT_ = 99.f;
    bool gone_[Game::H] = {}, held_ = false;
    int goneId_[Game::H][Game::W], goneType_[Game::H][Game::W];
    float goneLock_[Game::H][Game::W];
    float goneDrop_[Game::H][Game::W] = {}; // how much of the drop's color they have (World::thrownAt)
    int rowLive_[Game::H]; // a shown row's row in the game (-1: a gone one)
    float rowT_[Game::H];  // what a shown row lets through (0: its blocks stop the light)
    void showRows(const Game& g);
    int shownId(int x, int d) const { return rowLive_[d] < 0 ? goneId_[d][x] : ids_[rowLive_[d]][x]; }
    int shownType(const Game& g, int x, int d) const { return rowLive_[d] < 0 ? goneType_[d][x] : g.cell(x, rowLive_[d]).type; }
    float shownDrop(int x, int d) const { return rowLive_[d] < 0 ? thrownAt(goneDrop_[d][x]) : dropAt(x, rowLive_[d]); }
    // how much of its former light a shown row's cell still gives
    float shownLight(int d) const { return rowLive_[d] < 0 ? 1.f - smoothstepf(0.f, 0.15f, goneT_) : 1.f; }

    // ---- Effects: the burning cells of a cleared row (and of a game over), the contact glows of the locks.
    struct Burn { vec2 p; int type; int row; float t = 0.f, life = 0.45f, delay = 0.f, power = 1.f, seed = 0.f; bool over = false; float drop = 0.f;
        // (a cleared row's cell flares up over the block it was, then burns out)
        float rise() const { return over ? 1.f : delay > 0.f ? 0.f : smoothstepf(0.f, RISE, t); }
        float progress() const { return delay > 0.f ? 0.f : saturate((over ? t : t - 0.5f * RISE) / life); }
        float end() const { return over ? life : life + 0.5f * RISE; }
    };
    std::vector<Burn> burns_;
    // a clear's afterlight: the light of the piece that vanished with the rows, lingering where they were
    float afterT_ = 99.f;
    vec2 afterPts_[4];
    vec3 afterCol_{0.f};
    struct Contact { vec2 a, b; vec3 c; float t = 0.f, life = 0.3f, power = 1.f; };
    std::vector<Contact> contacts_;
    bool hardPending_ = false;

    // ---- Lights for the light pass.
    static constexpr int MAXL = 12, MAXP = 96, MAXG = 48;
    static constexpr int SYNTH_ID = 10000000; // ids given to pieces of unknown origin (grouped by what the game knows of them)
    int nextSynth_ = SYNTH_ID;
    struct LightDef {
        vec3 color{0.f};
        float reach = 6.f, height = 1.1f, nearW = 0.8f, spread = 0.3f;
        int sub = 4;
        std::vector<vec3> pts; // x, y, weight
        int own[4][2] = {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}};
        float rank = 0.f;
    };
    std::vector<LightDef> lights_;
    struct Glow { vec2 p; vec3 c; float r; };
    std::vector<Glow> glows_; // unshadowed lights (the stack's dimmer pieces in a drop)

    // ---- In a drop the whole stack shines, each piece breathing at its own pace, back to embers when it ends.
    struct PieceInfo { int id, type, n; int cells[4][2]; float w[4]; float sum; vec2 c; float level; }; // (cells: shown rows; w: their light)
    std::vector<PieceInfo> pieces_;
    void buildPieces(const Game& g, float dropK);
    float pieceLevel(int id) const;
    float rowY_[Game::H];
    int rowMask_[Game::H];
    int rowMin_ = Game::H;
    // each cell's piece (its cells, row by row: first row, then four 10-bit masks), so that a piece never shadows
    // itself: a texture the light pass reads at its pixel's cell
    int own_[Game::H][Game::W][4];
    GLuint ownTex_ = 0;
    void buildRows(const Game& g);
    void setRowUniforms(GLuint prog);
    // (k: how far the piece has changed for the drop's color)
    vec3 lightOf(int type, float k) const;
    vec3 emitOf(int type, float k) const;
    vec3 pieceCol(int type, float k) const;
    float pieceOn_ = 1.f; // the falling piece's light coming on after it spawns
    std::vector<std::pair<int, float>> shadowW_; // per stack piece in a drop: its share as a shadowed light (eased)

    // ---- The sky (clouds.hpp), lit by the stack's two sides, slowly, and close by by the falling piece.
    lightsource_clouds::Clouds clouds_;
    float open_ = 0.f, front_ = 0.f; // a drop's light: how far it has opened, how far it has run
    float draw_ = 0.f, wave_ = 0.f;  // drawn in just before it; one more wave (a drop right after a drop)
    float glide_ = 0.f, glideV_ = 3.f, rise_ = 0.f, riseV_ = 0.f, swell_ = 0.f, bassSlow_ = 0.f;
    bool skySet_ = false;
    vec3 slowP_[2], slowC_[2], nearP_{0.f}, nearC_{0.f};
    vec3 lampHue(int type, float k) const;
    void stepSky(const Frame& f, float dt);
    void drawSky(const Frame& f);

    // ---- Play.
    std::vector<Inst> blocks_, fx_;
    void block(vec2 pos, float scale, const vec3& alb, float kind, const vec3& em, int conn, float alpha,
               float seed = 0.f, float burnT = 0.f, float hot = 0.f);
    void buildBlocks(const Game& g, float ember);
    static int connMask(int cc[4][2], int i);

    // ---- The HUD (its lettering: hudLine, the host letters it).
    void drawHud(const std::vector<HudRect>& panels, float mul);
    float hudMul_ = 1.f; // the frame's fade, on the inks

    // ---- GL.
    GLuint progLight_ = 0, progScene_ = 0, progBlock_ = 0, progFx_ = 0, progFinal_ = 0, progPanel_ = 0;
    GLuint quadVbo_ = 0, instVao_ = 0, instVbo_ = 0, panelVao_ = 0, panelVbo_ = 0;
    GLuint lightFbo_ = 0, lightTex_ = 0, dirTex_ = 0;
    int lightW_ = 1, lightH_ = 1;
    ugl::Target sceneT_;
    mat4 vp_;
    vec2 viewC_{0, 0.4f}, viewH_{22, 12.4f};
    float px_ = 0.05f;
    void drawInst(const std::vector<Inst>& v);

    // ---- Variant (colors eased toward it).
    int variant_ = 0;
    bool palSet_ = false;
    vec3 air_{0.f}, rail_{0.f}, ambient_{0.f}, light_{1.f}, dropLight_{1.f}, text_{1.f}, accent_{1.f};
    float tintK_ = 0.5f;
    vec3 piece_[7];

    // ---- Level, drop, music.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;
    bool inDrop_ = false, sectionKnown_ = false, sectionDrop_ = false;
    float dropWait_ = 0.f, dropT_ = 99.f, dropAmp_ = 0.f;
    float drop_ = 0.f;    // the drop's state (0..1, eased)
    float chorus_ = 0.f;  // a peak that is not a drop
    float quadT_ = 99.f;
    float slow_ = 0.f;
    bool slowOn_ = false;
    float time_ = 0.f, world_ = 0.f;
    float dimT_ = 0.f;
    Bridge bridge_;
    Rng rng_{4242};
};
