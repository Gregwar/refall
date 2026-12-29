#pragma once
// A level of the Voyage cleared: the word CLEARED over the whole screen, the game seen through its letters. From the moment the
// game stops, the picture goes dark but for them, one after another, on the song's beat; they stay as bright until they leave,
// one after another too, and the black they leave is the next song's title card's.
// The host does it over the finished picture, whatever the universe: the band of it behind the word is copied, the black laid,
// the letters drawn with it, lifted where it is dark. The scene is drawn once a frame, as in play.
#include <string>

#include <glad/gl.h>

#include "mathutil.hpp"
#include "menupaint.hpp"

class ClearedWord {
public:
    ~ClearedWord();
    // Everything it draws with, made and drawn once (as a run starts, on the black; the band's texture again as the window changes).
    void prepare(Painter& p, int w, int h);
    void room(int w, int h);
    // `left`: the song's last seconds; `beat`: its beats' length, `next`: how long until the next one; `stack`: the middle of the
    // stack on screen (pixels), where the word stands, or near it; `line`: what is under it.
    void start(float left, float beat, float next, float stack, const std::string& line);
    void stop() { on_ = false; }
    bool on() const { return on_; }
    // How light the picture is where the word will be, 0 .. 1 (the eye's): how much a dark one is lifted, all along the same.
    void setLight(float luma) { light_ = luma; }
    vec4 box(int w, int h) const;              // that place: x0, y0, x1, y1
    // A key: it leaves now, once it has been there for a moment; true when it does.
    bool skip(float t);
    bool skipped() const { return skipped_; }
    bool done(float t) const { return t >= end_; } // all black
    float end() const { return end_; }
    float hud(float t) const;                  // what is left of the game's letters
    void draw(Painter& p, float t, int w, int h);

private:
    struct Place { float x, base, size, cap; }; // the word's pen, its baseline, its letters' size and height
    Place place(Painter& p, float t, int w, int h) const;
    bool on_ = false, skipped_ = false;
    float first_ = 0.f, leave_ = 0.f, end_ = 0.f, stack_ = 0.f, light_ = 0.5f;
    std::string line_;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0, pic_ = 0;
    int pw_ = 0, ph_ = 0;
};
