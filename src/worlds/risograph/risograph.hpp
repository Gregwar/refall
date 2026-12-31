#pragma once
// RISOGRAPH: a two-ink risograph print (see risograph.cpp).
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "text.hpp"
#include "ugl.hpp"
#include "world.hpp"

class RisographWorld : public World {
public:
    ~RisographWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override;
    void dropEnd() override { inDrop_ = false; }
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
    // One instanced quad (see MARK_FS for the meaning of each field by kind).
    struct Inst { float a0[4], a1[4], a2[4], a3[4]; };
    std::vector<Inst> inst_;
    void rule(vec2 a, vec2 b, float width, const vec4& ink);
    void ring(vec2 c, float r, float width, const vec4& ink);
    void cell(vec2 pos, float scale, float rot, int type, int mask, float alpha, float tear = 0.f, float starve = 0.f,
              bool ghost = false, float seed = 0.f);
    float drop_ = 0.f; // how far the cells laid now have gone to the drop's print (World::dropAt)
    void buildBoard(const Game& g);
    void drawPanels(const std::vector<HudRect>& panels);
    void simulate(const Game& game, const MusicState& music, float dt, float wdt);
    void drawForms();
    int pickVariant(const SongLook& look) const;

    // ---- Text: lettered by the host (hudLine), as ink with the drums' grain.
    text::Lettering riso_;

    // ---- The print: a few flat forms, each a drum's (see FORMS).
    static constexpr int FORM_COUNT = 7;
    float lay_[FORM_COUNT] = {};          // each form's ink: 0 not laid .. 1
    float full_ = 0.f;                    // the inks full: a chorus, a drop
    float stampT_ = 9.f;                  // since the last quad's stamp
    float skew_ = 0.f;                    // the screens' own slow turn (radians)
    float bass_ = 0.f, loose_ = 0.f;      // the dots breathing with the bass; the drums sliding out of register
    float dirB_ = 0.6f, dirC_ = 2.4f;     // which way they slide (radians)
    vec2 off_[3]{};                       // the drums' registration (board units)
    // The drop: 0 the usual sheet .. 1 the screens open, the forms of each side turning round one another.
    DropMove move_;
    float turn_ = 0.f, turnV_ = 0.f;      // the forms' turn (radians), its speed
    float swell_ = 0.f;                   // the phase of the swell of bigger dots running out of the forms
    float dropBeats_ = 0.f;               // how long it has lasted (see dropTurnover)

    // ---- GL.
    GLuint progForms_ = 0, progMark_ = 0, progPanel_ = 0, progComp_ = 0;
    GLuint quadVbo_ = 0, markVao_ = 0, markVbo_ = 0, panelVao_ = 0, panelVbo_ = 0;
    ugl::Target inkT_, formsT_;
    mat4 vp_;
    vec2 viewC_{0, 0.4f}, viewH_{22, 12.4f};
    float px_ = 0.05f;

    // ---- Song, variant, inks (linear, easing toward the variant's).
    int variant_ = 0;
    bool palSet_ = false;
    vec3 paper_{0.9f}, inkA_{0.f}, inkB_{0.f}, inkC_{0.f};
    float dark_ = 0.f;
    bool inDrop_ = false;  // a drop with no song to tell it (MusicState::inDrop otherwise)
    float dropWait_ = 0.f; // a peak announced, its downbeat (drop()) not hit yet

    // ---- Scene level: continuous 0 calm .. 2 peak.
    int level_ = 1;
    bool hasLevel_ = false;
    float lv_ = 1.f, lvFrom_ = 1.f, lvTo_ = 1.f, lvT_ = 1.f, lvDur_ = 1.f;

    // ---- Music.
    float worldTime_ = 0.f;
    float kickIn_ = 0.f, prevKick_ = 0.f;
    float kickTgt_ = 0.f, kickEnv_ = 0.f; // the kicks, smoothed into a slow breath of ink density
    float dropT_ = 9.f, dropAmp_ = 0.f;
    // What the forms float on: a clock running at a speed that follows the section and gathers on the drop, eased twice.
    float flow_ = 0.f, speed_ = 0.f, speedMid_ = 0.f;

    // ---- Board bookkeeping: which lock each cell came from (one piece = one shape).
    struct InkCell { int id = -1, type = -1; };
    InkCell ink_[Game::H][Game::W];
    int pieceCounter_ = 1;
    int maskAt(const Game& g, int x, int y) const;
    void adoptUnknown(const Game& g);

    // ---- Effects.
    struct Strip { int x, row, type, mask; float y, t, delay, dir, drop; };   // a cleared row torn off
    std::vector<Strip> strips_;
    struct Dying { int x, type, mask; float y, t, delay, drop; };            // game over: the drum running dry
    std::vector<Dying> dying_;

    // ---- Game state seen by the world.
    bool slowOn_ = false;
    float slow_ = 0.f;
    float dimT_ = 0.f;
    bool bare_ = false; // this frame is a break's: the sheet's forms alone, no marks, no pieces
    Bridge bridge_;
    Rng rng_{4711};
};
