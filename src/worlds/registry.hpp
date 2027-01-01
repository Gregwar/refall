#pragma once
// The world registry: every world the game knows, how to make one, and how much it suits a song.
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "world.hpp"

struct WorldEntry {
    const char* name;      // upper case, shown in the HUD corner and given to --world (any case)
    const char* blurb;     // one line: the look
    std::function<std::unique_ptr<World>()> make;
    // How well the world suits a song (relative weight, ~1 neutral; 0 never picked for that song). Null: 1.
    std::function<float(const SongLook&)> affinity;
    std::vector<std::string> variants; // the variants' names (upper case), in index order (at least one)
    bool hidden = false;   // never picked at random (test worlds); --world and the viewer still reach it
    // variants renamed or merged: their former names (upper case) and the index each now loads as (a saved setting,
    // a campaign or a --world naming one still works)
    std::vector<std::pair<std::string, int>> formerVariants = {};
    bool leads = false;    // the first of free play's worlds in the menu, whatever its place in registry.def
    std::vector<std::string> formerNames = {}; // the world renamed: what it was called (upper case), still understood
};

namespace worlds {
const std::vector<const WorldEntry*>& all();
int count();
const WorldEntry& entry(int i);
// Index of a world by name (any case), -1 if unknown.
int find(const std::string& name);
// A kept "id" or "id:VARIANT" as it is called today (a world or a variant renamed since); as it is when unknown.
std::string present(const std::string& kept);
// "NAME" or "NAME:VARIANT" (a variant name, any case, or its index): the index (-1 if unknown) and the variant
// (-1 if none or unknown).
int parse(const std::string& spec, int* variant);
// How often a world is picked (registry.def: 1 for generic atmospheres, lower for specific places).
float weight(int i);
// How many of the last worlds played are left out of the next pick (no repeats).
inline constexpr int RECENT_WORLDS = 10;
// A world for a song: weighted by affinity times weight, hidden worlds left out. `recent` lists the last worlds
// played (oldest first): none of them plays again while another one can, then only the oldest come back (and never
// `current` while another one can).
// `on`: the worlds it may pick (one entry each, 0 not that one; empty: all): free play's own choice of them.
int pick(const SongLook& look, uint64_t seed, int current, const std::vector<int>& recent = {}, const std::vector<char>& on = {});
// Its registry id ("white_room"), the same from one version of the game to the next: what a saved choice names it by.
const char* id(int i);
// "VECTOR · MONARCH": a world and one of its variants, as the HUD shows them (UTF-8 middle dot).
std::string label(int world, int variant);
// Checks a --world spec ("NAME" or "NAME:VARIANT"): true if it names a world (and, when one is given, a
// variant of it); otherwise prints what is unknown and what exists (the worlds, or that world's variants).
bool check(const std::string& spec);
// The next world in the registry order after `current` (hidden ones skipped unless `withHidden`, those not `on` too).
int next(int current, bool withHidden = false, const std::vector<char>& on = {});
} // namespace worlds
