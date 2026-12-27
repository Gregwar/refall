#pragma once
// A finger on the screen (or a mouse, one day), as the menu understands it: taps, drags sideways, two fingers brought
// together or apart. Fed with raw events in the frame's pixels (on the web, by the page: web.cpp), read once a frame.
#include <algorithm>
#include <cmath>
#include <utility>

struct Pointer {
    float px = 1.f; // the frame's pixels in a CSS pixel (what a finger is measured in)
    void down(float x, float y, double t) {
        on_ = true;
        moved_ = false;
        x0_ = x; y0_ = y;
        x_ = lastX_ = x;
        lastT_ = t;
        speed_ = 0.f;
    }
    void move(float x, float y, double t) {
        if (!on_) return;
        if (!moved_ && std::hypot(x - x0_, y - y0_) < SLOP * px) return;
        moved_ = true;
        drag_ += x - x_;
        x_ = x;
        if (t > lastT_) {
            speed_ += ((x - lastX_) / (float)(t - lastT_) - speed_) * std::min(1.f, (float)(t - lastT_) / 40.f);
            lastX_ = x;
            lastT_ = t;
        }
    }
    void up(double t) {
        if (on_ && !moved_) { tap_ = true; tapX_ = x0_; tapY_ = y0_; }
        else if (on_ && t - lastT_ < 80.0) drag_ += speed_ * FLICK; // (let go on its way: it goes on a little)
        on_ = false;
    }
    void cancel() { on_ = false; }
    void pinch(int way) { on_ = false; pinch_ = way; } // -1 together, 1 apart: once a gesture
    void clear() { on_ = tap_ = false; drag_ = 0.f; pinch_ = 0; }

    // what happened since last asked
    bool tap(float& x, float& y) {
        if (!std::exchange(tap_, false)) return false;
        x = tapX_; y = tapY_;
        return true;
    }
    float drag() { return std::exchange(drag_, 0.f); }
    int pinched() { return std::exchange(pinch_, 0); }

private:
    static constexpr float SLOP = 10.f, FLICK = 130.f; // CSS pixels before a touch is a drag; ms of its last speed added
    bool on_ = false, moved_ = false, tap_ = false;
    float x0_ = 0, y0_ = 0, x_ = 0, lastX_ = 0, tapX_ = 0, tapY_ = 0, drag_ = 0, speed_ = 0;
    double lastT_ = 0;
    int pinch_ = 0;
};
