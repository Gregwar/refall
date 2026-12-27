// What a run has to say when it ends, on nothing but the dark: a word, the score, large, a quiet line, the choices in
// plain words. For a Voyage run, its path under the score, the heart of the screen, on black: a planet to a level, in the
// colours of its universe, and what is new on it told once, quickly, as the line goes along: the levels beaten for the first
// time, which take their colours, the perfect clears, their planets gilded. For free play, the last universe behind them,
// alone, much darkened. The end of a Voyage run
// and free play's game over (the debrief: a screen of its own, a key leaves it), and PERFECT CLEAR between two songs.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "menu.hpp"
#include "menulook.hpp"
#include "universes/registry.hpp"

namespace {
using F = Painter::Font;
float sstep(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
float easeOut(float t) { t = 1.f - std::clamp(t, 0.f, 1.f); return 1.f - t * t * t; }

constexpr float INPUT_AFTER = 0.35f; // keys are ignored this long (one meant for the game)
constexpr float LEAVE = 0.3f;        // the debrief fades to black...
constexpr float ENTER = 0.5f;        // ...then the menu's screen fades in
constexpr float COUNT_AT = 0.35f, COUNT_FOR = 1.1f; // a new best, or the voyage complete: the score counts up
constexpr float WORLD_LUMA = 0.075f; // how light the world stays behind the words (its mean, 0 .. 1)

// Two sizes of words, and the score's.
constexpr float WORDS = 36.f, CHOICES = 46.f, SCORE = 300.f;
constexpr float TRACK = 0.2f;
const Col INK = hex(0xffffff), GOLD = hex(0xffcf70);
constexpr float QUIET = 0.62f, OFF = 0.38f; // the quiet words', the other choices' opacity

// The path's telling, in seconds: nothing new, it comes up whole; else the line goes along it.
constexpr float PATH_AT = 0.15f, PATH_FOR = 0.95f, PULSE = 0.45f;
// a perfect clear's gold: once the line has passed its last planet, a light over each, one after the other
constexpr float GOLD_AT = 0.05f, GOLD_EACH = 0.09f, GOLD_FOR = 0.42f;
constexpr float WAVE_FOR = 0.7f; // the voyage complete: a light goes along the whole of it once
} // namespace

void Menu::openDebrief(const Debrief& d) {
    screen_ = DEBRIEF;
    debrief_ = d;
    debT_ = 0;
    leaveT_ = -1;
    debItems_.clear();
    if (d.retry.kind != Choice::NONE) debItems_.push_back({d.free ? (freemodes::timed(d.mode) ? "AGAIN" : "PLAY AGAIN") : "RETRY LEVEL", d.retry});
    debItems_.push_back({"MENU", Choice{}});
    debSel_ = 0;
    msgT_ = 0;
    msg_.clear();
}

void Menu::captureBackdrop(int w, int h) {
    dropBackdrop();
    if (w <= 0 || h <= 0) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glReadBuffer(GL_BACK);
    glGenTextures(1, &backdrop_);
    glBindTexture(GL_TEXTURE_2D, backdrop_);
    glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 0, 0, w, h, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    backW_ = w;
    backH_ = h;
    // how light it is, from a few of its lines: a snow field and a night end as dark as each other behind the words
    double sum = 0;
    std::vector<unsigned char> row((size_t)w * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    constexpr int ROWS = 12;
    for (int i = 0; i < ROWS; i++) {
        glReadPixels(0, std::min(h - 1, (2 * i + 1) * h / (2 * ROWS)), w, 1, GL_RGBA, GL_UNSIGNED_BYTE, row.data());
        for (int x = 0; x < w; x += 4) sum += 0.3 * row[x * 4] + 0.59 * row[x * 4 + 1] + 0.11 * row[x * 4 + 2];
    }
    backLuma_ = (float)(sum / (ROWS * ((w + 3) / 4) * 255.0));
}

void Menu::dropBackdrop() {
    if (backdrop_) glDeleteTextures(1, &backdrop_);
    backdrop_ = 0;
}

bool Menu::updateDebrief(const Input& in, float dt, Choice& out) {
    if (screen_ != DEBRIEF) return false;
    debT_ += dt;
    const Screen next = debrief_.free ? FREE : CAMPAIGN;
    if (leaveT_ < 0) {
        if (debT_ < INPUT_AFTER) return true;
        const int d = in.repeatSteps(A_UI_RIGHT) + in.repeatSteps(A_UI_DOWN) - in.repeatSteps(A_UI_LEFT) - in.repeatSteps(A_UI_UP);
        if (d) { debSel_ = std::clamp(debSel_ + d, 0, (int)debItems_.size() - 1); }
        bool go = in.pressed(A_UI_OK) || in.pressed(A_UI_ENTER);
        if (debItems_.size() == 1) // (nothing to choose: any key)
            for (Action a : {A_LEFT, A_RIGHT, A_SOFT, A_HARD, A_CW, A_CCW, A_HOLD, A_PAUSE}) go = go || in.pressed(a);
        if (in.pressed(A_UI_BACK)) { debSel_ = (int)debItems_.size() - 1; go = true; }
        if (go) leaveT_ = 0;
        else // (any other key: all of it told at once)
            for (Action a : {A_LEFT, A_RIGHT, A_SOFT, A_HARD, A_CW, A_CCW, A_HOLD, A_PAUSE, A_UI_LEFT, A_UI_RIGHT, A_UI_UP, A_UI_DOWN, A_UI_ALT})
                if (in.pressed(a)) debT_ = std::max(debT_, pathTime());
    } else if ((leaveT_ += dt) >= LEAVE) {
        out = debItems_[(size_t)debSel_].second; // (a run again, else on to the menu's screen, on the black, fading in)
        screen_ = next;
        leaveT_ = -1;
        if (out.kind == Choice::NONE) enterT_ = 0;
        dropBackdrop();
    }
    return true;
}

// The moments of the debrief told between t0 and t1 (as drawPath and the score show them): each level beaten for the first
// time as the line passes it, each planet of a new perfect clear as its light comes, a new best. A key that tells it all at
// once: the greatest of them alone.
void Menu::sayDebrief(float t0, float t1) {
    const Debrief& d = debrief_;
    const bool path = !d.free && camp_ && d.last >= d.from && d.last < camp_->levels(), all = t1 - t0 > 0.25f;
    const auto now = [&](float t) { return t > t0 && t <= t1; };
    if (path && !all) {
        const float span = (float)std::max(1, d.last - d.from);
        const auto passed = [&](int i) { return PATH_AT + PATH_FOR * std::acos(1.f - 2.f * std::clamp((float)i / span, 0.f, 1.f)) / 3.14159265f; };
        for (int i = 0; i < (int)d.firsts.size(); i++)
            if (d.firsts[(size_t)i] && now(passed(i) + 0.01f)) say(MenuSound::PLANET, i);
        for (const auto& f : d.perfect)
            for (int l = f.first; f.isNew && l <= f.last; l++)
                if (now(passed(f.last - d.from) + GOLD_AT + GOLD_EACH * (float)(l - f.first) + 0.01f)) say(MenuSound::GOLD, l - f.first);
    }
    if ((d.newBest || d.end == Debrief::COMPLETE) && now(path ? PATH_AT + PATH_FOR + 0.05f : COUNT_AT + COUNT_FOR * 0.75f)) say(MenuSound::BEST);
}

void Menu::drawEnterFade() {
    if (enterT_ >= ENTER) return;
    paint_.rrect(0, 0, fw_, fh_, 0, hex(0x000000, 1.f - sstep(enterT_ / ENTER)), 0);
}

// The score's figures, centred on x, their last one always in its place: `shown` of `n` is the count so far.
void Menu::drawFigures(int shown, int n, float x, float y, float size, Col c, float settled) {
    const std::string now = text::thousands(shown), all = text::thousands(n);
    // the places: the figures' own widths, or while they run one width for all (they'd shiver)
    const float cell = paint_.width(F::JOSEFIN_FIGURES, "0", size);
    auto adv = [&](char ch) {
        const float own = paint_.width(F::JOSEFIN_FIGURES, std::string(1, ch), size);
        return ch == ',' ? own : cell + (own - cell) * settled;
    };
    float w = 0;
    for (char ch : all) w += adv(ch);
    float at = x + w * 0.5f;
    for (size_t i = now.size(); i-- > 0;) {
        const float a = adv(now[i]);
        at -= a;
        paint_.text(F::JOSEFIN_FIGURES, std::string(1, now[i]), at + a * 0.5f, y, size, c, 0);
    }
}

// A line of light, thin, from the middle out: it opens and is gone.
void Menu::drawLight(float cx, float y, float half, float k, Col c, float u) {
    if (k <= 0.f || k >= 1.f) return;
    const float r = half * easeOut(k * 1.4f), a = std::sin(k * 3.14159265f);
    paint_.setAdditive(true);
    const Col on = withA(c, 0.9f * a * c.a), off = withA(c, 0.f); // (fading to its ends: two long points)
    paint_.tri(cx - r, y, cx, y - 1.2f * u, cx, y + 1.2f * u, off, on, on);
    paint_.tri(cx + r, y, cx, y - 1.2f * u, cx, y + 1.2f * u, off, on, on);
    paint_.glow(cx, y, 0.35f * r, withA(c, 0.06f * a * c.a));
    paint_.setAdditive(false);
}

// ---- a level's planet, the menu's own

void Menu::drawLevelPlanet(int level, float x, float y, float r, float lit, float alpha, float gold, float glint, float next) {
    if (alpha <= 0.004f || r <= 0.5f || !camp_ || level < 0 || level >= camp_->levels()) return;
    look().levelPlanet((int)std::lround(fw_), (int)std::lround(fh_), level, camp_->level(level).universe, x, y, r, lit, alpha, gold, glint, next);
}

// ---- the path

// Where its levels stand (pixels). A short run in one line across the screen, the voyage's levels before and after it on
// either side; a long one whole, in lines that turn back on themselves.
struct Menu::PathLayout {
    int first = 0;        // the level at place 0 (< 0: before the voyage's start, nothing there)
    int count = 0;        // places
    int per = 1, rows = 1;
    bool ends = false;    // one line, fading at both ends
    float x0 = 0, y0 = 0, step = 0, drop = 0, r = 0, u = 1; // place 0, between two, between two lines, a planet's radius
    void at(float s, float& x, float& y) const {
        const int i = std::clamp((int)std::floor(s), 0, std::max(0, count - 1));
        const float f = std::clamp(s - (float)i, 0.f, 1.f);
        const int row = i / per, col = i % per;
        const bool back = row % 2 != 0;
        const auto px = [&](int c) { return x0 + step * (float)(back ? per - 1 - c : c); };
        x = px(col);
        y = y0 + drop * (float)row;
        if (f <= 0.f) return;
        if (col + 1 < per) { x += (px(col + 1) - x) * f; return; }
        const float a = 3.14159265f * f; // (round to the next line)
        x += (back ? -1.f : 1.f) * 0.5f * drop * std::sin(a);
        y += 0.5f * drop * (1.f - std::cos(a));
    }
};

Menu::PathLayout Menu::pathLayout(float cx, float cy, float u) const {
    const Debrief& d = debrief_;
    PathLayout l;
    l.u = u;
    const int n = d.last - d.from + 1;
    const float room = (portrait_ ? 900.f : 1620.f) * u;
    const int line = portrait_ ? 9 : 20;
    if (n <= line - 2) {
        l.ends = true;
        l.per = l.count = std::clamp(n + 2 + (n % 2 ? 0 : 1), portrait_ ? 5 : 9, line);
        l.first = d.from - (l.count - n) / 2;
        l.step = room / (float)(l.count - 1);
        l.r = std::min((portrait_ ? 52.f : 58.f) * u, 0.345f * l.step);
    } else {
        l.first = d.from;
        l.rows = (n + line - 1) / line;
        l.per = (n + l.rows - 1) / l.rows;
        l.count = std::min(l.per * l.rows, camp_->levels() - d.from); // (its last line filled with the levels to come)
        l.step = std::min(room / (float)(l.per - 1), 110.f * u);
        l.r = 0.34f * l.step;
        l.drop = std::max(2.f * l.r + (portrait_ ? 62.f : 70.f) * u, 1.3f * l.step);
    }
    l.x0 = cx - 0.5f * l.step * (float)(l.per - 1);
    l.y0 = cy - 0.5f * l.drop * (float)(l.rows - 1);
    return l;
}

float Menu::pathTime() const {
    const Debrief& d = debrief_;
    if (d.free || !camp_) return d.newBest ? COUNT_AT + COUNT_FOR + 0.3f : 0.6f;
    return PATH_AT + PATH_FOR + std::max({GOLD_AT + 3.f * GOLD_EACH + GOLD_FOR, PULSE, d.end == Debrief::COMPLETE ? WAVE_FOR : 0.f}) + 0.15f;
}

float Menu::drawPath(const PathLayout& l, float t, float out) {
    Painter& p = paint_;
    const Debrief& d = debrief_;
    const float u = l.u, r = l.r;
    bool isNew = d.newBest || d.end == Debrief::COMPLETE;
    for (char f : d.firsts) isNew = isNew || f;
    for (const auto& f : d.perfect) isNew = isNew || f.isNew;
    const float all = sstep((t - 0.05f) / 0.4f) * out; // (it comes up)
    const int from = d.from - l.first, last = d.last - l.first;
    const int next = progress_ ? progress_->nextLevel(d.difficulty) : -1; // (the one to beat, its light round it)
    // the line's head, and when it passes a place (eased at both ends, whatever the length)
    const float span = (float)std::max(1, last - from);
    const float head = !isNew ? (float)last : (float)from + span * (0.5f - 0.5f * std::cos(3.14159265f * std::clamp((t - PATH_AT) / PATH_FOR, 0.f, 1.f)));
    const auto passed = [&](int i) { // seconds since
        if (!isNew) return 9.f;
        return t - PATH_AT - PATH_FOR * std::acos(1.f - 2.f * std::clamp((float)(i - from) / span, 0.f, 1.f)) / 3.14159265f;
    };
    const auto ends = [&](float x) { // fading at the screen's sides
        if (!l.ends) return 1.f;
        const float m = std::min(x - (l.x0 - 0.75f * l.step), l.x0 + l.step * ((float)l.per - 0.25f) - x);
        return sstep(m / (1.5f * l.step));
    };
    // the line: the voyage's, faint, then the run's over it
    const auto stroke = [&](float a, float b, float width, Col c) {
        const int N = std::max(1, (int)std::ceil((b - a) * (l.rows > 1 ? 14.f : 6.f)));
        for (int i = 0; i < N && b > a; i++) {
            float xa, ya, xb, yb;
            l.at(a + (b - a) * (float)i / N, xa, ya);
            l.at(a + (b - a) * (float)(i + 1) / N, xb, yb);
            p.line(xa, ya, xb, yb, width, withA(c, c.a * ends(0.5f * (xa + xb))), 1.f);
        }
    };
    const float lo = (float)std::max(0, -l.first), hi = (float)(std::min(camp_->levels() - l.first, l.count) - 1);
    stroke(lo, hi, 2.f * u, hex(0x34374a, all));
    stroke((float)from, head, 3.f * u, hex(0xb9bccb, all));
    if (l.ends && l.first + l.count < camp_->levels()) { // (on past the last place, and before the first)
        const float x = l.x0 + l.step * (float)(l.per - 1);
        p.line(x, l.y0, x + 0.7f * l.step, l.y0, 2.f * u, hex(0x34374a, all * ends(x + 0.3f * l.step)), 1.f);
    }
    // the gold of a level's planet: 1 when its perfect clear is made, its glint (< 0: none) when it has just been
    const auto goldOf = [&](int level, float& glint) {
        glint = -1.f;
        for (const auto& f : d.perfect)
            if (f.isNew && level >= f.first && level <= f.last) {
                const float g = (passed(f.last - l.first) - GOLD_AT - GOLD_EACH * (float)(level - f.first)) / GOLD_FOR;
                if (g <= 0.f) return 0.f;
                if (g < 1.f) glint = g;
                return 1.f;
            }
        return progress_ && progress_->perfect(camp_->zoneOf(level), d.difficulty) ? 1.f : 0.f;
    };
    // the planets
    for (int i = 0; i < l.count; i++) {
        const int level = l.first + i;
        if (level < 0 || level >= camp_->levels()) continue;
        float x, y;
        l.at((float)i, x, y);
        const bool run = i >= from && i <= last, lost = i == last && !d.lastSurvived;
        const float a = all * ends(x);
        float glint;
        const float gold = goldOf(level, glint);
        const float beckons = level == next && (run || !progress_->levelBeaten(level, d.difficulty)) ? 0.75f + 0.25f * std::sin(t * 3.f) : 0.f;
        if (!run) { // the voyage round the run: small, quiet, its levels as they are
            const bool done = progress_ && progress_->levelBeaten(level, d.difficulty);
            p.circle(x, y, 0.62f * r + 3.f * u, hex(0x000000, a));
            drawLevelPlanet(level, x, y, 0.62f * r, done ? 1.f : 0.f, 0.45f * a, done ? gold : 0.f, -1.f, beckons);
            continue;
        }
        const float since = passed(i), come = sstep(since / 0.25f); // (as the line passes, it comes forward)
        const bool first = i - from < (int)d.firsts.size() && d.firsts[(size_t)(i - from)];
        // beaten for the first time: a small rise and swell as the line passes
        const float bump = first && isNew && since > 0.f && since < PULSE ? std::sin(3.14159265f * since / PULSE) : 0.f;
        const float wave = d.end == Debrief::COMPLETE ? std::exp(-std::pow(((t - PATH_AT - PATH_FOR) / WAVE_FOR * (span + 6.f) - 3.f - (float)(i - from)) / (0.10f * span + 0.8f), 2.f)) : 0.f;
        const float ry = y - 0.16f * r * bump, rr = r * (1.f + 0.13f * bump + 0.10f * wave) * (come < 1.f && isNew ? 0.62f + 0.38f * come : 1.f);
        if (bump > 0.f || wave > 0.02f) {
            p.setAdditive(true);
            p.glow(x, ry, 1.9f * r, withA(mixc(look().levelColor(camp_->level(level).universe), INK, 0.3f), (0.30f * bump + 0.30f * wave) * out));
            p.setAdditive(false);
        }
        p.circle(x, ry, rr + 4.f * u, hex(0x000000, a)); // (the line stops short of it)
        const float lit = lost ? 0.f : first && isNew ? sstep(since / PULSE) : 1.f; // (its colours come, the first time)
        drawLevelPlanet(level, x, ry, rr, lit, a * lerpf(0.45f, 1.f, come), lost ? 0.f : gold, glint, lost ? beckons * come : 0.f);
        if (lost) p.ring(x, ry, rr + 9.f * u, 2.5f * u, withA(INK, 0.9f * a * come));
    }
    // the numbers: the first, the last
    const float ns = std::min(WORDS * u, std::max(26.f * u, 0.9f * r)), below = r + 22.f * u + 0.9f * ns;
    const float low = l.y0 + l.drop * (float)(l.rows - 1) + below;
    const auto number = [&](int i, float a, float ink) {
        float x, y;
        l.at((float)i, x, y);
        p.text(F::JOSEFIN, std::to_string(l.first + i + 1), x, y + below, ns, withA(INK, ink * a), 0, 0.05f);
    };
    const float now = isNew ? sstep(passed(last) / 0.3f) * out : all;
    number(from, all, QUIET);
    if (last != from) number(last, now, QUIET);
    return low;
}

// ---- the debrief

// A timed mode of free play's: its time, large, when it was won (gold for a new record), else GAME OVER; under it what the
// run was made of. The same places and hand as the score's.
void Menu::drawTimed(float cx, float base, float size, float room, float u, float ws, float out) {
    Painter& p = paint_;
    const Debrief& d = debrief_;
    const float t = debT_, gold = d.newBest ? sstep((t - 0.55f) / 0.4f) : 0.f;
    const auto at = [&](float t0) { return sstep((t - t0) / 0.35f) * out; };
    const std::string big = d.won ? freemodes::clock(d.time) : "GAME OVER";
    const float track = d.won ? 0.f : 0.12f;
    if (!d.won) size *= 0.62f;
    size *= std::min(1.f, room / std::max(1.f, p.width(F::JOSEFIN_LIGHT, big, size, track)));
    p.big(F::JOSEFIN_LIGHT, big, cx + 0.5f * track * size, base, size, size, withA(mixc(INK, GOLD, gold), at(0.1f)), 0, track);
    const float cap = p.capHeight(F::JOSEFIN_LIGHT, size);
    const std::string word = std::string(freemodes::name(d.mode)) + (d.newBest ? "   NEW RECORD" : "");
    p.text(F::JOSEFIN, word, cx, base - cap - 62.f * u, ws, d.newBest ? withA(GOLD, gold * out) : withA(INK, QUIET * at(0.f)), 0, 0.35f);
    if (d.newBest) drawLight(cx, base + 58 * u, 760 * u, (t - 0.6f) / 1.6f, GOLD, u);
}

void Menu::drawDebrief(int w, int h) {
    Painter& p = paint_;
    const Debrief& d = debrief_;
    p.begin(w, h);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    const bool path = !d.free && camp_ && d.last >= d.from && d.last < camp_->levels();
    const float out = leaveT_ >= 0 ? 1.f - sstep(leaveT_ / LEAVE) : 1.f, t = debT_;
    const bool joy = d.newBest || d.end == Debrief::COMPLETE;
    // the last universe, alone: it darkens and stays behind free play's words, its colours an instant for a new best; behind
    // a path, a sky of its own, it goes to black
    if (backdrop_) {
        const float k = std::max(w / (float)backW_, h / (float)backH_), bw = backW_ * k, bh = backH_ * k;
        const float dark = path ? 0.f : std::min(0.5f, WORLD_LUMA / std::max(0.01f, backLuma_));
        float b = 1.f + (dark - 1.f) * easeOut(t / (path ? 0.6f : 0.9f));
        if (joy && !path) b += std::max(0.f, std::min(0.85f, 0.3f / std::max(0.05f, backLuma_)) - dark) * sstep((t - 0.3f) / 0.5f) * (1.f - sstep((t - COUNT_AT - 0.5f) / 1.4f));
        if (d.free && freemodes::timed(d.mode)) b *= 1.f + (0.62f - 1.f) * sstep(t / 0.9f); // (thinner words over it than the score's)
        b *= out;
        if (b > 0.002f) p.image(backdrop_, (w - bw) * 0.5f, (h - bh) * 0.5f, bw, bh, Col{b, b, b, 1.f}, true);
    }
    // the layout: a middle axis; a layout unit is a 1080th of the height (portrait: of the width)
    const float u = portrait_ ? pk_ : std::min(w / 1920.f, h / 1080.f), cx = w * 0.5f;
    const float cy = portrait_ ? 0.5f * (pTop_ + pBottom_) * pk_ : h * 0.5f;
    const float room = w - (portrait_ ? 120.f : 240.f) * u;
    const float ws = WORDS * (portrait_ ? 1.05f : 1.f) * u, cs = CHOICES * (portrait_ ? 1.15f : 1.f) * u;
    const float down = std::max(104 * u, touch_ * FINGER); // (portrait: from a choice to the next)
    auto at = [&](float t0) { return sstep((t - t0) / 0.35f) * out; };
    PathLayout l;
    float size = SCORE * u, base = cy + (portrait_ ? -60.f : 30.f) * u; // the score, its baseline
    if (path) {
        l = pathLayout(cx, 0.f, u);
        const float tall = l.drop * (float)(l.rows - 1);
        size = (l.rows > 1 ? 200.f : 250.f) * u;
        const float mid = cy + (portrait_ ? 0.f : l.rows > 2 ? 40.f : l.rows > 1 ? 52.f : 62.f) * u;
        l.y0 = mid - 0.5f * tall;
        base = l.y0 - l.r - (l.rows > 1 ? 74.f : 100.f) * u;
    }
    // the score: it counts up when it is one to remember, in time with the path, and is gold once it has passed the best
    const float c0 = path ? PATH_AT : COUNT_AT, cf = path ? PATH_FOR : COUNT_FOR;
    const float k = joy ? easeOut((t - c0) / cf) : 1.f;
    const int shown = (int)std::lround((double)d.score * k);
    const float gold = d.newBest ? sstep((t - c0 - cf * 0.55f) / 0.4f) : 0.f;
    size *= std::min(1.f, room / std::max(1.f, p.width(F::JOSEFIN_FIGURES, text::thousands(d.score), size)));
    const float cap = p.capHeight(F::JOSEFIN_FIGURES, size);
    const bool timed = d.free && freemodes::timed(d.mode);
    if (timed) drawTimed(cx, base, SCORE * u, room, u, ws, out);
    else drawFigures(shown, d.score, cx, base, size, withA(mixc(INK, GOLD, gold), at(joy ? c0 - 0.1f : 0.1f)), joy ? sstep((k - 0.97f) / 0.03f) : 1.f);
    // the word over it
    const bool bestWord = d.newBest && d.end != Debrief::COMPLETE;
    const char* word = bestWord ? "NEW BEST" : d.end == Debrief::OVER ? "GAME OVER" : d.end == Debrief::COMPLETE ? "VOYAGE COMPLETE" : "";
    if (!timed) p.text(F::JOSEFIN, word, cx, base - cap - (path ? 52.f : 62.f) * u, ws, bestWord ? withA(GOLD, gold * out) : withA(INK, QUIET * at(0.f)), 0, 0.35f);
    if (joy && !path && !timed) drawLight(cx, base + 58 * u, 760 * u, (t - COUNT_AT - COUNT_FOR * 0.55f) / 1.6f, d.newBest ? GOLD : INK, u);
    float y = path ? drawPath(l, t, out) + (portrait_ ? 100.f : l.rows > 1 ? 74.f : 92.f) * u : base + 128 * u;
    // the quiet line: the lines, the difficulty, the best, free play's level (on two lines when it doesn't fit)
    std::vector<std::pair<std::string, bool>> bits;
    if (d.free && !timed) bits.push_back({"LEVEL " + std::to_string(d.last), false});
    if (timed && d.mode == FREE_FORTY && !d.won) bits.push_back({std::to_string(d.lines) + " / " + std::to_string(freemodes::FORTY) + " LINES", false});
    else if (!timed || d.mode != FREE_FORTY) bits.push_back({text::thousands(d.lines) + (d.lines == 1 ? " LINE" : " LINES"), false});
    if (timed) bits.push_back({text::thousands(d.pieces) + (d.pieces == 1 ? " PIECE" : " PIECES"), false});
    if (!timed || freemodes::levels(d.mode)) bits.push_back({difficultyName(d.difficulty), false});
    if (timed && !d.won) bits.push_back({freemodes::clock(d.time), false});
    if (timed && d.record > 0) bits.push_back({(d.newBest ? "BEFORE " : "BEST ") + freemodes::clock(d.record), false});
    if (timed) {} // (its record said above)
    else if (d.newBest && !bestWord) bits.push_back({"NEW BEST", true});
    else if (!d.newBest && d.best > 0) bits.push_back({"BEST " + text::thousands(d.best), false});
    const float sp = 56 * u, a1 = at(0.25f);
    auto widthOf = [&](size_t i) { return p.width(F::JOSEFIN, bits[i].first, ws, TRACK); };
    for (size_t i = 0; i < bits.size();) {
        size_t e = i;
        float lw = 0;
        while (e < bits.size() && (e == i || lw + sp + widthOf(e) <= room)) { lw += (e > i ? sp : 0.f) + widthOf(e); e++; }
        float x = cx - lw * 0.5f;
        for (; i < e; i++) {
            p.text(F::JOSEFIN, bits[i].first, x, y, ws, bits[i].second ? withA(GOLD, gold * out) : withA(INK, (timed ? 0.8f : QUIET) * a1), -1, TRACK);
            x += widthOf(i) + sp;
        }
        y += 62 * u;
    }
    if (!d.news.empty()) {
        std::string news = d.news;
        while (news.size() > 4 && p.width(F::JOSEFIN, news, ws, TRACK) > room) news.pop_back();
        p.text(F::JOSEFIN, news, cx, y, ws, withA(INK, at(0.4f)), 0, TRACK);
        y += 62 * u;
    }
    // the choices: the chosen one white, underlined; side by side, or one under the other in portrait
    const float a2 = at(INPUT_AFTER);
    float total = 0, gapc = 96 * u;
    std::vector<float> cw;
    for (auto& it : debItems_) { cw.push_back(p.width(F::JOSEFIN, it.first, cs, TRACK)); total += cw.back(); }
    total += gapc * (float)(debItems_.size() - 1);
    float x = cx - total * 0.5f, yc = portrait_ ? std::max(y + 70 * u, cy + 330 * u) : std::min(cy + (path ? 456.f : 420.f) * u, h - 60 * u);
    for (size_t i = 0; i < debItems_.size(); i++) {
        const bool on = (int)i == debSel_;
        const float xi = portrait_ ? cx - cw[i] * 0.5f : x;
        p.text(F::JOSEFIN, debItems_[i].first, xi, yc, cs, withA(INK, (on ? 1.f : OFF) * a2), -1, TRACK);
        if (on) p.rrect(xi, yc + 20 * u, cw[i], 3 * u, 0, withA(INK, a2), 1.f);
        if (touch_ > 0.f && t > INPUT_AFTER) targets_.push_back({xi - 0.4f * gapc, yc - cs, xi + cw[i] + 0.4f * gapc, yc + 0.5f * cs, T_CHOICE, (int)i});
        if (portrait_) yc += down;
        else x += cw[i] + gapc;
    }
}

// PERFECT CLEAR, between two songs, on the black: its levels' planets as the debrief's path shows them, one after the
// other, then the gold going over them; the two words over them.
void Menu::drawPerfectClear(int w, int h, float t, float alpha, int first, int count) {
    if (alpha <= 0.f || t <= 0.f || count <= 0) return;
    Painter& p = paint_;
    p.begin(w, h);
    fw_ = (float)w; // (the look's planets ask for the frame's size)
    fh_ = (float)h;
    const bool tall = h > w;
    const float u = tall ? w / 1080.f : std::min(w / 1920.f, h / 1080.f), cx = w * 0.5f, cy = h * (tall ? 0.46f : 0.5f) + 56 * u;
    const float step = std::min(202.f * u, (tall ? 860.f : 1620.f) * u / (float)std::max(1, count - 1)), r = std::min((tall ? 52.f : 58.f) * u, 0.345f * step);
    const float x0 = cx - 0.5f * step * (float)(count - 1), x1 = x0 + step * (float)(count - 1);
    float size = 92.f * u;
    size *= std::min(1.f, 0.86f * w / std::max(1.f, p.width(F::JOSEFIN_LIGHT, "PERFECT CLEAR", size, 0.28f)));
    p.text(F::JOSEFIN_LIGHT, "PERFECT CLEAR", cx, cy - r - 92 * u, size, withA(GOLD, sstep((t - 0.1f) / 0.4f) * alpha), 0, 0.28f);
    constexpr float EACH = 0.11f; // (from a planet to the next)
    p.line(x0, cy, x0 + (x1 - x0) * sstep(t / (EACH * (float)count + 0.1f)), cy, 3.f * u, hex(0xb9bccb, alpha), 1.f);
    for (int i = 0; i < count; i++) {
        const float since = t - EACH * (float)i, come = sstep(since / 0.25f), x = x0 + step * (float)i;
        if (come <= 0.f) continue;
        const float bump = since < PULSE ? std::sin(3.14159265f * std::clamp(since / PULSE, 0.f, 1.f)) : 0.f;
        const float y = cy - 0.16f * r * bump, rr = r * (1.f + 0.13f * bump) * (0.62f + 0.38f * come);
        p.circle(x, y, rr + 4.f * u, hex(0x000000, alpha * come));
        const float g = (t - EACH * (float)count - 0.05f - GOLD_EACH * (float)i) / GOLD_FOR;
        drawLevelPlanet(first + i, x, y, rr, 1.f, alpha * come, g > 0.f ? 1.f : 0.f, g > 0.f && g < 1.f ? g : -1.f);
    }
    p.end();
}

// Free play without the menu (songs given on the command line): a game over told over the game, the song playing on.
void Menu::drawGameOver(int w, int h, float t, int score, int best, const std::string& again) {
    Painter& p = paint_;
    p.begin(w, h);
    const bool tall = h > w;
    const float u = tall ? w / 1080.f : std::min(w / 1920.f, h / 1080.f), cx = w * 0.5f, cy = h * 0.5f, ws = WORDS * u;
    auto at = [&](float t0) { return sstep((t - t0) / 0.35f); };
    float size = SCORE * u;
    size *= std::min(1.f, 0.88f * w / std::max(1.f, p.width(F::JOSEFIN_FIGURES, text::thousands(score), size)));
    const float base = cy + 30 * u;
    p.text(F::JOSEFIN, "GAME OVER", cx, base - p.capHeight(F::JOSEFIN_FIGURES, size) - 62 * u, ws, withA(INK, QUIET * at(0.f)), 0, 0.35f);
    drawFigures(score, score, cx, base, size, withA(INK, at(0.1f)), 1.f);
    if (best > score) p.text(F::JOSEFIN, "BEST " + text::thousands(best), cx, base + 128 * u, ws, withA(INK, QUIET * at(0.25f)), 0, TRACK);
    p.text(F::JOSEFIN, again, cx, tall ? cy + 400 * u : cy + 420 * u, CHOICES * u * (tall ? 0.8f : 1.f), withA(INK, at(1.f)), 0, TRACK);
    p.end();
}
