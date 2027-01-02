#include "menu.hpp"
#include "web.hpp"
#include "layout.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>

#include "library.hpp"
#include "menulook.hpp"
#include "stb_image_write.h"
#include "ugl.hpp"
#include "youtube.hpp"

namespace {

// The squares' colours, an 8-bit palette: each world takes the next one in the order it first appears in the
// campaign, so that neighbours never share one unless they share their world.
const unsigned char PALETTE[12][3] = {{255, 0, 77},   {255, 163, 0},  {255, 236, 39}, {0, 228, 54},
                                      {41, 173, 255}, {255, 119, 168}, {131, 118, 230}, {0, 200, 180},
                                      {255, 204, 170}, {190, 90, 60},  {170, 60, 220},  {160, 220, 60}};
} // namespace

void menuWorldColor(const Campaign* camp, const std::string& spec, unsigned char out[3]) {
    auto base = [](const std::string& s) {
        std::string n = s.substr(0, s.find(':'));
        for (char& c : n) c = (char)std::toupper((unsigned char)c);
        return n;
    };
    const std::string name = base(spec);
    if (name.empty() || !camp) { out[0] = out[1] = out[2] = 150; return; }
    std::vector<std::string> seen;
    for (const CampaignStage& st : camp->stages())
        for (const CampaignSong& s : st.songs) {
            const std::string n = base(s.world);
            if (n.empty() || std::find(seen.begin(), seen.end(), n) != seen.end()) continue;
            if (n == name) {
                std::memcpy(out, PALETTE[seen.size() % 12], 3);
                return;
            }
            seen.push_back(n);
        }
    std::memcpy(out, PALETTE[0], 3);
}

Menu::Menu() = default;

Menu::~Menu() {
    dropBackdrop();
}

void Menu::init(const Campaign* c, Progress* p) {
    camp_ = c;
    progress_ = p;
}

void Menu::open(Screen s, const std::string& message, const std::string& sub, bool bad) {
    screen_ = s;
    msg_ = message;
    msgSub_ = sub;
    msgBad_ = bad;
    msgT_ = message.empty() ? 0.f : 5.f;
    if (s == FREE) { freeRow_ = 0; editing_ = diffIn_ = false; plMsg_.clear(); }
    if (s == OPTIONS && message.empty()) optSel_ = 0;
    if (s == SLOTS && message.empty()) {
        slotSel_ = slots_ ? slots_->active() : 0;
        slotConfirm_ = false;
        slotsChanged();
    }
    if (s == GAMEPAD && message.empty()) padSel_ = 0;
    if (s == GRAPHICS && message.empty()) gfxSel_ = 0;
    if (s == EXPERIENCE && message.empty()) xpSel_ = 0;
    if (s == MENU && message.empty()) menuSel_ = 0;
    if (s == HANDLING && message.empty()) { hdSel_ = hdTo_ = 0; trying_ = false; emptyTry(); }
    if (s == VOYAGES) {
        editing_ = false;
        vStep_ = 0;
        plMsg_.clear();
        vDelete_.clear();
        vProg_.clear();
        if (voyages_) {
            vProg_.push_back(voyages_->progress(""));
            for (const CustomVoyage& v : voyages_->list()) vProg_.push_back(voyages_->progress(v.id));
            vSel_ = 0; // the voyage open (the main one first)
            for (int i = 0; i < (int)voyages_->list().size(); i++)
                if (voyages_->list()[i].id == voyageId_) vSel_ = i + 1;
        }
    }
}

void Menu::openOptions() {
    optFrom_ = screen_;
    overGame_ = true;
    optLeft_ = false;
    noteT_ = 0.f;
    open(OPTIONS);
    look().cut();
}

bool Menu::leftOptions() {
    if (!optLeft_) return false;
    overGame_ = optLeft_ = false;
    screen_ = optFrom_;
    look().cut();
    return true;
}

bool Menu::updates() const {
#ifdef REFALL_WEB
    return !overGame_ && web::updateState() != web::UPDATE_NONE;
#else
    return false;
#endif
}

// (Test hook: REFALL_TEST_RATES=1 shows the row elsewhere, where it does nothing.)
bool Menu::rates() {
#ifdef REFALL_XBOX
    return true;
#else
    static const bool on = std::getenv("REFALL_TEST_RATES") != nullptr;
    return on;
#endif
}

void Menu::slotsChanged() {
    slotSum_.clear();
    if (slots_)
        for (int i = 0; i < SaveSlots::COUNT; i++) slotSum_.push_back(slots_->summary(i));
}

bool Menu::selectVoyage(const std::string& id) {
    if (openVoyage_ && !openVoyage_(id)) return false;
    if (id == voyageId_) return true; // (on the level it was)
    voyageLevel_[voyageId_] = level_;
    voyageId_ = id;
    const CustomVoyage* v = voyages_ && !id.empty() ? voyages_->find(id) : nullptr;
    voyageTitle_ = v ? v->title : "";
    const auto it = voyageLevel_.find(id);
    levelPlaced_ = it != voyageLevel_.end();
    level_ = levelPlaced_ ? it->second : 0;
    return true;
}

void Menu::showLevel(int level, int diff) {
    level_ = level;
    diff_ = diff;
    levelPlaced_ = true;
}

void Menu::enterVoyage(std::string id) {
    if (!selectVoyage(id)) {
        plMsg_ = "Couldn't open this voyage";
        plMsgBad_ = true;
        return;
    }
    open(CAMPAIGN);
}

std::vector<PlaylistEntry> Menu::plChoices() const {
    if (!playlists_) return {{"", "VOYAGE", camp_ ? camp_->levels() : 0, 0}}; // (locked: the app's own songs)
    // the built-in playlists first, all featured (the chillout one, free play's default, then the electro one, then the
    // game's own), then the player's, the most recent first
    std::vector<PlaylistEntry> v;
    PlaylistEntry featured{DEFAULT_PLAYLIST, GAME_TITLE, 0, 0}, chill{CHILL_PLAYLIST, CHILL_PLAYLIST_TITLE, 0, 0},
        electro{ELECTRO_PLAYLIST, ELECTRO_PLAYLIST_TITLE, 0, 0};
    for (const PlaylistEntry& e : playlists_->list()) {
        if (e.url == DEFAULT_PLAYLIST) featured.count = e.count;
        else if (e.url == CHILL_PLAYLIST) chill.count = e.count;
        else if (e.url == ELECTRO_PLAYLIST) electro.count = e.count;
        else v.push_back(e);
    }
    v.insert(v.begin(), {chill, electro, featured});
    return v;
}

Menu::Place Menu::place() const {
    Place p;
    p.titleItem = titleItem_;
    p.voyageDiff = diff_;
    p.freeDiff = freeDiff_;
    p.freeLevel = freeLevel();
    p.freeMode = freeMode_;
    p.oneWorld = one_;
    p.oneVariant = oneVariant_;
    for (size_t i = 0; i < leftOut_.size(); i++) {
        for (const std::string& id : leftOut_[i].variants) p.variantsOff[i] += (p.variantsOff[i].empty() ? "" : ",") + id;
        for (const std::string& id : leftOut_[i].worlds) p.worldsOff[i] += (p.worldsOff[i].empty() ? "" : ",") + id;
    }
    const auto ch = plChoices();
    if (plSel_ < (int)ch.size()) p.playlist = ch[plSel_].url;
    p.voyage = voyageId_;
    p.music = music_ ? 1 : 0;
    p.sounds = sounds_ ? 1 : 0;
    p.graphics = gfx_;
    p.handling = hd_;
    p.shake = shake_;
    p.beatShake = beatShake_;
    p.dropFrame = dropFrame_;
    p.dropBlocks = dropBlocks_;
    p.light = light_ ? 1 : 0;
    p.stats = stats_;
    p.rate = rateChosen_;
    return p;
}

void Menu::restoreOptions(const Place& p) {
    if (p.music >= 0) music_ = p.music != 0;
    if (p.sounds >= 0) sounds_ = p.sounds != 0;
    gfx_ = p.graphics;
    hd_ = p.handling;
    if (p.shake >= 0) shake_ = p.shake;
    if (p.beatShake >= 0) beatShake_ = p.beatShake;
    if (p.dropFrame >= 0) dropFrame_ = p.dropFrame;
    if (p.dropBlocks >= 0) dropBlocks_ = p.dropBlocks;
    if (p.light >= 0) light_ = p.light != 0;
    if (p.stats >= 0) stats_ = p.stats;
    if (p.rate >= 0) rate_ = rateChosen_ = p.rate;
}

void Menu::restore(const Place& p, bool difficulties) {
    // (the title opens on what to play, never on OPTIONS or QUIT: the game was just started)
    if (p.titleItem == TI_VOYAGE || p.titleItem == TI_FREE) titleItem_ = p.titleItem;
    if (difficulties && p.voyageDiff >= 0 && p.voyageDiff < DIFF_COUNT) diff_ = p.voyageDiff;
    if (difficulties && p.freeDiff >= 0 && p.freeDiff < DIFF_COUNT) freeDiff_ = p.freeDiff;
    if (p.freeLevel >= 1) setFreeLevel(p.freeLevel);
    if (p.freeMode >= 0 && p.freeMode < FREE_MODE_COUNT) freeMode_ = p.freeMode;
    if (!p.oneWorld.empty()) one_ = worlds::present(p.oneWorld);
    oneVariant_ = p.oneVariant.empty() ? "" : worlds::present(one_ + ":" + p.oneVariant).substr(one_.size() + 1);
    const auto ids = [](const std::string& list) {
        std::set<std::string> out;
        for (size_t a = 0; a < list.size();) {
            const size_t b = std::min(list.find(',', a), list.size());
            if (b > a) out.insert(worlds::present(list.substr(a, b - a)));
            a = b + 1;
        }
        return out;
    };
    for (size_t i = 0; i < leftOut_.size(); i++) {
        leftOut_[i] = {ids(p.worldsOff[i]), ids(p.variantsOff[i])};
        bool any = false;
        for (int u = 0; u < worlds::count(); u++) any = any || (!worlds::entry(u).hidden && !leftOut_[i].worlds.count(worlds::id(u)));
        if (!any) leftOut_[i].worlds.clear(); // (none left that this version has: all of them)
    }
    restoreOptions(p);
    if (!p.playlist.empty()) {
        const auto ch = plChoices();
        for (int i = 0; i < (int)ch.size(); i++)
            if (ch[i].url == p.playlist) plSel_ = i;
    }
}

// The mode a saved list is of: `name` the first's, `name`-1 the second's... (-1: another key).
static int modeOf(const std::string& key, const std::string& name) {
    if (key == name) return 0;
    for (int i = 1; i < FREE_MODE_COUNT; i++) if (key == name + "-" + std::to_string(i)) return i;
    return -1;
}

// One "key<TAB>value" per line (one of another version of the game, voyage-stage or menu-theme, is passed over).
bool Menu::loadPlace(const std::string& path, Place& p) {
    std::ifstream f(path); // (lines of any length: the variants left out are many)
    if (!f) return false;
    std::array<bool, FREE_MODE_COUNT> ownWorlds{}, ownVariants{};
    for (std::string l; std::getline(f, l);) {
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        const size_t tab = l.find('\t');
        if (tab == std::string::npos) continue;
        const std::string k = l.substr(0, tab), v = l.substr(tab + 1);
        if (k == "title") p.titleItem = std::atoi(v.c_str());
        else if (k == "voyage-difficulty") p.voyageDiff = std::atoi(v.c_str());
        else if (k == "free-difficulty") p.freeDiff = std::atoi(v.c_str());
        else if (k == "free-level") p.freeLevel = std::atoi(v.c_str());
        else if (k == "free-mode") p.freeMode = std::atoi(v.c_str());
        else if (k == "nonstop-world") p.oneWorld = v;
        else if (k == "nonstop-variant") p.oneVariant = v;
        // (the first mode's under the names older versions read too, the worlds' old one; the others' with their number after)
        else if (const int i = modeOf(k, "free-variants-off"); i >= 0) { p.variantsOff[(size_t)i] = v; ownVariants[(size_t)i] = true; }
        else if (const int j = modeOf(k, "free-universes-off"); j >= 0) { p.worldsOff[(size_t)j] = v; ownWorlds[(size_t)j] = true; }
        else if (k == "free-playlist") p.playlist = v;
        else if (k == "voyage") p.voyage = v;
        else if (k == "menu-music") p.music = std::atoi(v.c_str());
        else if (k == "menu-sounds") p.sounds = std::atoi(v.c_str());
        else if (k == "graphics-aa") p.graphics.aa = std::clamp(std::atoi(v.c_str()), 0, gfx::AA_COUNT - 1);
        else if (k == "graphics-shadows") p.graphics.shadows = std::clamp(std::atoi(v.c_str()), 0, 2);
        else if (k == "graphics-effects") p.graphics.effects = std::clamp(std::atoi(v.c_str()), 0, 2);
        else if (k == "graphics-resolution") p.graphics.resolution = std::clamp(std::atoi(v.c_str()), 0, 3);
        else if (k == "well-shake") p.shake = std::clamp(std::atoi(v.c_str()), 0, WellShake::LEVELS - 1);
        else if (k == "drop-frame") p.dropFrame = std::clamp(std::atoi(v.c_str()), -1, 1);
        else if (k == "drop-blocks") p.dropBlocks = std::clamp(std::atoi(v.c_str()), -1, 1);
        else if (k == "shake-beats") p.beatShake = std::clamp(std::atoi(v.c_str()), 0, 2);
        else if (k == "menu-light") p.light = std::atoi(v.c_str()) != 0;
        else if (k == "stats") p.stats = std::atoi(v.c_str()) != 0;
        else if (k == "frame-rate") p.rate = std::clamp(std::atoi(v.c_str()), 0, RATES - 1);
        else if (k == "handling-das") p.handling.das = std::atoi(v.c_str());
        else if (k == "handling-arr") p.handling.arr = std::atoi(v.c_str());
        else if (k == "handling-dcd") p.handling.dcd = std::atoi(v.c_str());
        else if (k == "handling-lcd") p.handling.lcd = std::atoi(v.c_str());
        else if (k == "handling-sdf") p.handling.sdf = std::atoi(v.c_str());
        else if (k == "graphics-gpu") p.graphics.gpu = std::clamp(std::atoi(v.c_str()), 0, 2);
    }
    for (size_t i = 1; i < FREE_MODE_COUNT; i++) { // (a file from when the modes shared them: each starts with those)
        if (!ownWorlds[i]) p.worldsOff[i] = p.worldsOff[0];
        if (!ownVariants[i]) p.variantsOff[i] = p.variantsOff[0];
    }
    p.handling.clamp();
    return true;
}

bool Menu::savePlace(const std::string& path, const Place& p) {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    const std::string tmp = path + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "w");
    if (!f) return false;
    std::fprintf(f, "# Refall: where the menu was (SAVE SLOTS > ERASE forgets it)\ntitle\t%d\nvoyage-difficulty\t%d\n"
                    "free-difficulty\t%d\nfree-mode\t%d\nnonstop-world\t%s\nnonstop-variant\t%s\nfree-variants-off\t%s\nfree-universes-off\t%s\nfree-level\t%d\nfree-playlist\t%s\nvoyage\t%s\nmenu-music\t%d\nmenu-sounds\t%d\n"
                    "graphics-aa\t%d\ngraphics-shadows\t%d\ngraphics-effects\t%d\ngraphics-resolution\t%d\ngraphics-gpu\t%d\n"
                    "handling-das\t%d\nhandling-arr\t%d\nhandling-dcd\t%d\nhandling-sdf\t%d\nhandling-lcd\t%d\nwell-shake\t%d\nshake-beats\t%d\ndrop-frame\t%d\ndrop-blocks\t%d\nmenu-light\t%d\nstats\t%d\n",
                 p.titleItem, p.voyageDiff, p.freeDiff, std::max(0, p.freeMode), p.oneWorld.empty() ? "vanilla" : p.oneWorld.c_str(), p.oneVariant.c_str(), p.variantsOff[0].c_str(), p.worldsOff[0].c_str(), p.freeLevel, p.playlist.c_str(), p.voyage.c_str(), p.music < 0 ? 1 : p.music, p.sounds < 0 ? 1 : p.sounds,
                 p.graphics.aa, p.graphics.shadows, p.graphics.effects, p.graphics.resolution, p.graphics.gpu,
                 p.handling.das, p.handling.arr, p.handling.dcd, p.handling.sdf, p.handling.lcd, p.shake < 0 ? (int)WellShake::MEDIUM : p.shake, p.beatShake < 0 ? WellShake::BEATS : p.beatShake, p.dropFrame, p.dropBlocks, p.light > 0 ? 1 : 0, p.stats > 0 ? 1 : 0);
    if (p.rate >= 0) std::fprintf(f, "frame-rate\t%d\n", p.rate);
    for (size_t i = 1; i < FREE_MODE_COUNT; i++) std::fprintf(f, "free-universes-off-%d\t%s\nfree-variants-off-%d\t%s\n", (int)i, p.worldsOff[i].c_str(), (int)i, p.variantsOff[i].c_str());
    std::fclose(f);
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

void Menu::setFreeLevel(int level, bool focus) {
    for (int i = 0; i < FREE_LEVEL_COUNT; i++)
        if (std::abs(FREE_LEVELS[i] - level) < std::abs(FREE_LEVELS[lvlSel_] - level)) lvlSel_ = i;
    if (focus) freeRow_ = FR_LEVEL;
}

void Menu::resetPlace() {
    titleItem_ = TI_VOYAGE;
    freeDiff_ = DIFF_NORMAL;
    diff_ = DIFF_NORMAL;
    level_ = 0;
    levelPlaced_ = false;
    freeRow_ = lvlSel_ = 0;
    freeMode_ = FREE_JOURNEY;
    leftOut_ = {};
    one_ = "vanilla";
    oneVariant_.clear();
    worldSel_ = 0;
    plSel_ = 0; // (the chillout playlist, free play's default)
    voyageLevel_.clear();
}

MenuLook& Menu::look() {
    if (!look_) look_ = std::make_shared<MenuLook>(*this);
    return *look_;
}

// The Voyage: left / right a level, up / down (or the bumpers, Page Up / Down) the whole of it and back, there ten levels
// at a time; Space the next difficulty, End the level to beat, OK a run from the level chosen.
void Menu::updateVoyage(const Input& in, Choice& ch) {
    const int n = camp_ ? camp_->levels() : 0;
    const bool ok = in.pressed(A_UI_OK), back = in.pressed(A_UI_BACK);
    if (n <= 0) { if (back) open(voyages_ ? VOYAGES : TITLE); return; }
    const int next = progress_ ? std::clamp(progress_->nextLevel(diff_), 0, n - 1) : 0;
    if (!levelPlaced_) { level_ = next; levelPlaced_ = true; }
    MenuLook& l = look();
    int to = std::clamp(level_, 0, n - 1) + in.repeatSteps(A_UI_RIGHT) - in.repeatSteps(A_UI_LEFT);
    const int page = (in.pressed(A_UI_NEXT) ? 1 : 0) - (in.pressed(A_UI_PREV) ? 1 : 0);
    const bool wide = in.pressed(A_UI_UP) || in.pressed(A_UI_DOWN) || page, toBeat = in.pressed(A_UI_BEAT) || in.pressed(A_UI_LAST);
    if (l.opening()) { // (any key cuts it short, and does its own work too, but OK's, for the level it plays, and up's)
        if (!back && (ok || wide || to != level_ || toBeat || in.pressed(A_UI_ALT))) {
            l.setWide(false);
            wideHeld_ = true;
            if (ok || wide) return;
        }
    } else if (l.wide()) {
        if (ok || back) { l.setWide(false); return; }
        if (!in.down(A_UI_UP) && !in.down(A_UI_DOWN)) wideHeld_ = false;
        // (up: further on)
        to += (page + (wideHeld_ ? 0 : in.repeatSteps(A_UI_UP) - in.repeatSteps(A_UI_DOWN))) * MenuLook::WIDE_STEP;
    } else if (wide && n > 1) {
        l.setWide(true);
        wideHeld_ = true;
        return;
    }
    if (toBeat) to = next;
    else if (in.pressed(A_UI_ALT)) diff_ = (diff_ + 1) % DIFF_COUNT;
    level_ = std::clamp(to, 0, n - 1);
    if (ok) {
        okAt_ = time_;
        ch.kind = Choice::PLAY_CAMPAIGN;
        ch.level = level_;
        ch.difficulty = diff_;
    } else if (back) open(voyages_ ? VOYAGES : TITLE);
}

// ---- the sounds

Menu::Focus Menu::focus() {
    Focus f{screen_, 0, 0, 0, 0, false};
    switch (screen_) {
    case TITLE: f.row = titleItem_; break;
    case OPTIONS: f.row = optSel_; break;
    case MENU: f.row = menuSel_; f.value = (music_ ? 1 : 0) + (sounds_ ? 2 : 0) + 4 * (light_ ? 1 : 0); break;
    case SLOTS: f.step = slotConfirm_ ? 1 : 0; f.col = slotConfirm_ ? optYes_ : slotSel_; break;
    case GRAPHICS: f.row = gfxSel_; f.value = gfx_.aa + 8 * (gfx_.shadows + 8 * (gfx_.effects + 8 * (gfx_.resolution + 8 * (gfx_.gpu + 8 * (stats_ + 2 * rate_))))); break;
    case EXPERIENCE: f.row = xpSel_; f.value = shake_ + 8 * (beatShake_ + 8 * (dropFrame() + 8 * dropBlocks())); break;
    case HANDLING:
        f.step = trying_ ? 1 : 0;
        f.row = hdSel_;
        f.value = hdSel_ < Handling::ROWS ? (int)std::lround(hd_.place((Handling::Row)hdSel_) * 400.f) : hd_.das + 401 * (hd_.arr + 101 * (hd_.dcd + 7 * hd_.sdf)) + 397 * hd_.lcd;
        break;
    case GAMEPAD: f.row = padSel_; break;
    case FREE: f.step = editing_ ? 1 : diffIn_ ? 2 : 0; f.row = freeRow_; f.value = freeRow_ == FR_MODE ? freeMode_ : freeRow_ == FR_DIFFICULTY ? freeDiff_ : freeRow_ == FR_PLAYLIST ? plSel_ : lvlSel_; break;
    case WORLDS: f.step = worldIn_ ? 1 : 0; f.col = worldSel_ + 1000 * (variantAt_ + 1); f.value = worldsOnCount() + 1000 * (int)variantsOff().size(); break;
    case CAMPAIGN: f.col = level_; f.value = diff_; f.wide = look().wide(); break;
    case VOYAGES: f.step = vStep_; f.row = vStep_ == 2 ? vRow_ : vSel_; f.value = vShuffle_ ? 1 : 0; break;
    case DEBRIEF: f.step = leaveT_ >= 0.f ? 1 : 0; f.col = debSel_; break;
    }
    return f;
}

// A level's note: up the scale through its zone, each zone starting a note above the one before, then back down, and so on.
int Menu::levelNote(int level) const {
    if (!camp_ || level < 0 || level >= camp_->levels()) return 0;
    const int z = camp_->zoneOf(level), up = z % 8;
    return (up > 4 ? 8 - up : up) + level - camp_->levelAt(z);
}

void Menu::sayChanges(const Focus& was, const Input& in, const Choice& c, bool refused) {
    using S = MenuSound;
    const Focus is = focus();
    const bool back = in.pressed(A_UI_BACK);
    if (c.kind == Choice::QUIT) return; // (the game is closing)
    if (was.screen == DEBRIEF) { // (its moments: sayDebrief)
        if (is.screen == DEBRIEF && is.step > was.step) say(debItems_[(size_t)debSel_].second.kind == Choice::NONE ? S::BACK : S::START);
        else if (is.screen == DEBRIEF && is.col != was.col) say(S::MOVE, 3 + is.col);
    } else if (c.kind == Choice::PLAY_FREE || c.kind == Choice::PLAY_CAMPAIGN) say(S::START);
    else if (c.kind != Choice::NONE) say(S::CONFIRM);
    else if (refused) say(S::REFUSED);
    else if (is == was) return;
    else if (is.screen != was.screen || is.step != was.step) // (a slot's question answered NO goes back too)
        say(back || is.screen == TITLE || (is.screen == SLOTS && is.step < was.step) ? S::BACK : S::CONFIRM);
    else if (is.wide != was.wide) { // (not as the Voyage opens on it: that is the key's that opened it)
        if (!is.wide) say(S::DIVE);
        else if (!look().opening()) say(S::WIDE);
    }
    else if (is.screen == MENU && is.value != was.value) say(is.value > was.value ? S::ON : S::OFF);
    else if (is.screen == WORLDS && is.value != was.value) say(is.value > was.value ? S::ON : S::OFF);
    else if (is.screen == WORLDS && is.col != was.col) { // (up the scale and down again, along the rows)
        const int k = is.col % 14;
        say(S::MOVE, k > 7 ? 14 - k : k);
    }
    else if (is.screen == VOYAGES && is.value != was.value) say(is.value ? S::ON : S::OFF);
    else if (is.row != was.row) say(S::MOVE, 5 - is.row); // (the higher, the higher)
    else if (is.screen == CAMPAIGN && is.col != was.col) {
        if (wideSeen_ < 0) return; // (its first frame puts it on the level to beat)
        // (a long jump: its place along the voyage)
        const bool far = std::abs(is.col - was.col) > 4;
        say(S::MOVE, far ? (is.col * (S::NOTES - 1) + camp_->levels() / 2) / std::max(1, camp_->levels() - 1) : levelNote(is.col));
    }
    else if (is.col != was.col) say(S::MOVE, 2 + 2 * is.col);
    else if (is.value != was.value) {
        int v = is.value;
        if (is.screen == GRAPHICS || is.screen == EXPERIENCE)
            for (int i = 0; i < is.row; i++) v /= 8;
        say(S::VALUE, 2 + v % 8);
    }
}

// ---- touched

Action Menu::tap(float x, float y) {
    aimed_ = -1;
    if (introT_ >= 0.f || msgT_ > 0.f || noteT_ > 0.f) return A_UI_OK; // (anywhere: on)
    const Target* best = nullptr;
    float least = 1e9f;
    for (const Target& t : targets_) { // the one under the finger, else the nearest within its breadth
        const float dx = std::max({t.x0 - x, 0.f, x - t.x1}), dy = std::max({t.y0 - y, 0.f, y - t.y1}), half = 0.5f * FINGER * touch_;
        if (std::fabs(x - 0.5f * (t.x0 + t.x1)) > std::max(half, 0.5f * (t.x1 - t.x0)) || std::fabs(y - 0.5f * (t.y0 + t.y1)) > std::max(half, 0.5f * (t.y1 - t.y0))) continue;
        // (among round things, the levels' planets: the nearest centre)
        const float d = t.what == T_LEVEL ? std::hypot(x - 0.5f * (t.x0 + t.x1), y - 0.5f * (t.y0 + t.y1)) : std::hypot(dx, dy);
        if (d <= least) { least = d; best = &t; } // (of two under it, the last drawn: a button on its card)
    }
    if (!best) return screen_ == DEBRIEF ? A_UI_ALT : A_COUNT; // (the debrief: all of it told at once)
    aimed_ = best->what;
    aimedAt_ = best->i;
    switch (best->what) {
    case T_BACK:
        if (trying()) { trying_ = false; return A_COUNT; } // (B turns the pieces there)
        return A_UI_BACK;
    case T_WIDE: return A_UI_UP;
    case T_TO_BEAT: case T_ALL: return A_UI_LAST;
    case T_ALONE: return A_UI_ALT;
    case T_VARIANTS: return A_UI_MORE;
    case T_LESS: return A_UI_LEFT;
    case T_MORE: return A_UI_RIGHT;
    case T_WORLD: return aimedAt_ == worldSel_ ? A_UI_OK : A_COUNT; // (once to choose it, again to switch it)
    case T_DIFFICULTY: return aimedAt_ == diff_ ? A_UI_ALT : A_COUNT; // (the one chosen: the next)
    case T_SLOT: return slots_ && aimedAt_ != slots_->active() ? A_UI_OK : A_COUNT;
    case T_FREE: case T_VARIANT: return A_COUNT; // (chosen, no more)
    case T_LEVEL: return aimedAt_ == level_ && !look().wide() ? A_UI_OK : A_COUNT; // (once to choose it, again to play)
    default: return A_UI_OK;
    }
}

// What was tapped becomes what is chosen, as the arrow keys would have.
void Menu::applyAim() {
    if (aimed_ < 0) return;
    const int i = aimedAt_;
    switch ((What)std::exchange(aimed_, -1)) {
    case T_ROW:
        if (screen_ == TITLE) titleItem_ = i;
        else if (screen_ == OPTIONS) optSel_ = i;
        else if (screen_ == GAMEPAD) padSel_ = i;
        else if (screen_ == GRAPHICS) gfxSel_ = i;
        else if (screen_ == EXPERIENCE) xpSel_ = i;
        else if (screen_ == MENU) menuSel_ = i;
        else if (screen_ == HANDLING) hdSel_ = i;
        else if (screen_ == FREE) { freeRow_ = i; diffIn_ = false; }
        break;
    case T_PLAY: if (screen_ == FREE) { freeRow_ = FR_MODE; diffIn_ = false; } break; // (OK on the worlds' row opens them)
    case T_FREE:
        freeRow_ = i / 16;
        (freeRow_ == FR_MODE ? freeMode_ : freeRow_ == FR_DIFFICULTY ? freeDiff_ : lvlSel_) = i % 16;
        if (freeRow_ == FR_LEVEL && !diffIn_) freeRow_ = FR_DIFFICULTY; // (set by the finger, its frame not entered)
        else if (freeRow_ == FR_MODE) diffIn_ = false;
        break;
    case T_SLOT: slotSel_ = i; slotConfirm_ = false; break;
    case T_ERASE: slotSel_ = slots_ ? slots_->active() : 0; break;
    case T_YES: optYes_ = 1; break;
    case T_NO: optYes_ = 0; break;
    case T_DIFFICULTY: if (i != diff_) diff_ = i; break;
    case T_LEVEL:
        if (look().wide()) look().setWide(false); // (down to it)
        level_ = i;
        break;
    case T_CHOICE: if (leaveT_ < 0.f) debSel_ = i; break;
    case T_WORLD: worldSel_ = i; worldIn_ = false; break;
    case T_VARIANT: variantAt_ = i; switchVariant(worldSel_, i); break;
    case T_LESS: case T_MORE: hdSel_ = i; break;
    case T_PRESET: hdSel_ = HD_RESET; hdTo_ = i; break;
    default: break;
    }
}

int Menu::drag(float dx) {
    if (screen_ != CAMPAIGN || (look().wide() && !look().opening())) { dragged_ = 0.f; return 0; }
    dragged_ -= dx; // (the way slides with the finger: to the left, further on)
    const float step = FINGER * touch_;
    const int n = step > 0.f ? (int)(dragged_ / step) : 0;
    dragged_ -= (float)n * step;
    return n;
}

Action Menu::pinch(int way) {
    if (screen_ != CAMPAIGN || !way || look().opening()) return A_COUNT;
    return way < 0 && !look().wide() ? A_UI_UP : way > 0 && look().wide() ? A_UI_OK : A_COUNT;
}

Menu::Choice Menu::update(const Input& in, float dt) {
    heard_.clear();
    Focus was = focus();
    if (screen_ == CAMPAIGN && wideSeen_ >= 0) was.wide = wideSeen_ != 0;
    applyAim();
    const float noted = noteT_, told = debT_;
    const bool bad = plMsgBad_ && !plMsg_.empty();
    const Choice c = step(in, dt);
    // refused: nothing to do (NOTHING TO ERASE), a playlist that can't be read
    const bool nothing = noteT_ > noted && c.kind == Choice::NONE, unread = plMsgBad_ && !plMsg_.empty() && !bad && vDelete_.empty();
    sayChanges(was, in, c, std::exchange(refusedNow_, false) || nothing || unread);
    wideSeen_ = was.screen == CAMPAIGN && screen_ == CAMPAIGN ? (look().wide() ? 1 : 0) : -1;
    if (screen_ == DEBRIEF && was.screen == DEBRIEF && leaveT_ < 0.f) sayDebrief(told, debT_);
    return c;
}

Menu::Choice Menu::step(const Input& in, float dt) {
    time_ += dt;
    noteT_ = std::max(0.f, noteT_ - dt);
    enterT_ += dt;
    if (Choice r; updateDebrief(in, dt, r)) return r;
    // a playlist being read: its result
    if (fetch_.valid() && fetch_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const Fetched r = fetch_.get();
        if (r.ok && playlists_) {
            playlists_->use({r.url, r.title, r.count, 0});
            playlists_->save();
            const auto ch = plChoices();
            for (int i = 0; i < (int)ch.size(); i++)
                if (ch[i].url == r.url) plSel_ = i;
            editing_ = false;
            char b[160];
            std::snprintf(b, sizeof(b), "%s: %d SONGS", asciiFold(r.url == DEFAULT_PLAYLIST ? std::string(GAME_TITLE) + " playlist" : r.title).c_str(), r.count);
            plMsg_ = b;
            plMsgBad_ = false;
        } else {
            plMsg_ = r.error;
            plMsgBad_ = true;
        }
    }
    // a custom voyage's playlist being read: on to its name
    if (vFetch_.valid() && vFetch_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const VFetched r = vFetch_.get();
        if (r.ok) {
            vUrl_ = r.url;
            vEntries_ = r.entries;
            vStep_ = 2;
            vRow_ = 0; // (the focus on the name)
            editText_ = asciiFold(r.title);
            if (editText_.size() > 60) editText_.resize(60);
            char b[160];
            const int n = std::min((int)r.entries.size(), VoyageStore::MAX_SONGS);
            if ((int)r.entries.size() > n) std::snprintf(b, sizeof(b), "%d OF ITS %d SONGS", n, (int)r.entries.size());
            else std::snprintf(b, sizeof(b), "%d SONG%s", n, n == 1 ? "" : "S");
            plMsg_ = b;
            plMsgBad_ = false;
        } else {
            plMsg_ = r.error;
            plMsgBad_ = true;
        }
    }
    Choice ch;
    auto steps = [&](Action a) { return in.repeatSteps(a); };
    const int dy = steps(A_UI_DOWN) - steps(A_UI_UP), dx = steps(A_UI_RIGHT) - steps(A_UI_LEFT);
    const bool ok = in.pressed(A_UI_OK), back = in.pressed(A_UI_BACK);
    if (introT_ >= 0.f) { // the opening: no menu yet (a key hurries it)
        introT_ += dt;
        if (ok || back || dx || dy) introT_ = std::max(introT_, INTRO_END - 0.6f);
        if (introT_ >= INTRO_END) introT_ = -1.f;
        else return ch;
    }
    if (msgT_ > 0) {
        msgT_ = std::max(0.f, msgT_ - dt);
        if (msgT_ < 4.2f && (ok || back || dx || dy)) { msgT_ = 0; return ch; } // a key dismisses the message
        if (msgT_ > 0) return ch;
    }
    switch (screen_) {
    case TITLE:
        titleItem_ = (titleItem_ + dy + TITLE_ITEMS * 8) % TITLE_ITEMS;
        if (ok) {
            if (titleItem_ == TI_VOYAGE) open(voyages_ && !newcomer() ? VOYAGES : CAMPAIGN);
            else if (titleItem_ == TI_FREE) open(FREE);
            else if (titleItem_ == TI_SLOTS) open(SLOTS);
            else if (titleItem_ == TI_OPTIONS) open(OPTIONS);
            else ch.kind = Choice::QUIT;
        }
        if (back && TI_QUIT >= 0) titleItem_ = TI_QUIT; // (never quits by itself: it goes to QUIT, to be confirmed)
        break;
    case OPTIONS:
        if (noteT_ > 0.f) { if (ok || back || dx || dy) noteT_ = 0.f; break; } // (a key: back to the rows)
        optSel_ = (optSel_ + dy + optionItems() * 8) % optionItems();
        if (ok && optSel_ == 0) open(GAMEPAD);
        else if (ok && optSel_ == 1) open(HANDLING);
        else if (ok && optSel_ == 2) open(GRAPHICS);
        else if (ok && optSel_ == 3) open(EXPERIENCE);
        else if (ok && optSel_ == 4) open(MENU);
#ifdef REFALL_WEB
        else if (ok && optSel_ == 5) web::checkUpdate();
#endif
        if (back && overGame_) optLeft_ = true;
        else if (back) open(TITLE);
        break;
    case SLOTS: {
        if (noteT_ > 0.f) { if (ok || back || dx || dy) noteT_ = 0.f; break; }
        if (slotConfirm_) { // are you sure? YES / NO
            if (dx || dy) optYes_ = 1 - optYes_;
            if (ok && optYes_) { ch.kind = Choice::SLOT_ERASE; ch.slot = slotSel_; }
            if (ok || back) slotConfirm_ = false;
            break;
        }
        if (!slots_) { if (back) open(TITLE); break; }
        if (back) { open(TITLE); break; }
        // the focus from card to card (upright, they are one under another); OK on another slot puts it in use, on the
        // one in use erases it
        slotSel_ = std::clamp(slotSel_ + dx + (portrait_ ? dy : 0), 0, SaveSlots::COUNT - 1);
        if (!ok) break;
        if (slotSel_ != slots_->active()) { ch.kind = Choice::SLOT_USE; ch.slot = slotSel_; }
        else if (slotSel_ >= (int)slotSum_.size() || slotSum_[slotSel_].empty) note(SLOTS, "NOTHING TO ERASE");
        else { slotConfirm_ = true; optYes_ = 0; }
        break;
    }
    case GRAPHICS: {
        if (noteT_ > 0.f) { if (ok || back || dx || dy) noteT_ = 0.f; break; }
        const int items = GFX_ITEMS + rates();
        gfxSel_ = (gfxSel_ + dy + items * 8) % items;
        // left / right (or OK, forward) through the row's values
        const int step = dx != 0 ? dx : ok ? 1 : 0;
        if (step) {
            static const int COUNT[] = {gfx::AA_COUNT, 3, 3, 4, 3, 2, RATES};
            int* v[] = {&gfx_.aa, &gfx_.shadows, &gfx_.effects, &gfx_.resolution, &gfx_.gpu, &stats_, &rate_};
            *v[gfxSel_] = (*v[gfxSel_] + step + COUNT[gfxSel_]) % COUNT[gfxSel_];
            if (v[gfxSel_] == &rate_) rateChosen_ = rate_;
        }
        if (back) { open(OPTIONS); optSel_ = 2; }
        break;
    }
    case EXPERIENCE: {
        xpSel_ = (xpSel_ + dy + XP_ITEMS * 8) % XP_ITEMS;
        const int step = dx != 0 ? dx : ok ? 1 : 0;
        if (step && xpSel_ == 0) shake_ = (shake_ + step + WellShake::LEVELS) % WellShake::LEVELS;
        else if (step && xpSel_ == 1) beatShake_ = (beatShake_ + step + 3) % 3;
        else if (step && xpSel_ == 2) dropFrame_ = !dropFrame();
        else if (step) dropBlocks_ = !dropBlocks();
        if (back) { open(OPTIONS); optSel_ = 3; }
        break;
    }
    case MENU:
        menuSel_ = (menuSel_ + dy + MENU_ITEMS * 8) % MENU_ITEMS;
        if (ok || dx) { // (at once, no question)
            bool& on = menuSel_ == 0 ? music_ : menuSel_ == 1 ? sounds_ : light_;
            on = !on;
        }
        if (back) { open(OPTIONS); optSel_ = 4; }
        break;
    case HANDLING: updateHandling(in, dx, dy, dt); break;
    case GAMEPAD:
        if (input_ && input_->remapping()) break; // (its keys are the app's: Esc cancels, Space skips)
        if (noteT_ > 0.f) { if (ok || back || dx || dy) noteT_ = 0.f; break; }
        padSel_ = (padSel_ + dy + PAD_ITEMS * 8) % PAD_ITEMS;
        if (ok) ch.kind = padSel_ == 0 ? Choice::PAD_REMAP : Choice::PAD_DEFAULT;
        if (back) { open(OPTIONS); optSel_ = 0; }
        break;
    case FREE: updateFree(in, dx, dy, ch); break;
    case WORLDS: updateWorlds(in, dx, dy, dt); break;
    case CAMPAIGN: updateVoyage(in, ch); break;
    case VOYAGES: {
        if (!voyages_) { if (back) open(TITLE); break; }
        auto type = [&](size_t max) {
            editText_ += in.typed();
            if (in.pressed(A_UI_PASTE))
                for (char c : in.clipboard())
                    if (c >= 32 && c < 127) editText_ += c;
            for (int i = 0; i < in.repeatSteps(A_UI_ERASE) && !editText_.empty(); i++) editText_.pop_back();
            if (editText_.size() > max) editText_.resize(max);
        };
        const bool esc = in.pressed(A_UI_BACK) && !in.down(A_UI_ERASE);
        if (vStep_ == 1) { // the playlist's link
            if (!vFetch_.valid()) {
                type(300);
                if (in.pressed(A_UI_ENTER)) {
                    std::string err;
                    const std::string url = normalizePlaylistInput(editText_, &err);
                    if (url.empty()) { plMsg_ = err; plMsgBad_ = true; }
                    else {
                        vLink_ = editText_;
                        plMsg_ = "READING THE PLAYLIST...";
                        plMsgBad_ = false;
                        vFetch_ = std::async(std::launch::async, [url]() {
                            VFetched f;
                            f.url = url;
                            f.entries = resolveYoutube(url, true); // (with the lengths: no song over 10 minutes)
                            if (f.entries.empty()) { f.error = "Couldn't read it: offline, private, or empty?"; return f; }
                            f.title = url == DEFAULT_PLAYLIST ? std::string(GAME_TITLE) : youtubeTitle(url);
                            if (f.title.empty()) f.title = playlistIdOf(url).empty() ? "My voyage" : "Playlist " + playlistIdOf(url);
                            f.ok = true;
                            return f;
                        });
                    }
                }
                if (esc) { vStep_ = 0; editing_ = false; plMsg_.clear(); }
            }
            break;
        }
        if (vStep_ == 2) { // its name, and the songs' order: up / down the focus, Space ticks the checkbox
            if (dy) vRow_ = std::clamp(vRow_ + dy, 0, 1);
            if (vRow_ == 0) type(60);
            else if (in.pressed(A_UI_ALT)) vShuffle_ = !vShuffle_;
            std::string name = editText_;
            while (!name.empty() && name.back() == ' ') name.pop_back();
            while (!name.empty() && name[0] == ' ') name.erase(0, 1);
            if (in.pressed(A_UI_ENTER) && !name.empty()) {
                std::string err;
                const std::string id = voyages_->create(name, vUrl_, vEntries_, std::random_device{}() ^ ((uint64_t)std::random_device{}() << 32), &err,
                                                        vShuffle_);
                if (id.empty()) { plMsg_ = err; plMsgBad_ = true; }
                else {
                    vStep_ = 0;
                    editing_ = false;
                    plMsg_.clear();
                    vEntries_.clear();
                    enterVoyage(id);
                }
            } else if (esc) { vStep_ = 1; editText_ = vLink_; plMsg_.clear(); }
            break;
        }
        const auto& vs = voyages_->list();
        const int nCards = (int)vs.size() + 2; // the main voyage first, then the player's, then "add a playlist"
        const int was = vSel_;
        vSel_ = std::clamp(vSel_ + dy, 0, nCards - 1);
        if (vSel_ != was) { vDelete_.clear(); plMsg_.clear(); }
        if (in.pressed(A_UI_DELETE) && vSel_ >= 1 && vSel_ <= (int)vs.size()) {
            const CustomVoyage v = vs[vSel_ - 1];
            if (vDelete_ != v.id) { // once more to delete it (its progress goes with it)
                vDelete_ = v.id;
                plMsg_ = "DEL AGAIN TO DELETE " + asciiFold(v.title);
                plMsgBad_ = true;
            } else {
                if (voyageId_ == v.id) selectVoyage("");
                voyageLevel_.erase(v.id);
                voyages_->remove(v.id);
                if (vSel_ < (int)vProg_.size()) vProg_.erase(vProg_.begin() + vSel_);
                vDelete_.clear();
                plMsg_ = "DELETED " + asciiFold(v.title);
                plMsgBad_ = false;
                vSel_ = std::min(vSel_, (int)voyages_->list().size() + 1);
            }
        }
        if (ok) {
            if (vSel_ == nCards - 1) { vStep_ = 1; editing_ = true; editText_.clear(); plMsg_.clear(); }
            else enterVoyage(vSel_ == 0 ? std::string() : std::string(vs[vSel_ - 1].id)); // (a copy: opening it reorders the list)
        }
        if (back) open(TITLE);
        break;
    }
    case DEBRIEF: break; // (updateDebrief)
    }
    return ch;
}

// Nothing beaten yet and no voyage of one's own: VOYAGE goes straight to level 1 (Esc from there: the voyages).
bool Menu::newcomer() const {
    if (!progress_ || !voyages_ || !voyages_->list().empty() || !voyageId_.empty()) return false;
    for (int l = 0; camp_ && l < camp_->levels(); l++)
        for (int d = 0; d < DIFF_COUNT; d++)
            if (progress_->levelBeaten(l, d)) return false;
    return true;
}

// ---- drawing

void Menu::render(int w, int h) {
    fw_ = (float)w;
    fh_ = (float)h;
    portrait_ = h > w;
    const float area = portrait_ ? layout::areaH((float)h) : (float)h; // (over the touch pad)
    pk_ = uprightUnit((float)w, area);
    ph_ = area / pk_;
#ifdef REFALL_WEB
    pTop_ = 0.05f * ph_, pBottom_ = 0.97f * ph_; // (the page's button at the top; the touch pad is under that area)
#else
    pTop_ = 0.02f * ph_, pBottom_ = 0.98f * ph_;
#endif
    targets_.clear();
    if (screen_ == DEBRIEF) {
        drawDebrief(w, h);
        paint_.end();
        return;
    }
    paint_.begin(w, h);
    look().frame(w, h);
    drawMessage();
    drawEnterFade();
    paint_.end();
}

// The message over a screen (NO SONG), on the menu's ground.
void Menu::drawMessage() {
    if (msgT_ <= 0 || msg_.empty()) return;
    using F = Painter::Font;
    Painter& p = paint_;
    const float a = smoothstepf(0.f, 1.f, std::min(msgT_, 5.f - msgT_) * 3.f), u = portrait_ ? pk_ : std::min(fw_ / 1920.f, fh_ / 1080.f);
    const float cx = fw_ * 0.5f, cy = fh_ * 0.5f, room = fw_ - 160 * u;
    const auto fits = [&](F f, const std::string& s, float size, float track) { return size * std::min(1.f, room / std::max(1.f, p.width(f, s, size, track))); };
    p.rrect(0, 0, fw_, fh_, 0, tone(0x05040d, 0.92f * a), 0);
    p.text(F::JOSEFIN_LIGHT, msg_, cx, cy, fits(F::JOSEFIN_LIGHT, msg_, 120 * u, 0.2f), tone(msgBad_ ? 0xffcf6b : 0xffffff, a), 0, 0.2f);
    p.text(F::JOSEFIN, msgSub_, cx, cy + 90 * u, fits(F::JOSEFIN, msgSub_, 38 * u, 0.1f), tone(0xffffff, 0.9f * a), 0, 0.1f);
}

bool Menu::screenshot(const std::string& path, int w, int h) {
    std::vector<unsigned char> px((size_t)w * h * 3), flipped(px.size());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < h; y++) std::memcpy(&flipped[(size_t)y * w * 3], &px[(size_t)(h - 1 - y) * w * 3], (size_t)w * 3);
    return stbi_write_png(path.c_str(), w, h, 3, flipped.data(), w * 3) != 0;
}
