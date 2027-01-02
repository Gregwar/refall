// Checks of the Voyage's rules (src/campaign.hpp) and of its save files, without the game: runs made of numbers.
// cmake --build build --target campaigncheck && ./build/campaigncheck FOLDER (an empty folder for its files)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "campaign.hpp"
#include "freemodes.hpp"
#include "handling.hpp"
#include "saveslots.hpp"
#include "world.hpp"
#include "worlds/registry.hpp"
#include "voyages.hpp"

namespace fs = std::filesystem;

static int failed = 0, done = 0;
#define CHECK(x) (done++, (x) ? (void)0 : (void)(failed++, std::printf("FAILED line %d: %s\n", __LINE__, #x)))

static void write(const fs::path& p, const std::string& s) { fs::create_directories(p.parent_path()); std::ofstream(p) << s; }
static std::string read(const fs::path& p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }

// A run from `from`, `n` levels survived (1000 points and 10 lines each), then `more` points before it ends.
static CampaignRun::End play(const Campaign& c, Progress& p, int from, int n, int diff, int more = 0) {
    CampaignRun r;
    r.start(&c, &p, from, diff);
    int score = 0, lines = 0;
    for (int i = 0; i < n; i++) {
        r.levelStarted(from + i, score, lines);
        CHECK(r.streak() == i);
        r.levelSurvived(score += 1000, lines += 10);
    }
    if (from + n < c.levels()) r.levelStarted(from + n, score, lines);
    return r.end(score + more, lines);
}

// The rule: whatever the save, a run may start at any level, on any difficulty, and its file says so to the versions of the
// game that lock levels. Tried on a copy: a run of one level from each of some.
static bool allOpen(const Campaign& c, const fs::path& file) {
    const fs::path copy = file.string() + ".open";
    bool good = true;
    for (int d = 0; d < DIFF_COUNT; d++)
        for (int l : {0, 1, c.levels() / 2, c.levels() - 1}) {
            std::error_code ec;
            fs::remove(copy, ec);
            if (fs::exists(file)) fs::copy_file(file, copy);
            Progress p, q;
            p.load(copy.string(), &c);
            const auto e = play(c, p, l, 1, d);
            q.load(copy.string(), &c);
            good = good && e.from == l && e.survived == 1 && q.levelBeaten(l, d) && ("\n" + read(copy)).find("\nunlock\tall\n") != std::string::npos;
        }
    return good;
}

// The repeat as it was before OPTIONS > HANDLING, word for word (src/input.cpp): what its defaults must give.
struct OldKeys {
    float held[3] = {}, acc[3] = {};
    int step(int i, bool down, bool was, float dt) {
        if (!down) { held[i] = 0; acc[i] = 0; return 0; }
        if (!was) { held[i] = 0; acc[i] = 0; return 1; }
        held[i] += dt;
        const float delay = i == 2 ? 0.f : 0.13f, rate = 0.033f;
        int n = 0;
        if (held[i] >= delay) {
            acc[i] += dt;
            while (acc[i] >= rate) { acc[i] -= rate; n++; }
        }
        return n;
    }
};

// A key held from 0 on, at `fps`: the times (ms) of its steps, one entry each, over `seconds`; cut at `cutAt` (s; < 0: never).
static std::vector<double> held(const Handling& h, HeldKeys::Key key, double fps, double seconds, float fall = 1.f, double cutAt = -1) {
    HeldKeys k;
    k.set(h);
    std::vector<double> at;
    bool cut = false;
    for (int f = 0; f / fps <= seconds; f++) {
        for (int n = k.step(key, true, f > 0, (float)(1.0 / fps), fall); n > 0; n--) at.push_back(1000.0 * f / fps);
        if (!cut && cutAt >= 0 && f / fps >= cutAt - 1e-9) { k.cut(); cut = true; }
    }
    return at;
}

int main(int argc, char** argv) {
    { // a turn or a hold pressed between two pieces is the next one's; one pressed too long before is forgotten
        for (int lcd : {0, 500}) for (int early : {1, 2, 10, 20}) {
            Game g;
            g.reset(11);
            g.setClearDelay(lcd);
            for (int f = 0; f < 200 && !g.hasPiece(); f++) g.update(1.f / 60);
            for (int k = 0; k < 7; k++) {
                g.hardDrop();
                if (g.over()) break;
                CHECK(!g.hasPiece());
                const int coming = g.next(0);
                int left = 0;
                for (Game t = g; !t.hasPiece() && left < 100; left++) t.update(1.f / 60);
                bool asked = false;
                for (int f = left; !g.hasPiece() && f > -5; f--) {
                    if (!asked && f <= std::max(early, 1)) { g.askTurn(1); asked = true; }
                    g.update(1.f / 60);
                }
                const bool inTime = std::min(early, left) * (1.f / 60) < Game::EARLY - 0.02f;
                CHECK(asked && g.hasPiece() && g.piece().type == coming);
                if (coming != O && inTime) CHECK(g.piece().rot == 1);
                if (early == 20 && left > 18 && coming != O) CHECK(g.piece().rot == 0);
            }
        }
        Game g;
        g.reset(4);
        for (int f = 0; f < 200 && !g.hasPiece(); f++) g.update(1.f / 60);
        g.hardDrop();
        const int coming = g.next(0), after = g.next(1);
        g.askHold();
        for (int f = 0; f < 60 && !g.hasPiece(); f++) g.update(1.f / 60);
        CHECK(g.holdType() == coming && g.piece().type == after);
    }
    if (argc < 2) { std::printf("usage: campaigncheck FOLDER\n"); return 2; }
    const fs::path dir = argv[1];
    if (fs::exists(dir) && !fs::is_empty(dir)) { std::printf("%s isn't empty\n", argv[1]); return 2; }
    Campaign c;
    CHECK(c.load());
    CHECK(c.levels() == 60 && c.size() == 15);
    for (int l = 0; l < c.levels(); l++) CHECK(c.levelAt(c.zoneOf(l), c.songOf(l)) == l);
    const int N = DIFF_NORMAL, H = DIFF_HARD, X = DIFF_EXPERT, M = DIFF_MASTER, E = DIFF_EASY;
    const std::string id0 = c.level(0).id;

    { // a new save, on each difficulty: every level open, the next one to beat after those beaten
        for (int d = 0; d < DIFF_COUNT; d++) {
            const std::string f = (dir / ("new" + std::to_string(d) + ".tsv")).string();
            Progress p;
            p.load(f, &c);
            CHECK(allOpen(c, f) && p.nextLevel(d) == 0 && p.runBest(d).score == 0);
            const auto e = play(c, p, 0, 5, d, 300); // lost on level 6
            CHECK(e.survived == 5 && e.from == 0 && e.last == 5 && e.newBest && e.best == 0 && !e.complete);
            Progress q; // (read again)
            q.load(f, &c);
            for (int l = 0; l < c.levels(); l++)
                for (int d2 = 0; d2 < DIFF_COUNT; d2++) CHECK(q.levelBeaten(l, d2) == (d2 == d && l < 5));
            CHECK(q.cleared(0, d) && q.stageBest(0, d) == 4000 && read(f).find("perfect") == std::string::npos && !q.cleared(1, d) && q.nextLevel(d) == 5);
            CHECK(allOpen(c, f));
            CHECK(q.runBest(d).score == 5300 && q.runBest(d).lines == 50 && q.runBest(d).from == 0 && q.runBest(d).levels == 5);
        }
    }
    { // a run from the middle: the ones before it still to beat, then the first of those not beaten
        Progress p;
        p.load((dir / "middle.tsv").string(), &c);
        auto e = play(c, p, 30, 3, N, 10);
        CHECK(e.from == 30 && e.last == 33 && e.survived == 3 && p.levelBeaten(32, N) && !p.levelBeaten(29, N) && p.nextLevel(N) == 0 && p.nextLevel(H) == 0);
        play(c, p, 0, 30, N);
        CHECK(p.nextLevel(N) == 33);
        e = play(c, p, 59, 1, N);
        CHECK(e.complete && p.nextLevel(N) == 33 && !p.cleared(14, N)); // (the last level alone)
    }
    { // a group of four cleared over several runs, then in one: its best points; what a run says of itself
        Progress p;
        p.load((dir / "groups.tsv").string(), &c);
        auto e = play(c, p, 0, 6, N);
        CHECK(p.cleared(0, N) && !p.cleared(1, N));
        e = play(c, p, 6, 6, N); // levels 7 to 12
        CHECK(p.cleared(1, N) && p.stageBest(1, N) == 2000 && p.cleared(2, N) && p.stageBest(2, N) == 4000);
        CHECK(!e.newBest && e.best == 6000);
        CHECK(e.firsts.size() == 6 && e.firsts[0] == 1 && e.firsts[5] == 1); // (what the debrief tells as new)
        e = play(c, p, 0, 8, N);
        CHECK(e.firsts == std::vector<char>(8, 0) && p.stageBest(1, N) == 4000 && p.runBest(N).score == 8000);
        // a retry of the level lost, then of the zone: runs of their own, their streaks from nothing
        e = play(c, p, 12, 1, N, 200);
        CHECK(e.survived == 1 && e.last == 13 && !e.newBest);
        e = play(c, p, 13, 0, N, 100); // lost at once
        CHECK(e.survived == 0 && e.from == 13 && e.last == 13);
    }
    { // the whole voyage
        Progress p;
        p.load((dir / "whole.tsv").string(), &c);
        const auto e = play(c, p, 0, 60, M);
        CHECK(e.complete && e.survived == 60 && p.clearedCount() == 15 && p.runBest(M).levels == 60 && p.nextLevel(M) == 59);
    }
    std::string ids[3];
    for (int z = 0; z < 3; z++)
        for (int k = 0; k < 4; k++) ids[z] += (k ? "," : "") + c.level(c.levelAt(z, k)).id;
    { // a save of before (a zone at a time): zones 1 and 2 cleared on NORMAL, one level of zone 3; level 1 on HARD
        const fs::path f = dir / "old" / "campaign-progress.tsv";
        std::string s = "# Refall campaign progress\nplayed\t1790000000\nstage\t1\tNORMAL\t21000\t88\t" + ids[0] + "\tperfect\nstage\t2\tNORMAL\t30500\t95\t" + ids[1] + "\n";
        for (int l = 0; l < 9; l++) s += "songid\t" + c.level(l).id + "\tNORMAL\t" + std::to_string(5000 + l) + "\t21\t30\n";
        s += "songid\t" + id0 + "\tHARD\t9000\t33\t33\nsongid\tnotinthere1\tNORMAL\t100\t1\t1\n";
        write(f, s);
        Progress p;
        p.load(f.string(), &c);
        CHECK(allOpen(c, f) && p.nextLevel(N) == 9 && p.nextLevel(H) == 1 && p.nextLevel(X) == 0);
        CHECK(p.cleared(0, N) && p.cleared(1, N) && p.stageBest(1, N) == 30500 && p.stageLines(1, N) == 95);
        CHECK(p.levelBest(8, N) == 5008 && p.mostLines(2, 0, N) == 30 && p.played() == 1790000000);
        CHECK(p.runBest(N).score == 30500 && p.runBest(N).from == 4 && p.runBest(N).levels == 4 && p.runBest(H).score == 9000 && p.runBest(E).score == 0);
        CHECK(read(f) == s); // (only read)
        play(c, p, 9, 1, N, 0); // a run saved: all of it kept
        Progress q;
        q.load(f.string(), &c);
        for (int l = 0; l < 60; l++) CHECK(q.levelBeaten(l, N) == (l < 10) && q.levelBeaten(l, H) == (l == 0));
        CHECK(q.levelBeaten(9, N) && q.runBest(N).score == 30500 && read(f).find("songid\tnotinthere1\tNORMAL\t100") != std::string::npos);
        q.save();
        const std::string once = read(f);
        q.load(f.string(), &c);
        q.save();
        CHECK(read(f) == once); // (stable)
        play(c, q, 0, 8, N); // its perfect clear, which the game tells no more, still in the file as it was, and none added
        for (const std::string& t : {once, read(f)}) CHECK(t.find(ids[0] + "\tperfect\n") != std::string::npos && t.find(ids[1] + "\n") != std::string::npos);
        // the slots; ERASE on that one
        SaveSlots slots;
        slots.init(f.string(), c);
        CHECK(slots.summary(0).beaten == 10 && slots.summary(0).cleared == 2 && !slots.summary(0).empty && slots.summary(1).empty);
        for (int i = 0; i < SaveSlots::COUNT; i++) CHECK(allOpen(c, slots.progressPath(i)));
        slots.erase(0);
        CHECK(!fs::exists(f) && slots.summary(0).empty);
        q.load(f.string(), &c);
        CHECK(!q.levelBeaten(0, N) && q.runBest(N).score == 0 && allOpen(c, f));
    }
    { // a save of when the levels unlocked one by one, with all its lines: its records kept, the locks' passed over
        const fs::path f = dir / "locks.tsv";
        std::string s = "# Refall campaign progress\nlevels\t1\nplayed\t1800000000\nreach\t3\nstage\t1\tHARD\t21000\t88\t" + ids[0] + "\tperfect\n";
        for (int l = 0; l < 6; l++) s += "songid\t" + c.level(l).id + "\tHARD\t" + std::to_string(5000 + l) + "\t21\t30\n";
        s += "songid\t@run\tHARD\t34000\t120\t6\t" + id0 + "\nsongid\t@open:" + c.level(20).id + "\tNORMAL\t0\nsongid\t@open:notinthere1\tNORMAL\t0\nsongid\tnotinthere1\tHARD\t100\t1\t1\n";
        for (const char* all : {"", "unlock\tall\n"}) {
            write(f, all + s);
            CHECK(allOpen(c, f));
            for (int again = 0; again < 2; again++) {
                Progress p;
                p.load(f.string(), &c);
                for (int l = 0; l < 60; l++) CHECK(p.levelBeaten(l, H) == (l < 6) && p.levelBest(l, H) == (l < 6 ? 5000 + l : 0) && !p.levelBeaten(l, N));
                CHECK(p.cleared(0, H) && p.stageBest(0, H) == 21000 && p.played() == 1800000000 && p.nextLevel(H) == 6 && p.nextLevel(N) == 0);
                CHECK(p.runBest(H).score == 34000 && p.runBest(H).lines == 120 && p.runBest(H).levels == 6 && p.runBest(H).from == 0 && p.runBest(N).score == 0);
                p.save();
            }
            const std::string now = read(f);
            CHECK(now.find("reach") == std::string::npos && now.find("@open") == std::string::npos && now.find("levels\t") == std::string::npos);
            CHECK(now.find(ids[0] + "\tperfect\n") != std::string::npos);
            CHECK(now.find("songid\tnotinthere1\tHARD\t100\t1\t1\n") != std::string::npos);
        }
        // a slot where nothing was done but UNLOCK ALL is an empty one
        write(dir / "bare" / "campaign-progress.tsv", "unlock\tall\nlevels\t1\n");
        SaveSlots slots;
        slots.init((dir / "bare" / "campaign-progress.tsv").string(), c);
        CHECK(slots.summary(0).empty && slots.summary(0).beaten == 0);
    }
    { // level 1's song replaced: what was done on the old one counts for the level
        const std::string was = "H_9xqc084UA";
        CHECK(id0 == "1QmPstAR070");
        std::string key = ids[0];
        key.replace(0, id0.size(), was);
        const fs::path f = dir / "replaced.tsv";
        std::string s = "stage\t1\tNORMAL\t21000\t88\t" + key + "\tperfect\nsongid\t" + was + "\tNORMAL\t5100\t21\t30\n";
        for (int l = 1; l < 4; l++) s += "songid\t" + c.level(l).id + "\tNORMAL\t5000\t21\t30\n";
        for (const char* byLevel : {"", "levels\t1\nsongid\t@run\tNORMAL\t22000\t90\t4\tH_9xqc084UA\n"}) { // (before the levels, and since)
            write(f, byLevel + s);
            Progress p;
            p.load(f.string(), &c);
            CHECK(p.levelBeaten(0, N) && p.levelBest(0, N) == 5100 && p.cleared(0, N) && p.nextLevel(N) == 4);
            CHECK(p.runBest(N).from == 0 && p.runBest(N).score == (*byLevel ? 22000 : 21000));
            p.save();
            CHECK(read(f).find(was) == std::string::npos && read(f).find(ids[0] + "\tperfect\n") != std::string::npos);
        }
        // (a voyage that holds the old song itself keeps it)
        const fs::path vf = dir / "oldsong.tsv";
        write(vf, makeVoyageCampaign("Old", {"ytdl:" + was + "\tShards", "ytdl:" + id0 + "\tBeside"}, c, 1));
        Campaign v;
        CHECK(v.load(vf.string()));
        write(f, "levels\t1\nsongid\t" + was + "\tNORMAL\t100\t1\t1\n");
        Progress p;
        p.load(f.string(), &v);
        CHECK(p.levelBeaten(0, N) && !p.levelBeaten(1, N));
    }
    { // the first campaign's file (12 stages of 5, by index)
        const fs::path f = dir / "legacy.tsv";
        write(f, "stage\t1\tEXPERT\t17000\nsong\t1\t1\tEXPERT\t4000\nsong\t1\t2\tEXPERT\t4100\nsong\t2\t3\tNORMAL\t5000\t20\t22\n");
        Progress p;
        p.load(f.string(), &c);
        CHECK(p.levelBest(0, H) == 4000 && p.levelBest(1, H) == 4100); // (EXPERT was HARD's name)
        int normal = 0;
        for (int l = 0; l < 60; l++) normal += p.levelBest(l, N);
        CHECK(normal == 5000 && fs::exists(f.string() + ".bak") && allOpen(c, f));
        Progress q;
        q.load(f.string(), &c);
        for (int l = 0; l < 60; l++)
            for (int d = 0; d < DIFF_COUNT; d++) CHECK(p.levelBeaten(l, d) == q.levelBeaten(l, d) && p.levelBest(l, d) == q.levelBest(l, d));
    }
    { // a voyage of 7 songs, one of them twice
        std::vector<std::string> songs;
        for (int i = 0; i < 7; i++) songs.push_back("ytdl:video" + std::to_string(i == 5 ? 1 : i) + "xxxxx\tSong " + std::to_string(i));
        const fs::path f = dir / "seven.tsv";
        write(f, makeVoyageCampaign("Seven", songs, c, 7));
        Campaign s;
        CHECK(s.load(f.string()) && s.levels() == 7 && s.size() == 2 && s.zoneSize(0) == 4 && s.zoneSize(1) == 3);
        Progress p;
        p.load((dir / "seven-progress.tsv").string(), &s);
        auto e = play(s, p, 0, 5, N);
        CHECK(e.last == 5 && p.clearedCount() == 1 && allOpen(s, dir / "seven-progress.tsv"));
        Progress q;
        q.load((dir / "seven-progress.tsv").string(), &s);
        CHECK(q.levelBeaten(4, N) && !q.levelBeaten(6, N));
        e = play(s, q, 4, 3, N);
        CHECK(e.complete && q.cleared(1, N) && q.stageBest(1, N) == 3000 && e.last == 6);
    }
    { // the velocities only climb, with no jump much larger than its neighbours; a voyage's too, whatever its length
        for (int d = 0; d < DIFF_COUNT; d++)
            for (int l = 1; l < c.levels(); l++) {
                const float step = c.level(l).level[d] - c.level(l - 1).level[d];
                CHECK(step >= (d >= X && c.level(l - 1).level[d] >= 39.99f ? 0.f : d == M ? 0.f : 0.05f) && step < 0.75f);
            }
        for (int n : {1, 3, 4, 7, 30, 59, 60}) {
            std::vector<std::string> songs;
            for (int i = 0; i < n; i++) songs.push_back("ytdl:vid" + std::to_string(i) + "\tSong");
            const fs::path f = dir / ("climb" + std::to_string(n) + ".tsv");
            write(f, makeVoyageCampaign("Climb", songs, c, 3));
            Campaign v;
            CHECK(v.load(f.string()) && v.levels() == n);
            for (int d = 0; d < DIFF_COUNT; d++) {
                for (int l = 1; l < n; l++) CHECK(v.level(l).level[d] >= v.level(l - 1).level[d]);
                CHECK(v.level(0).level[d] == c.level(0).level[d] && (n == 1 || v.level(n - 1).level[d] == c.level(59).level[d]));
            }
        }
        // a voyage made before: its velocities replaced once, all the rest kept, its file of before too
        const fs::path vd = dir / "voyages";
        write(vd / "voyages.tsv", "old1\t1\t1\t5\t2\turl\tOld one\n");
        std::string old = "# Refall custom voyage: Old one\n";
        for (int i = 0; i < 5; i++) old += std::to_string(1 + i / 3) + "\t" + std::to_string(1 + i % 3) + "\tsong" + std::to_string(i) + "\tSMOKE\t5\t" + (i == 3 ? "2" : "9") + "\t9\t9\tTitle " + std::to_string(i) + "\n";
        write(vd / "old1.tsv", old);
        VoyageStore vs;
        vs.load(vd.string());
        vs.setMain(c, "");
        vs.climb();
        Campaign v;
        CHECK(v.load((vd / "old1.tsv").string()) && v.levels() == 5 && v.size() == 2 && v.level(3).id == "song3" && v.level(4).title == "Title 4");
        for (int l = 1; l < 5; l++) CHECK(v.level(l).level[N] > v.level(l - 1).level[N]);
        CHECK(read(vd / "old1.tsv.bak") == old);
        const std::string once = read(vd / "old1.tsv");
        vs.climb();
        CHECK(read(vd / "old1.tsv") == once);
    }
    { // free play's modes: the garbage, always one that can be cleaned
        using namespace freemodes;
        std::string first;
        for (int seed = 0; seed < 300; seed++) {
            Game g, again;
            layGarbage(g, seed);
            layGarbage(again, seed);
            CHECK(g.stackHeight() == GARBAGE_ROWS && (int)g.events().size() == (int)again.events().size());
            std::string is;
            for (int y = Game::H - GARBAGE_ROWS; y < Game::H; y++) {
                int holes = 0;
                for (int x = 0; x < Game::W; x++) {
                    const Cell& q = g.cell(x, y);
                    holes += q.type < 0;
                    CHECK(q.type == again.cell(x, y).type && (q.type < 0 || q.piece > 0));
                    CHECK(q.type >= 0 || y == Game::H - GARBAGE_ROWS || g.cell(x, y - 1).type >= 0); // (never two holes in a column)
                    is += (char)('0' + q.type + 1);
                }
                CHECK(holes == 1 || holes == 2);
            }
            if (seed == 0) first = is;
            else CHECK(is != first);
            for (const GameEvent& e : g.events()) { // (each a piece, or what is left of one, all of a touch)
                CHECK(e.type == GameEvent::Fill && !e.cells.empty() && e.cells.size() <= 4);
                int touch = 0;
                for (const auto& a : e.cells) {
                    CHECK(a.type == e.cells[0].type);
                    for (const auto& b : e.cells) touch += std::abs(a.x - b.x) + std::abs(a.y - b.y) == 1;
                }
                CHECK(touch >= 2 * ((int)e.cells.size() - 1));
            }
        }
        // a run of each, played by the computer: its clock from the first piece on, stopped in a pause, its end
        for (int mode : {(int)FREE_FORTY, (int)FREE_GARBAGE})
            for (int seed = 1; seed <= 6; seed++) {
                Game g;
                g.reset(seed);
                g.setBonusAllowed(mode != FREE_FORTY);
                g.setLevelHeld(timed(mode));
                if (mode == FREE_GARBAGE) layGarbage(g, seed);
                g.events().clear();
                Run r;
                r.start(mode);
                double now = 100, played = 0;
                bool ended = false;
                for (int f = 0; f < 60 * 1200 && !r.won && !g.over(); f++) {
                    now += 1.0 / 60;
                    const bool paused = f % 600 > 500;
                    if (!paused) {
                        int rot = 0, x = 0;
                        if (g.hasPiece() && f % 20 == 0 && (mode == FREE_GARBAGE ? planDig(g, rot, x) : g.planMove(rot, x))) {
                            for (int i = 0; i < 4 && g.piece().rot != rot; i++) g.rotate(1);
                            for (int i = 0; i < 12 && g.piece().x != x; i++) g.move(g.piece().x < x ? 1 : -1);
                            g.hardDrop();
                        }
                        g.update(1.f / 60);
                        for (const GameEvent& e : g.events()) r.event(e, g);
                        g.events().clear();
                        CHECK(g.level() == g.startLevel()); // (never raised by the lines)
                        if (r.started && !r.won) played += 1.0 / 60;
                    }
                    r.tick(now, !paused);
                    CHECK(mode != FREE_FORTY || (!g.bonusReady() && g.bonusGauge() == 0.f));
                    CHECK(r.won || (mode == FREE_FORTY ? g.lines() < FORTY : true));
                }
                ended = r.won;
                CHECK(ended && std::fabs(r.seconds - played) < 0.05 * (1 + played / 8) && r.pieces > 10);
                CHECK(mode == FREE_FORTY ? g.lines() >= FORTY : g.stackHeight() <= GOAL_ROWS);
                g.halt(); // (no piece comes any more, until the next game)
                for (int f = 0; f < 200; f++) g.update(1.f / 60);
                CHECK(!g.hasPiece());
                g.reset(seed);
                for (int f = 0; f < 60; f++) g.update(1.f / 60);
                CHECK(g.hasPiece());
            }
        CHECK(clock(0) == "0:00.00" && clock(8345) == "1:23.45" && clock(60000) == "10:00.00");
        // the records: a slot's own, the best alone kept, unknown lines too, erased with it
        const fs::path rd = dir / "records";
        SaveSlots slots;
        slots.init((rd / "campaign-progress.tsv").string(), c);
        const std::string f = slots.recordsPath(0);
        Records r;
        r.load(f);
        CHECK(r.best(FREE_FORTY, E) == 0 && slots.summary(0).empty);
        CHECK(r.add(FREE_FORTY, E, 9000) && !r.add(FREE_FORTY, E, 9000) && !r.add(FREE_FORTY, E, 9500) && r.add(FREE_FORTY, H, 8345));
        CHECK(r.add(FREE_GARBAGE, H, 4000) && r.add(FREE_GARBAGE, N, 3000) && !r.add(FREE_JOURNEY, N, 10));
        std::ofstream(f, std::ios::app) << "sprint-of-later\t12\n";
        Records q;
        q.load(f);
        CHECK(q.best(FREE_FORTY, N) == 8345 && q.best(FREE_GARBAGE, H) == 4000 && q.best(FREE_GARBAGE, N) == 3000 && q.best(FREE_GARBAGE, X) == 0);
        CHECK(!q.add(FREE_GARBAGE, X, 100, false) == false && read(f).find("EXPERT") == std::string::npos); // (a computer's isn't written)
        CHECK(q.add(FREE_FORTY, E, 8000) && read(f).find("sprint-of-later\t12\n") != std::string::npos);
        CHECK(!slots.summary(0).empty && slots.summary(0).played > 0 && slots.summary(1).empty && !Records::any(slots.recordsPath(1)));
        slots.erase(0);
        CHECK(!fs::exists(f) && slots.summary(0).empty);
    }
    { // free play's worlds: only those switched on, whatever the song, never the same twice running when there are more
        for (int n : {1, 2, 3, 7, 30})
            for (int go = 0; go < 40; go++) {
                Rng rng((uint64_t)(n * 1000 + go));
                std::vector<char> on((size_t)worlds::count(), 0);
                for (int k = 0; k < n;)
                    if (const int u = (int)(rng.next() % (uint64_t)worlds::count()); !on[(size_t)u] && !worlds::entry(u).hidden) { on[(size_t)u] = 1; k++; }
                int at = 0;
                std::vector<int> recent;
                for (int song = 0; song < 40; song++) {
                    Footprint fp;
                    fp.hash = rng.next() | 1;
                    fp.bpm = 60.f + 120.f * rng.uniform();
                    fp.key = rng.irange(0, 11);
                    fp.brightness = rng.uniform();
                    fp.density = rng.uniform();
                    const SongLook look = makeSongLook(&fp, rng.next());
                    const int u = worlds::pick(look, look.seed, at, recent, on);
                    CHECK(on[(size_t)u] && (n == 1 || u != at));
                    CHECK(on[(size_t)worlds::next(at, false, on)]);
                    recent.push_back(at = u);
                    if ((int)recent.size() > worlds::RECENT_WORLDS) recent.erase(recent.begin());
                }
            }
    }
    { // the handling: its defaults are the game's as it was, step for step, whatever the frames, the keys tapped, held, both at once
        for (double fps : {60.0, 144.0, 75.0, 120.0, 165.0, 240.0, 30.0, 0.0}) { // (0: uneven frames)
            Rng rng((uint64_t)fps + 5);
            HeldKeys now;
            OldKeys old;
            now.set(Handling{});
            bool down[3] = {}, was[3] = {};
            double left[3] = {};
            for (int f = 0; f < 200000; f++) {
                const float dt = fps > 0 ? (float)(1.0 / fps) : 0.004f + 0.03f * rng.uniform();
                for (int i = 0; i < 3; i++) {
                    was[i] = down[i];
                    if ((left[i] -= dt) <= 0) { down[i] = !down[i]; left[i] = rng.uniform() < 0.5f ? 0.02 + 0.1 * rng.uniform() : 1.5 * rng.uniform(); }
                    const int a = now.step((HeldKeys::Key)i, down[i], was[i], dt, 1.f + 60.f * rng.uniform()), b = old.step(i, down[i], was[i], dt);
                    CHECK(a == b && now.held((HeldKeys::Key)i) == old.held[i]);
                }
                if (f % 7 == 0) now.cut(); // (no DCD: a piece appearing changes nothing)
                CHECK(now.shiftsAtOnce(HeldKeys::LEFT));
            }
        }
        for (double fps : {60.0, 144.0}) {
            const double frame = 1000.0 / fps;
            for (int das : {30, 85, 100, 167, 400})
                for (int arr : {1, 5, 10, 17, 40, 100}) { // each step in the first frame past its time, none lost, none early
                    Handling h;
                    h.das = das, h.arr = arr;
                    const auto t = held(h, HeldKeys::LEFT, fps, 1.0);
                    CHECK(t[0] == 0.0 && (int)t.size() == 2 + (int)std::floor((std::floor(1000.0 / frame + 1e-6) * frame - das + 1e-2) / arr));
                    for (size_t i = 1; i < t.size(); i++) CHECK(t[i] >= das + (double)(i - 1) * arr - 0.02 && t[i] < das + (double)(i - 1) * arr + frame + 0.02);
                }
            { // ARR 0: to the wall in the frame DAS is up, and at every one after (as the piece falls past what stopped it)
                Handling h;
                h.das = 100, h.arr = 0;
                const auto t = held(h, HeldKeys::RIGHT, fps, 0.3);
                CHECK(t[1] >= 100 - 0.02 && t[1] < 100 + frame && t[10] == t[1] && t[11] > t[1]);
            }
            for (int dcd : {5, 50, 120}) { // DCD: a repeating direction waits, then goes on at its pace; one not repeating yet doesn't
                Handling h;
                h.das = 100, h.arr = 20, h.dcd = dcd;
                const double cut = std::ceil(300 / frame - 1e-6) * frame;
                const auto t = held(h, HeldKeys::LEFT, fps, 0.8, 1.f, cut / 1000);
                for (size_t i = 0; i < t.size(); i++) CHECK(t[i] <= cut + 0.01 || t[i] >= cut + dcd - 0.02);
                size_t n = 0;
                while (n < t.size() && t[n] <= cut + 0.01) n++;
                CHECK(n < t.size() && t[n] < cut + std::max(dcd, 20) + frame + 0.02 && t[n + 1] < t[n] + 20 + frame + 0.02);
                CHECK(held(h, HeldKeys::LEFT, fps, 0.8, 1.f, 0.05) == held(h, HeldKeys::LEFT, fps, 0.8));
                HeldKeys k;
                k.set(h);
                k.step(HeldKeys::LEFT, true, false, (float)(frame / 1000), 1.f);
                CHECK(k.shiftsAtOnce(HeldKeys::LEFT)); // (just pressed: the piece takes it at once)
                for (int f = 0; f < 60; f++) k.step(HeldKeys::LEFT, true, true, (float)(frame / 1000), 1.f);
                CHECK(!k.shiftsAtOnce(HeldKeys::LEFT));
            }
            for (int sdf : {5, 12, 40}) // SDF: with the fall itself, so many times as fast
                for (float fall : {0.6f, 1.5f, 6.f}) {
                    Handling h;
                    h.sdf = sdf;
                    const double rows = (double)held(h, HeldKeys::DOWN, fps, 4.0, fall).size() - 1;
                    CHECK(std::fabs(rows / 4.0 + fall - sdf * fall) < 0.3 + 0.01 * sdf * fall);
                }
            Handling h;
            h.sdf = Handling::SDF_INSTANT;
            CHECK(held(h, HeldKeys::DOWN, fps, 0.0).size() >= 20);
        }
        { // many steps at once in a well: stopped by the walls and the stack, a point a row, not locked
            Game g;
            g.reset(3);
            g.setBonusAllowed(false);
            for (int f = 0; f < 60 && !g.hasPiece(); f++) g.update(1.f / 60);
            const int score = g.score(), y = g.piece().y, floor = g.ghostY();
            for (int i = 0; i < HeldKeys::WALL; i++) g.move(1);
            int c[4][2], most = 0;
            g.pieceCells(g.piece(), c);
            for (const auto& q : c) most = std::max(most, q[0]);
            CHECK(most == Game::W - 1);
            for (int i = 0; i < HeldKeys::FLOOR; i++) g.softDrop();
            CHECK(g.piece().y == floor && g.score() == score + floor - y && g.hasPiece() && g.pieceVisualY() <= (float)floor);
            g.update(1.f / 60);
            CHECK(g.hasPiece());
        }
        Handling h; // the values: kept in their ranges, read back from any file
        for (int i = 0; i < 400; i++) for (int r = 0; r < Handling::ROWS; r++) h.change((Handling::Row)r, 1, i % 2);
        CHECK(h.das == 400 && h.arr == 100 && h.dcd == 200 && h.lcd == 500 && h.sdf == Handling::SDF_INSTANT && h.place(Handling::SDF) == 1.f);
        for (int i = 0; i < 400; i++) for (int r = 0; r < Handling::ROWS; r++) h.change((Handling::Row)r, -1, i % 2);
        CHECK(h.das == 30 && h.arr == 0 && h.dcd == 0 && h.lcd == 0 && h.sdf == Handling::SDF_STEADY);
        h.das = -5, h.arr = 9999, h.dcd = 1000, h.sdf = 2, h.lcd = 700;
        h.clamp();
        CHECK(h.das == 30 && h.arr == 100 && h.dcd == 200 && h.lcd == 500 && h.sdf == Handling::SDF_LEAST);
        h = Handling{};
        h.clamp();
        CHECK(h == Handling{});
        CHECK(h.lcd == Game::CLEAR_DELAY && Handling::fast().lcd == 0);
    }
    { // the pause after a line (LCD): the computer's games, a piece laid by each hard drop or left to its lock delay
        const auto row = [](const Game& g, int y) { int n = 0; for (int x = 0; x < Game::W; x++) n += g.cell(x, y).type >= 0; return n; };
        for (const float dt : {1.f / 30, 1.f / 60, 1.f / 144}) {
            std::vector<std::string> ends;
            for (const int ms : {500, 480, 260, 100, 20, 0}) {
                Game g;
                g.reset(11);
                g.setBonusAllowed(false);
                g.setClearDelay(ms);
                std::string end;
                int clears = 0, wait = -1, pieces = 0, was = 0;
                float hold = 0.f, delay = 0.f, seen[Game::H] = {}; // (the default's: as the game did before there was a choice)
                for (int f = 0; f < 200000 && pieces < 150 && !g.over(); f++) {
                    const bool drops = pieces % 5 != 4;
                    int rot, x;
                    if (g.hasPiece() && !g.grounded() && g.planMove(rot, x)) {
                        while (g.piece().rot != rot && g.rotate(1)) {}
                        while (g.piece().x < x && g.move(1)) {}
                        while (g.piece().x > x && g.move(-1)) {}
                        if (drops) g.hardDrop();
                        else while (g.softDrop()) {}
                    }
                    const auto count = [&] {
                        for (const GameEvent& e : g.events()) {
                            if (e.type == GameEvent::Clear) {
                                clears++;
                                wait = 0;
                                delay = 0.5f, hold = 0.3f;
                                int gone = 0; // (the rows seen: each over the cleared ones, higher by as many)
                                float next[Game::H] = {};
                                for (int y = Game::H - 1, to = y; y >= 0; y--) {
                                    bool full = false;
                                    for (const auto& c : e.cells) full = full || c.y == y;
                                    if (full) gone++;
                                    else next[to] = seen[y] + (float)gone, to--;
                                }
                                std::copy(next, next + Game::H, seen);
                            }
                            if (e.type == GameEvent::Spawn) {
                                pieces++;
                                if (wait >= 0 && ms == 500) CHECK(delay <= 0.f);
                                if (wait >= 0 && ms == 0) CHECK(wait <= 2); // (the frame it went on has none, the next one has)
                                if (wait >= 0 && ms > 0 && ms < 500) CHECK(wait <= 2 || std::fabs((float)wait * dt - (float)ms * 1e-3f) <= dt + 1e-4f);
                                wait = -1;
                            }
                        }
                        g.events().clear();
                    };
                    count();
                    const bool lone = !g.hasPiece();
                    g.update(dt);
                    if (ms == 500) {
                        hold = std::max(0.f, hold - dt);
                        for (float& o : seen) {
                            if (hold <= 0) o = approach(o, 0.f, 7.f, dt);
                            if (o < 0.001f) o = 0.f;
                        }
                        if (lone && wait >= 0) {
                            delay -= dt;
                            CHECK(g.hasPiece() == (delay <= 0.f));
                        }
                        bool same = true, now = false; // (a clear in this very frame: counted below)
                        for (const GameEvent& e : g.events()) now = now || e.type == GameEvent::Clear;
                        for (int y = 0; y < Game::H; y++) same = same && (row(g, y) == 0 || std::fabs(g.rowOffset(y) - seen[y]) < 1e-5f);
                        CHECK(now || same);
                    } else if (g.hasPiece()) { // (the piece as drawn never in the rows as drawn)
                        int c[4][2];
                        g.pieceCells(g.piece(), c);
                        bool clear = true;
                        for (const auto& q : c)
                            for (int y = std::max(0, q[1] + 1); y < Game::H; y++)
                                clear = clear && (g.cell(q[0], y).type < 0 || (float)y - g.rowOffset(y) >= (float)q[1] + g.pieceVisualY() - (float)g.piece().y + 0.999f);
                        CHECK(clear);
                    }
                    if (wait >= 0 && lone) wait++;
                    count();
                    if (pieces != was) { // (at each new piece: the board, the score, what comes)
                        was = pieces;
                        for (int y = 0; y < Game::H; y++) for (int q = 0; q < Game::W; q++) end += (char)('a' + g.cell(q, y).type + 1);
                        end += std::to_string(g.score()) + "/" + std::to_string(g.lines()) + "/" + std::to_string(g.hasPiece() ? g.piece().type : -1);
                    }
                }
                CHECK(clears > 30 && pieces == 150);
                ends.push_back(end);
            }
            for (const std::string& e : ends) CHECK(e == ends[0]);
        }
    }
    std::printf("%d checks, %d failed\n", done, failed);
    return failed ? 1 : 0;
}
