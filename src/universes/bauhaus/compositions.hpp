// BAUHAUS's variants and their compositions (included in bauhaus.cpp's unnamed namespace).
//
// Places are set on a 16:9 sheet, in board units: x -21.05 .. 21.05, y -11.84 .. 11.84, the strip the game is played on
// over |x| < 11.2 (what goes under it is hidden, and comes out on the other side); the HUD's corner lines are on the left,
// above y 9.3 and below -8.8. A form is a slot: its kind and height the same in all the variant's compositions, so that
// it slides, turns and grows from one to the next.

// Colors: an index in the variant's palette, or one of these.
enum { INK = -1, PAPER = -2 };

enum FormKind { DISC, RING, HALF, QUARTER, BOX, TRI };
struct SlotDef { FormKind kind; float h; }; // its height over the sheet (board units)

// A form in a composition. s, s2: a disc's radius; a ring's radius and width; a box's half length and half width; a
// triangle's half base and half height. rot: degrees counterclockwise (a half disc's, a triangle's top points up at 0).
// lvl: from which level it is there (0 calm, 1 mid, 2 peak). turn: degrees it turns by on each bar. slide: how far it goes
// along its axis (a box's length, a triangle's top) on every other bar, `beat` true: every second beat (a dot on its bar).
struct Put { int slot; float x, y, s, s2, rot; int col, lvl; float turn = 0.f, slide = 0.f; bool beat = false; };
// `wait`: how long each slot waits before it leaves for the next composition (a share of the move's length), so that the
// sheet is never bare on one side while forms cross under the strip.
struct Comp { Put p[12]; float wait[12]; };

// A form in the drop's set piece: where it stands (its place as seen, z over the ground), its turn in its own plane, the
// axis it swings about (degrees from the horizontal), a swing (its middle, its reach, degrees; its period in beats) or,
// spin true, half a turn every `period` beats; the colors of its two faces (its back is the one shown at first).
struct Act { float x, y, z, s, s2, roll, axis, mid, reach, period; bool spin; int front, back; };

struct Look {
    const char* name;
    unsigned sheet, strip, ink;   // the poster's ground, the strip's paper, the ink
    unsigned pal[6];              // the forms' colors (the first three also the HUD's little forms)
    int accent;                   // the HUD's, in the palette
    unsigned stage, stageAccent;  // the drop's ground, the accent over it
    bool stageSquare;             // it opens as a square, not a disc
    bool clear;                   // the papers are transparent, their colors mixing
    unsigned piece[7];            // I O T S Z J L
    SlotDef slot[12];
    Comp comp[4];
    Act act[12];
};

const Look LOOKS[] = {
    // Schmidt's poster of 1923: a great circle, red and black, on a tilted axis
    {"DESSAU", 0xece2cc, 0xf3ebd8, 0x1a1918, {0xd3301f, 0x1c4fa3, 0xf4b817, 0xc9bfa9, 0xe8dfca, 0x8c1d16}, 0, 0xc22a1b, 0xf6e7c4, false, false,
     {0x1c57b8, 0xf6bd12, 0xd62a20, 0x1b1a19, 0x1f8f58, 0x77bfe0, 0xf07f1c},
     {{DISC, 0.3f}, {HALF, 0.37f}, {RING, 0.2f}, {BOX, 0.5f}, {BOX, 0.62f}, {BOX, 0.27f}, {TRI, 0.56f}, {QUARTER, 0.17f},
      {BOX, 0.1f}, {DISC, 0.74f}, {DISC, 0.74f}, {DISC, 0.44f}},
     {{{{0, 19.3f, -3.2f, 8.1f, 0, 0, 0, 0}, {1, 19.3f, -3.2f, 5.2f, 0, 167.6f, INK, 0, 22.5f}, {11, 19.3f, -3.2f, 1.7f, 0, 0, PAPER, 1},
        {3, 0, 1.04f, 46, 0.32f, -12.4f, INK, 0}, {4, -16.8f, 3.55f, 4.4f, 0.62f, -12.4f, 1, 1, 0, 0.9f},
        {5, -16.2f, -3.9f, 2.9f, 2.9f, -12.4f, 2, 0, 0, 0.9f}, {8, 0, -1.6f, 46, 0.05f, -12.4f, INK, 1},
        {9, -14.2f, 4.16f, 0.62f, 0, 0, 0, 1, 0, 1.f, true}}, {0.4f, 0.4f, 0, 0, 0, 0.6f, 0, 0, 0, 0, 0, 0.4f}},
      {{{0, -20.0f, 0.3f, 8.5f, 0, 0, 0, 0}, {1, -20.0f, 0.3f, 8.5f, 0, 14, INK, 0, 0}, {11, -20.0f, 0.3f, 3.0f, 0, 0, PAPER, 0},
        {3, 0, 5.29f, 46, 0.32f, 14, INK, 1}, {5, 16.6f, -5.4f, 3.7f, 3.7f, 14, 2, 0, 0, 0.9f}, {4, 18.6f, 1.6f, 7.6f, 0.7f, 104, 1, 1},
        {9, 14.2f, 8.83f, 0.62f, 0, 0, 0, 1, 0, 1.f, true}, {8, 0, -3.0f, 46, 0.05f, 14, INK, 2}}, {0, 0, 0, 0, 0.2f, 0, 0, 0, 0, 0, 0, 0}},
      {{{0, 21.05f, 0.6f, 9.4f, 0, 0, INK, 0}, {11, 15.9f, 0.6f, 3.9f, 0, 0, 0, 0, 0, 1.2f}, {3, 0, 0.6f, 46, 0.32f, 0, INK, 1},
        {6, -16.4f, -3.4f, 4.0f, 3.6f, 0, 1, 0, 0, -0.8f}, {5, -14.6f, 4.0f, 3.0f, 3.0f, 0, 2, 1}, {8, -16.4f, 0.3f, 8.2f, 0.05f, 90, INK, 2},
        {4, 14.6f, -8.6f, 4.6f, 0.6f, 0, 1, 2, 0, 0.9f}}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
      {{{5, -19.6f, 0.2f, 5.6f, 5.6f, 32, 1, 0, 0, 0.9f}, {0, 16.6f, 4.6f, 4.8f, 0, 0, 0, 0}, {1, 16.6f, 4.6f, 4.8f, 0, 122, INK, 1, 22.5f},
        {3, 0, -5.7f, 46, 0.32f, 32, INK, 0}, {4, 17.6f, -4.9f, 6.4f, 0.75f, 32, 2, 1, 0, 0.9f}, {8, 0, -9.3f, 46, 0.05f, 32, INK, 1},
        {9, -13.6f, 1.4f, 0.8f, 0, 0, 2, 1}}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}},
     {{17.0f, -0.6f, 3.2f, 6.0f, 0, 0, 60, 0, 30, 32, false, 4, 4}, {17.0f, -0.6f, 4.9f, 4.2f, 0, 20, 60, 0, 37, 32, false, INK, INK},
      {17.0f, -0.6f, 3.2f, 7.6f, 0.4f, 0, -20, 0, 54, 32, false, INK, INK}, {17.0f, -0.6f, 3.0f, 46, 0.22f, 62, 62, 0, 0, 16, false, INK, INK},
      {-16.2f, 5.9f, 5.0f, 3.6f, 0.7f, 0, 0, 0, 40, 16, false, 4, 4}, {-16.2f, -4.9f, 3.0f, 2.8f, 2.8f, 0, 90, 0, 0, 16, true, 2, 2},
      {-16.2f, 1.2f, 4.6f, 3.6f, 3.1f, 180, 90, 40, 0, 12, true, INK, 4}, {}, {-16.2f, 0.3f, 3.0f, 8.4f, 0.07f, 90, 90, 0, 0, 16, false, INK, INK},
      {13.4f, -7.2f, 5.6f, 0.9f, 0, 0, 0, 0, 30, 16, false, 2, 2}, {}, {17.0f, -0.6f, 6.6f, 1.6f, 0, 0, 60, 0, 44, 32, false, 2, 2}}},

    // Circles in circles, sheaves of fine lines, an acute wedge
    {"KANDINSKY", 0xe9e6ee, 0xf4f2f4, 0x1c1b26, {0xd43a4e, 0x2a53b0, 0xf6c21c, 0x6d3fa0, 0x2f9a97, 0xf0a3b4}, 3, 0x1a1c4a, 0xf6c21c, false, false,
     {0x2a53b0, 0xf5c01a, 0xd8344a, 0x1c1b26, 0x7a46b4, 0x2c9f94, 0xf2884a},
     {{DISC, 0.28f}, {DISC, 0.35f}, {DISC, 0.42f}, {RING, 0.2f}, {BOX, 0.12f}, {BOX, 0.14f}, {BOX, 0.16f}, {TRI, 0.5f},
      {DISC, 0.56f}, {DISC, 0.62f}, {DISC, 0.68f}, {RING, 0.24f}},
     {{{{0, 17.2f, 2.6f, 5.6f, 0, 0, 3, 0}, {1, 17.7f, 3.2f, 3.5f, 0, 210, 0, 0, 0, 0.5f}, {2, 18.1f, 3.6f, 1.6f, 0, 210, INK, 0, 0, 1.1f},
        {3, 17.2f, 2.6f, 6.6f, 0.12f, 0, INK, 1}, {7, -16.9f, 0.9f, 2.0f, 7.6f, -24, 2, 0, 0, -0.7f}, {4, 0, -1.5f, 46, 0.06f, 16, INK, 0},
        {5, 0, -0.27f, 46, 0.06f, 19, INK, 1}, {6, 0, 0.98f, 46, 0.06f, 22, INK, 1}, {8, -14.2f, 4.2f, 1.5f, 0, 0, 1, 1},
        {9, 14.0f, -7.4f, 0.9f, 0, 0, 4, 1, 0, 0.8f, true}, {10, 16.6f, -9.0f, 0.5f, 0, 0, 0, 2}}, {0.2f, 0.2f, 0.2f, 0, 0, 0, 0, 0.4f, 0, 0, 0.2f, 0}},
      {{{0, -17.6f, -0.6f, 6.1f, 0, 0, 1, 0}, {1, -17.0f, -1.3f, 4.0f, 0, 210, 2, 0, 0, 0.6f}, {2, -16.4f, -1.9f, 1.9f, 0, 210, 0, 0, 0, 1.2f},
        {7, 17.6f, 1.6f, 2.0f, 9.6f, 20, 3, 0, 0, -1.0f}, {8, 14.4f, -5.2f, 2.2f, 0, 0, 4, 1}, {3, 14.4f, -5.2f, 3.0f, 0.12f, 0, INK, 2},
        {4, 0, -0.28f, 46, 0.06f, -22, INK, 0}, {5, 0, 1.38f, 46, 0.06f, -18, INK, 1}, {6, 0, 2.96f, 46, 0.06f, -14, INK, 1},
        {9, 13.6f, 6.8f, 0.8f, 0, 0, 0, 1, 0, 0.8f, true}}, {0.2f, 0.2f, 0.2f, 0, 0, 0, 0, 0.4f, 0, 0, 0, 0}},
      {{{3, 21.05f, -3.0f, 9.2f, 0.9f, 0, INK, 0}, {0, 21.05f, -3.0f, 6.9f, 0, 0, 4, 0}, {1, 21.05f, -3.0f, 4.6f, 0, 210, 2, 0, 0, -0.8f}, {2, 21.05f, -3.0f, 2.3f, 0, 210, 0, 0, 0, -1.5f},
        {8, -16.2f, 4.0f, 3.2f, 0, 0, 0, 0}, {9, -15.5f, 4.6f, 1.5f, 0, 0, INK, 1}, {11, -16.2f, 4.0f, 4.0f, 0.1f, 0, INK, 2},
        {7, -15.4f, -4.6f, 1.5f, 5.0f, -58, 1, 1}, {4, 0, -1.0f, 46, 0.06f, 58, INK, 1}, {5, -16.0f, -2.0f, 46, 0.06f, 32, INK, 1}, {6, -16.0f, -3.4f, 46, 0.06f, 32, INK, 1}}, {0.4f, 0.4f, 0.4f, 0, 0, 0, 0, 0, 0.2f, 0.2f, 0, 0}},
      {{{7, -17.4f, 0.9f, 3.2f, 7.6f, 0, 0, 0, 0, -0.6f}, {0, -15.6f, -2.8f, 3.4f, 0, 0, 1, 0}, {1, -15.2f, -2.4f, 2.0f, 0, 0, 5, 1}, {2, -14.9f, -2.1f, 0.9f, 0, 0, INK, 1},
        {3, 16.2f, 1.4f, 4.7f, 0.14f, 0, INK, 0}, {8, 16.2f, 1.4f, 3.6f, 0, 0, 2, 0}, {9, 17.0f, 2.2f, 1.7f, 0, 0, 3, 1},
        {4, 0, -3.4f, 46, 0.06f, 8, INK, 1}, {5, 0, -4.4f, 46, 0.06f, 8, INK, 1}, {6, 0, -5.4f, 46, 0.06f, 8, INK, 1},
        {10, 13.4f, -4.9f, 0.7f, 0, 0, 0, 1, 0, 0.8f, true}}, {0, 0, 0, 0, 0, 0, 0, 0, 0.2f, 0, 0, 0}}},
     {{16.6f, 3.0f, 2.4f, 5.4f, 0, 0, 40, 0, 30, 32, false, 3, 3}, {17.3f, 3.6f, 4.2f, 3.5f, 0, 0, 40, 0, 37, 32, false, 0, 0},
      {17.9f, 4.2f, 6.0f, 1.7f, 0, 0, 40, 0, 44, 32, false, 2, 2}, {16.6f, 3.0f, 3.0f, 7.0f, 0.18f, 0, 130, 0, 54, 32, false, PAPER, PAPER},
      {0, -1.5f, 1.0f, 46, 0.06f, 16, 16, 0, 0, 16, false, PAPER, PAPER}, {0, -0.27f, 1.4f, 46, 0.06f, 19, 19, 0, 0, 16, false, PAPER, PAPER},
      {0, 0.98f, 1.8f, 46, 0.06f, 22, 22, 0, 0, 16, false, PAPER, PAPER}, {-17.6f, 1.4f, 3.0f, 2.1f, 7.0f, -14, 76, 0, 36, 16, false, 2, 2},
      {-14.6f, -4.0f, 5.0f, 2.9f, 0, 0, 100, 0, 36, 16, false, 4, 4}, {-14.0f, -3.4f, 7.4f, 1.4f, 0, 0, 100, 0, 42, 16, false, 5, 5},
      {14.2f, -7.0f, 5.0f, 2.2f, 0, 0, 60, 0, 40, 16, false, 1, 1}, {-14.6f, -4.0f, 4.6f, 4.0f, 0.15f, 0, 10, 0, 56, 16, false, PAPER, PAPER}}},

    // Homage to the square: squares in squares, their colors playing on one another
    {"ALBERS", 0xe3b04b, 0xf5ecda, 0x2a211b, {0xd9621f, 0x5f7a45, 0xf0c04a, 0xb23a1e, 0x7a1f26, 0xf3dc9c}, 0, 0x6d1a22, 0xf0c04a, true, false,
     {0x3d6d9c, 0xf0b428, 0xb52a24, 0x2a211b, 0x5d8f3c, 0xa88fc0, 0xe87a26},
     {{BOX, 0.2f}, {BOX, 0.27f}, {BOX, 0.34f}, {BOX, 0.41f}, {BOX, 0.2f}, {BOX, 0.27f}, {BOX, 0.34f}, {BOX, 0.41f},
      {BOX, 0.16f}, {BOX, 0.16f}, {BOX, 0.16f}, {BOX, 0.16f}},
     {{{{0, 18.8f, -2.2f, 7.6f, 7.6f, 0, 5, 0}, {1, 18.8f, -3.4f, 5.7f, 5.7f, 90, 0, 0, 0, 0.7f}, {2, 18.8f, -4.6f, 3.8f, 3.8f, 90, 3, 0, 0, 1.4f}, {3, 18.8f, -5.5f, 2.1f, 2.1f, 90, 4, 1, 0, 2.1f},
        {4, -16.0f, 3.4f, 3.4f, 3.4f, 0, 1, 0}, {5, -16.0f, 2.9f, 2.4f, 2.4f, 90, 5, 0, 0, 0.4f}, {6, -16.0f, 2.4f, 1.4f, 1.4f, 90, 0, 0, 0, 0.8f}}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
      {{{4, -19.6f, 0.2f, 8.3f, 8.3f, 0, 4, 0}, {5, -19.6f, -1.1f, 6.2f, 6.2f, 90, 3, 0, 0, 0.8f}, {6, -19.6f, -2.4f, 4.1f, 4.1f, 90, 0, 0, 0, 1.6f}, {7, -19.6f, -3.4f, 2.3f, 2.3f, 90, 5, 1, 0, 2.3f},
        {0, 16.2f, -4.4f, 3.6f, 3.6f, 0, 5, 0}, {1, 16.2f, -4.9f, 2.5f, 2.5f, 90, 1, 0, 0, 0.4f}, {2, 16.2f, -5.4f, 1.4f, 1.4f, 90, 4, 0, 0, 0.8f}}, {0, 0, 0, 0, 0.6f, 0.6f, 0.6f, 0, 0, 0, 0, 0}},
      {{{0, 16.2f, 6.0f, 5.0f, 5.0f, 0, 1, 0}, {1, 16.2f, 5.2f, 3.7f, 3.7f, 90, 2, 0, 0, 0.5f}, {2, 16.2f, 4.4f, 2.4f, 2.4f, 90, 0, 0, 0, 1.0f}, {3, 16.2f, 3.8f, 1.2f, 1.2f, 90, 4, 1, 0, 1.4f},
        {4, 16.2f, -6.8f, 5.0f, 5.0f, 0, 4, 1}, {5, 16.2f, -7.6f, 3.7f, 3.7f, 0, 3, 1}, {6, 16.2f, -8.4f, 2.4f, 2.4f, 0, 5, 1},
        {8, -16.1f, 0.2f, 4.9f, 0.6f, 0, 3, 0}, {9, -16.1f, 1.8f, 4.9f, 0.6f, 0, 0, 1}, {10, -16.1f, -1.4f, 4.9f, 0.6f, 0, 4, 1}}, {0, 0, 0, 0, 0, 0, 0, 0, 0.2f, 0.2f, 0.2f, 0}},
      {{{4, -16.1f, 3.6f, 4.9f, 4.9f, 0, 0, 0}, {5, -16.1f, 2.8f, 3.6f, 3.6f, 90, 5, 0, 0, 0.5f}, {6, -16.1f, 2.0f, 2.3f, 2.3f, 90, 1, 0, 0, 1.0f},
        {0, 21.05f, 0, 9.0f, 9.0f, 0, 3, 0}, {1, 21.05f, -1.4f, 6.6f, 6.6f, 90, 4, 0, 0, 0.9f}, {2, 21.05f, -2.8f, 4.2f, 4.2f, 90, 2, 1, 0, 1.8f}}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}},
     {{16.8f, 0.6f, 1.6f, 7.2f, 7.2f, 0, 90, 0, 9, 32, false, 3, 3}, {16.8f, 0.2f, 3.6f, 5.6f, 5.6f, 0, 90, 0, 18, 32, false, 0, 0},
      {16.8f, -0.4f, 5.6f, 4.0f, 4.0f, 0, 90, 0, 27, 32, false, 2, 2}, {16.8f, -1.0f, 7.6f, 2.3f, 2.3f, 0, 90, 0, 36, 32, false, 1, 1},
      {-16.4f, 0.4f, 1.6f, 5.6f, 5.6f, 0, 0, 0, 10, 32, false, 2, 2}, {-16.4f, 0, 3.8f, 4.2f, 4.2f, 0, 0, 0, 22, 32, false, 3, 3},
      {-16.4f, -0.5f, 6.2f, 2.6f, 2.6f, 0, 0, 0, 34, 32, false, 5, 5}, {}, {}, {}, {}, {}}},

    // By night: the wedge and the disc, cream, red and yellow on black
    {"NACHT", 0x131211, 0x1d1b1a, 0xefe6d2, {0xe0321f, 0xefe6d2, 0xf7c51e, 0x35322f, 0x9c1f14, 0xa9a294}, 0, 0xe8dcc2, 0xd42c1b, false, false,
     {0x3f86f0, 0xf9c81f, 0xe8371f, 0xefe6d2, 0x35ae6b, 0xa884e8, 0xff8a24},
     {{DISC, 0.29f}, {TRI, 0.5f}, {BOX, 0.6f}, {BOX, 0.43f}, {RING, 0.17f}, {BOX, 0.36f}, {HALF, 0.22f}, {BOX, 0.12f}, {BOX, 0.12f}, {DISC, 0.72f},
      {DISC, 0.72f}, {BOX, 0.64f}},
     {{{{0, 18.4f, -2.2f, 7.0f, 0, 0, 1, 0}, {1, 13.6f, 2.4f, 2.6f, 6.4f, -133, 0, 0, 0, 1.0f}, {4, 18.4f, -2.2f, 8.2f, 0.1f, 0, INK, 2},
        {3, 0, -7.8f, 46, 0.4f, 47, 1, 1}, {6, -21.05f, -1.6f, 5.4f, 0, -90, 2, 0, 0, -0.7f}, {2, -15.8f, 5.0f, 4.2f, 0.7f, 47, 0, 1, 0, 0.9f}}, {0, 0, 0, 0, 0, 0, 0.2f, 0, 0, 0, 0, 0}},
      {{{6, -21.05f, 0.2f, 8.4f, 0, -90, 0, 0}, {0, -17.6f, 0.2f, 3.2f, 0, 0, 1, 0, 0, 0.9f}, {3, 0, 0.2f, 46, 0.4f, 0, 1, 1},
        {1, 16.4f, -4.2f, 4.2f, 4.4f, 180, 2, 0, 0, 0.9f}, {5, 16.4f, 5.2f, 3.0f, 3.0f, 0, 0, 1}, {7, 16.4f, 0, 14, 0.05f, 90, INK, 1}, {9, 13.2f, 0.2f, 0.9f, 0, 0, 0, 1, 0, 1.0f, true}}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
      {{{1, 19.0f, -1.4f, 8.2f, 6.6f, 90, 0, 0, 0, 1.0f}, {0, -16.0f, 2.2f, 4.3f, 0, 0, 1, 0}, {4, -16.0f, 2.2f, 5.3f, 0.1f, 0, INK, 2}, {3, 0, -1.8f, 46, 0.4f, -28, 1, 1},
        {2, -15.6f, -5.4f, 4.0f, 0.7f, -28, 2, 1, 0, 0.9f}, {9, 13.4f, 8.0f, 1.3f, 0, 0, 2, 1}}, {0.2f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
      {{{5, 18.6f, 3.4f, 5.4f, 5.4f, 20, 0, 0, 0, 0.9f}, {0, 15.2f, -4.6f, 3.4f, 0, 0, 1, 0}, {3, 0, 2.0f, 46, 0.4f, 20, 1, 1}, {2, 0, 0.2f, 46, 0.16f, 20, 0, 1},
        {6, -16.4f, -2.8f, 4.6f, 0, 20, 2, 0, 0, 0}, {9, -13.6f, -7.2f, 0.7f, 0, 0, 0, 1}}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}},
     {{17.0f, -0.6f, 3.0f, 6.0f, 0, 0, 50, 0, 30, 32, false, INK + 0, 0}, {14.6f, 3.4f, 7.4f, 2.6f, 5.6f, -133, 47, 0, 26, 16, false, 2, 2},
      {-16.2f, 3.4f, 7.2f, 4.4f, 0.8f, 47, 137, 0, 18, 16, false, 0, 0}, {0, -7.8f, 2.0f, 46, 0.34f, 47, 47, 0, 0, 16, false, 3, 3},
      {17.0f, -0.6f, 3.4f, 7.6f, 0.4f, 0, 140, 0, 54, 32, false, 3, 3}, {-15.0f, -5.0f, 4.0f, 2.4f, 2.4f, 0, 90, 0, 0, 16, true, 3, 0},
      {-16.6f, 0.4f, 3.0f, 5.2f, 0, -43, 47, 0, 34, 32, false, 2, 2}, {}, {}, {13.6f, -7.6f, 5.4f, 1.1f, 0, 0, 20, 0, 40, 16, false, 3, 3}, {}, {}}},

    // Transparent planes crossing, their colors mixing
    {"MOHOLY", 0xe3e3df, 0xf1f3f2, 0x16181a, {0xe23a2c, 0x3f78b5, 0xfac21e, 0xa9b2b6, 0x2c2f33, 0x6fc4e8}, 0, 0xf0bd1f, 0xb02418, false, true,
     {0x2f74c4, 0xf2bf1d, 0xdd3223, 0x1b1d20, 0x25946b, 0xd77fa6, 0x5c6670},
     {{DISC, 0.3f}, {BOX, 0.24f}, {BOX, 0.4f}, {BOX, 0.5f}, {BOX, 0.62f}, {BOX, 0.56f}, {RING, 0.2f}, {BOX, 0.1f}, {BOX, 0.12f}, {DISC, 0.7f},
      {HALF, 0.36f}, {BOX, 0.66f}},
     {{{{0, 17.4f, 2.0f, 6.0f, 0, 0, 0, 0}, {1, 17.0f, -3.6f, 9.6f, 2.5f, 58, 3, 0, 0, 1.0f}, {2, 16.6f, -1.6f, 8.4f, 1.9f, -26, 1, 1}, {4, 0, 5.3f, 46, 0.2f, -26, 4, 0},
        {3, -16.6f, 1.4f, 8.6f, 2.3f, 58, 2, 0, 0, -0.9f}, {5, -16.4f, 1.0f, 6.4f, 1.0f, -26, 0, 1, 0, 0.9f}, {7, 0, 3.2f, 46, 0.05f, 58, INK, 2}}, {0.6f, 0, 0, 0.4f, 0, 0.4f, 0, 0, 0, 0, 0, 0}},
      {{{1, -17.6f, 0.2f, 7.4f, 4.2f, 72, 1, 0}, {0, -15.4f, -2.6f, 4.4f, 0, 0, 2, 0, 0, -1.0f}, {2, -18.0f, 3.4f, 8.4f, 1.1f, -18, 0, 1}, {4, 0, -2.0f, 46, 0.2f, -18, 4, 0},
        {3, 16.4f, 0.6f, 11.5f, 1.8f, 72, 0, 0, 0, 1.0f}, {6, 16.6f, -7.2f, 3.6f, 0.12f, 0, INK, 1}, {5, 16.8f, 4.0f, 5.4f, 2.4f, -18, 3, 1}}, {0, 0.4f, 0, 0.2f, 0, 0, 0, 0, 0, 0, 0, 0}},
      {{{0, 20.0f, -4.4f, 8.6f, 0, 0, 2, 0}, {10, 20.0f, -4.4f, 8.6f, 0, 40, 0, 0, 22.5f}, {1, 15.0f, 4.0f, 10.0f, 1.6f, 40, 3, 1}, {4, 0, -6.4f, 46, 0.2f, 40, 4, 0},
        {3, -16.6f, -1.8f, 6.0f, 3.0f, 40, 3, 0, 0, 0.9f}, {2, -15.6f, 1.6f, 6.6f, 1.6f, -50, 1, 1}, {9, -14.4f, 6.4f, 1.4f, 0, 0, 0, 1}}, {0, 0, 0, 0.4f, 0, 0, 0, 0, 0, 0, 0, 0}},
      {{{3, 17.4f, 0, 14.0f, 2.8f, 90, 2, 0}, {2, 15.4f, 3.6f, 14.0f, 2.2f, 0, 0, 0}, {1, 15.0f, -5.4f, 14.0f, 1.2f, 0, 1, 1}, {0, -16.4f, 0.8f, 5.0f, 0, 0, 0, 0},
        {5, -14.8f, 0.3f, 8.0f, 1.3f, 90, 3, 1}, {4, 0, -2.6f, 46, 0.2f, 0, 4, 1}, {10, -16.4f, 0.8f, 5.0f, 0, 180, 2, 0, 22.5f}}, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.2f, 0}}},
     {{17.0f, 0.8f, 3.0f, 6.0f, 0, 0, 40, 0, 30, 32, false, 0, 0}, {16.4f, -2.6f, 4.6f, 7.4f, 2.4f, 58, 58, 0, 40, 32, false, 5, 5},
      {16.6f, 0.6f, 6.0f, 7.4f, 1.8f, -26, -26, 0, 44, 16, false, 0, 0}, {-16.6f, 1.0f, 3.4f, 7.6f, 2.6f, 58, 58, 0, 40, 32, false, 0, 0},
      {0, 5.3f, 2.0f, 46, 0.2f, -26, -26, 0, 0, 16, false, 4, 4}, {-16.4f, -1.0f, 5.4f, 6.0f, 2.0f, -26, -26, 0, 44, 16, false, 5, 5},
      {17.0f, 0.8f, 3.4f, 7.4f, 0.3f, 0, 130, 0, 54, 32, false, 4, 4}, {}, {}, {-14.4f, 5.4f, 6.0f, 1.8f, 0, 0, 30, 0, 40, 16, false, 0, 0}, {}, {}}},
};
constexpr int LOOK_COUNT = (int)(sizeof(LOOKS) / sizeof(LOOKS[0]));
