#pragma once
// The web build (Emscripten, REFALL_WEB): what the browser does differently. The game runs on the page's main
// thread, which never waits: the browser calls the game's loop a frame at a time (requestAnimationFrame); the player's
// files (campaign progress, the menu's place) live in the browser's IndexedDB.
#ifdef REFALL_WEB
#include <functional>
#include <string>

#include "pointer.hpp"

struct GLFWwindow;

namespace web {

// Before anything reads them: the player's folders (<data>/refall) mounted from IndexedDB and filled from it, in the
// background: `then` once they are.
void mountStorage(std::function<void()> then);
// Writes changed files back to IndexedDB (every few seconds at most; `force`: now, e.g. after a run's progress).
void persist(double now, bool force = false);
// The game's loop: `frame` called at each of the browser's frames (requestAnimationFrame), until it returns false.
void runFrames(std::function<bool()> frame);
// The frame drawn (the browser shows it once `frame` returns): its cost sampled for adaptResolution.
void endFrame();
// A LOADING hint over the page (a world being made: the page about to stall).
void showLoading(bool on);
// The WebGL extensions the game uses where the browser has them (float render targets, dual-source blending, clip
// distances), and the canvas following the page's size.
void setupContext(GLFWwindow* win);
void toggleFullscreen(GLFWwindow* win);
// Adaptive resolution, once a frame: the canvas's pixels per CSS pixel lowered by steps while frames come late (60
// frames a second kept at any cost), raised one step at a time: soon when the frame's measured cost (CPU, and GPU where
// the browser times it) leaves room, else after a long calm (a step that brings the late frames back waits twice as
// long before the next try); late frames while the frame's measured cost is small aren't the game's (the browser's
// compositor, the system) and lower nothing. Per scene (a world, the menu), as their costs differ: a world starts at the top
// each time it comes and at each new `song`, the menu keeps its own; the top is the screen's own ratio, at most 2. The page hidden or unfocused, and its first 2 s back, aren't measured.
// A world whose scene is drawn at a share of the resolution (`scalable`, World::scalableScene) keeps the page at
// its full resolution and lowers that share instead (to 0.35), the pieces and the HUD staying sharp: sceneScale().
// Before either, a scene drawn apart (`splittable`, World::splittableScene) is drawn over 2 then 3 frames (a half, a
// third of the frame rate), the pieces and the HUD at every frame: sceneSplit().
void adaptResolution(int scene, bool scalable, bool splittable, int song);
float sceneScale();
float pageShare(); // the canvas's pixels against its best (each way): 1, less once lowered
int sceneSplit();
// Whether the current world's frames already cost too much: its resolution (or its scene's) two steps down or more
// (its scene's frame rate aside)
// (its light version then)
bool strained();
// The GPU's name as the browser has it (its debug extension's unmasked renderer, else the masked one)
std::string gpuName();
// OPTIONS > GRAPHICS > GPU (0 auto, 1 performance, 2 power saving): kept in the page's storage, asked for when the page
// makes its context next time (index.php)
void setGpuPreference(int gpu);
// OPTIONS > GRAPHICS > STATS: what a frame costs, in a corner of the page (always there with ?stats in its address)
void showStats(bool on);
// ?gfx=... in the page's address ("" without)
std::string gfxParam();
// ?lite=1 / ?lite=0 in the page's address: the worlds' light versions forced on or off (-1: neither)
int liteOverride();

// OPTIONS > CHECK FOR UPDATE: a newer version of the site looked for, fetched, and the page reloaded to it (index.php).
enum UpdateState { UPDATE_NONE = -1, UPDATE_IDLE, UPDATE_THERE, UPDATE_CHECKING, UPDATE_LATEST, UPDATE_COMING, UPDATE_FAILED }; // (none: this page can't; there: a newer one known already)
int updateState();
void checkUpdate();

// ---- A touch screen. The page says whether it is what one plays with (a touch: yes; a key, a gamepad: no more) and sends
// the touches on the picture; the game says what shows, so that the page puts its pad over play only.
bool touching();
float area();        // the share of the picture's height, from its top, that the page's pad leaves free (layout::area)
float menuLeft();    // the share of its width the pad's cross takes in the menus, held flat (layout::menuLeft)
float cssPx();       // the canvas's pixels in a CSS pixel
Pointer& pointer();
bool slowPressed(); // the pad's SLOW (the bonus), since last asked
enum TouchMode { TOUCH_HOME, TOUCH_MENU, TOUCH_PLAY, TOUCH_BREAK, TOUCH_PAUSE, TOUCH_WORD }; // (home: the screens with a corner free for the full screen's button; word: CLEARED across the screen)
void setTouchMode(TouchMode m, bool slowReady, bool skips, bool idle, bool trying, int ground); // (ground: what the page is painted around the picture, by a phone's camera: 0 black, 1 as the dark menu, 2 as the light one; trying: HANDLING's small well, SLOW's key a BACK; idle: on the title or in OPTIONS, no game under it: the page may reload; slowReady: the bonus full, its button lit; skips: the next song can be asked for)

} // namespace web
#endif
