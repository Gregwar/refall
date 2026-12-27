#pragma once
// Game modes beyond the music: the difficulty (EASY, NORMAL, HARD, EXPERT), the campaign (the Voyage: levels played in
// a row, each a song at a velocity fixed by the campaign data, data/campaign.tsv), the player's campaign progress
// (levels beaten, zones cleared and best scores, per difficulty, saved in the user data folder) and a run through it.
//
// The player's words: a LEVEL is one song in its universe, numbered through the whole voyage (1 .. 60); a ZONE is a
// group of levels (4 in the shipped campaign). The code and its files say "stage" for a zone and "song" for a level's
// place in its zone. Everything here counts from 0.
#include <cstdint>
#include <map>
#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "difficulty.hpp"

const char* difficultyName(int d); // "EASY", "NORMAL", "HARD", "EXPERT", "MASTER"
// Free play: the gravity multiplier of each difficulty (on every level's speed); HARD is the game as it was, EXPERT
// 1.4 times it, MASTER too (from the top level).
float freePlayMultiplier(int d);
// "easy" / "normal" / "hard" / "expert" / "master" (any case, or e/n/h/x/c) or a number (the multiplier itself, e.g. 0.7): false if
// neither.
// A number sets *mul and *d to the nearest difficulty; a name sets *d and its multiplier.
bool parseDifficulty(const std::string& s, int* d, float* mul);
// A Voyage song's EXPERT velocity when its line doesn't give one: HARD's + 7 (one decimal), at most Game::MAX_VELOCITY.
float expertVelocity(float hard);

struct CampaignSong {
    std::string id;       // YouTube video id
    std::string title;
    std::string universe; // "NAME" or "NAME:VARIANT" (as --universe takes it)
    float level[DIFF_COUNT] = {1, 1, 1, 1, 1}; // the velocity (1 .. Game::MAX_VELOCITY, may be fractional; MASTER: the top)
    std::string entry() const { return "ytdl:" + id + "\t" + title; } // a library entry
};
struct CampaignStage { // a zone
    std::vector<CampaignSong> songs; // 4 in the shipped campaign
};

class Campaign {
public:
    // Reads the campaign (`path` if given, else data/campaign.tsv from the sources, else next to the executable, else
    // the copy built into the game). False if no stage could be read (printed).
    bool load(const std::string& path = "");
    const std::vector<CampaignStage>& stages() const { return stages_; }
    int size() const { return (int)stages_.size(); }
    // The levels, numbered through the voyage, and their zones.
    int levels() const { return (int)index_.size(); }
    const CampaignSong& level(int level) const { return stages_[index_[level].first].songs[index_[level].second]; }
    int zoneOf(int level) const { return index_[level].first; }  // its zone
    int songOf(int level) const { return index_[level].second; } // its place in it
    int levelAt(int zone, int song = 0) const;                   // the level at a zone's place
    int zoneSize(int zone) const { return (int)stages_[zone].songs.size(); }
    const std::string& source() const { return source_; }
    // Universes the data names that the game doesn't know are printed by load() and replaced by a picked universe.
private:
    bool parse(const std::string& text);
    std::vector<CampaignStage> stages_;
    std::vector<std::pair<int, int>> index_; // each level's (zone, song)
    std::string source_;
};

// Progress, per difficulty. A level is "beaten" once survived to its end in a run, whatever the level the run started
// from, with its best score (the points scored during it), the lines cleared during that best-scoring one and the most
// lines ever cleared during it. A zone is "cleared" once its levels are all beaten (in one run or several), with the
// best points made during it, and "perfect" once they were all survived in one run, from its first level on (a run
// come in from the zone before counts). The run's record: the best score of a whole run.
//
// What is open: level 1; the level after a beaten one, across the zones, on that difficulty and every easier one; a
// beaten level itself; on EXPERT also a level beaten on HARD, on MASTER one beaten on EXPERT; everything once UNLOCK
// ALL was used on the save slot (saveslots.hpp). A file from before the levels unlocked one by one (a whole zone at a
// time) keeps all it had open.
//
// The file keys levels by video id and zone clears by their songs, so that regrouping the campaign keeps the levels
// beaten (a clear whose zone no longer exists is dropped, and the zones it had opened stay open). A file of the
// first layout (12 stages of 5, keyed by index) is migrated on load, its old copy kept as <file>.bak.
// Difficulties are written by name; EXPERT is written "EXPERT2" because files of before it say "EXPERT" for HARD (its
// former name), which they still read as HARD.
class Progress {
public:
    static std::string defaultPath(); // <user data>/refall/campaign-progress.tsv
    // `camp` maps the file's song ids to the campaign's zones and songs (without it, ids aren't resolved).
    void load(const std::string& path = "", const Campaign* camp = nullptr);
    bool save() const;
    // Forgets everything (the file is removed); prints what it held.
    void reset();
    void unlockAll() { unlockAll_ = true; }
    int64_t played() const { return played_; } // when a level was last beaten or a zone cleared (0 unknown)
    void setCampaign(const Campaign* camp) { camp_ = camp; } // (an in-memory progress: the made-up one of shots)
    bool allUnlocked() const { return unlockAll_; }

    // ---- Levels, numbered through the voyage (Campaign::levelAt).
    bool levelOpen(int level, int diff) const;
    bool levelBeaten(int level, int diff) const;
    int levelBest(int level, int diff) const;      // 0 when never beaten
    int levelLines(int level, int diff) const;     // during its best-scoring run (-1 unknown)
    // The level to play next: the first open one not beaten, else the last open one.
    int nextLevel(int diff) const;
    // ---- Zones.
    bool zoneOpen(int zone, int diff) const;       // one of its levels is
    bool cleared(int zone, int diff) const;
    bool perfect(int zone, int diff) const;        // a PERFECT CLEAR
    bool allBeaten(int zone, int diff) const;      // every level of the zone beaten on that difficulty (not in one run)
    bool clearedAny(int zone) const;
    int stageBest(int zone, int diff) const;       // the best points made during a cleared zone
    int stageLines(int zone, int diff) const;      // the lines cleared meanwhile (-1 unknown)
    int clearedCount() const;
    // ---- The run's record: the GLOBAL BEST.
    struct RunRecord {
        int score = 0, lines = -1; // (score 0: no run yet; lines -1: unknown)
        int from = -1, levels = 0; // the level it started from (-1 unknown), how many it survived
    };
    const RunRecord& runBest(int diff) const { return runs_[diff]; }
    // ---- By (zone, song in it): as the levels'.
    bool beaten(int zone, int song, int diff) const;
    int best(int zone, int song, int diff) const;
    int lines(int zone, int song, int diff) const;
    int mostLines(int zone, int song, int diff) const; // the most lines ever cleared during it

    // ---- What a run records (CampaignRun does; also the made-up progress of shots).
    void setBeaten(int zone, int song, int diff, int score, int lines = -1);
    void setCleared(int zone, int diff, int score, int lines = -1);
    void setPerfect(int zone, int diff); // (on a cleared zone only)
    bool setRun(int diff, const RunRecord& r); // true when it beats the record

private:
    struct SongRec { bool beaten = false; int best = 0, lines = -1, mostLines = -1; };
    struct StageRec {
        bool cleared[DIFF_COUNT] = {}, perfect[DIFF_COUNT] = {};
        int best[DIFF_COUNT] = {}, lines[DIFF_COUNT] = {-1, -1, -1, -1, -1};
        std::vector<SongRec> songs[DIFF_COUNT];
    };
    StageRec& at(int stage);
    const StageRec* get(int stage) const { return stage >= 0 && stage < (int)stages_.size() ? &stages_[stage] : nullptr; }
    std::vector<StageRec> stages_;
    RunRecord runs_[DIFF_COUNT];
    std::set<int> opened_[DIFF_COUNT]; // levels open that the rule doesn't open (a file from before the levels' unlocks)
    bool unlockAll_ = false;
    int64_t played_ = 0;             // seconds since the epoch
    int reach_ = 0;                  // zones up to this one are open, whole (kept from clears a regrouping dropped)
    std::string path_;
    const Campaign* camp_ = nullptr;
    std::vector<std::string> keep_;  // records of songs the campaign doesn't have (kept as they were)
    std::string stageKey(int stage) const; // its songs' ids, joined by commas
    bool stageWasOpen(int stage, int diff) const; // by the former rule, a whole zone at a time
};

// A run through the voyage: it starts at an open level and goes on, level after level, zone after zone, up to the
// voyage's last level, a game over or the player leaving; its score runs on throughout. The game tells it what happens
// (a level starts, is survived, the run ends) with the game's score and lines so far; it records what that does to
// the progress and saves it.
class CampaignRun {
public:
    void start(const Campaign* camp, Progress* progress, int level, int diff);
    bool active() const { return camp_ != nullptr; }
    int diff() const { return diff_; }
    int from() const { return from_; }   // the level it started from
    int level() const { return level_; } // the level being played (or just survived)
    int zone() const { return camp_->zoneOf(level_); }
    bool survived() const { return survived_; }                         // the level being played was
    bool complete() const { return survived_ && level_ + 1 >= camp_->levels(); } // ... and it was the voyage's last
    int best() const { return bestBefore_; }                            // the global best as the run started

    void levelStarted(int level, int score, int lines);
    // The level being played ends its zone, all of whose levels were survived in this run so far: surviving it too is a
    // PERFECT CLEAR.
    bool perfectAhead() const;
    // The level was survived to its end: beaten. At the end of a zone (its last level), what became of the zone.
    struct ZoneEnd {
        int zone = -1;                    // -1: not at a zone's end
        bool cleared = false;             // all its levels beaten, in this run or over several
        bool perfect = false;             // all of them in this run
        bool first = false;               // cleared for the first time on this difficulty (or perfect for the first time)
        bool wasCleared = false;          // it was already, as the run came into it
        bool newBest = false;             // its best points so far (there were some before)
        int score = 0, lines = 0;         // made during it
        int levels = 0;                   // its levels survived in this run
    };
    ZoneEnd levelSurvived(int score, int lines);
    // The run is over (or left): its record kept if it is the best, and its story.
    struct End {
        int from = 0, last = 0;           // the levels it started from and stopped at
        int survived = 0;                 // how many levels it survived
        int zones = 0, perfects = 0;      // the zones it went through to their end cleared, those with a PERFECT CLEAR
        int score = 0, lines = 0;
        bool newBest = false;             // the global best (`best`: the one before it)
        int best = 0;
        bool complete = false;            // the voyage's last level survived
        int opened = -1;                  // the furthest level it opened on its difficulty (-1 none)
        int openedCount = 0;
        bool openedZone = false;          // ... in a zone that wasn't open
        std::vector<char> firsts;         // each level survived, from `from` on: 1 when beaten for the first time
        struct Perfect { int zone; bool first; };
        std::vector<Perfect> perfect;     // the PERFECT CLEARs made (`first`: the first one of that zone)
        int harder = -1;                  // a harder difficulty it opened levels on (-1 none), how many
        int harderCount = 0;
    };
    End end(int score, int lines);

private:
    const Campaign* camp_ = nullptr;
    Progress* progress_ = nullptr;
    int diff_ = DIFF_NORMAL, from_ = 0, level_ = 0;
    bool survived_ = false;
    int survivedCount_ = 0, zones_ = 0, perfects_ = 0, bestBefore_ = 0;
    int levelScore_ = 0, levelLines_ = 0; // the game's as the level started
    int zoneFrom_ = 0, zoneScore_ = 0, zoneLines_ = 0; // the zone's first level in this run, the game's as it started
    bool zoneCleared_ = false, zonePerfect_ = false;   // as the run came into it
    int zoneBest_ = 0;
    std::vector<char> firsts_;
    std::vector<End::Perfect> perfect_;
    std::vector<char> openBefore_;        // as the run started (level * DIFF_COUNT + difficulty)
    Progress::RunRecord record(int score, int lines) const;
};
