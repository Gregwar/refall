#include "input.hpp"

#include "platform.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#if defined(__linux__) && !defined(REFALL_WEB)
#include <chrono>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#define REFALL_EVDEV_KEYS 1
#endif

namespace {
Input* g_input = nullptr;
std::atomic<bool> g_joystickEvent{false};
void joystickCallback(int, int) { g_joystickEvent = true; }
void keyCallback(GLFWwindow*, int key, int, int action, int) {
    if (g_input && key >= 0 && action != GLFW_REPEAT) g_input->onKey(key, action == GLFW_PRESS);
}
void charCallback(GLFWwindow*, unsigned int cp) { if (g_input) g_input->onChar(cp); }

// The remap's controls, in the order they are asked for: what each sets in the gamepad state (a button, or 100 + a
// trigger's axis), its name and what it does.
const int REMAP_TARGET[Input::REMAP_COUNT] = {
    GLFW_GAMEPAD_BUTTON_DPAD_UP, GLFW_GAMEPAD_BUTTON_DPAD_DOWN, GLFW_GAMEPAD_BUTTON_DPAD_LEFT, GLFW_GAMEPAD_BUTTON_DPAD_RIGHT,
    GLFW_GAMEPAD_BUTTON_A, GLFW_GAMEPAD_BUTTON_B, GLFW_GAMEPAD_BUTTON_X, GLFW_GAMEPAD_BUTTON_Y,
    GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER, 100 + GLFW_GAMEPAD_AXIS_LEFT_TRIGGER,
    100 + GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER, GLFW_GAMEPAD_BUTTON_BACK, GLFW_GAMEPAD_BUTTON_START};
const char* REMAP_NAME[Input::REMAP_COUNT] = {"D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT", "A", "B", "X", "Y",
                                              "LB", "RB", "LT", "RT", "BACK", "START"};
const char* REMAP_USE[Input::REMAP_COUNT] = {"HARD DROP", "SOFT DROP", "MOVE LEFT", "MOVE RIGHT", "ROTATE / OK",
                                             "ROTATE LEFT / BACK", "ROTATE LEFT", "NEW SCENE", "HOLD", "HOLD",
                                             "SLOW MOTION", "SLOW MOTION", "NEXT SONG", "PAUSE"};

// A controller's keys that are no joystick buttons (an Xbox pad over Bluetooth sends its View button as the keyboard's
// "Back" key): GLFW does not list them, and worse, reads them as the controller's button 0 (it indexes its table of
// buttons below its start). They are read here from the device itself, so that they can be remapped (the source 'k'),
// and button 0 is not believed while one of them is down.
#ifdef REFALL_EVDEV_KEYS
struct PadKeys {
    int fd = -1;
    std::string guid; // as GLFW names the controller
    std::vector<int> down;
    std::chrono::steady_clock::time_point last{};
};
std::vector<PadKeys> g_padKeys;

void scanPadKeys() {
    for (PadKeys& d : g_padKeys) close(d.fd);
    g_padKeys.clear();
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator("/dev/input", ec)) {
        if (e.path().filename().string().rfind("event", 0) != 0) continue;
        const int fd = open(e.path().c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned char keys[(KEY_CNT + 7) / 8] = {};
        struct input_id id {};
        bool low = false, joy = false;
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) >= 0 && ioctl(fd, EVIOCGID, &id) >= 0) {
            auto has = [&](int c) { return (keys[c / 8] >> (c % 8)) & 1; };
            for (int c = 1; c < BTN_MISC; c++) low |= has(c);
            for (int c = BTN_JOYSTICK; c < BTN_DIGI; c++) joy |= has(c); // (a controller only: never a keyboard)
        }
        if (!low || !joy || !id.vendor || !id.product || !id.version) { close(fd); continue; }
        char g[40];
        std::snprintf(g, sizeof(g), "%02x%02x0000%02x%02x0000%02x%02x0000%02x%02x0000", id.bustype & 0xff, id.bustype >> 8,
                      id.vendor & 0xff, id.vendor >> 8, id.product & 0xff, id.product >> 8, id.version & 0xff, id.version >> 8);
        PadKeys d;
        d.fd = fd;
        d.guid = g;
        g_padKeys.push_back(d);
    }
}

// The controller's keys now (read at each call: after GLFW read its buttons, nothing it saw is missed here).
PadKeys* padKeys(const std::string& guid) {
    PadKeys* found = nullptr;
    for (PadKeys& d : g_padKeys) {
        if (d.guid != guid) continue;
        struct input_event ev[16];
        for (ssize_t n; (n = read(d.fd, ev, sizeof(ev))) > 0;)
            for (size_t i = 0; i < n / sizeof(ev[0]); i++) {
                if (ev[i].type != EV_KEY || ev[i].code >= BTN_MISC) continue;
                d.down.erase(std::remove(d.down.begin(), d.down.end(), (int)ev[i].code), d.down.end());
                if (ev[i].value) d.down.push_back(ev[i].code);
                d.last = std::chrono::steady_clock::now();
            }
        if (!found || !d.down.empty()) found = &d;
    }
    return found;
}
// one of them held (0: none)
int padKeyDown(const std::string& guid) {
    const PadKeys* d = padKeys(guid);
    return d && !d->down.empty() ? d->down.front() : 0;
}
bool padKeyOn(const std::string& guid, int code) {
    const PadKeys* d = padKeys(guid);
    return d && std::find(d->down.begin(), d->down.end(), code) != d->down.end();
}
// whether the controller's button 0 is one of these keys' echo (while it is held, and a moment after)
bool padKeyEcho(const std::string& guid) {
    const PadKeys* d = padKeys(guid);
    return d && (!d->down.empty() || std::chrono::steady_clock::now() - d->last < std::chrono::milliseconds(120));
}
#else
void scanPadKeys() {}
int padKeyDown(const std::string&) { return 0; }
bool padKeyOn(const std::string&, int) { return false; }
bool padKeyEcho(const std::string&) { return false; }
#endif
} // namespace

const char* Input::remapName(int step) { return step >= 0 && step < REMAP_COUNT ? REMAP_NAME[step] : ""; }
const char* Input::remapUse(int step) { return step >= 0 && step < REMAP_COUNT ? REMAP_USE[step] : ""; }

std::string Input::guidOf(int dev) const {
    if (dev >= GLFW_PADS) {
        std::string g = "gc:" + (devicePresent(dev) ? apple_[dev - GLFW_PADS].name : std::string());
        for (char& c : g) if (c == '\t' || c == '\n' || c == '\r') c = ' '; // (the mapping file's separators)
        return g;
    }
    const char* g = glfwGetJoystickGUID(dev);
    if (g && g[0]) return g;
    const char* n = glfwGetJoystickName(dev);
    return n ? n : "joystick";
}

bool Input::devicePresent(int dev) const {
    if (dev >= GLFW_PADS) return dev - GLFW_PADS < (int)apple_.size();
    return dev >= 0 && glfwJoystickPresent(dev);
}

Input::Raw Input::raw(int dev) const {
    Raw r;
    if (dev >= GLFW_PADS) { // (a GameController controller: its buttons and axes in GLFW's gamepad order, no hat)
        const applepad::Pad& p = apple_[dev - GLFW_PADS];
        r.bt = p.buttons;
        r.nb = (int)sizeof(p.buttons);
        r.ax = p.axes;
        r.na = (int)(sizeof(p.axes) / sizeof(p.axes[0]));
        return r;
    }
    r.bt = glfwGetJoystickButtons(dev, &r.nb);
    r.ht = glfwGetJoystickHats(dev, &r.nh);
    r.ax = glfwGetJoystickAxes(dev, &r.na);
    return r;
}

bool Input::twinMapped(int dev) const {
    if (apple_.empty() || maps_.count(guidOf(dev))) return false;
    auto name = [&](int d) {
        const char* n = d >= GLFW_PADS ? apple_[d - GLFW_PADS].name.c_str() : glfwGetJoystickName(d);
        std::string l = n ? n : "";
        for (char& c : l) c = (char)std::tolower((unsigned char)c);
        return l;
    };
    const std::string n = name(dev);
    const bool glfw = dev < GLFW_PADS;
    for (int o = glfw ? GLFW_PADS : 0; o < (glfw ? DEVICES : GLFW_PADS); o++)
        if (devicePresent(o) && maps_.count(guidOf(o)) && name(o) == n) return true;
    return false;
}

// One line per controller: its GUID, then each control's source ("-" none, b<button>, h<hat>:<bits>,
// a<axis>:<side>:<rest>, k<key>: a key of the controller that is no joystick button).
void Input::setMappingFile(const std::string& path) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    mapPath_ = path;
    maps_.clear();
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream ls(line);
        std::string guid, tok;
        if (!std::getline(ls, guid, '\t') || guid.empty()) continue;
        std::vector<Source> v;
        while (std::getline(ls, tok, '\t') && (int)v.size() < REMAP_COUNT) {
            Source s;
            if (tok.size() > 1 && (tok[0] == 'b' || tok[0] == 'k')) { s.kind = tok[0]; s.index = std::atoi(tok.c_str() + 1); }
            else if (tok.size() > 1 && tok[0] == 'h') { s.kind = 'h'; std::sscanf(tok.c_str() + 1, "%d:%d", &s.index, &s.dir); }
            else if (tok.size() > 1 && tok[0] == 'a') { s.kind = 'a'; std::sscanf(tok.c_str() + 1, "%d:%d:%f", &s.index, &s.dir, &s.rest); }
            v.push_back(s);
        }
        v.resize(REMAP_COUNT);
        maps_[guid] = v;
    }
    if (!maps_.empty()) std::printf("[input] %d remapped gamepad(s) (%s)\n", (int)maps_.size(), path.c_str());
}

void Input::saveMappings() const {
    if (mapPath_.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(mapPath_).parent_path(), ec);
    if (maps_.empty()) { std::filesystem::remove(mapPath_, ec); return; }
    std::ofstream f(mapPath_);
    for (const auto& [guid, v] : maps_) {
        f << guid;
        for (const Source& s : v) {
            char b[48] = "-";
            if (s.kind == 'b' || s.kind == 'k') std::snprintf(b, sizeof(b), "%c%d", s.kind, s.index);
            else if (s.kind == 'h') std::snprintf(b, sizeof(b), "h%d:%d", s.index, s.dir);
            else if (s.kind == 'a') std::snprintf(b, sizeof(b), "a%d:%d:%.2f", s.index, s.dir, s.rest);
            f << '\t' << b;
        }
        f << '\n';
    }
}

void Input::startRemap() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    remapNew_.assign(REMAP_COUNT, Source{});
    remapStep_ = 0;
    remapJid_ = -1;
    remapCalm_ = 0;
    for (int j = 0; j < DEVICES; j++) { // the axes at rest (a trigger's is -1, or 0)
        remapRest_[j].clear();
        if (!devicePresent(j)) continue;
        const Raw r = raw(j);
        for (int i = 0; r.ax && i < r.na; i++) remapRest_[j].push_back(r.ax[i]);
    }
    std::printf("[input] remapping the gamepad\n");
}

void Input::skipRemap() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (remapStep_ < 0) return;
    remapNew_[remapStep_] = Source{};
    remapCalm_ = 0;
    if (++remapStep_ < REMAP_COUNT) return;
    if (remapJid_ >= 0 && devicePresent(remapJid_)) {
        maps_[guidOf(remapJid_)] = remapNew_;
        saveMappings();
        std::printf("[input] gamepad remapped\n");
        remapDone_ = true;
    }
    remapStep_ = -1;
    padHold_ = true;
    padHoldT_ = 0.3f;
}

void Input::cancelRemap() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (remapStep_ >= 0) std::printf("[input] remap cancelled\n");
    remapStep_ = -1;
    padHold_ = true;
    padHoldT_ = 0.3f;
}

void Input::resetMapping() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    bool any = false;
    for (int j = 0; j < DEVICES; j++)
        if (devicePresent(j)) any |= maps_.erase(guidOf(j)) > 0;
    if (any) std::printf("[input] gamepad mapping back to its default\n");
    saveMappings();
}

bool Input::customMapping() const {
    std::lock_guard<std::recursive_mutex> lock(const_cast<Input*>(this)->mutex_);
    for (int j = 0; j < DEVICES; j++)
        if (devicePresent(j) && maps_.count(guidOf(j))) return true;
    return false;
}

bool Input::sourceOn(int dev, const Source& s) const {
    if (s.kind == 'k') return padKeyOn(guidOf(dev), s.index);
    const Raw r = raw(dev);
    if (s.kind == 'b') return r.bt && s.index < r.nb && r.bt[s.index] == GLFW_PRESS && !(s.index == 0 && padKeyEcho(guidOf(dev)));
    if (s.kind == 'h') return r.ht && s.index < r.nh && (r.ht[s.index] & s.dir);
    if (s.kind == 'a') return r.ax && s.index < r.na && (r.ax[s.index] - s.rest) * s.dir > 0.5f;
    return false;
}

// One step of a remap: once every control of the controllers is back at rest (0.15 s), the first one pressed is the
// step's (a button first, then a hat, then an axis pushed past half its range); then the next step, from the same
// controller.
void Input::remapRead(float dt) {
    bool calm = true;
    Source hit;
    int hitJid = -1;
    for (int j = 0; j < DEVICES; j++) { // (GLFW's first: a controller both list is then remapped as GLFW reads it)
        if (!devicePresent(j) || (remapJid_ >= 0 && j != remapJid_)) continue;
        const Raw r = raw(j);
        const unsigned char *bt = r.bt, *ht = r.ht;
        const float* ax = r.ax;
        const int nb = r.nb, nh = r.nh, na = r.na;
        Source s;
        const std::string guid = guidOf(j);
        if (const int k = padKeyDown(guid)) { s.kind = 'k'; s.index = k; }
        const bool echo = padKeyEcho(guid); // (button 0 is then that key's, not the player's)
        if (echo) calm = false;
        for (int i = echo ? 1 : 0; bt && i < nb && !s.kind; i++)
            if (bt[i] == GLFW_PRESS) { s.kind = 'b'; s.index = i; }
        for (int i = 0; ht && i < nh && !s.kind; i++)
            if (ht[i]) { s.kind = 'h'; s.index = i; s.dir = ht[i] & -ht[i]; }
        for (int i = 0; ax && i < na && !s.kind; i++) {
            const float rest = i < (int)remapRest_[j].size() ? remapRest_[j][i] : 0.f, d = ax[i] - rest;
            if (std::fabs(d) > 0.5f) { s.kind = 'a'; s.index = i; s.dir = d > 0 ? 1 : -1; s.rest = rest; }
        }
        if (s.kind) {
            calm = false;
            if (!hit.kind) { hit = s; hitJid = j; }
        }
    }
    // (a control already given to an earlier step is not taken twice: BACK on the button of A skipped the song at
    // every rotation)
    for (int k = 0; hit.kind && k < remapStep_; k++) {
        const Source& o = remapNew_[k];
        if (o.kind != hit.kind || o.index != hit.index || o.dir != hit.dir) continue;
        if (remapCalm_ >= 0.15f) std::printf("[input] %s: %c%d is %s already, ignored\n", REMAP_NAME[remapStep_], hit.kind, hit.index, REMAP_NAME[k]);
        hit = Source{};
    }
    if (hit.kind && remapCalm_ >= 0.15f) {
        remapJid_ = hitJid;
        remapNew_[remapStep_] = hit;
        std::printf("[input] %s: %c%d\n", REMAP_NAME[remapStep_], hit.kind, hit.index);
        remapCalm_ = 0;
        if (++remapStep_ == REMAP_COUNT) {
            if (devicePresent(remapJid_)) maps_[guidOf(remapJid_)] = remapNew_;
            saveMappings();
            std::printf("[input] gamepad remapped\n");
            remapDone_ = true;
            remapStep_ = -1;
            padHold_ = true;
    padHoldT_ = 0.3f;
        }
        return;
    }
    remapCalm_ = calm ? remapCalm_ + dt : 0.f;
}

void Input::loadMappings() {
#ifdef REFALL_WEB
    return; // (the browser maps the gamepads itself: its standard layout)
#endif
    namespace fs = std::filesystem;
    fs::path exe = platform::executableDir();
    std::vector<fs::path> candidates = {exe / "gamecontrollerdb.txt"};
#ifdef REFALL_SOURCE_DIR
    candidates.push_back(fs::path(REFALL_SOURCE_DIR) / "third_party" / "gamecontrollerdb.txt");
#endif
    bool loaded = false;
    for (const auto& p : candidates) {
        std::ifstream f(p);
        if (!f) continue;
        std::stringstream ss;
        ss << f.rdbuf();
        if (glfwUpdateGamepadMappings(ss.str().c_str())) {
            std::printf("[input] gamepad mappings loaded from %s\n", p.string().c_str());
            loaded = true;
            break;
        }
    }
#ifdef REFALL_STANDALONE
    if (!loaded) { // the standalone build carries them
        static const unsigned char DB[] = {
#include "standalone/gamecontrollerdb.txt.inc"
        };
        if (glfwUpdateGamepadMappings(std::string((const char*)DB, sizeof(DB)).c_str()))
            std::printf("[input] gamepad mappings (built in) loaded\n");
    }
#else
    (void)loaded;
#endif
    // User additions, SDL style.
    if (const char* extra = std::getenv("SDL_GAMECONTROLLERCONFIG")) glfwUpdateGamepadMappings(extra);
}

void Input::init(GLFWwindow* w) {
    win_ = w;
    // Letter shortcuts follow the keyboard layout (e.g. Z is Z on AZERTY): find which physical key
    // produces each letter; default to the US position.
    for (int c = 0; c < 26; c++) letter_[c] = GLFW_KEY_A + c;
#ifndef REFALL_XBOX // (no keyboard layout to ask there)
    for (int k = GLFW_KEY_SPACE; k <= GLFW_KEY_GRAVE_ACCENT; k++) {
        const char* name = glfwGetKeyName(k, 0);
        if (name && name[0] && !name[1] && name[0] >= 'a' && name[0] <= 'z') letter_[name[0] - 'a'] = k;
    }
#endif
    g_input = this;
    glfwSetJoystickCallback(joystickCallback);
    applepad::init([] { g_joystickEvent = true; });
    glfwSetCharCallback(w, charCallback);
    glfwSetKeyCallback(w, keyCallback);
    last_ = Clock::now();
    detectGamepad(); // (the keyboard stays active until one of its buttons is pressed)
#if !defined(REFALL_WEB) && !defined(__APPLE__) // (macOS: IOKit and GameController are the main thread's)
    if (w && !std::getenv("REFALL_INPUT_PER_FRAME")) {
        reading_ = true;
        reader_ = std::thread([this] { readLoop(); });
    }
#endif
}

void Input::detectGamepad() {
    int old = jid_;
    scanPadKeys();
    jid_ = -1;
    padName_.clear();
    // Prefer a controller with a known mapping; otherwise use any joystick with a generic layout.
    for (int pass = 0; pass < 2 && jid_ < 0; pass++)
        for (int j = GLFW_JOYSTICK_1; j <= GLFW_JOYSTICK_LAST; j++) {
            if (!glfwJoystickPresent(j)) continue;
            bool isPad = glfwJoystickIsGamepad(j);
            if (pass == 0 && !isPad) continue;
            jid_ = j;
            mapped_ = isPad;
            const char* n = isPad ? glfwGetGamepadName(j) : glfwGetJoystickName(j);
            padName_ = n ? n : "GAMEPAD";
            if (!isPad) std::printf("[input] %s has no known mapping: using a generic layout\n", padName_.c_str());
            break;
        }
    // macOS: the controllers GameController reads (GLFW may list one too, and then names it; read through
    // GameController all the same).
    if (win_) applepad::read(&apple_);
    for (bool& l : appleLive_) l = false;
    if (jid_ < 0 && !apple_.empty()) padName_ = apple_[0].name;
    // Announced when a controller comes while there was none, or when it goes and none is left (a controller both
    // GLFW and GameController list comes and goes from each in turn), or when GLFW's moves to another.
    const bool on = gamepadConnected();
    if (on && (!padOn_ || (old >= 0 && jid_ >= 0 && jid_ != old))) {
        // (not active until one of its buttons is pressed: a laptop's accelerometer, listed as a joystick, never
        // takes over from the keyboard)
        std::printf("[input] gamepad connected: %s\n", padName_.c_str());
    } else if (!on && padOn_) {
        std::printf("[input] gamepad disconnected, using keyboard\n");
        active_ = Keyboard;
        changedTimer_ = 3.f;
    }
    padOn_ = on;
}

namespace {
uint64_t maskOf(const bool on[A_COUNT]) {
    static_assert(A_COUNT <= 64);
    uint64_t m = 0;
    for (int i = 0; i < A_COUNT; i++) m |= uint64_t(on[i]) << i;
    return m;
}
constexpr std::chrono::microseconds READ_EACH(2000); // (a controller sends its state every 4 to 8 ms, 1 at the least)
constexpr size_t MOST_EVENTS = 4096;                 // (a minute's loading, not a leak)
} // namespace

// The controllers' thread. Windows' plain sleep lasts up to 15.6 ms: a timer of high resolution there.
void Input::readLoop() {
#ifdef _WIN32
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x2 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
#endif
    while (reading_) {
        sample();
#ifdef _WIN32
        LARGE_INTEGER due;
        due.QuadPart = -10LL * READ_EACH.count();
        if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObjectEx(timer, 20, FALSE);
        else
#endif
            std::this_thread::sleep_for(READ_EACH);
    }
#ifdef _WIN32
    if (timer) CloseHandle(timer);
#endif
}

void Input::stop() {
    reading_ = false;
    if (reader_.joinable()) reader_.join();
}

void Input::poll() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    glfwPollEvents();
}

bool Input::waiting() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return !events_.empty();
}

void Input::onKey(int key, bool on) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (events_.size() < MOST_EVENTS) events_.push_back({Clock::now(), key, on, 0, false});
}

// The controllers read now, noted if anything changed.
void Input::sample() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    const Clock::time_point now = Clock::now();
    if (stats_.reads++) stats_.gap = std::max(stats_.gap, std::chrono::duration<double, std::milli>(now - stats_.last).count());
    else stats_.since = now;
    stats_.last = now;
    if (remapStep_ >= 0) return; // (while the gamepad is remapped, its presses are the remap's only)
    bool button = false;
    const uint64_t pad = readPads(button);
    if ((pad == padSeen_ && button == padSeenButton_) || events_.size() >= MOST_EVENTS) return;
    padSeen_ = pad;
    padSeenButton_ = button;
    events_.push_back({now, -1, false, pad, button});
}

void Input::report() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    const double s = std::chrono::duration<double>(stats_.last - stats_.since).count();
    if (s > 1.0) std::printf("[input] controllers read %.0f times a second (at most %.1f ms apart); %ld presses, %ld of them between two frames\n", (double)stats_.reads / s, stats_.gap, stats_.presses, stats_.saved);
    stats_ = {};
}

std::vector<Input::Moment> Input::moments() const {
    if (!moments_.empty()) return moments_;
    Moment m;
    for (int i = 0; i < A_COUNT; i++) if (pressed((Action)i)) m.down |= uint64_t(1) << i;
    for (int i = 0; i <= A_SOFT; i++) m.steps[i] = repeat_[i];
    return {m};
}

// The keys' actions, from keys_down_.
uint64_t Input::readKeys() {
    auto key = [&](int k) { return k >= 0 && k < (int)keys_down_.size() && keys_down_[(size_t)k]; };
    auto letter = [&](char c) { return key(letter_[c - 'a']); };
    bool kb[A_COUNT] = {};
    const bool ctrl = key(GLFW_KEY_LEFT_CONTROL) || key(GLFW_KEY_RIGHT_CONTROL);
    const bool shift = key(GLFW_KEY_LEFT_SHIFT) || key(GLFW_KEY_RIGHT_SHIFT);
    const bool seekChord = ctrl && shift;
    // Ctrl+Shift+Left/Right seeks in the song; the arrows then don't move the piece.
    kb[A_SEEK_BACK] = seekChord && key(GLFW_KEY_LEFT);
    kb[A_SEEK_FWD] = seekChord && key(GLFW_KEY_RIGHT);
    kb[A_LEFT] = (!seekChord && key(GLFW_KEY_LEFT)) || letter('a');
    kb[A_RIGHT] = (!seekChord && key(GLFW_KEY_RIGHT)) || letter('d');
    kb[A_SOFT] = key(GLFW_KEY_DOWN) || (!cheatSkip_ && letter('s'));
    kb[A_CHEAT_SKIP] = cheatSkip_ && letter('s');
    kb[A_HARD] = key(GLFW_KEY_SPACE) || letter('w');
    kb[A_CW] = key(GLFW_KEY_UP) || letter('x') || letter('k');
    kb[A_CCW] = letter('z') || letter('j');
    // Shift holds only when tapped alone (released without Ctrl or an arrow), so it can be part of the
    // Ctrl+Shift seek chord.
    bool shiftTap = false;
    if (shift) {
        if (ctrl || key(GLFW_KEY_LEFT) || key(GLFW_KEY_RIGHT)) shiftChord_ = true;
    } else if (shiftWasDown_) {
        shiftTap = !shiftChord_;
        shiftChord_ = false;
    }
    shiftWasDown_ = shift;
    kb[A_HOLD] = letter('c') || shiftTap;
    kb[A_BONUS] = letter('v') || letter('e');
    kb[A_PAUSE] = key(GLFW_KEY_ESCAPE) || letter('p');
    kb[A_NEXT_SONG] = letter('n') || key(GLFW_KEY_TAB) || key(GLFW_KEY_PAGE_DOWN) || key(GLFW_KEY_ENTER);
    kb[A_NEW_SCENE] = letter('t');
    kb[A_FULLSCREEN] = key(GLFW_KEY_F11) || letter('f');
    kb[A_QUIT] = letter('q');
    kb[A_HUD] = letter('h');
    kb[A_DEBUG_LEVEL] = letter('l');
    kb[A_DEBUG_BONUS] = letter('b');
    kb[A_UI_UP] = key(GLFW_KEY_UP);
    kb[A_UI_DOWN] = key(GLFW_KEY_DOWN);
    kb[A_UI_LEFT] = key(GLFW_KEY_LEFT);
    kb[A_UI_RIGHT] = key(GLFW_KEY_RIGHT);
    kb[A_UI_OK] = key(GLFW_KEY_ENTER) || key(GLFW_KEY_KP_ENTER);
    kb[A_UI_ALT] = key(GLFW_KEY_SPACE) || key(GLFW_KEY_TAB);
    kb[A_UI_PREV] = key(GLFW_KEY_PAGE_UP);
    kb[A_UI_NEXT] = key(GLFW_KEY_PAGE_DOWN);
    kb[A_UI_LAST] = key(GLFW_KEY_END) || key(GLFW_KEY_HOME);
    kb[A_UI_ALL] = !ctrl && letter('a');
    kb[A_UI_MORE] = !ctrl && letter('v');
    kb[A_UI_BEAT] = !ctrl && letter('b');
    kb[A_UI_BACK] = key(GLFW_KEY_ESCAPE) || key(GLFW_KEY_BACKSPACE);
    kb[A_UI_ENTER] = key(GLFW_KEY_ENTER) || key(GLFW_KEY_KP_ENTER);
    kb[A_UI_ERASE] = key(GLFW_KEY_BACKSPACE);
    kb[A_UI_DELETE] = key(GLFW_KEY_DELETE);
    kb[A_UI_PASTE] = ctrl && letter('v');
    return maskOf(kb);
}

// The controllers' actions now.
uint64_t Input::readPads(bool& padButton) {
    // Every connected controller is read and their presses combined: a Bluetooth controller that reconnected
    // can leave a stale duplicate device behind (listed first, sending nothing), which hid the live one.
    bool pad[A_COUNT] = {};
    padButton = false; // (a controller's button pressed: only that makes it the active device, never its axes)
    auto readPad = [&](const GLFWgamepadstate& st, bool& live) {
        auto b = [&](int i) { return st.buttons[i] == GLFW_PRESS; };
        for (int i = 0; i <= GLFW_GAMEPAD_BUTTON_LAST; i++) padButton |= b(i);
        float ax = st.axes[GLFW_GAMEPAD_AXIS_LEFT_X], ay = st.axes[GLFW_GAMEPAD_AXIS_LEFT_Y];
        float lt = st.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER], rt = st.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER];
        // The stick counts once it has been seen at rest: a stale duplicate device reports it pushed to a
        // corner forever, which held hard drop down.
        if (std::fabs(ax) < 0.3f && std::fabs(ay) < 0.3f) live = true;
        if (!live) ax = ay = 0.f;
        // The sticks and the triggers only once a controller is the active device (a button pressed): an
        // accelerometer listed as a joystick, its axes tilting, moves nothing while the keyboard plays.
        if (active_ != Gamepad) { ax = ay = 0.f; lt = rt = -1.f; }
        // Stick: dominant axis only, to avoid accidental diagonals.
        bool sx = std::fabs(ax) > 0.5f && std::fabs(ax) > std::fabs(ay);
        bool sy = std::fabs(ay) > 0.5f && std::fabs(ay) >= std::fabs(ax);
        pad[A_LEFT] |= b(GLFW_GAMEPAD_BUTTON_DPAD_LEFT) || (sx && ax < 0);
        pad[A_RIGHT] |= b(GLFW_GAMEPAD_BUTTON_DPAD_RIGHT) || (sx && ax > 0);
        pad[A_SOFT] |= b(GLFW_GAMEPAD_BUTTON_DPAD_DOWN) || (sy && ay > 0);
        pad[A_HARD] |= b(GLFW_GAMEPAD_BUTTON_DPAD_UP) || (sy && ay < -0.8f);
        pad[A_CW] |= b(GLFW_GAMEPAD_BUTTON_A);
        pad[A_CCW] |= b(GLFW_GAMEPAD_BUTTON_B) || b(GLFW_GAMEPAD_BUTTON_X);
        pad[A_HOLD] |= b(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER) || b(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER);
        pad[A_BONUS] |= lt > 0.5f || rt > 0.5f;
        pad[A_NEW_SCENE] |= b(GLFW_GAMEPAD_BUTTON_Y);
        pad[A_PAUSE] |= b(GLFW_GAMEPAD_BUTTON_START);
        pad[A_NEXT_SONG] |= b(GLFW_GAMEPAD_BUTTON_BACK);
        pad[A_HUD] |= b(GLFW_GAMEPAD_BUTTON_RIGHT_THUMB);
        pad[A_UI_UP] |= b(GLFW_GAMEPAD_BUTTON_DPAD_UP) || (sy && ay < 0);
        pad[A_UI_DOWN] |= b(GLFW_GAMEPAD_BUTTON_DPAD_DOWN) || (sy && ay > 0);
        pad[A_UI_LEFT] |= b(GLFW_GAMEPAD_BUTTON_DPAD_LEFT) || (sx && ax < 0);
        pad[A_UI_RIGHT] |= b(GLFW_GAMEPAD_BUTTON_DPAD_RIGHT) || (sx && ax > 0);
        pad[A_UI_OK] |= b(GLFW_GAMEPAD_BUTTON_A) || b(GLFW_GAMEPAD_BUTTON_START);
        pad[A_UI_BACK] |= b(GLFW_GAMEPAD_BUTTON_B);
        pad[A_UI_PREV] |= b(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER);
        pad[A_UI_NEXT] |= b(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER);
        pad[A_UI_MORE] |= b(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER);
        pad[A_UI_LAST] |= b(GLFW_GAMEPAD_BUTTON_Y);
        pad[A_UI_ALT] |= b(GLFW_GAMEPAD_BUTTON_X) || b(GLFW_GAMEPAD_BUTTON_Y);
    };
    {
        std::lock_guard<std::mutex> lock(remoteMutex_);
        if (remote_) {
            GLFWgamepadstate st;
            std::memcpy(st.buttons, remoteButtons_, sizeof(st.buttons));
            std::memcpy(st.axes, remoteAxes_, sizeof(st.axes));
            readPad(st, remoteLive_);
        }
    }
    // the player's own mapping over a state, for the controls they set
    auto custom = [&](int dev, GLFWgamepadstate& st, bool& ok) {
        auto m = maps_.find(guidOf(dev));
        if (m == maps_.end()) return;
        if (!ok) { std::memset(&st, 0, sizeof(st)); st.axes[4] = st.axes[5] = -1.f; ok = true; }
        for (int k = 0; k < REMAP_COUNT; k++) {
            const Source& s = m->second[k];
            if (!s.kind) continue;
            const bool on = sourceOn(dev, s);
            if (REMAP_TARGET[k] >= 100) st.axes[REMAP_TARGET[k] - 100] = on ? 1.f : -1.f;
            else st.buttons[REMAP_TARGET[k]] = on ? GLFW_PRESS : GLFW_RELEASE;
        }
    };
    for (int i = 0; win_ && i < (int)apple_.size(); i++) {
        const int dev = GLFW_PADS + i;
        if (twinMapped(dev)) continue;
        GLFWgamepadstate st;
        std::memcpy(st.buttons, apple_[i].buttons, sizeof(st.buttons));
        std::memcpy(st.axes, apple_[i].axes, sizeof(st.axes));
        bool ok = true;
        custom(dev, st, ok);
        readPad(st, appleLive_[i]);
    }
    for (int jid = GLFW_JOYSTICK_1; win_ && jid_ >= 0 && jid <= GLFW_JOYSTICK_LAST; jid++) {
        if (!glfwJoystickPresent(jid) || twinMapped(jid)) continue;
        const bool mapped = glfwJoystickIsGamepad(jid);
        GLFWgamepadstate st;
        bool ok = mapped && glfwGetGamepadState(jid, &st);
        if (!mapped) {
            // Generic layout for unknown controllers: axes 0/1 = left stick, hat 0 = D-pad, face buttons 0-3,
            // shoulders 4-5, select/start 8-9 (the most common HID ordering).
            int na = 0, nb = 0, nh = 0;
            const float* ax = glfwGetJoystickAxes(jid, &na);
            const unsigned char* bt = glfwGetJoystickButtons(jid, &nb);
            const unsigned char* ht = glfwGetJoystickHats(jid, &nh);
            if (ax && bt) {
                std::memset(&st, 0, sizeof(st));
                for (int i = 0; i < 6 && i < na; i++) st.axes[i] = ax[i];
                // Triggers are usually buttons 6/7 on such controllers.
                st.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = 6 < nb && bt[6] ? 1.f : -1.f;
                st.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = 7 < nb && bt[7] ? 1.f : -1.f;
                const bool echo = padKeyEcho(guidOf(jid)); // (button 0 is then a key's echo)
                auto B = [&](int i) { return (unsigned char)(i < nb && !(i == 0 && echo) ? bt[i] : 0); };
                st.buttons[GLFW_GAMEPAD_BUTTON_A] = B(1);
                st.buttons[GLFW_GAMEPAD_BUTTON_B] = B(2);
                st.buttons[GLFW_GAMEPAD_BUTTON_X] = B(0);
                st.buttons[GLFW_GAMEPAD_BUTTON_Y] = B(3);
                st.buttons[GLFW_GAMEPAD_BUTTON_LEFT_BUMPER] = B(4);
                st.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] = B(5);
                st.buttons[GLFW_GAMEPAD_BUTTON_BACK] = B(8);
                st.buttons[GLFW_GAMEPAD_BUTTON_START] = B(9);
                unsigned char h = nh > 0 && ht ? ht[0] : 0;
                st.buttons[GLFW_GAMEPAD_BUTTON_DPAD_UP] = (h & GLFW_HAT_UP) ? 1 : 0;
                st.buttons[GLFW_GAMEPAD_BUTTON_DPAD_DOWN] = (h & GLFW_HAT_DOWN) ? 1 : 0;
                st.buttons[GLFW_GAMEPAD_BUTTON_DPAD_LEFT] = (h & GLFW_HAT_LEFT) ? 1 : 0;
                st.buttons[GLFW_GAMEPAD_BUTTON_DPAD_RIGHT] = (h & GLFW_HAT_RIGHT) ? 1 : 0;
                ok = true;
            }
        }
        custom(jid, st, ok);
        if (ok) readPad(st, stickLive_[jid]);
    }

    return maskOf(pad);
}

// The held keys' time goes on: their steps, on top of the moment's.
void Input::advance(double dt, Moment& m) {
    int n[3];
    for (int i = 0; i < 3; i++) n[i] = steps(i, (float)dt);
    // Opposite directions: latest wins.
    if (down_[A_LEFT] && down_[A_RIGHT]) (held_[A_LEFT] < held_[A_RIGHT] ? n[A_RIGHT] : n[A_LEFT]) = 0;
    for (int i = 0; i < 3; i++) { m.steps[i] += n[i]; repeat_[i] += n[i]; }
}

void Input::update(float dt) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (g_joystickEvent) {
        g_joystickEvent = false;
        for (bool& l : stickLive_) l = false;
        detectGamepad();
    } else if (win_) {
        applepad::read(&apple_);
    }
    changedTimer_ = std::max(0.f, changedTimer_ - dt);
    typed_ = pending_;
    pending_.clear();
    if (remapStep_ >= 0) remapRead(dt);
    sample(); // (up to now)

    // What changed since the last frame, one after the other, each at its time in it.
    bool before[A_COUNT];
    std::memcpy(before, down_, sizeof(before));
    for (int i = 0; i < A_COUNT; i++) { edge_[i] = false; repeat_[i] = 0; }
    moments_.clear();
    const Clock::time_point now = Clock::now();
    const double real = std::max(1e-6, std::chrono::duration<double>(now - last_).count());
    double done = 0; // (of dt)
    if (padHold_) padHoldT_ -= dt;
    const auto play = [&](double at) { // the actions as they are from there on
        uint64_t pad = remapStep_ >= 0 ? 0 : padNow_;
        bool button = remapStep_ < 0 && padNowButton_;
        if (padHold_) { // (the remap's last press doesn't act)
            if (pad || padHoldT_ > 0.f) pad = 0, button = false;
            else padHold_ = false;
        }
        const uint64_t kb = readKeys(), all = kb | pad;
        // Switch the active device on a fresh press from the other one (a controller's: one of its buttons).
        if (button && !prevPadAny_ && active_ != Gamepad) { active_ = Gamepad; changedTimer_ = 2.f; }
        if (kb && !prevKeyAny_ && active_ != Keyboard) { active_ = Keyboard; changedTimer_ = 2.f; }
        prevPadAny_ = button;
        prevKeyAny_ = kb != 0;
        if (all == maskOf(down_)) return;
        Moment to; // the time up to it, under what was held
        std::memcpy(prev_, down_, sizeof(prev_));
        advance(std::max(0.0, at - done), to);
        done = std::max(done, at);
        if (to.steps[0] || to.steps[1] || to.steps[2]) moments_.push_back(to);
        Moment m;
        for (int i = 0; i < A_COUNT; i++) {
            down_[i] = all >> i & 1;
            if (!down_[i] || prev_[i]) continue;
            edge_[i] = true;
            m.down |= uint64_t(1) << i;
            stats_.presses += i <= A_HOLD;
        }
        advance(0.0, m); // (a press: its first step)
        moments_.push_back(m);
        std::memcpy(prev_, down_, sizeof(prev_));
    };
    play(0.0);
    for (const Event& e : events_) {
        if (e.key >= 0) { if (e.key < (int)keys_down_.size()) keys_down_[(size_t)e.key] = e.on; }
        else { padNow_ = e.pad; padNowButton_ = e.button; }
        play(std::clamp(std::chrono::duration<double>(e.t - last_).count() / real, 0.0, 1.0) * dt);
    }
    events_.clear();
    last_ = now;
    std::memcpy(prev_, down_, sizeof(prev_));
    Moment rest;
    advance(std::max(0.0, dt - done), rest);
    if (!moments_.empty() && (rest.steps[0] || rest.steps[1] || rest.steps[2])) moments_.push_back(rest);

    // The frame as a whole: what was down at its start, pressed in it; the other actions' own repeat.
    std::memcpy(prev_, before, sizeof(prev_));
    for (int i = 0; i <= A_HOLD; i++) stats_.saved += edge_[i] && (before[i] || !down_[i]);
    for (int i = A_SOFT + 1; i < A_COUNT; i++) {
        if (edge_[i]) { held_[i] = acc_[i] = 0; repeat_[i] = 1; }
        else repeat_[i] = steps(i, dt);
    }
}

// An action's steps this frame: left, right and the soft drop as OPTIONS > HANDLING says, the others after a delay of their own.
int Input::steps(int i, float dt) {
    if (i == A_LEFT || i == A_RIGHT || i == A_SOFT) {
        const HeldKeys::Key k = i == A_LEFT ? HeldKeys::LEFT : i == A_RIGHT ? HeldKeys::RIGHT : HeldKeys::DOWN;
        const int n = keys_.step(k, down_[i], prev_[i], dt, fall_);
        held_[i] = keys_.held(k);
        return n;
    }
    if (!down_[i] || !prev_[i]) { held_[i] = acc_[i] = 0; return down_[i] ? 1 : 0; }
    held_[i] += dt;
    const bool seek = i == A_SEEK_BACK || i == A_SEEK_FWD, ui = (i >= A_UI_UP && i <= A_UI_RIGHT) || i == A_UI_ERASE;
    const float delay = seek ? 0.35f : ui ? 0.32f : 0.13f, each = seek ? 0.2f : ui ? 0.09f : 0.033f;
    int n = 0;
    if (held_[i] >= delay) {
        acc_[i] += dt;
        while (acc_[i] >= each) { acc_[i] -= each; n++; }
    }
    return n;
}

void Input::setRemotePad(const unsigned char* buttons, const float* axes) {
    std::lock_guard<std::recursive_mutex> all(mutex_);
    std::unique_lock<std::mutex> lock(remoteMutex_);
    remote_ = true;
    std::memcpy(remoteButtons_, buttons, sizeof(remoteButtons_));
    std::memcpy(remoteAxes_, axes, sizeof(remoteAxes_));
    lock.unlock();
    sample(); // (each of them seen, however many come in a frame)
}

std::string Input::clipboard() const {
    const char* c = win_ ? glfwGetClipboardString(win_) : nullptr;
    return c ? std::string(c) : std::string();
}
