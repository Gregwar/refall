// Plays every lesson of NOTEPAD's margins (src/universes/notepad/lessons.cpp) through the game's own rules and prints them; fails
// if a key is refused, or if a move does not show what it says (a spin that could be dropped, a combo that breaks...).
// cmake --build build --target lessoncheck && ./build/lessoncheck
#include <cstdio>

#include "universes/notepad/lessons.hpp"

using namespace notepad_lessons;

int main() {
    int bad = 0;
    const Game g;
    for (const Lesson& l : lessons()) {
        const Played r = play(l);
        const std::string why = check(l, r);
        std::printf("%-14s %s\n", l.name, why.empty() ? "ok" : ("WRONG: " + why).c_str());
        bad += !why.empty();
        for (size_t k = 0; k < r.plays.size(); k++) {
            const Play& p = r.plays[k];
            std::printf("    %c%s: turn %+d, kick (%+d, %+d), rows %d, combo %d\n", "IOTSZJL"[p.type], p.held >= 0 ? " (after a hold)" : "", p.turn, p.kick[0], p.kick[1], (int)p.full.size(), p.combo);
            int s[4][2], e[4][2];
            g.pieceCells(p.start, s);
            g.pieceCells(p.end, e);
            auto in = [](const int c[4][2], int x, int y) { for (int i = 0; i < 4; i++) if (c[i][0] == x && c[i][1] == y) return true; return false; };
            for (int y = Game::H - l.h; y < Game::H; y++) {
                std::printf("      ");
                for (int q = 0; q < 3; q++) {
                    for (int x = l.x; x < l.x + l.w; x++) {
                        const signed char c = (q == 2 ? p.after : p.before)[(size_t)(y * Game::W + x)];
                        std::putchar(q == 0 && in(s, x, y) ? 'o' : q == 1 && in(e, x, y) ? 'x' : c == 7 ? '#' : c >= 0 ? "IOTSZJL"[c] : '.');
                    }
                    std::printf("   ");
                }
                std::printf("\n");
            }
        }
    }
    std::printf("%d of %d lessons wrong\n", bad, (int)lessons().size());
    return bad ? 1 : 0;
}
