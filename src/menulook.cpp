// The menu's look (menulook.hpp): the view of its state, its words, the camera, and its screens but the Voyage's.
#include "menulook.hpp"
#include "carddiff.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "library.hpp"
#include "text.hpp"

namespace {
const Col WHITE = hex(0xffffff), GOLD = hex(0xffcf6b), NIGHT = hex(0x05070f), GROUND = hex(0x1c1450);
constexpr float DIM = 0.62f; // (nothing written fainter than this)
} // namespace

MenuLook::MenuLook(Menu& menu) : m(menu), p(menu.paint_) {}

// ---- the view

std::vector<MenuLook::Row> MenuLook::rowsOf(Menu::Screen s) const {
    if (s == Menu::GAMEPAD) return {{"REMAP", ""}, {"RESTORE MAPPING", ""}};
    if (s == Menu::GRAPHICS) {
        const gfx::Settings& g = m.gfx_;
        const bool ig = gfx::integrated();
        static const char* AA[] = {"AUTO", "MSAA 4X", "MSAA 2X", "FXAA", "OFF"};
        static const char* LEVEL[] = {"AUTO", "HIGH", "LOW"};
        static const char* RES[] = {"AUTO", "100%", "75%", "50%"};
        static const char* GPU[] = {"AUTO", "PERFORMANCE", "POWER SAVING"};
        auto a = [](const char* val, bool isAuto, const char* picked) { return std::string(val) + (isAuto ? std::string(" (") + picked + ")" : ""); };
        return {{"ANTI-ALIASING", a(AA[g.aa], g.aa == 0, ig ? "MSAA 2X" : "MSAA 4X")},
                {"SHADOWS", a(LEVEL[g.shadows], g.shadows == 0, ig ? "LOW" : "HIGH")},
                {"EFFECTS", a(LEVEL[g.effects], g.effects == 0, ig ? "LOW" : "HIGH")},
#ifdef REFALL_WEB
                {"RESOLUTION", a(RES[g.resolution], g.resolution == 0, "ADAPTIVE")},
#else
                {"RESOLUTION", a(RES[g.resolution], g.resolution == 0, "100%")},
#endif
                {"GPU", GPU[g.gpu]}};
    }
    return {{"GAMEPAD", ""}, {"GRAPHICS", ""}, {"MENU MUSIC", m.music_ ? "ON" : "OFF", !m.music_}, {"MENU SOUNDS", m.sounds_ ? "ON" : "OFF", !m.sounds_}};
}

void MenuLook::fill(int w, int h) {
    v.first = lastT_ < 0.f;
    v.dt = v.first ? 0.f : std::clamp(m.time_ - lastT_, 0.f, 0.1f);
    lastT_ = m.time_;
    v.t = m.time_;
    v.portrait = h > w;
    const Menu::Screen was = placeOf(v.screen);
    v.screen = m.screen_;
    if (placeOf(v.screen) != was || v.first) v.from = v.first ? placeOf(v.screen) : was;
    v.intro = m.introT_ < 0.f ? 99.f : m.introT_;
    v.enter = m.enterT_;
    v.pad = m.input_ && m.input_->active() == Input::Gamepad;
    U = v.portrait ? (float)w / 1080.f : std::min((float)w / 1920.f, (float)h / 1080.f);
    VW = (float)w / U;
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
    v.titles = {"VOYAGE", "SAVE SLOTS", "OPTIONS"};
#else
    v.titles = {"VOYAGE", "FREE PLAY", "SAVE SLOTS", "OPTIONS", "QUIT"};
#endif
    v.title = m.titleItem_;
    // the voyage
    v.voyage = m.voyageId_;
    v.diff = m.diff_;
    v.level = m.level_;
    v.press = v.t - m.okAt_;
    v.levels.clear();
    v.cleared = v.perfects = v.bestRun = 0;
    const Progress* pr = m.progress_;
    float slow = 1.f, fast = 1.f;
    if (m.camp_) carddiff::range(*m.camp_, v.diff, slow, fast);
    for (int i = 0; m.camp_ && i < m.camp_->levels(); i++) {
        const CampaignSong& g = m.camp_->level(i);
        const int group = m.camp_->zoneOf(i);
        Level l;
        l.universe = universeName(g.universe);
        const std::string t = asciiFold(g.title);
        const size_t cut = t.find(" - ");
        l.song = cut == std::string::npos ? t : t.substr(cut + 3);
        l.artist = cut == std::string::npos ? "" : t.substr(0, cut);
        l.cleared = pr && pr->levelBeaten(i, v.diff);
        l.perfect = pr && pr->perfect(group, v.diff);
        if (l.cleared) { l.best = pr->levelBest(i, v.diff); v.cleared++; }
        if (l.perfect && i == m.camp_->levelAt(group)) v.perfects++;
        l.speed = carddiff::levelSpeed(g, v.diff);
        l.heat = carddiff::share(l.speed, slow, fast);
        l.col = universeCol(l.universe);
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
    if (m.playlists_) {
        for (const PlaylistEntry& e : m.plChoices()) {
            Card c;
            c.name = text::upper(asciiFold(e.title.empty() ? e.url : e.title));
            c.songs = e.count;
            v.playlists.push_back(c);
        }
        Card add;
        add.name = "ADD ONE";
        add.add = true;
        v.playlists.push_back(add);
    }
    v.freeDiff = m.freeDiff_;
    v.freeRow = m.freeRow_;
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
        else if (m.freeRow_ == 1 && m.plSel_ >= 3 && m.plSel_ + 1 < (int)v.playlists.size()) hint("DEL", "REMOVE");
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
    v.rowsTitle = rowsScreen_ == Menu::GAMEPAD ? "GAMEPAD" : rowsScreen_ == Menu::GRAPHICS ? "GRAPHICS" : "OPTIONS";
    v.rows = rowsOf(rowsScreen_);
    v.row = rowsScreen_ == Menu::GAMEPAD ? m.padSel_ : rowsScreen_ == Menu::GRAPHICS ? m.gfxSel_ : m.optSel_;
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
        static const std::string B = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ%-:().", L = "0123456789REFAL";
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
    rect(x, y - h * 0.5f, w, h, hex(0xffffff, a), h * 0.24f);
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

float MenuLook::button(float x, float y, const std::string& s, bool main, Menu::What what, float size, float pad) {
    const float h = 92, w = width(REG, s, size, 0.12f) + 2 * pad;
    if (main) rect(x, y - h * 0.5f, w, h, GOLD, h * 0.5f);
    else p.rrectLine(X(x), Y(y - h * 0.5f), w * k, h * k, h * 0.5f * k, 3 * k, hex(0xffffff, 0.75f), 1.f);
    text(main ? BOLD : REG, s, x + w * 0.5f + 2.4f, y + 0.35f * size, size, main ? NIGHT : WHITE, 0, 0.12f);
    hit(x, y - h * 0.5f, w, h, what);
    return w;
}

void MenuLook::back(float x, float y) {
    if (!touch()) return;
    const Col c = hex(0xffffff, 0.85f);
    line(x + 11, y - 24, x - 11, y, 6, c);
    line(x - 11, y, x + 11, y + 24, 6, c);
    hit(x - 34, y - 34, 68, 68, Menu::T_BACK);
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
        case Menu::CAMPAIGN: return {1080 + 620, VH + 420, 1.7f};
        case Menu::VOYAGES: return {540, TOP + 0.80f * H, 1.25f};
        case Menu::FREE: return {900, BOT + 40, 1.5f};
        case Menu::SLOTS: return {170, BOT + 60, 1.5f};
        case Menu::OPTIONS: return {540, TOP + 0.80f * H, 1.6f};
        default: return {540, TOP + 0.24f * H, 1.45f};
        }
    }
    switch (s) {
    case Menu::CAMPAIGN: return {VW + 780, 1500, 2.1f};
    case Menu::VOYAGES: return {VW - 205, 885, 1.65f};
    case Menu::FREE: return {VW - 120, 60, 1.35f};
    case Menu::SLOTS: return {VW - 200, 1080, 1.6f};
    case Menu::OPTIONS: return {VW - 190, 860, 2.1f};
    default: return {VW * 0.5f, 345, 1.f};
    }
}

void MenuLook::draw() {
    const Menu::Screen s = placeOf(v.screen);
    if (VW != wasW_ || VH != wasH_) cam_.set = false; // (the window resized or turned: the camera is at its new place at once)
    wasW_ = VW;
    wasH_ = VH;
    cam_.go(rest(s), s == Menu::CAMPAIGN || v.from == Menu::CAMPAIGN ? 1.35f : 1.15f, v.dt);
    p.rrect(-10.f, -10.f, VW * U + 20.f, VH * U + 20.f, 0.f, GROUND, 1.f);
    for (int i = 0, some = 2; i < n() && some > 0; i++) // (the planets' faces made ahead of the Voyage, two a frame)
        if (faces_.empty() || faces_[(size_t)i % faces_.size()] < 0) { face(i); some--; }
    nebula();
    stars();
    const bool voyaging = there(Menu::CAMPAIGN) > 0.f && n() > 0;
    if (voyaging) behind();
    else { was_ = v.screen; drift_ = 0.f; }
    ringedPlanet(cam_.now.x * U, cam_.now.y * U, cam_.now.s, v.intro);
    const auto shows = [&](Menu::Screen at) { live_ = s == at && near_(at) > 0.8f; };
    shows(Menu::CAMPAIGN);
    if (voyaging) voyage(near_(Menu::CAMPAIGN));
    shows(Menu::TITLE);
    if (const float a = near_(Menu::TITLE); a > 0.f) title(a);
    shows(Menu::VOYAGES);
    if (const float a = near_(Menu::VOYAGES); a > 0.f) voyages(a);
    shows(Menu::FREE);
    if (const float a = near_(Menu::FREE); a > 0.f) freePlay(a);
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
        text(REG, v.titles[(size_t)i], r.x + 0.1f * sz, y, sz, hex(0xffffff, lerpf(DIM, 1.f, on)), 0, 0.22f);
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
            const Col ink = hex(0xffffff, lerpf(DIM, 1.f, on));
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
            const Col ink = hex(0xffffff, f * lerpf(DIM, 1.f, on));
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

void MenuLook::freePlay(float a) {
    pagePlane(cam_.now, rest(Menu::FREE));
    fade(a);
    const bool pt = v.portrait;
    const float x0 = pt ? 70.f : 150.f, w0 = VW - 2 * x0, x = x0 + 44, w = w0 - 88, y0 = pt ? TOP + 170 : 190, gap = pt ? 36.f : 22.f; // (its three rows, a frame round each)
    text(LIGHT, "FREE PLAY", x0 - 3, y0, 84, WHITE, -1, 0.2f);
    auto head = [&](int row, const char* t, float y, float tall) {
        const float on = ease(6240 + row, v.freeRow == row ? 1.f : 0.f, 14.f);
        card(x0, y - 52, w0, tall, on);
        text(REG, t, x, y, 30, hex(0xffffff, lerpf(0.75f, 1.f, on)), -1, 0.2f);
    };
    // an entry of a row: white when it is the one, underlined in gold where the cursor is
    auto entry = [&](int id, const std::string& t, const std::string& sub, float xx, float y, float sz, bool sel, bool focus) {
        const float on = ease(id, sel ? 1.f : 0.f, 14.f), fo = ease(id + 60, sel && focus ? 1.f : 0.f, 14.f);
        const float tw = text(REG, t, xx, y, sz, hex(0xffffff, lerpf(DIM, 1.f, on)), -1, 0.08f);
        rect(xx, y + sz * 0.36f, tw, 6, withA(mixc(WHITE, GOLD, fo), on * lerpf(0.55f, 1.f, fo)));
        if (!sub.empty()) text(REG, sub, xx, y + sz * 0.36f + 44, 30, hex(0xffffff, lerpf(DIM, 0.95f, on)), -1, 0.04f);
    };
    const float tall0 = pt ? 372.f : 217.f, tall1 = 217.f, tall2 = 217.f;
    float y = y0 + (pt ? 122.f : 128.f);
    head(0, "DIFFICULTY", y, tall0);
    const int per = pt ? 3 : 5;
    for (int d = 0; d < DIFF_COUNT; d++) {
        char b[16];
        const float mul = freePlayMultiplier(d);
        std::snprintf(b, sizeof(b), std::fabs(mul * 10.f - std::round(mul * 10.f)) < 1e-3f ? "x%.1f" : "x%.2f", mul);
        entry(6250 + d, difficultyName(d), std::string("SPEED ") + b, x + (float)(d % per) * w / (float)per, y + 74 + (float)(d / per) * 150, pt ? 50 : 54, d == v.freeDiff, v.freeRow == 0);
    }
    if (v.playlists.empty()) { fade(1.f); return; }
    y += tall0 + gap;
    head(1, "PLAYLIST", y, tall1);
    if (v.typing) {
        typed(x, y + 92, w, 48, "");
        said(x + w * 0.4f, y, w * 0.6f, 1);
    } else {
        const float sz = pt ? 50.f : 54.f, between = 90;
        std::vector<float> xs;
        float t = 0;
        auto wid = [&](const Card& q) { return std::max(width(REG, q.name, sz, 0.08f), 130.f); };
        for (const Card& q : v.playlists) { xs.push_back(t); t += wid(q) + between; }
        const float sw = wid(v.playlists[(size_t)v.playlist]);
        const float scroll = ease(6245, std::clamp(xs[(size_t)v.playlist] + sw * 0.5f - w * 0.5f, 0.f, std::max(0.f, t - between - w)), 9.f);
        bool before = false, after = false;
        // the names slide as a whole; near the frame's sides, where there are more, their letters go one after the other
        const float last = std::max(0.f, t - between - w), more[2] = {ss(0.f, 60.f, scroll), ss(0.f, 60.f, last - scroll)};
        before = more[0] > 0.5f, after = more[1] > 0.5f;
        const auto there = [&](float at) { return lerpf(1.f, ss(-20.f, 90.f, at), more[0]) * lerpf(1.f, ss(-20.f, 90.f, w - at), more[1]); };
        const auto letters = [&](const std::string& s, float at, float yy, float size, float track, Col c) {
            for (size_t n = 0; n < s.size(); n++) {
                const float l = at + width(REG, s.substr(0, n), size, track), r = at + width(REG, s.substr(0, n + 1), size, track), k = there(0.5f * (l + r));
                if (k > 0.004f) text(REG, s.substr(n, 1), x + l, yy, size, withA(c, c.a * k), -1, track);
            }
        };
        for (int i = 0; i < (int)v.playlists.size(); i++) {
            const Card& q = v.playlists[(size_t)i];
            const float at = xs[(size_t)i] - scroll;
            if (at + wid(q) < -20.f || at > w + 20.f) continue;
            const float on = ease(6320 + i, i == v.playlist ? 1.f : 0.f, 14.f), fo = ease(6380 + i, i == v.playlist && v.freeRow == 1 ? 1.f : 0.f, 14.f);
            letters(q.name, at, y + 74, sz, 0.08f, hex(0xffffff, lerpf(DIM, 1.f, on)));
            rect(x + at, y + 74 + sz * 0.36f, width(REG, q.name, sz, 0.08f), 6, withA(mixc(WHITE, GOLD, fo), on * lerpf(0.55f, 1.f, fo) * there(at + 0.5f * wid(q))));
            if (q.songs > 0) letters(std::to_string(q.songs) + " SONGS", at, y + 74 + sz * 0.36f + 44, 30, 0.04f, hex(0xffffff, lerpf(DIM, 0.95f, on)));
        }
        fade(a);
        for (const int s : {-1, 1}) // (more that way)
            if (s < 0 ? before : after) {
                const float cx = s < 0 ? x0 + 20 : x0 + w0 - 20, cy = y + 56;
                line(cx - 5.f * s, cy - 13, cx + 5.f * s, cy, 4, hex(0xffffff, 0.7f));
                line(cx + 5.f * s, cy, cx - 5.f * s, cy + 13, 4, hex(0xffffff, 0.7f));
            }
        said(x + w * 0.4f, y, w * 0.6f, 1);
    }
    y += tall1 + gap;
    head(2, "STARTING LEVEL", y, tall2);
    const float st = w / (float)Menu::FREE_LEVEL_COUNT;
    for (int i = 0; i < Menu::FREE_LEVEL_COUNT; i++)
        entry(6440 + i, std::to_string(Menu::FREE_LEVELS[i]), "", x + (float)i * st, y + 74, pt ? 50 : 54, i == v.freeLevel, v.freeRow == 2);
    if (v.hyperFrom < Menu::FREE_LEVEL_COUNT) // (from there on, the pieces fall at once)
        text(REG, "HYPERDROP", x + (float)v.hyperFrom * st, y + 74 + 64, 30, GOLD, -1, 0.08f);
    say(x0, (pt ? BOT : VH) - 62, 46, v.pad ? "A" : "ENTER", v.typing ? "READ IT" : v.freeRow == 1 && v.playlist + 1 == (int)v.playlists.size() ? "ADD A PLAYLIST" : "PLAY");
    fade(1.f);
}

void MenuLook::options(float a) {
    pagePlane(cam_.now, rest(Menu::OPTIONS));
    fade(a);
    const bool pt = v.portrait;
    const float x = pt ? 80.f : 150.f, w = pt ? VW - 160 : 1060.f, y0 = pt ? TOP + 170 : 190, st = apart(112);
    const float in = ss(0.f, 0.25f, v.rowsAge);
    text(LIGHT, v.rowsTitle, x - 3, y0, 84, hex(0xffffff, lerpf(0.4f, 1.f, in)), -1, 0.2f);
    back(pt ? x + 11 : 80, pt ? TOP + 20 : y0 - 30);
    if (!v.note.empty()) {
        for (size_t i = 0; i < v.note.size(); i++) { // (after a tab: its value)
            const float size = i ? 38 : 54, y = y0 + 190 + (float)i * 90;
            const size_t tab = v.note[i].find('\t');
            const float nw = text(REG, fit(REG, v.note[i].substr(0, tab), size, 0.08f, w), x, y, size, hex(0xffffff, i ? 0.8f : 1.f), -1, 0.08f);
            if (tab != std::string::npos) value(v.note[i].substr(tab + 1), x + nw + VALUE_GAP * size, y, size, 1.f);
        }
        fade(1.f);
        return;
    }
    const float sz = pt ? 46.f : 50.f;
    float names = 0.f; // (the longest name with a value)
    for (const Row& q : v.rows) if (!q.value.empty()) names = std::max(names, width(REG, q.label, sz, 0.08f));
    for (int i = 0; i < (int)v.rows.size(); i++) {
        const float on = ease(6460 + i, i == v.row ? 1.f : 0.f, 14.f), y = y0 + 170 + (float)i * st;
        const Col ink = hex(0xffffff, in * lerpf(DIM, 1.f, on));
        rect(x - 40, y - 42, 8, 56, withA(GOLD, in * on), 4);
        text(REG, v.rows[(size_t)i].label, x, y, sz, ink, -1, 0.08f);
        fade(a * in);
        value(v.rows[(size_t)i].value, x + names + VALUE_GAP * sz, y, sz, on, v.rows[(size_t)i].off);
        hit(x - 40, y - 18 - st * 0.5f, w * 0.85f, st, Menu::T_ROW, i);
        fade(a);
    }
    fade(1.f);
}

void MenuLook::slots(float a) {
    pagePlane(cam_.now, rest(Menu::SLOTS));
    fade(a);
    const bool pt = v.portrait;
    const float x = pt ? 80.f : 150.f, w = VW - 2 * x, y0 = pt ? TOP + 170 : 190;
    text(LIGHT, "SAVE SLOTS", x - 3, y0, 84, WHITE, -1, 0.2f);
    back(pt ? x + 11 : 80, pt ? TOP + 20 : y0 - 30);
    const int n = (int)v.slots.size();
    // each slot on a card of its own; ERASE, then its question, in one line under the one in use (inside it, upright)
    const float gap = 36, pad = 44, cw = pt ? w : (w + gap) / (float)std::max(1, n);
    float top = y0 + 70; // (upright, one under another: the one in use taller)
    for (int i = 0; i < n; i++) {
        const Slot& s = v.slots[(size_t)i];
        const float cx = pt ? x : x + (float)i * cw, cy = top, wide = pt ? w : cw - gap, tall = !pt ? 372 : s.inUse ? (touch() ? 440 : 416) : 316;
        if (pt) top += tall + gap;
        const float xx = cx + pad, y = cy + 82;
        const float on = ease(6480 + i, i == v.slot ? 1.f : 0.f, 14.f);
        const Col ink = hex(0xffffff, lerpf(DIM, 1.f, on));
        card(cx, cy, wide, tall, on);
        hit(cx, cy, wide, tall, Menu::T_SLOT, i);
        const float nw = text(REG, s.name, xx, y, 44, ink, -1, 0.14f);
        if (s.inUse) text(BOLD, "IN USE", xx + nw + 36, y, 32, withA(GOLD, lerpf(0.8f, 1.f, on)), -1, 0.1f);
        text(LIGHT, s.empty ? "EMPTY" : std::to_string(s.percent) + "%", xx - 3, y + 128, 112, ink, -1, 0.02f);
        const float q = y + 190;
        text(REG, s.points, xx, q, 32, ink, -1, 0.06f);
        text(REG, s.played, pt ? cx + wide - pad : xx, pt ? q : q + 46, 32, ink, pt ? 1 : -1, 0.06f);
        if (!s.inUse) continue;
        const bool here = i == v.slot, asks = here && v.confirm;
        const float size = 38, ay = pt ? q + (touch() ? 104 : 90) : cy + tall + (touch() ? 88 : 76);
        if (here && !v.slotNote.empty()) { text(REG, v.slotNote, xx, ay, size, WHITE, -1, 0.06f); continue; }
        if (touch()) {
            const float mid = ay - 0.35f * size;
            if (!asks) { if (!s.empty) button(xx, mid, "ERASE", false, Menu::T_ERASE, size, 40); continue; }
            const float lx = xx + text(REG, "ERASE IT?", xx, ay, size, WHITE, -1, 0.06f) + 34;
            button(lx + button(lx, mid, "YES", false, Menu::T_YES, size, 34) + 24, mid, "NO", false, Menu::T_NO, size, 34);
            continue;
        }
        const auto word = [&](const char* t, float lx, bool sel, Menu::What what) {
            const float tw = text(REG, t, lx, ay, size, hex(0xffffff, sel && here ? 1.f : DIM), -1, 0.06f);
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
    if (*what) text(REG, what, x, y - size * 1.5f, 32, hex(0xffffff, 0.8f), -1, 0.2f);
    std::string s = v.text;
    while (!s.empty() && width(REG, s, size) > w - size) s.erase(0, 1);
    const float tw = text(REG, s, x, y, size, WHITE);
    const bool here = !v.onShuffle;
    if (here && std::fmod(v.t, 1.f) < 0.6f && !m.fetching()) rect(x + tw + size * 0.08f, y - size * 0.78f, size * 0.07f, size, WHITE);
    rect(x, y + size * 0.36f, w, 4, hex(0xffffff, here ? 1.f : 0.5f));
}
