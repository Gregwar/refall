#pragma once
// The menu: the title (VOYAGE, CUSTOM (free play, in the code), SAVE SLOTS, OPTIONS, QUIT), the save slots, the voyages to choose from (the game's
// own, and those made from the player's YouTube playlists), the levels of the one chosen, free play's difficulty, playlist and
// starting level, the options, and the end of a run (debrief.cpp). Its state and its keys are here (menu.cpp); MenuLook draws it.
#include <algorithm>
#include <array>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <glad/gl.h>

#include "audio.hpp"
#include "campaign.hpp"
#include "freemodes.hpp"
#include "game.hpp"
#include "handling.hpp"
#include "wellshake.hpp"
#include "input.hpp"
#include "menubeat.hpp"
#include "menupaint.hpp"
#include "menusfx.hpp"
#include "playlists.hpp"
#include "saveslots.hpp"
#include "title.hpp"
#include "ugl.hpp"
#include "voyages.hpp"
#include "worlds/registry.hpp"

inline std::string gameTitle(bool upperCase) {
    std::string s = GAME_TITLE;
    if (upperCase)
        for (char& c : s) c = (char)((c >= 'a' && c <= 'z') ? c - 32 : c);
    return s;
}

// A colour per world for the campaign's squares (the 8-bit palette, in order of first appearance).
void menuWorldColor(const Campaign* camp, const std::string& spec, unsigned char out[3]);

class MenuLook;

class Menu {
public:
    // DEBRIEF: the end of a run (a game over, the voyage finished, or left by the player), before the menu's screen comes back.
    // VOYAGES: the voyages (the game's own first, then the player's) and the making of one from a playlist; the one
    // chosen then shows as CAMPAIGN. SLOTS: the save slots (saveslots.hpp), one to use or erase.
    // HANDLING: how the held keys repeat (handling.hpp), with a small well to try it in (menuhandling.cpp).
    // WORLDS: those free play picks from, switched on and off (menufree.cpp).
    enum Screen { TITLE, FREE, CAMPAIGN, DEBRIEF, VOYAGES, OPTIONS, GAMEPAD, SLOTS, GRAPHICS, WORLDS, HANDLING, EXPERIENCE, MENU };
    struct Choice {
        // SLOT_USE, SLOT_ERASE: the save slots' (`slot` the one: put in use, forgotten); PAD_REMAP, PAD_DEFAULT: the gamepad's (a remap started, its own mapping back); the menu stays
        enum Kind { NONE, QUIT, PLAY_FREE, PLAY_CAMPAIGN, SLOT_USE, SLOT_ERASE, PAD_REMAP, PAD_DEFAULT } kind = NONE;
        int slot = 0;
        int difficulty = DIFF_HARD;
        int level = 0;           // PLAY_CAMPAIGN: the level the run starts from (numbered through the voyage)
        std::string playlist;    // PLAY_FREE: the playlist chosen ("" : the command line's songs or the default)
        int freeLevel = 1;       // PLAY_FREE: the (speed) level the game starts at
        int mode = FREE_JOURNEY; // PLAY_FREE: its mode (freemodes.hpp)
        std::set<std::string> variantsOff; // PLAY_FREE: the variants it leaves out ("vanilla:EMBER")
        std::vector<char> worlds; // PLAY_FREE: those it plays in, by their registry index (empty: all)
    };

    Menu();
    ~Menu();
    void init(const Campaign* c, Progress* p);
    // Shows a screen; `message` (e.g. "GAME OVER") shows a moment over it, with `sub` under it.
    void open(Screen s, const std::string& message = "", const std::string& sub = "", bool bad = false);
    Screen screen() const { return screen_; }
    // OPTIONS over a game paused (the pause menu's): its pages as on the title's; BACK from the first one leaves it, told once
    // by leftOptions(), the menu then on the screen it was on.
    void openOptions();
    bool leftOptions();
    // The debrief at the end of a run, the Voyage's or free play's (debrief.cpp): a word (NEW BEST, GAME OVER), the score,
    // large, a Voyage run's path, a planet to a level, what is new on it played once (the levels beaten for the first time),
    // a quiet line (the lines, the difficulty, the best) and the choices. A key
    // goes on to the menu's screen, or plays again.
    struct Debrief {
        enum End { OVER, LEFT, COMPLETE } end = OVER; // (COMPLETE: the voyage's last level survived)
        bool free = false;     // free play's
        int score = 0, lines = 0, difficulty = DIFF_NORMAL;
        int best = 0;          // the best before it (0: none, not shown)
        bool newBest = false;
        int from = 0, last = 0; // the levels it went through (free play: `last`, the level reached)
        bool lastSurvived = false;
        std::vector<char> firsts; // each level survived, from `from` on: 1 when beaten for the first time
        int mode = FREE_JOURNEY; // free play's; a timed one is told by its time:
        bool won = false;
        int64_t time = 0, record = 0; // hundredths of a second: this run's, the best before it (0: none)
        int pieces = 0;
        std::string news;      // a song that couldn't be loaded ("" nothing)
        Choice retry;          // RETRY LEVEL: a run from the level the game ended on; free play's PLAY AGAIN (NONE: not offered)
    };
    void openDebrief(const Debrief& d);
    const Debrief& debrief() const { return debrief_; }
    // The frame on screen (the bound framebuffer's back buffer) kept as the next debrief's backdrop.
    void captureBackdrop(int w, int h);
    void dropBackdrop();
    // The title card's streak (streak.cpp), over the game's frame: the planets of the levels survived one after another in
    // this run, then the one of the level about to be played. All it draws with is made beforehand by prepareStreak, which
    // leaves the frame black.
    struct Streak {
        int level = 0, count = 0; // the level about to be played; how many before it were survived
        float t = 0;              // seconds since the card came; the last level survived joins the chain then
        float out = 0;            // 0 .. 1 as the card leaves
        Col ink;                  // the card's
        float cap = 0;            // the height of the world's capitals on it, pixels
    };
    void prepareStreak(int w, int h);
    void drawStreak(int w, int h, const Streak& s);
    // A game over without the menu (free play on songs given): told over the game, `again` how to go on.
    void drawGameOver(int w, int h, float t, int score, int best, const std::string& again);
    void setFreeDifficulty(int d) { freeDiff_ = d; }
    // Free play's starting level: the nearest of FREE_LEVELS; `focus` puts the free screen's focus on its row (shots).
    static constexpr int FREE_LEVELS[] = {1, 5, 10, 15, 20, 25, 30, 35, 40};
    static constexpr int FREE_LEVEL_COUNT = sizeof(FREE_LEVELS) / sizeof(FREE_LEVELS[0]);
    void setFreeLevel(int level, bool focus = false);
    int freeLevel() const { return FREE_LEVELS[lvlSel_]; }
    void setFreeMode(int mode) { freeMode_ = mode; }
    bool trying() const { return screen_ == HANDLING && trying_; } // (HANDLING's small well played in)
    void setRecords(const freemodes::Records* r) { records_ = r; } // (the app's: the save slot's in use)
    // The worlds switched on, by their registry index (empty: all of them); switched on alone, by their names.
    std::vector<char> worldsOn() const;
    void setWorldsOn(const std::vector<char>& on);
    void setCampaignDifficulty(int d) { diff_ = d; }
    // The Voyage's screen on a level and a difficulty (where a run left the player: what it changed then shows there).
    void showLevel(int level, int diff);
    int level() const { return level_; }
    // Where the player was in the menu (kept between launches): the title entry, the voyage open and its difficulty, free
    // play's difficulty, starting level and playlist, the options. The Voyage always opens on the level to beat.
    struct Place {
        int titleItem = -1, voyageDiff = -1, freeDiff = -1, freeLevel = -1;
        int music = -1, sounds = -1; // the menu's music, its small sounds: 1 on, 0 off (-1: not said)
        gfx::Settings graphics; // OPTIONS > GRAPHICS (all AUTO when not said)
        Handling handling;      // OPTIONS > HANDLING
        int shake = -1;         // OPTIONS > EXPERIENCE > WELL SHAKE (WellShake::Level; -1: not said)
        int beatShake = -1;     // OPTIONS > EXPERIENCE > SHAKE ON BEAT: 0 off, 1 every beat, 2 every second one
        int dropFrame = -1, dropBlocks = -1; // OPTIONS > EXPERIENCE > DROP INDICATOR, DROP BLOCKS: 0 off, 1 on (-1: never chosen: the indicator off, the blocks on)
        int light = -1;         // OPTIONS > MENU > COLORS: 0 dark, 1 light
        int stats = -1;         // OPTIONS > GRAPHICS > STATS: 0 off, 1 on
        int rate = -1;          // OPTIONS > GRAPHICS > FRAME RATE (the Xbox): RATE_..., -1 never chosen
        int freeMode = -1;
        std::string oneWorld, oneVariant;
        // free play's worlds and variants switched off, each mode its own, by their ids ("a,b": one it doesn't know yet is on)
        std::array<std::string, FREE_MODE_COUNT> worldsOff, variantsOff;
        std::string playlist, voyage; // voyage: the custom voyage open ("" the main one)
        bool operator==(const Place& o) const {
            return titleItem == o.titleItem && voyageDiff == o.voyageDiff && freeDiff == o.freeDiff && freeLevel == o.freeLevel &&
                   freeMode == o.freeMode && oneWorld == o.oneWorld && oneVariant == o.oneVariant && variantsOff == o.variantsOff && worldsOff == o.worldsOff && music == o.music && sounds == o.sounds && graphics == o.graphics && handling == o.handling && shake == o.shake && beatShake == o.beatShake && dropFrame == o.dropFrame && dropBlocks == o.dropBlocks && light == o.light && stats == o.stats && rate == o.rate && playlist == o.playlist && voyage == o.voyage;
        }
        bool operator!=(const Place& o) const { return !(*this == o); }
    };
    Place place() const;
    // Back to a saved place; the difficulties only when `difficulties`.
    void restore(const Place& p, bool difficulties);
    // Its OPTIONS alone (a song played straight away, with no menu).
    void restoreOptions(const Place& p);
    // Everything as on the game's first launch: the title's first entry, the main voyage, the default
    // difficulties and playlist (another save slot put in use, or the one in use erased).
    void resetPlace();
    void setInput(const Input* in) { input_ = in; } // (the gamepad page shows its remap)
    bool music() const { return music_; } // the menu's music wanted (OPTIONS > MENU > MUSIC)
    bool light() const { return light_; } // (OPTIONS > MENU > COLORS)
    bool sounds() const { return sounds_; } // its small sounds wanted (OPTIONS > MENU > SOUNDS)
    // What the last update() has to be heard for (menusfx.hpp), once; nothing when they are off.
    std::vector<MenuSound> takeSounds() { return std::exchange(heard_, {}); }
    const gfx::Settings& graphics() const { return gfx_; } // OPTIONS > GRAPHICS
    bool stats() const { return stats_; }                  // OPTIONS > GRAPHICS > STATS: what the frames cost, in a corner
    const Handling& handling() const { return hd_; }        // OPTIONS > HANDLING
    // OPTIONS > GRAPHICS > FRAME RATE, on the Xbox alone: the 60 frames a second it gives an app; 120 on a screen that has
    // them, in the worlds light enough; as many as the machine can. On trial: not kept, each start is at 60 again.
    enum { RATE_60, RATE_120, RATE_FREE, RATES };
    int frameRate() const { return rate_; }
    void setFrameRate(int r) { rate_ = std::clamp(r, 0, RATES - 1); } // (held so, the player's choice kept as it was)
    int wellShake() const { return shake_; }                // OPTIONS > EXPERIENCE > WELL SHAKE
    int beatShake() const { return beatShake_; }           // OPTIONS > EXPERIENCE > SHAKE ON BEAT
    // OPTIONS > EXPERIENCE > DROP INDICATOR: a ring and a thick frame round the well tell the drop (DropRings); DROP BLOCKS: so do the
    // blocks, in the drop's colors (DropColors).
    bool dropFrame() const { return dropFrame_ > 0; }
    bool dropBlocks() const { return dropBlocks_ != 0; }
    static constexpr float TRY_FALL = 1.5f; // its small well's fall, rows a second
    bool takeCut() { return std::exchange(tryCut_, false); } // a piece appeared or turned in it (Input::cutShift)
    // An options page's "done", in the rows' place for a moment (instead of a message over the menu).
    void note(Screen s, const std::string& text) { screen_ = s; note_ = text; noteT_ = NOTE_TIME; }
    // The opening (the game's first launch, or REFALL_MENU_INTRO=1): the title's planet comes up, its ring sweeps round it,
    // the pieces land on it, then the name and the menu; a key hurries it to its end.
    static constexpr float INTRO_END = 6.f;
    void startIntro() { introT_ = 0.f; }
    static bool loadPlace(const std::string& path, Place& p);
    static bool savePlace(const std::string& path, const Place& p);
    // The save slots (the slots' screen shows what each holds, read again by slotsChanged()); the app's.
    void setSlots(const SaveSlots* s) { slots_ = s; }
    void slotsChanged();
    // Free play's playlists (the free screen picks one); the store is the app's. Without one (the web build) the Voyage's songs
    // are the only playlist, locked.
    void setPlaylists(PlaylistStore* s) { playlists_ = s; }
    // The custom voyages; `open` makes the app's campaign and progress those of a voyage ("" the main one), false if
    // it can't be read.
    void setVoyages(VoyageStore* s, std::function<bool(const std::string&)> open) { voyages_ = s; openVoyage_ = std::move(open); }
    // A voyage becomes the one the Voyage's screen shows (on the level it was on this session, else the one to beat); false
    // if it can't be opened.
    bool selectVoyage(const std::string& id);
    const std::string& voyage() const { return voyageId_; }
    bool editing() const { return editing_; }
                                                // (typing a playlist: letters are text, not shortcuts)
    bool fetching() const { return fetch_.valid() || vFetch_.valid(); }
    bool fetchDone() const {
        auto done = [](const auto& f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
        return done(fetch_) || done(vFetch_);
    }
    // What the menu's music is doing (the menu moves with it): the music listened to beforehand, where it is (seconds) and
    // how loud it plays (0 .. 1).
    void setBeat(std::shared_ptr<const MenuBeat> b) { beat_ = std::move(b); }
    bool hasBeat() const { return beat_ != nullptr; }
    void setBeatTime(double t, float gain) { beatT_ = t; beatGain_ = gain; }
    // ---- touched directly (pointer.hpp). px: the frame's pixels in a CSS pixel, 0 when no touch screen is in use (the menu
    // then looks and works as ever). tap() finds what is under a finger and gives the key that does it (A_COUNT: none), to
    // be pressed for the next update(); drag() turns a finger's way along the Voyage into levels.
    void setTouch(float px) { touch_ = px; }
    Action tap(float x, float y);
    int drag(float dx);
    Action pinch(int way);
    // One frame of navigation; a choice ends the menu.
    Choice update(const Input& in, float dt);
    // Draws the screen over the whole bound framebuffer.
    void render(int fbw, int fbh);
    bool screenshot(const std::string& path, int w, int h);
    Painter& painter() { return paint_; } // (its fonts, for what else is drawn in the menu's hand: the title card's difficulty)

private:
    Painter paint_;
    friend class MenuLook;
    std::shared_ptr<MenuLook> look_; // (made at the first frame)
    MenuLook& look();
    void drawMessage();
    // the debrief (debrief.cpp)
    Debrief debrief_;
    float debT_ = 0, leaveT_ = -1, enterT_ = 1e9f; // seconds into it; since a key ended it; since the menu came back
    GLuint backdrop_ = 0;
    int backW_ = 0, backH_ = 0;
    float backLuma_ = 0; // its mean lightness
    void drawFigures(int shown, int n, float x, float y, float size, Col c, float settled);
    // A level's planet (pixels): `lit` from 0, not beaten yet, in grey, to 1, beaten, in its colours.
    // `next` 0 .. 1: the light of the one to beat.
    void drawLevelPlanet(int level, float x, float y, float r, float lit, float alpha, float next = 0.f);
    struct PathLayout;
    PathLayout pathLayout(float cx, float cy, float u) const;
    float drawPath(const PathLayout& l, float t, float out); // the lowest it goes
    float pathTime() const; // when all of it has been told
    void drawLight(float cx, float y, float half, float k, Col c, float u);
    std::vector<std::pair<std::string, Choice>> debItems_; // its choices (MENU, the last: none)
    int debSel_ = 0;
    bool updateDebrief(const Input& in, float dt, Choice& out); // true while it shows
    void drawDebrief(int w, int h);
    void drawTimed(float cx, float base, float size, float room, float u, float ws, float out);
    void drawEnterFade();
    std::shared_ptr<const MenuBeat> beat_;
    double beatT_ = 0;
    float beatGain_ = 0;
    float fw_ = 1920, fh_ = 1080; // the frame, pixels
    // Portrait (a window taller than wide): a column 1080 units across (pk_ pixels each; more of them across a window not much
    // taller than wide, so that 1900 fit in its height) and ph_ high, used between pTop_ and pBottom_.
    static float uprightUnit(float w, float h) { return std::min(w / 1080.f, h / 1900.f); }
    bool portrait_ = false;
    float pk_ = 1, ph_ = 1920, pTop_ = 0, pBottom_ = 1920;

    // ---- what can be touched on the screen as last drawn: the box an entry has (pixels), whatever its size a finger's
    // breadth across, and what it is
    enum What { T_BACK, T_ROW, T_SLOT, T_ERASE, T_YES, T_NO, T_LEVEL, T_PLAY, T_WIDE, T_CLOSER, T_DIFFICULTY, T_TO_BEAT, T_CHOICE, T_WORLD, T_ALONE, T_ALL, T_LESS, T_MORE, T_FREE, T_PRESET, T_VARIANT, T_VARIANTS }; // (T_FREE: an entry of free play's, its row * 16 + it)
    struct Target { float x0, y0, x1, y1; What what; int i; };
    std::vector<Target> targets_;
    float touch_ = 0.f, dragged_ = 0.f;
    static constexpr float FINGER = 44.f; // CSS pixels
    int aimed_ = -1, aimedAt_ = 0; // the target tapped (a What; -1 none), for the next update
    void applyAim();

    // ---- the sounds: what changed over an update, said (menu.cpp); the debrief's moments, by its clock (debrief.cpp)
    struct Focus { // where the menu is
        Screen screen;
        int step;     // how deep in the screen (a link being typed, a question asked...)
        int row, col; // what is chosen, up and down, left and right
        int value;    // of a setting (or a sum of them)
        bool wide;    // the whole voyage in view
        bool operator==(const Focus& o) const { return screen == o.screen && step == o.step && row == o.row && col == o.col && value == o.value && wide == o.wide; }
    };
    Focus focus();
    std::vector<MenuSound> heard_;
    int wideSeen_ = -1; // the whole voyage in view at the end of the last update (it may end by itself since; -1: not on it)
    void say(MenuSound::Kind k, int note = 0, float gain = 1.f) { if (sounds_) heard_.push_back({k, note, gain}); }
    void sayChanges(const Focus& was, const Input& in, const Choice& c, bool refused);
    void sayDebrief(float t0, float t1);
    int levelNote(int level) const;
    Choice step(const Input& in, float dt); // a frame of navigation

    // ---- the state
    void updateVoyage(const Input& in, Choice& ch);
    bool newcomer() const;
    int level_ = 0;             // the level chosen
    bool levelPlaced_ = false;  // put on the level to beat, the first time the voyage shows
    bool wideHeld_ = false;     // (up / down still held since they opened the whole voyage)
    float okAt_ = -9.f;         // when OK was last pressed on a level (shown: a pulse, or a lock that holds)
    // free play
    PlaylistStore* playlists_ = nullptr;
    enum FreeRow { FR_MODE, FR_DIFFICULTY, FR_LEVEL, FR_PLAYLIST, FR_WORLDS, FREE_ROWS }; // (from the top; the difficulty and the level in one frame)
    bool freeRowShown(int row) const {
        return freemodes::levels(freeMode_) || (row != FR_DIFFICULTY && row != FR_LEVEL);
    }
    int freeMode_ = FREE_JOURNEY;
    bool diffIn_ = false; // in the difficulty's frame (OK, then BACK out of it): the arrows set the difficulty and the level
    const freemodes::Records* records_ = nullptr;
    void updateFree(const Input& in, int dx, int dy, Choice& ch);
    // the worlds as planets, the one that leads (WorldEntry::leads), then the others by name (each with the face it has on the Voyage), in rows
    struct WorldPick { int world = 0, face = 0; };
    std::vector<WorldPick> freeWorlds_;
    const std::vector<WorldPick>& freeWorlds();
    struct WorldRows { std::vector<int> first; int row(int i) const; float x(int i) const; int rows() const { return (int)first.size() - 1; } };
    WorldRows worldRows();
    void updateWorlds(const Input& in, int dx, int dy, float dt);
    bool worldOn(int i) { return !worldsOff().count(worlds::id(freeWorlds()[(size_t)i].world)); }
    int worldsOnCount();
    struct LeftOut { std::set<std::string> worlds, variants; }; // ("vanilla", "vanilla:EMBER")
    std::array<LeftOut, FREE_MODE_COUNT> leftOut_; // each mode its own (NONSTOP: one_, oneVariant_ instead)
    std::set<std::string>& worldsOff() { return leftOut_[(size_t)freeMode_].worlds; }
    const std::set<std::string>& worldsOff() const { return leftOut_[(size_t)freeMode_].worlds; }
    std::set<std::string>& variantsOff() { return leftOut_[(size_t)freeMode_].variants; }
    const std::set<std::string>& variantsOff() const { return leftOut_[(size_t)freeMode_].variants; }
    // NONSTOP plays in one world alone, chosen by itself (an id; VANILLA at first).
    bool oneWorld() const { return freeMode_ == FREE_NONSTOP; }
    int theOne(); // (its place in freeWorlds)
    std::string one_ = "vanilla", oneVariant_; // (its variant: a name, or empty: any)
    // A world's variants, switched one by one: a button of their own shows them (V, RB), BACK leaves them.
    bool worldIn_ = false;
    int variantAt_ = 0; // the cursor in it (-1, NONSTOP: any of them)
    const std::vector<std::string>& variantsOf(int i) { return worlds::entry(freeWorlds()[(size_t)i].world).variants; }
    std::string variantId(int i, int k) { return std::string(worlds::id(freeWorlds()[(size_t)i].world)) + ":" + variantsOf(i)[(size_t)k]; }
    bool variantOn(int i, int k); // (NONSTOP: whether it is the one)
    void switchVariant(int i, int k);
    std::set<std::string> variantsLeftOut() const;
    int worldSel_ = 0;
    float worldsNo_ = 0; // (seconds left of a word: the last one on stays on)
    bool refusedNow_ = false;
    int freeRow_ = 0, plSel_ = 0, lvlSel_ = 0; // (plSel_ 0: the chillout playlist, free play's default)
    bool editing_ = false, plMsgBad_ = false;
    std::string editText_, plMsg_;
    struct Fetched { bool ok = false; std::string url, title, error; int count = 0; };
    std::future<Fetched> fetch_;
    std::vector<PlaylistEntry> plChoices() const; // the playlists to pick from, the most recent first
    // the voyages: the game's own, the player's, then "add a playlist"; making one: its playlist's link (step 1), being read,
    // then its name (step 2, the playlist's title to start with)
    VoyageStore* voyages_ = nullptr;
    std::function<bool(const std::string&)> openVoyage_;
    std::string voyageId_, voyageTitle_;       // the voyage the Voyage's screen shows ("" the main one)
    std::map<std::string, int> voyageLevel_;   // the level each voyage was on, this session
    int vSel_ = 0, vStep_ = 0;
    bool vShuffle_ = false; // the new voyage's songs shuffled (its checkbox: Space / gamepad X), else the playlist's order
    int vRow_ = 0;          // naming a voyage, the focus: 0 its name, 1 the SHUFFLE SONGS checkbox (up / down)
    std::vector<VoyageProgress> vProg_;        // how far each one went (read when the screen opens)
    std::string vUrl_, vLink_, vDelete_;       // the playlist read, the link typed, a voyage DEL was pressed on once
    std::vector<std::string> vEntries_;
    struct VFetched { bool ok = false; std::string url, title, error; std::vector<std::string> entries; };
    std::future<VFetched> vFetch_;
    void enterVoyage(std::string id);          // selectVoyage, then its screen

    // ---- state
    const Campaign* camp_ = nullptr;
    Progress* progress_ = nullptr;
    Screen screen_ = TITLE;
    int titleItem_ = 0, freeDiff_ = DIFF_NORMAL, diff_ = DIFF_NORMAL;
#ifdef REFALL_WEB
    static constexpr int TITLE_ITEMS = 4; // (a page isn't quit)
    static constexpr int TI_VOYAGE = 0, TI_FREE = 1, TI_SLOTS = 2, TI_OPTIONS = 3, TI_QUIT = -1;
#else
    static constexpr int TITLE_ITEMS = 5;
    static constexpr int TI_VOYAGE = 0, TI_FREE = 1, TI_SLOTS = 2, TI_OPTIONS = 3, TI_QUIT = 4;
#endif
    // the options: 0 the gamepad's page, 1 the handling's, 2 the graphics', 3 the experience's, 4 the menu's music on or off,
    // 5 its sounds, 6 its colours, dark or light (kept with the menu's place, the same on every save slot)
    static constexpr int MENU_ITEMS = 3;
    bool updates() const; // (the web: a sixth row, CHECK FOR UPDATE; not over a game paused)
    int optionItems() const { return updates() ? 6 : 5; }
    bool music_ = true, sounds_ = true;
    int shake_ = WellShake::MEDIUM;
    int beatShake_ = WellShake::BEATS;
    int dropFrame_ = -1, dropBlocks_ = -1;
    bool light_ = false; // (its ground nearly white, its words dark)
    int optSel_ = 0, menuSel_ = 0, optYes_ = 0;
    bool overGame_ = false, optLeft_ = false; // (opened from a game's pause; BACK pressed there)
    Screen optFrom_ = TITLE;
    // the save slots (left / right): OK on the one in use erases it (it asks first: YES / NO, NO focused), on another puts
    // it in use; Esc leaves
    const SaveSlots* slots_ = nullptr;
    std::vector<SaveSlots::Summary> slotSum_;
    int slotSel_ = 0;
    bool slotConfirm_ = false;
    // the gamepad's page: 0 remap it control by control, 1 its default mapping back; while a remap runs (`input_`
    // tells), the control asked for
    static constexpr int PAD_ITEMS = 2;
    int padSel_ = 0;
    // the graphics' page: anti-aliasing, shadows, effects, resolution, the GPU, each AUTO or forced, and the stats (left / right
    // or OK go through its values)
    static constexpr int GFX_ITEMS = 6;
    int stats_ = 0;
    static bool rates(); // (the Xbox: a seventh row, FRAME RATE)
#ifdef REFALL_XBOX
    int rate_ = RATE_120;
#else
    int rate_ = RATE_60;
#endif
    int rateChosen_ = -1; // (what is saved)
    gfx::Settings gfx_;
    int gfxSel_ = 0;
    // the experience's page: how much the well shakes, by the drop's beats too, the drop's indicator, its blocks (left /
    // right or OK go through its values)
    static constexpr int XP_ITEMS = 4;
    int xpSel_ = 0;
    // the handling's page: its five values (left / right, faster as it is held), then the small well played in (Esc or B
    // leaves it), then the defaults back
    enum { HD_TRY = Handling::ROWS, HD_RESET, HD_ITEMS };
    int hdTo_ = 0; // RESET TO's button: DEFAULT, FAST
    Handling hd_;
    int hdSel_ = 0;
    float hdHeld_ = 0;
    bool trying_ = false, tryCut_ = false;
    Game tryGame_;
    float tryFall_ = 0;
    void emptyTry();
    void updateHandling(const Input& in, int dx, int dy, float dt);
    const Input* input_ = nullptr;
    // a choice's "done" (SLOT 2 ERASED, GAMEPAD REMAPPED...), told in the rows' place for a moment
    static constexpr float NOTE_TIME = 2.2f;
    std::string note_;
    float noteT_ = 0;
    float time_ = 0, msgT_ = 0;
    float introT_ = -1.f; // the opening's time (< 0: none)
    std::string msg_, msgSub_;
    bool msgBad_ = false;
};
