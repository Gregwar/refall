// Refall: a minimalist, music-driven falling-block puzzle game.
#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include "icon.inc"
#include "title.hpp"
#include "headless.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

#include "audio.hpp"
#include "campaign.hpp"
#include "carddiff.hpp"
#include "clearedword.hpp"
#include "game.hpp"
#include "freemodes.hpp"
#include "goalline.hpp"
#include "runclip.hpp"
#include "input.hpp"
#include "library.hpp"
#include "menu.hpp"
#include "menuworlds.hpp"
#include "pace.hpp"
#include "platform.hpp"
#include "playkeys.hpp"
#include "renderer.hpp"
#include "saveslots.hpp"
#include "songplan.hpp"
#include "voyages.hpp"
#include "voyageviewer.hpp"
#include "web.hpp"
#include "gpuprofile.hpp"
#include "youtube.hpp"

namespace fs = std::filesystem;

#if defined(_WIN32) && !defined(REFALL_XBOX)
// Laptops with two GPUs: ask the NVIDIA and AMD drivers for the discrete one.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

// Linux machines with two GPUs (an integrated one driving the screen, a discrete one for offload): render on the
// discrete one through PRIME offload, unless the user already chose (their own variables, or REFALL_GPU=integrated).
// Returns whether it changed anything, so a failed window can be retried without it.
static bool preferDiscreteGpu(int gpuSetting) {
#if defined(__linux__)
    const char* pref = std::getenv("REFALL_GPU");
    if (pref && std::strcmp(pref, "integrated") == 0) return false;
    if (!pref && gpuSetting == 2) return false; // (OPTIONS > GRAPHICS > GPU: POWER SAVING)
    if (std::getenv("__NV_PRIME_RENDER_OFFLOAD") || std::getenv("__GLX_VENDOR_LIBRARY_NAME") || std::getenv("DRI_PRIME"))
        return false;
    if (fs::exists("/proc/driver/nvidia/version")) {
        setenv("__NV_PRIME_RENDER_OFFLOAD", "1", 0);
        setenv("__GLX_VENDOR_LIBRARY_NAME", "nvidia", 0);
        setenv("__VK_LAYER_NV_optimus", "NVIDIA_only", 0);
    } else {
        setenv("DRI_PRIME", "1", 0); // Mesa: the other GPU when there is one, no change otherwise
    }
    return true;
#else
    return false;
#endif
}
static void undoDiscreteGpu() {
#if defined(__linux__)
    unsetenv("__NV_PRIME_RENDER_OFFLOAD");
    unsetenv("__GLX_VENDOR_LIBRARY_NAME");
    unsetenv("__VK_LAYER_NV_optimus");
    unsetenv("DRI_PRIME");
#endif
}

struct Options {
    std::vector<std::string> paths;
    bool cheatSkip = false;  // --cheat-skip: S completes the song
    bool autoplay = false, mute = false, fullscreen = false, hidden = false, shuffle = true;
    bool dropFrame = false, dropBlocks = true; // --drop-indicator: with it, --no-drop-blocks: without them, whatever OPTIONS > EXPERIENCE says
    bool stream = false; // --stream: played from afar (tools/stream.py)
    std::string shotPrefix;
    int shotCount = 0;
    bool phaseShots = false;
    float shotTime = 25.f;
    uint64_t seed = 0;
    std::string clipPath; // --clip: record a video around the first drop of the first song, then exit
    float clipBefore = 4.f, clipAfter = 6.f;
    float clipAt = -1.f; // the clip's moment (song seconds), the first drop when < 0
    bool clipBreak = false; // --clip-break: the clip spans the break after the first song
    std::string analysisPath; // --analysis: write the first song's beat grid, structure and scene plan as JSON, then exit
    std::string world;   // forced world "NAME" or "NAME:VARIANT" (as shown in the corner), "" = picked per song
    bool worldOnPeak = false; // also change world when a long song rises into a peak
    std::string toWorld, transition; // --transition-shots: the world changed to, the transition forced
    std::string transitionShots; int transitionShotCount = 8;
    std::string reviewPath; // --review-shot: one snapshot of a song scene with a filled board, then exit
    int reviewLevel = -1;   // scene level to show (0 calm, 1 mid, 2 peak), -1 any
    int width = 1600, height = 900;
    // Modes: the title screen (the default when the game is started with no songs and no offline render), free
    // play straight away (--free, or songs given), or a Voyage run straight away (--voyage-level, --zone).
    bool menu = false;         // start on the title screen
    bool menuEnabled = false;  // game overs and Q go back to the menu (the title screen or --voyage-level, when playing)
    bool keptOptions = false;  // played, not rendered to a file: with the menu's OPTIONS as they were left, menu or not
    int difficulty = DIFF_HARD; bool difficultyGiven = false;
    int level = 1; bool levelGiven = false; // --level: free play's starting level
    int mode = FREE_JOURNEY; bool modeGiven = false; // --mode: free play's
    std::string worlds;        // --worlds A,B: free play in these alone
    std::string runClip;       // --clip with --mode 40 or garbage: the whole run
    float speedMul = 1.f;      // free play's gravity multiplier (--difficulty: HARD 1, or a number)
    std::string stage;         // a Voyage run straight away: --zone Z[:K], or "L<n>" for --voyage-level n
    std::string campaignPath, progressPath, playlistsPath;
    std::string menuShot, menuScreen = "title"; // --menu-shot: a screenshot of a menu, then exit
    int menuLevel = 0;         // --menu-level N: the Voyage on that level
    float menuTime = 0.f;      // --menu-time: the shot taken this many seconds into the screen (a debrief's animation)
    std::string menuClip;      // --menu-clip: a video of the menus walked through, then exit
    bool menuDemo = false;
    std::string menuDemoKind; // --menu-demo start, middle, late: how far the Voyage went; normal-done: all of it cleared on NORMAL, some on EASY, none on HARD
    bool menuMusic = true;     // --no-menu-music: the menu stays silent (no music bed)
    // refall-voyage-viewer: a campaign reviewed (its songs in their worlds, the computer playing), from a song
    bool viewer = false;
    int viewStage = 1, viewSong = 1;
    std::string viewShot;     // --shot: the viewer saved after --shot-after seconds of the first song, then exit
    float viewShotAfter = 8.f;
};

// Test hook: REFALL_TEST_PLAY=1 runs the game as when played (the menus, breaks, game overs) without a window: on the GPU
// with no sound, the songs on a simulated clock; REFALL_TEST_TAIL=S starts each song S seconds before its end,
// REFALL_TEST_KEYS="T:KEY,..." presses keys (up, down, left, right, ok, back, pause, quit, skip) at T seconds of the run,
// REFALL_TEST_SHOTS="T:FILE.png,..." saves the frame at T seconds, REFALL_TEST_QUIT=T stops the run at T seconds.
#ifdef REFALL_XBOX // (xbox/start.cpp)
bool xboxScreen120(bool on); // the screen at 120 Hz, or back in the console's own mode: whether it is as asked
void xboxHalfBlank();        // waits for the next blank of that screen, told to the app or not
double xboxScanLine();       // how far down the screen's scan is, 0 to 1 (-1: in the blank, or not known)
#endif
static bool g_refresh = false; // the window must be drawn again (uncovered)
static std::chrono::steady_clock::time_point g_startTime; // (the menu's first frame is timed from it)
static bool testPlay() {
    static const bool on = std::getenv("REFALL_TEST_PLAY") != nullptr;
    return on;
}
static std::vector<std::pair<double, std::string>> testList(const char* env);
// "T:hold-left-0.6" among a test's keys: held as a player does, 0.6 s from T on (left, right, down: the menu's and the game's).
static void testHolds(const std::vector<std::pair<double, std::string>>& keys, double now, float dt, Input& in) {
    static const struct { const char* name; Action game, menu; } HOLD[] = {{"left", A_LEFT, A_UI_LEFT}, {"right", A_RIGHT, A_UI_RIGHT}, {"down", A_SOFT, A_UI_DOWN}};
    for (const auto& [t, k] : keys) {
        const size_t dash = k.rfind("hold-", 0) == 0 ? k.find('-', 5) : std::string::npos;
        if (dash == std::string::npos || now < t || now >= t + std::atof(k.c_str() + dash + 1)) continue;
        for (const auto& h : HOLD)
            if (k.substr(5, dash - 5) == h.name) { in.testHold(h.game, dt); in.testHold(h.menu, dt); }
    }
}
static std::vector<std::pair<double, std::string>> testList(const char* env) {
    std::vector<std::pair<double, std::string>> out;
    const char* v = std::getenv(env);
    std::string s = v ? v : "";
    for (size_t a = 0; a < s.size();) {
        size_t b = s.find(',', a);
        if (b == std::string::npos) b = s.size();
        const std::string item = s.substr(a, b - a);
        const size_t c = item.find(':');
        if (c != std::string::npos) out.push_back({std::atof(item.substr(0, c).c_str()), item.substr(c + 1)});
        a = b + 1;
    }
    return out;
}

// Test hook: REFALL_WARMUP=S plays S seconds (default 12) before a shot or a clip, so that the board fills and a
// world that accumulates (FLUO's paint) has time to build up.
// Test hook: REFALL_CLIP_VELOCITY / REFALL_CLIP_PACE given as "A:B" ramp from A to B over the song times of REFALL_CLIP_RAMP
// ("T0:T1"); a single number is constant. (tools/demo.py: every shot of a continuous trailer at the same values.)
static float clipRamp(const char* var, double songTime, float none) {
    const char* v = std::getenv(var);
    if (!v) return none;
    float a = 0.f, b = 0.f;
    if (std::sscanf(v, "%f:%f", &a, &b) != 2) return (float)std::atof(v);
    float t0 = 0.f, t1 = 1.f;
    const char* r = std::getenv("REFALL_CLIP_RAMP");
    if (!r || std::sscanf(r, "%f:%f", &t0, &t1) != 2 || t1 <= t0) return b;
    return a + (b - a) * saturate(((float)songTime - t0) / (t1 - t0));
}

static double warmup() {
    static const double w = std::getenv("REFALL_WARMUP") ? std::max(0.0, std::atof(std::getenv("REFALL_WARMUP"))) : 12.0;
    return w;
}

static void usage() {
    std::printf(
        "usage: refall [options] [songs or folders...]\n"
        "  (default: a built-in YouTube playlist, via yt-dlp; local files, folders and other YouTube\n"
        "   playlist/video URLs work too)\n"
        "  --fullscreen         start fullscreen\n"
        "  --size WxH           window size (default 1600x900)\n"
        "  --seed N             fixed run seed (default: random each run)\n"
        "  --world NAME[:VARIANT]  play every song in this world (and variant), as shown in the bottom-left\n"
        "                       corner (e.g. vector, vector:monarch, vector:1); T / Y moves on to the next one\n"
        "  --list               print the worlds and their variants, then exit\n"
        "  --world-on-peak      also change world when a song rises into a peak after a minute in one world\n"
        "  --in-order           play songs in order (default: random order)\n"
        "  --autoplay           let the computer play\n"
        "  --cheat-skip         S completes the song, or on the Voyage's screen clears the four levels round the one chosen (testing;\n"
        "                       S is then no soft drop); Ctrl+Shift+Left/Right also seek in a Voyage's song\n"
        "  --mute               no sound\n"
        "  --drop-indicator     the ring closing in and the thick frame that tell a drop (OPTIONS > EXPERIENCE > DROP INDICATOR)\n"
        "  --no-drop-blocks     the blocks in their own colors through a drop (OPTIONS > EXPERIENCE > DROP BLOCKS)\n"
        "  --stream             played from afar (tools/stream.py runs it): no window, in real time, each frame raw RGB\n"
        "                       on the fd REFALL_STREAM_VIDEO_FD, the sound (16-bit stereo) on REFALL_STREAM_AUDIO_FD, a\n"
        "                       gamepad's state per line on stdin (\"pad BUTTONS AXES\": 15 digits, 6 numbers)\n"
        "  --shots PREFIX N     render N screenshots of different scenes then exit (testing)\n"
        "  --shot-time SEC      song position used for screenshots (default 25)\n"
        "  --phase-shots PREFIX one screenshot per phase of the first song, then exit (testing)\n"
        "  --review-shot OUT.png  one screenshot of the first song's world (random, or --world), in a\n"
        "                       random part of the song (of level --review-level 0|1|2), with a filled board;\n"
        "                       prints a [review] JSON line describing it, then exits (tools/scenereview.py)\n"
        "  --transition-shots PREFIX N  at --shot-time in the first song (with a filled board), changes from the\n"
        "                       world (--world) to --to NAME[:VARIANT] (default: the next one) with --transition\n"
        "                       NAME (default: picked), saves N frames across the transition, then exits (testing)\n"
        "  --clip OUT.mp4       record a video (with sound, needs ffmpeg) around the first drop of the first\n"
        "                       song, then exit; --clip-before / --clip-after SEC set the span (default 4 / 6),\n"
        "                       --clip-at SEC records around that song time instead of the drop, --clip-break around\n"
        "                       the break between the first song and the next (from 9 s before its end)\n"
        "  --analysis OUT.json  write the first song's analysis (beats, downbeat, structure, scene levels, first\n"
        "                       drop) as JSON, then exit (tools/demo.py cuts on it)\n"
        "modes (with no songs and no option above, the game opens on its title screen: VOYAGE, CUSTOM):\n"
        "  --free               CUSTOM (free play) straight away, without the menu (also when songs are given)\n"
        "  --difficulty D       easy, normal, hard (default; the menu's: normal), expert or master (e/n/h/x/m), or a gravity multiplier (e.g. 0.7):\n"
        "                       free play's speed (EASY x0.45, NORMAL x0.6, HARD x1, EXPERT x1.4, MASTER x1.4 from the top\n"
        "                       level), the voyage's difficulty\n"
        "  --40-lines, --garbage, --nonstop  a run of 40 LINES (also --40l), GARBAGE or NONSTOP straight away, without the menu\n"
        "  --mode M             free play's mode: journey, nonstop (one world, no break between\n"
        "                       two songs), 40 (40 lines against the clock) or garbage (clean the well);\n"
        "                       with --clip (and no --clip-at), the whole run, the computer playing, to its end screen\n"
        "  --worlds A,B,...     free play in these worlds alone\n"
        "  --level N            free play's starting level (1..40, default 1; the menu picks the nearest of its steps)\n"
        "  --voyage-level N     a voyage run straight away, from its level N (1..60)\n"
        "  --zone Z[:K]         the same from zone Z (1..15), its level K (default 1); --stage too\n"
        "  --campaign FILE      the campaign data (default: data/campaign.tsv)\n"
        "  --progress FILE      save slot 1's progress file (default: campaign-progress.tsv in the user data\n"
        "                       folder); slots 2 and 3 in slot2/ and slot3/ next to it\n"
        "  --playlists FILE     free play's remembered playlists (default: playlists.tsv in the user data folder)\n"
        "  --no-menu-music      no music on the menu's screens\n"
        "  --menu-shot OUT.png  a screenshot of a menu (--menu-screen title|voyages|campaign|free|slots|options|handling|graphics|experience|menu|debrief-over|\n"
        "                       debrief-first|debrief-new|debrief-clear|debrief-long|debrief-all|debrief-complete|\n"
        "                       debrief-free, --menu-level N, --menu-time SECONDS into the screen), then exit (testing)\n"
        "  --menu-clip OUT.mp4  a video walking through the menus (needs ffmpeg), then exit; --menu-demo shows\n"
        "                       made-up campaign progress in shots (clips always do; never saved)\n");
}


class App {
public:
    explicit App(Options o) : opt_(std::move(o)) {}
    int run();

private:
    void startTrack(std::shared_ptr<Track> t);
    void newScene(bool instant);
    void computePhases();
    void writeAnalysis();
    int phaseLevel(int phase) const;
    float phaseEnergy(int phase) const;
    int songWorld(int* variant);
    void changeWorld(int index, int variant, transitions::Reason why, bool instant);
    void doChangeWorld(int index, int variant, transitions::Reason why, bool instant);
    bool loadsApart(int index) const;
    void rehearse(int index, int variant);
    void startPace(int index, bool instant);
    void endPace();
    std::vector<int> rehearsedLast_; // (the oldest first)
    std::set<std::pair<int, int>> rehearsed_; // the worlds (and variants) played through since the start
    // The web (and the Xbox, whose driver takes seconds over a heavy shader's first draw): a world's start (its shaders compiled and linked, its meshes built) stalls the page, and the
    // browser, short of audio blocks, repeats the song's last one. So a change waits: the song fades out and a
    // LOADING hint is shown (a page element, web::showLoading; that frame returned to the browser), and once silent blocks have gone out the world
    // is made; then the song comes back where it was. Not for a world this device has made quickly before.
    struct PendingWorld { int index = -1, variant = -1; transitions::Reason why{}; bool instant = false; double since = 0; int frames = 0; };
    PendingWorld pendingWorld_;
    std::map<int, double> worldMs_; // how long each world took to make here (ms)
    void runPendingWorld();
    double firstDropTime() const;
    void printScene() const;
    std::string worldSpec() const; // "VECTOR:MONARCH": --world gives it back
    void handleEvents();
    void updateGravity(double songTime, float dt);
    void autoplay(float dt);
    void expertPlay(float dt); // (REFALL_TEST_BOT=expert)
    void toggleFullscreen();
    std::vector<HudText> buildHud(float dt);
    void updateBreak(float dt, const std::vector<HudText>& hud);
    float cardT_ = -1.f; // the title card's clock in this frame (< 0: not shown)
    void drawCardDifficulty();
    // A song survived to its end (a level of the Voyage, a song of free play): the word CLEARED, up to the next one's card
    ClearedWord word_;
    void startWord();
    void makeWord() { // (before a session: nothing to make at a song's end)
        int w, h;
        fbSize(w, h);
        if (breaks_) word_.prepare(menu_.painter(), w, h);
    }
    void drawCardStreak(); // the Voyage's: the planets of the levels survived in the run (Menu::drawStreak)
    // The mouse pointer hides once it has stayed still a few seconds, and comes back as soon as it moves.
    double cursorX_ = -1, cursorY_ = -1;
    float cursorIdle_ = 0;
    bool cursorHidden_ = false;
    // A screen holding still (the pause menu) is drawn a while, then kept as it is: the frames are
    // not drawn again, swap() waits for a key instead (the gamepads read 30 times a second).
    float stillT_ = 0;
    bool held_ = false;
    long statFrames_ = 0; // REFALL_FRAME_STATS
    double statUpd_ = 0, statCpu_ = 0, statGpu_ = 0, statCpuMax_ = 0, statGpuMax_ = 0;
    void hideIdleCursor(float dt) {
        double x, y;
        glfwGetCursorPos(win_, &x, &y);
        if (x != cursorX_ || y != cursorY_) {
            cursorX_ = x;
            cursorY_ = y;
            cursorIdle_ = 0;
            if (cursorHidden_) { glfwSetInputMode(win_, GLFW_CURSOR, GLFW_CURSOR_NORMAL); cursorHidden_ = false; }
        } else if ((cursorIdle_ += dt) > 2.5f && !cursorHidden_) {
            glfwSetInputMode(win_, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
            cursorHidden_ = true;
        }
    }

    // ---- Modes: the menu, free play, a campaign run.
    enum Mode { MODE_MENU, MODE_FREE, MODE_CAMPAIGN } mode_ = MODE_FREE;
    bool menuEnabled_ = false; // started on the title screen: game overs and Q go back to it
    Campaign campaign_;        // the voyage open: the main campaign, or a custom voyage (and its progress)
    Progress progress_;        // (the save slot's in use)
    SaveSlots slots_;
    void useSlot(int slot);
    VoyageStore voyages_;
    std::string voyage_;       // the custom voyage open ("" the main campaign)
    bool openVoyage(const std::string& id);
    PlaylistStore playlists_;
    Menu menu_;
    float speedMul_ = 1.f;     // gravity multiplier: free play's difficulty, the Voyage's EXPERT
    int freeDiff_ = DIFF_HARD; // free play: the difficulty (20G is HARD's and EXPERT's)
    // The Voyage's run (campaign.hpp): from a level on, one after another; what it records is there, how it plays here.
    CampaignRun voyageRun_;
    struct Run {
        bool started = false;   // its first level has
        std::string failed;     // the next level's song couldn't be loaded: the run ends after this one
        // The song's velocity is not a constant: it climbs from `velFrom` to the song's own over its first `velRamp`
        // seconds (the run's first song from a warm-up, the next ones from where the previous song ended).
        float velFrom = 1, velTo = 1, velRamp = 0;
    } run_;
    bool muffleWas_ = false;
    // where the menu was: saved next to the progress (debounced while the menu shows, and when leaving it)
    std::string placePath_;
    Menu::Place savedPlace_, lastPlace_;
    float placeChangedAt_ = -1;
    void keepPlace(bool now);
    bool loadPlace(Menu::Place& pl) const;
    void applyOption(const Menu::Choice& c);
    bool remapKeys();
#ifdef REFALL_WEB
    void touchFrame(); // the touches of the frame, made into what they press; the page told what shows
#endif
    std::vector<vec2> pauseRows_; // where the pause menu's choices are (pixels: their middles), as last lettered
    // The menu's music (data/menu_music.mp3): decoded in the background, a looping bed under the menu's screens, ducked
    // under the song previews, faded out when a game starts and back in on the menu (where it left off).
    std::future<std::shared_ptr<std::vector<int16_t>>> musicLoad_;
    bool musicReady_ = false;
    int musicState_ = 0; // 0 silent, 1 playing, 2 ducked
    static constexpr float MENU_MUSIC_GAIN = 0.7f, MENU_MUSIC_DUCKED = 0.04f;
    void startMenuMusic();
    std::future<std::shared_ptr<const MenuBeat>> beatLoad_; // (the menu's music listened to: the menu moves with it)
    void updateMenuMusic();
    // The menu's small sounds (menusfx.hpp).
    std::unique_ptr<MenuSfx> sfx_;
    void playMenuSounds(double now);
    // A key or button meant to move on (a gameplay or a menu action), on a game over's screen.
    bool anyKeyPressed() const {
        for (Action a : {A_LEFT, A_RIGHT, A_SOFT, A_HARD, A_CW, A_CCW, A_HOLD, A_PAUSE, A_UI_LEFT, A_UI_RIGHT, A_UI_OK, A_UI_BACK})
            if (input_.pressed(a)) return true;
        return false;
    }
    std::string testShot_; // REFALL_TEST_SHOTS: a screenshot of this frame
    void beginSession(const Menu::Choice& c);
    void retryRun(); // the pause's RETRY
    void toMenu(Menu::Screen s, const std::string& msg = "", const std::string& sub = "", bool bad = false);
    void campaignSongStarted();
    void campaignSongSurvived();
    // The run is over: recorded, then its debrief (LEFT with nothing to tell: straight back to the menu).
    enum RunEnd { RUN_OVER, RUN_COMPLETE, RUN_LEFT, RUN_NO_SONG };
    void campaignEnd(RunEnd why, int score, int lines);
    // A game over's end, or a run left in the middle: the frame drawn next is the world alone, kept behind the debrief.
    enum Ending { END_NONE, END_OVER, END_LEFT } ending_ = END_NONE;
    // free play from the menu: what to play again, and the best score of each difficulty since the game was started
    Menu::Choice lastFree_;
    int freeBest_[DIFF_COUNT] = {};
    // free play's modes (freemodes.hpp): the run, the save slot's records, the worlds it may play in (empty: all)
    freemodes::Run freeRun_;
    freemodes::Records records_;
    std::vector<char> worldsOn_;
    std::set<std::string> variantsOff_; // free play's: the variants left out ("vanilla:EMBER")
    int variantOf(int world) const; // one of those left to it, or -1: all are, the world picks by itself
    GoalLine goalLine_;
    RunClip runClip_;
    float clipTail_ = 0;
    void startMode(int mode); // (on the game just reset)
    void drawGoalLine(int w, int h, float dt);
    // The songs follow each other without a break, in the same world, in every mode but JOURNEY
    // (their clock never stops for a song).
    bool chained_ = false; // (chained_: the song being started comes so)
    bool nonstop() const { return mode_ == MODE_FREE && !viewer_ && freemodes::nonstop(freeRun_.mode); }
    bool timedMode() const { return mode_ == MODE_FREE && freemodes::timed(freeRun_.mode); }
    // whether the fall goes faster and slower with the song (its sections, its drops): not in 40 LINES
    bool fallFollowsSong() const { return !(mode_ == MODE_FREE && freeRun_.mode == FREE_FORTY); }
    float goalA_ = 0; // the line's presence (eased)
    void freeGameOver();
    void toDebrief(const Menu::Debrief& d);
    int runMenuShot();
    // The game's loop, a frame at a time (frame(), finish() once it is over), and what lives across its frames
    struct Loop {
        bool clipMode = false, shotMode = false, reviewMode = false, fixedStep = false;
        double last = 0;
        float fade = 0.f;
        int shotsTaken = 0;
        float shotSettle = 0;
        FILE* clipPipe = nullptr;
        std::vector<unsigned char> clipPx;
    } loop_;
    bool frame();
    int finish();

    // The break between songs: a little before a song ends the game freezes and the word CLEARED takes the screen, down to
    // black (clearedword.hpp); as the player goes on to the next song, or over a game lost, the game fades away with its HUD, the
    // world stays alone a moment, then fades to black; the next song starts on the black with its title and
    // world lettered big in the middle, which then shrink into their corners as it fades in; the
    // game comes back last, its falling piece back at the top. REFALL_NO_BREAK=1 goes back to the transitions.
    enum BreakStage { BREAK_OFF, BREAK_OUT, BREAK_IN } break_ = BREAK_OFF;
    float breakT_ = 0;         // seconds into the stage
    bool breakSkip_ = false;   // an outro asked by "next song": a shorter one
    bool breaks_ = true;
    bool introAtStart_ = true; // the program starts on the black, the first song coming in with its title card
    // A song without an intro waits silent through its title card and starts with the game (see startTrack).
    bool songHeld_ = false;
    bool songHasIntro() const;
    Game blank_;               // what the worlds draw while the game is hidden
    // the outro starts this long before the song's end (REFALL_OUT_LEAD=SECONDS: earlier or later, for demo videos)
    // The outro starts on a piece landing, so the game never fades out mid-fall: from OUT_EARLY s before outLead() to
    // OUT_LATE s after it the first lock starts it, and at the window's end it starts anyway.
    // A lock clearing lines waits for the stack to settle (up to OUT_SETTLE s more at the window's end).
    static constexpr float OUT_EARLY = 0.5f, OUT_LATE = 0.75f, OUT_SETTLE = 0.75f;
    bool landed_ = false; // a piece locked since the last check (or since its clear, until the stack settled)
    static constexpr double CHAIN_S = 1.1; // NONSTOP: the two songs' crossfade (audio.cpp's is 1.2 s)
    static float outLead() {
        static const float lead = std::getenv("REFALL_OUT_LEAD") ? (float)std::atof(std::getenv("REFALL_OUT_LEAD")) : 3.75f;
        return lead;
    }
    // A Voyage run's first song starts at this share of its velocity, reached after WARMUP_SECONDS; the next songs
    // climb from the previous one's over NEXT_SONG_RAMP_SECONDS.
    // Whether a run comes into a new zone on an empty board, or with its stack.
    static constexpr bool ZONE_EMPTIES_STACK = false;
    static constexpr float WARMUP_VELOCITY = 0.35f, WARMUP_SECONDS = 30.f, NEXT_SONG_RAMP_SECONDS = 20.f;
    // EXPERT's warm-ups are short: little time to settle in.
    static constexpr float WARMUP_VELOCITY_EXPERT = 0.7f, WARMUP_SECONDS_EXPERT = 10.f, NEXT_SONG_RAMP_SECONDS_EXPERT = 8.f;
    // Free play: every song starts at this share of the level's velocity and climbs to it over its first seconds.
    static constexpr float FREE_WARMUP_VELOCITY = 0.5f, FREE_WARMUP_SECONDS = 20.f;
    static constexpr float FREE_WARMUP_VELOCITY_EXPERT = 0.8f, FREE_WARMUP_SECONDS_EXPERT = 8.f;
    // A song's section pace is at most x1 over its first seconds (EXPERT: fewer).
    static constexpr float CALM_START_SECONDS = 20.f, CALM_START_SECONDS_EXPERT = 8.f;
    static constexpr float OUT_HIDE = 0.9f;  // the game fades away
    static constexpr float SKIP_HIDE = 0.6f, SKIP_BLACK = 1.6f, SKIP_END = 1.8f; // "next song": the game gone, the black, the next title
    static constexpr float OUT_DARK = 1.4f;  // the world fades to black, ending with the song
    static constexpr float IN_CARD = 0.2f, IN_HOLD = 0.8f, IN_SHRINK = 2.1f, IN_WORLD = 3.2f, IN_SHOW = 3.8f, IN_END = 4.8f;
    bool gameFrozen() const { return break_ != BREAK_OFF; }

    Options opt_;
    GLFWwindow* win_ = nullptr;
    // offline renders: an EGL context on the GPU, no window (win_ stays null)
    bool headless_ = false;
    int headW_ = 0, headH_ = 0;
    // (a phone held upright: the corner's lines just under the well, the touch pad below them)
    float cornerFoot(int h, float s) const {
        return layout::compact && (layout::touchPx > 0.f || layout::area < 1.f) ? std::max(0.f, h - R_.project(vec3(0.f, -10.6f, 0.f)).y - 84.f * s) : 0.f;
    }
    void fbSize(int& w, int& h) {
        if (headless_) { w = headW_; h = headH_; }
#ifdef REFALL_XBOX
        else { w = opt_.width; h = opt_.height; } // (the whole screen: this GLFW can't tell)
#else
        else glfwGetFramebufferSize(win_, &w, &h);
#endif
    }
    // --stream: the frames' and the sound's pipes, and the clock pacing the frames (headless, no vsync)
    int streamVideo_ = -1, streamAudio_ = -1;
    std::vector<unsigned char> streamPx_;
    std::chrono::steady_clock::time_point streamNext_{};
    double clock() const {
        if (win_) return glfwGetTime();
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    void streamFrame();
    void startStream();
    // Test hooks (REFALL_FX): a special animation played now: "drop", "slow:N" (the bonus's slow motion, its Nth
    // look), "quad:N" (a four lines clear's, its Nth look)
    void playFx(const char* fxEnv, int idx) {
        if (std::strncmp(fxEnv, "drop", 4) == 0) {
            R_.drop(1.f);
        } else if (std::strncmp(fxEnv, "slow", 4) == 0) {
            R_.forceFx(idx, -1);
            game_.debugChargeBonus();
        } else {
            R_.forceFx(-1, idx);
            GameEvent ev{GameEvent::Clear};
            ev.count = 4;
            for (int y = 18; y < 22; y++)
                for (int x = 0; x < Game::W; x++) ev.cells.push_back({x, y, (x + y) % 7});
            ev.points = 1200;
            quadToast_ = 2.4f;
            quadPoints_ = 1200;
            R_.onEvent(ev, game_);
        }
    }
#ifndef REFALL_WEB
    // OPTIONS > GRAPHICS > STATS: what the frames cost, top right, over everything (the menu too), told anew twice a second:
    // the frames a second and the longest one, the game's own time and the GPU's for one, the picture's size. (The web's own:
    // web::showStats.) Test hook: REFALL_TEST_STATS=OUT.png shows it whatever the menu says, the frame kept there every second.
    std::chrono::steady_clock::time_point statsFree_{}, statsLast_{}, statsSince_{};
    int statsN_ = 0;
    double statsCpu_ = 0, statsWorst_ = 0;
    std::vector<std::string> statsText_;
    void drawStats() {
        static const char* test = std::getenv("REFALL_TEST_STATS");
        if (!test && (!menu_.stats() || offline_ || headless_)) { statsN_ = 0; statsText_.clear(); return; }
        const auto now = std::chrono::steady_clock::now();
        const auto ms = [](auto d) { return std::chrono::duration<double, std::milli>(d).count(); };
        int w = 0, h = 0;
        fbSize(w, h);
        if (w <= 0 || h <= 0) return;
        if (statsN_ == 0) { statsSince_ = now; statsCpu_ = statsWorst_ = 0; }
        else {
            statsCpu_ += ms(now - statsFree_);
            statsWorst_ = std::max(statsWorst_, ms(now - statsLast_));
        }
        statsLast_ = now;
        const double since = ms(now - statsSince_);
        static int told = 0;
        if (statsN_++ > 0 && since >= 500.0) {
            const int n = statsN_ - 1;
            char a[96], b[96], c[96];
            std::snprintf(a, sizeof a, "fps %5.0f     max %5.1f ms", 1000.0 * n / since, statsWorst_);
            if (framePace_.gpu() > 0) std::snprintf(b, sizeof b, "cpu %5.1f ms  gpu %5.1f ms", statsCpu_ / n, framePace_.gpu());
            else std::snprintf(b, sizeof b, "cpu %5.1f ms", statsCpu_ / n);
            const float scene = menuUp() ? 1.f : R_.share() * (R_.scalableScene() ? R_.sceneScale() : 1.f);
            if (scene < 0.995f) std::snprintf(c, sizeof c, "%dx%d  scene %.0f%%", w, h, 100.f * scene);
            else std::snprintf(c, sizeof c, "%dx%d", w, h);
            statsText_ = {a, b, c};
#ifdef REFALL_XBOX
            if (rate_ != Menu::RATE_60) statsText_.push_back(rate_ == Menu::RATE_FREE ? "unlocked" : light120_ ? "at 120 Hz" : "at 60: too heavy for 120");
#endif
            statsN_ = 1;
            statsSince_ = now;
            statsCpu_ = statsWorst_ = 0;
            told++;
        }
        if (statsText_.empty()) return;
        static TitleCard card;
        static const bool ok = card.initMono();
        if (!ok) return;
        const float cap = std::max(0.014f * (float)std::min(w, h), 7.f), step = 2.1f * cap, pad = 1.1f * cap;
        std::vector<TitleCard::Line> lines;
        float wide = 0.f;
        for (const std::string& t : statsText_) {
            TitleCard::Line l;
            l.text = t;
            l.cap = cap;
            l.face = TitleCard::MONO;
            l.alpha = 1.f;
            wide = std::max(wide, card.width(l));
            lines.push_back(l);
        }
        const float x = (float)w - 0.03f * (float)h - 2.f * pad - wide, y = 0.1f * (float)h, tall = 2.f * pad + cap + step * (float)(lines.size() - 1);
        for (size_t i = 0; i < lines.size(); i++) { lines[i].x = x + pad; lines[i].y = y + pad + step * (float)i; }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        GLfloat was[4];
        glGetFloatv(GL_COLOR_CLEAR_VALUE, was);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_SCISSOR_TEST);
        glScissor((int)x, h - (int)(y + tall), (int)(wide + 2.f * pad), (int)tall);
        glClearColor(0.02f, 0.02f, 0.03f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(was[0], was[1], was[2], was[3]);
        card.draw(lines.data(), (int)lines.size(), w, h, vec3(0.55f, 1.f, 0.6f), vec3(0.f));
        static int kept = 0;
        if (test && told > kept + 1) { kept = told; R_.screenshot(test); }
    }
#endif
    void swap() {
#ifndef REFALL_WEB
        gpuprofile::frame();
#endif
        if (streamVideo_ >= 0) streamFrame();
        if (runClip_.on() && (track_ || mode_ == MODE_MENU)) { // (once its first song is there)
            int w, h;
            fbSize(w, h);
            runClip_.frame(w, h, audio_, headless_ && headless::nvidia());
        }
#ifndef REFALL_WEB
        const struct Done { std::chrono::steady_clock::time_point& at; ~Done() { at = std::chrono::steady_clock::now(); } } done{statsFree_};
        if (!held_) drawStats();
        if (headless_ && testVsync() > 0.0) {
            framePace_.drawn();
            framePace_.wait();
            static auto last = std::chrono::steady_clock::now();
            const std::chrono::duration<double> period(1.0 / testVsync());
            const double turns = std::max(1.0, std::ceil((std::chrono::steady_clock::now() - last) / period));
            last += std::chrono::duration_cast<std::chrono::steady_clock::duration>(period * turns);
            std::this_thread::sleep_until(last);
            framePace_.shown(R_.label().c_str(), menuUp() ? -1.0 : songTime_, audio_.takeLate(), inPlay());
            return;
        }
#endif
        if (headless_) return;
#ifdef REFALL_WEB
        web::endFrame(); // (the browser shows the canvas once frame() returns, and calls it again at its next frame)
#else
        if (held_) { // (nothing to draw: up to 1/30 s, less as soon as something is pressed)
            for (int i = 0; i < 8 && !input_.waiting(); i++) {
                std::this_thread::sleep_for(std::chrono::milliseconds(4));
                input_.poll();
            }
            return;
        }
        if (pendingWorld_.index >= 0) { // LOADING, top right, while the world is made
            int sw = 0, sh = 0;
            fbSize(sw, sh);
            static TitleCard card;
            static const bool ok = card.init();
            TitleCard::Line l;
            l.text = "LOADING";
            l.cap = 0.016f * sh;
            l.track = 0.35f;
            l.alpha = 0.8f;
            l.x = sw - 0.05f * sh - card.width(l);
            l.y = 0.05f * sh;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            if (ok) card.draw(&l, 1, sw, sh, vec3(1.f), vec3(0.f));
        }
        framePace_.drawn();
#ifdef REFALL_XBOX
        const bool halves = pacedByRate();
#endif
        glfwSwapBuffers(win_);
        // Wait for the frame to be shown: otherwise the driver queues up to a few frames ahead under vsync (more
        // through PRIME offload), and every key press waits behind them. REFALL_FRAME_QUEUE=1 lets it queue.
        static const bool queue = std::getenv("REFALL_FRAME_QUEUE") != nullptr;
        if (!queue) framePace_.wait();
        framePace_.shown(R_.label().c_str(), menuUp() ? -1.0 : songTime_, audio_.takeLate(), inPlay());
#ifdef REFALL_XBOX
        (void)halves;
        freeAt_ = std::chrono::steady_clock::now();
#endif
#endif
    }
#ifdef REFALL_XBOX
    // OPTIONS > GRAPHICS > FRAME RATE. The console gives an app 60 blanks a second whatever its screen does: past that a frame
    // is given without waiting for one. At 120 it is given whole, in a blank the game reckons itself (between two it is
    // told of), where the world is light enough for it; the others stay on the 60 they are told, regular. UNLOCKED:
    // given as soon as it is drawn (the picture may tear).
    int rate_ = Menu::RATE_60, rateWanted_ = Menu::RATE_60;
    double rateAt_ = 0, work_ = 0;
    int calm_ = 0, interval_ = 1;
    bool light120_ = false, rateAsked_ = false;
    std::chrono::steady_clock::time_point freeAt_{};
    bool pacedByRate() {
        const auto now = std::chrono::steady_clock::now();
        const double cpu = freeAt_.time_since_epoch().count() ? std::chrono::duration<double, std::milli>(now - freeAt_).count() : 0;
        work_ += (std::min(cpu, 30.0) + framePace_.gpu() - work_) * 0.1;
        // (8.3 ms a frame: out of it at once, back in it after a second and a half with room)
        if (work_ > 7.9) { light120_ = false; calm_ = 0; }
        else if (!light120_ && work_ < 7.0 && ++calm_ > 90) light120_ = true;
        const bool halves = rate_ == Menu::RATE_120 && light120_;
        const int want = rate_ == Menu::RATE_FREE || halves ? 0 : 1;
        if (want != interval_) glfwSwapInterval(interval_ = want);
        if (halves) { glFinish(); xboxHalfBlank(); }
        if (rate_ != Menu::RATE_60) { // (told in the log every 5 s: the frames a second, where the scan is as they are given)
            static int n = 0, blank = 0;
            static double lines = 0;
            static auto t0 = now;
            const double line = xboxScanLine();
            n++;
            if (line < 0) blank++; else lines += line;
            const double t = std::chrono::duration<double>(now - t0).count();
            if (t >= 5.0) {
                std::printf("[rate] %s: %.1f a second (%s, %.1f ms of work), %d%% given in the blank, the others at %.2f of the screen\n", R_.label().c_str(),
                            n / t, halves ? "120" : want ? "60" : "free", work_, 100 * blank / n, n > blank ? lines / (n - blank) : 0.0);
                n = blank = 0;
                lines = 0;
                t0 = now;
            }
        }
        return halves;
    }
    // The menu's choice, at once as the game starts, else once it rests for a moment (the screen goes black for a second or two
    // as it changes).
    void followRate() {
        if (menu_.frameRate() != rateWanted_) { rateWanted_ = menu_.frameRate(); rateAt_ = rateAsked_ ? runTime_ + 0.9 : 0; rateAsked_ = true; }
        if (rateWanted_ == rate_ || runTime_ < rateAt_) return;
        const bool was = rate_ != Menu::RATE_60, on = rateWanted_ != Menu::RATE_60;
        if (was != on && !xboxScreen120(on) && on) {
            xboxScreen120(false);
            menu_.setFrameRate(Menu::RATE_60);
            if (menuUp() && menu_.screen() == Menu::GRAPHICS) menu_.note(Menu::GRAPHICS, "THIS SCREEN HAS NO 120 HZ"); // (just chosen)
            rateWanted_ = rate_ = Menu::RATE_60;
            return;
        }
        rate_ = rateWanted_;
        light120_ = true;
        calm_ = 0;
        work_ = 0;
        std::printf("[rate] %s\n", rate_ == Menu::RATE_60 ? "60" : rate_ == Menu::RATE_120 ? "120" : "unlocked");
    }
#endif
#ifndef REFALL_WEB
    bool inPlay() const { return mode_ != MODE_MENU && track_ && break_ == BREAK_OFF && !paused_ && pendingWorld_.index < 0 && trackAge_ > 0.5f; }
    FramePace framePace_;
    WorldPace worldPace_;
    bool paced() const { return testVsync() > 0.0 || (win_ && !offline_ && !runClip_.on()); } // (offline renders: always at their best)
    // Test hook: REFALL_TEST_VSYNC=60 (with --hidden and REFALL_DEBUG_FALL: real play, in real time, with no window): the frames
    // shown at that rate, as by a screen, one that isn't ready waiting for the next time
    static double testVsync() {
        static const double r = std::getenv("REFALL_TEST_VSYNC") ? std::atof(std::getenv("REFALL_TEST_VSYNC")) : 0.0;
        return r;
    }
#endif
    AudioEngine audio_;
    Library lib_;
    Game game_;
    Input input_;
    Renderer R_;
    uint64_t runSeed_ = 0;
    double clipStart_ = -1; // song time where the --clip recording starts
    uint64_t sceneCounter_ = 0;
    int songSerial_ = 0; // (each song played: the web's adaptive resolution starts again at its best)
    std::shared_ptr<Track> track_, nextTrack_;
    SongLook look_;              // the song's inputs to worlds
    int forcedWorld_ = -1, forcedVariant_ = -1;
    float worldAge_ = 0;      // seconds in the current world
    std::vector<int> recentWorlds_; // the last worlds played, oldest first (left out of the next picks)
    // Song phases: detected sections, with long sections split into sub-phases so the scene keeps evolving.
    SongPlan plan_;
    int lastPhase_ = 0;
    int dropSeg_ = -1; // the DROP section playing (its index in the analysis), -1 none
    float skipToast_ = 0;
    float hit_ = 0;
    float kickLevel_ = 0; // how much kick the music has right now (slow: over a few beats)
    int lastSeg_ = 0;          // for soft refreshes between same-level sections
    float seekToast_ = 0;
    std::string failedTitle_;
    float failedToast_ = 0;
    float overTime_ = 0; // seconds since game over
    int lastLevel_ = 1;
    float levelToast_ = 0;
    // Slow-motion bonus (gravity at x0.25 while it lasts) and quad rewards.
    bool slowWas_ = false;
    float slowToast_ = 0, quadToast_ = 0;
    int quadPoints_ = 0;
    bool quadB2B_ = false;
    bool paused_ = false, wantSkip_ = false;
    bool pauseOptions_ = false; // (the menu's OPTIONS, opened from the pause)
    gfx::Settings optionsGfx_;  // the graphics as it opened
    bool refit_ = false;        // they changed: the world's buffers made again
    bool menuUp() const { return mode_ == MODE_MENU || pauseOptions_; } // (the menu has the screen)
    std::atomic<bool> quit_{false}; // (also set by --stream's input thread)
    enum { PAUSE_CONTINUE, PAUSE_RETRY, PAUSE_OPTIONS, PAUSE_QUIT, PAUSE_ITEMS }; // (quit: to the menu)
    int pauseSel_ = PAUSE_CONTINUE;
    double songTime_ = 0, simSongTime_ = 0;
    float fall_ = 1.f;  // the fall's own speed, rows a second (no slow-down counted): what the soft drop may go by (HANDLING)
    int fallSteps_ = 0; // gravity steps taken this frame (the REFALL_DEBUG_FALL log)
    bool offline_ = false; // shots and clips: the song runs on simSongTime_, not on the audio's clock
    // The song reached its end: by the audio's clock when playing, by the simulated song time offline (a slow
    // offline render must not run past the song's real length and start the next one).
    // Test hook: REFALL_TEST_SONG_CUT=S ends each song after S seconds (with REFALL_SCENE_LINES, a world's whole
    // growth and the transitions to the next ones in a few minutes: the web's frame times measured along a stage).
    bool songFinished() const {
        static const double cut = std::getenv("REFALL_TEST_SONG_CUT") ? std::atof(std::getenv("REFALL_TEST_SONG_CUT")) : 0.0;
        if (cut > 0 && track_ && songTime_ >= cut) return true;
        return offline_ ? (!track_ || simSongTime_ >= track_->duration()) : audio_.finished();
    }
    bool songOver() const { return songFinished() || (track_ && songTime_ >= track_->duration()); } // (to its last frame)
    float trackAge_ = 0, sceneNameTimer_ = 0, runTime_ = 0;
    // Gravity bookkeeping.
    // Slow-motion bonus: nothing falls, whatever the velocity, while the music keeps its speed (only a short tape bend
    // marks the start and the end).
    static constexpr float BONUS_GAME_SPEED = 0.25f;
    static constexpr float TRANSITION_GAME_SPEED = 0.25f; // gravity during a change of world
    double rowAcc_ = 0, lastGravityTime_ = -1; // gravity rows accumulated, song time at the last update
    static constexpr float GRAVITY_BPM = 130.f; // the tempo gravity counts its beats in, whatever the song's
    float gameRate_ = 1.f; // gravity speed in real time (eased)
    float gravityV_ = 1.f; // the velocity gravity runs at (the autoplay hurries as it rises)
    bool preroll_ = false; // a clip played from the song's start: the game alone until its warm-up (nothing drawn)
    float bonusFall_ = 0.f; // how much the bonus's stillness has taken over the fall (eased)
    float pace_ = -1, fallbackTimer_ = 0; // section pace (rows per beat before level scaling), eased
    // Autoplay.
    bool planned_ = false;
    int planRot_ = 0, planX_ = 0;
    float botTimer_ = 0;
    // Windowed geometry for fullscreen toggling.
    int winX_ = 100, winY_ = 100, winW_ = 1600, winH_ = 900;
    MusicState music_;
    // --review-shot.
    int reviewPhase_ = -1;
    bool reviewFilled_ = false;
    void pickReviewTime();
    void printReview() const;
    // ---- refall-voyage-viewer: the campaign's songs in a row (VoyageViewer's indices), each at its velocity in its
    // world, the computer playing; the overlay jumps from song to song and seeks.
    bool viewer_ = false;
    std::unique_ptr<VoyageViewer> vv_;
    int viewCur_ = -1, viewWant_ = -1; // the song playing, the one jumped to (still loading)
    float viewShotT_ = 0;
    VoyageViewer::Now viewerNow() const;
    bool viewerStart();
    void viewerFrame(float dt);
    void viewerJump(int i);
    void viewerSeek(double t);
    void seekSong(double t);
    void viewerSongStarted();
};

void App::startTrack(std::shared_ptr<Track> t) {
    bool first = !track_;
    endPace();
    track_ = std::move(t);
    if (dropSeg_ >= 0) { // the song before ended on a DROP: over with it, before the next one's world is made
        R_.dropEnd();
        dropSeg_ = -1;
    }
    if (mode_ == MODE_CAMPAIGN) campaignSongStarted();
    if (viewer_) viewerSongStarted();
    // free play without the menu: a song that ran out over a game over brings a new game (the next one never opens on
    // the last one's full well)
    if (mode_ == MODE_FREE && !menuEnabled_ && !viewer_ && game_.over()) {
        game_.restart();
        startMode(freeRun_.mode);
        overTime_ = 0;
        std::printf("[app] game over: a new game with the new song\n");
    }
    // Coming in from the black with its title card: a song that has an intro plays from the title on; one that
    // starts straight in waits until the game is back and starts with it, on its very first beat.
    songHeld_ = break_ == BREAK_IN && !songHasIntro();
    audio_.play(track_, !songHeld_);
    audio_.setPaused(paused_ || songHeld_);
    if (songHeld_) std::printf("[app] no intro: the song waits for the game\n");
    trackAge_ = 0;
    lastPhase_ = 0;
    lastSeg_ = 0;
    pace_ = -1;
    lastGravityTime_ = -1;
    simSongTime_ = 0;
    if (testPlay() && std::getenv("REFALL_TEST_TAIL"))
        simSongTime_ = std::max(0.0, track_->duration() - std::atof(std::getenv("REFALL_TEST_TAIL")));
    std::printf("[app] now playing: %s (%s)\n", track_->title.c_str(), track_->path.c_str());
    sceneCounter_++;
    songSerial_++;
    computePhases();
    lastPhase_ = first ? plan_.phaseAt(0.0) : 0;
    look_ = makeSongLook(&track_->analysis.fp, runSeed_ ^ splitmix64(sceneCounter_));
    look_.difficulty = mode_ == MODE_CAMPAIGN ? voyageRun_.diff() : freeDiff_;
    songTime_ = 0;
    if (track_->duration() > 0) look_.duration = look_.remaining = (float)track_->duration();
    {
        const int sec = (int)look_.duration;
        std::printf("[app] song %d:%02d: a progression scene completes in %.0f lines (%.0f lines/min on %s)\n", sec / 60,
                    sec % 60, sceneLinesFor(look_), linesPerMinute(look_.difficulty), difficultyName(look_.difficulty));
    }
    // Each song gets its world (picked from its footprint, never the same twice in a row), swept in with a
    // transition on the beat; a world alone (forced) follows itself, made anew: what grew with a song goes with it.
    // The world shown while the first song loaded stays (the game doesn't jump to another one as the music starts).
    int variant = -1;
    const bool offline = !opt_.shotPrefix.empty() || !opt_.clipPath.empty();
    const bool keep = first && !offline && opt_.reviewPath.empty() && !viewer_;
    // Test hook: REFALL_TEST_FROM=NAME plays the first song in that world, the next ones in --world's: a stack met
    // on the way in, next to one built there, must show the same pieces (tools/entrycheck.py)
    if (const char* from = first ? std::getenv("REFALL_TEST_FROM") : nullptr) {
        int fv = -1;
        const int fu = worlds::parse(from, &fv);
        if (fu >= 0) doChangeWorld(fu, fv, transitions::SONG_CHANGE, true);
    }
    const bool same = keep || chained_;
    const int u = same ? R_.world() : songWorld(&variant);
    if (same) variant = keep && forcedVariant_ >= 0 ? forcedVariant_ : R_.variant();
    if (same && u == R_.world()) {
        look_.variant = variant;
        // (a song chained to the last: the world goes on as it stands, its colours, its picture and what grew in it)
        if (!chained_) R_.setSong(look_, 1.5f);
        R_.setLevel(phaseLevel(lastPhase_), phaseEnergy(lastPhase_), 1.5f, 0.f);
    } else {
        changeWorld(u, variant, transitions::SONG_CHANGE, offline || break_ != BREAK_OFF);
    }
    sceneNameTimer_ = 8.f;
    printScene();
    lib_.prefetch(runSeed_ + sceneCounter_ * 7919);
}

// A calm intro: the song's first 6 seconds are much quieter (8 dB and more) than its usual level (the median of its
// 2 s windows), or much sparser in attacks (its onsets, under a third of its usual: a slow start of pads and long notes,
// AVAION's COLORS): before the beat comes in. An opening with its beat already going is within a few dB and as busy.
bool App::songHasIntro() const {
    const std::vector<float>& pcm = track_->pcm;
    const size_t win = (size_t)track_->sampleRate * 2 * 2; // 2 s, interleaved stereo
    if (pcm.size() < win * 8) return false;
    std::vector<double> rms;
    for (size_t at = 0; at + win <= pcm.size(); at += win) {
        double e = 0;
        for (size_t k = at; k < at + win; k++) e += (double)pcm[k] * pcm[k];
        rms.push_back(e / win);
    }
    const double opening = (rms[0] + rms[1] + rms[2]) / 3.0;
    std::vector<double> sorted = rms;
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
    const double usual = sorted[sorted.size() / 2];
    const double db = 10.0 * std::log10((opening + 1e-12) / (usual + 1e-12));
    // the attacks: the opening's mean onset against the median of the song's 8 s windows from 30 s on
    const Analysis& an = track_->analysis;
    double sparse = 1.0;
    if (!an.frames.empty() && an.hop > 0) {
        const int per = std::max(1, (int)std::lround(8.0 / an.hop)), n6 = (int)std::lround(6.0 / an.hop);
        auto mean = [&](int f0, int f1) {
            double s = 0;
            int c = 0;
            for (int f = std::max(0, f0); f < std::min(f1, (int)an.frames.size()); f++, c++) s += an.frames[f].onset;
            return c ? s / c : 0.0;
        };
        std::vector<double> wins;
        for (int f = (int)std::lround(30.0 / an.hop); f + per < (int)an.frames.size() - (int)std::lround(30.0 / an.hop); f += per)
            wins.push_back(mean(f, f + per));
        if (!wins.empty()) {
            std::nth_element(wins.begin(), wins.begin() + wins.size() / 2, wins.end());
            const double body = wins[wins.size() / 2];
            if (body > 1e-6) sparse = mean(0, n6) / body;
        }
    }
    const bool intro = db <= -8.0 || sparse <= 0.3;
    std::printf("[app] opening %.1f dB from the song's usual level, %.0f%% of its attacks: %s\n", db, 100.0 * sparse,
                intro ? "a calm intro" : "no intro");
    return intro;
}

// The world for the current song: the forced one, else one picked from the song's footprint.
int App::songWorld(int* variant) {
    *variant = forcedVariant_;
    if (forcedWorld_ >= 0) return forcedWorld_;
    const int u = worlds::pick(look_, look_.seed, R_.world(), recentWorlds_, mode_ == MODE_FREE ? worldsOn_ : std::vector<char>{});
    *variant = variantOf(u);
    return u;
}

int App::variantOf(int world) const {
    if (mode_ != MODE_FREE || variantsOff_.empty() || world < 0) return -1;
    const std::vector<std::string>& all = worlds::entry(world).variants;
    std::vector<int> on;
    for (int k = 0; k < (int)all.size(); k++)
        if (!variantsOff_.count(std::string(worlds::id(world)) + ":" + all[(size_t)k])) on.push_back(k);
    if (on.empty() || on.size() == all.size()) return -1;
    if (on.size() > 1 && world == R_.world()) on.erase(std::remove(on.begin(), on.end(), R_.variant()), on.end()); // (another than the one on screen)
    return on[(size_t)((look_.seed >> 9) % on.size())];
}

// Whether a change of world waits for the song to be held, under LOADING: always on the web, and on the Xbox, whose
// drivers take seconds over its programs; elsewhere where they are not built yet (this machine's first time in it), or on a machine
// with little to spare. A machine that has made it before changes at once.
bool App::loadsApart(int index) const {
#if defined(REFALL_WEB) || defined(REFALL_XBOX)
    // (the first one too: made at once, its programs were built by the GPU while its song started)
    const auto known = worldMs_.find(index);
    return known == worldMs_.end() || known->second > 40.0;
#else
    return paced() && !rehearsed_.count({index, -1}) && (gfx::light() || !worldPace_.prepared(worlds::entry(index).name));
#endif
}

void App::changeWorld(int index, int variant, transitions::Reason why, bool instant) {
    if (loadsApart(index)) {
        pendingWorld_ = {index, variant, why, instant, clock(), 0};
        audio_.setHeld(true);
#ifdef REFALL_WEB
        web::showLoading(true); // (elsewhere: written by swap())
#endif
        return;
    }
    const double t0 = clock();
    doChangeWorld(index, variant, why, instant);
    ugl::settlePrograms();
    worldMs_[index] = (clock() - t0) * 1000.0;
}

// A pending world change: made once the frame with the LOADING hint has gone to the browser and the song's fade
// has reached the speakers as silence (or after a quarter of a second, the audio stuck or blocked).
void App::runPendingWorld() {
    PendingWorld& p = pendingWorld_;
    if (p.index < 0) return;
    if (++p.frames < 2 || (!audio_.heldSilent() && clock() - p.since < 0.25)) return;
    const PendingWorld go = p;
    p.index = -1;
#ifndef REFALL_WEB
    rehearse(go.index, go.variant);
#endif
    const double t0 = clock();
    doChangeWorld(go.index, go.variant, go.why, go.instant);
    ugl::settlePrograms();
    const double t1 = clock();
    // (drawn once as in play and as in a break: its programs built again by the driver for those targets now, not at
    // their first draw in play; see Renderer::warm)
    R_.warm(game_, music_, runTime_, introAtStart_ || break_ != BREAK_OFF ? &blank_ : nullptr);
    // (and the browser's GPU process done with it, its programs built and drawn once: it runs the commands after us,
    // and would stall the first frames in play instead, under LOADING no longer)
    const double t2 = clock();
    glFinish();
    const double ms = (clock() - t0) * 1000.0;
    std::printf("[app] its making %.0f ms, its first drawing %.0f ms, the GPU %.0f ms\n", (t1 - t0) * 1000.0, (t2 - t1) * 1000.0, (clock() - t2) * 1000.0);
    worldMs_[go.index] = ms;
    std::printf("[app] world made in %.0f ms (the song held %.0f ms)\n", ms, (clock() - go.since) * 1000.0);
    audio_.setHeld(false);
#ifdef REFALL_WEB
    web::showLoading(false);
#else
    framePace_.pause(); // (not a frame late)
#endif
}

// A level is over (or the first one starts): what its frames took.
void App::endPace() {
#ifndef REFALL_WEB
    if (trackAge_ > 20.f) input_.report();
    if (R_.world() >= 0 && trackAge_ > 20.f) worldPace_.songEnded(worlds::entry(R_.world()).name, framePace_);
    framePace_.begin();
#endif
}

#ifndef REFALL_WEB
// A world about to be made for the first time is played through beforehand, unseen (Renderer::rehearse), so that its
// drop finds its programs ready. (REFALL_REHEARSE=0: never; =1: before each world, offline renders too, to check it
// with REFALL_DRAW_KEYS)
void App::rehearse(int index, int variant) {
    static const char* v = std::getenv("REFALL_REHEARSE");
    if (v && v[0] == '0') return;
    if (!rehearsed_.insert({index, variant}).second) return;
    rehearsed_.insert({index, -1});
    // (after a dozen others its programs may have been let go, see ugl::keepPrograms: played through again then)
    rehearsedLast_.erase(std::remove(rehearsedLast_.begin(), rehearsedLast_.end(), index), rehearsedLast_.end());
    rehearsedLast_.push_back(index);
    if (rehearsedLast_.size() > 10) {
        const int old = rehearsedLast_.front();
        rehearsedLast_.erase(rehearsedLast_.begin());
        for (auto it = rehearsed_.begin(); it != rehearsed_.end();) it = it->first == old ? rehearsed_.erase(it) : std::next(it);
        worldMs_.erase(old);
    }
    ugl::keepPrograms();
    SongLook l = look_;
    l.variant = variant;
    startPace(index, true);
    gpuprofile::rehearsing(true);
    R_.rehearse(index, l, runTime_, R_.sceneScale());
    gpuprofile::rehearsing(false);
    worldPace_.setPrepared(worlds::entry(index).name);
}

// The shares of the resolution a world starts at (WorldPace), set before it is made.
void App::startPace(int index, bool instant) {
    static const float held = std::getenv("REFALL_WORLD_SCALE") ? (float)std::atof(std::getenv("REFALL_WORLD_SCALE")) : 0.f;
    float scene = held > 0.f ? held : 1.f, whole = 1.f;
    static const float heldWhole = std::getenv("REFALL_SHARE") ? (float)std::atof(std::getenv("REFALL_SHARE")) : 0.f; // (testing)
    if (held <= 0.f && paced() && gfx::resolution() <= 0.f) {
        worldPace_.start(worlds::entry(index).name, R_.scalable(index));
        scene = worldPace_.scene;
        whole = worldPace_.whole;
    } else if (gfx::resolution() > 0.f) scene = gfx::resolution();
    R_.setShare(heldWhole > 0.f ? heldWhole : whole, !instant);
    R_.setSceneScale(scene);
}
#endif

void App::doChangeWorld(int index, int variant, transitions::Reason why, bool instant) {
#ifndef REFALL_WEB
    static const bool check = std::getenv("REFALL_REHEARSE") && std::getenv("REFALL_REHEARSE")[0] == '1';
    if (check) rehearse(index, variant);
    startPace(index, instant);
#endif
    SongLook l = look_;
    l.variant = variant;
    if (mode_ == MODE_FREE && variant < 0 && index == R_.world()) l.avoidVariant = R_.variant(); // (free play's one world on: another of its variants)
    if (track_) l.remaining = (float)std::max(0.0, track_->duration() - songTime_); // mid-song: the time left
    const int lv = phaseLevel(lastPhase_);
    const float en = phaseEnergy(lastPhase_);
    worldAge_ = 0;
    recentWorlds_.erase(std::remove(recentWorlds_.begin(), recentWorlds_.end(), index), recentWorlds_.end());
    recentWorlds_.push_back(index);
    if ((int)recentWorlds_.size() > worlds::RECENT_WORLDS)
        recentWorlds_.erase(recentWorlds_.begin());
    if (instant) {
        R_.setWorld(index, l, lv, en);
        return;
    }
    Renderer::Change c;
    c.why = why;
    R_.changeWorld(index, l, lv, en, c);
}

// T / Y: the next world, with a transition. With --world the world stays locked: T moves on to its next
// variant (or, with a forced variant, just a new seed) so its configurations can be tested one after the other.
void App::newScene(bool instant) {
    sceneCounter_++;
    look_.seed = splitmix64(look_.seed ^ sceneCounter_);
    if (forcedWorld_ >= 0) {
        int variant = forcedVariant_;
        if (variant < 0) {
            const int n = std::max<int>(1, (int)worlds::entry(forcedWorld_).variants.size());
            variant = (R_.variant() + 1) % n;
        }
        changeWorld(forcedWorld_, variant, transitions::NEW_SCENE, instant);
    } else {
        const int u = worlds::next(R_.world(), false, mode_ == MODE_FREE ? worldsOn_ : std::vector<char>{});
        changeWorld(u, variantOf(u), transitions::NEW_SCENE, instant);
    }
    sceneNameTimer_ = 6.f;
    printScene();
}

std::string App::worldSpec() const {
    const WorldEntry& e = worlds::entry(R_.world());
    const int v = std::clamp(R_.variant(), 0, std::max(0, (int)e.variants.size() - 1));
    return std::string(e.name) + (e.variants.empty() ? "" : ":" + e.variants[v]);
}

// Prints the world and the command line that shows it again (same world and variant, same song).
void App::printScene() const {
    const WorldEntry& e = worlds::entry(R_.world());
    std::printf("[app] world: %s (%s)\n[app] same world: refall --world %s", R_.label().c_str(), e.blurb,
                platform::quoteArg(worldSpec()).c_str());
    if (track_) std::printf(" %s", platform::quoteArg(track_->path).c_str());
    std::printf("\n");
}

// Start of the first drop (else of the first peak scene level, else a third into the song).
double App::firstDropTime() const {
    for (const Segment& sg : track_->analysis.segments)
        if (sg.kind == SEG_DROP) return sg.start;
    for (const ScenePhase& ph : plan_.phases)
        if (ph.level == 2) return ph.start;
    return track_->duration() * 0.3;
}

// --review-shot: a phase of the wanted level (any if the song has none), shot once its scene has settled.
void App::pickReviewTime() {
    Rng r(runSeed_ ^ 0x5EE5ull);
    std::vector<int> cand;
    for (int k = 0; k < (int)plan_.phases.size(); k++)
        if (opt_.reviewLevel < 0 || plan_.phases[k].level == opt_.reviewLevel) cand.push_back(k);
    if (cand.empty())
        for (int k = 0; k < (int)plan_.phases.size(); k++) cand.push_back(k);
    reviewPhase_ = cand.empty() ? 0 : cand[r.next() % cand.size()];
    if (plan_.phases.empty()) {
        opt_.shotTime = (float)std::min(40.0, track_->duration() * 0.5);
        return;
    }
    const ScenePhase& ph = plan_.phases[reviewPhase_];
    const double end = reviewPhase_ + 1 < (int)plan_.phases.size() ? plan_.phases[reviewPhase_ + 1].start
                                                                   : track_->duration();
    opt_.shotTime = (float)std::max(ph.start + 1.0, std::min(ph.start + 10.0 + r.uniform() * 20.0, end - 0.5));
}

static std::string jsonStr(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c < 0x20) { char b[8]; std::snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
        else o += (char)c;
    }
    return o + "\"";
}

void App::printReview() const {
    const double t = songTime_;
    const ScenePhase* ph = plan_.phases.empty() ? nullptr : &plan_.phases[plan_.phaseAt(t)];
    const Analysis& an = track_->analysis;
    const char* section = an.segments.empty() ? "?" : segmentName(an.segments[an.segmentAt(t)].kind);
    std::printf("[review] {\"file\": %s, \"code\": %s, \"scene\": %s, \"song\": %s, \"title\": %s, \"time\": %.1f, "
                "\"duration\": %.1f, \"level\": %d, \"phase\": %d, \"phases\": %d, \"energy\": %.2f, \"section\": %s, "
                "\"bpm\": %.0f, \"levels\": %s, \"lines\": %d, \"scene_lines\": %.1f}\n",
                jsonStr(opt_.reviewPath).c_str(), jsonStr(worldSpec()).c_str(), jsonStr(R_.label()).c_str(),
                jsonStr(track_->path).c_str(), jsonStr(track_->title).c_str(), t, track_->duration(), ph ? ph->level : 1,
                ph ? plan_.phaseAt(t) : 0, (int)plan_.phases.size(), ph ? ph->energy : 0.f, jsonStr(section).c_str(),
                an.fp.bpm, jsonStr([&] {
                    std::string l;
                    for (const ScenePhase& p : plan_.phases) {
                        char b[32];
                        std::snprintf(b, sizeof(b), "%sL%d@%.0f", l.empty() ? "" : " ", p.level, p.start);
                        l += b;
                    }
                    return l;
                }()).c_str(), game_.lines(), sceneLinesFor(look_));
}

void App::computePhases() {
    plan_ = planSong(track_->analysis);
    const Analysis& an = track_->analysis;
    std::printf("[app] structure:");
    for (const Segment& sg : an.segments) std::printf(" %s@%.0f", segmentName(sg.kind), sg.start);
    std::printf("\n[app] scene levels:");
    for (const ScenePhase& p : plan_.phases) std::printf(" L%d@%.0f", p.level, p.start);
    std::printf("\n[app] %zu scene changes, %zu pulse zones\n", plan_.phases.size() - 1, plan_.pulseZones.size());
    if (!opt_.analysisPath.empty()) writeAnalysis();
}

// --analysis: the song as the game hears it, for tools that cut on its beats (tools/demo.py); then exit.
void App::writeAnalysis() {
    const Analysis& an = track_->analysis;
    FILE* f = std::fopen(opt_.analysisPath.c_str(), "w");
    if (!f) { std::fprintf(stderr, "[analysis] could not write %s\n", opt_.analysisPath.c_str()); quit_ = true; return; }
    std::fprintf(f, "{\"path\": \"%s\", \"duration\": %.4f, \"bpm\": %.3f, \"downbeat\": %d, \"first_drop\": %.4f,\n",
                 track_->path.c_str(), track_->duration(), an.fp.bpm, an.downbeat, firstDropTime());
    std::fprintf(f, " \"beats\": [");
    for (size_t k = 0; k < an.beats.size(); k++) std::fprintf(f, "%s%.4f", k ? ", " : "", an.beats[k]);
    std::fprintf(f, "],\n \"segments\": [");
    for (size_t k = 0; k < an.segments.size(); k++) {
        const Segment& sg = an.segments[k];
        std::fprintf(f, "%s{\"kind\": \"%s\", \"start\": %.4f, \"end\": %.4f, \"energy\": %.3f}", k ? ", " : "",
                     segmentName(sg.kind), sg.start, sg.end, sg.energy);
    }
    std::fprintf(f, "],\n \"phases\": [");
    for (size_t k = 0; k < plan_.phases.size(); k++) {
        const ScenePhase& p = plan_.phases[k];
        std::fprintf(f, "%s{\"level\": %d, \"start\": %.4f, \"end\": %.4f}", k ? ", " : "", p.level, p.start, p.end);
    }
    std::fprintf(f, "],\n \"loudness\": {\"hop\": %.4f, \"values\": [", 0.1);
    for (int k = 0; k * 0.1 < track_->duration(); k++) std::fprintf(f, "%s%.3f", k ? ", " : "", an.intensityAt(k * 0.1));
    std::fprintf(f, "]}}\n");
    std::fclose(f);
    std::printf("[analysis] wrote %s\n", opt_.analysisPath.c_str());
    quit_ = true;
}

int App::phaseLevel(int phase) const {
    if (!track_ || plan_.phases.empty()) return 0;
    return plan_.phases[std::clamp(phase, 0, (int)plan_.phases.size() - 1)].level;
}

float App::phaseEnergy(int phase) const {
    if (!track_ || plan_.phases.empty()) return 0.3f;
    return plan_.phases[std::clamp(phase, 0, (int)plan_.phases.size() - 1)].energy;
}

void App::toggleFullscreen() {
#ifdef REFALL_WEB
    web::toggleFullscreen(win_);
    return;
#endif
    GLFWmonitor* mon = glfwGetWindowMonitor(win_);
    if (mon) {
        glfwSetWindowMonitor(win_, nullptr, winX_, winY_, winW_, winH_, 0);
    } else {
        glfwGetWindowPos(win_, &winX_, &winY_);
        glfwGetWindowSize(win_, &winW_, &winH_);
        // the monitor the window is on: the one it overlaps most (the primary one if it overlaps none)
        GLFWmonitor* m = glfwGetPrimaryMonitor();
        int count = 0, best = 0;
        GLFWmonitor** mons = glfwGetMonitors(&count);
        for (int i = 0; i < count; i++) {
            const GLFWvidmode* mode = glfwGetVideoMode(mons[i]);
            if (!mode) continue;
            int mx = 0, my = 0;
            glfwGetMonitorPos(mons[i], &mx, &my);
            const int ox = std::min(winX_ + winW_, mx + mode->width) - std::max(winX_, mx);
            const int oy = std::min(winY_ + winH_, my + mode->height) - std::max(winY_, my);
            if (ox > 0 && oy > 0 && ox * oy > best) { best = ox * oy; m = mons[i]; }
        }
        const GLFWvidmode* vm = glfwGetVideoMode(m);
        glfwSetWindowMonitor(win_, m, 0, 0, vm->width, vm->height, vm->refreshRate);
    }
}

// Game events only drive visuals: the song is the only thing you hear.
void App::handleEvents() {
    for (const GameEvent& ev : game_.events()) {
        if (mode_ == MODE_FREE) freeRun_.event(ev, game_);
        if (!preroll_) R_.onEvent(ev, game_);
        // --clip: the line clears with their song time (tools/demo.py keeps the shots that show one)
        // (REFALL_CLIP_ALL_CLEARS=1: all of them, from the song's start: tools/demo.py's seed search for a continuous game)
        static const bool allClears = std::getenv("REFALL_CLIP_ALL_CLEARS") != nullptr;
        if (ev.type == GameEvent::Clear && !opt_.clipPath.empty() && clipStart_ >= 0 && (allClears || songTime_ >= clipStart_ - 2.0))
            std::printf("[clip] clear %d at %.3f\n", ev.count, songTime_);
        if (ev.type == GameEvent::Clear && ev.count >= 4) {
            quadToast_ = 2.4f;
            quadPoints_ = ev.points;
            quadB2B_ = ev.backToBack;
        }
        if (ev.type == GameEvent::BonusStart) slowToast_ = 2.f;
        if (ev.type == GameEvent::Lock) landed_ = true;
        if (ev.type == GameEvent::Spawn || ev.type == GameEvent::Rotate) input_.cutShift();
        if (ev.type == GameEvent::Spawn) planned_ = false; // (a clip's autoplay lets its piece land: plan the next)
    }
    game_.events().clear();
    if (freeRun_.won && freeRun_.wonFor <= 0.f && mode_ == MODE_FREE) {
        freeRun_.wonFor = 1e-3f;
        game_.halt();
        std::printf("[app] %s: %s, %d pieces, %d lines\n", freemodes::name(freeRun_.mode), freemodes::clock(freeRun_.hundredths()).c_str(), freeRun_.pieces, game_.lines());
    }
}

// Gravity: the song section sets the pace in rows per beat (x0.4 in a break .. x1.3 in a drop), beats of a fixed
// GRAVITY_BPM whatever the song's tempo, and the velocity scales it up gradually: x10 at 20, x19.5 at 40 (capped
// at 60 rows/s).
void App::updateGravity(double songTime, float dt) {
    game_.setFallGlide(0.f, 0.f); // (set below when the song's gravity runs)
    // A Voyage song's velocity climbs to its own over its first seconds (see Run).
    if (mode_ == MODE_CAMPAIGN && game_.fixedLevel() > 0.f && run_.velRamp > 0.f) {
        const float k = smoothstepf(0.f, run_.velRamp, (float)songTime);
        game_.setFixedLevel(run_.velFrom + (run_.velTo - run_.velFrom) * k);
    }
    // Gravity slows right down during a change of world (the stack can be hard to read while two worlds
    // blend) and the slow-motion bonus (20G lets go meanwhile); it eases back over about a second.
    // 40 LINES: one slow fall all along, whatever the song does.
    const bool constant = !fallFollowsSong();
    const float rateGoal = constant ? 1.f : std::min(game_.bonusActive() ? BONUS_GAME_SPEED : 1.f, R_.changeProgress() >= 0.f ? TRANSITION_GAME_SPEED : 1.f);
    gameRate_ = approach(gameRate_, rateGoal, 3.f, dt);
    if (gameRate_ > 0.999f) gameRate_ = 1.f;
    bonusFall_ = game_.bonusActive() ? 1.f : approach(bonusFall_, 0.f, 3.f, dt); // (still at once, the fall eased back)
    // Free play (levels rising with the lines): each song warms up, from a share of the level's velocity to all of it.
    const bool freeLevels = mode_ == MODE_FREE && game_.fixedLevel() <= 0.f && !viewer_;
    float v = game_.velocity();
    const bool expert = expertRules(game_.runDifficulty());
    if (freeLevels)
        v = std::max(1.f, v * lerpf(expert ? FREE_WARMUP_VELOCITY_EXPERT : FREE_WARMUP_VELOCITY, 1.f,
                                    smoothstepf(0.f, expert ? FREE_WARMUP_SECONDS_EXPERT : FREE_WARMUP_SECONDS, (float)songTime)));
    // Test hook: REFALL_CLIP_VELOCITY=V falls at velocity V (tools/demo.py ramps it up), with no 20G unless REFALL_CLIP_20G=1
    const float clipVel = clipRamp("REFALL_CLIP_VELOCITY", songTime, 0.f);
    if (clipVel > 0.f) v = std::clamp(clipVel, 1.f, Game::MAX_VELOCITY);
    gravityV_ = v;
    const float diff = Game::speedDifficulty(freeLevels ? freePlayVelocity(v, freeDiff_) : v);
    // Hyperdrop (20G, HARD and EXPERT only): from velocity TWENTY_G on (EXPERT: TWENTY_G_EXPERT), in a drop (and at the
    // top velocity, in a chorus too), a piece falls to the stack the moment it appears; the rest of the song keeps a
    // visible fall. On HARD the last levels have some, on EXPERT those from the 27th on; free play has it from
    // level 30 on (EXPERT 24, once the song has warmed up).
    const float pace = track_ && !track_->analysis.segments.empty() ? gravityPace(track_->analysis, songTime, expert) : 0.f;
    static const bool clip20G = std::getenv("REFALL_CLIP_20G") && std::getenv("REFALL_CLIP_20G")[0] == '1';
    const float from = clipVel > 0.f ? (clip20G ? Game::TWENTY_G : -1.f)
                     : mode_ == MODE_CAMPAIGN ? Game::hyperdropFrom(voyageRun_.diff())
                     : freeLevels ? Game::hyperdropFrom(freeDiff_) : -1.f;
    const bool hard = from > 0.f;
    // (none during the bonus: the pieces appear at the top, free to move; back once the fall has eased back)
    const bool twentyG = hard && gameRate_ > 0.999f && bonusFall_ < 0.01f &&
                         v >= from - 0.05f && (pace >= 1.29f || (pace >= 1.19f && v >= Game::MAX_VELOCITY - 0.05f));
    if (twentyG != game_.twentyG()) {
        game_.setTwentyG(twentyG);
        std::printf("[game] hyperdrop %s at %.1f s\n", twentyG ? "on" : "off", songTime);
    }
    if (twentyG) {
        for (int i = 0; i < Game::H; i++) game_.gravityStep();
        lastGravityTime_ = -1;
        return;
    }
    if (!track_ || songFinished()) {
        fall_ = speedMul_ / (0.9f * (1.f - 0.45f * diff));
        fallbackTimer_ += dt * gameRate_;
        const float every = 0.9f * (1.f - 0.45f * diff) / speedMul_ / std::max(1e-3f, 1.f - bonusFall_);
        if (fallbackTimer_ > every) { fallbackTimer_ = 0; game_.gravityStep(); }
        return;
    }
    const Analysis& an = track_->analysis;
    // Section pace, in rows per beat (gravityPace: one constant per section, x0.4 in a break .. x1.3 in a
    // drop; EXPERT has no slower part than x1 but the verses' x0.8). Eased over ~0.25 s; at most x1 in the first 20 s of a song
    // (8 s on EXPERT).
    float want = gravityPace(an, songTime + 0.25, expert);
    if (trackAge_ < (expert ? CALM_START_SECONDS_EXPERT : CALM_START_SECONDS)) want = std::min(want, 1.f);
    if (constant) want = pace_ = 1.f;
    pace_ = pace_ < 0 ? want : approach(pace_, want, 4.f, dt);
    // Velocity scaling: x10 at 20, x19.5 at 40 (the top velocity), capped at 60 rows per second.
    const float MAX_ROWS_PER_SEC = 60.f;
    // The fall doesn't follow the song's tempo: a beat is always that of a 130 BPM song (the same velocity falls as
    // fast in every song).
    const float beatsPerSec = GRAVITY_BPM / 60.f;
    // Free play's difficulty scales every level's speed (HARD x1); a campaign song's level is set by the data (EXPERT x1.15).
    const float rowsPerBeat = std::min(pace_ * (1.f + 9.f * diff) * speedMul_, MAX_ROWS_PER_SEC / beatsPerSec);
    fall_ = rowsPerBeat * beatsPerSec;
    // Rows accumulate with the song's time (scaled during the bonus so gravity runs at gameRate_ in real time).
    double dBeat = 0;
    if (lastGravityTime_ < 0 || songTime < lastGravityTime_ || songTime - lastGravityTime_ > 4.0) rowAcc_ = 0; // start, seek, new song
    else dBeat = (songTime - lastGravityTime_) * beatsPerSec * std::min(1.f, gameRate_ / std::max(0.05f, audio_.currentSpeed()));
    lastGravityTime_ = songTime;
    // (the bonus: no fall at all, easing back after it)
    rowAcc_ += (float)(dBeat * rowsPerBeat) * (1.f - bonusFall_);
    const int steps = (int)std::min(4.0, std::floor(rowAcc_));
    for (int i = 0; i < steps; i++) game_.gravityStep();
    fallSteps_ = steps;
    rowAcc_ = std::min(rowAcc_ - steps, 1.0); // a long frame doesn't pile up steps
    // (the drawn piece glides at this speed: rows per second of real time)
    game_.setFallGlide((float)rowAcc_, rowsPerBeat * beatsPerSec * std::min(audio_.currentSpeed(), gameRate_) * (1.f - bonusFall_));
}

void App::autoplay(float dt) {
    // Test hook: REFALL_TEST_TOPOUT=1 drops every piece at once (a quick game over, to check its animation).
    static const bool topOut = std::getenv("REFALL_TEST_TOPOUT") != nullptr;
    if (topOut) {
        botTimer_ -= dt;
        if (game_.hasPiece() && botTimer_ <= 0) { game_.hardDrop(); botTimer_ = 0.15f; }
        return;
    }
    static const bool noBonus = std::getenv("REFALL_TEST_BONUS") && std::getenv("REFALL_TEST_BONUS")[0] == '0';
    if (game_.bonusReady() && !viewer_ && !noBonus) game_.activateBonus(); // (the viewer keeps the song unmuffled)
    if (!game_.hasPiece()) { planned_ = false; return; }
    // Test hook: REFALL_TEST_BOT=expert plays as an expert does: a short look, then moves and turns while the piece falls; most
    // pieces fall on their own, some are pushed down at the end, some dropped. The same run every time (from the piece's place).
    // REFALL_TEST_FALL_LOG=FILE: the song's time, the row the piece is seen at, the fall (rows a second), how it goes down.
    static const bool expertBot = std::getenv("REFALL_TEST_BOT") && std::string(std::getenv("REFALL_TEST_BOT")) == "expert";
    if (expertBot) { expertPlay(dt); return; }
    // Recording a clip: a calm, human pace (a moment to think, unhurried moves, the piece falls visibly).
    // Test hook: REFALL_CLIP_PACE=K plays a clip K times faster (tools/demo.py speeds the trailer up toward its end).
    const bool calm = !opt_.clipPath.empty() || !opt_.runClip.empty();
    const float pace = std::max(0.2f, clipRamp("REFALL_CLIP_PACE", songTime_, 1.f));
    // (and hurries as the fall gets faster: no time to think once a piece reaches the stack in a second or two)
    const float rush = smoothstepf(4.f, 22.f, gravityV_);
    const float k = (calm ? 1.f / pace : 1.f) * (1.f - 0.85f * rush);
    if (!planned_) {
        planned_ = mode_ == MODE_FREE && freeRun_.mode == FREE_GARBAGE ? freemodes::planDig(game_, planRot_, planX_) : game_.planMove(planRot_, planX_);
        botTimer_ = (calm ? 0.45f : 0.25f) * k;
        if (!planned_) return;
    }
    // 20G: the piece is on the stack the moment it appears, so it is turned and slid into place at once (an expert's
    // reflexes), before the lock delay runs out
    if (game_.twentyG()) {
        for (int i = 0; i < 12; i++) {
            const Piece& p = game_.piece();
            bool ok = true;
            if (p.rot != planRot_) ok = game_.rotate(1);
            else if (p.x < planX_) ok = game_.move(1);
            else if (p.x > planX_) ok = game_.move(-1);
            else break;
            if (!ok) break;
        }
        game_.hardDrop();
        planned_ = false;
        return;
    }
    botTimer_ -= dt;
    if (botTimer_ > 0) return;
    botTimer_ = (calm ? 0.13f : 0.07f) * k;
    const Piece& p = game_.piece();
    if (p.rot != planRot_) { if (!game_.rotate(1)) planned_ = false; return; }
    if (p.x < planX_) { if (!game_.move(1)) planned_ = false; return; }
    if (p.x > planX_) { if (!game_.move(-1)) planned_ = false; return; }
    // a clip: in place, the piece falls at the gravity's own speed (what the velocity shows), no drop by the player;
    // while the fall is slow, some pieces are hard dropped (more line clears to see)
    if (calm) {
        const float hard = 1.f - smoothstepf(10.f, 20.f, gravityV_);
        if (hard <= 0.f || std::fmod((float)game_.lines() * 0.37f + game_.piece().x * 0.61f + game_.piece().rot * 0.29f, 1.f) >= hard) return;
    }
    // (REFALL_DEBUG_FALL: the pieces fall all the way at the gravity's speed, to watch the fall)
    static const bool watchFall = std::getenv("REFALL_DEBUG_FALL") != nullptr;
    if (watchFall) return;
    game_.hardDrop();
    planned_ = false;
}

void App::expertPlay(float dt) {
    enum { FALL, SOFT, HARD };
    static int pieces = 0, way = FALL;
    static float since = 0.f, rows = 0.f;
    static FILE* log = std::getenv("REFALL_TEST_FALL_LOG") ? std::fopen(std::getenv("REFALL_TEST_FALL_LOG"), "w") : nullptr;
    if (!planned_) {
        planned_ = game_.planMove(planRot_, planX_);
        if (!planned_) return;
        const int kinds[10] = {FALL, FALL, SOFT, FALL, HARD, FALL, FALL, HARD, FALL, SOFT};
        way = kinds[pieces++ % 10];
        since = rows = 0.f;
        botTimer_ = 0.09f + 0.02f * (pieces % 3);
    }
    since += dt;
    const Piece& p = game_.piece();
    if (log) {
        std::fprintf(log, "%.4f %.4f %.3f %d %d %d\n", songTime_, game_.pieceVisualY(), fall_, way, pieces, game_.stackHeight());
        std::fflush(log);
    }
    botTimer_ -= dt;
    const bool there = p.rot == planRot_ && p.x == planX_;
    if (!there) {
        if (botTimer_ > 0.f) return;
        botTimer_ = 0.055f;
        // (a turn and a slide at once)
        bool moved = false;
        if (p.rot != planRot_) moved = game_.rotate(1);
        if (p.x < planX_) moved |= game_.move(1);
        else if (p.x > planX_) moved |= game_.move(-1);
        if (!moved) planned_ = false;
        return;
    }
    static float down = 0.f; // (at rest where it is wanted: set down, not left to its lock delay)
    down = game_.grounded() ? down + dt : 0.f;
    if ((way == HARD && since > 0.42f) || down > 0.06f) {
        down = 0.f;
        game_.hardDrop();
        planned_ = false;
    } else if (way == SOFT && since > 0.55f && !game_.grounded())
        for (rows += 45.f * dt; rows >= 1.f; rows -= 1.f) game_.softDrop();
}

// The break's frame: how much of the game shows, the black, the bare HUD and the title card.
void App::updateBreak(float dt, const std::vector<HudText>& hud) {
    (void)dt;
    cardT_ = -1.f;
    Renderer::Break b;
    b.blank = &blank_;
    float t = breakT_;
    // Test hook: REFALL_TEST_CARD=<seconds> holds the break's intro (the title card) at that moment, e.g. in a review
    // shot (0.2 the card comes up, 0.8 .. 2.1 held big, 3.2 landed in the corners).
    static const float testCard = std::getenv("REFALL_TEST_CARD") ? std::atof(std::getenv("REFALL_TEST_CARD")) : -1.f;
    const bool cardTest = testCard >= 0.f && break_ == BREAK_OFF;
    if (cardTest) t = std::min(testCard, IN_SHOW - 0.01f);
    // Test hook: REFALL_BARE=1 shows the world alone (what a break leaves), e.g. in screenshots.
    static const bool bareTest = std::getenv("REFALL_BARE") != nullptr;
    if (bareTest && break_ == BREAK_OFF) b.play = 0.f;
    // Test hook: REFALL_BARE_AT=T fades the game away at song time T (over a second), leaving the world alone, e.g.
    // to end a time-lapse on the finished scene.
    static const float bareAt = std::getenv("REFALL_BARE_AT") ? (float)std::atof(std::getenv("REFALL_BARE_AT")) : -1.f;
    if (bareAt >= 0.f && break_ == BREAK_OFF) {
        b.play = 1.f - smoothstepf(bareAt, bareAt + 1.f, (float)songTime_);
        if (b.play < 1.f)
            for (const HudText& h : hud)
                if (h.role == HUD_TITLE || h.role == HUD_INFO || h.role == HUD_WORLD) b.bareHud.push_back(h);
    }
    // Test hook: REFALL_TEST_PHASES=T plays a scene's setup then its teardown around song time T, as a break would
    // (from black: the world alone, then the game for two seconds, then the game away and the world to black), for
    // clips of them (--clip-at T+5.5 --clip-before 5.5 --clip-after 6).
    static const float phasesAt = std::getenv("REFALL_TEST_PHASES") ? (float)std::atof(std::getenv("REFALL_TEST_PHASES")) : -1.f;
    if (phasesAt >= 0.f && break_ == BREAK_OFF) {
        const float u = (float)songTime_ - phasesAt;
        if (u < 5.2f) {
            b.setup = saturate(u / 5.2f);
            b.black = 1.f - smoothstepf(0.f, 1.2f, u);
            b.play = smoothstepf(3.4f, 5.2f, u);
        } else if (u > 7.2f) {
            const float t = u - 7.2f;
            b.leaving = true;
            b.teardown = saturate(t / 4.f);
            b.play = 1.f - smoothstepf(0.f, 1.6f, t);
            b.black = smoothstepf(2.6f, 4.f, t);
        }
        if (b.play < 1.f)
            for (const HudText& h : hud)
                if (h.role == HUD_TITLE || h.role == HUD_INFO || h.role == HUD_WORLD) b.bareHud.push_back(h);
    }
    // A game over with a debrief to come: the game fades away, its board dissolved, the world left alone; the frame of a
    // run's end is the world as it is.
    if (game_.over() && !loop_.shotMode && !viewer_ && break_ == BREAK_OFF) {
        b.play = 1.f - smoothstepf(1.f, 1.8f, overTime_);
        if (!menuEnabled_) b.black = 0.74f * smoothstepf(1.f, 2.f, overTime_); // (told over the game, no debrief: see drawGameOver)
    }
    if (freeRun_.won && !loop_.shotMode && break_ == BREAK_OFF) // (a run won: the same, a little sooner)
        b.play = 1.f - smoothstepf(freemodes::WON_FADE, freemodes::WON_END - 0.1f, freeRun_.wonFor);
    if (ending_ != END_NONE) {
        b = Renderer::Break{};
        b.blank = &blank_;
        b.play = 0.f;
        R_.setBreak(std::move(b));
        return;
    }
    if (introAtStart_ && !track_) {
        // Before the first song: the black, a quiet word while it loads.
        int w, h;
        fbSize(w, h);
        b.black = 1.f;
        TitleCard::Line& l = b.card[1];
        l.text = lib_.empty() ? "NO SONGS FOUND" : "LOADING THE FIRST SONG";
        l.face = TitleCard::SANS;
        l.cap = h * 0.016f;
        l.track = 0.45f;
        l.center = true;
        l.x = w * 0.5f;
        l.y = layout::areaH((float)h) * 0.5f;
        l.alpha = 0.45f * smoothstepf(0.5f, 1.5f, runTime_);
    }
    if (break_ == BREAK_OUT && word_.on()) { // the game whole under the word, up to its black
        b.hud = paused_ ? 1.f : word_.hud(t);
        if (word_.done(t)) {
            b.black = 1.f;
            b.leaving = true;
        }
    } else if (break_ == BREAK_OUT) {
        b.leaving = true;
        const float hide = breakSkip_ ? SKIP_HIDE : OUT_HIDE;
        // the teardown runs from the song's last game frame to the end of the black (with the song when it plays on)
        float tEnd = SKIP_BLACK;
        if (!breakSkip_ && track_) tEnd = std::max(OUT_HIDE + 1.f, t + (float)(track_->duration() - 0.2 - songTime_));
        b.teardown = saturate(t / std::max(0.1f, tEnd));
        b.play = 1.f - smoothstepf(0.f, hide, t);
        float black = smoothstepf(SKIP_HIDE, SKIP_BLACK, t);
        if (!breakSkip_ && track_) {
            // ends with the song, but never before the game is gone
            const float end = (float)track_->duration() - 0.2f, songBlack = smoothstepf(end - OUT_DARK, end, (float)songTime_);
            black = std::min(songBlack, smoothstepf(OUT_HIDE, OUT_HIDE + 1.f, t));
            if (songOver() && t >= OUT_HIDE + 1.f) black = 1.f;
        }
        b.black = black;
    } else if (break_ == BREAK_IN || cardTest) {
        if (t >= IN_SHOW && t - dt < IN_SHOW) {
            game_.respawn(); // the falling piece back at the top, to fall again as the game comes back
            handleEvents();
        }
        b.play = smoothstepf(IN_SHOW, IN_END, t);
        b.black = 1.f - smoothstepf(IN_SHRINK, IN_WORLD, t);
        // the setup runs from the world's first light to the game's arrival
        b.setup = saturate((t - IN_SHRINK) / (IN_END - IN_SHRINK));
        const float bareA = smoothstepf(IN_WORLD - 0.6f, IN_WORLD + 0.2f, t);
        for (const HudText& h : hud)
            if (h.role == HUD_TITLE || h.role == HUD_INFO || h.role == HUD_WORLD) {
                b.bareHud.push_back(h);
                b.bareHud.back().alpha *= bareA;
            }
        // The title card: big in the middle, then shrinking into the corners where the world's HUD letters them.
        int w, h;
        fbSize(w, h);
        const float s = layout::hudScale(w, h), H = layout::areaH((float)h);
        const float k = smoothstepf(IN_SHRINK, IN_WORLD, t), e = k * k * (3.f - 2.f * k);
        const float a = smoothstepf(IN_CARD, IN_HOLD, t) * (1.f - smoothstepf(IN_WORLD - 0.5f, IN_WORLD + 0.2f, t));
        auto fold = [](std::string x) {
            for (size_t i; (i = x.find("\xC2\xB7")) != std::string::npos;) x.replace(i, 2, "\x7F");
            return x;
        };
        TitleCard::Line& ti = b.card[0];
        ti.text = track_ ? fold(asciiFold(track_->title)) : std::string();
        ti.face = TitleCard::SERIF_ITALIC;
        ti.cap = H * 0.075f;
        ti.track = 0.f;
        const float bigW = std::min(1.f, w * layout::cardW() / std::max(1.f, R_.titleCard().width(ti)));
        const float capBig = ti.cap * bigW, capSmall = 2.2f * s * 8.f;
        ti.cap = capBig;
        const float leftBig = w * 0.5f - R_.titleCard().width(ti) * 0.5f;
        ti.cap = lerpf(capBig, capSmall, e);
        ti.x = lerpf(leftBig, 28.f * s, e);
        ti.y = lerpf(H * 0.42f - capBig, 24.f * s + 2.f * s, e);
        ti.alpha = a;
        TitleCard::Line& un = b.card[1];
        un.text = R_.label(); // (its middle dot drawn as a slash, as in the HUD)
        if (const size_t i = un.text.find("\xC2\xB7"); i != std::string::npos) un.text.replace(i, 2, "/");
        un.face = TitleCard::SANS;
        un.track = lerpf(0.45f, 0.12f, e);
        const float uBig = H * 0.022f, uSmall = 1.3f * s * 8.f;
        un.cap = uBig;
        const float uLeftBig = w * 0.5f - R_.titleCard().width(un) * 0.5f;
        un.cap = lerpf(uBig, uSmall, e);
        un.x = lerpf(uLeftBig, 28.f * s, e);
        un.y = lerpf(H * 0.48f, h - 48.f * s - cornerFoot(h, s), e);
        un.alpha = a * lerpf(0.85f, 0.6f, e);
        // the same card in the world's own lettering (the host's above when it can't be captured)
        for (const HudText& h : hud)
            if (h.role == HUD_TITLE || h.role == HUD_WORLD) b.cardHud.push_back(h);
        b.cardId = sceneCounter_;
        b.cardShrink = e;
        b.cardAlpha = a;
        b.cardIn = smoothstepf(IN_CARD, IN_HOLD, t);
        cardT_ = t;
        if (t >= IN_END) {
            if (songHeld_) { // the game starts: so does the song
                songHeld_ = false;
                audio_.setPaused(paused_);
                std::printf("[app] the song starts with the game\n");
            }
            break_ = BREAK_OFF;
            b = Renderer::Break{};
            std::printf("[app] break: play\n");
        }
    }
    // Paused in a break (on the title card, the black): the pause menu over what is there, the black staying black (the world
    // to come is not shown ahead), the card hidden.
    static const bool testPause = std::getenv("REFALL_TEST_PAUSE") != nullptr; // (see buildHud)
    if ((paused_ || testPause) && break_ != BREAK_OFF) {
        b.card[0].alpha = b.card[1].alpha = 0.f;
        b.cardAlpha = b.cardIn = 0.f;
        cardT_ = -1.f;
        if (!b.blank) b.blank = &blank_;
        b.play = std::min(b.play, 0.999f); // the world alone, with the menu's lines
        for (const HudText& h : hud)
            if (h.role == HUD_DIALOG) b.bareHud.push_back(h);
    }
    R_.setBreak(std::move(b));
}

// The difficulty on the title card: the speed the song about to start will have, once warmed up.
void App::drawCardDifficulty() {
    if (cardT_ < 0.f || !track_) return;
    const bool voyage = mode_ == MODE_CAMPAIGN && voyageRun_.active();
    carddiff::State s;
    s.diff = voyage ? voyageRun_.diff() : freeDiff_;
    if (timedMode()) { // (the mode's name; 40 LINES has no difficulty: its record instead)
        s.mode = freemodes::name(freeRun_.mode);
        s.scale = freemodes::levels(freeRun_.mode);
        if (const int64_t best = records_.best(freeRun_.mode, freeDiff_); !s.scale && best > 0) s.record = freemodes::clock(best);
    }
    for (int d = 0; d < DIFF_COUNT; d++)
        s.speeds[d] = voyage ? carddiff::levelSpeed(campaign_.level(voyageRun_.level()), d)
                             : carddiff::speed(freePlayVelocity(d == DIFF_MASTER ? Game::MAX_VELOCITY : game_.velocity(), d), freePlayMultiplier(d));
    s.speeds[s.diff] = carddiff::speed(voyage ? run_.velTo : freePlayVelocity(game_.velocity(), s.diff), speedMul_);
    if (voyage) carddiff::range(campaign_, s.diff, s.lo, s.hi);
    else s.lo = carddiff::speed(s.diff == DIFF_MASTER ? Game::MAX_VELOCITY : 1.f, speedMul_), s.hi = carddiff::speed(freePlayVelocity(Game::MAX_VELOCITY, s.diff), speedMul_);
    s.t = cardT_ - IN_CARD - 0.25f; // (after the title)
    s.out = smoothstepf(IN_SHRINK, IN_SHRINK + 0.35f, cardT_);
    int w, h;
    fbSize(w, h);
    carddiff::draw(menu_.painter(), w, h, R_.cardPlace(), s);
}

// A song survived to its end, the game stopped: its word comes. (Not over a game lost, nor as the player asks for the next song.)
void App::startWord() {
    word_.stop();
    if (game_.over() || breakSkip_ || viewer_) return;
    const Analysis& an = track_->analysis;
    const double beat = 60.0 / std::max(30.f, an.fp.bpm), at = an.beatPosition(songTime_);
    int w, h;
    fbSize(w, h);
    word_.start((float)(track_->duration() - songTime_), (float)beat, (float)((std::ceil(at) - at) * beat),
                R_.project({0.f, 0.62f * game_.stackHeight() - 10.f, 0.f}).y);
    word_.setLight(R_.lightAt(word_.box(w, h)));
    std::printf("[app] song cleared: black in %.2f s, the song ends in %.2f s\n", word_.end(), track_->duration() - songTime_);
}

// The run's streak on the title card.
void App::drawCardStreak() {
    const Renderer::CardPlace& at = R_.cardPlace();
    if (cardT_ < 0.f || !at.ok || !track_ || mode_ != MODE_CAMPAIGN || !voyageRun_.active() || viewer_) return;
    // Test hook: REFALL_TEST_STREAK=N: as if the N levels before the one the run started from had been survived in it.
    static const int before = std::getenv("REFALL_TEST_STREAK") ? std::atoi(std::getenv("REFALL_TEST_STREAK")) : 0;
    Menu::Streak s;
    s.level = voyageRun_.level();
    s.count = std::min(voyageRun_.streak() + before, s.level);
    s.t = cardT_ - IN_CARD;
    s.out = smoothstepf(IN_SHRINK, IN_SHRINK + 0.35f, cardT_); // (with the difficulty's scale)
    s.ink = Col{at.ink.x, at.ink.y, at.ink.z, 1.f};
    s.cap = at.cap;
    int w, h;
    fbSize(w, h);
    menu_.drawStreak(w, h, s);
}

std::vector<HudText> App::buildHud(float dt) {
    std::vector<HudText> hud;
    int w, h;
    fbSize(w, h);
    const float s = layout::hudScale(w, h);
    auto upper = [](std::string x) { for (auto& c : x) c = (char)toupper((unsigned char)c); return x; };

    if (track_) {
        float a = trackAge_ < 7.f ? smoothstepf(0, 1, trackAge_) : 0.35f;
        const Footprint& fp = track_->analysis.fp;
        // the song's title, smaller when it would run off a narrow screen (a phone held upright)
        HudText title{displayTitle(track_->title), 28 * s, 24 * s, 2.2f * s, a, false, false, HUD_TITLE};
        const float tw = R_.hudWidth(title), room = w - 56.f * s - (layout::compact ? (mode_ == MODE_FREE && lib_.size() > 1 ? 86.f : 40.f) * layout::touchPx : 0.f); // (the pause button beside it, free play's next song)
        if (tw > room && tw > 0.f) title.scale *= std::max(0.35f, room / tw);
        hud.push_back(title);
        char info[128];
        std::snprintf(info, sizeof(info), "%.0f BPM   %s", fp.bpm, keyName(fp.key, fp.minor).c_str());
        hud.push_back({info, 28 * s, 50 * s, 1.5f * s, a * 0.7f, true, false, HUD_INFO});
    } else if (!introAtStart_) { // (the intro's black says it in a quieter word)
        hud.push_back({lib_.empty() ? "NO SONGS FOUND" : "LOADING THE FIRST SONG...", w * 0.5f, layout::areaH((float)h) * 0.5f - 60 * s,
                       3.f * s, 0.8f, false, true, HUD_DIALOG});
    }
    sceneNameTimer_ = std::max(0.f, sceneNameTimer_ - dt);
    const float foot = cornerFoot(h, s);
    if (track_ && !track_->analysis.segments.empty()) {
        const Segment& sg = track_->analysis.segments[track_->analysis.segmentAt(songTime_)];
        hud.push_back({segmentName(sg.kind), 28 * s, h - 80.f * s - foot, 1.3f * s, 0.42f, true, false, HUD_SECTION});
    }
    // The world and its variant ("VECTOR · MONARCH").
    const float sceneA = 0.26f + 0.3f * smoothstepf(0, 2, sceneNameTimer_);
    hud.push_back({R_.label(), 28 * s, h - 50.f * s - foot, 1.3f * s, sceneA, false, false, HUD_WORLD});

    // Score panel under the hold slot, labels above previews.
    vec2 hold = R_.project(layout::HOLD_LABEL), next = R_.project(layout::NEXT_LABEL);
    vec2 sc = R_.project(layout::SCORE_ANCHOR);
    hud.push_back({"HOLD", hold.x, hold.y, 1.6f * s, 0.62f, false, true, HUD_LABEL});
    hud.push_back({"NEXT", next.x, next.y, 1.6f * s, 0.62f, false, true, HUD_LABEL});
    float end = 166; // the foot of its last line (in s, from the anchor): here LEVEL's
    if (timedMode()) {
        // a timed mode's: the time, large, the lines (40 LINES: of how many), the record; GARBAGE has its level too
        const vec2 l = R_.project(vec3(layout::LEFT_COLUMN[0], 0.f, 0.f)), r = R_.project(vec3(layout::LEFT_COLUMN[2], 0.f, 0.f));
        const bool forty = freeRun_.mode == FREE_FORTY;
        const auto fit = [&](HudText t) { // (inside its column)
            t.scale *= std::min(1.f, 0.96f * std::fabs(r.x - l.x) / std::max(1.f, R_.hudWidth(t)));
            hud.push_back(t);
        };
        hud.push_back({"TIME", sc.x, sc.y - 2 * s, 1.6f * s, 0.62f, false, true, HUD_LABEL});
        fit({freemodes::clock(freeRun_.hundredths()), sc.x, sc.y + 20 * s, 3.9f * s, 0.95f, freeRun_.won, true, HUD_VALUE, true});
        hud.push_back({"LINES", sc.x, sc.y + 74 * s, 1.6f * s, 0.62f, false, true, HUD_LABEL});
        fit({forty ? std::to_string(std::min(game_.lines(), freemodes::FORTY)) + " / " + std::to_string(freemodes::FORTY) : std::to_string(game_.lines()), sc.x,
             sc.y + 94 * s, 2.8f * s, 0.9f, false, true, HUD_VALUE});
        float y = 136;
        if (!forty) {
            hud.push_back({"LEVEL", sc.x, sc.y + y * s, 1.6f * s, 0.62f, false, true, HUD_LABEL});
            hud.push_back({std::to_string(game_.level()) + (game_.level() >= Game::MAX_LEVEL ? " MAX" : ""), sc.x, sc.y + (y + 20) * s, 2.8f * s, 0.9f, false, true, HUD_VALUE});
            y += 58;
        }
        end = y - 18;
        if (const int64_t best = records_.best(freeRun_.mode, freeDiff_); best > 0) {
            hud.push_back({"BEST", sc.x, sc.y + y * s, 1.6f * s, 0.5f, false, true, HUD_LABEL});
            hud.push_back({freemodes::clock(best), sc.x, sc.y + (y + 19) * s, 2.f * s, 0.6f, false, true, HUD_VALUE});
            end = y + 37;
        }
    } else {
    hud.push_back({"SCORE", sc.x, sc.y - 2 * s, 1.6f * s, 0.62f, false, true, HUD_LABEL});
    hud.push_back({text::thousands(game_.score()), sc.x, sc.y + 18 * s, 2.8f * s, 0.9f, false, true, HUD_VALUE});
    hud.push_back({"LINES", sc.x, sc.y + 60 * s, 1.6f * s, 0.62f, false, true, HUD_LABEL});
    hud.push_back({std::to_string(game_.lines()), sc.x, sc.y + 80 * s, 2.8f * s, 0.9f, false, true, HUD_VALUE});
    const bool voyage = mode_ == MODE_CAMPAIGN && voyageRun_.active();
    if (voyage) {
        // the Voyage's level, of how many
        hud.push_back({"LEVEL", sc.x, sc.y + 122 * s, 1.6f * s, 0.62f, false, true, HUD_LABEL});
        hud.push_back({std::to_string(voyageRun_.level() + 1) + "/" + std::to_string(campaign_.levels()), sc.x, sc.y + 142 * s, 2.8f * s,
                       0.9f, false, true, HUD_VALUE});
    } else {
        hud.push_back({"LEVEL", sc.x, sc.y + 122 * s, 1.6f * s, 0.62f, false, true, HUD_LABEL});
        hud.push_back({std::to_string(game_.level()) + (game_.level() >= Game::MAX_LEVEL ? " MAX" : ""), sc.x, sc.y + 142 * s,
                       2.8f * s, 0.9f, false, true, HUD_VALUE});
    }
    // (the Voyage's: the best run on its difficulty)
    if (const int best = voyage ? (voyageRun_.best() > 0 ? std::max(voyageRun_.best(), game_.score()) : 0)
                       : menuEnabled_ && mode_ == MODE_FREE ? freeBest_[freeDiff_] : game_.best(); best > 0) {
        hud.push_back({"BEST", sc.x, sc.y + 184 * s, 1.6f * s, 0.5f, false, true, HUD_LABEL});
        hud.push_back({text::thousands(best), sc.x, sc.y + 204 * s, 2.f * s, 0.6f, false, true, HUD_VALUE});
        end = 222;
    }
    }
    // (where the column ends, for the plates behind it)
    const float unit = layout::project(vec3(0.f), w, h).y - layout::project(vec3(0.f, 1.f, 0.f), w, h).y;
    layout::SCORE_FOOT = approach(layout::SCORE_FOOT, layout::SCORE_ANCHOR.y - end * s / unit, 6.f, dt);
    if (game_.combo() > 0) {
        vec2 c = R_.project(layout::COMBO_ANCHOR);
        hud.push_back({"COMBO " + std::to_string(game_.combo()), c.x, c.y, 2.f * s, 0.8f, true, true, HUD_NOTICE});
    }

    // Persistent, discreet skip hint (top right) and feedback when skipping.
    if (lib_.size() > 1 && mode_ != MODE_CAMPAIGN && !viewer_ && layout::touchPx <= 0.f) { // (the touch pad has a button for it)
        const char* key = input_.active() == Input::Gamepad ? "BACK  NEXT SONG" : "N  NEXT SONG";
        hud.push_back({key, -28 * s, 24 * s, 1.4f * s, 0.3f, false, false, HUD_HINT});
    }
    skipToast_ = std::max(0.f, skipToast_ - dt);
    if (wantSkip_ || skipToast_ > 0)
        hud.push_back({wantSkip_ ? "NEXT SONG LOADING: " + displayTitle(lib_.loadingTitle()) : "NOW: " + (track_ ? displayTitle(track_->title) : std::string()), -28 * s, 44 * s, 1.4f * s,
                       wantSkip_ ? 0.8f : std::min(0.8f, skipToast_), true, false, HUD_HINT});

    // Seek feedback: song time and the section the song is in.
    seekToast_ = std::max(0.f, seekToast_ - dt);
    if (seekToast_ > 0 && track_) {
        const Analysis& an = track_->analysis;
        int sec = (int)songTime_;
        char buf[96];
        std::snprintf(buf, sizeof(buf), "%d:%02d  %s", sec / 60, sec % 60,
                      an.segments.empty() ? "" : segmentName(an.segments[an.segmentAt(songTime_)].kind));
        hud.push_back({buf, w * 0.5f, 24 * s, 2.f * s, std::min(1.f, seekToast_ * 2.f), true, true, HUD_NOTICE});
    }

    failedToast_ = std::max(0.f, failedToast_ - dt);
    if (failedToast_ > 0)
        hud.push_back({"COULD NOT LOAD " + asciiFold(failedTitle_) + ", TRYING ANOTHER SONG", -28 * s, 64 * s, 1.3f * s,
                       std::min(1.f, failedToast_), true, false, HUD_HINT});

    // Bonus gauge (a ring below the "next" previews): the key to press in its center once it's full.
    if (game_.bonusAllowed()) {
        const vec3 gc = Renderer::gaugeCenter();
        vec2 g = R_.project(gc), lbl = R_.project(gc - vec3(0, layout::GAUGE_R + 0.55f, 0));
        const bool pad = input_.active() == Input::Gamepad;
        if (game_.bonusReady()) {
            float br = 0.55f + 0.3f * (0.5f + 0.5f * std::sin(runTime_ * TAU * 0.4f));
            hud.push_back({layout::touchPx > 0.f ? "TAP" : pad ? "ZL ZR" : "V", g.x, g.y - 7 * s, (pad ? 1.3f : 1.8f) * s, br, true, true, HUD_KEY});
        }
        hud.push_back({game_.bonusActive() || game_.bonusReady() ? "SLOW" : "BONUS", lbl.x, lbl.y, 1.4f * s,
                       game_.bonusActive() ? 0.7f : game_.bonusReady() ? 0.62f : 0.5f, game_.bonusActive(), true, HUD_LABEL});
    }
    slowToast_ = std::max(0.f, slowToast_ - dt);
    if (slowToast_ > 0) {
        vec2 c = R_.project(vec3(0, 8.5f, 0));
        float a = std::min(1.f, slowToast_) * std::min(1.f, (2.f - slowToast_) * 4.f);
        hud.push_back({"SLOW MOTION", c.x, c.y, 3.f * s, 0.75f * a, true, true, HUD_TOAST});
    }
    quadToast_ = std::max(0.f, quadToast_ - dt);
    if (quadToast_ > 0) {
        vec2 c = R_.project(vec3(0, 6.5f, 0)); // between the slow-motion and level toasts
        float a = std::min(1.f, quadToast_ * 1.5f) * std::min(1.f, (2.4f - quadToast_) * 5.f);
        float grow = 1.f + 0.08f * smoothstepf(2.4f, 1.6f, quadToast_);
        hud.push_back({quadB2B_ ? std::string("BACK TO BACK ") + QUAD_NAME : std::string(QUAD_NAME), c.x, c.y, (quadB2B_ ? 3.4f : 4.2f) * grow * s, 0.9f * a,
                       true, true, HUD_TOAST});
        hud.push_back({"+" + text::thousands(quadPoints_), c.x, c.y + 44 * s, 2.2f * s, 0.75f * a, false, true, HUD_TOAST_SUB});
    }

    levelToast_ = std::max(0.f, levelToast_ - dt);
    if (levelToast_ > 0) {
        vec2 c = R_.project(vec3(0, 2.f, 0));
        float a = std::min(1.f, levelToast_) * std::min(1.f, (2.5f - levelToast_) * 4.f);
        hud.push_back({"LEVEL " + std::to_string(game_.level()), c.x, c.y, 3.2f * s, 0.8f * a, true, true, HUD_TOAST});
    }

        // Input device toast.
    if (input_.deviceChangedTimer() > 0 && layout::touchPx <= 0.f && opt_.shotPrefix.empty() && opt_.clipPath.empty()) { // not in offline renders
        std::string d = input_.active() == Input::Gamepad ? "GAMEPAD  " + upper(input_.gamepadName()) : "KEYBOARD";
        hud.push_back({d, -28 * s, 70.f * s, 1.5f * s, std::min(1.f, input_.deviceChangedTimer()), true, false, HUD_HINT});
    }

    // Test hook: REFALL_TEST_PAUSE=0..3 shows the pause menu (that choice lit) without pausing, e.g. in a review shot.
    const float mid = 0.5f * layout::areaH((float)h);
    static const int testPause = std::getenv("REFALL_TEST_PAUSE") ? std::atoi(std::getenv("REFALL_TEST_PAUSE")) : -1;
    if (testPause >= 0) pauseSel_ = std::min(testPause, (int)PAUSE_QUIT);
    const float z = std::max(s, 0.72f * layout::touchPx); // (the pause menu's size: larger on a phone, to be read and touched)
    pauseRows_.clear();
    if (paused_ || testPause >= 0) {
        const float step = std::max(44.f * z, 46.f * layout::touchPx);
        const float at = std::min(mid, layout::areaH((float)h) - 44.f * z - (PAUSE_ITEMS - 1) * step); // (higher on a phone held flat: its last row clear of the edge)
        hud.push_back({"PAUSED", w * 0.5f, at - 82 * z, 5.f * z, 0.95f, true, true, HUD_DIALOG});
        // the menu: the choice lit in the accent, the others dimmed
        const char* items[PAUSE_ITEMS] = {"CONTINUE", "RETRY", "OPTIONS", menuEnabled_ ? "MENU" : "QUIT"};
        for (int i = 0; i < PAUSE_ITEMS; i++) {
            const float y = at - 2.f * z + i * step;
            hud.push_back({items[i], w * 0.5f, y, 2.4f * z, pauseSel_ == i ? 1.f : 0.6f, pauseSel_ == i, true, HUD_DIALOG});
            pauseRows_.push_back({w * 0.5f, y + 12.f * z});
        }
    }
    // the viewer's overlay shows the song, its world and its section: the corners' lines go while it shows
    if (viewer_ && vv_ && vv_->visible())
        hud.erase(std::remove_if(hud.begin(), hud.end(), [](const HudText& t) {
            return t.role == HUD_TITLE || t.role == HUD_INFO || t.role == HUD_WORLD || t.role == HUD_SECTION; }), hud.end());
    return hud;
}

// --stream: the pipes tools/stream.py hands over, and a thread reading the phone's gamepad from stdin.
void App::startStream() {
#ifndef _WIN32
    auto fd = [](const char* name) { const char* v = std::getenv(name); return v ? std::atoi(v) : -1; };
    streamVideo_ = fd("REFALL_STREAM_VIDEO_FD");
    streamAudio_ = fd("REFALL_STREAM_AUDIO_FD");
    if (streamAudio_ >= 0) {
        // the sound never waits: a block the server is too late for is dropped
        fcntl(streamAudio_, F_SETFL, fcntl(streamAudio_, F_GETFL) | O_NONBLOCK);
        const int afd = streamAudio_;
        audio_.setTap([afd](const float* pcm, unsigned int frames) {
            int16_t buf[4096];
            for (unsigned int i = 0; i < frames * 2;) {
                const unsigned int n = std::min(frames * 2 - i, 4096u);
                for (unsigned int k = 0; k < n; k++) buf[k] = (int16_t)std::lround(std::clamp(pcm[i + k], -1.f, 1.f) * 32767.f);
                if (write(afd, buf, n * 2) < 0) return;
                i += n;
            }
        });
    }
    std::thread([this] {
        char line[256];
        while (std::fgets(line, sizeof(line), stdin)) {
            unsigned char b[15] = {};
            float a[6] = {0, 0, 0, 0, -1, -1};
            char bits[32] = {};
            if (std::sscanf(line, "pad %31s %f %f %f %f %f %f", bits, &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]) == 7) {
                for (int i = 0; i < 15 && bits[i]; i++) b[i] = bits[i] == '1';
                input_.setRemotePad(b, a);
            }
        }
        quit_ = true; // the server is gone
    }).detach();
    std::printf("[stream] %dx%d, video fd %d, audio fd %d\n", opt_.width, opt_.height, streamVideo_, streamAudio_);
#endif
}

// --stream: the frame (bottom row first) after an 8-byte header (width, height), then a wait for the next 60th of a second.
void App::streamFrame() {
#ifndef _WIN32
    int w, h;
    fbSize(w, h);
    streamPx_.resize(8 + (size_t)w * h * 3);
    const uint32_t head[2] = {(uint32_t)w, (uint32_t)h};
    std::memcpy(streamPx_.data(), head, 8);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, streamPx_.data() + 8);
    for (size_t off = 0; off < streamPx_.size();) {
        const ssize_t n = write(streamVideo_, streamPx_.data() + off, streamPx_.size() - off);
        if (n <= 0) { quit_ = true; streamVideo_ = -1; return; }
        off += (size_t)n;
    }
    const auto now = std::chrono::steady_clock::now();
    streamNext_ = std::max(streamNext_ + std::chrono::microseconds(16667), now - std::chrono::milliseconds(50));
    if (streamNext_ > now) std::this_thread::sleep_for(streamNext_ - now);
#endif
}

int App::run() {
    runSeed_ = opt_.seed ? opt_.seed
                         : (std::random_device{}() ^ (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count());
    R_.seedDropColors((unsigned)(runSeed_ ^ runSeed_ >> 32));
    const bool clipMode = !opt_.clipPath.empty();
    const bool shotMode = !opt_.shotPrefix.empty() || clipMode; // offline: fixed time step, no sound
    const bool reviewMode = !opt_.reviewPath.empty();
    offline_ = shotMode;
    viewer_ = opt_.viewer;
    if (viewer_) { // the computer always plays; a --shot runs on the song's simulated clock, silent
        opt_.autoplay = true;
        if (!opt_.viewShot.empty()) offline_ = opt_.mute = true;
    }

    // Offline renders (clips, shots, reviews) run headless on the GPU when they can (REFALL_HEADLESS=0: a window)
    if (testPlay()) { offline_ = true; opt_.mute = true; }
    const bool wantHeadless = (testPlay() || shotMode || reviewMode || !opt_.transitionShots.empty() || !opt_.analysisPath.empty() || !opt_.menuShot.empty() || !opt_.menuClip.empty() || !opt_.viewShot.empty()) && !opt_.fullscreen &&
                              !(std::getenv("REFALL_HEADLESS") && std::strcmp(std::getenv("REFALL_HEADLESS"), "0") == 0);
    // (and REFALL_DEBUG_FALL with --hidden: real play, in real time, headless)
    const bool debugFallHeadless = opt_.hidden && std::getenv("REFALL_DEBUG_FALL");
    const bool streamHeadless = (opt_.stream || debugFallHeadless) && !opt_.fullscreen;
    if ((wantHeadless || streamHeadless) && headless::init(opt_.width, opt_.height)) {
        headless_ = true;
        headW_ = opt_.width; headH_ = opt_.height;
        if (!gladLoadGL((GLADloadfunc)headless::proc)) { std::fprintf(stderr, "could not load OpenGL functions\n"); return 1; }
#ifndef REFALL_WEB
        gpuprofile::install();
#endif
    } else {
    if (wantHeadless) std::fprintf(stderr, "[gl] no headless GPU context, using a window\n");
    // on the discrete GPU when there are two; if that fails, again on the default one
    // (OPTIONS > GRAPHICS > GPU, kept with the first save slot's menu place: read before the game's files are)
    int gpuSetting = 0;
    {
        Menu::Place gp;
        const fs::path base = opt_.progressPath.empty() ? Progress::defaultPath() : opt_.progressPath;
        if (Menu::loadPlace((base.parent_path() / "menu-state.tsv").string(), gp)) gpuSetting = gp.graphics.gpu;
    }
    bool discrete = preferDiscreteGpu(gpuSetting);
    // (GLFW's own reason when it fails: no display, a missing library...)
    glfwSetErrorCallback([](int code, const char* what) {
#ifdef REFALL_WEB
        if (code == 0) return; // (the web port's notes on the desktop hints it ignores)
#endif
        std::fprintf(stderr, "[glfw] error %d: %s\n", code, what);
    });
    for (;;) {
        if (!glfwInit()) {
            if (discrete) { undoDiscreteGpu(); discrete = false; continue; }
            std::fprintf(stderr, "glfwInit failed\n");
            return 1;
        }
#ifndef REFALL_WEB // (the web build: WebGL 2)
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif
        if (opt_.hidden) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        if (shotMode) glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        GLFWmonitor* mon = opt_.fullscreen ? glfwGetPrimaryMonitor() : nullptr;
        int ww = opt_.width, wh = opt_.height;
        if (mon) { const GLFWvidmode* vm = glfwGetVideoMode(mon); ww = vm->width; wh = vm->height; }
        // the desktop's name for the window (the taskbar / Alt+Tab match it to an installed refall.desktop)
#ifdef GLFW_WAYLAND_APP_ID
        glfwWindowHintString(GLFW_WAYLAND_APP_ID, "refall");
#endif
#ifdef GLFW_X11_CLASS_NAME
        glfwWindowHintString(GLFW_X11_CLASS_NAME, "refall");
        glfwWindowHintString(GLFW_X11_INSTANCE_NAME, "refall");
#endif
        win_ = glfwCreateWindow(ww, wh, (opt_.viewer ? std::string(GAME_TITLE) + " voyage viewer" : std::string(GAME_TITLE)).c_str(), mon, nullptr);
        if (win_) break;
        input_.stop();
        glfwTerminate();
        if (discrete) { undoDiscreteGpu(); discrete = false; continue; }
        std::fprintf(stderr, "could not create an OpenGL 3.3 window\n");
        return 1;
    }
    Input::loadMappings();
#if !defined(REFALL_WEB) && !defined(REFALL_XBOX)
    { // the window's icon: the REFALL logo (where the platform takes one; Wayland uses the desktop file's)
        std::vector<GLFWimage> icons;
        for (const IconImage& ic : ICON_IMAGES) icons.push_back({ic.size, ic.size, const_cast<unsigned char*>(ic.rgba)});
#ifdef GLFW_PLATFORM_WAYLAND
        if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
#endif
            glfwSetWindowIcon(win_, (int)icons.size(), icons.data());
    }
#endif
    glfwMakeContextCurrent(win_);
    glfwSwapInterval(shotMode || opt_.hidden ? 0 : 1);
#ifndef REFALL_WEB
    glfwSetWindowRefreshCallback(win_, [](GLFWwindow*) { g_refresh = true; }); // (a held frame is drawn again)
#endif
    if (!gladLoadGL(glfwGetProcAddress)) { std::fprintf(stderr, "could not load OpenGL functions\n"); return 1; }
#ifndef REFALL_WEB
    gpuprofile::install();
#endif
#ifdef REFALL_WEB
    web::setupContext(win_);
#endif
    }
    glGetError();
    std::printf("[gl] %s · %s\n", (const char*)glGetString(GL_VENDOR), (const char*)glGetString(GL_RENDERER));
#ifdef REFALL_WEB
    // ?gfx=aa,shadows,effects,resolution in the page's address (testing): REFALL_GFX
    if (const std::string g = web::gfxParam(); !g.empty()) setenv("REFALL_GFX", g.c_str(), 1);
    gfx::setGpuName(web::gpuName()); // (the browser's own GPU, not its masked "WebKit WebGL")
#else
    gfx::setGpuName((const char*)glGetString(GL_RENDERER));
#endif
    // The voyage viewer's world snapshots are made on a worker thread with its own context (an instance's init can
    // take seconds): a hidden window's context, or a second EGL context when headless.
#ifndef REFALL_WEB
    if (opt_.viewer) {
#else
    if (false) {
#endif
        if (headless_) {
            if (void* wc = headless::createWorkerContext())
                WorldPool::setWorkerContext([wc] { return headless::makeWorkerCurrent(wc); }, [] { headless::makeWorkerCurrent(nullptr); });
        } else {
            glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
            if (GLFWwindow* ww = glfwCreateWindow(16, 16, "", nullptr, nullptr))
                WorldPool::setWorkerContext([ww] { glfwMakeContextCurrent(ww); return true; }, [] { glfwMakeContextCurrent(nullptr); });
            glfwMakeContextCurrent(win_);
        }
    }

    campaign_.load(opt_.campaignPath);
    slots_.init(opt_.progressPath, campaign_);
    menu_.setSlots(&slots_);
    records_.load(slots_.recordsPath(slots_.active()));
    menu_.setRecords(&records_);
    progress_.load(slots_.progressPath(slots_.active()), &campaign_);
#ifdef REFALL_WEB
    const bool ownSongs = true, given = false;
#else
    const bool ownSongs = !canDownloadSongs(), given = !opt_.menuEnabled; // (given: songs on the command line)
#endif
    // (the web, whose site has the campaign's songs alone, and the Xbox, that can't download any: those for free play too, no
    // playlist to choose nor add, no voyages of the player's own)
    if (ownSongs && !given) {
        opt_.paths.clear();
        for (int l = 0; l < campaign_.levels(); l++) opt_.paths.push_back(campaign_.level(l).entry());
    }
#ifndef REFALL_WEB
    if (!ownSongs) {
        voyages_.load(VoyageStore::defaultDir(opt_.progressPath));
        {
            std::vector<std::string> dirs;
            for (int i = 0; i < SaveSlots::COUNT; i++) dirs.push_back(slots_.voyagesDir(i));
            voyages_.setProgressDirs(dirs, slots_.active());
        }
        voyages_.setMain(campaign_, slots_.progressPath(slots_.active()));
        if (opt_.campaignPath.empty()) voyages_.climb();
        menu_.setVoyages(&voyages_, [this](const std::string& id) { return openVoyage(id); });
        playlists_.load(opt_.playlistsPath);
        menu_.setPlaylists(&playlists_);
    }
#endif
    menu_.setFreeDifficulty(opt_.difficultyGiven ? opt_.difficulty : DIFF_NORMAL);
    menu_.setFreeLevel(opt_.level);
    if (opt_.modeGiven) menu_.setFreeMode(opt_.mode);
    if (opt_.mode == FREE_NONSTOP) worldsOn_ = menu_.worldsOn(); // (one)
    if (!opt_.worlds.empty()) { // (--worlds)
        std::vector<char> on((size_t)worlds::count(), 0);
        for (size_t a = 0; a < opt_.worlds.size();) {
            const size_t b = std::min(opt_.worlds.find(',', a), opt_.worlds.size());
            if (const int u = worlds::find(opt_.worlds.substr(a, b - a)); u >= 0) on[(size_t)u] = 1;
            else std::fprintf(stderr, "[app] unknown world '%s'\n", opt_.worlds.substr(a, b - a).c_str());
            a = b + 1;
        }
        if (std::count(on.begin(), on.end(), 1) > 0) menu_.setWorldsOn(on);
        worldsOn_ = menu_.worldsOn();
    }
    menu_.setCampaignDifficulty(opt_.difficultyGiven ? opt_.difficulty : DIFF_NORMAL);
    if (!opt_.menuShot.empty() || !opt_.menuClip.empty()) return runMenuShot();
    menuEnabled_ = opt_.menuEnabled;
    mode_ = opt_.menu ? MODE_MENU : MODE_FREE;
    speedMul_ = opt_.speedMul;
    freeDiff_ = opt_.difficulty;
    game_.setRunDifficulty(opt_.difficulty);
    game_.setStartLevel(opt_.level);
    lastLevel_ = game_.level();

    int fbw, fbh;
    fbSize(fbw, fbh);
    if (!R_.init(fbw, fbh)) std::fprintf(stderr, "[gl] warning: renderer init reported a GL error\n");
#ifndef REFALL_WEB
    if (paced()) {
        framePace_.start();
        worldPace_.measure(fbw, fbh);
    }
#endif
    if (win_) input_.init(win_);
    input_.setCheatSkip(opt_.cheatSkip);
    // the player's gamepad remaps, next to the progress (slot 1's: the same on every slot)
    input_.setMappingFile((fs::path(slots_.globalPlacePath()).parent_path() / "gamepad-mapping.tsv").string());
    menu_.setInput(&input_);

    if (opt_.stream) startStream();
    if (!opt_.runClip.empty()) { runClip_.open(opt_.runClip); audio_.setMuted(false); } // (its sound is mixed for the clip, no device)
    else if (!audio_.init(opt_.stream)) std::fprintf(stderr, "[audio] continuing without sound\n");
    audio_.setMuted((opt_.mute || shotMode) && !runClip_.on());
    lib_.setSampleRate(audio_.sampleRate());
    lib_.setShuffle(opt_.shuffle);
    menu_.init(&campaign_, &progress_);
    if (Menu::Place pl; opt_.keptOptions && Menu::loadPlace(slots_.globalPlacePath(), pl)) { // (before any world is made: it asks for GRAPHICS)
        menu_.restoreOptions(pl);
        gfx::set(menu_.graphics());
    }
    // Test hook: REFALL_TEST_RATE=0 (60), 1 (120), 2 (unlocked): OPTIONS > GRAPHICS > FRAME RATE set so (the Xbox)
    if (const char* r = std::getenv("REFALL_TEST_RATE")) menu_.setFrameRate(std::atoi(r));
    if (mode_ != MODE_MENU && opt_.stage.empty() && !viewer_ && !opt_.menuEnabled) { // the menu's sessions (and --stage, the viewer) scan their own songs
        lib_.scan(opt_.paths);
        std::printf("[app] %zu songs found\n", lib_.size());
        lib_.prefetch(runSeed_);
    }

    game_.reset(runSeed_);
    startMode(opt_.mode);
    blank_.makeBlank();
    breaks_ = !std::getenv("REFALL_NO_BREAK") && (!shotMode || clipMode) && !viewer_; // (the viewer goes straight from song to song)
    introAtStart_ = breaks_ && (!shotMode || std::getenv("REFALL_INTRO_TEST"));
    // A world while the first song loads (the forced one, else one picked from the run seed); the first song
    // keeps it.
    if (!opt_.world.empty()) {
        forcedWorld_ = worlds::parse(opt_.world, &forcedVariant_);
    }
    if (viewer_ && !viewerStart()) return 1;
    look_ = makeSongLook(nullptr, runSeed_);
    if (mode_ != MODE_MENU) { // (on the menu, the first session makes its world: the menu's first frame comes at once)
        int variant = -1;
        const int u = songWorld(&variant); // (apart: a call's arguments are worked out in any order, and the variant was read before it was drawn)
        changeWorld(u, variant, transitions::NEW_SCENE, true);
    }

    if (mode_ == MODE_FREE) makeWord(); // (songs on the command line)
    if (!opt_.stage.empty()) { // --zone Z[:K], --voyage-level N: a run straight away
        Menu::Choice c;
        c.kind = Menu::Choice::PLAY_CAMPAIGN;
        c.difficulty = opt_.difficultyGiven ? opt_.difficulty : DIFF_NORMAL;
        int zone = 1, place = 1;
        if (opt_.stage[0] == 'L') c.level = std::atoi(opt_.stage.c_str() + 1) - 1; // (--voyage-level)
        else {
            std::sscanf(opt_.stage.c_str(), "%d:%d", &zone, &place);
            const bool there = zone >= 1 && zone <= campaign_.size() && place >= 1 && place <= campaign_.zoneSize(zone - 1);
            c.level = there ? campaign_.levelAt(zone - 1, place - 1) : -1;
        }
        if (c.level < 0 || c.level >= campaign_.levels()) {
            std::fprintf(stderr, "[campaign] no such level: %s\n", opt_.stage.c_str() + (opt_.stage[0] == 'L'));
            return 1;
        }
        beginSession(c);
    } else if (opt_.menuEnabled && !opt_.menu) { // --free (or songs given) with --mode: such a run straight away
        Menu::Choice c;
        c.kind = Menu::Choice::PLAY_FREE;
        c.mode = opt_.mode;
        c.difficulty = opt_.difficulty;
        c.freeLevel = opt_.level;
        c.worlds = worldsOn_;
        beginSession(c);
    }
    if (mode_ == MODE_MENU) menu_.open(Menu::TITLE);
    if (menuEnabled_) { // back where the menu was last time (the command line's difficulty wins)
        placePath_ = slots_.placePath(slots_.active());
        Menu::Place pl;
        // the game's first launch (no place kept), or REFALL_MENU_INTRO=1: the title's opening
        const bool known = loadPlace(pl);
        if ((!known && mode_ == MODE_MENU) || std::getenv("REFALL_MENU_INTRO")) menu_.startIntro();
        if (known) {
            if (!pl.voyage.empty()) menu_.selectVoyage(pl.voyage); // (unless it was deleted since)
            if (opt_.levelGiven) pl.freeLevel = -1; // (--level wins)
            if (opt_.modeGiven) pl.freeMode = -1;   // (--mode, --worlds too)
            if (const Menu::Place now = menu_.place(); !opt_.worlds.empty()) { // (the mode it opens on alone)
                const int to = pl.freeMode >= 0 && pl.freeMode < FREE_MODE_COUNT ? pl.freeMode : now.freeMode;
                pl.worldsOff[(size_t)to] = now.worldsOff[(size_t)now.freeMode];
            }
            menu_.restore(pl, !opt_.difficultyGiven);
        }
        savedPlace_ = lastPlace_ = menu_.place();
    }
    if (menuEnabled_ && opt_.menuMusic && menu_.music()) startMenuMusic();

    loop_.clipMode = clipMode;
    loop_.shotMode = shotMode;
    loop_.reviewMode = reviewMode;
    loop_.fixedStep = headless_ && !opt_.stream && !(opt_.hidden && std::getenv("REFALL_DEBUG_FALL"));
    loop_.last = loop_.fixedStep ? 0.0 : clock();
#ifdef REFALL_WEB
    // the browser calls the frames (the page's main thread never waits): run() returns, the game goes on
    web::runFrames([this] {
        if (frame()) return true;
        finish();
        return false;
    });
    return 0;
#endif
    while (frame()) {}
    return finish();
}

// One frame of the game's loop (false: the loop is over). On the desktop run() calls it again and again, its swap()
// waiting for the screen; on the web the browser calls it at each of its frames (web::runFrames).
bool App::frame() {
    const bool clipMode = loop_.clipMode, shotMode = loop_.shotMode, reviewMode = loop_.reviewMode, fixedStep = loop_.fixedStep;
    double& last = loop_.last;
    float& fade = loop_.fade;
    int& shotsTaken = loop_.shotsTaken;
    float& shotSettle = loop_.shotSettle;
    FILE*& clipPipe = loop_.clipPipe;
    std::vector<unsigned char>& clipPx = loop_.clipPx;
    int fbw = 0, fbh = 0;
    if ((win_ && glfwWindowShouldClose(win_)) || quit_) return false;
    {
        double now = fixedStep ? last + 1.0 / 60.0 : clock();
        const auto frameStart = std::chrono::steady_clock::now();
        float dt = shotMode ? 1.f / 60.f : (float)std::min(0.1, now - last);
        last = now;
        // (a tested run's clock waits for its first song, whatever its loading takes: the same game each time)
        const bool loadingTest = testPlay() && mode_ != MODE_MENU && !track_ && runTime_ > 0.0;
        if (!loadingTest) runTime_ += dt;
        runPendingWorld();
        if (win_) {
            input_.poll();
#ifndef REFALL_XBOX // (no mouse)
            hideIdleCursor(dt);
#endif
        }
        // (the touch pad, that the page gives as a gamepad, keeps the usual handling)
        input_.setHandling(menu_.handling());
        // Test hook: REFALL_TEST_LCD=N plays with that pause after a line, ms (clips and shots don't read the kept options).
        static const int testLcd = std::getenv("REFALL_TEST_LCD") ? std::atoi(std::getenv("REFALL_TEST_LCD")) : -1;
        game_.setClearDelay(testLcd >= 0 ? testLcd : menu_.handling().lcd);
        input_.setFall(menuUp() ? Menu::TRY_FALL : fall_);
        if (!shotMode && (win_ || opt_.stream)) input_.update(dt); // offline renders ignore the keyboard and gamepads: they must be reproducible
#ifdef REFALL_WEB
        touchFrame();
#endif
        const bool still = win_ && !shotMode && !testPlay() && !viewer_ && !menuUp() && paused_ &&
                           !input_.changed() && cursorIdle_ > 0 && !g_refresh;
        g_refresh = false;
#ifdef REFALL_WEB
        { // (a canvas resized is wiped: the page turned, its bars gone, the resolution adapted: drawn again)
            static int heldW = 0, heldH = 0;
            int cw = 0, ch = 0;
            fbSize(cw, ch);
            if (cw != heldW || ch != heldH) stillT_ = 0;
            heldW = cw;
            heldH = ch;
        }
#endif
        stillT_ = still ? stillT_ + dt : 0;
        held_ = stillT_ > 2.5f; // (the world's dimming settled)
        {
            // Test hook: REFALL_FX (see playFx) played at REFALL_FX_AT seconds of the run (in play: test runs, or the web
            // page's ?env=), marked in REFALL_FRAME_LOG
            static const char* fxEnv = std::getenv("REFALL_FX");
            static const double fxAt = std::getenv("REFALL_FX_AT") ? std::atof(std::getenv("REFALL_FX_AT")) : 6.0;
#ifndef REFALL_WEB
            gpuprofile::setTime(runTime_);
#endif
            // Test hook: REFALL_TEST_SONG_FROM=S: each song jumps to S seconds as soon as it is played (its drop, at once);
            // S < 0: to that long before its end
            static const double from = std::getenv("REFALL_TEST_SONG_FROM") ? std::atof(std::getenv("REFALL_TEST_SONG_FROM")) : 0.0;
            static int fromSong = -1;
            const double to = !track_ ? 0.0 : from < 0 ? track_->duration() + from : std::min(from, track_->duration() - 5.0);
            if (from != 0 && track_ && mode_ != MODE_MENU && fromSong != songSerial_ && songTime_ > 1.0 && songTime_ < to && break_ == BREAK_OFF) {
                fromSong = songSerial_;
                seekSong(to);
            }
            if (fxEnv && !loop_.shotMode && mode_ != MODE_MENU && runTime_ - dt < fxAt && runTime_ >= fxAt) {
                playFx(fxEnv, std::atoi(std::strchr(fxEnv, ':') ? std::strchr(fxEnv, ':') + 1 : "0"));
                std::printf("[test] %.2f s: %s\n", runTime_, fxEnv);
#ifndef REFALL_WEB
                gpuprofile::mark(fxEnv);
#endif
            }
        }
        if (testPlay()) {
            static const auto keys = testList("REFALL_TEST_KEYS"), shots = testList("REFALL_TEST_SHOTS");
            static const double quitAt = std::getenv("REFALL_TEST_QUIT") ? std::atof(std::getenv("REFALL_TEST_QUIT")) : 1e9;
            input_.testFrame();
            testHolds(keys, runTime_, dt, input_);
            std::this_thread::sleep_for(std::chrono::milliseconds(1)); // background loads keep up with the simulated clock
            static const std::pair<const char*, Action> NAMES[] = {{"up", A_UI_UP}, {"down", A_UI_DOWN}, {"left", A_UI_LEFT},
                {"right", A_UI_RIGHT}, {"ok", A_UI_OK}, {"back", A_UI_BACK}, {"alt", A_UI_ALT}, {"pause", A_PAUSE}, {"quit", A_QUIT},
                {"skip", A_CHEAT_SKIP}, {"scene", A_NEW_SCENE}, {"song", A_NEXT_SONG}, {"prev", A_UI_PREV}, {"next", A_UI_NEXT}, {"last", A_UI_LAST}, {"all", A_UI_ALL}, {"beat", A_UI_BEAT}, {"del", A_UI_DELETE}, {"cw", A_CW}, {"hard", A_HARD}, {"hold", A_HOLD}};
            for (auto& [t, k] : keys)
                if (runTime_ - dt < t && runTime_ >= t)
                    for (auto& [n, a] : NAMES)
                        if (k == n) { input_.testPress(a); std::printf("[test] %.2f s: %s\n", runTime_, n); }
            for (auto& [t, f] : shots)
                if (runTime_ - dt < t && runTime_ >= t) testShot_ = f;
            if (runTime_ >= quitAt) quit_ = true;
        }

        updateMenuMusic();
#ifdef REFALL_XBOX
        followRate();
#endif
        // OPTIONS > GRAPHICS: the worlds ask for it as they make their buffers (on the web the GPU's choice is
        // kept for the page's next start)
        static bool gfxSet = false;
        static gfx::Settings gfxLast;
        if (!gfxSet || !(gfxLast == menu_.graphics())) {
            gfxSet = true;
            gfxLast = menu_.graphics();
            gfx::set(gfxLast);
#ifdef REFALL_WEB
            web::setGpuPreference(menu_.graphics().gpu);
#endif
        }
#ifdef REFALL_WEB
        web::persist(runTime_);
        web::showStats(menu_.stats());
        // (each world its own resolution; the 3D ones' scenes alone, the pieces and the HUD kept sharp)
        web::adaptResolution(menuUp() ? -1 : R_.world(), !menuUp() && R_.scalableScene(),
                             !menuUp() && R_.splittableScene(), songSerial_);
        layout::renderShare = web::pageShare();
        R_.setSceneScale(web::sceneScale());
        R_.setSceneSplit(web::sceneSplit());
#else
        if (!menuUp() && paced()) {
            static const bool held = std::getenv("REFALL_WORLD_SCALE") || std::getenv("REFALL_SHARE");
            if (!held && gfx::resolution() <= 0.f && R_.world() >= 0) {
                worldPace_.update(runTime_, worlds::entry(R_.world()).name, R_.changing() || R_.twice() || pendingWorld_.index >= 0, framePace_);
                R_.setShare(worldPace_.whole);
                R_.setSceneScale(worldPace_.scene);
            } else if (gfx::resolution() > 0.f) R_.setSceneScale(gfx::resolution()); // (OPTIONS > GRAPHICS > RESOLUTION)
        }
        static const int sceneSplit = std::getenv("REFALL_SPLIT") ? std::atoi(std::getenv("REFALL_SPLIT")) : 1;
        R_.setSceneSplit(sceneSplit);
        scenesplit::setTimers(!std::getenv("REFALL_GPU_PROFILE") && !std::getenv("REFALL_GPUTIME"), nullptr);
#endif

        // ---- The menus (its OPTIONS over a game paused too).
        if (menuUp()) {
            if (input_.pressed(A_FULLSCREEN) && !menu_.editing()) toggleFullscreen();
            // --cheat-skip: S on a level clears it and the others of its four as a run would (then the debrief), with no score
            if (opt_.cheatSkip && !pauseOptions_ && input_.pressed(A_CHEAT_SKIP) && menu_.screen() == Menu::CAMPAIGN && !menu_.editing()) {
                const int zone = campaign_.zoneOf(std::min(menu_.level(), campaign_.levels() - 1)), diff = menu_.place().voyageDiff;
                run_ = Run{};
                const int first = campaign_.levelAt(zone);
                voyageRun_.start(&campaign_, &progress_, first, diff);
                for (int k = 0; k < campaign_.zoneSize(zone); k++) {
                    voyageRun_.levelStarted(first + k, 0, 0);
                    voyageRun_.levelSurvived(0, 0);
                }
                std::printf("[cheat] levels %d-%d cleared\n", first + 1, first + campaign_.zoneSize(zone));
                campaignEnd(voyageRun_.complete() ? RUN_COMPLETE : RUN_LEFT, 0, 0);
                swap();
                return true;
            }
            const bool remapped = remapKeys(); // (a remap takes the keys)
            if (input_.remapDone()) menu_.note(Menu::GAMEPAD, "GAMEPAD REMAPPED");
            if (runClip_.on() && (clipTail_ += dt) > 6.f) quit_ = true; // (the end screen seen)
            const Menu::Choice c = remapped ? Menu::Choice{} : menu_.update(input_, dt);
            if (menu_.takeCut()) input_.cutShift();
            playMenuSounds(runTime_);
            const bool plays = c.kind == Menu::Choice::PLAY_FREE || c.kind == Menu::Choice::PLAY_CAMPAIGN;
            // an option's choice before this frame is drawn (its "done" shows at once, the rows not seen again)
            if (!plays && c.kind != Menu::Choice::NONE && c.kind != Menu::Choice::QUIT) applyOption(c);
            fbSize(fbw, fbh);
            // (a choice leaves the menu at once: its screen may already have moved on, e.g. RETRY back on the Voyage's,
            // so this last frame is black, as the leaving screen faded to, rather than a flash of the menu)
            if (plays) {
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glViewport(0, 0, fbw, fbh);
                glClearColor(0.f, 0.f, 0.f, 1.f);
                glClear(GL_COLOR_BUFFER_BIT);
            } else if (fbw > 0 && fbh > 0 && !held_) menu_.render(fbw, fbh);
            static bool firstFrame = true;
            if (firstFrame) {
                firstFrame = false;
                std::printf("[menu] first frame %.0f ms after the start\n",
                            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - g_startTime).count());
            }
            if (!testShot_.empty()) { menu_.screenshot(testShot_, fbw, fbh); std::printf("[test] shot %s\n", testShot_.c_str()); testShot_.clear(); }
            swap();
            keepPlace(c.kind != Menu::Choice::NONE);
            if (c.kind == Menu::Choice::QUIT) {
#ifndef REFALL_WEB // (a page isn't quit)
                quit_ = true;
#endif
            } else if (plays) beginSession(c);
            if (menu_.leftOptions()) {
                pauseOptions_ = false; // (back to the pause)
                if (!(menu_.graphics() == optionsGfx_)) refit_ = true;
            }
            return true;
        }

        // ---- Songs.
        if (!nextTrack_) {
            bool wasLoading = lib_.loading();
            std::string tried = lib_.loadingTitle();
            nextTrack_ = lib_.takeReady();
            if (nextTrack_) std::printf("[app] next song ready: %s\n", nextTrack_->title.c_str());
            // A failed load (e.g. an unavailable video) just moves on to another song.
            if (!nextTrack_ && wasLoading && !lib_.loading()) {
                std::printf("[app] could not load %s%s\n", tried.c_str(), mode_ == MODE_CAMPAIGN ? "" : ", trying another song");
                if (mode_ == MODE_CAMPAIGN && track_) { // the run needs its songs in order: it ends with the level being played
                    run_.failed = tried;
                } else {
                    failedTitle_ = tried;
                    failedToast_ = 4.f;
                }
                if (mode_ == MODE_CAMPAIGN && !track_) {
                    toMenu(Menu::CAMPAIGN, "NO SONG", "COULD NOT LOAD " + asciiFold(tried), true);
                    swap();
                    return true;
                }
            }
            if (!nextTrack_ && !lib_.loading() && !lib_.empty() && run_.failed.empty()) lib_.prefetch(runSeed_ + (uint64_t)(runTime_ * 1000));
        }
        if (!track_ && nextTrack_) {
            // The first song comes in like every next one: its title card on the black, then its world, then the game.
            if (introAtStart_) {
                break_ = BREAK_IN;
                breakT_ = 0;
            }
            startTrack(std::move(nextTrack_));
        }
        if (breaks_ && track_) {
            // The break: the outro starts before the song's end (or at once for "next song"), the next song on its black.
            const double left = track_->duration() - songTime_;
            const bool lost = ((mode_ == MODE_CAMPAIGN || menuEnabled_) && game_.over()) || (mode_ == MODE_FREE && freeRun_.won); // (its debrief is on its way)
            // (a lock that clears lines: once the rows above have fallen, so that the next song never opens on them falling)
            const bool rest = game_.settled();
            const bool outroDue = (left <= outLead() + OUT_EARLY && landed_ && rest) || (left <= outLead() - OUT_LATE && rest) ||
                                  left <= outLead() - OUT_LATE - OUT_SETTLE;
            if (rest) landed_ = false;
            if (break_ == BREAK_OFF && nonstop()) { // the next song comes in over this one's last second, the game going on
                if (!lost && nextTrack_ && !game_.over() && (wantSkip_ || left <= CHAIN_S || songFinished())) {
                    wantSkip_ = false;
                    skipToast_ = 0;
                    chained_ = true;
                    startTrack(std::move(nextTrack_));
                    chained_ = false;
                    std::printf("[app] nonstop: the next song, in the same world\n");
                }
            } else if (break_ == BREAK_OFF && !lost && ((wantSkip_ && nextTrack_) || outroDue || songFinished())) {
                if (mode_ == MODE_CAMPAIGN && !wantSkip_) campaignSongSurvived();
                break_ = BREAK_OUT;
                breakT_ = 0;
                breakSkip_ = wantSkip_ || songFinished();
                if (breakSkip_) audio_.fadeOut(SKIP_BLACK); // (the song goes with the picture)
                startWord();
                wantSkip_ = false;
                skipToast_ = 0;
                std::printf("[app] break: outro at %.2f s\n", songTime_);
            }
            const bool outroDone = word_.on() ? word_.done(breakT_) && (songOver() || word_.skipped()) : breakSkip_ ? breakT_ >= SKIP_END : songOver() && breakT_ >= OUT_HIDE + 1.f;
            const bool runs = break_ == BREAK_OUT && mode_ == MODE_CAMPAIGN;
            if (runs && outroDone && voyageRun_.complete()) {
                campaignEnd(RUN_COMPLETE, game_.score(), game_.lines());
                swap();
                return true;
            }
            if (runs && outroDone && !nextTrack_ && !run_.failed.empty()) {
                campaignEnd(RUN_NO_SONG, game_.score(), game_.lines());
                swap();
                return true;
            }
            if (break_ == BREAK_OUT && outroDone && nextTrack_) {
                break_ = BREAK_IN;
                breakT_ = 0;
                startTrack(std::move(nextTrack_));
                std::printf("[app] break: intro\n");
            } else if (break_ == BREAK_IN && wantSkip_ && !viewer_) {
                // "next song" again on the title's black: straight to the one after (not once its world comes up: it
                // would wait, start the song and cut it at once)
                if (breakT_ >= IN_SHRINK) wantSkip_ = false;
                else if (nextTrack_) {
                    wantSkip_ = false;
                    breakT_ = 0;
                    startTrack(std::move(nextTrack_));
                    std::printf("[app] break: intro (skipped again)\n");
                }
            }
        } else if (mode_ == MODE_CAMPAIGN && track_ && songFinished() && !game_.over()) { // no breaks (REFALL_NO_BREAK)
            campaignSongSurvived();
            if (voyageRun_.complete()) { campaignEnd(RUN_COMPLETE, game_.score(), game_.lines()); swap(); return true; }
            if (!nextTrack_ && !run_.failed.empty()) { campaignEnd(RUN_NO_SONG, game_.score(), game_.lines()); swap(); return true; }
            if (nextTrack_) startTrack(std::move(nextTrack_));
        } else if (track_ && nextTrack_ && (songFinished() || wantSkip_)) {
            wantSkip_ = false;
            skipToast_ = 0;
            startTrack(std::move(nextTrack_));
        }
        if (clipMode && track_) {
            if (clipStart_ < 0) {
                const double drop = opt_.clipBreak ? track_->duration() - 9.0 : opt_.clipAt >= 0.f ? (double)opt_.clipAt : firstDropTime();
                clipStart_ = std::max(0.0, drop - opt_.clipBefore);
                simSongTime_ = std::max(0.0, clipStart_ - warmup()); // warm-up: the board fills, the scene settles
                // Test hook: REFALL_CLIP_FROM_START=1 plays the game from the song's start, unseen until the warm-up, so
                // that every clip of one song (same seed, same hooks) shows the same game at the same moment: a
                // continuous game across the cuts of a trailer (tools/demo.py)
                if (std::getenv("REFALL_CLIP_FROM_START")) simSongTime_ = 0.0;
                // Test hook: REFALL_CLIP_FILL=1 starts the warm-up on a played-in stack (the review shots' filled board),
                // for clips early in a song, where the warm-up is too short to fill it (tools/demo.py).
                if (std::getenv("REFALL_CLIP_FILL") && std::getenv("REFALL_CLIP_FILL")[0] == '1') game_.debugFillBoard(runSeed_);
                std::printf("[clip] moment at %.1f s: recording %.1f s .. %.1f s\n", drop, clipStart_,
                            clipStart_ + opt_.clipBefore + opt_.clipAfter);
            }
            // (--clip-break: the song after the break is held through its title card as in play, and is no pre-roll)
            static const int first = songSerial_;
            const bool after = songSerial_ != first;
            if (!after || !songHeld_) simSongTime_ += dt; // real song time: the recorded audio is cut from the same span
            songTime_ = simSongTime_;
            preroll_ = !after && simSongTime_ < clipStart_ - warmup();
            // Test hook: REFALL_TEST_BONUS=1 also starts the slow-motion bonus REFALL_TEST_BONUS_AT s into a clip (default 3)
            static const char* tbc = std::getenv("REFALL_TEST_BONUS");
            static const double tbAt = std::getenv("REFALL_TEST_BONUS_AT") ? std::atof(std::getenv("REFALL_TEST_BONUS_AT")) : 3.0;
            static bool tbDone = false;
            if (tbc && tbc[0] == '1' && !tbDone && simSongTime_ >= clipStart_ + tbAt) {
                tbDone = true;
                game_.debugChargeBonus();
                game_.activateBonus();
            }
        } else if (shotMode && track_) {
            if (opt_.phaseShots) {
                // Settle for 12 s ending 2 s before the next phase change (or the song end).
                int k = std::min(shotsTaken, (int)plan_.phases.size() - 1);
                double end = k + 1 < (int)plan_.phases.size() ? plan_.phases[k + 1].start : track_->duration();
                if (simSongTime_ < end - 14.0) simSongTime_ = std::max(plan_.phases[k].start, end - 14.0);
            } else {
                if (reviewMode && reviewPhase_ < 0) pickReviewTime();
                if (simSongTime_ < opt_.shotTime - warmup()) simSongTime_ = std::max(0.0, opt_.shotTime - warmup());
                // Test hook: REFALL_TEST_BONUS=1 starts the slow-motion bonus 4 s before the shot (its look settled),
                // REFALL_TEST_BONUS=0 keeps it off (autoplay won't start it)
                static const char* tb = std::getenv("REFALL_TEST_BONUS");
                if (tb && tb[0] == '1' && simSongTime_ >= opt_.shotTime - 4.0 && !game_.bonusActive()) {
                    game_.debugChargeBonus();
                    game_.activateBonus();
                }
            }
            simSongTime_ += dt * audio_.currentSpeed();
            songTime_ = simSongTime_;
        } else if (testPlay() || (viewer_ && offline_)) {
            if (track_ && !paused_ && !songHeld_) simSongTime_ += dt;
            songTime_ = simSongTime_;
        } else {
            songTime_ = audio_.smoothPosition(); // (the raw position moves by whole audio blocks: an uneven fall)
        }

        // ---- Global controls.
        // Until the first song is ready the game waits, paused (no play without music).
        const bool waiting = !track_;
        // Pause: a menu (continue / retry / options / quit), with the arrows or the gamepad; Esc / Start / B resume, Q quits at once.
        bool quitNow = false, retryNow = false;
        if (paused_) {
            if (input_.pressed(A_UI_UP)) pauseSel_ = (pauseSel_ + PAUSE_ITEMS - 1) % PAUSE_ITEMS;
            if (input_.pressed(A_UI_DOWN)) pauseSel_ = (pauseSel_ + 1) % PAUSE_ITEMS;
            if (input_.pressed(A_PAUSE) || input_.pressed(A_UI_BACK)) {
                paused_ = false;
            } else if (input_.pressed(A_UI_OK)) {
                if (pauseSel_ == PAUSE_CONTINUE) paused_ = false;
                else if (pauseSel_ == PAUSE_RETRY) retryNow = true;
                else if (pauseSel_ == PAUSE_OPTIONS) { pauseOptions_ = true; optionsGfx_ = menu_.graphics(); menu_.openOptions(); }
                else quitNow = true;
            }
            if (input_.pressed(A_QUIT)) quitNow = true;
            if (!paused_) audio_.setPaused(songHeld_);
        } else if (input_.pressed(A_PAUSE) && !game_.over() && !(freeRun_.won && mode_ == MODE_FREE) && !waiting) {
            paused_ = true;
            pauseSel_ = PAUSE_CONTINUE;
            pauseOptions_ = false;
            audio_.setPaused(true);
        }
        if (retryNow) {
            fbSize(fbw, fbh); // (black, as the new run opens)
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, fbw, fbh);
            glClearColor(0.f, 0.f, 0.f, 1.f);
            glClear(GL_COLOR_BUFFER_BIT);
            swap();
            retryRun();
            return true;
        }
        if (quitNow) {
            if (menuEnabled_) {
                if (mode_ == MODE_CAMPAIGN && voyageRun_.active() && track_) {
                    ending_ = END_LEFT; // (after this frame, the world alone)
                    paused_ = false;
                } else {
                    toMenu(mode_ == MODE_CAMPAIGN ? Menu::CAMPAIGN : Menu::FREE);
                    swap();
                    return true;
                }
            } else quit_ = true;
        }
        // still loading the first song: Esc goes back to the menu
        if (waiting && menuEnabled_ && input_.pressed(A_UI_BACK)) { toMenu(mode_ == MODE_CAMPAIGN ? Menu::CAMPAIGN : Menu::FREE); swap(); return true; }
        if (input_.pressed(A_FULLSCREEN)) toggleFullscreen();
        if (viewer_) viewerFrame(dt); // (its own keys: the game's shortcuts below are off)
        // Test hook: REFALL_TEST_SKIP=<seconds> presses "next song" periodically.
        static const double testSkip = std::getenv("REFALL_TEST_SKIP") ? std::atof(std::getenv("REFALL_TEST_SKIP")) : 0.0;
        const bool testSkipNow = testSkip > 0 && std::fmod(runTime_, testSkip) < dt && runTime_ > dt;
        if (testSkipNow) std::printf("[test] skip pressed (next ready: %s)\n", nextTrack_ ? "yes" : "no");
        if (input_.pressed(A_NEXT_SONG) && !testSkipNow)
            std::printf("[input] next song pressed (%zu songs, next %s)\n", lib_.size(),
                        nextTrack_ ? ("ready: " + nextTrack_->title).c_str() : ("loading: " + lib_.loadingTitle()).c_str());
        // (not on a game over: Enter, "next song", is one of the keys that start a new game there)
        // (nor while a song is already leaving, or the next one's world comes up)
        const bool canSkip = break_ == BREAK_OFF || (break_ == BREAK_IN && breakT_ < IN_SHRINK);
        if ((input_.pressed(A_NEXT_SONG) || testSkipNow) && canSkip && lib_.size() > 1 && mode_ != MODE_CAMPAIGN && !viewer_ && !game_.over() && !freeRun_.won) {
            wantSkip_ = true;
            skipToast_ = 2.5f;
        }
        if (input_.pressed(A_NEW_SCENE) && mode_ != MODE_CAMPAIGN && !viewer_) newScene(false); // the Voyage keeps its worlds
        // Ctrl+Shift+Left/Right: jump 10 s in the song (repeats while held) to test sections quickly.
        {
            int dir = input_.repeatSteps(A_SEEK_FWD) - input_.repeatSteps(A_SEEK_BACK);
            if (dir != 0 && track_ && !audio_.finished() && (mode_ != MODE_CAMPAIGN || opt_.cheatSkip) && !viewer_) { // (in a campaign: only with --cheat-skip)
                seekSong(std::clamp(audio_.position() + 10.0 * dir, 0.0, track_->duration() - 1.0));
                seekToast_ = 1.5f;
            }
        }
        if (input_.pressed(A_DEBUG_LEVEL) && !game_.over() && !viewer_) game_.skipToNextLevel();
        if (input_.pressed(A_DEBUG_BONUS) && mode_ != MODE_CAMPAIGN && !viewer_) game_.debugChargeBonus();
        // --cheat-skip: S jumps to the song's last seconds, survived: its outro starts as at a real end (a Voyage song
        // counts as beaten, the run goes on).
        if (opt_.cheatSkip && input_.pressed(A_CHEAT_SKIP) && track_ && break_ == BREAK_OFF && !game_.over() && !paused_ && !viewer_) {
            const double end = track_->duration() - (OUT_HIDE + 2.0);
            if (songTime_ < end) {
                viewerSeek(end);
                std::printf("[cheat] song skipped to %.1f s\n", end);
            }
        }

        // ---- Game.
        if (!paused_ && !waiting && gameFrozen()) {
            if (break_ == BREAK_OUT && (input_.pressed(A_UI_OK) || input_.pressed(A_NEXT_SONG)) && word_.skip(breakT_)) audio_.fadeOut(1.f); // (a key: straight to the next level)
            breakT_ += dt;
            if (break_ == BREAK_IN) {
                trackAge_ = 1.f; // the corner title stays lit through the intro
                sceneNameTimer_ = 8.f;
            } else {
                trackAge_ += dt;
            }
        } else if (!paused_ && !waiting) {
            trackAge_ += dt;
            const bool won = freeRun_.won && mode_ == MODE_FREE; // (a timed mode's run won: what was cleared settles, then the end screen)
            if (won) {
                freeRun_.wonFor += dt;
                if (shotMode ? freeRun_.wonFor > 4.f : freeRun_.wonFor > freemodes::WON_END) {
                    if (shotMode) { game_.restart(); startMode(freeRun_.mode); } // (offline renders play on)
                    else ending_ = END_OVER;
                }
            } else if (opt_.autoplay || shotMode) {
                // Test hook: REFALL_TEST_OVER=T hard-drops every piece from T seconds into a shot's settle (a game
                // over in screenshots, to check each world's top out).
                // REFALL_TEST_OVER_LEVEL=N: the computer's Voyage run (--autoplay) is lost so on level N, and its free play after
                // some seconds.
                static const int testOverLevel = std::getenv("REFALL_TEST_OVER_LEVEL") ? std::atoi(std::getenv("REFALL_TEST_OVER_LEVEL")) : 0;
                static const float overAt = std::getenv("REFALL_TEST_OVER") ? (float)std::atof(std::getenv("REFALL_TEST_OVER")) : -1.f;
                if (shotMode && overAt >= 0.f && shotSettle >= overAt && !game_.over()) {
                    if (game_.hasPiece()) game_.hardDrop();
                } else if (testOverLevel > 0 && !game_.over() && (mode_ == MODE_CAMPAIGN ? voyageRun_.level() + 1 == testOverLevel : trackAge_ > 16.f)) {
                    if (game_.hasPiece()) game_.hardDrop();
                } else if (!reviewFilled_) autoplay(dt); // a review's filled board is left as it is
            } else {
                playKeys(game_, input_);
            }
            if (game_.over() && viewer_) { // the review goes on: a new board at once
                game_.restart();
                overTime_ = 0;
            } else if (game_.over() && (mode_ == MODE_CAMPAIGN || menuEnabled_) && !shotMode) { // (offline renders play on)
                // The Voyage's game over, or free play's from the menu: the board dissolves, the game fades away (the song
                // muffled), then the world alone is kept and the debrief comes over it (see after the drawing).
                overTime_ += dt;
                if (overTime_ > 1.85f) ending_ = END_OVER;
            } else if (game_.over()) {
                // Without the menu (songs on the command line): the board dissolves, a key starts a new game.
                overTime_ += dt;
                const bool any = anyKeyPressed() || input_.pressed(A_NEXT_SONG); // (Enter too)
                if ((any && overTime_ > 2.5f) || ((opt_.autoplay || shotMode) && overTime_ > 4.f)) {
                    game_.restart();
                    startMode(freeRun_.mode);
                    overTime_ = 0;
                }
            } else if (!won) {
                updateGravity(songTime_, dt);
            }
            game_.setHeldShift(opt_.autoplay || shotMode || paused_ || waiting ? 0 : input_.heldShift());
            game_.update(dt);
            handleEvents();
            if (game_.level() > lastLevel_ && !game_.over() && mode_ != MODE_CAMPAIGN && !viewer_) {
                levelToast_ = 2.5f;
                R_.refresh(0.35f); // soft refresh wave
                R_.levelUp();
                std::printf("[app] level %d\n", game_.level());
            }
            lastLevel_ = game_.level();
            R_.setDim(game_.over() && overTime_ > 1.2f);
            // Slow motion: the song is muffled for the whole bonus (bass kept, highs attenuated); gravity's own
            // slow-down is in updateGravity. A game over sounds the same, quieter, for as long as it lasts.
            const bool over = game_.over() && !viewer_; // (the viewer's game overs are silent)
            const bool muffle = game_.bonusActive() || over;
            if (muffle != muffleWas_) {
                muffleWas_ = muffle;
                audio_.setMuffled(muffle, over ? 1.2f : 0.6f);
            }
            // after a game over the muffled song fades out to silence (from 2.5 s on, over 3 s)
            if (won && freeRun_.wonFor > freemodes::WON_FADE) audio_.setSongGain(0.f, 1.1f); // (it leaves with the game)
            else audio_.setSongGain(!over ? 1.f : overTime_ < 2.5f ? 0.45f : 0.f, !over ? 0.6f : overTime_ < 2.5f ? 1.5f : 3.f);
            if (game_.bonusActive() != slowWas_) {
                slowWas_ = game_.bonusActive();
                // The screen's colors are reversed for the whole bonus (a front sweeps it in and out).
                R_.setBonus(slowWas_);
            }
        }

        // a timed mode's clock: real time, only while the game is played
        if (mode_ == MODE_FREE) freeRun_.tick(now, !paused_ && !waiting && !gameFrozen() && !game_.over());

        // Test hook: REFALL_DEBUG_FALL=<file> logs each frame (wall time, song time, the audio's raw position,
        // gravity steps, the piece's row and its drawn row) to look at the fall's regularity
        static FILE* fallLog = std::getenv("REFALL_DEBUG_FALL") ? std::fopen(std::getenv("REFALL_DEBUG_FALL"), "w") : nullptr;
        if (fallLog) {
            static const auto t0 = std::chrono::steady_clock::now();
            std::fprintf(fallLog, "%.6f %.6f %.6f %d %d %.4f %d %.3f\n",
                         std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), songTime_,
                         audio_.position(), fallSteps_, game_.hasPiece() ? game_.piece().y : -99, game_.pieceVisualY(),
                         paused_ ? 1 : 0, audio_.currentSpeed());
        }
        fallSteps_ = 0;
        // (REFALL_DEBUG_FALL_EVENTS="P10,B15,S20": at those song times a 1.5 s pause, the bonus, a 10 s jump ahead)
        static std::string fallEvents = std::getenv("REFALL_DEBUG_FALL_EVENTS") ? std::getenv("REFALL_DEBUG_FALL_EVENTS") : "";
        static double resumeAt = -1;
        {
            const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            if (resumeAt > 0 && wall >= resumeAt) { resumeAt = -1; paused_ = false; audio_.setPaused(false); std::printf("[debug] resume at %.3f\n", songTime_); }
            if (!fallEvents.empty() && track_ && !paused_) {
                const char c = fallEvents[0];
                const double at = std::atof(fallEvents.c_str() + 1);
                if (songTime_ >= at) {
                    const size_t comma = fallEvents.find(',');
                    fallEvents = comma == std::string::npos ? "" : fallEvents.substr(comma + 1);
                    std::printf("[debug] %c at %.3f\n", c, songTime_);
                    if (c == 'P') { paused_ = true; audio_.setPaused(true); resumeAt = wall + 1.5; }
                    else if (c == 'B') { game_.debugChargeBonus(); game_.activateBonus(); }
                    else if (c == 'S') seekSong(songTime_ + 10.0);
                }
            }
        }
        // (REFALL_DEBUG_FPS=N: frames paced at N per second, a vsync for a hidden window)
        static const double debugFps = std::getenv("REFALL_DEBUG_FPS") ? std::atof(std::getenv("REFALL_DEBUG_FPS")) : 0.0;
        if (debugFps > 0) {
            static auto next = std::chrono::steady_clock::now();
            next += std::chrono::microseconds((long long)(1e6 / debugFps));
            const auto now = std::chrono::steady_clock::now();
            if (next < now - std::chrono::milliseconds(50)) next = now;
            std::this_thread::sleep_until(next);
        }
        // ---- Music-driven state.
        if (track_) {
            const Analysis& an = track_->analysis;
            double t = songTime_ - 0.03;
            // Visuals only follow slow envelopes (~1 s): no per-beat hits, no transient flicker.
            FrameFeatures f = an.at(t);
            const float rate = 1.2f;
            for (int b = 0; b < NUM_BANDS; b++) music_.audio.bands[b] = approach(music_.audio.bands[b], f.bands[b], rate, dt);
            music_.audio.bass = approach(music_.audio.bass, f.bass, rate, dt);
            music_.audio.mid = approach(music_.audio.mid, f.mid, rate, dt);
            music_.audio.high = approach(music_.audio.high, f.high, rate, dt);
            music_.audio.loud = approach(music_.audio.loud, f.loud, rate, dt);
            music_.audio.onset = 0;
            music_.intensity = approach(music_.intensity, an.intensityAt(t), 0.5f, dt);
            // Slow breathing over two bars (8 beats) instead of a pulse on every beat.
            double bp = an.beatPosition(t);
            music_.beatPhase = (float)(bp - std::floor(bp));
            music_.beat = bp;
            music_.bpm = an.fp.bpm;
            music_.hasSong = !songFinished();
            float breath = 0.5f - 0.5f * std::cos(TAU * (float)std::fmod(bp / 8.0, 1.0));
            // Beat pulses only inside rare accent windows, as a soft swell (no hard hits).
            // Half time: whole-scene pulses come every two beats (on every beat they are tiring to watch).
            const double bp2 = bp / 2.0;
            const float phase2 = (float)(bp2 - std::floor(bp2));
            float swell = 0.5f + 0.5f * std::cos(TAU * phase2);
            // Pulses only inside pulse zones (peak sections, drops); stronger for faster songs.
            const float tempoAmp = pulseTempoAmp(an.fp.bpm);
            const float zone = plan_.pulseEnvelope(t);
            // Every pulse sits on the beat grid: the bass and the detected onsets only set how strong the pulses
            // are, smoothed over a few beats. (Onsets fire on syncopations, miss beats and double up: driving the
            // pulses from them directly made them irregular, which is unsettling to watch.)
            const float bassSlow = music_.audio.bass;
            float accent = zone * tempoAmp * swell * swell * (0.4f + 0.6f * bassSlow);
            // Overall energy: faster songs, intense sections and higher levels all push it up.
            const int lvl = plan_.phases[plan_.phaseAt(t)].level;
            music_.energy = approach(music_.energy,
                                     saturate((0.3f + 0.7f * smoothstepf(80.f, 135.f, an.fp.bpm)) *
                                              (0.45f + 0.55f * music_.intensity) * (1.f + 0.25f * game_.difficulty())),
                                     1.f, dt);
            const float E = music_.energy;
            // Outside pulse zones, energetic songs still pulse on the beat in mid/peak parts.
            float base = (lvl >= 1 ? 0.5f : 0.15f) * E * smoothstepf(95.f, 130.f, an.fp.bpm);
            float groove = base * swell * swell * swell * (0.5f + 0.5f * bassSlow);
            // The hit: a quick swell every two beats, decaying (~0.35 s), the bar's downbeat a little stronger.
            const float beatDur = 60.f / std::max(40.f, (float)an.fp.bpm);
            const float sinceBeat = phase2 * 2.f * beatDur;
            const bool downbeat = (((long long)std::floor(bp)) % 4 + 4) % 4 < 2;
            const float beatHit = std::exp(-sinceBeat * 3.f) * (downbeat ? 1.f : 0.8f);
            const float onsetK = smoothstepf(0.45f, 0.85f, f.onset);
            float hitTarget = std::max(zone, lvl >= 1 ? 0.5f * E : 0.f) * smoothstepf(92.f, 120.f, an.fp.bpm) * onsetK;
            hit_ = std::max(approach(hit_, 0.f, 0.25f, dt), hitTarget);
            music_.beatPulse = 0.25f * breath + accent + groove + 0.7f * hit_ * beatHit;
            // The kick envelope: every two beats while the music has kicks (pushes the particle fields, surges).
            // (a peak held over a few beats: the onsets come and go within each beat)
            kickLevel_ = std::max(approach(kickLevel_, 0.f, 0.25f, dt), E * onsetK * (0.4f + 0.6f * f.bass));
            const float kickTarget = kickLevel_ * beatHit;
            music_.kick = kickTarget > music_.kick ? approach(music_.kick, kickTarget, 30.f, dt) : kickTarget;
            for (int b = 0; b < NUM_BANDS; b++)
                music_.bandsFast[b] = f.bands[b] > music_.bandsFast[b] ? approach(music_.bandsFast[b], f.bands[b], 25.f, dt)
                                                                       : approach(music_.bandsFast[b], f.bands[b], 6.f, dt);

            // Structure-driven profile (density, speed, glow, saturation), eased over a few seconds.
            {
                const StructureProfile prof = structureProfile(an, t + 1.2); // look ahead: reach the new section's feel on time
                const float ease = 1.0f; // ~1 s, smooth but on time
                music_.density = approach(music_.density, prof.density, ease, dt);
                music_.speed = approach(music_.speed, prof.speed, ease, dt);
                music_.glow = approach(music_.glow, prof.glow, ease, dt);
                music_.saturation = approach(music_.saturation, prof.saturation, ease, dt);
            }
            if (songFinished()) {
                music_.beatPulse = 0;
                music_.intensity = approach(music_.intensity, 0.2f, 0.5f, dt);
            }
            // The song is known in advance: start the ripple early so it crosses the board on the boundary.
            // Soft refresh: a new section inside the same scene (chorus -> chorus, verse -> verse) is marked
            // by a light wave and a small glow lift; colors and layout stay the same.
            // a DROP section (as the corner shows it), until a little before its end: what leaves with it is gone by then
            // (drop() comes with it, below; toDrop counts to the next section where it will)
            const auto dropAt = [&](double at) {
                return an.segments[an.segmentAt(at)].kind == SEG_DROP && an.segments[an.segmentAt(at + DROP_OUT_LEAD)].kind == SEG_DROP;
            };
            music_.inDrop = !an.segments.empty() && dropAt(songTime_);
            music_.toDrop = music_.dropFor = -1.f;
            if (music_.inDrop) music_.dropFor = (float)(an.segments[an.segmentAt(songTime_)].end - DROP_OUT_LEAD - songTime_);
            for (const Segment& sg : an.segments)
                if (sg.start > songTime_ && dropAt(sg.start)) {
                    music_.toDrop = (float)(sg.start - songTime_);
                    if (!music_.inDrop) music_.dropFor = (float)(sg.end - sg.start - DROP_OUT_LEAD);
                    break;
                }
            if (!an.segments.empty()) {
                int seg = an.segmentAt(songTime_ + 0.45);
                if (seg > lastSeg_) {
                    const Segment& sg = an.segments[seg];
                    const ScenePhase& ph = plan_.phases[plan_.phaseAt(sg.start + 0.01)];
                    bool phaseStart = std::fabs(ph.start - sg.start) < 0.05;
                    if (!phaseStart && sg.end - sg.start >= 8.0) {
                        float strength = (sg.kind == SEG_CHORUS || sg.kind == SEG_DROP) ? 0.5f : 0.3f;
                        R_.refresh(strength);
                        std::printf("[app] refresh (%s)\n", segmentName(sg.kind));
                    }
                    lastSeg_ = seg;
                } else if (seg < lastSeg_) {
                    lastSeg_ = seg; // seeked back
                }
            }
            // Scene changes are anticipated so the wave crosses the board on the boundary. Rising changes
            // (into mid, and above all into a peak/drop) are quick and marked by a ring and a glow swell;
            // falling ones (into a break or calm part) are slow and soft.
            {
                int cur = std::clamp(lastPhase_, 0, (int)plan_.phases.size() - 1);
                int nxt = plan_.phaseAt(songTime_ + 1.5);
                if (nxt != cur) {
                    const ScenePhase& to = plan_.phases[nxt];
                    bool rising = to.level > plan_.phases[cur].level;
                    double lead = rising ? 0.45 : 1.2;
                    if (songTime_ + lead >= to.start || nxt < cur) {
                        lastPhase_ = nxt;
                        float impact = rising ? (an.segments[to.seg].kind == SEG_DROP ? 1.f : 0.5f) : 0.f;
                        R_.setLevel(to.level, to.energy, rising ? 1.8f : 4.5f, impact);
                        // Optional (--world-on-peak): a long song may also move to another world when it
                        // rises into a peak, after a minute in the current one.
                        if (opt_.worldOnPeak && rising && to.level >= 2 && worldAge_ > 60.f && forcedWorld_ < 0 &&
                            opt_.shotPrefix.empty() && opt_.clipPath.empty()) {
                            sceneCounter_++;
                            look_.seed = splitmix64(look_.seed ^ sceneCounter_);
                            int variant = -1;
                            const int to = songWorld(&variant);
                            changeWorld(to, variant, transitions::PHASE_PEAK, false);
                        }
                        lastSeg_ = to.seg;
                        const Segment& sg = an.segments[to.seg];
                        std::printf("[app] scene level %d (%s, energy %.2f)%s\n", to.level, segmentName(sg.kind),
                                    sg.energy, rising ? " rising" : "");
                    }
                }
            }
        } else {
            music_.intensity = 0.2f;
            music_.beatPhase = (float)std::fmod(runTime_, 1.0);
            music_.beatPulse = 0;
            music_.beat = runTime_ * 2.0;
            music_.hasSong = false;
            music_.inDrop = false;
            music_.toDrop = music_.dropFor = -1.f;
        }
        // The drop hit, on the first beat of every DROP section (or where a jump lands in one), and its end.
        {
            const int seg = music_.inDrop ? track_->analysis.segmentAt(songTime_) : -1;
            if (seg != dropSeg_) {
                if (seg >= 0) R_.drop(1.f);
                else R_.dropEnd();
                std::printf(seg >= 0 ? "[app] drop\n" : "[app] drop's end\n");
                dropSeg_ = seg;
            }
        }
        worldAge_ += dt;
        // The drop's cues: where the song is round a drop (none in 40 LINES, where nothing speeds up)
        static const char *shakeHeld = std::getenv("REFALL_WELL_SHAKE"), *beatsHeld = std::getenv("REFALL_SHAKE_BEATS"); // (0 .. 3, 0 .. 2: clips)
        R_.setWellShake(shakeHeld ? std::atoi(shakeHeld) : menu_.wellShake(), beatsHeld ? std::atoi(beatsHeld) : menu_.beatShake());
        R_.setDropCues(opt_.dropFrame || menu_.dropFrame(), opt_.dropBlocks && menu_.dropBlocks());
        R_.setDropGlow(fallFollowsSong() && track_ && !songFinished() ? dropglow::at(track_->analysis, songTime_) : dropglow::State{});

        fbSize(fbw, fbh);
        static int lastW = 0, lastH = 0;
        static float lastArea = 1.f;
        if ((fbw != lastW || fbh != lastH || layout::area != lastArea || refit_) && fbw > 0 && fbh > 0) {
            refit_ = false;
            R_.resize(fbw, fbh);
            word_.room(fbw, fbh);
            lastArea = layout::area;
            lastW = fbw;
            lastH = fbh;
        }
        fade = std::min(1.f, fade + dt * 0.8f);
        if (fbw > 0 && fbh > 0) {
            std::vector<HudText> hud = buildHud(dt);
            updateBreak(dt, hud);
            // REFALL_FRAME_STATS=1 (or slow): each frame's cost (the game's update, the drawing calls, the GPU), printed at the end
            static const bool stats = std::getenv("REFALL_FRAME_STATS") != nullptr;
            static GLuint statQ = 0;
            if (stats && !statQ) glGenQueries(1, &statQ);
            const auto r0 = std::chrono::steady_clock::now();
            if (stats) glBeginQuery(GL_TIME_ELAPSED, statQ);
            // Test hook: REFALL_TEST_SPAWN=1 draws a review's piece where it spawns (its top row in the rows above the well)
            static const bool spawnTest = std::getenv("REFALL_TEST_SPAWN") != nullptr;
            if (spawnTest && reviewFilled_) game_.respawn();
            if (!preroll_ && !held_) R_.render(game_, music_, runTime_, dt, paused_ || waiting, hud, shotMode ? 1.f : fade);
            if (!preroll_ && !held_) drawGoalLine(fbw, fbh, dt);
            if (!preroll_ && !held_) drawCardDifficulty();
            if (!preroll_ && !held_ && word_.on() && break_ == BREAK_OUT && !paused_ && ending_ == END_NONE) word_.draw(menu_.painter(), breakT_, fbw, fbh);
            if (!preroll_ && !held_) drawCardStreak();
            if (stats) {
                glEndQuery(GL_TIME_ELAPSED);
                const double cpu = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - r0).count();
                GLuint64 ns = 0;
                glGetQueryObjectui64v(statQ, GL_QUERY_RESULT, &ns);
                const double upd = std::chrono::duration<double, std::milli>(r0 - frameStart).count();
                statFrames_++; statUpd_ += upd; statCpu_ += cpu; statGpu_ += ns / 1e6;
                statCpuMax_ = std::max(statCpuMax_, cpu); statGpuMax_ = std::max(statGpuMax_, ns / 1e6);
                static const std::string how = std::getenv("REFALL_FRAME_STATS"); // =slow (or slow:ms): each frame over 10 ms (or that long)
                static const bool slow = how.rfind("slow", 0) == 0;
                static const double over = how.size() > 5 ? std::atof(how.c_str() + 5) : 10.0;
                if (slow && std::max(cpu, ns / 1e6) > over)
                    std::printf("[stats] slow frame at %.2f s (song %.2f s): drawing calls %.1f ms, GPU %.1f ms (%s%s)\n", runTime_,
                                songTime_, cpu, ns / 1e6, R_.label().c_str(), R_.changing() ? ", changing" : "");
            }
            if (vv_) vv_->draw(fbw, fbh, viewerNow());
        }
        if (viewer_ && !opt_.viewShot.empty()) { // --shot: the viewer, a few seconds into the first song
            if (viewShotT_ >= opt_.viewShotAfter || runTime_ > 300.f) {
                const bool ok = R_.screenshot(opt_.viewShot);
                std::printf("[shot] %s %s\n", ok ? "wrote" : "FAILED", opt_.viewShot.c_str());
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(16)); // in real time: the loads keep up
        }

        if (fbw > 0 && fbh > 0 && !preroll_ && !held_) {
            if (game_.over() && !menuEnabled_ && mode_ == MODE_FREE && !shotMode && !viewer_ && overTime_ > 1.2f)
                menu_.drawGameOver(fbw, fbh, overTime_ - 1.2f, game_.lastScore(), game_.best(),
                                   input_.active() == Input::Gamepad ? "PRESS A BUTTON TO PLAY AGAIN" : "PRESS A KEY TO PLAY AGAIN");
        }
        if (!testShot_.empty()) { R_.screenshot(testShot_); std::printf("[test] shot %s\n", testShot_.c_str()); testShot_.clear(); }
        if (ending_ != END_NONE) { // this frame, the world alone, stays behind the debrief
            const Ending e = ending_;
            ending_ = END_NONE;
            if (fbw > 0 && fbh > 0) menu_.captureBackdrop(fbw, fbh);
            if (mode_ == MODE_FREE) freeGameOver();
            else if (e == END_OVER) campaignEnd(RUN_OVER, game_.lastScore(), game_.lines());
            else campaignEnd(RUN_LEFT, game_.score(), game_.lines());
            swap();
            return true;
        }
        static long clipFrames = -1; // frames recorded (the song time restarts with the next song)
        if (clipMode && track_ && clipStart_ >= 0 && (clipFrames >= 0 || songTime_ >= clipStart_)) {
            clipFrames++;
            int cw, ch;
            R_.readFrame(clipPx, cw, ch);
            if (!clipPipe) {
                std::string ff = std::getenv("REFALL_FFMPEG") ? std::getenv("REFALL_FFMPEG") : platform::findExecutable("ffmpeg");
                if (ff.empty()) { std::fprintf(stderr, "[clip] ffmpeg not found\n"); return false; }
                char spec[160];
                std::snprintf(spec, sizeof(spec), " -y -loglevel error -f rawvideo -pix_fmt rgb24 -s %dx%d -r 60 -i - -ss %.3f -t %.3f -i ",
                              cw, ch, clipStart_, opt_.clipBefore + opt_.clipAfter);
                std::string cmd = platform::quoteArg(ff) + spec + platform::quoteArg(track_->path) +
                                  " -map 0:v -map 1:a -vf vflip " +
                                  // on the GPU's encoder when there is one, else x264 on two threads (a light load)
                                  std::string(headless_ && headless::nvidia() ? "-c:v h264_nvenc -preset p5 -rc vbr -cq 19 -b:v 0"
                                                                              : "-c:v libx264 -threads 2 -preset medium -crf 18") +
                                  " -pix_fmt yuv420p -c:a aac -b:a 192k -af apad -shortest " + platform::quoteArg(opt_.clipPath);
                clipPipe = platform::openWrite(cmd);
                if (!clipPipe) { std::fprintf(stderr, "[clip] could not start ffmpeg\n"); return false; }
            }
            std::fwrite(clipPx.data(), 1, clipPx.size(), clipPipe);
            if (clipFrames >= (long)((opt_.clipBefore + opt_.clipAfter) * 60.f)) {
                const int rc = platform::closeRead(clipPipe);
                clipPipe = nullptr;
                std::printf("[clip] %s %s (%s)\n", rc == 0 ? "wrote" : "FAILED", opt_.clipPath.c_str(), R_.label().c_str());
                return false;
            }
        }
        if (shotMode && !clipMode && track_) {
            // Test hook: REFALL_FX=slow:N, quad:N or drop plays that special animation REFALL_FX_AT seconds before each shot.
            static const char* fxEnv = std::getenv("REFALL_FX");
            static const float fxAt = std::getenv("REFALL_FX_AT") ? (float)std::atof(std::getenv("REFALL_FX_AT")) : 6.f;
            if (fxEnv && shotSettle < 12.f - fxAt && shotSettle + dt >= 12.f - fxAt) {
                playFx(fxEnv, std::atoi(std::strchr(fxEnv, ':') ? std::strchr(fxEnv, ':') + 1 : "0") + shotsTaken);
            }
            // --transition-shots: a filled board, then a change of world at the shot time, N frames across it.
            if (!opt_.transitionShots.empty()) {
                static int tShots = -1; // -1: not triggered yet
                if (!reviewFilled_ && shotSettle > 10.5f) {
                    game_.debugFillBoard(runSeed_);
                    reviewFilled_ = true;
                }
                shotSettle += dt;
                if (tShots < 0 && shotSettle > 12.f) {
                    int variant = -1;
                    int to = opt_.toWorld.empty() ? worlds::next(R_.world(), true) : worlds::parse(opt_.toWorld, &variant);
                    if (to < 0) { std::fprintf(stderr, "[app] unknown world '%s'\n", opt_.toWorld.c_str()); return false; }
                    SongLook l = look_;
                    l.variant = variant;
                    if (track_) l.remaining = (float)std::max(0.0, track_->duration() - songTime_);
                    Renderer::Change c;
                    c.transition = opt_.transition.empty() ? -1 : transitions::find(opt_.transition);
                    if (!opt_.transition.empty() && c.transition < 0)
                        std::fprintf(stderr, "[app] unknown transition '%s'\n", opt_.transition.c_str());
                    c.why = transitions::SONG_CHANGE;
                    R_.changeWorld(to, l, phaseLevel(plan_.phaseAt(songTime_)), phaseEnergy(plan_.phaseAt(songTime_)), c);
                    tShots = 0;
                } else if (tShots >= 0) {
                    const int N = opt_.transitionShotCount;
                    const float p = R_.changeProgress();
                    const float want = N == 1 ? 0.5f : 0.03f + 0.94f * tShots / (N - 1);
                    if (!R_.changing() || p >= want) {
                        char name[512];
                        std::snprintf(name, sizeof(name), "%s%02d.png", opt_.transitionShots.c_str(), tShots);
                        R_.screenshot(name);
                        std::printf("[shot] %s  <- %s at %.2f (%s)\n", name, R_.transitionName(), p, R_.label().c_str());
                        if (++tShots >= N || !R_.changing()) return false;
                    }
                }
                swap();
                return true;
            }
            if (reviewMode && !reviewFilled_ && shotSettle > warmup() - 1.6 && freeRun_.mode != FREE_GARBAGE) game_.debugClearBoard();
            if (reviewMode && !reviewFilled_ && shotSettle > warmup() - 1.5) {
                if (freeRun_.mode == FREE_GARBAGE) { game_.reset(runSeed_); startMode(FREE_GARBAGE); } // (its own stack, as it starts)
                else game_.debugFillBoard(runSeed_);
                reviewFilled_ = true;
            }
            shotSettle += dt;
            if (shotSettle > warmup()) {
                char name[512];
                std::snprintf(name, sizeof(name), "%s%02d.png", opt_.shotPrefix.c_str(), shotsTaken);
                if (reviewMode) std::snprintf(name, sizeof(name), "%s", opt_.reviewPath.c_str());
                R_.screenshot(name);
                if (reviewMode) printReview();
                std::printf("[shot] %s  <- %s\n", name, R_.label().c_str());
                shotsTaken++;
                shotSettle = 0;
                if (shotsTaken >= opt_.shotCount) return false;
                if (opt_.phaseShots) {
                    if (shotsTaken >= (int)plan_.phases.size()) return false;
                    swap();
                    return true;
                }
                newScene(true);
                if (shotsTaken % 2 == 0 && nextTrack_) startTrack(std::move(nextTrack_));
                simSongTime_ = 0;
            }
        }
        swap();
        // Debug: REFALL_FPS=1 prints the average frame time every 2 s.
        static const bool showFps = std::getenv("REFALL_FPS") != nullptr;
        if (showFps) {
            static double acc = 0, t0 = glfwGetTime();
            static int frames = 0;
            frames++;
            double tn = glfwGetTime();
            if (tn - t0 > 2.0) {
                std::printf("[fps] %.1f fps (%.2f ms/frame)\n", frames / (tn - t0), 1000.0 * (tn - t0) / frames);
                frames = 0;
                t0 = tn;
            }
            (void)acc;
        }
    }
    return true;
}

// The end of the run (the loop over): the frames' stats, the menu's place kept, the window closed.
int App::finish() {
    if (statFrames_ > 0)
        std::printf("[stats] %s: %ld frames, update %.2f ms, drawing calls %.2f ms (max %.1f), GPU %.2f ms (max %.1f)\n",
                    R_.label().c_str(), statFrames_, statUpd_ / statFrames_, statCpu_ / statFrames_, statCpuMax_,
                    statGpu_ / statFrames_, statGpuMax_);
    if (mode_ == MODE_MENU) keepPlace(true);
    if (runClip_.on()) runClip_.close();
    if (mode_ == MODE_CAMPAIGN && voyageRun_.active()) voyageRun_.end(game_.score(), game_.lines()); // (its record kept)
    std::printf("[app] end of the run (quit %d, %.1f s)\n", (int)quit_, runTime_);
    audio_.shutdown();
    if (headless_) headless::shutdown();
    else {
        glfwDestroyWindow(win_);
        input_.stop();
        glfwTerminate();
    }
    return 0;
}

// The menu's music file: next to the campaign data in the sources, else next to the executable (installed builds).
static std::string menuMusicPath() {
    std::vector<fs::path> c;
#ifdef REFALL_SOURCE_DIR
    c.push_back(fs::path(REFALL_SOURCE_DIR) / "data" / "menu_music.mp3");
#endif
    c.push_back(platform::executableDir() / "menu_music.mp3");
    c.push_back(platform::executableDir() / "data" / "menu_music.mp3");
    std::error_code ec;
    for (const fs::path& p : c)
        if (fs::exists(p, ec)) return p.string();
#ifdef REFALL_STANDALONE
    { // the standalone build carries it: written out once into the cache, where the decoder reads it
        static const unsigned char MP3[] = {
#include "standalone/menu_music.mp3.inc"
        };
        const fs::path p = platform::appCacheDir() / "menu_music.mp3";
        if (!fs::exists(p, ec) || fs::file_size(p, ec) != sizeof(MP3)) {
            fs::create_directories(p.parent_path(), ec);
            std::ofstream(p, std::ios::binary).write((const char*)MP3, sizeof(MP3));
        }
        if (fs::exists(p, ec)) return p.string();
    }
#endif
    return "";
}

void App::startMenuMusic() {
    const std::string path = menuMusicPath();
    if (path.empty()) { std::printf("[menu music] no menu_music.mp3 found: the menu stays silent\n"); return; }
    const uint32_t sr = audio_.sampleRate();
    musicLoad_ = std::async(std::launch::async, [path, sr]() { return decodeAudio16(path, sr); });
}

// The menu's music follows the screen: playing on the menu (0.7, a 1.5 s fade in), faded out (0.8 s) when a game
// starts; back on the menu after a game it starts over from its beginning, once a run's celebration is over.
void App::updateMenuMusic() {
    if (musicLoad_.valid() && musicLoad_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        auto pcm = musicLoad_.get();
        if (pcm) {
            std::printf("[menu music] loaded (%.0f s)\n", pcm->size() / 2.0 / audio_.sampleRate());
            std::shared_ptr<const std::vector<int16_t>> bed = pcm;
            audio_.setBed(std::move(pcm));
            musicReady_ = true;
            musicState_ = 0;
            if (!menu_.hasBeat()) beatLoad_ = std::async(std::launch::async, [bed, sr = audio_.sampleRate()]() { return MenuBeat::listen(*bed, sr); });
        } else {
            std::printf("[menu music] could not decode it: the menu stays silent\n");
        }
    }
    // switched on in the options while it was never loaded (off at the start)
    static bool started = false; // (once: a missing file isn't looked for again each frame)
    if (musicLoad_.valid() || musicReady_) started = true;
    if (!started && menuEnabled_ && opt_.menuMusic && menu_.music() && mode_ == MODE_MENU) {
        started = true;
        startMenuMusic();
    }
    if (!musicReady_) return;
    if (beatLoad_.valid() && beatLoad_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) menu_.setBeat(beatLoad_.get());
    if (menu_.hasBeat()) menu_.setBeatTime(audio_.bedPosition(), audio_.bedGain() / MENU_MUSIC_GAIN);
    // (silent on a run's debrief, and when switched off)
    const int want = mode_ != MODE_MENU || menu_.screen() == Menu::DEBRIEF || !menu_.music() ? 0 : 1;
    if (want == musicState_) return;
    static const char* NAMES[3] = {"faded out", "playing", "ducked"};
    if (want == 1 && musicState_ == 0 && audio_.bedGain() <= 0.f) audio_.rewindBed(); // back from a game: from the top
    const float gain = want == 1 ? MENU_MUSIC_GAIN : want == 2 ? MENU_MUSIC_DUCKED : 0.f;
    const float glide = want == 1 ? (musicState_ == 2 ? 1.0f : 1.5f) : want == 2 ? 0.6f : 0.8f;
    audio_.setBedGain(gain, glide);
    std::printf("[menu music] %s (gain %.2f over %.1f s, at %.1f s of the loop, %.1f s in)\n", NAMES[want], gain, glide,
                audio_.bedPosition(), runTime_);
    musicState_ = want;
}

void App::playMenuSounds(double now) {
    const std::vector<MenuSound> sounds = menu_.takeSounds();
    if (opt_.mute || sounds.empty()) return;
    if (!sfx_) sfx_ = std::make_unique<MenuSfx>(audio_.sampleRate());
    for (const MenuSound& s : sounds) {
        static const bool log = std::getenv("REFALL_MENU_SOUNDS_LOG") != nullptr; // (testing: each one, when)
        static const char* KIND[MenuSound::KINDS] = {"move", "value", "planet", "confirm", "back", "on", "off", "refused", "wide", "dive", "start", "best"};
        if (log) std::printf("[menu sounds] %.3f %s %d\n", now, KIND[s.kind], MenuSfx::fold(s.note));
        sfx_->play(audio_, s, now);
    }
}

// The menu's place on the save slot in use; the options it keeps (the menu's music and sounds, the graphics) are slot 1's file's,
// the same on every slot. False when none was kept (the game's first launch).
bool App::loadPlace(Menu::Place& pl) const {
    bool known = Menu::loadPlace(placePath_, pl);
    Menu::Place g;
    if (slots_.active() > 0 && Menu::loadPlace(slots_.globalPlacePath(), g)) {
        known = true;
        pl.music = g.music;
        pl.sounds = g.sounds;
        pl.graphics = g.graphics;
        pl.handling = g.handling;
        pl.shake = g.shake;
        pl.beatShake = g.beatShake;
        pl.dropFrame = g.dropFrame;
        pl.dropBlocks = g.dropBlocks;
        pl.light = g.light;
        pl.stats = g.stats;
    }
    return known;
}

// Another save slot in use: the main voyage open, with that slot's progress, the menu where it was on that slot.
void App::useSlot(int slot) {
    keepPlace(true);
    menu_.selectVoyage(""); // (on the slot left)
    slots_.setActive(slot);
    const std::string path = slots_.progressPath(slot);
    std::vector<std::string> dirs;
    for (int i = 0; i < SaveSlots::COUNT; i++) dirs.push_back(slots_.voyagesDir(i));
    voyages_.setProgressDirs(dirs, slot);
    voyages_.setMain(campaign_, path);
    progress_.load(path, &campaign_);
    records_.load(slots_.recordsPath(slot));
    menu_.resetPlace();
    if (placePath_.empty()) return; // (no menu place kept: shots)
    placePath_ = slots_.placePath(slot);
    Menu::Place pl;
    if (loadPlace(pl)) {
        if (!pl.voyage.empty()) menu_.selectVoyage(pl.voyage); // (unless it was deleted since)
        menu_.restore(pl, true);
    }
    savedPlace_ = lastPlace_ = menu_.place();
}

// The main campaign ("") or a custom voyage becomes the one played, with its progress.
bool App::openVoyage(const std::string& id) {
    if (!id.empty()) voyages_.used(id);
    if (id == voyage_) return true;
    Campaign c;
    if (id.empty() ? !c.load(opt_.campaignPath) : !voyages_.find(id) || !c.load(voyages_.campaignPath(id))) return false;
    campaign_ = c;
    progress_.load(id.empty() ? slots_.progressPath(slots_.active()) : voyages_.progressPath(id), &campaign_);
    voyage_ = id;
    std::printf("[voyages] %s\n", id.empty() ? "the main voyage" : voyages_.find(id)->title.c_str());
    return true;
}

// The menu's choices that stay on it: the save slots' (one put in use; one forgotten: its progress and its menu place), the gamepad's.
void App::applyOption(const Menu::Choice& c) {
    const std::string slot = "SLOT " + std::to_string(c.slot + 1);
    if (c.kind == Menu::Choice::SLOT_USE) {
        if (c.slot != slots_.active()) useSlot(c.slot);
        menu_.slotsChanged(); // (the box under it says SELECTED)
    } else if (c.kind == Menu::Choice::SLOT_ERASE) {
        if (c.slot == slots_.active()) { // (the main voyage open, its progress forgotten, the menu as on a first launch)
            menu_.selectVoyage("");
            progress_.reset();
            records_.clear();
            slots_.erase(c.slot);
            menu_.resetPlace();
            savedPlace_ = lastPlace_ = menu_.place();
            if (!placePath_.empty()) Menu::savePlace(placePath_, savedPlace_); // (the options it keeps stay)
        } else {
            slots_.erase(c.slot);
            if (c.slot == 0) { // (slot 1's place keeps every slot's options)
                Menu::Place g;
                g.music = menu_.place().music;
                g.sounds = menu_.place().sounds;
                g.graphics = menu_.place().graphics;
                g.handling = menu_.place().handling;
                g.shake = menu_.place().shake;
                g.beatShake = menu_.place().beatShake;
                g.dropFrame = menu_.place().dropFrame;
                g.dropBlocks = menu_.place().dropBlocks;
                g.light = menu_.place().light;
                g.stats = menu_.place().stats;
                Menu::savePlace(slots_.globalPlacePath(), g);
            }
        }
        menu_.slotsChanged();
        menu_.note(Menu::SLOTS, slot + " ERASED");
    } else if (c.kind == Menu::Choice::PAD_REMAP) {
        input_.startRemap();
        return;
    } else if (c.kind == Menu::Choice::PAD_DEFAULT) {
        input_.resetMapping();
        menu_.note(Menu::GAMEPAD, "MAPPING RESTORED");
    }
#ifdef REFALL_WEB
    web::persist(runTime_, true);
#endif
}

#ifdef REFALL_WEB
void App::touchFrame() {
    const float px = web::touching() ? web::cssPx() : 0.f;
    layout::touchPx = px;
    layout::area = px > 0.f ? web::area() : 1.f;
    layout::menuLeft = px > 0.f ? web::menuLeft() : 0.f;
    menu_.setTouch(px);
    const bool waiting = !track_;
    using M = web::TouchMode;
    const Menu::Screen sc = menu_.screen();
    const bool home = sc == Menu::TITLE || sc == Menu::OPTIONS || sc == Menu::GAMEPAD || sc == Menu::GRAPHICS || sc == Menu::EXPERIENCE || sc == Menu::MENU || sc == Menu::HANDLING;
    const bool quiet = waiting || game_.over() || ending_ != END_NONE || pendingWorld_.index >= 0 || (break_ != BREAK_OFF && !(break_ == BREAK_IN && breakT_ > IN_SHOW));
    web::setTouchMode(menuUp() ? menu_.trying() ? M::TOUCH_PLAY : (home ? M::TOUCH_HOME : M::TOUCH_MENU) : paused_ ? M::TOUCH_PAUSE : break_ == BREAK_OUT && word_.on() ? M::TOUCH_WORD : quiet ? M::TOUCH_BREAK : M::TOUCH_PLAY,
                      !menuUp() && game_.bonusReady(), mode_ == MODE_FREE && !freeRun_.won && lib_.size() > 1, mode_ == MODE_MENU && (sc == Menu::TITLE || sc == Menu::OPTIONS), menuUp() && menu_.trying(), menuUp() ? menu_.light() ? 2 : 1 : 0);
    if (px <= 0.f) return;
    Pointer& p = web::pointer();
    float x = 0, y = 0;
    const bool tap = p.tap(x, y);
    const float drag = p.drag();
    const int pinch = p.pinched();
    const bool slow = web::slowPressed();
    if (menuUp()) {
        if (input_.remapping()) { if (tap) input_.press(A_PAUSE); return; } // (cancels it)
        Action a = tap ? menu_.tap(x, y) : A_COUNT;
        if (a == A_COUNT) a = menu_.pinch(pinch);
        if (a != A_COUNT) input_.press(a);
        else if (const int n = menu_.drag(drag); n) input_.press(n > 0 ? A_UI_RIGHT : A_UI_LEFT, std::abs(n));
    } else if (paused_) {
        if (!tap) return;
        for (size_t i = 0; i < pauseRows_.size(); i++)
            if (std::fabs(x - pauseRows_[i].x) < 120.f * px && std::fabs(y - pauseRows_[i].y) <= 22.f * px) {
                pauseSel_ = (int)i;
                input_.press(A_UI_OK);
                break;
            }
    } else if (waiting) {
        if (input_.pressed(A_PAUSE)) input_.press(A_UI_BACK); // (no song yet: back to the menu)
    } else if (tap && break_ != BREAK_OFF) input_.press(A_UI_OK); // (between two songs: on)
    else if (slow) input_.press(A_BONUS);
    else if (tap && game_.bonusReady()) { // the bonus: its ring touched
        const vec2 g = R_.project(layout::GAUGE_CENTER);
        if (std::hypot(x - g.x, y - g.y) < 34.f * px) input_.press(A_BONUS);
    }
}
#endif

// While the gamepad is remapped (its presses are the remap's): Esc cancels, Space skips the control asked for. True
// while a remap runs (the frame's keys are its own).
bool App::remapKeys() {
    if (!input_.remapping()) return false;
    if (input_.pressed(A_PAUSE)) input_.cancelRemap();
    else if (input_.pressed(A_UI_ALT)) input_.skipRemap();
#ifdef REFALL_WEB
    if (!input_.remapping()) web::persist(runTime_, true);
#endif
    return true;
}

// Saves where the menu is, 1.5 s after it last changed (or at once when leaving the menu).
void App::keepPlace(bool now) {
    if (placePath_.empty()) return;
    const Menu::Place pl = menu_.place();
    if (pl != lastPlace_) { lastPlace_ = pl; placeChangedAt_ = runTime_; }
    if (pl != savedPlace_ && (now || runTime_ - placeChangedAt_ > 1.5f)) {
        Menu::savePlace(placePath_, pl);
        if (slots_.active() > 0 && (pl.music != savedPlace_.music || pl.sounds != savedPlace_.sounds || !(pl.graphics == savedPlace_.graphics) || pl.handling != savedPlace_.handling || pl.shake != savedPlace_.shake || pl.beatShake != savedPlace_.beatShake || pl.dropFrame != savedPlace_.dropFrame || pl.dropBlocks != savedPlace_.dropBlocks || pl.light != savedPlace_.light || pl.stats != savedPlace_.stats)) { // (every slot's)
            Menu::Place g;
            Menu::loadPlace(slots_.globalPlacePath(), g);
            g.music = pl.music;
            g.sounds = pl.sounds;
            g.graphics = pl.graphics;
            g.handling = pl.handling;
            g.shake = pl.shake;
            g.beatShake = pl.beatShake;
            g.dropFrame = pl.dropFrame;
            g.dropBlocks = pl.dropBlocks;
            g.light = pl.light;
            g.stats = pl.stats;
            Menu::savePlace(slots_.globalPlacePath(), g);
        }
        savedPlace_ = pl;
    }
}

// A session from the menu (or --voyage-level): free play on a difficulty, or a Voyage run from a level.
void App::beginSession(const Menu::Choice& c) {
    const bool camp = c.kind == Menu::Choice::PLAY_CAMPAIGN;
    mode_ = camp ? MODE_CAMPAIGN : MODE_FREE;
    run_ = Run{};
    ending_ = END_NONE;
    menu_.dropBackdrop();
    makeWord();
    lib_.clear();
    lib_.setShuffle(camp ? false : opt_.shuffle);
    lib_.setOnce(camp);
    std::vector<std::string> paths;
    float fixed = 0.f;
    int diff = c.difficulty;
    worldsOn_ = camp ? std::vector<char>{} : c.worlds;
    variantsOff_ = camp ? std::set<std::string>{} : c.variantsOff;
    forcedWorld_ = forcedVariant_ = -1;
    if (!opt_.world.empty()) forcedWorld_ = worlds::parse(opt_.world, &forcedVariant_);
    if (camp) {
        const CampaignSong& first = campaign_.level(c.level);
        voyageRun_.start(&campaign_, &progress_, c.level, c.difficulty);
        for (int l = c.level; l < campaign_.levels(); l++) paths.push_back(campaign_.level(l).entry());
        fixed = first.level[c.difficulty];
        // (EASY and NORMAL slower than their velocities say, EXPERT, whose velocities stop at the top, 40, a little faster, MASTER too)
        speedMul_ = carddiff::voyageMultiplier(c.difficulty);
        if (opt_.world.empty() && !first.world.empty()) forcedWorld_ = worlds::parse(first.world, &forcedVariant_);
        int w, h;
        fbSize(w, h);
        menu_.prepareStreak(w, h); // (now, on the black: nothing to make in a break)
        std::printf("[campaign] a run from level %d (zone %d) on %s, best %d\n", c.level + 1, campaign_.zoneOf(c.level) + 1,
                    difficultyName(c.difficulty), voyageRun_.best());
    } else {
        lastFree_ = c;
        paths = c.playlist.empty() ? opt_.paths : std::vector<std::string>{c.playlist};
        if (!c.playlist.empty()) std::printf("[app] free play on %s\n", c.playlist.c_str());
        if (c.mode == FREE_FORTY) { diff = DIFF_EASY; fixed = 1.f; } // (one slow fall: EASY's level 1)
        speedMul_ = opt_.difficultyGiven && diff == opt_.difficulty ? opt_.speedMul : freePlayMultiplier(diff);
        freeDiff_ = diff;
        std::printf("[app] free play, %s, on %s (gravity x%.2f)\n", freemodes::name(c.mode), difficultyName(diff), speedMul_);
    }
    lib_.scan(paths);
    std::printf("[app] %zu songs found\n", lib_.size());
    if (lib_.empty() && !camp && menuEnabled_ && !canDownloadSongs()) { // (not LOADING for ever)
        toMenu(Menu::FREE, "NO SONG", "NONE OF ITS SONGS IS ON THE CONSOLE", true);
        return;
    }
    sceneCounter_++;
    lib_.prefetch(runSeed_ + sceneCounter_ * 7919);

    track_.reset();
    nextTrack_.reset();
    // (free play on MASTER: from the top level)
    game_.setStartLevel(camp ? 1 : c.difficulty == DIFF_MASTER ? Game::MAX_LEVEL : c.freeLevel);
    game_.setRunDifficulty(diff);
    game_.reset(runSeed_ ^ splitmix64(sceneCounter_));
    game_.setFixedLevel(fixed);
    startMode(camp ? FREE_JOURNEY : c.mode);
    lastLevel_ = game_.level();
    break_ = BREAK_OFF;
    breakT_ = 0;
    breakSkip_ = false;
    introAtStart_ = breaks_;
    R_.setBreak(Renderer::Break{});
    R_.setDim(false);
    if (slowWas_) R_.setBonus(false);
    slowWas_ = muffleWas_ = false;
    audio_.setMuffled(false, 0.3f);
    audio_.setSongGain(1.f, 0.3f);
    paused_ = wantSkip_ = songHeld_ = pauseOptions_ = false;
    audio_.setPaused(false);
    overTime_ = 0;
    levelToast_ = slowToast_ = quadToast_ = skipToast_ = seekToast_ = failedToast_ = 0;
    songTime_ = simSongTime_ = 0;
    trackAge_ = 0;
    rowAcc_ = 0;
    lastGravityTime_ = -1;
    gameRate_ = 1.f;
    bonusFall_ = 0.f;
    pace_ = -1;
    look_ = makeSongLook(nullptr, runSeed_ ^ splitmix64(sceneCounter_ * 31));
    int variant = -1;
    const int u = songWorld(&variant); // (apart: a call's arguments are worked out in any order, and the variant was read before it was drawn)
    changeWorld(u, variant, transitions::NEW_SCENE, true);
}

// The pause's RETRY: on the Voyage a new run from the level being played (the one left is over: its best score kept), as the
// debrief's RETRY LEVEL; in free play the same game from its start, on the same song.
void App::retryRun() {
    Menu::Choice c;
    std::shared_ptr<Track> song;
    if (mode_ == MODE_CAMPAIGN && voyageRun_.active()) {
        c.kind = Menu::Choice::PLAY_CAMPAIGN;
        c.level = voyageRun_.level();
        c.difficulty = voyageRun_.diff();
        const CampaignRun::End e = voyageRun_.end(game_.score(), game_.lines());
        std::printf("[campaign] retry: the run from level %d is over, %d points%s\n", e.from + 1, e.score, e.newBest ? ", a new best" : "");
        menu_.showLevel(c.level, c.difficulty);
    } else {
        c = lastFree_;
        if (c.kind != Menu::Choice::PLAY_FREE) { // (songs on the command line: no choice made in the menu)
            c.kind = Menu::Choice::PLAY_FREE;
            c.mode = opt_.mode;
                c.difficulty = opt_.difficulty;
            c.freeLevel = opt_.level;
            c.worlds = worldsOn_;
        }
        song = track_;
    }
    toMenu(c.kind == Menu::Choice::PLAY_CAMPAIGN ? Menu::CAMPAIGN : Menu::FREE);
    beginSession(c);
    nextTrack_ = song;
}

void App::toMenu(Menu::Screen s, const std::string& msg, const std::string& sub, bool bad) {
    endPace();
    std::printf("[app] menu%s%s (%.1f s)\n", msg.empty() ? "" : ": ", msg.c_str(), runTime_);
    songHeld_ = false;
    audio_.setPaused(false);
    audio_.play(nullptr); // the song fades out (still muffled after a game over)
    paused_ = false;
    lib_.clear();
    track_.reset();
    nextTrack_.reset();
    R_.setBreak(Renderer::Break{});
    R_.setDim(false);
    if (slowWas_) R_.setBonus(false);
    slowWas_ = muffleWas_ = false;
    break_ = BREAK_OFF;
    mode_ = MODE_MENU;
    menu_.open(s, msg, sub, bad);
}

// A Voyage level starts: its velocity and world, from the data.
void App::campaignSongStarted() {
    if (!voyageRun_.active()) return;
    const bool first = !run_.started;
    const int from = first ? voyageRun_.from() : voyageRun_.level() + 1, n = campaign_.levels();
    int l = -1;
    for (int i = from; i < n && l < 0; i++)
        if (track_->path.find(campaign_.level(i).id) != std::string::npos) l = i;
    if (l < 0) l = std::min(n - 1, from);
    run_.started = true;
    voyageRun_.levelStarted(l, game_.score(), game_.lines());
    const int diff = voyageRun_.diff();
    const CampaignSong& s = campaign_.level(l);
    run_.velTo = s.level[diff];
    const bool expert = expertRules(diff);
    if (first) { // the run's first song: a chill warm-up first
        run_.velFrom = std::max(1.f, run_.velTo * (expert ? WARMUP_VELOCITY_EXPERT : WARMUP_VELOCITY));
        run_.velRamp = expert ? WARMUP_SECONDS_EXPERT : WARMUP_SECONDS;
    } else { // (the velocities only climb: from the song before's)
        run_.velFrom = std::min(run_.velTo, campaign_.level(l - 1).level[diff]);
        run_.velRamp = expert ? NEXT_SONG_RAMP_SECONDS_EXPERT : NEXT_SONG_RAMP_SECONDS;
    }
    // (REFALL_ZONE_STACK=empty / keep: ZONE_EMPTIES_STACK the other way, to try it)
    static const char* stackEnv = std::getenv("REFALL_ZONE_STACK");
    static const bool empties = stackEnv ? std::strcmp(stackEnv, "empty") == 0 : ZONE_EMPTIES_STACK;
    if (!first && empties && campaign_.songOf(l) == 0) {
        game_.clearStack();
        std::printf("[campaign] a new zone: the stack emptied\n");
    }
    game_.setFixedLevel(run_.velFrom);
    lastLevel_ = game_.level();
    if (opt_.world.empty()) {
        forcedWorld_ = forcedVariant_ = -1;
        if (!s.world.empty()) forcedWorld_ = worlds::parse(s.world, &forcedVariant_);
    }
    std::printf("[campaign] level %d/%d (zone %d, %d/%d): %s, %s, velocity %.1f (%s)\n", l + 1, n, campaign_.zoneOf(l) + 1,
                campaign_.songOf(l) + 1, campaign_.zoneSize(campaign_.zoneOf(l)), s.title.c_str(),
                s.world.empty() ? "a picked world" : s.world.c_str(), s.level[diff], difficultyName(diff));
}

// The level was survived to its end: recorded as beaten, with the points scored during it.
void App::campaignSongSurvived() {
    if (!voyageRun_.active() || !run_.started || voyageRun_.survived()) return;
    voyageRun_.levelSurvived(game_.score(), game_.lines());
    std::printf("[campaign] level %d survived (%d points, %d lines so far)\n", voyageRun_.level() + 1, game_.score(), game_.lines());
}

void App::campaignEnd(RunEnd why, int score, int lines) {
    const int level = voyageRun_.level(), diff = voyageRun_.diff();
    const CampaignRun::End e = voyageRun_.end(score, lines);
    std::printf("[campaign] the run is over (%s): levels %d-%d on %s, %d survived, %d points, %d lines%s\n",
                why == RUN_OVER ? "game over" : why == RUN_COMPLETE ? "the voyage's end" : why == RUN_LEFT ? "left" : "no song", e.from + 1,
                e.last + 1, difficultyName(diff), e.survived, e.score, e.lines, e.newBest ? ", a new best" : "");
    const bool survived = e.survived > e.last - e.from; // (the level it stopped at)
    menu_.showLevel(survived && !e.complete ? e.last + 1 : e.last, diff); // the one to play next: where the run stopped, or the one after
    if (why == RUN_LEFT && e.survived == 0 && !(e.newBest && e.best > 0)) { // (nothing to tell)
        toMenu(Menu::CAMPAIGN);
        return;
    }
    Menu::Debrief d;
    d.end = why == RUN_OVER ? Menu::Debrief::OVER : why == RUN_COMPLETE ? Menu::Debrief::COMPLETE : Menu::Debrief::LEFT;
    d.score = e.score;
    d.lines = e.lines;
    d.difficulty = diff;
    d.newBest = e.newBest;
    d.best = e.best;
    d.from = e.from;
    d.last = e.last;
    d.lastSurvived = survived;
    if (why == RUN_NO_SONG) d.news = "COULD NOT LOAD " + text::upper(asciiFold(run_.failed));
    d.firsts = e.firsts;
    if (why == RUN_OVER) {
        d.retry.kind = Menu::Choice::PLAY_CAMPAIGN; // RETRY LEVEL: a new run from the level lost
        d.retry.difficulty = diff;
        d.retry.level = level;
    }
    toDebrief(d);
}

// A mode of free play's starts, on a game just reset: 40 LINES without the bonus, GARBAGE with its stack.
void App::startMode(int mode) {
    freeRun_.start(mode);
    goalA_ = 0;
    game_.setBonusAllowed(mode != FREE_FORTY);
    game_.setLevelHeld(freemodes::timed(mode)); // (against the clock: the same speed from one end to the other)
    if (mode == FREE_FORTY) game_.setFixedLevel(1.f);
    if (mode != FREE_GARBAGE) return;
    freemodes::layGarbage(game_, runSeed_ ^ splitmix64(sceneCounter_ * 101 + 7));
    goalLine_.make(); // (now, on the black)
}

// GARBAGE's line, over the game, going with it in a break.
void App::drawGoalLine(int w, int h, float dt) {
    if (mode_ != MODE_FREE || freeRun_.mode != FREE_GARBAGE) return;
    const bool there = break_ == BREAK_OFF && ending_ == END_NONE && track_ && !game_.over() && !(freeRun_.won && freeRun_.wonFor > freemodes::WON_FADE);
    const float to = there ? (paused_ ? 0.f : 1.f) : break_ == BREAK_IN ? smoothstepf(IN_SHOW, IN_END, breakT_) : 0.f;
    goalA_ = break_ == BREAK_IN || loop_.shotMode ? to : approach(goalA_, to, paused_ ? 25.f : 7.f, dt); // (gone under the pause menu, whose words stand there)
    if (ending_ != END_NONE) return; // (that frame is the world alone)
    const vec3 left = layout::cellPos(-0.5f, Game::H - freemodes::GOAL_ROWS - 0.5f), right = layout::cellPos(Game::W - 0.5f, Game::H - freemodes::GOAL_ROWS - 0.5f);
    const vec2 a = R_.project(left), b = R_.project(right);
    goalLine_.draw(a, b, (b.x - a.x) / Game::W, goalA_, freeRun_.won ? freeRun_.wonFor - 0.2f : -1.f, w, h);
}

// Free play's game over, from the menu, or a timed mode's run won.
void App::freeGameOver() {
    Menu::Debrief d;
    d.free = true;
    d.mode = freeRun_.mode;
    if (freemodes::timed(d.mode)) {
        d.won = freeRun_.won;
        d.time = freeRun_.hundredths();
        d.record = records_.best(d.mode, freeDiff_);
        d.newBest = d.won && records_.add(d.mode, freeDiff_, d.time, !opt_.autoplay || testPlay());
        d.pieces = freeRun_.pieces;
        d.lines = game_.lines();
        d.difficulty = freeDiff_;
        d.retry = lastFree_;
        std::printf("[app] %s %s: %s, %d pieces, %d lines%s\n", freemodes::name(d.mode), d.won ? "won" : "lost", freemodes::clock(d.time).c_str(), d.pieces, d.lines, d.newBest ? ", a new record" : "");
        toDebrief(d);
        return;
    }
    d.score = game_.lastScore();
    d.lines = game_.lines();
    d.last = game_.level();
    d.difficulty = freeDiff_;
    d.best = freeBest_[freeDiff_];
    d.newBest = d.best > 0 && d.score > d.best;
    freeBest_[freeDiff_] = std::max(d.best, d.score);
    d.retry = lastFree_;
    std::printf("[app] game over: %d points, %d lines, level %d on %s%s\n", d.score, d.lines, d.last, difficultyName(freeDiff_), d.newBest ? ", a new best" : "");
    toDebrief(d);
}

// The end of a run: back to the menu, on the debrief (then the Voyage's screen).
void App::toDebrief(const Menu::Debrief& d) {
    toMenu(d.free ? Menu::FREE : Menu::CAMPAIGN);
    menu_.openDebrief(d);
}

// ---- refall-voyage-viewer

VoyageViewer::Now App::viewerNow() const {
    VoyageViewer::Now n;
    n.current = track_ ? viewCur_ : -1;
    n.wanted = viewWant_;
    n.paused = paused_;
    if (track_) {
        n.time = songTime_;
        n.duration = track_->duration();
        n.an = &track_->analysis;
        n.plan = &plan_;
    }
    return n;
}

// The campaign's songs, the first one (--voyage-level, --zone) on its way, its world shown while it loads.
bool App::viewerStart() {
    if (campaign_.size() == 0) { std::fprintf(stderr, "[viewer] the campaign has no songs\n"); return false; }
    vv_ = std::make_unique<VoyageViewer>(&campaign_, opt_.difficulty);
    const int start = opt_.viewStage > 0 ? vv_->find(opt_.viewStage - 1, opt_.viewSong - 1) : opt_.viewSong <= vv_->count() ? opt_.viewSong - 1 : -1;
    if (start < 0) {
        std::fprintf(stderr, "[viewer] no zone %d level %d in %s\n", opt_.viewStage, opt_.viewSong, campaign_.source().c_str());
        return false;
    }
    std::printf("[viewer] %d songs (%s), velocities of %s\n", vv_->count(), campaign_.source().c_str(),
                difficultyName(opt_.difficulty));
    lib_.setShuffle(false);
    const std::string& u = vv_->song(start).s->world;
    forcedWorld_ = forcedVariant_ = -1;
    if (!u.empty()) forcedWorld_ = worlds::parse(u, &forcedVariant_);
    viewerJump(start);
    return true;
}

// Each frame: the overlay's keys, mouse and tour (paused: nothing moves), and the campaign's end starting it over.
void App::viewerFrame(float dt) {
    if (!vv_) return;
    if (track_) viewShotT_ += dt;
    // Test hook: REFALL_VIEWER_KEYS="T:COMMAND,..." gives the overlay a command (VoyageViewer::command) T seconds after the
    // first song started.
    static const auto keys = testList("REFALL_VIEWER_KEYS");
    for (auto& [t, k] : keys)
        if (viewShotT_ - dt < t && viewShotT_ >= t) { vv_->command(k); std::printf("[test] %.2f s: %s\n", viewShotT_, k.c_str()); }
    if (paused_) return;
    if (track_ && songFinished() && !nextTrack_ && !lib_.loading() && viewWant_ < 0) viewerJump(viewCur_ + 1);
    for (const VoyageViewer::Action& a : vv_->update(win_, input_, viewerNow(), dt)) {
        if (a.kind == VoyageViewer::Action::JUMP) viewerJump(a.index);
        else viewerSeek(a.time);
    }
}

// Plays song i: the one playing gives way as soon as it is ready (downloaded, decoded and analysed in the background,
// then the songs after it, in order).
void App::viewerJump(int i) {
    const int n = vv_->count();
    i = ((i % n) + n) % n;
    if (i == viewCur_ && viewWant_ < 0 && track_) { // the song playing: from its start
        viewerSeek(0);
        vv_->songStarted();
        return;
    }
    viewWant_ = i;
    wantSkip_ = true;
    if (nextTrack_ && vv_->indexOf(nextTrack_->path) == i) return;
    const std::string& id = vv_->song(i).s->id;
    if (!nextTrack_ && lib_.loading())
        for (const std::string& e : lib_.files())
            if (e.rfind("ytdl:" + id + "\t", 0) == 0 && youtubeEntryTitle(e) == lib_.loadingTitle()) return; // on its way
    lib_.clear();
    lib_.setOnce(true);
    std::vector<std::string> paths;
    for (int k = i; k < n; k++) paths.push_back(vv_->entry(k));
    lib_.scan(paths);
    nextTrack_.reset();
    lib_.prefetch(runSeed_);
    std::printf("[viewer] to stage %d song %d: %s\n", vv_->song(i).stage + 1, vv_->song(i).song + 1, vv_->song(i).s->title.c_str());
}

void App::viewerSeek(double t) {
    if (!track_) return;
    seekSong(std::clamp(t, 0.0, std::max(0.0, track_->duration() - 1.0)));
}

// A jump in the song: the scene is set to where it lands at once.
void App::seekSong(double t) {
    audio_.seek(t);
    songTime_ = simSongTime_ = t;
    pace_ = -1; // re-sync the beat-driven gravity
    lastGravityTime_ = -1;
    lastSeg_ = track_->analysis.segmentAt(t);
    if (plan_.phases.empty()) return;
    const int ph = plan_.phaseAt(t);
    dropSeg_ = -1; // (landing in a DROP hits, see update)
    if (ph == lastPhase_) return;
    lastPhase_ = ph;
    const ScenePhase& to = plan_.phases[ph];
    R_.setLevel(to.level, to.energy, 1.f, to.level >= 2 ? 1.f : 0.f);
}

// A song starts: its title, velocity and world, from the campaign.
void App::viewerSongStarted() {
    viewCur_ = vv_->indexOf(track_->path);
    if (viewCur_ < 0) viewCur_ = std::max(0, viewWant_);
    viewWant_ = -1;
    wantSkip_ = false;
    const VoyageViewer::Song& v = vv_->song(viewCur_);
    track_->title = v.s->title; // (a song no cached listing names would show its id)
    game_.setFixedLevel(v.s->level[opt_.difficulty]);
    lastLevel_ = game_.level();
    forcedWorld_ = forcedVariant_ = -1;
    if (!v.s->world.empty()) forcedWorld_ = worlds::parse(v.s->world, &forcedVariant_);
    vv_->songStarted();
    std::printf("[viewer] stage %d song %d: %s, %s, velocity %.1f\n", v.stage + 1, v.song + 1, v.s->title.c_str(),
                v.s->world.empty() ? "a picked world" : v.s->world.c_str(), v.s->level[opt_.difficulty]);
}

// --menu-shot: a menu screen, rendered offline, saved, then exit. --menu-clip: a video walking through the menus (a
// built-in key sequence, or REFALL_TEST_KEYS), then exit.
int App::runMenuShot() {
    if (opt_.menuDemo || !opt_.menuClip.empty()) {
        // made-up progress, in memory only (never saved): by default stages 1 and 2 cleared, stage 3 started;
        // "normal-done": every stage cleared on NORMAL
        progress_ = Progress{};
        progress_.setCampaign(&campaign_); // (its songs resolved: a stage whose songs are all beaten counts)
        playlists_.demo();
        if (opt_.menuDemoKind == "normal-done") {
            // every stage cleared on NORMAL (every song beaten), the first five on EASY (songs of the sixth beaten),
            // nothing on HARD
            for (int s = 0; s < campaign_.size(); s++) {
                const int n = (int)campaign_.stages()[s].songs.size();
                int run = 0, runLines = 0;
                for (int k = 0; k < n; k++) {
                    const int pts = 7400 + s * 860 + ((s * 7 + k * 13) % 9) * 310;
                    const int ln = 26 + s * 2 + ((s * 5 + k * 11) % 7) * 3; // a song is a few minutes: ~25-60 lines
                    progress_.setBeaten(s, k, DIFF_NORMAL, pts, ln);
                    run += pts;
                    runLines += ln;
                    if (s < 6) progress_.setBeaten(s, k, DIFF_EASY, pts * 3 / 4, ln - 4);
                }
                progress_.setCleared(s, DIFF_NORMAL, run, runLines);
                if (s < 5) progress_.setCleared(s, DIFF_EASY, run * 3 / 4, runLines - 4 * n);
            }
        } else if (opt_.menuDemoKind == "start" || opt_.menuDemoKind == "middle" || opt_.menuDemoKind == "late") {
            // nothing yet; six stages cleared and the seventh begun; thirteen and the fourteenth
            const int done = opt_.menuDemoKind == "start" ? 0 : opt_.menuDemoKind == "middle" ? 6 : 13;
            for (int s = 0; done > 0 && s <= done && s < campaign_.size(); s++) {
                const int n = (int)campaign_.stages()[s].songs.size(), upTo = s < done ? n : std::min(n, 2);
                int run = 0, runLines = 0;
                for (int k = 0; k < upTo; k++) {
                    const int pts = 7400 + s * 860 + ((s * 7 + k * 13) % 9) * 310, ln = 26 + s * 2 + ((s * 5 + k * 11) % 7) * 3;
                    progress_.setBeaten(s, k, DIFF_NORMAL, pts, ln);
                    if (s < done / 2) progress_.setBeaten(s, k, DIFF_HARD, pts + 1900, ln + 6);
                    run += pts;
                    runLines += ln;
                }
                if (s >= done) continue;
                progress_.setCleared(s, DIFF_NORMAL, run, runLines);
                if (s < done / 2) progress_.setCleared(s, DIFF_HARD, run + 7600, runLines + 24);
            }
        } else {
            // (as many songs as the data's stages have)
            const int pts[5] = {8210, 9420, 10020, 9900, 10690}, ln[5] = {31, 36, 38, 35, 42};
            for (int s = 0; s < 2 && s < campaign_.size(); s++) {
                const int n = (int)campaign_.stages()[s].songs.size();
                int run = 0, runLines = 0, runE = 0, runLinesE = 0;
                for (int k = 0; k < n; k++) {
                    const int i = (k + 2 * s) % 5, p = pts[i] + 1300 * s, l = ln[i] + 4 * s;
                    progress_.setBeaten(s, k, DIFF_NORMAL, p, l);
                    run += p; runLines += l;
                    if (s == 0) { progress_.setBeaten(s, k, DIFF_EASY, p - 2100, l - 6); runE += p - 2100; runLinesE += l - 6; }
                }
                progress_.setCleared(s, DIFF_NORMAL, run, runLines);
                if (s == 0) progress_.setCleared(s, DIFF_EASY, runE, runLinesE);
            }
            if (campaign_.size() > 2)
                for (int k = 0; k < 2 && k < (int)campaign_.stages()[2].songs.size(); k++)
                    progress_.setBeaten(2, k, DIFF_NORMAL, k ? 9870 : 11240, k ? 37 : 40);
            progress_.setBeaten(0, 0, DIFF_HARD, 12650, 44);
        }
    }
    // (the menu moves with its music: heard from its start, as a clip's sound)
    if (const std::string path = menuMusicPath(); !path.empty())
        if (auto pcm = decodeAudio16(path, 22050)) menu_.setBeat(MenuBeat::listen(*pcm, 22050));
    if ((opt_.menuDemo || !opt_.menuClip.empty()) && opt_.menuDemoKind != "start") { // (and its best runs)
        const bool done = opt_.menuDemoKind == "normal-done" || opt_.menuDemoKind == "late";
        progress_.setRun(DIFF_NORMAL, {done ? 214380 : 71260, done ? 690 : 268, 0, done ? 19 : 7});
        progress_.setRun(DIFF_EASY, {done ? 103920 : 29140, done ? 371 : 118, 0, done ? 11 : 4});
        if (!done) progress_.setRun(DIFF_HARD, {15870, 57, 0, 1});
    }
    menu_.init(&campaign_, &progress_);
    const std::string& sc = opt_.menuScreen;
    menu_.open(sc == "campaign" || sc.rfind("debrief", 0) == 0 ? Menu::CAMPAIGN : sc == "free" ? Menu::FREE
               : sc == "slots" ? Menu::SLOTS : sc == "options" ? Menu::OPTIONS : sc == "handling" ? Menu::HANDLING : sc == "graphics" ? Menu::GRAPHICS : sc == "experience" ? Menu::EXPERIENCE : sc == "menu" ? Menu::MENU : sc == "voyages" ? Menu::VOYAGES : Menu::TITLE);
    if (sc == "free" && opt_.levelGiven) menu_.setFreeLevel(opt_.level, true); // (the level's row in focus)
    // The debriefs, of made-up runs on NORMAL that end as the game's do, then the Voyage's screen with what they opened:
    // debrief-over (a game over, nothing new), debrief-first (levels beaten for the first time),
    // debrief-new (a new best), debrief-clear (left after 4 levels survived), debrief-long (30 levels),
    // debrief-all (all 60), debrief-complete (the voyage's last level survived), debrief-free (free play's)
    const auto demoRun = [&](int from, int survived, RunEnd why, bool good) {
        voyageRun_.start(&campaign_, &progress_, from, DIFF_NORMAL);
        run_ = Run{};
        int score = 0, lines = 0;
        for (int l = from; l < campaign_.levels() && l < from + survived + (why == RUN_OVER); l++) {
            voyageRun_.levelStarted(l, score, lines);
            score += good ? 13100 + 230 * (l % 7) : 6200 + 230 * (l % 7);
            lines += 41 + l % 5;
            if (l < from + survived) voyageRun_.levelSurvived(score, lines);
        }
        menu_.setCampaignDifficulty(DIFF_NORMAL);
        campaignEnd(why, score, lines);
    };
    if (campaign_.size() > 3) {
        const int third = campaign_.levelAt(2);
        if (sc == "debrief-over") demoRun(1, 5, RUN_OVER, false);
        else if (sc == "debrief-first") demoRun(7, 5, RUN_OVER, false);
        else if (sc == "debrief-new") demoRun(third, 6, RUN_OVER, true);
        else if (sc == "debrief-clear") demoRun(third, campaign_.zoneSize(2), RUN_LEFT, false);
        else if (sc == "debrief-long") demoRun(4, 30, RUN_OVER, true);
        else if (sc == "debrief-all") demoRun(0, campaign_.levels(), RUN_COMPLETE, true);
        else if (sc == "debrief-complete") demoRun(campaign_.levels() - 7, campaign_.levels(), RUN_COMPLETE, true);
        else if (sc == "debrief-free") {
            Menu::Debrief d;
            d.free = true;
            d.score = 42680; d.lines = 173; d.last = 9; d.difficulty = DIFF_HARD; d.best = 51240;
            d.retry.kind = Menu::Choice::PLAY_FREE;
            menu_.openDebrief(d);
        }
    }
    if (opt_.menuLevel > 0) menu_.showLevel(std::min(opt_.menuLevel, campaign_.levels()) - 1, DIFF_NORMAL);
    menu_.setPlaylists(&playlists_);
    if (std::getenv("REFALL_MENU_INTRO") && sc == "title") menu_.startIntro(); // (the opening, as on a first launch)
    if (const char* t = std::getenv("REFALL_TEST_TOUCH")) { // "PX,SHARE,LEFT": as on a phone, PX pixels to a CSS one, the pad under that share of the height, or left of that one of the width
        float px = 0.f, share = 1.f, left = 0.f;
        std::sscanf(t, "%f,%f,%f", &px, &share, &left);
        menu_.setTouch(px);
        layout::touchPx = px;
        layout::area = share;
        layout::menuLeft = left;
        menu_.setPlaylists(nullptr); // (as on the web)
    }
    int w, h;
    fbSize(w, h);
    if (!opt_.menuClip.empty()) {
        // the walk: the Voyage, from the whole of it to a level, a few levels, one farther on, the difficulties, all of it again;
        // then free play: a difficulty, the playlists, a playlist link typed and read
        static const std::pair<double, const char*> WALK[] = {
            {1.2, "down"}, {1.9, "up"}, {2.7, "ok"}, {3.8, "ok"}, {8.6, "left"}, {9.2, "left"}, {9.8, "left"}, {10.9, "last"},
            {12.0, "right"}, {12.8, "ok"}, {13.8, "last"}, {14.8, "alt"}, {15.8, "alt"}, {16.4, "alt"}, {17.0, "alt"}, {17.6, "alt"},
            {19.0, "up"}, {20.6, "down"}, {21.3, "ok"}, {23.0, "back"}, {24.0, "back"}, {24.6, "down"}, {25.0, "ok"}, {25.8, "left"},
            {26.3, "down"}, {26.7, "right"}, {27.1, "right"}, {27.5, "right"}, {27.9, "ok"}, {30.8, "enter"}, {32.6, "up"}};
        const double END = std::getenv("REFALL_MENU_CLIP_SECONDS") ? std::atof(std::getenv("REFALL_MENU_CLIP_SECONDS")) : 34.5;
        std::vector<std::pair<double, std::string>> keys = testList("REFALL_TEST_KEYS");
        if (keys.empty() && sc.rfind("debrief", 0) != 0) { // (a debrief's clip: its animation, no key)
            for (auto& [t, k] : WALK) keys.push_back({t, k});
            const std::string link = "youtube.com/playlist?list=PLPWC9IDC1n_Q";
            for (size_t i = 0; i < link.size(); i++) keys.push_back({28.2 + i * 0.05, "type:" + link.substr(i, 1)});
        }
        std::string ff = std::getenv("REFALL_FFMPEG") ? std::getenv("REFALL_FFMPEG") : platform::findExecutable("ffmpeg");
        if (ff.empty()) { std::fprintf(stderr, "[clip] ffmpeg not found\n"); return 1; }
        char spec[160];
        std::snprintf(spec, sizeof(spec), " -y -loglevel error -f rawvideo -pix_fmt rgb24 -s %dx%d -r 60 -i - ", w, h);
        const std::string cmd = platform::quoteArg(ff) + spec + "-vf vflip " +
                                std::string(headless_ && headless::nvidia() ? "-c:v h264_nvenc -preset p5 -rc vbr -cq 23 -b:v 0 -maxrate 6M -bufsize 12M"
                                                                            : "-c:v libx264 -preset medium -crf 20 -maxrate 6M -bufsize 12M") +
                                " -pix_fmt yuv420p -movflags +faststart " + platform::quoteArg(opt_.menuClip);
        FILE* pipe = platform::openWrite(cmd);
        if (!pipe) { std::fprintf(stderr, "[clip] could not start ffmpeg\n"); return 1; }
        static const std::pair<const char*, Action> NAMES[] = {{"up", A_UI_UP}, {"down", A_UI_DOWN}, {"left", A_UI_LEFT},
            {"right", A_UI_RIGHT}, {"ok", A_UI_OK}, {"back", A_UI_BACK}, {"enter", A_UI_ENTER}, {"alt", A_UI_ALT},
            {"prev", A_UI_PREV}, {"next", A_UI_NEXT}, {"last", A_UI_LAST}, {"all", A_UI_ALL}, {"beat", A_UI_BEAT}, {"del", A_UI_DELETE}, {"cw", A_CW}, {"hard", A_HARD}};
        std::vector<unsigned char> px((size_t)w * h * 3);
        const int frames = (int)(END * 60);
        // its sound: the menu's song and its small sounds, mixed by the game's own mixer (--mute: none)
        std::vector<float> sound;
        bool leaving = false; // (a level started in the clip's last seconds or before a run's debrief: the song leaves, as it does then)
        const std::string songPath = opt_.mute || !opt_.menuMusic ? std::string() : menuMusicPath();
        if (!songPath.empty()) audio_.setBed(decodeAudio16(songPath, audio_.sampleRate()));
        const unsigned block = audio_.sampleRate() / 60;
        // the menu's frame cost: CPU (update + drawing calls) and GPU (a timer query around the drawing)
        GLuint gpuQ = 0;
        glGenQueries(1, &gpuQ);
        double cpuSum = 0, cpuMax = 0, gpuSum = 0, gpuMax = 0, wallSum = 0, navMax = 0, lastKey = -10;
        for (int f = 0; f < frames; f++) {
            const double t0 = f / 60.0, t1 = (f + 1) / 60.0;
            input_.testFrame();
            input_.setHandling(menu_.handling());
            input_.setFall(Menu::TRY_FALL);
            testHolds(keys, t0, 1.f / 60.f, input_);
            for (auto& [t, k] : keys)
                if (t >= t0 && t < t1) {
                    if (k.rfind("type:", 0) == 0) input_.testType(k.substr(5));
                    if (k == "run") demoRun(progress_.nextLevel(DIFF_NORMAL), 1, RUN_OVER, true); // (a made-up run from the level to beat, one survived: its debrief)
                    if (k == "run6") demoRun(campaign_.levelAt(2), 6, RUN_OVER, true); // (six survived)
                    if (k == "leave") leaving = true;
                    for (auto& [n, a] : NAMES)
                        if (k == n) input_.testPress(a);
                }
            menu_.setBeatTime(sound.empty() || songPath.empty() ? t0 : audio_.bedPosition(), 1.f);
            const auto c0 = std::chrono::steady_clock::now();
            const Menu::Choice c = menu_.update(input_, 1.f / 60.f);
            if (menu_.takeCut()) input_.cutShift();
            (void)c; // a choice (PLAY) is not followed: the walk stays in the menus
            if (!opt_.mute) playMenuSounds(t0);
            if (menu_.screen() == Menu::DEBRIEF) leaving = false;
            const bool silent = leaving || menu_.screen() == Menu::DEBRIEF;
            if (!silent && audio_.bedGain() <= 0.f) audio_.rewindBed();
            audio_.setBedGain(silent ? 0.f : MENU_MUSIC_GAIN, silent ? 0.8f : 1.5f);
            sound.resize(sound.size() + block * 2);
            audio_.renderOffline(sound.data() + sound.size() - block * 2, block);
            double cpu = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - c0).count();
            // a playlist being read: the video waits for it (up to 30 s)
            for (int i = 0; i < 1500 && menu_.fetching() && !menu_.fetchDone(); i++)
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            const auto c1 = std::chrono::steady_clock::now();
            glBeginQuery(GL_TIME_ELAPSED, gpuQ);
            menu_.render(w, h);
            glEndQuery(GL_TIME_ELAPSED);
            cpu += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - c1).count();
            if (std::getenv("REFALL_MENU_FINISH")) { // software renderers: the frame's whole cost as wall time
                glFinish();
                wallSum += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - c1).count();
            }
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
            GLuint64 ns = 0;
            glGetQueryObjectui64v(gpuQ, GL_QUERY_RESULT, &ns);
            const double gpu = ns / 1e6;
            cpuSum += cpu; gpuSum += gpu;
            cpuMax = std::max(cpuMax, cpu); gpuMax = std::max(gpuMax, gpu);
            for (auto& [t, k] : keys)
                if (t < t1) lastKey = std::max(lastKey, t);
            if (t0 - lastKey < 0.6) navMax = std::max(navMax, std::max(cpu, gpu)); // a frame right after a key: navigating
            if (std::getenv("REFALL_MENU_SLOW") && std::max(cpu, gpu) > 30.0) std::printf("[menu] slow frame %d (%.2f s): CPU %.1f ms, GPU %.1f ms\n", f, t0, cpu, gpu);
            std::fwrite(px.data(), 1, px.size(), pipe);
        }
        glDeleteQueries(1, &gpuQ);
        std::printf("[menu] %d frames at %dx%d: CPU %.2f ms on average (max %.1f), GPU %.2f ms on average (max %.1f)\n", frames, w, h,
                    cpuSum / frames, cpuMax, gpuSum / frames, gpuMax);
        if (wallSum > 0) std::printf("[menu] drawing with glFinish: %.2f ms on average\n", wallSum / frames);
        std::printf("[menu] worst frame while navigating (within 0.6 s of a key): %.1f ms\n", navMax);
        int rc = platform::closeRead(pipe);
        if (rc == 0 && !opt_.mute) { // the sound laid in, the picture kept as it is
            const std::string raw = opt_.menuClip + ".f32", mixed = opt_.menuClip + ".sound.mp4";
            std::ofstream(raw, std::ios::binary).write((const char*)sound.data(), (std::streamsize)(sound.size() * sizeof(float)));
            std::snprintf(spec, sizeof(spec), " -f f32le -ar %u -ac 2 -i ", audio_.sampleRate());
            FILE* mux = platform::openWrite(platform::quoteArg(ff) + " -y -loglevel error -i " + platform::quoteArg(opt_.menuClip) + spec + platform::quoteArg(raw) +
                                            " -c:v copy -c:a aac -b:a 256k -movflags +faststart " + platform::quoteArg(mixed));
            rc = mux ? platform::closeRead(mux) : 1;
            std::error_code ec;
            if (rc == 0) fs::rename(mixed, opt_.menuClip, ec);
            if (!std::getenv("REFALL_MENU_SOUNDS_LOG")) fs::remove(raw, ec); // (testing: the mix kept)
        }
        std::printf("[clip] %s %s (%.0f s)\n", rc == 0 ? "wrote" : "FAILED", opt_.menuClip.c_str(), END);
        if (headless_) headless::shutdown();
        return rc == 0 ? 0 : 1;
    }
    // REFALL_TEST_KEYS="T:KEY,...": keys pressed before the shot (it is taken 1.5 s after the last one)
    {
        const auto keys = testList("REFALL_TEST_KEYS");
        double end = 0.2;
        for (auto& [t, k] : keys) end = std::max(end, t + 1.5);
        static const std::pair<const char*, Action> NAMES[] = {{"up", A_UI_UP}, {"down", A_UI_DOWN}, {"left", A_UI_LEFT},
            {"right", A_UI_RIGHT}, {"ok", A_UI_OK}, {"back", A_UI_BACK}, {"enter", A_UI_ENTER}, {"alt", A_UI_ALT},
            {"prev", A_UI_PREV}, {"next", A_UI_NEXT}, {"last", A_UI_LAST}};
        const int frames = std::max({12, (int)(end * 60), (int)std::lround(opt_.menuTime * 60)});
        for (int f = 0; f < frames; f++) {
            const double t0 = f / 60.0, t1 = (f + 1) / 60.0;
            input_.testFrame();
            testHolds(keys, t0, 1.f / 60.f, input_);
            for (auto& [t, k] : keys)
                if (t >= t0 && t < t1)
                    for (auto& [n, a] : NAMES)
                        if (k == n) input_.testPress(a);
            menu_.setBeatTime(t0 + 20.0, 1.f);
            menu_.update(input_, 1.f / 60.f);
            if (keys.empty() && f < frames - 1) continue; // (a plain shot: only its last frame needs drawing)
            menu_.render(w, h);
        }
    }
    glFinish();
    const bool ok = menu_.screenshot(opt_.menuShot, w, h);
    std::printf("[shot] %s%s\n", opt_.menuShot.c_str(), ok ? "" : " FAILED");
    if (headless_) headless::shutdown();
    else { input_.stop(); glfwDestroyWindow(win_); glfwTerminate(); }
    return ok ? 0 : 1;
}

static void viewerUsage() {
    std::printf(
        "usage: refall-voyage-viewer [campaign] [options]\n"
        "  a campaign reviewed: its songs in their worlds, the computer playing; the overlay (Tab / H) shows\n"
        "  the songs by zone and the song's sections, and its tour plays each section a few seconds (Space)\n"
        "  campaign             a campaign .tsv, or a custom voyage (its id or title); default: the main campaign\n"
        "  --difficulty D       the velocities played: easy, normal (default), hard, expert or master\n"
        "  --voyage-level N     start on that level (default 1); or --zone Z --song K\n"
        "  --size WxH           window size (default 1600x900)\n"
        "  --fullscreen         start fullscreen\n"
        "  --mute               no sound\n"
        "  --shot OUT.png       save the viewer --shot-after SEC (default 8) into the first song, then exit (testing)\n"
        "keys: Space tour, Left/Right seek 10 s, [ ] previous/next section, Up/Down song, Page Up/Down zone,\n"
        "  Tab / H the overlay, a click on a card plays its song, on the timeline seeks; Esc pause, F fullscreen\n");
}

// refall-voyage-viewer's command line.
static int viewerMain(int argc, char** argv) {
    Options o;
    o.viewer = o.autoplay = true;
    o.difficulty = DIFF_NORMAL;
    std::string camp;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        if (a == "-h" || a == "--help") { viewerUsage(); return 0; }
        else if (a == "--difficulty" && i + 1 < argc) {
            if (!parseDifficulty(argv[++i], &o.difficulty, &o.speedMul)) {
                std::fprintf(stderr, "unknown difficulty '%s': easy, normal, hard, expert or master\n", argv[i]);
                return 1;
            }
        }
        else if ((a == "--zone" || a == "--stage") && i + 1 < argc) o.viewStage = std::atoi(argv[++i]);
        else if (a == "--song" && i + 1 < argc) o.viewSong = std::atoi(argv[++i]);
        else if (a == "--voyage-level" && i + 1 < argc) { o.viewStage = 0; o.viewSong = std::atoi(argv[++i]); }
        else if (a == "--size" && i + 1 < argc) std::sscanf(argv[++i], "%dx%d", &o.width, &o.height);
        else if (a == "--fullscreen") o.fullscreen = true;
        else if (a == "--mute") o.mute = true;
        else if (a == "--seed" && i + 1 < argc) o.seed = std::stoull(argv[++i]);
        else if (a == "--shot" && i + 1 < argc) o.viewShot = argv[++i];
        else if (a == "--shot-after" && i + 1 < argc) o.viewShotAfter = std::stof(argv[++i]);
        else if (a.rfind("--", 0) == 0) { std::fprintf(stderr, "unknown option %s (--help lists them)\n", a.c_str()); return 1; }
        else camp = a;
    }
    if (!camp.empty()) {
        std::error_code ec;
        if (fs::is_regular_file(camp, ec)) {
            o.campaignPath = camp;
        } else { // a custom voyage, by its id or its title
            VoyageStore vs;
            vs.load(VoyageStore::defaultDir(""));
            auto low = [](std::string x) { for (char& c : x) c = (char)std::tolower((unsigned char)c); return x; };
            for (const CustomVoyage& v : vs.list())
                if (v.id == camp || low(v.title) == low(camp)) o.campaignPath = vs.campaignPath(v.id);
            if (o.campaignPath.empty()) {
                std::fprintf(stderr, "no campaign file or voyage named '%s'\n", camp.c_str());
                return 1;
            }
        }
    }
    App app(o);
    const int rc = app.run();
    std::fflush(stdout);
    std::_Exit(rc); // (background downloads aren't waited for)
}

// The game, its command line read (on the web: once the player's folders are there).
static int start(int argc, char** argv) {
#ifdef REFALL_VOYAGE_VIEWER
    return viewerMain(argc, argv);
#endif
    Options o;
    bool freePlay = false;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help") { usage(); return 0; }
        else if (a == "--autoplay") o.autoplay = true;
        else if (a == "--cheat-skip") o.cheatSkip = true;
        else if (a == "--mute") o.mute = true;
        else if (a == "--shuffle") o.shuffle = true; // the default; kept for older command lines
        else if (a == "--in-order") o.shuffle = false;
        else if (a == "--fullscreen") o.fullscreen = true;
        else if (a == "--hidden") o.hidden = true;
        else if (a == "--list") {
            for (int k = 0; k < worlds::count(); k++) {
                const WorldEntry& e = worlds::entry(k);
                std::printf("%-10s %s%s\n", e.name, e.blurb, e.hidden ? " (test, never picked)" : "");
                for (size_t v = 0; v < e.variants.size(); v++) std::printf("  %s:%s\n", e.name, e.variants[v].c_str());
            }
            return 0;
        }
        else if (a == "--drop-indicator") o.dropFrame = true;
        else if (a == "--no-drop-blocks") o.dropBlocks = false;
        else if (a == "--stream") o.stream = o.hidden = true;
        else if (a == "--seed" && i + 1 < argc) o.seed = std::stoull(argv[++i]);
        // (the worlds were called universes, and scenes before that: older command lines still work)
        else if ((a == "--world" || a == "--universe" || a == "--scene") && i + 1 < argc) o.world = argv[++i];
        else if (a == "--world-on-peak" || a == "--universe-on-peak") o.worldOnPeak = true;
        else if (a == "--to" && i + 1 < argc) o.toWorld = argv[++i];
        else if (a == "--transition" && i + 1 < argc) o.transition = argv[++i];
        else if (a == "--transition-shots" && i + 2 < argc) {
            o.transitionShots = argv[++i];
            o.transitionShotCount = std::max(1, std::atoi(argv[++i]));
            o.shotPrefix = o.transitionShots;
            o.shotCount = 1;
        }
        else if (a == "--size" && i + 1 < argc) std::sscanf(argv[++i], "%dx%d", &o.width, &o.height);
        else if (a == "--shots" && i + 2 < argc) { o.shotPrefix = argv[++i]; o.shotCount = std::atoi(argv[++i]); }
        else if (a == "--phase-shots" && i + 1 < argc) { o.shotPrefix = argv[++i]; o.shotCount = 99; o.phaseShots = true; }
        else if (a == "--shot-time" && i + 1 < argc) o.shotTime = std::stof(argv[++i]);
        else if (a == "--review-shot" && i + 1 < argc) { o.reviewPath = argv[++i]; o.shotPrefix = o.reviewPath; o.shotCount = 1; }
        else if (a == "--review-level" && i + 1 < argc) o.reviewLevel = std::atoi(argv[++i]);
        else if (a == "--clip" && i + 1 < argc) o.clipPath = argv[++i];
        else if (a == "--clip-at" && i + 1 < argc) o.clipAt = std::stof(argv[++i]);
        else if (a == "--clip-break") o.clipBreak = true;
        else if (a == "--clip-before" && i + 1 < argc) o.clipBefore = std::stof(argv[++i]);
        else if (a == "--clip-after" && i + 1 < argc) o.clipAfter = std::stof(argv[++i]);
        else if (a == "--analysis" && i + 1 < argc) { o.analysisPath = argv[++i]; o.mute = true; }
        else if (a == "--free") freePlay = true;
        else if (a == "--40-lines" || a == "--40l" || a == "--garbage" || a == "--nonstop") { // (--free --mode 40, --free --mode garbage)
            freePlay = o.modeGiven = true;
            o.mode = a == "--garbage" ? FREE_GARBAGE : a == "--nonstop" ? FREE_NONSTOP : FREE_FORTY;
        }
        else if (a == "--difficulty" && i + 1 < argc) {
            if (!parseDifficulty(argv[++i], &o.difficulty, &o.speedMul)) {
                std::fprintf(stderr, "unknown difficulty '%s': easy, normal, hard, expert, master or a multiplier (e.g. 0.7)\n", argv[i]);
                return 1;
            }
            o.difficultyGiven = true;
        }
        else if (a == "--mode" && i + 1 < argc) {
            if (!freemodes::parse(argv[++i], &o.mode)) {
                std::fprintf(stderr, "unknown mode '%s': journey, nonstop, 40 or garbage\n", argv[i]);
                return 1;
            }
            o.modeGiven = true;
        }
        else if ((a == "--worlds" || a == "--universes") && i + 1 < argc) o.worlds = argv[++i];
        else if (a == "--level" && i + 1 < argc) {
            o.level = std::atoi(argv[++i]);
            if (o.level < 1 || o.level > Game::MAX_LEVEL) {
                std::fprintf(stderr, "--level: a level from 1 to %d\n", (int)Game::MAX_LEVEL);
                return 1;
            }
            o.levelGiven = true;
        }
        else if ((a == "--zone" || a == "--stage") && i + 1 < argc) o.stage = argv[++i]; // (--stage: its former name)
        else if (a == "--voyage-level" && i + 1 < argc) o.stage = std::string("L") + argv[++i];
        else if (a == "--campaign" && i + 1 < argc) o.campaignPath = argv[++i];
        else if (a == "--progress" && i + 1 < argc) o.progressPath = argv[++i];
        else if (a == "--playlists" && i + 1 < argc) o.playlistsPath = argv[++i];
        else if (a == "--menu-shot" && i + 1 < argc) o.menuShot = argv[++i];
        else if (a == "--menu-clip" && i + 1 < argc) o.menuClip = argv[++i];
        else if (a == "--menu-demo") {
            o.menuDemo = true;
            if (i + 1 < argc)
                for (const char* k : {"normal-done", "start", "middle", "late"}) // (how far the made-up voyage went)
                    if (std::string(argv[i + 1]) == k) { o.menuDemoKind = argv[++i]; break; }
        }
        else if (a == "--no-menu-music") o.menuMusic = false;
        else if (a == "--menu-screen" && i + 1 < argc) o.menuScreen = argv[++i];
        else if (a == "--menu-level" && i + 1 < argc) o.menuLevel = std::atoi(argv[++i]);
        else if (a == "--menu-time" && i + 1 < argc) o.menuTime = std::stof(argv[++i]);
        else o.paths.push_back(a);
    }
    // --clip with a timed mode: the run as it is played, on a simulated clock, the computer at the pieces
    if (!o.clipPath.empty() && freemodes::timed(o.mode) && o.clipAt < 0.f && !o.clipBreak) {
        o.runClip = std::exchange(o.clipPath, "");
        o.autoplay = true;
#ifdef _WIN32
        _putenv_s("REFALL_TEST_PLAY", "1");
#else
        setenv("REFALL_TEST_PLAY", "1", 1);
#endif
    }
    if (freemodes::timed(o.mode) && o.mode == FREE_FORTY && !o.difficultyGiven) { o.difficulty = DIFF_EASY; o.speedMul = freePlayMultiplier(DIFF_EASY); }
    // The title screen when the game is started for play with no songs; songs on the command line, --free and the
    // offline renders play straight away (free play), --zone and --voyage-level a Voyage run.
    const bool offline = !o.shotPrefix.empty() || !o.clipPath.empty() || !o.analysisPath.empty() || !o.reviewPath.empty() ||
                         !o.transitionShots.empty();
    // (--mode with --free or songs: such a run straight away, the menu behind it)
    const bool direct = o.modeGiven && (freePlay || !o.paths.empty() || !o.runClip.empty());
    o.menuEnabled = !offline && ((!freePlay && o.paths.empty()) || direct) && o.menuShot.empty() && o.menuClip.empty();
    o.menu = o.menuEnabled && o.stage.empty() && !direct;
    o.keptOptions = !offline && o.menuShot.empty() && o.menuClip.empty() && o.runClip.empty();
    if (!o.world.empty() && !worlds::check(o.world)) return 1;
    if (!o.toWorld.empty() && !worlds::check(o.toWorld)) return 1;
    // No songs given: the default playlist (free play: the chillout one)
    if (o.paths.empty()) o.paths.push_back(freePlay ? CHILL_PLAYLIST : DEFAULT_PLAYLIST);
#ifdef REFALL_WEB
    (new App(o))->run(); // (kept: the browser calls its frames once this returns)
    return 0;
#endif
    App app(o);
    int rc = app.run();
#ifdef REFALL_XBOX
    xboxScreen120(false);
#endif
    // Exit now: don't wait for background downloads/analysis (an unfinished download resumes next time).
    std::fflush(stdout);
    std::_Exit(rc);
}

#ifdef REFALL_XBOX
int refallMain(int argc, char** argv) { // (called by xbox/start.cpp)
#else
int main(int argc, char** argv) {
#endif
    g_startTime = std::chrono::steady_clock::now();
#ifndef REFALL_XBOX // (there since its own start, xbox/start.cpp)
    platform::standaloneStart();
#endif
    platform::lineBufferStdout();
#ifdef REFALL_WEB
    // the player's folders first, filled from IndexedDB in the background: the game starts once they are
    static std::vector<std::string> args(argv, argv + argc);
    web::mountStorage([] {
        static std::vector<char*> av;
        for (std::string& a : args) av.push_back(a.data());
        av.push_back(nullptr);
        start((int)args.size(), av.data());
    });
    return 0;
#endif
    return start(argc, argv);
}
