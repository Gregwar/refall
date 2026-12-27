#pragma once
// The menu's small sounds: wood and felt, a soft muted marimba. Made by the game as they are first heard (no file), in the scale
// of the menu's song (G minor pentatonic; the song is in G minor, 72.5 / 145 BPM).
#include <cstdint>
#include <memory>
#include <vector>

class AudioEngine;

// What the menu has to say (Menu::takeSounds), a frame's.
struct MenuSound {
    enum Kind {
        MOVE, VALUE, PLANET, GOLD, // one a note (0 .. NOTES - 1): the focus moved; a value changed; the debrief: a level beaten for the first time, a perfect clear's light on a planet
        CONFIRM, BACK, ON, OFF, REFUSED,
        WIDE, DIVE,                // the whole voyage opens; the camera goes down to a level
        START, UNLOCK, BEST,       // a run starts; the debrief's level unlocked, its new best
        KINDS
    };
    static constexpr int NOTES = 8, NOTED = GOLD + 1;
    Kind kind = MOVE;
    int note = 0;     // (any: folded back into the notes there are, going up then down)
    float gain = 1.f;
};

class MenuSfx {
public:
    static int fold(int note);
    // (each sound is made the first time it is heard: under a millisecond)
    explicit MenuSfx(uint32_t sampleRate) : rate_((float)sampleRate) {}
    // Plays one, `now` in seconds: a little different each time; softer when a key is held or pressed fast, or while the menu's
    // song is quiet, and never two on top of each other (the one before fades out quickly).
    void play(AudioEngine& audio, const MenuSound& s, double now);

private:
    using Pcm = std::shared_ptr<const std::vector<float>>;
    static constexpr int TAKES = 2;
    const float rate_;
    Pcm make(int kind, int note, int take) const;
    Pcm bank_[MenuSound::KINDS][MenuSound::NOTES][TAKES];
    double last_ = -10, lastMove_ = -10;
    int run_ = 0; // moves in a row
    uint32_t rng_ = 0x9e3779b9u;
    float random(); // 0 .. 1
};
