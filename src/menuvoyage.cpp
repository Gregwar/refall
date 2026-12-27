// The Voyage's screen (menulook.hpp): along the galaxy's arm to its heart, a little planet to a level. The levels beaten
// are in their colours, those of a perfect clear rimmed in gold; the one to beat is still in shadow, its edge alight; the
// locked ones are all the same grey. The camera goes with the cursor, or stands back to hold the whole voyage: another
// spiral, all of its levels on it about as far apart one as the next. From one to the other the arm unwinds.
#include <algorithm>
#include <cmath>

#include "menulook.hpp"
#include "text.hpp"

namespace {
const Col WHITE = hex(0xffffff), GOLD = hex(0xffcf6b), GREY = hex(0x8d8d98);
constexpr float STEP = 0.292f, TIGHT = 0.185f; // the angle from a level to the next, how fast the arm winds in
constexpr float WIDE_TIGHT = 0.112f;           // the same, the whole voyage in view
constexpr float OPENING = 2.6f, TRAVEL = 1.25f; // seconds: the whole voyage shown as one comes in, the camera's way to it or back
} // namespace

MenuLook::Arm MenuLook::close() const {
    return v.portrait ? Arm{{600, TOP + 590}, 385, 0.88f, 1.96f, TIGHT, 58.f} : Arm{{0.5f * VW + 465, 488}, 490, 0.67f, 2.10f, TIGHT, 73.f};
}

MenuLook::Whole MenuLook::whole() const {
    const float step = std::min(0.30f, 11.9f / (float)std::max(1, n() - 1)); // (under two turns)
    return v.portrait ? Whole{{545, TOP + 640}, 455, 0.92f, 2.15f, step, n()} : Whole{{0.5f * VW + 330, 528}, 560, 0.72f, 2.35f, step, n()};
}

// Where along that spiral a level is, in steps: between even angles and even lengths.
float MenuLook::Whole::warp(float level) const {
    const float N = (float)std::max(1, n - 1), in = 1.f - std::exp(-WIDE_TIGHT * step * N);
    return 0.30f * level - 0.70f * std::log(std::max(0.02f, 1.f - in * level / N)) / (WIDE_TIGHT * step);
}

float MenuLook::go() const { return go_.set ? std::clamp(go_.x, 0.f, (float)std::max(0, n() - 1)) * ss(0.25f, 0.95f, there(Menu::CAMPAIGN)) : 0.f; }

MenuLook::At MenuLook::place(float d) const {
    const Arm f = close();
    const float a = f.at - STEP * d, s = std::exp(-TIGHT * STEP * d);
    if (wideE_ <= 0.f) return {f.c.x + f.r * s * std::cos(a), f.c.y + f.r * f.squash * s * std::sin(a), s};
    const Whole q = whole();
    const float at = d + go(), W = q.warp(at), E = wideE_;
    const float th = lerpf(a, q.at + turns_ - q.step * W, E), r = std::exp(lerpf(std::log(f.r * s), std::log(q.r) - WIDE_TIGHT * q.step * W, E));
    const float gap = q.r * std::exp(-WIDE_TIGHT * q.step * W) * q.step * (q.warp(at + 0.5f) - q.warp(at - 0.5f)); // (from a level to the next)
    const float cx = lerpf(f.c.x, q.c.x, E), cy = lerpf(f.c.y, q.c.y, E), sq = lerpf(f.squash, q.squash, E);
    const float most = n() > 30 ? 25.f : n() > 10 ? 34.f : 42.f; // (few levels: larger)
    return {cx + r * std::cos(th), cy + r * sq * std::sin(th), std::exp(lerpf(std::log(s), std::log(std::min(most, 0.36f * gap) / planetSize()), E))};
}

// What is left behind goes out (all of it is there in the whole voyage).
float MenuLook::past(float d) const { return lerpf(1.f - ss(4.6f, 6.8f, -d), 1.f, ss(0.62f, 1.f, wideE_)); }

// How far back the camera is.
void MenuLook::widen() {
    if (n() == 0) return;
    const bool here = v.screen == Menu::CAMPAIGN;
    if (here && (was_ != Menu::CAMPAIGN || v.first)) { // one comes in: all of it for a moment, unless nothing has changed since
        const std::string now = v.voyage + "/" + std::to_string(v.diff) + "/" + std::to_string(v.cleared);
        wide_ = now != seen_;
        hold_ = wide_ ? OPENING : 0.f;
        wideT_ = wide_ ? 1.f : 0.f;
        seen_ = now;
        go_.set = false; // (the cursor stands there at once)
    } else if (here && v.t - drawnAt_ > 0.3f) { // back from a run: close, where its planets take their colours
        setWide(false);
        wideT_ = 0.f;
    }
    was_ = v.screen;
    drawnAt_ = v.t;
    if (hold_ > 0.f && (hold_ -= v.dt) <= 0.f) setWide(false);
    const float far = std::fabs(go_.x - (float)v.level); // (the cursor's own pace: gentler over a long way)
    go_.to((float)v.level, far > 6.f ? 5.f : 8.f, v.dt);
    if (wideT_ <= 0.f || wideT_ >= 1.f) { // (which way round it turns: settled while still)
        const Whole q = whole();
        turns_ = TAU * std::round((close().at - (q.at - q.step * q.warp((float)v.level))) / TAU);
    }
    wideT_ = std::clamp(wideT_ + (wide_ ? 1.f : -1.f) * v.dt / TRAVEL, 0.f, 1.f);
    wideE_ = wideT_ * wideT_ * wideT_ * (wideT_ * (wideT_ * 6.f - 15.f) + 10.f);
    drift_ = go() * (1.f - wideE_);
}

// The galaxy, under everything.
void MenuLook::behind() {
    widen();
    const float on = ss(0.30f, 1.f, there(Menu::CAMPAIGN));
    if (on <= 0.f || n() == 0) return;
    Arm f = close();
    const Whole q = whole();
    const float r0 = f.r, E = wideE_, g = go();
    if (E > 0.f) { // (the same turn from one spiral to the other as the levels', taken at the cursor)
        const float W = q.warp(g), dw = q.warp(g + 0.5f) - q.warp(g - 0.5f), step = lerpf(STEP, q.step * dw, E);
        f.at = lerpf(f.at, q.at + turns_ - q.step * W, E);
        f.r = std::exp(lerpf(std::log(f.r), std::log(q.r) - WIDE_TIGHT * q.step * W, E));
        f.c = {lerpf(f.c.x, q.c.x, E), lerpf(f.c.y, q.c.y, E)};
        f.squash = lerpf(f.squash, q.squash, E);
        f.tight = lerpf(TIGHT * STEP, WIDE_TIGHT * q.step * dw, E) / step;
        f.heart = lerpf(f.heart, v.portrait ? 74.f : 92.f, E);
    }
    galaxy(f, lerpf(r0 * 1.15f, q.r * 1.10f, E), lerpf(r0 * 2.2f, q.r * 1.7f, E), 0.9f + 0.42f * STEP * g * (1.f - E), on);
}

// The way: white where one has been, faint after, lit a little just ahead of the cursor, where RIGHT leads.
void MenuLook::way(float on) {
    const float here = go(), last = (float)(n() - 1), done = (float)v.next;
    fade(on);
    const float from = wideE_ > 0.f ? 0.f : std::max(0.f, here - 13.f);
    At q = place(from - here);
    for (float at = from; at < last - 1e-3f;) {
        const float d = at - here, to = std::min(last, at + std::clamp(0.10f * std::exp(0.03f * std::max(0.f, d)), 0.10f, 0.5f));
        const At w = place(to - here);
        const float ahead = (d >= -0.05f && d < 5.f ? 1.f - d / 5.f : 0.f) * (1.f - wideE_);
        const float a = std::max(at < done ? 0.62f : 0.26f, 0.95f * ahead) * ss(0.16f, 0.24f, w.s) * past(d);
        // (whole inks on the ground's colour: no beads where two bits meet)
        if (a > 0.02f) line(q.x, q.y, w.x, w.y, std::max(1.6f, (3.f + 2.6f * ahead) * std::min(1.4f, w.s)), mixc(hex(0x2f2378), WHITE, a));
        q = w;
        at = to;
    }
    planets(on, here);
    marks(on);
}

// A level's light at rest: whole once beaten, none for the one to beat, a little for another one open.
float MenuLook::unlit(int i) const {
    const Level& l = v.levels[(size_t)i];
    return l.cleared ? 1.f : l.open && !l.next ? 0.32f : 0.f;
}

// The planets' lights: as they are, or, for what a run changed, one after the other once one is there to see it: a level
// beaten takes its colours, a perfect clear's four their gold, the next one's lock goes.
void MenuLook::light() {
    const bool fresh = litOf_ != v.voyage || (int)lit_.size() != n();
    if (fresh) {
        litOf_ = v.voyage;
        litDiff_ = v.diff;
        quick_ = 0.f;
        lit_.assign((size_t)n(), Lit{});
        for (int i = 0; i < n(); i++) lit_[(size_t)i] = {unlit(i), v.levels[(size_t)i].open ? 1.f : 0.f, v.levels[(size_t)i].perfect ? 1.f : 0.f, -1.f};
    } else if (litDiff_ != v.diff) { // another difficulty: they turn to it together, softly
        litDiff_ = v.diff;
        quick_ = 0.4f;
    }
    if (quick_ > 0.f) {
        quick_ -= v.dt;
        const float q = quick_ > 0.f ? v.dt / 0.35f : 1.f;
        const auto to = [q](float& x, float target) { x += std::clamp(target - x, -q, q); };
        for (int i = 0; i < n(); i++) {
            Lit& a = lit_[(size_t)i];
            to(a.lit, unlit(i));
            to(a.open, v.levels[(size_t)i].open ? 1.f : 0.f);
            to(a.gold, v.levels[(size_t)i].perfect ? 1.f : 0.f);
            a.glint = -1.f;
        }
        return;
    }
    if (v.screen != Menu::CAMPAIGN || there(Menu::CAMPAIGN) < 1.f || v.enter < 0.8f) return;
    for (int i = 0; i < n(); i++) {
        const Level& l = v.levels[(size_t)i];
        Lit& a = lit_[(size_t)i];
        if (!l.cleared) a.lit = unlit(i);
        if (!l.open) a.open = 0.f;
        if (!l.perfect) a.gold = 0.f;
        if (l.cleared && a.lit < 1.f) {
            a.open = 1.f;
            a.lit = std::min(1.f, a.lit + v.dt / 1.5f);
            if (a.lit < 0.45f) return;
        } else if (l.open && a.open < 1.f) {
            a.open = std::min(1.f, a.open + v.dt / 0.7f);
            if (a.open < 1.f) return;
        } else if (l.perfect && (a.gold < 1.f || a.glint >= 0.f)) {
            a.gold = 1.f;
            a.glint = std::max(0.f, a.glint) + v.dt / 0.5f;
            if (a.glint < 0.3f) return;
            if (a.glint >= 1.f) a.glint = -1.f;
        }
    }
}

void MenuLook::planets(float on, float here) {
    light();
    const float E = wideE_, b0 = planetSize();
    for (int i = n() - 1; i >= 0; i--) { // from the farthest
        const float d = (float)i - here;
        if (E <= 0.f && d < -13.f) break;
        const At w = place(d);
        const Level& l = v.levels[(size_t)i];
        const Lit& a = lit_[(size_t)i];
        const float s = ease(6700 + i, i == v.level ? 1.f : 0.f, 16.f), deep = ss(0.16f, 0.24f, w.s), shrink = past(d);
        if (deep <= 0.f || shrink <= 0.02f) continue;
        const float big = b0 * w.s, sz = lerpf(1.f, 1.42f, s * (1.f - 0.6f * E)) * shrink, x = X(w.x), y = Y(w.y);
        if (s > 0.01f) { // the one chosen: a thin white circle round it, under its own ring
            fade(on * s);
            const float pulse = l.open ? 0.30f * std::sin(PI * std::min(1.f, v.press / 0.35f)) : 0.f;
            p.ring(x, y, (lerpf(b0 * 1.42f + 21.f, big * sz + 11.f, E) + 1.5f * std::sin(v.t * 2.f)) * (1.f + pulse) * k, 3.4f * k, WHITE);
        }
        fade(on * deep);
        const float own = 0.88f + 0.06f * (float)((i * 7 + 2) % 5); // (a little apart in size; the locked ones all the same)
        const float r = std::max(3.f, big * own * sz), rl = std::max(2.4f, big * 0.52f * sz);
        shadow(x + 0.30f * r * k, y + 0.42f * r * k, (a.open > 0.5f ? r : rl) * 1.05f * k, 0.55f * fade_);
        if (a.open < 1.f) disc(w.x, w.y, rl, withA(GREY, 1.f - a.open));
        if (a.open <= 0.f) continue;
        const bool comes = l.cleared && a.lit < 1.f && quick_ <= 0.f;
        const float beat = 1.f + 0.035f * a.lit * band[(i * 4) % MenuBeat::BANDS] + (comes ? 0.16f * std::sin(PI * a.lit) : 0.f);
        planet(i, palette(l.col), x, y, r * lerpf(0.6f, 1.f, a.open) * beat * k, ss(0.f, 1.f, a.lit), fade_ * a.open, a.gold, a.glint);
        flush();
        if (comes) // its colours come: a ring of light goes out from it
            p.ring(x, y, r * (1.2f + 1.5f * a.lit) * k, 3.f * k, withA(mixc(palette(l.col), WHITE, 0.5f), 0.8f * std::sin(PI * a.lit)));
    }
    fade(on);
}

// How far the voyage has come: a mark to a level along the frame's foot (the whole of it, once in view, says it itself).
void MenuLook::marks(float on) {
    const float a = on * (1.f - ss(0.f, 0.4f, wideE_));
    if (a <= 0.f) return;
    fade(a);
    const float x0 = v.portrait ? 70.f : 110.f, g = std::min(30.f, (VW - 2.f * x0) / (float)std::max(1, n() - 1)), y = v.portrait ? BOT - 50.f : VH - 34.f;
    for (int i = 0; i < n(); i++) {
        const Level& l = v.levels[(size_t)i];
        const float s = ease(6700 + i, i == v.level ? 1.f : 0.f, 16.f), x = x0 + g * (float)i, r = std::min(5.f, 0.3f * g);
        disc(x, y, l.open ? r : r * 0.62f, l.cleared ? mixc(GREY, palette(l.col), lit_[(size_t)i].lit) : l.open ? hex(0xfff3dc) : hex(0x5d5a78));
        if (s > 0.01f) p.ring(X(x), Y(y), (r + 6.5f) * k, 2.6f * k, hex(0xffffff, s));
    }
    fade(on);
}

// ---- its words: one block, little else

void MenuLook::top(float a) {
    const bool pt = v.portrait;
    const float x0 = pt ? 70.f : 110.f, y = pt ? TOP + 96 : 100, sz = 40;
    if (diffWas_ != v.diff && diffWas_ >= 0) diffT_ = 0.f;
    diffWas_ = v.diff;
    diffT_ += v.dt;
    // the difficulty; all five for a moment when it changes
    const float all = ease(7600, diffT_ < 2.2f ? 1.f : 0.f, 9.f);
    float x = x0;
    for (int d = 0; d < DIFF_COUNT; d++) {
        const float s = ease(7610 + d, d == v.diff ? 1.f : 0.f, 14.f);
        fade(a * std::max(all, s > 0.5f ? 1.f : 0.f));
        const float w = text(s > 0.5f ? BOLD : REG, difficultyName(d), lerpf(d == v.diff ? x0 : x, x, all), y, pt ? 38 : sz, hex(0xffffff, lerpf(0.6f, 1.f, s)), -1, 0.12f);
        x += w + (pt ? 26 : 46);
    }
    // the best run
    fade(a * (pt ? 1.f - all : 1.f));
    if (v.bestRun > 0) {
        const float w = text(BOLD, text::thousands(v.bestRun), VW - x0, y, sz, WHITE, 1, 0.02f);
        text(REG, "BEST RUN", VW - x0 - w - 20, y, 30, hex(0xffffff, 0.75f), 1, 0.12f);
    }
    // the perfect clears: how many, with the whole voyage only
    if (v.perfects > 0 && wideE_ > 0.f) {
        fade(a * ss(0.5f, 1.f, wideE_));
        const float w = text(BOLD, std::to_string(v.perfects), VW - x0, y + 58, 36, GOLD, 1);
        disc(VW - x0 - w - 28, y + 46, 9, GOLD);
    }
    fade(a);
}

void MenuLook::words(float x, float y, float w) {
    const Level& l = v.levels[(size_t)v.level];
    const float in = lerpf(0.5f, 1.f, ss(0.f, 0.16f, v.levelAge)), f0 = fade_;
    const float nw = text(LIGHT, "LEVEL " + std::to_string(v.level + 1), x - 4, y, 92, WHITE, -1, 0.06f);
    text(LIGHT, "/ " + std::to_string(n()), x + nw + 24, y, 54, hex(0xffffff, 0.8f), -1, 0.04f);
    fade(f0 * in);
    fitText(BOLD, l.universe, x, y + 122, 74, w * lerpf(1.f, 0.88f, wideE_), l.open ? palette(l.col) : hex(0xb4b4be), 0.04f, 0.55f);
    fitText(REG, l.song, x, y + 190, 46, w, hex(0xffffff, l.open ? 1.f : 0.8f), 0.01f, 0.7f);
    fitText(REG, l.artist, x, y + 240, 36, w, hex(0xffffff, 0.75f), 0.02f);
    const float held = l.open ? 0.f : 12.f * std::sin(v.press * 42.f) * std::exp(-7.f * v.press); // (OK on a locked one: its lock holds)
    if (!l.open) {
        lock(x + 14 + held, y + 312, 32, WHITE);
        text(REG, "CLEAR LEVEL " + std::to_string(v.level) + " FIRST", x + 48 + held, y + 324, 34, WHITE, -1, 0.08f);
    } else if (l.cleared) text(BOLD, "BEST " + text::thousands(l.best), x, y + 324, 36, WHITE, -1, 0.05f);
    else if (l.next) text(BOLD, "NEXT", x, y + 324, 36, GOLD, -1, 0.14f);
    fade(f0);
}

void MenuLook::hints(float x, float y, float a) {
    since_ = there(Menu::CAMPAIGN) < 0.5f ? 0.f : since_ + v.dt;
    const float h = 38;
    const bool open = v.levels[(size_t)v.level].open;
    using Hints = std::vector<std::pair<std::string, std::string>>;
    const auto row = [&](float al, const Hints& q) {
        if (al <= 0.f) return;
        fade(a * al);
        float px = x, py = y;
        for (size_t i = 0; i < q.size(); i++) {
            const float w = say(px, py, h, q[i].first, q[i].second);
            if (i == 0 && v.press < 0.3f && open) rect(px, py - h * 0.5f, cap(px, py, h, q[i].first, 0.f), h, withA(GOLD, 1.f - v.press / 0.3f), h * 0.24f);
            if (v.portrait && i % 2 == 0 && i + 1 < q.size()) { px = x; py += 58; }
            else px += w + 40;
        }
    };
    Hints q;
    if (open) q.push_back({v.pad ? "A" : "ENTER", "PLAY FROM HERE"});
    if (n() > 1) q.push_back({"^", "ALL LEVELS"});
    if (since_ < 10.f) q.push_back({v.pad ? "X" : "SPACE", "DIFFICULTY"}); // (at first only)
    if (v.level != v.next) q.push_back({v.pad ? "Y" : "END", "LEVEL TO BEAT"});
    row(hold_ > 0.f ? 0.f : 1.f - ss(0.f, 0.45f, wideE_), q);
    if (wide_ && hold_ <= 0.f) {
        q = {{v.pad ? "A" : "ENTER", "CLOSER"}};
        if (n() > WIDE_STEP) q.push_back({"^ v", std::to_string(WIDE_STEP) + " LEVELS"});
        row(ss(0.55f, 1.f, wideE_), q);
    }
    fade(a);
}

void MenuLook::voyage(float a) {
    screenPlane();
    way(ss(0.45f, 1.f, there(Menu::CAMPAIGN)));
    fade(a);
    top(a);
    if (v.portrait) words(70, TOP + 1210, 940);
    else words(110, 372, 560);
    hints(v.portrait ? 70.f : 110.f, v.portrait ? TOP + 1596 : VH - 100, a);
    fade(1.f);
}
