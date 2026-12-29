#pragma once
// SWISS POSTER's five posters: each its palette, its seven pieces, its season and its light.
#include "mathutil.hpp"

namespace swiss {

struct Poster {
    const char* name;
    unsigned skyTop, skyMid, skyBot, haze, cloud, cloudSh, sun;
    unsigned snow, snowSh, rock, rockSh;
    unsigned alpLit, alp, alpSh;                // the mountains' green
    unsigned lake, lakeLit;
    unsigned meadowLit, meadow, meadowDk, shore;
    unsigned stone, stoneSh, wall, wallSh, roof, roofSh, timber, window;
    unsigned tree, treeLit, larch, larchLit;
    unsigned tunnel;                            // under the hill
    unsigned paper, ink, accent;
    unsigned pieces[7];                         // I O T S Z J L
    float snowLine, greenTop, larches;          // heights; the share of larches
    float haze0, hazeReach, hazeMost;
    float sunAz, sunEl, sunR, sunPath;          // the sun in the sky (degrees; the azimuth from the north), its path on the lake
};

extern const Poster POSTERS[];
extern const int POSTER_COUNT;

inline vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

} // namespace swiss
