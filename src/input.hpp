#pragma once

// Unified keyboard / gamepad input. Both always work; the "active" device (the one used last)
// decides which control hints are shown. Gamepads are detected at startup and hot-plugged.
#include "gamepad_apple.hpp"
#include "handling.hpp"

#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

struct GLFWwindow;

enum Action {
    A_LEFT, A_RIGHT, A_SOFT, A_HARD, A_CW, A_CCW, A_HOLD,
    A_BONUS,                 // slow-motion bonus: V / E, gamepad triggers (ZL / ZR, LT / RT)
    A_PAUSE, A_NEXT_SONG, A_NEW_SCENE, A_FULLSCREEN, A_QUIT, A_HUD,
    A_SEEK_BACK, A_SEEK_FWD, // Ctrl+Shift+Left/Right: seek in the song (testing)
    A_DEBUG_LEVEL,           // L: jump to the next level (debugging)
    A_DEBUG_BONUS,           // B: fill the bonus gauge (testing the slow-motion effects)
    A_CHEAT_SKIP,            // S with --cheat-skip: complete the song (testing; S is then no soft drop)
    // Menus: arrows / D-pad / stick (with auto-repeat), Enter / Space / A / Start, Esc / Backspace / B.
    A_UI_UP, A_UI_DOWN, A_UI_LEFT, A_UI_RIGHT, A_UI_OK, A_UI_BACK,
    // Text fields: Enter alone (Space types a space), Backspace (with auto-repeat), Delete, Ctrl+V.
    A_UI_ENTER, A_UI_ERASE, A_UI_DELETE, A_UI_PASTE,
    A_UI_PREV, A_UI_NEXT, A_UI_LAST, // the voyage's: ten levels back, on, in the whole of it (Page Up / Down, the bumpers), the level to beat (End, Y)
    A_UI_ALT, // the menu's second action (the next difficulty, a box ticked): Space / Tab, gamepad X / Y
    A_UI_ALL, // WORLDS' screen: them all on again: A (gamepad Y: A_UI_LAST)
    A_UI_MORE, // WORLDS' screen: the variants of the one chosen: V (gamepad RB)
    A_UI_BEAT, // the voyage's: the level to beat: B (gamepad Y: A_UI_LAST)
    A_COUNT
};

class Input {
public:
    enum Device { Keyboard, Gamepad };

    void init(GLFWwindow* w);
    // Loads SDL_GameControllerDB mappings so many more controllers are recognised as gamepads.
    static void loadMappings();
    void update(float dt);

    bool down(Action a) const { return down_[a]; }
    bool pressed(Action a) const { return down_[a] && !prev_[a]; }
    // whether any action went down or up this frame
    bool changed() const { return std::memcmp(down_, prev_, sizeof(down_)) != 0; }
    // Auto-repeat for movement (DAS / ARR): returns number of steps to apply this frame.
    int repeatSteps(Action a) const { return repeat_[a]; }
    // The sideways direction held (-1 left, +1 right, 0 none; both: the latest pressed).
    int heldDirection() const {
        if (down_[A_LEFT] && down_[A_RIGHT]) return held_[A_LEFT] < held_[A_RIGHT] ? -1 : 1;
        return (down_[A_RIGHT] ? 1 : 0) - (down_[A_LEFT] ? 1 : 0);
    }

    // OPTIONS > HANDLING: how left, right and the soft drop repeat; the fall's own speed (rows a second), which the soft drop
    // may go by; a piece appeared or turned (DCD); the direction a piece appearing now takes at once (Game::setHeldShift).
    void setHandling(const Handling& h) { keys_.set(h); }
    void setFall(float rowsPerSec) { fall_ = rowsPerSec; }
    void cutShift() { keys_.cut(); }
    int heldShift() const {
        const int d = heldDirection();
        return d && keys_.shiftsAtOnce(d < 0 ? HeldKeys::LEFT : HeldKeys::RIGHT) ? d : 0;
    }

    Device active() const { return active_; }
    bool gamepadConnected() const { return jid_ >= 0 || !apple_.empty(); }
    const std::string& gamepadName() const { return padName_; }
    // Testing without a window (REFALL_TEST_PLAY): a new frame forgets the presses, testPress presses an action.
    void testFrame() {
        for (int i = 0; i < A_COUNT; i++) { prev_[i] = down_[i]; down_[i] = false; repeat_[i] = 0; }
        typed_.clear();
    }
    void testPress(Action a) { down_[a] = true; repeat_[a] = 1; }
    void testHold(Action a, float dt) { down_[a] = true; repeat_[a] = steps(a, dt); } // (held: every frame, before the next testFrame)
    // The same in play: what a touch means, pressed for this frame (`steps` at once for a selection).
    void press(Action a, int steps = 1) { down_[a] = true; repeat_[a] = steps; }
    void testType(const std::string& s) { typed_ += s; }
    // The text typed this frame (printable ASCII), and the clipboard (Ctrl+V).
    const std::string& typed() const { return typed_; }
    std::string clipboard() const;
    void onChar(unsigned int cp) { if (cp >= 32 && cp < 127) pending_ += (char)cp; }
    // A gamepad far away (--stream: the phone's, over the network), read as a local one: its buttons in GLFW's gamepad
    // order (15), its axes (6: the sticks, then the triggers from -1 to 1). Any thread.
    void setRemotePad(const unsigned char* buttons, const float* axes);
    // --cheat-skip: S completes the song (instead of a soft drop).
    void setCheatSkip(bool on) { cheatSkip_ = on; }
    // Set briefly when the device changes, for a HUD toast.
    float deviceChangedTimer() const { return changedTimer_; }

    // Remapping the gamepad, control by control: the player presses, for each control of the standard layout in turn
    // (the D-pad, A B X Y, the bumpers and triggers, BACK and START), the one of theirs that should act as it, read raw
    // (past the controller's own mapping, which may be wrong). Saved per controller (its GUID) in `path`, read at once.
    static constexpr int REMAP_COUNT = 14;
    static const char* remapName(int step); // "D-PAD UP", "A", ...
    static const char* remapUse(int step);  // what it does: "HARD DROP", "ROTATE, OK", ...
    void setMappingFile(const std::string& path);
    void startRemap();
    void skipRemap();   // the control asked for left as it was
    void cancelRemap(); // the mapping as it was before
    bool remapping() const { return remapStep_ >= 0; }
    int remapStep() const { return remapStep_; }
    // true once, the frame a remap was finished and saved
    bool remapDone() { const bool d = remapDone_; remapDone_ = false; return d; }
    // the connected controller's mapping back to its own (the custom one forgotten)
    void resetMapping();
    bool customMapping() const;

private:
    void detectGamepad();
    // a control of the player's controller, read raw: a button, a hat's direction, or an axis pushed one way from rest
    struct Source {
        char kind = 0; // 'b', 'h', 'a' (0: none)
        int index = 0, dir = 0; // the hat's direction bits, the axis's side (+1 / -1)
        float rest = 0;
    };
    std::map<std::string, std::vector<Source>> maps_; // per controller GUID: the 14 controls' sources
    std::string mapPath_;
    int remapStep_ = -1, remapJid_ = -1;
    float remapCalm_ = 0;
    bool remapDone_ = false, padHold_ = false; // padHold_: after a remap, the pad ignored until all is let go
    float padHoldT_ = 0; // (and for this long at least: the browser reports a press a frame late)
    std::vector<Source> remapNew_;
    // The devices read raw (the remap, the player's mappings): GLFW's joysticks (0 to 15), then on macOS the
    // controllers GameController reads (16 on: apple_), named "gc:" and their name (GameController gives no GUID).
    static constexpr int GLFW_PADS = 16, DEVICES = GLFW_PADS + applepad::MAX_PADS;
    struct Raw {
        const unsigned char *bt = nullptr, *ht = nullptr;
        const float* ax = nullptr;
        int nb = 0, nh = 0, na = 0;
    };
    bool devicePresent(int dev) const;
    Raw raw(int dev) const;
    std::vector<float> remapRest_[DEVICES]; // the axes at rest, per device, when the remap began
    std::string guidOf(int dev) const;
    void saveMappings() const;
    void remapRead(float dt);
    bool sourceOn(int dev, const Source& s) const;
    // the device read with the player's mapping, of a controller both GLFW and GameController list (by its name): the
    // other is not read, or it would act as the default layout too
    bool twinMapped(int dev) const;
    GLFWwindow* win_ = nullptr;
    bool down_[A_COUNT] = {}, prev_[A_COUNT] = {};
    bool cheatSkip_ = false;
    int repeat_[A_COUNT] = {};
    float held_[A_COUNT] = {}, acc_[A_COUNT] = {};
    HeldKeys keys_; // left, right, the soft drop
    float fall_ = 1.f;
    int steps(int a, float dt);
    int jid_ = -1;
    bool mapped_ = true; // false: raw joystick without a known mapping (generic layout)
    std::string padName_;
    std::vector<applepad::Pad> apple_; // macOS: the controllers GameController reads, this frame (gamepad_apple.hpp)
    bool appleLive_[applepad::MAX_PADS] = {};
    bool padOn_ = false; // a controller was connected, as last announced
    bool stickLive_[16] = {}; // per joystick: its stick was seen at rest (a stale device reports -1 forever)
    Device active_ = Keyboard;
    float changedTimer_ = 0;
    bool prevPadAny_ = false, prevKeyAny_ = false;
    bool shiftWasDown_ = false, shiftChord_ = false; // Shift holds on a clean tap only
    int letter_[26] = {}; // physical key producing each letter on the current keyboard layout
    std::string pending_, typed_; // characters from the window, this frame's
    std::mutex remoteMutex_;
    bool remote_ = false, remoteLive_ = false;
    unsigned char remoteButtons_[15] = {};
    float remoteAxes_[6] = {0, 0, 0, 0, -1, -1};
};
