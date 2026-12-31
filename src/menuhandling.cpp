// OPTIONS > HANDLING: how the held keys repeat (handling.hpp), a framed row to each value, and a small well to feel it in: a
// game of its own, with the player's keys as in a run. The keys (Menu) and the drawing (MenuLook).
#include <algorithm>
#include <cmath>

#include "menu.hpp"
#include "menulook.hpp"
#include "playkeys.hpp"

// Its small well, empty, a piece at its top.
void Menu::emptyTry() {
    tryGame_.reset(7);
    tryGame_.setRunDifficulty(DIFF_EASY);
    tryGame_.setBonusAllowed(false);
    for (int f = 0; f < 60 && !tryGame_.hasPiece(); f++) tryGame_.update(1.f / 60);
    tryGame_.events().clear();
    tryFall_ = 0.f;
}

void Menu::updateHandling(const Input& in, int dx, int dy, float dt) {
    const bool ok = in.pressed(A_UI_OK), back = in.pressed(A_UI_BACK);
    if (trying_) {
        if (touch_ > 0.f ? in.pressed(A_PAUSE) : back) { trying_ = false; return; } // (under fingers: the corner's button, or the arrow; B turns the piece)
        tryGame_.setClearDelay(hd_.lcd);
        playKeys(tryGame_, in);
        tryFall_ += dt * TRY_FALL;
        for (; tryFall_ >= 1.f; tryFall_ -= 1.f) tryGame_.gravityStep();
        tryGame_.setHeldShift(in.heldShift());
        tryGame_.update(dt);
        for (const GameEvent& e : tryGame_.events()) tryCut_ = tryCut_ || e.type == GameEvent::Spawn || e.type == GameEvent::Rotate;
        tryGame_.events().clear();
        if (tryGame_.over()) tryGame_.restart();
        return;
    }
    hdSel_ = (hdSel_ + dy + HD_ITEMS * 8) % HD_ITEMS;
    if (!portrait_ && !dy) { // (TRY IT and RESET TO side by side: left and right go across them)
        if (dx > 0 && hdSel_ == HD_TRY) { hdSel_ = HD_RESET; hdTo_ = dx = 0; }
        else if (dx < 0 && hdSel_ == HD_RESET && !hdTo_) { hdSel_ = HD_TRY; dx = 0; }
    }
    hdHeld_ = in.down(A_UI_LEFT) || in.down(A_UI_RIGHT) ? hdHeld_ + dt : 0.f;
    if (hdSel_ < Handling::ROWS) hd_.change((Handling::Row)hdSel_, dx, hdHeld_ > 1.1f || touch_ > 0.f);
    else if (hdSel_ == HD_RESET) { // (two buttons)
        if (dx) hdTo_ = dx > 0;
        if (ok) hd_ = hdTo_ ? Handling::fast() : Handling{};
    }
    else if (ok) { // (into the well, empty)
        emptyTry();
        trying_ = true;
    }
    if (back) { open(OPTIONS); optSel_ = 1; }
}

namespace {
const Tone WHITE{0xffffff}, GOLD{0xffcf6b};
constexpr float DIM = 0.62f;
constexpr int TRY_TOP = Game::HIDDEN - 1, TRY_ROWS = Game::H - TRY_TOP; // (the small well shows a row more at its top: a new piece is seen whole)
const char* const NAME[Handling::ROWS] = {"ARR", "SDF", "DAS", "DCD", "LCD"};
const char* const WHAT[Handling::ROWS] = {"BETWEEN TWO REPEATED MOVES", "HOW FAST DOWN MAKES IT FALL", "BEFORE A HELD MOVE REPEATS", "PAUSE ON A NEW PIECE", "PAUSE AFTER A LINE"};
} // namespace

void MenuLook::handling(float a, float y0) {
    fade(a);
    const bool pt = v.portrait;
    const float x0 = pt ? 80.f : 150.f, w = pt ? VW - 160 : touch() ? 1060.f : 1160.f, foot = (pt ? BOT : VH) - 62.f;
    float y = y0 + (pt ? 60.f : 46.f);
    // (the rows as tall as they like, a little less where the screen's foot comes sooner; on a wide one, TRY IT and RESET TO side by side)
    const float room = (touch() ? (pt ? BOT : VH) - 24.f : foot - 44.f) - y;
    const float T = touch() ? 186.f : 150.f, L = touch() ? 124.f : 84.f; // (upright)
    const bool line1 = !pt && !touch(); // (a name and what it is on one line)
    const float fit = std::min(1.f, room / (pt ? Handling::ROWS * (T + 20.f) + L + 120.f : Handling::ROWS * 140.f + 92.f));
    const float tall = (pt ? T : 122.f) * fit, low = pt ? L * fit : 86.f, gap = (pt ? 20.f : 18.f) * fit;
    const Handling& h = m.hd_;
    if (const float in = ease(9971, touch() && m.trying_ ? 1.f : 0.f, 14.f); in > 0.f && touch()) { // under fingers the well has the screen to itself
        fade(a * in);
        std::string all;
        for (int r = 0; r < Handling::ROWS; r++) { // (without their "MS": the five of them on a phone's width)
            const std::string one = h.say((Handling::Row)r);
            all += (r ? "   " : "") + std::string(NAME[r]) + " " + one.substr(0, one.find(" MS"));
        }
        const float top = y0 + (pt ? 110.f : -110.f), cell = std::min(pt ? 74.f : 60.f, ((pt ? BOT - 30.f : VH - 40.f) - top) / (float)TRY_ROWS), cx = pt ? 0.5f * VW : 0.5f * (VW - LEFT / U);
        if (pt) text(REG, all, x0, y0 + 62, 30 * std::min(1.f, w / width(REG, all, 30, 0.04f)), tone(0xffffff, 0.8f), -1, 0.04f);
        tryWell(cx - 5 * cell, top, cell);
        fade(a * (1.f - in));
        if (in > 0.98f) return;
    }
    for (int r = 0; r < Handling::ROWS; r++) {
        const float on = ease(9950 + r, !m.trying_ && v.row == r ? 1.f : 0.f, 14.f), mid = y + 0.5f * tall, right = x0 + w - 44;
        const Col ink = tone(0xffffff, lerpf(DIM, 1.f, on));
        card(x0, y, w, tall, on);
        const float in = 0.5f * (tall - 36 - 58 * std::min(1.f, tall / T)); // (upright: as much over the name as under what it is)
        text(BOLD, NAME[r], x0 + 48, line1 ? mid + 17 : pt ? y + in + 36 : mid - 4, 50, ink, -1, 0.1f);
        text(REG, WHAT[r], x0 + (line1 ? 208 : 48), line1 ? mid + 11 : pt ? y + tall - in : mid + 40, 28, tone(0xffffff, lerpf(DIM, 0.95f, on)), -1, 0.04f);
        // the value, and where it stands in its range
        const std::string s = h.say((Handling::Row)r);
        const float len = pt || touch() ? 215.f : 250.f, side = touch() ? 76.f : 34.f, vy = pt && touch() ? mid + 14 : mid, cx = right - side - 0.5f * len, at = ease(9960 + r, h.place((Handling::Row)r), 16.f);
        const float size = 44.f * std::min(1.f, len / width(BOLD, s, 44, 0.04f));
        text(BOLD, s, cx, vy + 2, size, withA(GOLD, lerpf(0.75f, 1.f, on)), 0, 0.04f);
        if (!touch()) { // (the words, larger on a phone, go under the value)
            rect(cx - 0.5f * len, mid + 30, len, 4, tone(0xffffff, 0.22f), 2);
            rect(cx - 0.5f * len, mid + 30, std::max(4.f, len * at), 4, withA(GOLD, lerpf(0.6f, 1.f, on)), 2);
            disc(cx - 0.5f * len + len * at, mid + 32, 7, withA(GOLD, lerpf(0.75f, 1.f, on)));
        }
        for (const int d : {-1, 1}) { // (less, more)
            const bool can = d < 0 ? h.place((Handling::Row)r) > 0.f : h.place((Handling::Row)r) < 1.f;
            const float ax = cx + d * (0.5f * len + side * 0.5f + 10), k = (touch() ? 1.f : on) * (can ? 0.9f : 0.25f);
            line(ax - 6.f * d, vy - 28, ax + 6.f * d, vy - 14, 4, tone(0xffffff, k));
            line(ax + 6.f * d, vy - 14, ax - 6.f * d, vy, 4, tone(0xffffff, k));
            hit(ax - 0.5f * side - 10, y, side + 20, tall, d < 0 ? Menu::T_LESS : Menu::T_MORE, r);
        }
        y += tall + gap;
    }
    {
        const float on = ease(9950 + Menu::HD_TRY, v.row == Menu::HD_TRY ? 1.f : 0.f, 14.f);
        const float tw = pt ? w : 270.f;
        card(x0, y, tw, low, on);
        text(BOLD, "TRY IT", x0 + 48, y + 0.5f * low + 15, pt ? 46 : 42, tone(0xffffff, lerpf(DIM, 1.f, on)), -1, 0.1f);
        hit(x0, y, tw, low, Menu::T_ROW, Menu::HD_TRY);
        if (pt) y += low + gap;
    }
    { // the values set at once: two buttons
        const bool here = !m.trying_ && v.row == Menu::HD_RESET;
        const float yb = y + (pt ? 60.f * fit : 0.5f * low), left = pt ? x0 + 48 : x0 + 310;
        float x = left + text(REG, "RESET TO", left, yb + 14, 38, tone(0xffffff, here ? 1.f : DIM), -1, 0.1f) + (pt ? 44 : 36);
        for (int i = 0; i < 2; i++) x += button(x, yb, i ? "FAST" : "DEFAULT", here && !touch() && m.hdTo_ == i, Menu::T_PRESET, 36, 44, i) + (pt ? 26 : 22);
        y += (pt ? 120.f * fit : low) + gap;
    }
    if (touch()) return;
    const float cell = pt ? std::min(26.f, (foot - 70.f - y) / (float)TRY_ROWS) : 33.f;
    if (pt) tryWell(0.5f * (VW - 10 * cell), y + 14, cell);
    else tryWell(0.5f * (x0 + w + VW - 60) - 5 * cell, 0.5f * (VH - TRY_ROWS * cell), cell);
    const char *okKey = v.pad ? "A" : "ENTER", *backKey = v.pad ? "B" : "ESC";
    if (m.trying_) say(x0, foot, 46, backKey, "BACK TO THE VALUES");
    else if (v.row == Menu::HD_RESET) say(x0, foot, 46, okKey, "SET THEM ALL");
    else if (v.row == Menu::HD_TRY) say(x0, foot, 46, okKey, "PLAY IN THE WELL");
    else say(x0, foot, 46, "< >", "CHANGE");
}

// The small well, at (x, y), its cells `cell` across: gold round it while it is played in.
void MenuLook::tryWell(float x, float y, float cell) {
    static const uint32_t PIECE[PIECE_COUNT] = {0x45c4ff, 0xffcb47, 0xa27bff, 0x7ed957, 0xff5c5c, 0x3798ee, 0xff9142};
    const Game& g = m.tryGame_;
    const float on = ease(9970, m.trying_ ? 1.f : 0.f, 14.f), w = Game::W * cell, h = TRY_ROWS * cell, pad = 12, was = fade_;
    rect(x - pad, y - pad, w + 2 * pad, h + 2 * pad, tone(0x0a0818, 0.94f), 18);
    p.rrectLine(X(x - pad), Y(y - pad), (w + 2 * pad) * k, (h + 2 * pad) * k, 18 * k, (3.f + 2.f * on) * k, mixc(tone(0xffffff, 0.22f), GOLD, on), 1.f);
    for (int i = 1; i < Game::W; i++) rect(x + i * cell - 0.5f, y, 1, h, tone(0xffffff, 0.05f));
    for (int i = 1; i < TRY_ROWS; i++) rect(x, y + i * cell - 0.5f, w, 1, tone(0xffffff, 0.05f));
    fade(was * lerpf(0.5f, 1.f, on));
    const auto block = [&](float cx, float cy, Col c) { // (cy: its row, from the hidden ones' top)
        const float top = y + (cy - TRY_TOP) * cell;
        if (top > y - 0.6f * cell) rect(x + cx * cell + 1.5f, std::max(y, top + 1.5f), cell - 3, cell - 3 - std::max(0.f, y - top - 1.5f), c, 0.18f * cell);
    };
    for (int r = TRY_TOP; r < Game::H; r++)
        for (int q = 0; q < Game::W; q++)
            if (const Cell& c = g.cell(q, r); c.type >= 0) block((float)q, (float)r - g.rowOffset(r), tone(PIECE[c.type], 0.85f));
    if (g.hasPiece()) {
        Piece q = g.piece();
        int c[4][2];
        const Col own = tone(PIECE[q.type]);
        q.y = g.ghostY();
        g.pieceCells(q, c);
        for (const auto& e : c)
            if (e[1] >= TRY_TOP) p.rrectLine(X(x + e[0] * cell + 2), Y(y + (e[1] - TRY_TOP) * cell + 2), (cell - 4) * k, (cell - 4) * k, 0.16f * cell * k, 2 * k, withA(own, 0.55f), 1.f);
        q.y = 0;
        g.pieceCells(q, c);
        for (const auto& e : c) block((float)e[0], (float)e[1] + g.pieceVisualY(), own);
    }
    fade(was);
}
