#pragma once
// A video of a whole run as it is played (--clip with --mode 40 or garbage): each frame shown, and the sound the game mixes
// for it, from the first title card to a few seconds of the end screen. On a simulated clock, without a window.
#include <cstdio>
#include <string>
#include <vector>

#include "audio.hpp"

class RunClip {
public:
    void open(const std::string& path) { path_ = path; }
    bool on() const { return !path_.empty(); }
    // The frame just drawn (the window's back buffer), a 60th of a second of the game.
    void frame(int w, int h, AudioEngine& audio, bool gpuEncoder);
    bool close(); // the sound laid in; false when it failed
private:
    std::string path_;
    FILE* pipe_ = nullptr;
    int w_ = 0, h_ = 0;
    uint32_t rate_ = 48000;
    std::vector<unsigned char> px_;
    std::vector<float> sound_;
};
