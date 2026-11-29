#include "gamepad_apple.hpp"

#include <GLFW/glfw3.h>

#import <GameController/GameController.h>

#include <cstring>

namespace applepad {
namespace {
GCController* first() {
    for (GCController* c in [GCController controllers])
        if (c.extendedGamepad) return c;
    return nil;
}
// The Home button opens the Games app by default: not while playing.
void keepHome(GCController* c) {
    if (@available(macOS 11.0, *)) {
        GCControllerButtonInput* home = c.extendedGamepad.buttonHome;
        if (home) home.preferredSystemGestureState = GCSystemGestureStateDisabled;
    }
}
} // namespace

void init(void (*onChange)()) {
    NSNotificationCenter* nc = [NSNotificationCenter defaultCenter];
    NSOperationQueue* main = [NSOperationQueue mainQueue];
    [nc addObserverForName:GCControllerDidConnectNotification object:nil queue:main usingBlock:^(NSNotification* n) {
        keepHome((GCController*)n.object);
        if (onChange) onChange();
    }];
    [nc addObserverForName:GCControllerDidDisconnectNotification object:nil queue:main usingBlock:^(NSNotification*) {
        if (onChange) onChange();
    }];
    for (GCController* c in [GCController controllers]) keepHome(c);
}

bool present(std::string* name) {
    GCController* c = first();
    if (!c) return false;
    if (name) *name = c.vendorName ? c.vendorName.UTF8String : "GAMEPAD";
    return true;
}

bool state(GLFWgamepadstate* st) {
    GCController* c = first();
    if (!c) return false;
    GCExtendedGamepad* g = c.extendedGamepad;
    std::memset(st, 0, sizeof(*st));
    auto set = [&](int b, GCControllerButtonInput* in) { st->buttons[b] = in && in.pressed ? GLFW_PRESS : GLFW_RELEASE; };
    set(GLFW_GAMEPAD_BUTTON_A, g.buttonA);
    set(GLFW_GAMEPAD_BUTTON_B, g.buttonB);
    set(GLFW_GAMEPAD_BUTTON_X, g.buttonX);
    set(GLFW_GAMEPAD_BUTTON_Y, g.buttonY);
    set(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, g.leftShoulder);
    set(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER, g.rightShoulder);
    set(GLFW_GAMEPAD_BUTTON_BACK, g.buttonOptions);
    set(GLFW_GAMEPAD_BUTTON_START, g.buttonMenu);
    set(GLFW_GAMEPAD_BUTTON_LEFT_THUMB, g.leftThumbstickButton);
    set(GLFW_GAMEPAD_BUTTON_RIGHT_THUMB, g.rightThumbstickButton);
    set(GLFW_GAMEPAD_BUTTON_DPAD_UP, g.dpad.up);
    set(GLFW_GAMEPAD_BUTTON_DPAD_DOWN, g.dpad.down);
    set(GLFW_GAMEPAD_BUTTON_DPAD_LEFT, g.dpad.left);
    set(GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, g.dpad.right);
    if (@available(macOS 11.0, *)) set(GLFW_GAMEPAD_BUTTON_GUIDE, g.buttonHome);
    st->axes[GLFW_GAMEPAD_AXIS_LEFT_X] = g.leftThumbstick.xAxis.value;
    st->axes[GLFW_GAMEPAD_AXIS_LEFT_Y] = -g.leftThumbstick.yAxis.value; // (up is positive for GameController)
    st->axes[GLFW_GAMEPAD_AXIS_RIGHT_X] = g.rightThumbstick.xAxis.value;
    st->axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] = -g.rightThumbstick.yAxis.value;
    st->axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = g.leftTrigger.value * 2.f - 1.f;
    st->axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = g.rightTrigger.value * 2.f - 1.f;
    return true;
}
} // namespace applepad
