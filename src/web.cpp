#include "web.hpp"

#ifdef REFALL_WEB
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <utility>
#include <vector>

#include <GLFW/glfw3.h>
#include <GLFW/emscripten_glfw3.h>
#include <emscripten.h>
#include <emscripten/html5.h>

#include "platform.hpp"
#include "ugl.hpp"


EM_JS(void, refall_mount, (const char* dir), {
    const d = UTF8ToString(dir);
    FS.mkdirTree(d);
    FS.mount(IDBFS, {}, d);
    FS.syncfs(true, (err) => {
        if (err) console.warn("[web] storage:", err);
        _refall_mounted();
    });
});

EM_JS(void, refall_sync, (), {
    if (Module.refallSyncing) { Module.refallSyncAgain = true; return; }
    Module.refallSyncing = true;
    FS.syncfs(false, (err) => {
        Module.refallSyncing = false;
        if (err) console.warn("[web] storage:", err);
        if (Module.refallSyncAgain) { Module.refallSyncAgain = false; _refall_sync_again(); }
    });
});

extern "C" EMSCRIPTEN_KEEPALIVE void refall_sync_again() { refall_sync(); }

// ?stats: what a frame costs on this device, in a corner of the page (the GPU's name, the frames a second, the game's
// CPU time and the GPU's per frame, the canvas's pixels and the resolution's step)
EM_JS(int, refall_stats_wanted, (), { return new URLSearchParams(location.search).has("stats") ? 1 : 0; });
// ?fixres: the resolution kept at its best whatever the frames (measuring what a scene costs, with ?stats)
EM_JS(int, refall_fixres_wanted, (), { return new URLSearchParams(location.search).has("fixres") ? 1 : 0; });
EM_JS(void, refall_stats_show, (double fps, double cpu, double cpuMax, double gpu, double world, int scalable, int split, int step, int steps), {
    const gl = GL.currentContext && GL.currentContext.GLctx;
    if (!gl) return;
    if (Module.refallGpuName === undefined) {
        const e = gl.getExtension("WEBGL_debug_renderer_info");
        Module.refallGpuName = e ? gl.getParameter(e.UNMASKED_RENDERER_WEBGL) : gl.getParameter(gl.RENDERER);
    }
    let d = document.getElementById("refallStats");
    if (!d) {
        d = document.createElement("div");
        d.id = "refallStats";
        d.style.cssText = "position:fixed;left:4px;top:4px;z-index:99;font:12px monospace;color:#7f7;background:rgba(0,0,0,.75);" +
                          "padding:4px 6px;white-space:pre;pointer-events:none";
        document.body.appendChild(d);
    }
    d.style.display = "block";
    // the pieces, the well and the HUD (BRICKS) drawn at every frame at the canvas's resolution; the scene behind them
    // (WORLD) at its share of it (a 3D one's, scalable) and, split over n frames, whole once every n frames
    const bw = gl.drawingBufferWidth, bh = gl.drawingBufferHeight;
    const ws = scalable ? world : 1;
    const n = Math.max(1, split);
    d.textContent = Module.refallGpuName + "\n" + fps.toFixed(0) + " fps   cpu " + cpu.toFixed(1) + " ms (max " + cpuMax.toFixed(1) +
                    ")   gpu " + (gpu >= 0 ? gpu.toFixed(1) + " ms" : "n/a") + "\n" +
                    "BRICKS " + bw + "x" + bh + "   " + fps.toFixed(0) + " fps\n" +
                    "WORLD  " + Math.round(bw * ws) + "x" + Math.round(bh * ws) + " (x" + ws.toFixed(2) + ")   " + (fps / n).toFixed(0) + " fps" +
                    (n > 1 ? " (drawn over " + n + " frames)" : "") + "\n" +
                    "resolution x" + (Module.refallScale || 1).toFixed(2) + " (step " + step + "/" + steps + ")   dpr " + (Module.refallDpr || 1);
});

namespace {
std::function<void()> g_mounted;
std::function<bool()> g_frame;
double g_resumed = 0; // when the browser handed the frame over (ms)
double g_frameAt = 0; // the browser's time for this frame (its requestAnimationFrame stamp, s): the refreshes' own pace
bool g_stats = false; // OPTIONS > GRAPHICS > STATS
bool g_finished = false; // the last frame waited for the GPU (glFinish): its successor's lateness is the measure's own
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void refall_mounted() {
    if (g_mounted) std::exchange(g_mounted, nullptr)();
}

EM_JS(char*, refall_gpu_name, (), {
    const gl = GL.currentContext && GL.currentContext.GLctx;
    let n = "";
    if (gl) {
        const e = gl.getExtension("WEBGL_debug_renderer_info");
        n = e ? gl.getParameter(e.UNMASKED_RENDERER_WEBGL) : gl.getParameter(gl.RENDERER);
    }
    return stringToNewUTF8(String(n || ""));
});

EM_JS(void, refall_gpu_preference, (int gpu), {
    try { localStorage.setItem("refallGpu", gpu === 1 ? "high-performance" : gpu === 2 ? "low-power" : ""); } catch (e) {}
});

EM_JS(char*, refall_gfx_param, (), { return stringToNewUTF8(new URLSearchParams(location.search).get("gfx") || ""); });

EM_JS(int, refall_extension, (const char* name), {
    const gl = GL.currentContext && GL.currentContext.GLctx;
    return gl && gl.getExtension(UTF8ToString(name)) ? 1 : 0;
});

// The canvas's resolution: GLFW sizes it by window.devicePixelRatio, which the page answers itself from then on
// (the screen's real ratio kept), then tells GLFW it changed.
EM_JS(double, refall_real_dpr, (), {
    if (Module.refallDpr === undefined) {
        Module.refallDpr = window.devicePixelRatio || 1;
        Module.refallScale = Module.refallDpr;
        Object.defineProperty(window, "devicePixelRatio", { get: () => Module.refallScale, configurable: true });
    }
    return Module.refallDpr;
});

EM_JS(void, refall_set_scale, (double s), {
    Module.refallScale = s;
    GLFW3.onScaleChange();
});

// The frame's time as the browser stamped it (document.timeline, the requestAnimationFrame's own stamp): set at the
// screen's refresh, whatever the page did before the game's frame began (events, the threads' messages)
EM_JS(double, refall_frame_stamp, (), {
    const t = document.timeline && document.timeline.currentTime;
    return typeof t === "number" ? t : performance.now();
});

// Whether the frames' pace says nothing now: the page hidden or without focus (the browser may slow its frames), or
// less than 2 s since it came back (its first frames late)
EM_JS(int, refall_pace_unreliable, (), {
    if (Module.refallFocusAt === undefined) {
        Module.refallFocusAt = performance.now();
        const mark = () => { Module.refallFocusAt = performance.now(); };
        for (const e of ["focus", "blur", "pageshow", "resize"]) addEventListener(e, mark);
        document.addEventListener("visibilitychange", mark);
    }
    return document.visibilityState !== "visible" || !document.hasFocus() || performance.now() - Module.refallFocusAt < 2000 ? 1 : 0;
});

namespace {
struct SceneRes {
    int level = -1;     // its step (-1: not met yet)
    double wait = 8.0;  // the calm before a step up is tried
    bool measured = true; // a step up as soon as the frame's cost leaves room (cleared once one fails: only after the wait)
};
std::map<int, SceneRes> g_scenes;
std::vector<double> g_levels;  // the ratios, the sharpest first
std::vector<double> g_wlevels; // a scalable scene's shares of the resolution, the sharpest first (the page at its best)
bool g_scalable = false;       // the current world's scene scalable: its steps g_wlevels
double g_sceneScale = 1.0;
int g_level = 0, g_scene = -1000000, g_frames = 0, g_slow = 0;
int g_lateRun = 0;             // half seconds of late frames in a row
// a few late frames a second, never 15 % of a half second (a GPU just over the budget, its peaks late): counted over
// 3 s (frames, the late ones, the GPU's busy time summed over the half seconds' averages)
int g_longFrames = 0, g_longSlow = 0, g_longN = 0;
double g_longBusy = 0, g_longT = 0;
double g_last = 0, g_changed = -1e9, g_calm = 0, g_up = -1e9, g_window = 0;
// what a frame costs, all told: sampled twice a second while a step up is possible (the frame's time from the browser
// handing it over to its drawing finished, glFinish waiting for the GPU), the most of the half second's samples (ms)
double g_cost = -1;
bool g_sample = false;
double g_page = -1.0; // the canvas's ratio set
bool g_fixed = false; // OPTIONS > GRAPHICS > RESOLUTION forced: no adapting
// the GPU's time per frame through timer queries where the browser has them (read a few frames later, never waited
// on): then a frame's cost is its CPU time plus the GPU's latest, and no frame waits for the GPU (glFinish)
bool g_timer = false;
double g_gpu = -1; // the latest frame's GPU time (ms)
// the half second's CPU and GPU times per frame, summed (their averages: how busy each one is; they overlap)
double g_busyCpu = 0, g_busyGpu = 0;
int g_busyN = 0;
void resetCost() {
    g_cost = -1;
    g_busyCpu = g_busyGpu = 0;
    g_busyN = 0;
}

// The current world's steps: a scalable scene's share of the resolution first (FSR 1 upscaling it, at 60 frames a
// second still), then that scene drawn apart over 2 frames (at 30 its frames a second at the least, never over 3: its
// things moving there trailed behind themselves), then the page's resolution too, as a last resort
bool g_splittable = false;
int g_split = 1;
int splits() { return g_splittable ? 1 : 0; }
int sceneSteps() { return g_scalable ? (int)g_wlevels.size() : 1; } // (the first: whole)
int steps() { return sceneSteps() + splits() + (int)g_levels.size() - 1; }
bool splitStep(int level) { return level >= sceneSteps() && level < sceneSteps() + splits(); }

void applyLevel(int level, double now) {
    level = std::clamp(level, 0, steps() - 1);
    g_level = level;
    g_changed = now;
    g_frames = g_slow = g_lateRun = 0;
    g_window = now;
    g_longFrames = g_longSlow = g_longN = 0;
    g_longBusy = 0;
    g_longT = now;
    const int nw = sceneSteps();
    g_split = level >= nw ? 1 + splits() : 1;
    const int page = std::max(0, level - nw - splits() + 1);
    const double want = g_levels[std::min(page, (int)g_levels.size() - 1)];
    if (want != g_page) { g_page = want; refall_set_scale(want); }
    g_sceneScale = !g_scalable ? 1.0 : g_wlevels[std::min(level, nw - 1)];
    if (g_scalable) std::printf("[web] scene 1/%d x%.2f, resolution x%.2f (step %d of %d)\n", g_split, g_sceneScale, want, g_level + 1, steps());
    else std::printf("[web] scene 1/%d, resolution x%.2f (step %d of %d)\n", g_split, want, g_level + 1, steps());
}
} // namespace

// A discreet LOADING with a turning ring, top right, while a world is made (its shaders compiled): a page element,
// so it shows whatever the frame (a black break too), and its ring keeps turning on the compositor while the page's
// own thread is stalled.
EM_JS(void, refall_loading, (int on), {
    let d = document.getElementById("refallLoading");
    if (!d) {
        if (!on) return;
        const st = document.createElement("style");
        st.textContent = "@keyframes refallSpin{to{transform:rotate(360deg)}}" +
            "#refallLoading{position:fixed;right:max(14px,env(safe-area-inset-right));top:58px;z-index:98;display:flex;align-items:center;" +
            "gap:8px;font:600 11px/1 system-ui,sans-serif;letter-spacing:.25em;color:rgba(255,255,255,.75);pointer-events:none;" +
            "text-shadow:0 0 6px rgba(0,0,0,.8);transition:opacity .15s}" +
            "#refallLoading i{width:12px;height:12px;border-radius:50%;border:2px solid rgba(255,255,255,.25);" +
            "border-top-color:rgba(255,255,255,.85);animation:refallSpin .7s linear infinite;will-change:transform}";
        document.head.appendChild(st);
        d = document.createElement("div");
        d.id = "refallLoading";
        d.innerHTML = "<i></i>LOADING";
        document.body.appendChild(d);
    }
    d.style.opacity = on ? "1" : "0";
});

// ---- the touches (see web.hpp)
namespace {
Pointer g_pointer;
bool g_touching = false, g_slowPressed = false;
float g_area = 1.f, g_menuLeft = 0.f;
} // namespace
extern "C" {
EMSCRIPTEN_KEEPALIVE void refall_touching(int on) {
    g_touching = on != 0;
    if (!on) g_pointer.clear();
}
// (the share of the picture's height over the pad; of its width, held flat, that the pad's cross takes in the menus)
EMSCRIPTEN_KEEPALIVE void refall_area(double share, double left) {
    g_area = (float)std::clamp(share, 0.4, 1.0);
    g_menuLeft = (float)std::clamp(left, 0.0, 0.4);
}
// (x, y in the canvas's pixels, px of them in a CSS pixel, t in ms)
EMSCRIPTEN_KEEPALIVE void refall_touch(int what, double x, double y, double px, double t) {
    if (what < 5) g_pointer.px = (float)px;
    switch (what) {
    case 0: g_pointer.down((float)x, (float)y, t); break;
    case 1: g_pointer.move((float)x, (float)y, t); break;
    case 2: g_pointer.up(t); break;
    case 3: g_pointer.cancel(); break;
    case 4: g_pointer.pinch(x < 0 ? -1 : 1); break;
    default: g_slowPressed = true; break;
    }
}
}
EM_JS(double, refall_css_px, (), {
    const c = Module.canvas;
    return c && c.clientWidth ? c.width / c.clientWidth : 1;
});
EM_JS(void, refall_touch_mode, (int mode, int ready, int skips, int idle, int trying, int ground), {
    if (window.refallTouchMode) window.refallTouchMode(mode, !!ready, !!skips, !!trying);
    window.refallIdle = !!idle;
    document.body.style.backgroundColor = ground === 2 ? "#f6f5fb" : ground ? "#05040d" : "#000";
    if (window.refallUpdate) window.refallUpdate.take();
});
EM_JS(int, refall_update_state, (), { return window.refallUpdate ? window.refallUpdate.state() : -1; });
EM_JS(void, refall_update_check, (), { if (window.refallUpdate) window.refallUpdate.check(); });

namespace web {

int updateState() { return refall_update_state(); }
void checkUpdate() { refall_update_check(); }

bool touching() { return g_touching; }
float area() { return g_area; }
float menuLeft() { return g_menuLeft; }
float cssPx() { return (float)refall_css_px(); }
Pointer& pointer() { return g_pointer; }
bool slowPressed() { return std::exchange(g_slowPressed, false); }
void setTouchMode(TouchMode m, bool slowReady, bool skips, bool idle, bool trying, int ground) {
    static int was = -1;
    const int now = (int)m * 64 + ground * 16 + (slowReady ? 1 : 0) + (skips ? 2 : 0) + (idle ? 4 : 0) + (trying ? 8 : 0);
    if (now == was) return;
    was = now;
    refall_touch_mode((int)m, slowReady ? 1 : 0, skips ? 1 : 0, idle ? 1 : 0, trying ? 1 : 0, ground);
}

bool g_loading = false; // LOADING shown (a world made, its first frames): its frames' times not counted
void showLoading(bool on) {
    refall_loading(on ? 1 : 0);
    g_loading = on;
}

std::string gpuName() {
    char* s = refall_gpu_name();
    std::string n = s ? s : "";
    std::free(s);
    return n;
}

void setGpuPreference(int gpu) { refall_gpu_preference(gpu); }

std::string gfxParam() {
    char* s = refall_gfx_param();
    std::string v = s ? s : "";
    std::free(s);
    return v;
}

void adaptResolution(int scene, bool scalable, bool splittable, int song) {
    const double now = g_frameAt > 0 ? g_frameAt : emscripten_get_now() / 1000.0;
    const bool finished = std::exchange(g_finished, false);
    if (g_levels.empty()) {
        const double top = std::min(refall_real_dpr(), 2.0);
        for (double s = top; s > 0.5 + 1e-3; s *= 0.85) g_levels.push_back(s);
        if (g_levels.empty() || g_levels.back() > 0.5 + 1e-3) g_levels.push_back(std::min(0.5, top));
        for (double s = 1.0; s > 0.35 + 1e-3; s *= 0.85) g_wlevels.push_back(s);
        g_wlevels.push_back(0.35);
        g_scalable = scalable;
        g_splittable = splittable;
        g_last = g_calm = now;
        applyLevel(0, now);
    }
    const double dt = now - g_last;
    g_last = now;
    static const bool fixed = refall_fixres_wanted();
    if (fixed) return;
    // OPTIONS > GRAPHICS > RESOLUTION forced: the screen's ratio times it, the scene whole, nothing adapted
    if (gfx::resolution() > 0.f) {
        const double want = g_levels[0] * gfx::resolution();
        if (want != g_page) { g_page = want; refall_set_scale(want); }
        g_sceneScale = 1.0;
        g_split = 1;
        g_fixed = true;
        return;
    }
    if (g_fixed) { // (back to AUTO: from the scene's step again)
        g_fixed = false;
        applyLevel(g_level, now);
    }
    static int lastSong = song;
    if (song != lastSong) { // a new song: a world's step learned again (the same world too)
        lastSong = song;
        if (scene >= 0 && scene == g_scene) g_scene = -1000000;
    }
    if (scene != g_scene) { // another scene: its own step
        if (g_scene != -1000000) g_scenes[g_scene].level = g_level;
        g_scene = scene;
        SceneRes& sr = g_scenes[scene];
        // a world (a new song) starts at its best and adapts again: neither its last song's step nor the previous
        // world's (whose steps may not mean the same: a scalable scene's share, a flat world's page resolution);
        // the menu keeps its own
        if (scene >= 0 || sr.level < 0) sr = SceneRes{0};
        resetCost();
        g_calm = now;
        g_up = -1e9;
        g_scalable = scalable;
        g_splittable = splittable;
        applyLevel(sr.level, now);
        return;
    }
    // (a change's own hitch, a hidden or unfocused page and its return aren't counted)
    static bool wasLoading = false;
    if (wasLoading && !g_loading) g_changed = now; // (and not the first ones after it)
    wasLoading = g_loading;
    if (now - g_changed < 0.6 || dt > 2.0 || g_loading || refall_pace_unreliable()) {
        g_window = now;
        g_frames = g_slow = 0;
        resetCost();
        return;
    }
    g_frames++;
    if (dt > 0.0205 && !finished) g_slow++; // a frame past 1/60 s (a missed refresh)
    if (now - g_window < 0.5 || g_frames < 3) return; // half a second's frames
    const double late = (double)g_slow / g_frames;
    const int halfFrames = g_frames, halfSlow = g_slow;
    const double cost = g_cost, busy = g_busyN < 3 ? -1 : std::max(g_busyCpu, g_busyGpu) / g_busyN;
    g_frames = g_slow = 0;
    resetCost();
    g_window = now;
    g_sample = g_level > 0 || g_timer; // (the next half second's sample: always where it costs nothing)
    SceneRes& sr = g_scenes[scene];
    // late frames while ours cost little (the CPU and the GPU, working side by side, each well within 1/60 s on
    // average: the GPU's timer counts the other pages' and the compositor's work in it too, a frame now and then): the
    // browser's or the screen's own misses (its compositor, another window, the system), which no resolution of ours
    // would bring back
    const bool notOurs = g_timer && busy >= 0 && busy < 12.0;
    g_lateRun = late > 0.15 && !notOurs ? g_lateRun + 1 : 0;
    g_longFrames += halfFrames;
    g_longSlow += halfSlow;
    if (busy >= 0) { g_longBusy += busy; g_longN++; }
    bool longLate = false;
    if (now - g_longT >= 3.0) {
        // over 3 s, more than 4 % late (2 or 3 a second, a stutter one sees) while our frames are busy (the GPU past
        // 11 ms on average: the browser's compositing comes on top, some 13 ms in all leave no margin): a step down
        const double busyLong = g_longN ? g_longBusy / g_longN : -1;
        longLate = g_longFrames > 0 && (double)g_longSlow / g_longFrames > 0.04 && (!g_timer || busyLong >= 11.0);
        g_longFrames = g_longSlow = g_longN = 0;
        g_longBusy = 0;
        g_longT = now;
    }
    if (late > 0.15 && notOurs) {
        g_calm = now;
    } else if (late > 0.15 && late <= 0.5 && g_lateRun < 2 && now - g_up >= 5.0) {
        g_calm = now; // (a short burst, a drop's flash or a compile: a step down only if it lasts a second)
    } else if (late > 0.15 || longLate) { // (a song's load, a frame or two, stays under)
        if (now - g_up < (longLate ? 8.0 : 5.0)) { // the step up just tried was too much: the next ones after a longer calm (no back and forth)
            sr.wait = std::min(sr.wait * 2.0, 240.0);
            sr.measured = false;
        }
        g_calm = now;
        const int down = late > 0.6 ? 2 : 1; // far behind: two steps at once
        if (g_level + 1 < steps()) applyLevel(g_level + down, now);
    } else if (late > 0.05) { // (a single hitch in the half second, a browser's own, doesn't put the step up off)
        g_calm = now;
    } else if (g_level > 0) {
        // a step up: soon (after 1.5 s of calm) when the frame's cost leaves room for its pixels (x1.38) within 11 ms
        // (without a measure: tried after the scene's calm wait)
        // (once such a step up failed in this scene, only after its calm wait, growing with each failure)
        // (after that wait, tried whatever the measure: an integrated GPU clocks itself down to the load, so a frame
        // reads some 10 ms however much room it has, and a step once lost would never come back)
        const double more = splitStep(g_level) ? 2.0 : 1.0 / (0.85 * 0.85);
        const bool fits = cost < 0 || cost * more < 11.0, roomy = sr.measured && cost >= 0 && fits;
        if ((roomy && now - g_calm > 1.5) || now - g_calm > sr.wait) {
            g_up = g_calm = now;
            applyLevel(g_level - 1, now);
        }
    }
}


bool strained() { return g_level >= 2 + splits(); }

float sceneScale() { return (float)g_sceneScale; }

float pageShare() { return g_page > 0 && !g_levels.empty() ? (float)(g_page / g_levels[0]) : 1.f; }

int sceneSplit() {
    static const int forced = std::getenv("REFALL_SPLIT") ? std::atoi(std::getenv("REFALL_SPLIT")) : 0; // (testing)
    return forced > 0 ? forced : g_split;
}

int liteOverride() {
    static const int v = EM_ASM_INT({
        const l = new URLSearchParams(location.search).get("lite");
        return l === "1" ? 1 : l === "0" ? 0 : -1;
    });
    return v;
}

void mountStorage(std::function<void()> then) {
    g_mounted = std::move(then);
    refall_mount(platform::appDataDir().string().c_str());
    // (the page saves once more when it is closed or hidden)
    EM_ASM({
        const save = () => { if (!Module.refallSyncing) FS.syncfs(false, () => {}); };
        // (and before it reloads to a newer version: `then` once all is stored)
        window.refallSave = (then) => { if (Module.refallSyncing) setTimeout(() => window.refallSave(then), 50); else FS.syncfs(false, () => then()); };
        addEventListener("pagehide", save);
        document.addEventListener("visibilitychange", () => { if (document.visibilityState === "hidden") save(); });
    });
}

void persist(double now, bool force) {
    static double last = 0;
    if (!force && now - last < 3.0) return;
    last = now;
    refall_sync();
}

void showStats(bool on) {
    if (g_stats && !on && !refall_stats_wanted()) EM_ASM({ const d = document.getElementById("refallStats"); if (d) d.style.display = "none"; });
    g_stats = on;
}

void runFrames(std::function<bool()> frame) {
    g_frame = std::move(frame);
    emscripten_set_main_loop([] {
        g_resumed = emscripten_get_now();
        g_frameAt = refall_frame_stamp() / 1000.0;
        // the frame's GPU time through timer queries (the adaptive resolution's measure, ?stats), read a few frames
        // later, never waited on
        static const bool asked = refall_stats_wanted();
        const bool stats = asked || g_stats;
        static const bool timer = g_timer = refall_extension("EXT_disjoint_timer_query_webgl2");
        static GLuint q[4] = {};
        static int qi = 0, qn = 0, frames = 0, gpuN = 0;
        static double t0 = 0, cpu = 0, cpuMax = 0, gpu = 0;
        constexpr GLenum TIME_ELAPSED = 0x88BF, QUERY_RESULT = 0x8866, QUERY_RESULT_AVAILABLE = 0x8867, GPU_DISJOINT = 0x8FBB;
        if (timer && !q[0]) glGenQueries(4, q);
        // (the frame's timer stops where a scene's shares are timed: that frame's measure dropped)
        static bool running = false, partial[4] = {};
        if (timer) scenesplit::setTimers(true, [] {
            if (!running) return;
            glEndQuery(TIME_ELAPSED);
            running = false;
        });
        const bool timing = timer && qn < 4;
        if (timing) { glBeginQuery(TIME_ELAPSED, q[qi]); running = true; }
        const bool more = g_frame();
        if (timing) {
            partial[qi] = !running;
            if (running) glEndQuery(TIME_ELAPSED);
            running = false;
            qi = (qi + 1) % 4;
            qn++;
        }
        if (timer) {
            GLint disjoint = 0; // (the GPU's clock disturbed: the queries in flight mean nothing)
            glGetIntegerv(GPU_DISJOINT, &disjoint);
            for (int k = 0; qn > 0; k++) { // the oldest query first
                const int oi = (qi - qn + 4) % 4;
                const GLuint o = q[oi];
                GLuint ready = 0;
                glGetQueryObjectuiv(o, QUERY_RESULT_AVAILABLE, &ready);
                if (!ready) break;
                GLuint ns = 0;
                glGetQueryObjectuiv(o, QUERY_RESULT, &ns);
                qn--;
                if (disjoint || partial[oi]) continue;
                g_gpu = ns * 1e-6;
                gpu += g_gpu;
                gpuN++;
            }
        }
        if (stats) {
            const double now = emscripten_get_now(), c = now - g_resumed;
            cpu += c;
            cpuMax = std::max(cpuMax, c);
            frames++;
            if (t0 == 0) t0 = now;
            if (now - t0 >= 1000.0) {
                const int step = g_levels.empty() ? 1 : g_level + 1;
                refall_stats_show(frames * 1000.0 / (now - t0), cpu / frames, cpuMax, gpuN ? gpu / gpuN : -1.0,
                                  g_sceneScale, g_scalable ? 1 : 0, sceneSplit(), step, std::max(1, steps()));
                t0 = now;
                frames = gpuN = 0;
                cpu = cpuMax = gpu = 0;
            }
        }
        if (!more) emscripten_cancel_main_loop();
    }, 0, false);
}

void endFrame() {
    if ((!g_sample && !g_timer) || g_resumed <= 0) return;
    // what the frame cost: its CPU time and the GPU's (the timer queries' latest), else the frame waits for the GPU
    // (twice a second: glFinish, its successor then not counted late)
    double ms;
    if (g_timer) {
        if (g_gpu < 0) return;
        const double cpu = emscripten_get_now() - g_resumed;
        ms = cpu + g_gpu;
        if (ms < 1000.0) { g_busyCpu += cpu; g_busyGpu += g_gpu; g_busyN++; }
    } else {
        g_sample = false;
        glFinish();
        g_finished = true;
        ms = emscripten_get_now() - g_resumed;
    }
    if (ms < 1000.0) g_cost = std::max(g_cost, ms);
}

void setupContext(GLFWwindow* win) {
    const bool floats = refall_extension("EXT_color_buffer_float");
    refall_extension("EXT_color_buffer_half_float");
    refall_extension("OES_texture_float_linear");
    refall_extension("KHR_parallel_shader_compile"); // (see ugl::settlePrograms)
    const bool blend = refall_extension("WEBGL_blend_func_extended") && !std::getenv("REFALL_NO_DUAL"); // (testing: without it)
    const bool clip = refall_extension("WEBGL_clip_cull_distance");
    ugl::setWebExtensions(blend, clip);
    refallWebClip = clip;
    std::printf("[web] float targets %s, dual-source blending %s, clip distances %s\n", floats ? "yes" : "NO",
                blend ? "yes" : "NO", clip ? "yes" : "no");
    emscripten_glfw_make_canvas_resizable(win, "#stage", nullptr); // (the page's place for the picture: web/index.php)
    // gamepads the page saw before the game's window existed (the browser announces each one once, at its first
    // button press, e.g. the one that started the game): announced again, now that GLFW listens
    EM_ASM({
        for (const pad of (navigator.getGamepads ? navigator.getGamepads() : []))
            if (pad && pad.connected) {
                const e = new Event("gamepadconnected");
                e.gamepad = pad;
                dispatchEvent(e);
            }
    });
}

void toggleFullscreen(GLFWwindow* win) {
    if (emscripten_glfw_is_window_fullscreen(win)) emscripten_exit_fullscreen();
    else emscripten_glfw_request_fullscreen(win, false, true);
}

} // namespace web
#endif
