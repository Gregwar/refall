#include "pace.hpp"

#ifndef REFALL_WEB
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <utility>
#include <vector>

#include "gpuprofile.hpp"
#include "platform.hpp"
#include "ugl.hpp"

using Clock = std::chrono::steady_clock;
static double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

// Test hook: REFALL_GPU_SLOW=K: this GPU taken for one K times slower: its times counted K times, and as much work added
// to each frame (the probe's passes), so that frames come late as they would there.
static double slowed() {
    static const double k = std::getenv("REFALL_GPU_SLOW") ? std::max(1.0, std::atof(std::getenv("REFALL_GPU_SLOW"))) : 1.0;
    return k;
}

// ---- The probe: a pass like the worlds' own (noise from sines, blending, half floats), its time the GPU's measure
namespace {
struct Probe {
    static constexpr int N = 1024;
    GLuint prog = 0, q = 0;
    ugl::Target t;
    double passMs = 0;
    void make() {
        if (prog) return;
        prog = ugl::program(ugl::FULLSCREEN_VS, R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform float uSeed;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
void main() {
    vec2 p = vUv * 9.0 + uSeed;
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 6; i++) { s += a * noise(p); p = p * 2.03 + 7.1; a *= 0.5; }
    frag = vec4(vec3(s) * 0.5, 0.5);
}
)", "gpu probe");
        t.create(N, N, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
        glGenQueries(1, &q);
    }
    void draw(int passes) {
        GLint fb = 0, vp[4], p0 = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
        glGetIntegerv(GL_VIEWPORT, vp);
        glGetIntegerv(GL_CURRENT_PROGRAM, &p0);
        const GLboolean blend = glIsEnabled(GL_BLEND), depth = glIsEnabled(GL_DEPTH_TEST);
        t.bind();
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(prog);
        for (int i = 0; i < passes; i++) {
            ugl::set1f(prog, "uSeed", (float)(i % 8));
            ugl::drawFullscreen();
        }
        if (!blend) glDisable(GL_BLEND);
        if (depth) glEnable(GL_DEPTH_TEST);
        glUseProgram((GLuint)p0);
        glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fb);
        glViewport(vp[0], vp[1], vp[2], vp[3]);
    }
    double time(int passes) { // ms a pass
        glBeginQuery(GL_TIME_ELAPSED, q);
        draw(passes);
        glEndQuery(GL_TIME_ELAPSED);
        GLuint64 ns = 0;
        glGetQueryObjectui64v(q, GL_QUERY_RESULT, &ns);
        return ns * 1e-6 / passes;
    }
    void drop() {
        if (prog) glDeleteProgram(prog);
        if (q) glDeleteQueries(1, &q);
        t.destroy();
        prog = q = 0;
    }
} g_probe;
} // namespace

// ====================================================================================================
// The frames' times
// ====================================================================================================

FramePace* FramePace::self_ = nullptr;

// (the median: one frame held by another program says nothing)
static double median(std::vector<double>& v) {
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    return v[v.size() / 2];
}

void FramePace::start() {
    self_ = this;
    // (the frame's own clock stands aside where something else times the GPU)
    for (const char* other : {"REFALL_GPU_PROFILE", "REFALL_GPUTIME", "REFALL_FRAME_STATS"})
        if (std::getenv(other)) return;
    timing_ = true;
    glGenQueries(2 * RING, &q_[0][0]);
#ifdef REFALL_XBOX
    log_ = true;
#else
    log_ = std::getenv("REFALL_PACE_LOG") != nullptr;
#endif
}

// The frame's two stretches: from its start to its first drawing into the window, from that one to its end, its commands sent
// between. (That one waits for the screen to let the image go, where the next frame is prepared while this one is drawn:
// timed in one piece, a frame gave 16 ms for 8. Elapsed times, not timestamps: those come back rounded to 17 ms from the Xbox's driver once
// it has been on for a day.)
void FramePace::open(int k) {
    if (!timing_ || open_ >= 0 || full_[at_]) return;
    glBeginQuery(GL_TIME_ELAPSED, q_[at_][k]);
    open_ = k;
    marks_ |= 1 << k;
}
void FramePace::close() {
    if (open_ < 0) return;
    glEndQuery(GL_TIME_ELAPSED);
    open_ = -1;
}

void FramePace::drawn() {
    if (!self_) return;
    if (n_ > 0) cpu_ += msSince(shown_);
    close();
    if (marks_ && !full_[at_]) { full_[at_] = marks_; at_ = (at_ + 1) % RING; }
    marks_ = 0;
    for (int i = 0; i < RING; i++) {
        if (!full_[i]) continue;
        GLint ready = 0;
        glGetQueryObjectiv(q_[i][full_[i] & 2 ? 1 : 0], GL_QUERY_RESULT_AVAILABLE, &ready);
        if (!ready) continue;
        double ms = 0;
        for (int k = 0; k < 2; k++)
            if (full_[i] >> k & 1) {
                GLuint64 ns = 0;
                glGetQueryObjectui64v(q_[i][k], GL_QUERY_RESULT, &ns);
                ms += slowed() * ns * 1e-6;
            }
        full_[i] = 0;
        gpu_ += ms;
        gpuWorst_ = std::max(gpuWorst_, ms);
        gpuN_++;
        mean_ += (std::min(ms, mean_ + 8.0) - mean_) * 0.15;
        recent_.push_back(ms);
        half_.push_back(ms);
        if (half_.size() == 30) { halves_.push_back(median(half_)); half_.clear(); }
    }
    if (slowed() > 1.0 && g_probe.prog && g_probe.passMs > 0) // (testing)
        g_probe.draw((int)std::lround(std::min(60.0, mean_ * (1.0 - 1.0 / slowed())) / g_probe.passMs));
}

// Until the GPU is done with the frame, so that nothing queues behind a key press. Where the GPU takes most of the time
// (or may at any moment, on a light machine), until it is done with the one before instead: the next frame is prepared
// while it draws this one. One after the other, 2.5 ms of preparing and 14.3 of drawing missed one frame in five on an
// Xbox Series S, and every other one from 14.5 on. (REFALL_FRAME_DEEP=0 or 1: held there)
void FramePace::wait() {
    static const int held = std::getenv("REFALL_FRAME_DEEP") ? std::atoi(std::getenv("REFALL_FRAME_DEEP")) : -1;
    if (mean_ > 9.0 || gfx::light()) { deep_ = true; light_ = 0; }
    else if (mean_ < 7.0 && ++light_ > 180) deep_ = false;
    if (held >= 0) deep_ = held > 0;
    if (!deep_ || !self_) {
        if (fence_) { glDeleteSync(fence_); fence_ = nullptr; }
        glFinish();
        return;
    }
    static bool hooked = false;
    if (!hooked) {
        hooked = true;
        gpuprofile::onWindow([] {
            self_->close();
            glFlush();
            if (self_->marks_ & 1) self_->open(1);
        }, [] {});
    }
    const GLsync now = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    if (fence_) {
        glClientWaitSync(fence_, GL_SYNC_FLUSH_COMMANDS_BIT, 200000000ull);
        glDeleteSync(fence_);
    } else glFlush();
    fence_ = now;
}

void FramePace::shown(const char* scene, double song, int lateSound, bool play) {
    if (!self_) return;
    const auto now = Clock::now();
    const double ms = std::chrono::duration<double, std::milli>(now - shown_).count();
    shown_ = now;
    marks_ = 0;
    open(0);
    gpuprofile::windowFrame();
    if (n_++ == 0) { since_ = now; return; }
    if (paused_) { paused_ = false; n_--; return; }
    sum_ += ms;
    worst_ = std::max(worst_, ms);
    late_ += ms > 20.0;
    lately_ += ((ms > 20.0 ? 1.0 : 0.0) - lately_) * 0.1;
    sound_ += lateSound;
    if (play) {
        songN_++;
        over17_ += ms > 17.7; // (a screen's own 16.7, a millisecond of the clock's grain)
        over20_ += ms > 20.0;
        over33_ += ms > 33.4;
        songMax_ = std::max(songMax_, ms);
    }
    if (!log_) {
        if (std::chrono::duration<double>(now - since_).count() >= 10.0) { n_ = 1; since_ = now; late_ = gpuN_ = sound_ = 0; sum_ = worst_ = cpu_ = gpu_ = gpuWorst_ = 0; }
        return;
    }
    // (REFALL_HITCH=ms: from that long on, and what it had to do, see gpuprofile::hitch)
    static const double hitch = std::getenv("REFALL_HITCH") ? std::atof(std::getenv("REFALL_HITCH")) : 25.0;
    if (ms > hitch) {
        std::printf("[pace] a frame of %.0f ms (%s, song %.2f s)\n", ms, scene, song);
        gpuprofile::hitch();
    }
    if (std::chrono::duration<double>(now - since_).count() < 10.0) return;
    std::printf("[pace] %s, song %.0f s: %.1f fps, %.0f%% late, worst %.0f ms; CPU %.1f ms, GPU %.1f ms, worst %.1f; sound late %d; of %d in play %d over 17.7, %d over 20, %d over 33, worst %.0f\n", scene, song,
                1000.0 * (n_ - 1) / sum_, 100.0 * late_ / (n_ - 1), worst_, cpu_ / n_, gpuN_ ? gpu_ / gpuN_ : -1.0, gpuWorst_, sound_, songN_, over17_, over20_, over33_, songMax_);
    n_ = late_ = gpuN_ = sound_ = 0;
    sum_ = worst_ = cpu_ = gpu_ = gpuWorst_ = 0;
}

void FramePace::pause() {
    paused_ = true;
    close();
    marks_ = 0;
}

void FramePace::begin() {
    songN_ = over17_ = over20_ = over33_ = 0;
    songMax_ = 0;
    half_.clear();
    halves_.clear();
}

void FramePace::report(const char* scene) {
    if (songN_ > 0 && log_)
        std::printf("[pace] level done: %s: %d frames, %d over 17.7 ms, %d over 20, %d over 33, the worst %.0f ms; the GPU's heaviest %.1f ms\n",
                    scene, songN_, over17_, over20_, over33_, songMax_, worstGpu());
}

double FramePace::worstGpu() const {
    if (halves_.size() < 20) return 0.0;
    std::vector<double> v = halves_;
    std::sort(v.begin(), v.end());
    return v[v.size() * 19 / 20];
}

double FramePace::takeGpu() {
    if (recent_.size() < 8) return -1.0;
    const double v = median(recent_);
    recent_.clear();
    return v;
}

// ====================================================================================================
// The resolution
// ====================================================================================================

namespace {
constexpr int SHARES = 7;
constexpr float SHARE[SHARES] = {1.f, 0.85f, 0.72f, 0.61f, 0.52f, 0.44f, 0.37f};
// A world's level: its scene's shares first, then (or at once, without a scene drawn apart) the whole world's.
int levels(bool scalable) { return scalable ? 2 * SHARES - 2 : SHARES - 1; } // (the last one)
void sharesAt(int level, bool scalable, float& scene, float& whole) {
    level = std::clamp(level, 0, levels(scalable));
    scene = scalable ? SHARE[std::min(level, SHARES - 1)] : 1.f;
    whole = scalable ? SHARE[std::max(0, level - (SHARES - 1))] : SHARE[level];
}
double pixels(int level, bool scalable) {
    float a, b;
    sharesAt(level, scalable, a, b);
    return (double)a * a * b * b;
}
// The heaviest half seconds measured on an Xbox Series S at 1080 lines (its drop, its late stage): at which level, ms.
// A world not here: light, or not measured.
struct Cost { const char* name; int level; float ms; };
constexpr Cost COSTS[] = {
    {"ARCHITECT", 2, 8.2f}, {"BIOME", 3, 8.f}, {"BRICKS", 1, 6.4f}, {"BRUTALIST", 2, 8.8f}, {"CITY", 3, 8.4f},
    {"CORAL REEF", 4, 9.5f}, {"DIORAMA", 0, 6.4f}, {"DOCKS", 3, 9.3f}, {"FLUO", 0, 7.5f}, {"GLOWING FOREST", 1, 7.6f},
    {"HEAT", 0, 7.2f}, {"ISLANDS", 1, 7.4f}, {"LIBRARY", 4, 6.2f}, {"LOST PANDA", 0, 7.f},
    {"MEGACITY", 1, 8.5f}, {"MIRROR", 0, 6.6f}, {"MYCELIUM", 0, 6.5f}, {"NEON", 0, 8.f}, {"ORBITAL STATION", 3, 6.f},
    {"ORIGAMI", 0, 8.f}, {"PLANKS", 0, 7.6f}, {"PRISM", 0, 5.7f}, {"RECYCLE", 0, 6.9f}, {"RUINS", 4, 8.2f},
    {"SHADOW", 0, 7.f}, {"SKY WHALE", 0, 6.8f}, {"SONAR", 0, 8.5f}, {"SWISS POSTER", 1, 6.9f}, {"TERRARIUM", 2, 8.2f},
    {"TIDE POOL", 1, 8.4f}, {"TOPOGRAPHY", 0, 6.3f}, {"WHITE ROOM", 0, 3.6f},
};
constexpr double PROBE_S = 0.194;     // the probe's pass on the Series S, ms
constexpr double WANTED = 12.0;      // what a frame should take the GPU at most, ms, of the 16.7
constexpr double TOO_MUCH = 13.4;    // more, and it goes a level down
constexpr double AT_MOST = 15.2;     // what still holds 60 a second, where going down doesn't help
// Where a level starts: lighter than that when its world's resolution alone can give it and stays close to the screen's (the
// upscaling hides it), for what a song's heaviest moments and another machine's memory add; what is wanted at most, else.
constexpr double EASY = 8.5;
double startsAt(int level, bool scalable) { return !scalable ? WANTED : level < 2 ? EASY : level == 2 ? EASY + 0.5 : level == 3 ? EASY + 1.5 : WANTED; }
} // namespace

void WorldPace::measure(int width, int height) {
    gpu_ = gfx::gpuName();
    fresh_ = std::getenv("REFALL_PACE_FRESH") != nullptr;
    file_ = (platform::appDataDir() / "gpu-pace.tsv").string();
    // Lines: "gpu <name> <ms of a pass>", "rules 2" (without it: levels learnt by an older version, which could go down for nothing: forgotten), "at <world> <level>", "ready <version> <world>"
    double pass = 0;
    bool rules = false;
    const std::string build = __DATE__ " " __TIME__;
    if (!fresh_) {
        std::ifstream f(file_);
        std::string line, name;
        while (std::getline(f, line)) {
            std::vector<std::string> c;
            for (size_t a = 0; a <= line.size();) {
                const size_t b = std::min(line.find('\t', a), line.size());
                c.push_back(line.substr(a, b - a));
                a = b + 1;
            }
            if (c.size() >= 3 && c[0] == "gpu") {
                if (c[1] != gpu_) break; // (another GPU: nothing of it holds)
                pass = std::atof(c[2].c_str());
            } else if (c.size() >= 2 && c[0] == "rules") rules = c[1] == "2";
            else if (rules && c.size() >= 3 && c[0] == "at") known_[c[1]].level = std::atoi(c[2].c_str());
            else if (c.size() >= 3 && c[0] == "ready" && c[1] == build) prepared_.insert(c[2]);
        }
    }
    const auto t0 = Clock::now();
    const bool measured = pass > 0;
    if (!measured) {
        g_probe.make();
        g_probe.time(1); // (its program built)
        pass = g_probe.time(8);
        // (a GPU at rest runs slowly, and wakes up over a few tenths of a second of work: one that looks slow is given them)
        for (double last = msSince(t0); pass / PROBE_S > 0.3 && last < 350.0; last = msSince(t0)) pass = std::min(pass, g_probe.time(8));
    } else if (slowed() > 1.0) g_probe.make();
    g_probe.passMs = pass;
    if (slowed() <= 1.0) g_probe.drop();
    speed_ = pass * slowed() / PROBE_S * ((double)width * height / (1920.0 * 1080.0));
#ifdef REFALL_XBOX
    gfx::setLight(true);
#else
    gfx::setLight(speed_ > 0.55 || gfx::integrated());
#endif
    std::printf("[pace] this GPU: %.3f ms a pass%s, %.2f times a Series S for this window: %s\n", pass, measured ? " (kept)" : "", speed_,
                gfx::light() ? "the lighter ways of drawing" : "all at its best");
    if (!measured) save();
}

int WorldPace::predicted(const char* world) const {
    for (const Cost& c : COSTS)
        if (!std::strcmp(c.name, world)) {
            const auto it = known_.find(world);
            const bool scalable = it != known_.end() && it->second.scalable;
            // (some of a frame's cost is not its pixels': its meshes, its shadows, its fixed buffers)
            for (int l = 0; l <= levels(scalable); l++)
                if (c.ms * speed_ * (0.3 + 0.7 * pixels(l, scalable) / pixels(c.level, scalable)) <= startsAt(l, scalable) * 1.02) return l;
            return levels(scalable);
        }
    return speed_ > 2.0 ? std::min(3, (int)std::ceil(speed_ - 1.0) / 2) : 0;
}

void WorldPace::apply(const Known& k) { sharesAt(std::max(0, k.level), k.scalable, scene, whole); }

void WorldPace::start(const char* world, bool scalable) {
    Known& k = known_[world];
    k.scalable = scalable;
    if (k.level < 0) k.level = predicted(world);
    world_ = world;
    before_ = 0;
    stuck_ = over_ = 0;
    settled_ = false;
    apply(k);
    if (scene < 1.f || whole < 1.f) std::printf("[pace] %s starts at level %d: its scene x%.2f, the whole x%.2f\n", world, k.level, scene, whole);
}

void WorldPace::update(double now, const char* world, bool busy, FramePace& pace) {
    if (world_ != world) return;
    if (busy || now - changed_ < 0.3) {
        pace.forget();
        looked_ = now;
        return;
    }
    if (now - looked_ < 0.15) return;
    const double gpu = pace.takeGpu(); // (over the last 8 frames at least)
    if (gpu < 0) return;
    looked_ = now;
    Known& k = known_[world_];
    if (before_ > 0) { // the first look after a step down: did it help?
        // (its geometry, not its pixels: on, but by one level at a time, a few times)
        if (gpu > 0.95 * before_ && gpu > TOO_MUCH) {
            stuck_++;
            if (gpu < AT_MOST) { // (the 60 a second hold as it is: its fineness back, and left alone until the next song)
                k.level = from_;
                settled_ = true;
                before_ = 0;
                changed_ = now;
                apply(k);
                std::printf("[pace] %s: no lighter so (GPU %.1f ms), its scene back to x%.2f\n", world, gpu, scene);
                save();
                return;
            }
        }
        before_ = 0;
    }
    // (twice in a row: another program may take the GPU for a tenth of a second)
    if (settled_ && gpu < AT_MOST) return;
    over_ = gpu > TOO_MUCH || pace.lateness() > (gpu > 8.0 ? 0.3 : 0.7) ? over_ + 1 : 0;
    if (over_ < 2 || k.level >= levels(k.scalable) || stuck_ > 3) return;
    over_ = 0;
    int l = k.level + 1;
    while (stuck_ == 0 && l < levels(k.scalable) && gpu * pixels(l, k.scalable) / pixels(k.level, k.scalable) > WANTED) l++;
    before_ = gpu;
    from_ = k.level;
    k.level = l;
    changed_ = now;
    apply(k);
    std::printf("[pace] %s: its scene x%.2f, the whole x%.2f (GPU %.1f ms)\n", world, scene, whole, gpu);
    if (!gfx::light()) { gfx::setLight(true); std::printf("[pace] the lighter ways of drawing from the next world on\n"); }
    save();
}

void WorldPace::songEnded(const char* world, FramePace& pace) {
    pace.report(world);
    const auto it = known_.find(world);
    if (it == known_.end() || it->second.level <= 0 || pace.worstGpu() <= 0) return;
    Known& k = it->second;
    // (all of it at ease where the level above would have been too: that one next time)
    if (pace.worstGpu() * pixels(k.level - 1, k.scalable) / pixels(k.level, k.scalable) < startsAt(k.level - 1, k.scalable) * 0.95) {
        k.level--;
        std::printf("[pace] %s: a level higher next time (the GPU's heaviest %.1f ms)\n", world, pace.worstGpu());
        save();
    }
}

void WorldPace::setPrepared(const char* world) {
    if (prepared_.insert(world).second) save();
}

void WorldPace::save() const {
    if (fresh_ || file_.empty()) return;
    std::ofstream f(file_);
    f << "gpu\t" << gpu_ << '\t' << g_probe.passMs << "\nrules\t2\n";
    for (const auto& [u, k] : known_)
        if (k.level >= 0) f << "at\t" << u << '\t' << k.level << '\n';
    for (const std::string& u : prepared_) f << "ready\t" << __DATE__ " " __TIME__ << '\t' << u << '\n';
}
#endif
