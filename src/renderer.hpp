#pragma once
// The host renderer: owns the active world (world.hpp) and, during a change of world, the incoming one;
// renders each into its own texture and composites them with a transition (transitions.hpp). Outside changes,
// only the active world renders, straight to the window.
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <glad/gl.h>

#include "dropglow.hpp"
#include "dropwaves.hpp"
#include "droprings.hpp"
#include "dropcolors.hpp"
#include "droptint.hpp"
#include "wellshake.hpp"
#include "layout.hpp"
#include "hud.hpp"
#include "text.hpp"
#include "titlecard.hpp"
#include "transitions.hpp"
#include "ugl.hpp"
#include "world.hpp"
#include "worlds/registry.hpp"

class Renderer {
public:
    ~Renderer();
    bool init(int width, int height);
    void resize(int width, int height);
    // A HUD line's width in pixels as the current world letters it (0 before one is set).
    float hudWidth(const HudText& h);

    // ---- Worlds.
    // Switches to world `index` (registry) at once: no transition.
    void setWorld(int index, const SongLook& look, int level, float energy);
    // Changes to world `index` with a transition, started on the next downbeat and lasting a few bars. A change
    // asked while another runs finishes that one first. World `index` may be the active one: a fresh instance
    // (e.g. with another variant) replaces it.
    struct Change {
        int transition = -1;   // transitions::Kind, -1: picked from both worlds' hints
        transitions::Reason why = transitions::NEW_SCENE;
        float bars = 0;        // length in bars, 0: about 4 s at the song's tempo (1 to 4 bars)
        bool onBeat = true;    // wait for the next downbeat (or beat) to start
    };
    void changeWorld(int index, const SongLook& look, int level, float energy, const Change& c);
    void changeWorld(int index, const SongLook& look, int level, float energy) {
        changeWorld(index, look, level, energy, Change{});
    }
    // A new song in the same world: the world performs its own change.
    void setSong(const SongLook& look, float seconds);
    int world() const;              // the world shown (the incoming one during a change)
    // Whether the world shown draws its scene at a share of the resolution (World::scalableScene), and that
    // share, for the worlds on screen
    bool scalableScene() const;
    bool splittableScene() const;
    void setSceneSplit(int n) { each([n](World& u) { u.setSceneSplit(n); }); }
    // The whole world at a share of the size, enlarged along its edges, under the host's lettering, gauges and card, at
    // the whole one (WorldPace: a GPU that can't do better). A change remakes its buffers.
    void setShare(float s, bool now = true); // (now = false: for the next world made, the one there about to go)
    float share() const { return share_; }
    void setSceneScale(float s) {
        sceneScale_ = s;
        each([s](World& u) { u.setSceneScale(s); });
    }
    float sceneScale() const { return sceneScale_; }
    static bool scalable(int index); // whether that world has a scene drawn apart (World::scalableScene)
    int variant() const;               // its variant
    std::string label() const;         // "VECTOR · MONARCH"
    bool changing() const { return state_ != IDLE; }
    float changeProgress() const { return state_ == RUNNING ? p_ : (state_ == PENDING ? 0.f : -1.f); }
    const char* transitionName() const { return transitions::name(kind_); }

    // ---- Song phase and game, forwarded to the world(s).
    void setLevel(int level, float energy, float seconds, float impact);
    void refresh(float strength);
    void drop(float strength);
    void dropEnd();
    void onEvent(const GameEvent& ev, const Game& game);
    void kick(float amount);
    void levelUp();
    void setBonus(bool on);
    void setDim(bool d) { dim_ = d; }
    void setPanels(std::vector<HudRect> p) { panels_ = std::move(p); }
    // The unified HUD (hud.hpp): the host letters every world's HUD in one typographic system, each world
    // giving only its colors (World::hudInk). On by default; REFALL_HUD=world turns it off at start.
    void setUnifiedHud(bool on) { unified_ = on; }
    bool unifiedHud() const { return unified_; }

    // The drop's cues: where the song is round its drops, every frame; dropglow::State{}: none.
    void setDropGlow(const dropglow::State& s) {
        rings_.set(s);
        tint_.set(s);
        colors_.set(s);
        shake_.set(s);
    }
    // OPTIONS > EXPERIENCE > DROP INDICATOR: rings and a thick frame round the well (droprings.hpp); DROP BLOCKS: the blocks in the
    // drop's colors (droptint.hpp). Each by itself, at any moment: both are ready from the start. (The glow and the waves they
    // came in the place of, glow_ and waves_, are told nothing any more: they never show.)
    void seedDropColors(unsigned s) { colors_.seed(s); } // (which of its colors a world with several takes at a drop)
    void setDropCues(bool frame, bool blocks) { rings_.enable(frame); tint_.enable(blocks); colors_.enable(blocks); }
    void setWellShake(int level, int beats) { // OPTIONS > EXPERIENCE > WELL SHAKE (WellShake::Level), SHAKE ON BEAT
        shake_.setLevel(level);
        shake_.setBeats(beats);
    }

    // ---- A break between songs (the app's timeline): the game and its HUD fade away, leaving the world alone,
    // the frame fades to black, the host's title card shows the new song, and everything comes back in turn.
    struct Break {
        float play = 1;              // 1: the whole frame; 0: the world alone (a blank board and `bareHud`)
        float black = 0;             // 0 .. 1: the frame fades to black (under the title card)
        const Game* blank = nullptr; // the blank board drawn while the game is hidden (needed when play < 1)
        std::vector<HudText> bareHud; // the HUD while the game is hidden (the corner title)
        TitleCard::Line card[2];     // the title card (the song, the world), over everything
        // The title card in the world's own lettering: its corner lines (the title, the world: the HUD's own
        // entries) captured big once per card (`cardId`), shown big in the middle, then shrinking onto the very
        // spot where the world's HUD letters them (cardShrink 0 .. 1). Empty: the host's lettering (`card`).
        std::vector<HudText> cardHud;
        int cardId = 0;
        float cardShrink = 0, cardAlpha = 0;
        float cardIn = 0; // the card's lines coming up (0 .. 1, held: a world the host letters glides them home)
        float hud = 1;    // the game's letters, while it is there whole (they go as a level is cleared, clearedword.hpp; the slow motion's look too)
        bool leaving = false; // after a song (the teardown), else before one (the setup)
        float setup = 1, teardown = 0; // the scene's phases (Frame::setup / teardown), on the break's clock
    };
    void setBreak(Break b) { brk_ = std::move(b); }
    bool twice() const { return brk_.play > 0.f && brk_.play < 1.f; } // (the world alone and the whole frame, both drawn)
    const TitleCard& titleCard() const { return card_; }
    float lightAt(const vec4& box); // how light the frame before was in a box (pixels, x0, y0, x1, y1), 0 .. 1
    // The title card in the frame just rendered: the size of its small line and its ink (white, the world's own as a
    // light scene comes up), for what is drawn with it (carddiff.hpp).
    struct CardPlace {
        bool ok = false; // the card shown
        float cap = 0;   // the world's capitals, pixels, big in the middle
        vec3 ink{1, 1, 1};
        float day = 0;   // 0 on the black .. 1 a light scene come up
    };
    const CardPlace& cardPlace() const { return cardPlace_; }
    void forceFx(int slow, int quadClear);

    void render(const Game& game, const MusicState& music, double time, float dt, bool paused,
                const std::vector<HudText>& hud, float fade);
    // The world(s) just made drawn once, as in play (into the window) and as in a break or a change (into the
    // host's textures), nothing of it kept (the next frame draws over it): the drivers build their programs again for
    // each target at its first draw, up to a second for a big scene's, so while it loads (on the web under LOADING)
    void warm(const Game& game, const MusicState& music, double time, const Game* blank = nullptr);
    // A world about to be made, played through beforehand by a copy of it then thrown away: the scene at each stage,
    // the drop, a clear of each size, the bonus, the game over, drawn a few frames each and never shown. For the console,
    // whose driver finishes a program at its first draw with each set of states, up to a fifth of a second in the middle
    // of a drop: with the programs kept (ugl::keepPrograms), the world made next finds them all ready.
    void rehearse(int index, const SongLook& look, double time, float sceneScale);
    // Board space -> window pixels, through the world shown (blended during a change).
    vec2 project(const vec3& p) const;
    bool screenshot(const std::string& path);
    // The frame just rendered, RGB, rows bottom to top.
    void readFrame(std::vector<unsigned char>& px, int& w, int& h);

    static vec3 gaugeCenter() { return layout::GAUGE_CENTER; }

private:
    struct Slot {
        std::unique_ptr<World> u;
        int index = -1;
    };
    Slot make(int index, const SongLook& look, int level, float energy, int share = 1); // (share: at 1 / share of the size)
    void finishChange();
    template <class F> void each(F f) {
        if (cur_.u) f(*cur_.u);
        if (next_.u) f(*next_.u);
    }

    Slot cur_, next_;
    enum State { IDLE, PENDING, RUNNING } state_ = IDLE;
    int kind_ = 0, lastKind_ = -1;
    float p_ = 0, seconds_ = 3.f, beats_ = 8.f, pendingT_ = 0;
    double startBeat_ = 0;
    bool pendingInit_ = false;
    Change want_;
    uint64_t changes_ = 0;
    ugl::Target texA_, texB_;
    transitions::Compositor comp_;
    GLuint cellsTex_ = 0;
    int level_ = 1;
    bool inDrop_ = false; // between drop() and dropEnd()
    float energy_ = 0.5f;
    bool bonus_ = false, dim_ = false;
    std::vector<HudRect> panels_;
    int w_ = 1, h_ = 1;
    float share_ = 1.f, sceneScale_ = 1.f;
    ugl::Target small_; // (the world's frame at its share)
    int uw() const { return share_ < 1.f ? std::max(1, (int)std::lround(w_ * share_)) : w_; } // the worlds' size
    int uh() const { return share_ < 1.f ? std::max(1, (int)std::lround(h_ * share_)) : h_; }
    void draw(World& u, const Frame& f, GLuint fbo); // (its render(), at its share)
    Break brk_;
    int dark_ = 0;       // (its frames in the black: see renderBreak)
    bool sung_ = false;  // the world has its song's look (at the start it is made before the song is known)
    bool faded_ = false; // (a light machine: what fades away in a break's crossfade drawn once more, then held)
    CardPlace cardPlace_;
    TitleCard card_;
    GLuint mixProg_ = 0;
    // ---- The slow-motion bonus's common look, over every world: its scene drained to a cold silver, a dark
    // vignette and a pale halo round the well (the well keeps its colors).
    ugl::Target post_;
    GLuint bonusProg_ = 0, veilProg_ = 0;
    float veilK_ = 0.f; // the pause menu's dark ground
    float underVeil() const { return 1.f - 0.7f * smoothstepf(0.f, 1.f, veilK_); } // what it leaves of the HUD, drawn over it
    void pauseVeil();
    float bonusK_ = 0.f;
    void bonusLook(const Game& game, double time);
    // ---- The drop's glow, drawn under the HUD's letters; and over the bonus's look, as much as that one is on (a warm
    // light there, beside that look's cold halo).
    dropglow::Glow glow_;
    DropWaves waves_; // its waves through the blocks (dropwaves.hpp), laid before the glow
    void dropWaves(const Game& game, float alpha);
    DropRings rings_; // in their place (droprings.hpp), when asked for
    DropColors colors_; // the blocks in the drop, drawn by their world (dropcolors.hpp)
    World::DropBlocks blocks_[2]; // what the world shown is told of it, and the one coming in
    DropTint tint_; // laid over the picture where a world does not do it yet (droptint.hpp)
    void dropTint(const Game& game, float alpha);
    struct RingsLook { const World* of = nullptr; int index = -1, variant = -1; DropRings::Look look; DropTint::Look tint; bool own = false; int pick = 0; }; // (own: the world has its drop's colors itself)
    RingsLook ringsLook_[2]; // the world's shown, the one coming in's: found once each
    const RingsLook& ringsLook(const Slot& s, int slot);
    void dropRings(const Game& game, float alpha);
    dropglow::WellEdge dropEdge() const; // the well's outer edge now, from one world's to the other's in a change
    WellShake shake_; // the well knocked by its pieces, with all that, under the HUD's letters
    void shakeWell();
    bool pictureAtHand() const; // (smp_.tex: this frame's)
    bool glowShows_ = false, glowPiece_ = false;
    dropglow::Ground glowGround_;
    vec2 glowCells_[4];
    void dropGlowUnder(const Game& game, bool paused, float alpha);
    void dropGlowOver(const Game& game, bool paused, float alpha);
    void dropGlow(float alpha, float apart);
    // ---- The bonus gauge, the same in every world: a fine ring round layout::GAUGE_CENTER in the label ink, its
    // charge running clockwise from 12 o'clock; full, it takes the accent and a soft glow; in the bonus it drains.
    GLuint ringProg_ = 0;
    float ringShown_ = 0.f, ringHot_ = 0.f; // the charge and the full / running look as shown (eased)
    void bonusRing(World& u, const Game& game, double time, float alpha = 1.f);
    // the label ink and its accent where a label at (x, y) (pixels) is lettered: the unified HUD's, or u's own
    // hudLine's (false: u letters its own HUD, none to read)
    bool labelInks(World& u, float x, float y, vec3& ink, vec3& acc);
    // ---- The HUD lettered by the host (World::hostText, or every world in the unified HUD).
    text::Engine text_;
    bool unified_ = false;
    World* mixWith_ = nullptr; // the unified HUD during a change: the incoming world's colors, mixed by mixT_
    float mixT_ = 0.f;
    bool hosted(const World& u) const { return unified_ || u.hostText(); }
    // line h in the HUD's style: the unified one in u's colors, else u's own hudLine
    void style(World& u, const HudText& h, text::Line& out);
    HudInk inkOf(World& u, const HudText& h);
    // what is behind each line, read from the frame (see sampleFrame), each line's side (pale / deep ink) eased
    struct Sampler {
        GLuint tex = 0, fbo = 0, pbo[3] = {0, 0, 0}; // (the desktop reads back through two, the web three)
        int w = 0, h = 0, cur = 0;
        bool filled[2] = {false, false};
        GLsync fence[3] = {nullptr, nullptr, nullptr}; // (web: each read taken once its fence passed, never waited for)
        std::vector<unsigned char> px; // the last frame read, 1/8 scale, RGBA, rows from the bottom
        int pw = 0, ph = 0;
        std::vector<unsigned char> next; // (web: the latest read; what is seen goes from px to it as mix rises to 1)
        float mix = 1.f, wait = 0.f;     // (wait: seconds to the next copy)
        uint64_t frame = 0;
        struct Side { float deep = 0, target = 0; uint64_t seen = 0; };
        std::unordered_map<uint64_t, Side> lines;
    } smp_;
    float hudDt_ = 0.f;
    void sampleFrame();
    void takeSample(); // (web)
    // OPTIONS > GRAPHICS > ANTI-ALIASING: FXAA: the frame just drawn smoothed along its edges (before the HUD)
    ugl::Target fxaaT_;
    GLuint fxaaProg_ = 0;
    void fxaa();
    void backdrop(const HudText& h, float x0, float y0, float x1, float y1, bool quick, hud::Backdrop& out);
    // the HUD handed to u's render(): in the unified HUD, a world lettering its own gets its lines silent
    // (alpha 0, their text and roles kept for what it reads from them), so it draws no text of its own
    const std::vector<HudText>& quiet(const World& u, const std::vector<HudText>& hud, std::vector<HudText>& store) const;
    static Frame withHud(const Frame& f, const std::vector<HudText>& hud);
    // each line of `hud` as `u` styles it, with its box (pixels) where it is lettered
    void hudLines(World& u, const std::vector<HudText>& hud, std::vector<text::Line>& lines, std::vector<vec4>& boxes);
    // letters them (alpha x `weight`); `night` 0..1 turns them to white letters on the black (the effects fade)
    void letter(World& u, const std::vector<HudText>& hud, float weight, double time, float night = 0.f);
    void letterCard(World& u, double time);
    void renderBreak(const Frame& f);
    // ---- The title card captured from the world's own HUD lettering (see Break::cardHud).
    struct CardLine {
        bool ok = false;
        GLuint tex = 0;          // the lettering: its colors and coverage (RGBA, mipmapped), cropped to its box
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // its box in the capture, pixels (top-left origin), at scale k
        float k = 1, ax = 0, ay = 0;         // the capture's scale and the point it scales about
        float aMax = 1;                      // the lettering's own opacity in the HUD
    };
    CardLine cardLines_[2];
    int cardId_ = -1;
    GLuint cardProg_ = 0;
    void captureCard(const Frame& f);
    bool captureLine(const Frame& f, const HudText& line, bool fromBottom, float bigCap, CardLine& out);
    void drawCard();
};
