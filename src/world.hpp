#pragma once
// A world: one complete, hand-directed art direction (its scene, palette, materials, HUD typography, effects,
// and its own way of staging calm / mid / peak, beats, kicks, line clears, slow motion and game over).
//
// The host (Renderer, renderer.hpp) owns the worlds: one renders at a time, two during a change of world,
// each into the framebuffer the host gives it; the host then composites them with a transition (transitions.hpp).
// Every world follows the common layout contract (layout.hpp): the well, previews, gauge and HUD anchors sit
// at the same pixels whatever the world, so a change of world keeps the stack in place and only changes
// its material and its scene.
//
// Adding a world: see docs/adding-a-world.md (a folder in src/worlds/ and one line in
// src/worlds/registry.def, with its weight).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include <glad/gl.h>

#include "analysis.hpp"
#include "game.hpp"
#include "mathutil.hpp"
#include "text.hpp"

// MusicState::inDrop ends this long before a DROP section does.
constexpr double DROP_OUT_LEAD = 1.2;

// Per-frame audio / music state the visuals react to.
struct MusicState {
    FrameFeatures audio;
    float intensity = 0.3f;  // slow section energy
    float beatPhase = 0;     // 0..1 inside current beat
    float beatPulse = 0;     // decaying pulse on each beat
    // Slow multipliers from the song structure (intro sparse, chorus full, builds ramping...).
    float density = 1, speed = 1, glow = 1, saturation = 1;
    float energy = 0.5f;     // overall energy: tempo x section intensity x level (0..1)
    float kick = 0;          // envelope of strong bass hits (fast attack, ~0.3 s decay)
    std::array<float, NUM_BANDS> bandsFast{}; // quickly smoothed band levels (equalizer)
    float bpm = 120.f;       // the song's tempo
    double beat = 0;         // beats since the song's beat grid origin (bars are 4 beats: beat 0, 4, 8... downbeats)
    bool inDrop = false;     // in a DROP section, from its first beat to DROP_OUT_LEAD s before its end
    // Seconds of the song (not of the clock: slow motion, a pause stretch them) to the next drop() to come, down to
    // 0 as it hits, then to the one after; -1: none known (the song not analysed, no DROP section left). For a drop prepared, its scene in place on the beat.
    // A jump in the song makes it jump.
    float toDrop = -1.f;
    // How long a drop is, in seconds of the song: what is left of this one (to the end of inDrop); before it, what the next one will last. -1: not known.
    float dropFor = -1.f;
    bool hasSong = false;    // false while no song plays (no beat grid)
};

// What a HUD line is, so a world can give each kind its own typography (letter spacing, weight, a word of its
// own after the world's name...). The text, anchor and size stay the host's (the layout contract).
enum HudRole {
    HUD_PLAIN,    // anything else (toasts, hints, menus)
    HUD_TITLE,    // the song's title
    HUD_INFO,     // tempo and key under the title
    HUD_SECTION,  // the song section (VERSE, DROP...)
    HUD_WORLD,    // "WORLD · VARIANT"
    HUD_LABEL,    // HOLD, NEXT, SCORE, LINES...
    HUD_VALUE,    // the numbers under the labels
    HUD_NOTICE,   // a short notice floating on its own (combo, seek position)
    HUD_KEY,      // the key to press, in the bonus gauge
    HUD_TOAST,    // a celebration's big word (SLOW MOTION, QUAD, LEVEL 4)
    HUD_TOAST_SUB,// the line under it (+1200)
    HUD_HELP,     // the controls list (one line each)
    HUD_DIALOG,   // the lines of a centered message (paused, game over, loading)
    HUD_HINT,     // corner hints and status (next song, device, errors)
};

struct HudText {
    std::string text;
    float x, y;       // pixels (top-left origin); negative x = right aligned from the right edge
    float scale;
    float alpha;
    bool accent = false;
    bool center = false;
    HudRole role = HUD_PLAIN;
    bool clock = false; // a running time: every figure as wide as any other (it doesn't shiver)
};

// The unified HUD (hud.hpp, the default): the host letters every world's HUD in one typographic system and
// picks, line by line, the pale or the deep ink from the frame behind the letters; a world only gives the two
// inks and its accent in its own colors. sRGB.
struct HudInk {
    vec3 pale{0.95f, 0.94f, 0.91f};   // the letters over a dark world
    vec3 deep{0.16f, 0.15f, 0.17f};   // the letters over a light world
    vec3 accent{0.95f, 0.8f, 0.55f};  // the accented lines (a toast, the lit choice), either side
    bool quick = false;               // the world behind is turning over at once: the letters follow it at once too
};

// A filled rectangle under the HUD text (pixels, top-left origin): the world's backdrop tone (dark on dark
// worlds, light on pale ones), the accent color, or a given color.
struct HudRect {
    float x, y, w, h;
    float alpha;
    bool accent = false;
    bool custom = false; // use `color` (sRGB) instead
    vec3 color{};
};

// What a song brings to a world: a few song-derived inputs. A world may pick a variant from them (VECTOR
// picks its butterfly from the key's hue); the rest of its look is its own.
struct SongLook {
    bool hasSong = false;
    uint64_t seed = 0;      // song fingerprint x run seed x scene counter: different every run
    float hue = 0;          // key hue (radians): the key on the circle of fifths, +-30 degrees from the seed
    int key = 0;            // pitch class 0 = C .. 11 = B
    bool minor = false;
    float bpm = 120.f;
    float brightness = 0.5f, bassWeight = 0.5f, airWeight = 0.5f, dynamics = 0.5f, density = 0.5f;
    int variant = -1;       // forced variant index (--world NAME:VARIANT), -1: the world picks one
    int avoidVariant = -1;  // a variant not to pick (the one on screen when a world follows itself), -1: none
    float duration = 0;     // the song's length in seconds (0: unknown)
    float remaining = 0;    // seconds of the song left when this look is handed over (a world coming in mid-song)
    int difficulty = 2;     // the run's difficulty (DIFF_EASY 0, DIFF_NORMAL 1, DIFF_HARD 2, DIFF_EXPERT 3, DIFF_MASTER 4): the progression's pace
};
SongLook makeSongLook(const Footprint* fp, uint64_t seed); // fp null: no song (loading)

// The pace of the progression worlds (GIANT TREE, MEGACITY, LIBRARY...): they complete their scene in
// linesPerMinute() lines per minute of song, so one song of normal play sees the whole journey whatever its length;
// fewer on the easier difficulties (EASY, NORMAL, HARD, EXPERT), whose players clear fewer lines.
constexpr float LINES_PER_MINUTE[4] = {10.f, 12.f, 15.f, 17.f};
inline float linesPerMinute(int difficulty) { return LINES_PER_MINUTE[difficulty < 0 ? 0 : difficulty > 3 ? 3 : difficulty]; }
// Their tables are tuned on this many lines (a 3:20 song); a world scales its lines by SCENE_REF_LINES / sceneLines().
constexpr float SCENE_REF_LINES = 50.f;
constexpr float SCENE_LINES_MIN = 20.f, SCENE_LINES_MAX = 100.f;
// The lines a scene takes for the time left in the song (look.remaining, else its duration): linesPerMinute() x
// minutes, clamped to [SCENE_LINES_MIN, SCENE_LINES_MAX]; SCENE_REF_LINES when the length is unknown (no song,
// the viewer). Test hooks: REFALL_SCENE_LINES=N forces N, REFALL_LINES_PER_MINUTE=R changes the pace.
float sceneLinesFor(const SongLook& look);

// How a world looks from afar, used by the host to color transition fronts and to bridge very different
// brightnesses (paper white vs CRT black). Linear RGB.
// Declared once per world: the transition library is driven only by this data (no code or tuning per pair of
// worlds, so any world pairs with any other).
enum TransitionStyle : unsigned {
    TS_REBUILD = 1u << 0, // the stack re-materializes row by row, then the scene follows outward
    TS_RIPPLE = 1u << 1,  // a refracting ring from the board
    TS_INK = 1u << 2,     // an organic dissolve with inked / glowing edges
    TS_CURTAIN = 1u << 3, // the old world opens like curtains from the board's axis
    TS_LUMA = 1u << 4,    // darks first, highlights last
    TS_TILES = 1u << 5,   // board-sized cells flipping like cards, a ring per beat
    TS_ALL = 0xFFFFu,
};
struct TransitionHints {
    vec3 background{0.f};   // dominant backdrop color
    vec3 ink{1.f};          // the board's lines / blocks color (what the stack is drawn with)
    vec3 accent{1.f};       // a highlight color (glows, seals, phosphor)
    bool light = false;     // a light world (dark marks on a light ground)
    unsigned styles = 0;    // TransitionStyle bits this world likes to leave / enter by (0: no preference)
};

// The bridge: the neutral state every world can go to (when leaving) and come from (when entering), defined
// by the host from both worlds' hints: the scene gone, the well and the stack left in a plain form, drawn in
// `ink` over `color`. Both worlds meet there, so any pair stitches without knowing each other.
struct Bridge {
    vec3 color{0.f};   // linear RGB: the backdrop (a blend of both worlds' backgrounds)
    vec3 ink{1.f};     // linear RGB: the stack's lines / fill
    float amount = 0;  // 0: fully itself .. 1: fully the bridge
    bool entering = false; // false: leaving (the outgoing world), true: entering (the incoming one)
};

// Everything a world needs to draw one frame.
struct Frame {
    const Game& game;
    const MusicState& music;
    double time;                        // seconds since start
    float dt;                           // seconds since the last frame
    bool paused;                        // paused (or waiting for a song): the world holds still, dimmed
    bool dim;                           // dimmed without freezing (behind the game-over screen)
    float fade;                         // 0 black .. 1: startup fade in
    const std::vector<HudText>& hud;    // HUD text, in the world's own typography
    const std::vector<HudRect>& panels; // rectangles under the HUD text (refall-scene's menu)
    // A break between songs: the game is hidden. Draw the world alone, as if there were no game: no well (its
    // walls, glass, back panel, grid, floor), no hold / next boxes, no bonus gauge, no HUD plates; only the HUD
    // text given in `hud` (the corner title). `game` is then a blank board. The host crossfades this frame with
    // the whole one, so it must keep the same world, camera and light.
    bool bare = false;
    // The host captures the HUD's corner lines, big, for its title card (shown on black): a world whose lettering
    // adapts to the scene behind it (dark ink where the scene is light) letters them as over its darkest.
    bool card = false;
    // A world lettered by the host (World::hostText): each HUD line's box as the host letters it (pixels,
    // top-left origin: x0, y0, x1, y1), in `hud`'s order, for a scene that makes room for the text.
    const std::vector<vec4>* hudBoxes = nullptr;
    // The scene's setup and teardown, around a song: `setup` rises 0 -> 1 from the black before a song (the world
    // appearing, alone, then the game coming in) and stays 1; `teardown` rises 0 -> 1 after a song (the game fading
    // away, then the world alone fading to black) and is 0 otherwise. The same values in the world-alone frame and in
    // the whole one. A world makes something happen in them (its scene assembling, coming to life, or settling
    // and going away) rather than standing still; they run on the break's clock (through its holds too: the world
    // alone, a song's outro), and time keeps passing in them.
    // Test hooks: REFALL_TEST_SETUP=x / REFALL_TEST_TEARDOWN=x force them (with REFALL_BARE=1 for the world alone).
    float setup = 1.f, teardown = 0.f;
    // In a break's world-alone frame: the real game behind it (`game` is the blank board), for a world whose setup
    // shows the board's stack before the game comes in (SHADOW's little model); nullptr otherwise.
    const Game* live = nullptr;
};

class World {
public:
    virtual ~World() = default;
    // Creates the GL resources (the context is current). The destructor frees them.
    virtual bool init(int width, int height) = 0;
    virtual void resize(int width, int height) = 0;
    // The song: before the first frame (seconds 0, instant), then for each new song played in this world
    // (seconds > 0: the world performs its own change, e.g. its new colors fading in).
    virtual void setSong(const SongLook& look, float seconds) = 0;
    // Song phase: scene level 0 calm, 1 mid, 2 peak, with that phase's energy. seconds <= 0.1: instant (first
    // frame, viewer); else the world performs its own transition, in about `seconds`. impact 0..1:
    // how strongly a rising change hits (1: into a DROP section; a chorus's peak less).
    virtual void setLevel(int level, float energy, float seconds, float impact) = 0;
    // The first downbeat of a DROP section (never of a chorus, however loud), on the beat itself (setLevel came ~0.5 s
    // before): the world's signature hit, 0..1. The section that follows should stay alive and punchy with the music.
    virtual void drop(float strength) { (void)strength; }
    // The DROP section ends (MusicState::inDrop falls, DROP_OUT_LEAD before its last beat), whatever comes next: the
    // drop's look leaves.
    virtual void dropEnd() {}
    // A copy played through unseen while the world loads (Renderer::rehearse), before each of its drops, k = 0, 1...: a
    // world with several, each too long to be done with there, brings the kth on.
    virtual void rehearseDrop(int k) { (void)k; }
    // There too, k = 0, 1... until it returns false: what comes rarely (an animal passing by, minutes into a song) shown at
    // once, for a few frames.
    virtual bool rehearseRare(int k) { (void)k; return false; }
    // A new section inside the same level (chorus -> chorus...), or a level up: a light refresh, 0..1.
    virtual void refresh(float strength) { (void)strength; }
    virtual void onEvent(const GameEvent& ev, const Game& game) = 0;
    // Slow-motion bonus on / off.
    virtual void setBonus(bool on) = 0;
    // The player reached a new level.
    virtual void levelUp() {}
    virtual void kick(float amount) { (void)amount; }
    // Draws the whole frame (world, board, pieces, ghost, previews, gauge, effects, HUD) into `fbo` (the default
    // framebuffer or a host texture, width x height, display-ready sRGB-encoded colors).
    virtual void render(const Frame& f, GLuint fbo) = 0;
    // Board space -> window pixels (top-left origin). Must stay close to layout::project (the layout contract);
    // the default is the layout's reference camera.
    virtual vec2 project(const vec3& p) const;
    virtual TransitionHints hints() const = 0;
    // The HUD's lettering. A world the host letters (hostText() true; see text.hpp) draws no HUD text itself:
    // after render() the host letters each line of the frame's `hud` as hudLine styles it (its spans from h.text at
    // the size h.scale gives, its inks and effects, read every frame), at the line's anchor (ugl::hudLeft of its
    // width), and so is the title card, gliding from the middle into the very same lines. The default: a plain style.
    virtual bool hostText() const { return false; }
    virtual void hudLine(const HudText& h, text::Line& out);
    // The unified HUD's inks for line h (read every frame, like hudLine). The default: a world the host letters
    // gives its hudLine's ink (as the pale or the deep one, by its lightness) and accent; one lettering its own HUD
    // gives its hints(): its ink as the deep one on a light world, its accent. In unified mode a world
    // lettering its own HUD is handed its lines with alpha 0 (their text and roles kept): it draws none.
    virtual HudInk hudInk(const HudText& h);
    // Optional native exit / entrance: while a change of world runs, the host calls setBridge every frame
    // before render() (amount rises while leaving, falls while entering; 0 once it's over). A world that
    // supports it (returns true from bridgeable()) dissolves its own way toward the bridge: its scene calms and
    // fades to bridge.color, its stack turns to bridge.ink. Otherwise the host blends its frame toward the bridge.
    virtual bool bridgeable() const { return false; }
    virtual void setBridge(const Bridge& b) { (void)b; }
    // Variants: every world ships a few curated variants (palettes, materials... VECTOR's butterflies), listed in
    // its registry entry. setSong picks one from the SongLook (look.variant >= 0 forces it). The HUD shows
    // "WORLD · VARIANT", and hints() describes the active variant.
    virtual int variant() const { return 0; }
    // Testing: force the next slow-motion / quad animation (index in its pool, -1 = random).
    virtual void forceFx(int slow, int quadClear) { (void)slow; (void)quadClear; }
    // A scene drawn at a share of the resolution (scalableScene() true): made in buffers of
    // sceneScale() of the frame's size, upscaled, the pieces, the well, the previews and the HUD drawn over it at the
    // full resolution, sharp. The web's adaptive resolution lowers it (to 0.35) where frames come late, instead of the
    // whole page's; REFALL_WORLD_SCALE=x sets it natively (testing). A world reads it in render() and resizes its
    // scene's buffers when it changed.
    virtual bool scalableScene() const { return false; }
    void setSceneScale(float s) { sceneScale_ = std::clamp(s, 0.2f, 1.f); }
    float sceneScale() const { return sceneScale_; }
    // A scene drawn apart (splittableScene() true), that may be spread over several frames (scenesplit.hpp), the pieces
    // and the HUD still drawn at every frame: 1, whole at each, to 3 (a third of the frame rate). The web's adaptation
    // raises it first where frames come late, before lowering the scene's resolution; REFALL_SPLIT=n sets it natively
    // (testing).
    virtual bool splittableScene() const { return false; }
    void setSceneSplit(int n) { sceneSplit_ = std::clamp(n, 1, 6); }
    int sceneSplit() const { return sceneSplit_; }
    // The host, at each frame: how much faster than usual a cleared row's blocks leave (Game::clearPace; 1: OPTIONS >
    // HANDLING's usual pause after a line). With a short one the stack is down at once, and the next piece in play: what
    // stands over it (the blocks melting, breaking, sliding out) runs by dt * clearPace_.
    void setClearPace(float k) { clearPace_ = k; }
    // The host, at each frame: the seven pieces' colors in a drop told by the blocks (droptint.hpp; linear, at the board's left
    // and right), how much of them there is (0: none). The host lays them over the well, HOLD and NEXT by itself: this is for a
    // world that shows the blocks elsewhere too (SHADOW's model, those a cleared row throws out: inDrop()).
    struct DropTones { vec3 color[2][7]; float amount = 0.f; };
    void setDropTones(const DropTones& t) { dropTones_ = t; }
    // The blocks in the drop, drawn by the world itself in seven other colors (dropcolors.hpp; docs/drop-colors.md). The host, at
    // each frame, before render() (and as events come, the last frame's): how far each has changed, 0 its own color .. 1 the drop's.
    struct DropBlocks {
        vec3 color[7];                   // linear, by type
        float cell[Game::H][Game::W] = {}; // the stack's blocks (one number a piece)
        float loose = 0.f;               // the falling piece, its ghost, HOLD, NEXT
        bool back = false;               // on their way back (the change from the drop's color to its own)
    };
    // This world does it (else the host lays its filter over the picture: droptint.hpp).
    virtual bool dropColors() const { return false; }
    void setDropBlocks(const DropBlocks* d) { dropBlocks_ = d; }
    // The host, before setSong: the lines this world's scene takes from now on (sceneLinesFor). A new target
    // (the next song in the same world) applies from the lines played so far: what grew stays where it is.
    void setSceneLines(float lines) { pendingScene_ = std::max(1.f, lines); }

protected:
    int width_ = 1, height_ = 1;
    int sceneSplit_ = 1;
    float clearPace_ = 1.f;
    DropTones dropTones_;
    const DropBlocks* dropBlocks_ = nullptr;
    // How far a block of the stack has changed (the falling piece, its ghost, HOLD, NEXT: dropLoose()), and its color then: blockColor().
    // What a block throws (debris, dust, a splash) keeps that share, `k`, with it: dropAt() as it is thrown, and thrownAt(k) at each
    // frame as long as it moves (thrown just before the hit, it changes on its way), so that it stays in the drop's color wherever
    // it goes, after the drop too, and what already lay there stays in its own.
    float dropAt(int x, int y) const { return !dropBlocks_ ? 0.f : x < 0 || y < 0 || x >= Game::W || y >= Game::H ? dropBlocks_->loose : dropBlocks_->cell[y][x]; }
    float dropLoose() const { return dropBlocks_ ? dropBlocks_->loose : 0.f; }
    float thrownAt(float k) const { return dropBlocks_ && !dropBlocks_->back ? std::max(k, dropBlocks_->loose) : k; }
    vec3 blockColor(const vec3& own, int type, float k) const { return k <= 0.f || !dropBlocks_ ? own : lerp(own, dropBlocks_->color[type < 0 ? 0 : type > 6 ? 6 : type], k); }
    // A block that has left the well, in the drop's colors as long as the drop lasts (own: its color, linear).
    vec3 inDrop(const vec3& own, int type) const { return lerp(own, dropTones_.color[0][type < 0 ? 0 : type > 6 ? 6 : type], dropTones_.amount); }
    bool splitAt_ = false;
    float sceneScale_ = 1.f, sceneAt_ = 1.f; // (see scalableScene; sceneAt_: the share the scene's buffers were made at)
    // A scene's height in pixels at its share of the resolution (resize(), recording that share), and whether render()
    // must remake its buffers (the share changed since, or whether it is drawn over several frames)
    int sceneHeight(int lines) { sceneAt_ = sceneScale_; splitAt_ = sceneSplit_ > 1; return std::max(1, (int)std::lround(lines * sceneScale_)); }
    bool sceneRescaled() const { return sceneScale_ != sceneAt_ || splitAt_ != (sceneSplit_ > 1); }
    // The lines cleared since this world came in, for the worlds that grow with the play: one coming in
    // mid-game starts small and grows with the lines played in it; a new game starts it again from nothing.
    // (Test hook: REFALL_LINES_HERE=N holds it at N whatever the game does: exact stills of a stage.)
    int linesHere(const Game& g) {
        static const int forced = std::getenv("REFALL_LINES_HERE") ? std::atoi(std::getenv("REFALL_LINES_HERE")) : -1;
        if (forced >= 0) return forced;
        if (lineBase_ < 0 || g.lines() < lineBase_) lineBase_ = g.lines();
        return g.lines() - lineBase_;
    }
    // The lines the scene completes in (linesPerMinute() x the song's minutes, 20..100; 50 for a 3:20 song on HARD).
    float sceneLines() const { return pendingScene_ > 0.f ? pendingScene_ : sceneLines_; }
    // linesHere() on the SCENE_REF_LINES scale the progression tables are written in: SCENE_REF_LINES at scene
    // completion. Each line counts SCENE_REF_LINES / sceneLines() (half as much in a 100-line scene, 2.5 times in a
    // 20-line one). `extra` are real lines added on top (test hooks). When the target changes (a new song), the
    // progress made so far is kept and the new pace applies to the lines that follow (nothing jumps). A new game
    // starts it again from nothing.
    float paceLines(const Game& g, float extra = 0.f) {
        const int here = linesHere(g);
        if (here < paceLast_) { paceLine_ = 0; paceAt_ = 0.f; }
        paceLast_ = here;
        if (pendingScene_ > 0.f) {
            if (paceStarted_) { // the lines so far at the old pace, the next ones at the new (the first call: all at this one)
                paceAt_ += (here - paceLine_) * SCENE_REF_LINES / sceneLines_;
                paceLine_ = here;
            }
            sceneLines_ = pendingScene_;
            pendingScene_ = -1.f;
        }
        paceStarted_ = true;
        const float v = std::max(0.f, paceAt_ + (here - paceLine_ + extra) * SCENE_REF_LINES / sceneLines_);
        return std::round(v * 1024.f) / 1024.f; // (exactly 50 at the target, not 49.99998)
    }
    // Real lines -> the SCENE_REF_LINES scale (a span or a count of lines at the current pace).
    float paceScale() const { return SCENE_REF_LINES / sceneLines(); }

private:
    int lineBase_ = -1;
    float sceneLines_ = SCENE_REF_LINES, pendingScene_ = -1.f, paceAt_ = 0.f;
    int paceLine_ = 0, paceLast_ = 0;
    bool paceStarted_ = false;
};
