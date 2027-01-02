// CUSTOM's screens (free play, in the code): what to play (the mode, the difficulty, the playlist, the starting level, the worlds: a framed row
// to each, those a mode has no use for gone) and the worlds themselves, all of them as planets, switched on and off.
// The keys (Menu) and the drawing (MenuLook).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "game.hpp"
#include "library.hpp"
#include "menu.hpp"
#include "menulook.hpp"
#include "text.hpp"
#include "youtube.hpp"

// ---- the keys

void Menu::updateFree(const Input& in, int dx, int dy, Choice& ch) {
    const bool ok = in.pressed(A_UI_OK), back = in.pressed(A_UI_BACK);
    const auto play = [&](const std::string& playlist) {
        ch.kind = Choice::PLAY_FREE;
        ch.mode = freeMode_;
        ch.difficulty = freeDiff_;
        ch.freeLevel = freeLevel();
        ch.worlds = worldsOn();
        ch.variantsOff = variantsLeftOut();
        ch.playlist = playlist;
    };
    const auto choices = plChoices();
    const int nCh = (int)choices.size() + 1; // the last: add a playlist
    if (editing_) { // typing or pasting a playlist link
        if (!fetch_.valid()) {
            editText_ += in.typed();
            if (in.pressed(A_UI_PASTE))
                for (char c : in.clipboard())
                    if (c >= 32 && c < 127) editText_ += c;
            for (int i = 0; i < in.repeatSteps(A_UI_ERASE) && !editText_.empty(); i++) editText_.pop_back();
            if (editText_.size() > 300) editText_.resize(300);
            if (in.pressed(A_UI_ENTER)) {
                std::string err;
                const std::string url = normalizePlaylistInput(editText_, &err);
                if (url.empty()) { plMsg_ = err; plMsgBad_ = true; }
                else {
                    plMsg_ = "READING THE PLAYLIST...";
                    plMsgBad_ = false;
                    fetch_ = std::async(std::launch::async, [url]() {
                        Fetched f;
                        f.url = url;
                        const std::vector<std::string> entries = resolveYoutube(url);
                        if (entries.empty()) { f.error = "Couldn't read it: offline, private, or empty?"; return f; }
                        f.count = (int)entries.size();
                        f.title = url == DEFAULT_PLAYLIST ? std::string(GAME_TITLE) + " playlist" : youtubeTitle(url);
                        if (f.title.empty()) f.title = playlistIdOf(url).empty() ? "YouTube video" : "Playlist " + playlistIdOf(url);
                        f.ok = true;
                        return f;
                    });
                }
            }
        }
        if (in.pressed(A_UI_BACK) && !in.down(A_UI_ERASE) && !fetch_.valid()) { editing_ = false; plMsg_.clear(); }
        return;
    }
    if (diffIn_) { // in the difficulty's frame: its two lines, till BACK (or OK)
        if (dy) freeRow_ = dy > 0 && freeDiff_ != DIFF_MASTER ? FR_LEVEL : FR_DIFFICULTY;
        if (freeRow_ == FR_DIFFICULTY) freeDiff_ = std::clamp(freeDiff_ + dx, 0, DIFF_COUNT - 1);
        else lvlSel_ = std::clamp(lvlSel_ + dx, 0, FREE_LEVEL_COUNT - 1);
        if (ok || back) { diffIn_ = false; freeRow_ = FR_DIFFICULTY; }
        return;
    }
    for (int i = 0; i < std::abs(dy); i++) { // to the next row there is (the level is in the difficulty's frame; a locked playlist is the only one: no choice)
        int r = freeRow_;
        do r += dy > 0 ? 1 : -1;
        while (r >= 0 && r < FREE_ROWS && (!freeRowShown(r) || r == FR_LEVEL || (r == FR_PLAYLIST && !playlists_)));
        if (r >= 0 && r < FREE_ROWS) freeRow_ = r;
    }
    if (freeRow_ == FR_MODE) freeMode_ = freemodes::SHOWN[std::clamp(freemodes::placeOf(freeMode_) + dx, 0, (int)FREE_MODE_COUNT - 1)];
    else if (freeRow_ == FR_PLAYLIST) {
        plSel_ = std::clamp(plSel_ + dx, 0, nCh - 1);
        if (in.pressed(A_UI_DELETE) && plSel_ < (int)choices.size() && choices[plSel_].url != DEFAULT_PLAYLIST &&
            choices[plSel_].url != CHILL_PLAYLIST && choices[plSel_].url != ELECTRO_PLAYLIST) {
            playlists_->remove(choices[plSel_].url);
            playlists_->save();
            plMsg_ = "REMOVED " + asciiFold(choices[plSel_].title);
            plMsgBad_ = false;
            plSel_ = std::min(plSel_, (int)plChoices().size());
        }
    }
    plSel_ = std::clamp(plSel_, 0, nCh - 1);
    if (ok) {
        if (freeRow_ == FR_DIFFICULTY) diffIn_ = true;
        else if (freeRow_ == FR_WORLDS) {
            if (oneWorld()) worldSel_ = theOne();
            worldIn_ = false;
            open(WORLDS);
        }
        else if (freeRow_ == FR_PLAYLIST && plSel_ == nCh - 1) { editing_ = true; editText_.clear(); plMsg_.clear(); }
        else {
            const PlaylistEntry e = choices[(size_t)std::min(plSel_, (int)choices.size() - 1)];
            play(e.url);
            if (playlists_) {
                playlists_->use(e);
                playlists_->save();
            }
        }
    }
    if (back) { if (freeRow_ != FR_MODE) freeRow_ = FR_MODE; else open(TITLE); }
}

// ---- the worlds

const std::vector<Menu::WorldPick>& Menu::freeWorlds() {
    if (!freeWorlds_.empty()) return freeWorlds_;
    const Campaign* c = voyages_ ? &voyages_->main() : camp_;
    std::vector<char> in((size_t)worlds::count(), 0);
    for (int l = 0; c && l < c->levels(); l++) {
        int variant = 0;
        const std::string& spec = c->level(l).world;
        const int u = spec.empty() ? -1 : worlds::parse(spec, &variant);
        if (u < 0 || in[(size_t)u] || worlds::entry(u).hidden) continue;
        in[(size_t)u] = 1;
        freeWorlds_.push_back({u, l});
    }
    for (int u = 0, face = c ? c->levels() : 0; u < worlds::count(); u++) // (those the Voyage doesn't go to: faces of their own)
        if (!in[(size_t)u] && !worlds::entry(u).hidden) freeWorlds_.push_back({u, face++});
    std::stable_sort(freeWorlds_.begin(), freeWorlds_.end(), [](const WorldPick& a, const WorldPick& b) { // (each keeps its face)
        const WorldEntry &x = worlds::entry(a.world), &y = worlds::entry(b.world);
        return x.leads != y.leads ? x.leads : text::upper(x.name) < text::upper(y.name);
    });
    return freeWorlds_;
}

// The rows they stand in: as long as each other, the longer ones in the middle.
Menu::WorldRows Menu::worldRows() {
    const int n = (int)freeWorlds().size(), rows = std::clamp(portrait_ ? 9 : 5, 1, std::max(1, n));
    std::vector<int> count((size_t)rows, n / rows), order;
    for (int r = 0; r < rows; r++) order.push_back(r);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return std::abs(2 * a - rows + 1) < std::abs(2 * b - rows + 1); });
    for (int i = 0; i < n % rows; i++) count[(size_t)order[(size_t)i]]++;
    WorldRows w;
    w.first.push_back(0);
    for (int c : count) w.first.push_back(w.first.back() + c);
    return w;
}
int Menu::WorldRows::row(int i) const {
    int r = 0;
    while (r + 1 < rows() && i >= first[(size_t)r + 1]) r++;
    return r;
}
float Menu::WorldRows::x(int i) const { // (from the middle of its row, in planets)
    const int r = row(i);
    return (float)(i - first[(size_t)r]) - 0.5f * (float)(first[(size_t)r + 1] - first[(size_t)r] - 1);
}

int Menu::theOne() {
    const auto& w = freeWorlds();
    for (int i = 0; i < (int)w.size(); i++) if (one_ == worlds::id(w[(size_t)i].world)) return i;
    return 0; // (one this version hasn't: the first, VANILLA)
}

bool Menu::variantOn(int i, int k) {
    if (oneWorld()) return i == theOne() && (oneVariant_.empty() || oneVariant_ == variantsOf(i)[(size_t)k]);
    return !variantsOff_.count(variantId(i, k));
}
void Menu::switchVariant(int i, int k) {
    const std::string id = worlds::id(freeWorlds()[(size_t)i].world);
    if (oneWorld()) { // (NONSTOP: that one; -1: any)
        one_ = id;
        oneVariant_ = k < 0 ? "" : variantsOf(i)[(size_t)k];
        return;
    }
    int on = 0;
    for (int j = 0; j < (int)variantsOf(i).size(); j++) on += variantOn(i, j);
    if (!variantOn(i, k)) variantsOff_.erase(variantId(i, k));
    else if (on > 1) variantsOff_.insert(variantId(i, k));
    else { worldsNo_ = 2.2f; refusedNow_ = true; return; }
    worldsOff_.erase(id); // (a world whose variants are chosen is played)
}
std::set<std::string> Menu::variantsLeftOut() const {
    if (!oneWorld()) return variantsOff_;
    std::set<std::string> off;
    const int u = worlds::find(one_);
    for (size_t k = 0; u >= 0 && !oneVariant_.empty() && k < worlds::entry(u).variants.size(); k++)
        if (worlds::entry(u).variants[k] != oneVariant_) off.insert(one_ + ":" + worlds::entry(u).variants[k]);
    return off;
}

int Menu::worldsOnCount() {
    int c = 0;
    for (int i = 0; i < (int)freeWorlds().size(); i++) c += worldOn(i);
    return c;
}

std::vector<char> Menu::worldsOn() const {
    if (oneWorld()) {
        std::vector<char> on((size_t)worlds::count(), 0);
        int u = 0;
        for (int i = 0; i < worlds::count(); i++) if (worlds::entry(i).leads) u = i; // (VANILLA)
        for (int i = 0; i < worlds::count(); i++) if (!worlds::entry(i).hidden && one_ == worlds::id(i)) u = i;
        on[(size_t)u] = 1;
        return on;
    }
    if (worldsOff_.empty()) return {};
    std::vector<char> on((size_t)worlds::count(), 0);
    int c = 0;
    for (int u = 0; u < worlds::count(); u++) {
        on[(size_t)u] = !worlds::entry(u).hidden && !worldsOff_.count(worlds::id(u));
        c += on[(size_t)u];
    }
    return c ? on : std::vector<char>{};
}

void Menu::setWorldsOn(const std::vector<char>& on) {
    for (int u = 0; oneWorld() && u < (int)on.size() && u < worlds::count(); u++)
        if (on[(size_t)u]) { one_ = worlds::id(u); return; }
    worldsOff_.clear();
    for (int u = 0; !on.empty() && u < worlds::count(); u++)
        if (!worlds::entry(u).hidden && !(u < (int)on.size() && on[(size_t)u])) worldsOff_.insert(worlds::id(u));
}

// The arrows go over the planets (left and right on to the next row at a row's end), OK switches the one chosen, ALONE leaves
// it alone, ALL switches them all on again. One at least stays on.
void Menu::updateWorlds(const Input& in, int dx, int dy, float dt) {
    const int n = (int)freeWorlds().size();
    if (worldIn_ && n > 0) { // the variants of the world chosen
        const int m = (int)variantsOf(worldSel_).size(), was = variantAt_;
        variantAt_ = std::clamp(variantAt_ + dx, oneWorld() ? -1 : 0, m - 1);
        worldsNo_ = variantAt_ != was ? 0.f : std::max(0.f, worldsNo_ - dt);
        if (in.pressed(A_UI_BACK) || in.pressed(A_UI_MORE)) worldIn_ = false;
        else if (oneWorld()) {
            if (in.pressed(A_UI_OK)) { switchVariant(worldSel_, variantAt_); open(FREE); freeRow_ = FR_WORLDS; }
        } else if (in.pressed(A_UI_ALL) || in.pressed(A_UI_LAST)) {
            for (int k = 0; k < m; k++) variantsOff_.erase(variantId(worldSel_, k));
        } else if (in.pressed(A_UI_ALT)) {
            for (int k = 0; k < m; k++) if (k != variantAt_) variantsOff_.insert(variantId(worldSel_, k));
            variantsOff_.erase(variantId(worldSel_, variantAt_));
            worldsOff_.erase(worlds::id(freeWorlds_[(size_t)worldSel_].world));
        } else if (in.pressed(A_UI_OK)) switchVariant(worldSel_, variantAt_);
        return;
    }
    if (in.pressed(A_UI_BACK) || n == 0) {
        open(FREE);
        freeRow_ = FR_WORLDS;
        return;
    }
    const WorldRows w = worldRows();
    const int was = worldSel_;
    worldSel_ = std::clamp(worldSel_ + dx, 0, n - 1);
    if (dy) { // the nearest one of the row over or under
        const int r = w.row(worldSel_), to = std::clamp(r + dy, 0, w.rows() - 1);
        const float x = w.x(worldSel_);
        int best = worldSel_;
        float least = 1e9f;
        for (int i = w.first[(size_t)to]; to != r && i < w.first[(size_t)to + 1]; i++)
            if (const float d = std::fabs(w.x(i) - x + 0.01f); d < least) { least = d; best = i; }
        worldSel_ = best;
    }
    worldsNo_ = worldSel_ != was ? 0.f : std::max(0.f, worldsNo_ - dt);
    const auto idOf = [&](int i) { return std::string(worlds::id(freeWorlds_[(size_t)i].world)); };
    if (in.pressed(A_UI_MORE)) {
        worldIn_ = true;
        variantAt_ = oneWorld() ? -1 : 0;
        for (int k = 0; oneWorld() && worldSel_ == theOne() && k < (int)variantsOf(worldSel_).size(); k++) if (oneVariant_ == variantsOf(worldSel_)[(size_t)k]) variantAt_ = k;
    } else if (oneWorld()) { // (NONSTOP: chosen, and back)
        if (!in.pressed(A_UI_OK)) return;
        if (idOf(worldSel_) != one_) oneVariant_.clear();
        one_ = idOf(worldSel_);
        open(FREE);
        freeRow_ = FR_WORLDS;
    } else if (in.pressed(A_UI_ALL) || in.pressed(A_UI_LAST)) { worldsOff_.clear(); variantsOff_.clear(); worldsNo_ = 0; } // (the pad's Y is the second action too: this one first)
    else if (in.pressed(A_UI_ALT)) {
        for (int i = 0; i < n; i++)
            if (i != worldSel_) worldsOff_.insert(idOf(i));
        worldsOff_.erase(idOf(worldSel_));
        worldsNo_ = 0;
    } else if (in.pressed(A_UI_OK)) {
        if (!worldOn(worldSel_)) worldsOff_.erase(idOf(worldSel_));
        else if (worldsOnCount() > 1) worldsOff_.insert(idOf(worldSel_));
        else { worldsNo_ = 2.2f; refusedNow_ = true; }
    }
}

// ---- the drawing

namespace {
const Tone WHITE{0xffffff}, GOLD{0xffcf6b};
constexpr float DIM = 0.62f; // (as the other screens: nothing written fainter than this)
enum { E_CARD = 9000, E_TOP = 9010, E_SHOWN = 9020, E_MODE = 9030, E_DIFF = 9050, E_LEVEL = 9080, E_SCROLL = 9110, E_NAME = 9200, E_UNDER = 9400,
       E_DOT = 9600, E_LIT = 9700, E_ON = 9900 }; // (what each eased value is; those of an entry, + 10 its underline)
#ifdef REFALL_WEB
const char* const LOCKED = "LOCKED ON THE WEB";
#else
const char* const LOCKED = "LOCKED ON THE CONSOLE";
#endif
} // namespace

float MenuLook::sideways(float at, float w, const float more[2]) {
    return lerpf(1.f, ss(-20.f, 90.f, at), more[0]) * lerpf(1.f, ss(-20.f, 90.f, w - at), more[1]);
}

void MenuLook::letters(const std::string& s, float x, float at, float y, float size, float track, Col c, float w, const float more[2]) {
    for (size_t n = 0; n < s.size(); n++) {
        const float l = at + width(REG, s.substr(0, n), size, track), r = at + width(REG, s.substr(0, n + 1), size, track), q = sideways(0.5f * (l + r), w, more);
        if (q > 0.004f) text(REG, s.substr(n, 1), x + l, y, size, withA(c, c.a * q), -1, track);
    }
}

void MenuLook::freePlay(float a) {
    pagePlane(cam_.now, rest(Menu::FREE));
    fade(a);
    const bool pt = v.portrait;
    const float foot = (pt ? BOT : VH) - (touch() ? 90.f : 62.f);
    const bool slim = hand() > 0.f; // (a phone held flat: beside the pad's keys, fewer words)
    const float x0 = pt ? 70.f : 150.f, w0 = VW - x0 - (slim ? hand() : x0), lx = x0 + 44, x = pt ? lx : lx + (slim ? 290 : 400), w = x0 + w0 - 44 - x, y0 = pt ? TOP + 150 : 176;
    text(LIGHT, "CUSTOM", x0 - 3, y0, 84, WHITE, -1, 0.2f);
    back(pt ? x0 + 11 : 80, pt ? TOP + 20 : y0 - 30);
    // the rows' frames: the same place and height for each in every mode that has it up to it, all of them fitting the screen
    bool counted = v.playlistLocked; // (how many songs the playlists have, once known: a line more)
    for (const Card& q : v.playlists) counted = counted || q.songs > 0;
    // (upright: a frame's name PAD under its top, what it holds NEXT lower, and PAD again under its last line)
    const float PAD = 50, NEXT = 90, NAME = PAD + 33;
    const float TALL[2][Menu::FREE_ROWS] = {{168, 196, 0, counted ? 146.f : 120.f, 120},
        {NAME + NEXT + 68 + PAD, NAME + NEXT + 96 + NEXT + 16 + PAD, 0, NAME + NEXT + (counted ? 68 : 16) + PAD, NAME + NEXT + 58 + PAD}};
    const float first = y0 + (pt ? 62.f : 48.f), room = foot - 46.f - first;
    float gap = pt ? 26.f : 20.f, sum = (Menu::FREE_ROWS - 2) * gap;
    for (float t : TALL[pt]) sum += t;
    const bool few = !v.freeShown[Menu::FR_DIFFICULTY]; // (a mode with few rows: taller, the screen less empty)
    const float more = ease(E_SCROLL + 3, pt ? std::clamp(room / sum, 0.7f, 1.f) : std::clamp(room / sum, 0.8f, 1.22f) * (few ? 1.36f : 1.f), 11.f);
    gap *= more;
    const float next = NEXT * more; // (upright, from a frame's name down to what it holds)
    float at = first, top[Menu::FREE_ROWS], tall[Menu::FREE_ROWS], seen[Menu::FREE_ROWS], on[Menu::FREE_ROWS];
    for (int r = 0; r < Menu::FREE_ROWS; r++) {
        tall[r] = TALL[pt][r] * more;
        const bool shown = v.freeShown[r];
        const float was = ease(E_SHOWN + r, shown ? 1.f : 0.f, shown ? 9.f : 16.f);
        if (shown && was < 0.05f) eased_[E_TOP + r] = at; // (it comes where it belongs; the others move)
        top[r] = ease(E_TOP + r, shown ? at : eased_.count(E_TOP + r) ? eased_[E_TOP + r] : at, 11.f);
        seen[r] = was;
        on[r] = ease(E_CARD + r, shown && v.freeRow == r ? 1.f : 0.f, 14.f);
        if (shown && tall[r] > 0.f) at += tall[r] + gap;
    }
    // (the level: the lower line of the difficulty's frame)
    top[Menu::FR_LEVEL] = top[Menu::FR_DIFFICULTY] + (pt ? (NEXT + 96) * more : 0.46f * tall[Menu::FR_DIFFICULTY]);
    tall[Menu::FR_LEVEL] = top[Menu::FR_DIFFICULTY] + tall[Menu::FR_DIFFICULTY] - top[Menu::FR_LEVEL];
    tall[Menu::FR_DIFFICULTY] -= tall[Menu::FR_LEVEL];
    seen[Menu::FR_LEVEL] = seen[Menu::FR_DIFFICULTY];
    const float within = ease(E_SCROLL + 4, v.diffIn ? 1.f : 0.f, 12.f); // (in the difficulty's frame: the others wait)
    const float both1 = ease(E_CARD + 9, v.freeShown[Menu::FR_DIFFICULTY] && (v.freeRow == Menu::FR_DIFFICULTY || v.freeRow == Menu::FR_LEVEL) ? 1.f : 0.f, 14.f); // (one frame: as lit on either line)
    // a row's frame and its name; its middle (upright: the line under its name)
    const auto row = [&](int r, const char* what) {
        fade(a * seen[r] * (r == Menu::FR_DIFFICULTY || r == Menu::FR_LEVEL ? 1.f : lerpf(1.f, 0.4f, within)));
        const bool both = r == Menu::FR_DIFFICULTY;
        if (r != Menu::FR_LEVEL) card(x0, top[r], w0, tall[r] + (both ? tall[Menu::FR_LEVEL] : 0.f), both ? both1 : on[r]);
        const float y = pt ? top[r] + NAME * more : top[r] + (r == Menu::FR_DIFFICULTY ? 0.56f : r == Menu::FR_LEVEL ? 0.4f : 0.5f) * tall[r];
        text(BOLD, what, lx, pt ? y : y + 12, pt ? 46 : 34, tone(0xffffff, lerpf(0.8f, 1.f, on[r])), -1, 0.1f);
        return y;
    };
    // an entry of a row: white when it is the one, underlined in gold where the cursor is
    const float sub1 = 38 + 0.7f * (sized(28) - 28); // (from the line under it down to its second line)
    const auto entry = [&](int id, const std::string& t, const std::string& sub, float xx, float y, float sz, bool sel, bool focus) {
        const float s = ease(id, sel ? 1.f : 0.f, 14.f), fo = ease(id + 10, sel && focus ? 1.f : 0.f, 14.f);
        const float tw = text(REG, t, xx, y, sz, tone(0xffffff, lerpf(DIM, 1.f, s)), -1, 0.08f);
        rect(xx, y + sz * 0.32f, tw, 5, withA(mixc(WHITE, GOLD, fo), s * lerpf(0.55f, 1.f, fo)));
        if (!sub.empty()) text(REG, sub, xx, y + sz * 0.32f + sub1, 28, tone(0xffffff, lerpf(DIM, 0.95f, s)), -1, 0.04f);
    };
    // entries side by side, as far from each other whatever their words' lengths
    const auto apart_ = [&](const std::vector<float>& wide, std::vector<float>& xs) {
        float t = 0;
        for (float q : wide) t += q;
        const float between = std::min(150.f, (w - t) / (float)std::max<size_t>(1, wide.size() - 1));
        xs.clear();
        float xq = x;
        for (float q : wide) { xs.push_back(xq); xq += q + between; }
    };
    std::vector<float> wide, xs;
    const float sz = slim ? 37.f : 46.f, high = pt ? next : -10.f, alone = pt ? next : 14.f; // (the baseline of a name with a line under it, of one without)
    { // the modes side by side; under the one chosen, what it is and its record
        const float y = row(Menu::FR_MODE, "MODE"), ym = y + (pt ? next : -14.f);
        float sm = pt ? 42.f : slim ? 39.f : 46.f, names = 0.f;
        for (int q : freemodes::SHOWN) names += width(REG, freemodes::name(q), sm, 0.08f);
        sm *= std::min(1.f, (w - 3 * 32.f) / names); // (a narrow screen: smaller, not to touch each other)
        wide.clear();
        for (int q : freemodes::SHOWN) wide.push_back(width(REG, freemodes::name(q), sm, 0.08f));
        apart_(wide, xs);
        for (int i = 0; i < FREE_MODE_COUNT; i++) {
            const int q = freemodes::SHOWN[i];
            const bool sel = q == v.freeMode;
            const float xe = xs[(size_t)i], s = eased_.count(E_MODE + q) ? eased_[E_MODE + q] : sel ? 1.f : 0.f;
            entry(E_MODE + q, freemodes::name(q), "", xe, ym, sm, sel, v.freeRow == Menu::FR_MODE);
            hit(xe - 14, top[Menu::FR_MODE], wide[(size_t)i] + 28, tall[Menu::FR_MODE], Menu::T_FREE, Menu::FR_MODE * 16 + q);
            if (s < 0.01f) continue;
            const std::string best = v.record[q] > 0 ? "BEST " + freemodes::clock(v.record[q]) : "";
            const float a1 = width(REG, freemodes::about(q), 28, 0.04f), all = a1 + (best.empty() ? 0.f : 34 + width(BOLD, best, 30, 0.04f));
            const float xa = std::min(xe, x + w - all), ya = ym + sm * 0.32f + sub1 + 9; // (not past the frame's end)
            text(REG, freemodes::about(q), xa, ya, 28, tone(0xffffff, 0.95f * s), -1, 0.04f);
            if (!best.empty()) text(BOLD, best, xa + a1 + 34, ya, 30, withA(GOLD, s), -1, 0.04f);
        }
    }
    if (seen[Menu::FR_DIFFICULTY] > 0.01f) {
        const float y = row(Menu::FR_DIFFICULTY, "DIFFICULTY");
        float sm = sz, names = 0.f;
        for (int d = 0; d < DIFF_COUNT; d++) names += width(REG, difficultyName(d), sm, 0.08f);
        sm *= std::min(1.f, (w - 4 * 26.f) / names);
        wide.clear();
        for (int d = 0; d < DIFF_COUNT; d++) wide.push_back(width(REG, difficultyName(d), sm, 0.08f));
        apart_(wide, xs);
        for (int d = 0; d < DIFF_COUNT; d++) {
            const float xe = xs[(size_t)d], ye = y + (pt ? next : 18.f);
            entry(E_DIFF + d, difficultyName(d), "", xe, ye, sm, d == v.freeDiff, v.diffIn && v.freeRow == Menu::FR_DIFFICULTY);
            hit(xe - 13, ye - 52, wide[(size_t)d] + 26, 74, Menu::T_FREE, Menu::FR_DIFFICULTY * 16 + d);
        }
    }
    if (v.playlistLocked) { // (a padlock, its name with no line under it, dim: nothing to choose)
        const float y = row(Menu::FR_PLAYLIST, "PLAYLIST") + high, px = x + 15, py = y - 12;
        const Col c = tone(0xb9b6cc);
        p.rrectLine(X(px - 10), Y(py - 24), 20 * k, 30 * k, 10 * k, 4.5f * k, c, 1.f);
        rect(px - 15, py - 7, 30, 24, c, 5);
        text(REG, v.playlists[0].name, x + 48, y, sz, c, -1, 0.08f);
        text(REG, std::to_string(v.playlists[0].songs) + " SONGS", x + 48, y + sz * 0.32f + sub1, 28, tone(0xffffff, DIM), -1, 0.04f);
        text(REG, LOCKED, x + w, y, 28, tone(0xffffff, DIM), 1, 0.08f);
    } else {
        const float y = row(Menu::FR_PLAYLIST, "PLAYLIST");
        const bool here = v.freeRow == Menu::FR_PLAYLIST;
        if (v.typing) {
            typed(x, y + (pt ? next + 8 : 22), w, 44, "");
            said(x + w * 0.4f, pt ? y : y - 28, w * 0.6f, 1);
        } else {
            const float between = 90;
            xs.clear();
            float t = 0;
            const auto wid = [&](const Card& q) { return std::max(width(REG, q.name, sz, 0.08f), 130.f); };
            for (const Card& q : v.playlists) { xs.push_back(t); t += wid(q) + between; }
            const float sw = wid(v.playlists[(size_t)v.playlist]), last = std::max(0.f, t - between - w);
            const float scroll = ease(E_SCROLL, std::clamp(xs[(size_t)v.playlist] + sw * 0.5f - w * 0.5f, 0.f, last), 9.f);
            const float beyond[2] = {ss(0.f, 60.f, scroll), ss(0.f, 60.f, last - scroll)};
            for (int i = 0; i < (int)v.playlists.size(); i++) {
                const Card& q = v.playlists[(size_t)i];
                const float xq = xs[(size_t)i] - scroll, yq = y + (counted ? high : alone);
                if (xq + wid(q) < -20.f || xq > w + 20.f) continue;
                const float s = ease(E_NAME + i, i == v.playlist ? 1.f : 0.f, 14.f), fo = ease(E_UNDER + i, i == v.playlist && here ? 1.f : 0.f, 14.f);
                letters(q.name, x, xq, yq, sz, 0.08f, tone(0xffffff, lerpf(DIM, 1.f, s)), w, beyond);
                rect(x + xq, yq + sz * 0.32f, width(REG, q.name, sz, 0.08f), 5, withA(mixc(WHITE, GOLD, fo), s * lerpf(0.55f, 1.f, fo) * sideways(xq + 0.5f * wid(q), w, beyond)));
                if (q.songs > 0) letters(std::to_string(q.songs) + " SONGS", x, xq, yq + sz * 0.32f + 38, 28, 0.04f, tone(0xffffff, lerpf(DIM, 0.95f, s)), w, beyond);
            }
            for (const int s : {-1, 1}) // (more that way)
                if (beyond[s > 0] > 0.5f) {
                    const float cx = s < 0 ? x - 26 : x0 + w0 - 20, cy = y + (counted ? high : alone) - 16;
                    line(cx - 5.f * s, cy - 13, cx + 5.f * s, cy, 4, tone(0xffffff, 0.7f));
                    line(cx + 5.f * s, cy, cx - 5.f * s, cy + 13, 4, tone(0xffffff, 0.7f));
                }
            if (here && !(v.msg.empty() && v.hint.empty())) said(x + w * 0.4f, pt ? y : foot + 14, w * 0.6f, 1);
        }
    }
    if (seen[Menu::FR_LEVEL] > 0.01f) {
        const float y = row(Menu::FR_LEVEL, slim ? "LEVEL" : "STARTING LEVEL"), st = w / (float)Menu::FREE_LEVEL_COUNT, yl = y + (pt ? next : 14.f);
        for (int i = 0; i < Menu::FREE_LEVEL_COUNT; i++)
            entry(E_LEVEL + i, std::to_string(Menu::FREE_LEVELS[i]), "", x + (float)i * st, yl, sz, i == v.freeLevel, v.diffIn && v.freeRow == Menu::FR_LEVEL);
        for (int i = 0; i < Menu::FREE_LEVEL_COUNT && v.freeDiff != DIFF_MASTER; i++) hit(x + ((float)i - 0.2f) * st, top[Menu::FR_LEVEL], st, tall[Menu::FR_LEVEL], Menu::T_FREE, Menu::FR_LEVEL * 16 + i);
        if (v.hyperFrom < Menu::FREE_LEVEL_COUNT) // (from there on, the pieces fall at once; on an upright phone, over them: no room under)
            text(REG, "HYPERDROP", pt ? std::max(x + (float)v.hyperFrom * st, lx + width(BOLD, "STARTING LEVEL", 46, 0.1f) + 36) : x + (float)v.hyperFrom * st, pt ? y : yl + sz * 0.32f + 24.f, pt ? 28.f : 22.f, GOLD, -1, 0.08f);
    }
    if (!v.worlds.empty()) { // the worlds: how many, a dot to each, in its colour while it is on
        const float y = row(Menu::FR_WORLDS, v.oneWorld ? "WORLD" : "WORLDS"), ye = y + (pt ? next : 14.f);
        entry(E_DOT - 20, v.worldsState, "", x, ye, sz, true, v.freeRow == Menu::FR_WORLDS);
        hit(x0, top[Menu::FR_WORLDS], w0, tall[Menu::FR_WORLDS], Menu::T_ROW, Menu::FR_WORLDS);
        const int n = (int)v.worlds.size();
        const float from = pt ? 0.f : std::max(slim ? 0.f : 330.f, width(REG, v.worldsState, sz, 0.08f) + 60.f), st = std::min(20.f, (w - from) / (float)n), yd = pt ? ye + 52 : ye - 16;
        for (int i = 0; i < n; i++) {
            const float l = ease(E_DOT + i, v.worlds[(size_t)i].on ? 1.f : 0.f, 10.f), dr = std::min(6.f, 0.4f * st) * lerpf(0.75f, 1.f, l);
            if (plain(v.worlds[(size_t)i].col) && menuLight > 0.f) disc(x + from + ((float)i + 0.5f) * st, yd, dr + 2.f, tone(0x6d6a88, menuLight)); // (a white one, edged on the light ground)
            disc(x + from + ((float)i + 0.5f) * st, yd, dr, mixc(tone(0x6d6a88), v.worlds[(size_t)i].col, l));
        }
    }
    fade(a);
    if (touch()) button(pt ? VW - x0 - width(REG, "PLAY", 40, 0.12f) - 128 : x0, foot + 20, "PLAY", true, Menu::T_PLAY, 40, 64); // (upright, at the right, under the thumb)
    else if (v.diffIn) say(x0, foot, 46, v.pad ? "B" : "ESC", "DONE");
    else say(x0, foot, 46, v.pad ? "A" : "ENTER",
        v.typing ? "READ IT" : v.freeRow == Menu::FR_DIFFICULTY ? "SET IT" : v.freeRow == Menu::FR_WORLDS ? v.oneWorld ? "CHOOSE IT" : "CHOOSE THEM" : v.freeRow == Menu::FR_PLAYLIST && v.playlist + 1 == (int)v.playlists.size() ? "ADD A PLAYLIST" : "PLAY");
    fade(1.f);
}

// All the worlds at once, in rows bent like far orbits, each the planet it is in the Voyage: in its colours while it is on,
// in the Voyage's grey while it is off; the one chosen ringed, its name under them.
void MenuLook::worldsPage(float a) {
    pagePlane(cam_.now, rest(Menu::WORLDS));
    fade(a);
    const bool pt = v.portrait;
    const float x0 = pt ? 70.f : 150.f, y0 = pt ? TOP + 150 : 176, foot = (pt ? BOT : VH) - 62.f;
    const float side = hand() > 0.f ? hand() : x0, mid = 0.5f * (VW + x0 - side); // (a phone held flat: beside the pad's keys)
    const float tw = text(LIGHT, v.oneWorld ? "WORLD" : "WORLDS", x0 - 3, y0, 84, WHITE, -1, 0.2f);
    const int n = (int)v.worlds.size();
    if (n == 0) { fade(1.f); return; }
    { // how many are on
        const std::string s = v.oneWorld ? "THE ONE TO PLAY IN" : v.worldsOn == n ? "ALL ON" : std::to_string(v.worldsOn) + " OF " + std::to_string(n) + " ON";
        if (pt) text(REG, s, x0, y0 + 62, 36, tone(0xffffff, 0.8f), -1, 0.1f);
        else text(REG, s, x0 + tw + 60, y0 - 2, 36, tone(0xffffff, 0.8f), -1, 0.1f);
    }
    back(pt ? x0 + 11 : 80, pt ? TOP + 20 : y0 - 30);
    const Menu::WorldRows q = m.worldRows();
    float most = 1.f;
    for (int r = 0; r < q.rows(); r++) most = std::max(most, (float)(q.first[(size_t)r + 1] - q.first[(size_t)r]));
    const float wordsY = pt ? foot - (touch() ? 330.f : 380.f) : foot - (touch() ? 172.f : 140.f); // (the name's line)
    const float ground = y0 + (pt ? 110.f : 40.f), room = wordsY - (pt ? 150.f : 96.f) - ground, bend = pt ? 26.f : 44.f;
    const float dx = std::min((VW - x0 - side + 40.f) / most, pt ? 150.f : 140.f), dy = std::min((room - bend) / (float)q.rows(), 1.02f * dx), R = std::min(0.32f * dx, 0.37f * dy);
    const float top = ground + 0.5f * (room - bend - dy * (float)q.rows()) + 0.5f * dy;
    if (std::abs(v.worldsOn - worldsWere_) > 1) wave_ = worldsWere_ < 0 ? 99.f : 0.f;
    worldsWere_ = v.worldsOn;
    wave_ += v.dt;
    const float cx = q.x(v.world), cy = (float)q.row(v.world);
    const auto lit1 = [&](int i) { return v.oneWorld || v.worlds[(size_t)i].on; }; // (one to choose: all in their colours)
    struct At { float x, y, r, s, l; };
    std::vector<At> at;
    for (int i = 0; i < n; i++) {
        const float u = q.x(i) / (0.5f * most), s = ease(E_ON + i, i == v.world ? 1.f : 0.f, 14.f);
        // (its colours come and go at an even pace, as a level's does in the Voyage)
        float& l = eased_.try_emplace(E_LIT + i, lit1(i) ? 1.f : 0.f).first->second;
        const bool goes = wave_ > 0.035f * std::hypot(q.x(i) - cx, (float)q.row(i) - cy);
        if (goes) l = lit1(i) ? std::min(1.f, l + v.dt / 0.45f) : std::max(0.f, l - v.dt / 0.35f);
        at.push_back({mid + q.x(i) * dx, top + (float)q.row(i) * dy + bend * u * u, R * (1.f + 0.18f * s), s, l});
        shadow(X(at.back().x + 0.30f * R), Y(at.back().y + 0.42f * R), 1.05f * at.back().r * k, 0.5f * fade_);
        hit(at.back().x - 0.5f * dx, at.back().y - 0.5f * dy, dx, dy, Menu::T_WORLD, i);
    }
    // (the ring round the one chosen: over the others, under its own)
    for (const bool chosen : {false, true}) {
        if (chosen)
            for (const At& e : at)
                if (e.s > 0.01f) p.ring(X(e.x), Y(e.y), (1.5f * e.r + 1.5f * std::sin(v.t * 2.f)) * k, 3.4f * k, withA(WHITE, e.s));
        for (int i = 0; i < n; i++) {
            const View::WorldItem& u = v.worlds[(size_t)i];
            const At& e = at[(size_t)i];
            if ((e.s > 0.01f) == chosen) planet(u.face, u.col, X(e.x), Y(e.y), e.r * k, ss(0.f, 1.f, e.l), fade_ * lerpf(1.f, 0.35f, ease(E_SCROLL + 6, v.worldIn ? 1.f : 0.f, 14.f) * (1.f - e.s))); // (in the world chosen: the others wait)
        }
        flush();
    }
    for (int i = 0; i < n; i++) // (its colours come: a ring of light goes out from it)
        if (const float l = at[(size_t)i].l; lit1(i) && l < 1.f && wave_ > 1.2f)
            p.ring(X(at[(size_t)i].x), Y(at[(size_t)i].y), at[(size_t)i].r * (1.2f + 1.0f * l) * k, 3.f * k, withA(mixc(v.worlds[(size_t)i].col, WHITE, 0.5f), 0.7f * std::sin(PI * l)));
    // the one chosen: its name in its colour, its switch, its variants, each with a dot, full while it is on
    const View::WorldItem& u = v.worlds[(size_t)std::clamp(v.world, 0, n - 1)];
    const float in = lerpf(0.45f, 1.f, ss(0.f, 0.14f, v.worldAge)), lit = at[(size_t)std::clamp(v.world, 0, n - 1)].l, wide = VW - x0 - side;
    const float inside = ease(E_SCROLL + 5, v.worldIn ? 1.f : 0.f, 14.f), vs = pt ? 32.f : 34.f, stepY = pt ? 54.f : 46.f;
    float lines = 1.f; // (the variants', as many as they need)
    {
        float xv = 0.f;
        for (int i = v.oneWorld ? -1 : 0; i < (int)v.variants.size(); i++) {
            const float w1 = 30.f + width(REG, i < 0 ? "ANY" : v.variants[(size_t)i].first, vs, 0.06f);
            if (xv > 0.f && xv + w1 > wide) { xv = 0.f; lines++; }
            xv += w1 + 38.f;
        }
    }
    // (upright there is room under the name; else its frame grows up, over the last planets)
    const float nameY = wordsY - (pt ? 0.f : stepY * (lines - 1.f) * inside), cardY = nameY - 74;
    if (inside > 0.f) {
        const float tall = (pt ? 100.f : 112.f) + stepY * lines;
        fade(a * inside);
        rect(x0 - 34, cardY, wide + 68, tall, tone(0x0a0818, 0.92f), 26);
        card(x0 - 34, cardY, wide + 68, tall, inside);
    }
    fade(a * in);
    const Col own = plain(u.col) ? WHITE : readable(u.col);
    const float nw = fitText(BOLD, u.name, x0, nameY, pt ? 60 : 64, pt ? 0.6f * wide : 900.f, mixc(tone(0xb9b6cc), own, lit), 0.04f, 0.6f);
    fade(a);
    const float sx = x0 + nw + 40;
    const auto under = [&](float x, float y, float w, bool here) { if (here) rect(x, y, w, 5, GOLD); };
    if (v.oneWorld) {
        if (u.on) text(BOLD, "CHOSEN", sx, nameY, 34, WHITE, -1, 0.1f);
    } else text(BOLD, u.on ? "ON" : "OFF", sx, nameY, 38, u.on ? WHITE : tone(0xffffff, DIM), -1, 0.1f);
    int left = 0;
    for (const auto& q : v.variants) left += q.second;
    if (inside < 1.f && (v.oneWorld ? u.on && !v.anyVariant : left < (int)v.variants.size())) { // (some left out: how many are in)
        fade(a * (1.f - inside));
        std::string one;
        for (const auto& q : v.variants) if (q.second) one = q.first;
        text(REG, left == 1 ? one : std::to_string(left) + " OF " + std::to_string(v.variants.size()) + " VARIANTS", x0, nameY + 50, 28, tone(0xffffff, 0.8f), -1, 0.06f);
        fade(a);
    }
    if (v.worldsNo > 0.f) text(REG, "ONE MUST STAY ON", x0 + wide, nameY, 28, withA(GOLD, ss(0.f, 0.25f, v.worldsNo)), 1, 0.08f);
    if (inside > 0.f) {
        fade(a * inside);
        std::vector<std::pair<std::string, bool>> items = v.variants;
        if (v.oneWorld) {
            for (auto& q : items) q.second = q.second && !v.anyVariant;
            items.insert(items.begin(), {"ANY", v.anyVariant});
        }
        const int first = v.oneWorld ? -1 : 0;
        float xv = x0, yv = nameY + 56;
        for (int i = 0; i < (int)items.size(); i++) {
            const bool on = items[(size_t)i].second && (u.on || v.oneWorld), here = v.worldIn && v.variantAt == i + first;
            const float r = 0.27f * vs, k30 = 30.f;
            if (i > 0 && xv + k30 + width(REG, items[(size_t)i].first, vs, 0.06f) > x0 + wide) { xv = x0; yv += stepY; }
            if (on) disc(xv + r, yv - 0.34f * vs, r, own);
            else p.ring(X(xv + r), Y(yv - 0.34f * vs), (r - 1.5f) * k, 2.6f * k, tone(0xffffff, 0.5f));
            const float tw = text(REG, items[(size_t)i].first, xv + k30, yv, vs, tone(0xffffff, on ? 1.f : 0.5f), -1, 0.06f);
            under(xv + k30, yv + 11, tw, here);
            if (v.worldIn) hit(xv - 12, yv - 44, tw + k30 + 24, 64, Menu::T_VARIANT, i + first);
            xv += k30 + tw + 38.f;
        }
    }
    fade(a);
    const char *okKey = v.pad ? "A" : "ENTER", *altKey = v.pad ? "X" : "SPACE", *allKey = v.pad ? "Y" : "A", *backKey = v.pad ? "B" : "ESC", *moreKey = v.pad ? "RB" : "V";
    if (touch()) {
        float bx = x0;
        const float yb = foot - 20;
        if (v.worldIn) {
            bx += button(bx, yb, "DONE", true, Menu::T_VARIANTS, 36, 40) + 26;
            if (!v.oneWorld) button(bx, yb, "ALL", false, Menu::T_ALL, 36, 34);
        } else {
            bx += button(bx, yb, v.oneWorld ? "CHOOSE" : u.on ? "OFF" : "ON", true, Menu::T_PLAY, 36, 40) + 22;
            if (!v.oneWorld) {
                bx += button(bx, yb, "ALONE", false, Menu::T_ALONE, 36, 30) + 22;
                bx += button(bx, yb, "ALL", false, Menu::T_ALL, 36, 30) + 22;
            }
            button(bx, yb, "VARIANTS", false, Menu::T_VARIANTS, 36, 30);
        }
    } else {
        std::vector<std::pair<std::string, std::string>> keys;
        if (v.worldIn) {
            keys = {{okKey, v.oneWorld ? "CHOOSE" : v.variants[(size_t)std::clamp(v.variantAt, 0, (int)v.variants.size() - 1)].second ? "SWITCH OFF" : "SWITCH ON"}};
            if (!v.oneWorld) { keys.push_back({altKey, "ALONE"}); keys.push_back({allKey, "ALL"}); }
            keys.push_back({backKey, "DONE"});
        } else if (v.oneWorld) keys = {{okKey, "CHOOSE"}, {moreKey, "VARIANTS"}};
        else keys = {{okKey, u.on ? "SWITCH OFF" : "SWITCH ON"}, {altKey, "ALONE"}, {allKey, "ALL ON"}, {moreKey, "VARIANTS"}};
        float px = x0, py = pt && keys.size() > 2 ? foot - 58 : foot;
        for (int i = 0; i < (int)keys.size(); i++) {
            const float d = say(px, py, 42, keys[(size_t)i].first, keys[(size_t)i].second);
            if (pt && keys.size() > 2 && i == (keys.size() > 3 ? 1 : 0)) { py += 62; px = x0; continue; }
            px += d + 56;
        }
    }
    fade(1.f);
}
