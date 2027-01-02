#pragma once
// CUSTOM's (free play's) modes, their rules and their records (the menu's MODE row; --mode on the command line):
//   JOURNEY     the game goes on until it is lost, the levels rising with the lines: a new world for each song, a break
//               between two (called CONTINUOUS up to 1.1)
//   NONSTOP     the same in one world, the songs following each other without a break, as they do in the modes below
//   40 LINES    forty lines against the clock: one slow, constant fall (EASY's level 1), no level, no difficulty, no slow
//               motion; the fortieth line ends it
//   GARBAGE     a random, untidy stack to clean: won as soon as nothing is left above the third row from the bottom; the level
//               stays the one chosen
#include <cstdint>
#include <map>
#include <string>

#include "game.hpp"

enum FreeMode { FREE_JOURNEY = 0, FREE_FORTY, FREE_GARBAGE, FREE_NONSTOP, FREE_MODE_COUNT }; // (their numbers are kept in the players' files)

namespace freemodes {

constexpr int FORTY = 40;        // 40 LINES: how many
constexpr int GARBAGE_ROWS = 10; // GARBAGE: the rows the well starts with
constexpr int GOAL_ROWS = 3;     // and those that may be left at its end

constexpr int SHOWN[FREE_MODE_COUNT] = {FREE_JOURNEY, FREE_NONSTOP, FREE_FORTY, FREE_GARBAGE}; // as the menu shows them
inline int placeOf(int mode) { for (int i = 0; i < FREE_MODE_COUNT; i++) if (SHOWN[i] == mode) return i; return 0; }
const char* name(int mode);  // "40 LINES"
const char* about(int mode); // a word or two on it
bool parse(const std::string& s, int* mode); // --mode: journey, nonstop, 40, garbage
// Whether a mode's end is told by its time (40 LINES, GARBAGE), whether one chooses a difficulty and a level for it.
inline bool timed(int mode) { return mode == FREE_FORTY || mode == FREE_GARBAGE; }
inline bool nonstop(int mode) { return mode != FREE_JOURNEY; } // (no break between two songs, the same world)
inline bool levels(int mode) { return mode != FREE_FORTY; }

// "1:23.45" from hundredths of a second.
std::string clock(int64_t hundredths);

// The garbage: GARBAGE_ROWS rows, each full but for a hole or two that move from row to row, cut into pieces as a stack
// played would be (four cells welded, or what clears left of a piece). The same `seed`, the same garbage.
void layGarbage(Game& game, uint64_t seed);

// The computer at GARBAGE (autoplay): the best place for the falling piece, the next one placed after it; it digs, which
// Game::planMove doesn't know how to.
bool planDig(const Game& game, int& rot, int& x);

// A run's clock and its end. The clock starts as the first piece appears and only runs in play (tick).
struct Run {
    int mode = FREE_JOURNEY;
    bool started = false, won = false;
    double seconds = 0;
    float wonFor = 0;  // seconds since it was won
    int pieces = 0;    // placed
    void start(int m) { *this = Run{}; mode = m; }
    void event(const GameEvent& ev, const Game& game); // (once the game has done with it: its rows cleared)
    // Each frame: `now` in seconds, `playing` whether the game runs (no pause, no break, not over).
    void tick(double now, bool playing);
    int64_t hundredths() const { return (int64_t)(seconds * 100.0 + 1e-6); }
    int linesLeft(const Game& g) const { return g.lines() < FORTY ? FORTY - g.lines() : 0; }
private:
    double last_ = -1;
};
// What follows a win, in seconds of `wonFor`: the game fades away from WON_FADE on, the end screen comes at WON_END.
constexpr float WON_FADE = 1.35f, WON_END = 2.2f;

// The records of a save slot: a file of their own next to its progress (free-records.tsv: a version of the game without
// them passes it over), a line each: the mode (and the difficulty), the time in seconds, when. Lines it doesn't know are kept.
class Records {
public:
    void load(const std::string& path);
    void clear() { best_.clear(); others_.clear(); }
    int64_t best(int mode, int diff) const; // hundredths of a second, 0: none
    // A run won: true when it is a new record (saved at once unless `keep` is false: a computer's run).
    bool add(int mode, int diff, int64_t hundredths, bool keep = true);
    // Whether a file holds any record, and when the last one was made (seconds since the epoch).
    static bool any(const std::string& path, int64_t* when = nullptr);
private:
    struct Best { int64_t time = 0, when = 0; };
    static std::string key(int mode, int diff);
    std::string path_;
    std::map<std::string, Best> best_;
    std::string others_;
};

} // namespace freemodes
