#pragma once
// The common layout contract: every world puts the well, the previews, the gauge and the HUD anchors at the
// same screen places, so a change of world keeps the stack where it is (only its material and scene change).
//
// Board space: the well's cells lie on the plane z = 0, one unit per cell, centered on the origin: x in [-5, 5]
// (10 columns), y in [-10, 10] (20 visible rows), y up. Worlds draw the board in board space through the
// reference camera below (or one that maps the z = 0 plane to the same pixels: 3D worlds may move their scene
// and their light, but the well stays put). A world may let its camera breathe slightly (a dolly of up
// to ~4% at peaks): main.cpp places the HUD through the world's own project().
#include "game.hpp"
#include "mathutil.hpp"

namespace layout {

constexpr float BOARD_W = 10.f, BOARD_H = 20.f;

// Center of a board cell (game coordinates: x 0..9, y 0..21 from the top, the first HIDDEN rows hidden).
inline vec3 cellPos(float x, float y) {
    return {x - (BOARD_W - 1) * 0.5f, (float)(Game::H - 1) - y - (BOARD_H - 1) * 0.5f, 0.f};
}
// Game::shown() at a height of board space: how much of a cell is drawn there (fainter over the well's top); where a cell
// can't be half there (a solid one), `over` makes it paler instead, toward `ground` (by default a pale grey of its own light).
inline float shown(float y) { return Game::shown((float)(Game::H - 1) - (BOARD_H - 1) * 0.5f - y); }
// (`shownLit`: the same to the eye in a dark world that blends in light)
inline float shownLit(float y) { const float k = shown(y); return k * k; }
inline vec3 over(const vec3& c, float y, const vec3& ground) {
    const float k = shown(y);
    return k < 1.f ? lerp(ground, c, k) : c;
}
inline vec3 over(const vec3& c, float y) { return over(c, y, vec3(dot(c, vec3(0.3f, 0.5f, 0.2f)) * 0.5f + 0.35f)); }

// Anchors (board space, z = 0). Two sets: the wide one (a landscape screen) and a compact one for a narrow
// screen (a phone held upright: aspect under COMPACT_ASPECT), the HUD columns narrower and nearer the well, the
// previews and the gauge smaller, so the camera frames less and the well is bigger. setScreen() picks the set
// (the host calls it before making worlds and on every resize); the anchors read like constants.
constexpr float COMPACT_ASPECT = 0.8f;
inline bool compact = false;
inline float COL_X = 8.6f;                                 // the HUD columns' centers (+-)
inline vec3 HOLD_CENTER(-8.6f, 7.2f, 0.f);                 // the held piece
inline vec3 nextCenter(int i) { return {COL_X, 7.2f - i * 3.2f, 0.f}; } // the three next pieces
inline float previewScale(int i) { return (i == 0 ? 0.62f : 0.5f) * (compact ? 0.78f : 1.f); } // hold uses previewScale(0)
inline vec3 HOLD_LABEL(-8.6f, 9.4f, 0.f), NEXT_LABEL(8.6f, 9.4f, 0.f);
inline vec3 SCORE_ANCHOR(-8.6f, 1.5f, 0.f);               // score / lines / level column (top of it)
// Where that column's last line ends (BEST, or LEVEL while there is none; a little lower on a small window, whose
// letters are larger against the well): the host sets it with the lines, a plate behind them ends under it.
inline float SCORE_FOOT = -5.9f;
inline vec3 COMBO_ANCHOR(8.6f, -4.5f, 0.f);
inline vec3 GAUGE_CENTER(8.6f, -2.1f, 0.f);               // the bonus gauge (a ring of radius GAUGE_R)
inline float GAUGE_R = 1.f;
inline float PANE_HW = 1.7f;                              // a HUD pane's half width round a column's center
const vec3 SLOW_TOAST(0.f, 8.5f, 0.f), QUAD_TOAST(0.f, 6.5f, 0.f), LEVEL_TOAST(0.f, 2.f, 0.f);
// The HUD columns (board space x0, y0, x1, y1): keep the world quiet behind them.
inline float LEFT_COLUMN[4] = {-11.2f, -6.8f, -6.0f, 10.4f};
inline float RIGHT_COLUMN[4] = {6.0f, -3.6f, 11.2f, 10.4f};
// The width the camera frames (board units): the well and both columns, a margin.
inline float FRAME_W = 23.5f;
// Picks the wide or the compact set for a screen; true when it changed.
bool setScreen(int width, int height);
// The HUD's text scale for a screen: by its height (1 at 900 pixels, never under 1); compact, by its width too (the
// columns narrower: 1 at 600 pixels wide), never under 0.75.
// These floors are the screen's: where the picture is drawn with fewer pixels than it (the web's adaptive resolution,
// renderShare under 1), the letters shrink with it, or they would grow on the screen and run into each other.
inline float renderShare = 1.f;
// A touch screen in use (the web on a phone or a tablet): the frame's pixels in a CSS pixel, what fingers and small letters
// are measured in; 0: not touched.
inline float touchPx = 0.f;
// The widest a title card's words go, of the screen's width: between the two hands' keys on a phone held flat.
inline float cardW() { return touchPx > 0.f && !compact ? 0.46f : 0.86f; }
// The share of the picture's height, from its top, that the game is framed in: under 1 on a phone held upright, whose touch
// pad lies over the picture's foot (the world goes on behind it, the well stands clear above); 1 on any other screen.
inline float area = 1.f;
// The share of its width, from its left, that the menu's lists leave to the pad's cross on a phone held flat (0: none there).
inline float menuLeft = 0.f;
// What the game's words over the picture are centered in: its height, or that area's.
inline float areaH(float height) { return height * area; }
inline float hudScale(int width, int height) {
    const float byH = areaH((float)height) / 900.f, one = renderShare;
    if (!compact) return byH > one ? byH : one;
    const float byW = width / 600.f, k = byH < byW ? byH : byW;
    return k > 0.75f * one ? k : 0.75f * one;
}

// The reference camera: a straight front view framing the board and both HUD columns.
struct Camera {
    mat4 view, proj, vp;
    vec3 eye, target;
    float fovDeg = 38.f, dist = 0.f;
};
// distScale < 1 moves closer (a dolly), yaw turns around the board (radians).
Camera camera(int width, int height, float distScale = 1.f, float yaw = 0.f, float zNear = 0.5f, float zFar = 800.f);
// Board space -> pixels (top-left origin) through a view-projection.
vec2 project(const mat4& vp, const vec3& p, int width, int height);
// Board space -> pixels through the reference camera.
vec2 project(const vec3& p, int width, int height);

struct Rect { float x0, y0, x1, y1; }; // pixels, top-left origin
// The well (its 10 x 20 cells) on screen, through the reference camera.
Rect boardRect(int width, int height);

} // namespace layout
