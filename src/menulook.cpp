// The menu's look (menulook.hpp): the view of its state, its words, the camera, and its screens but the Voyage's.
#include "menulook.hpp"
#include "layout.hpp"
#include "carddiff.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <initializer_list>
#include <utility>

#include "library.hpp"
#include "text.hpp"
#include "web.hpp"

namespace {
const Tone WHITE{0xffffff}, GOLD{0xffcf6b}, NIGHT{0x05070f}, GROUND{0x05040d};
constexpr float DIM = 0.62f; // (nothing written fainter than this)
} // namespace

MenuLook::MenuLook(Menu& menu) : m(menu), p(menu.paint_) {}

// ---- the view

std::vector<MenuLook::Row> MenuLook::rowsOf(Menu::Screen s) const {
    if (s == Menu::GAMEPAD) return {{"REMAP", "ASSIGN EACH BUTTON"}, {"RESTORE MAPPING", "RESET TO THE DEFAULT BUTTONS"}};
    if (s == Menu::GRAPHICS) {
        const gfx::Settings& g = m.gfx_;
        const bool ig = gfx::integrated();
        static const char* AA[] = {"AUTO", "MSAA 4X", "MSAA 2X", "FXAA", "OFF"};
        static const char* LEVEL[] = {"AUTO", "HIGH", "LOW"};
        static const char* RES[] = {"AUTO", "100%", "75%", "50%"};
        static const char* GPU[] = {"AUTO", "PERFORMANCE", "POWER SAVING"};
        auto a = [](const char* val, bool isAuto, const char* picked) { return std::string(val) + (isAuto ? std::string(" (") + picked + ")" : ""); };
        std::vector<Row> rows{{"ANTI-ALIASING", "SMOOTHER EDGES", a(AA[g.aa], g.aa == 0, ig ? "MSAA 2X" : "MSAA 4X")},
                {"SHADOWS", "SHADOW QUALITY", a(LEVEL[g.shadows], g.shadows == 0, ig ? "LOW" : "HIGH")},
                {"EFFECTS", "EFFECTS QUALITY", a(LEVEL[g.effects], g.effects == 0, ig ? "LOW" : "HIGH")},
#ifdef REFALL_WEB
                {"RESOLUTION", "IMAGE SHARPNESS", a(RES[g.resolution], g.resolution == 0, "ADAPTIVE")},
#else
                {"RESOLUTION", "IMAGE SHARPNESS", a(RES[g.resolution], g.resolution == 0, "100%")},
#endif
                {"GPU", "GRAPHICS CARD TO USE", GPU[g.gpu]},
                {"STATS", "SHOW THE FRAME RATE", m.stats_ ? "ON" : "OFF", !m.stats_}};
        static const char* RATE[] = {"60", "120 (TEST)", "UNLOCKED (TEST)"};
        if (Menu::rates()) rows.push_back({"FRAME RATE", "MAXIMUM FRAMES PER SECOND", RATE[m.rate_]});
        return rows;
    }
    if (s == Menu::EXPERIENCE) {
        static const char* SHAKE[] = {"OFF", "LOW", "MEDIUM", "HIGH"};
        static const char* BEATS[] = {"OFF", "EVERY BEAT", "EVERY 2 BEATS"};
        return {{"WELL SHAKE", "SHAKES WHEN PIECES LAND", SHAKE[m.shake_], m.shake_ == 0},
                {"SHAKE ON BEAT", "SHAKES DURING DROPS", BEATS[m.beatShake_], m.beatShake_ == 0 || m.shake_ == 0},
                {"DROP INDICATOR", "SHOWS WHEN A DROP IS COMING", m.dropFrame() ? "ON" : "OFF", !m.dropFrame()},
                {"DROP BLOCKS", "CHANGES BLOCK COLORS IN DROPS", m.dropBlocks() ? "ON" : "OFF", !m.dropBlocks()}};
    }
    if (s == Menu::MENU)
        return {{"MUSIC", "PLAY MUSIC IN THE MENU", m.music_ ? "ON" : "OFF", !m.music_},
                {"SOUNDS", "PLAY SOUNDS IN THE MENU", m.sounds_ ? "ON" : "OFF", !m.sounds_},
                {"COLORS", "DARK OR LIGHT THEME", m.light_ ? "LIGHT" : "DARK"}};
    std::vector<Row> rows{{"GAMEPAD", "REMAP THE BUTTONS"}, {"HANDLING", "TUNE HOW PIECES MOVE"}, {"GRAPHICS", "QUALITY AND PERFORMANCE"}, {"EXPERIENCE", "SHAKE AND DROP EFFECTS"},
            {"MENU", "MUSIC, SOUNDS AND COLORS"}};
#ifdef REFALL_WEB
    if (m.updates()) {
        static const char* SAYS[] = {"GET THE LATEST VERSION", "A NEW VERSION IS AVAILABLE", "CHECKING...", "YOU HAVE THE LATEST VERSION", "UPDATING, THE GAME WILL RESTART", "UPDATE FAILED, TRY AGAIN"};
        rows.push_back({"CHECK FOR UPDATE", SAYS[std::clamp(web::updateState(), 0, 5)]});
    }
#endif
    return rows;
}

void MenuLook::fill(int w, int h) {
    v.first = lastT_ < 0.f;
    v.dt = v.first ? 0.f : std::clamp(m.time_ - lastT_, 0.f, 0.1f);
    lastT_ = m.time_;
    v.t = m.time_;
    menuLight = v.first ? (m.light_ ? 1.f : 0.f) : std::clamp(menuLight + (m.light_ ? v.dt : -v.dt) / 0.35f, 0.f, 1.f);
    v.portrait = h > w;
    const Menu::Screen was = placeOf(v.screen);
    v.screen = m.screen_;
    if (placeOf(v.screen) != was || v.first) v.from = v.first ? placeOf(v.screen) : was;
    if (cut_) { v.from = placeOf(v.screen); cam_.set = cut_ = false; } // (at its place at once)
    v.intro = m.introT_ < 0.f ? 99.f : m.introT_;
    v.enter = m.enterT_;
    v.pad = m.input_ && m.input_->active() == Input::Gamepad;
    LEFT = v.portrait ? 0.f : std::round(layout::menuLeft * (float)w);
    U = v.portrait ? Menu::uprightUnit((float)w, layout::areaH((float)h)) : std::min(((float)w - LEFT) / 1920.f, (float)h / 1080.f);
    VW = ((float)w - LEFT) / U;
    VH = (float)h / U;
    TOP = v.portrait ? m.pTop_ : 0.f;
    BOT = v.portrait ? m.pBottom_ : VH;
    screenPlane();
    // the music (without any: a slow sway, so that nothing stands dead)
    const bool on = m.beat_ && !m.beat_->frames.empty() && m.music_ && m.beatGain_ > 0.f;
    float raw[MenuBeat::BANDS] = {};
    if (on) m.beat_->at(m.beatT_, raw);
    const float heard = ease(1, on ? std::min(1.f, m.beatGain_) : 0.f, 2.f);
    loud = 0.f;
    for (int i = 0; i < MenuBeat::BANDS; i++) {
        const float idle = 0.16f + 0.08f * std::sin(v.t * (0.5f + 0.07f * (float)i) + (float)i * 1.9f);
        band[i] = lerpf(idle, 0.1f + 0.9f * raw[i], heard);
        loud += band[i] / MenuBeat::BANDS;
    }
#ifdef REFALL_WEB
    v.titles = {"VOYAGE", "CUSTOM", "SAVE SLOTS", "OPTIONS"};
#else
    v.titles = {"VOYAGE", "CUSTOM", "SAVE SLOTS", "OPTIONS", "QUIT"};
#endif
    v.title = m.titleItem_;
    // the voyage
    v.voyage = m.voyageId_;
    v.diff = m.diff_;
    v.level = m.level_;
    v.press = v.t - m.okAt_;
    v.levels.clear();
    v.cleared = v.bestRun = 0;
    const Progress* pr = m.progress_;
    float slow = 1.f, fast = 1.f;
    if (m.camp_) carddiff::range(*m.camp_, v.diff, slow, fast);
    for (int i = 0; m.camp_ && i < m.camp_->levels(); i++) {
        const CampaignSong& g = m.camp_->level(i);
        Level l;
        l.world = worldName(g.world);
        const std::string t = asciiFold(g.title);
        const size_t cut = t.find(" - ");
        l.song = cut == std::string::npos ? t : t.substr(cut + 3);
        l.artist = cut == std::string::npos ? "" : t.substr(0, cut);
        l.cleared = pr && pr->levelBeaten(i, v.diff);
        if (l.cleared) { l.best = pr->levelBest(i, v.diff); v.cleared++; }
        l.speed = carddiff::levelSpeed(g, v.diff);
        l.heat = carddiff::share(l.speed, slow, fast);
        l.col = worldCol(l.world);
        v.levels.push_back(l);
    }
    v.level = std::clamp(v.level, 0, std::max(0, n() - 1));
    v.next = pr ? std::clamp(pr->nextLevel(v.diff), 0, std::max(0, n() - 1)) : 0;
    if (pr && n() > 0) {
        Level& l = v.levels[(size_t)v.next];
        l.next = !l.cleared;
        v.bestRun = pr->runBest(v.diff).score;
    }
    const int key = v.level * 8 + v.diff;
    v.levelAge = lastLevel_ == key || lastLevel_ < 0 ? v.levelAge + v.dt : 0.f;
    lastLevel_ = key;
    // the voyages
    v.voyages.clear();
    v.step = v.screen == Menu::VOYAGES ? m.vStep_ : 0;
    v.voyageSel = m.vSel_;
    if (m.voyages_) {
        auto card = [&](const std::string& name, int songs) {
            Card c;
            c.name = text::upper(asciiFold(name));
            c.songs = songs;
            if (v.voyages.size() < m.vProg_.size()) c.percent = m.vProg_[v.voyages.size()].percent();
            v.voyages.push_back(c);
        };
        card(GAME_TITLE, m.voyages_->main().levels());
        for (const CustomVoyage& cv : m.voyages_->list()) card(cv.title, cv.songs);
        Card add;
        add.name = "ADD A PLAYLIST";
        add.add = true;
        v.voyages.push_back(add);
    }
    // free play
    v.playlists.clear();
    v.playlistLocked = !m.playlists_;
    for (const PlaylistEntry& e : m.plChoices()) {
        Card c;
        c.name = text::upper(asciiFold(e.title.empty() ? e.url : e.title));
        c.songs = e.count;
        v.playlists.push_back(c);
    }
    if (m.playlists_) {
        Card add;
        add.name = "ADD ONE";
        add.add = true;
        v.playlists.push_back(add);
    }
    v.freeMode = m.freeMode_;
    for (int r = 0; r < Menu::FREE_ROWS; r++) v.freeShown[r] = m.freeRowShown(r);
    for (int q = 0; q < FREE_MODE_COUNT; q++) v.record[q] = m.records_ ? m.records_->best(q, m.freeDiff_) : 0;
    {
        const auto& ws = m.freeWorlds();
        v.worlds.resize(ws.size());
        v.worldsOn = 0;
        v.oneWorld = m.oneWorld();
        const int one = m.theOne();
        std::string alone;
        for (size_t i = 0; i < ws.size(); i++) {
            View::WorldItem& w = v.worlds[i];
            if (w.name.empty()) { // (once: they don't change)
                const WorldEntry& e = worlds::entry(ws[i].world);
                w.name = text::upper(e.name);
                w.col = palette(worldCol(w.name));
                w.face = ws[i].face;
            }
            w.on = v.oneWorld ? (int)i == one : m.worldOn((int)i);
            if (w.on) { v.worldsOn++; alone = w.name; }
        }
        const std::string all = std::to_string(ws.size());
        v.worldsState = v.oneWorld ? alone + (m.oneVariant_.empty() ? "" : "  " + m.oneVariant_) : v.worldsOn == (int)ws.size() ? "ALL " + all : v.worldsOn == 1 ? alone : std::to_string(v.worldsOn) + " OF " + all;
        v.world = m.worldSel_;
        v.worldIn = m.worldIn_;
        v.variantAt = m.variantAt_;
        v.variants.clear();
        for (int k = 0; !ws.empty() && k < (int)m.variantsOf(m.worldSel_).size(); k++) v.variants.push_back({m.variantsOf(m.worldSel_)[(size_t)k], m.variantOn(m.worldSel_, k)});
        v.anyVariant = v.oneWorld && m.worldSel_ == one && m.oneVariant_.empty();
        v.worldsNo = m.worldsNo_;
        v.worldAge = lastWorld_ == v.world ? v.worldAge + v.dt : 0.f;
        lastWorld_ = v.world;
    }
    v.freeDiff = m.freeDiff_;
    v.freeRow = m.freeRow_;
    v.diffIn = m.diffIn_;
    v.playlist = std::clamp(m.plSel_, 0, std::max(0, (int)v.playlists.size() - 1));
    v.freeLevel = m.freeDiff_ == DIFF_MASTER ? Menu::FREE_LEVEL_COUNT - 1 : m.lvlSel_; // (MASTER: the top one, no choice)
    v.hyperFrom = 99;
    if (const float from = Game::hyperdropFrom(m.freeDiff_); from > 0.f)
        for (int i = Menu::FREE_LEVEL_COUNT - 1; i >= 0; i--)
            if ((float)Menu::FREE_LEVELS[i] >= from) v.hyperFrom = i;
    // what is typed, what is said, the keys one wouldn't guess
    v.typing = m.editing_;
    v.text = m.editText_;
    v.msg = text::upper(m.plMsg_);
    v.msgBad = m.plMsgBad_;
    v.shuffle = m.vShuffle_;
    v.onShuffle = m.vStep_ == 2 && m.vRow_ == 1;
    const auto hint = [&](const char* keyName, const char* what) { v.hintKey = keyName; v.hint = what; };
    hint("", "");
    if (v.screen == Menu::FREE) {
        if (m.editing_) hint("CTRL+V", "PASTE");
        else if (m.freeRow_ == Menu::FR_PLAYLIST && m.plSel_ >= 3 && m.plSel_ + 1 < (int)v.playlists.size()) hint("DEL", "REMOVE");
    } else if (v.screen == Menu::VOYAGES) {
        if (v.step == 1) hint("CTRL+V", "PASTE");
        else if (v.step == 2) v.onShuffle ? hint("SPACE", v.shuffle ? "IN THE PLAYLIST'S ORDER" : "SHUFFLE") : hint("v", "SHUFFLE SONGS");
        else if (m.vSel_ >= 1 && m.vSel_ + 1 < (int)v.voyages.size()) hint("DEL", "DELETE");
    }
    // the options' pages
    v.rowsAge += v.dt;
    if (placeOf(v.screen) == Menu::OPTIONS) {
        if (rowsScreen_ != v.screen) v.rowsAge = 0.f;
        rowsScreen_ = v.screen;
    }
    v.rowsTitle = rowsScreen_ == Menu::GAMEPAD ? "GAMEPAD" : rowsScreen_ == Menu::GRAPHICS ? "GRAPHICS" : rowsScreen_ == Menu::EXPERIENCE ? "EXPERIENCE" : rowsScreen_ == Menu::MENU ? "MENU" : rowsScreen_ == Menu::HANDLING ? "HANDLING" : "OPTIONS";
    v.rows = rowsOf(rowsScreen_);
    v.row = rowsScreen_ == Menu::GAMEPAD ? m.padSel_ : rowsScreen_ == Menu::GRAPHICS ? m.gfxSel_ : rowsScreen_ == Menu::EXPERIENCE ? m.xpSel_ : rowsScreen_ == Menu::MENU ? m.menuSel_ : rowsScreen_ == Menu::HANDLING ? m.hdSel_ : m.optSel_;
    v.note.clear();
    if (v.screen == rowsScreen_) {
        if (m.noteT_ > 0.f) v.note = {m.note_};
        else if (v.screen == Menu::GAMEPAD && m.input_ && m.input_->remapping()) {
            const int st = m.input_->remapStep();
            v.note = {std::string("PRESS ") + Input::remapName(st),
                      std::string(Input::remapUse(st)) + "\t" + std::to_string(st + 1) + " / " + std::to_string(Input::REMAP_COUNT),
                      touch() ? "ON A GAMEPAD   TAP TO CANCEL" : m.input_->gamepadConnected() ? "SPACE SKIPS   ESC CANCELS" : "CONNECT A GAMEPAD   ESC CANCELS"};
        }
    }
    // the slots
    v.slots.clear();
    for (int i = 0; i < SaveSlots::COUNT; i++) {
        const SaveSlots::Summary sm = i < (int)m.slotSum_.size() ? m.slotSum_[(size_t)i] : SaveSlots::Summary{};
        Slot s;
        s.name = "SLOT " + std::to_string(i + 1);
        s.empty = sm.empty;
        s.inUse = m.slots_ && m.slots_->active() == i;
        s.percent = sm.percent();
        if (sm.score > 0) s.points = text::thousands((int)std::min<int64_t>(sm.score, 2000000000)) + " POINTS";
        if (sm.played > 0) {
            static const char* MON[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
            const std::time_t tt = (std::time_t)sm.played;
            if (const std::tm* lt = std::localtime(&tt))
                s.played = std::to_string(lt->tm_mday) + " " + MON[lt->tm_mon % 12] + " " + std::to_string(lt->tm_year + 1900);
        }
        v.slots.push_back(s);
    }
    v.slot = m.slotSel_;
    v.confirm = m.slotConfirm_;
    v.yes = m.optYes_ != 0;
    v.slotNote = v.screen == Menu::SLOTS && m.noteT_ > 0.f ? m.note_ : "";
    if (v.first) v.rowsAge = v.levelAge = 99.f;
}

void MenuLook::frame(int w, int h) {
    fill(w, h);
    draw();
    { // the large letters made ahead, one a frame: none to make while the camera moves
        static const std::string B = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ%-:().", L = "0123456789REFALGMOV:.";
        if (warm_ < B.size()) p.warm(BOLD, B[warm_]);
        else if (warm_ < B.size() + L.size()) p.warm(LIGHT, L[warm_ - B.size()]);
        warm_++;
    }
    p.setFade(1.f);
}

// ---- words

float MenuLook::text(F f, const std::string& s, float x, float y, float size, Col c, int align, float track) {
    size = sized(size);
    const float px = size * k;
    if (px < 3.f) return 0.f;
    if (px > 110.f) return p.big(f, s, X(x), Y(y), px, px, c, align, track) / k;
    return p.text(f, s, X(x), Y(y), px, c, align, track) / k;
}

std::string MenuLook::fit(F f, std::string s, float size, float track, float w) {
    while (s.size() > 3 && width(f, s, size, track) > w) s.pop_back();
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

std::string MenuLook::dots(F f, const std::string& t, float size, float track, float w) {
    return width(f, t, size, track) <= w ? t : fit(f, t, size, track, w - width(f, "...", size, track)) + "...";
}

float MenuLook::fitText(F f, const std::string& t, float x, float y, float size, float w, Col c, float track, float least) {
    const float ts = size * std::clamp(w / std::max(1.f, width(f, t, size, track)), least, 1.f);
    return text(f, dots(f, t, ts, track, w * 1.01f), x, y, ts, c, -1, track); // (a hair more: it was sized to fit)
}

float MenuLook::cap(float x, float y, float h, const std::string& s, float a) {
    const bool arrow = s == "<" || s == ">" || s == "^" || s == "v";
    const float ts = h * 0.56f, w = arrow ? h : std::max(h, width(BOLD, s, ts, 0.06f) + h * 0.62f);
    rect(x, y - h * 0.5f, w, h, tone(0xffffff, a), h * 0.24f);
    if (!arrow) text(BOLD, s, x + w * 0.5f + ts * 0.03f, y + ts * 0.36f, ts, withA(NIGHT, a), 0, 0.06f);
    else {
        const float cx = x + w * 0.5f, q = h * 0.22f, dx = s == "<" ? -1.f : s == ">" ? 1.f : 0.f, dy = s == "^" ? -1.f : s == "v" ? 1.f : 0.f;
        const Col c = withA(NIGHT, a);
        p.tri(X(cx + dx * q), Y(y + dy * q), X(cx - dx * q * 0.7f - dy * q), Y(y - dy * q * 0.7f - dx * q), X(cx - dx * q * 0.7f + dy * q), Y(y - dy * q * 0.7f + dx * q), c, c, c);
    }
    return w;
}

float MenuLook::say(float x, float y, float h, const std::string& key, const std::string& what, float a) {
    float w = 0;
    for (size_t at = 0; at <= key.size();) { // (several keys, apart by spaces)
        const size_t e = std::min(key.find(' ', at), key.size());
        if (e > at) w += cap(x + w, y, h, key.substr(at, e - at), a) + h * 0.18f;
        at = e + 1;
    }
    w += h * 0.18f;
    return w + text(REG, what, x + w, y + h * 0.27f, h * 0.76f, withA(WHITE, a), -1, 0.1f);
}

float MenuLook::button(float x, float y, const std::string& s, bool main, Menu::What what, float size, float pad, int i) {
    const float h = 92, w = width(REG, s, size, 0.12f) + 2 * pad;
    if (main) rect(x, y - h * 0.5f, w, h, GOLD, h * 0.5f);
    else p.rrectLine(X(x), Y(y - h * 0.5f), w * k, h * k, h * 0.5f * k, 3 * k, tone(0xffffff, 0.75f), 1.f);
    text(main ? BOLD : REG, s, x + w * 0.5f + 2.4f, y + 0.35f * size, size, main ? NIGHT : WHITE, 0, 0.12f);
    hit(x, y - h * 0.5f, w, h, what, i);
    return w;
}

void MenuLook::back(float x, float y) {
    if (!touch()) return;
    const Col c = tone(0xffffff, 0.85f);
    line(x + 11, y - 24, x - 11, y, 6, c);
    line(x - 11, y, x + 11, y + 24, 6, c);
    hit(x - 34, y - 34, 68, 68, Menu::T_BACK);
}

float MenuLook::heading(const std::string& s, float x, float y0, Col c, float size) {
    const bool line = v.portrait && touch();
    back(v.portrait ? x + 11 : 80, v.portrait ? TOP + 20 : y0 - 30);
    return text(LIGHT, s, line ? x + 82 : x - 3, line ? TOP + 49 : y0, size, c, -1, 0.2f);
}

void MenuLook::said(float x, float y, float w, int align) {
    if (!v.msg.empty()) text(REG, dots(REG, v.msg, 32, 0.08f, w), align > 0 ? x + w : x, y, 32, v.msgBad ? GOLD : WHITE, align, 0.08f);
    else if (!v.hint.empty()) {
        const float h = 38;
        const float cw = v.hintKey.size() == 1 ? h : width(BOLD, v.hintKey, h * 0.56f, 0.06f) + h * 0.62f;
        say(align > 0 ? x + w - cw - 0.36f * h - width(REG, v.hint, h * 0.76f, 0.1f) : x, y - 0.27f * h, h, v.hintKey, v.hint);
    }
}

void MenuLook::value(const std::string& s, float x, float y, float size, float on, bool off, F f) {
    text(f, s, x, y, size, withA(GOLD, lerpf(0.70f, 1.f, on) * (off ? 0.6f : 1.f)), -1, 0.06f);
}

// ---- what moves

float MenuLook::ease(int id, float target, float rate) {
    auto it = eased_.find(id);
    if (it == eased_.end()) { eased_[id] = target; return target; }
    it->second = approach(it->second, target, rate, v.dt);
    return it->second;
}

void MenuLook::Spring::to(float target, float omega, float dt) {
    if (!set) { x = target; vel = 0.f; set = true; return; }
    // critically damped: exact over the step, whatever its length
    const float e = std::exp(-omega * dt), d = x - target, q = (vel + omega * d) * dt;
    x = target + (d + q) * e;
    vel = (vel - omega * q) * e;
}

void MenuLook::Travel::go(Pose target, float seconds, float dt) {
    if (!set) { from = to = now = target; t = 1.f; set = true; return; }
    if (target.x != to.x || target.y != to.y || target.s != to.s) { from = now; to = target; t = 0.f; }
    t = std::min(1.f, t + dt / seconds);
    const float e = t * t * t * (t * (t * 6.f - 15.f) + 10.f);
    now.s = from.s * std::pow(to.s / from.s, e);
    const float d = to.s - from.s, f = std::fabs(d) < 1e-3f * from.s ? e : (now.s - from.s) / d;
    now.x = from.x + (to.x - from.x) * f;
    now.y = from.y + (to.y - from.y) * f;
}

float MenuLook::near_(Menu::Screen s) const {
    if (placeOf(v.screen) == s) return cam_.t >= 1.f ? 1.f : ss(0.45f, 0.85f, cam_.t);
    return v.from == s ? 1.f - ss(0.f, 0.32f, cam_.t) : 0.f;
}

float MenuLook::there(Menu::Screen s) const {
    const float t = cam_.t, e = t * t * t * (t * (t * 6.f - 15.f) + 10.f);
    if (placeOf(v.screen) == s) return t >= 1.f ? 1.f : e;
    return v.from == s ? 1.f - e : 0.f;
}

// (the Voyage: gone past the frame's corner, as large; the galaxy has the screen to itself)
MenuLook::Pose MenuLook::rest(Menu::Screen s) const {
    if (v.portrait) {
        const float H = BOT - TOP;
        switch (s) {
        case Menu::CAMPAIGN: return {VW + 620, VH + 420, 1.7f};
        case Menu::VOYAGES: return {0.5f * VW, TOP + 0.80f * H, 1.25f};
        case Menu::FREE: return {VW - 120, BOT + 200, 1.5f};
        case Menu::WORLDS: return {VW - 70, TOP - 60, 1.15f};
        case Menu::SLOTS: return {170, BOT + 60, 1.5f};
        case Menu::OPTIONS: return rowsScreen_ == Menu::HANDLING ? Pose{VW - 70, TOP - 60, 1.15f} :
                                    touch() ? Pose{VW - 150, BOT + 40, 1.5f} : Pose{0.5f * VW, TOP + 0.80f * H, 1.6f}; // (its well stands there)
        default: return {0.5f * VW, TOP + 0.24f * H, 1.25f}; // (its pieces within three quarters of the width)
        }
    }
    switch (s) {
    case Menu::CAMPAIGN: return {VW + 780, 1500, 2.1f};
    case Menu::VOYAGES: return {VW - 205, 885, 1.65f};
    case Menu::FREE: return {VW - 120, 60, 1.35f};
    case Menu::WORLDS: return {VW - 60, -40, 1.6f};
    case Menu::SLOTS: return {VW - 200, 1080, 1.6f};
    case Menu::OPTIONS: return rowsScreen_ == Menu::HANDLING ? Pose{VW - 40, -110, 1.35f} : Pose{VW - 190, 860, 2.1f};
    default: return touch() && !v.portrait ? Pose{(VW - LEFT / U) * 0.5f, 270, 0.78f} : Pose{VW * 0.5f, 345, 1.f}; // (its rows a finger apart: the logo makes room)
    }
}

void MenuLook::draw() {
    pale_ = true;
    const Menu::Screen s = placeOf(v.screen);
    if (VW != wasW_ || VH != wasH_) cam_.set = false; // (the window resized or turned: the camera is at its new place at once)
    wasW_ = VW;
    wasH_ = VH;
    cam_.go(rest(s), s == Menu::CAMPAIGN || v.from == Menu::CAMPAIGN ? 0.8f : 0.65f, v.dt);
    p.rrect(-10.f, -10.f, across() + 20.f, VH * U + 20.f, 0.f, GROUND, 1.f);
    for (int i = 0, some = 2; i < std::max(n(), (int)v.worlds.size()) && some > 0; i++) // (the planets' faces made ahead of the Voyage and of free play's worlds, two a frame)
        if (faces_.empty() || faces_[(size_t)i % faces_.size()] < 0) { face(i); some--; }
    nebula();
    stars();
    const bool voyaging = there(Menu::CAMPAIGN) > 0.f && n() > 0;
    if (voyaging) behind();
    else { was_ = v.screen; drift_ = 0.f; }
    logo(LEFT + cam_.now.x * U, cam_.now.y * U, cam_.now.s, v.intro);
    const auto shows = [&](Menu::Screen at) { live_ = s == at && near_(at) > 0.8f; };
    shows(Menu::CAMPAIGN);
    if (voyaging) voyage(near_(Menu::CAMPAIGN));
    shows(Menu::TITLE);
    if (const float a = near_(Menu::TITLE); a > 0.f) title(a);
    shows(Menu::VOYAGES);
    if (const float a = near_(Menu::VOYAGES); a > 0.f) voyages(a);
    shows(Menu::FREE);
    if (const float a = near_(Menu::FREE); a > 0.f) freePlay(a);
    shows(Menu::WORLDS);
    if (const float a = near_(Menu::WORLDS); a > 0.f) worldsPage(a);
    shows(Menu::SLOTS);
    if (const float a = near_(Menu::SLOTS); a > 0.f) slots(a);
    shows(Menu::OPTIONS);
    if (const float a = near_(Menu::OPTIONS); a > 0.f) options(a);
    live_ = false;
    screenPlane();
}

// ---- the screens: plain rows

void MenuLook::title(float a) {
    const Pose r = rest(Menu::TITLE);
    pagePlane(cam_.now, r);
    const bool pt = v.portrait;
    fade(a * ss(1.6f, 3.f, v.intro));
    const float s = r.s;
    text(LIGHT, "REFALL", r.x + 0.26f * 80 * s, r.y + 262 * s, 80 * s, WHITE, 0, lerpf(0.72f, 0.52f, ss(1.6f, 3.f, v.intro)));
    fade(a * ss(4.8f, 5.6f, v.intro));
    const int n = (int)v.titles.size();
    const float sz = pt ? 58.f : touch() ? 50.f : 42.f, st = apart(pt ? 118.f : 76.f), y0 = pt ? r.y + 262 * s + 230 : 1010 - (float)(n - 1) * st;
    for (int i = 0; i < n; i++) {
        const float on = ease(6200 + i, i == v.title ? 1.f : 0.f, 14.f), y = y0 + (float)i * st;
        text(REG, v.titles[(size_t)i], r.x + 0.1f * sz, y, sz, tone(0xffffff, lerpf(DIM, 1.f, on)), 0, 0.22f);
        const float w = width(REG, v.titles[(size_t)i], sz, 0.22f) * on;
        rect(r.x - w * 0.5f, y + sz * 0.42f, w, sz * 0.10f, withA(GOLD, on));
        hit(r.x - 260, y - sz * 0.36f - st * 0.5f, 520, st, Menu::T_ROW, i);
    }
    fade(1.f);
}

void MenuLook::voyages(float a) {
    pagePlane(cam_.now, rest(Menu::VOYAGES));
    fade(a);
    const bool pt = v.portrait;
    const float x = pt ? 80.f : 150.f, w = pt ? VW - 160 : 980.f, y0 = pt ? TOP + 170 : 190;
    text(LIGHT, "VOYAGE", x - 3, y0, 84, WHITE, -1, 0.2f);
    if (v.step > 0) {
        typed(x, y0 + 230, w, 48, v.step == 1 ? "PLAYLIST LINK" : "NAME");
        if (v.step == 2) { // the songs shuffled, or in the playlist's order
            const float y = y0 + 370, on = ease(6215, v.onShuffle ? 1.f : 0.f, 14.f), tick = ease(6216, v.shuffle ? 1.f : 0.f, 14.f);
            const Col ink = tone(0xffffff, lerpf(DIM, 1.f, on));
            rect(x - 40, y - 38, 8, 50, withA(GOLD, on), 4);
            p.rrectLine(X(x), Y(y - 34), 40 * k, 40 * k, 8 * k, 4 * k, ink, 1.f);
            if (tick > 0.01f) p.check(X(x + 20), Y(y - 15), 26 * tick * k, 5.5f * k, withA(GOLD, tick));
            text(REG, "SHUFFLE SONGS", x + 66, y, 46, ink, -1, 0.08f);
        }
        said(x, y0 + (v.step == 2 ? 480 : 360), w);
        const float yk = (pt ? BOT : VH) - 62;
        say(x, yk, 46, "ENTER", v.step == 1 ? "READ IT" : "START THIS VOYAGE");
    } else {
        const int n = (int)v.voyages.size(), shown = pt ? 7 : 5;
        const float st = 146, scroll = ease(6219, std::clamp((float)v.voyageSel - (float)shown + 2.f, 0.f, (float)std::max(0, n - shown)), 9.f);
        for (int i = 0; i < n; i++) {
            const float r = (float)i - scroll, f = ss(-1.f, -0.1f, r) * (1.f - ss((float)shown - 0.9f, (float)shown, r));
            if (f <= 0.f) continue;
            const Card& q = v.voyages[(size_t)i];
            const float on = ease(6220 + i, i == v.voyageSel ? 1.f : 0.f, 14.f), y = y0 + 134 + r * st, xx = x + 44;
            const Col ink = tone(0xffffff, f * lerpf(DIM, 1.f, on));
            card(x, y - 64, w, st - 18, on, f);
            text(REG, dots(REG, q.name, 54, 0.08f, w * 0.72f), xx, y + (q.add ? 19 : 3), 54, ink, -1, 0.08f);
            if (q.add) continue;
            text(REG, std::to_string(q.songs) + (q.songs == 1 ? " LEVEL" : " LEVELS"), xx, y + 45, 32, ink, -1, 0.08f);
            fade(a * f);
            const std::string pc = std::to_string(q.percent) + "%";
            value(pc, x + w - 44 - width(BOLD, pc, 54, 0.08f), y + 19, 54, on, false, BOLD);
            fade(a);
        }
        said(x, (pt ? BOT : VH) - 60, w);
    }
    fade(1.f);
}

// Drawn on a box of 48 (`c` opaque: where two lines cross, a see-through one would show twice).
void MenuLook::optionIcon(int i, float x, float y, float size, Col c) {
    const float s = size / 48.f, lw = 2.6f * s;
    const auto path = [&](std::initializer_list<std::pair<float, float>> q) {
        for (auto b = q.begin(), e = b + 1; e != q.end(); ++b, ++e) line(x + b->first * s, y + b->second * s, x + e->first * s, y + e->second * s, lw, c);
    };
    const auto bend = [&](const float (&b)[8]) { // (a cubic Bezier curve)
        constexpr int N = 10;
        float px = b[0], py = b[1];
        for (int k = 1; k <= N; k++) {
            const float t = (float)k / N, u = 1.f - t, w0 = u * u * u, w1 = 3.f * u * u * t, w2 = 3.f * u * t * t, w3 = t * t * t;
            const float qx = w0 * b[0] + w1 * b[2] + w2 * b[4] + w3 * b[6], qy = w0 * b[1] + w1 * b[3] + w2 * b[5] + w3 * b[7];
            line(x + px * s, y + py * s, x + qx * s, y + qy * s, lw, c);
            px = qx, py = qy;
        }
    };
    const auto ring = [&](float cx, float cy, float r) { p.ring(X(x + cx * s), Y(y + cy * s), r * s * k, lw * k, c); };
    switch (i) {
    case 0: // a gamepad
        path({{15, 13}, {33, 13}});
        bend({33, 13, 41, 13, 44, 22, 45, 31});
        bend({45, 31, 45.6f, 37, 39, 39, 35.5f, 34.5f});
        path({{35.5f, 34.5f}, {32, 30}, {16, 30}, {12.5f, 34.5f}});
        bend({12.5f, 34.5f, 9, 39, 2.4f, 37, 3, 31});
        bend({3, 31, 4, 22, 7, 13, 15, 13});
        path({{15, 18.5f}, {15, 25.5f}});
        path({{11.5f, 22}, {18.5f, 22}});
        disc(x + 31 * s, y + 24.5f * s, 2.f * s, c);
        disc(x + 35 * s, y + 19.5f * s, 2.f * s, c);
        break;
    case 1: // blocks between two arrows
        path({{18, 23}, {18, 11}, {30, 11}, {30, 23}});
        path({{12, 23}, {36, 23}, {36, 35}, {12, 35}, {12, 23}});
        path({{24, 23}, {24, 35}});
        path({{7, 18}, {2, 23}, {7, 28}});
        path({{41, 18}, {46, 23}, {41, 28}});
        break;
    case 2: // a screen, a landscape on it
        p.rrectLine(X(x + 4 * s), Y(y + 8 * s), 40 * s * k, 27 * s * k, 3.5f * s * k, lw * k, c, 1.f);
        path({{24, 35}, {24, 42}});
        path({{17, 42}, {31, 42}});
        path({{9, 29}, {18, 19}, {25, 26}, {30, 21}, {39, 29}});
        ring(33, 15, 2.6f);
        break;
    case 3: // the well, shaking
        path({{15, 7}, {15, 41}, {33, 41}, {33, 7}});
        path({{15, 31}, {21, 31}, {21, 25}, {27, 25}, {27, 31}, {33, 31}});
        for (const float d : {-1.f, 1.f}) {
            bend({24 + 15 * d, 15, 24 + 16.8f * d, 20, 24 + 16.8f * d, 28, 24 + 15 * d, 33});
            bend({24 + 20.4f * d, 19, 24 + 21.2f * d, 22.5f, 24 + 21.2f * d, 25.5f, 24 + 20.4f * d, 29});
        }
        break;
    case 5: // an arrow down to a tray
        path({{24, 8}, {24, 30}});
        path({{15, 21}, {24, 30}, {33, 21}});
        path({{8, 31}, {8, 40}, {40, 40}, {40, 31}});
        break;
    default: // a note
        path({{17, 35}, {17, 11}, {38, 7}, {38, 30}});
        path({{17, 18}, {38, 14}});
        ring(12, 35, 5);
        ring(33, 30, 5);
    }
}

void MenuLook::options(float a) {
    pagePlane(cam_.now, rest(Menu::OPTIONS));
    fade(a);
    const bool pt = v.portrait;
    const float x = pt ? 80.f : 150.f, w = pt ? VW - 160 : 1060.f, y0 = pageTop(170, 190);
    const float in = ss(0.f, 0.25f, v.rowsAge);
    const bool alone = touch() && m.trying(); // (HANDLING's well, the screen to itself; held flat, it stands right after the title)
    heading(alone ? "TRY IT" : v.rowsTitle, x, y0, tone(0xffffff, lerpf(0.4f, 1.f, in)), alone && !pt ? 60.f : 84.f);
    if (rowsScreen_ == Menu::HANDLING) {
        handling(a * in, y0);
        fade(1.f);
        return;
    }
    if (!v.note.empty()) {
        for (size_t i = 0; i < v.note.size(); i++) { // (after a tab: its value)
            const float size = i ? 38 : 54, y = y0 + 190 + (float)i * 90;
            const size_t tab = v.note[i].find('\t');
            const float nw = text(REG, fit(REG, v.note[i].substr(0, tab), size, 0.08f, w), x, y, size, tone(0xffffff, i ? 0.8f : 1.f), -1, 0.08f);
            if (tab != std::string::npos) value(v.note[i].substr(tab + 1), x + nw + VALUE_GAP * size, y, size, 1.f);
        }
        fade(1.f);
        return;
    }
    // a card to each, its name over what it is, its value at its right (many rows: lower cards, clear of the screen's foot)
    const float wide = pt ? w : 940.f, top = y0 + 70, sz = pt ? (touch() ? 58.f : 46.f) : 48.f, small = sized(30.f), pad = 44.f;
    const float st = std::min(std::max(apart(146.f), sz + small + 66.f), ((pt ? BOT : VH) - 40 - top) / (float)std::max(1, (int)v.rows.size())), tall = st - std::min(18.f, 0.12f * st);
    const float q = std::min(1.f, tall / (sz + small + 24.f)), name = sz * q, lead = 0.5f * (tall - 0.72f * name - 0.72f * small - 20.f * q); // (as much over the name as under what it is)
    for (int i = 0; i < (int)v.rows.size(); i++) {
        const Row& r = v.rows[(size_t)i];
        const float on = ease(6460 + i, i == v.row ? 1.f : 0.f, 14.f), y = top + (float)i * st, mid = y + 0.5f * tall, right = x + wide - pad;
        const Col ink = tone(0xffffff, in * lerpf(DIM, 1.f, on));
        card(x, y, wide, tall, on, in);
        float tx = x + pad; // (OPTIONS' own rows: after their drawing)
        if (rowsScreen_ == Menu::OPTIONS) {
            const float size = std::min(0.60f * tall, 82.f);
            optionIcon(i, x + 34.f, mid - 0.5f * size, size, mixc(mixc(mixc(hex(0x15131f), hex(0xe9e6f2), menuLight), tone(0xffffff), DIM), GOLD, on));
            tx = x + 34.f + size + 30.f;
        }
        const float nw = text(REG, r.label, tx, y + lead + 0.72f * name, name, ink, -1, 0.08f);
        const float most = 0.86f * name, vs = most * std::min(1.f, (right - tx - nw - 30.f) / std::max(1.f, width(F::JOSEFIN, r.value, most, 0.06f))), vw = width(F::JOSEFIN, r.value, vs, 0.06f);
        fitText(REG, r.what, tx, y + tall - lead, 30.f, right - tx - (r.value.empty() ? 0.f : vw + 24.f), ink, 0.05f);
        fade(a * in);
        value(r.value, right - vw, mid + 0.36f * vs, vs, on, r.off);
        hit(x, y - 0.5f * (st - tall), wide, st, Menu::T_ROW, i);
        fade(a);
    }
    fade(1.f);
}

void MenuLook::slots(float a) {
    pagePlane(cam_.now, rest(Menu::SLOTS));
    fade(a);
    const bool pt = v.portrait;
    const float x = pt ? 80.f : 150.f, w = VW - 2 * x, y0 = pageTop(170, 190);
    heading("SAVE SLOTS", x, y0, WHITE);
    const int n = (int)v.slots.size();
    // each slot on a card of its own; ERASE, then its question, in one line under the one in use (inside it, upright)
    const float gap = 36, pad = 52, cw = pt ? w : (w + gap) / (float)std::max(1, n);
    float top = y0 + 70; // (upright, one under another: the one in use taller)
    for (int i = 0; i < n; i++) {
        const Slot& s = v.slots[(size_t)i];
        const float cx = pt ? x : x + (float)i * cw, cy = top, wide = pt ? w : cw - gap, tall = !pt ? 380 : s.empty ? 274 : s.inUse ? (touch() ? 446 : 432) : 332;
        if (pt) top += tall + gap;
        const float xx = cx + pad, y = cy + pad + 36;
        const float on = ease(6480 + i, i == v.slot ? 1.f : 0.f, 14.f);
        const Col ink = tone(0xffffff, lerpf(DIM, 1.f, on));
        card(cx, cy, wide, tall, on);
        hit(cx, cy, wide, tall, Menu::T_SLOT, i);
        const float nw = text(BOLD, s.name, xx, y, 50, ink, -1, 0.1f);
        if (s.inUse) text(BOLD, "IN USE", xx + nw + 36, y, 32, withA(GOLD, lerpf(0.8f, 1.f, on)), -1, 0.1f);
        text(LIGHT, s.empty ? "EMPTY" : std::to_string(s.percent) + "%", xx - 3, y + 134, 112, ink, -1, 0.02f);
        const float q = y + 192;
        text(REG, s.points, xx, q, 32, ink, -1, 0.06f);
        text(REG, s.played, pt ? cx + wide - pad : xx, pt ? q : q + 46, 32, ink, pt ? 1 : -1, 0.06f);
        if (!s.inUse) continue;
        const bool here = i == v.slot, asks = here && v.confirm;
        const float size = 38, ay = pt && s.empty ? q - 8 : pt ? q + (touch() ? 104 : 90) : cy + tall + (touch() ? 88 : 76);
        if (here && !v.slotNote.empty()) { text(REG, v.slotNote, xx, ay, size, WHITE, -1, 0.06f); continue; }
        if (touch()) {
            const float mid = ay - 0.35f * size;
            if (!asks) { if (!s.empty) button(xx, mid, "ERASE", false, Menu::T_ERASE, size, 40); continue; }
            const float lx = xx + text(REG, "ERASE IT?", xx, ay, size, WHITE, -1, 0.06f) + 34;
            button(lx + button(lx, mid, "YES", v.yes, Menu::T_YES, size, 34) + 24, mid, "NO", !v.yes, Menu::T_NO, size, 34);
            continue;
        }
        const auto word = [&](const char* t, float lx, bool sel, Menu::What what) {
            const float tw = text(REG, t, lx, ay, size, tone(0xffffff, sel && here ? 1.f : DIM), -1, 0.06f);
            if (sel && here) rect(lx, ay + 14, tw, 5, GOLD);
            hit(lx - 20, ay - 45, tw + 40, 66, what);
            return lx + tw;
        };
        if (!asks) { if (!s.empty) word("ERASE", xx, true, Menu::T_ERASE); continue; }
        const float lx = xx + text(REG, "ERASE IT?", xx, ay, size, WHITE, -1, 0.06f) + 56;
        word("NO", word("YES", lx, v.yes, Menu::T_YES) + 56, !v.yes, Menu::T_NO);
    }
    if (v.slot < n && !v.slots[(size_t)v.slot].inUse && !touch()) say(x, (pt ? BOT : VH) - 62, 46, v.pad ? "A" : "ENTER", "USE THIS SLOT");
    fade(1.f);
}

// The line typed.
void MenuLook::typed(float x, float y, float w, float size, const char* what) {
    if (*what) text(REG, what, x, y - size * 1.5f, 32, tone(0xffffff, 0.8f), -1, 0.2f);
    std::string s = v.text;
    while (!s.empty() && width(REG, s, size) > w - size) s.erase(0, 1);
    const float tw = text(REG, s, x, y, size, WHITE);
    const bool here = !v.onShuffle;
    if (here && std::fmod(v.t, 1.f) < 0.6f && !m.fetching()) rect(x + tw + size * 0.08f, y - size * 0.78f, size * 0.07f, size, WHITE);
    rect(x, y + size * 0.36f, w, 4, tone(0xffffff, here ? 1.f : 0.5f));
}
