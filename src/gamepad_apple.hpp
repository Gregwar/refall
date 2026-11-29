#pragma once

// macOS: the controllers as Apple's GameController framework reads them. GLFW reads controllers from their raw HID
// reports, and a controller macOS drives itself (a Switch Pro Controller: its driver switches it to reports its HID
// descriptor does not describe) then looks connected to GLFW but never moves. GameController reads it.
// (REFALL_APPLEPAD is defined on macOS; elsewhere there is no such controller.)

#include <string>
#include <vector>

namespace applepad {
// A controller with a gamepad layout, in GLFW's gamepad layout: buttons by position (A is the bottom face button), in
// GLFW's order (15); the axes (6): the sticks (Y down), then the triggers from -1 to 1.
struct Pad {
    std::string name;
    unsigned char buttons[15] = {};
    float axes[6] = {0, 0, 0, 0, -1, -1};
};
constexpr int MAX_PADS = 8;

#ifdef REFALL_APPLEPAD
// Watches the controllers: onChange is called (on the main thread) when one connects or disconnects.
void init(void (*onChange)());
// Every controller with a gamepad layout (at most MAX_PADS), in GameController's order.
void read(std::vector<Pad>* pads);
#else
inline void init(void (*)()) {}
inline void read(std::vector<Pad>* pads) { pads->clear(); }
#endif
} // namespace applepad
