#pragma once

// macOS: the controllers as Apple's GameController framework reads them. GLFW reads controllers from their raw HID
// reports, and a controller macOS drives itself (a Switch Pro Controller: its driver switches it to reports its HID
// descriptor does not describe) then looks connected to GLFW but never moves. GameController reads it.

#ifdef __APPLE__
#include <string>

struct GLFWgamepadstate;

namespace applepad {
// Watches the controllers: onChange is called (on the main thread) when one connects or disconnects.
void init(void (*onChange)());
// The first controller with a gamepad layout: its name, and its state in GLFW's gamepad layout (buttons by position:
// A is the bottom face button; the stick's Y axis down; the triggers from -1 to 1). False when there is none.
bool present(std::string* name);
bool state(GLFWgamepadstate* st);
} // namespace applepad
#endif
