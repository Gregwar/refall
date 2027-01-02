#pragma once
// The frames' pace: 60 a second held first, whatever the machine; the picture's fineness gives way before it, in steps
// that are hardly seen. A machine with time to spare never sees any of this: its picture stays the full one. (The web
// has its own, web::adaptResolution.)
#ifndef REFALL_WEB
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <glad/gl.h>

// The frames' times: what the GPU takes for each (its own clock, read a few frames later: nothing waits), the late ones
// told in the log, on the Xbox or with REFALL_PACE_LOG=1.
class FramePace {
public:
    void start();         // (the GL functions loaded)
    void drawn();         // the frame's commands are all sent
    void wait();          // it has been given to the screen: how long to wait before the next one is prepared
    void shown(const char* scene, double song, int lateSound, bool play); // then (play: a level under way, its frames counted)
    void pause();         // the frame under way isn't counted (a world made in it)
    void begin();         // the first frame of a level
    double takeGpu();     // the GPU's time for a frame since the last call, ms, their median (-1: too few frames to tell)
    void forget() { recent_.clear(); }
    double gpu() const { return mean_; }        // the GPU's time for a frame, ms, smoothed
    double lateness() const { return lately_; } // the share of the last frames that came late
    double worstGpu() const; // the heaviest stretches since begin() (one half second in twenty is heavier), ms a frame
    void report(const char* scene); // the level's frames, told: how many over 17, 20 and 33 ms, the worst
private:
    static constexpr int RING = 6;
    void open(int k);
    void close();
    static FramePace* self_;
    GLuint q_[RING][2] = {};
    int full_[RING] = {}, marks_ = 0, at_ = 0, open_ = -1; // the stretches timed (bits), by frame; the one under way
    bool timing_ = false, deep_ = false, paused_ = false, log_ = false;
    GLsync fence_ = nullptr;
    int light_ = 0, n_ = 0, late_ = 0, gpuN_ = 0, sound_ = 0, songN_ = 0, over17_ = 0, over20_ = 0, over33_ = 0;
    std::vector<double> recent_, half_;
    double lately_ = 0, mean_ = 0, sum_ = 0, worst_ = 0, cpu_ = 0, gpu_ = 0, gpuWorst_ = 0;
    double songMax_ = 0;
    std::vector<double> halves_;
    std::chrono::steady_clock::time_point shown_{}, since_{};
};

// What the machine can do, and the resolution that follows from it: where a frame takes the GPU more than it has, a
// world's scene is drawn at a share of the screen's, enlarged along its edges, the pieces, the well and the HUD
// whole (World::scalableScene); where that is not enough, or not to be had, the whole world is, under the HUD
// (Renderer::setShare). A change remakes buffers, a frame or two lost: so each world starts at the share its
// heaviest moments should need on this GPU (measured on an Xbox Series S, see COSTS, and this GPU's speed beside it),
// goes straight to a lower one if that is not enough, and comes back up only from one song to the next. What was
// learnt is kept (<data>/gpu-pace.tsv).
class WorldPace {
public:
    // At the start, a GL context made, `lines` high: how fast this GPU is. Measured once (a hundredth of a second on a fast one),
    // then kept. Sets gfx::setLight.
    void measure(int width, int height);
    float scene = 1.f; // the share of the world's scene (Renderer::setSceneScale)
    float whole = 1.f; // of the whole world (Renderer::setShare)
    // The shares a world starts at (before it is made)
    void start(const char* world, bool scalable);
    // Every frame. busy: a world made, a change of world; toDrop: seconds to the next drop (-1: none)
    void update(double now, const char* world, bool busy, FramePace& pace);
    void songEnded(const char* world, FramePace& pace); // it may start higher next time
    // Worlds whose programs this machine's driver has built already (with this version of the game)
    bool prepared(const char* world) const { return prepared_.count(world) > 0; }
    void setPrepared(const char* world);
private:
    struct Known { int level = -1; bool scalable = false; };
    int predicted(const char* world) const;
    void apply(const Known& k);
    void save() const;
    double speed_ = 0;      // times a Series S takes for a pixel's work, for this window (1: the same)
    std::string gpu_, file_;
    std::map<std::string, Known> known_;
    std::set<std::string> prepared_;
    std::string world_;
    bool fresh_ = false;    // (testing: nothing read nor kept)
    double before_ = 0, changed_ = 0, looked_ = 0;
    int stuck_ = 0, over_ = 0, from_ = 0; // (from_: the level before the last step down)
    bool settled_ = false; // (a step down was no use in this song)
};
#endif
