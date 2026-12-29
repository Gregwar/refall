#include "universes/pixel/blocks.hpp"

#include <algorithm>

#include "universes/pixel/canvas.hpp"

namespace pixu {

uint8_t joinsOf(const int (*cells)[2], int n, int x, int y) {
    static const int8_t D[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    uint8_t m = 0;
    for (int k = 0; k < 8; k++)
        for (int c = 0; c < n; c++)
            if (cells[c][0] == x + D[k][0] && cells[c][1] == y + D[k][1]) m |= (uint8_t)(1 << k);
    return m;
}

namespace {

// Is there a cell of the piece at (cx, cy), -1..1, round this one?
bool cellAt(uint8_t m, int cx, int cy) {
    static const uint8_t B[3][3] = {{J_UL, J_U, J_UR}, {J_L, 0, J_R}, {J_DL, J_D, J_DR}};
    if (cx < -1 || cx > 1 || cy < -1 || cy > 1) return false;
    return (cx == 0 && cy == 0) || (m & B[cy + 1][cx + 1]);
}

// The welded shape, square corners: whole cells, less the gap at the right and at the bottom where the piece ends.
bool solid(uint8_t m, int s, int i, int j) {
    const int cx = i < 0 ? -1 : i >= s ? 1 : 0, cy = j < 0 ? -1 : j >= s ? 1 : 0;
    if (!cellAt(m, cx, cy)) return false;
    const int a = i - cx * s, b = j - cy * s;
    const bool r = a == s - 1, d = b == s - 1;
    return (!r || cellAt(m, cx + 1, cy)) && (!d || cellAt(m, cx, cy + 1)) && (!(r && d) || cellAt(m, cx + 1, cy + 1));
}

bool body(uint8_t m, int s, int i, int j) {
    if (!solid(m, s, i, j)) return false;
    if (s < 8) return true; // (the previews)
    const bool l = solid(m, s, i - 1, j), r = solid(m, s, i + 1, j), u = solid(m, s, i, j - 1), d = solid(m, s, i, j + 1);
    return (l || u) && (r || u) && (l || d) && (r || d); // the corners cut by a pixel
}

// How many pixels of the piece lie on from here one way (0: this one is its edge), up to `most`.
int reach(uint8_t m, int s, int i, int j, int dx, int dy, int most) {
    int n = 0;
    while (n < most && solid(m, s, i + dx * (n + 1), j + dy * (n + 1))) n++;
    return n;
}

// The evening's sky: dark above, light at its foot, dithered as the sky behind is.
Tone dusk(int s, int i, int j, int up, int dn) {
    if (s < 8) return up == 0 ? T_DARK : dn <= 1 ? T_LIT : T_BASE;
    static const float LIGHT[5] = {1.f, 0.75f, 0.5f, 0.5f, 0.25f}, DARK[3] = {1.f, 0.5f, 0.25f};
    if (dn < 5 && dith(LIGHT[dn], i, j)) return T_LIT;
    if (up < 3 && dith(DARK[up], i, j)) return T_DARK;
    return T_BASE;
}

Tone makeTone(int size, uint8_t m, int i, int j) {
    if (!body(m, size, i, j)) return T_NONE;
    return dusk(size, i, j, reach(m, size, i, j, 0, -1, 9), reach(m, size, i, j, 0, 1, 14));
}
bool makeOutline(int size, uint8_t m, int i, int j) {
    return !body(m, size, i, j) && (body(m, size, i - 1, j) || body(m, size, i + 1, j) || body(m, size, i, j - 1) || body(m, size, i, j + 1));
}

// The well's cells, by joins: their tones, by pixel; their outline, by pixel from (-1, -1).
uint8_t tones[256][CELL * CELL], outlines[256][(CELL + 1) * (CELL + 1)];
bool ready = false;

} // namespace

void prepareBlocks() {
    if (ready) return;
    for (int m = 0; m < 256; m++) {
        for (int k = 0; k < CELL * CELL; k++) tones[m][k] = makeTone(CELL, (uint8_t)m, k % CELL, k / CELL);
        for (int k = 0; k < (CELL + 1) * (CELL + 1); k++) outlines[m][k] = makeOutline(CELL, (uint8_t)m, k % (CELL + 1) - 1, k / (CELL + 1) - 1);
    }
    ready = true;
}

bool blockOutline(int size, uint8_t joins, int i, int j) {
    return ready && size == CELL ? outlines[joins][(j + 1) * (CELL + 1) + i + 1] : makeOutline(size, joins, i, j);
}

Tone blockTone(int size, uint8_t joins, int i, int j) {
    return ready && size == CELL ? (Tone)tones[joins][j * CELL + i] : makeTone(size, joins, i, j);
}

} // namespace pixu
