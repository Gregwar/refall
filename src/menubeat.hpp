#pragma once
// The menu's music, listened to beforehand: 15 bands (bass to treble) 60 times a second, for the menu to move with it.
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

struct MenuBeat {
    static constexpr int BANDS = 15;
    static constexpr float RATE = 60.f;
    std::vector<std::array<float, BANDS>> frames; // each band 0 .. 1, eased (a quick rise, a slow fall)
    // `t` seconds into the music (it loops)
    void at(double t, float out[BANDS]) const;
    static std::shared_ptr<const MenuBeat> listen(const std::vector<int16_t>& stereo, uint32_t sampleRate);
};
