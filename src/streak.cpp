// The streak on the Voyage's title card (Menu::Streak): the chain of the levels survived one after another in this run, a
// little planet to each, in its universe's colours, and at its end the one of the level about to be played, larger, still
// in grey, ringed. It stands at the top of the card as the difficulty's scale does at its foot. As the card comes the
// level just survived takes its colours, and the line goes on to the next. All of the run is there, up to the 60 levels: when
// they don't fit, the last ones keep their size and the older ones draw closer, smaller and dimmer, like beads going away.
#include <algorithm>
#include <cmath>
#include <string>

#include "layout.hpp"
#include "menu.hpp"
#include "menulook.hpp"

namespace {
using F = Painter::Font;
float sstep(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }

constexpr float COMES = 0.5f;                       // seconds: it comes up with the card
constexpr float JOIN_AT = 0.45f, JOIN_FOR = 0.65f;  // then the level just survived joins the chain
constexpr float AHEAD = 1.35f;                      // the planet of the level to play, in the others' radius
constexpr float STEP = 3.5f;                        // from a planet to the next (radii)
constexpr float TRACK = 0.3f;                       // (the difficulty's words')
} // namespace

void Menu::prepareStreak(int w, int h) {
    if (!camp_ || w <= 0 || h <= 0) return;
    look().levelFaces(camp_->levels());
    Streak s; // (one drawn whole: the drivers finish their programs at the first draw, and the letters are made)
    s.level = std::min(10, camp_->levels() - 1);
    s.count = s.level;
    s.t = JOIN_AT + 0.5f * JOIN_FOR;
    s.cap = 0.022f * (float)h;
    drawStreak(w, h, s);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Menu::drawStreak(int w, int h, const Streak& s) {
    const float all = sstep(s.t / COMES) * (1.f - std::clamp(s.out, 0.f, 1.f));
    if (all <= 0.f || !camp_ || s.level < 0 || s.level >= camp_->levels()) return;
    Painter& p = paint_;
    const float W = (float)w, H = (float)h, side = W * (layout::compact ? 0.08f : 0.16f);
    const float least = std::max(layout::touchPx, layout::renderShare);
    const float r = std::max(0.0165f * std::min(H, 1.4f * W), 7.f * least), step = STEP * r, y = 0.16f * layout::areaH(H);
    const float room = (W - 2.f * side) / step - 0.8f; // (steps, from the first planet to the last)

    // place i is level - count + i; `head`: how many are in the chain, on its way from one less
    const float k = s.count > 0 ? sstep((s.t - JOIN_AT) / JOIN_FOR) : 1.f, head = (float)s.count - (1.f - k);
    // How far back from the chain's end the planet `d` places from it stands (steps), and its size: the last few whole, the
    // older ones down to a size (`small`) with which all of them fit.
    const float whole = std::min(4.f, 0.21f * room), soft = std::min(4.5f, 0.21f * room), far = std::max(0.f, head - whole);
    const float eased = soft * (1.f - std::exp(-far / soft)), small = head <= room ? 1.f : std::clamp((room - whole - eased) / (far - eased), 0.f, 1.f);
    const auto back = [&](float d) { return d <= whole ? d : whole + small * (d - whole) + (1.f - small) * soft * (1.f - std::exp(-(d - whole) / soft)); };
    const auto size_ = [&](float d) { return d <= whole ? 1.f : small + (1.f - small) * std::exp(-(d - whole) / soft); };
    const auto bead = [](float size) { return size * (1.4f - 0.4f * size); }; // (its radius: the small ones a little closer yet)
    const float end = 0.5f * (W + back(head) * step);
    const auto X = [&](float i) { return end - back(head - i) * step; };
    const auto shown = [&](float size) { return all * (0.6f + 0.4f * std::min(1.f, 2.f * size)); };

    p.begin(w, h);
    // the line, from a planet's edge to the next's; the last one goes along as the chain grows
    const float lw = std::max(1.f, H / 720.f);
    for (int i = 0; i < s.count; i++) {
        const bool last = i + 1 == s.count;
        const float s0 = size_(head - (float)i), s1 = size_(head - (float)(i + 1));
        const float a = X((float)i) + 1.45f * r * bead(s0), b = X((float)(i + 1)) - (last ? AHEAD + 0.75f : 1.45f * bead(s1)) * r, to = last ? a + (b - a) * k : b;
        if (to > a) p.line(a, y, to, y, lw, withA(s.ink, 0.38f * shown(s0)));
    }
    for (int i = 0; i <= s.count; i++) {
        const float x = X((float)i);
        const bool next = i == s.count, joins = i + 1 == s.count;
        // 1: the level to play, 0: one of the chain; the one that joins goes from the one to the other
        const float ahead = next ? (s.count > 0 ? sstep((k - 0.35f) / 0.65f) : 1.f) : joins ? 1.f - k : 0.f;
        const float sc = size_(head - (float)i), a = shown(sc) * (next ? ahead : 1.f);
        if (a <= 0.004f) continue;
        const float bump = joins ? std::sin(3.14159265f * k) : 0.f;
        const float size = std::max(0.9f, r * bead(sc)) * (1.f + (AHEAD - 1.f) * (next ? 1.f : ahead) + 0.10f * bump);
        look().levelPlanet(w, h, s.level - s.count + i, camp_->level(s.level - s.count + i).universe, x, y, size, next ? 0.f : joins ? k : 1.f, a, 0.f, s.t, false);
    }
    look().flush(); // (all together)
    for (int i = std::max(0, s.count - 1); i <= s.count; i++) { // the ring round the one to play, going from the one before to it
        const bool joins = i < s.count;
        const float x = X((float)i), ahead = !joins ? (s.count > 0 ? sstep((k - 0.35f) / 0.65f) : 1.f) : 1.f - k;
        if (ahead > 0.f) p.ring(x, y, r * (AHEAD + 0.62f + (joins ? 0.5f * k : 0.f)), 1.6f * lw, withA(s.ink, 0.85f * all * ahead));
    }
    // the count
    if (s.count > 0) {
        const F f = F::JOSEFIN;
        const float em = std::max({0.7f * s.cap / p.capHeight(f, 1.f), 0.02f * std::min(W, H), 11.f * least});
        const std::string word = "STREAK", was = std::to_string(s.count - 1), is = std::to_string(s.count);
        const float word_ = p.width(f, word, em, TRACK) + 0.7f * em, wide = word_ + p.width(f, was, em, TRACK) * (1.f - k) + p.width(f, is, em, TRACK) * k;
        const float x = 0.5f * (W - wide) + 0.5f * TRACK * em, base = y + (AHEAD + 0.62f) * r + 1.9f * em;
        const float a = 0.9f * all * (s.count == 1 ? k : 1.f);
        p.text(f, word, x, base, em, withA(s.ink, a), -1, TRACK);
        if (s.count > 1) p.text(f, was, x + word_, base, em, withA(s.ink, a * std::clamp(1.f - 1.7f * k, 0.f, 1.f)), -1, TRACK);
        p.text(f, is, x + word_, base, em, withA(s.ink, a * (s.count > 1 ? std::clamp(1.7f * k - 0.7f, 0.f, 1.f) : 1.f)), -1, TRACK);
    }
    p.end();
}
