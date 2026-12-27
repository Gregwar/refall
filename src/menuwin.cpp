// The menu: a slowly turning crystal kaleidoscope of procedural glass, its own pattern for each stage and song of each
// voyage, in their hues; the stages are faceted gem petals in a quiet rosette (one fine ring, no ornament)
// around a polished dark medallion, each opening onto its songs as smaller gems; focus turns the rosette to bring the
// chosen petal to the reading position (the right). Panels are frosted glass (Painter::glass).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <ctime>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "library.hpp"
#include "menu.hpp"
#include "universes/registry.hpp"
#include "playlists.hpp"

namespace {
using F = Painter::Font;
float near1(float a, int i) { return std::max(0.f, 1.f - std::fabs(a - (float)i)); }
float sstep(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
std::string roman(int n) {
    static const char* R[] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII", "XIII", "XIV", "XV"};
    return n >= 1 && n <= 15 ? R[n - 1] : std::to_string(n);
}
std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
std::string fmt1(float v) { char b[16]; std::snprintf(b, sizeof(b), "%.1f", v); return b; }
std::string linesStr(int n) { return n < 0 ? std::string("-") : std::to_string(n); } // lines, "-" when unknown
// The game's start picks the title's patterns, where its tour of universes' hues begins and how the kaleidoscope is
// turned (REFALL_MENU_SEED=N: a given one, e.g. for screenshots).
unsigned menuSeed() {
    static const unsigned seed = std::getenv("REFALL_MENU_SEED") ? (unsigned)std::atoi(std::getenv("REFALL_MENU_SEED")) : std::random_device{}();
    return seed;
}

// The title's disc, its height: the logo (its petals and fine ring reaching from about 20 to 640 for a disc at 330) and the
// menu (680..890) centred on the screen's height together.
constexpr float TITLE_CY = 330.f + 540.f - 0.5f * (20.f + 890.f);

// the kaleidoscope's crossfade between patterns (one menu at a time)
std::string g_cur, g_prev;
float g_curSeed = 0.f, g_prevSeed = 0.f, g_mix = 1.f;

uint64_t mixHash(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }
uint64_t strHash(uint64_t h, const std::string& s) {
    for (char c : s) h = mixHash(h, (unsigned char)c);
    return h;
}
// a pattern's seed, from a hash (the shader takes a float: a few thousand distinct ones)
float seedOf(uint64_t h) { return (float)((h >> 20) % 4096) + 0.5f; }
} // namespace

struct Worlds {
    Menu& m;
    Painter& p;
    const float& u; // (the menu's: a portrait layout changes it piece by piece)
    float t;
    Worlds(Menu& mm) : m(mm), p(mm.paint_), u(mm.u_), t(mm.time_) {}
    float X(float v) const { return m.X(v); }
    float Y(float v) const { return m.Y(v); }
    // Portrait (Menu::portrait_): a screen's pieces, each a box of the 1920x1080 layout (x, y, w, h) at a scale `s`
    // (column units per layout unit), stacked down the column, centred across it, `gap` apart; all scaled down
    // together if they don't fit its height, and centred in it. pAt(i) then draws in piece i's place.
    struct PBlock { float x, y, w, h, s, py = 0; };
    std::vector<PBlock> pb;
    void pLayout(std::initializer_list<PBlock> blocks, float gap) {
        pb.assign(blocks);
        float need = gap * (float)(pb.size() - 1);
        for (const PBlock& b : pb) need += b.h * b.s;
        const float room = m.pBottom_ - m.pTop_, k = std::min(1.f, room / need);
        float y = m.pTop_ + (room - need * k) * 0.5f;
        for (PBlock& b : pb) { b.py = y; y += (b.h * b.s + gap) * k; b.s *= k; }
    }
    void pAt(int i) { const PBlock& b = pb[i]; m.place(b.x + b.w * 0.5f, b.y, 540.f, b.py, b.s); }
    int nStages() const { return m.camp_ ? m.camp_->size() : 0; }
    int nSongs(int s) const { return (int)m.camp_->stages()[s].songs.size(); }
    std::string spec(int s, int k) const {
        if (!m.camp_ || s < 0 || s >= nStages() || k < 0 || k >= nSongs(s)) return "VECTOR";
        const std::string& sp = m.camp_->stages()[s].songs[k].universe;
        return sp.empty() ? "VECTOR" : sp;
    }
    // (a stage whose unlock is still to play is drawn locked: see Menu::celebrateUnlock)
    bool open(int s) const { return (!m.progress_ || m.progress_->zoneOpen(s, m.diff_)) && !m.unlockToPlay(s, m.diff_); }
    // (a level of an open zone)
    bool openLevel(int s, int k) const { return open(s) && (!m.progress_ || m.progress_->levelOpen(m.camp_->levelAt(s, k), m.diff_)); }
    // how much a level just opened lights up (see Menu::celebrateUnlock), 0 .. 1
    float lit(int s, int k) const {
        return m.lit_ >= 0 && m.lit_ == m.camp_->levelAt(s, k) ? std::sin(std::min(1.f, m.litT_ / Menu::LIT_FOR) * PI) : 0.f;
    }
    // the best run on the difficulty chosen, "BEST RUN 48,210   LEVELS 1-9" ("" none)
    std::string bestRun() const {
        if (!m.progress_) return "";
        const Progress::RunRecord& r = m.progress_->runBest(m.diff_);
        if (r.score <= 0) return "";
        std::string b = "BEST RUN " + text::thousands(r.score);
        if (r.from >= 0 && r.levels == 1) b += "   LEVEL " + std::to_string(r.from + 1);
        else if (r.from >= 0 && r.levels > 1) b += "   LEVELS " + std::to_string(r.from + 1) + "-" + std::to_string(r.from + r.levels);
        return b;
    }
    bool beaten(int s, int k) const { return m.progress_ && m.progress_->beaten(s, k, m.diff_); }
    bool cleared(int s) const { return m.progress_ && m.progress_->cleared(s, m.diff_); }
    // cleared as the menu shows it: a stage being celebrated only once its petal turns (TURN_AT into it)
    static constexpr float TURN_AT = 2.3f;
    bool shownCleared(int s) const {
        return cleared(s) && !(m.celebrate_ == s && !m.celebrateWasCleared_ && m.celebrateT_ < TURN_AT);
    }
    // a PERFECT CLEAR (every song survived in one run from the first), as the menu shows it: likewise once it turns
    bool perfect(int s) const { return m.progress_ && m.progress_->perfect(s, m.diff_); }
    bool shownPerfect(int s) const { return perfect(s) && !(m.celebrate_ == s && m.celebratePerfect_ && m.celebrateT_ < TURN_AT); }
    // a song's colour: its stage's hue, in a gradient across the stage's songs (song 1 lighter and a touch warmer,
    // song 5 deeper and a touch cooler), so a stage reads as one family
    Col songCol(int s, int k) const {
        const Col c = stageCol(s);
        float mx = std::max({c.r, c.g, c.b}), mn = std::min({c.r, c.g, c.b}), h = 0.f;
        const float d = mx - mn;
        if (d > 1e-5f) {
            if (mx == c.r) h = std::fmod((c.g - c.b) / d + 6.f, 6.f);
            else if (mx == c.g) h = (c.b - c.r) / d + 2.f;
            else h = (c.r - c.g) / d + 4.f;
            h /= 6.f;
        }
        const float sat = mx > 0.f ? d / mx : 0.f;
        const float u = nSongs(s) > 1 ? (float)k / (float)(nSongs(s) - 1) : 0.5f;   // 0 .. 1 along the stage
        const float hh = std::fmod(h - 0.035f + 0.07f * u + 1.f, 1.f);
        const float ss = std::clamp(sat * (0.6f + 0.55f * u), 0.f, 1.f);
        const float vv = std::clamp(mx * (1.08f - 0.3f * u), 0.f, 1.f);
        const float hf = hh * 6.f, f = hf - std::floor(hf);
        const float P = vv * (1 - ss), Q = vv * (1 - ss * f), T = vv * (1 - ss * (1 - f));
        switch ((int)std::floor(hf) % 6) {
        case 0: return {vv, T, P, 1.f};
        case 1: return {Q, vv, P, 1.f};
        case 2: return {P, vv, T, 1.f};
        case 3: return {P, Q, vv, 1.f};
        case 4: return {T, P, vv, 1.f};
        default: return {vv, P, Q, 1.f};
        }
    }
    Col stageCol(int s) const { unsigned char c[3]; m.stageColor(s, c); return rgb8(c); }
    // (round the wheel: the animated position may stand a little before the first stage or past the last)
    float focusStage(int s) const {
        const int n = std::max(1, nStages());
        const float d = std::fabs(std::remainder(m.aStage_ - (float)s, (float)n));
        return m.aRow_ > 0.5f ? sstep(std::max(0.f, 1.f - d)) * std::min(1.f, m.aRow_) : 0.f;
    }
    int focusedStage() const {
        const int n = std::max(1, nStages());
        return (((int)std::lround(m.aStage_) % n) + n) % n;
    }
    // all the campaign's universes, in order (the title's slow tour), from one picked at random when the game starts
    std::vector<std::string> tour() const {
        std::vector<std::string> v;
        for (int s = 0; s < nStages(); s++)
            for (int k = 0; k < nSongs(s); k++) v.push_back(spec(s, k));
        if (v.empty()) v.push_back("VECTOR");
        std::rotate(v.begin(), v.begin() + menuSeed() % v.size(), v.end());
        return v;
    }
    // the tour's current universe, the next, and how far the crossfade between them is
    void tourAt(float period, std::string& cur, std::string& next, float& mix) const {
        const auto v = tour();
        const int i = (int)(t / period);
        cur = v[i % v.size()];
        next = v[(i + 1) % v.size()];
        mix = sstep((std::fmod(t, period) - (period - 1.6f)) / 1.6f);
    }

    void draw();
    // pieces
    void info(F head, F body, Col ink, Col dim, Col accent, int card);
    void infoPortrait(F head, F body, Col ink, Col dim);
    void tabs(F f, Col ink, Col accent, float track);
    void menuItems(F f, float y0, float step, float size, Col ink, Col accent, float track, float alpha = 1.f);
    void kalBackground(const std::string& cur);
    // (`clip` > 0: only the kite's part within that distance of (cx, cy) along its axis, cut straight across)
    void kite(float cx, float cy, float a, float r0, float r1, float halfAng, Col c, float alpha, bool lead, Col leadC, float clip = 0.f);
    void padlock(float x, float y, float s, float rot, float open, Col c);
    // A cleared stage's petal is rimmed in gold (its number disc gold); a PERFECT CLEAR's is a plate of polished gold
    // (goldPlate), its number on a gold coin; `glint(k)` (k in [0, 1), wrapping) the warm tints of its sparkles, from pale
    // gold to white and amber; a sparkle: a four-pointed star of light (drawn additive), turned by `rot`.
    void goldPlate(float cx, float cy, float a, float r0, float r1, float halfAng, float alpha, Col lead, int seed);
    static constexpr uint32_t GOLD = 0xe8c06a, GOLD_RING = 0xfff0c8, GOLD_INK = 0x1a1408;
    static Col glint(float k) {
        k -= std::floor(k);
        const float w = 0.5f + 0.5f * std::cos(TAU * k);
        return mixc(mixc(hex(0xffb347), hex(0xffe6a0), w), hex(0xffffff), 0.35f * w);
    }
    void sparkle(float x, float y, float r, float rot, Col c) {
        p.glow(x, y, r * 2.2f, withA(c, c.a * 0.35f));
        for (int i = 0; i < 2; i++) {
            const float d = rot + i * PI * 0.5f, dx = std::cos(d) * r, dy = std::sin(d) * r;
            p.line(x - dx, y - dy, x + dx, y + dy, r * 0.22f, c, r * 0.3f);
        }
    }
    void wheel(float cx, float cy, float R, float rot, float alpha = 1.f);
    void medallion(float cx, float cy, float R, Col hue, float alpha = 1.f, float ring = 1.f);
    void kalTitle();
    void kalFree();
    void kalVoyages();
    void kalOptions();
    void kalGamepad();
    void kalGraphics();
    void kalSlots();
    static constexpr float OPT_STEP = 90; // the options' panel: a row's step
    float optMid = 470; // its middle (from its height)
    void optionPanel(const char* title, int n);
    void optionRows(int n, const char* const* label, float focus);
    void optionLines(const std::vector<std::pair<std::string, float>>& lines, float size);
    bool optionNote();
    void kalCampaign();
    void textField(float fx, float fy, float fw, float fh, const std::string& text, const char* placeholder, bool focused = true);
};

void Menu::renderWorlds(int w, int h) {
    paint_.begin(w, h);
    Worlds wd(*this);
    wd.draw();
}

// ---------------------------------------------------------------------------------------------------------------------

void Worlds::draw() {
    if (m.screen_ == Menu::TITLE) kalTitle();
    else if (m.screen_ == Menu::FREE) kalFree();
    else if (m.screen_ == Menu::VOYAGES) kalVoyages();
    else if (m.screen_ == Menu::OPTIONS) kalOptions();
    else if (m.screen_ == Menu::GAMEPAD) kalGamepad();
    else if (m.screen_ == Menu::GRAPHICS) kalGraphics();
    else if (m.screen_ == Menu::SLOTS) kalSlots();
    else kalCampaign();
}

// ---------------------------------------------------------------------------------------------------------------------
// shared pieces

void Worlds::tabs(F f, Col ink, Col accent, float track) {
    // (portrait: the name centred over the difficulties, the lettering larger)
    const bool pt = m.portrait_;
    const float T = pt ? 1.25f : 1.f;
    std::string name = m.voyageTitle_.empty() ? std::string("VOYAGE") : upper(asciiFold(m.voyageTitle_));
    while (name.size() > 4 && p.width(f, name, 22 * T * u, track + 0.2f) > 700 * u) name.pop_back();
    // the difficulties, centred on cx (five of them, EASY .. MASTER)
    const float cx = X(pt ? 960 : 1300), sp = (pt ? 176 : 190) * u, y = Y(pt ? 150 : 90), on = 1.f - std::min(1.f, m.aRow_), mid = 0.5f * (DIFF_COUNT - 1);
    const float nw = p.width(f, name, 22 * T * u, track + 0.2f), nx = pt ? X(960) - nw * 0.5f : X(80), ny = Y(pt ? 62 : 92);
    // a soft shade under the title and the tabs, so they read over a bright crystal
    p.rrect(nx - 40 * u, ny - 42 * u, nw + 80 * u, 64 * u, 32 * u, hex(0x02040c, 0.22f), 50 * u);
    p.rrect(cx - mid * sp - 110 * u, y - 40 * u, 2 * mid * sp + 220 * u, 70 * u, 35 * u, hex(0x02040c, 0.22f), 50 * u);
    p.text(f, name, nx, ny, 22 * T * u, withA(ink, 0.8f), -1, track + 0.2f);
    const float hx = cx + (m.aDiff_ - mid) * sp;
    p.line(hx - 56 * u, y + 16 * u, hx + 56 * u, y + 16 * u, (1.5f + 1.5f * on) * u, withA(accent, 0.6f + 0.4f * on));
    if (on > 0.05f) { p.setAdditive(true); p.glow(hx, y + 16 * u, 80 * u, withA(accent, 0.25f * on)); p.setAdditive(false); }
    for (int d = 0; d < DIFF_COUNT; d++)
        p.text(f, difficultyName(d), cx + (d - mid) * sp, y, 21 * T * u, withA(ink, 0.45f + 0.55f * near1(m.aDiff_, d)), 0, track);
    // the best run on it, under the row
    if (const std::string b = bestRun(); !b.empty()) {
        const float bw = p.width(f, b, 16 * T * u, 0.25f), by = y + (pt ? 48 : 46) * u;
        p.rrect(cx - bw * 0.5f - 30 * u, by - 26 * u, bw + 60 * u, 40 * u, 20 * u, hex(0x02040c, 0.22f), 30 * u);
        p.text(f, b, cx, by, 16 * T * u, hex(0xffd27a, 0.95f), 0, 0.25f);
    }
}

void Worlds::menuItems(F f, float y0, float step, float size, Col ink, Col accent, float track, float alpha) {
#ifdef REFALL_WEB
    static const char* ITEMS[Menu::TITLE_ITEMS] = {"VOYAGE", "SAVE SLOTS", "OPTIONS"};
#else
    static const char* ITEMS[Menu::TITLE_ITEMS] = {"VOYAGE", "FREE PLAY", "SAVE SLOTS", "OPTIONS", "QUIT"};
#endif
    const float cx = X(960);
    // the focused entry's inked edges (eased between entries): the underline spans them
    float inkL = 0, inkR = 0;
    for (int i = 0; i < Menu::TITLE_ITEMS; i++) {
        float l, r;
        p.inkExtent(f, ITEMS[i], size * u, track, l, r);
        const float start = cx - p.width(f, ITEMS[i], size * u, track) * 0.5f;
        inkL += near1(m.aTitle_, i) * (start + l);
        inkR += near1(m.aTitle_, i) * (start + r);
    }
    const float base = Y(y0 + m.aTitle_ * step), ys = base + 14 * u;
    p.line(inkL, ys, inkR, ys, 1.6f * u, withA(accent, 0.9f * alpha));
    for (int i = 0; i < Menu::TITLE_ITEMS; i++)
        p.text(f, ITEMS[i], cx, Y(y0 + i * step), size * u, withA(ink, (0.45f + 0.55f * near1(m.aTitle_, i)) * alpha), 0, track);
}

void Worlds::info(F head, F body, Col ink, Col dim, Col accent, int card) {
    if (m.portrait_) { infoPortrait(head, body, ink, dim); return; }
    const float x0 = X(60), y0 = Y(838), w = 1800 * u, h = 212 * u;
    if (card == 0) {
        p.rrect(x0 - 60 * u, y0 + 10 * u, w + 120 * u, h + 80 * u, 0, hex(0x000000, 0.6f), 60 * u);
        p.line(x0, y0, x0 + w, y0, 1 * u, withA(ink, 0.18f));
    } else {
        p.glass(x0, y0, w, h, 22 * u, u, 0.f, 0.55f);
    }
    const Menu::SongView v = m.songView();
    const float lx = x0 + 44 * u, rx = x0 + w - 44 * u;
    if (v.has) {
        char b[160];
        std::snprintf(b, sizeof(b), "LEVEL %d OF %d   /   ZONE %d", v.level + 1, m.camp_->levels(), v.stage + 1);
        p.text(body, b, lx, y0 + 46 * u, 17 * u, dim, -1, 0.3f);
        std::string title = v.title;
        while (p.width(head, title, 42 * u) > 1150 * u && title.size() > 4) title.pop_back();
        p.text(head, title, lx, y0 + 108 * u, 42 * u, ink, -1, 0.01f);
        const float uw = p.text(body, upper(v.universe), lx, y0 + 160 * u, 19 * u, mixc(m.screen_ == Menu::CAMPAIGN ? songCol(v.stage, v.song) : rgb8(v.col), hex(0xffffff), 0.2f), -1, 0.3f);
        p.text(body, "VELOCITY " + fmt1(v.velocity), lx + uw + 44 * u, y0 + 160 * u, 19 * u, dim, -1, 0.3f);
        if (v.beaten) std::snprintf(b, sizeof(b), "BEATEN    BEST %d    %s LINES", v.best, linesStr(v.lines).c_str());
        else if (v.locked) std::snprintf(b, sizeof(b), "LOCKED    BEAT LEVEL %d FIRST", v.level);
        else std::snprintf(b, sizeof(b), "NOT BEATEN ON %s", difficultyName(m.diff_));
        p.text(body, b, rx, y0 + 46 * u, 18 * u, v.beaten ? hex(0xffd27a) : dim, 1, 0.3f);
    } else if (m.screen_ == Menu::CAMPAIGN && m.row_ == 1 && nStages() > 0) { // a petal, closed
        const int fs = focusedStage();
        char b[160];
        std::snprintf(b, sizeof(b), "ZONE %d OF %d   /   LEVELS %d-%d", fs + 1, nStages(), m.camp_->levelAt(fs) + 1, m.camp_->levelAt(fs) + nSongs(fs));
        p.text(body, b, lx, y0 + 46 * u, 17 * u, dim, -1, 0.3f);
        if (!open(fs)) p.text(head, "Locked", lx, y0 + 108 * u, 38 * u, ink, -1, 0.01f);
        int beat = 0;
        for (int k = 0; k < nSongs(fs); k++) beat += beaten(fs, k);
        std::snprintf(b, sizeof(b), "%d / %d LEVELS BEATEN ON %s", beat, nSongs(fs), difficultyName(m.diff_));
        p.text(body, b, lx, y0 + 160 * u, 17 * u, dim, -1, 0.3f);
        if (shownCleared(fs)) {
            std::snprintf(b, sizeof(b), "%s    BEST %d    %s LINES", shownPerfect(fs) ? "PERFECT CLEAR" : "CLEARED",
                          m.progress_->stageBest(fs, m.diff_),
                          linesStr(m.progress_->stageLines(fs, m.diff_)).c_str());
            p.text(body, b, rx, y0 + 46 * u, 18 * u, hex(0xffd27a), 1, 0.3f);
        }
        return;
    }
}

// The info in portrait: a narrower card (under the stage's panel), in larger letters, its lines one under the other
// (the song's place and velocity, its title, its universe, how it went; or the stage's).
void Worlds::infoPortrait(F head, F body, Col ink, Col dim) {
    constexpr float T = 1.2f;
    const float x0 = X(640), y0 = Y(838), w = 640 * u, h = 250 * u;
    p.glass(x0, y0, w, h, 22 * u, u, 0.f, 0.55f);
    const Menu::SongView v = m.songView();
    const float lx = x0 + 44 * u, rx = x0 + w - 44 * u, tw = w - 88 * u;
    char b[160];
    if (v.has) {
        std::snprintf(b, sizeof(b), "LEVEL %d OF %d", v.level + 1, m.camp_->levels());
        p.text(body, b, lx, y0 + 46 * u, 17 * T * u, dim, -1, 0.3f);
        p.text(body, "VELOCITY " + fmt1(v.velocity), rx, y0 + 46 * u, 17 * T * u, dim, 1, 0.3f);
        std::string title = v.title, uni = upper(v.universe);
        while (p.width(head, title, 42 * u) > tw && title.size() > 4) title.pop_back();
        while (p.width(body, uni, 18 * T * u, 0.3f) > tw && uni.size() > 4) uni.pop_back();
        p.text(head, title, lx, y0 + 110 * u, 42 * u, ink, -1, 0.01f);
        p.text(body, uni, lx, y0 + 165 * u, 18 * T * u, mixc(songCol(v.stage, v.song), hex(0xffffff), 0.2f), -1, 0.3f);
        if (v.beaten) std::snprintf(b, sizeof(b), "BEATEN    BEST %d    %s LINES", v.best, linesStr(v.lines).c_str());
        else if (v.locked) std::snprintf(b, sizeof(b), "LOCKED    BEAT LEVEL %d FIRST", v.level);
        else std::snprintf(b, sizeof(b), "NOT BEATEN ON %s", difficultyName(m.diff_));
        p.text(body, b, lx, y0 + 216 * u, 17 * T * u, v.beaten ? hex(0xffd27a) : dim, -1, 0.3f);
    } else if (m.screen_ == Menu::CAMPAIGN && m.row_ == 1 && nStages() > 0) { // a petal, closed
        const int fs = focusedStage();
        std::snprintf(b, sizeof(b), "ZONE %d OF %d   /   LEVELS %d-%d", fs + 1, nStages(), m.camp_->levelAt(fs) + 1, m.camp_->levelAt(fs) + nSongs(fs));
        p.text(body, b, lx, y0 + 46 * u, 17 * T * u, dim, -1, 0.3f);
        if (!open(fs)) p.text(head, "Locked", lx, y0 + 110 * u, 38 * u, ink, -1, 0.01f);
        int beat = 0;
        for (int k = 0; k < nSongs(fs); k++) beat += beaten(fs, k);
        std::snprintf(b, sizeof(b), "%d / %d LEVELS BEATEN ON %s", beat, nSongs(fs), difficultyName(m.diff_));
        p.text(body, b, lx, y0 + 165 * u, 17 * T * u, dim, -1, 0.3f);
        if (shownCleared(fs)) {
            std::snprintf(b, sizeof(b), "%s    BEST %d    %s LINES", shownPerfect(fs) ? "PERFECT CLEAR" : "CLEARED",
                          m.progress_->stageBest(fs, m.diff_),
                          linesStr(m.progress_->stageLines(fs, m.diff_)).c_str());
            p.text(body, b, lx, y0 + 216 * u, 17 * T * u, hex(0xffd27a), -1, 0.3f);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// KALEIDO

// A playlist's identity hue (its card, and free play's background): seeded from its playlist ID; the featured one gold.
Col playlistHue(const std::string& url, bool featured) {
    if (featured) return hex(0xe8c06a);
    uint32_t seed = 2166136261u;
    const std::string key = playlistIdOf(url).empty() ? url : playlistIdOf(url);
    for (char c : key) seed = (seed ^ (unsigned char)c) * 16777619u;
    const float h = (seed % 360) / 360.f, s = 0.55f, v = 0.95f;
    auto f = [&](float n) { const float k2 = std::fmod(n + h * 6.f, 6.f); return v - v * s * std::max(0.f, std::min({k2, 4.f - k2, 1.f})); };
    return Col{f(5), f(3), f(1), 1.f};
}

// The background: a universe of the game folded into the kaleidoscope (its cached snapshot; until it exists, procedural
// glass in its colours, cross-fading to the image when it arrives). The title and free play tour the voyage's
// universes; Voyage shows the focused stage's first universe (the focused song's in an open petal), tinted by the
// stage's hue (the song's step of it), greyed and dimmed for a locked stage; free play takes the focused playlist's hue.
// Tint, brightness and the kaleidoscope's centre ease over ~0.7 s.
void Worlds::kalBackground(const std::string& cur) {
    static Col tintNow{0.6f, 0.6f, 0.7f, 1.f};
    static float lvlNow = 0.f, satNow = 1.f, duoNow = 0.35f, cxNow = 720.f, cyNow = 440.f;
    static double lastT = -1;
    const bool first = lastT < 0;
    const float dt = first ? 1.f : (float)std::clamp(t - lastT, 0.0, 0.25);
    lastT = t;
    Col tint{0.6f, 0.6f, 0.7f, 1.f};
    float lvl = 0.f, sat = 1.f, duo = 0.35f; // duo: how far the frames are graded toward the tint
    // the pattern: each stage's (and each song's, its petal open) from the voyage's songs, so another voyage has others;
    // elsewhere the title's tour, one every 11 s from the game's start seed
    std::string key;
    uint64_t h = 1469598103934665603ull;
    if (m.screen_ == Menu::CAMPAIGN && nStages() > 0) {
        const int fs = focusedStage();
        for (const CampaignStage& st : m.camp_->stages())
            for (const CampaignSong& sg : st.songs) h = strHash(h, sg.id);
        h = mixHash(mixHash(h, (uint64_t)fs + 1), m.petal_ ? (uint64_t)m.song_ + 1 : 0);
        key = "S" + std::to_string(fs) + (m.petal_ ? "." + std::to_string(m.song_) : std::string());
        if (!open(fs)) { tint = hex(0x8c94a8); lvl = -1.3f; sat = 0.15f; duo = 0.f; } // locked: a cool, dim grey
        else {
            tint = m.petal_ ? songCol(fs, m.song_) : stageCol(fs);
            duo = 0.62f; // graded toward the stage's hue: a pale or grey world still comes out vivid
        }
    } else if (m.screen_ == Menu::FREE) {
        const auto ch = m.plChoices();
        if (m.plSel_ < (int)ch.size()) tint = playlistHue(ch[m.plSel_].url, m.plSel_ == 0);
    } else {
        unsigned char c[3];
        menuUniverseColor(m.camp_, cur, c);
        tint = rgb8(c);
    }
    if (key.empty()) {
        const int i = (int)((t + 0.8f) / 11.f); // (the tour's universe shown: it turns at its crossfade's middle)
        h = mixHash(mixHash(h, menuSeed()), (uint64_t)i + 1);
        key = "T" + std::to_string(i);
    }
    // a change of pattern folds in over 0.8 s
    if (key != g_cur) {
        g_prev = g_cur;
        g_prevSeed = g_curSeed;
        g_cur = key;
        g_curSeed = seedOf(h);
        g_mix = g_prev.empty() ? 1.f : 0.f;
    }
    g_mix = std::min(1.f, g_mix + dt / 0.8f);
    const float k = first ? 1.f : 1.f - std::exp(-dt / 0.7f);
    tintNow = mixc(tintNow, tint, k);
    lvlNow += (lvl - lvlNow) * k;
    // its centre: the rosette's on Voyage, the title's disc, above the screen on free play and the voyages
    const bool title = m.screen_ == Menu::TITLE, head = m.screen_ == Menu::FREE || m.screen_ == Menu::VOYAGES || m.screen_ == Menu::OPTIONS ||
                     m.screen_ == Menu::GAMEPAD || m.screen_ == Menu::SLOTS;
    cxNow += ((title || head ? 960.f : 720.f) - cxNow) * k;
    cyNow += ((title ? TITLE_CY : head ? -80.f : 440.f) - cyNow) * k;
    satNow += (sat - satNow) * k;
    // the camera: each screen looks at its own part of space, a glide of about a second between them (the stages'
    // wheel never moves it)
    static float camNow[2] = {0.f, 0.f};
    float camT[2] = {0.f, 0.f};
    switch (m.screen_) {
    case Menu::CAMPAIGN: camT[0] = 0.55f; camT[1] = 0.12f; break;
    case Menu::VOYAGES: camT[0] = 0.35f; camT[1] = -0.3f; break;
    case Menu::FREE: camT[0] = -0.5f; camT[1] = 0.18f; break;
    case Menu::OPTIONS: camT[0] = -0.2f; camT[1] = 0.45f; break;
    case Menu::GAMEPAD: camT[0] = -0.05f; camT[1] = 0.7f; break;
    case Menu::SLOTS: camT[0] = 0.2f; camT[1] = 0.6f; break;
    default: break;
    }
    const float kc = first ? 1.f : 1.f - std::exp(-dt / 0.45f);
    for (int i = 0; i < 2; i++) camNow[i] += (camT[i] - camNow[i]) * kc;
    // the nebula's shape and density: the pattern's, reached over some 2 s so it changes in place, calmly
    static float morphNow = -1.f;
    const float morph = std::fmod(g_curSeed * 0.6180339f, 1.f) * 6.f;
    morphNow = morphNow < 0.f ? morph : morphNow + (morph - morphNow) * (1.f - std::exp(-dt / 2.f));
    duoNow += (duo - duoNow) * k;
    p.kaleido(g_prev.empty() ? g_curSeed : g_prevSeed, g_curSeed, g_prev.empty() ? 1.f : sstep(g_mix), X(cxNow), Y(cyNow), t * 0.025f + (m.aStage_ + m.aStageTurns_) * (TAU / 12.f) * 0.5f + (menuSeed() >> 8) % 1000 * (TAU / 1000.f), 12,
              mixc(tintNow, hex(0xffffff), 0.15f), t, lvlNow, satNow, duoNow, (menuSeed() % 997) / 997.f, morphNow, camNow[0], camNow[1], m.theme_);
}

// A cut gem in the shape of a kite: four facets round a table at its waist, each lit by how it faces the light (from
// the top left), the table brightest; `lead` rims it in `leadC`, with fine lines between its facets.
void Worlds::kite(float cx, float cy, float a, float r0, float r1, float halfAng, Col c, float alpha, bool lead, Col leadC, float clip) {
    // the cut: what lies past `clip` along the axis is dropped (a triangle's cut edges take the colours between)
    const float ax = std::cos(a), ay = std::sin(a);
    auto past = [&](float x, float y) { return clip > 0.f ? (x - cx) * ax + (y - cy) * ay - clip : -1.f; };
    auto tri = [&](float x0, float y0, float x1, float y1, float x2, float y2, Col c0, Col c1, Col c2) {
        if (clip <= 0.f) { p.tri(x0, y0, x1, y1, x2, y2, c0, c1, c2); return; }
        const float V[3][2] = {{x0, y0}, {x1, y1}, {x2, y2}};
        const Col C[3] = {c0, c1, c2};
        float ox[4], oy[4];
        Col oc[4];
        int n = 0;
        for (int i = 0; i < 3; i++) {
            const int j = (i + 1) % 3;
            const float di = past(V[i][0], V[i][1]), dj = past(V[j][0], V[j][1]);
            if (di <= 0.f) { ox[n] = V[i][0]; oy[n] = V[i][1]; oc[n++] = C[i]; }
            if ((di <= 0.f) != (dj <= 0.f)) {
                const float k = di / (di - dj);
                ox[n] = lerpf(V[i][0], V[j][0], k); oy[n] = lerpf(V[i][1], V[j][1], k); oc[n++] = mixc(C[i], C[j], k);
            }
        }
        for (int i = 2; i < n; i++) p.tri(ox[0], oy[0], ox[i - 1], oy[i - 1], ox[i], oy[i], oc[0], oc[i - 1], oc[i]);
    };
    auto line = [&](float x0, float y0, float x1, float y1, float w, Col lc) {
        const float d0 = past(x0, y0), d1 = past(x1, y1);
        if (d0 > 0.f && d1 > 0.f) return;
        if (d0 > 0.f) { const float k = d0 / (d0 - d1); x0 = lerpf(x0, x1, k); y0 = lerpf(y0, y1, k); }
        else if (d1 > 0.f) { const float k = d1 / (d1 - d0); x1 = lerpf(x1, x0, k); y1 = lerpf(y1, y0, k); }
        p.line(x0, y0, x1, y1, w, lc);
    };
    const float rm = lerpf(r0, r1, 0.45f), rt = lerpf(r0, r1, 0.52f);
    const float P[4][2] = {{cx + std::cos(a) * r0, cy + std::sin(a) * r0},
                           {cx + std::cos(a - halfAng) * rm, cy + std::sin(a - halfAng) * rm},
                           {cx + std::cos(a) * r1, cy + std::sin(a) * r1},
                           {cx + std::cos(a + halfAng) * rm, cy + std::sin(a + halfAng) * rm}};
    const float tx = cx + std::cos(a) * rt, ty = cy + std::sin(a) * rt;
    const Col table = withA(mixc(c, hex(0xffffff), 0.22f), alpha);
    for (int e = 0; e < 4; e++) {
        const int g = (e + 1) % 4;
        const float dx = (P[e][0] + P[g][0]) * 0.5f - tx, dy = (P[e][1] + P[g][1]) * 0.5f - ty;
        const float len = std::max(1e-3f, std::sqrt(dx * dx + dy * dy));
        const float lit = 0.5f + 0.5f * (dx * -0.55f + dy * -0.83f) / len; // 1: facing the light
        const Col edge = withA(mixc(c, hex(0x04040a), 0.62f - 0.5f * lit), alpha);
        const Col mid = withA(mixc(c, lit > 0.5f ? hex(0xffffff) : hex(0x04040a), std::fabs(lit - 0.5f) * 0.5f), alpha);
        tri(tx, ty, P[e][0], P[e][1], P[g][0], P[g][1], table, e % 2 ? mid : edge, e % 2 ? edge : mid);
    }
    if (lead) {
        const float w = 2.4f * u;
        for (int e = 0; e < 4; e++) line(P[e][0], P[e][1], P[(e + 1) % 4][0], P[(e + 1) % 4][1], w, leadC);
        const Col fine = hex(0xffffff, 0.22f * alpha);
        for (int e = 0; e < 4; e++) line(tx, ty, P[e][0], P[e][1], 0.9f * u, fine);
    }
}

// A PERFECT CLEAR's petal as a plate of polished gold: a smooth gradient lit from up left, a bevelled frame round an inner
// panel (its edges catching the light or in shade), engraved scrolls in its two tips, a glint now and then on a corner.
void Worlds::goldPlate(float cx, float cy, float a, float r0, float r1, float halfAng, float alpha, Col lead, int seed) {
    const float rm = lerpf(r0, r1, 0.45f), rt = lerpf(r0, r1, 0.52f), t = m.time_;
    float P[4][2] = {{cx + std::cos(a) * r0, cy + std::sin(a) * r0},
                     {cx + std::cos(a - halfAng) * rm, cy + std::sin(a - halfAng) * rm},
                     {cx + std::cos(a) * r1, cy + std::sin(a) * r1},
                     {cx + std::cos(a + halfAng) * rm, cy + std::sin(a + halfAng) * rm}};
    const float tx = cx + std::cos(a) * rt, ty = cy + std::sin(a) * rt, size = (r1 - r0) * 0.5f;
    float Q[4][2]; // the inner panel
    for (int i = 0; i < 4; i++) {
        const float k = i % 2 ? 0.8f : 0.86f; // (the tips' border as wide as the sides')
        Q[i][0] = tx + (P[i][0] - tx) * k; Q[i][1] = ty + (P[i][1] - ty) * k;
    }
    const float lx = -0.55f, ly = -0.83f; // toward the light
    auto gold = [&](float x, float y, float bias) { // the gradient: dark low right, bright up left
        const float k = std::clamp(0.5f + 0.5f * (((x - tx) * lx + (y - ty) * ly) / size) * 1.45f + bias, 0.f, 1.f);
        const Col c = k < 0.5f ? mixc(hex(0x7c4e10), hex(0xdca23a), k * 2.f) : mixc(hex(0xdca23a), hex(0xffeaa6), (k - 0.5f) * 2.f);
        return withA(c, alpha);
    };
    // the bevel: each side's strip lit by how it faces the light
    for (int e = 0; e < 4; e++) {
        const int g = (e + 1) % 4;
        const float mx = (P[e][0] + P[g][0]) * 0.5f - tx, my = (P[e][1] + P[g][1]) * 0.5f - ty, ml = std::max(1e-3f, std::sqrt(mx * mx + my * my));
        const float face = (mx * lx + my * ly) / ml; // 1: facing the light
        const float b = 0.42f * face;
        p.tri(P[e][0], P[e][1], P[g][0], P[g][1], Q[g][0], Q[g][1], gold(P[e][0], P[e][1], b), gold(P[g][0], P[g][1], b), gold(Q[g][0], Q[g][1], b));
        p.tri(P[e][0], P[e][1], Q[g][0], Q[g][1], Q[e][0], Q[e][1], gold(P[e][0], P[e][1], b), gold(Q[g][0], Q[g][1], b), gold(Q[e][0], Q[e][1], b));
    }
    // the panel: the gradient a little flatter, a broad soft sheen across it
    for (int e = 0; e < 4; e++) {
        const int g = (e + 1) % 4;
        p.tri(tx, ty, Q[e][0], Q[e][1], Q[g][0], Q[g][1], gold(tx, ty, 0.05f), gold(Q[e][0], Q[e][1], -0.04f), gold(Q[g][0], Q[g][1], -0.04f));
    }
    {
        const float sh = std::fmod(t * 0.12f + seed * 0.37f, 1.f), d = (sh * 2.f - 1.f) * size * 1.4f;
        const float px = -ly, py = lx; // across the light
        p.setAdditive(true);
        p.line(tx + lx * d - px * size, ty + ly * d - py * size, tx + lx * d + px * size, ty + ly * d + py * size, size * 0.18f,
               hex(0xfff2c8, 0.2f * std::sin(sh * PI) * alpha), size * 0.2f);
        p.setAdditive(false);
    }
    // the panel's edges: bright where they face the light, dark in shade; the plate's outline
    for (int e = 0; e < 4; e++) {
        const int g = (e + 1) % 4;
        const float mx = (Q[e][0] + Q[g][0]) * 0.5f - tx, my = (Q[e][1] + Q[g][1]) * 0.5f - ty, ml = std::max(1e-3f, std::sqrt(mx * mx + my * my));
        const float face = (mx * lx + my * ly) / ml;
        p.line(Q[e][0], Q[e][1], Q[g][0], Q[g][1], 1.3f * u, face > 0.f ? hex(0x6a420c, 0.8f * alpha) : hex(0xfff0c0, 0.75f * alpha), 1.f * u);
        p.line(P[e][0], P[e][1], P[g][0], P[g][1], 1.4f * u, hex(0x4a2e08, 0.85f * alpha), 1.f * u);
    }
    if (lead.a > 0.5f && lead.r > 0.9f && lead.g > 0.9f && lead.b > 0.9f) // (the focused one keeps its white outline)
        for (int e = 0; e < 4; e++) p.line(P[e][0], P[e][1], P[(e + 1) % 4][0], P[(e + 1) % 4][1], 2.4f * u, withA(lead, lead.a * alpha));
    // engraved scrolls in the two tips: along each side from the tip, curling into a spiral toward the middle
    auto engrave = [&](float x0, float y0, float x1, float y1) {
        p.line(x0, y0, x1, y1, 1.2f * u, hex(0x6a420c, 0.85f * alpha), 0.8f * u);
        p.line(x0 + lx * 0.7f * u, y0 + ly * 0.7f * u, x1 + lx * 0.7f * u, y1 + ly * 0.7f * u, 0.7f * u, hex(0xfff0c0, 0.55f * alpha), 0.6f * u);
    };
    for (int tip = 0; tip <= 2; tip += 2) {
        const float Tx = Q[tip][0], Ty = Q[tip][1];
        const float dx = tx - Tx, dy = ty - Ty, L = std::max(1e-3f, std::sqrt(dx * dx + dy * dy));
        const float ax = dx / L, ay = dy / L, nx = -ay, ny = ax;
        for (int sg = -1; sg <= 1; sg += 2) {
            // the stem: from near the tip, along the side, bowing out a little
            const int N = 10;
            float px = 0.f, py = 0.f, ex = 0.f, ey = 0.f;
            for (int i = 0; i <= N; i++) {
                const float k = (float)i / N, along = L * (0.1f + 0.36f * k);
                const float wide = along * std::tan(halfAng * 1.15f) * 0.62f + L * 0.04f * std::sin(k * PI);
                const float x = Tx + ax * along + nx * sg * wide, y = Ty + ay * along + ny * sg * wide;
                if (i > 0) engrave(px, py, x, y);
                px = x; py = y; ex = x; ey = y;
            }
            // the curl: a spiral turning inward, toward the axis
            const float r0s = L * 0.075f, cxs = ex - nx * sg * r0s, cys = ey - ny * sg * r0s;
            float th0 = std::atan2(ey - cys, ex - cxs), qx = ex, qy = ey;
            for (int i = 1; i <= 16; i++) {
                const float th = th0 + sg * (-1.f) * i * 0.42f, rr = r0s * std::exp(-0.11f * i);
                const float x = cxs + std::cos(th) * rr, y = cys + std::sin(th) * rr;
                engrave(qx, qy, x, y);
                qx = x; qy = y;
            }
            // a small leaf off the stem, back toward the tip
            const float bx = Tx + ax * L * 0.3f + nx * sg * (L * 0.3f * std::tan(halfAng * 1.15f) * 0.62f + L * 0.04f);
            const float by = Ty + ay * L * 0.3f + ny * sg * (L * 0.3f * std::tan(halfAng * 1.15f) * 0.62f + L * 0.04f);
            float lx0 = bx, ly0 = by;
            for (int i = 1; i <= 6; i++) {
                const float k = i / 6.f;
                const float x = bx - ax * L * 0.12f * k - nx * sg * L * 0.06f * std::sin(k * PI * 0.9f), y = by - ay * L * 0.12f * k - ny * sg * L * 0.06f * std::sin(k * PI * 0.9f);
                engrave(lx0, ly0, x, y);
                lx0 = x; ly0 = y;
            }
        }
    }
    // a glint on the outer tip or a corner, now and then
    const float ph = seed * 1.7f, fl = std::pow(std::max(0.f, std::sin(t * 0.9f + ph)), 10.f);
    if (fl > 0.02f) {
        const int c = seed % 2 ? 1 : 2;
        p.setAdditive(true);
        p.glow(P[c][0], P[c][1], 14.f * u, hex(0xfff2c8, 0.5f * fl * alpha));
        sparkle(P[c][0], P[c][1], 9.f * u * fl, 0.f, hex(0xffffff, 0.95f * fl * alpha));
        p.setAdditive(false);
    }
}

// A padlock (as Painter::lock: size s, centred on its body's top) turned by `rot`; `open` 0..1 springs its shackle:
// it rises out of the body and swings out round its right leg.
void Worlds::padlock(float x, float y, float s, float rot, float open, Col c) {
    const float cr = std::cos(rot), sr = std::sin(rot);
    auto P = [&](float lx, float ly, float& ox, float& oy) { ox = x + lx * cr - ly * sr; oy = y + lx * sr + ly * cr; };
    // the body: two triangles (a turned square), a rounded rect when straight
    if (std::fabs(rot) < 1e-3f) p.rrect(x - s * 0.45f, y - s * 0.15f, s * 0.9f, s * 0.7f, s * 0.12f, c);
    else {
        float q[4][2];
        P(-s * 0.45f, -s * 0.15f, q[0][0], q[0][1]); P(s * 0.45f, -s * 0.15f, q[1][0], q[1][1]);
        P(s * 0.45f, s * 0.55f, q[2][0], q[2][1]); P(-s * 0.45f, s * 0.55f, q[3][0], q[3][1]);
        p.tri(q[0][0], q[0][1], q[1][0], q[1][1], q[2][0], q[2][1], c, c, c);
        p.tri(q[0][0], q[0][1], q[2][0], q[2][1], q[3][0], q[3][1], c, c, c);
    }
    // the shackle: an arch of two legs, lifted by `open` and swung round its right leg's foot
    const float lift = s * 0.24f * std::min(1.f, open * 1.5f), swing = 0.6f * sstep((open - 0.25f) / 0.75f);
    const float hx = s * 0.3f, hy = -s * 0.12f; // the right leg's foot (the pivot)
    const float cs = std::cos(swing), sn = std::sin(swing), w = s * 0.13f;
    auto S = [&](float lx, float ly, float& ox, float& oy) { // a point of the shackle, swung, lifted, turned with the lock
        const float dx = lx - hx, dy = ly - hy;
        P(hx + dx * cs - dy * sn, hy + dx * sn + dy * cs - lift, ox, oy);
    };
    const float R = s * 0.3f, top = -s * 0.32f; // the arch's centre (its legs hang from there to the body's top)
    float ax, ay, bx, by;
    for (int side = -1; side <= 1; side += 2) { // the legs
        S(side * R, top, ax, ay); S(side * R, -s * 0.12f, bx, by);
        p.line(ax, ay, bx, by, w, c, 0.8f * u);
    }
    for (int i = 0; i < 8; i++) { // the arch
        const float t0 = PI + PI * i / 8.f, t1 = PI + PI * (i + 1) / 8.f;
        S(R * std::cos(t0), top + R * std::sin(t0), ax, ay); S(R * std::cos(t1), top + R * std::sin(t1), bx, by);
        p.line(ax, ay, bx, by, w, c, 0.8f * u);
    }
}

// The quiet setting of a rosette (its petals reach to about R): a soft shade under it, so the petals read over a bright
// crystal, and one fine ring just beyond their tips. (`rot` is kept for the callers; nothing on it turns.)
void Worlds::wheel(float cx, float cy, float R, float rot, float alpha) {
    (void)rot;
    const float k = R / 300.f, A = alpha; // (drawn for petals reaching to 300)
    p.circle(cx, cy, 330 * k * u, hex(0x02040a, 0.32f * A), 110 * k * u);
}

// A big polished dark disc (radius R) in a gold ring: a deep glass, a faint hue of `hue` in it, a curved gloss on its top
// left; `ring` < 1 draws only that much of the gold ring, round from the top (the title's opening).
void Worlds::medallion(float cx, float cy, float R, Col hue, float alpha, float ring) {
    const float A = alpha;
    p.circle(cx, cy, R + 10 * u, hex(0x000000, 0.4f * A), 22 * u);
    p.circle(cx, cy, R, hex(0x06080e, A));
    p.circle(cx, cy + R * 0.1f, R * 0.85f, withA(hue, 0.16f * A), R * 0.6f);
    p.circle(cx - R * 0.25f, cy - R * 0.3f, R * 0.45f, hex(0x8098c0, 0.10f * A), R * 0.7f);
    p.setAdditive(true);
    p.arc(cx, cy, R * 0.84f, -2.75f, -1.25f, R * 0.07f, hex(0xffffff, 0.10f * A), R * 0.07f);
    p.arc(cx, cy, R * 0.92f, -2.5f, -1.6f, R * 0.02f, hex(0xffffff, 0.22f * A), R * 0.02f);
    p.setAdditive(false);
    if (ring <= 0.f) return;
    const float a0 = -PI * 0.5f, a1 = a0 + TAU * std::min(1.f, ring);
    p.arc(cx, cy, R - 3 * u, a0, a1, 2.2f * u, hex(0xe8c06a, 0.9f * A));
    p.setAdditive(true);
    p.arc(cx, cy, R - 3 * u, a0, a1, 6 * u, hex(0xffc860, 0.12f * A), 8 * u);
    p.setAdditive(false);
}

// The angle between the opened petal's song facets: wider for fewer songs (the fan spans about 0.56 rad).
static float fanStep(int songs) { return std::min(0.19f, 0.56f / std::max(1, songs - 1)); }

void Worlds::kalCampaign() {
    const int fs = focusedStage();
    const float ao = sstep(m.aOpen_); // the opened petal, 0 closed .. 1 open
    if (m.portrait_) { // the tabs, the wheel, the stage's panel and the info, one under the other
        // (the wheel first: as large as it can be; the panel without its SPACE SONGS line, the info last)
        pLayout({{560, 30, 800, 145, 1.15f}, {450, 170, 670, 540, 1.35f}, {1178, 160, 654, 520, 1.2f}, {640, 838, 640, 250, 1.15f}}, 10);
        pAt(1);
    }
    kalBackground(spec(fs, m.petal_ ? m.song_ : 0));
    // landscape: the wheel and the stage's panel together centred across the screen and between the tabs and the
    // info (the layout's numbers place them a little high and to the right); put back for the tabs and the info
    const float keepSx = m.sx_, keepSy = m.sy_;
    if (!m.portrait_) { m.sx_ -= 150.f * u; m.sy_ += 36.f * u; }
    const int n = nStages();
    const float cx = X(720), cy = Y(440);
    // the rosette turns so that the focused stage sits at the reading position (the right)
    const float base = -m.aStage_ * TAU / std::max(1, n);
    // the petals make room round the focused one: its neighbours pushed apart, the far side of the wheel a little
    // closer together (a warp of the petal's distance d from the focus: d + B tanh(d / S), less a linear share so that
    // the wheel still closes up)
    auto ang = [&](float s) {
        const float N = (float)std::max(1, n), half = N * 0.5f;
        float d = std::fmod(s - m.aStage_ + half, N);
        if (d < 0.f) d += N;
        d -= half;
        constexpr float B = 0.7f, S = 1.1f;
        const float g = d + B * std::tanh(d / S) - B * std::tanh(half / S) * d / half;
        return g * TAU / N;
    };
    // angular sizes were drawn for 12 petals: narrower beyond, so that 15 still breathe
    const float wk = 12.f / std::max(12, n);
    p.frostSource();
    wheel(cx, cy, 300, base);
    // the stage to play next (its number glows)
    int nextStage = -1;
    for (int s = 0; s < n && nextStage < 0; s++)
        if (open(s) && !cleared(s)) nextStage = s;
    // A stage just cleared (see Menu::celebrateClear) is drawn last, over a shade on everything else: it shakes,
    // faster and faster, then turns into its cleared look at once, a white copy of its contour spreading out as a wave.
    const int celS = m.celebrate_ >= 0 && m.celebrate_ < n && open(m.celebrate_) && cleared(m.celebrate_) ? m.celebrate_ : -1;
    const float celT = m.celebrateT_;
    constexpr float TURN = TURN_AT; // when it turns
    // A stage just opened (see Menu::celebrateUnlock), drawn last as well, over a lighter shade: drawn locked up to
    // then, its padlock grows and shakes, springs open and flies off; the petal fills with its hue from its base to its
    // tip under a line of light, its number disc flashes, a copy of its contour spreads out and its songs light up.
    const int unS = celS < 0 && m.unlock_ >= 0 && m.unlock_ < n && m.unlockDiff_ == m.diff_ ? m.unlock_ : -1;
    const float uT = m.unlockT_;
    constexpr float OPEN = Menu::UNLOCK_OPEN; // when its lock springs open
    const int top = celS >= 0 ? celS : unS;
    for (int ii = 0; ii < n; ii++) {
        const int s = top < 0 ? ii : ii < top ? ii : ii < n - 1 ? ii + 1 : top;
        const bool cel = s == celS, unl = s == unS;
        if (cel) {
            const float shade = 0.62f * sstep(std::clamp(celT / 0.5f, 0.f, 1.f)) * (1.f - sstep(std::clamp((celT - TURN - 0.6f) / 0.9f, 0.f, 1.f)));
            if (shade > 0.f) p.rrect(-10.f, -10.f, m.fw_ + 20.f, m.fh_ + 20.f, 0.f, hex(0x000000, shade));
        }
        const float cT = cel ? celT : 99.f, uK = unl ? uT : 99.f;
        if (unl) {
            const float shade = 0.5f * sstep((uK + 0.3f) / 0.6f) * (1.f - sstep((uK - OPEN - 0.8f) / 0.8f));
            if (shade > 0.f) p.rrect(-10.f, -10.f, m.fw_ + 20.f, m.fh_ + 20.f, 0.f, hex(0x000000, shade));
        }
        float a = ang((float)s);
        if (cel && cT > 0.35f && cT < TURN) { // the shake: wider and faster up to the turn
            const float tau = cT - 0.35f, q = tau / (TURN - 0.35f);
            a += 0.04f * q * std::sqrt(q) * std::sin(TAU * (5.f * tau + 4.6f * tau * tau));
        }
        if (unl && uK > 0.3f && uK < OPEN) { // a tremor, with its lock's shake
            const float tau = uK - 0.3f, q = tau / (OPEN - 0.3f);
            a += 0.012f * q * std::sin(TAU * (6.f * tau + 6.f * tau * tau));
        }
        const bool o = open(s), cl = o && cleared(s), pf = cl && perfect(s);
        const float turnK = sstep(std::clamp((cT - TURN) / 0.12f, 0.f, 1.f));
        // (a perfect clear's celebration on a stage cleared before: cleared from the start, turning to a gold plate)
        const float ck = cl ? (cel && !m.celebrateWasCleared_ ? turnK : 1.f) : 0.f;
        const float pk = pf ? (cel && m.celebratePerfect_ ? turnK : 1.f) : 0.f;
        const float f = focusStage(s);
        const float op = s == fs ? ao : 0.f; // this petal's opening
        const Col c = o ? stageCol(s) : hex(0x1c1e26);
        const bool focusClosed = s == fs && m.aRow_ > 0.5f && !m.petal_;
        const float pulse = 0.75f + 0.25f * std::sin(t * 2.4f);
        if (f > 0.05f) {
            p.setAdditive(true);
            p.glow(cx + std::cos(a) * 205 * u, cy + std::sin(a) * 205 * u, (130 + 60 * op) * u, withA(c, 0.5f * f));
            p.setAdditive(false);
        }
        // four clear states: locked (grey), open but not cleared (its hue dimmed, like unlit glass), cleared (its
        // full hue lit, a gold rim, a gold number disc), perfect (a plate of polished gold, its number on a gold coin)
        const Col pcOpen = mixc(c, hex(0x14141c), 0.5f), pcClear = mixc(c, hex(0xffffff), 0.12f * op);
        // (the focused one lit up, standing out of the wheel)
        const Col pc = mixc(!o ? c : mixc(pcOpen, pcClear, ck), hex(0xffffff), 0.18f * f * (1.f - op));
        const Col edgeCl = mixc(hex(0x08080c, 0.9f), hex(GOLD, 0.95f), ck);
        const float pr0 = (140 - 5 * f + 10 * op) * u, pr1 = (246 + 52 * f + 12 * op) * u, pha = (0.17f + 0.09f * f + 0.07f * op) * wk;
        // an opening petal fills from its base to its tip: its locked look under it, its open one cut at `fill`
        const float fillK = unl && o ? sstep((uK - OPEN - 0.05f) / 0.75f) : 1.f, fill = lerpf(pr0, pr1 + 2 * u, fillK);
        if (fillK < 1.f)
            kite(cx, cy, a, pr0, pr1, pha, mixc(hex(0x1c1e26), hex(0xffffff), 0.18f * f * (1.f - op)), 0.95f, true, hex(0x8a90a0, 0.6f));
        // (the others smaller: the focused one grows out of them)
        const Col leadC = focusClosed && (!cel || cT > TURN + 1.f) && (!unl || uK > OPEN + 1.f) ? hex(0xffffff, 0.95f * pulse) : o ? edgeCl : hex(0x8a90a0, 0.6f);
        kite(cx, cy, a, pr0, pr1, pha, pc, !o ? 0.95f : lerpf(0.85f, 0.97f, ck), true, leadC, fillK < 1.f ? std::max(1.f, fill) : 0.f);
        if (pf) { // a perfect one: a plate of polished gold (fading in as it turns)
            const float gk = cel && m.celebratePerfect_ ? sstep(std::clamp((cT - TURN + 0.05f) / 0.6f, 0.f, 1.f)) : 1.f;
            if (gk > 0.f) goldPlate(cx, cy, a, pr0, pr1, pha, gk, leadC, s);
        }
        if (fillK > 0.f && fillK < 1.f) { // the line of light across the petal, where its hue has reached
            const float rm = lerpf(pr0, pr1, 0.45f);
            const float px[4] = {cx + std::cos(a) * pr0, cx + std::cos(a - pha) * rm, cx + std::cos(a) * pr1, cx + std::cos(a + pha) * rm};
            const float py[4] = {cy + std::sin(a) * pr0, cy + std::sin(a - pha) * rm, cy + std::sin(a) * pr1, cy + std::sin(a + pha) * rm};
            float hx[2], hy[2];
            int nh = 0;
            for (int e = 0; e < 4 && nh < 2; e++) {
                const int g = (e + 1) % 4;
                const float de = (px[e] - cx) * std::cos(a) + (py[e] - cy) * std::sin(a) - fill;
                const float dg = (px[g] - cx) * std::cos(a) + (py[g] - cy) * std::sin(a) - fill;
                if ((de <= 0.f) == (dg <= 0.f)) continue;
                const float k = de / (de - dg);
                hx[nh] = lerpf(px[e], px[g], k); hy[nh++] = lerpf(py[e], py[g], k);
            }
            if (nh == 2) {
                const float la = std::sin(fillK * PI) * 0.7f + 0.3f * (1.f - fillK);
                p.setAdditive(true);
                p.line(hx[0], hy[0], hx[1], hy[1], 5 * u, hex(0xffffff, la), 5 * u);
                p.line(hx[0], hy[0], hx[1], hy[1], 18 * u, withA(mixc(c, hex(0xffffff), 0.4f), 0.5f * la), 16 * u);
                p.setAdditive(false);
            }
        }
        if (focusClosed && f > 0.5f) { // the focused petal calls: now and then a copy of its contour swells out, fading fast
            const float r0 = (140 - 5 * f + 10 * op) * u, r1 = (246 + 52 * f + 12 * op) * u, ha = (0.17f + 0.09f * f + 0.07f * op) * wk;
            const float rm = lerpf(r0, r1, 0.45f);
            float px[4] = {cx + std::cos(a) * r0, cx + std::cos(a - ha) * rm, cx + std::cos(a) * r1, cx + std::cos(a + ha) * rm};
            float py[4] = {cy + std::sin(a) * r0, cy + std::sin(a - ha) * rm, cy + std::sin(a) * r1, cy + std::sin(a + ha) * rm};
            const float mx = (px[0] + px[1] + px[2] + px[3]) * 0.25f, my = (py[0] + py[1] + py[2] + py[3]) * 0.25f;
            const float k = std::fmod(t, 1.8f) / 0.7f; // a wave every 1.8 s, gone in 0.7 s
            if (k < 1.f) {
                const float sc = 1.f + 0.7f * (1.f - (1.f - k) * (1.f - k));
                const Col wc = withA(mixc(c, hex(0xffffff), 0.6f), 0.75f * std::pow(1.f - k, 2.5f) * f);
                p.setAdditive(true);
                for (int e = 0; e < 4; e++) {
                    const int g = (e + 1) % 4;
                    p.line(mx + (px[e] - mx) * sc, my + (py[e] - my) * sc, mx + (px[g] - mx) * sc, my + (py[g] - my) * sc, 2.f * u, wc, 1.5f * u);
                }
                p.setAdditive(false);
            }
        }
        if (cl) { // a cleared petal glows from within
            p.setAdditive(true);
            p.glow(cx + std::cos(a) * 215 * u, cy + std::sin(a) * 215 * u, 70 * u, withA(c, 0.22f * ck));
            p.setAdditive(false);
        }
        if (cel && cT >= TURN && cT < TURN + 2.f) {
            // the turn: a swell of its hue, and white copies of its contour spreading out over the screen, fading
            p.setAdditive(true);
            const float sw = std::exp(-std::pow((cT - TURN - 0.1f) / 0.35f, 2.f));
            p.glow(cx + std::cos(a) * 215 * u, cy + std::sin(a) * 215 * u, (140 + 80 * sw) * u, withA(c, 0.6f * sw));
            const float r0 = (140 - 5 * f + 10 * op) * u, r1 = (246 + 52 * f + 12 * op) * u, ha = (0.17f + 0.09f * f + 0.07f * op) * wk;
            const float rm = lerpf(r0, r1, 0.45f);
            float px[4] = {cx + std::cos(a) * r0, cx + std::cos(a - ha) * rm, cx + std::cos(a) * r1, cx + std::cos(a + ha) * rm};
            float py[4] = {cy + std::sin(a) * r0, cy + std::sin(a - ha) * rm, cy + std::sin(a) * r1, cy + std::sin(a + ha) * rm};
            const float mx = (px[0] + px[1] + px[2] + px[3]) * 0.25f, my = (py[0] + py[1] + py[2] + py[3]) * 0.25f;
            for (int w = 0; w < 3; w++) {
                const float age = cT - TURN - 0.16f * w, life = 1.5f;
                if (age <= 0.f || age >= life) continue;
                const float k = age / life, sc = 1.f + 7.f * (1.f - (1.f - k) * (1.f - k));
                // (a perfect clear's: one gold, one in the stage's hue, one white)
                const Col wc0 = m.celebratePerfect_ ? (w == 0 ? hex(GOLD_RING) : w == 1 ? mixc(c, hex(0xffffff), 0.35f) : hex(0xffffff)) : hex(0xffffff);
                const Col wc = withA(wc0, 0.85f * std::pow(1.f - k, 1.6f) * (1.f - 0.25f * w));
                for (int e = 0; e < 4; e++) {
                    const int g = (e + 1) % 4;
                    p.line(mx + (px[e] - mx) * sc, my + (py[e] - my) * sc, mx + (px[g] - mx) * sc, my + (py[g] - my) * sc,
                           (3.f + 2.f * k) * u, wc, (1.5f + 6.f * k) * u);
                }
            }
            if (m.celebratePerfect_) { // a burst of golden sparkles out of the petal, slowing, falling a little, fading
                for (int i = 0; i < 26; i++) {
                    const float h = std::fmod(std::sin(i * 12.9898f + s * 78.233f) * 43758.5453f, 1.f), hh = h < 0.f ? h + 1.f : h;
                    const float age = cT - TURN - 0.03f * (i % 5), life = 1.1f + 0.6f * hh;
                    if (age <= 0.f || age >= life) continue;
                    const float k = age / life, dir = i * TAU / 26 + 0.4f * hh; // (all around the petal)
                    const float dist = (50.f + 190.f * hh) * u * (1.f - (1.f - k) * (1.f - k));
                    const float sx = mx + std::cos(dir) * dist, sy = my + std::sin(dir) * dist + 60.f * u * k * k;
                    const Col sc = withA(glint(hh + 0.15f * k), 0.95f * std::pow(1.f - k, 1.3f));
                    sparkle(sx, sy, (5.f + 7.f * hh) * u * (1.f - 0.5f * k), age * 4.f, sc);
                }
            }
            p.setAdditive(false);
        }
        if (unl && uK > 0.f && uK < OPEN + 0.1f) { // a light gathering in the locked petal up to its opening
            const float q = std::clamp(uK / OPEN, 0.f, 1.f);
            p.setAdditive(true);
            p.glow(cx + std::cos(a) * 215 * u, cy + std::sin(a) * 215 * u, (90 + 40 * q) * u, hex(0xfff0c8, 0.28f * q * q));
            p.setAdditive(false);
        }
        if (unl && uK >= OPEN && uK < OPEN + 2.5f) {
            // the petal open: a swell of its hue as it fills, then copies of its contour, tinted, spreading out a little
            p.setAdditive(true);
            const float sw = std::exp(-std::pow((uK - OPEN - 0.55f) / 0.4f, 2.f));
            p.glow(cx + std::cos(a) * 215 * u, cy + std::sin(a) * 215 * u, (120 + 60 * sw) * u, withA(c, 0.5f * sw));
            const float rm = lerpf(pr0, pr1, 0.45f);
            float px[4] = {cx + std::cos(a) * pr0, cx + std::cos(a - pha) * rm, cx + std::cos(a) * pr1, cx + std::cos(a + pha) * rm};
            float py[4] = {cy + std::sin(a) * pr0, cy + std::sin(a - pha) * rm, cy + std::sin(a) * pr1, cy + std::sin(a + pha) * rm};
            const float mx = (px[0] + px[1] + px[2] + px[3]) * 0.25f, my = (py[0] + py[1] + py[2] + py[3]) * 0.25f;
            for (int w = 0; w < 2; w++) {
                const float age = uK - OPEN - 0.6f - 0.2f * w, life = 1.2f;
                if (age <= 0.f || age >= life) continue;
                const float k = age / life, sc = 1.f + 2.6f * (1.f - (1.f - k) * (1.f - k));
                const Col wc = withA(mixc(c, hex(0xffffff), 0.55f), 0.8f * std::pow(1.f - k, 1.6f) * (1.f - 0.3f * w));
                for (int e = 0; e < 4; e++) {
                    const int g = (e + 1) % 4;
                    p.line(mx + (px[e] - mx) * sc, my + (py[e] - my) * sc, mx + (px[g] - mx) * sc, my + (py[g] - my) * sc,
                           (2.5f + 2.f * k) * u, wc, (1.5f + 4.f * k) * u);
                }
            }
            p.setAdditive(false);
        }
        if (cl && ck > 0.99f) { // a shine sweeping slowly across a cleared shard
            const float k = std::fmod(t * 0.18f + s * 0.29f, 1.f), r = lerpf(150.f, 255.f, k) * u, hw = 0.16f * wk * (1.f - std::fabs(k - 0.45f));
            p.setAdditive(true);
            p.line(cx + std::cos(a - hw) * r, cy + std::sin(a - hw) * r, cx + std::cos(a + hw) * r, cy + std::sin(a + hw) * r, 5 * u, hex(0xffffff, 0.35f * std::sin(k * PI)), 6 * u);
            p.setAdditive(false);
        }
        // the songs: small dots beyond a closed petal; the opened petal fans its facets out (centred on the petal)
        const int ns = nSongs(s);
        const float mid = (ns - 1) * 0.5f;
        for (int k = 0; k < ns; k++) {
            const bool b = o && beaten(s, k), lk = !openLevel(s, k);
            // (a solved song in its colour; any other, locked or not, grey and faint)
            const Col sc = b ? songCol(s, k) : hex(0x8a8c96);
            if (op < 0.98f) {
                const float da = 0.07f * wk * (k - mid), r = (268 + 44 * f) * u;
                p.circle(cx + std::cos(a + da) * r, cy + std::sin(a + da) * r, 4.2f * u, withA(sc, (1.f - op) * (b ? 1.f : 0.35f)));
                const float lt = uK - OPEN - 0.75f - 0.12f * k; // a stage opening: its songs light up, one after the other
                if (lt > 0.f && lt < 0.7f) {
                    const float la = std::sin(lt / 0.7f * PI) * (1.f - op);
                    p.setAdditive(true);
                    p.glow(cx + std::cos(a + da) * r, cy + std::sin(a + da) * r, 22 * u, withA(songCol(s, k), 0.8f * la));
                    p.circle(cx + std::cos(a + da) * r, cy + std::sin(a + da) * r, 4.2f * u, withA(mixc(songCol(s, k), hex(0xffffff), 0.5f), la));
                    p.setAdditive(false);
                }
            }
            if (op > 0.02f) {
                const float da = fanStep(ns) * (k - mid) * op;
                const float r0 = (300 + 18 * op) * u, r1 = r0 + 74 * u * op;
                kite(cx, cy, a + da, r0, r1, 0.055f * op, b ? sc : mixc(sc, hex(0x101018), 0.55f), (b ? 0.95f : 0.6f) * op, true, hex(0x08080c, 0.9f * op));
                if (lk) p.lock(cx + std::cos(a + da) * (r0 + r1) * 0.5f, cy + std::sin(a + da) * (r0 + r1) * 0.5f, 11 * u, hex(0xd0d0d8, 0.8f * op));
                if (b) {
                    const float r = (r0 + r1) * 0.5f;
                    p.setAdditive(true);
                    p.glow(cx + std::cos(a + da) * r, cy + std::sin(a + da) * r, 24 * u * op, withA(sc, 0.5f * op));
                    p.setAdditive(false);
                }
            }
        }
        // the stage's number, large, on a dark disc ringed in its hue
        {
            // (at the petal's widest, wherever its size stands)
            const float r = lerpf((140 - 5 * f + 10 * op) * u, (246 + 52 * f + 12 * op) * u, 0.45f), nx = cx + std::cos(a) * r, ny = cy + std::sin(a) * r;
            const float rad = (19 + 12 * f) * u;
            const bool next = s == nextStage;
            if (next) {
                p.setAdditive(true);
                p.glow(nx, ny, rad * 2.6f, withA(c, 0.35f + 0.25f * std::sin(t * 1.8f)));
                p.setAdditive(false);
            }
            p.circle(nx, ny, rad + 6 * u, hex(0x000000, 0.35f), 10 * u);
            // cleared: a gold disc (a just cleared one turns gold as the light reaches it); perfect: a domed gold coin
            const float dk = ck;
            p.circle(nx, ny, rad, mixc(hex(0x0a0a10, 0.82f), hex(GOLD, 0.95f), dk));
            const Col ringOpen = o ? withA(mixc(c, hex(0xffffff), 0.25f), 0.95f) : hex(0x8a8c96, 0.7f);
            p.ring(nx, ny, rad, (1.6f + 1.4f * f) * u, mixc(ringOpen, hex(GOLD_RING, 0.95f), dk));
            if (pk > 0.f) { // a perfect one's number on a domed gold coin, a raised rim
                p.circle(nx, ny, rad + 2.5f * u, hex(0x6e4610, 0.9f * pk));
                p.circle(nx, ny, rad, hex(0xf2c457, pk));
                p.circle(nx - rad * 0.12f, ny - rad * 0.14f, rad * 0.8f, hex(0xffe9a8, 0.45f * pk), rad * 0.5f); // the dome's light
                p.circle(nx + rad * 0.1f, ny + rad * 0.12f, rad * 0.86f, hex(0xa86e1c, 0.25f * pk), rad * 0.5f);   // its shade
                p.ring(nx, ny, rad * 0.8f, 1.2f * u, hex(0x8a5a14, 0.75f * pk));
                p.ring(nx, ny, rad * 0.8f + 1.2f * u, 0.9f * u, hex(0xfff2c0, 0.6f * pk));
                p.ring(nx, ny, rad - 0.6f * u, 1.1f * u, hex(0xfff2c0, 0.85f * pk));
            }
            const float ts = (22 + 17 * f) * u;
            const Col numOpen = o ? hex(0xffffff, 0.85f + 0.15f * f) : hex(0xa0a2ac, 0.75f);
            p.text(F::JOSEFIN, std::to_string(s + 1), nx, ny + ts * 0.36f, ts, mixc(mixc(numOpen, hex(GOLD_INK), dk), hex(0x2a1804), pk), 0, 0.02f);
            if (unl && uK >= OPEN) { // the disc flashes as the lock opens, a ring of light leaving it
                const float k = (uK - OPEN) / 0.6f, fl = std::exp(-std::pow((uK - OPEN - 0.04f) / 0.16f, 2.f));
                p.setAdditive(true);
                p.glow(nx, ny, rad * 3.2f, hex(0xffffff, 0.4f * fl));
                p.circle(nx, ny, rad, hex(0xffffff, 0.25f * fl));
                if (k < 1.f) p.ring(nx, ny, rad * (1.f + 1.6f * (1.f - (1.f - k) * (1.f - k))), 2.5f * u, hex(0xfff0c8, 0.8f * (1.f - k)), 2 * u);
                p.setAdditive(false);
            }
            if (unl && uK < OPEN + 0.75f) {
                // the padlock: it grows, shakes faster and faster, springs open (a burst of gold) and flies off
                const float g = sstep((uK + 0.2f) / 0.5f), ls = 13 * u * (1.f + 1.3f * g);
                float lx = nx + rad * 0.95f + 6 * u * g, ly = ny - rad * 0.95f - 10 * u * g, rot = 0.f;
                if (uK > 0.3f && uK < OPEN) {
                    const float tau = uK - 0.3f, q = tau / (OPEN - 0.3f), w = std::sin(TAU * (5.f * tau + 7.f * tau * tau));
                    rot = 0.42f * q * w;
                    lx += 2.5f * u * q * w;
                }
                // (it opens, stays open a moment, then flies off out of the wheel, falling, turning)
                const float ok = std::clamp((uK - OPEN + 0.04f) / 0.12f, 0.f, 1.f), ft = std::max(0.f, uK - OPEN - 0.22f);
                lx += std::cos(a) * 260 * u * ft;
                ly += std::sin(a) * 260 * u * ft - 320 * u * ft + 800 * u * ft * ft;
                rot += 3.f * ft;
                const float la = 1.f - sstep(ft / 0.55f);
                if (la > 0.f) {
                    p.setAdditive(true);
                    p.glow(lx, ly, ls * 1.6f, hex(0xffd27a, (0.25f * g + 0.4f * ok) * la));
                    p.setAdditive(false);
                    padlock(lx, ly, ls * (1.f + 0.3f * sstep(ft / 0.6f)), rot, ok, withA(mixc(hex(0xd0d0d8), hex(0xffe2a0), ok), (0.8f + 0.2f * g) * la));
                }
                const float bt = (uK - OPEN) / 0.45f; // the burst, where it opened
                if (bt > 0.f && bt < 1.f) {
                    const float bx = nx + rad * 0.95f + 4 * u, by = ny - rad * 0.95f - 6 * u;
                    p.setAdditive(true);
                    for (int i = 0; i < 9; i++) {
                        const float d = i * TAU / 9 + 0.3f, r0 = (10 + 34 * bt) * u, r1 = r0 + 12 * u * (1.f - bt);
                        p.line(bx + std::cos(d) * r0, by + std::sin(d) * r0, bx + std::cos(d) * r1, by + std::sin(d) * r1, 2.2f * u, hex(0xffd27a, 0.9f * (1.f - bt)), 1.5f * u);
                    }
                    p.setAdditive(false);
                }
            } else if (!o) p.lock(nx + rad * 0.95f, ny - rad * 0.95f, 13 * u, hex(0xd0d0d8, 0.8f));
        }
    }
    // the focused song, when a petal is open
    if (m.aRow_ > 0.5f && ao > 0.5f) {
        const float a = ang(m.aStage_) + fanStep(nSongs(fs)) * (m.aSong_ - (nSongs(fs) - 1) * 0.5f) * ao;
        const float r = (318 + 37) * u;
        const float fx = cx + std::cos(a) * r, fy = cy + std::sin(a) * r;
        const float pulse = 0.8f + 0.2f * std::sin(t * 2.2f);
        p.setAdditive(true);
        p.glow(fx, fy, 52 * u, hex(0xffffff, 0.3f * pulse * ao));
        p.setAdditive(false);
        p.ring(fx, fy, 34 * u, 2.2f * u, hex(0xffffff, 0.9f * pulse * ao));
    }
    // the medallion: a polished dark disc, softly tinted by the focused stage
    medallion(cx, cy, 124 * u, open(fs) ? songCol(fs, m.petal_ ? m.song_ : 0) : hex(0x5a5c66), 1.f);
    p.text(F::JOSEFIN_LIGHT, std::to_string(fs + 1), cx, cy + 30 * u, 84 * u, hex(0xffffff, 0.9f), 0, 0.02f);
    // the focused stage, on the right
    if (m.portrait_) pAt(2);
    {
        const float x = X(1240), T = m.portrait_ ? 1.2f : 1.f; // (T: portrait's larger lettering)
        const bool o = open(fs);
        const int ns = nSongs(fs);
        const float rowH = ns > 0 ? std::min(70.f, 350.f / ns) : 70.f;
        p.glass(X(1198), Y(160), 614 * u, (350 + std::max(0, ns - 1) * rowH + 20 + 32 - 160) * u, 26 * u, u, 0.f, 0.42f);
        p.text(F::JOSEFIN_LIGHT, "ZONE " + std::to_string(fs + 1), x, Y(250), 64 * u, hex(0xffffff), -1, 0.15f);
        // (a stage being celebrated says CLEARED or PERFECT CLEAR only once its petal turns; one being unlocked says
        // LOCKED until its lock breaks: open() already waits for it; the new word comes in with a pop and a glow)
        const bool cl = shownCleared(fs), pf = shownPerfect(fs);
        float since = 99.f; // the time since the word changed
        if (m.celebrate_ == fs && cleared(fs)) since = m.celebrateT_ - TURN;
        else if (m.unlock_ == fs && m.unlockDiff_ == m.diff_) since = m.unlockT_ - Menu::UNLOCK_OPEN;
        const char* st = !o ? "LOCKED" : pf ? "PERFECT CLEAR" : cl ? "CLEARED" : "OPEN";
        const Col stc = !o ? hex(0xb0b0b8) : pf ? hex(0xffd27a) : cl ? hex(0x86e8a8) : hex(0xffffff, 0.9f);
        const float pop = since >= 0.f && since < 0.7f ? std::exp(-since * 6.f) : 0.f;
        if (pop > 0.01f) {
            p.setAdditive(true);
            p.glow(x + p.width(F::JOSEFIN, st, 18 * T * u, 0.4f) * 0.5f, Y(286), (60 + 40 * pop) * u, withA(stc, 0.55f * pop));
            p.setAdditive(false);
        }
        p.text(F::JOSEFIN, st, x, Y(292), 18 * T * u * (1.f + (pf ? 0.12f : 0.35f) * pop), mixc(stc, hex(0xffffff), 0.6f * pop), -1, 0.4f); // (the long word grows less: clear of BEST)
        // the scores and lines in two right-aligned columns (lines dimmer): the stage's on the header line
        const float colS = x + 430 * u, colL = x + 528 * u;
        if (o && cl) {
            p.text(F::JOSEFIN, "BEST " + std::to_string(m.progress_->stageBest(fs, m.diff_)), colS, Y(292), 18 * T * u, hex(0xffd27a), 1, 0.3f);
            p.text(F::JOSEFIN, linesStr(m.progress_->stageLines(fs, m.diff_)) + " L", colL, Y(292), 18 * T * u, hex(0xffd27a, 0.7f), 1, 0.3f);
        }
        // the list of songs, spread over the room five rows took
        for (int k = 0; k < ns; k++) {
            const float y = Y(350 + k * rowH);
            const float g = m.aRow_ > 0.5f ? sstep(near1(m.aSong_, k)) * ao : 0.f;
            // a darker pane of glass under each row, lit when focused
            p.glass(x - 16 * u, y - 36 * u, 560 * u, 56 * u, 12 * u, u, g, 0.62f);
            p.rrect(x - 16 * u, y - 36 * u, 560 * u, 56 * u, 12 * u, hex(0xa8d0ff, 0.08f * g));
            const bool lo = openLevel(fs, k);
            const float lt = lit(fs, k); // (just opened: its row lit up a moment)
            if (lt > 0.f) p.rrect(x - 16 * u, y - 36 * u, 560 * u, 56 * u, 12 * u, hex(0xffe2a0, 0.35f * lt));
            const Col sc = lo ? mixc(songCol(fs, k), hex(0xffffff), 0.6f * lt) : hex(0x5a5c66);
            p.rrect(x, y - 24 * u, 32 * u, 32 * u, 4 * u, sc);
            if (!lo) p.lock(x + 16 * u, y - 8 * u, 11 * u, hex(0xd0d0d8, 0.8f));
            if (o && beaten(fs, k)) p.check(x + 16 * u, y - 8 * u, 18 * u, 3 * u, hex(0xffffff));
            int vi = 0;
            const int idx = universes::parse(spec(fs, k), &vi);
            std::string name = idx >= 0 ? universes::entry(idx).name : spec(fs, k);
            p.text(F::JOSEFIN, std::to_string(m.camp_->levelAt(fs, k) + 1), x + 76 * u, y, 18 * T * u, hex(0xffffff, 0.5f + 0.2f * g), 1, 0.1f); // the level's number
            p.text(F::JOSEFIN, name, x + 92 * u, y, 20 * T * u, hex(0xffffff, lo ? 0.85f + 0.15f * g : 0.45f), -1, 0.25f);
            if (o && beaten(fs, k)) {
                p.text(F::JOSEFIN, text::thousands(m.progress_->best(fs, k, m.diff_)), colS, y, 18 * T * u, hex(0xffd27a), 1, 0.15f);
                p.text(F::JOSEFIN, linesStr(m.progress_->lines(fs, k, m.diff_)) + " L", colL, y, 18 * T * u, hex(0xffd27a, 0.7f), 1, 0.15f);
            }
        }
        std::string prompt;
        if (!o) prompt = "LOCKED";
        else if (!m.petal_ && !m.portrait_) prompt = "SPACE  LEVELS"; // the one key Enter doesn't explain: the petal's levels (not in portrait: room for the wheel)
        if (!prompt.empty()) // (on a soft shade, as the tabs)
            p.rrect(x - 30 * u, Y(690), p.width(F::JOSEFIN, prompt, 17 * T * u, 0.35f) + 60 * u, 44 * u, 22 * u, hex(0x02040c, 0.22f), 40 * u);
        p.text(F::JOSEFIN, prompt, x, Y(720), 17 * T * u, hex(0xffffff, 0.85f), -1, 0.35f);
    }
    if (m.portrait_) pAt(0);
    else { m.sx_ = keepSx; m.sy_ = keepSy; }
    tabs(F::JOSEFIN, hex(0xffffff), hex(0xffffff), 0.35f);
    if (m.portrait_) pAt(3);
    info(F::JOSEFIN_LIGHT, F::JOSEFIN, hex(0xffffff), hex(0xe0e0f0, 0.65f), hex(0xffffff), 1);
}

void Worlds::kalTitle() {
    std::string cur, next;
    float mix;
    tourAt(11.f, cur, next, mix);
    if (m.portrait_) { pLayout({{600, 190, 720, 800, 1.5f}}, 0); pAt(0); } // (the logo and the entries, larger)
    kalBackground(mix > 0.5f ? next : cur);
    // the opening (Menu::startIntro), out of the black: the planet, its gold ring sweeping round, the name, the pieces
    // taking their orbits one by one, then the world and the menu
    const float k = m.introT_ < 0.f ? 99.f : m.introT_;
    const float worldA = sstep((k - 2.8f) / 2.2f), menuA = sstep((k - 4.8f) / 0.9f);
    if (worldA < 1.f) p.rrect(-10.f, -10.f, m.fw_ + 20.f, m.fh_ + 20.f, 0.f, hex(0x000000, 1.f - worldA));
    p.frostSource();
    const float dy = TITLE_CY - 330.f;
    const float cx = X(960), cy = Y(TITLE_CY);
    m.drawOrbitLogo(cx, cy, k, 1.f);
    if (menuA <= 0.f) return;
    p.setFade(menuA);
    // (fewer entries, the web build's one: a shorter panel, round the same middle)
    const float less = (3 - Menu::TITLE_ITEMS) * 62.f;
    p.glass(cx - 260 * u, Y(680 + dy + less * 0.5f), 520 * u, (210 - less) * u, 24 * u, u, 0.f, 0.5f);
    p.setFade(1.f);
    menuItems(F::JOSEFIN, 740 + dy + less * 0.5f, 62, 30, hex(0xffffff), hex(0xffffff), 0.35f, menuA);
}

// The options' pages: a title, a glass panel of short rows, an underline under the focused one (eased); the
// kaleidoscope behind tours as the title's. What a choice asks or tells (are you sure? the control a remap wants, a
// "done") takes the rows' place in the panel, in their lettering.
void Worlds::optionPanel(const char* title, int n) {
    std::string cur, next;
    float mix;
    tourAt(11.f, cur, next, mix);
    if (m.portrait_) { pLayout({{560, 90, 800, 820, 1.3f}}, 0); pAt(0); } // (the panels across the column)
    kalBackground(mix > 0.5f ? next : cur);
    p.frostSource();
    p.glass(X(660), Y(90), 600 * u, 130 * u, 24 * u, u, 0.f, 0.45f);
    p.text(F::JOSEFIN_LIGHT, title, X(960), Y(178), 72 * u, hex(0xffffff), 0, 0.22f);
    const float h = std::max(n, 3) * OPT_STEP + 70;
    // centred in the screen's height below the title's panel (which ends at 220)
    optMid = 220.f + (1080.f - 220.f) * 0.5f;
    p.glass(X(560), Y(optMid - h * 0.5f), 800 * u, h * u, 24 * u, u, 0.f, 0.5f);
}

// lines of text centred in the panel, a row's step apart (alpha each)
void Worlds::optionLines(const std::vector<std::pair<std::string, float>>& lines, float size) {
    const float y0 = optMid - (lines.size() - 1) * OPT_STEP * 0.5f + 10;
    for (size_t i = 0; i < lines.size(); i++)
        p.text(F::JOSEFIN, lines[i].first, X(960), Y(y0 + i * OPT_STEP), (i == 0 ? size : size * 0.8f) * u,
               hex(0xffffff, lines[i].second), 0, 0.35f);
}

void Worlds::optionRows(int n, const char* const* label, float focus) {
    const float size = 30, track = 0.35f, y0 = optMid - (n - 1) * OPT_STEP * 0.5f + 10;
    for (int i = 0; i < n; i++)
        p.text(F::JOSEFIN, label[i], X(960), Y(y0 + i * OPT_STEP), size * u, hex(0xffffff, 0.45f + 0.55f * near1(focus, i)), 0, track);
    float inkL = 0, inkR = 0;
    for (int i = 0; i < n; i++) {
        float l, r;
        p.inkExtent(F::JOSEFIN, label[i], size * u, track, l, r);
        const float start = X(960) - p.width(F::JOSEFIN, label[i], size * u, track) * 0.5f;
        inkL += near1(focus, i) * (start + l);
        inkR += near1(focus, i) * (start + r);
    }
    const float ys = Y(y0 + focus * OPT_STEP) + 14 * u;
    p.line(inkL, ys, inkR, ys, 1.6f * u, hex(0xffffff, 0.9f));
}

// "done": the panel tells it for a moment (a key goes back to the rows)
bool Worlds::optionNote() {
    if (m.noteT_ <= 0.f) return false;
    const float a = std::min(1.f, m.noteT_ / 0.3f) * std::min(1.f, (Menu::NOTE_TIME - m.noteT_) / 0.2f + 0.2f);
    optionLines({{m.note_, a}}, 30);
    return true;
}

// The options: the gamepad's page, the menu's music and theme.
void Worlds::kalOptions() {
    optionPanel("OPTIONS", Menu::OPTION_ITEMS);
    if (optionNote()) return;
    const char* LABEL[Menu::OPTION_ITEMS] = {"GAMEPAD", "GRAPHICS", m.music_ ? "MENU MUSIC: ON" : "MENU MUSIC: OFF",
                                             m.theme_ ? "MENU THEME: KALEIDOSCOPE" : "MENU THEME: SPACE"};
    optionRows(Menu::OPTION_ITEMS, LABEL, m.aOpt_);
}

// The save slots: three glass cards side by side (the focused one lit, the one in use with a gold rim), each with what
// its main voyage holds: a rosette (a kite per stage, the cleared ones lit), its songs beaten in %, its stages cleared,
// UNLOCKED once UNLOCK ALL was used on it, its best scores summed and when it was last played. Under the focused card
// (gliding along with the focus), a smaller glass box of what to do with it (use it, unlock every stage, erase it),
// which also asks "are you sure?" and tells what was done.
void Worlds::kalSlots() {
    std::string cur, next;
    float mix;
    tourAt(11.f, cur, next, mix);
    kalBackground(mix > 0.5f ? next : cur);
    p.frostSource();
    constexpr float CW = 540, CH = 370, GAP = 36, TOP = 248;
    constexpr float INSET = 24, STEP = 62, SIZE = 26, TRACK = 0.3f;
    const int n = SaveSlots::COUNT;
    const float x0 = 960 - (n * CW + (n - 1) * GAP) / 2;
    // the chosen slot's choices: its card grows down to hold them, under a hairline (one card, not a box beside it)
    const float by0 = TOP + CH, bh = Menu::SLOT_ACTIONS * STEP + 30;
    // (the slot in use: its card holds its choices, wherever the focus is)
    const int psel = std::clamp(m.slots_ ? m.slots_->active() : 0, 0, n - 1);
    const float open = m.slots_ ? 1.f : 0.f;
    auto extOf = [&](int i) { return i == psel ? bh * sstep(open) : 0.f; }; // (the card's growth)
    // portrait: the title, then the three cards one under the other
    const bool pt = m.portrait_;
    auto cardBlock = [&](int i) { return PBlock{x0 + i * (CW + GAP), TOP, CW, CH + extOf(i), 1.7f}; };
    if (pt) {
        pLayout({{610, 90, 700, 130, 1.4f}, cardBlock(0), cardBlock(1), cardBlock(2)}, 22);
        pAt(0);
    }
    const char* title = "SAVE SLOTS";
    const float tw = std::max(600.f * u, p.width(F::JOSEFIN_LIGHT, title, 72 * u, 0.22f) + 120 * u);
    p.glass(X(960) - tw / 2, Y(90), tw, 130 * u, 24 * u, u, 0.f, 0.45f);
    p.text(F::JOSEFIN_LIGHT, title, X(960), Y(178), 72 * u, hex(0xffffff), 0, 0.22f);
    const int active = m.slots_ ? m.slots_->active() : 0;
    const Col gold = hex(0xe8c06a);
    // a line of text at `size`, smaller if it would be wider than `maxw`
    auto fit = [&](F f, const std::string& s, float x, float y, float size, float maxw, Col c, int align, float track) {
        const float wd = p.width(f, s, size, track);
        p.text(f, s, x, y, wd > maxw ? size * maxw / wd : size, c, align, track);
    };
    for (int i = 0; i < n; i++) {
        const SaveSlots::Summary sm = i < (int)m.slotSum_.size() ? m.slotSum_[i] : SaveSlots::Summary{};
        const bool sel = i == m.slotSel_, inUse = i == active;
        const float g = sel ? 1.f : 0.f;
        if (pt) pAt(1 + i);
        const float w = CW * u, h = (CH + extOf(i)) * u, hc = CH * u; // (h: with its choices; hc: the card's own)
        const float x = X(x0 + i * (CW + GAP)), y = Y(TOP);
        if (sel) {
            p.setAdditive(true);
            p.rrect(x - 6 * u, y - 6 * u, w + 12 * u, h + 12 * u, 26 * u, withA(inUse ? hex(0xffc860) : hex(0xffffff), 0.32f), 30 * u);
            p.setAdditive(false);
        }
        p.glass(x, y, w, h, 20 * u, u, sel ? 0.35f : 0.f, 0.45f);
        p.rrectLine(x, y, w, h, 20 * u, (inUse ? 2.6f : 1.4f) * u + 1.2f * g * u,
                    sel ? hex(0xffffff, 0.95f) : inUse ? withA(gold, 0.6f) : hex(0xffffff, 0.25f));
        p.setFade(sel ? 1.f : 0.7f); // the dull cards' contents dimmer
        p.text(F::JOSEFIN, "SLOT " + std::to_string(i + 1), x + 34 * u, y + 64 * u, 32 * u, hex(0xffffff), -1, 0.35f);
        if (inUse) p.text(F::JOSEFIN, "IN USE", x + w - 34 * u, y + 62 * u, 22 * u, sel ? hex(0xffffff) : gold, 1, 0.3f);
        if (sm.empty) {
            p.text(F::JOSEFIN_LIGHT, "EMPTY", x + w / 2, y + 222 * u, 72 * u, hex(0xffffff, 0.6f + 0.3f * g), 0, 0.12f);
            p.text(F::JOSEFIN, "A NEW VOYAGE", x + w / 2, y + 276 * u, 24 * u, hex(0xffffff, 0.55f + 0.35f * g), 0, 0.25f);
            p.setFade(1.f);
            continue;
        }
        // the rosette: a kite per stage in the stages' hues, the cleared ones lit
        const float mx = x + 122 * u, my = y + 196 * u, mr = 86 * u;
        const int st = std::max(1, sm.stages);
        for (int k = 0; k < st; k++) {
            unsigned char sc[3];
            m.stageColor(k, sc);
            const Col c = rgb8(sc);
            const Col lit = sel ? mixc(c, hex(0xffffff), 0.12f) : mixc(c, hex(0x6a6c78), 0.55f);
            kite(mx, my, k * TAU / st, mr * 0.22f, mr, std::min(0.42f, 2.8f / st), k < sm.cleared ? lit : mixc(lit, hex(0x14141c), 0.8f),
                 sel ? 1.f : 0.92f, true, hex(0x08080c, 0.9f));
        }
        p.circle(mx, my, mr * 0.22f, hex(0x0a0a12));
        p.ring(mx, my, mr * 0.22f, 1.5f * u, sm.cleared >= st ? gold : hex(0xffffff, 0.6f));
        // beside it: how far it went, its stages cleared, UNLOCKED
        const float tx = mx + mr + 30 * u, tmax = x + w - 30 * u - tx;
        const int pc = sm.percent();
        p.text(F::JOSEFIN_LIGHT, std::to_string(pc) + "%", tx, y + 176 * u, 76 * u, pc > 0 ? hex(0xffd27a, 0.95f) : hex(0xffffff, 0.7f), -1, 0.02f);
        char b[96];
        std::snprintf(b, sizeof(b), "%d / %d ZONES", sm.cleared, sm.stages);
        fit(F::JOSEFIN, b, tx, y + 216 * u, 24 * u, tmax, hex(0xffffff, 0.95f), -1, 0.15f);
        if (sm.unlocked) { // UNLOCK ALL used on it: a gold tag, an open padlock in it
            const float th = 38 * u, ts = 20 * u, tagw = p.width(F::JOSEFIN, "UNLOCKED", ts, 0.25f) + 66 * u;
            const float gx = tx, gy = y + 236 * u;
            p.rrect(gx, gy, tagw, th, th / 2, withA(gold, 0.16f));
            p.rrectLine(gx, gy, tagw, th, th / 2, 1.4f * u, withA(gold, 0.85f));
            padlock(gx + 24 * u, gy + th * 0.5f + 1 * u, 15 * u, 0.f, 1.f, gold);
            p.text(F::JOSEFIN, "UNLOCKED", gx + 44 * u, gy + th * 0.5f + 7 * u, ts, hex(0xffe0a0), -1, 0.25f);
        }
        // along the bottom: its scores, when it was last played
        const float by = y + hc - 30 * u, half = w / 2 - 44 * u;
        fit(F::JOSEFIN, text::thousands((int)std::min<int64_t>(sm.score, 2000000000)) + " POINTS", x + 34 * u, by, 22 * u, half,
            hex(0xffffff, 0.9f), -1, 0.15f);
        if (sm.played > 0) {
            static const char* MON[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
            const std::time_t tt = (std::time_t)sm.played;
            if (const std::tm* lt = std::localtime(&tt)) {
                std::snprintf(b, sizeof(b), "%d %s %d", lt->tm_mday, MON[lt->tm_mon % 12], lt->tm_year + 1900);
                fit(F::JOSEFIN, b, x + w - 34 * u, by, 22 * u, half, hex(0xffffff, 0.7f), 1, 0.15f);
            }
        }
        p.setFade(1.f);
    }
    // what to do with the focused slot: a box under its card, gliding along with the focus
    // the choices, once a slot is chosen (OK on it), in the lower part its card grew, under a hairline
    if (open < 0.02f) return;
    if (pt) pAt(1 + psel);
    p.setFade(sstep(open));
    struct FadeBack { Painter& pp; ~FadeBack() { pp.setFade(1.f); } } fadeBack{p}; // (whichever way it returns)
    const float bx = X(x0 + psel * (CW + GAP) + INSET), bw = (CW - 2 * INSET) * u;
    const float cx = bx + bw / 2, mid = by0 + bh / 2;
    { // (the card's lower part a shade darker: its extension, square under the card, round at its foot)
        const float kx = X(x0 + psel * (CW + GAP)), kw = CW * u;
        p.rrectBelow(kx + 1.5f * u, Y(TOP), kw - 3 * u, (CH + extOf(psel)) * u - 1.5f * u, 19 * u, Y(by0), hex(0x02040c, 0.32f * sstep(open)));
    }
    p.line(bx, Y(by0), bx + bw, Y(by0), 1.2f * u, hex(0xffffff, 0.3f));
    const float maxw = bw - 40 * u;
    if (m.noteT_ > 0.f) { // a choice's "done", for a moment
        const float a = std::min(1.f, m.noteT_ / 0.3f) * std::min(1.f, (Menu::NOTE_TIME - m.noteT_) / 0.2f + 0.2f);
        fit(F::JOSEFIN, m.note_, cx, Y(mid + 10), SIZE * u, maxw, hex(0xffffff, a), 0, TRACK);
        return;
    }
    const std::string name = "SLOT " + std::to_string(psel + 1);
    const bool here = m.slotSel_ == psel; // (the focus on it: its choices lit; elsewhere they wait, dim)
    if (m.slotConfirm_) { // are you sure? YES / NO, the answer underlined (YES on the left)
        fit(F::JOSEFIN, m.slotRow_ == 0 ? "UNLOCK ALL OF " + name + "?" : "ERASE " + name + "?", cx, Y(mid - STEP * 0.5f + 10), SIZE * u,
            maxw, hex(0xffffff), 0, TRACK);
        const char* ANS[2] = {"NO", "YES"};
        const float ax[2] = {cx + 90 * u, cx - 90 * u}, y = Y(mid + STEP * 0.5f + 10);
        float l[2], r[2], s0[2];
        for (int i = 0; i < 2; i++) {
            p.text(F::JOSEFIN, ANS[i], ax[i], y, SIZE * u, hex(0xffffff, 0.45f + 0.55f * near1(m.aYes_, i)), 0, TRACK);
            p.inkExtent(F::JOSEFIN, ANS[i], SIZE * u, TRACK, l[i], r[i]);
            s0[i] = ax[i] - p.width(F::JOSEFIN, ANS[i], SIZE * u, TRACK) * 0.5f;
        }
        const float k = std::clamp(m.aYes_, 0.f, 1.f);
        p.line(s0[0] + l[0] + (s0[1] + l[1] - s0[0] - l[0]) * k, y + 13 * u, s0[0] + r[0] + (s0[1] + r[1] - s0[0] - r[0]) * k, y + 13 * u,
               1.6f * u, hex(0xffffff, 0.9f));
        return;
    }
    // SELECTED in gold (said, not a choice), then the two choices, the focused one underlined
    const float y0 = mid - (Menu::SLOT_ACTIONS - 1) * STEP * 0.5f + 10;
    p.text(F::JOSEFIN, "SELECTED", cx, Y(y0), SIZE * u, hex(0xe8c06a), 0, TRACK);
    const std::string label[2] = {"UNLOCK ALL LEVELS", "ERASE " + name};
    float inkL = 0, inkR = 0;
    for (int i = 0; i < 2; i++) {
        p.text(F::JOSEFIN, label[i], cx, Y(y0 + (i + 1) * STEP), SIZE * u, hex(0xffffff, here ? 0.45f + 0.55f * near1(m.aSlotRow_, i) : 0.4f), 0, TRACK);
        float l, r;
        p.inkExtent(F::JOSEFIN, label[i], SIZE * u, TRACK, l, r);
        const float start = cx - p.width(F::JOSEFIN, label[i], SIZE * u, TRACK) * 0.5f;
        inkL += near1(m.aSlotRow_, i) * (start + l);
        inkR += near1(m.aSlotRow_, i) * (start + r);
    }
    if (here) p.line(inkL, Y(y0 + (m.aSlotRow_ + 1) * STEP) + 13 * u, inkR, Y(y0 + (m.aSlotRow_ + 1) * STEP) + 13 * u, 1.6f * u, hex(0xffffff, 0.9f));
}

// The graphics: each setting AUTO (what it picks on this GPU in brackets) or forced; left / right change it. The GPU's
// choice is asked for at the game's next start (the browser, the system pick it once).
void Worlds::kalGraphics() {
    optionPanel("GRAPHICS", Menu::GFX_ITEMS);
    const gfx::Settings& g = m.gfx_;
    const bool igpu = gfx::integrated();
    static const char* AA[] = {"AUTO", "MSAA 4X", "MSAA 2X", "FXAA", "OFF"};
    static const char* LEVEL[] = {"AUTO", "HIGH", "LOW"};
    static const char* RES[] = {"AUTO", "100%", "75%", "50%"};
    static const char* GPU[] = {"AUTO", "PERFORMANCE", "POWER SAVING"};
    auto withAuto = [](const char* v, bool isAuto, const char* picked) {
        return std::string(v) + (isAuto ? std::string(" (") + picked + ")" : "");
    };
    const std::string row[Menu::GFX_ITEMS] = {
        "ANTI-ALIASING: " + withAuto(AA[g.aa], g.aa == 0, igpu ? "MSAA 2X" : "MSAA 4X"),
        "SHADOWS: " + withAuto(LEVEL[g.shadows], g.shadows == 0, igpu ? "LOW" : "HIGH"),
        "EFFECTS: " + withAuto(LEVEL[g.effects], g.effects == 0, igpu ? "LOW" : "HIGH"),
#ifdef REFALL_WEB
        "RESOLUTION: " + withAuto(RES[g.resolution], g.resolution == 0, "ADAPTIVE"),
#else
        "RESOLUTION: " + withAuto(RES[g.resolution], g.resolution == 0, "100%"),
#endif
        std::string("GPU: ") + GPU[g.gpu]};
    const char* label[Menu::GFX_ITEMS];
    for (int i = 0; i < Menu::GFX_ITEMS; i++) label[i] = row[i].c_str();
    optionRows(Menu::GFX_ITEMS, label, m.aGfx_);
}

// The gamepad: remapping it control by control, or its own mapping back; a remap asks for each control in the panel.
void Worlds::kalGamepad() {
    const Input* in = m.input_;
    optionPanel("GAMEPAD", Menu::PAD_ITEMS);
    if (optionNote()) return;
    if (in && in->remapping()) {
        const int st = in->remapStep();
        optionLines({{std::string("PRESS ") + Input::remapName(st), 1.f},
                     {std::string(Input::remapUse(st)) + "   " + std::to_string(st + 1) + " / " + std::to_string(Input::REMAP_COUNT), 0.55f},
                     {in->gamepadConnected() ? "SPACE SKIPS   ESC CANCELS" : "CONNECT A GAMEPAD   ESC CANCELS", 0.4f}}, 30);
        return;
    }
    const char* LABEL[Menu::PAD_ITEMS] = {"REMAP", "RESTORE MAPPING"};
    optionRows(Menu::PAD_ITEMS, LABEL, m.aPad_);
}

void Worlds::kalFree() {
    std::string cur, next;
    float mix;
    tourAt(11.f, cur, next, mix);
    // portrait: the title, the difficulties two by two (the last alone), the playlists and the starting level, one under the other
    // (the playlists' and the level's panels narrower: PW across, from PL)
    const bool pt = m.portrait_;
    constexpr float PW = 800, PL = 960 - PW / 2;
    if (pt) {
        pLayout({{560, 90, 800, 130, 1.3f}, {590, 225, 740, 1270, 1.1f}, {PL, 680, PW, 262, 1.3f}, {PL, 950, PW, 120, 1.3f}}, 28);
        pAt(0);
    }
    kalBackground(mix > 0.5f ? next : cur);
    p.frostSource();
    p.glass(X(560), Y(90), 800 * u, 130 * u, 24 * u, u, 0.f, 0.45f);
    p.text(F::JOSEFIN_LIGHT, "FREE PLAY", X(960), Y(178), 72 * u, hex(0xffffff), 0, 0.22f);
    const bool rows = m.playlists_ != nullptr;
    const float L = pt ? PL : 120, W = pt ? PW : 1680; // the lower panels' left and width
    const float onDiff = rows ? 1.f - std::min(1.f, m.aFreeRow_) : 1.f;
    // the difficulties' gems: teal, violet, rose, EXPERT an ember orange and MASTER a blood red
    static const uint32_t C[DIFF_COUNT] = {0x6fd8c0, 0x9c86ff, 0xff6f9c, 0xff8a3d, 0xe8283c};
    if (pt) pAt(1);
    for (int d = 0; d < DIFF_COUNT; d++) {
        const float f = sstep(near1(m.aFree_, d));
        // (portrait: two by two, the last one alone, centred)
        const bool alone = d == DIFF_COUNT - 1 && d % 2 == 0;
        const float x = pt ? X(960 + (alone ? 0.f : ((d % 2) - 0.5f) * 380.f)) : X(960 + (d - 0.5f * (DIFF_COUNT - 1)) * 340.f), y = Y(pt ? 405 + (d / 2) * 420.f : 405);
        const float R = (108 + 20 * f * onDiff) * u;
        // a setting round it: a bronze ring and a blue orbit, gold when chosen
        p.circle(x, y, R + 30 * u, hex(0x0a1020, 0.35f), 30 * u);
        p.ring(x, y, R + 12 * u, 2.2f * u, mixc(hex(0x7a5c44, 0.8f), hex(0xe8c06a, 0.95f), f));
        p.ring(x, y, R + 24 * u, 1.2f * u, hex(0x9cc8ff, 0.3f + 0.4f * f));
        if (f > 0.05f) {
            p.setAdditive(true);
            p.ring(x, y, R + 24 * u, 6 * u, hex(0x3a7cff, 0.18f * f), 10 * u);
            p.setAdditive(false);
        }
        for (int i = 0; i < 4; i++)
            kite(x, y, t * 0.05f * freePlayMultiplier(d) + i * TAU / 4, 0, R, 0.55f, hex(C[d]), 0.5f + 0.45f * f, true,
                 f > 0.5f && onDiff > 0.5f ? hex(0xffffff, 0.9f) : hex(0x08080c, 0.9f));
        const float bw = std::max(220 * u, p.width(F::JOSEFIN, difficultyName(d), 28 * u, 0.35f) + 44 * u); // (a long name: wider)
        p.glass(x - bw / 2, y + R + 40 * u, bw, 78 * u, 16 * u, u, f * onDiff, 0.5f);
        p.text(F::JOSEFIN, difficultyName(d), x, y + R + 76 * u, (24 + 4 * f) * u, hex(0xffffff, 0.5f + 0.5f * f), 0, 0.35f);
        char b[16];
        const float mul = freePlayMultiplier(d);
        std::snprintf(b, sizeof(b), std::fabs(mul * 10.f - std::round(mul * 10.f)) < 1e-3f ? "x%.1f" : "x%.2f", mul); // (x0.45)
        p.text(F::JOSEFIN, b, x, y + R + 104 * u, 18 * u, hex(0xffffff, 0.45f + 0.4f * f), 0, 0.1f);
    }
    if (rows) {
        // the playlists as glass cards: the built-in ones first (featured: larger, a gold rim), then the
        // player's, each with a hue and a small rosette of its own (seeded from its playlist ID), then "add one"
        const float onPl = near1(m.aFreeRow_, 1);
        if (pt) pAt(2);
        p.glass(X(L), Y(680), W * u, 262 * u, 24 * u, u, 0.4f * onPl, 0.55f);
        p.text(F::JOSEFIN, "PLAYLIST", X(L + 40), Y(714), 16 * u, hex(0xffffff, 0.55f + 0.45f * onPl), -1, 0.45f);
        if (m.editing_) {
            const float fx = X(L + 40), fy = Y(760), fw = (W - 80) * u, fh = 62 * u;
            p.rrect(fx, fy, fw, fh, 12 * u, hex(0xffffff, 0.08f));
            p.rrectLine(fx, fy, fw, fh, 12 * u, 2 * u, hex(0xffffff, 0.85f));
            std::string shown = m.editText_;
            const float ts = 24 * u;
            while (!shown.empty() && p.width(F::JOSEFIN, shown, ts) > fw - 60 * u) shown.erase(0, 1);
            if (shown.empty()) p.text(F::JOSEFIN, "Type or paste (Ctrl+V) a YouTube playlist link", fx + 24 * u, fy + 40 * u, ts, hex(0xffffff, 0.4f));
            const float tw = p.text(F::JOSEFIN, shown, fx + 24 * u, fy + 40 * u, ts, hex(0xffffff));
            if (std::fmod(t, 1.f) < 0.6f && !m.fetching())
                p.rrect(fx + 26 * u + tw, fy + 14 * u, 2.5f * u, 34 * u, 1 * u, hex(0xffffff, 0.9f));
        } else {
            const auto ch = m.plChoices();
            const int nc = (int)ch.size() + 1;
            const float addW = 122 * u + std::max(p.width(F::JOSEFIN, "ADD A", 17 * u, 0.3f), p.width(F::JOSEFIN, "PLAYLIST", 17 * u, 0.3f)) + 30 * u;
            // (the three built-in playlists featured: larger, a gold rim)
            auto cardW = [&](int i) { return i < 3 ? 400.f * u : i == nc - 1 ? addW : 320.f * u; };
            auto cardH = [&](int i) { return (i < 3 ? 176.f : 144.f) * u; };
            const float gap = 22 * u;
            float total = 0, selX = 0;
            for (int i = 0; i < nc; i++) { if (i == m.plSel_) selX = total + cardW(i) / 2; total += cardW(i) + gap; }
            total -= gap;
            const float avail = (W - 80) * u;
            float x = X(L + 40);
            if (total > avail) x = X(L + W / 2) - std::clamp(selX, avail / 2, total - avail / 2);
            auto hueCol = [](float h, float s, float v) {
                auto f = [&](float n) { const float k2 = std::fmod(n + h * 6.f, 6.f); return v - v * s * std::max(0.f, std::min({k2, 4.f - k2, 1.f})); };
                return Col{f(5), f(3), f(1), 1.f};
            };
            for (int i = 0; i < nc; i++) {
                const float w = cardW(i), h = cardH(i);
                const float g = sstep(near1(m.aPl_, i)) * onPl;
                const float y = Y(i < 3 ? 728 : 744) - 10 * u * g;
                if (x + w < X(L) || x > X(L + W)) { x += w + gap; continue; }
                // (portrait: a card past the panel's edge fades out, the panel showing one or two)
                if (pt) p.setFade(std::clamp(1.f - std::max(X(L + 10) - x, x + w - X(L + W - 10)) / (0.4f * w), 0.f, 1.f));
                const bool featured = i < 3 && i < nc - 1, add = i == nc - 1;
                // the identity: a hue and a seed from the playlist's ID
                uint32_t seed = 2166136261u;
                const std::string key = add ? std::string("+") : playlistIdOf(ch[i].url).empty() ? ch[i].url : playlistIdOf(ch[i].url);
                for (char c : key) seed = (seed ^ (unsigned char)c) * 16777619u;
                const Col hue = featured ? hex(0xe8c06a) : add ? hex(0x9aa0b8) : hueCol((seed % 360) / 360.f, 0.55f, 0.95f);
                if (g > 0.02f || featured) {
                    p.setAdditive(true);
                    p.rrect(x - 6 * u, y - 6 * u, w + 12 * u, h + 12 * u, 26 * u, withA(featured ? hex(0xffc860) : hex(0xffffff), (featured ? 0.10f : 0.f) + 0.16f * g), 26 * u);
                    p.setAdditive(false);
                }
                p.frost(x, y, w, h, 20 * u, mixc(hue, hex(0x0a0a12), 0.8f), 0.82f);
                p.rrect(x, y, w, h * 0.45f, 20 * u, hex(0xffffff, 0.035f));
                p.rrectLine(x, y, w, h, 20 * u, (featured ? 2.6f : 1.4f) * u + 1.2f * g * u,
                            g > 0.5f ? hex(0xffffff, 0.95f) : featured ? hex(0xe8c06a, 0.95f) : withA(hue, 0.55f));
                const float mx = x + (featured ? 90.f : 70.f) * u, my = y + h / 2, mr = (featured ? 62.f : 46.f) * u;
                if (add) {
                    p.ring(mx, my, 30 * u, 2 * u, hex(0xffffff, 0.5f + 0.4f * g));
                    p.line(mx - 13 * u, my, mx + 13 * u, my, 2.4f * u, hex(0xffffff, 0.7f + 0.3f * g));
                    p.line(mx, my - 13 * u, mx, my + 13 * u, 2.4f * u, hex(0xffffff, 0.7f + 0.3f * g));
                    p.text(F::JOSEFIN, "ADD A", x + 122 * u, my - 4 * u, 17 * u, hex(0xffffff, 0.6f + 0.4f * g), -1, 0.3f);
                    p.text(F::JOSEFIN, "PLAYLIST", x + 122 * u, my + 20 * u, 17 * u, hex(0xffffff, 0.6f + 0.4f * g), -1, 0.3f);
                    x += w + gap;
                    p.setFade(1.f);
                    continue;
                }
                // the motif: a small rosette of glass, turning slowly
                const int petals = featured ? 12 : 5 + (int)(seed >> 8) % 4;
                const float rot = t * (featured ? 0.06f : 0.04f + ((seed >> 4) % 5) * 0.01f) + (seed % 100) * 0.0628f;
                for (int k2 = 0; k2 < petals; k2++) {
                    Col pc;
                    if (featured) { unsigned char sc[3]; m.stageColor(k2, sc); pc = rgb8(sc); }
                    else pc = hueCol(std::fmod((seed % 360) / 360.f + (k2 % 2) * (0.08f + ((seed >> 12) % 7) * 0.03f), 1.f), 0.55f, 0.95f);
                    kite(mx, my, rot + k2 * TAU / petals, mr * 0.18f, mr, featured ? 0.24f : 0.42f, pc, 0.92f, true, hex(0x08080c, 0.9f));
                }
                p.circle(mx, my, mr * 0.2f, hex(0x0a0a12));
                p.ring(mx, my, mr * 0.2f, 1.5f * u, featured ? hex(0xe8c06a) : withA(hue, 0.9f));
                // the name and the count
                const float tx = mx + mr + 26 * u, tmax = x + w - tx - 18 * u;
                std::string title = asciiFold(featured ? ch[i].title : ch[i].title.empty() ? ch[i].url : ch[i].title);
                float ts = (featured ? 40.f : 23.f) * u;
                const F tf = featured ? F::JOSEFIN_LIGHT : F::JOSEFIN;
                // (a featured name smaller to fit, down to 55%, before it is cut)
                if (featured) {
                    const float ts0 = ts;
                    ts *= std::clamp(tmax / std::max(1.f, p.width(tf, title, ts, 0.04f)), 0.55f, 1.f);
                    while (ts > 0.55f * ts0 && p.width(tf, title, ts, 0.04f) > tmax) ts *= 0.97f; // (the spacing does not scale)
                }
                while (title.size() > 3 && p.width(tf, title, ts, 0.04f) > tmax) title.pop_back();
                float ty = my + ts * 0.25f;
                if (featured) {
                    p.text(F::JOSEFIN, "FEATURED", tx, y + 42 * u, 14 * u, hex(0xe8c06a), -1, 0.45f);
                    ty = my + 14 * u;
                }
                p.text(tf, title, tx, ty, ts, hex(0xffffff, 0.8f + 0.2f * g), -1, 0.04f);
                if (ch[i].count > 0)
                    p.text(F::JOSEFIN, std::to_string(ch[i].count) + " SONGS", tx, ty + (featured ? 34.f : 28.f) * u, 14 * u, withA(featured ? hex(0xe8c06a) : hue, 0.85f), -1, 0.35f);
                x += w + gap;
                p.setFade(1.f);
            }
        }
        if (!m.plMsg_.empty())
            p.text(F::JOSEFIN, upper(m.plMsg_), X(L + 40), Y(930), 16 * u, m.plMsgBad_ ? hex(0xff9a9a) : hex(0xffe0a0), -1, 0.3f);
        // the starting level: a strip of coarse steps along the bottom (HARD's and EXPERT's hyperdrop levels in its colour)
        // (portrait: its name over it, the steps across it); MASTER starts at the top one, the strip dimmed on it
        const float onLvl = std::clamp(m.aFreeRow_ - 1.f, 0.f, 1.f);
        const bool fixedTop = m.freeDiff_ == DIFF_MASTER;
        if (fixedTop) p.setFade(0.55f);
        if (pt) pAt(3);
        const float ly = Y(pt ? 990 : 962), lh = 78 * u, cw = (pt ? (W - 80) / Menu::FREE_LEVEL_COUNT : 120) * u, lx = X(pt ? L + 40 : 440);
        p.glass(X(L), ly, W * u, lh, 24 * u, u, 0.4f * onLvl, 0.55f);
        p.text(F::JOSEFIN, "STARTING LEVEL", X(L + 40), pt ? ly - 14 * u : ly + lh / 2 + 6 * u, 16 * u, hex(0xffffff, 0.55f + 0.45f * onLvl), -1, 0.45f);
        const float shownLvl = fixedTop ? (float)(Menu::FREE_LEVEL_COUNT - 1) : m.aLvl_;
        const float sx = lx + (shownLvl + 0.5f) * cw; // the selection, sliding under the numbers
        p.rrect(sx - cw / 2 + 8 * u, ly + 10 * u, cw - 16 * u, lh - 20 * u, 14 * u, hex(0xffffff, 0.08f + 0.08f * onLvl));
        p.rrectLine(sx - cw / 2 + 8 * u, ly + 10 * u, cw - 16 * u, lh - 20 * u, 14 * u, (1.4f + 1.2f * onLvl) * u, hex(0xffffff, 0.45f + 0.5f * onLvl));
        for (int i = 0; i < Menu::FREE_LEVEL_COUNT; i++) {
            const int lv = Menu::FREE_LEVELS[i];
            const float f = sstep(near1(shownLvl, i)), x = lx + (i + 0.5f) * cw;
            const float from = Game::hyperdropFrom(m.freeDiff_);
            const bool g20 = from > 0.f && lv >= from;
            const uint32_t gc = C[std::clamp(m.freeDiff_, 0, DIFF_COUNT - 1)];
            p.text(F::JOSEFIN, std::to_string(lv), x, ly + lh / 2 + (g20 ? 3 : 9) * u, (24 + 4 * f) * u,
                   withA(g20 ? hex(gc) : hex(0xffffff), 0.45f + 0.55f * f), 0, 0.1f);
            if (g20) p.text(F::JOSEFIN, "HYPERDROP", x, ly + lh / 2 + 21 * u, 10 * u, hex(gc, 0.5f + 0.4f * f), 0, 0.12f);
        }
        p.setFade(1.f);
    }
    // only the keys a player wouldn't guess (paste, remove); the arrows, Enter and Esc go without saying
    // (the built-in playlists can't be removed: no hint on them)
    const bool removable = rows && m.freeRow_ == 1 && m.plSel_ >= 2 && m.plSel_ < (int)m.plChoices().size();
    const char* hint = m.editing_ ? "CTRL+V  PASTE" : removable ? "DEL  REMOVE" : "";
    if (pt) pAt(2);
    if (*hint) p.text(F::JOSEFIN, hint, X(L + W - 40), Y(714), 15 * u, hex(0xffffff, 0.55f), 1, 0.3f);
}

// A text field being typed into: its frame, the text (its end kept in view), a placeholder while empty, the caret.
void Worlds::textField(float fx, float fy, float fw, float fh, const std::string& text, const char* placeholder, bool focused) {
    // (not focused: a dim rim, no caret)
    p.rrect(fx, fy, fw, fh, 12 * u, hex(0xffffff, 0.08f));
    p.rrectLine(fx, fy, fw, fh, 12 * u, (focused ? 2.f : 1.2f) * u, hex(0xffffff, focused ? 0.85f : 0.3f));
    std::string shown = text;
    const float ts = 24 * u;
    while (!shown.empty() && p.width(F::JOSEFIN, shown, ts) > fw - 60 * u) shown.erase(0, 1);
    if (shown.empty() && placeholder) p.text(F::JOSEFIN, placeholder, fx + 24 * u, fy + 40 * u, ts, hex(0xffffff, 0.4f));
    const float tw = p.text(F::JOSEFIN, shown, fx + 24 * u, fy + 40 * u, ts, hex(0xffffff, focused ? 1.f : 0.6f));
    if (focused && std::fmod(t, 1.f) < 0.6f && !m.fetching())
        p.rrect(fx + 26 * u + tw, fy + 14 * u, 2.5f * u, 34 * u, 1 * u, hex(0xffffff, 0.9f));
}

// The voyages, as free play's playlists: glass cards of one size in a grid of two columns (scrolling to the focused
// card's row, the rows beyond the three in view fading out), the game's own first (featured: a gold rim), then the ones
// made from the player's playlists (the last played first, each with its own hue), then "add a playlist". Each card
// has a small rosette, a kite per stage (the cleared ones lit), and how far the voyage went (its songs beaten, in %).
// Adding one: a panel over the lower rows for the playlist's link, then the voyage's name.
void Worlds::kalVoyages() {
    std::string cur, next;
    float mix;
    tourAt(11.f, cur, next, mix);
    // portrait: one column of cards (Menu::voyageCols), five rows in view, larger
    const bool pt = m.portrait_;
    if (pt) { pLayout({{600, 90, 720, 1330, 1.4f}}, 0); pAt(0); }
    kalBackground(mix > 0.5f ? next : cur);
    p.frostSource();
    p.glass(X(660), Y(90), 600 * u, 130 * u, 24 * u, u, 0.f, 0.45f);
    p.text(F::JOSEFIN_LIGHT, "VOYAGE", X(960), Y(178), 72 * u, hex(0xffffff), 0, 0.22f);
    if (!m.voyages_) return;
    const auto& vs = m.voyages_->list();
    const int nc = (int)vs.size() + 2, cols = m.voyageCols(), rows = (nc + cols - 1) / cols;
    const bool making = m.vStep_ > 0;
    struct Spin { float angle = 0, speed = 0; };
    static std::map<uint32_t, Spin> spins; // the cards' rosettes, by card
    static double lastT = t;
    const float dt = (float)std::clamp(t - lastT, 0.0, 0.1);
    lastT = t;
    constexpr float CW = 660, CH = 190, GAP = 40, STEP = CH + 44, TOP = 290;
    const int SHOWN = pt ? 5 : 3; // rows in view
    const float scroll = std::clamp(m.aVRow_ - 1.f, 0.f, (float)std::max(0, rows - SHOWN));
    const float x0 = 960 - (cols * CW + (cols - 1) * GAP) / 2;
    const float w = CW * u, h = CH * u;
    auto hueCol = [](float hh, float s, float v) {
        auto f = [&](float n) { const float k2 = std::fmod(n + hh * 6.f, 6.f); return v - v * s * std::max(0.f, std::min({k2, 4.f - k2, 1.f})); };
        return Col{f(5), f(3), f(1), 1.f};
    };
    for (int i = 0; i < nc; i++) {
        const float rp = (float)(i / cols) - scroll; // the row's place in view (0 .. SHOWN - 1)
        const float fade = std::clamp(1.f + rp * 1.6f, 0.f, 1.f) * std::clamp((SHOWN - rp) * 1.6f, 0.f, 1.f);
        if (fade <= 0.01f) continue;
        p.setFade(fade);
        // the focused card is lit, the others dull (no easing between them: in a grid it would pass over other cards)
        const bool sel = i == m.vSel_ && !making;
        const float g = sel ? 1.f : 0.f;
        const float x = X(x0 + (i % cols) * (CW + GAP)), y = Y(TOP + rp * STEP);
        const bool featured = i == 0, add = i == nc - 1;
        const CustomVoyage* v = !featured && !add ? &vs[i - 1] : nullptr;
        uint32_t seed = 2166136261u;
        for (char c : add ? std::string("+") : v ? v->id : std::string("refall")) seed = (seed ^ (unsigned char)c) * 16777619u;
        const Col hue0 = featured ? hex(0xe8c06a) : add ? hex(0x9aa0b8) : hueCol((seed % 360) / 360.f, 0.55f, 0.95f);
        const Col hue = sel ? hue0 : mixc(hue0, hex(0x6a6c78), 0.6f); // dull: toward a grey
        if (sel) {
            p.setAdditive(true);
            p.rrect(x - 6 * u, y - 6 * u, w + 12 * u, h + 12 * u, 26 * u, withA(featured ? hex(0xffc860) : hex(0xffffff), 0.32f), 30 * u);
            p.setAdditive(false);
        }
        // frosted glass as the other panels (the focused one lit a little, in its hue)
        p.glass(x, y, w, h, 20 * u, u, sel ? 0.35f : 0.f, 0.45f);
        if (sel) p.rrect(x, y, w, h, 20 * u, withA(hue, 0.1f));
        p.rrectLine(x, y, w, h, 20 * u, (featured ? 2.6f : 1.4f) * u + 1.2f * g * u,
                    sel ? hex(0xffffff, 0.95f) : featured ? hex(0xe8c06a, 0.5f) : withA(hue, 0.35f));
        p.setFade(fade * (sel ? 1.f : 0.6f)); // the dull cards' contents dimmer
        const float mx = x + 100 * u, my = y + h / 2, mr = 70 * u;
        if (add) {
            p.ring(mx, my, 40 * u, 2 * u, hex(0xffffff, 0.5f + 0.4f * g));
            p.line(mx - 17 * u, my, mx + 17 * u, my, 2.6f * u, hex(0xffffff, 0.7f + 0.3f * g));
            p.line(mx, my - 17 * u, mx, my + 17 * u, 2.6f * u, hex(0xffffff, 0.7f + 0.3f * g));
            p.text(F::JOSEFIN, "ADD A PLAYLIST", mx + mr + 28 * u, my + 8 * u, 22 * u, hex(0xffffff, 0.6f + 0.4f * g), -1, 0.3f);
            continue;
        }
        const Campaign& mc = m.voyages_->main();
        const int st = std::max(1, featured ? mc.size() : v->stages);
        const VoyageProgress pr = i < (int)m.vProg_.size() ? m.vProg_[i] : VoyageProgress{};
        int songs = pr.songs;
        if (!songs && featured) for (const CampaignStage& s2 : mc.stages()) songs += (int)s2.songs.size();
        if (!songs && v) songs = v->songs;
        // the rosette: a kite per stage in the stages' hues, the cleared ones lit
        // only the focused one turns: each card keeps its own angle, its speed easing in and out
        Spin& sp = spins[seed];
        sp.speed += ((sel ? (featured ? 0.06f : 0.04f + ((seed >> 4) % 5) * 0.01f) : 0.f) - sp.speed) * (1.f - std::exp(-dt * 3.f));
        sp.angle += sp.speed * dt;
        const float rot = sp.angle + (seed % 100) * 0.0628f;
        for (int k = 0; k < st; k++) {
            unsigned char sc[3];
            m.stageColor(k, sc);
            const Col c = rgb8(sc);
            const Col lit = sel ? mixc(c, hex(0xffffff), 0.12f) : mixc(c, hex(0x6a6c78), 0.55f);
            // (the stages not cleared yet darker: on the focused card only a little)
            // (the focused card's rosette in full color, its stages cleared or not; a dull card's uncleared ones darker)
            kite(mx, my, rot + k * TAU / st, mr * 0.22f, mr, std::min(0.42f, 2.8f / st), k < pr.cleared || sel ? lit : mixc(lit, hex(0x14141c), 0.55f),
                 sel ? 1.f : 0.92f, true, hex(0x08080c, 0.9f));
        }
        p.circle(mx, my, mr * 0.22f, hex(0x0a0a12));
        p.ring(mx, my, mr * 0.22f, 1.5f * u, featured || pr.cleared >= st ? hex(0xe8c06a) : withA(hue, 0.9f));
        // how far it went, large on the right
        const int pc = pr.percent();
        const float pw = p.text(F::JOSEFIN_LIGHT, std::to_string(pc) + "%", x + w - 36 * u, my + 16 * u, 46 * u,
                                pc > 0 ? hex(0xffd27a, 0.95f) : hex(0xffffff, sel ? 0.8f : 0.35f), 1, 0.02f);
        // the name, its songs and stages, its stages cleared
        const float tx = mx + mr + 30 * u, tmax = x + w - 36 * u - pw - 24 * u - tx;
        std::string title = asciiFold(featured ? std::string(GAME_TITLE) : v->title);
        const float ts = (featured ? 38.f : 28.f) * u;
        const F tf = featured ? F::JOSEFIN_LIGHT : F::JOSEFIN;
        while (title.size() > 3 && p.width(tf, title, ts, 0.04f) > tmax) title.pop_back();
        if (featured) p.text(F::JOSEFIN, "FEATURED", tx, my - 44 * u, 14 * u, sel ? hex(0xffffff) : hex(0xe8c06a), -1, 0.45f);
        p.text(tf, title, tx, my + (featured ? 4.f : 0.f) * u, ts, hex(0xffffff, 0.8f + 0.2f * g), -1, 0.04f);
        char b[96];
        std::snprintf(b, sizeof(b), "%d LEVELS  /  %d ZONES", songs, st);
        p.text(F::JOSEFIN, b, tx, my + 36 * u, 14 * u, sel ? hex(0xffffff, 0.92f) : withA(hue, 0.85f), -1, 0.3f);
        if (pr.cleared > 0) {
            std::snprintf(b, sizeof(b), "%d CLEARED", pr.cleared);
            p.text(F::JOSEFIN, b, tx, my + 60 * u, 14 * u, hex(0xffd27a, 0.9f), -1, 0.3f);
        }
    }
    p.setFade(1.f);
    if (rows > SHOWN) { // where the view is in the list: a thin track on the right
        const float tx = X(x0 + cols * CW + (cols - 1) * GAP + 34), ty = Y(TOP), th = (SHOWN * STEP - 44) * u;
        p.rrect(tx - 2 * u, ty, 4 * u, th, 2 * u, hex(0xffffff, 0.15f));
        const float kh = th * SHOWN / rows, ky = ty + (th - kh) * scroll / (float)(rows - SHOWN);
        p.rrect(tx - 2 * u, ky, 4 * u, kh, 2 * u, hex(0xffffff, 0.7f));
    }
    // (portrait: the panel as wide as the cards, the message and the hint under the rows in view)
    const float ml = pt ? x0 - 20 : 120, mw = pt ? CW + 40 : 1680, below = pt ? TOP + SHOWN * STEP - 44 : 1080;
    if (making) {
        p.glass(X(ml), Y(650), mw * u, 230 * u, 24 * u, u, 0.5f, 0.85f);
        p.text(F::JOSEFIN, m.vStep_ == 1 ? "PLAYLIST" : "NAME", X(ml + 40), Y(686), 16 * u, hex(0xffffff), -1, 0.45f);
        // (naming: the name's field dimmed while the focus is on the checkbox)
        textField(X(ml + 40), Y(712), (mw - 80) * u, 62 * u, m.editText_,
                  m.vStep_ == 1 ? (pt ? "Paste (Ctrl+V) a playlist link or ID" : "Type or paste (Ctrl+V) a YouTube playlist link or ID") : nullptr,
                  !(m.vStep_ == 2 && m.vRow_ == 1));
        if (m.vStep_ == 2) { // a checkbox under the name: the songs shuffled (Space ticks it), else the playlist's order
            const float bx = X(ml + 50), by = Y(800), bs = 30 * u;
            if (m.vRow_ == 1) { // focused: a lit pane behind it and its label, underlined
                const float lw = p.width(F::JOSEFIN, "SHUFFLE SONGS", 18 * u, 0.35f);
                p.rrect(bx - 10 * u, by - 8 * u, bs + lw + 46 * u, bs + 16 * u, 10 * u, hex(0xa8d0ff, 0.14f));
                p.rrectLine(bx - 10 * u, by - 8 * u, bs + lw + 46 * u, bs + 16 * u, 10 * u, 1.4f * u, hex(0xffffff, 0.7f));
            }
            p.rrect(bx, by, bs, bs, 5 * u, m.vShuffle_ ? hex(0xe8c06a) : hex(0xffffff, 0.08f));
            p.rrectLine(bx, by, bs, bs, 5 * u, 1.6f * u, m.vShuffle_ ? hex(0xffe0a0) : hex(0xffffff, 0.6f));
            if (m.vShuffle_) p.check(bx + bs / 2, by + bs / 2, 18 * u, 3 * u, hex(0x1a1408));
            p.text(F::JOSEFIN, "SHUFFLE SONGS", bx + bs + 18 * u, by + bs / 2 + 7 * u, 18 * u, hex(0xffffff, m.vShuffle_ ? 1.f : 0.75f), -1, 0.35f);
        }
    }
    if (!m.plMsg_.empty())
        p.text(F::JOSEFIN, upper(m.plMsg_), making ? X(ml + 40) : X(960), Y(making ? (m.vStep_ == 2 ? 862 : 830) : below - 80), 16 * u,
               m.plMsgBad_ ? hex(0xff9a9a) : hex(0xffe0a0), making ? -1 : 0, 0.3f);
    // only the keys a player wouldn't guess (paste, delete)
    const char* hint = m.vStep_ == 1 ? "CTRL+V  PASTE" : m.vStep_ == 2 ? (m.vRow_ == 1 ? "SPACE  TICK" : "DOWN  SHUFFLE SONGS")
                     : !making && m.vSel_ >= 1 && m.vSel_ <= (int)vs.size() ? "DEL  DELETE" : "";
    if (*hint) p.text(F::JOSEFIN, hint, X(960), Y(below - 30), 15 * u, hex(0xffffff, 0.55f), 0, 0.3f);
}

// The game's logo (the title, the debriefs): a planet turning slowly under a light from the top left, banded in blues and violets, a thin sky
// on its rim; a tilted gold ring round it (its far half behind the planet, its near half in front), small pieces of
// the game riding it, passing behind and in front, a few glints twinkling about; the name under it. `k`: the time
// since the opening began (Menu::startIntro); `color` < 1 greys it toward silver (a game over).
void Menu::drawOrbitLogo(float cx, float cy, float k, float color) {
    Painter& p = paint_;
    const float u = u_, t = time_;
    const int nStages = camp_ ? camp_->size() : 0;
    // silver: each colour toward a light grey of its own brightness
    auto tone = [&](Col c) {
        const float g = std::min(1.f, 0.25f + 0.85f * (0.3f * c.r + 0.59f * c.g + 0.11f * c.b));
        return mixc(Col{g, g, g * 1.04f, c.a}, c, color);
    };
    auto H = [&](uint32_t x, float a = 1.f) { return tone(hex(x, a)); };
    auto stageCol = [&](int s) { unsigned char c3[3]; stageColor(s, c3); return rgb8(c3); };
    const float planetA = sstep((k - 0.5f) / 1.2f), ringA = sstep((k - 1.1f) / 1.6f), nameA = sstep((k - 1.6f) / 1.4f);
    const float R = 138 * u * lerpf(0.9f, 1.f, planetA), pcy = cy - 40 * u;
    const float tilt = -0.24f, ct = std::cos(tilt), st = std::sin(tilt);
    const float ra = 320 * u, rb = 70 * u; // the ring's ellipse, before its tilt
    auto onRing = [&](float th, float sc, float& x, float& y) {
        const float ex = ra * sc * std::cos(th), ey = rb * sc * std::sin(th);
        x = cx + ex * ct - ey * st;
        y = pcy + ex * st + ey * ct;
    };
    // a soft shade under it all, so it reads over a bright crystal
    p.circle(cx, pcy + 30 * u, 300 * u, hex(0x02040a, 0.34f * planetA), 160 * u); // (never silvered)
    // the glints
    for (int i = 0; i < 14; i++) {
        const float gx = cx + (std::fmod(i * 397.f, 760.f) - 380.f) * u, gy = pcy + (std::fmod(i * 241.f, 400.f) - 220.f) * u;
        const float tw = std::pow(0.5f + 0.5f * std::sin(t * (0.6f + 0.13f * i) + i * 1.7f), 6.f);
        if (std::hypot(gx - cx, gy - pcy) < R * 1.3f) continue;
        p.setAdditive(true);
        p.glow(gx, gy, (6 + 5 * tw) * u, H(0xfff2d8, 0.5f * tw * ringA));
        p.setAdditive(false);
    }
    // the ring: a few bands of gold, flat (thin where it is seen edge-on, at its near and far sides); `front` draws its
    // near half
    struct Band { float sc0, sc1, a; uint32_t c; };
    static const Band BANDS[] = {{0.76f, 0.80f, 0.22f, 0xb08850}, {0.81f, 0.90f, 0.42f, 0xc89a58}, {0.905f, 0.955f, 0.8f, 0xe8c06a},
                                 {0.975f, 0.99f, 0.9f, 0xf6dca0}};
    auto ringHalf = [&](bool front) {
        if (ringA <= 0.f) return;
        const int N = 90;
        for (const Band& b : BANDS)
            for (int i = 0; i < N; i++) {
                const float t0 = (front ? 0.f : PI) + PI * i / N, t1 = t0 + PI / N;
                // the opening: it sweeps round from the left
                if (std::fmod(t0 - PI + TAU, TAU) / TAU > ringA) continue;
                float xa, ya, xb, yb, xc, yc, xd, yd;
                onRing(t0, b.sc0, xa, ya);
                onRing(t1, b.sc0, xb, yb);
                onRing(t1, b.sc1, xc, yc);
                onRing(t0, b.sc1, xd, yd);
                // lit from the top left; the far half in the planet's shade
                const float lit = (front ? 1.f : 0.55f) * (0.75f + 0.25f * std::cos(t0 + 2.2f));
                const Col c = H(b.c, b.a * lit * ringA);
                p.tri(xa, ya, xb, yb, xc, yc, c, c, c);
                p.tri(xa, ya, xc, yc, xd, yd, c, c, c);
            }
        // a light running round it
        const float th = std::fmod(t * 0.35f, TAU);
        if ((th < PI) == front) {
            float x, y;
            onRing(th, 0.93f, x, y);
            p.setAdditive(true);
            p.glow(x, y, 26 * u, H(0xffd890, 0.22f * ringA));
            p.setAdditive(false);
        }
    };
    // the pieces on the ring: one shape each, tumbling slowly; drawn by halves (behind the planet, then in front)
    struct Piece { float cells[4][2]; int col; float th0, spin; };
    static const Piece PIECES[] = {
        {{{-1, 0}, {0, 0}, {1, 0}, {0, -1}}, 0, 0.3f, 0.5f},         // T
        {{{-1, 0}, {0, 0}, {1, 0}, {1, -1}}, 1, 1.55f, -0.4f},       // L
        {{{-1, 0}, {0, 0}, {0, -1}, {1, -1}}, 4, 2.8f, 0.35f},       // S
        {{{-1.5f, 0}, {-0.5f, 0}, {0.5f, 0}, {1.5f, 0}}, 5, 4.1f, -0.3f}, // I
        {{{-0.5f, -0.5f}, {0.5f, -0.5f}, {-0.5f, 0.5f}, {0.5f, 0.5f}}, 2, 5.3f, 0.45f}}; // O
    auto pieces = [&](bool front) {
        int i = 0;
        for (const Piece& pc : PIECES) {
            const float a = sstep((k - 2.3f - 0.25f * i) / 0.7f);
            const float th = std::fmod(pc.th0 + t * 0.09f + TAU * 4, TAU);
            const float depth = std::sin(th); // > 0: the near side
            i++;
            if (a <= 0.f || (depth >= 0.f) != front) continue;
            float x, y;
            onRing(th, 0.93f, x, y);
            // each cell a cube; the piece tumbles slowly about its own axes, seen straight on (orthographic): its faces
            // drawn far to near, each lit from the top left and the front, a sheen on the faces turned to the light,
            // the faces between two of its cells left out
            const float cs = (17.f + 4.f * depth) * u;
            const float ax = t * pc.spin * 0.9f + i * 1.3f, ay = t * pc.spin * 0.6f + i * 2.1f, az = t * pc.spin * 0.35f + i;
            const float cx_ = std::cos(ax), sx_ = std::sin(ax), cy_ = std::cos(ay), sy_ = std::sin(ay), cz_ = std::cos(az), sz_ = std::sin(az);
            auto R = [&](float vx, float vy, float vz, float o[3]) { // Rz * Ry * Rx
                const float y1 = vy * cx_ - vz * sx_, z1 = vy * sx_ + vz * cx_;
                const float x2 = vx * cy_ + z1 * sy_, z2 = -vx * sy_ + z1 * cy_;
                o[0] = x2 * cz_ - y1 * sz_;
                o[1] = x2 * sz_ + y1 * cz_;
                o[2] = z2;
            };
            const Col c = mixc(tone(stageCol(pc.col % std::max(1, nStages))), H(0x05060c), 0.25f - 0.25f * depth);
            float mxc = 0, myc = 0;
            for (const auto& ce : pc.cells) { mxc += ce[0] * 0.25f; myc += ce[1] * 0.25f; }
            struct Face { float P[4][2]; float z; Col col; };
            Face faces[24];
            int nf = 0;
            static const float N0[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
            const float Lx = -0.45f, Ly = -0.6f, Lz = 0.66f; // the light: up-left and toward us (screen y down, z to us)
            for (const auto& ce : pc.cells) {
                const float ox = ce[0] - mxc, oy = ce[1] - myc;
                for (int fi = 0; fi < 6; fi++) {
                    const float* n0 = N0[fi];
                    bool inner = false; // a neighbour cell on that side
                    for (const auto& ce2 : pc.cells)
                        if (std::fabs(ce2[0] - (ce[0] + n0[0])) < 0.01f && std::fabs(ce2[1] - (ce[1] + n0[1])) < 0.01f && n0[2] == 0.f) inner = true;
                    if (inner) continue;
                    float n[3];
                    R(n0[0], n0[1], n0[2], n);
                    if (n[2] <= 0.f) continue; // facing away
                    // its corners: the face's centre +- two axes perpendicular to its normal
                    const float ux = n0[1] != 0.f || n0[2] != 0.f ? 1.f : 0.f, uy = n0[0] != 0.f ? 1.f : 0.f, uz = 0.f;
                    const float vx = n0[2] != 0.f ? 0.f : (n0[0] != 0.f ? 0.f : 0.f), vy = n0[2] != 0.f ? 1.f : 0.f, vz = n0[2] != 0.f ? 0.f : 1.f;
                    const float corner[4][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}};
                    Face& f = faces[nf++];
                    float zc = 0;
                    for (int e = 0; e < 4; e++) {
                        const float lx = ox + n0[0] * 0.5f + ux * corner[e][0] + vx * corner[e][1];
                        const float ly = oy + n0[1] * 0.5f + uy * corner[e][0] + vy * corner[e][1];
                        const float lz = n0[2] * 0.5f + uz * corner[e][0] + vz * corner[e][1];
                        float o[3];
                        R(lx, ly, lz, o);
                        f.P[e][0] = x + o[0] * cs;
                        f.P[e][1] = y - 4 * u + o[1] * cs;
                        zc += o[2] * 0.25f;
                    }
                    f.z = zc;
                    const float lam = std::max(0.f, n[0] * Lx + n[1] * Ly + n[2] * Lz);
                    const float hx = Lx, hy = Ly, hz = Lz + 1.f, hl = std::sqrt(hx * hx + hy * hy + hz * hz);
                    const float spec = std::pow(std::max(0.f, (n[0] * hx + n[1] * hy + n[2] * hz) / hl), 24.f);
                    const float sh = 0.28f + 0.85f * lam;
                    Col fc{std::min(1.f, c.r * sh + 0.6f * spec), std::min(1.f, c.g * sh + 0.6f * spec), std::min(1.f, c.b * sh + 0.6f * spec), a};
                    f.col = fc;
                }
            }
            std::sort(faces, faces + nf, [](const Face& A, const Face& B) { return A.z < B.z; });
            for (int k2 = 0; k2 < nf; k2++) {
                const Face& f = faces[k2];
                // a face: its colour, a slightly lighter rim toward the light and a thin dark edge (the cube's bevel)
                const Col rim = withA(mixc(f.col, H(0xffffff), 0.18f), a), edge = withA(mixc(f.col, H(0x05060c), 0.45f), a);
                p.tri(f.P[0][0], f.P[0][1], f.P[1][0], f.P[1][1], f.P[2][0], f.P[2][1], edge, edge, edge);
                p.tri(f.P[0][0], f.P[0][1], f.P[2][0], f.P[2][1], f.P[3][0], f.P[3][1], edge, edge, edge);
                float Q[4][2];
                const float mx2 = (f.P[0][0] + f.P[1][0] + f.P[2][0] + f.P[3][0]) * 0.25f, my2 = (f.P[0][1] + f.P[1][1] + f.P[2][1] + f.P[3][1]) * 0.25f;
                for (int e = 0; e < 4; e++) { Q[e][0] = mx2 + (f.P[e][0] - mx2) * 0.88f; Q[e][1] = my2 + (f.P[e][1] - my2) * 0.88f; }
                p.tri(Q[0][0], Q[0][1], Q[1][0], Q[1][1], Q[2][0], Q[2][1], rim, f.col, f.col);
                p.tri(Q[0][0], Q[0][1], Q[2][0], Q[2][1], Q[3][0], Q[3][1], rim, f.col, f.col);
            }
        }
    };
    // the ring, the pieces and the planet are flat triangles: drawn at twice the resolution, then laid down filtered
    // (their edges anti-aliased)
    p.beginLayer(cx - ra - 60 * u, pcy - R - 60 * u, 2 * (ra + 60 * u), 2 * (R + 60 * u));
    ringHalf(false);
    pieces(false);
    // the planet: a sphere of small facets, each corner lit by its normal; its bands follow its own axis (the ring's)
    if (planetA > 0.f) {
        const int NR = 12, NS = 56;
        const float L[3] = {-0.52f, -0.62f, 0.59f};
        auto shade = [&](float r, float phi, float& x, float& y) {
            const float nx = r * std::cos(phi), ny = r * std::sin(phi), nz = std::sqrt(std::max(0.f, 1.f - r * r));
            x = cx + nx * R;
            y = pcy + ny * R;
            // in the planet's frame (its axis tilted as the ring)
            const float py = -nx * st + ny * ct, px = nx * ct + ny * st;
            const float lon = std::atan2(px, nz) + t * 0.12f;
            const float band = 0.5f + 0.5f * std::sin(py * 10.f + 0.7f * std::sin(lon * 2.f + py * 3.f));
            const float fine = std::pow(0.5f + 0.5f * std::sin(py * 31.f + 0.4f * std::sin(lon * 3.f)), 8.f);
            Col base = mixc(H(0x2032a8), H(0x6a80ff), band);
            base = mixc(base, H(0xb8c8ff), 0.35f * fine);
            base = mixc(base, H(0x7a4ad0), 0.35f * std::pow(std::fabs(py), 2.f));
            const float lam = std::max(0.f, nx * L[0] + ny * L[1] + nz * L[2]);
            const float rim = std::pow(1.f - nz, 3.f);
            Col c{base.r * (0.1f + 0.95f * lam), base.g * (0.1f + 0.95f * lam), base.b * (0.12f + 0.95f * lam), planetA};
            c = mixc(c, H(0x8cc4ff, planetA), rim * (0.25f + 0.6f * lam));
            return c;
        };
        for (int ri = 0; ri < NR; ri++) {
            const float r0 = (float)ri / NR, r1 = (float)(ri + 1) / NR;
            for (int si = 0; si < NS; si++) {
                const float f0 = TAU * si / NS, f1 = TAU * (si + 1) / NS;
                float x00, y00, x01, y01, x10, y10, x11, y11;
                const Col c00 = shade(r0, f0, x00, y00), c01 = shade(r0, f1, x01, y01);
                const Col c10 = shade(r1, f0, x10, y10), c11 = shade(r1, f1, x11, y11);
                if (ri > 0) p.tri(x00, y00, x01, y01, x11, y11, c00, c01, c11);
                p.tri(x00, y00, x11, y11, x10, y10, c00, c11, c10);
            }
        }
        // its sky: a thin light on the rim, brighter toward the sun; a soft sheen where the light falls
        p.setAdditive(true);
        p.glow(cx - 0.42f * R, pcy - 0.5f * R, 0.5f * R, H(0xc8d8ff, 0.12f * planetA));
        p.ring(cx, pcy, R, 2.5f * u, H(0x9cd0ff, 0.35f * planetA), 3 * u);
        p.arc(cx, pcy, R + 2 * u, -2.9f, -0.9f, 5 * u, H(0x9cd0ff, 0.18f * planetA), 10 * u);
        p.setAdditive(false);
    }
    ringHalf(true);
    pieces(true);
    p.endLayer();
    // the name
    const std::string title = upper(GAME_TITLE);
    const float size = 60 * u;
    p.setAdditive(true);
    p.glow(cx, pcy + 236 * u, 120 * u, H(0xe8c06a, (0.05f + 0.02f * std::sin(t * 0.8f)) * nameA));
    p.setAdditive(false);
    p.text(F::JOSEFIN_LIGHT, title, cx, pcy + 236 * u + size * 0.36f, size, H(0xffffff, nameA), 0, lerpf(0.8f, 0.5f, nameA));
}
