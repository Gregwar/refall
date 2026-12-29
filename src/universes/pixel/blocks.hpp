#pragma once
// PIXEL's blocks: a piece of the evening's sky, dark above, light at its foot, dithered as the sky behind is. A piece is one
// sprite drawn on the native grid, its corners cut by a pixel, in a dark outline: each of its pixels is a tone of its color's
// ramp, found from where the piece goes on round the cell (its eight neighbors laid by the same piece), so a stack met on
// entry, or a piece a cleared row went through, is whole.
#include <cstdint>

namespace pixu {

// The tones: nothing there (the well shows), then the ramp.
enum Tone : uint8_t { T_NONE = 0, T_INK, T_DARK, T_BASE, T_LIT, T_SHINE };

// Where the piece goes on round a cell (bits).
enum Join : uint8_t { J_L = 1, J_R = 2, J_U = 4, J_D = 8, J_UL = 16, J_UR = 32, J_DL = 64, J_DR = 128 };
// ... from its cells: those around (x, y) in a list of four.
uint8_t joinsOf(const int (*cells)[2], int n, int x, int y);

// The well's cells made ready, all the ways a piece can go on (at loading: nothing to work out in play).
void prepareBlocks();

// The tone of pixel (i, j) of a cell `size` pixels wide (its last column and row are the gap, where the piece ends).
// (from what prepareBlocks() made, for the well's cells)
Tone blockTone(int size, uint8_t joins, int i, int j);
// Does the piece's outline go through (i, j), -1 to size - 1: just off its body?
bool blockOutline(int size, uint8_t joins, int i, int j);

} // namespace pixu
