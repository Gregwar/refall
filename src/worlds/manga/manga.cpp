// MANGA: a page of a manga, drawn, inked, toned and colored while the song plays.
//
// White paper; the held piece, the score, the well, the next pieces and the gauge each in a ruled panel; round them,
// panels cut on a slant, windows on a town by the sea (drawings.cpp). Three pages, the song turning them at its great
// changes, when a chorus comes or goes (or at a new section, once it has been long on one): the panels slide off past the page's edges and the next ones come in. Each panel
// comes in pencil, is inked, then toned, in a few seconds; its colors are laid one panel after the other, more slowly
// in a calm, all at once in a chorus. Small things live in them: clouds, grass, a train, a crossing's lamps.
//
// Monsters fly round the well over it all (beasts.cpp); a cleared row is a stroke of a blade across the screen that slices
// those on its line (blade.cpp).
//
// The drop is the first page's: it is turned to some seconds ahead (MusicState::toDrop), inked and toned, its colors held
// back. On the hit the hill's panel opens its frame to both pages at once, one drawing across them, its color running out
// from the swordswoman over the ink; the wind carries the clouds and the grass, and a great serpent circles the well; at its
// end the frames close again on the colored page.
//
// Everything is one list of triangles, drawn for its colors, then for its ink and tones, and put together on the paper; the
// pieces are drawn over it on whole pixels.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "layout.hpp"
#include "title.hpp"
#include "worlds/manga/manga.hpp"
#include "worlds/registry.hpp"

using namespace manga;

namespace {

// Comic Neue Bold, SIL Open Font License, see OFL-ComicNeue.txt.
const unsigned char FONT_COMIC[] = {
#include "worlds/manga/ComicNeue-Bold.ttf.inc"
};

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
float ease(float t) { t = saturate(t); return t * t * (3.f - 2.f * t); }
float easeOut(float t) { t = saturate(t); return 1.f - (1.f - t) * (1.f - t) * (1.f - t); }

// A page's materials: the day's sky, top to horizon; the evening's; the clouds lit, between, in the shade; the lamps' and
// the sun's light; what its colors are multiplied by in the light and in the shade; the grass lit, in the shade; the water
// far, near; the paper, the ink, the tones' ink, the pencil, the one strong color; how much of it is printed in two
// inks only; the pieces (I O T S Z J L).
struct Look { const char* name; unsigned c[23]; float duo; unsigned piece[7]; };
const Look LOOKS[] = {
    {"SHONEN", {0x4c5680, 0x7a80a6, 0xb0a4b8, 0xecc6a6, 0x423c78, 0x9a5880, 0xd87c60, 0xf6bc84, 0xf2e6e2, 0xc6bacb, 0x8c86a8, 0xffce6c, 0xe2d6de, 0x9c96b4, 0x9aa878, 0x5f7a6c, 0xb4a8b8, 0x5c6c94,
                0xfcfbf7, 0x16161a, 0x3c3c4c, 0x8fb4dc, 0xe03c30}, 0.f,
     {0x25b7ea, 0xffc91e, 0x9a4fe0, 0x35bf5a, 0xf2392f, 0x2f6df0, 0xfb8416}},
    {"NEWSPRINT", {0x7e8a8c, 0xa09e98, 0xc2b49e, 0xe6cda6, 0x6e5c68, 0xa87868, 0xd49c70, 0xf0cc98, 0xf2e6cc, 0xd2c6b2, 0x9e9488, 0xf2be4a, 0xece0cc, 0xb4a69e, 0xa8a474, 0x747e60, 0xb0b0a0, 0x708488,
                   0xf0e5cd, 0x2a201c, 0x4e4038, 0x8ca4b8, 0xb83c28}, 0.f,
     {0x3fa9cc, 0xf0bd30, 0x9560b4, 0x5cae5a, 0xd8483a, 0x4570c0, 0xe88432}},
    {"AKA", {0xf08a6a, 0xf8b08c, 0xfcd4b4, 0xfff0dc, 0x8c2438, 0xd8443c, 0xee6a4a, 0xf6b48c, 0xffffff, 0xfce4d8, 0xf0b8a4, 0xffd890, 0xfff4ec, 0xe0b0b0, 0xf0b088, 0xc0605c, 0xf4b49c, 0xc84c4c,
             0xfffaf4, 0x38080e, 0x7a1c22, 0xe8a8a0, 0xe22c24}, 0.92f,
     {0x18a8a8, 0xf8c02c, 0x9040b8, 0x6cac30, 0xe8281c, 0x3058c8, 0xf87c1c}},
    {"YORU", {0x101c4c, 0x1e3474, 0x36569c, 0x6a90c4, 0x181844, 0x3c2c6c, 0x74488c, 0xb87498, 0xb4c8f0, 0x7088c4, 0x34488c, 0xffd87a, 0x8c9cd4, 0x4c5898, 0x3c7484, 0x1e4464, 0x4478ac, 0x1a3870,
              0x121830, 0xdce6ff, 0x0a0e22, 0x5a74ac, 0xff5a78}, 0.f,
     {0x3cd6f2, 0xffd650, 0xb274ff, 0x4fe08c, 0xff5668, 0x5c8aff, 0xff9c40}},
    {"AI", {0x5c84c8, 0x8cacdc, 0xbcd0ee, 0xe8f0fa, 0x24407c, 0x5c84c8, 0x88a8dc, 0xc4d6f0, 0xffffff, 0xe0eaf8, 0xa8c0e4, 0xffce5c, 0xffffff, 0xb8c4e4, 0xaac4e4, 0x6c90c8, 0xa0c0e8, 0x4870b8,
            0xf4f7fc, 0x14225a, 0x2c4490, 0x9cb8e0, 0xf07848}, 0.86f,
     {0x2cb4e4, 0xfcc42c, 0x8454e0, 0x30b48c, 0xec4860, 0x2c58d8, 0xf88830}},
};
constexpr int LOOK_COUNT = (int)(sizeof(LOOKS) / sizeof(LOOKS[0]));
constexpr float GONE_S = 0.32f, BLANK = 0.13f, TONED = 0.62f;

} // namespace

void MangaWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % LOOK_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        static const int LIGHT[3] = {0, 2, 4};
        if (t.hasSong && t.minor && t.brightness < 0.42f) v = 3;
        else if (t.hasSong && t.brightness < 0.4f && t.dynamics < 0.5f) v = 1;
        else v = LIGHT[(int)(h * 3) % 3];
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % LOOK_COUNT;
    }
    variant_ = v;
    static_assert(PIECE == 23, "a color a name");
    for (int i = 0; i < PIECE; i++) tgt_[i] = hex(LOOKS[v].c[i]);
    for (int i = 0; i < 7; i++) tgt_[PIECE + i] = hex(LOOKS[v].piece[i]);
    duoTo_ = LOOKS[v].duo;
    colorRate_ = seconds > 0.1f ? 2.5f / clampf(seconds, 0.5f, 3.f) : -1.f;
    if (colorRate_ < 0.f) {
        for (int i = 0; i < N; i++) cur_[i] = tgt_[i];
        duo_ = duoTo_;
    }
    // a new song, a new page
    if (seconds > 0.1f) turnTo((page_ + 1) % 3);
    else { page_ = 1; last_ = -1; turn_ = 1.f; age_ = 0.f; for (float& i : inkT_) i = BLANK; }
}

void MangaWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy;
    (void)impact;
    lvTo_ = (float)std::clamp(level, 0, 2);
    if (!hasLevel_ || seconds < 0.1f) lv_ = lvTo_;
    hasLevel_ = true;
    lvRate_ = 2.f / clampf(seconds, 0.6f, 4.f);
}

TransitionHints MangaWorld::hints() const {
    TransitionHints h;
    h.background = ugl::toLinear(K(PAPER));
    h.ink = ugl::toLinear(K(INK));
    h.accent = ugl::toLinear(K(RED));
    h.light = ugl::luma(K(PAPER)) > 0.4f;
    h.styles = TS_INK | TS_CURTAIN | TS_TILES;
    return h;
}

// =====================================================================================================
// The page
// =====================================================================================================

void MangaWorld::turnTo(int page) {
    last_ = page_;
    page_ = page;
    turn_ = 0.f;
    age_ = 0.f;
    for (int i = 0; i < 8; i++) { lastT_[i] = inkT_[i]; inkT_[i] = BLANK; }
}

// The drawings' panels of a page (corners clockwise from the upper left, board units).
// Where the score's panel ends: under the last line of the score.
float MangaWorld::scoreFoot() const {
    const float y = layout::SCORE_FOOT - 0.55f;
    if (layout::compact) return clampf(y, -10.35f, -4.9f);
    return y < -9.f ? -11.15f : std::min(y, -4.9f); // (a small window: down to the page's foot)
}

std::vector<MangaWorld::Panel> MangaWorld::layout(int page) const {
    const float W = viewH_.x - 0.35f, T = 11.95f, B = -11.15f, in = 11.45f, bl = 5.36f;
    std::vector<Panel> p;
    if (layout::compact) { // a phone held upright: a band of sky over the game, a band under it
        static const int U[3] = {HILL, ROOF, CHIME}, D[3] = {BAY, RAIN, STOP};
        const float t = viewC_.y + viewH_.y - 0.35f, b = viewC_.y - viewH_.y + 0.35f;
        if (t > 14.6f) p.push_back({U[page], {{-W, t}, {W, t}, {W, 12.7f}, {-W, 12.7f}}});
        if (b < -12.6f) p.push_back({D[page], {{-W, -10.7f}, {W, -10.7f}, {W, b}, {-W, b}}});
        return p;
    }
    if (W < in + 2.2f) { // a narrow window: under the columns only
        const float y = scoreFoot() - 0.35f;
        if (y < -10.f) return p;
        static const int U[3] = {CHIME, POST, VENDING}, D[3] = {BAY, VENDING, STOP};
        p.push_back({U[page], {{-W, y}, {-bl, y}, {-bl, B}, {-W, B}}});
        p.push_back({D[page], {{bl, -5.3f}, {W, -5.3f}, {W, B}, {bl, B}}});
        return p;
    }
    const float Y = scoreFoot();
    const float k = (W - in) / 9.35f; // (the slants keep their angle on a wider page)
    if (Y < -11.f) { // a small window, its letters large: no room for a drawing beside the section's caption
        const float y = viewC_.y - viewH_.y + 104.f * std::max(1.f, height_ / 900.f) / unit_;
        const Scene L[3] = {HILL, ROOF, CROSSING}, R[3] = {STAIRS, CHIME, SLOPE}, D[3] = {BAY, RAIN, STOP};
        p.push_back({L[page], {{-W, T}, {-in, T}, {-in, y}, {-W, y}}});
        p.push_back({R[page], {{in, T}, {W, T}, {W, -4.45f + 2.87f * k}, {in, -4.45f}}});
        p.push_back({D[page], {{bl, -6.55f}, {W, -4.80f + 2.87f * k}, {W, B}, {bl, B}}});
        return p;
    }
    if (page == 0) {
        p.push_back({HILL, {{-W, T}, {-in, T}, {-in, Y}, {-W, Y + 2.3f * k}}});
        p.push_back({TRAIN, {{-W, Y - 0.35f + 2.3f * k}, {-bl, Y - 1.70f}, {-bl, B}, {-W, B}}});
        p.push_back({STAIRS, {{in, T}, {W, T}, {W, -4.45f + 2.87f * k}, {in, -4.45f}}});
        p.push_back({BAY, {{bl, -6.55f}, {W, -4.80f + 2.87f * k}, {W, B}, {bl, B}}});
    } else if (page == 1) {
        p.push_back({ROOF, {{-W, T}, {-in, T}, {-in, Y}, {-W, Y + 0.9f * k}}});
        p.push_back({CAT, {{-W, Y - 0.35f + 0.9f * k}, {-bl, Y - 0.88f}, {-bl, B}, {-W, B}}});
        p.push_back({CHIME, {{in, T}, {W, T}, {W, 1.9f + 1.7f * k}, {in, 1.9f}}});
        p.push_back({RAIN, {{in, 1.55f}, {W, 1.55f + 1.7f * k}, {W, B}, {in, B}}});
        p.push_back({VENDING, {{bl, -5.3f}, {in - 0.35f, -5.3f}, {in - 0.35f, B}, {bl, B}}});
    } else {
        p.push_back({CROSSING, {{-W, T}, {-in, T}, {-in, B}, {-W, B}}});
        p.push_back({POST, {{-in + 0.35f, Y - 0.35f}, {-bl, Y - 0.35f}, {-bl, B}, {-in + 0.35f, B}}});
        p.push_back({SLOPE, {{in, T}, {W, T}, {W, -5.40f - 1.4f * k}, {in, -5.40f}}});
        p.push_back({STOP, {{bl, -4.95f}, {W, -5.76f - 1.4f * k}, {W, B}, {bl, B}}});
    }
    return p;
}

std::vector<MangaWorld::Panel> MangaWorld::hudPanels() const {
    const float a = layout::compact ? std::min(viewH_.x - 0.2f, 9.1f) : 11.1f, b = 5.36f, T = 11.95f;
    return {{0, {{-a, T}, {-b, T}, {-b, 5.5f}, {-a, 5.5f}}}, {0, {{-a, 5.15f}, {-b, 5.15f}, {-b, scoreFoot()}, {-a, scoreFoot()}}},
            {0, {{b, T}, {a, T}, {a, -0.55f}, {b, -0.55f}}}, {0, {{b, -0.9f}, {a, -0.9f}, {a, -4.25f}, {b, -4.25f}}}};
}

void MangaWorld::frame(const V2* q, uint64_t seed, float w, float upTo) {
    for (int e = 0; e < 4; e++) brush(q[e], q[(e + 1) % 4], w, seed * 4 + e, saturate(upTo * 4.f - e));
}

// A panel's drawing, through its clip, moved by `slide`.
void MangaWorld::art(const Panel& p, int slot, const V2& slide) {
    V2 q[4];
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (int i = 0; i < 4; i++) {
        q[i] = p.q[i] + slide;
        x0 = std::min(x0, q[i].x); x1 = std::max(x1, q[i].x); y0 = std::min(y0, q[i].y); y1 = std::max(y1, q[i].y);
    }
    setClip(slot, q);
    clip_ = slot + 1;
    org_ = {x0, y0};
    k_ = 1.f;
    const V2 a = px(x0, y1), b = px(x1, y0);
    cull_[0] = std::max(0.f, a.x); cull_[1] = std::max(0.f, a.y); cull_[2] = std::min((float)width_, b.x); cull_[3] = std::min((float)height_, b.y);
    const float W = x1 - x0, H = y1 - y0;
    switch (p.scene) {
    case HILL: // (the page's own units, a little higher until it opens, her feet over the panel's edge; a phone's band
               // holds it smaller)
        org_ = slide + (layout::compact ? V2{8.3f, 16.1f} : V2{0.f, std::max(0.f, scoreFoot() + 6.9f) * (1.f - open_)});
        k_ = layout::compact ? 0.52f : 1.f;
        hill(gust_, sword_, open_, late_, evening_); break;
    case TRAIN: train(W, H); break;
    case STAIRS: stairs(W, H); break;
    case BAY: bay(W, H); break;
    case CROSSING: crossing(W, H); break;
    case CAT: cat(W, H); break;
    case ROOF: rooftop(W, H); break;
    case RAIN: rain(W, H); break;
    case CHIME: chime(W, H); break;
    case STOP: stop(W, H); break;
    case SLOPE: slope(W, H); break;
    case VENDING: vending(W, H); break;
    case POST: post(W, H); break;
    default: break;
    }
    org_ = {0, 0};
    k_ = 1.f;
    clip_ = 0;
    cullNone();
}

// =====================================================================================================
// The game
// =====================================================================================================

void MangaWorld::rect(float x0, float y0, float x1, float y1, const vec3& c, float a) {
    Paint k;
    k.c = c;
    k.a = a;
    quad({x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, k);
}

void MangaWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    if (ev.type == GameEvent::Clear) {
        std::vector<int> rows;
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && std::find(rows.begin(), rows.end(), c.y) == rows.end()) rows.push_back(c.y);
        clearCut(rows);
        for (auto& c : ev.cells)
            if (c.x >= 0 && c.x < Game::W && c.y >= 0 && c.y < Game::H) gone_.push_back({c.x, c.y, std::clamp(c.type, 0, 6), 0.f, 0, dropAt(c.x, c.y)});
    } else if (ev.type == GameEvent::TopOut) {
        over_ = 0.f;
        for (auto& c : ev.cells)
            if (c.x >= 0 && c.x < Game::W && c.y >= 0 && c.y < Game::H) gone_.push_back({c.x, c.y, std::clamp(c.type, 0, 6), -0.3f - 0.05f * (c.y - Game::HIDDEN), 1, dropAt(c.x, c.y)});
    }
}

vec3 MangaWorld::pieceInk(int type, float k) const {
    const vec3 own = K(PIECE + std::clamp(type, 0, 6));
    return k > 0.f ? ugl::toSrgb(blockColor(ugl::toLinear(own), type, k)) : own;
}

// A piece, inked and colored as a cel (the shader's block()), on whole pixels; touch: the stack it lies in, whose pieces
// share one line where they touch; drop: how far it has gone to its color in the drop.
void MangaWorld::piece(const int cells[][2], int n, int type, float dx, float dy, float a, float drop, const Game* touch) {
    if (a <= 0.002f) return;
    static const int N8[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    int x0 = 99, y0 = 99, x1 = -99, y1 = -99;
    for (int i = 0; i < n; i++) {
        x0 = std::min(x0, cells[i][0]); x1 = std::max(x1, cells[i][0]);
        y0 = std::min(y0, cells[i][1]); y1 = std::max(y1, cells[i][1]);
    }
    Paint k;
    k.kind = BLOCK;
    const bool turning = drop > 0.f && drop < 1.f, back = dropBlocks_ && dropBlocks_->back;
    k.c = pieceInk(type, turning ? back ? 0.f : 1.f : drop);
    k.a = a;
    k.p[1] = (float)std::clamp(type, 0, 6) + (turning ? 0.98f * (back ? 1.f - drop : drop) : 0.f);
    k.p[2] = (float)(x1 - x0 + 1);
    k.p[3] = (float)(y1 - y0 + 1);
    for (int i = 0; i < n; i++) {
        const int x = cells[i][0], y = cells[i][1];
        if (y < 0) continue;
        int bits = 0;
        for (int j = 0; j < 8; j++) {
            const int nx = x + N8[j][0], ny = y + N8[j][1];
            for (int o = 0; o < n; o++)
                if (cells[o][0] == nx && cells[o][1] == ny) bits |= 1 << j;
            if (!touch) continue;
            if (nx < 0 || nx >= Game::W || ny >= Game::H) bits |= 256 << j;
            else if (ny >= 0 && touch->cell(nx, ny).type >= 0 && std::fabs(touch->rowOffset(ny) - touch->rowOffset(y)) < 0.02f) bits |= 256 << j;
        }
        k.p[0] = (float)bits;
        k.a = touch ? a * Game::shown(y + dy) : a;
        const vec3 p = layout::cellPos(x + dx, y + dy);
        const V2 q0 = px(p.x - 0.5f, p.y + 0.5f), q1 = px(p.x + 0.5f, p.y - 0.5f);
        const float l = std::round(q0.x), t = std::round(q0.y), r = std::round(q1.x), b = std::round(q1.y);
        const float u = (float)(x - x0), v = (float)(y - y0), uv[8] = {u, v, u + 1.f, v, u + 1.f, v + 1.f, u, v + 1.f};
        quad({l, t}, {r, t}, {r, b}, {l, b}, k, uv);
    }
}

void MangaWorld::preview(const Game& g, int type, const vec3& c, float scale, float a) {
    if (type < 0) return;
    Piece p{type, 0, 0, 0};
    int cells[4][2], cc[4][2];
    g.pieceCells(p, cells);
    float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
    for (int i = 0; i < 4; i++) {
        x0 = std::min(x0, (float)cells[i][0]); x1 = std::max(x1, (float)cells[i][0]);
        y0 = std::min(y0, (float)cells[i][1]); y1 = std::max(y1, (float)cells[i][1]);
        cc[i][0] = cells[i][0];
        cc[i][1] = cells[i][1] + 8;
    }
    const size_t before = verts_.size();
    piece(cc, 4, type, 0.f, 0.f, a, dropLoose());
    const vec3 m = layout::cellPos((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 8.f);
    const V2 from = px(m.x, m.y), to = px(c.x, c.y);
    for (size_t v = before; v < verts_.size(); v++) {
        verts_[v].x = std::round(to.x + (verts_[v].x - from.x) * scale);
        verts_[v].y = std::round(to.y + (verts_[v].y - from.y) * scale);
    }
}

void MangaWorld::board(const Game& g) {
    const float br = ease(bridge_.amount);
    const vec3 bInk = ugl::toSrgb(bridge_.ink);
    auto cellRect = [&](int x, int y, float* r) {
        const vec3 w = layout::cellPos((float)x, (float)y);
        const V2 a = px(w.x - 0.5f, w.y + 0.5f), b = px(w.x + 0.5f, w.y - 0.5f);
        r[0] = std::round(a.x); r[1] = std::round(a.y); r[2] = std::round(b.x); r[3] = std::round(b.y);
    };
    if (g.hasPiece() && !g.over()) {
        Piece gp = g.piece();
        gp.y = g.ghostY();
        if (gp.y > g.piece().y) {
            int c[4][2];
            g.pieceCells(gp, c);
            const vec3 base = pieceInk(gp.type, dropLoose());
            const bool night = ugl::luma(K(PAPER)) < 0.4f;
            const vec3 col = lerp(night ? lerp(base, vec3(1.f), 0.35f) : lerp(base, K(INK), 0.25f), bInk, br);
            auto in = [&](int x, int y) {
                for (auto& q : c) if (q[0] == x && q[1] == y) return true;
                return false;
            };
            const float t = std::max(1.f, std::round(0.06f * unit_));
            for (auto& q : c) {
                if (q[1] < 0) continue;
                float r[4];
                cellRect(q[0], q[1], r);
                rect(r[0], r[1], r[2], r[3], col, 0.16f);
                const bool L = in(q[0] - 1, q[1]), R = in(q[0] + 1, q[1]), T = in(q[0], q[1] - 1), B = in(q[0], q[1] + 1);
                // (one line all round: the inner corners' own dots join it)
                if (L && T && !in(q[0] - 1, q[1] - 1)) rect(r[0], r[1], r[0] + t, r[1] + t, col, 0.95f);
                if (R && T && !in(q[0] + 1, q[1] - 1)) rect(r[2] - t, r[1], r[2], r[1] + t, col, 0.95f);
                if (L && B && !in(q[0] - 1, q[1] + 1)) rect(r[0], r[3] - t, r[0] + t, r[3], col, 0.95f);
                if (R && B && !in(q[0] + 1, q[1] + 1)) rect(r[2] - t, r[3] - t, r[2], r[3], col, 0.95f);
                if (!L) rect(r[0], r[1], r[0] + t, r[3], col, 0.95f);
                if (!R) rect(r[2] - t, r[1], r[2], r[3], col, 0.95f);
                if (!T) rect(r[0], r[1], r[2], r[1] + t, col, 0.95f);
                if (!B) rect(r[0], r[3] - t, r[2], r[3], col, 0.95f);
            }
        }
    }
    slash(true); // (the blade in its row, under everything that stands)
    // the stack, piece by piece as they were laid (Game::samePiece)
    bool done[Game::H][Game::W] = {};
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0 || done[y][x]) continue;
            int cells[8][2], n = 1;
            cells[0][0] = x;
            cells[0][1] = y;
            done[y][x] = true;
            for (int i = 0; i < n; i++)
                for (int k = 0; k < 4 && n < 8; k++) {
                    const int nx = cells[i][0] + (k == 0) - (k == 1), ny = cells[i][1] + (k == 2) - (k == 3);
                    if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H || done[ny][nx]) continue;
                    if (!g.samePiece(nx, ny, x, y) || std::fabs(g.rowOffset(ny) - g.rowOffset(y)) > 0.02f) continue;
                    done[ny][nx] = true;
                    cells[n][0] = nx;
                    cells[n][1] = ny;
                    n++;
                }
            piece(cells, n, c.type, 0.f, -g.rowOffset(y), 1.f, dropAt(x, y), &g);
        }
    // a cleared cell is cut along its middle as the blade comes by, its halves drawing back from it; at the end the stack
    // fades from its top
    const float L0 = std::round(px(-5.f, 0.f).x), L1 = std::round(px(5.f, 0.f).x);
    for (Gone& o : gone_) {
        o.drop = thrownAt(o.drop);
        float r[4];
        cellRect(o.x, o.y, r);
        const int c[1][2] = {{o.x, o.y}};
        if (o.kind == 1) {
            piece(c, 1, o.type, 0.f, 0.f, (1.f - smoothstepf(0.f, 0.7f, o.t)) * Game::shown((float)o.y), o.drop);
            continue;
        }
        const float t0 = 0.05f + 0.0035f * (goneWay_ > 0 ? o.x : 9 - o.x), k = (o.t - t0) / (GONE_S - 0.09f);
        if (k >= 1.f) continue;
        if (k < 0.f) { // (the blade not there yet: whole, joined to its like in the row)
            auto like = [&](int x) {
                for (const Gone& q : gone_) if (q.kind == 0 && q.y == o.y && q.x == x && q.type == o.type) return q.t < 0.05f + 0.0035f * (goneWay_ > 0 ? q.x : 9 - q.x);
                return false;
            };
            if (like(o.x - 1)) continue;
            int run[10][2], n = 0;
            for (int x = o.x; n < 10 && (x == o.x || like(x)); x++) { run[n][0] = x; run[n++][1] = o.y; }
            piece(run, n, o.type, 0.f, 0.f, 1.f, o.drop);
            continue;
        }
        const float m = (r[1] + r[3]) * 0.5f, H = (r[3] - r[1]) * 0.5f, e = easeOut(k), sh = (r[2] - r[0]) * 0.22f * e * goneWay_;
        const vec3 col = lerp(lerp(pieceInk(o.type, o.drop), vec3(1.f), 0.35f * (1.f - k)), bInk, br);
        const float in = H * (0.16f + 0.84f * e), l0 = std::max(r[0] + sh, L0), l1 = std::min(r[2] + sh, L1), q0 = std::max(r[0] - sh, L0), q1 = std::min(r[2] - sh, L1);
        rect(l0, r[1], l1, m - in, col, 1.f - k * k);
        rect(q0, m + in, q1, r[3], col, 1.f - k * k);
    }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        piece(cells, 4, p.type, g.pieceVisualX() - p.x, g.pieceVisualY() - p.y, 1.f, dropLoose());
    }
    preview(g, g.holdType(), layout::HOLD_CENTER, layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f);
    for (int i = 0; i < 3; i++) preview(g, g.next(i), layout::nextCenter(i), layout::previewScale(i), 1.f);
    sharp();
}

HudInk MangaWorld::hudInk(const HudText& h) {
    (void)h;
    HudInk i;
    const bool night = ugl::luma(K(PAPER)) < 0.4f;
    i.pale = night ? K(INK) : K(PAPER);
    i.deep = night ? K(PAPER) : K(INK);
    i.accent = K(RED);
    return i;
}

void MangaWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* comic = text::font(FONT_COMIC);
    const float base = h.scale * 12.f;
    float cap = 0.5f, track = 0.04f, a = h.alpha;
    vec3 c = h.accent ? K(RED) : K(INK);
    switch (h.role) {
    case HUD_WORLD: cap = 0.45f; track = 0.06f; a = 0.4f + h.alpha * 1.5f; break;
    case HUD_SECTION: cap = 0.55f; c = K(RED); a = 0.4f + h.alpha * 1.5f; break;
    case HUD_TITLE: cap = 0.6f; track = 0.01f; a *= 1.6f; break;
    case HUD_INFO: a *= 1.3f; break;
    case HUD_LABEL: cap = 0.44f; track = 0.16f; break;
    case HUD_VALUE: cap = 0.68f; break;
    case HUD_NOTICE: c = K(RED); break;
    case HUD_TOAST: cap = 0.75f; c = K(RED); break;
    case HUD_DIALOG: cap = h.scale >= 3.5f * s_ ? 0.7f : 0.5f; break;
    default: break;
    }
    out.add(h.role == HUD_TITLE || h.role == HUD_VALUE ? h.text : text::upper(h.text), comic, base * cap / 0.587f, c, track * 0.587f, saturate(a));
    out.look.halo = K(PAPER);
    out.look.haloA = 0.9f;
    out.look.haloW = 0.10f;
    out.alpha = 1.f - smoothstepf(0.3f, 0.8f, bridge_.amount);
}

// =====================================================================================================
// Frame
// =====================================================================================================

void MangaWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    bare_ = f.bare;
    low_ = gfx::effectsLow();
    setup_ = f.setup;
    teardown_ = f.teardown;
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 2.f, dt);
    dim_ = approach(dim_, f.paused ? 1.f : f.dim ? 0.6f : 0.f, 3.f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.2f, slow_);
    time_ += wdt;
    lv_ = approach(lv_, lvTo_, lvRate_, dt);
    beat_ = music.hasSong ? music.beat : time_ * 2.0;
    if (over_ >= 0.f && !f.bare) {
        if (!game.over()) {
            over_ = -1.f;
            gone_.erase(std::remove_if(gone_.begin(), gone_.end(), [](const Gone& g) { return g.kind == 1; }), gone_.end());
        } else over_ += dt;
    }
    if (colorRate_ > 0.f) {
        const float k = 1.f - std::exp(-dt * colorRate_);
        for (int i = 0; i < N; i++) cur_[i] = lerp(cur_[i], tgt_[i], k);
        duo_ += (duoTo_ - duo_) * k;
    }
    for (Gone& g : gone_) g.t += dt * clearPace_;
    gone_.erase(std::remove_if(gone_.begin(), gone_.end(), [](const Gone& g) { return g.t >= (g.kind ? 0.75f : GONE_S); }), gone_.end());

    // ---- The page to be on: the drop's in time, else another when a chorus comes or goes.
    static const char* force = std::getenv("REFALL_MANGA_PAGE"); // (test hook: 0, 1 or 2)
    const bool in = (music.hasSong ? music.inDrop : dropOn_) && over_ < 0.f, still = f.paused;
    const float to = music.toDrop;
    const bool near = to >= 0.f && to < 9.f;
    const int peak = lvTo_ > 1.5f ? 1 : 0;
    if (!still) age_ += dt;
    if (force) { if (page_ != std::atoi(force)) { page_ = std::atoi(force) % 3; age_ = 0.f; for (float& i : inkT_) i = BLANK; } }
    else if (!still && turn_ >= 1.f && !in && open_ <= 0.f) {
        if (near) { if (page_ != 0 && to > 1.2f) turnTo(0); }
        else if ((peak_ >= 0 && peak != peak_ && age_ > 14.f) || (fresh_ && age_ > 45.f)) turnTo((page_ + 1) % 3);
    }
    if (peak != peak_ && (near || in || age_ < 1.f || peak_ < 0 || age_ > 14.f)) peak_ = peak;
    fresh_ = false;
    if (in && page_ != 0 && open_ <= 0.f) { page_ = 0; last_ = -1; turn_ = 1.f; age_ = 9.f; for (float& i : inkT_) i = TONED; } // (a jump into a drop)
    turn_ = std::min(1.f, turn_ + dt / 0.85f);
    // ---- How far each panel has come: pencil, ink and tones in some seconds, color with the section.
    {
        const std::vector<Panel> ps = layout(page_);
        const bool hold = near && page_ == 0;
        for (size_t i = 0; i < ps.size() && i < 8; i++) {
            const float t = age_ - 0.45f - 0.35f * (float)i;
            const float ink = BLANK + (TONED - BLANK) * saturate(t / 2.8f);
            const float from = lvTo_ > 1.5f ? 3.4f + 0.45f * (float)i : (4.5f + 4.5f * (float)i) * (lvTo_ < 0.5f ? 1.35f : 1.f);
            // (the hill keeps its colors for the drop, if one is to come)
            const bool kept = ps[i].scene == HILL && to >= 0.f;
            const bool color = in || open_ > 0.f || (!hold && !kept && age_ > from);
            if (inkT_[i] < TONED) inkT_[i] = std::max(inkT_[i], ink);
            else if (color) inkT_[i] = std::min(1.f, inkT_[i] + wdt * (in ? 0.38f / 0.8f : 0.38f / 2.6f));
        }
    }
    // ---- The wind, the drop.
    const float soon = !in && to >= 0.f && to < 3.f ? 1.f - to / 3.f : 0.f;
    const long step = (long)std::floor(beat_ * 0.5 + 1e-3);
    if (step != step_ && !still) {
        step_ = step;
        lamp_[step & 1] = 1.f;
        chimeV_ += (step & 1 ? 1.f : -1.f) * (0.20f + 0.18f * saturate(lv_ - 0.5f));
        if (in) gustV_ += 1.4f;
    }
    if (in && open_ <= 0.f) { gustV_ = 2.5f; wave_ = 0.f; openT_ = 0.f; }
    openT_ += wdt;
    // a drop that lasts: from some seconds on, the great cloud slowly grows and the light turns to evening, and back after it
    const float lasting = in ? smoothstepf(7.f, 34.f, openT_) : 0.f;
    evening_ = approach(evening_, 0.85f * lasting, in ? 1.f : 0.35f, wdt);
    late_ = in ? smoothstepf(5.f, 40.f, openT_) : approach(late_, 0.f, 0.6f, wdt);
    for (float& l : lamp_) l = approach(l, 0.f, 2.0f, dt);
    chimeV_ += (-chimeA_ * 9.f - chimeV_ * 1.2f) * wdt;
    chimeA_ = clampf(chimeA_ + chimeV_ * wdt, -0.4f, 0.4f);
    gustV_ = approach(gustV_, 0.f, 2.2f, wdt);
    gust_ = approach(gust_, in ? 0.55f + 0.4f * saturate(gustV_) : 0.10f + 0.5f * soon + 0.18f * saturate(lv_ - 1.f), 4.f, wdt);
    wind_ = approach(wind_, in ? 0.9f - 0.38f * smoothstepf(0.2f, 0.9f, std::sin(std::max(0.f, openT_ - 9.f) * 0.24f)) : 0.28f + 0.16f * saturate(lv_) + 0.12f * saturate(lv_ - 1.f) + 0.45f * soon, 2.2f, wdt);
    windT_ += wdt * (0.55f + 0.85f * wind_);
    sword_ = approach(sword_, in || (to >= 0.f && to < 2.2f) || open_ > 0.f ? 1.f : 0.f, 4.5f, dt);
    trainX_ += wdt * (2.6f + 1.2f * open_);
    open_ = clampf(open_ + (in ? dt / 0.42f : -dt / 1.0f), 0.f, 1.f);
    wave_ = open_ > 0.f ? wave_ + dt * 46.f : 0.f;

    // ---- Draw the page.
    const float out = teardown_, W = viewH_.x;
    cullNone();
    // (what the well hides of the open drawing is left out)
    const V2 h0 = px(-5.2f, 0.f), h1 = px(5.2f, layout::compact ? 12.4f : 13.f), h2 = px(0.f, -9.8f);
    hide_[0] = h0.x; hide_[1] = h1.y; hide_[2] = bare_ ? -1.f : h1.x; hide_[3] = h2.y;
    const std::vector<Panel> now = layout(page_);
    auto slideOf = [&](const Panel& p, float k) { return V2{(p.q[0].x < 0.f ? -1.f : 1.f) * k * (W - 5.f), 0.f}; };
    auto tight = [&](float k, size_t i) { return ease(saturate((k - 0.06f * (float)i) / (1.f - 0.06f * 5.f))); };
    if (last_ >= 0 && turn_ < 1.f) {
        const std::vector<Panel> was = layout(last_);
        for (size_t i = 0; i < was.size(); i++) {
            const float k = tight(saturate(turn_ * 2.f), i);
            if (k >= 1.f) continue;
            stage_[6 + i] = lastT_[i];
            const V2 s = slideOf(was[i], k);
            art(was[i], 6 + (int)i, s);
            V2 q[4];
            for (int j = 0; j < 4; j++) q[j] = was[i].q[j] + s;
            frame(q, 0xF00 + last_ * 16 + i, 4.2f);
        }
    } else last_ = turn_ >= 1.f ? -1 : last_;
    const float o = easeOut(open_);
    for (int pass = 0; pass < 2; pass++) // (the hill last, when it opens over the others)
        for (size_t i = 0; i < now.size(); i++) {
            const bool hero = now[i].scene == HILL && open_ > 0.f;
            if (hero != (pass == 1)) continue;
            if (!hero && open_ >= 1.f && !layout::compact && now[0].scene == HILL) continue; // (all under the open one)
            const float k = last_ >= 0 ? 1.f - tight(saturate(turn_ * 1.6f - 0.6f), i) : 0.f;
            Panel p = now[i];
            float ruled = 1.f;
            stage_[i] = inkT_[i];
            if (setup_ < 1.f) { ruled = saturate((setup_ - 0.06f - 0.08f * (float)i) / 0.3f); stage_[i] = std::min(stage_[i], saturate((setup_ - 0.20f - 0.08f * (float)i) / 0.5f)); }
            if (out > 0.f) stage_[i] *= 1.f - ease((out - 0.15f - 0.07f * (float)i) / 0.55f); // (its color, its tones, its ink lifted off again)
            if (k >= 1.f || ruled <= 0.f) continue;
            const V2 s = slideOf(p, k);
            if (hero) { // its frame thrown open to the page's edges and beyond
                const float up = layout::compact ? viewC_.y + viewH_.y + 1.f : 14.f, dn = layout::compact ? 12.45f : -14.f;
                const V2 full[4] = {{-W - 2.f, up}, {W + 2.f, up}, {W + 2.f, dn}, {-W - 2.f, dn}};
                for (int j = 0; j < 4; j++) p.q[j] = mix(p.q[j], full[j], o);
            }
            art(p, (int)i, s);
            V2 q[4];
            for (int j = 0; j < 4; j++) q[j] = p.q[j] + s;
            frame(q, 0xE00 + page_ * 16 + i, 4.2f, ruled);
            if (k <= 0.f && open_ <= 0.f) {
                clip_ = 0;
                over(p.scene, q, saturate((stage_[i] - 0.2f) * 3.f));
            }
            // a few lines of speed, in the open drawing
            if (hero) {
                clip_ = (int)i + 1;
                for (int j = 0; j < 22; j++) {
                    const uint64_t h = splitmix64(j * 91 + 7);
                    const float u = (float)(h >> 40) / 16777216.f, sp = 9.f + 9.f * u, y = -3.f + 14.5f * (float)((h >> 20) & 1023) / 1023.f;
                    const float x = -W - 6.f + std::fmod(windT_ * sp + 60.f * u, 2.f * W + 12.f), l = 2.f + 4.5f * u;
                    org_ = {0, 0};
                    k_ = 1.f;
                    pen({{x, y}, {x + l * 0.5f, y + 0.12f * std::sin(x * 0.3f)}, {x + l, y}}, (1.4f + 1.6f * u) * o, 1);
                }
                clip_ = 0;
            }
        }
    // the page alone, between songs: two more panels where the game stands
    if (bare_ && open_ <= 0.f && viewH_.x > 13.5f && !layout::compact) {
        static const int A[3] = {ROOF, BAY, STAIRS}, C[3] = {POST, TRAIN, VENDING};
        const float Y = std::max(scoreFoot(), -8.7f);
        const Panel m[2] = {{A[page_ % 3], {{-11.1f, 11.95f}, {11.1f, 11.95f}, {11.1f, -4.45f}, {-11.1f, Y}}}, {C[page_ % 3], {{-5.4f, Y + 0.26f}, {5.4f, -5.45f}, {5.4f, -11.15f}, {-5.4f, -11.15f}}}};
        for (int i = 0; i < 2; i++) {
            const int slot = i ? 5 : 10;
            const float in2 = saturate((setup_ - 0.10f - 0.1f * i) / 0.3f);
            stage_[slot] = std::min(1.f, saturate((setup_ - 0.24f - 0.1f * i) / 0.5f)) * (1.f - ease((out - 0.12f - 0.1f * i) / 0.55f));
            if (in2 <= 0.f) continue;
            art(m[i], slot, {0, 0});
            frame(m[i].q, 0xD00 + page_ * 8 + i, 4.2f, in2);
        }
    }
    fly(f, wdt, dt, in);
    monsters();
    // ---- The HUD's panels: clean paper, ruled.
    auto paper = [&](const V2* q) {
        Paint k;
        k.c = K(PAPER);
        stage_[CLIPS - 1] = 0.f;
        for (int e = 0; e < 4; e++) { clipEq_[CLIPS - 1][e][0] = clipEq_[CLIPS - 1][e][1] = 0.f; clipEq_[CLIPS - 1][e][2] = 9.f; }
        clip_ = CLIPS;
        quad(px(q[0]), px(q[1]), px(q[2]), px(q[3]), k);
        clip_ = 0;
    };
    const float wt = layout::compact ? 12.45f : 14.f;
    const V2 well[4] = {{-5.02f, wt}, {5.02f, wt}, {5.02f, -10.f}, {-5.02f, -10.f}}; // (its ink along the cells, at the sides as at the foot)
    solids_ = 0;
    auto solid = [&](const V2* q) { if (solids_ < 5) { const V2 a = px(q[0]), b = px(q[2]); const float m = 3.f * s_; solid_[solids_++] = vec4(a.x - m, a.y - m, b.x + m, b.y + m); } };
    if (!bare_) {
        solid(well);
        {
            const std::vector<Panel> h = hudPanels();
            const V2 l[4] = {h[0].q[0], h[0].q[1], h[1].q[2], h[1].q[3]}, r[4] = {h[2].q[0], h[2].q[1], h[3].q[2], h[3].q[3]};
            solid(l);
            solid(r);
        }
        uint64_t s = 0xA00;
        for (const Panel& p : hudPanels()) { paper(p.q); frame(p.q, s++, 3.6f); }
        paper(well);
        for (int e = 1; e < 4; e++) brush(well[e], well[(e + 1) % 4], 5.2f, 0xB00 + e);
    }
    // the title's caption and the section's: boxes of paper in the drawings' corners
    if (!bare_ && f.hudBoxes && f.hudBoxes->size() == f.hud.size() && bridge_.amount < 0.5f) {
        float r[2][4] = {{1e9f, 1e9f, -1e9f, -1e9f}, {1e9f, 1e9f, -1e9f, -1e9f}};
        for (size_t i = 0; i < f.hud.size(); i++) {
            const HudText& h = f.hud[i];
            const vec4& b = (*f.hudBoxes)[i];
            const int g = h.role == HUD_TITLE || h.role == HUD_INFO ? 0 : h.role == HUD_SECTION || h.role == HUD_WORLD ? 1 : -1;
            if (g < 0 || h.text.empty() || b.z <= b.x) continue;
            r[g][0] = std::min(r[g][0], b.x); r[g][1] = std::min(r[g][1], b.y); r[g][2] = std::max(r[g][2], b.z); r[g][3] = std::max(r[g][3], b.w);
        }
        for (int g = 0; g < 2; g++) {
            if (r[g][2] <= r[g][0]) continue;
            const float m = 9.f * s_;
            auto un = [&](float x, float y) { return V2{(x - width_ * 0.5f) / unit_ + viewC_.x, (height_ * 0.5f - y) / unit_ + viewC_.y}; };
            V2 q[4] = {un(r[g][0] - m, r[g][1] - m), un(r[g][2] + m, r[g][1] - m), un(r[g][2] + m, r[g][3] + m), un(r[g][0] - m, r[g][3] + m)};
            // the section's stands in a notch of its own, cut out of the page's lower left panel, whose frame steps round it
            const bool notch = g == 1 && !layout::compact && viewH_.x > 13.6f && scoreFoot() > -11.f && open_ < 1.f;
            if (g == 1) {
                capW_ = capW_ <= 0.f ? q[1].x : approach(capW_, q[1].x, 6.f, dt);
                q[1].x = q[2].x = capW_;
            }
            if (notch) {
                const float x0 = -viewH_.x - 1.f, y0 = viewC_.y - viewH_.y - 1.f, c = (1.f - ease(open_ * 2.f)) * saturate(turn_ * 3.f - 1.6f) * saturate((setup_ - 0.3f) * 4.f);
                const float x = lerpf(q[1].x, capW_ + 0.30f, c), y = lerpf(q[1].y, q[1].y + 0.30f, c);
                if (c > 0.f) {
                    const V2 cut[4] = {{x0, y}, {x, y}, {x, y0}, {x0, y0}};
                    paper(cut);
                    const float up = saturate(c * 1.4f), L = -viewH_.x + 0.35f, B = -11.15f;
                    brush({L, y}, {x, y}, 4.2f, 0xD40, up);
                    brush({x, y}, {x, B}, 4.2f, 0xD41, saturate(up * 2.f - 1.f));
                }
            }
            paper(q);
            solid(q);
            frame(q, 0xC00 + g, 2.4f);
        }
    }
    compose(fbo);

    // ---- Over it, sharp: the well, the game.
    slash(false);
    if (!bare_) {
        const float y1 = std::round(px(0, -10.f).y), yt = std::round(px(0, 10.f).y);
        for (int i = 1; i < 10; i++) { const float x = std::round(px(i - 5.f, 0.f).x); rect(x, yt, x + 1.f, y1, K(INK), 0.07f); }
    }
    if (bridge_.amount > 0.001f) rect(0, 0, (float)width_, (float)height_, ugl::toSrgb(bridge_.color), ease(bridge_.amount));
    if (!bare_) board(game);
    for (const HudRect& r : f.panels) rect(r.x, r.y, r.x + r.w, r.y + r.h, r.custom ? r.color : r.accent ? K(RED) : K(PAPER), std::min(1.f, r.alpha));
    if (dim_ > 0.004f) rect(0, 0, (float)width_, (float)height_, K(PAPER), 0.55f * dim_);
    if (f.fade < 0.999f) rect(0, 0, (float)width_, (float)height_, vec3(0.f), 1.f - saturate(f.fade));
    sharp();
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_manga() {
    static const WorldEntry e{
        "MANGA", "a page of a manga: a town by the sea in slanted panels, pencilled, inked, toned and colored as the song goes, monsters flying over it; a cleared row is a blade's stroke across the screen that slices them; in the drop a great serpent circles the well",
        [] { return std::unique_ptr<World>(new MangaWorld()); },
        // Graphic and dramatic: it suits energetic songs with clear drops best.
        [](const SongLook& l) { return 0.75f + 0.25f * l.dynamics + 0.15f * l.density; },
        [] {
            std::vector<std::string> v;
            for (const Look& x : LOOKS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
