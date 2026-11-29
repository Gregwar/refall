#include "gamepad_apple.hpp"

#include <GLFW/glfw3.h>

#import <GameController/GameController.h>

// (built without ARC: every call runs in its own autorelease pool, or what GameController autoreleases, at every frame,
// would pile up in a pool nothing drains)

namespace applepad {
namespace {
// The Home button opens the Games app by default: not while playing.
void keepHome(GCController* c) {
    if (@available(macOS 11.0, *)) {
        GCControllerButtonInput* home = c.extendedGamepad.buttonHome;
        if (home) home.preferredSystemGestureState = GCSystemGestureStateDisabled;
    }
}
} // namespace

void init(void (*onChange)()) {
    @autoreleasepool {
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
}

void read(std::vector<Pad>* pads) {
    pads->clear();
    @autoreleasepool {
        for (GCController* c in [GCController controllers]) {
            GCExtendedGamepad* g = c.extendedGamepad;
            if (!g) continue;
            if ((int)pads->size() == MAX_PADS) break;
            Pad p;
            p.name = c.vendorName ? c.vendorName.UTF8String : "GAMEPAD";
            auto set = [&](int b, GCControllerButtonInput* in) { p.buttons[b] = in && in.pressed ? GLFW_PRESS : GLFW_RELEASE; };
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
            p.axes[GLFW_GAMEPAD_AXIS_LEFT_X] = g.leftThumbstick.xAxis.value;
            p.axes[GLFW_GAMEPAD_AXIS_LEFT_Y] = -g.leftThumbstick.yAxis.value; // (up is positive for GameController)
            p.axes[GLFW_GAMEPAD_AXIS_RIGHT_X] = g.rightThumbstick.xAxis.value;
            p.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] = -g.rightThumbstick.yAxis.value;
            p.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = g.leftTrigger.value * 2.f - 1.f;
            p.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = g.rightTrigger.value * 2.f - 1.f;
            pads->push_back(p);
        }
    }
}
} // namespace applepad
