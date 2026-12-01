#include "web.hpp"

#ifdef REFALL_WEB
#include <algorithm>
#include <cstdio>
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
EM_JS(void, refall_stats_show, (double fps, double cpu, double cpuMax, double gpu, double world, int scalable, int step, int steps), {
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
    d.textContent = Module.refallGpuName + "\n" + fps.toFixed(0) + " fps   cpu " + cpu.toFixed(1) + " ms (max " + cpuMax.toFixed(1) +
                    ")   gpu " + (gpu >= 0 ? gpu.toFixed(1) + " ms" : "n/a") + "\n" + gl.drawingBufferWidth + "x" + gl.drawingBufferHeight +
                    (scalable ? "   world x" + world.toFixed(2) + "  " : "   ") + "resolution x" + (Module.refallScale || 1).toFixed(2) + " (step " + step + "/" + steps + ")   dpr " + (Module.refallDpr || 1);
});

namespace {
std::function<void()> g_mounted;
std::function<bool()> g_frame;
double g_resumed = 0; // when the browser handed the frame over (ms)
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void refall_mounted() {
    if (g_mounted) std::exchange(g_mounted, nullptr)();
}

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
std::vector<double> g_wlevels; // a scalable world's shares of the resolution, the sharpest first (the page at its best)
bool g_scalable = false;       // the current scene's world scalable: its steps g_wlevels
double g_world = 1.0;
int g_level = 0, g_scene = -1000000, g_frames = 0, g_slow = 0;
double g_last = 0, g_changed = -1e9, g_calm = 0, g_up = -1e9, g_window = 0;
// what a frame costs, all told: sampled twice a second while a step up is possible (the frame's time from the browser
// handing it over to its drawing finished, glFinish waiting for the GPU), the most of the half second's samples (ms)
double g_cost = -1;
bool g_sample = false;

// The current scene's steps: the page's resolution; a scalable world's share first, then (at its least, frames still
// late) the page's resolution too, as a last resort
int steps() { return g_scalable ? (int)(g_wlevels.size() + g_levels.size()) - 1 : (int)g_levels.size(); }

void applyLevel(int level, double now) {
    level = std::clamp(level, 0, steps() - 1);
    g_level = level;
    g_changed = now;
    g_frames = g_slow = 0;
    g_window = now;
    static double page = -1.0;
    const int nw = (int)g_wlevels.size();
    const double want = !g_scalable ? g_levels[level] : level < nw ? g_levels[0] : g_levels[level - nw + 1];
    if (want != page) { page = want; refall_set_scale(want); }
    g_world = !g_scalable ? 1.0 : g_wlevels[std::min(level, nw - 1)];
    if (g_scalable) std::printf("[web] world x%.2f, resolution x%.2f (step %d of %d)\n", g_world, want, level + 1, steps());
    else std::printf("[web] resolution x%.2f (step %d of %d)\n", want, level + 1, steps());
}
} // namespace

// A discreet LOADING with a turning ring, top right, while a universe is made (its shaders compiled): a page element,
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

namespace web {

void showLoading(bool on) { refall_loading(on ? 1 : 0); }

void adaptResolution(int scene, bool scalable, int song) {
    const double now = emscripten_get_now() / 1000.0;
    if (g_levels.empty()) {
        const double top = std::min(refall_real_dpr(), 2.0);
        for (double s = top; s > 0.5 + 1e-3; s *= 0.85) g_levels.push_back(s);
        if (g_levels.empty() || g_levels.back() > 0.5 + 1e-3) g_levels.push_back(std::min(0.5, top));
        for (double s = 1.0; s > 0.35 + 1e-3; s *= 0.85) g_wlevels.push_back(s);
        g_wlevels.push_back(0.35);
        g_scalable = scalable;
        g_last = g_calm = now;
        applyLevel(0, now);
    }
    const double dt = now - g_last;
    g_last = now;
    static int lastSong = song;
    if (song != lastSong) { // a new song: a universe's step learned again (the same universe too)
        lastSong = song;
        if (scene >= 0 && scene == g_scene) g_scene = -1000000;
    }
    if (scene != g_scene) { // another scene: its own step
        if (g_scene != -1000000) g_scenes[g_scene].level = g_level;
        g_scene = scene;
        SceneRes& sr = g_scenes[scene];
        // a universe (a new song) starts at its best and adapts again: neither its last song's step nor the previous
        // universe's (whose steps may not mean the same: a scalable world's share, a flat scene's page resolution);
        // the menu keeps its own
        if (scene >= 0 || sr.level < 0) sr = SceneRes{0};
        g_cost = -1;
        g_calm = now;
        g_up = -1e9;
        g_scalable = scalable;
        applyLevel(sr.level, now);
        return;
    }
    // (a change's own hitch, a hidden or unfocused page and its return aren't counted)
    if (now - g_changed < 0.6 || dt > 2.0 || refall_pace_unreliable()) {
        g_window = now;
        g_frames = g_slow = 0;
        g_cost = -1;
        return;
    }
    g_frames++;
    if (dt > 0.0205) g_slow++; // a frame past 1/60 s (a missed refresh)
    if (now - g_window < 0.5 || g_frames < 3) return; // half a second's frames
    const double late = (double)g_slow / g_frames;
    const double cost = g_cost;
    g_frames = g_slow = 0;
    g_cost = -1;
    g_window = now;
    g_sample = g_level > 0; // (the next half second's sample)
    SceneRes& sr = g_scenes[scene];
    if (late > 0.15) { // (a song's load, a frame or two, stays under)
        if (now - g_up < 5.0) { // the step up just tried was too much: the next ones after a longer calm (no back and forth)
            sr.wait = std::min(sr.wait * 2.0, 240.0);
            sr.measured = false;
        }
        g_calm = now;
        const int down = late > 0.6 ? 2 : 1; // far behind: two steps at once
        if (g_level + 1 < steps()) applyLevel(g_level + down, now);
    } else if (late > 0.03) {
        g_calm = now;
    } else if (g_level > 0) {
        // a step up: soon (after 1.5 s of calm) when the frame's cost leaves room for its pixels (x1.38) within 11 ms
        // (without a measure: tried after the scene's calm wait)
        // (once such a step up failed in this scene, only after its calm wait, growing with each failure)
        const bool fits = cost < 0 || cost / (0.85 * 0.85) < 11.0, roomy = sr.measured && cost >= 0 && fits;
        if ((roomy && now - g_calm > 1.5) || (fits && now - g_calm > sr.wait)) {
            g_up = g_calm = now;
            applyLevel(g_level - 1, now);
        }
    }
}


bool strained() { return g_level >= 2; }

float worldScale() { return (float)g_world; }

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

void runFrames(std::function<bool()> frame) {
    g_frame = std::move(frame);
    emscripten_set_main_loop([] {
        g_resumed = emscripten_get_now();
        // ?stats: the frame's CPU time, its GPU time through timer queries read a few frames later (never waited on)
        static const bool stats = refall_stats_wanted();
        static const bool timer = stats && refall_extension("EXT_disjoint_timer_query_webgl2");
        static GLuint q[4] = {};
        static int qi = 0, qn = 0, frames = 0, gpuN = 0;
        static double t0 = 0, cpu = 0, cpuMax = 0, gpu = 0;
        constexpr GLenum TIME_ELAPSED = 0x88BF, QUERY_RESULT = 0x8866, QUERY_RESULT_AVAILABLE = 0x8867;
        if (timer && !q[0]) glGenQueries(4, q);
        if (timer && qn < 4) glBeginQuery(TIME_ELAPSED, q[qi]);
        const bool more = g_frame();
        if (stats) {
            if (timer && qn < 4) { glEndQuery(TIME_ELAPSED); qi = (qi + 1) % 4; qn++; }
            for (int k = 0; timer && qn > 0; k++) { // the oldest query first
                const GLuint o = q[(qi - qn + 4) % 4];
                GLuint ready = 0;
                glGetQueryObjectuiv(o, QUERY_RESULT_AVAILABLE, &ready);
                if (!ready) break;
                GLuint ns = 0;
                glGetQueryObjectuiv(o, QUERY_RESULT, &ns);
                gpu += ns * 1e-6;
                gpuN++;
                qn--;
            }
            const double now = emscripten_get_now(), c = now - g_resumed;
            cpu += c;
            cpuMax = std::max(cpuMax, c);
            frames++;
            if (t0 == 0) t0 = now;
            if (now - t0 >= 1000.0) {
                const int step = g_levels.empty() ? 1 : g_level + 1;
                refall_stats_show(frames * 1000.0 / (now - t0), cpu / frames, cpuMax, gpuN ? gpu / gpuN : -1.0,
                                  g_world, g_scalable ? 1 : 0, step, std::max(1, steps()));
                t0 = now;
                frames = gpuN = 0;
                cpu = cpuMax = gpu = 0;
            }
        }
        if (!more) emscripten_cancel_main_loop();
    }, 0, false);
}

void endFrame() {
    if (g_sample && g_resumed > 0) {
        g_sample = false;
        glFinish();
        const double ms = emscripten_get_now() - g_resumed;
        if (ms < 1000.0) g_cost = std::max(g_cost, ms);
    }
}

void setupContext(GLFWwindow* win) {
    const bool floats = refall_extension("EXT_color_buffer_float");
    refall_extension("EXT_color_buffer_half_float");
    refall_extension("OES_texture_float_linear");
    const bool blend = refall_extension("WEBGL_blend_func_extended");
    const bool clip = refall_extension("WEBGL_clip_cull_distance");
    ugl::setWebExtensions(blend, clip);
    refallWebClip = clip;
    std::printf("[web] float targets %s, dual-source blending %s, clip distances %s\n", floats ? "yes" : "NO",
                blend ? "yes" : "NO", clip ? "yes" : "no");
    emscripten_glfw_make_canvas_resizable(win, "window", nullptr);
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
