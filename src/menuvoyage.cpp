// The Voyage's screen (menulook.hpp): along the galaxy's arm to its heart, a little planet to a level. The levels beaten
// are in their colours, those of a perfect clear rimmed in gold; the others are in grey, like moons,
// a slow light round the one to beat. The camera goes with the cursor, or stands back to hold the whole voyage: another spiral, all of its levels on it about as far apart one as the next. From
// one to the other the arm unwinds.
#include <algorithm>
#include <cmath>

#include "menulook.hpp"
#include "carddiff.hpp"
#include "layout.hpp"
#include "text.hpp"

namespace {
const Col WHITE = hex(0xffffff), GOLD = hex(0xffcf6b), GREY = hex(0x706e88);
constexpr float TIGHT = 0.185f, WIDE_TIGHT = 0.10f; // how fast the arm winds in, close and with the whole voyage in view
constexpr float APART = 132.f / 45.f;               // close, from a level to the next: in planets' radii, as seen
constexpr float WIDE_TURNS = 14.f, WIDE_APART = 100.f; // the whole voyage: how far round it winds (radians), the most from a level to the next
constexpr float WIDE_THIN = 0.25f;                  // ...a little less toward the heart: as a power of the distance to it
constexpr float ASIDE = 0.32f;                      // the chosen level's neighbours a little farther from it (levels)
constexpr float OPENING = 2.6f, TRAVEL = 1.25f; // seconds: the whole voyage shown as one comes in, the camera's way to it or back
} // namespace

MenuLook::Arm MenuLook::close() const {
    return v.portrait ? Arm{{600, TOP + 590}, 385, 0.88f, 1.96f, TIGHT, 58.f} : Arm{{0.5f * VW + 465, 488}, 490, 0.67f, 2.10f, TIGHT, 73.f};
}

MenuLook::Arm MenuLook::whole() const {
    return v.portrait ? Arm{{545, TOP + 640}, 455, 0.92f, 2.15f, WIDE_TIGHT, 74.f} : Arm{{0.5f * VW + 330, 528}, 560, 0.72f, 2.35f, WIDE_TIGHT, 92.f};
}

// How far round an arm each length along it is, the length measured as seen (the spiral leans away: at equal angles its
// levels would crowd on its sides). `thin`: lengths count for less toward the heart, as that power of the distance to it.
void MenuLook::Measure::of(const Arm& a, float thin_, float from_, float to) {
    if (a.squash == squash && a.at == at && a.tight == tight && thin_ == thin && from_ == from && !len.empty()) return;
    squash = a.squash; at = a.at; tight = a.tight; thin = thin_; from = from_;
    const int N = (int)std::ceil((to - from) / STEP);
    len.assign((size_t)N + 1, 0.f);
    double sum = 0, zero = 0;
    for (int i = 0; i < N; i++) {
        const float w = from + ((float)i + 0.5f) * STEP, th = at - w, c = std::cos(th), n = std::sin(th);
        sum += STEP * std::exp(-tight * w * (1.f - thin)) * std::hypot(n - tight * c, squash * (c + tight * n));
        len[(size_t)i + 1] = (float)sum;
        if (from + (float)(i + 1) * STEP <= 1e-4f) zero = sum;
    }
    for (float& l : len) l -= (float)zero; // (from the arm's start on)
}
float MenuLook::Measure::length(float round) const {
    const float x = std::clamp((round - from) / STEP, 0.f, (float)(len.size() - 1) - 1e-3f);
    const size_t i = (size_t)x;
    return lerpf(len[i], len[i + 1], x - (float)i);
}
float MenuLook::Measure::round(float length) const {
    const size_t i = (size_t)std::clamp((int)(std::upper_bound(len.begin(), len.end(), length) - len.begin()) - 1, 0, (int)len.size() - 2);
    return from + STEP * ((float)i + (length - len[i]) / std::max(1e-9f, len[i + 1] - len[i])); // (past its ends: straight on)
}

// The two arms measured, and the distance from a level to the next on each (in their first radius).
void MenuLook::measure() {
    // close, planets and distances grow alike along the arm: the lengths are counted in the planets' own size
    closeM_.of(close(), 1.f, -9.f, 40.f);
    closeStep_ = APART * planetSize() / close().r;
    wideM_.of(whole(), WIDE_THIN, -1.f, WIDE_TURNS + 1.f);
    wideStep_ = std::min(WIDE_APART / whole().r, wideM_.length(WIDE_TURNS) / ((float)std::max(1, n() - 1) + 2.f * ASIDE));
}

float MenuLook::go() const { return go_.set ? std::clamp(go_.x, 0.f, (float)std::max(0, n() - 1)) * ss(0.25f, 0.95f, there(Menu::CAMPAIGN)) : 0.f; }

MenuLook::At MenuLook::place(float d) const {
    const Arm f = close();
    const float a = closeM_.round(d * closeStep_), s = std::exp(-TIGHT * a);
    if (wideE_ <= 0.f) return {f.c.x + f.r * s * std::cos(f.at - a), f.c.y + f.r * f.squash * s * std::sin(f.at - a), s};
    const Arm q = whole();
    const float E = wideE_, w = wideM_.round((d + go() + ASIDE) * wideStep_);
    const float th = lerpf(f.at - a, q.at + turns_ - w, E), r = std::exp(lerpf(std::log(f.r * s), std::log(q.r) - WIDE_TIGHT * w, E));
    const float size = std::min(38.f, 0.355f * q.r * wideStep_ * std::exp(-WIDE_TIGHT * WIDE_THIN * w)) / planetSize();
    const float cx = lerpf(f.c.x, q.c.x, E), cy = lerpf(f.c.y, q.c.y, E), sq = lerpf(f.squash, q.squash, E);
    return {cx + r * std::cos(th), cy + r * sq * std::sin(th), std::exp(lerpf(std::log(s), std::log(size), E))};
}

// What is left behind goes out (all of it is there in the whole voyage).
float MenuLook::past(float d) const { return lerpf(1.f - ss(4.6f, 6.8f, -d), 1.f, ss(0.62f, 1.f, wideE_)); }

// How far back the camera is.
void MenuLook::widen() {
    if (n() == 0) return;
    measure();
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
        turns_ = TAU * std::round((close().at - whole().at + wideM_.round(((float)v.level + ASIDE) * wideStep_)) / TAU);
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
    const Arm q = whole();
    const float r0 = f.r, E = wideE_, g = go();
    if (E > 0.f) { // (the same turn from one spiral to the other as the levels', taken at the cursor)
        const auto wide = [&](float level) { return wideM_.round((level + ASIDE) * wideStep_); };
        const float w = wide(g), dw = wide(g + 0.5f) - wide(g - 0.5f), dc = closeM_.round(0.5f * closeStep_) - closeM_.round(-0.5f * closeStep_);
        f.at = lerpf(f.at, q.at + turns_ - w, E);
        f.r = std::exp(lerpf(std::log(f.r), std::log(q.r) - WIDE_TIGHT * w, E));
        f.c = {lerpf(f.c.x, q.c.x, E), lerpf(f.c.y, q.c.y, E)};
        f.squash = lerpf(f.squash, q.squash, E);
        f.tight = lerpf(TIGHT * dc, WIDE_TIGHT * dw, E) / lerpf(dc, dw, E);
        f.heart = lerpf(f.heart, q.heart, E);
    }
    galaxy(f, lerpf(r0 * 1.15f, q.r * 1.10f, E), lerpf(r0 * 2.2f, q.r * 1.7f, E), 0.9f + 0.123f * g * (1.f - E), on);
}

// The way: bright from a level beaten to the next one beaten, faint elsewhere, lit a little just ahead of the
// cursor, where RIGHT leads.
void MenuLook::way(float on) {
    const float here = go(), last = (float)(n() - 1);
    fade(on);
    const float from = wideE_ > 0.f ? 0.f : std::max(0.f, here - 13.f);
    At q = place(from - here);
    for (float at = from; at < last - 1e-3f;) {
        const int i = std::min((int)(at + 1e-3f), n() - 2);
        const bool done = v.levels[(size_t)i].cleared && v.levels[(size_t)i + 1].cleared;
        const float d = at - here, to = std::min((float)(i + 1), at + 0.1f); // (a tenth of a level at a time)
        const At w = place(to - here);
        const float ahead = (d >= -0.05f && d < 5.f ? 1.f - d / 5.f : 0.f) * (1.f - wideE_);
        const float a = std::max(done ? 0.92f : 0.22f, 0.70f * ahead) * ss(0.16f, 0.24f, w.s) * past(d);
        // (whole inks on the ground's colour: no beads where two bits meet)
        if (a > 0.02f) line(q.x, q.y, w.x, w.y, std::max(done ? 2.4f : 1.6f, ((done ? 5.f : 2.6f) + 2.f * ahead) * std::min(1.4f, w.s)), mixc(hex(0x2f2378), done ? hex(0xe9e2ff) : hex(0xa99be8), a));
        q = w;
        at = to;
    }
    planets(on, here);
    marks(on);
}

// A level's light at rest: whole once beaten.
float MenuLook::unlit(int i) const { return v.levels[(size_t)i].cleared ? 1.f : 0.f; }

// The planets' lights: as they are, or, for what a run changed, one after the other once one is there to see it: a level
// beaten takes its colours, a perfect clear's four their gold, then the light comes round the one to beat.
void MenuLook::light() {
    const bool fresh = litOf_ != v.voyage || (int)lit_.size() != n();
    if (fresh) {
        litOf_ = v.voyage;
        litDiff_ = v.diff;
        quick_ = 0.f;
        lit_.assign((size_t)n(), Lit{});
        for (int i = 0; i < n(); i++) lit_[(size_t)i] = {unlit(i), v.levels[(size_t)i].perfect ? 1.f : 0.f, -1.f, v.levels[(size_t)i].next ? 1.f : 0.f};
    } else if (litDiff_ != v.diff) { // another difficulty: they turn to it together, softly
        litDiff_ = v.diff;
        quick_ = 0.4f;
    }
    bool still = true; // (no colours on their way)
    for (int i = 0; i < n(); i++) still = still && !(v.levels[(size_t)i].cleared && lit_[(size_t)i].lit < 1.f);
    for (int i = 0; i < n(); i++) lit_[(size_t)i].next = approach(lit_[(size_t)i].next, v.levels[(size_t)i].next && still ? 1.f : 0.f, 5.f, v.dt);
    if (quick_ > 0.f) {
        quick_ -= v.dt;
        const float q = quick_ > 0.f ? v.dt / 0.35f : 1.f;
        const auto to = [q](float& x, float target) { x += std::clamp(target - x, -q, q); };
        for (int i = 0; i < n(); i++) {
            Lit& a = lit_[(size_t)i];
            to(a.lit, unlit(i));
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
        if (!l.perfect) a.gold = 0.f;
        if (l.cleared && a.lit < 1.f) {
            a.lit = std::min(1.f, a.lit + v.dt / 1.5f);
            if (a.lit < 0.45f) return;
        } else if (l.perfect && (a.gold < 1.f || a.glint >= 0.f)) {
            a.gold = 1.f;
            a.glint = std::max(0.f, a.glint) + v.dt / 0.5f;
            if (a.glint < 0.3f) return;
            if (a.glint >= 1.f) a.glint = -1.f;
        }
    }
}

// How far a level's planet reaches toward (x, y), a unit vector: its disc, the white circle round the one chosen, its ring,
// its moon's way round it.
float MenuLook::Seat::reach(float x, float y) const {
    float d = std::max(r, circle);
    if (body.ringed) {
        const float c = std::cos(body.tilt), n = std::sin(body.tilt);
        d = std::max(d, r * body.size * PlanetBody::RING * std::hypot(x * c + y * n, PlanetBody::RING_LEAN * (y * c - x * n)));
    } else if (body.mooned)
        d = std::max(d, r * body.size * (std::hypot(PlanetBody::MOON_WAY * x - 0.30f * y, 0.36f * y) + PlanetBody::MOON));
    return d;
}

// The levels' planets where they stand this frame, each as large as it can be with a clear gap to all the others.
void MenuLook::seat(float here) {
    const float E = wideE_, b0 = planetSize();
    seats_.assign((size_t)n(), Seat{});
    for (int i = 0; i < n(); i++) {
        Seat& q = seats_[(size_t)i];
        const Level& l = v.levels[(size_t)i];
        const Lit& a = lit_[(size_t)i];
        const float d = (float)i - here;
        q.chosen = ease(6700 + i, i == v.level ? 1.f : 0.f, 16.f);
        if (E <= 0.f && d < -13.f) continue;
        const At w = place(d + ASIDE * std::sin(0.5f * PI * std::clamp(d, -1.f, 1.f)));
        q.x = w.x;
        q.y = w.y;
        q.deep = ss(0.16f, 0.24f, w.s);
        const float shrink = past(d);
        if (q.deep <= 0.f || shrink <= 0.02f) continue;
        const float big = b0 * w.s, sz = lerpf(1.f, 1.42f, q.chosen * (1.f - 0.6f * E)) * shrink, own = 0.88f + 0.06f * (float)((i * 7 + 2) % 5);
        q.body = PlanetBody::of(i);
        q.comes = l.cleared && a.lit < 1.f && quick_ <= 0.f;
        // (a little apart in size)
        q.r = std::max(3.f, big * own * sz) * (1.035f + (q.comes ? 0.16f * std::sin(PI * a.lit) : 0.f));
        q.circle = q.chosen > 0.01f ? q.chosen * lerpf(b0 * 1.42f + 21.f, big * sz + 8.f, E) + 2.f : 0.f;
    }
    // no two of them touch
    std::vector<float> fit((size_t)n(), 1.f);
    for (int i = 0; i < n(); i++)
        for (int j = i + 1; j < n(); j++) {
            const Seat &a = seats_[(size_t)i], &b = seats_[(size_t)j];
            if (a.r <= 0.f || b.r <= 0.f) continue;
            const float x = b.x - a.x, y = b.y - a.y, d = std::max(1e-3f, std::hypot(x, y)), need = a.reach(x / d, y / d) + b.reach(-x / d, -y / d);
            const float most = std::max(0.f, d - 1.5f - 0.09f * (a.r + b.r)) / need;
            if (most < 1.f) for (int k_ : {i, j}) fit[(size_t)k_] = std::min(fit[(size_t)k_], most);
        }
    for (int i = 0; i < n(); i++) {
        Seat& q = seats_[(size_t)i];
        q.r *= fit[(size_t)i];
        q.circle *= fit[(size_t)i];
    }
}

void MenuLook::planets(float on, float here) {
    light();
    seat(here);
    for (int i = n() - 1; i >= 0; i--) { // from the farthest
        const Seat& q = seats_[(size_t)i];
        if (q.r <= 0.f) continue;
        hit(q.x - q.r, q.y - q.r, 2 * q.r, 2 * q.r, Menu::T_LEVEL, i);
        const Level& l = v.levels[(size_t)i];
        const Lit& a = lit_[(size_t)i];
        const float x = X(q.x), y = Y(q.y);
        if (q.circle > 0.f) { // the one chosen: a thin white circle round it, under its own ring
            fade(on * q.chosen);
            const float pulse = 0.30f * std::sin(PI * std::min(1.f, v.press / 0.35f));
            p.ring(x, y, (q.circle / q.chosen - 2.f + 1.5f * std::sin(v.t * 2.f)) * (1.f + pulse) * k, 3.4f * k, WHITE);
        }
        fade(on * q.deep);
        shadow(x + 0.30f * q.r * k, y + 0.42f * q.r * k, q.r * 1.05f * k, 0.55f * fade_);
        const float beat = (1.f + 0.035f * a.lit * band[(i * 4) % MenuBeat::BANDS]) / 1.035f; // (its most: what was made room for)
        planet(i, palette(l.col), x, y, q.r * beat * k, ss(0.f, 1.f, a.lit), fade_, a.gold, a.glint, a.next * (0.72f + 0.28f * std::sin(v.t * 2.6f)));
        flush();
        if (a.next > 0.f) { // (a slow ring of light from the one to beat, now and then; from the whole voyage, out past the white circle)
            const float w = std::fmod(v.t, 2.6f) / 2.6f;
            p.ring(x, y, q.r * (1.02f + lerpf(0.62f, 2.3f, wideE_) * ss(0.f, 1.f, w)) * k, std::max(lerpf(1.6f, 3.2f, wideE_), 0.07f * q.r * (1.f - w)) * k, withA(hex(0xffdf8a), 0.75f * a.next * (1.f - w) * ss(0.f, 0.12f, w)));
        }
        if (q.comes) // its colours come: a ring of light goes out from it
            p.ring(x, y, q.r * (1.2f + 1.5f * a.lit) * k, 3.f * k, withA(mixc(palette(l.col), WHITE, 0.5f), 0.8f * std::sin(PI * a.lit)));
    }
    fade(on);
}

// The speed's size under the marks: never too small to read; where the marks stand, the line and the speed under them.
float MenuLook::figure() const { return std::clamp(12.f * std::max(layout::touchPx, layout::renderShare) / U, 30.f, 46.f); }
float MenuLook::marksAt() const {
    const float under = 19.f + 9.f + 0.72f * figure() + (v.portrait ? 24.f : 16.f);
    return v.portrait ? std::min(VH - under, std::max(BOT - 50.f, TOP + 1750.f)) : VH - under; // (upright, always under the words)
}

// How far the voyage has come: a mark to a level along the frame's foot (the whole of it, once in view, says it itself). Under
// them a line warms from orange to red as the levels go faster, and the chosen one's speed stands under its mark.
void MenuLook::marks(float on) {
    const float a = on * (1.f - ss(0.f, 0.4f, wideE_));
    if (a <= 0.f) return;
    fade(a);
    const float x0 = v.portrait ? 70.f : 110.f, g = std::min(30.f, (VW - 2.f * x0) / (float)std::max(1, n() - 1)), y = marksAt();
    // the line, each level's heat (going softly to another difficulty's)
    const auto heat = [&](int i) { return carddiff::heat(ease(8000 + i, v.levels[(size_t)i].speed, 9.f)); };
    const float under = y + 19.f;
    std::vector<Col> heats;
    for (int i = 0; i < n(); i++) heats.push_back(heat(i));
    carddiff::strip(p, X(x0), X(x0 + g * (float)(n() - 1)), Y(under), 3.5f * k, heats);
    { // the speed, sliding with the cursor, inside the frame
        const std::string x = carddiff::ratio(v.levels[(size_t)v.level].speed);
        const float size = figure(), half = 0.5f * width(BOLD, x, size, 0.04f), at = x0 + g * std::clamp(go(), 0.f, (float)(n() - 1));
        text(BOLD, x, std::clamp(at, 24.f + half, VW - 24.f - half), under + 9.f + 0.72f * size, size, heat(v.level), 0, 0.04f);
    }
    for (int i = 0; i < n(); i++) {
        const Level& l = v.levels[(size_t)i];
        const float s = ease(6700 + i, i == v.level ? 1.f : 0.f, 16.f), x = x0 + g * (float)i, r = std::min(5.f, 0.3f * g);
        const Lit& a_ = lit_[(size_t)i];
        const Col own = palette(l.col);
        if (l.cleared) {
            if (a_.gold > 0.f) disc(x, y, r + 2.6f * a_.gold, GOLD);
            disc(x, y, r * lerpf(0.7f, 1.f, a_.lit), mixc(GREY, own, a_.lit));
        } else {
            const Col c = mixc(GREY, hex(0xffe6a6), a_.next);
            if (a_.next > 0.f) disc(x, y, r + 4.f * a_.next * (0.72f + 0.28f * std::sin(v.t * 2.6f)), hex(0xffe6a6, 0.28f));
            disc(x, y, r, c);
        }
        if (s > 0.01f) p.ring(X(x), Y(y), (r + 6.5f) * k, 2.6f * k, hex(0xffffff, s));
    }
    fade(on);
}

// ---- its words: one block, little else

void MenuLook::top(float a) {
    const bool pt = v.portrait;
    const float edge = pt ? 70.f : 110.f, x0 = edge + (touch() ? 90.f : 0.f), y = pt ? TOP + 96 : 100, sz = 40;
    back(edge + 11, y - 14);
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
        const float at = lerpf(d == v.diff ? x0 : x, x, all);
        if (all > 0.7f || d == v.diff) hit(at - 13, y - 60, w + (pt ? 26 : 46), 92, Menu::T_DIFFICULTY, d);
        x += w + (pt ? 26 : 46);
    }
    // the best run
    fade(a * (pt ? 1.f - all : 1.f));
    if (v.bestRun > 0) {
        const float w = text(BOLD, text::thousands(v.bestRun), VW - edge, y, sz, WHITE, 1, 0.02f);
        text(REG, "BEST RUN", VW - edge - w - 20, y, 30, hex(0xffffff, 0.75f), 1, 0.12f);
    }
    // how many are beaten
    fade(a);
    {
        const float w = text(REG, "/ " + std::to_string(n()) + " CLEARED", VW - edge, y + 56, 30, hex(0xffffff, 0.75f), 1, 0.12f);
        text(BOLD, std::to_string(v.cleared), VW - edge - w - 12, y + 56, 36, WHITE, 1, 0.02f);
    }
    // the perfect clears: how many, with the whole voyage only
    if (v.perfects > 0 && wideE_ > 0.f) {
        fade(a * ss(0.5f, 1.f, wideE_));
        const float w = text(BOLD, std::to_string(v.perfects), VW - edge, y + 110, 36, GOLD, 1);
        disc(VW - edge - w - 28, y + 98, 9, GOLD);
    }
    fade(a);
}

void MenuLook::words(float x, float y, float w) {
    const Level& l = v.levels[(size_t)v.level];
    const float in = lerpf(0.5f, 1.f, ss(0.f, 0.16f, v.levelAge)), f0 = fade_;
    const float nw = text(LIGHT, "LEVEL " + std::to_string(v.level + 1), x - 4, y, 92, WHITE, -1, 0.06f);
    const float of = text(LIGHT, "/ " + std::to_string(n()), x + nw + 24, y, 54, hex(0xffffff, 0.8f), -1, 0.04f);
    if (wideE_ > 0.f) { // (the marks gone, the speed is here)
        fade(f0 * ss(0.4f, 0.9f, wideE_));
        text(BOLD, carddiff::ratio(l.speed), x + nw + 24 + of + 40, y, 50, carddiff::heat(l.speed), -1, 0.04f);
    }
    fade(f0 * in);
    fitText(BOLD, l.universe, x, y + 122, 74, w * lerpf(1.f, 0.88f, wideE_), palette(l.col), 0.04f, 0.55f);
    fitText(REG, l.song, x, y + 190, 46, w, WHITE, 0.01f, 0.7f);
    fitText(REG, l.artist, x, y + 240, 36, w, hex(0xffffff, 0.75f), 0.02f);
    if (l.cleared) text(BOLD, "BEST " + text::thousands(l.best), x, y + 324, 36, l.perfect ? GOLD : WHITE, -1, 0.05f);
    else if (l.next) text(BOLD, "NEXT", x, y + 324, 36, GOLD, -1, 0.14f);
    else text(REG, "NOT CLEARED YET", x, y + 324, 34, hex(0xffffff, 0.75f), -1, 0.08f);
    fade(f0);
}

void MenuLook::hints(float x, float y, float a) {
    since_ = there(Menu::CAMPAIGN) < 0.5f ? 0.f : since_ + v.dt;
    const float h = 38;
    if (touch()) { // (no keys: what they do, to be touched; the levels themselves are)
        const float yb = v.portrait ? y + 40 : 790, near = hold_ > 0.f ? 0.f : 1.f - ss(0.f, 0.45f, wideE_), far = wide_ && hold_ <= 0.f ? ss(0.55f, 1.f, wideE_) : 0.f;
        const bool was = live_;
        live_ = was && near > 0.6f;
        if (near > 0.f) {
            fade(a * near);
            struct B { const char* s; bool main; Menu::What what; };
            std::vector<B> row;
            if (n() > 1) row.push_back({"ALL LEVELS", false, Menu::T_WIDE});
            const bool beat = v.level != v.next;
            if (beat && v.portrait) row.push_back({"LEVEL TO BEAT", false, Menu::T_TO_BEAT}); // (upright, all on one line, closer together if need be)
            float gap = 34, pad = 46, size = 40, words = 0;
            if (v.portrait) row.push_back({"PLAY", true, Menu::T_PLAY}); // (at the right, under the thumb)
            for (const B& b : row) words += width(REG, b.s, size, 0.12f);
            const float room = VW - 2 * x, k = (float)row.size();
            if (words + 2 * pad * k + gap * (k - 1) > room) {
                gap = 18;
                pad = 28;
                size *= std::min(1.f, (room - 2 * pad * k - gap * (k - 1)) / words);
            }
            float bx = x;
            const auto play = [&](float y) { button(VW - x - width(REG, "PLAY", size, 0.12f) - 2 * pad, y, "PLAY", true, Menu::T_PLAY, size, pad); };
            for (const B& b : row)
                if (b.main) play(yb);
                else bx += button(bx, yb, b.s, false, b.what, size, pad) + gap;
            if (!v.portrait) play(yb + apart(116));
            if (beat && !v.portrait) button(x, yb + apart(116), "LEVEL TO BEAT", false, Menu::T_TO_BEAT);
        }
        live_ = was && far > 0.6f;
        if (far > 0.f) {
            fade(a * far);
            button(x, yb, "CLOSER", false, Menu::T_CLOSER);
        }
        live_ = was;
        fade(a);
        return;
    }
    using Hints = std::vector<std::pair<std::string, std::string>>;
    const auto row = [&](float al, const Hints& q) {
        if (al <= 0.f) return;
        fade(a * al);
        float px = x, py = y;
        for (size_t i = 0; i < q.size(); i++) {
            const float w = say(px, py, h, q[i].first, q[i].second);
            if (i == 0 && v.press < 0.3f) rect(px, py - h * 0.5f, cap(px, py, h, q[i].first, 0.f), h, withA(GOLD, 1.f - v.press / 0.3f), h * 0.24f);
            if (v.portrait && i % 2 == 0 && i + 1 < q.size()) { px = x; py += 58; }
            else px += w + 40;
        }
    };
    Hints q = {{v.pad ? "A" : "ENTER", "PLAY FROM HERE"}};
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
    else words(110, 372, touch() ? 700 : 560); // (its buttons under it)
    hints(v.portrait ? 70.f : 110.f, v.portrait ? TOP + 1596 : marksAt() - 62.f, a);
    fade(1.f);
}
