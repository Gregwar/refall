// What a run has to say when it ends, on nothing but the dark: a word, the score, large, a quiet line, the choices in
// plain words. For a Voyage run, its path under the score, the heart of the screen, on black: a planet to a level, in the colours of its universe, and what is new on it told once, quickly, as the
// line goes along: the levels beaten for the first time, the perfect clears, the level unlocked. For free play, the last
// universe behind them, alone, much darkened. The end of a Voyage run
// and free play's game over (the debrief: a screen of its own, a key leaves it), and PERFECT CLEAR between two songs.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "menu.hpp"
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

// The path's telling, in seconds: nothing new, it comes up whole; else the line goes along it, then the unlock.
constexpr float PATH_AT = 0.15f, PATH_FOR = 0.95f, PULSE = 0.45f, ARC_FOR = 0.4f, UNLOCK_AT = 0.05f, UNLOCK_FOR = 0.6f;
constexpr float WAVE_FOR = 0.7f; // the voyage complete: a light goes along the whole of it once
const Col GREY = hex(0x3a3d49); // the locked ones
} // namespace

void Menu::openDebrief(const Debrief& d) {
    screen_ = DEBRIEF;
    debrief_ = d;
    debT_ = 0;
    leaveT_ = -1;
    debItems_.clear();
    if (d.retry.kind != Choice::NONE) debItems_.push_back({d.free ? "PLAY AGAIN" : "RETRY LEVEL", d.retry});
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
        if (d) { debSel_ = std::clamp(debSel_ + d, 0, (int)debItems_.size() - 1); lastInput_ = time_; }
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
        lastInput_ = time_;
        dropBackdrop();
    }
    return true;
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

// ---- a level's planet

// A small ball lit from the top left, a pattern of two or three tones to a level, some with a ring. In shadow, only its
// edge on the light's side shows.
void Menu::drawLevelPlanet(int level, float x, float y, float r, float lit, float alpha) {
    if (alpha <= 0.004f || r <= 0.5f || !camp_ || level < 0 || level >= camp_->levels()) return;
    Painter& p = paint_;
    unsigned char rgb[3];
    menuUniverseColor(camp_, camp_->level(level).universe, rgb);
    const Col base = mixc(rgb8(rgb), hex(0xfff3dc), 0.12f), deep = mixc(base, hex(0x2a1a6e), 0.45f), pale = mixc(base, hex(0xfff3dc), 0.55f);
    const auto rnd = [level](int k) { const float v = std::sin((level + 1) * 12.9898f + k * 78.233f) * 43758.5453f; return v - std::floor(v); };
    const float tilt = (rnd(1) < 0.5f ? -1.f : 1.f) * (0.16f + 0.35f * rnd(2)), ct = std::cos(tilt), st = std::sin(tilt);
    const int face = level % 4;
    const bool ringed = (level * 5) % 7 < 2;
    // its ring: the far half before it, the near one over it
    const auto ring = [&](bool front) {
        const float ro = 1.72f * r, sq = 0.24f, w = std::max(1.2f, 0.17f * r);
        const Col c = withA(mixc(hex(0x2c2748), pale, 0.18f + 0.82f * lit), alpha * (front ? 1.f : 0.75f));
        const int N = 22;
        float px = 0, py = 0;
        for (int i = 0; i <= N; i++) {
            const float a = 3.14159265f * (float)i / N * (front ? 1.f : -1.f), ex = ro * std::cos(a), ey = ro * sq * std::sin(a);
            const float qx = x + ex * ct - ey * st, qy = y + ex * st + ey * ct;
            if (i > 0) p.line(px, py, qx, qy, w * (0.45f + 0.55f * std::fabs(std::sin(a))), c, 1.f);
            px = qx; py = qy;
        }
    };
    if (ringed) ring(false);
    p.circle(x, y, r, withA(mixc(hex(0x120f22), deep, lit * 0.8f), alpha)); // (its smooth edge)
    const auto tone = [&](float u, float v) { // at (u, v) of its disc
        const float d2 = u * u + v * v, z = std::sqrt(std::max(0.f, 1.f - d2));
        const float gy = v * ct - u * st - 0.30f * z, gx = u * ct + v * st; // (its own upright, seen from a little above)
        const auto band = [&](float at, float half) { return sstep((half - std::fabs(gy - at)) * r / 1.6f + 0.5f); };
        Col c = base;
        if (face == 0) { c = mixc(c, pale, band(-0.42f, 0.14f)); c = mixc(c, deep, band(0.28f, 0.15f)); }
        else if (face == 1) { const float wv = 0.07f * std::sin(gx * 5.f); c = mixc(c, deep, sstep((0.24f - std::fabs(gy + 0.05f + wv)) * r / 1.6f + 0.5f)); }
        else if (face == 2) c = mixc(c, pale, sstep((-gy - 0.62f + 0.05f * std::sin(gx * 7.f)) * r / 1.6f + 0.5f));
        else c = mixc(mixc(c, deep, sstep((gy - 0.30f) * r / 1.6f + 0.5f)), pale, band(-0.12f, 0.08f));
        const float ln = -0.50f * u - 0.62f * v + 0.60f * z, day = sstep((ln + 0.30f) / 1.1f);
        c = Col{c.r * (0.36f + 0.64f * day), c.g * (0.28f + 0.72f * day), c.b * (0.62f + 0.38f * day), 1.f};
        c = mixc(c, hex(0xfff3dc), 0.22f * sstep((ln - 0.72f) / 0.28f));
        // in shadow
        const float len = std::sqrt(d2), side = len > 1e-3f ? sstep((-0.67f * u - 0.74f * v) / len * 0.55f + 0.5f) : 0.f;
        const Col dark = mixc(mixc(hex(0x17132c), base, 0.10f), mixc(hex(0xfff0cc), base, 0.25f), sstep((len - 0.80f) / 0.2f) * side * 0.95f);
        c = mixc(dark, c, lit);
        c.a = alpha;
        return c;
    };
    const int rings = std::clamp((int)(r / 3.f), 4, 13), sectors = std::clamp((int)(r * 1.2f), 16, 48);
    const float R = r - 0.6f;
    for (int i = 0; i < rings; i++)
        for (int k = 0; k < sectors; k++) {
            const float r0 = (float)i / rings, r1 = (float)(i + 1) / rings, a0 = 6.2831853f * k / sectors, a1 = 6.2831853f * (k + 1) / sectors;
            const float q[4][2] = {{r0 * std::cos(a0), r0 * std::sin(a0)}, {r1 * std::cos(a0), r1 * std::sin(a0)}, {r1 * std::cos(a1), r1 * std::sin(a1)}, {r0 * std::cos(a1), r0 * std::sin(a1)}};
            const Col c[4] = {tone(q[0][0], q[0][1]), tone(q[1][0], q[1][1]), tone(q[2][0], q[2][1]), tone(q[3][0], q[3][1])};
            p.tri(x + R * q[0][0], y + R * q[0][1], x + R * q[1][0], y + R * q[1][1], x + R * q[2][0], y + R * q[2][1], c[0], c[1], c[2]);
            if (i > 0) p.tri(x + R * q[0][0], y + R * q[0][1], x + R * q[2][0], y + R * q[2][1], x + R * q[3][0], y + R * q[3][1], c[0], c[2], c[3]);
        }
    if (ringed) ring(true);
}

void Menu::drawLockedPlanet(float x, float y, float r, float alpha) { paint_.circle(x, y, r, withA(GREY, alpha)); }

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
    const int end = std::max(d.last, d.unlocked), n = end - d.from + 1; // (the level unlocked on it too)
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
        l.drop = std::max(2.f * l.r + (portrait_ ? 66.f : 76.f) * u, 1.3f * l.step);
    }
    l.x0 = cx - 0.5f * l.step * (float)(l.per - 1);
    l.y0 = cy - 0.5f * l.drop * (float)(l.rows - 1);
    return l;
}

float Menu::pathTime() const {
    const Debrief& d = debrief_;
    if (d.free || !camp_) return d.newBest ? COUNT_AT + COUNT_FOR + 0.3f : 0.6f;
    return PATH_AT + PATH_FOR + std::max({UNLOCK_AT + UNLOCK_FOR, ARC_FOR + 0.1f, PULSE, d.end == Debrief::COMPLETE ? WAVE_FOR : 0.f}) + 0.15f;
}

// A fine gold arc under planets, from xa to xb, drawn up to its share q, a light at its head on the way.
void Menu::drawGoldArc(float xa, float xb, float y, float sag, float q, float u, float alpha, float light) {
    if (q <= 0.f) return;
    const int N = 28;
    float ox = xa, oy = y;
    for (int j = 1; j <= N; j++) {
        const float v = (float)j / N * q, x = xa + (xb - xa) * v, yy = y + sag * 4.f * v * (1.f - v);
        paint_.line(ox, oy, x, yy, 3.f * u, withA(GOLD, alpha), 1.f);
        ox = x; oy = yy;
    }
    if (light > 0.f && q < 1.f) { paint_.setAdditive(true); paint_.glow(ox, oy, 26.f * u, withA(GOLD, light)); paint_.setAdditive(false); }
}

float Menu::drawPath(const PathLayout& l, float t, float out) {
    Painter& p = paint_;
    const Debrief& d = debrief_;
    const float u = l.u, r = l.r;
    bool isNew = d.unlocked >= 0 || d.newBest || d.end == Debrief::COMPLETE;
    for (char f : d.firsts) isNew = isNew || f;
    for (const auto& f : d.perfect) isNew = isNew || f.isNew;
    const float all = sstep((t - 0.05f) / 0.4f) * out; // (it comes up)
    const int from = d.from - l.first, last = d.last - l.first, open = d.unlocked >= 0 ? d.unlocked - l.first : -1;
    // the line's head, and when it passes a place (eased at both ends, whatever the length)
    const float span = (float)std::max(1, last - from);
    const float head = !isNew ? (float)last : (float)from + span * (0.5f - 0.5f * std::cos(3.14159265f * std::clamp((t - PATH_AT) / PATH_FOR, 0.f, 1.f)));
    const auto passed = [&](int i) { // seconds since
        if (!isNew) return 9.f;
        return t - PATH_AT - PATH_FOR * std::acos(1.f - 2.f * std::clamp((float)(i - from) / span, 0.f, 1.f)) / 3.14159265f;
    };
    const float unlockT = open < 0 ? -1.f : t - PATH_AT - PATH_FOR - UNLOCK_AT;
    const auto ends = [&](float x) { // fading at the screen's sides
        if (!l.ends) return 1.f;
        const float m = std::min(x - (l.x0 - 0.75f * l.step), l.x0 + l.step * ((float)l.per - 0.25f) - x);
        return sstep(m / (1.5f * l.step));
    };
    // the line: the voyage's, faint, then the run's over it (up to the level unlocked, as it opens)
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
    const float reach = open > last ? head + (float)(open - last) * sstep(unlockT / 0.25f) : head;
    stroke(lo, hi, 2.f * u, hex(0x34374a, all));
    stroke((float)from, reach, 3.f * u, hex(0xb9bccb, all));
    if (l.ends && l.first + l.count < camp_->levels()) { // (on past the last place, and before the first)
        const float x = l.x0 + l.step * (float)(l.per - 1);
        p.line(x, l.y0, x + 0.7f * l.step, l.y0, 2.f * u, hex(0x34374a, all * ends(x + 0.3f * l.step)), 1.f);
    }
    // the perfect clears: a fine gold arc under their planets, drawn once from the first to the last
    for (const auto& f : d.perfect) {
        const float k = f.isNew ? easeOut((passed(f.last - l.first) - 0.05f) / ARC_FOR) : 1.f;
        if (k <= 0.f) continue;
        for (int i = f.first - l.first; i <= f.last - l.first;) { // (a line of the path at a time)
            int e = i;
            while (e < f.last - l.first && e / l.per == (e + 1) / l.per) e++;
            const float parts = (float)(f.last - f.first + 1), k0 = (float)(i - (f.first - l.first)) / parts, k1 = (float)(e + 1 - (f.first - l.first)) / parts;
            const float q = std::clamp((k - k0) / (k1 - k0), 0.f, 1.f);
            float xa, ya, xb, yb;
            l.at((float)i, xa, ya);
            l.at((float)e, xb, yb);
            const float dir = xb >= xa ? 1.f : -1.f, pad = 0.55f * r;
            xa -= dir * pad; xb += dir * pad;
            const float y = ya + r + 15.f * u, sag = std::min(12.f * u, 0.05f * std::fabs(xb - xa));
            drawGoldArc(xa, xb, y, sag, q, u, 0.95f * all, f.isNew ? 0.45f * out : 0.f);
            i = e + 1;
        }
    }
    // the planets
    for (int i = 0; i < l.count; i++) {
        const int level = l.first + i;
        if (level < 0 || level >= camp_->levels()) continue;
        float x, y;
        l.at((float)i, x, y);
        const bool run = i >= from && i <= last, lost = i == last && !d.lastSurvived;
        const float a = all * ends(x);
        if (!run && i != open) { // the voyage round the run: small, quiet, its levels as they are
            const bool isOpen = progress_ && progress_->levelOpen(level, d.difficulty), done = progress_ && progress_->levelBeaten(level, d.difficulty);
            p.circle(x, y, 0.62f * r + 3.f * u, hex(0x000000, a));
            if (!isOpen) drawLockedPlanet(x, y, 0.62f * r, a);
            else drawLevelPlanet(level, x, y, 0.62f * r, done ? 1.f : 0.f, 0.45f * a);
            continue;
        }
        const float since = i == open && !run ? unlockT : passed(i), come = sstep(since / 0.25f);
        const bool first = run && i - from < (int)d.firsts.size() && d.firsts[(size_t)(i - from)];
        // beaten for the first time: a small rise and swell as the line passes
        const float bump = first && isNew && since > 0.f && since < PULSE ? std::sin(3.14159265f * since / PULSE) : 0.f;
        const float wave = d.end == Debrief::COMPLETE ? std::exp(-std::pow(((t - PATH_AT - PATH_FOR) / WAVE_FOR * (span + 6.f) - 3.f - (float)(i - from)) / (0.10f * span + 0.8f), 2.f)) : 0.f;
        const float ry = y - 0.16f * r * bump, rr = r * (1.f + 0.13f * bump + 0.10f * wave) * (come < 1.f && isNew ? 0.62f + 0.38f * come : 1.f);
        if (bump > 0.f || wave > 0.02f) {
            unsigned char rgb[3];
            menuUniverseColor(camp_, camp_->level(level).universe, rgb);
            p.setAdditive(true);
            p.glow(x, ry, 1.9f * r, withA(mixc(rgb8(rgb), INK, 0.3f), (0.30f * bump + 0.30f * wave) * out));
            p.setAdditive(false);
        }
        p.circle(x, ry, rr + 4.f * u, hex(0x000000, a)); // (the line stops short of it)
        if (come < 1.f) drawLockedPlanet(x, ry, rr, a * (1.f - come));
        if (come > 0.f) drawLevelPlanet(level, x, ry, rr, run && !lost ? 1.f : 0.f, a * come);
        if (lost) p.ring(x, ry, rr + 9.f * u, 2.5f * u, withA(INK, 0.9f * a * come));
        if (i == open) { // the unlock: a ring of light, brief
            const float k = unlockT / UNLOCK_FOR;
            if (k > 0.f && k < 1.f) {
                p.setAdditive(true);
                p.ring(x, ry, rr + (12.f * u + 0.9f * r * easeOut(k)), (3.5f - 2.f * k) * u, withA(mixc(GOLD, INK, 0.5f), 0.85f * (1.f - k) * (1.f - k) * out));
                p.glow(x, ry, 1.8f * r, withA(INK, 0.22f * std::sin(3.14159265f * k) * out));
                p.setAdditive(false);
            }
        }
    }
    // the numbers: the first, the last, the one unlocked, with its universe's name
    const float ns = std::min(WORDS * u, std::max(26.f * u, 0.9f * r)), below = r + 15.f * u + 12.f * u + 0.9f * ns;
    float low = l.y0 + l.drop * (float)(l.rows - 1) + below;
    const auto number = [&](int i, float a, float ink) {
        float x, y;
        l.at((float)i, x, y);
        p.text(F::JOSEFIN, std::to_string(l.first + i + 1), x, y + below, ns, withA(INK, ink * a), 0, 0.05f);
    };
    const float now = isNew ? sstep(passed(last) / 0.3f) * out : all;
    number(from, all, QUIET);
    if (last != from && last != open) number(last, now, QUIET);
    if (open >= 0) {
        const float a = sstep((unlockT - 0.1f) / 0.35f) * out;
        number(open, a, 1.f);
        int v = -1;
        const int un = universes::parse(camp_->level(d.unlocked).universe, &v);
        if (un >= 0) {
            float x, y;
            l.at((float)open, x, y);
            const std::string name = universes::entry(un).name;
            const float half = 0.5f * p.width(F::JOSEFIN, name, ns, TRACK), edge = 40.f * u;
            x = std::clamp(x, edge + half, std::max(edge + half, fw_ - edge - half));
            p.text(F::JOSEFIN, name, x, y + below + 1.25f * ns, ns, withA(INK, a), 0, TRACK);
            low = std::max(low, y + below + 1.25f * ns);
        }
    }
    return low;
}

// ---- the debrief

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
        b *= out;
        if (b > 0.002f) p.image(backdrop_, (w - bw) * 0.5f, (h - bh) * 0.5f, bw, bh, Col{b, b, b, 1.f}, true);
    }
    // the layout: a middle axis; a layout unit is a 1080th of the height (portrait: of the width)
    const float u = portrait_ ? pk_ : std::min(w / 1920.f, h / 1080.f), cx = w * 0.5f;
    const float cy = portrait_ ? 0.5f * (pTop_ + pBottom_) * pk_ : h * 0.5f;
    const float room = w - (portrait_ ? 120.f : 240.f) * u;
    const float ws = WORDS * (portrait_ ? 1.05f : 1.f) * u, cs = CHOICES * (portrait_ ? 1.15f : 1.f) * u;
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
    drawFigures(shown, d.score, cx, base, size, withA(mixc(INK, GOLD, gold), at(joy ? c0 - 0.1f : 0.1f)), joy ? sstep((k - 0.97f) / 0.03f) : 1.f);
    // the word over it
    const bool bestWord = d.newBest && d.end != Debrief::COMPLETE;
    const char* word = bestWord ? "NEW BEST" : d.end == Debrief::OVER ? "GAME OVER" : d.end == Debrief::COMPLETE ? "VOYAGE COMPLETE" : "";
    p.text(F::JOSEFIN, word, cx, base - cap - (path ? 52.f : 62.f) * u, ws, bestWord ? withA(GOLD, gold * out) : withA(INK, QUIET * at(0.f)), 0, 0.35f);
    if (joy && !path) drawLight(cx, base + 58 * u, 760 * u, (t - COUNT_AT - COUNT_FOR * 0.55f) / 1.6f, d.newBest ? GOLD : INK, u);
    float y = path ? drawPath(l, t, out) + (portrait_ ? 100.f : l.rows > 1 ? 74.f : 92.f) * u : base + 128 * u;
    // the quiet line: the lines, the difficulty, the best, free play's level (on two lines when it doesn't fit)
    std::vector<std::pair<std::string, bool>> bits;
    if (d.free) bits.push_back({"LEVEL " + std::to_string(d.last), false});
    bits.push_back({text::thousands(d.lines) + (d.lines == 1 ? " LINE" : " LINES"), false});
    bits.push_back({difficultyName(d.difficulty), false});
    if (d.newBest && !bestWord) bits.push_back({"NEW BEST", true});
    else if (!d.newBest && d.best > 0) bits.push_back({"BEST " + text::thousands(d.best), false});
    const float sp = 56 * u, a1 = at(0.25f);
    auto widthOf = [&](size_t i) { return p.width(F::JOSEFIN, bits[i].first, ws, TRACK); };
    for (size_t i = 0; i < bits.size();) {
        size_t e = i;
        float lw = 0;
        while (e < bits.size() && (e == i || lw + sp + widthOf(e) <= room)) { lw += (e > i ? sp : 0.f) + widthOf(e); e++; }
        float x = cx - lw * 0.5f;
        for (; i < e; i++) {
            p.text(F::JOSEFIN, bits[i].first, x, y, ws, bits[i].second ? withA(GOLD, gold * out) : withA(INK, QUIET * a1), -1, TRACK);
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
        if (portrait_) yc += 104 * u;
        else x += cw[i] + gapc;
    }
}

// PERFECT CLEAR, between two songs, on the black: its levels' planets as the debrief's path shows them, one after the
// other, the gold arc drawn under them, and the two words over them.
void Menu::drawPerfectClear(int w, int h, float t, float alpha, int first, int count) {
    if (alpha <= 0.f || t <= 0.f || count <= 0) return;
    Painter& p = paint_;
    p.begin(w, h);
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
        drawLevelPlanet(first + i, x, y, rr, 1.f, alpha * come);
    }
    const float pad = 0.55f * r, wide = x1 - x0 + 2.f * pad;
    drawGoldArc(x0 - pad, x1 + pad, cy + r + 15.f * u, std::min(12.f * u, 0.05f * wide), easeOut((t - EACH * (float)count) / 0.5f), u, 0.95f * alpha, 0.45f * alpha);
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
